const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const js = fs.readFileSync(path.join(__dirname, "../ToggleKrisp.js"), "utf8");

async function host(saved, fail) {
  const h = {messages: [], keys: new Set(), calls: [], next: {key:"f8"}, result:"1"};
  const storage = new Map(saved ? [["shortcut", saved]] : []);
  const phoenix = {
    storage, settings: {define(schema) { h.settings=schema; return {button:true}; }},
    onUnload(fn) { h.unload=fn; }, onAccountSwitch(fn) { h.switch=fn; },
    sleep: async () => {},
    ui: {
      toast(message) { h.messages.push(message); },
      addAccountButton(b) { h.button=b.onPress; return () => { h.button=null; }; },
      addGlobalShortcut(s) { h.keys.add(s); return () => h.keys.delete(s); },
      recordShortcut: async () => h.next
    },
    native: {
      async load() { if (fail) throw Error(fail); return 0; },
      call(id,name,arg) {
        assert.equal(id,0);
        assert.equal(name,"krisp");
        h.calls.push(arg);
        return arg==="t" ? "?" : h.result;
      }
    }
  };
  vm.runInNewContext(js, {phoenix});
  await new Promise(resolve => setImmediate(resolve));
  return {...{storage}, h};
}
test("single key, cancel, replace and remove",async () => {
  const {h,storage}=await host();
  assert.equal(h.keys.size,0);
  await h.settings.bind.onPress();
  const [key]=h.keys;
  assert.equal(key.key,"f8");
  assert.equal(storage.get("shortcut").key,"f8");
  await key.run();
  assert.deepEqual(h.calls,["t","?"]);
  h.next=null;
  await h.settings.bind.onPress();
  assert(h.keys.has(key));
  h.next={key:"f9"};
  await h.settings.bind.onPress();
  assert(!h.keys.has(key));
  assert.equal(h.keys.size,1);
  h.settings.clear.onPress();
  assert.equal(h.keys.size,0);
  assert(!storage.has("shortcut"));
});
test("saved key works with the button hidden and is released on unload",async () => {
  const {h}=await host({key:"f8"});
  h.settings.button.onChange(false);
  assert.equal(h.button,null);
  h.result="0";
  await [...h.keys][0].run();
  assert.match(h.messages.pop(),/off/);
  h.unload();
  assert.equal(h.keys.size,0);
});
test("overlapping inputs send one request and a locked profile is reported",async () => {
  const {h}=await host();
  h.result="d";
  await Promise.all([h.button(),h.button()]);
  assert.deepEqual(h.calls,["t","?"]);
  assert.match(h.messages.pop(),/locked/);
});
test("expired and cancelled requests cannot report success",async () => {
  const {h}=await host();
  h.result="?";
  await h.button();
  assert.equal(h.calls.at(-1),"-");
  assert.match(h.messages.pop(),/unavailable/);
  const pending=h.button();
  h.switch();
  await pending;
  assert.equal(h.messages.length,0);
});
test("an unsupported client never invokes the native command",async () => {
  const {h}=await host({key:"f8"},"init returned 2");
  await h.button();
  assert.match(h.messages.pop(),/Unsupported/);
  assert.equal(h.calls.length,0);
  assert.equal(h.keys.size,0);
});
