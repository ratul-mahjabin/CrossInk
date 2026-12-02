#include "AppsActivity.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <functional>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "TodoActivity.h"
#include "activities/ActivityManager.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/inkpet/InkPetActivity.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/BookStatsActivity.h"
#include "activities/reader/BookStatsTracking.h"
#include "activities/reader/GlobalReadingStats.h"
#include "components/UITheme.h"
#include "components/icons/appsIcons.h"
#include "components/icons/readingStatsIcons.h"
#include "inkpet/InkPetArt.h"

namespace fui = freeink::ui;

namespace {
template <typename T>
std::unique_ptr<Activity> makeApp(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<T>(renderer, mappedInput);
}

// CrossInk's Reading Stats screen, as Home opens it: the latest book's stats
// when that book tracks them, then this reader's (and synced readers') totals.
std::unique_ptr<Activity> makeReadingStats(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  RECENT_BOOKS.ensureLoaded();
  const auto& recents = RECENT_BOOKS.getBooks();
  const RecentBook* book = recents.empty() ? nullptr : &recents.front();
  std::string cachePath;
  if (book && Storage.exists(book->path.c_str())) {
    if (FsHelpers::hasEpubExtension(book->path)) {
      cachePath = Epub::resolveCachePathForFilePath(book->path, "/.crosspoint");
    } else if (FsHelpers::hasXtcExtension(book->path)) {
      // Same cache folder name as XtcReaderActivity and Home.
      cachePath = "/.crosspoint/xtc_" + std::to_string(std::hash<std::string>{}(book->path));
    }
  }
  const bool showBookStats = !cachePath.empty() && BookStatsTracking::isBookEnabled(cachePath);
  if (!showBookStats) cachePath.clear();
  const std::string title = showBookStats ? book->title : std::string(tr(STR_READING_STATS));
  const BookReadingStats bookStats = showBookStats ? BookReadingStats::load(cachePath) : BookReadingStats{};
  float progress = -1.0f;
  if (showBookStats) {
    progress = FsHelpers::hasEpubExtension(book->path) ? RecentBookProgress::loadCachedEpubPercent(*book)
                                                       : RecentBookProgress::loadPercent(*book);
  }

  const GlobalReadingStats deviceStats = GlobalReadingStats::load();
  std::unique_ptr<BookStatsActivity> stats =
      GlobalReadingStats::hasSyncedStats()
          ? makeUniqueNoThrow<BookStatsActivity>(renderer, mappedInput, title, cachePath, bookStats, progress, false, 0,
                                                 deviceStats, GlobalReadingStats::loadAggregated(deviceStats))
          : makeUniqueNoThrow<BookStatsActivity>(renderer, mappedInput, title, cachePath, bookStats, progress, false, 0,
                                                 deviceStats);
  if (stats && showBookStats) stats->setSyncBookPath(book->path);
  return stats;
}

struct AppEntry {
  StrId label;
  StrId description;
  const freeink::Icon* icon;
  std::unique_ptr<Activity> (*make)(GfxRenderer&, MappedInputManager&);
  bool needsReadingStats;
};

// One row per app. A new app also needs its activity name added to the
// Apps mapping in ActivityManager::goHome (names starting "InkPet" match).
const AppEntry APPS[] = {
    {StrId::STR_READING_STATS, StrId::STR_APPS_READING_STATS_DESC, &icon_reading_stats_32, makeReadingStats, true},
    {StrId::STR_TODO, StrId::STR_APPS_TODO_DESC, &icon_todo_32, makeApp<TodoActivity>, false},
    {StrId::STR_INKPET, StrId::STR_APPS_INKPET_DESC, &inkpet::art::APP_ICON, makeApp<InkPetActivity>, false},
};
constexpr int APP_COUNT = static_cast<int>(sizeof(APPS) / sizeof(APPS[0]));
}  // namespace

AppsActivity::AppsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("Apps", renderer, mappedInput) {}

const char* AppsActivity::headerTitle() const { return tr(STR_APPS); }

int AppsActivity::listCount() const { return static_cast<int>(items.size()); }

void AppsActivity::onEnter() {
  // Reading Stats is hidden while stats tracking is off, as it was on Home.
  const bool statsOn = SETTINGS.shouldTrackReadingStats();
  items.clear();
  items.reserve(APP_COUNT);
  for (int i = 0; i < APP_COUNT; i++) {
    if (APPS[i].needsReadingStats && !statsOn) continue;
    fui::ListItem item;
    item.label = I18N.get(APPS[i].label);
    item.subtitle = I18N.get(APPS[i].description);
    item.icon = fui::bitmapFromIcon(*APPS[i].icon);
    item.actionValue = static_cast<int16_t>(i);
    items.push_back(item);
  }
  UiListActivity::onEnter();
}

void AppsActivity::onExit() {
  UiListActivity::onExit();
  items = {};
}

void AppsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  syncListViewport(screen, props);
  screen.list(props);
}

void AppsActivity::activateIndex(const int index) {
  if (index < 0 || index >= static_cast<int>(items.size())) return;
  const int appIndex = items[index].actionValue;
  auto next = APPS[appIndex].make(renderer, mappedInput);
  if (!next) {
    LOG_ERR("APPS", "OOM: app %d", appIndex);
    return;
  }
  app.clearTapFlash();
  activityManager.pushActivity(std::move(next));
}

void AppsActivity::onBackButton() { onGoHome(HomeMenuItem::APPS); }
