#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

#define MAX_LINE 4096
#define MAX_LINES 20000
#define MAX_VARS 256
#define MAX_CHOICES 128
#define MAX_DEPTH 32

typedef enum {
    VALUE_NUMBER,
    VALUE_LOGIC
} ValueType;

typedef enum {
    LOGIC_FALSE = 0,
    LOGIC_TRUE = 1,
    LOGIC_YES = 2,
    LOGIC_NO = 3,
    LOGIC_MAYBE = 4,
    LOGIC_COULD_BE = 5,
    LOGIC_PROBABLY = 6,
    LOGIC_CONDITIONALLY = 7
} LogicValue;

typedef struct {
    ValueType type;
    long double number;
    LogicValue logic;
} Value;

typedef struct {
    char *text;
    int source_line;
} PlcLine;

static Value vars[MAX_VARS];
static int var_set[MAX_VARS];

typedef struct {
    const char *p;
    int error;
    const char *message;
} Parser;

static Value number_value(long double n) {
    Value v = { VALUE_NUMBER, n, LOGIC_FALSE };
    return v;
}

static Value logic_value(LogicValue b) {
    Value v = { VALUE_LOGIC, 0, b };
    return v;
}

static void trim(char *s) {
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    size_t i = 0;
    while (s[i] && isspace((unsigned char)s[i])) i++;
    if (i) memmove(s, s + i, strlen(s + i) + 1);
}

static int fail(int line, const char *message) {
    fprintf(stderr, "PLC error on line %d: %s\n", line, message);
    return 1;
}

static void skip_spaces(Parser *p) {
    while (isspace((unsigned char)*p->p)) p->p++;
}

static int match(Parser *p, const char *s) {
    skip_spaces(p);
    size_t n = strlen(s);
    if (strncmp(p->p, s, n) == 0) {
        p->p += n;
        return 1;
    }
    return 0;
}

static int parse_logic_word(const char *s, LogicValue *out) {
    while (isspace((unsigned char)*s)) s++;
    const char *words[] = { "TRUE", "FALSE", "YES", "NO", "Y", "N",
                            "MAYBE", "COULD_BE", "PROBABLY", "CONDITIONALLY" };
    LogicValue values[] = { LOGIC_TRUE, LOGIC_FALSE, LOGIC_YES, LOGIC_NO,
                            LOGIC_YES, LOGIC_NO, LOGIC_MAYBE, LOGIC_COULD_BE,
                            LOGIC_PROBABLY, LOGIC_CONDITIONALLY };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        size_t n = strlen(words[i]);
        if (strncmp(s, words[i], n) == 0) {
            const char *tail = s + n;
            while (isspace((unsigned char)*tail)) tail++;
            if (*tail == '\0') {
                *out = values[i];
                return 1;
            }
        }
    }
    return 0;
}

static const char *logic_name(LogicValue v) {
    switch (v) {
        case LOGIC_FALSE: return "FALSE";
        case LOGIC_TRUE: return "TRUE";
        case LOGIC_YES: return "YES";
        case LOGIC_NO: return "NO";
        case LOGIC_MAYBE: return "MAYBE";
        case LOGIC_COULD_BE: return "COULD_BE";
        case LOGIC_PROBABLY: return "PROBABLY";
        case LOGIC_CONDITIONALLY: return "CONDITIONALLY";
    }
    return "UNKNOWN";
}

static long double expression(Parser *p);
static long double unary(Parser *p);

static long double primary(Parser *p) {
    skip_spaces(p);
    if (*p->p == '(') {
        p->p++;
        long double value = expression(p);
        if (!match(p, ")")) {
            p->error = 1;
            p->message = "missing closing parenthesis";
        }
        return value;
    }
    if (*p->p == '?') {
        p->p++;
        char *end = NULL;
        long slot = strtol(p->p, &end, 10);
        if (end == p->p || slot < 1 || slot >= MAX_VARS) {
            p->error = 1; p->message = "invalid variable reference"; return 0;
        }
        p->p = end;
        if (!var_set[slot]) {
            p->error = 1; p->message = "variable has not been initialized"; return 0;
        }
        if (vars[slot].type != VALUE_NUMBER) {
            p->error = 1; p->message = "logical value used in arithmetic expression"; return 0;
        }
        return vars[slot].number;
    }
    char *end = NULL;
    errno = 0;
    long double value = strtold(p->p, &end);
    if (end == p->p || errno == ERANGE) {
        p->error = 1; p->message = "invalid number"; return 0;
    }
    p->p = end;
    return value;
}

