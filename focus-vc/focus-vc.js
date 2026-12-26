// @description Open a profile from the voice list to lower other voices. Close it to restore their volume.
// @version 0.4.0
// @author Aztilux
// @platform windows-x86_64
// @min-discord 2026-12-17
// @permissions native
"use strict";

(() => {
  const p = phoenix, ui = p.ui;
  const version = "0.4.0";
  const sha256 = "bc2976743a422b3de5be9d0a882de93ed790a980dad903d0dbdeb40fa7c5a5d9";
  let library, closed = false, active = "", problem = "Starting the audio engine.";
  let nativeDenied = false, dismissWarning;
  const options = p.settings.define({
    percent: {
      type: "slider", title: "Other voices (%)", default: 20, min: 0, max: 90, step: 5,
      description: "Percentage of each person’s usual volume while focused. Set to 0 to hear only the selected person.",
      onChange(value) { if (library !== undefined) setPercent(value); }
    },
    sound: { type: "switch", title: "Play a sound when focus starts or ends", default: true },
    restore: { type: "button", title: "Restore volumes (Ctrl + Alt + F)", onPress: restore },
    check: { type: "button", title: "Check audio", onPress: check }
  });

  // Sunbird's update also invalidates the member/profile views. Register
  // an empty decoration solely for that redraw; the SVG is drawn natively
  // in the voice row and must never appear in the profile.
  const decoration = ui.addMemberDecoration?.({render() { return null; }});
  function notify(message) { if (!closed) ui.toast("focus-vc | " + message); }
  function showProblem() {
    if (closed) return;
    if (nativeDenied && typeof ui.notify === "function") {
      dismissWarning?.();
      dismissWarning = ui.notify({title: "Native code required", body: problem, durationMs: 0});
    } else notify(problem);
  }
  function permissionProblem() {
    nativeDenied = true;
    problem = "focus-vc is inactive. Allow native code for focus-vc in Sunbird to enable voice focus.";
    showProblem();
  }
  function call(command) { return p.native.call(library, "focus", command); }
  function sync(command) {
    const raw = call(command);
    if (typeof raw !== "string" || !/^\d*,[0135],\d+,\d+,\d+,\d+,\d+$/.test(raw)) throw Error("Invalid audio engine response");
    const [id, status, count, profiles, closes, clicks, cards] = raw.split(",");
    if (status === "3" || status === "5") throw Error("init returned " + status);
    if (active !== id) {
      const old = active;
      active = id;
      // An unchanged empty per-user decoration may not invalidate any view.
      // Force one refresh per transition; the native icon is already set.
      decoration?.update?.();
      if (id) {
        if (options.sound) call("s");
      } else if (old && options.sound) call("e");
    }
    return {status, count, profiles, closes, clicks, cards};
  }
  function setPercent(value) { sync(String(Math.round(value))); }
  // Unlike sync, does not play a cue. The library also restores volumes when it unloads.
  function release() {
    if (library === undefined) return;
    try { call("-"); } catch { /* The engine may already be broken. */ }
  }
  function restore() {
    if (library !== undefined) sync("-");
  }
  function check() {
    if (library === undefined) return showProblem();
    const {status, count, profiles, closes, clicks, cards} = sync("?");
    notify((status === "0" ? "Waiting for the audio engine" : "Audio engine ready") +
      " | Voices " + count + " | Voice clicks " + clicks + " | Voice cards " + cards +
      " | Profiles " + profiles + " | Closes " + closes + (active ? " | Focus active" : ""));
  }
  ui.addShortcut?.({ key: "f", ctrl: true, alt: true, run: restore });
  p.onAccountSwitch?.(() => {
    if (library === undefined) return;
    sync("!");
    setPercent(options.percent);
  });
  p.onUnload(() => {
    closed = true;
    dismissWarning?.();
    release();
  });

  async function init() {
    if (typeof p.native?.load !== "function" || typeof p.native?.call !== "function") return permissionProblem();
    try {
      // Sunbird checks the DLL against the pinned digest before loading it.
      const id = await p.native.load("https://github.com/Aztilux/SunbirdPlugins/releases/download/focus-vc-v" + version + "/focus-vc.dll", sha256);
      if (closed) return;
      library = id;
      setPercent(options.percent);
      while (!closed) {
        sync("?");
        await p.sleep(20);
      }
    } catch (e) {
      if (closed) return;
      release();
      library = undefined;
      active = "";
      decoration?.update?.();
      const reason = String(e);
      if (/user hasn't allowed this library yet|waiting for the user to allow native code/i.test(reason)) return permissionProblem();
      problem = /init returned [123]/.test(reason) ? "This Discord build is not supported. Update Discord and focus-vc, then restart."
        : /init returned 4/.test(reason) ? "Sunbird could not enable profile tracking and the voice indicator."
        : /init returned 5/.test(reason) ? "Sunbird could not enable volume control."
        : "Check the focus-vc " + version + " DLL and native code permission.";
      showProblem();
    }
  }
  init();
})();
