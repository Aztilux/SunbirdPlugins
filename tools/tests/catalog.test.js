const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const {updateCatalog} = require("../catalog");
const {root, listPlugins} = require("../plugin");

const entry = (name, version, sha256 = "a".repeat(64)) => ({name, version, sha256});
const catalog = [entry("One", "1.0.0"), entry("Two", "2.0.0")];

test("a release replaces only its own catalog entry and keeps the order", () => {
  const next = entry("One", "1.0.10", "b".repeat(64));
  assert.deepEqual(updateCatalog(catalog, next), [next, catalog[1]]);
  assert.equal(catalog[0].version, "1.0.0");
});
test("a new plugin is added to the catalog", () => {
  const next = entry("Three", "0.1.0");
  assert.deepEqual(updateCatalog(catalog, next), [...catalog, next]);
});
test("adding the same release twice changes nothing", () => {
  assert.deepEqual(updateCatalog(catalog, catalog[1]), catalog);
});
test("the catalog rejects downgrades, replaced files and duplicates", () => {
  assert.throws(() => updateCatalog(catalog, entry("Two", "1.9.9")), /newer Two/);
  assert.throws(() => updateCatalog(catalog, entry("Two", "2.0.0", "c".repeat(64))), /different file/);
  assert.throws(() => updateCatalog([...catalog, catalog[0]], entry("One", "3.0.0")), /listed twice/);
  assert.throws(() => updateCatalog({}, entry("One", "3.0.0")), /array/);
});
test("the committed catalog lists every plugin at most once", () => {
  const names = JSON.parse(fs.readFileSync(path.join(root, "external.json"), "utf8")).map(item => item.name);
  assert.equal(new Set(names).size, names.length);
  for (const name of names) assert(listPlugins().includes(name), `Unknown plugin ${name}`);
});
