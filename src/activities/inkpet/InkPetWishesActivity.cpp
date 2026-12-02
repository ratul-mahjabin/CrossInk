#include "InkPetWishesActivity.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "inkpet/InkPetArt.h"
#include "inkpet/InkPetText.h"

namespace fui = freeink::ui;

namespace {
// Draws a line through text: U+0336 (combining long stroke overlay) after
// each character. The UI fonts carry the combining marks block.
std::string crossedOut(const char* text) {
  std::string out;
  for (const char* p = text; *p != '\0';) {
    const unsigned char c = static_cast<unsigned char>(*p);
    const int length = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : 4;
    for (int i = 0; i < length && *p != '\0'; i++) out += *p++;
    out += "\xCC\xB6";
  }
  return out;
}
}  // namespace

InkPetWishesActivity::InkPetWishesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const inkpet::Game& game)
    : UiListActivity("InkPetWishes", renderer, mappedInput) {
  inkpet::Wish open[inkpet::WISH_COUNT];
  const int openCount = game.openWishes(open, inkpet::WISH_COUNT);
  for (int i = 0; i < openCount; i++) {
    Row row;
    row.label = I18N.get(inkpet::text::WISHES[static_cast<int>(open[i])]);
    uint32_t current = 0;
    uint32_t goal = 1;
    game.wishProgress(open[i], current, goal);
    if (goal > 1) {
      char buf[24];
      snprintf(buf, sizeof(buf), tr(STR_INKPET_PROGRESS), static_cast<unsigned>(current), static_cast<unsigned>(goal));
      row.value = buf;
    }
    wishes.push_back(std::move(row));
  }
  inkpet::Wish earned[inkpet::WISH_COUNT];
  const int earnedCount = game.toysNewestFirst(earned);
  for (int i = 0; i < earnedCount; i++) {
    const int toy = static_cast<int>(earned[i]);
    Row row;
    row.label = I18N.get(inkpet::text::TOYS[toy]);
    row.subtitle = I18N.get(inkpet::text::WISHES[toy]);
    row.toy = toy;
    toys.push_back(std::move(row));

    Row done;
    done.label = crossedOut(I18N.get(inkpet::text::WISHES[toy]));
    done.value = tr(STR_INKPET_WISH_DONE);
    granted.push_back(std::move(done));
  }
  rebuildRows();
}

const char* InkPetWishesActivity::headerTitle() const { return tr(STR_INKPET_WISHES); }

void InkPetWishesActivity::rebuildRows() {
  rows.clear();
  const size_t shownWishes = showAllWishes ? wishes.size() : std::min<size_t>(wishes.size(), inkpet::VISIBLE_WISHES);
  rows.insert(rows.end(), wishes.begin(), wishes.begin() + shownWishes);
  if (showAllWishes) rows.insert(rows.end(), granted.begin(), granted.end());
  if (!showAllWishes && (wishes.size() > shownWishes || !granted.empty())) {
    Row row;
    row.label = tr(STR_INKPET_SEE_ALL_WISHES);
    row.expand = Row::Expand::Wishes;
    rows.push_back(std::move(row));
  }
  if (!rows.empty()) rows.front().heading = showAllWishes ? tr(STR_INKPET_ALL_WISHES) : tr(STR_INKPET_CLOSEST_WISHES);

  const size_t firstToy = rows.size();
  const size_t shownToys = showAllToys ? toys.size() : std::min(toys.size(), VISIBLE_TOYS);
  rows.insert(rows.end(), toys.begin(), toys.begin() + shownToys);
  if (toys.size() > shownToys) {
    Row row;
    row.label = tr(STR_INKPET_SEE_ALL_TOYS);
    row.expand = Row::Expand::Toys;
    rows.push_back(std::move(row));
  }
  if (toys.empty()) {
    Row row;
    row.label = tr(STR_INKPET_NO_TOYS);
    rows.push_back(std::move(row));
  }
  rows[firstToy].heading = tr(STR_INKPET_TOYS);

  items.assign(rows.size(), fui::ListItem{});
  for (size_t i = 0; i < rows.size(); i++) {
    auto& item = items[i];
    item.label = rows[i].label.c_str();
    item.subtitle = rows[i].subtitle.empty() ? nullptr : rows[i].subtitle.c_str();
    item.value = rows[i].value.empty() ? nullptr : rows[i].value.c_str();
    item.sectionHeading = rows[i].heading;
    if (rows[i].toy >= 0) item.icon = fui::bitmapFromIcon(inkpet::art::toyIcon(rows[i].toy));
    item.actionValue = static_cast<int16_t>(i);
  }
}

void InkPetWishesActivity::onEnter() {
  showAllWishes = false;
  showAllToys = false;
  rebuildRows();
  UiListActivity::onEnter();
}

void InkPetWishesActivity::onExit() {
  UiListActivity::onExit();
  rows = {};
  items = {};
}

void InkPetWishesActivity::activateIndex(const int index) {
  if (index < 0 || index >= static_cast<int>(rows.size()) || rows[index].expand == Row::Expand::None) return;
  app.clearTapFlash();
  int keep = 0;
  {
    RenderLock lock(*this);
    if (rows[index].expand == Row::Expand::Wishes) {
      showAllWishes = true;
    } else {
      showAllToys = true;
      keep = index;  // stay at the toys; the first hidden toy takes this row
    }
    rebuildRows();
  }
  moveSelectionTo(keep);
}

void InkPetWishesActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  syncListViewport(screen, props);
  screen.list(props);
}

void InkPetWishesActivity::drawFooter() {
  const int selected = activeNav().selected;
  const bool onSeeAll =
      selected >= 0 && selected < static_cast<int>(rows.size()) && rows[selected].expand != Row::Expand::None;
  const auto labels =
      mappedInput.mapLabels(tr(STR_BACK), onSeeAll ? tr(STR_SELECT) : "", tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}
