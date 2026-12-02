#pragma once

#include <cstddef>
#include <cstdint>

#include "CivilDate.h"

// Local calendar dates encoded as YYYYMMDD. 0 means "no date" (clock not set).
// Local time is the reading clock plus the clock's UTC offset setting, the
// same date Reading Stats counts daily time against.
namespace localdate {

// Local wall-clock seconds (see civildate), or 0 when the clock is not set.
int64_t nowEpoch();
// Today, or 0 when the clock is not set.
uint32_t today();
inline uint32_t fromEpoch(const int64_t epoch) { return civildate::fromEpoch(epoch); }
inline uint32_t addDays(const uint32_t day, const int delta) { return civildate::addDays(day, delta); }
// strftime() of the day; writes "" for 0.
void format(uint32_t day, const char* fmt, char* out, size_t outSize);

}  // namespace localdate
