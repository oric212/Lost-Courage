#ifndef MENU_ULTIMATE_FIGHT_H
#define MENU_ULTIMATE_FIGHT_H

#include "battle/battle_main.h"
#include "menu/ultimate.h"

/* Ultimate Battle: the opponents of a course and how a fight against them is set up. */

#define ULTIMATE_FLOORS 9 /* entries of the table for each course */

/* The opponents of one fight. */
typedef struct {
    s32 num;
    s32 enemy[5]; /* in the table of UltimateEnemy */
    s32 bgm;   /* 0x18: from 1 on */
    s32 stage; /* for StageList_GetStage */
} UltimateTeam; /* 0x20 */

typedef struct {
    s32 chara;
    s32 unk4;
    s32 color;
    struct {
        s32 unk0;
        s32 unk4;
        s32 item[7];
    } level[ULTIMATE_LEVELS]; /* 0xC */
} UltimateEnemy; /* 0x78 */

/* Who is on the floors of a course; in some courses two on each. */
typedef struct {
    s32 chara[2][10];
} UltimateFighters; /* 0x50 */

/* UltimateCourse.unk10: somebody who can come in between. */
typedef struct {
    s32 isThere;
    s32 name[2]; /* the second for two of them */
    s32 file;    /* the picture */
} UltimateIntruder;

#define ULTIMATE_INTRUDER(course) ((UltimateIntruder *)(course).unk10)

/* The time of a course until now, a part of UltimateWork (there with other names), and the points of the last fight. */
typedef struct {
    s16 hour;
    s16 minute;
    s16 second;
    s16 msec;
    s32 score;
} UltimateTime;

/* The floor on which the player is, kept over a fight. */
#define ULTIMATE_FLOOR (*(s32 *)ULTIMATE.unk1C)

#define ULTIMATE_TIME ((UltimateTime *)&ULTIMATE.minutes)

/* UltimateWork.flags */
#define ULTIMATE_FLAG_INTRUDED 8 /* the one who came in between was met */
#define ULTIMATE_FLAG_RETRY 0x8000 /* the fight was lost and begins again */
#define ULTIMATE_FLAG_20000 0x20000 /* the last fight ended with the first bonus */

s32 UltimateSave_Run(s32 part);
s32 UltimateRating_Run(s32 part);
s32 UltimateClimb_Run(s32 part);
s32 StageList_GetStage(u32 idx);
s32 Chara_GetHealthBonus(s32 n);
u64 Items_AddParamsById(Item *item, ItemParam *param, s32 *slot, s32 *value, s32 max);
void ScreenText_DrawNumber(Movie *movie, MovieRef *ref, s32 dx, s32 dy, s32 value, s32 align);

/* Sets up the fight number `fight` of the course; `work` is the screen's own structure. */
#define ULTIMATE_SET_BATTLE(work, fight)                                                                             \
    {                                                                                                                \
        s32 i;                                                                                                       \
        UltimateTeam *team = &(work)->team[ULTIMATE.course * ULTIMATE_FLOORS + (fight)];                             \
        CharaInfo *info = gBattle->files.unk4;                                                                       \
        s32 j;                                                                                                       \
        s32 k;                                                                                                       \
                                                                                                                     \
        Battle_ClearSetup();                                                                                         \
        gBattle->flags = 0;                                                                                          \
        Battle_SetSide(0, ULTIMATE.num, 0, 0);                                                                       \
        Battle_SetSide(1, team->num, 1, 0);                                                                          \
        for (i = 0; i < BATTLE_SIDES; i++) {                                                                         \
            s32 value[8];                                                                                            \
            u64 flags;                                                                                               \
            s32 health;                                                                                              \
            s32 chara;                                                                                               \
                                                                                                                     \
            if (i == 0) {                                                                                            \
                for (j = 0; j < ULTIMATE.num; j++) {                                                                 \
                    s32 bit = ULTIMATE_ITEMS(j);                                                                     \
                                                                                                                     \
                    if (ULTIMATE.flags & bit) {                                                                      \
                        flags = Items_AddParams((work)->item, (work)->param, gSaveData->chara[ULTIMATE.idx[j]].item, \
                                                value, 20);                                                          \
                        health = info[ULTIMATE.chara[j]].unk0 + Chara_GetHealthBonus(value[0]);                             \
                    } else {                                                                                         \
                        flags = 0;                                                                                   \
                        for (k = 0; k < 8; k++) {                                                                    \
                            value[k] = 1;                                                                            \
                        }                                                                                            \
                        health = info[ULTIMATE.chara[j]].unk0;                                                       \
                    }                                                                                                \
                    chara = ULTIMATE.chara[j] * 9 + ULTIMATE.color[j];                                               \
                    Battle_SetMember(&Battle_GetSide(0)->member[j], chara, 0, 0, 0, 0, value[0], value[1], value[2], \
                                     value[3], value[4], value[5], value[6], value[7], flags, health, health,        \
                                     info[ULTIMATE.chara[j]].unk4);                                                  \
                }                                                                                                    \
            } else {                                                                                                 \
                (work)->exp = 0;                                                                                     \
                for (j = 0; j < team->num; j++) {                                                                    \
                    UltimateEnemy *enemy = &(work)->enemy[team->enemy[j]];                                           \
                                                                                                                     \
                    flags = Items_AddParamsById((work)->item, (work)->param, enemy->level[ULTIMATE.level].item,      \
                                                value, 125);                                                         \
                    health = info[enemy->chara].unk0 + Chara_GetHealthBonus(value[0]);                                      \
                    (work)->exp += Items_SumParams(value);                                                           \
                    chara = enemy->chara * 9 + enemy->color;                                                         \
                    Battle_SetMember(&Battle_GetSide(1)->member[j], chara, 0, enemy->level[ULTIMATE.level].unk0,     \
                                     enemy->level[ULTIMATE.level].unk4, enemy->unk4, value[0], value[1], value[2],   \
                                     value[3], value[4], value[5], value[6], value[7], flags, health, health,        \
                                     info[enemy->chara].unk4);                                                       \
                }                                                                                                    \
            }                                                                                                        \
        }                                                                                                            \
        Battle_SetSetup(2, team->bgm - 1, 0, 1, (work)->course[ULTIMATE.course].kind == COURSE_SINGLE ? 2 : 0,       \
                        StageList_GetStage(team->stage));                                                                 \
    }

#endif
