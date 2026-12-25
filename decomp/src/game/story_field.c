#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_pose.h"
#include "game/story.h"
#include "screen/map_info.h"

/* A scene of the story: the player flies over the map, up to a place or an enemy. */

#define FIELD_MODELS 3

#define NO_POINT -1

void ModelLoad_FreeAll(void);
s32 Side_IsFigureLeaving(void);
s32 Side_IsEnemyTouched(void);
s32 Side_GetMapPoint(void);
s32 Side_FindMapPoint(void);
s32 Curtain_IsDone(s32 a);
void Curtain_Start(s32 a, s32 b, f32 c);
void MapFigure_Init(s32 num);
void MapFigure_Term(void);
void MapFigure_Update(void);

static inline void StoryWindows_Close(StoryWindows *windows) {
    if (windows->isOpen) {
        MapInfo_Close();
        windows->isOpen = 0;
    }
    if (windows->isHelpOpen) {
        MapInfo_HideHelp();
        windows->isHelpOpen = 0;
    }
    if (windows->isPointOpen) {
        MapInfo_ClosePoint();
        windows->isPointOpen = 0;
    }
    if (windows->isMapOpen) {
        windows->isMapOpen = 0;
    }
}

void StoryField_Begin(void) {
    s32 i;

    gStory.run.step = STORY_STEP_RUN;
    MapFigure_Init(FIELD_MODELS);
    for (i = 0; i < FIELD_MODELS; i++) {
        CharaModel *model = &gCharaModels->model[i];

        if (model->isUsed && (model->draw.flags & 2)) {
            model->unk14 = 1;
        }
    }
}

void StoryField_End(void) {
    MapFigure_Term();
}

void StoryField_Update(void) {
    StoryWindows *windows;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    MapFigure_Update();
    windows = &gStory.windows;
    if (windows->isOff) {
        StoryWindows_Close(windows);
    } else {
        if (!windows->isOpen) {
            MapInfo_Open();
            windows->isOpen = 1;
        }
        if (!windows->isMapOpen) {
            windows->isMapOpen = 1;
        }
        windows->help = Side_GetMapPoint();
        if (windows->help != windows->oldHelp) {
            if (windows->help == NO_POINT) {
                if (windows->isHelpOpen == 1) {
                    MapInfo_HideHelp();
                    windows->isHelpOpen = 0;
                }
            } else if (!windows->isHelpOpen) {
                MapInfo_ShowHelp(0);
                windows->isHelpOpen = 1;
            }
            windows->oldHelp = windows->help;
        }
        windows->point = Side_FindMapPoint();
        if (windows->point != windows->oldPoint) {
            if (windows->point == NO_POINT) {
                if (windows->isPointOpen == 1) {
                    MapInfo_ClosePoint();
                    windows->isPointOpen = 0;
                }
            } else if (!windows->isPointOpen) {
                MapInfo_OpenPoint(windows->point, 0);
                windows->isPointOpen = 1;
            } else {
                MapInfo_OpenPoint(windows->point, 0);
            }
            windows->oldPoint = windows->point;
        }
    }
}

s32 StoryField_IsOver(void) {
    StoryRun *run = &gStory.run;
    StoryScene *scene = &gStory.scene;
    StoryWindows *windows = &gStory.windows;
    s32 file;

    switch (run->step) {
        case STORY_STEP_RUN:
            if (StoryMenu_Update()) {
                Curtain_Start(0, 0, 1.0f);
                run->step = STORY_STEP_FADE;
            } else if (run->flags & STORY_RUN_ENEMY) {
                if (Side_IsEnemyTouched()) {
                    windows->isOff = 1;
                    run->isPointChosen = 1;
                    Story_SetFile(scene->nextFile);
                    run->point = -1;
                    Curtain_Start(0, 0, 1.0f);
                    run->step = STORY_STEP_FADE;
                }
            } else if (Side_IsFigureLeaving()) {
                windows->isOff = 1;
                run->lastPoint = run->point = Side_GetMapPoint();
                file = StoryPoint_GetFile(run->point);
                run->isPointChosen = 1;
                Story_SetFile(file);
                Curtain_Start(0, 0, 1.0f);
                run->step = STORY_STEP_FADE;
            }
            break;
        case STORY_STEP_FADE:
            if (Curtain_IsDone(0)) {
                run->step = STORY_STEP_OVER;
            }
            break;
        case STORY_STEP_OVER:
            return 1;
    }
    return 0;
}

void StoryField_Draw(void) {
    StoryWindows_Update();
    StoryWindows_Draw();
}

void StoryField_Free(void) {
    StoryRun *run = &gStory.run;

    if (run->isPointChosen) {
        if (StoryScene_GetKind(run->file) != STORY_SCENE_3) {
            CharaModel_FreeAll();
            ModelLoad_FreeAll();
        }
    } else {
        CharaModel_FreeAll();
        ModelLoad_FreeAll();
    }
    run->isPointChosen = 0;
}
