#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "TodoStore.h"
#include "activities/UiListActivity.h"
#include "components/OptionPopup.h"
#include "components/SwipeDeleteRow.h"

// One to-do list per date. Rows: date picker, add task, save as sleep screen,
// the tasks (checkboxes), then "clear completed" when any task is done.
// "Save as sleep screen" draws the list full screen and writes /sleep.bmp.
class TodoActivity final : public UiListActivity {
 public:
  TodoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void render(RenderLock&& lock) override;

 private:
  enum FixedRow { ROW_DATE = 0, ROW_ADD, ROW_SLEEP, FIXED_ROWS };
  enum class Export : uint8_t { None, Pending, Shown };
  static constexpr freeink::ui::ActionId ACTION_DELETE = ACTION_USER;  // swipe-revealed delete button

  int listCount() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onRowLongPress(int index) override;
  // Touch: swipe a task left to show its delete button.
  bool handleSwipeDelete();
  static void onDeleteEvent(const freeink::ui::ActionEvent& event, void* user);
  void deleteTask(int task);
  bool handleCustomInput() override;
  bool handleButtons() override;
  void drawChrome() override;
  void drawFooter() override;

  const TodoList* currentList() const { return store.find(day); }
  int taskCount() const;
  bool hasDoneTasks() const;
  int taskForRow(int row) const;
  int clearRow() const { return hasDoneTasks() ? FIXED_ROWS + taskCount() : -1; }

  // Rows point into the store's strings: edits run under RenderLock and end
  // with refreshRowsLocked(), then saveStore() writes the file unlocked.
  void refreshRowsLocked();
  void saveStore() const;
  void rebuildItems();
  void setDay(uint32_t newDay);

  void openDatePicker();
  void addTask();
  void editTask(int task);
  void showTaskActions(int task);
  void confirmClearDone();
  void startExport();
  void renderExport();
  void drawSleepImage() const;

  TodoStore store;
  uint32_t day = 0;
  std::string dateValue;
  std::vector<freeink::ui::ListItem> items;
  OptionPopup popup;
  std::atomic<Export> exportState{Export::None};
  bool exportOk = false;
  // Set when todo.json exists but could not be read: edits are not saved over it.
  bool loadFailed = false;
  bool switchSleepMode = false;
  SwipeDeleteRow swipeRow;  // render lock
};
