#pragma once

#include <cstdint>

// Active reading time of the last finished reader session, for the Home book
// card. Kept in /.crosspoint/last_session.bin (4 bytes) so it survives sleep.
namespace LastReadingSession {
// Call on the main task when a reader commits its session. Sessions shorter
// than the stats floor (10 s) are not recorded.
void record(uint32_t seconds);
// 0 when no session has been recorded.
uint32_t seconds();
}  // namespace LastReadingSession