static long double power(Parser *p) {
    long double left = primary(p);
    if (match(p, "^")) {
        long double right = unary(p);
        if (left == 0 && right < 0) {
            p->error = 1; p->message = "zero cannot have a negative exponent"; return 0;
        }
        left = powl(left, right);
    }
    return left;
}

static long double unary(Parser *p) {
    if (match(p, "NEG")) return -unary(p);
    if (match(p, "+")) return unary(p);
    if (match(p, "-")) return -unary(p);
    return power(p);
}

static long double multiply(Parser *p) {
    long double value = unary(p);
    for (;;) {
        if (match(p, "*")) value *= unary(p);
        else if (match(p, "/")) {
            long double right = unary(p);
            if (right == 0) { p->error = 1; p->message = "division by zero"; return 0; }
            value /= right;
        } else if (match(p, "%")) {
            long double right = unary(p);
            if (right == 0) { p->error = 1; p->message = "remainder by zero"; return 0; }
            value = fmodl(value, right);
        } else break;
    }
    return value;
}

static long double expression(Parser *p) {
    long double value = multiply(p);
    for (;;) {
        if (match(p, "+")) value += multiply(p);
        else if (match(p, "-")) value -= multiply(p);
        else break;
    }
    return value;
}

static int evaluate_number(const char *text, int line, long double *result) {
    Parser p = { text, 0, NULL };
    *result = expression(&p);
    skip_spaces(&p);
    if (p.error) return fail(line, p.message);
    if (*p.p) return fail(line, "unexpected characters in expression");
    if (!isfinite(*result)) return fail(line, "calculation produced an invalid number");
    return 0;
}

static int evaluate_value(const char *text, int line, Value *out) {
    LogicValue logic;
    if (parse_logic_word(text, &logic)) { *out = logic_value(logic); return 0; }

    while (isspace((unsigned char)*text)) text++;
    if (*text == '?' && isdigit((unsigned char)text[1])) {
        char *end = NULL;
        long slot = strtol(text + 1, &end, 10);
        while (isspace((unsigned char)*end)) end++;
        if (*end == '\0') {
            if (slot < 1 || slot >= MAX_VARS) return fail(line, "invalid variable reference");
            if (!var_set[slot]) return fail(line, "variable has not been initialized");
            *out = vars[slot];
            return 0;
        }
    }
    long double number;
    if (evaluate_number(text, line, &number)) return 1;
    *out = number_value(number);
    return 0;
}

static int decode_print(const char *line, int source_line) {
    const char *prefix = "?!\"\"", *suffix = "\"\"!?";
    size_t plen = strlen(prefix), slen = strlen(suffix), len = strlen(line);
    if (len < plen + slen || strncmp(line, prefix, plen) != 0 ||
        strcmp(line + len - slen, suffix) != 0)
        return fail(source_line, "malformed print statement");
    const char *p = line + plen, *end = line + len - slen;
    while (p < end) {
        while (p < end && isspace((unsigned char)*p)) { putchar(' '); p++; }
        if (p >= end) break;
        if (!isdigit((unsigned char)*p)) return fail(source_line, "print text must use alphabet numbers");
        char *number_end = NULL;
        long value = strtol(p, &number_end, 10);
        if (number_end == p || value < 1 || value > 26)
            return fail(source_line, "print character code must be between 1 and 26");
        putchar((int)('A' + value - 1));
        p = number_end;
        if (p < end && *p == ',') {
            p++;
            if (p >= end || !isdigit((unsigned char)*p)) return fail(source_line, "expected number after comma");
        } else if (p < end && !isspace((unsigned char)*p)) return fail(source_line, "expected comma or space");
    }
    putchar('\n');
    return 0;
}

