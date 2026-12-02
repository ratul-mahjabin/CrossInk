#pragma once

#include <string>
#include <vector>

#include "activities/UiListActivity.h"
#include "inkpet/InkPetGame.h"

// The pet's open wishes, closest to done first, then its toys, newest first.
// Shows VISIBLE_WISHES wishes and VISIBLE_TOYS toys until "See all" is
// chosen; the full wish list also shows granted wishes crossed out.
// Read-only: built from the game when opened.
class InkPetWishesActivity final : public UiListActivity {
 public:
  InkPetWishesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const inkpet::Game& game);

  void onEnter() override;
  void onExit() override;

 private:
  struct Row {
    std::string label;
    std::string subtitle;
    std::string value;
    const char* heading = nullptr;
    int toy = -1;
    enum class Expand : uint8_t { None, Wishes, Toys };
    Expand expand = Expand::None;
  };
  static constexpr size_t VISIBLE_TOYS = 4;

  int listCount() const override { return static_cast<int>(rows.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
  void drawFooter() override;

  void rebuildRows();  // from the lists and the two "See all" choices

  std::vector<Row> wishes;   // every open wish, closest first
  std::vector<Row> granted;  // granted wishes, crossed out
  std::vector<Row> toys;     // newest first
  bool showAllWishes = false;
  bool showAllToys = false;
  std::vector<Row> rows;
  std::vector<freeink::ui::ListItem> items;
};
