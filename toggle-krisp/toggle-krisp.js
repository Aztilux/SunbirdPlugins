// @description Toggle Krisp with a global key.
// @version 0.3.1
// @author Aztilux
// @platform windows-x86_64
// @min-discord 2026-12-17
// @permissions native global-shortcuts
"use strict";

(() => {
  const p = phoenix, ui = p.ui;
  const version = "0.3.1";
  const sha256 = "3106414c43f8cdd8b36669e68621b7c8d66ee1a0aa23e2e93c33b329bce144ee";
  let library, remove, closed = false, busy = false, recording = false, generation = 0;
  let problem = "Starting Krisp control.";
  const options = p.settings.define({
    bind: {type: "button", title: "Record shortcut", description: "Press one key, such as F8. Escape cancels. Other apps still receive the key.", onPress: record},
    show: {type: "button", title: "Show shortcut", onPress() { notify(label()); }},
    clear: {type: "button", title: "Remove shortcut", onPress() { bind(null); }},
    sound: {type: "switch", title: "Play a sound when Krisp changes", default: true},
    toggle: {type: "button", title: "Toggle Krisp", onPress: () => toggle(true)}
  });
  function notify(message) { if (!closed) ui.toast("toggle-krisp | " + message); }
  function label() {
    const s = p.storage.get("shortcut");
    return s ? [s.ctrl && "Ctrl", s.alt && "Alt", s.shift && "Shift", s.key.toUpperCase()].filter(Boolean).join(" + ") : "No shortcut assigned.";
  }
  function bind(shortcut, save = true) {
    try {
      const next = shortcut ? ui.addGlobalShortcut({...shortcut, run: () => toggle(false)}) : undefined;
      remove?.();
      remove = next;
      if (!save) return;
      if (shortcut) p.storage.set("shortcut", shortcut);
      else p.storage.delete("shortcut");
      notify(label());
    } catch { notify("Could not register the shortcut. Check global shortcut permission."); }
  }
  async function record() {
    if (recording) return;
    recording = true;
    try {
      const shortcut = await ui.recordShortcut();
      if (shortcut && !closed) bind(shortcut);
    } catch { notify("Allow global shortcuts in Sunbird to record a key."); }
    finally { recording = false; }
  }
  function call(command) { return p.native.call(library, "krisp", command); }
  // The shortcut only reports problems; the settings button also confirms changes.
  async function toggle(announce) {
    if (closed || busy || recording) return;
    if (library === undefined) return notify(problem);
    const current = generation;
    busy = true;
    try {
      let state = call("t");
      for (let i=0; state === "?" && i<32; i++) {
        await p.sleep(40);
        if (closed || generation !== current) return;
        state = call("?");
      }
      // Wait up to three seconds for Phoenix to apply the requested state.
      // "r" only schedules a read on the UI thread.
      for (let i=0; (state === "+" || state === "-") && i<30; i++) {
        call("r");
        await p.sleep(100);
        if (closed || generation !== current) return;
        state = call("?");
      }
      const unconfirmed = state === "+" || state === "-";
      if (unconfirmed || state === "?") call("-");
      if (state === "1" || state === "0") {
        if (announce) notify(state === "1" ? "Krisp on." : "Krisp off.");
        if (options.sound) call(state === "1" ? "s" : "e");
      } else if (unconfirmed) notify("Could not confirm the change. Check Krisp in Discord.");
      else if (state === "d") notify("Krisp is locked. Check your input profile and system noise suppression.");
      else notify("Voice controls unavailable. Open Discord and try again.");
    } catch { notify("Could not toggle Krisp."); }
    finally { busy = false; }
  }
  function cancel() {
    generation++;
    if (library !== undefined) call("-");
  }
  p.onAccountSwitch?.(cancel);
  p.onUnload(() => {
    closed = true;
    remove?.();
    cancel();
  });
  async function init() {
    try {
      const id = await p.native.load("https://github.com/Aztilux/SunbirdPlugins/releases/download/toggle-krisp-v" + version + "/toggle-krisp.dll", sha256);
      if (closed) return;
      library = id;
    } catch (e) {
      problem = /init returned 2/.test(String(e)) ? "This Discord build is not supported. Update Discord and toggle-krisp, then restart." : "Check the toggle-krisp DLL and native code permission.";
      notify(problem);
      return;
    }
    bind(p.storage.get("shortcut"), false);
  }
  init();
})();
