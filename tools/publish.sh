#!/usr/bin/env bash
# Publish every plugin whose version has no release yet, then update the
# catalog. Runs in GitHub Actions on main, with the built packages in dist/.
# It can be run again after a failure: finished releases are only verified.
set -euo pipefail
cd "$(dirname "$0")/.."

plugins=$(node tools/plugin.js --list | jq -er '.[]')
for plugin in $plugins; do
  script="$plugin/$plugin.js" dll="$plugin/native/$plugin.dll" dist="dist/$plugin"
  node tools/verify-release.js "$plugin" "$dist" "$script" "$dll"
  version=$(jq -er --arg name "$plugin" '.[] | select(.name == $name) | .version' "$dist/external.json")
  tag="$plugin-v$version"

  if gh release view "$tag" > /dev/null 2>&1; then
    if [ "$(gh release view "$tag" --json isDraft --jq .isDraft)" = true ]; then
      echo "::error::Release $tag is still a draft; review it before publishing again."
      exit 1
    fi
    published="published/$plugin"
    gh release download "$tag" --pattern "$plugin.js" --pattern "$plugin.dll" --pattern external.json --dir "$published"
    if ! node tools/verify-release.js "$plugin" "$published" "$script" "$dll" ||
      ! git diff --quiet "$tag" "$GITHUB_SHA" -- "$plugin/native/voice.c" "$plugin/native/*.def"; then
      echo "::error::Release $tag already exists with different plugin files or native source. Bump @version in $script and run tools/package.ps1 (or tools/build.ps1 -UpdateNative)."
      exit 1
    fi
    node tools/catalog.js "$plugin" "$published"
    echo "Release $tag already exists and the plugin is unchanged. Nothing to publish."
    continue
  fi

  if git show-ref --verify --quiet "refs/tags/$tag"; then
    echo "::error::Tag $tag exists without a published release. Review it before continuing."
    exit 1
  fi
  previous=$(git tag --list "$plugin-v*" --sort=-version:refname | head -n 1)
  # Refuses a version older than the listed one.
  node tools/catalog.js "$plugin" "$dist"
  node tools/release-notes.js "$plugin" "$dist" "$GITHUB_SHA" ${previous:+"$previous"} > release-notes.md
  # The whole catalog, so Aztilux/SunbirdPlugins also works as a repository in
  # Sunbird: it reads external.json from the latest release.
  cp external.json "$dist/external.json"
  gh release create "$tag" --target "$GITHUB_SHA" --latest \
    --title "$plugin $version" --notes-file release-notes.md \
    "$dist/$plugin.js" "$dist/$plugin.dll" "$dist/external.json" \
    "$dist/$plugin-$version-Windows-x64.zip"
done

# Only now do all the listed files exist.
if git diff --quiet -- external.json; then
  echo "The catalog is up to date."
  exit 0
fi
git config user.name "github-actions[bot]"
git config user.email "41898282+github-actions[bot]@users.noreply.github.com"
git commit -m "Update the plugin catalog" -- external.json
git pull --rebase origin main
git push origin HEAD:main
