// Standalone CLI parity & speed probe for the ICU4C DateTimeFormat backend.
// Build: c++ -std=c++17 -O3 $(pkg-config --cflags icu-i18n icu-uc) -Icpp \
//          bench/datetime-range-icu4c.cpp cpp/datetime_icu4c.cpp $(pkg-config --libs icu-i18n icu-uc) \
//          -o rust/target/datetime-range-icu4c
#include "datetime_icu4c.h"

#include <unicode/gregocal.h>
#include <unicode/timezone.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace {
std::optional<UDate> parseIsoDate(const std::string& iso) {
  int year, month, day;
  if (std::sscanf(iso.c_str(), "%d-%d-%d", &year, &month, &day) != 3) return {};
  UErrorCode status = U_ZERO_ERROR;
  icu::GregorianCalendar cal(*icu::TimeZone::getGMT(), status);
  if (U_FAILURE(status)) return {};
  cal.setGregorianChange(-8.64e15, status);
  if (U_FAILURE(status)) return {};
  cal.clear();
  cal.set(year, month - 1, day);
  const auto result = cal.getTime(status);
  if (U_FAILURE(status)) return {};
  return result;
}

template <class Op>
std::vector<double> measure(Op op, int count, size_t& sink) {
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

void printSamples(const std::vector<double>& samples) {
  std::cout << '[';
  for (size_t i = 0; i < samples.size(); ++i) std::cout << (i ? "," : "") << samples[i];
  std::cout << ']';
}

std::optional<std::string> runRange(HiDateTimeFormat* fmt, UDate a, UDate b) {
  std::unique_ptr<char, decltype(&std::free)> out(hi_dtf_format(fmt, a, b, 0), std::free);
  if (!out) return {};
  return std::string(out.get());
}
}  // namespace

int main(int argc, char** argv) {
  const bool epochMs = argc == 2 && std::strcmp(argv[1], "--epoch-ms") == 0;
  if (argc != 1 && !epochMs) return 2;
  std::string line, lastLoc;
  std::unique_ptr<HiDateTimeFormat, decltype(&hi_dtf_free)> fmt(nullptr, hi_dtf_free);
  while (std::getline(std::cin, line)) {
    const auto first = line.find('\t');
    const auto second = line.find('\t', first + 1);
    if (first == std::string::npos || second == std::string::npos) return 1;
    const auto loc = line.substr(0, first);
    if (!fmt || loc != lastLoc) {
      fmt.reset(hi_dtf_new(loc.c_str(), "UTC", "yMMMd", -1, -1, "", -1, nullptr));
      lastLoc = loc;
    }
    if (epochMs) {
      const auto text = fmt ? runRange(fmt.get(), std::stod(line.substr(first + 1, second - first - 1)),
                                       std::stod(line.substr(second + 1))) : std::nullopt;
      std::cout << (text ? *text : "\001native error") << '\n';
      continue;
    }
    const auto a = parseIsoDate(line.substr(first + 1, second - first - 1));
    const auto b = parseIsoDate(line.substr(second + 1));
    const auto text = (fmt && a && b) ? runRange(fmt.get(), *a, *b) : std::nullopt;
    if (!text) return 1;
    std::cout << *text << '\n';
  }
  if (epochMs) return 0;
  const auto start = parseIsoDate("2026-11-02"), end = parseIsoDate("2026-11-07");
  std::unique_ptr<HiDateTimeFormat, decltype(&hi_dtf_free)> reused(
      hi_dtf_new("en-US", "UTC", "yMMMd", -1, -1, "", -1, nullptr), hi_dtf_free);
  if (!start || !end || !reused) return 1;
  size_t sink = 0;
  std::cout << "{\"reuse\":";
  printSamples(measure([&] { return *runRange(reused.get(), *start, *end); }, 50000, sink));
  std::cout << ",\"construct\":";
  printSamples(measure([&] {
    std::unique_ptr<HiDateTimeFormat, decltype(&hi_dtf_free)> c(
        hi_dtf_new("en-US", "UTC", "yMMMd", -1, -1, "", -1, nullptr), hi_dtf_free);
    return *runRange(c.get(), *start, *end);
  }, 3000, sink));
  std::cout << ",\"sink\":" << sink << "}\n";
  return 0;
}
