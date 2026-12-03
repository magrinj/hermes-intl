// Outputs checked against Node (ICU). Run: host/build/hi-host host/regressions.js
function check(actual, expected, what) {
  if (actual !== expected) throw new Error(what + ': got ' + JSON.stringify(actual) + ', expected ' + JSON.stringify(expected));
}

// iOS spells Hong Kong's locale zh-Hant-HK: zh-HK's data, not zh-Hant's (Taiwan).
check(new Intl.ListFormat('zh-Hant-HK').format(['a', 'b', 'c']), 'a、b及c', 'zh-Hant-HK list');
check(new Intl.RelativeTimeFormat('zh-Hant-HK').resolvedOptions().locale, 'zh-Hant-HK', 'zh-Hant-HK locale');
check(new Intl.NumberFormat('zh-Hant-TW').resolvedOptions().locale, 'zh-Hant-TW', 'zh-Hant-TW locale');
check(new Intl.RelativeTimeFormat('sr-Cyrl-BA').format(-2, 'day'), 'прије 2 дана', 'sr-Cyrl-BA');

var surrogates = ['\ud800', 'x\udfff'];
check(new Intl.ListFormat('en').format(surrogates), '\ud800 and x\udfff', 'lone surrogates');
check(new Intl.ListFormat('en').formatToParts(surrogates)[2].value, 'x\udfff', 'lone surrogate part');

var frLong = new Intl.NumberFormat('fr', { notation: 'compact', compactDisplay: 'long' });
check(frLong.format(1000) + '|' + frLong.format(-1000), 'mille|-1 millier', 'fr compact long');
var usd = { notation: 'compact', compactDisplay: 'long', style: 'currency', currency: 'USD' };
check(new Intl.NumberFormat('en', usd).format(1234), '$1.2K', 'compact long currency');
usd.currencyDisplay = 'name';
check(new Intl.NumberFormat('en', usd).format(1234), '1.2 thousand US dollars', 'compact long currency name');

var percent = { style: 'unit', unit: 'percent' };
check(new Intl.NumberFormat('de', percent).format(1), '1 %', 'de percent unit');
check(new Intl.NumberFormat('tr', percent).format(-1), '-%1', 'tr percent unit');
check(new Intl.NumberFormat('de', percent).formatToParts(1)[2].type, 'unit', 'percent unit part');
var negZero = new Intl.PluralRules('en', { minimumFractionDigits: -0 }).resolvedOptions().minimumFractionDigits;
check(Object.is(negZero, 0), true, '-0 digit option');
String.prototype[Symbol.split] = function () { return []; };
var nu = new Intl.RelativeTimeFormat('en-u-nu-arab').resolvedOptions().numberingSystem;
delete String.prototype[Symbol.split];
check(nu, 'arab', 'patched Symbol.split');
var closed = 0;
Object.prototype.return = function () { closed++; return {}; };
try {
  new Intl.ListFormat('en').format(['a', 1]);
} catch (e) {
  check(e instanceof TypeError, true, 'non-string list element');
}
delete Object.prototype.return;
check(closed, 1, 'list iterator closed');
var categories = new Intl.PluralRules('en').resolvedOptions().pluralCategories;
categories.push('zero');
check(new Intl.PluralRules('en').resolvedOptions().pluralCategories.length, 2, 'shared plural categories');
['en', 'fr', 'de', 'es', 'it', 'pt', 'ja', 'zh'].forEach(function (locale) {
  ['long', 'short', 'narrow'].forEach(function (style) {
    ['conjunction', 'disjunction', 'unit'].forEach(function (type) { new Intl.ListFormat(locale, { style: style, type: type }); });
  });
});
check(new Intl.ListFormat('en', { type: 'disjunction' }).format(['a', 'b']), 'a or b', 'list handle cache');
var compactLong = new Intl.NumberFormat('en', { notation: 'compact', compactDisplay: 'long' });
check(compactLong.formatRange(1000, 5000), '1 thousand \u2013 5 thousand', 'range keeps an ambiguous compact affix');
check(new Intl.NumberFormat('fr', { style: 'currency', currency: 'EUR' }).formatRange(3, 5), '3,00\u20135,00\u00a0\u20ac', 'range collapses a currency');
check(new Intl.NumberFormat('fr').formatRange(3, 3), '\u22433', 'fr approximately sign');
check(new Intl.NumberFormat('en', { style: 'currency', currency: 'EUR' }).formatRange(-3, -3), '~-\u20ac3.00', 'approximately before the minus sign');
check(new Intl.NumberFormat('ar', { style: 'currency', currency: 'EUR', signDisplay: 'always' }).format(3), '\u200f\u200e+3.00\u00a0\u20ac', 'ar plus inside the currency pattern');
check(new Intl.NumberFormat('mr', { style: 'percent' }).format(12345.67), '\u0967,\u0968\u0969\u096a,\u096b\u096c\u096d%', 'mr percent grouping');
check(new Intl.NumberFormat('en-u-nu-arab', { notation: 'scientific' }).format(5), '\u0665\u0627\u0633\u0660', 'exponential of the numbering system');
check(new Intl.NumberFormat('en').format('0.' + Array(40001).join('1')), '0.111', 'a decimal string past 32,767 digits');
print('regressions: ok');
