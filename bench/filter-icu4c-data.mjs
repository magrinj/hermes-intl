// Filter an ICU4C data package for the experimental date-range backend.
// Trim unrelated ICU features, optionally keeping only selected language families.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs';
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
function findIcuBin(envVar, name) {
  if (process.env[envVar]) return process.env[envVar];
  const sibling = join(dirname(tool), '..', 'bin', name);
  if (tool.includes('/') && existsSync(sibling)) return sibling;
  return name;
}
const derbTool = findIcuBin('DERB', 'derb');
const genrbTool = findIcuBin('GENRB', 'genrb');
function hasTool(cmd) {
  const r = spawnSync(cmd, ['-V'], { encoding: 'utf8' });
  return !r.error;
}
function readCStr(buf, off) { return buf.subarray(off, buf.indexOf(0, off)).toString('ascii'); }
function readResStr16(buf, off) {
  const first = buf.readUInt16LE(off);
  if ((first & 0xfc00) !== 0xdc00) {
    let p = off;
    while (buf.readUInt16LE(p) !== 0) p += 2;
    return buf.subarray(off, p).toString('utf16le');
  }
  const len = first < 0xdfef ? (first & 0x3ff) : first < 0xdfff ? (((first - 0xdfef) << 16) | buf.readUInt16LE(off + 2)) : ((buf.readUInt16LE(off + 2) << 16) | buf.readUInt16LE(off + 4));
  const start = first < 0xdfef ? off + 2 : first < 0xdfff ? off + 4 : off + 6;
  return buf.subarray(start, start + len * 2).toString('utf16le');
}
function readTopLevelAlias(filePath, poolBuf, poolKeysStart, poolKeysTop) {
  const buf = readFileSync(filePath);
  const hdr = buf.readUInt16LE(0);
  const root = buf.readUInt32LE(hdr);
  if ((root >>> 28) !== 5) return null; // Table16
  const localKeysLimit = buf.readUInt32LE(hdr + 8) * 4;
  const keysTop = hdr + localKeysLimit;
  const local16Top = hdr + buf.readUInt32LE(hdr + 28) * 4;
  const local16Len = (local16Top - keysTop) / 2;
  const off = keysTop + (root & 0x0fffffff) * 2;
  if (buf.readUInt16LE(off) !== 1) return null;
  const keyOff = buf.readUInt16LE(off + 2);
  const key = keyOff < localKeysLimit ? readCStr(buf, hdr + keyOff) : readCStr(poolBuf, poolKeysStart + keyOff);
  if (key !== '%%ALIAS') return null;
  const valOff = buf.readUInt16LE(off + 4);
  return valOff < local16Len ? readResStr16(buf, keysTop + valOff * 2) : readResStr16(poolBuf, poolKeysTop + valOff * 2);
}
function stripResourceKeys(text, keepDepth1, dropByDepth) {
  const out = [];
  let depth = 0;
  let skipDepth = null;
  for (const line of text.split(/(?<=\n)/)) {
    if (skipDepth === null) {
      const m = /^\s*"?([A-Za-z0-9_%:-]+)"?\s*(?:\{|:)/.exec(line);
      if (m) {
        if (depth === 1 && keepDepth1 && !keepDepth1.has(m[1])) skipDepth = 1;
        else if (dropByDepth?.[depth]?.has(m[1])) skipDepth = depth;
      }
    }
    if (skipDepth === null) out.push(line);
    let inQ = false;
    let esc = false;
    for (let i = 0; i < line.length; i++) {
      const ch = line[i];
      if (esc) { esc = false; continue; }
      if (ch === '\\' && inQ) { esc = true; continue; }
      if (ch === '"') { inQ = !inQ; continue; }
      if (!inQ) { if (ch === '{') depth++; else if (ch === '}') depth--; }
    }
    if (skipDepth !== null && depth === skipDepth) skipDepth = null;
  }
  return out.join('');
}
function stripBundleKeys(datPath, tmp) {
  if (!hasTool(derbTool) || !hasTool(genrbTool)) return;
  const inv = icupkg('-l', datPath);
  assert.equal(inv.status, 0, inv.stderr);
  const present = inv.stdout.trimEnd().split('\n');
  const locs = present.filter(it => !it.includes('/') && it !== 'res_index.res' && (it === 'root.res' || /^[a-z]{2,3}(?:_[A-Za-z0-9]+)*\.res$/.test(it)));
  if (!locs.length || !present.includes('pool.res')) return;
  const inDir = join(tmp, 'ks-in');
  const txtDir = join(tmp, 'ks-txt');
  const outDir = join(tmp, 'ks-out');
  mkdirSync(inDir, { recursive: true });
  mkdirSync(txtDir, { recursive: true });
  mkdirSync(outDir, { recursive: true });
  const extract = [...locs, 'pool.res'];
  const hasCurrPool = present.includes('curr/root.res') && present.includes('curr/pool.res');
  if (hasCurrPool) extract.push('curr/root.res', 'curr/pool.res');
  const hasSupp = present.includes('supplementalData.res');
  if (hasSupp) extract.push('supplementalData.res');
  const extList = join(tmp, 'ks-ext.txt');
  writeFileSync(extList, extract.join('\n') + '\n');
  const ex = icupkg('-x', extList, '-d', inDir, datPath);
  assert.equal(ex.status, 0, ex.stderr);
  const poolBuf = readFileSync(join(inDir, 'pool.res'));
  const poolHdr = poolBuf.readUInt16LE(0);
  const poolIdxLen = poolBuf.readUInt32LE(poolHdr + 4) & 0xff;
  const poolKeysStart = poolHdr + (1 + poolIdxLen) * 4;
  const poolKeysTop = poolHdr + poolBuf.readUInt32LE(poolHdr + 8) * 4;
  const keepLocale = new Set(['calendar', 'NumberElements', '%%Parent', '%%ALIAS', 'Version']);
  const dropLocaleSub = {
    3: new Set(['patternsShort', 'patternsLong', 'miscPatterns', 'quarters']),
    4: new Set(['currencyFormat', 'currencyFormat%accounting', 'currencyFormat%alphaNextToNumber', 'currencyFormat%noCurrency', 'percentFormat', 'scientificFormat']),
  };
  const txtFiles = [];
  for (const file of locs) {
    const loc = file.slice(0, -4);
    const alias = loc !== 'root' ? readTopLevelAlias(join(inDir, file), poolBuf, poolKeysStart, poolKeysTop) : null;
    const outTxt = join(txtDir, `${loc}.txt`);
    if (alias !== null) {
      writeFileSync(outTxt, `${loc}{\n    "%%ALIAS"{"${alias}"}\n}\n`);
    } else {
      const d = spawnSync(derbTool, ['-A', '-s', inDir, '-c', loc], { encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
      assert.equal(d.status, 0, d.stderr);
      writeFileSync(outTxt, stripResourceKeys(d.stdout, keepLocale, dropLocaleSub));
    }
    txtFiles.push(`${loc}.txt`);
  }
  const g1 = spawnSync(genrbTool, ['-q', '--writePoolBundle', '-d', outDir, ...txtFiles], { cwd: txtDir, encoding: 'utf8' });
  assert.equal(g1.status, 0, g1.stderr);
  const poolDir = join(tmp, 'ks-pool');
  mkdirSync(poolDir, { recursive: true });
  renameSync(join(outDir, 'pool.res'), join(poolDir, 'pool.res'));
  const g2 = spawnSync(genrbTool, ['-q', '--usePoolBundle', poolDir, '-d', outDir, ...txtFiles], { cwd: txtDir, encoding: 'utf8' });
  assert.equal(g2.status, 0, g2.stderr);
  renameSync(join(poolDir, 'pool.res'), join(outDir, 'pool.res'));
  if (hasSupp) {
    const d = spawnSync(derbTool, ['-A', '-s', inDir, '-c', 'supplementalData'], { encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
    assert.equal(d.status, 0, d.stderr);
    const keepSupp = new Set(['timeData', 'calendarData', 'codeMappings', 'weekData', 'weekData%variant', 'calendarPreferenceData', 'parentLocales', 'cldrVersion']);
    const suppTxt = join(tmp, 'supplementalData.txt');
    writeFileSync(suppTxt, stripResourceKeys(d.stdout, keepSupp, null));
    const gs = spawnSync(genrbTool, ['-q', '-d', outDir, suppTxt], { encoding: 'utf8' });
    assert.equal(gs.status, 0, gs.stderr);
  }
  const addRoot = join(tmp, 'ks-add-root.txt');
  writeFileSync(addRoot, readdirSync(outDir).filter(f => f.endsWith('.res')).join('\n') + '\n');
  const a1 = icupkg('-s', outDir, '-a', addRoot, datPath);
  assert.equal(a1.status, 0, a1.stderr);
  if (hasCurrPool) {
    const currOut = join(tmp, 'ks-curr', 'curr');
    mkdirSync(currOut, { recursive: true });
    const dc = spawnSync(derbTool, ['-A', '-s', join(inDir, 'curr'), '-c', 'root'], { encoding: 'utf8' });
    assert.equal(dc.status, 0, dc.stderr);
    const currTxt = join(tmp, 'curr-root.txt');
    writeFileSync(currTxt, dc.stdout);
    const gc = spawnSync(genrbTool, ['-q', '-d', currOut, currTxt], { encoding: 'utf8' });
    assert.equal(gc.status, 0, gc.stderr);
    const addCurr = join(tmp, 'ks-add-curr.txt');
    const rmCurrPool = join(tmp, 'ks-rm-curr.txt');
    writeFileSync(addCurr, 'curr/root.res\n');
    writeFileSync(rmCurrPool, 'curr/pool.res\n');
    const a2 = icupkg('-s', join(tmp, 'ks-curr'), '-a', addCurr, datPath);
    assert.equal(a2.status, 0, a2.stderr);
    const r2 = icupkg('-r', rmCurrPool, datPath);
    assert.equal(r2.status, 0, r2.stderr);
  }
  // For locale-filtered builds, repool zone/ and region/ so pool.res only holds kept locales.
  if (languages) {
    for (const tree of ['zone', 'region']) {
      const files = present.filter(it => it.startsWith(`${tree}/`) && it.endsWith('.res') && !it.endsWith('/pool.res') && !it.endsWith('/res_index.res'));
      if (!files.length || !present.includes(`${tree}/pool.res`)) continue;
      const tIn = join(tmp, `rp-${tree}-in`);
      const tTxt = join(tmp, `rp-${tree}-txt`);
      const tOut = join(tmp, `rp-${tree}-out`, tree);
      const tPool = join(tmp, `rp-${tree}-pool`);
      mkdirSync(tIn, { recursive: true });
      mkdirSync(tTxt, { recursive: true });
      mkdirSync(tOut, { recursive: true });
      mkdirSync(tPool, { recursive: true });
      const tExt = join(tmp, `rp-${tree}-ext.txt`);
      writeFileSync(tExt, [...files, `${tree}/pool.res`].join('\n') + '\n');
      assert.equal(icupkg('-x', tExt, '-d', tIn, datPath).status, 0);
      const treeIn = join(tIn, tree);
      const tPoolBuf = readFileSync(join(treeIn, 'pool.res'));
      const tPoolHdr = tPoolBuf.readUInt16LE(0);
      const tPoolIdxLen = tPoolBuf.readUInt32LE(tPoolHdr + 4) & 0xff;
      const tPoolKeysStart = tPoolHdr + (1 + tPoolIdxLen) * 4;
      const tPoolKeysTop = tPoolHdr + tPoolBuf.readUInt32LE(tPoolHdr + 8) * 4;
      const tTxts = [];
      for (const f of files) {
        const loc = basename(f, '.res');
        const alias = loc !== 'root' ? readTopLevelAlias(join(treeIn, `${loc}.res`), tPoolBuf, tPoolKeysStart, tPoolKeysTop) : null;
        const outTxt = join(tTxt, `${loc}.txt`);
        if (alias !== null) {
          writeFileSync(outTxt, `${loc}{\n    "%%ALIAS"{"${alias}"}\n}\n`);
        } else {
          const d = spawnSync(derbTool, ['-A', '-s', treeIn, '-c', loc], { encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
          assert.equal(d.status, 0, d.stderr);
          writeFileSync(outTxt, d.stdout.replace(/^(\s*)([A-Za-z0-9_%-]+:[A-Za-z0-9_:%-]+)(\s*\{)/gm, '$1"$2"$3'));
        }
        tTxts.push(`${loc}.txt`);
      }
      assert.equal(spawnSync(genrbTool, ['-q', '--writePoolBundle', '-d', tOut, ...tTxts], { cwd: tTxt, encoding: 'utf8' }).status, 0);
      renameSync(join(tOut, 'pool.res'), join(tPool, 'pool.res'));
      assert.equal(spawnSync(genrbTool, ['-q', '--usePoolBundle', tPool, '-d', tOut, ...tTxts], { cwd: tTxt, encoding: 'utf8' }).status, 0);
      renameSync(join(tPool, 'pool.res'), join(tOut, 'pool.res'));
      const tAdd = join(tmp, `rp-${tree}-add.txt`);
      writeFileSync(tAdd, [...files, `${tree}/pool.res`].join('\n') + '\n');
      assert.equal(icupkg('-s', join(tmp, `rp-${tree}-out`), '-a', tAdd, datPath).status, 0);
    }
  }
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
      stripBundleKeys(filtered, tmp);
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
