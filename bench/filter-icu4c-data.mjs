// Filter an ICU4C data package for the experimental date-range backend.
// Trim unrelated ICU features, optionally keeping only selected language families.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs';
import { basename, dirname, join, resolve } from 'node:path';

const [manifest, inputFile, outputFile, ...extra] = process.argv.slice(2);
assert(manifest && inputFile && outputFile && !extra.length,
  'Usage: node bench/filter-icu4c-data.mjs CONFIG|--full FULL.dat FILTERED.dat');
const input = resolve(inputFile);
const output = resolve(outputFile);
assert(input !== output && basename(input) === basename(output),
  'Use a different output directory and preserve the ICU package filename');
let languages;
if (manifest !== '--full') {
  const { locales } = JSON.parse(readFileSync(manifest, 'utf8')).dateTimeFormat ?? {};
  assert(Array.isArray(locales) && locales.length > 0 && locales.every(tag => typeof tag === 'string'),
    'dateTimeFormat.locales must be a nonempty array of BCP 47 tags');
  languages = new Set(Intl.getCanonicalLocales(['en-US', ...locales]).map(tag => new Intl.Locale(tag).language));
}
const tool = process.env.ICUPKG || 'icupkg';
function icupkg(...args) {
  const result = spawnSync(tool, args, { encoding: 'utf8' });
  if (result.error) throw result.error;
  return result;
}
const inventory = icupkg('-l', input);
assert.equal(inventory.status, 0, inventory.stderr);
const items = new Set(inventory.stdout.trimEnd().split('\n'));
const unrelatedTrees = new Set(['brkitr', 'coll', 'lang', 'translit', 'unit']);
const localeTrees = new Set(['region', 'zone']);
const keepCurr = new Set(['curr/root.res', 'curr/pool.res', 'curr/res_index.res', 'curr/supplementalData.res']);
const keepRbnf = new Set(['rbnf/ja.res', 'rbnf/root.res']);
const unrelatedResources = new Set([
  'unames.icu', 'cnvalias.icu', 'units.res', 'uemoji.icu', 'ulayout.icu',
  'uts46.nrm', 'nfkc.nrm', 'nfkc_cf.nrm', 'nfkc_scf.nrm',
  'windowsZones.res', 'plurals.res', 'pluralRanges.res',
  'grammaticalFeatures.res', 'genderList.res', 'currencyNumericCodes.res',
]);
const remove = new Set([...items].filter(item => {
  const parts = item.split('/');
  // Keep minimal currency root data (for formatter init), Japanese RBNF (for ja-JP-u-ca-japanese),
  // and territory names (for localized time-zone names).
  if (unrelatedTrees.has(parts[0]) || /\.(cnv|spp|cfu)$/.test(item) || unrelatedResources.has(item)) return true;
  if (parts[0] === 'curr' && !keepCurr.has(item)) return true;
  if (parts[0] === 'rbnf' && !keepRbnf.has(item)) return true;
  if (!languages) return false;
  if (parts.length > 2 || (parts.length === 2 && !localeTrees.has(parts[0]))) return false;
  const match = /^([a-z]{2,3})(?:_[A-Za-z0-9]+)*\.res$/.exec(parts.at(-1));
  return match && !languages.has(match[1]);
}));

// ICU checks aliases and parent bundles when writing the package. Re-include
// dependencies rather than disabling the check (e.g. Traditional Chinese can
// depend on Cantonese number spellout data).
const tmp = mkdtempSync(join(dirname(output), '.icu-filter-'));
try {
  const list = join(tmp, 'remove.txt');
  const filtered = join(tmp, basename(output));
  for (;;) {
    writeFileSync(list, [...remove].join('\n') + '\n');
    const result = icupkg('-r', list, input, filtered);
    if (result.status === 0) {
      renameSync(filtered, output);
      break;
    }
    const dependencies = [...result.stderr.matchAll(/^Item \S+ depends on missing item (\S+)$/gm)];
    let changed = false;
    for (const [, item] of dependencies) {
      if (remove.delete(item)) changed = true;
    }
    if (!changed) throw new Error(result.stderr || `icupkg exited with status ${result.status}`);
  }
} finally {
  rmSync(tmp, { recursive: true, force: true });
}
