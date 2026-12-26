#ifndef MENU_SAVE_BLOCK_H
#define MENU_SAVE_BLOCK_H

#include "game/save_data.h"

/* The save data as the choice of the characters keeps it: whole, or the two parts that a battle must not change. */

#define SAVE_SIZE 0x4000

typedef struct {
    SaveChara chara[84];
} SaveCharas; /* 0xB28 */

typedef struct {
    SaveSkill skill[579];
} SaveSkills; /* 0x90C */

typedef struct {
    u8 unk0[0x1094];
    s32 screen[2]; /* the picture's place on the television */
    u8 unk109C[0x36C];
    SaveCharas charas; /* 0x1408 */
    SaveSkills skills; /* 0x1F30 */
    s32 zeni;
    u8 unk2840[0x17C0];
} SaveBlock; /* 0x4000 */

#endif
