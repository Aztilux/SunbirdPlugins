// Generate release notes from the verified package and the actual Git history.
// Usage: node tools/release-notes.js <plugin> <release-dir> <target-sha> [previous-tag]
const assert = require("node:assert/strict");
const {execFileSync} = require("node:child_process");
const {verifyRelease, compareVersions} = require("./verify-release.js");

const {root, repo, github, loadPlugin, tagOf} = require("./plugin.js");

const gitHash = /^[a-f0-9]{40}$/i;

function previousVersion(name, tag) {
  assert(tag.startsWith(name + "-v"), "Expected a previous release tag of " + name);
  return tag.slice(name.length + 2);
}

// Only the commits that touch this plugin.
function readCommits(name, previousTag, target) {
  const version = previousVersion(name, previousTag);
  compareVersions(version, version);
  assert.match(target, gitHash, "Expected a full target commit SHA");
  const result = execFileSync("git", ["log", "--format=%H%x00%an%x00%s", `${previousTag}..${target}`, "--", name], {
    cwd: root, encoding: "utf8", maxBuffer: 16 * 1024 * 1024
  });
  return result.split(/\r?\n/).filter(Boolean).map(line => {
    const [sha, author, subject] = line.split("\0");
    assert.match(sha, gitHash);
    return {sha, author, subject};
  });
}

function markdown(text) {
  return String(text).replace(/\s+/g, " ").trim().replace(/[\\`*_{}\[\]()<>~]/g, "\\$&");
}

function renderReleaseNotes({plugin, version, previousTag, commits}) {
  const {name, warning} = plugin;
  if (previousTag) assert(compareVersions(version, previousVersion(name, previousTag)) > 0, "New release must follow the previous version");
  const tag = tagOf(name, version);
  const installUrl = `https://raw.githubusercontent.com/${repo}/main/${name}/${name}.js`;
  const assets = `${github}/releases/download/${tag}`;
  // Exclude the historical root-sync bot commits, which are no longer generated.
  const changes = commits.filter(commit => !(commit.author === "github-actions[bot]" && /^Update root installation script to v\d+\.\d+\.\d+$/.test(commit.subject)));
  const log = changes.map(({sha, subject}) => {
    assert.match(sha, gitHash);
    return `- [${sha.slice(0, 7)}](${github}/commit/${sha}) ${markdown(subject || "(no commit message)")}`;
  }).join("\n") || "No non-automated commits in this range.";

  return [
    "## Install / update",
    "",
    "> [!IMPORTANT]",
    `> ${markdown(warning)} Windows x64 only.`,
    "",
    "Choose one method in **Settings → Sunbird**:",
    "",
    "**A. Plugin repository (recommended for updates).** Add this repository:",
    "```text",
    "https://raw.githubusercontent.com/Aztilux/SunbirdPlugins/main/external.json",
    "```",
    "",
    "**B. Install Plugin from URL.** Paste the direct installation link:",
    "```text",
    installUrl,
    "```",
    "This is the installable script. Wait for the release workflow to finish before installing a just-pushed version. For this exact version, use method C.",
    "",
    `**C. Install Plugin from File.** [Download ${name}.js](${assets}/${name}.js) from this release and select it in Sunbird.`,
    "",
    `Enable **${name}** after installing. **Import only the JS:** Sunbird downloads and verifies the matching DLL after native code permission is granted.`,
    "",
    "### Release assets",
    "",
    "| File | Purpose |",
    "| --- | --- |",
    `| \`${name}.js\` | Plugin file to import into Sunbird |`,
    `| \`${name}.dll\` | ${plugin.nativeDescription}; downloaded automatically |`,
    "| `external.json` | Sunbird repository index; not a plugin file |",
    `| \`${name}-${version}-Windows-x64.zip\` | Manual installation package containing both JS and DLL |`,
    "",
    ...previousTag ? [
      `## Changes since ${previousTag}`,
      "",
      log,
      "",
      `**Full changelog:** [${previousTag}...${tag}](${github}/compare/${previousTag}...${tag})`
    ] : [
      "## First release from this repository",
      "",
      `[Earlier history](${github}/commits/${tag}/${name})`
    ],
    ""
  ].join("\n");
}

if (require.main === module) {
  const [name, directory, target, previousTag] = process.argv.slice(2);
  assert(name && directory && target, "Usage: release-notes.js <plugin> <release-dir> <target-sha> [previous-tag]");
  const plugin = loadPlugin(name);
  const {version} = verifyRelease(plugin, directory);
  const commits = previousTag ? readCommits(name, previousTag, target) : [];
  process.stdout.write(renderReleaseNotes({plugin, version, previousTag, commits}));
}

module.exports = {readCommits, renderReleaseNotes};
