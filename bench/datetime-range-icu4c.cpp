// Experimental backend comparison; not linked into the library.
#include <unicode/calendar.h>
#include <unicode/dtfmtsym.h>
#include <unicode/dtitvfmt.h>
#include <unicode/dtptngen.h>
#include <unicode/gregocal.h>
#include <unicode/locid.h>
#include <unicode/timezone.h>
#include <unicode/smpdtfmt.h>
#include <unicode/ures.h>
#include <unicode/fpositer.h>
#include <unicode/numsys.h>
#include <unicode/strenum.h>
#include <unicode/uloc.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

namespace {
struct Formatter {
  std::unique_ptr<icu::DateIntervalFormat> interval;
  std::unique_ptr<icu::SimpleDateFormat> single;
  bool prolepticGregorian;
};

bool ok(UErrorCode status) { return U_SUCCESS(status); }

bool hasCalendarData(const char* name) {
  UErrorCode status = U_ZERO_ERROR;
  const auto bundle = std::unique_ptr<UResourceBundle, decltype(&ures_close)>(
      ures_open(nullptr, name, &status), ures_close);
  if (!bundle || status != U_ZERO_ERROR) return false;
  const auto calendar = std::unique_ptr<UResourceBundle, decltype(&ures_close)>(
      ures_getByKey(bundle.get(), "calendar", nullptr, &status), ures_close);
  return calendar && status == U_ZERO_ERROR;
}

std::optional<icu::Locale> resolveLocale(const std::string& tag) {
  UErrorCode status = U_ZERO_ERROR;
  auto locale = icu::Locale::forLanguageTag(tag, status);
  if (!ok(status)) return {};
  const std::string language = locale.getLanguage();
  const std::string script = locale.getScript();
  // A request is not supported merely because ICU can format it via data fallback.
  // Require a calendar bundle on the locale, its language-script, or its language.
  if (!language.empty() &&
      (hasCalendarData(locale.getBaseName()) ||
       (!script.empty() && hasCalendarData((language + "_" + script).c_str())) ||
       hasCalendarData(language.c_str()) ||
       // Like V8, accept Bokmål when ICU stores its calendar data under "no".
       (language == "nb" && hasCalendarData("no")))) {
    return locale;
  }
  // The protocol uses an explicit, portable fallback rather than the host locale.
  return icu::Locale::getUS();
}

struct DatePattern {
  icu::Locale locale;
  icu::UnicodeString pattern;
  icu::UnicodeString skeleton;
};

std::optional<DatePattern> resolvePattern(const std::string& tag) {
  UErrorCode status = U_ZERO_ERROR;
  const auto locOpt = resolveLocale(tag);
  if (!locOpt) return {};
  const auto& locale = *locOpt;
  // Select the actual pattern before extracting its skeleton, as V8 does.
  const auto generator = std::unique_ptr<icu::DateTimePatternGenerator>(
      icu::DateTimePatternGenerator::createInstance(locale, status));
  if (!ok(status)) return {};
  const auto pattern = generator->getBestPattern(icu::UnicodeString("yMMMd"), status);
  if (!ok(status)) return {};
  const auto skeleton = icu::DateTimePatternGenerator::staticGetSkeleton(pattern, status);
  if (!ok(status)) return {};
  return DatePattern{locale, pattern, skeleton};
}

std::optional<Formatter> formatter(const DatePattern& data) {
  UErrorCode status = U_ZERO_ERROR;
  auto interval = std::unique_ptr<icu::DateIntervalFormat>(
      icu::DateIntervalFormat::createInstance(data.skeleton, data.locale, status));
  if (!ok(status)) return {};
  auto single = std::make_unique<icu::SimpleDateFormat>(data.pattern, data.locale, status);
  if (!ok(status)) return {};
  interval->setTimeZone(*icu::TimeZone::getGMT());
  single->setTimeZone(*icu::TimeZone::getGMT());
  const auto* calendar = single->getCalendar();
  const bool iso8601 = std::strcmp(calendar->getType(), "iso8601") == 0;
  if (iso8601) {
    // ISO 8601 uses Gregorian month names but has its own interval patterns.
    // ICU4C 78.3 may leave the month symbols empty for this calendar.
    const icu::DateFormatSymbols gregorian(data.locale, status);
    if (!ok(status)) return {};
    const auto setMonthNames = [&gregorian](icu::SimpleDateFormat& format) {
      icu::DateFormatSymbols symbols(*format.getDateFormatSymbols());
      for (auto context : {icu::DateFormatSymbols::FORMAT, icu::DateFormatSymbols::STANDALONE}) {
        for (auto width : {icu::DateFormatSymbols::WIDE, icu::DateFormatSymbols::ABBREVIATED,
                           icu::DateFormatSymbols::NARROW}) {
          int32_t count = 0;
          const auto* months = gregorian.getMonths(count, context, width);
          symbols.setMonths(months, count, context, width);
        }
      }
      format.setDateFormatSymbols(symbols);
    };
    setMonthNames(*single);
    // The interval owns this mutable formatter and is not shared across threads.
    auto* intervalDateFormat = const_cast<icu::DateFormat*>(interval->getDateFormat());
    setMonthNames(*static_cast<icu::SimpleDateFormat*>(intervalDateFormat));
  }
  const bool prolepticGregorian = iso8601 ||
      calendar->getDynamicClassID() == icu::GregorianCalendar::getStaticClassID();
  return Formatter{std::move(interval), std::move(single), prolepticGregorian};
}

class FormatterFactory {
 public:
  std::optional<Formatter> create(const std::string& tag) {
    // Cache only the last locale's pattern for this fixed set of options.
    // Every construction still owns fresh, mutable ICU formatters.
    if (!last_ || last_->first != tag) {
      auto p = resolvePattern(tag);
      if (!p) return {};
      last_.emplace(tag, std::move(*p));
    }
    return formatter(last_->second);
  }

