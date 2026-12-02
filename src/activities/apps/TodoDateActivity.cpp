#include "TodoDateActivity.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "activities/ActivityResult.h"
#include "components/UITheme.h"
#include "util/LocalDate.h"

namespace fui = freeink::ui;

namespace {
std::string shortDate(const uint32_t day) {
  char buf[32];
  localdate::format(day, "%a, %d %b", buf, sizeof(buf));
  return buf;
}
}  // namespace

TodoDateActivity::TodoDateActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const TodoStore& store,
                                   const uint32_t currentDay)
    : UiListActivity("TodoDate", renderer, mappedInput), store(store), currentDay(currentDay) {}

const char* TodoDateActivity::headerTitle() const { return tr(STR_TODO_DATE); }

void TodoDateActivity::addRow(const uint32_t day, const char* heading, std::string label) {
  Row row;
  row.day = day;
  if (heading) row.heading = heading;
  row.label = std::move(label);
  if (const TodoList* list = store.find(day)) {
    const auto done = std::count_if(list->items.begin(), list->items.end(), [](const TodoItem& i) { return i.done; });
    char buf[32];
    snprintf(buf, sizeof(buf), tr(STR_TODO_DONE_COUNT), static_cast<unsigned>(done),
             static_cast<unsigned>(list->items.size()));
    row.value = buf;
  }
  rows.push_back(std::move(row));
}

void TodoDateActivity::onEnter() {
  rows.clear();
  rows.reserve(UPCOMING_DAYS + store.lists.size() + 1);
  const uint32_t today = localdate::today();
  uint32_t lastUpcoming = 0;
  if (today != 0) {
    for (int i = 0; i < UPCOMING_DAYS; i++) {
      const uint32_t day = localdate::addDays(today, i);
      std::string label = shortDate(day);
      if (i == 0) label = std::string(tr(STR_STATS_TODAY)) + " \xC2\xB7 " + label;
      if (i == 1) label = std::string(tr(STR_TODO_TOMORROW)) + " \xC2\xB7 " + label;
      addRow(day, i == 0 ? tr(STR_TODO_UPCOMING) : nullptr, std::move(label));
      lastUpcoming = day;
    }
  }
  // Every other list, newest first: past days, far-future days and undated.
  bool first = true;
  for (auto it = store.lists.rbegin(); it != store.lists.rend(); ++it) {
    const uint32_t day = it->day;
    if (today != 0 && day >= today && day <= lastUpcoming) continue;
    addRow(day, first ? tr(STR_TODO_SAVED_LISTS) : nullptr, day != 0 ? shortDate(day) : tr(STR_TODO_UNDATED));
    first = false;
  }
  if (rows.empty()) addRow(0, nullptr, tr(STR_TODO_UNDATED));

  items.assign(rows.size(), fui::ListItem{});
  int selected = 0;
  for (size_t i = 0; i < rows.size(); i++) {
    items[i].label = rows[i].label.c_str();
    items[i].value = rows[i].value.empty() ? nullptr : rows[i].value.c_str();
    items[i].sectionHeading = rows[i].heading.empty() ? nullptr : rows[i].heading.c_str();
    items[i].actionValue = static_cast<int16_t>(i);
    items[i].bold = rows[i].day == currentDay;
    if (rows[i].day == currentDay) selected = static_cast<int>(i);
  }

  UiListActivity::onEnter();
  moveSelectionTo(selected);
}

void TodoDateActivity::onExit() {
  UiListActivity::onExit();
  items = {};
  rows = {};
}

void TodoDateActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}

void TodoDateActivity::activateIndex(const int index) {
  if (index < 0 || index >= static_cast<int>(rows.size())) return;
  app.clearTapFlash();
  setResult(IntervalResult{rows[index].day});
  finish();
}

void TodoDateActivity::onBackButton() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}
