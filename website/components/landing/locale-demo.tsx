'use client';
import { useEffect, useRef, useState, type CSSProperties } from 'react';

// Outputs of hermes-intl on the macOS Hermes host, identical on iOS and Android.
const OUTPUTS = {
  en: ['other', 'yesterday', 'Anna, Omar, and Yuki', '1.2M'],
  pl: ['few', 'wczoraj', 'Anna, Omar i Yuki', '1,2 mln'],
  fr: ['other', 'hier', 'Anna, Omar et Yuki', '1,2 M'],
  ar: ['few', 'أمس', 'Anna وOmar وYuki', '1.2 مليون'],
  ja: ['other', '昨日', 'Anna、Omar、Yuki', '123万'],
} as const;
type Locale = keyof typeof OUTPUTS;
const LOCALES = Object.keys(OUTPUTS) as Locale[];

const CODE: [string, string][] = [
  ['new Intl.PluralRules(', ').select(3)'],
  ['new Intl.RelativeTimeFormat(', ", { numeric: 'auto' }).format(-1, 'day')"],
  ['new Intl.ListFormat(', ").format(['Anna', 'Omar', 'Yuki'])"],
  ['new Intl.NumberFormat(', ", { notation: 'compact' }).format(1234567)"],
];

const STEP = 2800;
const corner = 'cnr absolute size-[22px] border-snow-3';

export function LocaleDemo() {
  const [locale, setLocale] = useState<Locale>('pl');
  // Cycles through the locales while on screen, until the first click.
  const [auto, setAuto] = useState(true);
  const [visible, setVisible] = useState(false);
  const ref = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const io = new IntersectionObserver(([e]) => setVisible(e.isIntersecting), { threshold: 0.4 });
    if (ref.current) io.observe(ref.current);
    return () => io.disconnect();
  }, []);

  const playing = auto && visible;
  useEffect(() => {
    if (!playing || matchMedia('(prefers-reduced-motion: reduce)').matches) return;
    const id = setTimeout(() => setLocale((l) => LOCALES[(LOCALES.indexOf(l) + 1) % LOCALES.length]), STEP);
    return () => clearTimeout(id);
  }, [playing, locale]);

  return (
    <div ref={ref} className="relative flex flex-col gap-8 rounded-[14px] bg-night-2 px-5 pb-8 pt-12 text-snow sm:px-12 sm:pb-12 sm:pt-14">
      <span className={`${corner} c-tl left-3.5 top-3.5 border-l-2 border-t-2`} />
      <span className={`${corner} c-tr right-3.5 top-3.5 border-r-2 border-t-2`} />
      <span className={`${corner} c-bl bottom-3.5 left-3.5 border-b-2 border-l-2`} />
      <span className={`${corner} c-br bottom-3.5 right-3.5 border-b-2 border-r-2`} />
      <div className="flex flex-wrap items-center justify-between gap-4">
        <span className="flex items-center gap-2.5 font-mono text-[14px] text-snow-2">
          <span className="size-2 rounded-full bg-green" />
          same code, locale <span key={locale} className="swap text-green">{locale}</span> · identical on iOS and Android
        </span>
        <div role="group" aria-label="Locale" className="flex flex-wrap gap-2">
          {LOCALES.map((l) => (
            <button
              key={l}
              type="button"
              aria-pressed={l === locale}
              onClick={() => { setAuto(false); setLocale(l); }}
              className={`press relative min-h-11 overflow-hidden rounded-full px-4 font-mono shadow-[inset_0_0_0_1px_rgba(255,255,255,0.12)] transition-colors duration-200 ${l === locale ? 'bg-snow text-night' : 'text-snow-2 hover:text-snow'}`}
            >
              {l}
              {playing && l === locale && (
                <span key={locale} className="timer absolute inset-x-3 bottom-1.5 h-0.5 rounded-full bg-green" style={{ '--t': `${STEP}ms` } as CSSProperties} />
              )}
            </button>
          ))}
        </div>
      </div>
      <div className="grid gap-3 lg:grid-cols-2">
        {CODE.map(([before, after], i) => (
          <div key={before} className="flex min-w-0 flex-col gap-2.5 rounded-[10px] bg-night px-6 py-[22px]">
            <code className="font-mono text-[14px] text-snow-3 [overflow-wrap:anywhere]">
              {before}
              <span key={locale} className="swap swap-flat inline-block text-snow" style={{ '--i': i } as CSSProperties}>&apos;{locale}&apos;</span>
              {after}
            </code>
            <span key={locale} className="swap disp text-[34px] leading-[1.1]" dir="auto" style={{ '--i': i + 1 } as CSSProperties}>
              {OUTPUTS[locale][i]}
            </span>
          </div>
        ))}
      </div>
    </div>
  );
}