 private:
  std::optional<std::pair<std::string, DatePattern>> last_;
};

#ifndef HERMES_INTL_DATETIME_SHARED
std::optional<UDate> date(const std::string& iso) {
  int year, month, day;
  if (std::sscanf(iso.c_str(), "%d-%d-%d", &year, &month, &day) != 3) {
    return {};
  }
  UErrorCode status = U_ZERO_ERROR;
  icu::GregorianCalendar cal(*icu::TimeZone::getGMT(), status);
  if (!ok(status)) return {};
  cal.setGregorianChange(-8.64e15, status);
  if (!ok(status)) return {};
  cal.clear();
  cal.set(year, month - 1, day);
  const auto result = cal.getTime(status);
  if (!ok(status)) return {};
  return result;
}

#endif

std::optional<std::string> format(const Formatter& fmt, UDate start, UDate end) {
  start = std::trunc(start);
  end = std::trunc(end);
  UErrorCode status = U_ZERO_ERROR;
  // V8 uses Gregorian rules for the entire JS Date range, but leaves related
  // calendars such as Buddhist and Japanese unchanged.
  constexpr UDate gregorianCutover = -12219292800000.;
  constexpr UDate v8GregorianStart = -9007199254740992.;
  std::unique_ptr<icu::Calendar> historical;
  auto value = [&] {
    if (!fmt.prolepticGregorian || (start >= gregorianCutover && end >= gregorianCutover)) {
      return fmt.interval->formatToValue(icu::DateInterval(start, end), status);
    }
    historical.reset(fmt.single->getCalendar()->clone());
    static_cast<icu::GregorianCalendar*>(historical.get())->setGregorianChange(v8GregorianStart, status);
    auto other = std::unique_ptr<icu::Calendar>(historical->clone());
    historical->setTime(start, status);
    other->setTime(end, status);
    return fmt.interval->formatToValue(*historical, *other, status);
  }();
  if (!ok(status)) return {};
  icu::ConstrainedFieldPosition pos;
  pos.constrainCategory(UFIELD_CATEGORY_DATE_INTERVAL_SPAN);
  // V8 falls back to the original single-date formatter when ICU emits no span.
  icu::UnicodeString text;
  if (!value.nextPosition(pos, status)) {
    if (historical) {
      fmt.single->format(*historical, text, nullptr, status);
    } else {
      fmt.single->format(start, text);
    }
    text.findAndReplace(icu::UnicodeString(static_cast<UChar>(0x202f)), icu::UnicodeString(" "));
  } else {
    text = value.toString(status);
  }
  if (!ok(status)) return {};
  std::string utf8;
  return text.toUTF8String(utf8);
}

#ifdef HERMES_INTL_DATETIME_SHARED
// Part type indices shared with js/bootstrap.js (DTF_PART_TYPES).
int icuFieldToPartType(int32_t field) {
  switch (field) {
    case -1: return 0; // literal
    case UDAT_ERA_FIELD: return 1; // era
    case UDAT_YEAR_FIELD:
    case UDAT_EXTENDED_YEAR_FIELD: return 2; // year
    case UDAT_YEAR_NAME_FIELD: return 3; // yearName
    case UDAT_RELATED_YEAR_FIELD: return 4; // relatedYear
    case UDAT_MONTH_FIELD:
    case UDAT_STANDALONE_MONTH_FIELD: return 5; // month
    case UDAT_DATE_FIELD: return 6; // day
    case UDAT_DAY_OF_WEEK_FIELD:
    case UDAT_DOW_LOCAL_FIELD:
    case UDAT_STANDALONE_DAY_FIELD: return 7; // weekday
    case UDAT_AM_PM_FIELD:
    case UDAT_AM_PM_MIDNIGHT_NOON_FIELD:
    case UDAT_FLEXIBLE_DAY_PERIOD_FIELD: return 8; // dayPeriod
    case UDAT_HOUR_OF_DAY1_FIELD:
    case UDAT_HOUR_OF_DAY0_FIELD:
    case UDAT_HOUR1_FIELD:
    case UDAT_HOUR0_FIELD: return 9; // hour
    case UDAT_MINUTE_FIELD: return 10; // minute
    case UDAT_SECOND_FIELD: return 11; // second
    case UDAT_FRACTIONAL_SECOND_FIELD: return 12; // fractionalSecond
    case UDAT_TIMEZONE_FIELD:
    case UDAT_TIMEZONE_RFC_FIELD:
    case UDAT_TIMEZONE_GENERIC_FIELD:
    case UDAT_TIMEZONE_SPECIAL_FIELD:
    case UDAT_TIMEZONE_LOCALIZED_GMT_OFFSET_FIELD:
    case UDAT_TIMEZONE_ISO_FIELD:
    case UDAT_TIMEZONE_ISO_LOCAL_FIELD: return 13; // timeZoneName
    default: return 0; // literal
  }
}

icu::DateFormat::EStyle toEStyle(int style) {
  switch (style) {
    case 0: return icu::DateFormat::kFull;
    case 1: return icu::DateFormat::kLong;
    case 2: return icu::DateFormat::kMedium;
    case 3: return icu::DateFormat::kShort;
    default: return icu::DateFormat::kNone;
  }
}

icu::UnicodeString replaceHourCycleInPattern(const icu::UnicodeString& pattern, const char* hc) {
  char16_t replacement = 0;
  if (std::strcmp(hc, "h11") == 0) replacement = u'K';
  else if (std::strcmp(hc, "h12") == 0) replacement = u'h';
  else if (std::strcmp(hc, "h23") == 0) replacement = u'H';
  else if (std::strcmp(hc, "h24") == 0) replacement = u'k';
  if (!replacement) return pattern;
  icu::UnicodeString result;
  bool inQuote = false;
  char16_t last = 0;
  for (int32_t i = 0; i < pattern.length(); ++i) {
    char16_t ch = pattern[i];
    if (ch == u'\'') {
      inQuote = !inQuote;
      result.append(ch);
    } else if (!inQuote && (ch == u'H' || ch == u'h' || ch == u'K' || ch == u'k')) {
      if (last == u'd') result.append(u' ');
      result.append(replacement);
    } else {
      result.append(ch);
    }
    last = ch;
  }
  return result;
}

void appendPart(std::string& out, int typeId, int sourceId, const icu::UnicodeString& str, int32_t begin, int32_t end) {
  std::string utf8;
  str.tempSubStringBetween(begin, end).toUTF8String(utf8);
  out += std::to_string(typeId);
  out += ' ';
  out += std::to_string(sourceId);
  out += ' ';
  out += std::to_string(utf8.size());
  out += ':';
  out += utf8;
}

std::optional<std::string> formatGeneral(const char* localeTag, const char* timeZoneId, const char* skeletonStr,
                          int dateStyle, int timeStyle, const char* hourCycle,
                          UDate start, UDate end, int mode) {
  start = std::trunc(start);
  end = std::trunc(end);
  UErrorCode status = U_ZERO_ERROR;
  auto locOpt = resolveLocale(localeTag);
  if (!locOpt) return {};
  auto locale = *locOpt;
  if (hourCycle && *hourCycle) {
    locale.setUnicodeKeywordValue("hc", hourCycle, status);
    if (!ok(status)) return {};
  }
  std::unique_ptr<icu::SimpleDateFormat> single;
  icu::UnicodeString intervalSkeleton;
  if (dateStyle >= 0 || timeStyle >= 0) {
    icu::DateFormat* raw = nullptr;
    if (dateStyle >= 0 && timeStyle >= 0) {
      raw = icu::DateFormat::createDateTimeInstance(toEStyle(dateStyle), toEStyle(timeStyle), locale);
    } else if (dateStyle >= 0) {
      raw = icu::DateFormat::createDateInstance(toEStyle(dateStyle), locale);
    } else {
      raw = icu::DateFormat::createTimeInstance(toEStyle(timeStyle), locale);
    }
    if (!raw) return {};
    single.reset(static_cast<icu::SimpleDateFormat*>(raw));
    icu::UnicodeString pattern;
    single->toPattern(pattern);
    if (timeStyle >= 0 && hourCycle && *hourCycle) {
      pattern = replaceHourCycleInPattern(pattern, hourCycle);
      single->applyPattern(pattern);
    }
    intervalSkeleton = icu::DateTimePatternGenerator::staticGetSkeleton(pattern, status);
    if (!ok(status)) return {};
  } else {
    const auto generator = std::unique_ptr<icu::DateTimePatternGenerator>(
        icu::DateTimePatternGenerator::createInstance(locale, status));
    if (!ok(status)) return {};
    auto pattern = generator->getBestPattern(
        icu::UnicodeString::fromUTF8(skeletonStr), UDATPG_MATCH_HOUR_FIELD_LENGTH, status);
    if (!ok(status)) return {};
    if (hourCycle && *hourCycle) pattern = replaceHourCycleInPattern(pattern, hourCycle);
    single = std::make_unique<icu::SimpleDateFormat>(pattern, locale, status);
    if (!ok(status)) return {};
    intervalSkeleton = icu::DateTimePatternGenerator::staticGetSkeleton(pattern, status);
    if (!ok(status)) return {};
  }
  auto interval = std::unique_ptr<icu::DateIntervalFormat>(
      icu::DateIntervalFormat::createInstance(intervalSkeleton, locale, status));
  if (!ok(status)) return {};
  const auto zone = std::unique_ptr<icu::TimeZone>(
      icu::TimeZone::createTimeZone(icu::UnicodeString::fromUTF8(timeZoneId && *timeZoneId ? timeZoneId : "UTC")));
  interval->setTimeZone(*zone);
  single->setTimeZone(*zone);
  const auto* baseCal = single->getCalendar();
  const bool iso8601 = std::strcmp(baseCal->getType(), "iso8601") == 0;
  if (iso8601) {
    const icu::DateFormatSymbols gregorian(locale, status);
    if (!ok(status)) return {};
    const auto setMonthNames = [&gregorian](icu::SimpleDateFormat& format) {
      icu::DateFormatSymbols symbols(*format.getDateFormatSymbols());
      for (auto context : {icu::DateFormatSymbols::FORMAT, icu::DateFormatSymbols::STANDALONE}) {
        for (auto width : {icu::DateFormatSymbols::WIDE, icu::DateFormatSymbols::ABBREVIATED,
                           icu::DateFormatSymbols::NARROW}) {
          int32_t count = 0;
          const auto* months = gregorian.getMonths(count, context, width);
          symbols.setMonths(months, count, context, width);
        }
      }
      format.setDateFormatSymbols(symbols);
    };
    setMonthNames(*single);
    auto* intervalDateFormat = const_cast<icu::DateFormat*>(interval->getDateFormat());
    setMonthNames(*static_cast<icu::SimpleDateFormat*>(intervalDateFormat));
  }
  const bool prolepticGregorian = iso8601 ||
      baseCal->getDynamicClassID() == icu::GregorianCalendar::getStaticClassID();
  constexpr UDate v8GregorianStart = -9007199254740992.;
  auto from = std::unique_ptr<icu::Calendar>(baseCal->clone());
  if (prolepticGregorian) {
    static_cast<icu::GregorianCalendar*>(from.get())->setGregorianChange(v8GregorianStart, status);
    if (!ok(status)) return {};
  }
  from->setTime(start, status);
  if (!ok(status)) return {};
  if (mode == 2) {
    icu::UnicodeString text;
    single->format(*from, text, nullptr, status);
    if (!ok(status)) return {};
    std::string utf8;
    return text.toUTF8String(utf8);
  }
  if (mode == 3) {
    std::string out;
    icu::UnicodeString singleText;
    icu::FieldPositionIterator fpIter;
    single->format(*from, singleText, &fpIter, status);
    if (!ok(status)) return {};
    int32_t prevEnd = 0;
    icu::FieldPosition fp;
    while (fpIter.next(fp)) {
      const int32_t s = fp.getBeginIndex();
      const int32_t l = fp.getEndIndex();
      if (s > prevEnd) { appendPart(out, 0, 0, singleText, prevEnd, s); prevEnd = s; }
      appendPart(out, icuFieldToPartType(fp.getField()), 0, singleText, s, l);
      prevEnd = l;
    }
    if (singleText.length() > prevEnd) appendPart(out, 0, 0, singleText, prevEnd, singleText.length());
    return out;
  }
  auto to = std::unique_ptr<icu::Calendar>(from->clone());
  to->setTime(end, status);
  if (!ok(status)) return {};
  auto value = interval->formatToValue(*from, *to, status);
  if (!ok(status)) return {};
  if (mode == 0) {
    icu::ConstrainedFieldPosition pos;
    pos.constrainCategory(UFIELD_CATEGORY_DATE_INTERVAL_SPAN);
    icu::UnicodeString text;
    if (!value.nextPosition(pos, status)) {
      single->format(*from, text, nullptr, status);
    } else {
      text = value.toString(status);
    }
    if (!ok(status)) return {};
    std::string utf8;
    return text.toUTF8String(utf8);
  }
  icu::UnicodeString result = value.toString(status);
  if (!ok(status)) return {};
  int32_t spanStart[2] = {0, 0};
  int32_t spanLimit[2] = {0, 0};
  bool hasRange = false;
  int32_t prevEnd = 0;
  std::string out;
  auto sourceFor = [&](int32_t s, int32_t l) -> int {
    if (spanStart[0] <= s && s <= spanLimit[0] && spanStart[0] <= l && l <= spanLimit[0]) return 1; // startRange
    if (spanStart[1] <= s && s <= spanLimit[1] && spanStart[1] <= l && l <= spanLimit[1]) return 2; // endRange
    return 3; // shared
  };
  icu::ConstrainedFieldPosition cfpos;
  while (value.nextPosition(cfpos, status)) {
    const int32_t cat = cfpos.getCategory();
    const int32_t field = cfpos.getField();
    const int32_t s = cfpos.getStart();
    const int32_t l = cfpos.getLimit();
    if (cat == UFIELD_CATEGORY_DATE_INTERVAL_SPAN) {
      hasRange = true;
      if (field >= 0 && field < 2) { spanStart[field] = s; spanLimit[field] = l; }
    } else if (cat == UFIELD_CATEGORY_DATE) {
      if (s > prevEnd) {
        appendPart(out, 0, sourceFor(prevEnd, s), result, prevEnd, s);
        prevEnd = s;
      }
      appendPart(out, icuFieldToPartType(field), sourceFor(s, l), result, s, l);
      prevEnd = l;
    }
  }
  if (!ok(status)) return {};
  if (hasRange) {
    if (result.length() > prevEnd) {
      appendPart(out, 0, sourceFor(prevEnd, result.length()), result, prevEnd, result.length());
    }
    return out;
  }
  // Practically equal: fall back to single-date formatter with source = "shared" (3).
  out.clear();
  icu::UnicodeString singleText;
  icu::FieldPositionIterator fpIter;
  single->format(*from, singleText, &fpIter, status);
  if (!ok(status)) return {};
  prevEnd = 0;
  icu::FieldPosition fp;
  while (fpIter.next(fp)) {
    const int32_t s = fp.getBeginIndex();
    const int32_t l = fp.getEndIndex();
    if (s > prevEnd) {
      appendPart(out, 0, 3, singleText, prevEnd, s);
      prevEnd = s;
    }
    appendPart(out, icuFieldToPartType(fp.getField()), 3, singleText, s, l);
    prevEnd = l;
  }
  if (singleText.length() > prevEnd) {
    appendPart(out, 0, 3, singleText, prevEnd, singleText.length());
  }
  return out;
}
#endif

#ifndef HERMES_INTL_DATETIME_SHARED
template<class Operation>
std::vector<double> measure(Operation op, int count, size_t& sink) {
  for (int i = 0; i < count / 5; ++i) sink += op().size();
  std::vector<double> samples;
  for (int sample = 0; sample < 7; ++sample) {
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < count; ++i) sink += op().size();
    samples.push_back(std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - start).count() / count);
  }
  return samples;
}

