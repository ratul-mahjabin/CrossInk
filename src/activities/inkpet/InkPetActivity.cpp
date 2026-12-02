#include "InkPetActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "InkPetHallActivity.h"
#include "InkPetMarketActivity.h"
#include "InkPetScholarActivity.h"
#include "InkPetWishesActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "inkpet/InkPetArt.h"
#include "inkpet/InkPetStore.h"
#include "inkpet/InkPetText.h"
#include "util/LocalDate.h"

namespace fui = freeink::ui;
using inkpet::Mood;
using inkpet::Stage;

namespace {
const StrId MOOD_TEXT[] = {StrId::STR_INKPET_MOOD_WEAK,  StrId::STR_INKPET_MOOD_HUNGRY, StrId::STR_INKPET_MOOD_CONTENT,
                           StrId::STR_INKPET_MOOD_HAPPY, StrId::STR_INKPET_MOOD_JOYFUL, StrId::STR_INKPET_MOOD_FULL,
                           StrId::STR_INKPET_MOOD_ASLEEP};
constexpr int BAR_HEIGHT = 14;

int petScale(const GfxRenderer& renderer) { return renderer.getScreenHeight() >= 700 ? 3 : 2; }

void drawBar(const GfxRenderer& renderer, const int x, const int y, const int width, const int percent) {
  renderer.drawRect(x, y, width, BAR_HEIGHT, 2, true);
  const int inner = (width - 6) * std::clamp(percent, 0, 100) / 100;
  if (inner > 0) renderer.fillRect(x + 3, y + 3, inner, BAR_HEIGHT - 6, true);
}
}  // namespace

InkPetActivity::InkPetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("InkPet", renderer, mappedInput) {}

const char* InkPetActivity::headerTitle() const { return tr(STR_INKPET); }

void InkPetActivity::onEnter() {
  loadFailed = false;
  nameAsked = false;
  game = inkpet::Game{};
  const auto result = inkpet::loadGame(game);
  inkpet::StatsSnapshot stats;
  const bool statsOk = inkpet::loadStats(stats, game.syncDay);
  const int64_t now = inkpet::clockNow();
  const uint32_t today = inkpet::clockToday();
  if (result == jsonfile::LoadResult::Failed || (result == jsonfile::LoadResult::Missing && !statsOk)) {
    // Keep an unreadable game file as it is; never start a game against
    // unreadable stats, or old reading would later count as new.
    loadFailed = true;
  } else if (result == jsonfile::LoadResult::Missing) {
    game.start(stats.input(), now, today);
    save();
  } else if (statsOk && game.sync(stats.input(), now, today)) {
    save();
  }
  rebuildRowsLocked();
  UiListActivity::onEnter();
  eventsPending = true;
  if (loadFailed) {
    showMessage(result == jsonfile::LoadResult::Failed ? tr(STR_INKPET_LOAD_FAILED) : tr(STR_INKPET_STATS_FAILED));
  }
}

void InkPetActivity::onExit() {
  UiListActivity::onExit();
  game = inkpet::Game{};
  rows = {};
  subtitles = {};
  items = {};
}

void InkPetActivity::save() {
  if (loadFailed) return;
  if (!inkpet::saveGame(game)) showMessage(tr(STR_INKPET_SAVE_FAILED));
}

void InkPetActivity::showMessage(const std::string& text) {
  const char* options[] = {tr(STR_OK_BUTTON)};
  popup.show(text.c_str(), options, 1, 0, [this](int) { requestUpdate(); });
  requestUpdate();
}

