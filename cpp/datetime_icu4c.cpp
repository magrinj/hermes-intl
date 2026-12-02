// Opt-in ICU4C 78.3 backend for Intl.DateTimeFormat (compiled without C++ exceptions).
#include "datetime_icu4c.h"

#include <unicode/calendar.h>
#include <unicode/dtfmtsym.h>
#include <unicode/dtitvfmt.h>
#include <unicode/dtptngen.h>
#include <unicode/fpositer.h>
#include <unicode/gregocal.h>
#include <unicode/locid.h>
#include <unicode/numsys.h>
#include <unicode/smpdtfmt.h>
#include <unicode/strenum.h>
#include <unicode/timezone.h>
#include <unicode/uloc.h>
#include <unicode/ures.h>

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

struct HiDateTimeFormat {
  icu::Locale locale;
  icu::UnicodeString intervalSkeleton;
  std::string hourCycle;
  std::unique_ptr<icu::SimpleDateFormat> single;
  std::unique_ptr<icu::DateIntervalFormat> interval;
  bool iso8601 = false;
};

namespace {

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
  if (U_FAILURE(status)) return {};
  const std::string language = locale.getLanguage();
  const std::string script = locale.getScript();
  if (!language.empty() &&
      (hasCalendarData(locale.getBaseName()) ||
       (!script.empty() && hasCalendarData((language + "_" + script).c_str())) ||
       hasCalendarData(language.c_str()) ||
       (language == "nb" && hasCalendarData("no")))) {
    return locale;
  }
  return icu::Locale::getUS();
}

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

bool isLegacyNonIanaZone(const std::string& upper) {
  static const char* const kLegacy[] = {
    "ACT", "AET", "AGT", "ART", "AST", "BET", "BST", "CAT", "CNT", "CST", "CTT",
    "EAT", "ECT", "IET", "IST", "JST", "MIT", "NET", "NST", "PLT", "PNT", "PRT",
    "PST", "SST", "VST",
  };
  for (const char* name : kLegacy) {
    if (upper == name) return true;
  }
  return false;
}

char* dupString(const std::string& s) {
  auto* r = static_cast<char*>(std::malloc(s.size() + 1));
  if (r) std::memcpy(r, s.c_str(), s.size() + 1);
  return r;
}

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
  // Match V8/Chromium CLDR patch: replace U+202F in resolved patterns with ASCII space.
  if (pattern.indexOf(static_cast<UChar>(0x202f)) >= 0) {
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
  auto [ins, _] = cache.emplace(
      std::move(key),
      CachedDtfPattern{fmtLocale, pattern, intervalSkeleton, patHc, calStr + "\t" + nuStr + "\t" + patHc + "\t" + patUtf8, iso8601});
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
  if (cached->iso8601) {
    applyIso8601Months(cached->fmtLocale, *single, status);
    if (U_FAILURE(status)) return nullptr;
  }
  if (resolvedMetaOut) *resolvedMetaOut = dupString(cached->meta);
  return new HiDateTimeFormat{cached->fmtLocale, cached->intervalSkeleton, cached->patHc, std::move(single), nullptr, cached->iso8601};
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
