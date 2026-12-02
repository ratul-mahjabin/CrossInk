#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "TodoStore.h"
#include "activities/UiListActivity.h"

// Picks the date of the to-do list to show: the next two weeks, then every
// other date that already has a list. Returns IntervalResult{day}.
class TodoDateActivity final : public UiListActivity {
 public:
  TodoDateActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const TodoStore& store, uint32_t currentDay);

  void onEnter() override;
  void onExit() override;

 private:
  static constexpr int UPCOMING_DAYS = 14;

  struct Row {
    uint32_t day = 0;
    std::string heading;
    std::string label;
    std::string value;
  };

  int listCount() const override { return static_cast<int>(rows.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override;
  const char* headerTitle() const override;

  void addRow(uint32_t day, const char* heading, std::string label);

  const TodoStore& store;
  const uint32_t currentDay;
  std::vector<Row> rows;
  std::vector<freeink::ui::ListItem> items;
};
