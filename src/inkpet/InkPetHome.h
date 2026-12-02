#pragma once

#include <cstdint>
#include <string>

class GfxRenderer;

// Extra lines on the Home book card, top to bottom:
//   "Today: 01:02:03", "Last session: 00:25:10", then the InkPet status
//   ("Mochi: ♥ 82%") from inkpet::lastHomeStatus().
// HomeActivity sets them on entry; drawing does no SD access.
namespace inkpet::home {

// Seconds read today (hasToday false when the clock is not set) and in the
// last session (0 = none). Empty lines are not shown.
void setReadingTimes(bool hasToday, uint32_t todaySeconds, uint32_t lastSessionSeconds);
const std::string& todayLine();
const std::string& lastSessionLine();

int lineCount();
bool hasStatus();  // the InkPet line
// Draws every line from (x, y), each truncated to maxWidth. Returns the height used.
int drawLines(const GfxRenderer& renderer, int fontId, int x, int y, int maxWidth, bool black = true);
// The lines in a white box at the bottom centre of a cover.
void drawBadge(const GfxRenderer& renderer, int fontId, int coverX, int coverY, int coverWidth, int coverHeight);
// The InkPet status as plain text (no heart), for components that only take text.
std::string plainText();

}  // namespace inkpet::home
