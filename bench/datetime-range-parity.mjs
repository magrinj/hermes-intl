// DATE_RANGE_BACKEND=path/to/icu4c-probe node bench/datetime-range-parity.mjs
// --icu-resources accepts the inventory emitted by `icupkg -l icudt78l.dat`.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { parseArgs } from 'node:util';

const { values } = parseArgs({ options: { 'icu-resources': { type: 'string' } } });
const backend = process.env.DATE_RANGE_BACKEND;
assert(backend, 'Set DATE_RANGE_BACKEND to the ICU4C probe or an Android runner');
const localeFile = new URL('../rust/locales/recommended.txt', import.meta.url);
const recommended = readFileSync(localeFile, 'utf8').trim().split(/\s+/);
const additional = [
  'ar-SA-u-ca-islamic-umalqura', 'ar-SA-u-ca-gregory-nu-latn', 'am-ET-u-ca-ethiopic',
  'en-US-u-ca-chinese', 'en-US-u-ca-dangi', 'en-US-u-ca-coptic', 'en-US-u-ca-islamic-civil',
  'en-US-u-ca-indian', 'en-US-u-ca-roc', 'en-US-u-ca-iso8601', 'en-US-u-ca-notreal-nu-hanidec',
  'ja-JP-u-ca-japanese', 'th-TH-u-ca-buddhist', 'he-IL-u-ca-hebrew', 'fa-IR-u-ca-persian',
  'zh-TW-u-ca-roc', 'en-IN-u-nu-deva', 'en-US-u-nu-mathbold', 'en-US-u-hc-h24', 'en-US-u-hc-h11',
  'zz-ZZ', 'qaa-Qaaa-001', 'en-XX', 'zh-Hant-XX', 'sr-Latn-XX', 'no-NO', 'sh-Latn-RS',
  'iw-IL', 'in-ID', 'mo-MD', 'und', 'eo-001', 'tl-PH',
];
const inventory = values['icu-resources'] ? readFileSync(values['icu-resources'], 'utf8')
  .split(/\s+/).filter(s => /^[a-z]{2,3}(?:_[A-Za-z0-9]+)*\.res$/.test(s))
  .map(s => s.slice(0, -4).replaceAll('_', '-')) : [];
const locales = new Set([...recommended, ...additional, ...inventory].flatMap(tag => {
  try { return Intl.getCanonicalLocales(tag); } catch { return []; }
}));
// Exercise ISO 8601 symbols and range patterns for each base locale.
for (const base of [...locales]) {
  if (!base.includes('-u-')) locales.add(`${base}-u-ca-iso8601`);
}
const pairs = [
  ['2026-11-02', '2026-11-02'], ['2026-11-02', '2026-11-07'], ['2026-10-31', '2026-11-02'],
  ['2026-12-31', '2027-01-01'], ['2024-02-28', '2024-02-29'],
  ['2026-11-02T23:59:59.999Z', '2026-11-03'], [-1, 0], ['1899-12-31', '1900-03-01'],
  ['2019-04-30', '2019-05-01'], ['2026-11-02T01:30:00Z', '2026-11-02T23:45:00Z'],
  ['2026-03-08T09:59:59.999Z', '2026-03-08T10:00:00Z'],
  ['2026-11-01T08:30:00Z', '2026-11-01T09:30:00Z'],
  ['2011-12-30T09:59:59.999Z', '2011-12-30T10:00:00Z'],
  ['1582-10-04', '1582-10-15'], ['1000-02-28', '1000-03-01'], ['0000-12-31', '0001-01-01'],
  ['-000100-03-01', '-000100-03-02'], [-8.64e15, -8.64e15 + 86400000], [8.64e15 - 86400000, 8.64e15],
  ['1582-10-04', '1582-10-04'], ['1582-10-15', '1582-10-15'], [-0.5, 0.5],
].map(pair => pair.map(x => typeof x === 'number' ? x : Date.parse(x)));
const cases = [...locales].flatMap(locale => {
  const fmt = new Intl.DateTimeFormat([locale, 'en-US'], {
    year: 'numeric', month: 'short', day: 'numeric', timeZone: 'UTC',
  });
  return pairs.map(([start, end]) => {
    try { return { locale, start, end, expected: fmt.formatRange(start, end) }; }
    catch (e) {
      // The experimental native ABI returns null on ICU errors. Compare whether
      // it failed, not the JS wrapper's exception class or message.
      if (!(e instanceof TypeError)) throw e;
      return { locale, start, end, expected: '\u0001native error' };
    }
  });
});
const run = spawnSync(backend, ['--epoch-ms'], {
  input: cases.map(({ locale, start, end }) => `${locale}\t${start}\t${end}\n`).join(''),
  encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
});
if (run.error) throw run.error;
assert.equal(run.status, 0, run.stderr);
const actual = run.stdout.replace(/\r\n/g, '\n').replace(/\n$/, '').split('\n');
assert.equal(actual.length, cases.length);
const mismatches = cases.flatMap((entry, i) => actual[i] === entry.expected ? [] : [{ ...entry, actual: actual[i] }]);
const oracleErrors = cases.filter(c => c.expected.startsWith('\u0001')).length;
console.log(`${cases.length - mismatches.length}/${cases.length} native results match V8 (${locales.size} locale tags; ${oracleErrors} V8 ICU errors)`);
if (mismatches.length) {
  console.error(JSON.stringify(mismatches.slice(0, 25), null, 2));
  process.exitCode = 1;
}