static int choose_value(const char *rhs, int line, Value *out) {
    char *copy = malloc(strlen(rhs) + 1);
    if (!copy) return fail(line, "out of memory");
    strcpy(copy, rhs);
    char *parts[MAX_CHOICES];
    int count = 1;
    parts[0] = copy;
    for (char *p = copy; (p = strstr(p, "BUT?")) != NULL; ) {
        if (count >= MAX_CHOICES) { free(copy); return fail(line, "too many BUT? outcomes"); }
        *p = '\0';
        parts[count++] = p + 4;
        p += 4;
    }
    if (count == 1) {
        int result = evaluate_value(rhs, line, out);
        free(copy);
        return result;
    }
    Value choices[MAX_CHOICES];
    for (int i = 0; i < count; i++) {
        trim(parts[i]);
        if (!*parts[i]) { free(copy); return fail(line, "BUT? has an empty outcome"); }
        if (evaluate_value(parts[i], line, &choices[i])) { free(copy); return 1; }
    }
    puts("PLC choices:");
    for (int i = 0; i < count; i++) {
        printf("%d^ ", i + 1);
        if (choices[i].type == VALUE_LOGIC) puts(logic_name(choices[i].logic));
        else printf("%.18g\n", (double)choices[i].number);
    }
    char input[256];
    for (;;) {
        printf("CHOOSE OUTCOME (1-%d): ", count);
        fflush(stdout);
        if (!fgets(input, sizeof(input), stdin)) { free(copy); return fail(line, "input ended while waiting for BUT? selection"); }
        trim(input);
        char *end = NULL;
        errno = 0;
        long selected = strtol(input, &end, 10);
        while (isspace((unsigned char)*end)) end++;
        if (errno == 0 && end != input && *end == '\0' && selected >= 1 && selected <= count) {
            *out = choices[selected - 1];
            printf("Selected: ");
            if (out->type == VALUE_LOGIC) puts(logic_name(out->logic));
            else printf("%.18g\n", (double)out->number);
            free(copy);
            return 0;
        }
        printf("Invalid selection. Enter a number from 1 to %d.\n", count);
    }
}

static int parse_assignment(const char *s, int source_line) {
    if (strncmp(s, "#?", 2) != 0) return 0;
    size_t n = strlen(s);
    if (n < 7 || strcmp(s + n - 2, "?#") != 0) return -fail(source_line, "malformed variable assignment");
    char body[MAX_LINE];
    size_t body_len = n - 4;
    if (body_len >= sizeof(body)) return -fail(source_line, "assignment is too long");
    memcpy(body, s + 2, body_len); body[body_len] = '\0';
    char *eq = strchr(body, '=');
    if (!eq) return -fail(source_line, "assignment is missing '='" );
    *eq = '\0';
    char *end_slot = NULL;
    long slot = strtol(body, &end_slot, 10);
    if (end_slot == body || *end_slot || slot < 1 || slot >= MAX_VARS)
        return -fail(source_line, "variable slot must be from 1 to 255");
    Value value;
    if (choose_value(eq + 1, source_line, &value)) return -1;
    vars[slot] = value;
    var_set[slot] = 1;
    return 1;
}

static int compare_condition(const char *condition, int line, LogicValue *result) {
    char *copy = malloc(strlen(condition) + 1);
    if (!copy) return fail(line, "out of memory");
    strcpy(copy, condition);
    int parens = 0;
    char *operator_at = NULL;
    const char *operator_text = NULL;
    for (char *p = copy; *p; p++) {
        if (*p == '(') parens++;
        else if (*p == ')') parens--;
        if (parens != 0) continue;
        if (strncmp(p, "?=?", 3) == 0) { operator_at = p; operator_text = "?=?"; break; }
        if (strncmp(p, "!=", 2) == 0) { operator_at = p; operator_text = "!="; break; }
        if (strncmp(p, ">=", 2) == 0) { operator_at = p; operator_text = ">="; break; }
        if (strncmp(p, "<=", 2) == 0) { operator_at = p; operator_text = "<="; break; }
        if (*p == '>') { operator_at = p; operator_text = ">"; break; }
        if (*p == '<') { operator_at = p; operator_text = "<"; break; }
    }

    if (!operator_at) {
        Value value;
        int status = evaluate_value(copy, line, &value);
        free(copy);
        if (status) return 1;
        if (value.type == VALUE_LOGIC) *result = value.logic;
        else *result = value.number != 0 ? LOGIC_TRUE : LOGIC_FALSE;
        return 0;
    }

    *operator_at = '\0';
    Value left, right;
    if (evaluate_value(copy, line, &left) ||
        evaluate_value(operator_at + strlen(operator_text), line, &right)) {
        free(copy);
        return 1;
    }
    free(copy);

    int yes = 0;
    if (strcmp(operator_text, "?=?") == 0 || strcmp(operator_text, "!=") == 0) {
        int equal;
        if (left.type != right.type) equal = 0;
        else if (left.type == VALUE_LOGIC) equal = left.logic == right.logic;
        else equal = left.number == right.number;
        yes = strcmp(operator_text, "?=?") == 0 ? equal : !equal;
    } else {
        if (left.type != VALUE_NUMBER || right.type != VALUE_NUMBER)
            return fail(line, "ordered comparisons require numeric values");
        if (strcmp(operator_text, ">") == 0) yes = left.number > right.number;
        else if (strcmp(operator_text, "<") == 0) yes = left.number < right.number;
        else if (strcmp(operator_text, ">=") == 0) yes = left.number >= right.number;
        else if (strcmp(operator_text, "<=") == 0) yes = left.number <= right.number;
    }
    *result = yes ? LOGIC_TRUE : LOGIC_FALSE;
    return 0;
}

