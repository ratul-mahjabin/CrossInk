#pragma once

#include <vector>

#include "activities/UiListActivity.h"

// The Apps folder on Home: a list of small tools. Each app opens on top of
// this screen, so Back from an app returns here. Apps are listed in the table
// in AppsActivity.cpp.
class AppsActivity final : public UiListActivity {
 public:
  AppsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;

 private:
  int listCount() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override;
  const char* headerTitle() const override;

  std::vector<freeink::ui::ListItem> items;
};
