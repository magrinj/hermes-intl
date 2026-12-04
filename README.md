<a href="https://magrinj.github.io/hermes-intl/">
  <img src="./.github/assets/banner.png" alt="hermes-intl: a native Intl for React Native" width="100%" />
</a>

<div align="center">

[![npm version](https://img.shields.io/npm/v/hermes-intl?color=17A957)](https://www.npmjs.com/package/hermes-intl)
[![npm downloads](https://img.shields.io/npm/dm/hermes-intl?color=17A957)](https://www.npmjs.com/package/hermes-intl)
[![CI](https://github.com/magrinj/hermes-intl/actions/workflows/ci.yml/badge.svg)](https://github.com/magrinj/hermes-intl/actions/workflows/ci.yml)
[![platforms](https://img.shields.io/badge/platforms-iOS%20%7C%20Android-455049)](https://magrinj.github.io/hermes-intl/docs/installation/)
[![license](https://img.shields.io/npm/l/hermes-intl?color=0F1411)](./LICENSE)

**[Documentation](https://magrinj.github.io/hermes-intl/docs/)** · **[Quick start](#quick-start)** · **[Benchmarks](https://magrinj.github.io/hermes-intl/docs/benchmarks/)** · **[Example app](./example)**

</div>

Native `Intl.PluralRules`, `RelativeTimeFormat`, `ListFormat`, `Segmenter`, `DisplayNames`, `DurationFormat` and `Locale` for React Native's [Hermes](https://github.com/facebook/hermes), backed by [ICU4X](https://github.com/unicode-org/icu4x), and a full `Intl.NumberFormat` in place of Hermes's own on iOS and Android. A drop-in replacement for the [FormatJS](https://formatjs.github.io/) polyfills.

```js
import 'hermes-intl'; // first line of index.js

new Intl.PluralRules('pl').select(3); // "few"
new Intl.RelativeTimeFormat('fr', { numeric: 'auto' }).format(-1, 'day'); // "hier"
new Intl.ListFormat('en').format(['Anna', 'Omar', 'Yuki']); // "Anna, Omar, and Yuki"
new Intl.NumberFormat('ja', { notation: 'compact' }).format(1234567); // "123万"
```

## Features

- ⚡ **Fast.** `PluralRules.select` and `RelativeTimeFormat.format` are 200 to 800 times faster than the FormatJS polyfills. Screens that format dates and counts open about twice as fast.
- ✅ **Correct.** 1,892 of 1,900 test262 `intl402` runs pass. The few places it differs from V8 are [documented](https://magrinj.github.io/hermes-intl/docs/conformance/).
- 📱 **The same everywhere.** Byte-identical output on iOS and Android, from the same CLDR 48 data on both.
- 🔌 **Drop-in.** It installs the standard constructors, so i18next, react-intl and Luxon pick it up unchanged. Each one is installed only if Hermes lacks it.
- 🌍 **514 locales.** ICU4X's recommended set, compiled in and loaded on first use. [Fewer locales](https://magrinj.github.io/hermes-intl/docs/locales-and-size/) make it much smaller.
- 🧵 **Worklets.** The same constructors on a Reanimated or worklet runtime, in [one call](https://magrinj.github.io/hermes-intl/docs/worklets/).

### Against FormatJS's native Intl

FormatJS also ships a native Intl for Hermes, [`@formatjs/react-native-hermes-intl`](https://formatjs.github.io/docs/guides/hermes-intl). Same app, Pixel 8a, medians of 5 alternated runs:

| | hermes-intl | FormatJS native |
| --- | ---: | ---: |
| APK, arm64-v8a | **34.2 MB** | 54.3 MB |
| `Intl` setup at startup | **4.5 ms** | 49 ms |
| Memory (PSS) after the benchmark | **151 MB** | 201 MB |
| First `new RelativeTimeFormat("pl")` | **107 µs** | 3,627 µs |
| Default locale, phone set to French | **`fr-FR`** | `en` |

Once warm, both are about as fast per call. FormatJS native also replaces `DateTimeFormat` and `Collator`, which hermes-intl leaves to Hermes. Every number, the polyfills and how to reproduce: [Benchmarks](https://magrinj.github.io/hermes-intl/docs/benchmarks/).

## Quick start

**Requirements:** React Native 0.86+ with the New Architecture and Hermes (the default engine). Expo works with a [development build](https://docs.expo.dev/develop/development-builds/introduction/), not Expo Go. Tested on React Native 0.87.1 and Expo SDK 57.

**1. Install**

```sh
npm install hermes-intl
cd ios && pod install
```

**2. Import it** on the first line of your entry file, before anything that uses `Intl`

```js
// index.js
import 'hermes-intl';
```

**3. Remove the polyfills** you no longer need: `@formatjs/intl-pluralrules`, `intl-relativetimeformat`, `intl-listformat`, `intl-segmenter`, `intl-displaynames`, `intl-durationformat`, `intl-locale` and `intl-getcanonicallocales`.

> [!TIP]
> With Expo, run `npx expo prebuild` and build the app again. On other engines (JSC, web) the import does nothing. See [Migrating from FormatJS](https://magrinj.github.io/hermes-intl/docs/migrating-from-formatjs/).

## Documentation

Everything lives at **[magrinj.github.io/hermes-intl](https://magrinj.github.io/hermes-intl/docs/)**:

- [API reference](https://magrinj.github.io/hermes-intl/docs/api/plural-rules/): each constructor, its options and its differences from V8
- [Locales and size](https://magrinj.github.io/hermes-intl/docs/locales-and-size/): what the binaries weigh, and building them with your own locales
- [Benchmarks](https://magrinj.github.io/hermes-intl/docs/benchmarks/) and [conformance](https://magrinj.github.io/hermes-intl/docs/conformance/)
- [Architecture](https://magrinj.github.io/hermes-intl/docs/architecture/): Rust core, C++ binding, JS shell
- [Troubleshooting](https://magrinj.github.io/hermes-intl/docs/troubleshooting/)

The docs are also served as [llms.txt](https://magrinj.github.io/hermes-intl/llms.txt) for coding agents.

## Example app

[`example/`](./example) is the demo and benchmark app: a notification feed built with hermes-intl and with FormatJS, installable side by side, with an FPS meter and timed interactions.

## Author

<table>
  <tr>
    <td align="center">
      <a href="https://github.com/magrinj"><img src="https://images.weserv.nl/?url=avatars.githubusercontent.com/u/3551795&w=160&h=160&fit=cover&mask=circle&output=png" width="80" alt="Jérémy Magrin" /></a><br />
      <b><a href="https://github.com/magrinj">Jérémy Magrin</a></b><br />
      <sub>Created the library: the Rust core on ICU4X, the JSI binding, the spec-exact JS layer and the benchmarks.</sub><br /><br />
      <a href="https://buymeacoffee.com/magrinj"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-FFDD00?logo=buymeacoffee&logoColor=000" alt="Buy me a coffee" /></a>
    </td>
  </tr>
</table>

<p align="center">
  <a href="https://useffect.sh/seal/magrinj/hermes-intl"><img width="120" src="https://useffect.sh/seal/magrinj/hermes-intl.svg" alt="Maintained by useffect.sh"></a><br />
  <sub>Jérémy is part of <a href="https://useffect.sh">useffect.sh</a>, a collective of senior React Native engineers.</sub>
</p>

### Contributors

<a href="https://github.com/magrinj/hermes-intl/graphs/contributors">
  <img src="https://contrib.rocks/image?repo=magrinj/hermes-intl" alt="Contributors" />
</a>

Contributions are welcome: read [CONTRIBUTING.md](./.github/CONTRIBUTING.md) first.

## Acknowledgements

- [Hermes](https://github.com/facebook/hermes) and [React Native](https://reactnative.dev), by Meta and the open source community. Hermes's own `DateTimeFormat` and `Collator` stay in charge.
- [ICU4X](https://github.com/unicode-org/icu4x) and the Unicode CLDR, for the algorithms and the locale data.
- [test262](https://github.com/tc39/test262), the TC39 suite the implementation is checked against.
- [FormatJS](https://formatjs.github.io/), the polyfills used as the baseline in the benchmarks.
- Tzvetan Mikov's [Intl plugin for Hermes](https://github.com/tmikov/hermes/tree/hermes-intl): comparing with it showed that locales with a script (sr-Latn, bs-Cyrl) fell back to root's plural rules, and how to read the right ones.

hermes-intl is an independent project, not affiliated with or endorsed by Meta or the Hermes team.

## License

[MIT](./LICENSE). Bundled ICU4X code and data are under the Unicode License v3; see [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md).
