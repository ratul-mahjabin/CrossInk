#include <gtest/gtest.h>

#include <cstdlib>
#include <ctime>
#include <vector>

#include "src/inkpet/InkPetGame.h"

using namespace inkpet;

namespace {

constexpr int64_t HOUR = 3600;
constexpr int64_t DAY = 24 * HOUR;

// Reading Stats as the game sees it, built up day by day.
struct Stats {
  std::vector<DayReading> days;
  uint32_t totalSeconds = 0;
  uint32_t totalPages = 0;
  uint32_t completedBooks = 0;

  void read(const uint32_t day, const uint32_t minutes, const uint32_t pages) {
    totalSeconds += minutes * 60;
    totalPages += pages;
    if (days.empty() || days.back().day != day) days.push_back(DayReading{day, 0, 0});
    days.back().seconds += minutes * 60;
    days.back().pages += pages;
  }
  ReadingInput input() const {
    return ReadingInput{totalSeconds, totalPages, days.data(), days.size(), completedBooks};
  }
};

int64_t at(const uint32_t day, const int hour) { return endOfDayEpoch(day) - (23 - hour) * HOUR - 59 * 60 - 59; }

class InkPetGameTest : public ::testing::Test {
 protected:
  void SetUp() override {
    setenv("TZ", "UTC", 1);
    tzset();
  }

  // Starts on day1 at 08:00 and reads 30 minutes; reading is credited from
  // the last sync, so the egg hatches at 08:00.
  void hatch() {
    game.start(stats.input(), at(day1, 8), day1);
    stats.read(day1, 30, 30);
    game.sync(stats.input(), at(day1, 12), day1);
    ASSERT_EQ(game.pet.stage, Stage::Chick);
  }

  Stats stats;
  Game game;
  const uint32_t day1 = 20270104;  // a Monday
};

}  // namespace

TEST_F(InkPetGameTest, EggHatchesAfterThirtyMinutes) {
  game.start(stats.input(), at(day1, 8), day1);
  stats.read(day1, 29, 29);
  game.sync(stats.input(), at(day1, 9), day1);
  EXPECT_EQ(game.pet.stage, Stage::Egg);
  stats.read(day1, 1, 1);
  game.sync(stats.input(), at(day1, 10), day1);
  EXPECT_EQ(game.pet.stage, Stage::Chick);
  EXPECT_TRUE(game.pet.needsName());
  EXPECT_EQ(game.healthPercent(at(day1, 10)), 100);
}

TEST_F(InkPetGameTest, ReadingBeforeStartIsNotCounted) {
  stats.read(day1, 120, 120);
  game.start(stats.input(), at(day1, 8), day1);
  game.sync(stats.input(), at(day1, 9), day1);
  EXPECT_EQ(game.pet.stage, Stage::Egg);
  EXPECT_EQ(game.ink, 0u);
  EXPECT_EQ(game.pet.seconds, 0u);
}

TEST_F(InkPetGameTest, DeepSleepAfterExactlySevenDays) {
  hatch();
  const int64_t hatchedAt = at(day1, 8);
  uint32_t day = day1;
  for (int i = 0; i < 7; i++) day = nextDay(day);
  EXPECT_GT(game.healthAt(hatchedAt + 7 * DAY - 1), 0);
  EXPECT_EQ(game.healthAt(hatchedAt + 7 * DAY), 0);
  game.sync(stats.input(), hatchedAt + 7 * DAY, day);
  EXPECT_TRUE(game.pet.asleep);
  EXPECT_EQ(game.mood(hatchedAt + 7 * DAY), Mood::Asleep);
}

TEST_F(InkPetGameTest, ThirtyMinutesADayHoldsHealth) {
  hatch();
  uint32_t day = day1;
  for (int i = 0; i < 20; i++) {
    day = nextDay(day);
    stats.read(day, 30, 30);
    game.sync(stats.input(), at(day, 21), day);
  }
  // Credited in the morning and drained through the day: 85-100% at night.
  EXPECT_GE(game.healthPercent(at(day, 21)), 85);
}

