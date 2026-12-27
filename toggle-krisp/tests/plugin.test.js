const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const js = fs.readFileSync(path.join(__dirname, "../toggle-krisp.js"), "utf8");

async function host(saved, fail) {
  const h = {messages: [], keys: new Set(), calls: [], next: {key:"f8"}, result:"1"};
  const storage = new Map(saved ? [["shortcut", saved]] : []);
  const phoenix = {
    storage, settings: {define(schema) { h.settings=schema; return h.options={sound:schema.sound.default}; }},
    onUnload(fn) { h.unload=fn; }, onAccountSwitch(fn) { h.switch=fn; },
    sleep: async () => {},
    ui: {
      toast(message) { h.messages.push(message); },
      addGlobalShortcut(s) { h.keys.add(s); return () => h.keys.delete(s); },
      recordShortcut: async () => h.next
    },
    native: {
      async load() { if (fail) throw Error(fail); return 0; },
      call(id,name,arg) {
        assert.equal(id,0);
        assert.equal(name,"krisp");
        h.calls.push(arg);
        if (arg==="?" && h.sequence?.length) return h.sequence.shift();
        return arg==="t" ? "?" : h.result;
      }
    }
  };
  vm.runInNewContext(js, {phoenix});
  await new Promise(resolve => setImmediate(resolve));
  return {storage, h};
}
test("single key, cancel, replace and remove",async () => {
  const {h,storage}=await host();
  assert.equal(h.keys.size,0);
  await h.settings.bind.onPress();
  const [key]=h.keys;
  assert.equal(key.key,"f8");
  assert.equal(storage.get("shortcut").key,"f8");
  await key.run();
  assert.deepEqual(h.calls,["t","?","s"]);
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
test("saved key plays the falling cue and is released on unload",async () => {
  const {h}=await host({key:"f8"});
  h.result="0";
  await [...h.keys][0].run();
  assert.equal(h.messages.length,0);
  assert.deepEqual(h.calls,["t","?","e"]);
  h.unload();
  assert.equal(h.keys.size,0);
});
test("overlapping inputs send one request and a locked profile is reported",async () => {
  const {h}=await host();
  h.result="d";
  await Promise.all([h.settings.toggle.onPress(),h.settings.toggle.onPress()]);
  assert.deepEqual(h.calls,["t","?"]);
  assert.match(h.messages.pop(),/locked/);
});
test("expired and cancelled requests cannot report success",async () => {
  const {h}=await host();
  h.result="?";
  await h.settings.toggle.onPress();
  assert.equal(h.calls.at(-1),"-");
  assert.match(h.messages.pop(),/unavailable/);
  const pending=h.settings.toggle.onPress();
  h.switch();
  await pending;
  assert.equal(h.messages.length,0);
});
test("an unsupported client never invokes the native command",async () => {
  const {h}=await host({key:"f8"},"init returned 2");
  await h.settings.toggle.onPress();
  assert.match(h.messages.pop(),/This Discord build is not supported/);
  assert.equal(h.calls.length,0);
  assert.equal(h.keys.size,0);
});

test("disabled sounds and unconfirmed changes are silent",async () => {
  const {h}=await host();
  h.options.sound=false;
  await h.settings.toggle.onPress();
  h.options.sound=true;
  h.result="+";
  await h.settings.toggle.onPress();
  assert.equal(h.calls.at(-1),"-");
  assert(!h.calls.includes("s") && !h.calls.includes("e"));
  assert.match(h.messages.pop(),/confirm/);
});

test("delayed activation presses once and plays the rising cue only after confirmation",async () => {
  const {h}=await host({key:"f8"});
  h.sequence=["+","+","1"];
  await [...h.keys][0].run();
  assert.deepEqual(h.calls,["t","?","r","?","r","?","s"]);
  assert.equal(h.messages.length,0);
});

test("the settings button confirms the change and the shortcut only reports problems",async () => {
  const {h}=await host({key:"f8"});
  await h.settings.toggle.onPress();
  assert.match(h.messages.pop(),/Krisp on/);
  h.result="0";
  await h.settings.toggle.onPress();
  assert.match(h.messages.pop(),/Krisp off/);
  const [key]=h.keys;
  await key.run();
  assert.equal(h.messages.length,0);
  h.result="d";
  await key.run();
  assert.match(h.messages.pop(),/locked/);
});
