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
