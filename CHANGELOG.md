# Changelog

# [0.5.0](https://github.com/magrinj/hermes-intl/compare/v0.4.0...v0.5.0) (2026-12-04)


### Bug Fixes

* close the list iterator when an element is not a string ([62b98a4](https://github.com/magrinj/hermes-intl/commit/62b98a48f9918930fd10831ba9e350ed2d16dbe1))
* format decimal strings longer than 32,767 digits ([3a080e8](https://github.com/magrinj/hermes-intl/commit/3a080e8c5cac96741a56a78dbdb95ae073de844e))
* group percents by their own pattern ([fb99f09](https://github.com/magrinj/hermes-intl/commit/fb99f09abeb0b4400782dda79c35d298200d95f6))
* keep a range's affixes unless a currency or percent sign repeats ([839d7e8](https://github.com/magrinj/hermes-intl/commit/839d7e873d54e32e172538d788640405aa7897ec))
* place the approximately sign where the sign goes ([aacf0c9](https://github.com/magrinj/hermes-intl/commit/aacf0c9d96d6082d67b7bc2e95019f035d8bcfe4))
* put a plus sign inside the currency pattern ([a3637fe](https://github.com/magrinj/hermes-intl/commit/a3637fe2319e82dd276920ee0bf60a4a1efd2717))
* return +0 for a -0 digit option ([5908d41](https://github.com/magrinj/hermes-intl/commit/5908d414249662867a9f21d97bc82b0bab85fc9c))
* split locale tags without String.prototype.split ([20838b4](https://github.com/magrinj/hermes-intl/commit/20838b447d1d852d7c2880e904bcf03d870c941b))
* use the exponential symbol of the numbering system ([94c2a83](https://github.com/magrinj/hermes-intl/commit/94c2a83fade604b6e61e89b25314f411a6fe5cf3))


### Features

* support ICU4X NumberFormat on Android ([4f0d586](https://github.com/magrinj/hermes-intl/commit/4f0d586e962893a766efdb465170a50854d00eba))


### Performance Improvements

* cache canonical tags, lookups and locale data in JS ([0869437](https://github.com/magrinj/hermes-intl/commit/08694370fb53f1215ebb4425dc19ae81299a6c51))
* format lists without parts when every element is well formed ([a37f2a2](https://github.com/magrinj/hermes-intl/commit/a37f2a27c2d92c4938a84a77ceb8ca02f9b9f2b9))
* reuse one formatter for toLocaleString without arguments ([7fea3eb](https://github.com/magrinj/hermes-intl/commit/7fea3eb27809712a4d62d51ff631db4e9bab02e2))
* share Locale records between instances of the same tag ([d035b77](https://github.com/magrinj/hermes-intl/commit/d035b778ed1ae55c7e03a5a5b39fcb30c8525b9d))
* share native formatters between instances with the same options ([16827f7](https://github.com/magrinj/hermes-intl/commit/16827f713d22b01a069f73231bee6ff15fedf63a))

# [0.4.0](https://github.com/magrinj/hermes-intl/compare/v0.3.0...v0.4.0) (2026-11-25)


### Bug Fixes

* format negative thousands with the plural form in fr and it compact long ([f6d7e3c](https://github.com/magrinj/hermes-intl/commit/f6d7e3c6f364817e27f1969acbc2b5d6451259ec))
* format the short percent unit with the percent pattern ([098ca98](https://github.com/magrinj/hermes-intl/commit/098ca98613399f9936fe37e2dc1670fe22a70d5c))
* keep lone surrogates in ListFormat elements ([ab8f982](https://github.com/magrinj/hermes-intl/commit/ab8f982d37012240b62760869c8aa2542e93cf26))
* keep the region of locales that spell out their script ([fa40855](https://github.com/magrinj/hermes-intl/commit/fa408550c8dd21a663956051f922a58fa1da12ca))
* saturate decimal strings at Number range boundaries ([aac730f](https://github.com/magrinj/hermes-intl/commit/aac730fb11b84e62c254a90764f72ed557038484))
* use the short compact patterns for currencies ([7ca6506](https://github.com/magrinj/hermes-intl/commit/7ca65068e2dfc9320d0e46b55fbb92c81bad9bea))


### Features

* add Intl.DisplayNames ([358eddc](https://github.com/magrinj/hermes-intl/commit/358eddce6a5cb30d7a5d83a95650f1454cc219af))
* add Intl.DurationFormat ([5b55536](https://github.com/magrinj/hermes-intl/commit/5b5553643999ab1318c63934da630680261a6866))
* add Intl.Segmenter ([d70bd63](https://github.com/magrinj/hermes-intl/commit/d70bd63849bcaf048eab5cb411e1e05bad11daab))
* add Intl.supportedValuesOf ([6af541b](https://github.com/magrinj/hermes-intl/commit/6af541b33b51915a1deeacc8a43498c4be07351f))

# [0.3.0](https://github.com/magrinj/hermes-intl/compare/v0.2.1...v0.3.0) (2026-11-02)


### Features

* replace Intl.NumberFormat on iOS ([f6a2771](https://github.com/magrinj/hermes-intl/commit/f6a2771542fe8e4bb02fb3cbc4913a9bcf592143))

## [0.2.1](https://github.com/magrinj/hermes-intl/compare/v0.2.0...v0.2.1) (2026-10-30)


### Bug Fixes

* copy the strings ListFormat checked before formatting them ([33dc706](https://github.com/magrinj/hermes-intl/commit/33dc7067623482fa6d6136e7376a92570debd9fa))
* read plural rules by language for locales with a script ([13bb1ce](https://github.com/magrinj/hermes-intl/commit/13bb1ceeba9ed6067998f6f08b197478d9274af0))

# [0.2.0](https://github.com/magrinj/hermes-intl/compare/v0.1.3...v0.2.0) (2026-10-29)


### Features

* **example:** worklets demo screen ([a8d5a7e](https://github.com/magrinj/hermes-intl/commit/a8d5a7eb0617a11990d80bf091d02e3018b4e25d))
* install on react-native-worklets runtimes ([cd73c77](https://github.com/magrinj/hermes-intl/commit/cd73c77cc562e46fcf057b2bb6a33adf156988ad))

## [0.1.3](https://github.com/magrinj/hermes-intl/compare/v0.1.2...v0.1.3) (2026-10-29)


### Bug Fixes

* keep the script a region implies when resolving a locale ([0a1cfd0](https://github.com/magrinj/hermes-intl/commit/0a1cfd0a7fca2c4a31ffd7d1419cb391f2ea0ff8))
* useffect seal ([7cd12b6](https://github.com/magrinj/hermes-intl/commit/7cd12b68fb6f707192426065cec1dba4ced68d5a))

## [0.1.2](https://github.com/magrinj/hermes-intl/compare/v0.1.1...v0.1.2) (2026-10-06)


### Bug Fixes

* pass Locale lists by tag and keep subclass prototypes in the wrappers ([f16ae7b](https://github.com/magrinj/hermes-intl/commit/f16ae7b6734b4ba6fd6d389881e66e2f4b233b81))
* pass locale lists to Hermes untouched ([bf11910](https://github.com/magrinj/hermes-intl/commit/bf119104db2e2a1faf01cebf0a9063be59af9fce))
* read an engine's own Intl.Locale objects as one locale ([e1877c8](https://github.com/magrinj/hermes-intl/commit/e1877c814788d4386a9eced62609171b1d3cc58f))

## [0.1.1](https://github.com/magrinj/hermes-intl/compare/v0.1.0...v0.1.1) (2026-10-01)


### Bug Fixes

* accept Intl.Locale objects in Hermes's own Intl functions ([779da61](https://github.com/magrinj/hermes-intl/commit/779da61fb0ada72779a997788dbb4a8d0fcc2c31))
* load the entry point in Jest without a transform ([22ec94e](https://github.com/magrinj/hermes-intl/commit/22ec94ee243649e0f7f67d873868a2fccae2cc11))
* select plurals on the whole value in scientific and engineering notation ([ae4401a](https://github.com/magrinj/hermes-intl/commit/ae4401a8fdc774a1cf5634b9817c25fdac5c51fe))

## 0.1.0 (2026-10-01)

- `Intl.PluralRules`, `Intl.RelativeTimeFormat`, `Intl.ListFormat` and `Intl.Locale` (with the
  Locale Info methods) on Hermes, installed only when Hermes lacks them.
- `Intl.getCanonicalLocales` replaced by a spec version that accepts `Intl.Locale` objects.
- Backed by ICU4X 2.3 with its 514 recommended locales, prebuilt for Android (arm64-v8a,
  armeabi-v7a, x86_64, x86) and iOS (device, simulator arm64 + x86_64).
- test262: 838 of 842 runs pass; the 2 known failing tests are listed in
  `host/test262-expected-failures.txt`.
- Tested on React Native 0.87.1 and Expo SDK 57 (React Native 0.86.3), on the iOS simulator,
  the Android emulator and a Pixel 8a.
