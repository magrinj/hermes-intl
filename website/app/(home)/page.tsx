import type { CSSProperties } from 'react';
import Link from 'next/link';
import { LogoMark } from '@/components/logo';
import { Install } from '@/components/landing/install';
import { BlurWord } from '@/components/landing/blur-word';
import { CountUp } from '@/components/landing/count-up';
import { LocaleDemo } from '@/components/landing/locale-demo';
import { Reveal } from '@/components/landing/reveal';
import { Stars } from '@/components/landing/stars';
import { ThemeToggle } from '@/components/landing/theme-toggle';
import { basePath, githubUrl } from '@/lib/shared';

const STATS = [
  ['1,892', 'of 1,900 test262 runs'],
  ['4.5 ms', 'setup, Pixel 8a'],
  ['514', 'locales'],
];

// Pixel 8a, medians of 5 alternated runs, 2026-12-03 (bench/README.md). Widths in % of the larger.
const BARS: [string, string, string, number][] = [
  ['APK size, arm64-v8a', '34.2 MB', '54.3 MB', 63],
  ['Intl setup at startup', '4.5 ms', '49 ms', 9],
  ['Memory (PSS) after the benchmark', '151 MB', '201 MB', 75],
  ['First new RelativeTimeFormat("pl")', '107 µs', '3,627 µs', 3],
];

const PACKAGES = [
  'intl-pluralrules', 'intl-relativetimeformat', 'intl-listformat', 'intl-segmenter',
  'intl-displaynames', 'intl-durationformat', 'intl-locale', 'intl-getcanonicallocales',
];

const PILLARS = [
  ['Fast', 'Rust and ICU4X behind a few JSI host functions, locale data compiled in and loaded on first use.'],
  ['Correct', 'Checked against test262 and V8. The few places it differs are documented, one by one.'],
  ['The same everywhere', 'Byte-identical output on iOS and Android, from the same CLDR 48 data on both.'],
];

const API = [
  ['Intl.PluralRules', 'select, selectRange, compact', 'api/plural-rules'],
  ['Intl.RelativeTimeFormat', 'numeric: "auto", formatToParts', 'api/relative-time-format'],
  ['Intl.ListFormat', 'conjunction, disjunction, unit', 'api/list-format'],
  ['Intl.Segmenter', 'graphemes, words, sentences', 'api/segmenter'],
  ['Intl.DisplayNames', 'languages, regions, currencies', 'api/display-names'],
  ['Intl.DurationFormat', 'long to digital, exact units', 'api/duration-format'],
  ['Intl.Locale', 'maximize, getWeekInfo and more', 'api/locale'],
  ['Intl.NumberFormat', 'formatRange, roundingMode', 'api/number-format'],
];

const kicker = 'rv font-mono text-[14px] text-fg3';
const h2 = 'rv disp m-0 text-[40px] leading-[0.98] sm:text-[52px] lg:text-[68px]';
const lead = 'rv m-0 text-[18px] leading-[1.6] text-fg2';

/** Stagger index for the entrance and reveal delays in global.css. */
const i = (n: number) => ({ '--i': n }) as CSSProperties;

function Brackets({ size, width, color = 'border-acc' }: { size: number; width: number; color?: string }) {
  const k = `corner absolute ${color}`;
  const s = { width: size, height: size };
  return (
    <>
      <span className={`${k} c-tl left-0 top-0`} style={{ ...s, borderLeftWidth: width, borderTopWidth: width }} />
      <span className={`${k} c-tr right-0 top-0`} style={{ ...s, borderRightWidth: width, borderTopWidth: width }} />
      <span className={`${k} c-bl bottom-0 left-0`} style={{ ...s, borderLeftWidth: width, borderBottomWidth: width }} />
      <span className={`${k} c-br bottom-0 right-0`} style={{ ...s, borderRightWidth: width, borderBottomWidth: width }} />
    </>
  );
}

