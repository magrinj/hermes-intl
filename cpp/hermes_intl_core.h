// C ABI of the Rust core (rust/src/lib.rs). Keep in sync by hand.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Rust-owned string; ptr NULL = no result. Always pass back to hi_str_free.
typedef struct {
  char *ptr;
  size_t len;
} HiStr;
void hi_str_free(HiStr s);

HiStr hi_canonicalize(const char *tag, size_t len);    // NULL if not well-formed
HiStr hi_lookup(const char *tag, size_t len);          // NULL if no available locale matches
HiStr hi_default_locale(const char *host, size_t len);

typedef struct HiPluralRules HiPluralRules;

typedef struct {
  bool ordinal;
  uint8_t notation;         // 0 standard, 1 scientific, 2 engineering, 3 compact
  bool compact_long;
  uint8_t min_fraction;
  uint8_t max_fraction;
  uint8_t min_significant;
  uint8_t max_significant;
  uint8_t rounding_type;    // 0 fraction-digits, 1 significant-digits, 2 more-precision, 3 less-precision
  uint16_t rounding_increment;
  uint8_t rounding_mode;    // ceil floor expand trunc halfCeil halfFloor halfExpand halfTrunc halfEven
  bool strip_if_integer;
} HiPluralOptions;

// A JS numeric argument: `s` (decimal literal, `len` bytes) when non-null, else `f`.
typedef struct {
  double f;
  const char *s;
  size_t len;
} HiNumber;

HiPluralRules *hi_pr_new(const char *locale, size_t len, const HiPluralOptions *o);
void hi_pr_free(HiPluralRules *r);
uint8_t hi_pr_categories(const HiPluralRules *r);  // bitmask over zero..other
uint8_t hi_pr_select(const HiPluralRules *r, const HiNumber *x);  // 0 zero .. 5 other
uint8_t hi_pr_select_range(const HiPluralRules *r, const HiNumber *x, const HiNumber *y);

// Intl.Locale
HiStr hi_locale_maximize(const char *tag, size_t len);
HiStr hi_locale_minimize(const char *tag, size_t len);
uint8_t hi_locale_direction(const char *tag, size_t len);    // 0 ltr, 1 rtl, 2 unknown
uint16_t hi_locale_week_info(const char *tag, size_t len);   // first day in the low byte, weekend day d at bit 7+d
HiStr hi_locale_numbering_system(const char *tag, size_t len);
bool hi_numbering_system_supported(const char *nu, size_t len);
HiStr hi_region_time_zones(const char *region, size_t len);  // space-separated

// Intl.supportedValuesOf, space-separated and sorted.
HiStr hi_time_zones(void);
HiStr hi_numbering_systems(void);

// Intl.RelativeTimeFormat. style 0 long, 1 short, 2 narrow; unit 0 second .. 7 year.
// packed = formatToParts encoding (rust/src/parts.rs).
typedef struct HiRelativeTimeFormat HiRelativeTimeFormat;
HiRelativeTimeFormat *hi_rtf_new(const char *locale, size_t len, uint8_t style, bool numeric_auto);
void hi_rtf_free(HiRelativeTimeFormat *f);
HiStr hi_rtf_format(const HiRelativeTimeFormat *f, double value, uint8_t unit, bool packed);

// Intl.NumberFormat, built on Apple platforms and Android. hi_nf_format_range: x and y not NaN; packed
// parts carry their source in bits 5 and 6.
typedef struct HiNumberFormat HiNumberFormat;
typedef struct {
  HiPluralOptions digits;
  uint8_t style;             // 0 decimal, 1 percent, 2 currency, 3 unit
  char currency[3];
  uint8_t currency_display;  // 0 code, 1 symbol, 2 narrowSymbol, 3 name
  bool accounting;
  uint8_t unit_display;      // 0 long, 1 short, 2 narrow
  uint8_t grouping;          // 0 auto, 1 always, 2 min2, 3 false
  uint8_t sign_display;      // 0 auto, 1 never, 2 always, 3 exceptZero, 4 negative
  uint8_t min_integer;
} HiNumberOptions;
uint8_t hi_currency_digits(const char *code, size_t len);
HiNumberFormat *hi_nf_new(const char *locale, size_t len, const HiNumberOptions *o, const char *unit, size_t unit_len);
void hi_nf_free(HiNumberFormat *f);
HiStr hi_nf_format(const HiNumberFormat *f, const HiNumber *x, bool packed);
HiStr hi_nf_format_range(const HiNumberFormat *f, const HiNumber *x, const HiNumber *y, bool packed);
// Intl.Segmenter. granularity 0 grapheme, 1 word, 2 sentence. hi_seg_breaks: the end of each
// segment of a UTF-16 string, with the word-like flag at bit 30.
typedef struct HiSegmenter HiSegmenter;
typedef struct {
  uint32_t *ptr;
  size_t len;
} HiU32s;
HiSegmenter *hi_seg_new(const char *locale, size_t len, uint8_t granularity);
void hi_seg_free(HiSegmenter *s);
HiU32s hi_seg_breaks(const HiSegmenter *s, const uint16_t *text, size_t n);
void hi_u32s_free(HiU32s a);
// Intl.DisplayNames. kind 0 language, 1 region, 2 script, 3 currency, 4 calendar, 5 dateTimeField;
// style 0 long, 1 short, 2 narrow. hi_dn_of: NULL when there is no name.
typedef struct HiDisplayNames HiDisplayNames;
HiDisplayNames *hi_dn_new(const char *locale, size_t len, uint8_t kind, uint8_t style, bool dialect);
void hi_dn_free(HiDisplayNames *d);
HiStr hi_dn_of(const HiDisplayNames *d, const char *code, size_t len);
// Intl.DurationFormat. base 0 long, 1 short, 2 narrow, 3 digital; styles: 10 unit styles, years to
// nanoseconds (0 long, 1 short, 2 narrow, 3 numeric, 4 2-digit, 5 fractional); bit i of always:
// unit i's display is "always"; fractional_digits < 0 for undefined. fields: 10 doubles.
typedef struct HiDurationFormat HiDurationFormat;
bool hi_df_two_digit_hours(const char *locale, size_t len);
HiDurationFormat *hi_df_new(const char *locale, size_t len, uint8_t base, const uint8_t *styles, uint16_t always,
                            int8_t fractional_digits);
void hi_df_free(HiDurationFormat *f);
bool hi_duration_valid(const double *fields);
HiStr hi_df_format(const HiDurationFormat *f, const double *fields, bool packed);

// Intl.ListFormat. kind 0 conjunction, 1 disjunction, 2 unit; style 0 long, 1 short, 2 narrow.
typedef struct HiListFormat HiListFormat;
typedef struct {
  const char *ptr;
  size_t len;
} HiSlice;
HiListFormat *hi_lf_new(const char *locale, size_t len, uint8_t kind, uint8_t style);
void hi_lf_free(HiListFormat *f);
HiStr hi_lf_format(const HiListFormat *f, const HiSlice *items, size_t n, bool packed);

#ifdef __cplusplus
}
#endif
