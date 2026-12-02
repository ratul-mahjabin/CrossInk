#pragma once

#include <Icon.h>

#include <cstdint>

#include "InkPetGame.h"

class GfxRenderer;

// Draws the InkPet pixel art with fillRect, so it follows the screen
// orientation and needs no buffer.
namespace inkpet::art {

constexpr int PET_SIZE = 64;  // logical pixels; drawn at PET_SIZE * scale
constexpr int TOY_SIZE = 24;
constexpr int HEART_WIDTH = 9;
constexpr int HEART_HEIGHT = 8;
constexpr int INK_DROP_WIDTH = 9;
constexpr int INK_DROP_HEIGHT = 11;

// The pet as it looks now: egg (cracking as it nears hatching) or the grown
// chicken with its mood face and feather pattern.
void drawPet(const GfxRenderer& renderer, const Game& game, Mood mood, int x, int y, int scale);
void drawScholar(const GfxRenderer& renderer, uint8_t look, int x, int y, int scale);
void drawToy(const GfxRenderer& renderer, int toy, int x, int y, int scale);
void drawHeart(const GfxRenderer& renderer, int x, int y, int scale, bool black = true);
void drawInkDrop(const GfxRenderer& renderer, int x, int y, int scale);
// List-row icons (the sprite data lives only in InkPetArt.cpp).
extern const freeink::Icon APP_ICON;
const freeink::Icon& toyIcon(int toy);

}  // namespace inkpet::art