void print(const std::vector<double>& samples) {
  std::cout << '[';
  for (size_t i = 0; i < samples.size(); ++i) std::cout << (i ? "," : "") << samples[i];
  std::cout << ']';
}
#endif
}  // namespace

#ifdef HERMES_INTL_DATETIME_SHARED
// Result is owned by the caller and allocated with malloc.
extern "C" __attribute__((visibility("default"))) char* hi_datetime_range_utc(
    const char* locale, double start, double end) noexcept {
  thread_local FormatterFactory factory;
  auto f = factory.create(locale);
  if (!f) return nullptr;
  const auto text = format(*f, start, end);
  if (!text) return nullptr;
  auto* result = static_cast<char*>(std::malloc(text->size() + 1));
  if (result) std::memcpy(result, text->c_str(), text->size() + 1);
  return result;
}

extern "C" __attribute__((visibility("default"))) char* hi_datetime_range_format(
    const char* locale, const char* timeZone, const char* skeleton,
    int dateStyle, int timeStyle, const char* hourCycle,
    double start, double end, int parts) noexcept {
  const auto text = formatGeneral(locale, timeZone, skeleton, dateStyle, timeStyle, hourCycle, start, end, parts);
  if (!text) return nullptr;
  auto* result = static_cast<char*>(std::malloc(text->size() + 1));
  if (result) std::memcpy(result, text->c_str(), text->size() + 1);
  return result;
}

