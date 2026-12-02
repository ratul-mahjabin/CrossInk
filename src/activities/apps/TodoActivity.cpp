#include "TodoActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "TodoDateActivity.h"
#include "activities/ActivityResult.h"
#include "activities/RenderLock.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/LocalDate.h"
#include "util/ScreenshotUtil.h"

namespace fui = freeink::ui;

namespace {
constexpr int ACTIONS_LONG_PRESS_MS = 700;
constexpr char SLEEP_BMP[] = "/sleep.bmp";
// Written first and moved over SLEEP_BMP, so a failed write keeps the old image.
// It sits in a folder: the BMP writer cannot create a file at the card root.
constexpr char SLEEP_TMP_BMP[] = "/.crosspoint/sleep.bmp.tmp";

// Sleep image text sizes, largest first. The image uses the largest one that
// fits every task; the last one is the smallest allowed.
struct ImageStyle {
  int titleFont;
  int dateFont;
  int textFont;
  int sideMargin;
  int topMargin;
  int taskGap;
  int maxLines;  // wrapped lines per task
};
// The built-in Lexend Deca reader sizes; scalable-font builds have only the UI fonts.
#if !CROSSINK_SCALABLE_FONTS
constexpr ImageStyle IMAGE_STYLES[] = {
    {LEXENDDECA_16_FONT_ID, LEXENDDECA_14_FONT_ID, LEXENDDECA_14_FONT_ID, 36, 40, 12, 3},
    {LEXENDDECA_16_FONT_ID, LEXENDDECA_14_FONT_ID, LEXENDDECA_12_FONT_ID, 30, 32, 8, 3},
    {LEXENDDECA_14_FONT_ID, LEXENDDECA_12_FONT_ID, LEXENDDECA_10_FONT_ID, 24, 24, 4, 2},
};
#else
constexpr ImageStyle IMAGE_STYLES[] = {{UI_12_FONT_ID, UI_12_FONT_ID, UI_12_FONT_ID, 24, 24, 4, 2}};
#endif

std::string dateText(const uint32_t day, const char* fmt) {
  if (day == 0) return tr(STR_TODO_UNDATED);
  char buf[48];
  localdate::format(day, fmt, buf, sizeof(buf));
  return buf;
}
}  // namespace

TodoActivity::TodoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("Todo", renderer, mappedInput) {}

void TodoActivity::onEnter() {
  loadFailed = store.load() == jsonfile::LoadResult::Failed;
  setDay(localdate::today());
  UiListActivity::onEnter();
  app.on(ACTION_DELETE, &TodoActivity::onDeleteEvent, this);
  if (loadFailed) {
    const char* options[] = {tr(STR_DONE)};
    popup.show(tr(STR_TODO_LOAD_FAILED), options, 1, 0, [this](int) { requestUpdate(); });
  }
}

void TodoActivity::onExit() {
  UiListActivity::onExit();
  items = {};
  store = {};
}

// --- rows ---------------------------------------------------------------------

int TodoActivity::taskCount() const {
  const TodoList* list = currentList();
  return list ? static_cast<int>(list->items.size()) : 0;
}

bool TodoActivity::hasDoneTasks() const {
  const TodoList* list = currentList();
  return list && std::any_of(list->items.begin(), list->items.end(), [](const TodoItem& i) { return i.done; });
}

int TodoActivity::taskForRow(const int row) const {
  const int task = row - FIXED_ROWS;
  return task >= 0 && task < taskCount() ? task : -1;
}

int TodoActivity::listCount() const { return FIXED_ROWS + taskCount() + (hasDoneTasks() ? 1 : 0); }

void TodoActivity::setDay(const uint32_t newDay) {
  RenderLock lock(*this);
  day = newDay;
  dateValue = dateText(day, "%a, %d %b %Y");
  rebuildItems();
}

