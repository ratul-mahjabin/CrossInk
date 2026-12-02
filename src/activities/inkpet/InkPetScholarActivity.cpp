#include "InkPetScholarActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "activities/reader/BookReadingStats.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "inkpet/InkPetArt.h"
#include "util/LocalDate.h"

InkPetScholarActivity::InkPetScholarActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                             inkpet::Scholar scholar, const bool celebration)
    : Activity("InkPetScholar", renderer, mappedInput), scholar(std::move(scholar)), celebration(celebration) {}

void InkPetScholarActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void InkPetScholarActivity::loop() {
  int x = 0;
  int y = 0;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
    finish();
  }
}

void InkPetScholarActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_INKPET_HALL));

  const int line10 = renderer.getLineHeight(UI_10_FONT_ID);
  const int line12 = renderer.getLineHeight(UI_12_FONT_ID);
  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing * 2;
  char buf[96];

  if (celebration) {
    snprintf(buf, sizeof(buf), tr(STR_INKPET_GRADUATED), scholar.name.c_str());
    renderer.drawCenteredText(UI_12_FONT_ID, y, buf, true, EpdFontFamily::BOLD);
    y += line12 + metrics.verticalSpacing;
  }

  const int scale = renderer.getScreenHeight() >= 700 ? 3 : 2;
  const int size = inkpet::art::PET_SIZE * scale;
  inkpet::art::drawScholar(renderer, scholar.look, (width - size) / 2, y, scale);
  y += size + metrics.verticalSpacing;

  renderer.drawCenteredText(UI_12_FONT_ID, y, scholar.name.c_str(), true, EpdFontFamily::BOLD);
  y += line12 + metrics.verticalSpacing;

  const int labelX = metrics.contentSidePadding * 2;
  const int valueX = width - metrics.contentSidePadding * 2;
  const auto statLine = [&](const char* label, const char* value) {
    if (value[0] == '\0') return;
    renderer.drawText(UI_10_FONT_ID, labelX, y, label);
    renderer.drawText(UI_10_FONT_ID, valueX - renderer.getTextWidth(UI_10_FONT_ID, value), y, value);
    y += line10 + metrics.verticalSpacing / 2;
  };
  char day[24];
  localdate::format(scholar.startDay, "%d %b %Y", day, sizeof(day));
  statLine(tr(STR_INKPET_HATCHED_ON), day);
  localdate::format(scholar.graduatedDay, "%d %b %Y", day, sizeof(day));
  statLine(tr(STR_INKPET_GRADUATED_ON), day);
  char time[32];
  BookReadingStats::formatDuration(scholar.seconds, time, sizeof(time));
  statLine(tr(STR_INKPET_READ_TOGETHER), time);
  snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(scholar.pages));
  statLine(tr(STR_INKPET_PAGES), buf);
  snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(scholar.books));
  statLine(tr(STR_INKPET_BOOKS), buf);
  snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(scholar.wishes));
  statLine(tr(STR_INKPET_WISHES_GRANTED), buf);

  y += metrics.verticalSpacing;
  if (scholar.wishes >= inkpet::WISH_COUNT) {
    renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_INKPET_EVERY_WISH), true, EpdFontFamily::BOLD);
    y += line10 + metrics.verticalSpacing;
  }
  if (celebration) renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_INKPET_NEW_EGG));

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_OK_BUTTON), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
