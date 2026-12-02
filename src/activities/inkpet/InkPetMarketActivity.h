#pragma once

#include <string>
#include <vector>

#include "activities/UiListActivity.h"
#include "components/OptionPopup.h"
#include "inkpet/InkPetGame.h"

// The InkPet Market: things to buy with Ink. Items are listed in the table in
// InkPetMarketActivity.cpp. Buying changes and saves the room's game, which
// stays open under this screen.
class InkPetMarketActivity final : public UiListActivity {
 public:
  InkPetMarketActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, inkpet::Game& game);

  void onEnter() override;
  void onExit() override;
  void render(RenderLock&& lock) override;

 private:
  int listCount() const override { return static_cast<int>(items.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  bool handleCustomInput() override;
  const char* headerTitle() const override;

  void rebuildRowsLocked();
  void showMessage(const std::string& text);

  inkpet::Game& game;
  std::string balance;
  std::vector<std::string> values;
  std::vector<freeink::ui::ListItem> items;
  OptionPopup popup;
};
