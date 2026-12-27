# toggle-krisp

A [Sunbird](https://sunbird.tools/) plugin that lets you toggle Krisp noise suppression in Discord with one key, even while another app has focus.

> [!WARNING]
> This is a vibe-coded, AI-assisted project. It is experimental and may contain bugs or crash Discord. **Use at your own risk.** toggle-krisp requests global shortcut permission and requires native code permission, which lets its DLL run inside Discord with the same privileges as the client. Review the source and only grant permission if you trust it. Automated tests and SHA-256 checks are not a security audit.

## Features

- Record a global shortcut from the plugin settings. A single key such as F8 works.
- Hear a short rising chime when Krisp turns on and a falling one when it turns off.
- Use the current setting from Discord each time. Changes made in the voice panel are respected.
- Toggle without interruptions. The shortcut only shows a notification if something goes wrong.

## Compatibility

| Platform | Supported |
| --- | --- |
| Windows x64 | Current Discord Phoenix (2.0.101989 or later), with Sunbird |
| macOS, Linux, mobile | Not supported |

toggle-krisp checks native functions before enabling hooks. Only current Discord builds are supported. On an older build, Sunbird does not load the plugin and asks you to update Discord first. A later Discord update can change those functions; the plugin then stays off until it is updated.

## Install

You need [Sunbird](https://sunbird.tools/) with global shortcut support.

Pick one of these methods:

**A. Add as a plugin repository (recommended for updates).**

In Discord, open **Settings → Sunbird**, add a plugin repository and enter:

```text
Aztilux/SunbirdPlugins
```

Select **toggle-krisp** from the [shared catalog](https://github.com/Aztilux/SunbirdPlugins).

**B. Install from a URL.**

In **Settings → Sunbird**, select **Install Plugin from URL** and paste:

```text
https://raw.githubusercontent.com/Aztilux/SunbirdPlugins/main/toggle-krisp/toggle-krisp.js
```

**C. Install from a file.**

Download `toggle-krisp.js` from its newest version in the [releases](https://github.com/Aztilux/SunbirdPlugins/releases?q=toggle-krisp&expanded=true). In **Settings → Sunbird**, install a plugin from a file and select the downloaded JS.

After installing, enable **toggle-krisp** and review the native code permission prompt. You only need to import the JS; Sunbird downloads the matching `toggle-krisp.dll`, checks its SHA-256 and caches it automatically. If native permission is denied, toggle-krisp stays inactive.

If installing from this URL immediately after a new version is pushed, wait for the release workflow to finish so its matching DLL is available.

### Upgrading from ToggleKrisp

This plugin was called ToggleKrisp up to 0.2.4. Sunbird treats the new name as a different plugin, so it does not update by itself. Remove ToggleKrisp, install toggle-krisp and record your shortcut again. Do not keep both enabled: the same key would toggle Krisp twice.

## Usage

1. Open **Settings → Sunbird → toggle-krisp → Record shortcut**.
2. Press one key, for example **F8**. No shortcut is assigned by default. Escape cancels. Other apps also receive the key, so avoid keys you type frequently.
3. Join a voice call and press the key to toggle Krisp. Press again to switch back. Check the noise suppression popout for the actual state. The plugin checks the switch state. It cannot verify the processed audio.

### Settings

| Setting | What it does |
| --- | --- |
| Record shortcut | Assign or replace the global shortcut. Modifiers are optional. |
| Show shortcut | Display the saved key. |
| Remove shortcut | Unregister the shortcut and clear the saved key. |
| Play a sound when Krisp changes | Play a local chime after a confirmed change through the plugin. Enabled by default. |
| Toggle Krisp | Send the same request as the shortcut and show a notification with the new state. |

## Troubleshooting

- **No response:** check native code and global shortcut permissions. Try the shortcut with Discord visible. Requests expire after 1.2 seconds if the UI does not process them. Once pressed, the plugin waits up to 3 seconds for the switch to change without pressing it again.
- **Locked switch:** check the input profile and system noise suppression in Discord's Voice & Video settings. The plugin respects Discord's disabled switch.
- **This Discord build is not supported:** a required native function or data structure has changed. Update Discord and the plugin, then restart Discord.

If the problem persists, [open an issue](https://github.com/Aztilux/SunbirdPlugins/issues) with your Sunbird and Phoenix versions and the message shown. Do not include your token or other private information.

## Building from source

`toggle-krisp.js` is the plugin's source and installation script. The matching compiled DLL is checked into `native/toggle-krisp.dll`.

To package the plugin, install Node.js and run the following from PowerShell, in the root of the repository:

```powershell
./tools/package.ps1 -Plugin toggle-krisp
```

To compile and test the native control, you'll also need Windows x64 and LLVM (clang and lld):

```powershell
./tools/build.ps1 -Plugin toggle-krisp
```

The build compiles and tests the native control, then packages the committed DLL and JS in `build/toggle-krisp/release/`. To replace the committed DLL after making native changes, bump the version in `toggle-krisp.js` and run `./tools/build.ps1 -Plugin toggle-krisp -UpdateNative`.

See [RELEASING.md](../RELEASING.md) for versioning and the release workflow.

toggle-krisp is an independent plugin and is not affiliated with Discord or Sunbird.
