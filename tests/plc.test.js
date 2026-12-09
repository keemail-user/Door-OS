const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

const source = fs.readFileSync(require("node:path").join(__dirname, "..", "plc.js"), "utf8");
function runtime(inputs = []) {
  const output = [];
  const queue = [...inputs];
  const sandbox = { window: {} };
  vm.runInNewContext(source, sandbox, { timeout: 1000 });
  const plc = sandbox.window.PLCRuntime.createRuntime({
    write: value => output.push(String(value)),
    read: async () => queue.shift() ?? ""
  });
  return { plc, output };
}

test("arrays use 1-based positions", async () => {
  const { plc, output } = runtime();
  const result = await plc.run("ARRAY? 1=3\n#?1[2]=200?#\nOUT? 1[2]");
  assert.equal(result.ok, true);
  assert.deepEqual(output, ["200"]);
});

test("arithmetic supports precedence, powers, and variables", async () => {
  const { plc, output } = runtime();
  await plc.run("#?1=2^3+4*2?#\nOUT? 1");
  assert.deepEqual(output, ["16"]);
});

test("loops execute their body the requested number of times", async () => {
  const { plc, output } = runtime();
  await plc.run("#?1=0?#\nLOOP? 3\n#?1=?1+1?#\n?LOOP\nOUT? 1");
  assert.deepEqual(output, ["3"]);
});

test("IF / ELSE blocks select the matching branch", async () => {
  const { plc, output } = runtime();
  await plc.run("#?1=1?#\nIF? ?1>=1\n?!\"\"8,9\"\"!?\nELSE?\n?!\"\"2,1\"\"!?\nTHEN?");
  assert.deepEqual(output, ["HI"]);
});

test("BUT? asks for and accepts a numbered outcome", async () => {
  const { plc, output } = runtime(["2"]);
  await plc.run("#?1=10 BUT? 20?#\nOUT? 1");
  assert.deepEqual(output, ["PLC choices:", "1^ 10", "2^ 20", "Selected: 20", "20"]);
});

test("INPUT? rejects non-numeric text with WHY and TRY", async () => {
  const { plc, output } = runtime(["banana"]);
  const result = await plc.run("INPUT? 28");
  assert.equal(result.ok, false);
  assert.match(output.join("\n"), /Sorry, its not you its me\./);
  assert.match(output.join("\n"), /WHY: The input contains characters/);
  assert.match(output.join("\n"), /TRY: Enter a number such as 12/);
});

test("division by zero reports the correct diagnostic", async () => {
  const { plc, output } = runtime();
  const result = await plc.run("#?1=1/0?#");
  assert.equal(result.ok, false);
  assert.match(output.join("\n"), /PLC ERROR on line 1: division by zero/);
});

test("array indexes outside the declared range are diagnosed", async () => {
  const { plc, output } = runtime();
  const result = await plc.run("ARRAY? 1=2\nOUT? 1[3]");
  assert.equal(result.ok, false);
  assert.match(output.join("\n"), /array index out of range/);
});

test("ELSE IF selects the first true branch", async () => {
  const { plc, output } = runtime();
  await plc.run("#?1=2?#\\nIF? ?1==1\\n?!\"\"1\"\"!?\\nELSE IF? ?1==2\\n?!\"\"2\"\"!?\\nELSE?\\n?!\"\"3\"\"!?\\nTHEN?");
  assert.deepEqual(output, ["B"]);
});

test("ambiguous logic values cannot silently pass as false conditions", async () => {
  const { plc, output } = runtime();
  const result = await plc.run("IF? MAYBE\\n?!\"\"25\"\"!?\\nTHEN?");
  assert.equal(result.ok, false);
  assert.match(output.join("\\n"), /resolve it to TRUE or FALSE/);
});