void TodoActivity::rebuildItems() {
  items.assign(static_cast<size_t>(listCount()), fui::ListItem{});
  items[ROW_DATE].label = tr(STR_TODO_DATE);
  items[ROW_DATE].value = dateValue.c_str();
  items[ROW_ADD].label = tr(STR_TODO_ADD);
  items[ROW_SLEEP].label = tr(STR_TODO_SAVE_SLEEP);
  if (const TodoList* list = currentList()) {
    for (size_t i = 0; i < list->items.size(); i++) {
      fui::ListItem& item = items[FIXED_ROWS + i];
      item.label = list->items[i].text.c_str();
      item.toggle = true;  // checkbox: the row's on/off switch
      item.toggleChecked = list->items[i].done;
    }
  }
  if (clearRow() >= 0) items[clearRow()].label = tr(STR_TODO_CLEAR_DONE);
  for (size_t i = 0; i < items.size(); i++) items[i].actionValue = static_cast<int16_t>(i);
}

void TodoActivity::refreshRowsLocked() {
  swipeRow.close();
  store.prune(day);
  rebuildItems();
  auto& n = activeNav();
  if (n.selected >= listCount()) n.requestSelection(listCount() - 1);
}

void TodoActivity::saveStore() const {
  if (loadFailed) {
    LOG_ERR("TODO", "To-do lists not saved: todo.json unreadable");
    return;
  }
  if (!store.save()) LOG_ERR("TODO", "Failed to save to-do lists");
}

void TodoActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch | fui::InputLongPress;  // physical buttons stay in loop()
  props.valueInset = 8;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  syncListViewport(screen, props);
  const auto reveal = swipeRow.reveal(ACTION_DELETE);
  props.reveal = &reveal;
  screen.list(props);
}

void TodoActivity::drawChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight}, tr(STR_TODO),
                 nullptr);
}

void TodoActivity::drawFooter() {
  const int selected = activeNav().selected;
  const char* confirm = taskForRow(selected) >= 0 ? tr(STR_TOGGLE) : tr(STR_SELECT);
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirm, tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

// --- input ----------------------------------------------------------------------

void TodoActivity::activateIndex(const int index) {
  if (popup.isActive()) return;
  if (index == ROW_DATE) {
    openDatePicker();
  } else if (index == ROW_ADD) {
    addTask();
  } else if (index == ROW_SLEEP) {
    startExport();
  } else if (index == clearRow()) {
    confirmClearDone();
  } else if (const int task = taskForRow(index); task >= 0) {
    {
      RenderLock lock(*this);
      TodoItem& item = store.getOrCreate(day).items[task];
      item.done = !item.done;
      refreshRowsLocked();
    }
    saveStore();
    requestUpdate();
  }
}

void TodoActivity::onRowLongPress(const int index) {
  const int task = taskForRow(index);
  if (task < 0 || popup.isActive()) return;
  app.clearTapFlash();
  showTaskActions(task);
}

void TodoActivity::onDeleteEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<TodoActivity*>(user);
  if (event.value < 0 || event.value != self->swipeRow.index) return;
  self->app.clearTapFlash();
  self->deleteTask(self->taskForRow(event.value));
}

void TodoActivity::deleteTask(const int task) {
  if (task < 0) return;
  {
    RenderLock lock(*this);
    auto& list = store.getOrCreate(day).items;
    list.erase(list.begin() + task);
    refreshRowsLocked();
  }
  saveStore();
  requestUpdate();
}

bool TodoActivity::handleSwipeDelete() {
  if (!routingReady()) return false;
  MappedInputManager::SwipeDir direction = MappedInputManager::SwipeDir::None;
  int sx = 0, sy = 0, ex = 0, ey = 0;
  if (mappedInput.wasSwipeWithPoints(direction, sx, sy, ex, ey)) {
    bool horizontal;
    bool changed;
    {
      RenderLock lock(*this);
      const bool hadReveal = swipeRow.index >= 0;
      horizontal = swipeRow.swipe(app, direction, sx, sy, ACTION_ROW);
      if (taskForRow(swipeRow.index) < 0) swipeRow.close();  // only tasks can be deleted
      changed = horizontal || hadReveal;
    }
    if (changed) requestUpdate();
    if (horizontal) return true;
  }
  const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
  if (!snap.touchReleased) return false;
  bool dismissed;
  {
    RenderLock lock(*this);
    dismissed = swipeRow.dismissTap(app, snap, ACTION_DELETE);
  }
  if (dismissed) requestUpdate();
  return dismissed;
}

