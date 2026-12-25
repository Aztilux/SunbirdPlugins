// @description Toggle Krisp with a global key or a button next to Mute.
// @version 0.1.0
// @author Aztilux
// @platform windows-x86_64
// @permissions native global-shortcuts
"use strict";

(() => {
  const p = phoenix, ui = p.ui;
  const version = "0.1.0";
  const sha256 = "68c60620c08c2dc4831a6801e9a0ca6b4a06ed3401d5f33abfdcdc963c548ff5";
  let library, remove, closed = false, busy = false, recording = false, generation = 0;
  let problem = "Starting Krisp control.";
  const options = p.settings.define({
    bind: {type: "button", title: "Record shortcut", description: "Press one key, such as F8. Escape cancels. Other apps still receive the key.", onPress: record},
    show: {type: "button", title: "Show shortcut", onPress() { notify(label()); }},
    clear: {type: "button", title: "Remove shortcut", onPress() { bind(null); }},
    button: {type: "switch", title: "Show button next to Mute", default: true, onChange: draw},
    toggle: {type: "button", title: "Toggle Krisp", onPress: toggle}
  });
  let button;
  function notify(message) { if (!closed) ui.toast("ToggleKrisp | " + message); }
  function label() {
    const s = p.storage.get("shortcut");
    return s ? [s.ctrl && "Ctrl", s.alt && "Alt", s.shift && "Shift", s.key.toUpperCase()].filter(Boolean).join(" + ") : "No shortcut assigned.";
  }
  function draw(show) {
    button?.();
    button = show ? ui.addAccountButton?.({
      label: "Toggle Krisp",
      icon: '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M2 9h2v6H2zM6 5h2v14H6zM10 2h2v20h-2zM14 6h2v12h-2zM18 9h2v6h-2z"/></svg>',
      onPress: toggle
    }) : undefined;
  }
  function bind(shortcut, save = true) {
    try {
      const next = shortcut ? ui.addGlobalShortcut({...shortcut, run: toggle}) : undefined;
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
  async function toggle() {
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
      if (state === "?") call("-");
      if (state === "1" || state === "0") notify(state === "1" ? "Krisp on requested." : "Krisp off requested.");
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
    draw(options.button);
    try {
      const id = await p.native.load("https://github.com/Aztilux/ToggleKrisp/releases/download/v" + version + "/ToggleKrisp.dll", sha256);
      if (closed) return;
      library = id;
    } catch (e) {
      problem = /init returned 2/.test(String(e)) ? "Unsupported Phoenix version." : "Check the ToggleKrisp DLL and native code permission.";
      notify(problem);
      return;
    }
    bind(p.storage.get("shortcut"), false);
  }
  init();
})();
