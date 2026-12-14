#pragma once
#include <stdint.h>
// Calendar math for the console's own clock: no time zones, no leap seconds. Days are
// counted from 1970-01-01 (day 0) with the civil-calendar algorithm by Howard Hinnant,
// so "days together" is just the difference of two day numbers.
namespace WallClock {

struct DateTime { int year; unsigned month, day, hour, minute; };

constexpr bool leapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

constexpr unsigned daysInMonth(int y, unsigned m) {
  return m == 2 ? (leapYear(y) ? 29 : 28) : (m == 4 || m == 6 || m == 9 || m == 11) ? 30 : 31;
}

// Day number of y-m-d (1970-01-01 = 0).
constexpr int32_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = unsigned(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + int32_t(doe) - 719468;
}

inline void civilFromDays(int32_t z, int& y, unsigned& m, unsigned& d) {
  z += 719468;
  const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = unsigned(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = int(yoe) + era * 400 + (m <= 2);
}

inline int32_t dayOf(int64_t epoch) {
  return int32_t(epoch >= 0 ? epoch / 86400 : (epoch - 86399) / 86400);
}

inline int64_t toEpoch(const DateTime& t) {
  return int64_t(daysFromCivil(t.year, t.month, t.day)) * 86400 + t.hour * 3600 + t.minute * 60;
}

inline DateTime fromEpoch(int64_t epoch) {
  const int32_t day = dayOf(epoch);
  const int64_t second = epoch - int64_t(day) * 86400;
  DateTime t{};
  civilFromDays(day, t.year, t.month, t.day);
  t.hour = unsigned(second / 3600);
  t.minute = unsigned(second / 60 % 60);
  return t;
}

// Days that have passed since the "since" date: 0 on that day itself, 1 the day after.
// A "since" date in the future gives 0.
inline unsigned daysTogether(int32_t since, int32_t today) {
  return today >= since ? unsigned(today - since) : 0;
}
}  // namespace WallClock