bool TodoActivity::handleCustomInput() {
  const Export state = exportState.load();
  if (state == Export::Pending) return true;  // the render task is drawing and saving the image
  if (state == Export::Shown) {
    if (exportOk && switchSleepMode) {
      SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM;
      if (!SETTINGS.saveToFile()) LOG_ERR("TODO", "Failed to save sleep screen setting");
      switchSleepMode = false;
    }
    int x = 0;
    int y = 0;
    // Any button or a tap closes the preview.
    if (mappedInput.wasAnyReleased() || mappedInput.wasScreenTapped(x, y)) {
      exportState.store(Export::None);
      requestUpdate();
    }
    return true;
  }
  if (popup.handleInput(mappedInput, [this] { requestUpdate(); })) return true;
  return handleSwipeDelete();
}

bool TodoActivity::handleButtons() {
  if (mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= ACTIONS_LONG_PRESS_MS) {
    const int task = taskForRow(activeNav().selected);
    if (task < 0) return false;
    mappedInput.suppressNextConfirmRelease();  // the release must not toggle the task
    showTaskActions(task);                     // the popup takes input from here on
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();  // back to Apps
    return true;
  }
  return UiListActivity::handleButtons();
}

// --- actions --------------------------------------------------------------------

void TodoActivity::openDatePicker() {
  app.clearTapFlash();
  auto picker = makeUniqueNoThrow<TodoDateActivity>(renderer, mappedInput, store, day);
  if (!picker) {
    LOG_ERR("TODO", "OOM: date picker");
    return;
  }
  startActivityForResult(std::move(picker), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    setDay(std::get<IntervalResult>(result.data).value);
    moveSelectionTo(ROW_DATE);
  });
}

void TodoActivity::addTask() {
  app.clearTapFlash();
  if (taskCount() >= static_cast<int>(TodoStore::MAX_ITEMS)) {
    const char* options[] = {tr(STR_DONE)};
    popup.show(tr(STR_TODO_LIST_FULL), options, 1, 0, [this](int) { requestUpdate(); });
    requestUpdate();
    return;
  }
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_TODO_ADD), "",
                                                           TodoStore::MAX_TEXT, InputType::Text);
  if (!keyboard) {
    LOG_ERR("TODO", "OOM: to-do keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    const std::string& text = std::get<KeyboardResult>(result.data).text;
    if (text.find_first_not_of(' ') == std::string::npos) return;
    {
      RenderLock lock(*this);
      store.getOrCreate(day).items.push_back(TodoItem{text, false});
      refreshRowsLocked();
    }
    saveStore();
    moveSelectionTo(FIXED_ROWS + taskCount() - 1);
  });
}

void TodoActivity::editTask(const int task) {
  if (task < 0 || task >= taskCount()) return;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(
      renderer, mappedInput, tr(STR_TODO_EDIT), currentList()->items[task].text, TodoStore::MAX_TEXT, InputType::Text);
  if (!keyboard) {
    LOG_ERR("TODO", "OOM: to-do keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, task](const ActivityResult& result) {
    if (result.isCancelled || task >= taskCount()) return;
    const std::string& text = std::get<KeyboardResult>(result.data).text;
    if (text.find_first_not_of(' ') == std::string::npos) return;
    {
      RenderLock lock(*this);
      store.getOrCreate(day).items[task].text = text;
      refreshRowsLocked();
    }
    saveStore();
    requestUpdate();
  });
}

void TodoActivity::showTaskActions(const int task) {
  const char* options[] = {tr(STR_TODO_EDIT), tr(STR_DELETE), tr(STR_CANCEL)};
  // The task text is the popup title, as CrossInk popups have no body text.
  popup.show(currentList()->items[task].text.c_str(), options, 3, 0, [this, task](const int idx) {
    if (task >= taskCount()) return;
    if (idx == 0) {
      editTask(task);
    } else if (idx == 1) {
      deleteTask(task);
      return;
    }
    requestUpdate();
  });
  requestUpdate();
}

