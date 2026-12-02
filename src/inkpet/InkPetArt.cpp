#include "InkPetArt.h"

#include <GfxRenderer.h>

#include "InkPetSprites.h"

namespace inkpet::art {

namespace {
bool bitAt(const uint8_t* bits, const int width, const int x, const int y) {
  const int rowBytes = (width + 7) / 8;
  return (bits[y * rowBytes + x / 8] >> (7 - x % 8)) & 1;
}

// One fillRect per horizontal run of ink.
void blit(const GfxRenderer& renderer, const uint8_t* bits, const int w, const int h, const int x, const int y,
          const int scale, const bool black = true) {
  for (int row = 0; row < h; row++) {
    int col = 0;
    while (col < w) {
      if (!bitAt(bits, w, col, row)) {
        col++;
        continue;
      }
      const int start = col;
      while (col < w && bitAt(bits, w, col, row)) col++;
      renderer.fillRect(x + start * scale, y + row * scale, (col - start) * scale, scale, black);
    }
  }
}

// Feather patterns; scripts/inkpet_sprites.py copies them for its preview.
bool patternAt(const uint8_t look, const int x, const int y) {
  switch (look) {
    case 1:
      return y % 4 == 0 && (x + (y / 4 % 2) * 2) % 4 == 0;
    case 2:
      return y % 4 == 0;
    case 3:
      return x % 2 == 0 && y % 2 == 0;
    case 4:
      return (x + y) % 6 == 0 || (x - y + 66) % 6 == 0;
    default:
      return false;
  }
}

void drawPattern(const GfxRenderer& renderer, const uint8_t* mask, const uint8_t look, const int x, const int y,
                 const int scale) {
  if (look == 0) return;
  for (int row = 0; row < PET_SIZE; row++) {
    for (int col = 0; col < PET_SIZE; col++) {
      if (bitAt(mask, PET_SIZE, col, row) && patternAt(look, col, row)) {
        renderer.fillRect(x + col * scale, y + row * scale, scale, scale, true);
      }
    }
  }
}
}  // namespace

void drawPet(const GfxRenderer& renderer, const Game& game, const Mood mood, const int x, const int y,
             const int scale) {
  const Pet& pet = game.pet;
  const int moodIndex = static_cast<int>(mood);
  switch (pet.stage) {
    case Stage::Egg: {
      const uint32_t third = HATCH_SECONDS / 3;
      const int cracks = pet.seconds >= 2 * third ? 2 : pet.seconds >= third ? 1 : 0;
      blit(renderer, sprites::EGGS[cracks], PET_SIZE, PET_SIZE, x, y, scale);
      return;
    }
    case Stage::Chick:
      blit(renderer, sprites::CHICK[moodIndex], PET_SIZE, PET_SIZE, x, y, scale);
      drawPattern(renderer, sprites::CHICK_MASK, pet.look, x, y, scale);
      return;
    case Stage::Young:
      blit(renderer, sprites::YOUNG[moodIndex], PET_SIZE, PET_SIZE, x, y, scale);
      drawPattern(renderer, sprites::YOUNG_MASK, pet.look, x, y, scale);
      return;
    case Stage::Hen:
      blit(renderer, sprites::HEN[moodIndex], PET_SIZE, PET_SIZE, x, y, scale);
      drawPattern(renderer, sprites::HEN_MASK, pet.look, x, y, scale);
      return;
    case Stage::Scholar:
      drawScholar(renderer, pet.look, x, y, scale);
      return;
  }
}

void drawScholar(const GfxRenderer& renderer, const uint8_t look, const int x, const int y, const int scale) {
  blit(renderer, sprites::SCHOLAR, PET_SIZE, PET_SIZE, x, y, scale);
  drawPattern(renderer, sprites::SCHOLAR_MASK, look, x, y, scale);
}

void drawToy(const GfxRenderer& renderer, const int toy, const int x, const int y, const int scale) {
  if (toy < 0 || toy >= WISH_COUNT) return;
  blit(renderer, sprites::TOYS[toy], TOY_SIZE, TOY_SIZE, x, y, scale);
}

void drawHeart(const GfxRenderer& renderer, const int x, const int y, const int scale, const bool black) {
  blit(renderer, sprites::HEART, HEART_WIDTH, HEART_HEIGHT, x, y, scale, black);
}

void drawInkDrop(const GfxRenderer& renderer, const int x, const int y, const int scale) {
  blit(renderer, sprites::INK_DROP, INK_DROP_WIDTH, INK_DROP_HEIGHT, x, y, scale);
}

const freeink::Icon APP_ICON = {32, 32, 16, sprites::APP_ICON_BITS};

const freeink::Icon& toyIcon(const int toy) { return sprites::TOY_ICONS[toy >= 0 && toy < WISH_COUNT ? toy : 0]; }

}  // namespace inkpet::art
