# Benchmarks

hermes-intl against the FormatJS polyfills an app ships today and, since 2026-12, FormatJS's
native Intl, on the same Hermes, in the same app. React Native 0.87.1, New Architecture, Hermes 250829098.0.17, release builds (Hermes
bytecode), locales en fr de pl ar.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../.github/assets/chart-interactions-dark.svg">
  <img alt="Real-world interactions on a Pixel 8a" src="../.github/assets/chart-interactions-light.svg" width="100%">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../.github/assets/chart-speedup-dark.svg">
  <img alt="Per-call speedup over FormatJS on a Pixel 8a" src="../.github/assets/chart-speedup-light.svg" width="100%">
</picture>

## Pixel 8a, against FormatJS's native Intl

Android 16, 2026-12-03, hermes-intl at `3a080e8` (0.4.0 and the NumberFormat, caching and
conformance changes after it). Three release builds of the [example app](../example/), arm64-v8a:
hermes-intl, the FormatJS polyfills and FormatJS's native
[`@formatjs/react-native-hermes-intl`](https://formatjs.github.io/docs/guides/hermes-intl) 0.3.1
(SDK 2.2.1). 5 rounds, the three builds alternated, the phone charging and cooled down to
thermal status 0 before each run ([pixel.sh](pixel.sh)). Medians.

### Startup, memory, size

| | hermes-intl | FormatJS native | FormatJS polyfills |
| --- | ---: | ---: | ---: |
| APK | **34.2 MB** | 54.3 MB | 34.5 MB |
| Native library | **11.1 MB** | 31.3 MB | |
| `Intl` setup at startup | **4.5 ms** | 49 ms | 24 ms |
| Cold start to first frame, `am start -W` | 166 ms | 159 ms | **146 ms** |
| Memory (PSS) at rest | **144 MB** | 158 MB | 145 MB |
| Memory (PSS) after the Bench run | **151 MB** | 201 MB | 160 MB |
| Default locale, phone set to French | **`fr-FR`** | `en` | `en` |

FormatJS's native library is linked into `libappmodules.so` (31.6 MB, against 0.3 MB without it).
The polyfills build also carries hermes-intl's native library, unused, as autolinking adds it to
every build. Android reports its first frame before the JS screen, so the cold start does not see
the setup.

### Per call

The **Bench** button ([suite.js](suite.js)); a "first" row is a single call, the others an average.

| Call | hermes-intl | FormatJS native | FormatJS polyfills |
| --- | ---: | ---: | ---: |
| PluralRules first new("pl") | **236 µs** | 240 µs | 493 µs |
| PluralRules new("pl") | 34.5 µs | **23.3 µs** | 187 µs |
| PluralRules select(integer) | 1.38 µs | **1.33 µs** | 260 µs |
| PluralRules select(decimal) | **1.15 µs** | 1.83 µs | 309 µs |
| PluralRules selectRange | **1.49 µs** | 2.22 µs | 524 µs |
| RelativeTimeFormat first new("pl") | **107 µs** | 3,627 µs | 3,460 µs |
| RelativeTimeFormat new("pl") | **1.85 µs** | 6.40 µs | 103 µs |
| RelativeTimeFormat first format | 35.7 µs | **32.4 µs** | 639 µs |
| RelativeTimeFormat format | **1.06 µs** | 1.28 µs | 292 µs |
| RelativeTimeFormat formatToParts | 3.84 µs | **2.85 µs** | 291 µs |
| ListFormat first new("pl") | **24.3 µs** | 141 µs | 482 µs |
| ListFormat new("pl") | **1.82 µs** | 2.16 µs | 97.6 µs |
| ListFormat format(3 items) | 1.72 µs | **0.77 µs** | 6.36 µs |
| ListFormat formatToParts(3 items) | 5.62 µs | **4.13 µs** | 6.95 µs |
| Locale first new("pl-PL-u-ca-gregory") | **158 µs** | 855 µs | 11,395 µs |
| Locale new(tag) | 19.4 µs | **0.51 µs** | 139 µs |
| Locale maximize() | 0.75 µs | **0.47 µs** | 63.9 µs |

### FormatJS's benchmark

The 33 cases FormatJS publishes to compare with hermes-intl, unchanged ([overlap.js](overlap.js)),
run on the phone. Median time per call, µs, English.

| Case | hermes-intl | FormatJS native | FormatJS polyfills |
| --- | ---: | ---: | ---: |
| `getCanonicalLocales` | **0.16** | 0.22 | 7.63 |
| `Locale.maximize` | 0.88 | **0.48** | 61.5 |
| `PluralRules.select` | **0.59** | 0.60 | 233 |
| `PluralRules.select(decimal)` | **0.60** | 0.79 | 250 |
| `PluralRules.select(string)` | 1.93 | **1.12** | 248 |
| `PluralRules.select(ordinal)` | **0.60** | 0.61 | 234 |
| `PluralRules.select(ru)` | **0.63** | **0.63** | 236 |
| `PluralRules.selectRange` | **1.12** | 1.96 | 461 |
| `ListFormat.format` | 1.81 | **0.84** | 6.47 |
| `ListFormat.formatToParts` | 6.12 | **4.59** | 7.00 |
| `RelativeTimeFormat.format` | **0.91** | 1.24 | 251 |
| `RelativeTimeFormat.formatToParts` | 3.25 | **2.61** | 247 |
| `RelativeTimeFormat.format(decimal)` | **0.97** | 1.36 | 305 |
| `RelativeTimeFormat.format(auto)` | 0.75 | **0.71** | 1.36 |
| `Locale.new` | 0.69 | **0.55** | 39.3 |
| `Locale.new(options)` | 6.25 | **3.09** | 44.2 |
| `Locale.new(zh-HK)` | 0.72 | **0.56** | 46.1 |
| `Locale.new.language` | 0.87 | **0.86** | 39.6 |
| `Locale.new.toString` | 0.80 | **0.73** | 37.0 |
| `Locale.language` | **0.13** | 0.25 | 1.11 |
| `Locale.new(Locale)` | **0.72** | 0.75 | 36.0 |
| `Locale.new(diverse)` | 2.27 | **2.25** | 89.3 |
| `Locale.new(long)` | 3.78 | **2.54** | 260 |
| `PluralRules.new` | 3.26 | **2.98** | 75.0 |
| `PluralRules.new(options)` | **3.51** | 6.30 | 66.4 |
| `ListFormat.new` | **1.55** | 2.67 | 62.1 |
| `ListFormat.new(default)` | **1.23** | 1.75 | 58.2 |
| `ListFormat.new(array)` | **2.05** | 3.97 | 60.5 |
| `ListFormat.new(options)` | **1.44** | 5.31 | 63.2 |
| `ListFormat.new(fallback)` | **1.50** | 3.88 | 249 |
| `ListFormat.new(unsupported)` | **1.43** | 3.89 | 163 |
| `RelativeTimeFormat.new` | **1.89** | 7.13 | 68.4 |
| `RelativeTimeFormat.new(fallback)` | **1.92** | 8.85 | 262 |

### Correctness

The corpus gives `713fb2ce` with hermes-intl, as on iOS and the test host. FormatJS's native Intl
gives `4a3813b4`, its polyfills `527cd73b`. For `Intl.NumberFormat`, 5,702 outputs (20 locales,
19 option sets, 13 values) match V8 (Node 22) in 5,565 cases with hermes-intl and 3,733 with
Hermes's own Android `NumberFormat`, which it replaces. The rest are CLDR 48 data and cases where V8
is wrong or ambiguous.

## Pixel 8a, against the FormatJS polyfills

Android 16, 60 Hz, 2026-09-30. The [example app](../example/) built twice (hermes-intl and
FormatJS), runs alternated. Battery held at 80 % (not charging), phone cooled down first:
thermal status 0 for the interactions, 1 (light) for memory, cold start and per-call runs.

### Real-world interactions

Median of 3 runs, each timed from the tap or keystroke to the last row rendered.

| | hermes-intl | FormatJS | |
| --- | --- | --- | --- |
| Open a 20-row notification screen, first time | **37 ms** | 79 ms | 2.1× |
| Open a 20-row notification screen, again | **42 ms** | 79 ms | 1.9× |
| Switch language EN → FR, visible feed | **32 ms** | 64 ms | 2.0× |
| Switch language FR → PL, visible feed | **34 ms** | 63 ms | 1.9× |
| Search, worst keystroke | **42 ms** | 63 ms | 1.5× |
| Fast scroll 5 s, worst frame | **37 ms** | 77 ms | 2.1× |
| Startup to first screen | **77 ms** | 105 ms | 1.4× |
| 10,000 notifications, `Intl` calls only | **87 ms** | 9,340 ms | 107× |
| 10,000 notifications, i18next + `Intl` | **1,320 ms** | 16,258 ms | 12× |

A frame is 16.7 ms: each FormatJS interaction drops 1 to 3 more frames. The scroll frame rate is
not shown: Android paced both builds at 30 or 60 FPS from one run to the next, even at rest.

### Per call

Median of 3 runs of [suite.js](suite.js) on the device (the example app's **Bench** button).

| Call | hermes-intl | FormatJS | |
| --- | --- | --- | --- |
| PluralRules `select` (integer) | **1.3 µs** | 672 µs | 506× |
| PluralRules `select` (decimal) | **1.1 µs** | 911 µs | 821× |
| PluralRules `selectRange` | **2.0 µs** | 1,102 µs | 556× |
| PluralRules first `new` | **364 µs** | 2,572 µs | 7× |
| RelativeTimeFormat `format` | **1.6 µs** | 744 µs | 456× |
| RelativeTimeFormat `formatToParts` | **6.1 µs** | 823 µs | 134× |
| RelativeTimeFormat first `new` | **41 µs** | 6,516 µs | 159× |
| ListFormat `format` (3 items) | **1.3 µs** | 17 µs | 13× |
| ListFormat `formatToParts` (3 items) | **8.0 µs** | 18 µs | 2.3× |
| Locale first `new` | **140 µs** | 28,621 µs | 205× |
| Locale `new` | **29 µs** | 478 µs | 16× |
| Locale `maximize()` | **4.5 µs** | 207 µs | 46× |

`ListFormat` gains the least: joining three strings is cheap in JS, and our cost is the JSI
crossing plus decoding the packed parts.

### Startup, memory, size

| | hermes-intl | FormatJS |
| --- | --- | --- |
| `Intl` setup at startup (median of 3) | **1.4 ms** | 20 ms |
| Cold start to first frame, `am start -W` (median of 10) | 161 ms | **156 ms** |
| Memory (PSS) at rest, median of 3 | **128.1 MB** | 131.2 MB |
| Memory (PSS) after using 4 languages, median of 3 | **131.5 MB** | 136.4 MB |
| JS bundle (Hermes bytecode) | **1,255 KB** | 1,655 KB |
| Native library (arm64-v8a) | +1.65 MB | |

Android reports the same cold start for both: its first frame comes before the JS screen. The
FormatJS build also contains hermes-intl's native library (autolinking adds it to both builds),
loaded but unused, so a real FormatJS app uses slightly less memory than shown.

### Flashlight

[Flashlight](https://github.com/bamlab/flashlight) measures the app from the outside (CPU per
thread, UI frame rate, RAM) and gives a score out of 100. 5 iterations per scenario and build,
averaged ([flashlight.js](flashlight.js)).

| Scenario | | Score | JS thread CPU | Total CPU | Time with the JS thread above 90 % | RAM |
| --- | --- | --- | --- | --- | --- | --- |
| Fast scroll, 5 s | hermes-intl | **94** | **46 %** | 87 % | **0 s** | **223 MB** |
| | FormatJS | 62 | 52 % | **84 %** | 3.6 s | 227 MB |
| Startup | hermes-intl | 99 | **8 %** | **31 %** | 0 s | **197 MB** |
| | FormatJS | **100** | 12 % | 44 % | 0 s | 203 MB |
| Open a screen, 4 languages, search | hermes-intl | 100 | **12 %** | **38 %** | 0 s | **204 MB** |
| | FormatJS | 100 | 16 % | 42 % | 0 s | 210 MB |

During a fast scroll, FormatJS keeps the JS thread saturated for 3.6 of the 5 seconds, which is
what drops its score. The UI thread holds 60 FPS in every run: the cost lands on the JS thread.

### Correctness

The corpus ([corpus.js](corpus.js), 2,656 cases) gives `713fb2ce` with hermes-intl, the same hash
as iOS and the macOS test host (`corpus.hash`, checked in CI). FormatJS gives `527cd73b` on
Android and `a1690ca5` on iOS: its output depends on the platform.

### Re-run on 2026-10-01

The same phone and builds of 0.1.0 the next day, charging, thermal status 0, medians of 3
alternated runs. Both builds ran faster than above, hermes-intl by up to 2 times and FormatJS by 2 to
4 times, so the ratios are lower. These are the numbers in the demo video.

| | hermes-intl | FormatJS | |
| --- | --- | --- | --- |
| PluralRules `select` (integer) | **1.32 µs** | 267 µs | 202× |
| PluralRules `select` (decimal) | **1.09 µs** | 316 µs | 289× |
| PluralRules `selectRange` | **1.45 µs** | 558 µs | 385× |
| RelativeTimeFormat `format` | **0.98 µs** | 312 µs | 318× |
| RelativeTimeFormat `formatToParts` | **3.80 µs** | 312 µs | 82× |
| ListFormat `format` (3 items) | **0.81 µs** | 6.9 µs | 8.5× |
| Locale first `new` | **95 µs** | 11,973 µs | 126× |
| Locale `maximize()` | **2.3 µs** | 65 µs | 29× |
| Open a 20-row screen, first time | **45 ms** | 82 ms | 1.8× |
| 10,000 notifications, `Intl` calls only | **75 ms** | 6,665 ms | 89× |

The per-call and 10,000-notification runs were screen-recorded. For the last row the display was
forced to its peak refresh rate in both builds; at the default rate it gave 80 ms vs 6,009 ms (75×).

## Reproduce

- Per call and corpus: the **Bench** button in the example app, or on the macOS host
  `host/build/hi-host bench/suite.js bench/bench.js` (see [CONTRIBUTING.md](../.github/CONTRIBUTING.md)).
- Interactions: the example app's buttons (open screen, EN/FR/PL, ▶ search, auto-scroll, stress).
- Cold start, memory and the Bench rows of the three builds in one go: `bench/pixel.sh <out dir> [rounds]`
  with `example/dist/{hermes-intl,formatjs,fjsnative}.apk` (see [example/](../example/)).
- Cold start: `adb shell am start -W -n com.intldemo/.MainActivity` after `am force-stop`.
- Memory: `adb shell dumpsys meminfo com.intldemo`, TOTAL PSS.
- Flashlight: `cd bench && bun install`, then `node flashlight.js <startup|scroll|usage> <bundle id>`
  for each build, and `node flashlight-summary.js`.
- Charts: update the numbers in [charts.mjs](charts.mjs) and run `node bench/charts.mjs`.

## Simulators and emulator

These run on an Apple Silicon Mac: absolute numbers are faster than a phone, the ratios are the
point. On a Mac, scrolling holds 60 FPS in both builds; the difference shows on a phone.

### iOS simulator (iPhone 16 / 16 Plus, iOS 18.5)

| | hermes-intl | FormatJS |
| --- | --- | --- |
| `Intl` setup at startup | **0.15 to 1.4 ms** | 10 ms |
| Open a 20-row screen (first / again) | **19 / 9.6 ms** | 31 / 27 ms |
| Switch language (EN → FR / FR → PL) | **7.9 / 7.9 ms** | 34 / 26 ms |
| Search, worst keystroke | **11 ms** | 34 ms |
| 10,000 notifications, `Intl` calls only | **46 ms** | 4,760 ms |
| 10,000 notifications, i18next + `Intl` | **503 ms** | 7,912 ms |
| PluralRules `select` | **0.52 µs** | 211 µs |
| PluralRules `selectRange` | **0.89 µs** | 416 µs |
| RelativeTimeFormat `format` | **1.3 to 1.4 µs** | 209 µs |
| RelativeTimeFormat `formatToParts` | **3.2 to 3.4 µs** | 208 µs |
| ListFormat `format` (3 items) | **1.8 µs** | 4.9 µs |
| Locale first `new` | **52 to 89 µs** | 7,280 µs |
| Locale `maximize()` | **7.6 to 8.2 µs** | 22 µs |
| JS bundle (`main.jsbundle`) | **1,307 KB** | 1,735 KB |

### Android emulator (arm64, API 36)

| | hermes-intl | FormatJS |
| --- | --- | --- |
| `Intl` setup at startup | **0.18 to 7 ms** | 17 to 92 ms |
| 10,000 notifications, `Intl` calls only | **65 ms** | 6,660 ms |
| 10,000 notifications, i18next + `Intl` | **577 ms** | 9,899 ms |
| PluralRules `select` | **0.8 to 1.2 µs** | 244 to 252 µs |
| RelativeTimeFormat `format` | **1.9 to 2.8 µs** | 257 to 281 µs |
| ListFormat `formatToParts` | 6.4 to 6.8 µs | **4.4 to 4.6 µs** |
| Locale first `new` | **67 to 110 µs** | 6,450 to 6,970 µs |
| Locale `maximize()` | **8.0 to 9.4 µs** | 49 to 60 µs |

## Conformance: test262

Shipped configuration (514 locales), Hermes 250829098.0.17 with its Apple `Intl`, test262 pinned
at `7ab7fafa` (`scripts/test262.sh`, run in CI). Each test runs in sloppy and strict mode:

| Suite | Pass | Expected failures | Skipped |
| --- | --- | --- | --- |
| `intl402/PluralRules` | 102 | 2 | 1 |
| `intl402/RelativeTimeFormat` | 158 | 0 | 1 |
| `intl402/ListFormat` | 160 | 0 | 1 |
| `intl402/Locale` (incl. Locale Info) | 344 | 0 | 1 |
| `intl402/Intl/getCanonicalLocales` | 76 | 0 | 0 |
| `intl402/NumberFormat`, `Number`, `BigInt` (iOS's NumberFormat) | 536 | 0 | 1 |
| `intl402/Intl/supportedValuesOf` | 42 | 6 | 1 |
| `intl402/Segmenter` | 154 | 0 | 2 |
| `intl402/DisplayNames` | 112 | 0 | 1 |
| `intl402/DurationFormat` | 208 | 0 | 6 |
| **Total** | **1,892** runs | **8** runs | **15** files |

- Skipped: `proto-from-ctor-realm.js` in each folder needs `$262.createRealm`, and the tests that
  need Temporal (`calendars-required-by-intl-era-monthcode.js` and 6 `DurationFormat` tests that
  pass a `Temporal.Duration`).
- Expected failures (`host/test262-expected-failures.txt`), each in both modes:
  - `PluralRules/prototype/resolvedOptions/plural-categories-order.js` checks "gv" (Manx), which is
    not in the recommended locale set.
  - `Intl/supportedValuesOf`: 2 tests check Hermes's own constructors on Apple platforms, whose
    `Collator` echoes any collation and whose `DateTimeFormat` leaves `numberingSystem` out of
    `resolvedOptions`. In a third, `DisplayNames` names 145 historic currencies that
    `supportedValuesOf` leaves out, as V8 does.

## Correctness against V8

Node 22 (ICU 77, CLDR 47) on the same corpus:

- ListFormat: identical on all 225 cases.
- RelativeTimeFormat: identical except 4 French year phrases where CLDR changed ("l’an dernier"
  vs "l’année dernière"), and `numeric: "auto"` with 0.9999: V8 rounds first and says
  "tomorrow", the spec keys on `ToString(value)` and we say "in 1 day".
- Locale: identical except `new Intl.Locale("und-150").language`, undefined in V8 and "und" in
  the spec.
- FormatJS selects plurals of decimals on the integer part ([formatjs-plurals.js](formatjs-plurals.js)):

  | | V8 and hermes-intl | FormatJS |
  | --- | --- | --- |
  | `new Intl.PluralRules('ar').select(1.5)` | other | one |
  | `new Intl.PluralRules('ar').select(2.5)` | other | two |
  | `new Intl.PluralRules('en', { type: 'ordinal' }).select(1.5)` | other | one |

  So "in 1.5 seconds" in Arabic reads "in one second".

## Package

| | |
| --- | --- |
| npm tarball | 31.6 MB packed, 65.8 MB unpacked, 32 files |
| Locales | ICU4X recommended set, 514 ([list](../rust/locales/recommended.txt)) |
| Native size | Android 11.13 MB arm64-v8a, 10.33 MB armeabi-v7a, 11.20 MB x86_64, 10.58 MB x86; iOS 10.59 MB device |
| Native size, 5 locales | Android 3.50 MB arm64-v8a, 3.31 MB armeabi-v7a; iOS 4.17 MB |
| JS shell | 73 KB source, 66 KB bytecode |
| Tested | React Native 0.87.1 and Expo SDK 57 (React Native 0.86.3, `expo prebuild`), Android and iOS release builds, debug with Metro reloads |

## Also found

- Hermes's `NumberFormat` ignores `-u-nu-` on Apple platforms and has no `formatToParts` on iOS.
- FormatJS's current polyfills need `@babel/plugin-transform-class-static-block` to build with
  React Native's Babel preset.
- ICU4X gaps filled in the package: no RelativeTimeFormat C binding, number parts flattened in
  relative-time output, 5 to 8 letter language subtags, `-u-` value aliases, "und" in likely
  subtags, root symbols for an explicit `-u-nu-arab`, digits of the numbering systems no shipped
  locale defaults to, a currency symbol equal to its code replaced by an ancestor's, only the default calendar per region, no
  hour-cycle data.

## Not measured yet

A low-end Android phone (a Redmi, for example).
