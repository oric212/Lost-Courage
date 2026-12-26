#ifndef MENU_TRAINING_H
#define MENU_TRAINING_H

#include "menu/guide.h"

/*
 * The training: a menu (training_menu.c), and lessons (lesson.c) in which two characters talk about a technique and
 * set a task for the fight behind it. training_mode.c runs them. One original file.
 */

/* What stays known over the lesson's fight. */
typedef struct {
    s32 unk0;
    s32 kind;   /* the list the player was in: 0: lessons, 1: explanations */
    s32 guide;  /* the entry of the menu: 0: training, 1: free fight */
    s32 lesson;
    s32 step;   /* 0: talk before the fight, 1: talk after it (guess), 2: finished */
} TrainingState;

#define TRAINING ((TrainingState *)&gGameWork->unk478)

/* Values of game's unk1C. */
#define TRAINING_KIND_MENU 0x3D
#define TRAINING_KIND_LESSON 0x3E
#define TRAINING_KIND_FREE 0x3F /* choice of the characters for a free fight (guess) */
#define TRAINING_KIND_40 0x40

#define TRAINING_ITEM 0x233 /* the item for all lessons */
#define TRAINING_HAS_ITEM (gSaveData->unk24C0[TRAINING_ITEM - 356].unk2 > 0)
#define TRAINING_DONE (*(s32 *)&gSaveData->unk2CE[0x33A]) /* bits: the lessons that are finished */

/* A picture is unpacked in here. */
#define SHOT_FILE_SIZE 0xD800
#define SHOT_TEX_SIZE 0x10560

s32 TrainingMenu_Run(s32 part);
s32 Lesson_Run(s32 part);
s32 SingleSelect_Run(s32 part);
s32 StageSelect_Run(s32 part);

#endif