struct HiDateTimeFormat {
  icu::Locale locale;
  icu::UnicodeString intervalSkeleton;
  std::string hourCycle;
  std::unique_ptr<icu::SimpleDateFormat> single;
  std::unique_ptr<icu::DateIntervalFormat> interval;
  bool iso8601 = false;
};

namespace {
void applyIso8601Months(const icu::Locale& locale, icu::SimpleDateFormat& fmt, UErrorCode& status) {
  const icu::DateFormatSymbols gregorian(locale, status);
  if (U_FAILURE(status)) return;
  icu::DateFormatSymbols symbols(*fmt.getDateFormatSymbols());
  for (auto context : {icu::DateFormatSymbols::FORMAT, icu::DateFormatSymbols::STANDALONE}) {
    for (auto width : {icu::DateFormatSymbols::WIDE, icu::DateFormatSymbols::ABBREVIATED, icu::DateFormatSymbols::NARROW}) {
      int32_t count = 0;
      const auto* months = gregorian.getMonths(count, context, width);
      symbols.setMonths(months, count, context, width);
    }
  }
  fmt.setDateFormatSymbols(symbols);
}

icu::UnicodeString replaceSkeletonHourCycle(const icu::UnicodeString& input, const char* hc) {
  char16_t to = 0;
  if (std::strcmp(hc, "h11") == 0) to = u'K';
  else if (std::strcmp(hc, "h12") == 0) to = u'h';
  else if (std::strcmp(hc, "h23") == 0) to = u'H';
  else if (std::strcmp(hc, "h24") == 0) to = u'k';
  if (!to) return input;
  icu::UnicodeString result;
  for (int32_t i = 0; i < input.length(); ++i) {
    char16_t ch = input[i];
    if (ch == u'a' || ch == u'b' || ch == u'B') continue;
    if (ch == u'h' || ch == u'H' || ch == u'k' || ch == u'K' || ch == u'j' || ch == u'J' || ch == u'C') result.append(to);
    else result.append(ch);
  }
  return result;
}

std::string hourCycleFromPattern(const icu::UnicodeString& pattern) {
  bool inQuote = false;
  for (int32_t i = 0; i < pattern.length(); ++i) {
    char16_t ch = pattern[i];
    if (ch == u'\'') { inQuote = !inQuote; continue; }
    if (inQuote) continue;
    if (ch == u'K') return "h11";
    if (ch == u'h') return "h12";
    if (ch == u'H') return "h23";
    if (ch == u'k') return "h24";
  }
  return "";
}

bool isLegacyNonIanaZone(const std::string& upper) {
  static const char* const kLegacy[] = {
    "ACT", "AET", "AGT", "ART", "AST", "BET", "BST", "CAT", "CNT", "CST", "CTT",
    "EAT", "ECT", "IET", "IST", "JST", "MIT", "NET", "NST", "PLT", "PNT", "PRT",
    "PST", "SST", "VST", "EST5EDT", "CST6CDT", "MST7MDT", "PST8PDT", nullptr
  };
  // Keep standard POSIX links (EST5EDT etc. are IANA), reject Java/ICU 3-letter legacy aliases.
  for (int i = 0; i < 25; ++i) {
    if (upper == kLegacy[i]) return true;
  }
  return false;
}

char* dupString(const std::string& s) {
  auto* r = static_cast<char*>(std::malloc(s.size() + 1));
  if (r) std::memcpy(r, s.c_str(), s.size() + 1);
  return r;
}
}  // namespace

