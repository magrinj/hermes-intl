// Experimental backend comparison; not linked into the library.
#include <unicode/calendar.h>
#include <unicode/dtitvfmt.h>
#include <unicode/dtptngen.h>
#include <unicode/gregocal.h>
#include <unicode/locid.h>
#include <unicode/timezone.h>
#include <unicode/smpdtfmt.h>
#include <unicode/ures.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
struct Formatter {
  std::unique_ptr<icu::DateIntervalFormat> interval;
  std::unique_ptr<icu::SimpleDateFormat> single;
};

void check(UErrorCode status) {
  if (U_FAILURE(status)) throw std::runtime_error(u_errorName(status));
}

bool hasCalendarData(const char* name) {
  UErrorCode status = U_ZERO_ERROR;
  const auto bundle = std::unique_ptr<UResourceBundle, decltype(&ures_close)>(
      ures_open(nullptr, name, &status), ures_close);
  if (!bundle || status != U_ZERO_ERROR) return false;
  const auto calendar = std::unique_ptr<UResourceBundle, decltype(&ures_close)>(
      ures_getByKey(bundle.get(), "calendar", nullptr, &status), ures_close);
  return calendar && status == U_ZERO_ERROR;
}

icu::Locale resolveLocale(const std::string& tag) {
  UErrorCode status = U_ZERO_ERROR;
  auto locale = icu::Locale::forLanguageTag(tag, status);
  check(status);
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

DatePattern resolvePattern(const std::string& tag) {
  UErrorCode status = U_ZERO_ERROR;
  const auto locale = resolveLocale(tag);
  // Select the actual pattern before extracting its skeleton, as V8 does.
  const auto generator = std::unique_ptr<icu::DateTimePatternGenerator>(
      icu::DateTimePatternGenerator::createInstance(locale, status));
  check(status);
  const auto pattern = generator->getBestPattern(icu::UnicodeString("yMMMd"), status);
  check(status);
  const auto skeleton = icu::DateTimePatternGenerator::staticGetSkeleton(pattern, status);
  check(status);
  return {locale, pattern, skeleton};
}

Formatter formatter(const DatePattern& data) {
  UErrorCode status = U_ZERO_ERROR;
  auto interval = std::unique_ptr<icu::DateIntervalFormat>(
      icu::DateIntervalFormat::createInstance(data.skeleton, data.locale, status));
  check(status);
  auto single = std::make_unique<icu::SimpleDateFormat>(data.pattern, data.locale, status);
  check(status);
  interval->setTimeZone(*icu::TimeZone::getGMT());
  single->setTimeZone(*icu::TimeZone::getGMT());
  return {std::move(interval), std::move(single)};
}

class FormatterFactory {
 public:
  Formatter create(const std::string& tag) {
    // Cache only the last locale's pattern for this fixed set of options.
    // Every construction still owns fresh, mutable ICU formatters.
    if (!last_ || last_->first != tag) last_.emplace(tag, resolvePattern(tag));
    return formatter(last_->second);
  }

 private:
  std::optional<std::pair<std::string, DatePattern>> last_;
};

#ifndef HERMES_INTL_DATETIME_SHARED
UDate date(const std::string& iso) {
  int year, month, day;
  if (std::sscanf(iso.c_str(), "%d-%d-%d", &year, &month, &day) != 3) {
    throw std::runtime_error("expected YYYY-MM-DD");
  }
  UErrorCode status = U_ZERO_ERROR;
  icu::GregorianCalendar cal(*icu::TimeZone::getGMT(), status);
  check(status);
  cal.setGregorianChange(-8.64e15, status);
  check(status);
  cal.clear();
  cal.set(year, month - 1, day);
  const auto result = cal.getTime(status);
  check(status);
  return result;
}

#endif

std::string format(const Formatter& fmt, UDate start, UDate end) {
  UErrorCode status = U_ZERO_ERROR;
  const icu::DateInterval range(start, end);
  auto value = fmt.interval->formatToValue(range, status);
  check(status);
  icu::ConstrainedFieldPosition pos;
  pos.constrainCategory(UFIELD_CATEGORY_DATE_INTERVAL_SPAN);
  // V8 falls back to the original single-date formatter when ICU emits no span.
  icu::UnicodeString text;
  if (!value.nextPosition(pos, status)) {
    fmt.single->format(start, text);
    text.findAndReplace(icu::UnicodeString(static_cast<UChar>(0x202f)), icu::UnicodeString(" "));
  } else {
    text = value.toString(status);
  }
  check(status);
  std::string utf8;
  return text.toUTF8String(utf8);
}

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
  try {
    thread_local FormatterFactory factory;
    const auto text = format(factory.create(locale), start, end);
    auto* result = static_cast<char*>(std::malloc(text.size() + 1));
    if (result) std::memcpy(result, text.c_str(), text.size() + 1);
    return result;
  } catch (...) {
    return nullptr;
  }
}
#else
int main() try {
  FormatterFactory factory;
  std::string line;
  while (std::getline(std::cin, line)) {
    const auto first = line.find('\t');
    const auto second = line.find('\t', first + 1);
    if (first == std::string::npos || second == std::string::npos) return 1;
    const auto fmt = factory.create(line.substr(0, first));
    std::cout << format(fmt, date(line.substr(first + 1, second - first - 1)),
                       date(line.substr(second + 1))) << '\n';
  }
  const auto start = date("2026-11-02");
  const auto end = date("2026-11-07");
  const auto fmt = factory.create("en-US");
  size_t sink = 0;
  std::cout << "{\"reuse\":";
  print(measure([&] { return format(fmt, start, end); }, 50000, sink));
  std::cout << ",\"construct\":";
  print(measure([&] { return format(factory.create("en-US"), start, end); }, 3000, sink));
  std::cout << ",\"sink\":" << sink << "}\n";
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
#endif
