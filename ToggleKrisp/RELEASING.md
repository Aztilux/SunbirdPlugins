# Releasing ToggleKrisp

## Publish a new version

1. Edit `ToggleKrisp.js` directly in the repository root.
2. Bump `// @version MAJOR.MINOR.PATCH` at the top of that file.
3. Run `./package.ps1` in PowerShell. It synchronizes the runtime version and pinned DLL hash, runs the plugin tests and generates the release files in `build/release/`.
4. Commit your changes and push to `main`. GitHub Actions tests and publishes the release automatically, including installation instructions and commits since the previous release. It never writes a commit back to the repository.

Wait for **Build and release ToggleKrisp** to finish before installing the new version through the root URL:

```text
https://raw.githubusercontent.com/Aztilux/ToggleKrisp/main/ToggleKrisp.js
```

After publishing, copy this plugin’s entry from the release manifest into [the shared catalog](https://github.com/Aztilux/SunbirdPlugins/blob/main/external.json). Preserve the other entries.

## Version numbers

- PATCH (`0.3.6` to `0.3.7`): fixes and small internal improvements.
- MINOR (`0.3.6` to `0.4.0`): new compatible features.
- MAJOR (`0.3.6` to `1.0.0`): a major milestone or breaking change.

Only bump once per new release, not once per edit or commit. Keep released JS and DLL files immutable. Documentation-only changes can be pushed without bumping the version.

## Changing the native engine

The compiled Windows x64 DLL lives in `native/ToggleKrisp.dll`. Its SHA-256 is pinned in the root JS; `native/source.sha256` fingerprints its native source inputs. Normal JS changes do not require recompiling it.

When you change `native/voice.c`, `native/kernel32.def` or `native/winmm.def`:

1. Bump `@version` in `ToggleKrisp.js`. If the signatures no longer match older Discord builds, raise `@min-discord` to the day in the new build's `discord-desktop-phoenix@` release string, which is the one Sunbird compares (`discord-desktop-phoenix@2.0.20261217224052.105` is `2026-12-17`). Do not use the `0.1.0-dev.` string in the same file: its day can be later.
2. Run `./build.ps1 -UpdateNative` (pass `-LLVM <directory>` if clang and lld are not on PATH). It compiles and tests the DLL, updates the repository DLL and source fingerprint, then updates the JS and packages the release.
3. Commit the native source, DLL, fingerprint and root JS together, and push to `main`.

Running `./build.ps1` without `-UpdateNative` compiles and tests the native source but does not replace the versioned DLL. This avoids changing the release hash just because a different compiler was used.

## Test before publishing

Run the fast, dependency-free suite without generating release files:

```powershell
node --test tests/plugin.test.js tests/release.test.js
```

Then verify the real release package and native tests (Windows x64, clang and lld):

```powershell
./build.ps1 -Verify
```

The JS tests run the real plugin in a simulated Sunbird host and exercise loading, recording and removing shortcuts, cancellation, errors and unload. Release tests verify version consistency, tamper detection and release notes. The native executable tests the actual C logic without a running client. An optional binary signature check runs when a local Phoenix build is available (or specify `node test.js <path-to-Discord.exe>`).

Before publishing, smoke-test your current Phoenix build in an actual call:

- Install the manual ZIP, grant both permissions, then record F8. Check the actual Krisp switch after pressing F8 with Discord focused and with a game focused.
- Hold the key, release it and press again. Verify one change per press. Change the switch manually and test again.
- Replace the key, restart Discord and verify that only the new key works. Clear it and check that neither key works.
- Verify rising and falling cues against the switch, then turn sounds off and repeat.
- Check disabled input profiles, account changes, denied permissions and plugin unload.

The live audio and UI smoke test cannot be replaced by mocked or binary-signature tests.

## What GitHub Actions does

- Build and test on pushes to `main`, pull requests and manual runs. Verify the root JS, committed DLL, source fingerprint and generated manifest without modifying source files.
- Publish on `main` only. If the version already exists with the same plugin files and native source, skip it; otherwise require a new version. Reject versions older than the latest release.
- Publish the exact root JS and committed DLL, with four release assets:

| File | Purpose |
| --- | --- |
| `ToggleKrisp.js` | Plugin file to import into Sunbird. |
| `ToggleKrisp.dll` | Native Krisp control. |
| `external.json` | Sunbird repository index with the version and JS SHA-256. |
| `ToggleKrisp-<version>-Windows-x64.zip` | Manual installation package, with JS, hash-named DLL and README. |

The development guide is not included in the manual ZIP. GitHub's automatic source archives still contain the repository itself.

The `build/` directory is ignored by Git; do not commit generated packages from it. The release workflow never modifies `main` or overwrites old release assets.

## Preview the release notes

After packaging, run:

```powershell
node scripts/release-notes.js build/release v0.0.0 (git rev-parse HEAD)
```

Use v0.0.0 for the first release and the previous tag thereafter. This prints the notes and links to the commits without publishing anything. Only committed changes are included.
