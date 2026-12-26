// Checks external.json against the plugins' GitHub releases. Reports every
// problem it finds and exits 1 if there are any. It never writes to the catalog.
//
//   node scripts/check-catalog.js [path/to/external.json]

const { createHash } = require('node:crypto');
const { readFileSync } = require('node:fs');

const TIMEOUT_MS = 30_000;
const ATTEMPTS = 3;

// Every plugin the catalog must list, and the repository that releases it.
const REPOS = {
  ToggleKrisp: 'Aztilux/ToggleKrisp',
  focusVC: 'Aztilux/FocusVC',
};

const file = process.argv[2] ?? 'external.json';
const problems = [];

function report(message) {
  problems.push(message);
  // GitHub shows ::error lines as annotations; they escape %, CR and LF.
  const escaped = message.replace(/%/g, '%25').replace(/\r/g, '%0D').replace(/\n/g, '%0A');
  console.log(process.env.GITHUB_ACTIONS ? `::error file=${file}::${escaped}` : `✗ ${message}`);
}

// Retries network errors and 5xx answers, so a brief outage is not reported
// as a catalog problem.
async function get(url, headers = {}) {
  for (let attempt = 1; ; attempt++) {
    try {
      const response = await fetch(url, { headers, signal: AbortSignal.timeout(TIMEOUT_MS) });
      if (response.ok) return Buffer.from(await response.arrayBuffer());
      const error = new Error(`HTTP ${response.status}`);
      error.final = response.status < 500;
      throw error;
    } catch (error) {
      if (error.final || attempt === ATTEMPTS) {
        throw new Error(error.cause?.message ?? error.message);
      }
      await new Promise((resolve) => setTimeout(resolve, attempt * 2000));
    }
  }
}

async function latestVersion(repo) {
  const headers = { Accept: 'application/vnd.github+json', 'User-Agent': 'check-catalog' };
  if (process.env.GITHUB_TOKEN) headers.Authorization = `Bearer ${process.env.GITHUB_TOKEN}`;
  const release = JSON.parse(await get(`https://api.github.com/repos/${repo}/releases/latest`, headers));
  return release.tag_name.replace(/^v/, '');
}

async function checkPlugin(plugin) {
  const { name, version, url, sha256 } = plugin;
  const repo = Object.hasOwn(REPOS, name) ? REPOS[name] : undefined;

  for (const field of ['version', 'description', 'platform', 'url', 'sha256']) {
    if (typeof plugin[field] !== 'string' || plugin[field].trim() === '') {
      report(`${name}: "${field}" is missing or is not text`);
    }
  }
  if (plugin.warning !== undefined && typeof plugin.warning !== 'string') {
    report(`${name}: "warning" is not text`);
  }

  if (!repo) {
    report(`${name}: add its repository to REPOS in scripts/check-catalog.js so its version can be checked`);
  } else if (typeof version === 'string') {
    try {
      const latest = await latestVersion(repo);
      if (version !== latest) report(`${name}: lists version ${version}, but the latest release of ${repo} is ${latest}`);
    } catch (error) {
      report(`${name}: could not read the latest release of ${repo} (${error.message})`);
    }
    const expected = `https://github.com/${repo}/releases/download/v${version}/${name}.js`;
    if (typeof url === 'string' && url !== expected) {
      report(`${name}: "url" is ${url}, but version ${version} should use ${expected}`);
    }
  }

  const validHash = typeof sha256 === 'string' && /^[0-9a-f]{64}$/i.test(sha256);
  if (typeof sha256 === 'string' && !validHash) report(`${name}: "sha256" is not 64 hexadecimal characters`);

  if (typeof url !== 'string') return;
  if (!url.startsWith('https://')) {
    report(`${name}: "url" is not an https:// link`);
    return;
  }
  try {
    const actual = createHash('sha256').update(await get(url)).digest('hex');
    if (validHash && sha256.toLowerCase() !== actual) {
      report(`${name}: "sha256" is ${sha256}, but the download's hash is ${actual}`);
    }
  } catch (error) {
    report(`${name}: could not download ${url} (${error.message})`);
  }
}

async function main() {
  let catalog;
  try {
    catalog = JSON.parse(readFileSync(file, 'utf8'));
  } catch (error) {
    report(`${file} is not valid JSON: ${error.message}`);
    return;
  }
  if (!Array.isArray(catalog)) {
    report(`${file} must be a list of plugins`);
    return;
  }

  const seen = new Set();
  for (const [index, plugin] of catalog.entries()) {
    // Sunbird accepts only these characters in a plugin name.
    if (typeof plugin?.name !== 'string' || !/^[A-Za-z0-9_-]{1,64}$/.test(plugin.name)) {
      report(`Entry ${index + 1} has no valid "name"`);
      continue;
    }
    if (seen.has(plugin.name)) report(`${plugin.name} is listed more than once`);
    seen.add(plugin.name);

    const before = problems.length;
    await checkPlugin(plugin);
    if (problems.length === before) console.log(`✓ ${plugin.name} ${plugin.version}`);
  }
  for (const name of Object.keys(REPOS)) {
    if (!seen.has(name)) report(`${name} is not in the catalog`);
  }
}

main().then(() => {
  if (problems.length > 0) {
    console.log(`${problems.length} problem(s) found in ${file}`);
    process.exitCode = 1;
  }
});
