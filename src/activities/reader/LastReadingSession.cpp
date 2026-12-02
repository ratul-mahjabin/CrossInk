#include "LastReadingSession.h"

#include <HalStorage.h>
#include <Logging.h>

namespace LastReadingSession {

namespace {
constexpr char PATH[] = "/.crosspoint/last_session.bin";
// Same floor as commitReadingSession() uses for reading time.
constexpr uint32_t MIN_SECONDS = 10;
uint32_t cached = 0;
bool loaded = false;
}  // namespace

void record(const uint32_t value) {
  if (value < MIN_SECONDS) return;
  cached = value;
  loaded = true;
  const uint8_t bytes[4] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
                            static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
  HalFile file;
  if (!Storage.openFileForWrite("LASTSESS", PATH, file)) {
    LOG_ERR("LASTSESS", "Cannot open %s", PATH);
    return;
  }
  if (file.write(bytes, sizeof(bytes)) != sizeof(bytes)) LOG_ERR("LASTSESS", "Cannot write %s", PATH);
  file.close();
}

uint32_t seconds() {
  if (loaded) return cached;
  loaded = true;
  if (!Storage.exists(PATH)) return cached;
  HalFile file;
  if (!Storage.openFileForRead("LASTSESS", PATH, file)) return cached;
  uint8_t bytes[4] = {};
  if (file.read(bytes, sizeof(bytes)) == static_cast<int>(sizeof(bytes))) {
    cached = static_cast<uint32_t>(bytes[0]) | static_cast<uint32_t>(bytes[1]) << 8 |
             static_cast<uint32_t>(bytes[2]) << 16 | static_cast<uint32_t>(bytes[3]) << 24;
  }
  file.close();
  return cached;
}

}  // namespace LastReadingSession
