// Verify the exact files Sunbird will download. Never rewrite a versioned
// release to fix a mismatch.
// Usage: node tools/verify-release.js <plugin> [release-dir [root-js [root-dll]]]
//        node tools/verify-release.js <plugin> --native-source-hash | --verify-native-source
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const crypto = require("node:crypto");
const {root, github, loadPlugin, assetUrl} = require("./plugin.js");

const versionPattern = /^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$/;
const digest = bytes => crypto.createHash("sha256").update(bytes).digest("hex");
function versionOf(script) {
  const declarations = [...script.matchAll(/^\/\/ @version (.+)\r?$/gm)];
  assert.equal(declarations.length, 1, "Expected one @version declaration");
  const version = declarations[0][1].trim();
  assert.match(version, versionPattern, "Invalid release version");
  return version;
}
function compareVersions(a, b) {
  assert.match(a, versionPattern);
  assert.match(b, versionPattern);
  const left = a.split(".").map(BigInt), right = b.split(".").map(BigInt);
  for (let i=0; i<3; i++) if (left[i] !== right[i]) return left[i] > right[i] ? 1 : -1;
  return 0;
}
// Text inputs to the versioned native engine. Normalize checkout line endings
// so the fingerprint is independent of Git's Windows checkout settings.
function nativeSourceHash(plugin, dir = plugin.dir) {
  const hash = crypto.createHash("sha256");
  for (const file of ["native/voice.c", ...plugin.libraries.map(library => `native/${library}.def`)]) {
    hash.update(file + "\0");
    hash.update(fs.readFileSync(path.join(dir,file),"utf8").replace(/\r\n/g,"\n"));
    hash.update("\0");
  }
  return hash.digest("hex");
}
function verifyNativeSource(plugin, dir = plugin.dir) {
  assert.equal(fs.readFileSync(path.join(dir,"native","source.sha256"),"utf8").trim(),nativeSourceHash(plugin,dir),"Native source has changed: run tools/build.ps1 -UpdateNative and commit the DLL and source fingerprint");
}
function verifyScript(plugin, script) {
  const version = versionOf(script);
  const hashes = [...script.matchAll(/const sha256 = "([a-f0-9]{64})";/g)];
  assert.equal(hashes.length, 1, "Expected one pinned DLL hash");
  const permissions = script.match(/^\/\/ @permissions (.+?)\r?$/m);
  assert.equal(permissions?.[1], plugin.permissions, "Missing or unexpected @permissions");
  assert.match(script, /^\/\/ @min-discord \d{4}-\d\d-\d\d\r?$/m, "Missing or invalid @min-discord");
  assert(!/__DLL_HASH__|__VERSION__/.test(script), "Unexpanded release template");
  assert(script.includes(`const version = "${version}";`), "Runtime version differs from metadata");
  const base = `${github}/releases/download/${plugin.name}-v`;
  assert(script.includes(`p.native.load("${base}" + version + "/${plugin.name}.dll", sha256)`), "Wrong native URL");
  return {version, hash: hashes[0][1]};
}
// external.json may also list the other plugins, as it does in a published release.
function verifyRelease(plugin, directory) {
  const {name} = plugin;
  const bytes = fs.readFileSync(path.join(directory, `${name}.js`));
  const script = bytes.toString("utf8");
  const {version, hash} = verifyScript(plugin, script);
  assert.equal(digest(fs.readFileSync(path.join(directory, `${name}.dll`))), hash, "DLL digest mismatch");
  const index = JSON.parse(fs.readFileSync(path.join(directory, "external.json"), "utf8"));
  assert(Array.isArray(index), "Expected an array in external.json");
  const entries = index.filter(entry => entry.name === name);
  assert.equal(entries.length, 1, `Expected ${name} once in external.json`);
  const [entry] = entries;
  assert.equal(entry.version, version);
  assert.equal(entry.url, assetUrl(name, version, `${name}.js`));
  assert.equal(entry.sha256, digest(bytes), "JS digest mismatch");
  assert.equal(entry.warning, plugin.warning);
  for (const key of ["description", "platform"]) {
    assert.equal(entry[key], script.match(new RegExp(`^// @${key} (.+)$`, "m"))[1].trim());
  }
  return {version, hash, script, entry};
}
if (require.main === module) {
  const [name, directory, installCopy, nativeCopy] = process.argv.slice(2);
  const plugin = loadPlugin(name);
  if (directory === "--native-source-hash") {
    console.log(nativeSourceHash(plugin));
    process.exit(0);
  }
  if (directory === "--verify-native-source") {
    verifyNativeSource(plugin);
    console.log("OK: native source fingerprint");
    process.exit(0);
  }
  const dist = directory || path.join(root, "build", name, "release");
  const release = verifyRelease(plugin, dist);
  if (installCopy) assert(fs.readFileSync(installCopy).equals(fs.readFileSync(path.join(dist,`${name}.js`))), "Root install script must match the released JS byte for byte");
  if (nativeCopy) assert(fs.readFileSync(nativeCopy).equals(fs.readFileSync(path.join(dist,`${name}.dll`))), "Repository DLL must match the released DLL byte for byte");
  console.log(`OK: ${name} ${release.version}, release metadata and both SHA-256 digests verified`);
}
module.exports = {verifyRelease, verifyScript, versionOf, compareVersions, nativeSourceHash, verifyNativeSource};
