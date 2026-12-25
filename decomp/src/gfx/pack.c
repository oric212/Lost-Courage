#include "common.h"
#include "gfx/stage.h"

/* Files that hold several parts: a table of distances, which become addresses once. */

void Pack_Fix(Pack *pack) {
    s32 i;

    if (!pack->isFixed) {
        for (i = 0; i < pack->num; i++) {
            pack->part[i] = (void *)((s32)pack->part[i] + (s32)pack);
        }
        pack->isFixed = 1;
    }
}

void *Pack_Get(Pack *pack, s32 idx) {
    if (idx < pack->num) {
        return pack->part[idx];
    }
    return NULL;
}

s32 Pack_GetNum(Pack *pack) {
    return pack->num;
}
