# ToggleKrisp

A [Sunbird](https://sunbird.tools/) plugin that lets you toggle Krisp noise suppression in Discord with one key, even while another app has focus.

> [!WARNING]
> This is a vibe-coded, AI-assisted project. It is experimental and may contain bugs or crash Discord. **Use at your own risk.** ToggleKrisp requests global shortcut permission and requires native code permission, which lets its DLL run inside Discord with the same privileges as the client. Review the source and only grant permission if you trust it. Automated tests and SHA-256 checks are not a security audit.

## Features

- Record a global shortcut from the plugin settings. A single key such as F8 works.
- Hear a short rising chime when Krisp turns on and a falling one when it turns off.
- Use the current setting from Discord each time. Changes made in the voice panel are respected.

## Compatibility

| Platform | Supported |
| --- | --- |
| Windows x64 | Discord Phoenix **2.0.101652**, with Sunbird |
| macOS, Linux, mobile | Not supported |

ToggleKrisp uses native hooks tied to this Phoenix build. A Discord update may make it incompatible until the plugin is updated.

## Install

You need [Sunbird](https://sunbird.tools/) with global shortcut support.

**Local build (before the first GitHub release).** Close Discord completely. Open the Windows x64 ZIP in `build/release/` and copy its `plugins` and `native` folders into `%LOCALAPPDATA%\DiscordPhoenix\sunbird\`. Merge the folders and keep the DLL's hash filename. Restart Discord, enable ToggleKrisp and review the native code and global shortcut permissions.

**After publication**, pick one of these methods:

**A. Add as a plugin repository (recommended for updates).**

In Discord, open **Settings → Sunbird**, add a plugin repository and enter:

```text
Aztilux/ToggleKrisp
```

Sunbird reads the latest release's `external.json`, verifies the plugin download and offers updates as new versions are published.

**B. Install from a URL.**

In **Settings → Sunbird**, select **Install Plugin from URL** and paste:

```text
https://raw.githubusercontent.com/Aztilux/ToggleKrisp/main/ToggleKrisp.js
```

**C. Install from a file.**

Download `ToggleKrisp.js` from the [latest release](https://github.com/Aztilux/ToggleKrisp/releases/latest). In **Settings → Sunbird**, install a plugin from a file and select the downloaded JS.

After installing, enable **ToggleKrisp** and review the native code permission prompt. You only need to import the JS; Sunbird downloads the matching `ToggleKrisp.dll`, checks its SHA-256 and caches it automatically. If native permission is denied, ToggleKrisp stays inactive.

If installing from the root URL immediately after a new version is pushed, wait for the release workflow to finish so its matching DLL is available.

## Usage

1. Open **Settings → Sunbird → ToggleKrisp → Record shortcut**.
2. Press one key, for example **F8**. No shortcut is assigned by default. Escape cancels. Other apps also receive the key, so avoid keys you type frequently.
3. Join a voice call and press the key to toggle Krisp. Press again to switch back. Check the noise suppression popout for the actual state. The plugin checks the switch state. It cannot verify the processed audio.

Sunbird records the key on the plugin page. This Phoenix build has no native Krisp action in **Keybinds**.

### Settings

| Setting | What it does |
| --- | --- |
| Record shortcut | Assign or replace the global shortcut. Modifiers are optional. |
| Show shortcut | Display the saved key. |
| Remove shortcut | Unregister the shortcut and clear the saved key. |
| Play a sound when Krisp changes | Play a local chime after a confirmed change through the plugin. Enabled by default. |
| Toggle Krisp | Send the same request as the shortcut. |

## Troubleshooting

- **No response** — Check native code and global shortcut permissions. Try the shortcut with Discord visible. Requests expire after 1.2 seconds if the UI does not process them. Once pressed, the plugin waits up to 3 seconds for the switch to change without pressing it again.
- **Locked switch** — Check the input profile and system noise suppression in Discord's Voice & Video settings. The plugin respects Discord's disabled switch.
- **Unsupported version** — Check the Phoenix build above. Keep the compatibility checks enabled.

If the problem persists, [open an issue](https://github.com/Aztilux/ToggleKrisp/issues) with your Sunbird and Phoenix versions and the message shown. Do not include your token or other private information.

## Building from source

The root `ToggleKrisp.js` is the plugin's source and installation script. The matching compiled DLL is checked into `native/ToggleKrisp.dll`.

To package the plugin, install Node.js and run the following from PowerShell:

```powershell
./package.ps1
```

To compile and test the native control, you'll also need Windows x64 and LLVM (clang and lld):

```powershell
./build.ps1
```

The build compiles and tests the native control, then packages the committed DLL and root JS in `build/release/`. To replace the committed DLL after making native changes, bump the version in `ToggleKrisp.js` and run `./build.ps1 -UpdateNative`.

See [RELEASING.md](RELEASING.md) for versioning and the release workflow.

ToggleKrisp is an independent plugin and is not affiliated with Discord or Sunbird.
