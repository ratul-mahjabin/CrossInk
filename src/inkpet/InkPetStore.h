#pragma once

#include <string>
#include <vector>

#include "InkPetGame.h"
#include "util/JsonFile.h"

// InkPet on the SD card: the game in /.crosspoint/inkpet.json, and reading
// taken from this reader's Reading Stats. Call on the main task.
namespace inkpet {

// Local wall-clock time and date (see LocalDate), or 0 when the clock is not set.
int64_t clockNow();
uint32_t clockToday();

jsonfile::LoadResult loadGame(Game& game);
bool saveGame(const Game& game);

// Reading Stats reduced to what the game reads.
struct StatsSnapshot {
  std::vector<DayReading> days;  // days with reading time, fromDay..today
  uint32_t totalSeconds = 0;
  uint32_t totalPages = 0;
  uint32_t completedBooks = 0;

  ReadingInput input() const {
    return ReadingInput{totalSeconds, totalPages, days.data(), days.size(), completedBooks};
  }
};
// fromDay is the game's syncDay (0 = today only). False when the stats
// cannot be read; the game must not sync then, or it would count from
// empty totals.
bool loadStats(StatsSnapshot& out, uint32_t fromDay);

// The short Home line, e.g. "Mochi · ♥ 82%": label, then a heart when
// heart is set, then value. Empty label when there is no readable game.
struct HomeStatus {
  std::string label;
  std::string value;
  bool heart = false;
};
// statsTotalSeconds is this reader's GlobalReadingStats total. When it moved since
// the game's last sync, this syncs and saves the game like the InkPet room
// does. The result is cached until the total moves or the game is saved.
HomeStatus homeStatus(uint32_t statsTotalSeconds);
// The last homeStatus() result, for the Home book card. No SD access.
const HomeStatus& lastHomeStatus();

}  // namespace inkpet