void TodoActivity::confirmClearDone() {
  app.clearTapFlash();
  const char* options[] = {tr(STR_CANCEL), tr(STR_DELETE)};
  popup.show(tr(STR_TODO_CLEAR_CONFIRM), options, 2, 0, [this](const int idx) {
    if (idx == 1) {
      {
        RenderLock lock(*this);
        auto& list = store.getOrCreate(day).items;
        list.erase(std::remove_if(list.begin(), list.end(), [](const TodoItem& i) { return i.done; }), list.end());
        refreshRowsLocked();
      }
      saveStore();
    }
    requestUpdate();
  });
  requestUpdate();
}

// --- sleep screen export --------------------------------------------------------

void TodoActivity::startExport() {
  app.clearTapFlash();
  // The image only shows in Custom mode; Cover + Custom shows it outside the reader, so keep that choice.
  switchSleepMode = SETTINGS.sleepScreen != CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM &&
                    SETTINGS.sleepScreen != CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM;
  exportOk = false;
  exportState.store(Export::Pending);
  requestUpdate();
}

void TodoActivity::render(RenderLock&& lock) {
  const Export state = exportState.load();
  if (state == Export::Shown) return;  // keep the preview until the next input
  if (state == Export::Pending) {
    renderExport();
    return;
  }
  if (popup.processRender(renderer, mappedInput)) return;
  UiListActivity::render(std::move(lock));
}

void TodoActivity::renderExport() {
  renderer.clearScreen();
  drawSleepImage();

  const uint8_t* frame = renderer.getFrameBuffer();
  bool ok = frame != nullptr && ScreenshotUtil::saveFramebufferAsBmp(SLEEP_TMP_BMP, frame, renderer.getDisplayWidth(),
                                                                     renderer.getDisplayHeight());
  if (!ok) {
    LOG_ERR("TODO", "Failed to write %s", SLEEP_TMP_BMP);
    Storage.remove(SLEEP_TMP_BMP);
  } else if ((Storage.exists(SLEEP_BMP) && !Storage.remove(SLEEP_BMP)) || !Storage.rename(SLEEP_TMP_BMP, SLEEP_BMP)) {
    // The new image stays in SLEEP_TMP_BMP; the next save replaces it.
    LOG_ERR("TODO", "Failed to replace %s", SLEEP_BMP);
    ok = false;
  }

  // The preview shows the saved image with a short result note on top.
  GUI.drawPopup(renderer, !ok               ? tr(STR_TODO_SAVE_FAILED)
                          : switchSleepMode ? tr(STR_TODO_SLEEP_SET_CUSTOM)
                                            : tr(STR_TODO_SAVED_SLEEP));
  renderer.displayBuffer(HalDisplay::HALF_REFRESH);
  exportOk = ok;
  exportState.store(Export::Shown);
}