extern "C" __attribute__((visibility("default"))) char* hi_dtf_canonical_timezone(const char* tz) noexcept {
  if (!tz || !*tz) return nullptr;
  std::string upper(tz);
  for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  if (isLegacyNonIanaZone(upper)) return nullptr;
  thread_local std::unordered_map<std::string, std::string> zoneMap;
  if (zoneMap.empty()) {
    UErrorCode status = U_ZERO_ERROR;
    auto zones = std::unique_ptr<icu::StringEnumeration>(icu::TimeZone::createTimeZoneIDEnumeration(UCAL_ZONE_TYPE_ANY, nullptr, nullptr, status));
    if (U_SUCCESS(status) && zones) {
      const char* id = nullptr;
      while ((id = zones->next(nullptr, status)) != nullptr && U_SUCCESS(status)) {
        std::string u(id);
        for (char& c : u) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        zoneMap.emplace(std::move(u), id);
      }
    }
  }
  auto it = zoneMap.find(upper);
  return it != zoneMap.end() ? dupString(it->second) : nullptr;
}

extern "C" __attribute__((visibility("default"))) char* hi_dtf_default_timezone() noexcept {
  auto tz = std::unique_ptr<icu::TimeZone>(icu::TimeZone::createDefault());
  if (!tz) return dupString("UTC");
  icu::UnicodeString id, canonical;
  tz->getID(id);
  UErrorCode status = U_ZERO_ERROR;
  icu::TimeZone::getCanonicalID(id, canonical, status);
  if (U_FAILURE(status) || canonical.isEmpty() || canonical == u"Etc/UTC" || canonical == u"Etc/GMT" || canonical == u"GMT") {
    return dupString("UTC");
  }
  std::string utf8;
  return dupString(canonical.toUTF8String(utf8));
}

