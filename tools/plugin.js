// Every top-level folder with a plugin.json is a plugin. The folder, the JS,
// the DLL and the name Sunbird shows are the same, including case.
// Usage: node tools/plugin.js --list
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");

const root = path.join(__dirname, "..");
const repo = "Aztilux/SunbirdPlugins";
const github = `https://github.com/${repo}`;

function listPlugins() {
  return fs.readdirSync(root, {withFileTypes: true})
    .filter(entry => entry.isDirectory() && fs.existsSync(path.join(root, entry.name, "plugin.json")))
    .map(entry => entry.name).sort();
}
function loadPlugin(name) {
  assert(listPlugins().includes(name), `Unknown plugin ${name}. Expected one of: ${listPlugins().join(", ")}`);
  const dir = path.join(root, name);
  return {
    ...JSON.parse(fs.readFileSync(path.join(dir, "plugin.json"), "utf8")),
    name, dir,
    script: path.join(dir, `${name}.js`),
    dll: path.join(dir, "native", `${name}.dll`)
  };
}
const tagOf = (name, version) => `${name}-v${version}`;
const assetUrl = (name, version, file) => `${github}/releases/download/${tagOf(name, version)}/${file}`;

if (require.main === module) {
  assert.equal(process.argv[2], "--list", "Usage: plugin.js --list");
  console.log(JSON.stringify(listPlugins()));
}
module.exports = {root, repo, github, listPlugins, loadPlugin, tagOf, assetUrl};