void InkPetActivity::rebuildRowsLocked() {
  rows.clear();
  if (!loadFailed) {
    const inkpet::Pet& pet = game.pet;
    if (pet.needsName()) {
      rows.push_back(Row::Name);
    } else if (pet.stage != Stage::Egg) {
      if (pet.asleep) rows.push_back(Row::Wake);
      rows.push_back(Row::Market);
    }
    if (!pet.needsName()) {
      rows.push_back(Row::Wishes);
      rows.push_back(Row::Hall);
    }
  }

  subtitles.assign(rows.size(), std::string{});
  items.assign(rows.size(), fui::ListItem{});
  char buf[80];
  for (size_t i = 0; i < rows.size(); i++) {
    auto& item = items[i];
    item.actionValue = static_cast<int16_t>(i);
    switch (rows[i]) {
      case Row::Name:
        item.label = tr(STR_INKPET_NAME_IT);
        break;
      case Row::Market:
        item.label = tr(STR_INKPET_MARKET);
        subtitles[i] = tr(STR_INKPET_MARKET_DESC);
        break;
      case Row::Wake:
        item.label = tr(STR_INKPET_WAKE);
        snprintf(buf, sizeof(buf), tr(STR_INKPET_WAKE_DESC),
                 static_cast<unsigned>(inkpet::WAKE_COST - game.pet.wakeInk), static_cast<unsigned>(game.ink));
        subtitles[i] = buf;
        break;
      case Row::Wishes: {
        item.label = tr(STR_INKPET_WISHES);
        inkpet::Wish open[1];
        if (game.openWishes(open, 1) > 0) subtitles[i] = I18N.get(inkpet::text::WISHES[static_cast<int>(open[0])]);
        break;
      }
      case Row::Hall:
        item.label = tr(STR_INKPET_HALL);
        snprintf(buf, sizeof(buf), tr(STR_INKPET_HALL_COUNT), static_cast<unsigned>(game.hall.size()));
        subtitles[i] = buf;
        break;
    }
  }
  for (size_t i = 0; i < rows.size(); i++) items[i].subtitle = subtitles[i].empty() ? nullptr : subtitles[i].c_str();
}

// --- input -----------------------------------------------------------------------

bool InkPetActivity::handleCustomInput() {
  if (popup.isActive()) return popup.handleInput(mappedInput, [this] { requestUpdate(); });
  if (eventsPending) {
    eventsPending = false;
    runEvents();
    return true;
  }
  return false;
}

// One event per pass, in order: graduation, naming, new toys.
void InkPetActivity::runEvents() {
  if (loadFailed) return;
  if (game.celebrate && !game.hall.empty()) {
    auto scholar = makeUniqueNoThrow<InkPetScholarActivity>(renderer, mappedInput, game.hall.back(), true);
    if (!scholar) {
      LOG_ERR("PET", "OOM: scholar screen");
      return;
    }
    startActivityForResult(std::move(scholar), [this](const ActivityResult&) {
      {
        RenderLock lock(*this);
        game.celebrate = false;
        rebuildRowsLocked();
      }
      save();
      eventsPending = true;
      requestUpdate();
    });
    return;
  }
  if (game.pet.needsName() && !nameAsked) {
    nameAsked = true;
    openNameKeyboard();
    return;
  }
  if (game.pet.wishes != game.pet.seenWishes) {
    const uint16_t fresh = game.pet.wishes & static_cast<uint16_t>(~game.pet.seenWishes);
    std::string names;
    for (int i = 0; i < inkpet::WISH_COUNT; i++) {
      if (!(fresh & (1u << i))) continue;
      if (!names.empty()) names += ", ";
      names += I18N.get(inkpet::text::TOYS[i]);
    }
    {
      RenderLock lock(*this);
      game.markWishesSeen();
      rebuildRowsLocked();
    }
    save();
    char buf[160];
    const bool several = (fresh & (fresh - 1)) != 0;
    snprintf(buf, sizeof(buf), several ? tr(STR_INKPET_NEW_TOYS) : tr(STR_INKPET_NEW_TOY), names.c_str());
    showMessage(buf);
  }
}

void InkPetActivity::activateIndex(const int index) {
  if (popup.isActive() || index < 0 || index >= static_cast<int>(rows.size())) return;
  app.clearTapFlash();
  switch (rows[index]) {
    case Row::Name:
      openNameKeyboard();
      break;
    case Row::Market:
      openMarket();
      break;
    case Row::Wake:
      wakeUp();
      break;
    case Row::Wishes:
      openWishes();
      break;
    case Row::Hall:
      openHall();
      break;
  }
}

void InkPetActivity::openNameKeyboard() {
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_INKPET_NAME_TITLE), "",
                                                           inkpet::MAX_NAME_BYTES, InputType::Text);
  if (!keyboard) {
    LOG_ERR("PET", "OOM: name keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) return;  // the room keeps asking for a name
    const std::string& text = std::get<KeyboardResult>(result.data).text;
    if (text.find_first_not_of(' ') == std::string::npos) {
      openNameKeyboard();
      return;
    }
    confirmName(text);
  });
}

