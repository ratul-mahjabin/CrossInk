#pragma once

#include <cstdint>

// Calendar math on YYYYMMDD days and "wall-clock" epoch seconds (local time
// counted as if it were UTC). Pure arithmetic: no time zone and no mktime(),
// so results match on the device (TZ unset) and on a host with any TZ.
namespace civildate {

constexpr int64_t SECONDS_PER_DAY = 24 * 3600;

// Days since 1970-01-01 (proleptic Gregorian, H. Hinnant's algorithm).
constexpr int64_t daysFromCivil(int64_t y, const unsigned m, const unsigned d) {
  y -= m <= 2 ? 1 : 0;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

constexpr uint32_t dayFromDayNumber(int64_t z) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;
  const int64_t y = static_cast<int64_t>(yoe) + era * 400 + (m <= 2 ? 1 : 0);
  return static_cast<uint32_t>(y * 10000 + m * 100 + d);
}

constexpr int64_t dayNumber(const uint32_t day) { return daysFromCivil(day / 10000, day / 100 % 100, day % 100); }

// 0 stays 0 ("no date").
constexpr uint32_t addDays(const uint32_t day, const int delta) {
  return day == 0 ? 0 : dayFromDayNumber(dayNumber(day) + delta);
}
constexpr uint32_t fromEpoch(const int64_t epoch) {
  if (epoch <= 0) return 0;
  return dayFromDayNumber(epoch / SECONDS_PER_DAY);
}
constexpr int64_t startOfDayEpoch(const uint32_t day) { return dayNumber(day) * SECONDS_PER_DAY; }
constexpr int64_t endOfDayEpoch(const uint32_t day) { return startOfDayEpoch(day) + SECONDS_PER_DAY - 1; }
// 0 = Sunday. 1970-01-01 was a Thursday.
constexpr int weekday(const uint32_t day) {
  const int64_t n = dayNumber(day);
  return static_cast<int>(n >= -4 ? (n + 4) % 7 : (n + 5) % 7 + 6);
}

static_assert(fromEpoch(0) == 0);
static_assert(dayFromDayNumber(0) == 19700101);
static_assert(addDays(20240228, 1) == 20240229 && addDays(20240301, -1) == 20240229);
static_assert(addDays(20251231, 1) == 20260101);
static_assert(weekday(20261122) == 0);  // a Sunday

}  // namespace civildate