namespace {
struct CachedDtfPattern {
  icu::Locale fmtLocale;
  icu::UnicodeString pattern;
  icu::UnicodeString intervalSkeleton;
  std::string patHc;
  std::string meta;
  bool iso8601 = false;
};

icu::DateTimePatternGenerator* getCachedGenerator(const icu::Locale& locale, UErrorCode& status) {
  thread_local std::unordered_map<std::string, std::unique_ptr<icu::DateTimePatternGenerator>> cache;
  const std::string key = locale.getName();
  auto it = cache.find(key);
  if (it != cache.end()) return it->second.get();
  auto gen = std::unique_ptr<icu::DateTimePatternGenerator>(icu::DateTimePatternGenerator::createInstance(locale, status));
  if (U_FAILURE(status) || !gen) return nullptr;
  if (cache.size() >= 16) cache.clear();
  auto* ptr = gen.get();
  cache.emplace(key, std::move(gen));
  return ptr;
}

const CachedDtfPattern* resolveCachedDtfPattern(
    const char* localeTag, const char* skeletonStr, int dateStyle, int timeStyle, const char* hourCycleOpt, int hour12) {
  thread_local std::unordered_map<std::string, CachedDtfPattern> cache;
  std::string key;
  key.reserve(64);
  key += localeTag ? localeTag : "en-US"; key += '\t';
  key += skeletonStr ? skeletonStr : ""; key += '\t';
  key += std::to_string(dateStyle); key += '\t';
  key += std::to_string(timeStyle); key += '\t';
  key += hourCycleOpt ? hourCycleOpt : ""; key += '\t';
  key += std::to_string(hour12);
  auto it = cache.find(key);
  if (it != cache.end()) return &it->second;
  UErrorCode status = U_ZERO_ERROR;
  auto locOpt = resolveLocale(localeTag ? localeTag : "en-US");
  if (!locOpt) return nullptr;
  icu::Locale locale = *locOpt;
  char caBuf[64] = {};
  if (locale.getKeywordValue("calendar", caBuf, sizeof(caBuf), status) > 0 && U_SUCCESS(status)) {
    const char* bcpCa = uloc_toUnicodeLocaleType("ca", caBuf);
    auto cals = std::unique_ptr<icu::StringEnumeration>(icu::Calendar::getKeywordValuesForLocale("calendar", locale, false, status));
    bool validCa = false;
    const char* c = nullptr;
    while (cals && (c = cals->next(nullptr, status)) != nullptr && U_SUCCESS(status)) {
      const char* bc = uloc_toUnicodeLocaleType("ca", c);
      if (std::strcmp(c, caBuf) == 0 || (bc && bcpCa && std::strcmp(bc, bcpCa) == 0)) { validCa = true; break; }
    }
    status = U_ZERO_ERROR;
    if (!validCa) locale.setUnicodeKeywordValue("ca", nullptr, status);
  }
  status = U_ZERO_ERROR;
  char nuBuf[64] = {};
  if (locale.getKeywordValue("numbers", nuBuf, sizeof(nuBuf), status) > 0 && U_SUCCESS(status)) {
    auto ns = std::unique_ptr<icu::NumberingSystem>(icu::NumberingSystem::createInstanceByName(nuBuf, status));
    bool validNu = U_SUCCESS(status) && ns && !ns->isAlgorithmic() &&
        std::strcmp(nuBuf, "native") != 0 && std::strcmp(nuBuf, "traditio") != 0 && std::strcmp(nuBuf, "finance") != 0;
    status = U_ZERO_ERROR;
    if (!validNu) locale.setUnicodeKeywordValue("nu", nullptr, status);
  }
  status = U_ZERO_ERROR;
  icu::DateTimePatternGenerator* generator = getCachedGenerator(locale, status);
  if (U_FAILURE(status) || !generator) return nullptr;
  const UDateFormatHourCycle defHc = generator->getDefaultHourCycle(status);
  if (U_FAILURE(status)) return nullptr;
  std::string hcDefault = defHc == UDAT_HOUR_CYCLE_11 ? "h11" : defHc == UDAT_HOUR_CYCLE_12 ? "h12" : defHc == UDAT_HOUR_CYCLE_24 ? "h24" : "h23";
  std::string hc = (hourCycleOpt && *hourCycleOpt) ? std::string(hourCycleOpt) : "";
  if (hc.empty()) {
    char hcBuf[16] = {};
    if (locale.getKeywordValue("hc", hcBuf, sizeof(hcBuf), status) > 0 && U_SUCCESS(status)) {
      if (std::strcmp(hcBuf, "h11") == 0 || std::strcmp(hcBuf, "h12") == 0 || std::strcmp(hcBuf, "h23") == 0 || std::strcmp(hcBuf, "h24") == 0) hc = hcBuf;
    }
    status = U_ZERO_ERROR;
  }
  if (hour12 == 1) hc = (hcDefault == "h11" || std::strcmp(locale.getLanguage(), "ja") == 0) ? "h11" : "h12";
  else if (hour12 == 0) hc = (hcDefault == "h24") ? "h24" : "h23";
  else if (hc.empty()) hc = hcDefault;
  icu::Locale fmtLocale = locale;
  fmtLocale.setUnicodeKeywordValue("hc", hc.c_str(), status);
  if (U_FAILURE(status)) return nullptr;
  icu::UnicodeString pattern;
  if (dateStyle >= 0 || timeStyle >= 0) {
    std::unique_ptr<icu::DateFormat> raw;
    if (dateStyle >= 0 && timeStyle >= 0) raw.reset(icu::DateFormat::createDateTimeInstance(toEStyle(dateStyle), toEStyle(timeStyle), fmtLocale));
    else if (dateStyle >= 0) raw.reset(icu::DateFormat::createDateInstance(toEStyle(dateStyle), fmtLocale));
    else raw.reset(icu::DateFormat::createTimeInstance(toEStyle(timeStyle), fmtLocale));
    if (!raw) return nullptr;
    static_cast<icu::SimpleDateFormat*>(raw.get())->toPattern(pattern);
    if (timeStyle >= 0 && !hc.empty()) {
      const std::string curHc = hourCycleFromPattern(pattern);
      if (!curHc.empty() && curHc != hc) {
        icu::UnicodeString sk = icu::DateTimePatternGenerator::staticGetSkeleton(pattern, status);
        if (U_SUCCESS(status)) {
          sk = replaceSkeletonHourCycle(sk, hc.c_str());
          pattern = generator->getBestPattern(sk, UDATPG_MATCH_HOUR_FIELD_LENGTH, status);
          if (U_SUCCESS(status)) pattern = replaceHourCycleInPattern(pattern, hc.c_str());
        }
        status = U_ZERO_ERROR;
      }
    }
  } else {
    icu::UnicodeString sk = icu::UnicodeString::fromUTF8(skeletonStr ? skeletonStr : "yMd");
    char16_t hcChar = hc == "h11" ? u'K' : hc == "h12" ? u'h' : hc == "h24" ? u'k' : u'H';
    for (int32_t i = 0; i < sk.length(); ++i) {
      if (sk[i] == u'j' || sk[i] == u'J' || sk[i] == u'C') sk.setCharAt(i, hcChar);
    }
    pattern = generator->getBestPattern(sk, UDATPG_MATCH_HOUR_FIELD_LENGTH, status);
    if (U_FAILURE(status)) return nullptr;
    if (!hc.empty()) pattern = replaceHourCycleInPattern(pattern, hc.c_str());
  }
  icu::UnicodeString intervalSkeleton = icu::DateTimePatternGenerator::staticGetSkeleton(pattern, status);
  if (U_FAILURE(status)) return nullptr;
  if (std::strcmp(fmtLocale.getLanguage(), "en") == 0 && pattern.indexOf(static_cast<UChar>(0x202f)) >= 0) {
    pattern.findAndReplace(icu::UnicodeString(static_cast<UChar>(0x202f)), icu::UnicodeString(" "));
  }
  auto probeCal = std::unique_ptr<icu::Calendar>(icu::Calendar::createInstance(fmtLocale, status));
  const char* rawCal = (U_SUCCESS(status) && probeCal) ? probeCal->getType() : "gregorian";
  status = U_ZERO_ERROR;
  const bool iso8601 = std::strcmp(rawCal, "iso8601") == 0;
  const char* bcpCal = uloc_toUnicodeLocaleType("ca", rawCal);
  std::string calStr = bcpCal ? bcpCal : (rawCal ? rawCal : "gregory");
  if (calStr == "gregorian") calStr = "gregory";
  auto ns = std::unique_ptr<icu::NumberingSystem>(icu::NumberingSystem::createInstance(fmtLocale, status));
  std::string nuStr = (U_SUCCESS(status) && ns && ns->getName()) ? ns->getName() : "latn";
  std::string patHc = hourCycleFromPattern(pattern);
  std::string patUtf8;
  pattern.toUTF8String(patUtf8);
  if (cache.size() >= 32) cache.clear();
  auto [ins, _] = cache.emplace(std::move(key), CachedDtfPattern{fmtLocale, pattern, intervalSkeleton, patHc, calStr + "\t" + nuStr + "\t" + patHc + "\t" + patUtf8, iso8601});
  return &ins->second;
}

std::unique_ptr<icu::Calendar> cloneCachedCalendar(const icu::Locale& locale, const std::string& tzStr, UErrorCode& status) {
  thread_local std::unordered_map<std::string, std::unique_ptr<icu::Calendar>> cache;
  const std::string key = tzStr + "\t" + locale.getName();
  auto it = cache.find(key);
  if (it != cache.end()) return std::unique_ptr<icu::Calendar>(it->second->clone());
  auto* zone = icu::TimeZone::createTimeZone(icu::UnicodeString::fromUTF8(tzStr));
  auto cal = std::unique_ptr<icu::Calendar>(icu::Calendar::createInstance(zone, locale, status));
  if (U_FAILURE(status) || !cal) return nullptr;
  if (std::strcmp(cal->getType(), "iso8601") == 0 || cal->getDynamicClassID() == icu::GregorianCalendar::getStaticClassID()) {
    static_cast<icu::GregorianCalendar*>(cal.get())->setGregorianChange(-9007199254740992., status);
    if (U_FAILURE(status)) return nullptr;
  }
  if (cache.size() >= 16) cache.clear();
  auto result = std::unique_ptr<icu::Calendar>(cal->clone());
  cache.emplace(key, std::move(cal));
  return result;
}
}  // namespace

