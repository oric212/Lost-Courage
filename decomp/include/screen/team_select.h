#ifndef SCREEN_TEAM_SELECT_H
#define SCREEN_TEAM_SELECT_H

#include "types.h"

#define EDIT_SLOTS 7

/* What the caller offers and asks for. */
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 id;
    s32 color; /* guess */
} TeamOwn; /* 0x10 */

typedef struct {
    s32 unk0;
    s32 unk4;
    u8 unk8;
    s32 id; /* 0xC */
    s32 color;
    s32 unk14[3]; /* by gGameWork->unk2C.unkC */
    s32 item[3][EDIT_SLOTS];
    s32 unk74;
} TeamEnemy; /* 0x78 */

typedef struct {
    s32 unk0;
    s32 bgm;
    s32 unk8;
    s32 rule; /* 0xC */
    s32 num; /* 0x10: how many fighters */
    s32 zeni;
    s32 item[2]; /* 0x18: negative: none */
} TeamRule;

TeamOwn *func_002AD4E0(void);
s32 func_002AD540(void);
TeamEnemy *func_002AD588(void);
s32 func_002AD5E8(void);
TeamRule *func_002AD630(void);

/* 0: the player went back (guess). */
s32 TeamSelect_Run(void);

#endif
