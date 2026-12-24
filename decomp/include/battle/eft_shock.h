#ifndef BATTLE_EFT_SHOCK_H
#define BATTLE_EFT_SHOCK_H

#include "battle/effect.h"

/* The blast that a big energy ball leaves where it hits something other than a fighter. */
typedef struct {
    EffectBlast blast;
    VuVec pos; /* 0x40 */
} ShockParam; /* 0x50 */

s32 EftShock_Create(ShockParam *param); /* 0: there is no room */

#endif