TEST_F(InkPetGameTest, RegularAddsFifteenPercent) {
  hatch();
  const uint32_t day3 = nextDay(nextDay(day1));
  game.sync(stats.input(), at(day3, 12), day3);  // two days of drain
  game.ink = REGULAR_COST;
  const int32_t before = game.healthAt(at(day3, 12));
  ASSERT_TRUE(game.feedRegular(at(day3, 12)));
  EXPECT_EQ(game.pet.health - before, REGULAR_HEALTH);
  EXPECT_EQ(game.ink, 0u);
  EXPECT_FALSE(game.feedRegular(at(day3, 12)));  // no Ink left
}

TEST_F(InkPetGameTest, RegularRefusedAtFullHealth) {
  hatch();
  game.pet.health = HEALTH_FULL;
  game.ink = REGULAR_COST;
  EXPECT_FALSE(game.feedRegular(at(day1, 12)));
  EXPECT_EQ(game.ink, REGULAR_COST);
}

TEST_F(InkPetGameTest, GourmetPausesDrainForThreeDays) {
  hatch();
  const int64_t t0 = at(day1, 12);
  const int32_t h0 = game.healthAt(t0);
  game.ink = 2 * GOURMET_COST;
  ASSERT_TRUE(game.feedGourmet(t0));
  EXPECT_EQ(game.healthAt(t0 + 72 * HOUR), h0);
  EXPECT_EQ(game.healthAt(t0 + 73 * HOUR), h0 - HOUR);
  EXPECT_EQ(game.mood(t0 + HOUR), Mood::Full);
  // A second meal stacks; a third would pass six days and is refused.
  ASSERT_TRUE(game.feedGourmet(t0));
  EXPECT_EQ(game.pet.freezeUntil, t0 + 144 * HOUR);
  game.ink = GOURMET_COST;
  EXPECT_FALSE(game.feedGourmet(t0));
  EXPECT_EQ(game.daysUntilSleep(t0), 12);  // 6 frozen days + almost 7 days of health
}

TEST_F(InkPetGameTest, DeepSleepWakesFromReadingAndKeepsGrowth) {
  hatch();
  uint32_t day = day1;
  for (int i = 0; i < 8; i++) day = nextDay(day);
  game.sync(stats.input(), at(day, 12), day);
  ASSERT_TRUE(game.pet.asleep);
  const uint32_t growth = game.pet.growth;

  stats.read(day, 120, 120);
  game.sync(stats.input(), at(day, 14), day);
  EXPECT_TRUE(game.pet.asleep);
  EXPECT_EQ(game.pet.wakeInk, 120u);
  EXPECT_EQ(game.pet.growth, growth);

  stats.read(day, 70, 70);
  game.sync(stats.input(), at(day, 16), day);
  EXPECT_FALSE(game.pet.asleep);
  EXPECT_NEAR(game.healthPercent(at(day, 16)), 30, 1);  // woke at 30%, then drained a few hours
  EXPECT_EQ(game.ink, 40u);                             // 30 from hatching + 190 minutes - 180 for waking
  EXPECT_EQ(game.pet.growth, growth);
}

TEST_F(InkPetGameTest, SavedInkWakesAtOnce) {
  hatch();
  uint32_t day = day1;
  for (int i = 0; i < 8; i++) day = nextDay(day);
  game.ink = 200;
  game.sync(stats.input(), at(day, 12), day);
  ASSERT_TRUE(game.pet.asleep);
  ASSERT_TRUE(game.wakeUp());
  EXPECT_EQ(game.ink, 20u);
  EXPECT_FALSE(game.pet.asleep);
}

TEST_F(InkPetGameTest, NoClockMeansNoDrainButReadingCounts) {
  game.start(stats.input(), 0, 0);
  stats.totalSeconds += 40 * 60;  // undated reading
  stats.totalPages += 40;
  game.sync(stats.input(), 0, 0);
  EXPECT_EQ(game.pet.stage, Stage::Chick);
  EXPECT_EQ(game.ink, 40u);
  EXPECT_EQ(game.healthAt(0), HEALTH_FULL);
}