static int resolve_condition(LogicValue value, int line, int *truth) {
    if (value == LOGIC_TRUE || value == LOGIC_YES) { *truth = 1; return 0; }
    if (value == LOGIC_FALSE || value == LOGIC_NO) { *truth = 0; return 0; }
    fprintf(stderr, "PLC condition on line %d is %s. Resolve it to TRUE or FALSE before using IF?.\n", line, logic_name(value));
    return 1;
}

static int find_if_parts(PlcLine *lines, int start, int end, int *branch_start,
                         int *branch_end, int *branch_kind, int *branch_count,
                         int *close_out) {
    int starts[MAX_DEPTH + 1], ends[MAX_DEPTH + 1], kinds[MAX_DEPTH + 1];
    int count = 1, depth = 0;
    starts[0] = start + 1;
    kinds[0] = 0;
    int close = -1;
    for (int i = start + 1; i < end; i++) {
        const char *s = lines[i].text;
        if (strncmp(s, "IF? ", 4) == 0) { depth++; continue; }
        if (strcmp(s, "THEN?") == 0) {
            if (depth == 0) { ends[count - 1] = i; close = i; break; }
            depth--; continue;
        }
        if (depth == 0 && (strncmp(s, "ELSE IF? ", 9) == 0 || strcmp(s, "ELSE?") == 0)) {
            ends[count - 1] = i;
            if (count >= MAX_DEPTH + 1) return -1;
            starts[count] = i + 1;
            kinds[count] = strcmp(s, "ELSE?") == 0 ? 2 : 1;
            count++;
        }
    }
    if (close < 0) return -1;
    for (int i = 0; i < count; i++) {
        branch_start[i] = starts[i];
        branch_end[i] = ends[i];
        branch_kind[i] = kinds[i];
    }
    *branch_count = count;
    *close_out = close;
    return 0;
}

static int execute_range(PlcLine *lines, int begin, int end, int depth) {
    if (depth > MAX_DEPTH) return fail(lines[begin].source_line, "maximum block nesting exceeded");
    for (int i = begin; i < end; i++) {
        char *s = lines[i].text;
        if (!*s || strncmp(s, "//", 2) == 0) continue;
        if (strcmp(s, "!!START!!") == 0 || strcmp(s, "!!END!!") == 0) continue;
        if (strncmp(s, "?!", 2) == 0) {
            if (decode_print(s, lines[i].source_line)) return 1;
            continue;
        }
        int assignment = parse_assignment(s, lines[i].source_line);
        if (assignment < 0) return 1;
        if (assignment > 0) continue;

        if (strncmp(s, "IF? ", 4) == 0) {
            int bs[MAX_DEPTH + 1], be[MAX_DEPTH + 1], bk[MAX_DEPTH + 1], bc = 0, close = 0;
            if (find_if_parts(lines, i, end, bs, be, bk, &bc, &close) != 0)
                return fail(lines[i].source_line, "IF? block is missing THEN? or is too complex");
            int executed = 0;
            for (int b = 0; b < bc; b++) {
                if (bk[b] == 2) {
                    if (!executed && execute_range(lines, bs[b], be[b], depth + 1)) return 1;
                    executed = 1;
                    break;
                }
                const char *condition = bk[b] == 0 ? s + 4 : lines[bs[b] - 1].text + 9;
                LogicValue value;
                if (compare_condition(condition, lines[bs[b] - 1].source_line, &value)) return 1;
                int truth;
                if (resolve_condition(value, lines[bs[b] - 1].source_line, &truth)) return 1;
                if (truth) {
                    if (execute_range(lines, bs[b], be[b], depth + 1)) return 1;
                    executed = 1;
                    break;
                }
            }
            i = close;
            continue;
        }
        if (strcmp(s, "ELSE?") == 0 || strncmp(s, "ELSE IF?", 8) == 0 || strcmp(s, "THEN?") == 0)
            return fail(lines[i].source_line, "unexpected conditional marker");

        if (strncmp(s, "LOOP? ", 6) == 0) {
            char *ep = NULL;
            long count = strtol(s + 6, &ep, 10);
            if (ep == s + 6 || *ep || count < 0 || count > 100000)
                return fail(lines[i].source_line, "invalid loop count");
            int close = i + 1, nested = 0;
            for (; close < end; close++) {
                if (strncmp(lines[close].text, "LOOP? ", 6) == 0) nested++;
                else if (strcmp(lines[close].text, "?LOOP") == 0) {
                    if (nested == 0) break;
                    nested--;
                }
            }
            if (close == end) return fail(lines[i].source_line, "missing ?LOOP");
            for (long k = 0; k < count; k++)
                if (execute_range(lines, i + 1, close, depth + 1)) return 1;
            i = close;
            continue;
        }
        if (strcmp(s, "?LOOP") == 0) return fail(lines[i].source_line, "unexpected ?LOOP");
        if (strncmp(s, "OUT? ", 5) == 0) {
            char *ep = NULL;
            long slot = strtol(s + 5, &ep, 10);
            if (ep == s + 5 || *ep || slot < 1 || slot >= MAX_VARS || !var_set[slot])
                return fail(lines[i].source_line, "OUT? requires an initialized variable");
            if (vars[slot].type == VALUE_LOGIC) puts(logic_name(vars[slot].logic));
            else printf("%.18g\n", (double)vars[slot].number);
            continue;
        }
        return fail(lines[i].source_line, "unknown instruction");
    }
    return 0;
}

