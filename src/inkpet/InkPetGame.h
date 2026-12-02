#pragma once

#include <cstdint>
#include <string>
#include <vector>

// InkPet game rules. Plain C++ with no device or file access, so the rules
// can be tested on the host. Reading comes in through sync() as Reading
// Stats totals; time comes in as local wall-clock seconds (see civildate).
namespace inkpet {

// Health is stored as seconds of life left: full health lasts exactly one
// week without reading or food.
constexpr int32_t HEALTH_FULL = 7 * 24 * 3600;
// Reading adds 0.5% of full health per minute.
constexpr int32_t HEALTH_PER_MINUTE = HEALTH_FULL / 200;
constexpr int32_t REGULAR_HEALTH = HEALTH_FULL / 100 * 15;
constexpr int32_t WAKE_HEALTH = HEALTH_FULL / 100 * 30;

constexpr uint32_t REGULAR_COST = 15;
constexpr uint32_t GOURMET_COST = 60;
constexpr uint32_t WAKE_COST = 180;
constexpr int64_t GOURMET_SECONDS = 72 * 3600;
constexpr int64_t MAX_FREEZE_SECONDS = 2 * GOURMET_SECONDS;

constexpr uint32_t HATCH_SECONDS = 30 * 60;
// Growth points are stored in hundredths.
constexpr uint32_t YOUNG_GROWTH = 340 * 100;
constexpr uint32_t HEN_GROWTH = 880 * 100;
constexpr uint32_t SCHOLAR_GROWTH = 1800 * 100;

constexpr int WISH_COUNT = 12;
constexpr int VISIBLE_WISHES = 3;
constexpr int LOOK_COUNT = 5;
constexpr size_t MAX_NAME_BYTES = 16;
constexpr size_t HALL_MAX = 120;

enum class Stage : uint8_t { Egg, Chick, Young, Hen, Scholar };
enum class Mood : uint8_t { Weak, Hungry, Content, Happy, Joyful, Full, Asleep };

// Wishes in the order they are offered. Each granted wish gives a toy.
enum class Wish : uint8_t {
  Pages50,
  Streak3,
  Healthy5,
  Streak7,
  Weekend,
  Book1,
  Hours5,
  Steady14,
  Days15,
  Pages500,
  Book2,
  Hours12,
};

struct Pet {
  std::string name;  // set once after hatching, never changed
  uint8_t look = 0;  // feather pattern, 0..LOOK_COUNT-1
  Stage stage = Stage::Egg;
  int32_t health = HEALTH_FULL;
  uint32_t growth = 0;    // hundredths of a point
  uint32_t startDay = 0;  // YYYYMMDD the egg appeared, 0 when the clock was not set
  uint32_t seconds = 0;   // reading time together
  uint32_t pages = 0;
  uint16_t books = 0;  // books started after the egg and finished
  int64_t freezeUntil = 0;
  bool asleep = false;  // deep sleep
  uint32_t wakeInk = 0;
  uint16_t wishes = 0;  // granted wishes, bit per Wish
  uint16_t seenWishes = 0;
  // Granted wishes in the order they were granted; the first toys() entries are used.
  uint8_t toyOrder[WISH_COUNT] = {};
  // Wish progress.
  uint32_t lastReadDay = 0;
  uint16_t streak = 0;
  uint16_t readDays = 0;
  uint16_t healthy81Days = 0;
  uint16_t healthy61Days = 0;

  bool needsName() const { return stage != Stage::Egg && name.empty(); }
};

// A graduated pet in the Hall of Scholars.
struct Scholar {
  std::string name;
  uint8_t look = 0;
  uint32_t startDay = 0;
  uint32_t graduatedDay = 0;
  uint32_t seconds = 0;
  uint32_t pages = 0;
  uint16_t books = 0;
  uint8_t wishes = 0;
};

// What sync() needs from Reading Stats.
struct DayReading {
  uint32_t day = 0;
  uint32_t seconds = 0;
  uint32_t pages = 0;
};
struct ReadingInput {
  uint32_t totalSeconds = 0;
  uint32_t totalPages = 0;
  const DayReading* days = nullptr;  // ascending by day
  size_t dayCount = 0;
  uint32_t completedBooks = 0;  // books marked finished, all time
};

// syncBooks before the first count of finished books.
constexpr uint32_t NO_BOOK_BASE = UINT32_MAX;

struct Game {
  bool started = false;
  Pet pet;
  uint32_t ink = 0;
  uint32_t inkCarrySeconds = 0;
  int64_t lastTick = 0;  // health is current up to this time
  // Reading already counted.
  uint32_t syncDay = 0;
  uint32_t syncDaySeconds = 0;
  uint32_t syncDayPages = 0;
  uint32_t syncTotalSeconds = 0;
  uint32_t syncTotalPages = 0;
  uint32_t syncBooks = NO_BOOK_BASE;
  // The sync values came from another stats source (an older firmware's
  // stats file): the next sync takes the current totals without counting them.
  bool rebaseReading = false;
  std::vector<Scholar> hall;
  bool celebrate = false;  // the newest Scholar has not been shown yet

  // Starts the game with a new egg. Reading before this point is not counted.
  void start(const ReadingInput& reading, int64_t now, uint32_t today);
  // Counts new reading and the time passed since the last sync. Returns true
  // when anything changed. now/today are 0 when the clock is not set.
  bool sync(const ReadingInput& reading, int64_t now, uint32_t today);

  // Player actions. Each returns false when it is not allowed now.
  bool feedRegular(int64_t now);
  bool feedGourmet(int64_t now);
  bool wakeUp();
  bool setName(const std::string& name);
  // Graduates a named Hen that has reached Scholar growth (it may have been
  // waiting for its name). Returns true when it graduated.
  bool graduateIfReady(uint32_t day);
  void markWishesSeen() { pet.seenWishes = pet.wishes; }
  // Earned toys, newest first; returns the count.
  int toysNewestFirst(Wish out[WISH_COUNT]) const;

  // Queries at time now (health drains between syncs without saving).
  int32_t healthAt(int64_t now) const;
  int healthPercent(int64_t now) const;
  Mood mood(int64_t now) const;
  bool frozen(int64_t now) const { return now > 0 && now < pet.freezeUntil; }
  bool canBuyGourmet(int64_t now) const;
  // Whole days until deep sleep, counting any freeze.
  int daysUntilSleep(int64_t now) const;
  int toys() const;
  // Percent through the current stage (egg: hatching progress).
  int stagePercent() const;
  // Up to max open wishes, closest to done first; returns the count.
  int openWishes(Wish* out, int max) const;
  // Progress toward a wish as current/goal.
  void wishProgress(Wish wish, uint32_t& current, uint32_t& goal) const;

 private:
  void drainTo(int64_t t);
  void applyReading(uint32_t seconds, uint32_t pages, uint32_t day, int64_t t);
  void endOfDay();
  void grantWishes();
  void grant(Wish wish);
  void graduate(uint32_t day);
  void newEgg(uint32_t day);
};

bool wishGranted(uint16_t wishes, Wish wish);
// Growth multiplier in percent for a health level (0 = deep sleep).
int bandPercent(int healthPercent);

// Calendar helpers on YYYYMMDD days (local time).
uint32_t nextDay(uint32_t day);
int64_t startOfDayEpoch(uint32_t day);
int64_t endOfDayEpoch(uint32_t day);
int weekday(uint32_t day);  // 0 = Sunday

}  // namespace inkpet
