const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const test = require('node:test');
const vm = require('node:vm');

const bootstrap = readFileSync(require.resolve('../js/bootstrap'), 'utf8');

function runtime(methods, hasNative) {
  const context = vm.createContext({ module: {}, native: hasNative ? {
    defaultLocale: 'en',
    canonicalize: tag => tag,
    lookup: tag => tag,
    localeNumberingSystem: () => 'latn',
    nfNew: () => 0,
    nfFormat: (_, value) => String(value),
    nfFormatRange: (_, start, end) => `${start}–${end}`,
  } : {} });
  const run = source => vm.runInContext(source, context);
  run(`
    const original = function NumberFormat() {};
    const originalNumberToLocaleString = Number.prototype.toLocaleString;
    const originalBigIntToLocaleString = BigInt.prototype.toLocaleString;
    for (const name of ${JSON.stringify(methods)}) original.prototype[name] = function () {};
    Intl = { NumberFormat: original, Locale: Intl.Locale };
    ${bootstrap}
    module.exports(native, globalThis);
  `);
  return run;
}

for (const methods of [[], ['formatToParts'], ['formatToParts', 'formatRange']]) {
  test(`installs native NumberFormat when Hermes only has: ${methods.join(', ') || 'neither parts nor range'}`, () => {
    const run = runtime(methods, true);
    assert.equal(run('Intl.NumberFormat === original'), false);
    assert.equal(run('typeof Intl.NumberFormat.prototype.formatRangeToParts'), 'function');
    assert.equal(run('new Intl.NumberFormat("en").format("9007199254740993")'), '9007199254740993');
    assert.equal(run('new Intl.NumberFormat("en").formatRange(1, 2)'), '1–2');
    assert.equal(run('(42).toLocaleString("en")'), '42');
    assert.equal(run('(9007199254740993n).toLocaleString("en")'), '9007199254740993');
  });
}

for (const [methods, hasNative] of [
  [['formatToParts', 'formatRange', 'formatRangeToParts'], true],
  [['formatToParts'], false],
]) {
  test(`keeps the engine formatter when ${hasNative ? 'all methods exist' : 'native support is unavailable'}`, () => {
    const run = runtime(methods, hasNative);
    assert.equal(run('Intl.NumberFormat === original'), true);
    assert.equal(run('Number.prototype.toLocaleString === originalNumberToLocaleString'), true);
    assert.equal(run('BigInt.prototype.toLocaleString === originalBigIntToLocaleString'), true);
  });
}
