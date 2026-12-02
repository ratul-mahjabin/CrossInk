#include "InkPetHome.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "InkPetArt.h"
#include "InkPetStore.h"

namespace inkpet::home {

namespace {
constexpr int HEART_GAP = 4;
constexpr int BADGE_PADDING = 4;
constexpr int BADGE_MARGIN = 6;

std::string today;
std::string lastSession;

std::string timeLine(const char* label, const uint32_t seconds) {
  char buf[64];
  snprintf(buf, sizeof(buf), "%s: %02u:%02u:%02u", label, static_cast<unsigned>(seconds / 3600),
           static_cast<unsigned>(seconds / 60 % 60), static_cast<unsigned>(seconds % 60));
  return buf;
}

int heartScale(const GfxRenderer& renderer, const int fontId) { return renderer.getLineHeight(fontId) >= 22 ? 2 : 1; }

int petTailWidth(const GfxRenderer& renderer, const int fontId, const HomeStatus& status) {
  int width = status.value.empty() ? 0 : renderer.getTextWidth(fontId, status.value.c_str());
  if (status.heart) width += art::HEART_WIDTH * heartScale(renderer, fontId) + HEART_GAP;
  return width;
}

int petWidth(const GfxRenderer& renderer, const int fontId) {
  const HomeStatus& status = lastHomeStatus();
  if (status.label.empty()) return 0;
  return renderer.getTextWidth(fontId, status.label.c_str()) + petTailWidth(renderer, fontId, status);
}

void drawPet(const GfxRenderer& renderer, const int fontId, const int x, const int y, const int maxWidth,
             const bool black) {
  const HomeStatus& status = lastHomeStatus();
  const int lineHeight = renderer.getLineHeight(fontId);
  const int scale = heartScale(renderer, fontId);
  const auto label =
      renderer.truncatedText(fontId, status.label.c_str(), maxWidth - petTailWidth(renderer, fontId, status));
  renderer.drawText(fontId, x, y, label.c_str(), black);
  int cursor = x + renderer.getTextWidth(fontId, label.c_str());
  if (status.heart) {
    art::drawHeart(renderer, cursor, y + (lineHeight - art::HEART_HEIGHT * scale) / 2, scale, black);
    cursor += art::HEART_WIDTH * scale + HEART_GAP;
  }
  if (!status.value.empty()) renderer.drawText(fontId, cursor, y, status.value.c_str(), black);
}
}  // namespace

void setReadingTimes(const bool hasToday, const uint32_t todaySeconds, const uint32_t lastSessionSeconds) {
  today = hasToday ? timeLine(tr(STR_STATS_TODAY), todaySeconds) : std::string();
  lastSession = lastSessionSeconds > 0 ? timeLine(tr(STR_LAST_SESSION), lastSessionSeconds) : std::string();
}

const std::string& todayLine() { return today; }
const std::string& lastSessionLine() { return lastSession; }

bool hasStatus() { return !lastHomeStatus().label.empty(); }

int lineCount() { return (today.empty() ? 0 : 1) + (lastSession.empty() ? 0 : 1) + (hasStatus() ? 1 : 0); }

int drawLines(const GfxRenderer& renderer, const int fontId, const int x, const int y, const int maxWidth,
              const bool black) {
  if (maxWidth <= 0) return 0;
  const int lineHeight = renderer.getLineHeight(fontId);
  int used = 0;
  for (const std::string* line : {&today, &lastSession}) {
    if (line->empty()) continue;
    const auto text = renderer.truncatedText(fontId, line->c_str(), maxWidth);
    renderer.drawText(fontId, x, y + used, text.c_str(), black);
    used += lineHeight;
  }
  if (hasStatus()) {
    drawPet(renderer, fontId, x, y + used, maxWidth, black);
    used += lineHeight;
  }
  return used;
}

void drawBadge(const GfxRenderer& renderer, const int fontId, const int coverX, const int coverY, const int coverWidth,
               const int coverHeight) {
  const int lines = lineCount();
  if (lines == 0) return;
  const int lineHeight = renderer.getLineHeight(fontId);
  const int maxText = coverWidth - 2 * (BADGE_MARGIN + BADGE_PADDING);
  const int boxHeight = lines * lineHeight + 2 * BADGE_PADDING;
  if (maxText <= 0 || coverHeight < boxHeight + 2 * BADGE_MARGIN) return;
  int textWidth = petWidth(renderer, fontId);
  for (const std::string* line : {&today, &lastSession}) {
    if (!line->empty()) textWidth = std::max(textWidth, renderer.getTextWidth(fontId, line->c_str()));
  }
  textWidth = std::min(maxText, textWidth);
  const int boxWidth = textWidth + 2 * BADGE_PADDING;
  const int boxX = coverX + (coverWidth - boxWidth) / 2;
  const int boxY = coverY + coverHeight - BADGE_MARGIN - boxHeight;
  renderer.fillRect(boxX, boxY, boxWidth, boxHeight, false);
  renderer.drawRect(boxX, boxY, boxWidth, boxHeight, true);
  drawLines(renderer, fontId, boxX + BADGE_PADDING, boxY + BADGE_PADDING, textWidth);
}

std::string plainText() {
  const HomeStatus& status = lastHomeStatus();
  return status.label + status.value;
}

}  // namespace inkpet::home
