/* Door-OS PLC 0.3.0 browser interpreter. Safe expression parser; no eval(). */
(function(){
"use strict";
const logic={TRUE:"TRUE",FALSE:"FALSE",YES:"YES",NO:"NO",Y:"YES",N:"NO",MAYBE:"MAYBE",COULD_BE:"COULD_BE",PROBABLY:"PROBABLY",CONDITIONALLY:"CONDITIONALLY"};
const yes=new Set(["TRUE","YES"]);
const help={
"division by zero":["The divisor is zero, so the result cannot be calculated.","Use a non-zero number as the divisor."],
"remainder by zero":["The divisor is zero, so the remainder cannot be calculated.","Use a non-zero number after %."],
"variable has not been initialized":["The program read a variable before assigning a value.","Assign it first, for example #?1=12?#."],
"array has not been initialized":["The program used an array before declaring it.","Declare it first, for example ARRAY? 1=5."],
"array index out of range":["PLC arrays use positions starting at 1; that position does not exist.","Use an index between 1 and the declared array size."],
"invalid number":["The input contains characters that PLC cannot interpret as a number.","Enter a number such as 12."],
"invalid loop count":["The loop count is not a supported whole number.","Use LOOP? followed by a whole number from 0 to 100000."],
"unknown instruction":["PLC does not recognize this instruction.","Check the spelling and punctuation."]
};
class PLCError extends Error{
 constructor(line,message){super(message);this.line=line;this.message=message;}
 format(){const h=help[this.message]||["PLC could not complete this instruction because its syntax or value is invalid.","Check the instruction, variable number, and expression, then try again."];return "Sorry, its not you its me.\nPLC ERROR on line "+this.line+": "+this.message+".\nWHY: "+h[0]+"\nTRY: "+h[1];}
}
const trim=s=>s.trim();
function refOf(s,line){const m=trim(s).match(/^\?(\d+)(?:\[(\d+)\])?$/);if(!m)return null;const id=+m[1];if(id<1||id>255)throw new PLCError(line,"variable slot must be from 1 to 255");return{id,index:m[2]===undefined?null:+m[2]};}
function splitTop(s,mark){let d=0,start=0,out=[];for(let i=0;i<=s.length-mark.length;i++){if(s[i]==="(")d++;else if(s[i]===")")d--;if(d===0&&s.startsWith(mark,i)){out.push(s.slice(start,i));start=i+mark.length;i+=mark.length-1;}}out.push(s.slice(start));return out;}
function createRuntime(io){
 io=io||{};const vars=new Map(),arrays=new Map(),output=[];
 const emit=s=>{output.push(String(s));if(io.write)io.write(String(s));};
 const read=async s=>io.read?io.read(s):window.prompt(s);
 function get(r,line){if(r.index===null){if(!vars.has(r.id))throw new PLCError(line,"variable has not been initialized");return vars.get(r.id);}const a=arrays.get(r.id);if(!a)throw new PLCError(line,"array has not been initialized");if(r.index<1||r.index>a.length)throw new PLCError(line,"array index out of range");return a[r.index-1];}
 function set(r,v,line){if(r.index===null){vars.set(r.id,v);return;}const a=arrays.get(r.id);if(!a)throw new PLCError(line,"array has not been initialized");if(r.index<1||r.index>a.length)throw new PLCError(line,"array index out of range");a[r.index-1]=v;}
 function number(expr,line){
  const ts=[],re=/\s*(?:(\d+(?:\.\d*)?|\.\d+)([eE][+-]?\d+)?|(\?\d+(?:\[\d+\])?)|(NEG)|([()+\-*/%^]))/gy;let pos=0;
  while(pos<expr.length){re.lastIndex=pos;const m=re.exec(expr);if(!m)throw new PLCError(line,"unexpected characters in expression");pos=re.lastIndex;if(m[1]!==undefined)ts.push({v:Number(m[1]+(m[2]||"")),k:"n"});else if(m[3])ts.push({v:m[3],k:"r"});else ts.push({v:m[4]||m[5],k:"o"});}
  let p=0;const primary=()=>{const t=ts[p++];if(!t)throw new PLCError(line,"incomplete expression");if(t.k==="n")return t.v;if(t.k==="r")return Number(get(refOf(t.v,line),line));if(t.v==="("){const v=add();if(!ts[p]||ts[p++].v!==")")throw new PLCError(line,"missing closing parenthesis");return v;}throw new PLCError(line,"invalid number");};
  const power=()=>{let v=primary();if(ts[p]&&ts[p].v==="^"){p++;const n=unary();if(v===0&&n<0)throw new PLCError(line,"zero cannot have a negative exponent");v=Math.pow(v,n);}return v;};
  const unary=()=>{if(ts[p]&&["-","+","NEG"].includes(ts[p].v)){const op=ts[p++].v;return(op==="-"||op==="NEG"?-1:1)*unary();}return power();};
  const mul=()=>{let v=unary();while(ts[p]&&["*","/","%"].includes(ts[p].v)){const op=ts[p++].v,n=unary();if((op==="/"||op==="%")&&n===0)throw new PLCError(line,op==="/"?"division by zero":"remainder by zero");v=op==="*"?v*n:op==="/"?v/n:v%n;}return v;};
  const add=()=>{let v=mul();while(ts[p]&&(ts[p].v==="+"||ts[p].v==="-")){const op=ts[p++].v,n=mul();v=op==="+"?v+n:v-n;}return v;};
  const v=add();if(p!==ts.length)throw new PLCError(line,"unexpected characters in expression");if(!Number.isFinite(v))throw new PLCError(line,"calculation produced an invalid number");return v;
 }
 function value(s,line){s=trim(s);const key=s.toUpperCase();if(Object.prototype.hasOwnProperty.call(logic,key))return logic[key];const r=refOf(s,line);return r?get(r,line):number(s,line);}
 async function choose(s,line){const parts=splitTop(s,"BUT?");if(parts.length===1)return value(s,line);if(parts.some(x=>!trim(x)))throw new PLCError(line,"BUT? has an empty outcome");const vals=parts.map(x=>value(x,line));emit("PLC choices:");vals.forEach((v,i)=>emit((i+1)+"^ "+v));while(true){const n=Number(await read("CHOOSE OUTCOME (1-"+vals.length+"): "));if(Number.isInteger(n)&&n>=1&&n<=vals.length){emit("Selected: "+vals[n-1]);return vals[n-1];}emit("Invalid selection. Enter a number from 1 to "+vals.length+".");}}
 function test(s,line){let d=0,hit=null;for(let i=0;i<s.length;i++){if(s[i]==="(")d++;else if(s[i]===")")d--;if(d)continue;const op=["?=?","!=",">=","<=",">","<"].find(x=>s.startsWith(x,i));if(op){hit={i,op};break;}}if(!hit){const v=value(s,line);if(typeof v==="string"){if(yes.has(v))return true;if(v==="FALSE"||v==="NO")return false;throw new PLCError(line,"condition is "+v+"; resolve it to TRUE or FALSE before using IF?");}return v!==0;}const a=value(s.slice(0,hit.i),line),b=value(s.slice(hit.i+hit.op.length),line),op=hit.op;if(op==="?=?"||op==="!="){const eq=typeof a===typeof b&&a===b;return op==="?=?"?eq:!eq;}if(typeof a!=="number"||typeof b!=="number")throw new PLCError(line,"ordered comparisons require numeric values");return op===">"?a>b:op==="<"?a<b:op===">="?a>=b:a<=b;}
 function print(s,line){const m=s.match(/^\?!"\"([\s\S]*)\"\"!\?$/);if(!m)throw new PLCError(line,"malformed print statement");let body=m[1],out="";for(let i=0;i<body.length;){if(/\s/.test(body[i])){out+=" ";i++;continue;}const n=body.slice(i).match(/^\d+/);if(!n)throw new PLCError(line,"print text must use alphabet numbers");const v=+n[0];if(v<1||v>26)throw new PLCError(line,"print character code must be between 1 and 26");out+=String.fromCharCode(64+v);i+=n[0].length;if(body[i]===","){i++;if(!/\d/.test(body[i]||""))throw new PLCError(line,"expected number after comma");}else if(i<body.length&&!/\s/.test(body[i]))throw new PLCError(line,"expected comma or space");}emit(out);}
 function closeBlock(lines,start,op,close,line){let depth=0;for(let i=start+1;i<lines.length;i++){if(lines[i].text.startsWith(op))depth++;else if(lines[i].text===close){if(!depth)return i;depth--;}}throw new PLCError(line,"missing "+close);}
 function ifBlock(lines,start,line){let depth=0,bs=[{kind:"if",cond:lines[start].text.slice(4),start:start+1,end:-1,line:line}];for(let i=start+1;i<lines.length;i++){const s=lines[i].text;if(s.startsWith("IF? ")){depth++;continue;}if(s==="THEN?"){if(!depth){bs[bs.length-1].end=i;return{branches:bs,close:i};}depth--;continue;}if(!depth&&(s.startsWith("ELSE IF? ")||s==="ELSE?")){bs[bs.length-1].end=i;bs.push({kind:s==="ELSE?"?"else":"elseif",cond:s.startsWith("ELSE IF? ")?s.slice(9):"",start:i+1,end:-1,line:lines[i].line});}}throw new PLCError(line,"IF? block is missing THEN? or is too complex");}
 async function execute(lines,begin,end,depth){if(depth>32)throw new PLCError(lines[begin]&&lines[begin].line||1,"maximum block nesting exceeded");for(let i=begin;i<end;i++){const s=lines[i].text,line=lines[i].line;if(!s||s.startsWith("//")||s==="!!START!!"||s==="!!END!!")continue;
  if(s.startsWith("?!")){print(s,line);continue;}
  let m=s.match(/^ARRAY\?\s*(\d+)\s*=\s*(\d+)$/);if(m){const id=+m[1],n=+m[2];if(id<1||id>255)throw new PLCError(line,"variable slot must be from 1 to 255");if(n<1||n>10000)throw new PLCError(line,"invalid array size");arrays.set(id,Array(n).fill(0));vars.delete(id);continue;}
  m=s.match(/^#\?(\d+)(?:\[(\d+)\])?=(.*)\?#$/);if(m){const r={id:+m[1],index:m[2]===undefined?null:+m[2]};if(r.id<1||r.id>255)throw new PLCError(line,"variable slot must be from 1 to 255");set(r,await choose(m[3],line),line);continue;}
  m=s.match(/^INPUT\?\s*(\d+)(?:\[(\d+)\])?$/);if(m){const r={id:+m[1],index:m[2]===undefined?null:+m[2]},raw=String(await read("INPUT NUMBER FOR VARIABLE "+m[1]+(m[2]?" ["+m[2]+"]":"")+": ")??"").trim();if(!/^[+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?$/i.test(raw)||!Number.isFinite(Number(raw)))throw new PLCError(line,"invalid number");set(r,Number(raw),line);continue;}
  m=s.match(/^OUT\?\s*(\d+)(?:\[(\d+)\])?$/);if(m){emit(String(get({id:+m[1],index:m[2]===undefined?null:+m[2]},line)));continue;}
  if(s.startsWith("IF? ")){const b=ifBlock(lines,i,line);for(const q of b.branches){if(q.kind==="else"||test(q.cond,q.line)){await execute(lines,q.start,q.end,depth+1);break;}}i=b.close;continue;}
  if(s==="ELSE?"||s.startsWith("ELSE IF?")||s==="THEN?")throw new PLCError(line,"unexpected conditional marker");
  if(s.startsWith("LOOP? ")){const t=s.slice(6).trim(),n=Number(t);if(!/^\d+$/.test(t)||!Number.isSafeInteger(n)||n<0||n>100000)throw new PLCError(line,"invalid loop count");const c=closeBlock(lines,i,"LOOP? ","?LOOP",line);for(let k=0;k<n;k++)await execute(lines,i+1,c,depth+1);i=c;continue;}
  if(s==="?LOOP")throw new PLCError(line,"unexpected ?LOOP");throw new PLCError(line,"unknown instruction");
 }}
 return{async run(source){output.length=0;const lines=String(source).replace(/\r/g,"").split("\n").map((text,i)=>({text:trim(text),line:i+1}));try{await execute(lines,0,lines.length,0);return{ok:true,output:output.slice()};}catch(e){const err=e instanceof PLCError?e:new PLCError(1,e.message||"runtime error");emit(err.format());return{ok:false,error:err,output:output.slice()};}},reset(){vars.clear();arrays.clear();output.length=0;},get variables(){return Object.fromEntries(vars);},get arrays(){return Object.fromEntries([...arrays].map(([k,v])=>[k,v.slice()]));}};
 }
 window.PLCRuntime={version:"0.3.0",createRuntime:createRuntime};
})();