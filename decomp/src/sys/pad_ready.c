#include "common.h"
#include "battle/battle_work.h"
#include "sys/pad.h"

/* Which controllers of the fight cannot be used: bit 0 the first, bit 1 the second. */
s32 Pad_GetMissing(void) {
    s32 mask = 0;
    s32 num = gBattle->flags & BATTLE_FLAG_SPLIT ? 2 : 1;
    s32 i;

    for (i = 0; i < num; i++) {
        if (gPad[i].state != 1 || Pad_IsDigital(i)) {
            mask |= 1 << i;
        }
    }
    if ((mask & 3) == 3) {
        return 3;
    }
    if (mask & 2) {
        return 2;
    }
    if (mask & 1) {
        return 1;
    }
    return 0;
}
