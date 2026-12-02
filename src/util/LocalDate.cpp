#include "LocalDate.h"

#include <ctime>

#include "activities/reader/ReadingStatsUtils.h"

namespace localdate {

int64_t nowEpoch() {
  ReadingStatsDateTime now;
  if (!getCurrentLocalDailyReadingDateTime(now)) return 0;
  return civildate::daysFromCivil(now.date.year, now.date.month, now.date.day) * civildate::SECONDS_PER_DAY +
         now.hour * 3600 + now.minute * 60 + now.second;
}

uint32_t today() {
  ReadingStatsDateTime now;
  if (!getCurrentLocalDailyReadingDateTime(now)) return 0;
  return static_cast<uint32_t>(now.date.year * 10000 + now.date.month * 100 + now.date.day);
}

void format(const uint32_t day, const char* fmt, char* out, const size_t outSize) {
  if (outSize == 0) return;
  out[0] = '\0';
  if (day == 0) return;
  struct tm t{};
  t.tm_year = static_cast<int>(day / 10000) - 1900;
  t.tm_mon = static_cast<int>(day / 100 % 100) - 1;
  t.tm_mday = static_cast<int>(day % 100);
  t.tm_hour = 12;
  t.tm_wday = civildate::weekday(day);
  t.tm_yday = static_cast<int>(civildate::dayNumber(day) - civildate::daysFromCivil(day / 10000, 1, 1));
  strftime(out, outSize, fmt, &t);
}

}  // namespace localdate
