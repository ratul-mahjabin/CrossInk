#include "InkPetHallActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "InkPetScholarActivity.h"
#include "activities/reader/BookReadingStats.h"
#include "components/UITheme.h"
#include "util/LocalDate.h"

namespace fui = freeink::ui;

InkPetHallActivity::InkPetHallActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                       const std::vector<inkpet::Scholar>& hall)
    : UiListActivity("InkPetHall", renderer, mappedInput), hall(hall) {}

const char* InkPetHallActivity::headerTitle() const { return tr(STR_INKPET_HALL); }

void InkPetHallActivity::onEnter() {
  const size_t count = std::max<size_t>(hall.size(), 1);
  items.assign(count, fui::ListItem{});
  subtitles.assign(count, std::string{});
  if (hall.empty()) {
    items[0].label = tr(STR_INKPET_HALL_EMPTY);
  }
  for (size_t i = 0; i < hall.size(); i++) {
    const inkpet::Scholar& s = scholarAt(static_cast<int>(i));
    char day[24];
    localdate::format(s.graduatedDay, "%d %b %Y", day, sizeof(day));
    char time[32];
    BookReadingStats::formatDuration(s.seconds, time, sizeof(time));
    char buf[80];
    if (day[0] != '\0') {
      snprintf(buf, sizeof(buf), "%s \xC2\xB7 %s", day, time);
    } else {
      snprintf(buf, sizeof(buf), "%s", time);
    }
    subtitles[i] = buf;
    items[i].label = s.name.c_str();
    items[i].subtitle = subtitles[i].c_str();
    items[i].actionValue = static_cast<int16_t>(i);
  }
  UiListActivity::onEnter();
}

void InkPetHallActivity::onExit() {
  UiListActivity::onExit();
  items = {};
  subtitles = {};
}

void InkPetHallActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  syncListViewport(screen, props);
  screen.list(props);
}

void InkPetHallActivity::activateIndex(const int index) {
  if (index < 0 || index >= static_cast<int>(hall.size())) return;
  auto page = makeUniqueNoThrow<InkPetScholarActivity>(renderer, mappedInput, scholarAt(index), false);
  if (!page) {
    LOG_ERR("PET", "OOM: scholar page");
    return;
  }
  app.clearTapFlash();
  startActivityForResult(std::move(page), [this](const ActivityResult&) { requestUpdate(); });
}
