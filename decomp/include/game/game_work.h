#ifndef GAME_GAME_WORK_H
#define GAME_GAME_WORK_H

#include "types.h"

/* What the character edit screen and the item list tell each other. */
typedef struct {
    u32 flags;
    s32 unk4;
    s32 idx; /* the character's place in the list */
    s32 slot;
    s32 item; /* the one chosen in the list */
    u8 unk14[0x10];
    s32 chara;
} GameEdit; /* 0x28 */

#define GAME_EDIT_PAD_2 1    /* the second controller */
#define GAME_EDIT_SIDE_2 2   /* the second player's list and save data */
#define GAME_EDIT_ITEM 4     /* back from the item list with an item */
#define GAME_EDIT_NO_ITEM 8  /* back without one (guess) */
#define GAME_EDIT_CANCEL 0x10
#define GAME_EDIT_LOGIC 0x20 /* two entries in the menu, no password (guess) */

/* State outside the battle, allocated once at start-up (Battle_InitWork). */
typedef struct {
    s32 unk0;
    s32 fileBase; /* first of the files it loads: 0x544 */
    u32 *archive; /* [2]: offset of the part given to Movie_Open */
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
    s32 unk3B8[5];
    u8 unk3CC[0x3C];
    s32 unk408[5];
    s32 unk41C[5];
    s32 unk430[5];
    u8 unk444[0x34];
    struct {
        u8 unk0[0xC];
        s32 unkC;
        u8 unk10[4];
    } unk478;
    GameEdit edit;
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
