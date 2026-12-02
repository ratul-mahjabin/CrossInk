#pragma once

#include <string>
#include <vector>

#include "activities/UiListActivity.h"
#include "inkpet/InkPetGame.h"

// Hall of Scholars: every graduated pet, newest first. Opening one shows its
// trophy page.
class InkPetHallActivity final : public UiListActivity {
 public:
  // hall must outlive this screen (the InkPet room stays open under it).
  InkPetHallActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::vector<inkpet::Scholar>& hall);

  void onEnter() override;
  void onExit() override;

 private:
  int listCount() const override { return static_cast<int>(items.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;

  const inkpet::Scholar& scholarAt(int row) const { return hall[hall.size() - 1 - row]; }  // newest first

  const std::vector<inkpet::Scholar>& hall;
  std::vector<std::string> subtitles;
  std::vector<freeink::ui::ListItem> items;
};