void InkPetActivity::confirmName(const std::string& name) {
  const size_t first = name.find_first_not_of(' ');
  const size_t last = name.find_last_not_of(' ');
  const std::string trimmed = name.substr(first, last - first + 1);
  char body[160];
  snprintf(body, sizeof(body), tr(STR_INKPET_NAME_CONFIRM), trimmed.c_str());
  const char* options[] = {tr(STR_YES), tr(STR_INKPET_NAME_OTHER)};
  popup.show(body, options, 2, 0, [this, trimmed](const int idx) {
    if (idx != 0) {
      openNameKeyboard();
      return;
    }
    bool named;
    {
      RenderLock lock(*this);
      named = game.setName(trimmed);
      if (named) game.graduateIfReady(inkpet::clockToday());
      rebuildRowsLocked();
    }
    if (named) save();
    eventsPending = true;
    requestUpdate();
  });
  requestUpdate();
}

void InkPetActivity::wakeUp() {
  bool woke;
  {
    RenderLock lock(*this);
    woke = game.wakeUp();
    if (woke) game.lastTick = std::max(game.lastTick, inkpet::clockNow());
    rebuildRowsLocked();
  }
  if (!woke) {
    showMessage(tr(STR_INKPET_NEED_INK));
    return;
  }
  save();
  showMessage(tr(STR_INKPET_WOKE));
}

void InkPetActivity::openMarket() {
  auto market = makeUniqueNoThrow<InkPetMarketActivity>(renderer, mappedInput, game);  // game outlives the market
  if (!market) {
    LOG_ERR("PET", "OOM: market screen");
    return;
  }
  startActivityForResult(std::move(market), [this](const ActivityResult&) {
    {
      RenderLock lock(*this);
      rebuildRowsLocked();
    }
    requestUpdate();
  });
}

void InkPetActivity::openWishes() {
  auto wishes = makeUniqueNoThrow<InkPetWishesActivity>(renderer, mappedInput, game);
  if (!wishes) {
    LOG_ERR("PET", "OOM: wishes screen");
    return;
  }
  startActivityForResult(std::move(wishes), [this](const ActivityResult&) { requestUpdate(); });
}

void InkPetActivity::openHall() {
  auto hall = makeUniqueNoThrow<InkPetHallActivity>(renderer, mappedInput, game.hall);  // game outlives the hall
  if (!hall) {
    LOG_ERR("PET", "OOM: hall screen");
    return;
  }
  startActivityForResult(std::move(hall), [this](const ActivityResult&) { requestUpdate(); });
}

// --- drawing ---------------------------------------------------------------------

void InkPetActivity::render(RenderLock&& lock) {
  if (popup.processRender(renderer, mappedInput)) return;
  renderNow = inkpet::clockNow();  // one clock reading for layout and drawing
  UiListActivity::render(std::move(lock));
}

void InkPetActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(
      fui::Insets{static_cast<int16_t>(layoutRoom(false)), 0, static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  syncListViewport(screen, props);
  screen.list(props);
}

void InkPetActivity::drawChrome() {
  UiListActivity::drawChrome();
  layoutRoom(true);
}

int InkPetActivity::layoutRoom(const bool draw) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int side = metrics.contentSidePadding;
  const int line10 = renderer.getLineHeight(UI_10_FONT_ID);
  const int line12 = renderer.getLineHeight(UI_12_FONT_ID);
  int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  if (loadFailed) return y;

  const int64_t now = renderNow;
  const inkpet::Pet& pet = game.pet;
  const Mood mood = game.mood(now);
  char buf[112];

  // Name and stage, Ink on the right.
  if (draw) {
    const char* stage = I18N.get(inkpet::text::STAGES[static_cast<int>(pet.stage)]);
    if (pet.name.empty()) {
      snprintf(buf, sizeof(buf), "%s", stage);
    } else {
      snprintf(buf, sizeof(buf), "%s \xC2\xB7 %s", pet.name.c_str(), stage);
    }
    renderer.drawText(UI_12_FONT_ID, side, y, buf, true, EpdFontFamily::BOLD);
    snprintf(buf, sizeof(buf), tr(STR_INKPET_INK), static_cast<unsigned>(game.ink));
    const int inkX = width - side - renderer.getTextWidth(UI_12_FONT_ID, buf);
    renderer.drawText(UI_12_FONT_ID, inkX, y, buf);
    const int dropScale = line12 >= 26 ? 2 : 1;
    inkpet::art::drawInkDrop(renderer, inkX - inkpet::art::INK_DROP_WIDTH * dropScale - 6,
                             y + (line12 - inkpet::art::INK_DROP_HEIGHT * dropScale) / 2, dropScale);
  }
  y += line12 + metrics.verticalSpacing;

  // The pet.
  const int scale = petScale(renderer);
  const int petSize = inkpet::art::PET_SIZE * scale;
  if (draw) inkpet::art::drawPet(renderer, game, mood, (width - petSize) / 2, y, scale);
  y += petSize + metrics.verticalSpacing;

  // What the pet is feeling.
  if (pet.stage == Stage::Egg) {
    snprintf(buf, sizeof(buf), "%s", tr(STR_INKPET_MOOD_EGG));
  } else if (pet.needsName()) {
    snprintf(buf, sizeof(buf), "%s", tr(STR_INKPET_MOOD_NAME));
  } else {
    snprintf(buf, sizeof(buf), I18N.get(MOOD_TEXT[static_cast<int>(mood)]), pet.name.c_str());
  }
  const auto lines = renderer.wrappedText(UI_10_FONT_ID, buf, width - 2 * side, 2);
  for (const auto& line : lines) {
    if (draw) {
      renderer.drawText(UI_10_FONT_ID, (width - renderer.getTextWidth(UI_10_FONT_ID, line.c_str())) / 2, y,
                        line.c_str());
    }
    y += line10;
  }
  y += metrics.verticalSpacing;

  // Health and growth bars, each with a note under it.
  const int labelWidth = std::max(renderer.getTextWidth(UI_10_FONT_ID, tr(STR_INKPET_HEALTH)),
                                  renderer.getTextWidth(UI_10_FONT_ID, tr(STR_INKPET_GROWTH)));
  const int valueWidth = renderer.getTextWidth(UI_10_FONT_ID, "100%");
  const int barX = side + labelWidth + 10;
  const int barWidth = width - side - valueWidth - 10 - barX;
  const auto drawRow = [&](const char* label, const int percent, const char* note) {
    if (draw) {
      renderer.drawText(UI_10_FONT_ID, side, y, label);
      drawBar(renderer, barX, y + (line10 - BAR_HEIGHT) / 2, barWidth, percent);
      char value[8];
      snprintf(value, sizeof(value), "%d%%", percent);
      renderer.drawText(UI_10_FONT_ID, width - side - renderer.getTextWidth(UI_10_FONT_ID, value), y, value);
    }
    y += line10;
    if (note[0] != '\0') {
      if (draw) renderer.drawText(UI_10_FONT_ID, barX, y, note);
      y += line10;
    }
    y += metrics.verticalSpacing / 2;
  };

  char note[80] = "";
  if (pet.stage == Stage::Egg) {
    // No health yet: the egg only shows hatching progress.
  } else if (pet.asleep) {
    snprintf(note, sizeof(note), tr(STR_INKPET_WAKE_METER), static_cast<unsigned>(pet.wakeInk),
             static_cast<unsigned>(inkpet::WAKE_COST));
  } else if (now <= 0) {
    snprintf(note, sizeof(note), "%s", tr(STR_INKPET_NO_CLOCK));
  } else if (game.frozen(now)) {
    char day[24];
    localdate::format(localdate::fromEpoch(pet.freezeUntil), "%a %d %b", day, sizeof(day));
    snprintf(note, sizeof(note), tr(STR_INKPET_FROZEN_UNTIL), day);
  } else {
    const int days = game.daysUntilSleep(now);
    if (days >= 1) {
      snprintf(note, sizeof(note), tr(STR_INKPET_SLEEP_IN_DAYS), days);
    } else {
      snprintf(note, sizeof(note), "%s", tr(STR_INKPET_SLEEP_TODAY));
    }
  }
  if (pet.stage != Stage::Egg) drawRow(tr(STR_INKPET_HEALTH), game.healthPercent(now), note);

  note[0] = '\0';
  if (pet.stage == Stage::Egg) {
    snprintf(note, sizeof(note), tr(STR_INKPET_HATCHING), static_cast<unsigned>(pet.seconds / 60));
  } else if (game.toys() > 0) {
    snprintf(note, sizeof(note), tr(STR_INKPET_TOY_BONUS), game.toys(), game.toys() * 5);
  }
  drawRow(tr(STR_INKPET_GROWTH), game.stagePercent(), note);
  return y;
}
