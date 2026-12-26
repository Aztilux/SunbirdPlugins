# Sunbird Plugins

Install [ToggleKrisp](https://github.com/Aztilux/ToggleKrisp) and [focusVC](https://github.com/Aztilux/FocusVC) from one [Sunbird](https://sunbird.tools/) repository.

## Install

1. Open **Discord → Settings → Sunbird** and add a plugin repository.
2. Enter `Aztilux/SunbirdPlugins`.
3. Choose either or both plugins and review the permissions before enabling them.

| Plugin | What it does | Permissions |
| --- | --- | --- |
| ToggleKrisp | Toggle Krisp noise suppression with a global shortcut. | Native code, global shortcuts |
| focusVC | Open a participant’s profile from the voice list to lower other voices. Close it to restore their volume. | Native code |

Both plugins are experimental and run native code inside Discord on Windows x64. Check each project's supported Discord Phoenix build before installing.

## Updates

GitHub Actions checks both projects hourly and publishes a new [external.json](https://github.com/Aztilux/SunbirdPlugins/releases/latest/download/external.json) when the catalog changes. Each entry points to the original versioned JavaScript download. A failed download or SHA-256 mismatch leaves the previous catalog in place.

To refresh immediately, run **Actions → Sync catalog → Run workflow**.
