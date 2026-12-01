# Benchmarks

hermes-intl against the FormatJS polyfills an app ships today, on the same Hermes, in the same
app. React Native 0.87.1, New Architecture, Hermes 250829098.0.17, release builds (Hermes
bytecode), locales en fr de pl ar.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../.github/assets/chart-interactions-dark.svg">
  <img alt="Real-world interactions on a Pixel 8a" src="../.github/assets/chart-interactions-light.svg" width="100%">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../.github/assets/chart-speedup-dark.svg">
  <img alt="Per-call speedup over FormatJS on a Pixel 8a" src="../.github/assets/chart-speedup-light.svg" width="100%">
</picture>

## Pixel 8a

Android 16, 60 Hz, 2026-09-30. The [example app](../example/) built twice (hermes-intl and
FormatJS), runs alternated. Battery held at 80 % (not charging), phone cooled down first:
thermal status 0 for the interactions, 1 (light) for memory, cold start and per-call runs.

### Real-world interactions

Median of 3 runs, each timed from the tap or keystroke to the last row rendered.

| | hermes-intl | FormatJS | |
| --- | --- | --- | --- |
| Open a 20-row notification screen, first time | 37 ms | 79 ms | 2.1× |
| Open a 20-row notification screen, again | 42 ms | 79 ms | 1.9× |
| Switch language EN → FR, visible feed | 32 ms | 64 ms | 2.0× |
| Switch language FR → PL, visible feed | 34 ms | 63 ms | 1.9× |
| Search, worst keystroke | 42 ms | 63 ms | 1.5× |
| Fast scroll 5 s, worst frame | 37 ms | 77 ms | 2.1× |
| Startup to first screen | 77 ms | 105 ms | 1.4× |
| 10,000 notifications, `Intl` calls only | 87 ms | 9,340 ms | 107× |
| 10,000 notifications, i18next + `Intl` | 1,320 ms | 16,258 ms | 12× |

A frame is 16.7 ms: each FormatJS interaction drops 1 to 3 more frames. The scroll frame rate is
not shown: Android paced both builds at 30 or 60 FPS from one run to the next, even at rest.

### Per call

