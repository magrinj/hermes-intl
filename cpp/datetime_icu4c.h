#pragma once

#ifdef __cplusplus
extern "C" {
#endif

struct HiDateTimeFormat;

struct HiDateTimeFormat *hi_dtf_new(
    const char *locale, const char *timeZone, const char *skeleton,
    int dateStyle, int timeStyle, const char *hourCycle, int hour12,
    char **resolvedMetaOut) noexcept;

void hi_dtf_free(struct HiDateTimeFormat *fmt) noexcept;

// mode: 0 = formatRange string, 1 = formatRangeToParts, 2 = format string, 3 = formatToParts
char *hi_dtf_format(struct HiDateTimeFormat *fmt, double start, double end, int mode) noexcept;

char *hi_dtf_canonical_timezone(const char *tz) noexcept;
char *hi_dtf_default_timezone(void) noexcept;
int hi_dtf_is_valid_calendar(const char *locale, const char *calendar) noexcept;
int hi_dtf_is_valid_numbering_system(const char *numberingSystem) noexcept;

#ifdef __cplusplus
}
#endif
