// Calendar checks for the console clock and "days together".
#include <cassert>
#include <cstdio>
#include "../../include/wall_clock.h"
using namespace WallClock;

int main() {
  const int32_t start = daysFromCivil(2025, 4, 27);
  // Days passed since 27 April 2025.
  assert(daysTogether(start, start) == 0);
  assert(daysTogether(start, daysFromCivil(2025, 4, 28)) == 1);
  assert(daysTogether(start, daysFromCivil(2025, 5, 27)) == 30);
  assert(daysTogether(start, daysFromCivil(2026, 4, 27)) == 365);
  assert(daysTogether(start, daysFromCivil(2026, 12, 13)) == 595);
  assert(daysTogether(start, daysFromCivil(2025, 4, 26)) == 0);   // Before the start.

  // Every minute-by-day round trip from 2024 to 2099, and each day follows the previous one.
  int32_t prev = daysFromCivil(2023, 12, 31);
  for (int y = 2024; y <= 2099; ++y)
    for (unsigned m = 1; m <= 12; ++m)
      for (unsigned d = 1; d <= daysInMonth(y, m); ++d) {
        const int32_t day = daysFromCivil(y, m, d);
        assert(day == prev + 1);
        prev = day;
        const DateTime t{y, m, d, 23, 59};
        const DateTime back = fromEpoch(toEpoch(t));
        assert(back.year == y && back.month == m && back.day == d && back.hour == 23 && back.minute == 59);
        // One minute later it is the next day, 00:00.
        const DateTime next = fromEpoch(toEpoch(t) + 60);
        assert(next.hour == 0 && next.minute == 0 && dayOf(toEpoch(next)) == day + 1);
      }
  assert(daysInMonth(2028, 2) == 29 && daysInMonth(2026, 2) == 28 && daysInMonth(2100, 2) == 28);

  // A clock left running: 1 000 000 seconds after 13.12.2026 12:00.
  const DateTime later = fromEpoch(toEpoch({2026, 12, 13, 12, 0}) + 1000000);
  assert(later.year == 2026 && later.month == 12 && later.day == 25 && later.hour == 1 && later.minute == 46);

  std::puts("clock_check: ok");
}