export default function HomePage() {
  return (
    <>
      <header className="enter wrap flex items-center justify-between gap-4 py-6">
        <Link href="/" className="flex items-center gap-2.5">
          <LogoMark size={40} />
          <span className="text-[19px] font-medium">hermes-intl</span>
        </Link>
        <nav className="flex items-center gap-3 text-[16px] sm:gap-6">
          <Link href="/docs" className="hidden text-fg2 transition-colors hover:text-fg sm:inline">Docs</Link>
          <Link href="/docs/api/plural-rules" className="hidden text-fg2 transition-colors hover:text-fg md:inline">API</Link>
          <Link href="/docs/benchmarks" className="hidden text-fg2 transition-colors hover:text-fg md:inline">Benchmarks</Link>
          <a href={`${githubUrl}/blob/main/CHANGELOG.md`} className="hidden text-fg2 transition-colors hover:text-fg lg:inline">Changelog</a>
          <ThemeToggle />
          <a href={githubUrl} className="press flex min-h-11 items-center gap-2 rounded-[10px] bg-inv px-4 font-medium text-inv-fg">
            GitHub <Stars />
          </a>
        </nav>
      </header>

      <section className="wrap grid items-end gap-14 pb-24 pt-12 lg:grid-cols-2 lg:pt-[72px]">
        <div className="flex min-w-0 flex-col gap-7">
          <span className="enter flex items-center gap-2.5 font-mono text-[14px] text-fg2" style={i(1)}>
            <span className="size-2 rounded-full bg-green" />
            native Intl for Hermes · ICU4X · iOS and Android
          </span>
          <h1 className="disp m-0 text-[52px] leading-[0.96] sm:text-[76px] xl:text-[104px]">
            <span className="enter glyph-room inline-block" style={i(2)}>
              A heavy <BlurWord when="load">polyfill,</BlurWord>
            </span>
            <br />
            <span className="enter relative inline-block px-[0.17em] py-1 text-acc" style={i(3)}>
              <Brackets size={14} width={3} />
              a native Intl.
            </span>
          </h1>
          <p className={`enter ${lead.replace('rv ', '')} max-w-[560px] text-[19px]`} style={i(4)}>
            PluralRules, RelativeTimeFormat, ListFormat, Segmenter, DisplayNames, DurationFormat, Locale and NumberFormat for React Native’s Hermes, backed by ICU4X. Import it once: the standard <span className="font-mono text-fg">Intl</span> does the rest.
          </p>
          <div className="enter flex flex-wrap items-center gap-3" style={i(5)}>
            <Install />
            <Link href="/docs/installation" className="press group flex min-h-[52px] items-center gap-1.5 rounded-[10px] bg-inv px-[22px] text-[17px] font-medium text-inv-fg">
              Read the quick start
              <span className="transition-transform duration-200 group-hover:translate-x-0.5">→</span>
            </Link>
          </div>
          <span className="enter font-mono text-[13px] text-fg3" style={i(6)}>React Native 0.86+ · New Architecture · Expo dev builds · MIT</span>
        </div>
        <div className="flex flex-col gap-7 pb-2">
          <div className="enter flex items-end gap-5 border-b border-line pb-7" style={i(4)}>
            <span className="disp text-[72px] leading-[0.85] sm:text-[96px] xl:text-[128px]"><CountUp to={800} />×</span>
            <span className="pb-1.5 font-mono text-[14px] leading-[1.5] text-fg2">faster plurals than<br />the FormatJS polyfills</span>
          </div>
          <div className="grid grid-cols-3 gap-5">
            {STATS.map(([value, label], n) => (
              <div key={label} className="enter flex flex-col gap-1.5" style={i(6 + n)}>
                <span className="disp text-[30px] leading-none sm:text-[40px]">{value}</span>
                <span className="font-mono text-[13px] text-fg3">{label}</span>
              </div>
            ))}
          </div>
        </div>
      </section>

      <Reveal as="section" className="wrap pb-[120px]">
        <div className="rv">
          <LocaleDemo />
        </div>
      </Reveal>

      <Reveal as="section" className="wrap grid gap-12 pb-[120px] lg:grid-cols-2">
        <div className="flex flex-col gap-5">
          <span className={kicker}>01 · benchmarks</span>
          <h2 className={h2} style={i(1)}>
            Measured on a Pixel 8a, not on a <BlurWord when="reveal">laptop.</BlurWord>
          </h2>
          <p className={lead} style={i(2)}>
            Release builds of the same app, medians of 5 alternated runs. Against FormatJS’s own native Intl, the gap is on startup, memory and first use; once warm, both are fast.
          </p>
          <Link href="/docs/benchmarks" className="rv group font-mono text-[14px] text-acc" style={i(3)}>
            Every number and how to reproduce <span className="inline-block transition-transform duration-200 group-hover:translate-x-1">→</span>
          </Link>
        </div>
        <div className="flex flex-col gap-[26px]">
          <div className="rv flex gap-5 font-mono text-[14px]" style={i(1)}>
            <span className="flex items-center gap-2"><span className="size-3 rounded-[3px] bg-green" />hermes-intl</span>
            <span className="flex items-center gap-2 text-fg2"><span className="size-3 rounded-[3px] bg-them" />FormatJS native</span>
          </div>
          {BARS.map(([label, ours, theirs, width], n) => (
            <div key={label} className="rv flex flex-col gap-2" style={i(n + 2)}>
              <span className="text-[16px]">{label}</span>
              <div className="grid grid-cols-[minmax(0,1fr)_92px] items-center gap-x-3 gap-y-2">
                <div className="h-3 rounded-[3px] bg-track">
                  <div className="bar h-3 rounded-[3px] bg-green" style={{ width: `${width}%`, ...i(n * 2 + 1) }} />
                </div>
                <span className="fade text-right font-mono text-[14px]" style={i(n * 2 + 1)}>{ours}</span>
                <div className="h-3 rounded-[3px] bg-track">
                  <div className="bar h-3 w-full rounded-[3px] bg-them" style={i(n * 2)} />
                </div>
                <span className="fade text-right font-mono text-[14px] text-fg3" style={i(n * 2)}>{theirs}</span>
              </div>
            </div>
          ))}
        </div>
      </Reveal>

      <Reveal as="section" className="wrap grid items-center gap-12 pb-[120px] lg:grid-cols-2">
        <div className="flex flex-col gap-5">
          <span className={kicker}>02 · drop-in</span>
          <h2 className={h2} style={i(1)}>One import. Eight packages gone.</h2>
          <p className={lead} style={i(2)}>
            It installs the standard constructors, so i18next, react-intl and Luxon pick it up unchanged. Your app ships about 400 KB less JavaScript.
          </p>
          <Link href="/docs/migrating-from-formatjs" className="rv group font-mono text-[14px] text-acc" style={i(3)}>
            Migrate from FormatJS <span className="inline-block transition-transform duration-200 group-hover:translate-x-1">→</span>
          </Link>
        </div>
        <pre className="rv m-0 overflow-x-auto rounded-[14px] bg-night-2 p-7 font-mono text-[14.5px] leading-[1.75] text-snow-3" style={i(2)}>
          <span className="add block text-green">+ import &apos;hermes-intl&apos;;</span>
          {PACKAGES.map((p, n) => (
            <span key={p} className="pkg block" style={i(n)}>- @formatjs/{p}</span>
          ))}
        </pre>
      </Reveal>

      <Reveal as="section" className="wrap flex flex-col gap-12 pb-[120px]">
        <div className="grid gap-10 md:grid-cols-3">
          {PILLARS.map(([title, body], n) => (
            <div key={title} className="rv flex flex-col gap-2.5" style={i(n)}>
              <h3 className="disp m-0 text-[30px]">{title}</h3>
              <p className="m-0 text-[16.5px] leading-[1.6] text-fg2">{body}</p>
            </div>
          ))}
        </div>
        <div className="grid overflow-hidden rounded-[14px] bg-panel shadow-[inset_0_0_0_1px_var(--hi-line)] sm:grid-cols-2 lg:grid-cols-4">
          {API.map(([name, note, slug], n) => (
            <Link key={name} href={`/docs/${slug}`} className="rv card flex flex-col gap-1.5 px-[26px] py-6 shadow-[inset_-1px_-1px_0_var(--hi-line)] transition-colors hover:bg-[var(--hi-line)]" style={i(n + 3)}>
              <span className="flex items-center justify-between gap-2 font-mono text-[15px]">
                {name}
                <span className="arrow text-acc" aria-hidden="true">→</span>
              </span>
              <span className="text-[14.5px] text-fg3">{note}</span>
            </Link>
          ))}
        </div>
      </Reveal>

      <section className="bg-night text-snow">
        <Reveal className="wrap grid items-end gap-10 py-24 lg:grid-cols-2">
          <h2 className="rv disp m-0 text-[44px] leading-[0.96] sm:text-[64px] lg:text-[80px]">
            Every locale, <span className="whitespace-nowrap text-green"><BlurWord when="focus">in focus.</BlurWord></span>
          </h2>
          <div className="flex flex-col gap-3">
            <Link href="/docs/installation" className="rv press flex min-h-[52px] items-center justify-center rounded-[10px] bg-green text-[17px] font-medium text-night" style={i(2)}>
              Read the quick start
            </Link>
            <a href={`${basePath}/llms.txt`} className="rv press flex min-h-[52px] items-center justify-center rounded-[10px] text-[17px] shadow-[inset_0_0_0_1px_rgba(255,255,255,0.2)] transition-colors hover:bg-white/5" style={i(3)}>
              Give your agent the docs (llms.txt)
            </a>
          </div>
        </Reveal>
        <Reveal as="footer" className="wrap">
          <div className="rule h-px bg-white/12" />
          <div className="flex flex-wrap justify-between gap-4 py-7 text-[14px] text-snow-3">
            <span className="rv" style={i(1)}>
              MIT. Made by <a href="https://www.linkedin.com/in/jeremy-magrin/" className="text-snow hover:underline">Jérémy Magrin</a>, part of{' '}
              <a href="https://useffect.sh" className="text-snow hover:underline">useffect.sh</a>. Not affiliated with Meta.
            </span>
            <span className="flex gap-[22px] font-mono">
              {[['github', githubUrl], ['npm', 'https://www.npmjs.com/package/hermes-intl'], ['llms.txt', `${basePath}/llms.txt`]].map(([label, href], n) => (
                <a key={label} href={href} className="rv text-snow-2 transition-colors hover:text-snow" style={i(n + 2)}>{label}</a>
              ))}
            </span>
          </div>
        </Reveal>
      </section>
    </>
  );
}
