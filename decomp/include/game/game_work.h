#ifndef GAME_GAME_WORK_H
#define GAME_GAME_WORK_H

#include "types.h"

/* State outside the battle, allocated once at start-up (Battle_InitWork). */
typedef struct {
    s32 unk0;
    s32 fileBase; /* first of the files it loads: 0x544 */
    u32 *archive; /* [2]: offset of the part given to func_0026E7F0 */
    void *unkC;
    s32 unk10;
    void *unk14;
    s32 flags;
    s32 unk1C;
    u8 unk20[8];
    s32 unk28;
    u8 unk2C[0x14];
    u8 unk40[0x48];
    u8 unk88[0x308];
    s32 unk390[5];
    s32 unk3A4[5];
    u8 unk3B8[0xC0];
    struct {
        u8 unk0[0xC];
        s32 unkC;
        u8 unk10[4];
    } unk478;
    u8 unk48C[0x28];
    u8 unk4B4[0xC];
    s32 unk4C0;
    s32 unk4C4;
    struct SaveData *save[2]; /* guess: of both players, from two memory cards */
    void *unk4D0;
    void *unk4D4;
} GameWork; /* 0x4D8 */

#define GAME_FLAG_40 0x40
#define GAME_FLAG_200 0x200 /* set by the overlay: what to do once it returns */

extern GameWork *gGameWork;

#endif
