#ifndef MENU_ULTIMATE_H
#define MENU_ULTIMATE_H

#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "gfx/text.h"
#include "menu/menu_files.h"
#include "screen/screen_list.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/*
 * Ultimate Battle: the player climbs a tower of fights, one course after the other. ultimate_tower.c is the choice of
 * the course, ultimate_chara.c that of the characters, ultimate_result.c and ultimate_exp.c come behind a course;
 * ultimate.c runs them.
 */

/* Values of game's unk1C are MENU_MODE_ULTIMATE and those behind it. */
#define ULTIMATE_MODE_MENU 0xA
#define ULTIMATE_MODE_CHARA 0xB
#define ULTIMATE_MODE_C 0xC   /* UltimateRating_Run */
#define ULTIMATE_MODE_RESULT 0xD
#define ULTIMATE_MODE_TOWER 0xE
#define ULTIMATE_MODE_RANKING 0xF
#define ULTIMATE_MODE_10 0x10 /* UltimateClimb_Run */
#define ULTIMATE_MODE_EXP 0x11
#define ULTIMATE_MODE_12 0x12 /* UltimateSave_Run */
#define ULTIMATE_MODE_ALL_CLEAR 0x13
#define ULTIMATE_MODE_GAME_OVER 0x14
#define ULTIMATE_MODE_15 0x15

/* The names before the screens were known. */
#define ULTIMATE_MODE_E ULTIMATE_MODE_TOWER
#define ULTIMATE_MODE_F ULTIMATE_MODE_RANKING

#define ULTIMATE_COURSES 15
#define ULTIMATE_LEVELS 3
#define ULTIMATE_FACES 134 /* small pictures of the characters */

/* What the screens tell each other and the battle. */
typedef struct {
    s32 flags;
    s32 chara[2]; /* the second: the partner, or -1 */
    s32 idx[2];   /* 0xC: their places in the list */
    u8 unk14[4];
    s32 level; /* 0x18 */
    u8 unk1C[4];
    s32 score; /* 0x20: shown a hundred times as high */
    s32 course;
    s32 num; /* 0x28: characters of the player */
    s32 stage;
    s32 color[2]; /* 0x30 */
    s16 minutes; /* 0x38: guess */
    s16 seconds;
    s16 hundredths;
    u8 unk3E[6];
    s32 exp; /* 0x44 */
} UltimateWork; /* 0x48 */

/* UltimateWork.flags */
#define ULTIMATE_ITEMS(n) (1 << (n)) /* the character fights with the items the player gave them */
#define ULTIMATE_FLAG_4 4
#define ULTIMATE_FLAG_10 0x10
#define ULTIMATE_FLAG_10000 0x10000

/* The part of GameWork that these screens use, with the values that lie there once for each player. */
typedef struct {
    u8 unk0[0x40];
    UltimateWork ultimate;
    u8 unk88[0x308];
    s32 idx[2][5]; /* 0x390 */
    s32 unk3B8[2][5];
    u8 unk3E0[0x28];
    s32 form[2][5]; /* 0x408 */
    s32 color[2][5]; /* 0x430 */
} UltimateGame;

#define ULTIMATE (((UltimateGame *)gGameWork)->ultimate)
#define ULTIMATE_GAME ((UltimateGame *)gGameWork)

typedef struct {
    s32 goal; /* what has to be done before the course is open: ScreenGoal_IsDone */
    s32 stage;
    s32 battles; /* 8 */
    s32 kind;
    u8 unk10[0x10];
    s32 item[ULTIMATE_LEVELS]; /* 0x20: the prize of the first time, by level */
    s32 itemAgain[ULTIMATE_LEVELS]; /* 0x2C: later */
} UltimateCourse; /* 0x38 */

/* UltimateCourse.kind */
#define COURSE_SINGLE 1
#define COURSE_PAIR 2  /* two against two, the player chooses a partner */
#define COURSE_GIVEN 3 /* neither colours nor items can be chosen */
#define COURSE_4 4     /* two are shown on each floor */

/* What the save data keeps about the courses. */
typedef struct {
    u8 chara[2]; /* that the best score was reached with; the second: 0xFF for none */
    u16 score;
} UltimateRecord;

typedef struct {
    s32 seen; /* bits from 1 on: courses that were tried */
    UltimateRecord record[ULTIMATE_LEVELS][ULTIMATE_COURSES];
    s8 goal[ULTIMATE_COURSES]; /* 0xB8: the highest level that a course is done with, from 1 on; 0 for none */
} UltimateScores;

/* The part of SaveData with them; SaveData has it without a struct of its own. */
typedef struct {
    u8 unk0[0x208];
    UltimateScores ultimate;
} UltimateSave;

#define ULTIMATE_SAVE (((UltimateSave *)gSaveData)->ultimate)

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define SE_TURN 7
#define SE_COLUMN 8
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

#define ULTIMATE_VOICE 0x37A6
#define ULTIMATE_VOICE_2 0x3BBF
#define PLAY_LINE(archive, line) ScreenVoice_Play(archive, ULTIMATE_VOICE, ULTIMATE_VOICE_2, 0, line)
#define VOICE_IS_OVER 5 /* Voice_GetStat */

s32 sprintf(char *dst, const char *format, ...); /* sprintf */
s32 ScreenGoal_IsDone(UltimateCourse *course, s32 idx);   /* whether a course is open */
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenVoice_Stop(void);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
s32 Voice_GetStat(void);
void Voice_FadeOut(void);
s32 Bgm_FadeOut(void);

/* Most return 0 if the player goes back. */
s32 Ultimate_Run(void);
s32 UltimateTower_Run(s32 part);
s32 UltimateChara_Run(s32 part);
s32 UltimateExp_Run(s32 part);
s32 UltimateResult_Run(s32 part);
s32 UltimateMenu_Run(s32 part);
s32 UltimateRanking_Run(s32 part);
s32 UltimateRating_Run(s32 part);
s32 UltimateSave_Run(s32 part);
s32 UltimateClimb_Run(s32 part);

#endif
