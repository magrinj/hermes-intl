// cargo build --locked --release --manifest-path rust/Cargo.toml --example datetime_range
// node bench/datetime-range.mjs [--locale TAG ...] [--strict] [--json]
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { parseArgs } from 'node:util';
import { fileURLToPath } from 'node:url';

const { values: args } = parseArgs({ options: {
  locale: { type: 'string', multiple: true },
  strict: { type: 'boolean' },
  json: { type: 'boolean' },
  input: { type: 'boolean' },
} });
const localeFile = new URL('../rust/locales/recommended.txt', import.meta.url);
const locales = Intl.getCanonicalLocales(args.locale ?? readFileSync(localeFile, 'utf8').trim().split(/\s+/));
const dates = [
  ['same day', '2026-11-02', '2026-11-02'],
  ['same month', '2026-11-02', '2026-11-07'],
  ['cross month', '2026-10-31', '2026-11-02'],
  ['cross year', '2026-12-31', '2027-01-01'],
  ['leap day', '2024-02-28', '2024-02-29'],
];
const options = { year: 'numeric', month: 'short', day: 'numeric', timeZone: 'UTC' };
// Use the same explicit fallback on every host, including for unsupported tags.
const fmt = locale => new Intl.DateTimeFormat([locale, 'en-US'], options);
const cases = locales.flatMap(locale => dates.map(([shape, start, end]) => ({
  locale, shape, start, end, v8: fmt(locale).formatRange(new Date(start), new Date(end)),
})));
const binary = process.env.DATE_RANGE_BACKEND ?? fileURLToPath(new URL('../rust/target/release/examples/datetime_range', import.meta.url));
const input = cases.map(({ locale, start, end }) => `${locale}\t${start}\t${end}\n`).join('');
if (args.input) {
  writeFileSync(1, input);
  process.exit(0);
}
const run = spawnSync(binary, [], {
  input,
  encoding: 'utf8',
});
if (run.error) throw run.error;
assert.equal(run.status, 0, run.stderr);
const lines = run.stdout.replace(/\r\n/g, '\n').replace(/\n$/, '').split('\n');
const rust = JSON.parse(lines.pop());
assert.equal(lines.length, cases.length);
const results = cases.map((c, i) => ({ ...c, backend: lines[i] }));
const mismatches = results.filter(c => c.v8 !== c.backend);
const normalized = s => s.replace(/[\u00a0\u2009\u202f]/g, ' ');
const byLocale = Object.fromEntries(locales.map(locale => [locale,
  results.filter(c => c.locale === locale && c.v8 === c.backend).length,
]));

let sink = 0;
function measure(op, count) {
  for (let i = 0; i < count / 5; i++) sink += op().length;
  return Array.from({ length: 7 }, () => {
    const start = performance.now();
    for (let i = 0; i < count; i++) sink += op().length;
    return (performance.now() - start) * 1000 / count;
  });
}
const start = new Date('2026-11-02');
const end = new Date('2026-11-07');
const reused = fmt('en-US');
const v8 = {
  reuse: measure(() => reused.formatRange(start, end), 50_000),
  construct: measure(() => fmt('en-US').formatRange(start, end), 3_000),
};
const median = xs => [...xs].sort((a, b) => a - b)[3];
const report = {
  reference: { node: process.versions.node, v8: process.versions.v8, icu: process.versions.icu,
    cldr: process.versions.cldr, os: process.platform, arch: process.arch },
  total: cases.length, exact: cases.length - mismatches.length,
  normalized: results.filter(c => normalized(c.v8) === normalized(c.backend)).length,
  byLocale, mismatches, microsecondsPerOperation: Object.fromEntries(Object.keys(v8).map(mode => [mode, {
    backend: { median: median(rust[mode]), samples: rust[mode] },
    v8: { median: median(v8[mode]), samples: v8[mode] },
  }])), sink,
};
if (args.json) console.log(JSON.stringify(report, null, 2));
else {
  console.log(`Exact V8 matches: ${report.exact}/${report.total}; space-normalized: ${report.normalized}/${report.total}`);
  console.table(byLocale);
  console.table(mismatches.map(({ locale, shape, v8, backend }) => ({ locale, shape, v8, backend })));
  console.table(Object.fromEntries(Object.entries(report.microsecondsPerOperation).map(([mode, values]) => [mode, {
    'Backend µs/op': values.backend.median, 'Node V8 µs/op': values.v8.median,
  }])));
}
if (args.strict && mismatches.length) process.exitCode = 1;