TEST_F(InkPetGameTest, ReadingIsNotCountedTwice) {
  hatch();
  const uint32_t inkAfterHatch = game.ink;
  game.sync(stats.input(), at(day1, 13), day1);
  game.sync(stats.input(), at(day1, 14), day1);
  EXPECT_EQ(game.ink, inkAfterHatch);
  EXPECT_EQ(game.pet.seconds, 30u * 60);
}

TEST_F(InkPetGameTest, NameIsSetOnceAndTrimmed) {
  hatch();
  EXPECT_FALSE(game.setName("   "));
  EXPECT_TRUE(game.setName("  Mochi "));
  EXPECT_EQ(game.pet.name, "Mochi");
  EXPECT_FALSE(game.setName("Pip"));
  EXPECT_EQ(game.pet.name, "Mochi");
}

TEST_F(InkPetGameTest, BookWishCountsBooksFinishedAfterEgg) {
  stats.completedBooks = 4;  // finished before the egg
  hatch();
  game.sync(stats.input(), at(day1, 13), day1);
  EXPECT_FALSE(wishGranted(game.pet.wishes, Wish::Book1));
  stats.completedBooks = 5;
  game.sync(stats.input(), at(day1, 14), day1);
  EXPECT_TRUE(wishGranted(game.pet.wishes, Wish::Book1));
  EXPECT_EQ(game.pet.books, 1);
}

TEST_F(InkPetGameTest, UnfinishedBookOnlyMovesTheBaseline) {
  stats.completedBooks = 2;
  hatch();
  stats.completedBooks = 1;  // a book marked unfinished again
  game.sync(stats.input(), at(day1, 13), day1);
  stats.completedBooks = 2;
  game.sync(stats.input(), at(day1, 14), day1);
  EXPECT_EQ(game.pet.books, 1);
}

TEST_F(InkPetGameTest, OtherStatsSourceIsNotCountedAsNewReading) {
  hatch();
  const uint32_t secondsBefore = game.pet.seconds;
  const uint32_t inkBefore = game.ink;
  // A save from older firmware whose stats file had other totals.
  game.rebaseReading = true;
  game.syncBooks = NO_BOOK_BASE;
  stats.totalSeconds += 50 * 3600;
  stats.totalPages += 3000;
  stats.completedBooks = 9;
  game.sync(stats.input(), at(day1, 13), day1);
  EXPECT_EQ(game.pet.seconds, secondsBefore);
  EXPECT_EQ(game.ink, inkBefore);
  EXPECT_EQ(game.pet.books, 0);
  stats.read(day1, 10, 10);
  game.sync(stats.input(), at(day1, 14), day1);
  EXPECT_EQ(game.pet.seconds, secondsBefore + 600);
}

TEST_F(InkPetGameTest, IdealReaderGraduatesAroundDayThirty) {
  game.start(stats.input(), at(day1, 8), day1);
  uint32_t day = day1;
  int graduatedOn = 0;
  for (int d = 1; d <= 40 && graduatedOn == 0; d++) {
    stats.read(day, 30, 30);
    // A 240-page book every eight days.
    if (d % 8 == 0) stats.completedBooks++;
    game.sync(stats.input(), at(day, 21), day);
    if (game.pet.needsName()) game.setName("Mochi");
    while (game.feedRegular(at(day, 21))) {
    }
    if (game.celebrate) graduatedOn = d;
    day = nextDay(day);
  }
  ASSERT_FALSE(game.hall.empty());
  RecordProperty("graduatedOn", graduatedOn);
  EXPECT_GE(graduatedOn, 28);
  EXPECT_LE(graduatedOn, 31);
  EXPECT_EQ(game.hall.front().wishes, WISH_COUNT);
  EXPECT_EQ(game.pet.stage, Stage::Egg);
  EXPECT_EQ(game.pet.look, 1);
}

