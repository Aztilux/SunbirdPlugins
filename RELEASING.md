# Releasing plugins

Each plugin has its own version and its own releases, tagged `<plugin>-v<version>` (for example `focus-vc-v0.4.0`). The examples below use focus-vc.

## Publish a new version

1. Edit `focus-vc/focus-vc.js`.
2. Bump `// @version MAJOR.MINOR.PATCH` at the top of that file.
3. Run `./tools/package.ps1 -Plugin focus-vc` in PowerShell. It synchronizes the runtime version and pinned DLL hash, runs the tests and generates the release files in `build/focus-vc/release/`.
4. Commit your changes and push to `main`. GitHub Actions tests every plugin, publishes the ones with a new version and then updates `external.json`, the catalog Sunbird reads.

The workflow commits the catalog to `main`, so run `git pull` before your next change. Do not edit `external.json` by hand.

## Version numbers

- PATCH (`0.3.6` to `0.3.7`): fixes and small internal improvements.
- MINOR (`0.3.6` to `0.4.0`): new compatible features.
- MAJOR (`0.3.6` to `1.0.0`): a major milestone or breaking change.

Only bump once per new release, not once per edit or commit. Keep released JS and DLL files immutable. Documentation and `tools/` changes can be pushed without bumping any version.

## Changing the native engine

The compiled Windows x64 DLL lives in `focus-vc/native/focus-vc.dll`. Its SHA-256 is pinned in the JS; `native/source.sha256` fingerprints its native source inputs. Normal JS changes do not require recompiling it.

When you change `native/voice.c` or a `native/*.def` file:

1. Bump `@version` in the plugin's JS. If the signatures no longer match older Discord builds, raise `@min-discord` to the day in the new build's `discord-desktop-phoenix@` release string, which is the one Sunbird compares (`discord-desktop-phoenix@2.0.20261217224052.105` is `2026-12-17`). Do not use the `0.1.0-dev.` string in the same file: its day can be later.
2. Run `./tools/build.ps1 -Plugin focus-vc -UpdateNative` (pass `-LLVM <directory>` if clang and lld are not found). It compiles and tests the DLL, updates the repository DLL and source fingerprint, then updates the JS and packages the release.
3. If you added or removed a signature, update its `count` in `plugin.json`.
4. Commit the native source, DLL, fingerprint and JS together, and push to `main`.

Without `-UpdateNative`, `build.ps1` compiles and tests the native source but does not replace the versioned DLL. This avoids changing the release hash just because a different compiler was used.

## Test before publishing

Run the fast, dependency-free tests of every plugin:

```powershell
node --test
```

Then verify the real package and native tests (Windows x64, clang and lld):

```powershell
./tools/build.ps1 -Plugin focus-vc -Verify
```

The JS tests run the real plugin in a simulated Sunbird host. Release tests verify version consistency, tamper detection, the catalog and release notes. The native executable tests the actual C logic without a running client. The signatures are also checked against the local Phoenix build when there is one (or specify `node tools/check-package.js focus-vc <path-to-Discord.exe>` after packaging).

Before publishing, smoke-test your current Phoenix build in an actual call. Mocked and signature tests cannot replace this.

### focus-vc

- Import only the JS, allow native code and enable focus-vc. Confirm **Check audio** reports ready after joining.
- Click a voice participant; ensure only other voices in that call are attenuated, the icon appears on that participant, and opening their DM/server profile does not activate focus.
- Change another participant's normal volume and join/leave the call while focused. Close the profile or use **Ctrl + Alt + F**; verify the latest usual volumes are restored.
- Test focus with sound disabled, then switch accounts or disable the plugin while focused and verify restoration.
- Deny native permission and confirm the warning is clear; re-enable permission and reload the plugin.

### toggle-krisp

- Install the manual ZIP, grant both permissions, then record F8. Check the actual Krisp switch after pressing F8 with Discord focused and with a game focused.
- Hold the key, release it and press again. Verify one change per press. Change the switch manually and test again.
- Replace the key, restart Discord and verify that only the new key works. Clear it and check that neither key works.
- Verify rising and falling cues against the switch, then turn sounds off and repeat.
- Check disabled input profiles, account changes, denied permissions and plugin unload.

## What GitHub Actions does

- Builds and tests every plugin on pushes to `main`, pull requests and manual runs, without modifying source files.
- Publishes on `main` only. If a version already exists with the same plugin files and native source, it is skipped; otherwise the workflow fails and asks for a new version. Versions older than the one in the catalog are rejected.
- Updates `external.json` after the releases exist, so the catalog never points to missing files.

| Release file | Purpose |
| --- | --- |
| `<plugin>.js` | Plugin file to import into Sunbird. |
| `<plugin>.dll` | Native code, downloaded by the plugin. |
| `external.json` | Copy of the whole catalog. |
| `<plugin>-<version>-Windows-x64.zip` | Manual installation package, with JS, hash-named DLL and README. |

If a run fails halfway, fix the cause and run the workflow again. Finished releases are verified, not replaced.

## Preview the release notes

After packaging, run:

```powershell
node tools/release-notes.js focus-vc build/focus-vc/release (git rev-parse HEAD) focus-vc-v0.4.0
```

The last argument is the previous tag; leave it out for a first release. This prints the notes without publishing anything. Only committed changes in the plugin's folder are included.

## Add a plugin

1. Create a folder with the plugin's name, containing `<plugin>.js`, `plugin.json`, `README.md`, `native/` and `tests/plugin.test.js`. Copy `toggle-krisp` as a starting point.
2. In `plugin.json`, set the permissions, warning, linked system libraries and expected signatures.
3. Add it to the table in [README.md](README.md).

The build, release workflow and catalog pick it up from its `plugin.json`. The shared scripts expect a Windows x64 plugin with a native DLL.