extern "C" __attribute__((visibility("default"))) HiDateTimeFormat* hi_dtf_new(
    const char* localeTag, const char* timeZoneId, const char* skeletonStr,
    int dateStyle, int timeStyle, const char* hourCycleOpt, int hour12, char** resolvedMetaOut) noexcept {
  const CachedDtfPattern* cached = resolveCachedDtfPattern(localeTag, skeletonStr, dateStyle, timeStyle, hourCycleOpt, hour12);
  if (!cached) return nullptr;
  UErrorCode status = U_ZERO_ERROR;
  auto single = std::make_unique<icu::SimpleDateFormat>(cached->pattern, cached->fmtLocale, status);
  if (U_FAILURE(status)) return nullptr;
  std::string tzStr = (timeZoneId && *timeZoneId) ? timeZoneId : "UTC";
  if (tzStr[0] == '+' || tzStr[0] == '-') tzStr = (tzStr == "-00:00" || tzStr == "+00:00") ? "GMT" : ("GMT" + tzStr);
  auto cal = cloneCachedCalendar(cached->fmtLocale, tzStr, status);
  if (U_FAILURE(status) || !cal) return nullptr;
  single->adoptCalendar(cal.release());
  if (cached->iso8601) { applyIso8601Months(cached->fmtLocale, *single, status); if (U_FAILURE(status)) return nullptr; }
  if (resolvedMetaOut) *resolvedMetaOut = dupString(cached->meta);
  return new HiDateTimeFormat{cached->fmtLocale, cached->intervalSkeleton, cached->patHc, std::move(single), nullptr, cached->iso8601};
}

extern "C" __attribute__((visibility("default"))) int hi_dtf_is_valid_calendar(const char* localeTag, const char* ca) noexcept {
  if (!ca || !*ca) return 0;
  UErrorCode status = U_ZERO_ERROR;
  auto locOpt = resolveLocale(localeTag ? localeTag : "en-US");
  if (!locOpt) return 0;
  auto cals = std::unique_ptr<icu::StringEnumeration>(icu::Calendar::getKeywordValuesForLocale("calendar", *locOpt, false, status));
  const char* bcp = uloc_toUnicodeLocaleType("ca", ca);
  const char* c = nullptr;
  while (cals && (c = cals->next(nullptr, status)) != nullptr && U_SUCCESS(status)) {
    const char* bc = uloc_toUnicodeLocaleType("ca", c);
    if (std::strcmp(c, ca) == 0 || (bc && std::strcmp(bc, ca) == 0) || (bc && bcp && std::strcmp(bc, bcp) == 0)) return 1;
  }
  return 0;
}

extern "C" __attribute__((visibility("default"))) int hi_dtf_is_valid_numbering_system(const char* nu) noexcept {
  if (!nu || !*nu || std::strcmp(nu, "native") == 0 || std::strcmp(nu, "traditio") == 0 || std::strcmp(nu, "finance") == 0) return 0;
  UErrorCode status = U_ZERO_ERROR;
  auto ns = std::unique_ptr<icu::NumberingSystem>(icu::NumberingSystem::createInstanceByName(nu, status));
  return (U_SUCCESS(status) && ns && !ns->isAlgorithmic()) ? 1 : 0;
}

extern "C" __attribute__((visibility("default"))) void hi_dtf_free(HiDateTimeFormat* f) noexcept {
  delete f;
}