static void free_lines(PlcLine *lines, int count) {
    for (int i = 0; i < count; i++) free(lines[i].text);
}

static int update_block_depth(const char *s, int *loop_depth, int *if_depth) {
    if (strncmp(s, "LOOP? ", 6) == 0) (*loop_depth)++;
    else if (strcmp(s, "?LOOP") == 0 && *loop_depth > 0) (*loop_depth)--;
    if (strncmp(s, "IF? ", 4) == 0) (*if_depth)++;
    else if (strcmp(s, "THEN?") == 0 && *if_depth > 0) (*if_depth)--;
    return *loop_depth + *if_depth;
}

static int run_interactive(void) {
    PlcLine *lines = calloc(MAX_LINES, sizeof(PlcLine));
    if (!lines) { fprintf(stderr, "PLC: out of memory\n"); return 2; }
    char buffer[MAX_LINE];
    int count = 0, physical_line = 0, loop_depth = 0, if_depth = 0;
    puts("PLC 0.2.0 - Interactive mode");
    puts("Enter PLC code directly. Type EXIT to leave.");
    for (;;) {
        fputs((loop_depth + if_depth) ? "...> " : "PLC> ", stdout);
        fflush(stdout);
        if (!fgets(buffer, sizeof(buffer), stdin)) break;
        physical_line++;
        trim(buffer);
        if (!(loop_depth + if_depth) && (!strcmp(buffer, "EXIT") || !strcmp(buffer, "QUIT"))) break;
        if (!buffer[0]) continue;
        if (count >= MAX_LINES) { fail(physical_line, "interactive block exceeds maximum lines"); free_lines(lines, count); free(lines); return 1; }
        lines[count].text = malloc(strlen(buffer) + 1);
        if (!lines[count].text) { free_lines(lines, count); free(lines); fprintf(stderr, "PLC: out of memory\n"); return 2; }
        strcpy(lines[count].text, buffer);
        lines[count].source_line = physical_line;
        count++;
        update_block_depth(buffer, &loop_depth, &if_depth);
        if (loop_depth + if_depth == 0) {
            int result = execute_range(lines, 0, count, 0);
            free_lines(lines, count);
            count = 0;
            if (result) { free(lines); return result; }
        }
    }
    if (loop_depth || if_depth) {
        fail(physical_line, "input ended before matching ?LOOP or THEN?");
        free_lines(lines, count); free(lines); return 1;
    }
    free(lines);
    putchar('\n');
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 1) return run_interactive();
    if (argc != 2) { fprintf(stderr, "Usage: plc <file.plc>\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "PLC: cannot open '%s'\n", argv[1]); return 2; }
    PlcLine *lines = calloc(MAX_LINES, sizeof(PlcLine));
    if (!lines) { fclose(f); fprintf(stderr, "PLC: out of memory\n"); return 2; }
    char buffer[MAX_LINE];
    int count = 0, physical_line = 0;
    while (fgets(buffer, sizeof(buffer), f)) {
        physical_line++;
        if (count >= MAX_LINES) { fclose(f); free(lines); return fail(physical_line, "program exceeds maximum lines"); }
        trim(buffer);
        lines[count].text = malloc(strlen(buffer) + 1);
        if (!lines[count].text) { fclose(f); free_lines(lines, count); free(lines); fprintf(stderr, "PLC: out of memory\n"); return 2; }
        strcpy(lines[count].text, buffer);
        lines[count].source_line = physical_line;
        count++;
    }
    fclose(f);
    int result = execute_range(lines, 0, count, 0);
    free_lines(lines, count);
    free(lines);
    return result;
}