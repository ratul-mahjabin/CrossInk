#include "InkPetGame.h"

#include <algorithm>

#include "util/CivilDate.h"

namespace inkpet {

namespace {
constexpr uint32_t SECONDS_PER_DAY = 24 * 3600;
// A gap longer than the stats history is not replayed day by day.
constexpr int MAX_REPLAY_DAYS = 1000;

const DayReading* findDay(const ReadingInput& reading, const uint32_t day) {
  const DayReading* end = reading.days + reading.dayCount;
  const DayReading* it =
      std::lower_bound(reading.days, end, day, [](const DayReading& d, const uint32_t key) { return d.day < key; });
  return it != end && it->day == day ? it : nullptr;
}

int percentOf(const int32_t health) {
  if (health <= 0) return 0;
  return static_cast<int>((static_cast<int64_t>(health) * 100 + HEALTH_FULL - 1) / HEALTH_FULL);
}

constexpr uint16_t bit(const Wish wish) { return static_cast<uint16_t>(1u << static_cast<int>(wish)); }
}  // namespace

// --- calendar ------------------------------------------------------------------

uint32_t nextDay(const uint32_t day) { return civildate::addDays(day, 1); }

int64_t startOfDayEpoch(const uint32_t day) { return civildate::startOfDayEpoch(day); }

int64_t endOfDayEpoch(const uint32_t day) { return civildate::endOfDayEpoch(day); }

int weekday(const uint32_t day) { return civildate::weekday(day); }

// --- rules ---------------------------------------------------------------------

bool wishGranted(const uint16_t wishes, const Wish wish) { return (wishes & bit(wish)) != 0; }

int bandPercent(const int healthPercent) {
  if (healthPercent <= 0) return 0;
  if (healthPercent <= 20) return 50;
  if (healthPercent <= 40) return 75;
  if (healthPercent <= 60) return 100;
  if (healthPercent <= 80) return 125;
  return 150;
}

void Game::start(const ReadingInput& reading, const int64_t now, const uint32_t today) {
  started = true;
  ink = 0;
  inkCarrySeconds = 0;
  lastTick = now;
  celebrate = false;
  newEgg(today);
  syncTotalSeconds = reading.totalSeconds;
  syncTotalPages = reading.totalPages;
  syncBooks = reading.completedBooks;
  rebaseReading = false;
  syncDay = today;
  const DayReading* todayReading = today != 0 ? findDay(reading, today) : nullptr;
  syncDaySeconds = todayReading ? todayReading->seconds : 0;
  syncDayPages = todayReading ? todayReading->pages : 0;
}

void Game::newEgg(const uint32_t day) {
  pet = Pet{};
  pet.look = static_cast<uint8_t>(hall.size() % LOOK_COUNT);
  pet.startDay = day;
}

bool Game::sync(const ReadingInput& reading, const int64_t now, const uint32_t today) {
  if (!started) return false;
  const uint16_t wishesBefore = pet.wishes;
  const Stage stageBefore = pet.stage;
  const bool asleepBefore = pet.asleep;
  bool changed = false;

  // The stats were reset, replaced or came from another source: count from
  // the new totals.
  if (rebaseReading || reading.totalSeconds < syncTotalSeconds || reading.totalPages < syncTotalPages) {
    syncTotalSeconds = reading.totalSeconds;
    syncTotalPages = reading.totalPages;
    syncDay = 0;
    if (rebaseReading) syncBooks = NO_BOOK_BASE;
    rebaseReading = false;
    changed = true;
  }
  if (pet.startDay == 0 && today != 0) {
    pet.startDay = today;
    changed = true;
  }

  uint32_t datedSeconds = 0;
  uint32_t datedPages = 0;
  if (today != 0 && now > 0) {
    if (lastTick == 0) lastTick = now;
    if (syncDay == 0 || syncDay > today) {
      // No dated baseline yet, or the date moved back: start at today's
      // totals. New reading since the last sync is then counted once, as
      // part of the totals delta below.
      const DayReading* r = findDay(reading, today);
      syncDay = today;
      syncDaySeconds = r ? r->seconds : 0;
      syncDayPages = r ? r->pages : 0;
    }
    uint32_t day = syncDay;
    for (int guard = 0;; guard++) {
      if (guard >= MAX_REPLAY_DAYS) day = today;
      const DayReading* r = findDay(reading, day);
      uint32_t seconds = r ? r->seconds : 0;
      uint32_t pages = r ? r->pages : 0;
      if (day == syncDay) {
        seconds = seconds > syncDaySeconds ? seconds - syncDaySeconds : 0;
        pages = pages > syncDayPages ? pages - syncDayPages : 0;
      }
      const bool isToday = day == today;
      const int64_t t = isToday ? now : endOfDayEpoch(day);
      if (seconds > 0 || pages > 0) {
        // The time of reading within the day is unknown: credit it as early
        // as possible, so reading done in time always counts before a drain.
        const int64_t readAt = std::min(t, std::max(lastTick, startOfDayEpoch(day)));
        drainTo(readAt);
        applyReading(seconds, pages, day, readAt);
        datedSeconds += seconds;
        datedPages += pages;
        changed = true;
      }
      drainTo(t);
      if (isToday) break;
      endOfDay();
      day = nextDay(day);
      changed = true;
    }
    const DayReading* r = findDay(reading, today);
    syncDay = today;
    syncDaySeconds = r ? r->seconds : 0;
    syncDayPages = r ? r->pages : 0;
  }

  // Reading saved without a date (clock not set) shows only in the totals.
  const uint32_t newSeconds = reading.totalSeconds - syncTotalSeconds;
  const uint32_t newPages = reading.totalPages - syncTotalPages;
  const uint32_t undatedSeconds = newSeconds > datedSeconds ? newSeconds - datedSeconds : 0;
  const uint32_t undatedPages = newPages > datedPages ? newPages - datedPages : 0;
  if (undatedSeconds > 0 || undatedPages > 0) {
    applyReading(undatedSeconds, undatedPages, 0, lastTick > 0 ? lastTick : now);
    changed = true;
  }
  syncTotalSeconds = reading.totalSeconds;
  syncTotalPages = reading.totalPages;

  // Books marked finished since the last sync. A lower count (a book marked
  // unfinished, or reset stats) only moves the baseline.
  if (syncBooks == NO_BOOK_BASE || reading.completedBooks < syncBooks) {
    syncBooks = reading.completedBooks;
    changed = true;
  } else if (reading.completedBooks > syncBooks) {
    const uint32_t added = std::min<uint32_t>(reading.completedBooks - syncBooks, UINT16_MAX - pet.books);
    pet.books = static_cast<uint16_t>(pet.books + added);
    syncBooks = reading.completedBooks;
    changed = true;
  }
  grantWishes();
  graduateIfReady(syncDay);

  return changed || pet.wishes != wishesBefore || pet.stage != stageBefore || pet.asleep != asleepBefore;
}

void Game::drainTo(const int64_t t) {
  if (t <= 0) return;
  if (lastTick == 0 || t <= lastTick) {
    if (lastTick == 0) lastTick = t;
    return;
  }
  if (pet.stage == Stage::Egg || pet.asleep) {
    lastTick = t;
    return;
  }
  const int64_t frozenSeconds = pet.freezeUntil > lastTick ? std::min(t, pet.freezeUntil) - lastTick : 0;
  const int64_t drain = (t - lastTick) - frozenSeconds;
  if (drain >= pet.health) {
    pet.health = 0;
    pet.asleep = true;
    pet.wakeInk = 0;
    pet.healthy81Days = 0;
    pet.healthy61Days = 0;
  } else {
    pet.health -= static_cast<int32_t>(drain);
  }
  lastTick = t;
}

void Game::applyReading(const uint32_t seconds, const uint32_t pages, const uint32_t day, const int64_t t) {
  inkCarrySeconds += seconds;
  const uint32_t minutes = inkCarrySeconds / 60;
  inkCarrySeconds %= 60;
  bool wokeNow = false;
  if (pet.asleep) {
    pet.wakeInk += minutes;
    if (pet.wakeInk >= WAKE_COST) {
      ink += pet.wakeInk - WAKE_COST;
      pet.asleep = false;
      pet.wakeInk = 0;
      pet.health = WAKE_HEALTH;
      wokeNow = true;
    }
  } else {
    ink += minutes;
  }

  pet.seconds += seconds;
  pet.pages += pages;
  if (day != 0 && seconds > 0 && day != pet.lastReadDay) {
    const bool consecutive = pet.lastReadDay != 0 && nextDay(pet.lastReadDay) == day;
    if (consecutive && weekday(day) == 0) grant(Wish::Weekend);
    pet.streak = consecutive ? pet.streak + 1 : 1;
    pet.readDays++;
    pet.lastReadDay = day;
  }
  // Reading that filled the wake-up meter does not also grow the pet.
  if (pet.asleep || wokeNow) {
    grantWishes();
    return;
  }

  int band = 150;
  if (pet.stage != Stage::Egg) {
    band = bandPercent(percentOf(pet.health));
    if (frozen(t)) band = std::max(band, 100);
  }
  const uint64_t bonus = 100 + 5 * static_cast<uint64_t>(toys());
  pet.growth += static_cast<uint32_t>(static_cast<uint64_t>(seconds) * band * bonus / 6000);

  if (pet.stage == Stage::Egg) {
    if (pet.seconds >= HATCH_SECONDS) {
      pet.stage = Stage::Chick;
      pet.health = HEALTH_FULL;
      if (t > lastTick) lastTick = t;
    }
  } else {
    const int64_t gained = static_cast<int64_t>(seconds) * HEALTH_PER_MINUTE / 60;
    pet.health = static_cast<int32_t>(std::min<int64_t>(HEALTH_FULL, pet.health + gained));
  }
  if (pet.stage == Stage::Chick && pet.growth >= YOUNG_GROWTH) pet.stage = Stage::Young;
  if (pet.stage == Stage::Young && pet.growth >= HEN_GROWTH) pet.stage = Stage::Hen;
  grantWishes();
  // Only a named pet graduates; the room asks for the name first.
  if (pet.stage == Stage::Hen && pet.growth >= SCHOLAR_GROWTH && !pet.needsName()) graduate(day != 0 ? day : syncDay);
}

void Game::endOfDay() {
  if (pet.stage == Stage::Egg || pet.asleep) return;
  const int pct = percentOf(pet.health);
  pet.healthy81Days = pct >= 81 ? pet.healthy81Days + 1 : 0;
  pet.healthy61Days = pct >= 61 ? pet.healthy61Days + 1 : 0;
  grantWishes();
}

void Game::grant(const Wish wish) {
  if (wishGranted(pet.wishes, wish)) return;
  pet.toyOrder[toys()] = static_cast<uint8_t>(wish);
  pet.wishes |= bit(wish);
}

int Game::toysNewestFirst(Wish out[WISH_COUNT]) const {
  const int count = toys();
  for (int i = 0; i < count; i++) out[i] = static_cast<Wish>(pet.toyOrder[count - 1 - i]);
  return count;
}

void Game::grantWishes() {
  const auto grantIf = [this](const bool reached, const Wish wish) {
    if (reached) grant(wish);
  };
  grantIf(pet.pages >= 50, Wish::Pages50);
  grantIf(pet.streak >= 3, Wish::Streak3);
  grantIf(pet.healthy81Days >= 5, Wish::Healthy5);
  grantIf(pet.streak >= 7, Wish::Streak7);
  grantIf(pet.books >= 1, Wish::Book1);
  grantIf(pet.seconds >= 5 * 3600, Wish::Hours5);
  grantIf(pet.healthy61Days >= 14, Wish::Steady14);
  grantIf(pet.readDays >= 15, Wish::Days15);
  grantIf(pet.pages >= 500, Wish::Pages500);
  grantIf(pet.books >= 2, Wish::Book2);
  grantIf(pet.seconds >= 12 * 3600, Wish::Hours12);
}

bool Game::graduateIfReady(const uint32_t day) {
  if (pet.stage != Stage::Hen || pet.growth < SCHOLAR_GROWTH || pet.needsName()) return false;
  graduate(day);
  return true;
}

void Game::graduate(const uint32_t day) {
  pet.stage = Stage::Scholar;
  Scholar s;
  s.name = pet.name;
  s.look = pet.look;
  s.startDay = pet.startDay;
  s.graduatedDay = day;
  s.seconds = pet.seconds;
  s.pages = pet.pages;
  s.books = pet.books;
  s.wishes = static_cast<uint8_t>(toys());
  if (hall.size() >= HALL_MAX) hall.erase(hall.begin());
  hall.push_back(std::move(s));
  celebrate = true;
  newEgg(day);
}

// --- actions -------------------------------------------------------------------

bool Game::feedRegular(const int64_t now) {
  if (!started || pet.stage == Stage::Egg || pet.asleep || ink < REGULAR_COST) return false;
  drainTo(now);
  if (pet.asleep || pet.health >= HEALTH_FULL) return false;
  pet.health = std::min(HEALTH_FULL, pet.health + REGULAR_HEALTH);
  ink -= REGULAR_COST;
  return true;
}

bool Game::canBuyGourmet(const int64_t now) const {
  if (!started || now <= 0 || pet.stage == Stage::Egg || pet.asleep || ink < GOURMET_COST) return false;
  if (healthAt(now) <= 0) return false;
  const int64_t remaining = pet.freezeUntil > now ? pet.freezeUntil - now : 0;
  return remaining + GOURMET_SECONDS <= MAX_FREEZE_SECONDS;
}

bool Game::feedGourmet(const int64_t now) {
  if (!started || now <= 0) return false;
  drainTo(now);  // a pet that just fell asleep cannot eat
  if (!canBuyGourmet(now)) return false;
  pet.freezeUntil = std::max(now, pet.freezeUntil) + GOURMET_SECONDS;
  ink -= GOURMET_COST;
  return true;
}

bool Game::wakeUp() {
  if (!started || !pet.asleep || ink + pet.wakeInk < WAKE_COST) return false;
  ink -= WAKE_COST - pet.wakeInk;
  pet.asleep = false;
  pet.wakeInk = 0;
  pet.health = WAKE_HEALTH;
  return true;
}

bool Game::setName(const std::string& name) {
  if (!pet.needsName()) return false;
  const size_t first = name.find_first_not_of(' ');
  if (first == std::string::npos) return false;
  const size_t last = name.find_last_not_of(' ');
  std::string trimmed = name.substr(first, last - first + 1);
  if (trimmed.size() > MAX_NAME_BYTES) {
    size_t cut = MAX_NAME_BYTES;
    while (cut > 0 && (static_cast<uint8_t>(trimmed[cut]) & 0xC0) == 0x80) cut--;  // keep UTF-8 whole
    trimmed.resize(cut);
  }
  if (trimmed.empty()) return false;
  pet.name = std::move(trimmed);
  return true;
}

// --- queries -------------------------------------------------------------------

int32_t Game::healthAt(const int64_t now) const {
  if (pet.stage == Stage::Egg) return HEALTH_FULL;
  if (pet.asleep) return 0;
  if (now <= 0 || lastTick == 0 || now <= lastTick) return pet.health;
  const int64_t frozenSeconds = pet.freezeUntil > lastTick ? std::min(now, pet.freezeUntil) - lastTick : 0;
  const int64_t drain = (now - lastTick) - frozenSeconds;
  return drain >= pet.health ? 0 : pet.health - static_cast<int32_t>(drain);
}

int Game::healthPercent(const int64_t now) const { return percentOf(healthAt(now)); }

Mood Game::mood(const int64_t now) const {
  const int pct = healthPercent(now);
  if (pct <= 0) return Mood::Asleep;
  if (frozen(now)) return Mood::Full;
  if (pct >= 81) return Mood::Joyful;
  if (pct >= 61) return Mood::Happy;
  if (pct >= 41) return Mood::Content;
  if (pct >= 21) return Mood::Hungry;
  return Mood::Weak;
}

int Game::daysUntilSleep(const int64_t now) const {
  const int64_t frozenLeft = frozen(now) ? pet.freezeUntil - now : 0;
  return static_cast<int>((healthAt(now) + frozenLeft) / SECONDS_PER_DAY);
}

int Game::toys() const {
  int count = 0;
  for (uint16_t w = pet.wishes; w != 0; w &= static_cast<uint16_t>(w - 1)) count++;
  return count;
}

int Game::stagePercent() const {
  uint32_t current = 0;
  uint32_t goal = 1;
  switch (pet.stage) {
    case Stage::Egg:
      current = pet.seconds;
      goal = HATCH_SECONDS;
      break;
    case Stage::Chick:
      current = pet.growth;
      goal = YOUNG_GROWTH;
      break;
    case Stage::Young:
      current = pet.growth - YOUNG_GROWTH;
      goal = HEN_GROWTH - YOUNG_GROWTH;
      break;
    case Stage::Hen:
      current = pet.growth - HEN_GROWTH;
      goal = SCHOLAR_GROWTH - HEN_GROWTH;
      break;
    case Stage::Scholar:
      return 100;
  }
  return static_cast<int>(std::min<uint64_t>(99, static_cast<uint64_t>(current) * 100 / goal));
}

int Game::openWishes(Wish* out, const int max) const {
  Wish open[WISH_COUNT];
  int count = 0;
  for (int i = 0; i < WISH_COUNT; i++) {
    const auto wish = static_cast<Wish>(i);
    if (!wishGranted(pet.wishes, wish)) open[count++] = wish;
  }
  // Closest to done first; equal progress keeps the offer order.
  std::stable_sort(open, open + count, [this](const Wish a, const Wish b) {
    uint32_t ca = 0, ga = 1, cb = 0, gb = 1;
    wishProgress(a, ca, ga);
    wishProgress(b, cb, gb);
    return static_cast<uint64_t>(ca) * gb > static_cast<uint64_t>(cb) * ga;
  });
  const int shown = std::min(count, max);
  std::copy(open, open + shown, out);
  return shown;
}

void Game::wishProgress(const Wish wish, uint32_t& current, uint32_t& goal) const {
  switch (wish) {
    case Wish::Pages50:
      current = pet.pages, goal = 50;
      break;
    case Wish::Streak3:
      current = pet.streak, goal = 3;
      break;
    case Wish::Healthy5:
      current = pet.healthy81Days, goal = 5;
      break;
    case Wish::Streak7:
      current = pet.streak, goal = 7;
      break;
    case Wish::Weekend:  // halfway once the last reading day was a Saturday
      current = pet.lastReadDay != 0 && weekday(pet.lastReadDay) == 6 ? 1 : 0, goal = 2;
      break;
    case Wish::Book1:
      current = pet.books, goal = 1;
      break;
    case Wish::Hours5:
      current = pet.seconds / 60, goal = 5 * 60;
      break;
    case Wish::Steady14:
      current = pet.healthy61Days, goal = 14;
      break;
    case Wish::Days15:
      current = pet.readDays, goal = 15;
      break;
    case Wish::Pages500:
      current = pet.pages, goal = 500;
      break;
    case Wish::Book2:
      current = pet.books, goal = 2;
      break;
    case Wish::Hours12:
      current = pet.seconds / 60, goal = 12 * 60;
      break;
  }
  if (current > goal) current = goal;
}

}  // namespace inkpet
