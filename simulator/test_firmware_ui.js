"use strict";
// Real native C application + real portable HMI renderer. No browser UI fixtures.
const { spawn } = require("child_process");
const assert = require("assert/strict");
const path = require("path");
const fs = require("fs");
const vm = require("vm");
const child = spawn(path.join(__dirname, "build", "arcton_sim.exe"), ["--interactive"],
  { windowsHide: true, stdio: ["pipe", "pipe", "inherit"] });
let buffer = "", queued = [], waiting = [];
child.stdout.setEncoding("utf8");
child.stdout.on("data", chunk => {
  buffer += chunk;
  let end;
  while ((end = buffer.indexOf("\n")) >= 0) {
    const item = JSON.parse(buffer.slice(0, end));buffer = buffer.slice(end + 1);
    if (waiting.length) waiting.shift()(item); else queued.push(item);
  }
});
function next() { return queued.length ? Promise.resolve(queued.shift()) : new Promise(resolve => waiting.push(resolve)); }
function frame(s) {
  assert.equal(s.frame_format, "rgb565-rle");assert.equal(s.frame_width, 240);assert.equal(s.frame_height, 320);
  assert.equal(s.frame.length % 2, 0);let count=0;
  for(let i=0;i<s.frame.length;i+=2) {
    assert(Number.isInteger(s.frame[i]) && s.frame[i]>0);
    assert(Number.isInteger(s.frame[i+1]) && s.frame[i+1]>=0 && s.frame[i+1]<=65535);
    count+=s.frame[i];
  }
  assert.equal(count,76800);return s;
}
async function step(ms=50,buttons=0,power=1,sensor=1,driver=1,compressor=1,enable=1,access=0) {
  child.stdin.write(`STEP ${ms} 0.5 ${compressor} ${enable} ${sensor} ${driver} ${power} ${buttons} ${access}\n`);
  return frame(await next());
}
async function tap(bit, access=0, compressor=1, enable=1) { const s=await step(50,bit,1,1,1,compressor,enable,access);await step(50,0,1,1,1,compressor,enable,access);return s; }
async function reset() { child.stdin.write("RESET\n");return frame(await next()); }
const timeout=setTimeout(()=>{console.error("FAIL: UI test timed out");child.kill();process.exitCode=1;},30000);
(async()=>{
  const html=fs.readFileSync(path.join(__dirname,"dashboard.html"),"utf8");
  new vm.Script(html.match(/<script>([\s\S]*?)<\/script>/)[1]);
  assert(!html.includes("hmiPage"),"Browser must not contain substitute HMI templates");
  let s=frame(await next());assert.equal(s.screen,0);
  s=await step(10,2);assert.equal(s.screen,0,"Sub-debounce press must not navigate");
  await step();
  const frames=new Set();
  for(let page=1;page<=11;page++) {s=await tap(2);assert.equal(s.screen,page%11);frames.add(JSON.stringify(s.frame));}
  assert.equal(frames.size,11,"All firmware page frames must differ");
  assert.equal((await tap(1)).screen,10,"UP wraps to service page");
  assert.equal((await tap(8)).screen,0,"BACK returns home");
  assert.equal((await tap(4)).screen,1,"Current firmware OK advances a page");
  s=await step(1000,2);assert.notEqual(s.screen,2,"Held DOWN must repeat");await step();
  /* Target-SH edit is real firmware state: installer-authenticated, range-limited,
     explicit cancel/save and persistent only while machine is stopped. */
  await reset();for(let i=0;i<15;i++)s=await step(5000);
  for(let i=0;i<7;i++)s=await tap(2,1);assert.equal(s.screen,7);
  s=await tap(4,1);assert.equal(s.hmi_editing,true);
  s=await tap(2,1);const runTarget=s.target_k;s=await tap(4,1);
  assert.equal(s.target_k,runTarget,"RUN-state config write must be rejected");
  await step(100,0,1,1,1,0,0,0,1);for(let i=0;i<3;i++)s=await step(100,0,1,1,1,0,0,0,1);
  assert(["STANDBY","WAIT_ENABLE"].includes(s.state),"Machine must reach an editable stopped state");
  // WAIT_ENABLE can precede completion of the controlled stop move.
  for(let i=0;i<40 && s.estimated_steps!==0;i++)s=await step(100,0,1,1,1,0,0,1);
  assert.equal(s.estimated_steps,0);
  s=await tap(4,1,0,0);assert.equal(s.hmi_editing,true);s=await tap(1,1,0,0);
  s=await tap(4,1,0,0);assert.equal(s.hmi_editing,false);
  for(let i=0;i<40 && Math.abs(s.target_k-(runTarget+0.1))>=0.001;i++)s=await step(50,0,1,1,1,0,0,1);
  assert(Math.abs(s.target_k-(runTarget+0.1))<0.001,"stopped installer edit must save target SH asynchronously");
  s=await tap(4,1,0,0);assert.equal(s.hmi_editing,true);s=await tap(8,1,0,0);assert.equal(s.hmi_editing,false,"BACK cancels an in-progress edit");
  await reset();for(let i=0;i<15;i++)s=await step(5000);
  assert.equal(s.state,"NORMAL");assert.equal(s.referenced,true);
  child.stdin.write("EXPORT\n");
  const {rows}=await next();
  assert(rows.some(row=>row.includes(",trend,")) && rows.some(row=>row.includes(",event,")));
  assert(rows.every(row=>row.split(",").length===15));
  await step(500,0,1,1,1,0,0,2);
  for(let i=0;i<9;i++)s=await tap(2,2,0,0);
  s=await tap(4,2,0,0);assert.equal(s.menu,1);
  for(let i=1;i<=11;i++){s=await tap(2,2,0,0);assert.equal(s.selection,i%11);}
  for(let i=0;i<3;i++)s=await tap(2,1,0,0);
  s=await tap(4,1,0,0);assert.equal(s.hmi_editing,false);
  const kp=s.setting;
  await tap(4,2,0,0);await tap(1,2,0,0);await tap(4,2,0,0);
  s=await step(500,0,1,1,1,0,0,2);assert.equal(s.setting,kp+1);
  await step(5000);
  s=await step(1000,0,0);assert.deepEqual(s.frame,[76800,0]);assert.equal(s.motor_enabled,false);
  s=await step(5000,0,0);assert.equal(s.physical_steps,0);assert.equal(s.backup,true);
  s=await step(10);assert.equal(s.referenced,false,"Power restore must invalidate old reference");
  for(let i=0;i<15;i++)s=await step(5000);
  assert.equal(s.referenced,true);assert.equal(s.state,"NORMAL");
  s=await step(2000,0,1,0);assert.equal(s.state,"FAULT");
  await reset();for(let i=0;i<15;i++)s=await step(5000);
  s=await step(1000,0,1,1,0);assert.equal(s.state,"EMERGENCY");assert.equal(s.referenced,false);
  console.log("PASS: dashboard syntax, actual RGB565 frames, all 11 pages, debounce, four buttons, installer-gated Target-SH edit/save/cancel, hold repeat, power blanking, backup closure, re-homing, sensor and driver faults");
})().catch(e=>{console.error(e);process.exitCode=1;}).finally(()=>{clearTimeout(timeout);child.kill();});
