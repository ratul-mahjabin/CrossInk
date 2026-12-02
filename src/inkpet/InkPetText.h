#pragma once

#include <I18n.h>

#include "InkPetGame.h"

// Translated names for InkPet stages, wishes and toys, indexed by the enums.
namespace inkpet::text {

inline const StrId STAGES[] = {StrId::STR_INKPET_STAGE_EGG, StrId::STR_INKPET_STAGE_CHICK,
                               StrId::STR_INKPET_STAGE_YOUNG, StrId::STR_INKPET_STAGE_HEN,
                               StrId::STR_INKPET_STAGE_SCHOLAR};

inline const StrId WISHES[WISH_COUNT] = {
    StrId::STR_INKPET_WISH_PAGES50,  StrId::STR_INKPET_WISH_STREAK3,  StrId::STR_INKPET_WISH_HEALTHY5,
    StrId::STR_INKPET_WISH_STREAK7,  StrId::STR_INKPET_WISH_WEEKEND,  StrId::STR_INKPET_WISH_BOOK1,
    StrId::STR_INKPET_WISH_HOURS5,   StrId::STR_INKPET_WISH_STEADY14, StrId::STR_INKPET_WISH_DAYS15,
    StrId::STR_INKPET_WISH_PAGES500, StrId::STR_INKPET_WISH_BOOK2,    StrId::STR_INKPET_WISH_HOURS12};

// The toy each wish gives, in the same order.
inline const StrId TOYS[WISH_COUNT] = {
    StrId::STR_INKPET_TOY_GIFT,    StrId::STR_INKPET_TOY_BALLOON,   StrId::STR_INKPET_TOY_TEDDY,
    StrId::STR_INKPET_TOY_BLANKET, StrId::STR_INKPET_TOY_KITE,      StrId::STR_INKPET_TOY_BOOKMARK,
    StrId::STR_INKPET_TOY_STAR,    StrId::STR_INKPET_TOY_SUNFLOWER, StrId::STR_INKPET_TOY_CALENDAR,
    StrId::STR_INKPET_TOY_YOYO,    StrId::STR_INKPET_TOY_BOOKS,     StrId::STR_INKPET_TOY_TROPHY};

}  // namespace inkpet::text
