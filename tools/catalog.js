// Put a verified release in the catalog that Sunbird reads.
// Usage: node tools/catalog.js <plugin> <release-dir>
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const {root, loadPlugin} = require("./plugin.js");
const {verifyRelease, compareVersions} = require("./verify-release.js");

function updateCatalog(catalog, entry) {
  assert(Array.isArray(catalog), "Expected an array in external.json");
  const found = catalog.filter(item => item.name === entry.name);
  assert(found.length <= 1, `${entry.name} is listed twice`);
  if (!found.length) return [...catalog, entry];
  const order = compareVersions(entry.version, found[0].version);
  assert(order >= 0, `The catalog already lists a newer ${entry.name} (${found[0].version})`);
  if (!order) assert.equal(entry.sha256, found[0].sha256, `${entry.name} ${entry.version} is already listed with a different file`);
  return catalog.map(item => item === found[0] ? entry : item);
}
if (require.main === module) {
  const [name, directory] = process.argv.slice(2);
  assert(name && directory, "Usage: catalog.js <plugin> <release-dir>");
  const {entry} = verifyRelease(loadPlugin(name), directory);
  const file = path.join(root, "external.json");
  const updated = updateCatalog(JSON.parse(fs.readFileSync(file, "utf8")), entry);
  fs.writeFileSync(file, JSON.stringify(updated, null, 2) + "\n");
  console.log(`OK: the catalog lists ${name} ${entry.version}`);
}
module.exports = {updateCatalog};
