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
  assert(fs.readFileSync(path.join(__dirname,"ToggleKrisp.js")).equals(fs.readFileSync(path.join(dist,"ToggleKrisp.js"))), "Release JS must exactly match root JS");
  assert(fs.readFileSync(path.join(__dirname,"native/ToggleKrisp.dll")).equals(fs.readFileSync(path.join(dist,"ToggleKrisp.dll"))), "Release DLL must exactly match repository DLL");
  verifyNativeSource();
  // Keep the existing policy guard separate from the behavioral tests.
  assert(!/showFloatingPanel|addMenuAction|phoenix\.fetch|https?:\/\/127\.|require\(|oauth2|discord-ipc|SET_USER_VOICE_SETTINGS/i.test(script));
});

function checkImage(file,kind,stamp,size) {
  const image=fs.readFileSync(file);
  const u32=n=>image.readUInt32LE(n);
  const pe=u32(60);
  assert.equal(u32(pe+8),stamp);
  assert.equal(u32(pe+80),size);
  function offset(rva) {
    const start=pe+24+image.readUInt16LE(pe+20);
    for(let i=0;i<image.readUInt16LE(pe+6);++i) {
      const row=start+i*40, diff=rva-u32(row+12);
      if(diff>=0 && diff<u32(row+16)) return u32(row+20)+diff;
    }
    throw Error("Invalid section");
  }
  function verifySites(name,count) {
    const specs=fs.readFileSync(path.join(__dirname,"native/voice.c"),"utf8").split("Site "+name+"[] = {")[1].split("};")[0];
    const sites=Array.from(specs.matchAll(/\{(0x[a-f0-9]+), (\d+), (0x[a-f0-9]+)\}/g),m=>m.slice(1).map(Number));
    assert.equal(sites.length,count);
    for (const [rva,n,expected] of sites) {
    let h=2166136261;
    const pos=offset(rva);
    for(const b of image.subarray(pos,pos+n)) h=Math.imul(h^b,16777619)>>>0;
      assert.equal(h,expected,"signature "+rva.toString(16));
    }
    return sites;
  }
  verifySites(kind,9);
  const base=Number(image.readBigUInt64LE(pe+48));
  assert.equal(Number(image.readBigUInt64LE(offset(0x13680e90)))-base,0x57f7340);
}
const file=args[0] || path.join(process.env.USERPROFILE || ".", "AppData/Local/DiscordPhoenix/app/Discord.exe");
test("Phoenix switch and update signatures",{skip:!args[0] && !fs.existsSync(file)},()=>checkImage(file,"desktop",1928212024,535044096));