extern "C" __attribute__((visibility("default"))) char* hi_dtf_format(HiDateTimeFormat* f, double start, double end, int mode) noexcept {
  if (!f || !f->single) return nullptr;
  start = std::trunc(start);
  end = std::trunc(end);
  UErrorCode status = U_ZERO_ERROR;
  auto from = std::unique_ptr<icu::Calendar>(f->single->getCalendar()->clone());
  from->setTime(start, status);
  if (U_FAILURE(status)) return nullptr;
  if (mode == 2) {
    icu::UnicodeString text;
    f->single->format(*from, text, nullptr, status);
    if (U_FAILURE(status)) return nullptr;
    std::string utf8;
    return dupString(text.toUTF8String(utf8));
  }
  if (mode == 3) {
    std::string out;
    icu::UnicodeString singleText;
    icu::FieldPositionIterator fpIter;
    f->single->format(*from, singleText, &fpIter, status);
    if (U_FAILURE(status)) return nullptr;
    int32_t prevEnd = 0;
    icu::FieldPosition fp;
    while (fpIter.next(fp)) {
      const int32_t s = fp.getBeginIndex(), l = fp.getEndIndex();
      if (s > prevEnd) { appendPart(out, 0, 0, singleText, prevEnd, s); prevEnd = s; }
      appendPart(out, icuFieldToPartType(fp.getField()), 0, singleText, s, l);
      prevEnd = l;
    }
    if (singleText.length() > prevEnd) appendPart(out, 0, 0, singleText, prevEnd, singleText.length());
    return dupString(out);
  }
  if (!f->interval) {
    f->interval.reset(icu::DateIntervalFormat::createInstance(f->intervalSkeleton, f->locale, status));
    if (U_FAILURE(status) || !f->interval) return nullptr;
    f->interval->setTimeZone(f->single->getTimeZone());
    if (f->iso8601) {
      auto* ivDf = const_cast<icu::DateFormat*>(f->interval->getDateFormat());
      applyIso8601Months(f->locale, *static_cast<icu::SimpleDateFormat*>(ivDf), status);
      if (U_FAILURE(status)) return nullptr;
    }
  }
  auto to = std::unique_ptr<icu::Calendar>(from->clone());
  to->setTime(end, status);
  if (U_FAILURE(status)) return nullptr;
  auto value = f->interval->formatToValue(*from, *to, status);
  if (U_FAILURE(status)) return nullptr;
  if (mode == 0) {
    icu::ConstrainedFieldPosition pos;
    pos.constrainCategory(UFIELD_CATEGORY_DATE_INTERVAL_SPAN);
    icu::UnicodeString text;
    if (!value.nextPosition(pos, status)) f->single->format(*from, text, nullptr, status);
    else text = value.toString(status);
    if (U_FAILURE(status)) return nullptr;
    std::string utf8;
    return dupString(text.toUTF8String(utf8));
  }
  icu::UnicodeString result = value.toString(status);
  if (U_FAILURE(status)) return nullptr;
  int32_t spanStart[2] = {0, 0}, spanLimit[2] = {0, 0};
  bool hasRange = false;
  int32_t prevEnd = 0;
  std::string out;
  auto sourceFor = [&](int32_t s, int32_t l) -> int {
    if (spanStart[0] <= s && s <= spanLimit[0] && spanStart[0] <= l && l <= spanLimit[0]) return 1;
    if (spanStart[1] <= s && s <= spanLimit[1] && spanStart[1] <= l && l <= spanLimit[1]) return 2;
    return 3;
  };
  icu::ConstrainedFieldPosition cfpos;
  while (value.nextPosition(cfpos, status)) {
    const int32_t cat = cfpos.getCategory(), field = cfpos.getField(), s = cfpos.getStart(), l = cfpos.getLimit();
    if (cat == UFIELD_CATEGORY_DATE_INTERVAL_SPAN) {
      hasRange = true;
      if (field >= 0 && field < 2) { spanStart[field] = s; spanLimit[field] = l; }
    } else if (cat == UFIELD_CATEGORY_DATE) {
      if (s > prevEnd) { appendPart(out, 0, sourceFor(prevEnd, s), result, prevEnd, s); prevEnd = s; }
      appendPart(out, icuFieldToPartType(field), sourceFor(s, l), result, s, l);
      prevEnd = l;
    }
  }
  if (U_FAILURE(status)) return nullptr;
  if (hasRange) {
    if (result.length() > prevEnd) appendPart(out, 0, sourceFor(prevEnd, result.length()), result, prevEnd, result.length());
    return dupString(out);
  }
  out.clear();
  icu::UnicodeString singleText;
  icu::FieldPositionIterator fpIter;
  f->single->format(*from, singleText, &fpIter, status);
  if (U_FAILURE(status)) return nullptr;
  prevEnd = 0;
  icu::FieldPosition fp;
  while (fpIter.next(fp)) {
    const int32_t s = fp.getBeginIndex(), l = fp.getEndIndex();
    if (s > prevEnd) { appendPart(out, 0, 3, singleText, prevEnd, s); prevEnd = s; }
    appendPart(out, icuFieldToPartType(fp.getField()), 3, singleText, s, l);
    prevEnd = l;
  }
  if (singleText.length() > prevEnd) appendPart(out, 0, 3, singleText, prevEnd, singleText.length());
  return dupString(out);
}
#else
int main(int argc, char** argv) {
  const bool epochMs = argc == 2 && std::strcmp(argv[1], "--epoch-ms") == 0;
  if (argc != 1 && !epochMs) return 2;
  FormatterFactory factory;
  std::string line;
  while (std::getline(std::cin, line)) {
    const auto first = line.find('\t');
    const auto second = line.find('\t', first + 1);
    if (first == std::string::npos || second == std::string::npos) return 1;
    if (epochMs) {
      const auto fmt = factory.create(line.substr(0, first));
      const auto text = fmt ? format(*fmt, std::stod(line.substr(first + 1, second - first - 1)),
                                     std::stod(line.substr(second + 1))) : std::nullopt;
      std::cout << (text ? *text : "\001native error") << '\n';
      continue;
    }
    const auto fmt = factory.create(line.substr(0, first));
    const auto a = date(line.substr(first + 1, second - first - 1));
    const auto b = date(line.substr(second + 1));
    const auto text = (fmt && a && b) ? format(*fmt, *a, *b) : std::nullopt;
    if (!text) return 1;
    std::cout << *text << '\n';
  }
  if (epochMs) return 0;
  const auto start = date("2026-11-02");
  const auto end = date("2026-11-07");
  const auto fmt = factory.create("en-US");
  if (!start || !end || !fmt) return 1;
  size_t sink = 0;
  std::cout << "{\"reuse\":";
  print(measure([&] { return *format(*fmt, *start, *end); }, 50000, sink));
  std::cout << ",\"construct\":";
  print(measure([&] { return *format(*factory.create("en-US"), *start, *end); }, 3000, sink));
  std::cout << ",\"sink\":" << sink << "}\n";
  return 0;
}
#endif
