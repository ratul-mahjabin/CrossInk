#include "InkPetMarketActivity.h"

#include <I18n.h>

#include <cstdio>

#include "components/UITheme.h"
#include "inkpet/InkPetStore.h"
#include "util/LocalDate.h"

namespace fui = freeink::ui;

namespace {
enum class Item : uint8_t { Regular, Gourmet };

struct MarketItem {
  Item item;
  StrId name;
  StrId description;
  uint32_t price;
};

// One row per item, in the order shown. A new item also needs a case in
// InkPetMarketActivity::activateIndex.
const MarketItem ITEMS[] = {
    {Item::Regular, StrId::STR_INKPET_REGULAR, StrId::STR_INKPET_REGULAR_DESC, inkpet::REGULAR_COST},
    {Item::Gourmet, StrId::STR_INKPET_GOURMET, StrId::STR_INKPET_GOURMET_DESC, inkpet::GOURMET_COST},
};
constexpr int ITEM_COUNT = static_cast<int>(sizeof(ITEMS) / sizeof(ITEMS[0]));
}  // namespace

InkPetMarketActivity::InkPetMarketActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, inkpet::Game& game)
    : UiListActivity("InkPetMarket", renderer, mappedInput), game(game) {}

const char* InkPetMarketActivity::headerTitle() const { return tr(STR_INKPET_MARKET); }

void InkPetMarketActivity::onEnter() {
  rebuildRowsLocked();
  UiListActivity::onEnter();
}

void InkPetMarketActivity::onExit() {
  UiListActivity::onExit();
  items = {};
  values = {};
}

void InkPetMarketActivity::rebuildRowsLocked() {
  char buf[48];
  snprintf(buf, sizeof(buf), tr(STR_INKPET_MARKET_BALANCE), static_cast<unsigned>(game.ink));
  balance = buf;
  values.assign(ITEM_COUNT, std::string{});
  items.assign(ITEM_COUNT, fui::ListItem{});
  for (int i = 0; i < ITEM_COUNT; i++) {
    snprintf(buf, sizeof(buf), tr(STR_INKPET_PRICE), static_cast<unsigned>(ITEMS[i].price));
    values[i] = buf;
    items[i].label = I18N.get(ITEMS[i].name);
    items[i].subtitle = I18N.get(ITEMS[i].description);
    items[i].value = values[i].c_str();
    items[i].actionValue = static_cast<int16_t>(i);
  }
  items[0].sectionHeading = balance.c_str();
}

void InkPetMarketActivity::showMessage(const std::string& text) {
  const char* options[] = {tr(STR_OK_BUTTON)};
  popup.show(text.c_str(), options, 1, 0, [this](int) { requestUpdate(); });
  requestUpdate();
}

bool InkPetMarketActivity::handleCustomInput() {
  if (popup.isActive()) return popup.handleInput(mappedInput, [this] { requestUpdate(); });
  return false;
}

void InkPetMarketActivity::render(RenderLock&& lock) {
  if (popup.processRender(renderer, mappedInput)) return;
  UiListActivity::render(std::move(lock));
}

void InkPetMarketActivity::activateIndex(const int index) {
  if (popup.isActive() || index < 0 || index >= ITEM_COUNT) return;
  app.clearTapFlash();
  const MarketItem& item = ITEMS[index];
  const int64_t now = inkpet::clockNow();
  if (game.pet.asleep) {
    showMessage(tr(STR_INKPET_MARKET_ASLEEP));
    return;
  }
  if (item.item == Item::Gourmet && now <= 0) {
    showMessage(tr(STR_INKPET_GOURMET_NO_CLOCK));
    return;
  }
  if (game.ink < item.price) {
    showMessage(tr(STR_INKPET_NEED_INK));
    return;
  }

  bool bought;
  {
    RenderLock lock(*this);
    bought = item.item == Item::Regular ? game.feedRegular(now) : game.feedGourmet(now);
    rebuildRowsLocked();
  }
  if (!bought) {
    if (game.pet.asleep) {
      showMessage(tr(STR_INKPET_FELL_ASLEEP));
    } else {
      showMessage(item.item == Item::Regular ? tr(STR_INKPET_HEALTH_FULL) : tr(STR_INKPET_GOURMET_LIMIT));
    }
    return;
  }
  if (!inkpet::saveGame(game)) {
    showMessage(tr(STR_INKPET_SAVE_FAILED));
    return;
  }
  if (item.item == Item::Regular) {
    showMessage(tr(STR_INKPET_FED_REGULAR));
    return;
  }
  char day[24];
  localdate::format(localdate::fromEpoch(game.pet.freezeUntil), "%a %d %b", day, sizeof(day));
  char buf[120];
  snprintf(buf, sizeof(buf), tr(STR_INKPET_FED_GOURMET), day);
  showMessage(buf);
}

void InkPetMarketActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;
  syncListViewport(screen, props);
  screen.list(props);
}
