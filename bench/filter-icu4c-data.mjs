// Filter an ICU4C data package for the experimental date-range backend.
// Keeps whole language families and non-locale resources; does not trim time zones.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs';
import { basename, dirname, join, resolve } from 'node:path';

const [manifest, inputFile, outputFile, ...extra] = process.argv.slice(2);
assert(manifest && inputFile && outputFile && !extra.length,
  'Usage: node bench/filter-icu4c-data.mjs CONFIG FULL.dat FILTERED.dat');
const input = resolve(inputFile);
const output = resolve(outputFile);
assert(input !== output && basename(input) === basename(output),
  'Use a different output directory and preserve the ICU package filename');
const { locales } = JSON.parse(readFileSync(manifest, 'utf8')).dateTimeFormat ?? {};
assert(Array.isArray(locales) && locales.length > 0 && locales.every(tag => typeof tag === 'string'),
  'dateTimeFormat.locales must be a nonempty array of BCP 47 tags');
const languages = new Set(Intl.getCanonicalLocales(['en-US', ...locales]).map(tag => new Intl.Locale(tag).language));
const tool = process.env.ICUPKG || 'icupkg';
function icupkg(...args) {
  const result = spawnSync(tool, args, { encoding: 'utf8' });
  if (result.error) throw result.error;
  return result;
}
const inventory = icupkg('-l', input);
assert.equal(inventory.status, 0, inventory.stderr);
const items = new Set(inventory.stdout.trimEnd().split('\n'));
const localeTrees = new Set(['brkitr', 'coll', 'curr', 'lang', 'rbnf', 'region', 'unit', 'zone']);
const remove = new Set([...items].filter(item => {
  const parts = item.split('/');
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
