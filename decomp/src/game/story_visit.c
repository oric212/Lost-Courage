#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_pose.h"
#include "game/story.h"
#include "gfx/stage.h"
#include "screen/map_info.h"
#include "sys/adx.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"

/* Two kinds of scenes of the story: one that only runs its script, and a place where the player walks around and talks. */

#define FILE_9B4 0x9B4 /* two places with a name of their own */
#define FILE_9B5 0x9B5

#define VISIT_MODELS 12
#define VISIT_FIRST 3 /* the first model that the player can talk to */

#define NO_PART -1000

void SceneModel_SetPos(s32 id, f32 *pos);
void SceneModel_SetAngle(s32 id, f32 *angle);
void SceneModel_Play(s32 id, s32 motion, s32 mode);
void SceneCam_SetFixed(f32 *pos, f32 *angle);
void StageFile_GetView(s32 idx, f32 *pos, f32 *angle);
f32 Stage_GetAngle(f32 x0, f32 z0, f32 x1, f32 z1);
void ModelLoad_FreeDesc(s32 idx);
void ModelLoad_FreeFrom(s32 idx);
void ModelLoad_FreeAll(void);
s32 Shop_Run(void);
s32 Side_IsFigureLeaving(void);
s32 Side_CanFigureTalk(void);
s32 Side_GetFacedMask(void);
s32 Side_GetTouchedMask(void);
s32 Curtain_IsDone(s32 a);
void Curtain_Start(s32 a, s32 b, f32 c);
s32 Gsc_IsRunning(void *thread);
void *Gsc_Start(void *script, s32 part);
void Demo_PlayBgm(void);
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
}

void StoryEvent_Begin(void) {
    gStory.run.step = STORY_STEP_RUN;
}

void StoryEvent_Update(void) {
    StoryWindows *windows;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    windows = &gStory.windows;
    if (windows->isOff) {
        StoryWindows_Close(windows);
    }
}

