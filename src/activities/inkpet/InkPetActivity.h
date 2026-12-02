#pragma once

#include <string>
#include <vector>

#include "activities/UiListActivity.h"
#include "components/OptionPopup.h"
#include "inkpet/InkPetGame.h"

// The InkPet room: the pet, its health and growth, and the actions below.
// The game is loaded and synced with Reading Stats on enter, saved after each
// change, and released on exit.
class InkPetActivity final : public UiListActivity {
 public:
  InkPetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void render(RenderLock&& lock) override;

 private:
  enum class Row : uint8_t { Name, Wake, Market, Wishes, Hall };

  int listCount() const override { return static_cast<int>(rows.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  bool handleCustomInput() override;
  const char* headerTitle() const override;
  void drawChrome() override;

  void rebuildRowsLocked();
  void save();
  void showMessage(const std::string& text);
  void runEvents();
  void openNameKeyboard();
  void confirmName(const std::string& name);
  void wakeUp();
  void openMarket();
  void openWishes();
  void openHall();
  // Lays out the room under the header; draws it when draw is set.
  // Returns the y where the action list starts.
  int layoutRoom(bool draw) const;

  inkpet::Game game;
  int64_t renderNow = 0;  // render task only
  bool loadFailed = false;
  bool eventsPending = false;
  bool nameAsked = false;
  std::vector<Row> rows;
  std::vector<std::string> subtitles;
  std::vector<freeink::ui::ListItem> items;
  OptionPopup popup;
};
