# focus-vc

A [Sunbird](https://sunbird.tools/) plugin that helps you hear one person clearly in a Discord voice call. Open their profile from the voice list to turn everyone else down, then close it to get your usual volume mix back.

> [!WARNING]
> This is a vibe-coded, AI-assisted project. It is experimental and may contain bugs or crash Discord. **Use at your own risk.** focus-vc requires native code permission, which lets its DLL run inside Discord with the same privileges as the client. Review the source and only grant permission if you trust it. Automated tests and SHA-256 checks are not a security audit.

## Features

- Focus on a participant by clicking their profile from the voice list; profiles opened from DMs or the server member list do not activate focus.
- Reduce other participants to a configurable percentage of their usual volume (20% by default).
- Restore individual volumes when focus ends.
- Green headphones show who is currently focused.
- Optional, distinct sounds for entering and leaving focus.
- Restore volumes at any time with `Ctrl + Alt + F`.

## Compatibility

| Platform | Supported |
| --- | --- |
| Windows x64 | Current Discord Phoenix (2.0.101989 or later), with Sunbird |
| macOS, Linux, mobile | Not supported |

focus-vc checks native functions before enabling hooks. Only current Discord builds are supported. On an older build, Sunbird does not load the plugin and asks you to update Discord first. A later Discord update can change those functions; the plugin then stays off until it is updated.

## Install

You need [Sunbird](https://sunbird.tools/) installed first. Pick one of these methods:

**A. Add as a plugin repository (recommended for updates).**

In Discord, open **Settings → Sunbird**, add a plugin repository and enter:

```text
https://raw.githubusercontent.com/Aztilux/SunbirdPlugins/main/external.json
```

Select **focus-vc** from the [shared catalog](https://github.com/Aztilux/SunbirdPlugins).

**B. Install from a URL.**

In **Settings → Sunbird**, select **Install Plugin from URL** and paste:

```text
https://raw.githubusercontent.com/Aztilux/SunbirdPlugins/main/focus-vc/focus-vc.js
```

**C. Install from a file.**

Download `focus-vc.js` from its newest version in the [releases](https://github.com/Aztilux/SunbirdPlugins/releases?q=focus-vc&expanded=true). In **Settings → Sunbird**, install a plugin from a file and select the downloaded JS.

After installing, enable **focus-vc** and review the native code permission prompt. You only need to import the JS; Sunbird downloads the matching `focus-vc.dll`, checks its SHA-256 and caches it automatically. If native permission is denied, focus-vc stays inactive.

If installing from this URL immediately after a new version is pushed, wait for the release workflow to finish so its matching DLL is available.

### Upgrading from focusVC

This plugin was called focusVC up to 0.3.10. Sunbird treats the new name as a different plugin, so it does not update by itself. Remove focusVC, install focus-vc and set your options again. Do not keep both enabled: they would change the same volumes.

## Usage

1. Join a voice call.
2. Click the name or avatar of the person you want to hear. The green headphones indicate who is in focus.
3. Close their profile to restore your usual mix.

### Settings

| Setting | What it does |
| --- | --- |
| Other voices (%) | Percentage of each other participant's original volume, from 0% to 90%. Use 0% to hear only the selected person. |
| Play a sound | Toggle the start and end audio cues. |
| Restore volumes | End focus immediately, without closing the profile. Shortcut: `Ctrl + Alt + F`. |
| Check audio | Show the native engine status and diagnostic counts. |

## Troubleshooting

- **Native code required:** review and approve focus-vc's native code permission in Sunbird if you trust the plugin.
- **No change in volume:** use **Check audio** while in a call. If the engine is waiting or existing participants were not detected, rejoin with focus-vc enabled.
- **This Discord build is not supported:** a required native function or data structure has changed. Update Discord and the plugin, then restart Discord.

If the problem persists, [open an issue](https://github.com/Aztilux/SunbirdPlugins/issues) with your Sunbird and Phoenix versions, the circumstances of the bug and the **Check audio** output. Do not include your token or other private information.

## Building from source

`focus-vc.js` is the plugin's source and installation script. The matching compiled DLL is checked into `native/focus-vc.dll`.

To package the plugin, install Node.js and run the following from PowerShell, in the root of the repository:

```powershell
./tools/package.ps1 -Plugin focus-vc
```

To compile and test the native engine, you'll also need Windows x64 and LLVM (clang and lld):

```powershell
./tools/build.ps1 -Plugin focus-vc
```

The build compiles and tests the native engine, then packages the committed DLL and JS in `build/focus-vc/release/`. To replace the committed DLL after making native changes, bump the version in `focus-vc.js` and run `./tools/build.ps1 -Plugin focus-vc -UpdateNative`.

See [RELEASING.md](../RELEASING.md) for versioning and the release workflow.

focus-vc is an independent plugin and is not affiliated with Discord or Sunbird.