s32 StoryEvent_IsOver(void) {
    StoryRun *run = &gStory.run;

    switch (run->step) {
        case STORY_STEP_RUN:
            if (StoryMenu_Update()) {
                Curtain_Start(0, 0, 1.0f);
                run->step = STORY_STEP_FADE;
            } else {
                if (!Gsc_IsRunning(run->thread)) {
                    return 1;
                }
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

/* Turns the first one towards the second. Nothing calls it. */
void StoryVisit_TurnTo(PoseChara *chara, PoseChara *other) {
    PoseCoord *coord = &chara->coord;
    VuVec angle;
    PoseCoord *otherCoord;

    memset(angle, 0, sizeof(angle));
    angle[3] = 1.0f;
    otherCoord = &other->coord;
    angle[1] = Stage_GetAngle(coord->pos[0], coord->pos[2], otherCoord->pos[0], otherCoord->pos[2]);
    coord->angle[0] = angle[0];
    coord->angle[1] = angle[1];
    coord->angle[2] = angle[2];
    CharaPose_MakeMatrix(chara);
}

/* The number of the last model that is shown, counted from the first one to talk to. */
s32 StoryVisit_CountCharas(void) {
    s32 i;
    s32 num;

    for (i = VISIT_FIRST, num = 0; i < VISIT_MODELS; i++) {
        CharaModel *model = &gCharaModels->model[i];

        if (model->isUsed && (model->draw.flags & 2)) {
            num = i - VISIT_FIRST + 1;
        }
    }
    return num;
}

s32 StoryVisit_IsShown(s32 idx) {
    CharaModel *model = &gCharaModels->model[idx];


    if (!model->isUsed) {
        return 0;
    }
    if (model->draw.flags & 2) {
        return 1;
    }
    return 0;
}

/* Starts a part of the script when the player talks to somebody, or comes near. 1: one is running. */
s32 StoryVisit_CheckTalk(void) {
    StoryRun *run = &gStory.run;
    StoryWindows *windows = &gStory.windows;
    s32 num = StoryVisit_CountCharas();
    s32 near = Side_GetFacedMask();
    s32 touched = Side_GetTouchedMask();
    s32 i;

    if (run->thread != NULL) {
        return 1;
    }
    if (Side_CanFigureTalk()) {
        for (i = 0; i < num; i++) {
            if (!StoryVisit_IsShown(i + VISIT_FIRST)) {
                continue;
            }
            gBattle->flags |= 0x200;
            if (i == 0) {
                s32 bit = 1 << i;

                if (near & bit) {
                    if (!windows->isHelpOpen) {
                        MapInfo_ShowHelp(1);
                        windows->isHelpOpen = 1;
                    }
                    if (gPad[0].pressed & PAD_CROSS) {
                        run->thread = Gsc_Start(run->script, StoryVisit_GetPart(VISIT_FIRST));
                        return 1;
                    }
                } else if (windows->isHelpOpen == 1) {
                    MapInfo_HideHelp();
                    windows->isHelpOpen = 0;
                }
            } else {
                s32 bit = 1 << i;

                if (touched & bit) {
                    s32 part = StoryVisit_GetPart(i + VISIT_FIRST);

                    if (part != NO_PART) {
                        run->thread = Gsc_Start(run->script, part);
                        gCharaModels->model[0].draw.flags |= 0x200;
                        return 1;
                    }
                }
            }
        }
    }
    gBattle->flags &= ~0x200;
    return 0;
}

void StoryVisit_Begin(void) {
    StoryRun *run = &gStory.run;
    s32 i;

    run->step = STORY_STEP_RUN;
    run->thread = NULL;
    for (i = 0; i < 3; i++) {
        CharaModel *model = &gCharaModels->model[i];

        if (i == 0) {
            VuVec pos;
            VuVec angle;

            StageFile_GetView(13, pos, angle);
            SceneModel_SetPos(0, pos);
            SceneModel_SetAngle(0, angle);
        } else {
            model->draw.flags &= ~2;
        }
    }
    {
        VuVec pos = {-32.607f, -18.819f, -67.252f, 1.0f};
        VuVec angle = {-0.04225442f, 0.08487536f, 0.0f, 1.0f};

        SceneCam_SetFixed(pos, angle);
    }
    SceneModel_Play(0, 0x1D, 1);
    MapFigure_Init(1);
    for (i = 0; i < 10; i++) {
        CharaModel *model = &gCharaModels->model[i];

        if (model->isUsed && (model->draw.flags & 2)) {
            model->unk14 = 1;
        }
    }
}

void StoryVisit_End(void) {
    MapFigure_Term();
}

void StoryVisit_Update(void) {
    StoryRun *run = &gStory.run;
    StoryWindows *windows = &gStory.windows;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    StoryVisit_CheckTalk();
    MapFigure_Update();
    if (windows->isOff) {
        StoryWindows_Close(windows);
    } else {
        if (!windows->isOpen) {
            MapInfo_Open();
            MapInfo_ShowMapButton();
            windows->isOpen = 1;
        }
        if (!windows->isPointOpen) {
            s32 file = Stage_GetFileId();
            s32 icon = 1;

            if (run->isNamek == 1) {
                icon = 2;
            }
            switch (file) {
                case FILE_9B4:
                    MapInfo_OpenPoint(0x17, 1);
                    break;
                case FILE_9B5:
                    MapInfo_OpenPoint(0x18, 1);
                    break;
                default:
                    MapInfo_OpenPoint(run->lastPoint, icon);
                    break;
            }
            windows->isPointOpen = 1;
        }
    }
}

void StoryVisit_Draw(void) {
}

s32 StoryVisit_IsOver(void) {
    StoryRun *run = &gStory.run;
    StoryScene *scene = &gStory.scene;
    StoryWindows *windows = &gStory.windows;

    switch (run->step) {
        case STORY_STEP_RUN:
            if (StoryMenu_Update()) {
                Curtain_Start(0, 0, 1.0f);
                run->step = STORY_STEP_FADE;
            } else if (Side_IsFigureLeaving()) {
                scene->next = 4;
                scene->nextFile = run->nextFile;
                windows->isOff = 1;
                Curtain_Start(0, 0, 1.0f);
                run->step = STORY_STEP_FADE;
            } else if (run->thread != NULL) {
                if (scene->next == 5) {
                    if (Gsc_IsRunning(run->thread)) {
                        return 0;
                    }
                    Curtain_Start(0, 0, 1.0f);
                    run->step = STORY_STEP_FADE;
                } else if (scene->next == 7) {
                    if (Gsc_IsRunning(run->thread)) {
                        return 0;
                    }
                    run->thread = NULL;
                    Bgm_Play(0x3E2C);
                    StageSound_Stop();
                    func_00298158(1);
                    Shop_Run();
                    StageSound_Restart();
                    func_00298158(0);
                    Curtain_Start(0, 1, 1.0f);
                    Demo_PlayBgm();
                    return 0;
                } else {
                    if (Gsc_IsRunning(run->thread)) {
                        return 0;
                    }
                    run->thread = NULL;
                }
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

void StoryVisit_Free(void) {
    s32 i;

    StoryScene *scene = &gStory.scene;

    if (scene->next == 4) {
        StoryWork *story;

        for (i = VISIT_FIRST; i < VISIT_MODELS; i++) {
            CharaModel *model = &gCharaModels->model[i];

            if (model->isUsed) {
                CharaModel_Free(model, 0);
                ModelLoad_FreeDesc(i);
            }
        }
        ModelLoad_FreeFrom(VISIT_FIRST);
        gStory.run.flags |= STORY_RUN_100;
    } else {
        CharaModel_FreeAll();
        ModelLoad_FreeAll();
    }
}
