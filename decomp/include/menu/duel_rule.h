#ifndef MENU_DUEL_RULE_H
#define MENU_DUEL_RULE_H

#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "gfx/text.h"
#include "menu/menu_files.h"
#include "screen/screen_list.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The rules of the duel (duel_rule.c). */

/* What the rules set; a part of the save data. */
typedef struct {
    s32 unk0;
    s32 value[6]; /* RULE_* */
    u8 unk1C[0x1E4];
} DuelRules; /* 0x200 */

#define RULE_TIME 0        /* 0 to 4: 60, 90, 120, 150 seconds, no end */
#define RULE_LEVEL 1       /* of the computer: 0 to 4 */
#define RULE_TRANSFORM_1 2 /* 0: the first player can change the shape */
#define RULE_TRANSFORM_2 3
#define RULE_ITEM 4        /* 0: with items */
#define RULE_REFEREE 5     /* who speaks; the last one is found by chance (guess) */

#define SAVED_RULES ((DuelRules *)&gSaveData->unk808)

/* gGameWork->flags: something was changed and is not saved yet. */
#define GAME_FLAG_UNSAVED 1

#define DUEL_VOICE 0x36A3
#define DUEL_VOICE_2 0x3ABC

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenEye_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
void Voice_FadeOut(void);

/* Returns 0 if the player goes back. */
s32 DuelRule_Run(s32 part);

#endif