Median of 3 runs of [suite.js](suite.js) on the device (the example app's **Bench** button).

| Call | hermes-intl | FormatJS | |
| --- | --- | --- | --- |
| PluralRules `select` (integer) | 1.3 µs | 672 µs | 506× |
| PluralRules `select` (decimal) | 1.1 µs | 911 µs | 821× |
| PluralRules `selectRange` | 2.0 µs | 1,102 µs | 556× |
| PluralRules first `new` | 364 µs | 2,572 µs | 7× |
| RelativeTimeFormat `format` | 1.6 µs | 744 µs | 456× |
| RelativeTimeFormat `formatToParts` | 6.1 µs | 823 µs | 134× |
| RelativeTimeFormat first `new` | 41 µs | 6,516 µs | 159× |
| ListFormat `format` (3 items) | 1.3 µs | 17 µs | 13× |
| ListFormat `formatToParts` (3 items) | 8.0 µs | 18 µs | 2.3× |
| Locale first `new` | 140 µs | 28,621 µs | 205× |
| Locale `new` | 29 µs | 478 µs | 16× |
| Locale `maximize()` | 4.5 µs | 207 µs | 46× |

`ListFormat` gains the least: joining three strings is cheap in JS, and our cost is the JSI
crossing plus decoding the packed parts.

### Startup, memory, size

| | hermes-intl | FormatJS |
| --- | --- | --- |
| `Intl` setup at startup (median of 3) | 1.4 ms | 20 ms |
| Cold start to first frame, `am start -W` (median of 10) | 161 ms | 156 ms |
| Memory (PSS) at rest, median of 3 | 128.1 MB | 131.2 MB |
| Memory (PSS) after using 4 languages, median of 3 | 131.5 MB | 136.4 MB |
| JS bundle (Hermes bytecode) | 1,255 KB | 1,655 KB |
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
| Fast scroll, 5 s | hermes-intl | **94** | 46 % | 87 % | 0 s | 223 MB |
| | FormatJS | 62 | 52 % | 84 % | 3.6 s | 227 MB |
| Startup | hermes-intl | 99 | 8 % | 31 % | 0 s | 197 MB |
| | FormatJS | 100 | 12 % | 44 % | 0 s | 203 MB |
| Open a screen, 4 languages, search | hermes-intl | 100 | 12 % | 38 % | 0 s | 204 MB |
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
| PluralRules `select` (integer) | 1.32 µs | 267 µs | 202× |
| PluralRules `select` (decimal) | 1.09 µs | 316 µs | 289× |
| PluralRules `selectRange` | 1.45 µs | 558 µs | 385× |
| RelativeTimeFormat `format` | 0.98 µs | 312 µs | 318× |
| RelativeTimeFormat `formatToParts` | 3.80 µs | 312 µs | 82× |
| ListFormat `format` (3 items) | 0.81 µs | 6.9 µs | 8.5× |
| Locale first `new` | 95 µs | 11,973 µs | 126× |
| Locale `maximize()` | 2.3 µs | 65 µs | 29× |
| Open a 20-row screen, first time | 45 ms | 82 ms | 1.8× |
| 10,000 notifications, `Intl` calls only | 75 ms | 6,665 ms | 89× |

The per-call and 10,000-notification runs were screen-recorded. For the last row the display was
forced to its peak refresh rate in both builds; at the default rate it gave 80 ms vs 6,009 ms (75×).

## Reproduce

- Per call and corpus: the **Bench** button in the example app, or on the macOS host
  `host/build/hi-host bench/suite.js bench/bench.js` (see [CONTRIBUTING.md](../.github/CONTRIBUTING.md)).
- Interactions: the example app's buttons (open screen, EN/FR/PL, ▶ search, auto-scroll, stress).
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
| `Intl` setup at startup | 0.15 to 1.4 ms | 10 ms |
| Open a 20-row screen (first / again) | 19 / 9.6 ms | 31 / 27 ms |
| Switch language (EN → FR / FR → PL) | 7.9 / 7.9 ms | 34 / 26 ms |
| Search, worst keystroke | 11 ms | 34 ms |
| 10,000 notifications, `Intl` calls only | 46 ms | 4,760 ms |
| 10,000 notifications, i18next + `Intl` | 503 ms | 7,912 ms |
| PluralRules `select` | 0.52 µs | 211 µs |
| PluralRules `selectRange` | 0.89 µs | 416 µs |
| RelativeTimeFormat `format` | 1.3 to 1.4 µs | 209 µs |
| RelativeTimeFormat `formatToParts` | 3.2 to 3.4 µs | 208 µs |
| ListFormat `format` (3 items) | 1.8 µs | 4.9 µs |
| Locale first `new` | 52 to 89 µs | 7,280 µs |
| Locale `maximize()` | 7.6 to 8.2 µs | 22 µs |
| JS bundle (`main.jsbundle`) | 1,307 KB | 1,735 KB |

### Android emulator (arm64, API 36)

| | hermes-intl | FormatJS |
| --- | --- | --- |
| `Intl` setup at startup | 0.18 to 7 ms | 17 to 92 ms |
| 10,000 notifications, `Intl` calls only | 65 ms | 6,660 ms |
| 10,000 notifications, i18next + `Intl` | 577 ms | 9,899 ms |
| PluralRules `select` | 0.8 to 1.2 µs | 244 to 252 µs |
| RelativeTimeFormat `format` | 1.9 to 2.8 µs | 257 to 281 µs |
| ListFormat `formatToParts` | 6.4 to 6.8 µs | 4.4 to 4.6 µs |
| Locale first `new` | 67 to 110 µs | 6,450 to 6,970 µs |
| Locale `maximize()` | 8.0 to 9.4 µs | 49 to 60 µs |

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
| Native size | Android 8.77 MB arm64-v8a, 7.99 MB armeabi-v7a, 8.84 MB x86_64, 8.23 MB x86; iOS 10.59 MB device |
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

## Experimental DateTimeFormat range parity

`datetime-range.mjs` compares ICU4X's date-only interval formatter against Node's
V8 `Intl.DateTimeFormat.prototype.formatRange` for a short month, numeric day and
numeric year in UTC. By default it tests the library’s full recommended locale
set across five range shapes (same day, same month, cross month, cross year and
leap day). Pass a repeatable `--locale` to test a consumer-selected subset. The
timing workload always uses `en-US` so results can be compared between runs.

```sh
cargo build --locked --release --manifest-path rust/Cargo.toml --example datetime_range
node bench/datetime-range.mjs
node bench/datetime-range.mjs --json
node bench/datetime-range.mjs --locale en-US --locale de --locale ja --locale th-u-ca-gregory
node bench/datetime-range.mjs --strict # fails if any output differs from V8
```

This is an exploratory harness, not an installed API. The ICU4X `YMD::medium()`
field set does not always choose the same pattern as explicit ECMA-402 options;
for example, German uses numeric months instead of abbreviated month names.
Date-range parts, time zones, arbitrary option combinations and the JSI binding
are not implemented here. The benchmark times native Rust and Node V8 on the
same host, not an Android or iOS app. Input dates are parsed outside the timed
loops; the Rust timings do not include JS or JSI overhead. Both timings include
allocating the output string, with separate reuse and construct-plus-format
loops. Use a device harness before making app performance claims.

To compare a second backend, point `DATE_RANGE_BACKEND` at an executable that
reads the three-column TSV produced by `--input` and writes one result per line
plus a final JSON timing record. For example, with ICU4C 78.3 installed:

```sh
c++ -std=c++17 -O3 $(pkg-config --cflags icu-i18n icu-uc) bench/datetime-range-icu4c.cpp \
  $(pkg-config --libs icu-i18n icu-uc) -o rust/target/datetime-range-icu4c
DATE_RANGE_BACKEND="$PWD/rust/target/datetime-range-icu4c" \
  node bench/datetime-range.mjs --strict
```

For the expanded ICU4C parity check, reuse the compiled probe:

```sh
icupkg -l /path/to/icudt78l.dat > /tmp/icu-resources.txt
DATE_RANGE_BACKEND="$PWD/rust/target/datetime-range-icu4c" \
  node bench/datetime-range-parity.mjs --icu-resources /tmp/icu-resources.txt
```

The expanded matrix covers the recommended locales, ICU's locale resource
inventory, ISO 8601 calendar variants, and targeted locale extensions. It
compares UTC short-date range strings exactly, including historical dates and
the JavaScript Date limits. An ICU failure from the native backend is compared
with V8's ICU failure, not the JavaScript exception type. The matrix does not
test other formatter options or full `Intl.DateTimeFormat` conformance.

The ICU4C candidate asks the pattern generator for explicit `yMMMd` fields and
uses the single-date formatter when the interval formatter reports no differing
fields. The candidate follows [V8's calendar-resource check][v8-locales]. Both
sides explicitly fall back to `en-US` for unsupported requests, including
`bal-Latn`, `ht`, and `und` in the pinned reference. Matching fallback does
not mean those three requests have dedicated calendar data.

[v8-locales]: https://github.com/nodejs/node/blob/v24.21.0/deps/v8/src/objects/intl-objects.cc

The strict ICU4C run matched all 2,570 cases (514 locales × five UTC date
ranges) on both macOS arm64 and an Android 16 (API 36) x86_64 emulator. The
oracle was Node 24.21.0 (V8 13.6, ICU 78.3, CLDR 48.0). This verifies one
`formatRange` option set, not full ECMA-402 compatibility.

The prototype caches one entry: the last requested locale and its resolved
pattern and skeleton for the fixed options above. It still constructs fresh
range and single-date formatters on every call. Switching locale misses the
cache; the repeated `en-US` benchmark measures a warm cache, not first-call
or mixed-locale construction.

The executable can also be cross-compiled and pushed to Android. Provide a
wrapper as `DATE_RANGE_BACKEND` that runs `adb -s <serial> shell -T <binary>`.
Comparisons still use local Node as the oracle, but the backend's timings come
from its process on the emulator, excluding ADB transport and the JS/JSI bridge.

Medians for `en-US`, from seven samples per workload (50,000 reused calls or
3,000 construct-plus-format calls per sample):

| Runtime | Reuse (µs/op) | Construct + format (µs/op) |
| --- | ---: | ---: |
| Node V8, macOS arm64 | 13.06 | 74.82 |
| ICU4C 78.3 uncached, macOS arm64 | 0.94 | 132.54 |
| ICU4C 78.3 cached, macOS arm64 | 0.93 | 39.82 |
| ICU4C 78.3 uncached, Android x86_64 | 2.24 | 401.78 |
| ICU4C 78.3 cached, Android x86_64 | 2.53 | 78.01 |

Uncached rows use revision `155ea19`, rerun on the same host and emulator
as the cached rows. Both builds passed the same strict corpus. These native
timings are not end-to-end JavaScript timings; V8 was not timed on Android.

The unfiltered, statically linked and stripped ICU4C probe is 37,195,184 bytes
on x86_64. That is the standalone executable size, not an estimate of the
incremental size of a locale-filtered native module. ICU data and construction
cost need investigation before this is a viable shipped backend.

The earlier ICU4X medium-field baseline matched 2,110/2,570 cases on macOS.
Locale selection in this harness does not add or prune native locale data.
For shipping custom locale data, see the project's
[custom locale set instructions](../.github/CONTRIBUTING.md#custom-locale-set).

### Experimental Android React Native build

This opt-in build adds an experimental UTC range-string host function, not a
global `Intl.DateTimeFormat` replacement. It does not add an iOS backend.
Without an artifact configuration, the native module does not link ICU4C.

Prepare one artifact per target ABI using ICU4C 78.3 source, matching host
`icupkg` and `genccode`, and matching Android PIC static ICU libraries. The
backend keeps all regional variants of each selected language, English for
fallback, ICU bundle dependencies, and global data (including time zones).
It removes data for unrelated ICU features (such as collation, segmentation,
transliteration, unit formatting, and legacy encodings) and lets the linker
discard unused code. Currency data and territory names stay: ICU date
formatters use them for initialization and time-zone labels, respectively.

```json
{ "dateTimeFormat": { "locales": ["en-US", "fr-CA", "ja"] } }
```

```sh
export ANDROID_NDK_BIN=/path/to/ndk/toolchains/llvm/prebuilt/HOST/bin
bash scripts/build-datetime-android.sh hermes-intl.config.json x86_64 \
  /path/to/icu/source /path/to/icu/android/x86_64/lib /path/to/icu-artifacts
```

Pass `--full` instead of the manifest to retain **all locales**; it still trims
unrelated ICU features. Build the artifact before Gradle runs and make it
available on the build host (including EAS workers). Changing the manifest
requires rebuilding the artifact and APK.

**Bare React Native:** Set `hermesIntl.datetimeArtifacts` in
`android/gradle.properties` to the artifact directory, relative to `android/`,
and add this to `android/app/build.gradle`:

```groovy
def datetimeArtifacts = providers.gradleProperty('hermesIntl.datetimeArtifacts').orNull
if (datetimeArtifacts != null) {
    android.defaultConfig.externalNativeBuild.cmake.arguments(
        "-DHERMES_INTL_DATETIME_ARTIFACTS=${rootProject.file(datetimeArtifacts).absolutePath}"
    )
}
```

**Expo (Android):** `hermes-intl/expo` writes the same Gradle property and
CMake argument during prebuild. Use a native development or release build, not
Expo Go. In the Expo app config, add:

```json
{ "plugins": [["hermes-intl/expo", { "artifactsDir": "./icu-artifacts" }]] }
```

The experimental helper returns `undefined` if the native artifact was not
linked or the JS engine is not Hermes:

```js
import { experimentalFormatDateRangeUtc } from 'hermes-intl';

const text = experimentalFormatDateRangeUtc('ja', Date.UTC(2026, 10, 2), Date.UTC(2026, 10, 7));
```

The example app logs `HERMES_INTL_DATE_RANGE` records from the TurboModule
when built with `-PhermesIntl.datetimeArtifacts=/path/to/icu-artifacts`. These
smoke records are separate from the strict V8 parity runner.

On a local Android 16 (API 36) arm64 emulator, the current shared library
matched pinned V8 byte for byte in all 2,570 UTC range cases across 514
recommended locale inputs with `--full`. A 15-language-family manifest
matched all 1,260 cases across its 252 tested locale inputs. On macOS, the
all-locale feature-trimmed data also matched untrimmed ICU4C in 7,710
additional range cases with more skeletons and time zones; that comparison
uses ICU4C, not V8, as the oracle.

| Build | arm64 native library (bytes) | x86_64 native library (bytes) | x86_64 signed example APK (bytes) |
| --- | ---: | ---: | ---: |
| Date-range experiment disabled | 0 | 0 | 35,059,245 |
| Feature trim, 15 language families | 6,593,552 | 6,606,288 | 41,678,464 |
| Feature trim, all locales (`--full`) | 18,500,144 | 18,512,880 | 53,573,248 |

With the same 15 families on Android arm64, alternating native probe runs
measured 37.19 → 36.55 µs/op for warm construct + format and 0.82 → 0.84
µs/op for formatter reuse after trimming (medians for repeated `en-US`,
excluding the JS/JSI bridge). These sizes are not store-download estimates.
Expo SDK 57 prebuild was verified separately from the bare React Native build.
