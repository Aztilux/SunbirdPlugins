# Azti's Sunbird Plugins

[Sunbird](https://sunbird.tools/) plugins for Discord Phoenix, installed and updated from one repository.

| Plugin | Description | Platform |
| --- | --- | --- |
| [focus-vc](focus-vc) | Open a profile from the voice list to lower other voices. Close it to restore their volume. | Windows x64 |
| [toggle-krisp](toggle-krisp) | Toggle Krisp noise suppression with a global key. | Windows x64 |

> [!WARNING]
> These are vibe-coded, AI-assisted projects. They are experimental and require native code permission, which lets their DLL run inside Discord with the same privileges as the client. Review the source and only grant permission if you trust it.

## Install

1. Open **Discord → Settings → Sunbird** and add a plugin repository.
2. Paste the catalog URL below.
3. Choose the plugins you want and review their permissions before enabling them.

```text
https://raw.githubusercontent.com/Aztilux/SunbirdPlugins/main/external.json
```

Each plugin's README covers its settings, troubleshooting and other ways to install it. If something fails, [open an issue](https://github.com/Aztilux/SunbirdPlugins/issues) and name the plugin.

## Development

Each plugin has its own folder with its JS, native source, compiled DLL and tests. They share the scripts in [tools](tools):

```powershell
node --test                                     # Fast tests, no build needed
./tools/build.ps1 -Plugin focus-vc -Verify      # Compile, test and package one plugin
```

See [RELEASING.md](RELEASING.md) to publish a version or add a plugin. Do not edit `external.json` by hand; the release workflow updates it.

These plugins are independent and are not affiliated with Discord or Sunbird.