TEST_F(InkPetGameTest, ReadingInTimeCountsBeforeTheDrain) {
  hatch();
  ASSERT_TRUE(game.setName("Mochi"));
  // Six days and 18 hours later about 4% health (6 hours) is left.
  uint32_t day = day1;
  for (int i = 0; i < 6; i++) day = nextDay(day);
  game.sync(stats.input(), at(day, 6), day);
  ASSERT_FALSE(game.pet.asleep);
  // An hour of reading is recorded in the morning, but the next sync is at night.
  stats.read(day, 60, 60);
  game.sync(stats.input(), at(day, 20), day);
  EXPECT_FALSE(game.pet.asleep);
  EXPECT_GT(game.healthPercent(at(day, 20)), 0);
}

TEST_F(InkPetGameTest, UnnamedPetWaitsForANameBeforeGraduating) {
  hatch();
  game.pet.stage = Stage::Hen;
  game.pet.growth = SCHOLAR_GROWTH - 100;
  stats.read(day1, 60, 60);
  game.sync(stats.input(), at(day1, 14), day1);
  EXPECT_EQ(game.pet.stage, Stage::Hen);
  EXPECT_TRUE(game.hall.empty());
  ASSERT_TRUE(game.setName("Mochi"));
  ASSERT_TRUE(game.graduateIfReady(day1));
  ASSERT_EQ(game.hall.size(), 1u);
  EXPECT_EQ(game.hall.front().name, "Mochi");
  EXPECT_EQ(game.hall.front().graduatedDay, day1);
  EXPECT_EQ(game.pet.stage, Stage::Egg);
}

TEST_F(InkPetGameTest, ClockSetLaterDoesNotCountEarlierReading) {
  stats.read(day1, 90, 90);  // read before the game, dated
  game.start(stats.input(), 0, 0);
  game.sync(stats.input(), at(day1, 12), day1);
  EXPECT_EQ(game.ink, 0u);
  EXPECT_EQ(game.pet.seconds, 0u);
}

TEST_F(InkPetGameTest, GourmetRefusedOnceThePetFellAsleep) {
  hatch();
  game.ink = GOURMET_COST;
  EXPECT_FALSE(game.feedGourmet(at(day1, 8) + 7 * DAY));
  EXPECT_TRUE(game.pet.asleep);
  EXPECT_EQ(game.ink, GOURMET_COST);
}

TEST_F(InkPetGameTest, OpenWishesShowClosestFirst) {
  hatch();                 // 30 pages read: Pages50 is 60% done
  game.pet.readDays = 14;  // Days15 is 93% done
  Wish open[WISH_COUNT];
  const int count = game.openWishes(open, WISH_COUNT);
  EXPECT_EQ(count, WISH_COUNT);
  EXPECT_EQ(open[0], Wish::Days15);
  EXPECT_EQ(open[1], Wish::Pages50);
  // The room's hint row asks for just the closest one.
  EXPECT_EQ(game.openWishes(open, 1), 1);
  EXPECT_EQ(open[0], Wish::Days15);
}

TEST_F(InkPetGameTest, ToysAreListedNewestFirst) {
  hatch();  // 30 pages
  game.pet.readDays = 15;
  stats.read(day1, 30, 30);  // 60 pages: Pages50, then Days15 in the same sync
  game.sync(stats.input(), at(day1, 14), day1);
  Wish toys[WISH_COUNT];
  ASSERT_EQ(game.toysNewestFirst(toys), 2);
  EXPECT_EQ(toys[0], Wish::Days15);
  EXPECT_EQ(toys[1], Wish::Pages50);
}

TEST_F(InkPetGameTest, GrowthBandsFollowHealth) {
  EXPECT_EQ(bandPercent(0), 0);
  EXPECT_EQ(bandPercent(1), 50);
  EXPECT_EQ(bandPercent(20), 50);
  EXPECT_EQ(bandPercent(21), 75);
  EXPECT_EQ(bandPercent(60), 100);
  EXPECT_EQ(bandPercent(61), 125);
  EXPECT_EQ(bandPercent(81), 150);
  EXPECT_EQ(bandPercent(100), 150);
}
