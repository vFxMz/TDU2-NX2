// Force-included in every C++ file of the Switch 2 build: functions newlib lacks.
#pragma once
#include <arpa/inet.h>
#include <locale.h>
#include <stdlib.h>
#include <time.h>

// Only the "C" locale is ever requested, which is what plain strtof uses here.
static inline float strtof_l(const char* s, char** end, locale_t) { return strtof(s, end); }

// UTC broken-down time to epoch seconds (days-from-civil, proleptic Gregorian).
static inline time_t timegm(struct tm* t) {
  long long y = t->tm_year + 1900LL, m = t->tm_mon + 1;
  y += (m - 1) / 12;
  m = (m - 1) % 12 + 1;
  if (m < 1) { m += 12; --y; }
  if (m <= 2) --y;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const long long yoe = y - era * 400;
  const long long doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + t->tm_mday - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long long days = era * 146097 + doe - 719468;
  return static_cast<time_t>(days * 86400 + t->tm_hour * 3600LL + t->tm_min * 60LL + t->tm_sec);
}

// No per-process/per-thread CPU clocks on Horizon: perf counters see wall time.
#ifndef CLOCK_PROCESS_CPUTIME_ID
#define CLOCK_PROCESS_CPUTIME_ID CLOCK_MONOTONIC
#endif
#ifndef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID CLOCK_MONOTONIC
#endif

// Horizon has one monotonic clock; dlopen has no "already loaded" query.
#ifndef CLOCK_MONOTONIC_RAW
#define CLOCK_MONOTONIC_RAW CLOCK_MONOTONIC
#endif
#include <dlfcn.h>
#ifndef RTLD_NOLOAD
#define RTLD_NOLOAD 0
#endif
