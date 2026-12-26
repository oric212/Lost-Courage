#ifndef GAME_STORY_H
#define GAME_STORY_H

#include "game/save_data.h"
#include "screen/team_select.h"
#include "sys/vu0.h"

/* The story: the state while one of its scenes runs. */

#define STORY_PI 3.1415927f
#define STORY_TWO_PI 6.2831853f

/* The work of a scene. */
struct StoryRun;

typedef struct {
    void (*begin)(void);
    void (*update)(void);
    void (*draw)(void);
    s32 (*isOver)(void);
    void (*end)(void);
    void (*free)(void);
} StorySceneFuncs; /* 0x18 */

/* StoryRun.flags */
#define STORY_RUN_1 0x1
#define STORY_RUN_100 0x100
#define STORY_RUN_200 0x200
#define STORY_RUN_QUIT 0x10000 /* guess */
#define STORY_RUN_20000 0x20000 /* the player gave up (guess) */
#define STORY_RUN_NEXT 0x40000 /* the next chapter began */
#define STORY_RUN_ENEMY 0x80000000 /* one is on the map (guess) */

/* StoryRun.step: how a scene ends */
#define STORY_STEP_RUN 0
#define STORY_STEP_FADE 1
#define STORY_STEP_OVER 2

typedef struct StoryRun {
    s32 flags;
    s32 file; /* number of the script: see StoryScript_GetKind */
    s32 oldFile;
    void *script; /* 0xC: the script in play */
    void *thread; /* 0x10: the part of it that runs; NULL: none (guess) */
    void *scriptFile;
    u8 isPointChosen; /* 0x18 (guess) */
    s32 nextFile;     /* 0x1C */
    u8 isPassed;      /* 0x20 (guess) */
    s32 sound;        /* 0x24: file with the sounds of the stage; 0: the usual one */
    s32 soundLoaded;
    s32 voiceChara; /* 0x2C: the model file of the one whose voices are loaded; 0: none */
    s32 voice;
    s32 voiceLoaded;
    s32 result; /* 0x38 */
    s32 isNamek; /* 0x3C (guess): which of the two maps */
    s32 mapFile; /* 0x40: its stage */
    s32 point;   /* 0x44: the place that was chosen; negative: none */
    s32 oldPoint;
    s32 lastPoint; /* 0x4C */
    s32 step;      /* 0x50 */
    u8 isCamFree;  /* 0x54 (guess) */
    const StorySceneFuncs *funcs; /* 0x58 */
} StoryRun; /* 0x5C */

/* StoryScene.kind */
#define STORY_SCENE_0 0 /* the opening of a story */
#define STORY_SCENE_MAP 1
#define STORY_SCENE_2 2
#define STORY_SCENE_3 3
#define STORY_SCENE_4 4

/* What SaveStory.data holds; first one bit for each item. */
typedef struct {
    s32 bits[0x13];
} StoryFound; /* 0x4C */

/* What the script says about the scene. */
typedef struct {
    s32 kind;
    s32 next;     /* how it goes on */
    s32 nextFile; /* negative: none */
    s32 unkC;
    s32 unk10;
    s32 newPoints;  /* 0x14: open and not visited; one bit for each place of the map */
    s32 mainPoints; /* 0x18: those where the story goes on (guess) */
    s32 donePoints;
    s32 openPoints; /* 0x20 */
    s32 retryKind; /* 0x24 (guess) */
    s32 retryFile;
    s32 retryNext;
    s32 story; /* 0x30: read from the number of the script */
    s32 chapter;
    TeamRule rule;      /* 0x38 */
    TeamEnemy enemy[5]; /* 0x58 */
    TeamOwn own[5];     /* 0x2B0 */
    s32 pointFile;      /* 0x300: the script behind a place, */
    s32 isMainPoint;
    s32 unk308;
    s32 unk30C;
    StoryFound found; /* 0x310: with what was found in this scene */
} StoryScene; /* 0x35C */

/* StoryScene.next */
#define STORY_NEXT_0 0
#define STORY_NEXT_1 1
#define STORY_NEXT_2 2 /* the scene is only a script and over at once */
#define STORY_NEXT_3 3
#define STORY_NEXT_4 4
#define STORY_NEXT_BATTLE 5
#define STORY_NEXT_6 6 /* back to the title (guess) */

/* A mark on the small map. */
typedef struct {
    u8 isUsed;
    u8 isDot; /* a square instead of an arrow */
    s32 x;
    s32 y;
    f32 angle;
    u32 color; /* 0x10 */
} MapMark; /* 0x14 */

typedef struct {
    MapMark player;
    MapMark other;
    MapMark point[24];
    u8 isUsed; /* 0x208 */
} StoryMap; /* 0x20C */

/* The windows over the map. */
typedef struct {
    u8 isOpen;
    u8 isPointOpen;
    u8 isHelpOpen;
    u8 isMapOpen;
    u8 isOff; /* all of them close */
    s32 help; /* 0x8 */
    s32 point;
    s32 oldHelp;
    s32 oldPoint;
    s32 slide; /* 0x18: how far the small map is in the picture */
    StoryMap map;
} StoryWindows; /* 0x228 */

typedef struct {
    s32 story;
    s32 chapter;
    StoryFound found;
    StoryRun run;         /* 0x54 */
    StoryScene scene;     /* 0xB0 */
    StoryWindows windows; /* 0x40C */
} StoryWork; /* 0x634 */

extern StoryWork gStory;

/* A story: how many chapters it has, and its map. */
typedef struct {
    s32 unk0;
    s32 chapterNum;
    s32 mapFile;
    s32 isNamek;
} StoryInfo; /* 0x10 */

#define STORY_NUM 25

extern StoryInfo gStoryInfo[STORY_NUM];

/* story_chara.c */
void StoryChara_UpdateAll(void);

/* story.c */
void StoryScript_GetChapter(s32 *story, s32 *chapter, s32 file);
void StoryMap_InitTex(void);
void StoryWindows_HideHelp(void);
void StoryWindows_Reset(void);
void StoryWindows_Update(void);
void StoryWindows_Draw(void);
void StoryScript_LoadFiles(StoryRun *run);
void StorySound_Load(StoryRun *run, s32 kind);
s32 Story_IsCamFree(void);
void Story_SetCamFree(u8 isFree);
void Story_SetFile(s32 file);
s32 StoryMenu_Update(void);
s32 StoryScene_GetKind(s32 file);
s32 StoryPoint_GetFile(s32 point);
s32 StoryVisit_GetPart(s32 idx);
f32 StoryField_GetTop(void);

/* story_field.c: flying over the map */
void StoryField_Begin(void);
void StoryField_Update(void);
void StoryField_Draw(void);
s32 StoryField_IsOver(void);
void StoryField_End(void);
void StoryField_Free(void);

/* story_visit.c: scenes that only run their script, and those where the player walks around in one place */
void StoryEvent_Begin(void);
void StoryEvent_Update(void);
s32 StoryEvent_IsOver(void);
void StoryVisit_Begin(void);
void StoryVisit_Update(void);
void StoryVisit_Draw(void);
s32 StoryVisit_IsOver(void);
void StoryVisit_End(void);
void StoryVisit_Free(void);

static inline f32 Story_WrapAngle(f32 angle) {
    if (angle < -STORY_PI) {
        angle += STORY_TWO_PI;
    }
    if (angle > STORY_PI) {
        angle -= STORY_TWO_PI;
    }
    return angle;
}

#endif