void TodoActivity::drawSleepImage() const {
  int marginTop = 0, marginRight = 0, marginBottom = 0, marginLeft = 0;
  renderer.getOrientedViewableTRBL(&marginTop, &marginRight, &marginBottom, &marginLeft);
  const TodoList* list = currentList();
  const std::vector<TodoItem> none;
  const std::vector<TodoItem>& tasks = list ? list->items : none;
  const int smallHeight = renderer.getLineHeight(UI_10_FONT_ID);

  struct Layout {
    int left, right, bottom, tasksTop, lineHeight, box, textX;
  };
  const auto layoutFor = [&](const ImageStyle& style) {
    Layout l{};
    l.left = marginLeft + style.sideMargin;
    l.right = renderer.getScreenWidth() - marginRight - style.sideMargin;
    l.bottom = renderer.getScreenHeight() - marginBottom - style.sideMargin;
    l.tasksTop = marginTop + style.topMargin + renderer.getLineHeight(style.titleFont) + 4 +
                 renderer.getLineHeight(style.dateFont) + 12 + 3 + style.taskGap * 2;
    l.lineHeight = renderer.getLineHeight(style.textFont);
    l.box = l.lineHeight * 2 / 3;
    l.textX = l.left + l.box + l.box / 2;
    return l;
  };
  const auto taskLines = [&](const ImageStyle& style, const Layout& l, const TodoItem& item) {
    return renderer.wrappedText(style.textFont, item.text.c_str(), l.right - l.textX, style.maxLines);
  };
  const auto taskHeight = [&](const ImageStyle& style, const Layout& l, const TodoItem& item) {
    const int lines = std::max<int>(static_cast<int>(taskLines(style, l, item).size()), 1);
    return lines * l.lineHeight + style.taskGap;
  };

  // Pick the largest style that shows every task; otherwise the smallest one.
  constexpr size_t styleCount = sizeof(IMAGE_STYLES) / sizeof(IMAGE_STYLES[0]);
  size_t styleIndex = 0;
  int needed = 0;  // bottom of the last task in the chosen style
  for (; styleIndex < styleCount; ++styleIndex) {
    const Layout l = layoutFor(IMAGE_STYLES[styleIndex]);
    needed = l.tasksTop;
    for (const auto& item : tasks) needed += taskHeight(IMAGE_STYLES[styleIndex], l, item);
    if (needed <= l.bottom - smallHeight - 8 || styleIndex == styleCount - 1) break;
  }
  const ImageStyle& style = IMAGE_STYLES[styleIndex];
  const Layout l = layoutFor(style);

  int y = marginTop + style.topMargin;
  renderer.drawText(style.titleFont, l.left, y, tr(STR_TODO), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(style.titleFont) + 4;
  const std::string date = dateText(day, "%a, %d %b %Y");
  renderer.drawText(style.dateFont, l.left, y, date.c_str(), true);
  y += renderer.getLineHeight(style.dateFont) + 12;
  renderer.fillRect(l.left, y, l.right - l.left, 3, true);
  y = l.tasksTop;

  if (tasks.empty()) {
    renderer.drawText(style.textFont, l.left, y, tr(STR_TODO_EMPTY), true);
    return;
  }

  // When space runs out, unfinished tasks are shown before finished ones.
  std::vector<const TodoItem*> order;
  order.reserve(tasks.size());
  for (const auto& item : tasks) order.push_back(&item);
  const bool overflow = needed > l.bottom - smallHeight - 8;
  if (overflow) {
    std::stable_partition(order.begin(), order.end(), [](const TodoItem* item) { return !item->done; });
  }
  // Keep room for the "+N more" line (when needed) and the footer.
  const int limit = l.bottom - smallHeight - 8 - (overflow ? l.lineHeight : 0);

  size_t done = 0;
  size_t drawn = 0;
  for (const auto& item : tasks) {
    if (item.done) done++;
  }
  for (const TodoItem* item : order) {
    const auto lines = taskLines(style, l, *item);
    const int itemHeight = std::max<int>(static_cast<int>(lines.size()), 1) * l.lineHeight;
    if (y + itemHeight > limit) break;

    const int boxY = y + (l.lineHeight - l.box) / 2;
    renderer.drawRect(l.left, boxY, l.box, l.box, 2, true);
    if (item->done) {
      const int b = l.box;
      renderer.drawLine(l.left + b / 6, boxY + b / 2, l.left + b / 2 - 1, boxY + b - b / 5, 3, true);
      renderer.drawLine(l.left + b / 2 - 1, boxY + b - b / 5, l.left + b - b / 6, boxY + b / 6, 3, true);
    }
    for (const auto& line : lines) {
      renderer.drawText(style.textFont, l.textX, y, line.c_str(), true);
      if (item->done) {
        const int width = renderer.getTextWidth(style.textFont, line.c_str());
        renderer.fillRect(l.textX, y + l.lineHeight / 2, width, 2, true);
      }
      y += l.lineHeight;
    }
    y += style.taskGap;
    drawn++;
  }

  char buf[48];
  if (drawn < tasks.size()) {
    snprintf(buf, sizeof(buf), tr(STR_TODO_MORE), static_cast<unsigned>(tasks.size() - drawn));
    renderer.drawText(style.textFont, l.textX, y, buf, true);
  }
  snprintf(buf, sizeof(buf), tr(STR_TODO_DONE_COUNT), static_cast<unsigned>(done), static_cast<unsigned>(tasks.size()));
  renderer.drawText(UI_10_FONT_ID, l.left, l.bottom - smallHeight, buf, true);
}
