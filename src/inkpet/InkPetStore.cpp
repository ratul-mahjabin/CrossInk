#include "InkPetStore.h"

#include <ArduinoJson.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>

#include "activities/reader/DailyReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "util/LocalDate.h"

namespace inkpet {

namespace {
constexpr char GAME_PATH[] = "/.crosspoint/inkpet.json";
// Saved progress must survive firmware updates. Add new keys with defaults
// (missing keys read as their defaults); bump the version only together
// with code that still reads every older version.
constexpr int FORMAT_VERSION = 1;
// "stats" key: whose totals the sync values count. Files without it came
// from firmware with its own stats file, so the game re-bases once.
constexpr int STATS_SOURCE = 2;
// Daily counters read per sync. An older gap still counts through the
// totals, as undated reading.
constexpr int MAX_DAILY_LOOKBACK = 62;

// Home's copy of the game without the Hall, so entering Home reads the SD
// card only when Reading Stats moved or the game was saved.
struct HomeCache {
  bool valid = false;
  bool hasGame = false;
  uint32_t statsTotal = 0;
  Game game;
  std::string graduatedName;
};
HomeCache homeCache;
HomeStatus lastStatus;

void readPet(JsonObjectConst o, Pet& p) {
  p.name = o["name"] | "";
  p.look = static_cast<uint8_t>((o["look"] | 0u) % LOOK_COUNT);
  const unsigned stage = o["stage"] | 0u;
  p.stage = stage <= static_cast<unsigned>(Stage::Hen) ? static_cast<Stage>(stage) : Stage::Egg;
  p.health = o["health"] | HEALTH_FULL;
  if (p.health < 0 || p.health > HEALTH_FULL) p.health = HEALTH_FULL;
  p.growth = o["growth"] | 0u;
  p.startDay = o["start"] | 0u;
  p.seconds = o["sec"] | 0u;
  p.pages = o["pages"] | 0u;
  p.books = o["books"] | 0u;
  p.freezeUntil = o["freeze"] | static_cast<int64_t>(0);
  p.asleep = o["asleep"] | false;
  p.wakeInk = o["wake"] | 0u;
  p.wishes = o["wishes"] | 0u;
  p.seenWishes = o["seen"] | 0u;
  // Toy order; files from before it was saved get the wish order.
  JsonArrayConst order = o["order"].as<JsonArrayConst>();
  int count = 0;
  uint16_t seen = 0;
  for (JsonVariantConst v : order) {
    const unsigned w = v | 0u;
    if (count >= WISH_COUNT || w >= static_cast<unsigned>(WISH_COUNT) || !(p.wishes & (1u << w)) || (seen & (1u << w)))
      continue;
    p.toyOrder[count++] = static_cast<uint8_t>(w);
    seen |= static_cast<uint16_t>(1u << w);
  }
  for (int w = 0; w < WISH_COUNT; w++) {
    if ((p.wishes & (1u << w)) && !(seen & (1u << w))) p.toyOrder[count++] = static_cast<uint8_t>(w);
  }
  p.lastReadDay = o["lastRead"] | 0u;
  p.streak = o["streak"] | 0u;
  p.readDays = o["days"] | 0u;
  p.healthy81Days = o["h81"] | 0u;
  p.healthy61Days = o["h61"] | 0u;
}

void writePet(JsonObject o, const Pet& p) {
  o["name"] = p.name;
  o["look"] = p.look;
  o["stage"] = static_cast<unsigned>(p.stage);
  o["health"] = p.health;
  o["growth"] = p.growth;
  o["start"] = p.startDay;
  o["sec"] = p.seconds;
  o["pages"] = p.pages;
  o["books"] = p.books;
  o["freeze"] = p.freezeUntil;
  o["asleep"] = p.asleep;
  o["wake"] = p.wakeInk;
  o["wishes"] = p.wishes;
  o["seen"] = p.seenWishes;
  JsonArray order = o["order"].to<JsonArray>();
  int toyCount = 0;
  for (uint16_t w = p.wishes; w != 0; w &= static_cast<uint16_t>(w - 1)) toyCount++;
  for (int i = 0; i < toyCount; i++) order.add(p.toyOrder[i]);
  o["lastRead"] = p.lastReadDay;
  o["streak"] = p.streak;
  o["days"] = p.readDays;
  o["h81"] = p.healthy81Days;
  o["h61"] = p.healthy61Days;
}
}  // namespace

int64_t clockNow() { return localdate::nowEpoch(); }

uint32_t clockToday() { return localdate::today(); }

jsonfile::LoadResult loadGame(Game& game) {
  JsonDocument doc;
  const auto result = jsonfile::load(GAME_PATH, doc);
  if (result != jsonfile::LoadResult::Ok) return result;
  const int version = doc["v"] | 0;
  if (version < 1 || version > FORMAT_VERSION) {
    // Written by newer firmware: keep the file untouched rather than guess.
    LOG_ERR("PET", "Unknown inkpet.json version %d", version);
    return jsonfile::LoadResult::Failed;
  }
  game = Game{};
  game.started = true;
  game.ink = doc["ink"] | 0u;
  game.inkCarrySeconds = doc["carry"] | 0u;
  game.lastTick = doc["tick"] | static_cast<int64_t>(0);
  JsonArrayConst sync = doc["sync"].as<JsonArrayConst>();
  game.syncDay = sync[0] | 0u;
  game.syncDaySeconds = sync[1] | 0u;
  game.syncDayPages = sync[2] | 0u;
  game.syncTotalSeconds = sync[3] | 0u;
  game.syncTotalPages = sync[4] | 0u;
  game.syncBooks = sync[5] | NO_BOOK_BASE;
  game.rebaseReading = (doc["stats"] | 0) != STATS_SOURCE;
  game.celebrate = doc["celebrate"] | false;
  readPet(doc["pet"].as<JsonObjectConst>(), game.pet);
  JsonArrayConst hallArr = doc["hall"].as<JsonArrayConst>();
  game.hall.reserve(std::min(hallArr.size(), HALL_MAX));
  for (JsonArrayConst e : hallArr) {
    if (game.hall.size() >= HALL_MAX) break;
    Scholar s;
    s.name = e[0] | "";
    s.look = static_cast<uint8_t>((e[1] | 0u) % LOOK_COUNT);
    s.startDay = e[2] | 0u;
    s.graduatedDay = e[3] | 0u;
    s.seconds = e[4] | 0u;
    s.pages = e[5] | 0u;
    s.books = e[6] | 0u;
    s.wishes = e[7] | 0u;
    game.hall.push_back(std::move(s));
  }
  return jsonfile::LoadResult::Ok;
}

bool saveGame(const Game& game) {
  JsonDocument doc;
  doc["v"] = FORMAT_VERSION;
  doc["ink"] = game.ink;
  doc["carry"] = game.inkCarrySeconds;
  doc["tick"] = game.lastTick;
  JsonArray sync = doc["sync"].to<JsonArray>();
  sync.add(game.syncDay);
  sync.add(game.syncDaySeconds);
  sync.add(game.syncDayPages);
  sync.add(game.syncTotalSeconds);
  sync.add(game.syncTotalPages);
  sync.add(game.syncBooks);
  doc["stats"] = game.rebaseReading ? 0 : STATS_SOURCE;
  doc["celebrate"] = game.celebrate;
  writePet(doc["pet"].to<JsonObject>(), game.pet);
  JsonArray hall = doc["hall"].to<JsonArray>();
  for (const Scholar& s : game.hall) {
    JsonArray e = hall.add<JsonArray>();
    e.add(s.name);
    e.add(s.look);
    e.add(s.startDay);
    e.add(s.graduatedDay);
    e.add(s.seconds);
    e.add(s.pages);
    e.add(s.books);
    e.add(s.wishes);
  }
  homeCache.valid = false;
  const bool ok = jsonfile::save(GAME_PATH, doc);
  if (!ok) LOG_ERR("PET", "Failed to save inkpet.json");
  return ok;
}

bool loadStats(StatsSnapshot& out, const uint32_t fromDay) {
  if (GlobalReadingStats::recoveryRequired()) return false;
  const GlobalReadingStats global = GlobalReadingStats::load();
  if (GlobalReadingStats::recoveryRequired()) return false;
  out.totalSeconds = global.totalReadingSeconds;
  out.totalPages = global.totalPagesTurned;
  out.completedBooks = global.completedBooks;
  out.days.clear();

  // Daily time is kept per day index; pages are only kept as a total.
  ReadingStatsDateTime now;
  if (!getCurrentLocalDailyReadingDateTime(now)) return true;
  const uint32_t today = readingStatsDayIndex(now.date);
  // Without a sync day the game reads only today (see Game::sync).
  uint32_t first = today;
  if (fromDay != 0) {
    const ReadingStatsDate from{static_cast<uint16_t>(fromDay / 10000), static_cast<uint8_t>(fromDay / 100 % 100),
                                static_cast<uint8_t>(fromDay % 100)};
    const uint32_t oldest = today >= MAX_DAILY_LOOKBACK ? today - MAX_DAILY_LOOKBACK : 0;
    if (from.isValid()) first = std::clamp(readingStatsDayIndex(from), oldest, today);
  }
  // Bounded by MAX_DAILY_LOOKBACK + 1 entries of 12 bytes; freed after the sync.
  out.days.reserve(today - first + 1);
  for (uint32_t index = first; index <= today; index++) {
    uint32_t seconds = 0;
    ReadingStatsDate date;
    if (!DailyReadingStats::secondsFor(index, seconds) || seconds == 0 || !readingStatsDateFromDayIndex(index, date)) {
      continue;
    }
    out.days.push_back(DayReading{static_cast<uint32_t>(date.year * 10000 + date.month * 100 + date.day), seconds, 0});
  }
  return true;
}

static HomeStatus computeHomeStatus(const uint32_t statsTotalSeconds) {
  if (!homeCache.valid || homeCache.statsTotal != statsTotalSeconds) {
    homeCache = HomeCache{};
    Game game;
    if (loadGame(game) == jsonfile::LoadResult::Ok) {
      if (game.rebaseReading || statsTotalSeconds != game.syncTotalSeconds) {
        StatsSnapshot stats;
        if (loadStats(stats, game.syncDay) && game.sync(stats.input(), clockNow(), clockToday())) saveGame(game);
      }
      if (game.celebrate && !game.hall.empty()) homeCache.graduatedName = game.hall.back().name;
      game.hall = {};  // Home needs only the current pet
      homeCache.game = std::move(game);
      homeCache.hasGame = true;
    }
    homeCache.statsTotal = statsTotalSeconds;
    homeCache.valid = true;  // set after saveGame(), which clears it
  }

  HomeStatus status;
  if (!homeCache.hasGame) return status;
  const Game& game = homeCache.game;
  const int64_t now = clockNow();
  char buf[64];
  if (game.celebrate) {
    snprintf(buf, sizeof(buf), tr(STR_INKPET_HOME_GRADUATED), homeCache.graduatedName.c_str());
    status.label = buf;
    return status;
  }
  const Pet& pet = game.pet;
  if (pet.stage == Stage::Egg) {
    snprintf(buf, sizeof(buf), tr(STR_INKPET_HOME_EGG), game.stagePercent());
    status.label = buf;
    return status;
  }
  const char* name = pet.name.empty() ? tr(STR_INKPET_HOME_NEW_CHICK) : pet.name.c_str();
  if (game.healthPercent(now) <= 0) {
    snprintf(buf, sizeof(buf), "%s: %s", name, tr(STR_INKPET_HOME_ASLEEP));
    status.label = buf;
    return status;
  }
  snprintf(buf, sizeof(buf), "%s: ", name);
  status.label = buf;
  status.heart = true;
  snprintf(buf, sizeof(buf), "%d%%", game.healthPercent(now));
  status.value = buf;
  return status;
}

HomeStatus homeStatus(const uint32_t statsTotalSeconds) {
  lastStatus = computeHomeStatus(statsTotalSeconds);
  return lastStatus;
}

const HomeStatus& lastHomeStatus() { return lastStatus; }

}  // namespace inkpet
