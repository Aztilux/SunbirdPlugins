// Run via build.ps1/package.ps1 or node test.js [path to Discord.exe].
// Fast, artifact-independent tests: node --test tests/plugin.test.js tests/release.test.js
const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const {verifyRelease, verifyNativeSource} = require("./verify-release.js");

require("./tests/plugin.test.js");
require("./tests/release.test.js");

const args = process.argv.slice(2);
const dist = args[0] === "--release-dir" ? path.resolve(args.splice(0, 2)[1]) : path.join(__dirname, "build", "release");

test("generated release matches the repository JS and pinned DLL byte for byte", () => {
  const {script} = verifyRelease(dist);
  assert(fs.readFileSync(path.join(__dirname,"focusVC.js")).equals(fs.readFileSync(path.join(dist,"focusVC.js"))), "Release JS must exactly match root JS");
  assert(fs.readFileSync(path.join(__dirname,"native/focusVC.dll")).equals(fs.readFileSync(path.join(dist,"focusVC.dll"))), "Release DLL must exactly match repository DLL");
  verifyNativeSource();
  // Keep the existing policy guard separate from the behavioral tests.
  assert(!/showFloatingPanel|addMenuAction|addAccountButton|phoenix\.fetch|https?:\/\/127\.|require\(|oauth2|discord-ipc|SET_USER_VOICE_SETTINGS/i.test(script));
});

// The signatures of one table in native/voice.c, as {name, bytes, anchor}.
// A null byte is relocated and can hold anything.
function signatures(table) {
  const source=fs.readFileSync(path.join(__dirname,"native/voice.c"),"utf8").replace(/\r\n/g,"\n");
  const text=source.split("static Site "+table+"[]={")[1].split("\n};")[0];
  return Array.from(text.matchAll(/\[(\w+)\]=\{((?:\s*"[^"]*")+),0\}/g),([,name,strings])=>{
    const tokens=Array.from(strings.matchAll(/"([^"]*)"/g),m=>m[1]).join("").trim().split(/\s+/);
    return {name, anchor:tokens.findIndex(x=>x[0]===">"), bytes:tokens.map(x=>x==="?" ? null : parseInt(x.replace(">",""),16))};
  });
}
function checkImage(file,table,count) {
  const image=fs.readFileSync(file);
  const u32=n=>image.readUInt32LE(n);
  const pe=u32(60);
  assert.equal(image.readUInt16LE(pe+4),0x8664);
  assert.equal(image.readUInt16LE(pe+24),0x20b);
  const start=pe+24+image.readUInt16LE(pe+20), code=[];
  for(let i=0;i<image.readUInt16LE(pe+6);++i) {
    const row=start+i*40;
    if(u32(row+36)&0x20000000) code.push(image.subarray(u32(row+20),u32(row+20)+Math.min(u32(row+8),u32(row+16))));
  }
  const sites=signatures(table);
  assert.equal(sites.length,count);
  for (const {name,anchor,bytes} of sites) {
    const needle=Buffer.from(bytes.slice(anchor,anchor+4));
    let found=0;
    for (const section of code)
      for (let at=section.indexOf(needle);at>=0;at=section.indexOf(needle,at+1))
        if (at>=anchor && bytes.every((b,i)=>b===null || section[at-anchor+i]===b)) found++;
    assert.equal(found,1,name+" must match exactly once in "+path.basename(file));
  }
  console.log("OK: "+path.basename(file)+" has all "+count+" native signatures");
}
const file = args[0] || path.join(process.env.USERPROFILE || ".", "AppData/Local/DiscordPhoenix/app/Discord.exe");
test("optional Phoenix executable and media DLL signatures", {skip: !args[0] && !fs.existsSync(file) ? "No local Phoenix build" : false}, () => {
  assert(fs.existsSync(file), "Discord executable not found");
  checkImage(file, "desktop", 13);
  checkImage(path.join(path.dirname(file), "discord_media_core.dll"), "media", 4);
});
