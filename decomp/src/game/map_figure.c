#include "common.h"
#include "battle/battle_work.h"
#include "battle/cam_anim.h"
#include "battle/focus_lines.h"
#include "game/game_work.h"
#include "game/map_figure.h"
#include "game/story.h"
#include "gfx/stage.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"

/* MapFigure.state */
#define FIGURE_START 0
#define FIGURE_STAND 1
#define FIGURE_FLY 2
#define FIGURE_DASH 3
#define FIGURE_RISE 4
#define FIGURE_SINK 5
#define FIGURE_SEARCH 6 /* turns to the place below or to the enemy */
#define FIGURE_LAND 7
#define FIGURE_APPEAR 8
#define FIGURE_IDLE 9 /* this one and the next ones: in a place, on the ground */
#define FIGURE_WALK 10
#define FIGURE_RUN 11
#define FIGURE_LEAVE 12

#define NO_STATE -1

/* Numbers of the motions, loaded for scenes. */
#define MOTION_IDLE 0
#define MOTION_WALK 0x16
#define MOTION_STAND 0x17
#define MOTION_FLY_START 0x18
#define MOTION_FLY 0x19
#define MOTION_FLY_END 0x1A
#define MOTION_LEAVE 0x1B
#define MOTION_APPEAR 0x1D
#define MOTION_DASH_START 0x1E
#define MOTION_DASH 0x1F
#define MOTION_DASH_END 0x20
#define MOTION_SEARCH 0x21
#define MOTION_RISE 0x23
#define MOTION_SINK 0x24
#define MOTION_ONE_DASH 0x25 /* of those that only have two */
#define MOTION_ONE 0x26

#define CHARA_2E 0x2E
#define CHARA_58 0x58
#define CHARA_71 0x71

#define FIGURE_FIGHT_FLAG 0x2000000000 /* BattleWork.flags (guess): over the map, not in a place */

#define MAP_HALF 3500.0f
#define MAP_SIZE 7000.0f

#define MODEL_NUM 12
#define MODEL_FIRST 3 /* the first one that is no figure */

#define POINT_NUM 32

typedef struct {
    void (*begin)(MapFigure *figure);
    void (*update)(MapFigure *figure);
    s32 (*next)(MapFigure *figure); /* the state that follows, or NO_STATE */
    void (*end)(MapFigure *figure, s32 next);
} FigureState; /* 0x10 */

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

PoseNode *CharaModel_GetNode(PoseChara *chara, s32 id);
void CharaMotion_SetLoaded(PoseChara *chara, s32 id);
void CharaMotion_StartBlend(PoseChara *chara, f32 time);
void CharaMotion_UpdateMarks(PoseChara *chara);
s32 CharaMotion_HasMark(PoseChara *chara, u64 mark);
void CharaPose_KeepRest(PoseChara *chara, u8 isRelative);
void CharaPose_Update(PoseChara *chara);
void CharaPose_MakeNodes(PoseChara *chara);
void CharaPose_MakeDrawBox(PoseChara *chara);
void CharaSway_SetMove(PoseChara *chara, f32 *move);
void CharaSway_Update(PoseChara *chara);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
f32 Side_GetHeight(s32 side);
s32 DashAura_Command(s32 side, s32 command);
s32 Aura_Command(s32 side, s32 command);
void SideSwarm_Start(s32 side);
void SideSwarm_Stop(s32 side);
void BodyRing_Start(s32 side);
void DashBlur_SetDir(s32 side, f32 *dir, u8 isInView);
void DashBlur_SetColorMiddle(s32 idx, s32 r, s32 g, s32 b, u8 alpha);
void DashBlur_SetColorRing(s32 idx, s32 r, s32 g, s32 b, u8 alpha);
void DashBlur_SetColorEdge(s32 idx, s32 r, s32 g, s32 b, u8 alpha);
void *Mem_Alloc(s32 size);
void Mem_Free(void *ptr);
f32 Vec_Length(f32 *v);
void Quat_ToEuler(f32 *angle, f32 *quat);
f32 asinf(f32 x);
f32 fabsf(f32 x);
void Voice_Play(s32 id, s32 volume);
void sceVu0RotMatrixX(VuMtx out, VuMtx in, f32 angle);

s32 Figure_HasOneMotion(MapFigure *figure);
s32 FigureStart_Next(MapFigure *figure);
void FigureStart_End(MapFigure *figure, s32 next);
void FigureStand_Begin(MapFigure *figure);
void FigureStand_Update(MapFigure *figure);
s32 FigureStand_Next(MapFigure *figure);
void FigureStand_End(MapFigure *figure, s32 next);
void FigureFly_Begin(MapFigure *figure);
void FigureFly_Update(MapFigure *figure);
s32 FigureFly_Next(MapFigure *figure);
void FigureFly_End(MapFigure *figure, s32 next);
void FigureDash_Begin(MapFigure *figure);
void FigureDash_Update(MapFigure *figure);
s32 FigureDash_Next(MapFigure *figure);
void FigureDash_End(MapFigure *figure, s32 next);
void FigureRise_Begin(MapFigure *figure);
void FigureRise_Update(MapFigure *figure);
s32 FigureRise_Next(MapFigure *figure);
void FigureRise_End(MapFigure *figure, s32 next);
void FigureSink_Begin(MapFigure *figure);
void FigureSink_Update(MapFigure *figure);
s32 FigureSink_Next(MapFigure *figure);
void FigureSink_End(MapFigure *figure, s32 next);
void FigureSearch_Begin(MapFigure *figure);
void FigureSearch_Update(MapFigure *figure);
s32 FigureSearch_Next(MapFigure *figure);
void FigureSearch_End(MapFigure *figure, s32 next);
void FigureLand_Begin(MapFigure *figure);
void FigureLand_Update(MapFigure *figure);
s32 FigureLand_Next(MapFigure *figure);
void FigureLand_End(MapFigure *figure, s32 next);
void FigureAppear_Begin(MapFigure *figure);
void FigureAppear_Update(MapFigure *figure);
s32 FigureAppear_Next(MapFigure *figure);
void FigureAppear_End(MapFigure *figure, s32 next);
void FigureIdle_Begin(MapFigure *figure);
void FigureIdle_Update(MapFigure *figure);
s32 FigureIdle_Next(MapFigure *figure);
void FigureIdle_End(MapFigure *figure, s32 next);
void FigureWalk_Begin(MapFigure *figure);
void FigureWalk_Update(MapFigure *figure);
s32 FigureWalk_Next(MapFigure *figure);
void FigureWalk_End(MapFigure *figure, s32 next);
void FigureRun_Begin(MapFigure *figure);
void FigureRun_Update(MapFigure *figure);
s32 FigureRun_Next(MapFigure *figure);
void FigureRun_End(MapFigure *figure, s32 next);
void FigureLeave_Begin(MapFigure *figure);
void FigureLeave_Update(MapFigure *figure);
s32 FigureLeave_Next(MapFigure *figure);
void FigureLeave_End(MapFigure *figure, s32 next);
void Figure_UpdateState(MapFigure *figure);
s32 Figure_GetMotion(MapFigure *figure);
void Figure_SetMotionSpeed(MapFigure *figure, f32 speed);
void Figure_SetMotion(MapFigure *figure, s32 motion);
s32 Figure_PlayMotion(MapFigure *figure);
u8 Figure_PlayMotionThen(MapFigure *figure, s32 next);
void Figure_LoopMotion(MapFigure *figure);
void Figure_StartBlend(MapFigure *figure, f32 time);
void Figure_SetCamRate(MapFigure *figure, f32 rate);
void Figure_KeepCamBehind(MapFigure *figure, f32 *pos, f32 *angle);
void Figure_TurnCam(MapFigure *figure, s32 kind);
void Figure_UpdateCam(MapFigure *figure);
void Figure_UseCam(MapFigure *figure);
void Figure_AddFx(MapFigure *figure, s32 bits);
void Figure_UpdateFx(MapFigure *figure);
void Figure_ReadPad(MapFigure *figure);
void Figure_Follow(MapFigure *figure);
void Figure_ControlEnemy(MapFigure *figure);
s32 Figure_IsPressed(MapFigure *figure, s32 bits);
s32 Figure_IsHeld(MapFigure *figure, s32 bits);
void Figure_ReadModel(MapFigure *figure);
void Figure_SetModel(MapFigure *figure);
void Figure_Turn(MapFigure *figure, s32 kind, f32 rate);
void Figure_Move(MapFigure *figure, f32 speed, f32 step);
void Figure_MoveY(MapFigure *figure, f32 speed, f32 step);
void Figure_Sway(MapFigure *figure, s32 kind);
void Figure_WrapPos(MapFigure *figure);
void Figure_LimitPos(MapFigure *figure);
void Figure_PushFigures(MapFigure *figure);
void Figure_PushCharas(MapFigure *figure);
void Figure_GetVolume(f32 *pos, s32 *volume, s32 *pan);
void Figure_AddSound(MapFigure *figure, s32 bits);
void Figure_PlaySounds(MapFigure *figure);
void Figure_FacePoint(MapFigure *figure);
void Figure_FaceEnemy(MapFigure *figure);
void Figure_GetPointPos(f32 *pos);
void MapFigure_CheckEnemy(void);

MapFigures *gMapFigures = NULL;

FigureState gFigureStates[] = {
    { NULL, NULL, FigureStart_Next, FigureStart_End },
    { FigureStand_Begin, FigureStand_Update, FigureStand_Next, FigureStand_End },
    { FigureFly_Begin, FigureFly_Update, FigureFly_Next, FigureFly_End },
    { FigureDash_Begin, FigureDash_Update, FigureDash_Next, FigureDash_End },
    { FigureRise_Begin, FigureRise_Update, FigureRise_Next, FigureRise_End },
    { FigureSink_Begin, FigureSink_Update, FigureSink_Next, FigureSink_End },
    { FigureSearch_Begin, FigureSearch_Update, FigureSearch_Next, FigureSearch_End },
    { FigureLand_Begin, FigureLand_Update, FigureLand_Next, FigureLand_End },
    { FigureAppear_Begin, FigureAppear_Update, FigureAppear_Next, FigureAppear_End },
    { FigureIdle_Begin, FigureIdle_Update, FigureIdle_Next, FigureIdle_End },
    { FigureWalk_Begin, FigureWalk_Update, FigureWalk_Next, FigureWalk_End },
    { FigureRun_Begin, FigureRun_Update, FigureRun_Next, FigureRun_End },
    { FigureLeave_Begin, FigureLeave_Update, FigureLeave_Next, FigureLeave_End },
};

#define WRAP_ANGLE(angle) \
    if ((angle) < -FIGURE_PI) { \
        (angle) += FIGURE_TWO_PI; \
    } \
    if ((angle) > FIGURE_PI) { \
        (angle) -= FIGURE_TWO_PI; \
    }

/* The map goes on at its other side. */
static inline void Figure_WrapDiff(f32 *diff, f32 half) {
    if (diff[0] < -half) {
        diff[0] += MAP_SIZE;
    }
    if (diff[0] > half) {
        diff[0] -= MAP_SIZE;
    }
    if (diff[2] < -half) {
        diff[2] += MAP_SIZE;
    }
    if (diff[2] > half) {
        diff[2] -= MAP_SIZE;
    }
}

static inline MapFigure *MapFigure_FindEnemy(void) {
    MapFigure *enemy = NULL;
    s32 i;

    for (i = 0;; i++) {
        if (i >= gMapFigures->num) {
            break;
        }
        if (MapFigure_Get(i)->kind == FIGURE_ENEMY) {
            enemy = MapFigure_Get(i);
            break;
        }
    }
    return enemy;
}

void MapFigure_ResetAll(void) {
    s32 i;

    if (gMapFigures == NULL) {
        return;
    }
    if (gMapFigures->num <= 0 || gMapFigures->list == NULL) {
        return;
    }
    memset(gMapFigures->list, 0, gMapFigures->num * sizeof(MapFigure));
    for (i = 0; i < gMapFigures->num; i++) {
        MapFigure *figure = MapFigure_Get(i);

        figure->idx = i;
        figure->kind = i;
        figure->player = -1;
        figure->model = (PoseChara *)&gCharaModels->model[i];
        figure->side = figure->model->view;
        figure->isUsed = figure->model->isUsed != 0;
        figure->point = -1;
        figure->scale = 1.0f;
        figure->speedRate = 1.0f;
        figure->cam.isReset = 1;
        figure->cam.pitch = 0.3f;
    }
    MapFigure_Get(0)->player = 0;
    if (gStory.run.flags & STORY_RUN_ENEMY) {
        if (gMapFigures->num >= 2) {
            MapFigure_Get(gMapFigures->num - 2)->kind = FIGURE_ENEMY;
        }
    }
}

void MapFigure_Init(s32 num) {
    if (gMapFigures == NULL && num > 0) {
        gMapFigures = Mem_Alloc(sizeof(MapFigures));
        memset(gMapFigures, 0, sizeof(MapFigures));
        gMapFigures->num = num;
        gMapFigures->list = Mem_Alloc(num * sizeof(MapFigure));
        memset(gMapFigures->list, 0, num * sizeof(MapFigure));
        MapFigure_ResetAll();
    }
}

void MapFigure_Term(void) {
    if (gMapFigures != NULL) {
        Mem_Free(gMapFigures->list);
        Mem_Free(gMapFigures);
        gMapFigures = NULL;
    }
}

void MapFigure_Update(void) {
    s32 i;

    if (gMapFigures == NULL || gMapFigures->list == NULL || gMapFigures->num <= 0) {
        return;
    }
    gMapFigures->isLeaving = 0;
    for (i = 0; i < gMapFigures->num; i++) {
        MapFigure *figure = MapFigure_Get(i);

        if (!figure->isUsed) {
            continue;
        }
        Figure_ReadModel(figure);
        figure->isNew = 0;
        sceVu0CopyVector(figure->oldPos, figure->pos);
        figure->scale = 1.0f;
        figure->oldFx = figure->fx;
        figure->figureMask = 0;
        figure->fx = 0;
        figure->sounds = 0;
        figure->voices = 0;
        figure->model->motion.speed = 2.0f;
        figure->cam.isFixed = 0;
        figure->canTalk = 0;
        Figure_Follow(figure);
        Figure_ControlEnemy(figure);
        Figure_ReadPad(figure);
        Figure_UpdateState(figure);
        if (gBattle->flags & FIGURE_FIGHT_FLAG) {
            Figure_WrapPos(figure);
            Figure_PushFigures(figure);
        } else {
            Figure_LimitPos(figure);
            Figure_PushCharas(figure);
        }
        Figure_SetModel(figure);
        sceVu0SubVector(figure->move, figure->pos, figure->oldPos);
        CharaPose_KeepRest(figure->model, 0);
        CharaPose_Update(figure->model);
        CharaMotion_UpdateMarks(figure->model);
        CharaPose_MakeNodes(figure->model);
        CharaSway_SetMove(figure->model, figure->move);
        CharaSway_Update(figure->model);
        CharaPose_MakeNodes(figure->model);
        CharaPose_MakeDrawBox(figure->model);
        Figure_ReadModel(figure);
        sceVu0SubVector(figure->modelMove, figure->pos, figure->oldPos);
        Figure_UpdateCam(figure);
    }
    if (!Story_IsCamFree()) {
        Figure_UseCam(MapFigure_Get(0));
    }
    for (i = 0; i < gMapFigures->num; i++) {
        MapFigure *figure = MapFigure_Get(i);

        if (figure->isUsed) {
            Figure_UpdateFx(figure);
            Figure_PlaySounds(figure);
            MapFigure_PlayVoices(figure);
        }
    }
    MapFigure_CheckEnemy();
}

s32 MapFigure_HasModel(PoseChara *model) {
    s32 i;

    if (gMapFigures == NULL) {
        return 0;
    }
    if (gMapFigures->list == NULL) {
        return 0;
    }
    for (i = 0; i < gMapFigures->num; i++) {
        if (MapFigure_Get(i)->model == model) {
            return 1;
        }
    }
    return 0;
}

s32 MapFigure_GetState(MapFigure *figure) {
    return figure->state;
}

s32 MapFigure_GetStateTime(MapFigure *figure) {
    return figure->stateTime;
}

/* These two characters have one motion for all that is done in the air. */
s32 Figure_HasOneMotion(MapFigure *figure) {
    if (figure->model->chara == CHARA_58 || figure->model->chara == CHARA_71) {
        return 1;
    }
    return 0;
}

s32 FigureStart_Next(MapFigure *figure) {
    return (gBattle->flags & FIGURE_FIGHT_FLAG) ? FIGURE_STAND : FIGURE_APPEAR;
}

void FigureStart_End(MapFigure *figure, s32 next) {
    Figure_StartBlend(figure, 0.0f);
    figure->yaw = figure->model->coord.angle[1];
}

void FigureStand_Begin(MapFigure *figure) {
    if (Figure_HasOneMotion(figure)) {
        Figure_SetMotion(figure, MOTION_ONE);
    } else {
        Figure_SetMotion(figure, MOTION_STAND);
    }
}

void FigureStand_Update(MapFigure *figure) {
    switch (Figure_GetMotion(figure)) {
        case MOTION_STAND:
            Figure_LoopMotion(figure);
            break;
        case MOTION_ONE:
            Figure_LoopMotion(figure);
            break;
    }
    Figure_Turn(figure, 0, FIGURE_PI);
    if (figure->kind == FIGURE_FOLLOWER_A || figure->kind == FIGURE_FOLLOWER_B) {
        Figure_Move(figure, 0.0f, 3.0864194f);
    } else {
        Figure_Move(figure, 0.0f, 1.5432097f);
    }
    Figure_MoveY(figure, 0.0f, 0.9259259f);
    Figure_Sway(figure, 0);
    Figure_TurnCam(figure, 0);
    Figure_AddFx(figure, FIGURE_FX_SWARM);
    figure->point = MapFigure_FindPoint(figure);
}

s32 FigureStand_Next(MapFigure *figure) {
    if (Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
        Figure_StartBlend(figure, 0.3f);
        return FIGURE_FLY;
    }
    if (Figure_IsPressed(figure, PAD_L1)) {
        Figure_StartBlend(figure, 0.3f);
        return FIGURE_SEARCH;
    }
    if (Figure_IsHeld(figure, PAD_L2)) {
        Figure_StartBlend(figure, 0.3f);
        return FIGURE_DASH;
    }
    if (Figure_IsHeld(figure, PAD_R1)) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_RISE;
    }
    if (Figure_IsHeld(figure, PAD_R2)) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_SINK;
    }
    if (Figure_IsPressed(figure, PAD_CROSS)) {
        if (MapFigure_GetPoint() >= 0) {
            Figure_StartBlend(figure, 0.2f);
            return FIGURE_LAND;
        }
    }
    return NO_STATE;
}

void FigureStand_End(MapFigure *figure, s32 next) {
}

void FigureFly_Begin(MapFigure *figure) {
    if (Figure_HasOneMotion(figure)) {
        Figure_SetMotion(figure, MOTION_ONE);
    } else {
        Figure_SetMotion(figure, MOTION_FLY_START);
    }
}

/* The same but for one delay slot: Sony's assembler leaves a constant loaded behind a filled slot in front of `b`, as it does
   in front of `jal` (LOAD_CALL in scripts/sony_as.py). With `b` added to that rule it matches. */
void FigureFly_Update(MapFigure *figure) {
    f32 speed = 0.0f;

    switch (Figure_GetMotion(figure)) {
        case MOTION_FLY_START:
            Figure_PlayMotionThen(figure, MOTION_FLY);
            speed = 2.7777775f;
            break;
        case MOTION_FLY:
            speed = 2.7777775f;
            Figure_LoopMotion(figure);
            if (!Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
                Figure_SetMotion(figure, MOTION_FLY_END);
            }
            break;
        case MOTION_FLY_END:
            if (Figure_PlayMotion(figure)) {
                figure->isOver = 1;
            }
            break;
        case MOTION_ONE:
            speed = 2.7777775f;
            Figure_LoopMotion(figure);
            if (!Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
                figure->isOver = 1;
            }
            break;
    }
    Figure_Turn(figure, 1, FIGURE_PI);
    Figure_Move(figure, speed, 1.5432097f);
    Figure_MoveY(figure, 0.0f, 0.9259259f);
    Figure_Sway(figure, 0);
    Figure_TurnCam(figure, 0);
    Figure_SetCamRate(figure, 0.2f);
    Figure_AddFx(figure, FIGURE_FX_SWARM);
    figure->point = MapFigure_FindPoint(figure);
}

s32 FigureFly_Next(MapFigure *figure) {
    if (figure->isOver) {
        Figure_StartBlend(figure, 0.3f);
        return FIGURE_STAND;
    }
    if (Figure_IsPressed(figure, PAD_L1)) {
        Figure_StartBlend(figure, 0.3f);
        return FIGURE_SEARCH;
    }
    if (Figure_IsHeld(figure, PAD_L2)) {
        Figure_StartBlend(figure, 0.3f);
        return FIGURE_DASH;
    }
    if (Figure_IsHeld(figure, PAD_R1)) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_RISE;
    }
    if (Figure_IsHeld(figure, PAD_R2)) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_SINK;
    }
    if (Figure_IsPressed(figure, PAD_CROSS)) {
        if (MapFigure_GetPoint() >= 0) {
            Figure_StartBlend(figure, 0.2f);
            return FIGURE_LAND;
        }
    }
    return NO_STATE;
}

void FigureFly_End(MapFigure *figure, s32 next) {
}

void FigureDash_Begin(MapFigure *figure) {
    Figure_SetMotion(figure, MOTION_DASH_START);
    MapFigure_AddVoice(figure, 1);
}

void FigureDash_Update(MapFigure *figure) {
    s32 isMoving = 0;
    s32 motion;

    switch (Figure_GetMotion(figure)) {
        case MOTION_DASH_START:
            motion = MOTION_DASH;
            if (Figure_HasOneMotion(figure)) {
                motion = MOTION_ONE_DASH;
            }
            if (figure->kind != FIGURE_PLAYER) {
                Figure_SetMotionSpeed(figure, 4.0f);
            }
            if (Figure_PlayMotionThen(figure, motion)) {
                Figure_StartBlend(figure, 0.3f);
                Figure_SetCamRate(figure, 0.2f);
                Figure_AddSound(figure, 1);
            }
            break;
        case MOTION_DASH:
            Figure_LoopMotion(figure);
            isMoving = 1;
            Figure_AddFx(figure, FIGURE_FX_DASH);
            if (!Figure_IsHeld(figure, PAD_L2)) {
                Figure_SetMotion(figure, MOTION_DASH_END);
            }
            break;
        case MOTION_DASH_END:
            if (Figure_PlayMotion(figure)) {
                figure->isOver = 1;
                figure->speed *= 0.5f;
            }
            break;
        case MOTION_ONE_DASH:
            Figure_LoopMotion(figure);
            isMoving = 1;
            Figure_AddFx(figure, FIGURE_FX_DASH);
            if (!Figure_IsHeld(figure, PAD_L2)) {
                figure->isOver = 1;
                figure->speed *= 0.5f;
            }
            break;
    }
    if (isMoving) {
        if (figure->kind == FIGURE_FOLLOWER_A || figure->kind == FIGURE_FOLLOWER_B) {
            Figure_Turn(figure, 1, FIGURE_PI);
        } else {
            Figure_Turn(figure, 2, 0.062831842f);
        }
        Figure_Move(figure, 18.518517f, 308.64194f);
        if (Figure_IsHeld(figure, PAD_R1)) {
            Figure_MoveY(figure, -4.6296292f, 0.9259259f);
        } else if (Figure_IsHeld(figure, PAD_R2)) {
            Figure_MoveY(figure, 4.6296292f, 0.9259259f);
        } else {
            Figure_MoveY(figure, 0.0f, 0.9259259f);
        }
    } else {
        Figure_Turn(figure, 0, FIGURE_PI);
        Figure_Move(figure, 0.0f, 1.5432097f);
        Figure_MoveY(figure, 0.0f, 0.9259259f);
    }
    Figure_Sway(figure, 1);
    Figure_TurnCam(figure, 1);
    Figure_AddFx(figure, FIGURE_FX_SWARM);
    figure->point = MapFigure_FindPoint(figure);
}

s32 FigureDash_Next(MapFigure *figure) {
    if (figure->isOver || gMapFigures->isEnemyTouched) {
        Figure_StartBlend(figure, 0.3f);
        return FIGURE_STAND;
    }
    return NO_STATE;
}

void FigureDash_End(MapFigure *figure, s32 next) {
}

void FigureRise_Begin(MapFigure *figure) {
    if (Figure_HasOneMotion(figure)) {
        Figure_SetMotion(figure, MOTION_ONE);
        Figure_AddSound(figure, 4);
    } else {
        Figure_SetMotion(figure, MOTION_RISE);
        Figure_AddSound(figure, 2);
    }
}

void FigureRise_Update(MapFigure *figure) {
    Figure_LoopMotion(figure);
    Figure_Turn(figure, 1, FIGURE_PI);
    Figure_Move(figure, figure->pad.moveLen * 2.7777775f, 1.5432097f);
    Figure_MoveY(figure, -4.6296292f, 0.9259259f);
    Figure_Sway(figure, 0);
    Figure_TurnCam(figure, 0);
    Figure_AddFx(figure, FIGURE_FX_SWARM);
    figure->point = MapFigure_FindPoint(figure);
}

s32 FigureRise_Next(MapFigure *figure) {
    if (!Figure_IsHeld(figure, PAD_R1)) {
        Figure_StartBlend(figure, 0.2f);
        return Figure_IsHeld(figure, FIGURE_PAD_MOVE) ? FIGURE_FLY : FIGURE_STAND;
    }
    return NO_STATE;
}

void FigureRise_End(MapFigure *figure, s32 next) {
}

void FigureSink_Begin(MapFigure *figure) {
    if (Figure_HasOneMotion(figure)) {
        Figure_SetMotion(figure, MOTION_ONE);
        Figure_AddSound(figure, 4);
    } else {
        Figure_SetMotion(figure, MOTION_SINK);
        Figure_AddSound(figure, 4);
    }
}

void FigureSink_Update(MapFigure *figure) {
    Figure_LoopMotion(figure);
    Figure_Turn(figure, 1, FIGURE_PI);
    Figure_Move(figure, figure->pad.moveLen * 2.7777775f, 1.5432097f);
    Figure_MoveY(figure, 4.6296292f, 0.9259259f);
    Figure_Sway(figure, 0);
    Figure_TurnCam(figure, 0);
    Figure_AddFx(figure, FIGURE_FX_SWARM);
    figure->point = MapFigure_FindPoint(figure);
}

s32 FigureSink_Next(MapFigure *figure) {
    if (!Figure_IsHeld(figure, PAD_R2)) {
        Figure_StartBlend(figure, 0.2f);
        return Figure_IsHeld(figure, FIGURE_PAD_MOVE) ? FIGURE_FLY : FIGURE_STAND;
    }
    return NO_STATE;
}

void FigureSink_End(MapFigure *figure, s32 next) {
}

void FigureSearch_Begin(MapFigure *figure) {
    Figure_SetMotion(figure, MOTION_SEARCH);
}

void FigureSearch_Update(MapFigure *figure) {
    if (Figure_PlayMotion(figure)) {
        figure->isOver = 1;
        if (gStory.run.flags & STORY_RUN_ENEMY) {
            Figure_FaceEnemy(figure);
            MapFigure_AddVoice(figure, 2);
            Figure_AddFx(figure, FIGURE_FX_LINES);
            Figure_AddSound(figure, 0x10);
        } else {
            Figure_FacePoint(figure);
        }
    }
    Figure_Turn(figure, 0, FIGURE_PI);
    Figure_Move(figure, 0.0f, 1.5432097f);
    Figure_MoveY(figure, 0.0f, 0.9259259f);
    Figure_Sway(figure, 0);
    Figure_TurnCam(figure, 0);
    Figure_AddFx(figure, FIGURE_FX_SWARM);
}

s32 FigureSearch_Next(MapFigure *figure) {
    if (figure->isOver) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_STAND;
    }
    return NO_STATE;
}

void FigureSearch_End(MapFigure *figure, s32 next) {
}

void FigureLand_Begin(MapFigure *figure) {
    if (Figure_HasOneMotion(figure)) {
        Figure_SetMotion(figure, MOTION_ONE);
    } else {
        Figure_SetMotion(figure, MOTION_RISE);
    }
    Figure_AddSound(figure, 8);
    Figure_FacePoint(figure);
}

/* First up and out of the picture, then down to the place. */
void FigureLand_Update(MapFigure *figure) {
    VuVec pos;

    Figure_GetPointPos(pos);
    switch (Figure_GetMotion(figure)) {
        case MOTION_RISE:
        case MOTION_ONE:
            Figure_LoopMotion(figure);
            Figure_MoveY(figure, -4.6296292f, 0.9259259f);
            if (figure->stateTime > 8) {
                Figure_SetMotion(figure, MOTION_SINK);
                figure->speedY = 0.0f;
                if (figure->kind == FIGURE_PLAYER) {
                    gMapFigures->isLeaving = 1;
                }
                if (MapFigure_GetPoint() >= 0) {
                    figure->pos[0] = pos[0];
                    figure->pos[1] = pos[1] - 200.0f;
                    figure->pos[2] = pos[2];
                }
            }
            break;
        case MOTION_SINK:
            Figure_LoopMotion(figure);
            if (figure->pos[1] < pos[1]) {
                f32 scale = (pos[1] - figure->pos[1]) / 200.0f;

                if (scale < 0.0f) {
                    scale = 0.0f;
                }
                if (scale > 1.0f) {
                    scale = 1.0f;
                }
                figure->scale = scale;
                Figure_MoveY(figure, 4.6296292f, 0.9259259f);
            } else {
                gMapFigures->isOver = 1;
            }
            break;
    }
    Figure_Turn(figure, 0, FIGURE_PI);
    Figure_Move(figure, 0.0f, 1.5432097f);
    Figure_Sway(figure, 0);
    figure->cam.isFixed = 1;
    Figure_AddFx(figure, FIGURE_FX_SWARM);
}

s32 FigureLand_Next(MapFigure *figure) {
    return NO_STATE;
}

void FigureLand_End(MapFigure *figure, s32 next) {
}

void FigureAppear_Begin(MapFigure *figure) {
    Figure_SetMotion(figure, MOTION_APPEAR);
}

void FigureAppear_Update(MapFigure *figure) {
    if (Figure_PlayMotion(figure)) {
        figure->isOver = 1;
    }
    Figure_Turn(figure, 0, FIGURE_PI);
    Figure_Move(figure, 0.0f, 1.5432097f);
    Figure_MoveY(figure, 0.0f, 0.9259259f);
    Figure_TurnCam(figure, 0);
    Figure_AddFx(figure, FIGURE_FX_SWARM);
}

s32 FigureAppear_Next(MapFigure *figure) {
    if (figure->isOver) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_IDLE;
    }
    return NO_STATE;
}

void FigureAppear_End(MapFigure *figure, s32 next) {
}

void FigureIdle_Begin(MapFigure *figure) {
    Figure_SetMotion(figure, MOTION_IDLE);
}

void FigureIdle_Update(MapFigure *figure) {
    Figure_LoopMotion(figure);
    Figure_Turn(figure, 0, FIGURE_PI);
    Figure_Move(figure, 0.0f, 1.5432097f);
    Figure_MoveY(figure, 0.0f, 0.9259259f);
    Figure_TurnCam(figure, 0);
    figure->canTalk = 1;
}

s32 FigureIdle_Next(MapFigure *figure) {
    if (Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_WALK;
    }
    if (Figure_IsPressed(figure, PAD_R1)) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_LEAVE;
    }
    return NO_STATE;
}

void FigureIdle_End(MapFigure *figure, s32 next) {
}

void FigureWalk_Begin(MapFigure *figure) {
    Figure_SetMotion(figure, MOTION_WALK);
}

void FigureWalk_Update(MapFigure *figure) {
    Figure_LoopMotion(figure);
    Figure_Turn(figure, 1, FIGURE_PI);
    Figure_Move(figure, 0.0f, 1.5432097f);
    Figure_MoveY(figure, 0.0f, 0.9259259f);
    Figure_TurnCam(figure, 0);
    figure->canTalk = 1;
}

s32 FigureWalk_Next(MapFigure *figure) {
    if (!Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_IDLE;
    }
    if (figure->pad.moveLen > 0.95f) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_RUN;
    }
    return NO_STATE;
}

void FigureWalk_End(MapFigure *figure, s32 next) {
}

void FigureRun_Begin(MapFigure *figure) {
    if (Figure_HasOneMotion(figure)) {
        Figure_SetMotion(figure, MOTION_ONE_DASH);
    } else {
        Figure_SetMotion(figure, MOTION_FLY_START);
    }
}

/* The same but for one delay slot: Sony's assembler leaves a constant loaded behind a filled slot in front of `b`, as it does
   in front of `jal` (LOAD_CALL in scripts/sony_as.py). With `b` added to that rule it matches. */
void FigureRun_Update(MapFigure *figure) {
    f32 speed = 0.0f;

    switch (Figure_GetMotion(figure)) {
        case MOTION_FLY_START:
            Figure_PlayMotionThen(figure, MOTION_FLY);
            speed = 1.8518518f;
            break;
        case MOTION_FLY:
            speed = 1.8518518f;
            Figure_LoopMotion(figure);
            if (!Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
                Figure_SetMotion(figure, MOTION_FLY_END);
            }
            break;
        case MOTION_FLY_END:
            if (Figure_PlayMotion(figure)) {
                figure->isOver = 1;
            }
            break;
        case MOTION_ONE_DASH:
            speed = 1.8518518f;
            Figure_LoopMotion(figure);
            if (!Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
                figure->isOver = 1;
            }
            break;
    }
    Figure_Turn(figure, 1, FIGURE_PI);
    Figure_Move(figure, speed, 1.5432097f);
    Figure_MoveY(figure, 0.0f, 0.9259259f);
    Figure_TurnCam(figure, 0);
    figure->canTalk = 1;
}

s32 FigureRun_Next(MapFigure *figure) {
    if (figure->isOver) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_IDLE;
    }
    if (figure->pad.moveLen < 0.9f) {
        Figure_StartBlend(figure, 0.2f);
        return FIGURE_WALK;
    }
    return NO_STATE;
}

void FigureRun_End(MapFigure *figure, s32 next) {
}

void FigureLeave_Begin(MapFigure *figure) {
    if (Figure_HasOneMotion(figure)) {
        Figure_SetMotion(figure, MOTION_ONE);
    } else {
        Figure_SetMotion(figure, MOTION_LEAVE);
    }
    Figure_AddSound(figure, 8);
    gMapFigures->isLeaving = 1;
}

void FigureLeave_Update(MapFigure *figure) {
    if (Figure_PlayMotion(figure)) {
        gMapFigures->isOver = 1;
    }
    Figure_Turn(figure, 0, FIGURE_PI);
    Figure_Move(figure, 0.0f, 1.5432097f);
    if (Figure_HasOneMotion(figure)) {
        Figure_MoveY(figure, -0.9259259f, 0.9259259f);
    } else {
        Figure_MoveY(figure, 0.0f, 0.9259259f);
    }
    Figure_AddFx(figure, FIGURE_FX_SWARM);
    figure->cam.isFixed = 1;
}

s32 FigureLeave_Next(MapFigure *figure) {
    return NO_STATE;
}

void FigureLeave_End(MapFigure *figure, s32 next) {
}

void Figure_UpdateState(MapFigure *figure) {
    s32 next = gFigureStates[MapFigure_GetState(figure)].next(figure);

    if (next != NO_STATE) {
        gFigureStates[MapFigure_GetState(figure)].end(figure, next);
        figure->state = next;
        figure->isOver = 0;
        figure->stateTime = 0;
        gFigureStates[MapFigure_GetState(figure)].begin(figure);
    }
    gFigureStates[MapFigure_GetState(figure)].update(figure);
    figure->stateTime++;
}

s32 Figure_GetMotion(MapFigure *figure) {
    return figure->motion;
}

void Figure_SetMotionSpeed(MapFigure *figure, f32 speed) {
    figure->model->motion.speed = speed;
}

void Figure_SetMotion(MapFigure *figure, s32 motion) {
    CharaMotion_SetLoaded(figure->model, motion);
    figure->motion = motion;
    figure->model->draw.flags &= ~0x20;
    figure->model->draw.flags &= ~0x40;
    figure->isNew = 1;
    figure->isLooped = 0;
}

/* 1: it is over. */
s32 Figure_PlayMotion(MapFigure *figure) {
    CharaMotion *motion = &figure->model->motion;
    s32 isOver = 0;

    figure->isLooped = 0;
    motion->blend -= motion->blendStep;
    if (motion->blend < 0.0f) {
        motion->blend = 0.0f;
    }
    motion->oldTime = motion->time;
    motion->time += motion->speed;
    if (motion->time >= motion->end) {
        motion->time = motion->end;
        isOver = 1;
    }
    return isOver;
}

u8 Figure_PlayMotionThen(MapFigure *figure, s32 next) {
    s32 isOver = Figure_PlayMotion(figure);

    if (isOver) {
        Figure_SetMotion(figure, next);
    }
    return isOver;
}

void Figure_LoopMotion(MapFigure *figure) {
    CharaMotion *motion = &figure->model->motion;

    figure->isLooped = 0;
    motion->blend -= motion->blendStep;
    if (motion->blend < 0.0f) {
        motion->blend = 0.0f;
    }
    motion->oldTime = motion->time;
    motion->time += 2.0f;
    if (motion->time >= motion->end) {
        motion->time = 0.0f;
        figure->isLooped = 1;
    }
}

void Figure_StartBlend(MapFigure *figure, f32 time) {
    CharaMotion_StartBlend(figure->model, time);
}

void Figure_SetCamRate(MapFigure *figure, f32 rate) {
    figure->cam.rate = rate;
}

/* Moves the camera back to the near side of a plane behind the figure. */
void Figure_KeepCamBehind(MapFigure *figure, f32 *pos, f32 *angle) {
    VuVec plane;
    VuVec nodePos;
    VuVec dir;
    VuVec push;
    f32 height;
    f32 dist;

    Side_GetNodePos(figure->idx, nodePos, 0x30);
    height = Side_GetHeight(figure->side) * 0.15f;
    dir[0] = sinf(angle[1]);
    dir[1] = 0.0f;
    dir[2] = cosf(angle[1]);
    dir[3] = 0.0f;
    plane[0] = dir[0];
    plane[1] = dir[1];
    plane[2] = dir[2];
    plane[3] = -sceVu0InnerProduct(dir, nodePos);
    height *= cosf(angle[0]) + 1.0f;
    plane[3] = plane[3] + height + 10.0f;
    dist = sceVu0InnerProduct(plane, pos) + plane[3];
    if (dist > 0.0f) {
        sceVu0ScaleVector(push, plane, dist);
        sceVu0SubVector(pos, pos, push);
        pos[3] = 1.0f;
    }
}

void Figure_TurnCam(MapFigure *figure, s32 kind) {
    if (kind == 0) {
        figure->cam.yaw += figure->pad.rightX * 0.05f;
        WRAP_ANGLE(figure->cam.yaw);
    } else {
        f32 diff = figure->yaw - figure->cam.yaw;

        WRAP_ANGLE(diff);
        diff *= 0.1f;
        figure->cam.yaw += diff;
        WRAP_ANGLE(figure->cam.yaw);
    }
    figure->cam.pitch += figure->pad.rightY * 0.05f;
}

void Figure_UpdateCam(MapFigure *figure) {
    VuVec pos;
    VuVec angle;
    VuVec dir;
    VuVec move;
    VuVec turn;
    FigureCam *cam = &figure->cam;
    f32 height = figure->model->body.unkBC[0];
    f32 step;

    if (cam->isReset) {
        cam->isReset = 0;
        cam->rate = 1.0f;
    }
    if (!cam->isFixed) {
        sceVu0CopyVector(cam->target, figure->pos);
    }
    if (cam->pitch < -0.4f) {
        cam->pitch = -0.4f;
    }
    if (cam->pitch > 0.6f) {
        cam->pitch = 0.6f;
    }
    pos[0] = cam->target[0];
    pos[1] = cam->target[1] - height * 0.7f;
    pos[2] = cam->target[2];
    angle[0] = -cam->pitch;
    angle[1] = cam->yaw;
    angle[2] = 0.0f;
    dir[0] = cosf(cam->pitch) * sinf(cam->yaw);
    dir[1] = sinf(cam->pitch);
    dir[2] = cosf(cam->pitch) * cosf(cam->yaw);
    sceVu0ScaleVector(dir, dir, height * 1.5f);
    sceVu0SubVector(pos, pos, dir);
    sceVu0SubVector(move, pos, figure->cam.pos);
    sceVu0SubVector(turn, angle, figure->cam.angle);
    WRAP_ANGLE(turn[1]);
    sceVu0ScaleVector(move, move, cam->rate);
    sceVu0ScaleVector(turn, turn, cam->rate);
    sceVu0AddVector(figure->cam.pos, figure->cam.pos, move);
    sceVu0AddVector(figure->cam.angle, figure->cam.angle, turn);
    WRAP_ANGLE(cam->angle[1]);
    Figure_KeepCamBehind(figure, figure->cam.pos, figure->cam.angle);
    cam->pos[3] = 1.0f;
    cam->angle[3] = 0.0f;
    step = (0.7f - cam->rate) * 0.1f;
    if (step > 0.01f) {
        step = 0.01f;
    }
    if (cam->rate + step < 0.7f) {
        cam->rate = cam->rate + step;
    } else {
        cam->rate = 0.7f;
    }
}

void Figure_UseCam(MapFigure *figure) {
    CamAnim_SetFixed(figure->cam.pos, figure->cam.angle);
}

void Figure_AddFx(MapFigure *figure, s32 bits) {
    figure->fx |= bits;
}

void Figure_UpdateFx(MapFigure *figure) {
    s32 fx = figure->fx;
    s32 ended = figure->oldFx & ~fx;
    s32 begun = fx & ~figure->oldFx;

    if (fx & FIGURE_FX_LINES) {
        FocusParam param;

        param = (FocusParam){ { 0.0f, 0.0f, 0.0f, 1.0f }, { 0x80, 0x80, 0x80, 0x40 }, 1.0f, 800.0f, 1.5f, 0.0f, 50.0f,
                              FOCUS_TURN_FIGHT, 48, figure->idx, 1, FOCUS_IN_SCREEN, 0, 0, 1 };
        FocusLines_CreateScreen(&param);
    }
    if (figure->model->files.unk93C != NULL && !(figure->model->files.unk93C[12] & 0x10)) {
        if (begun & FIGURE_FX_DASH) {
            DashAura_Command(figure->idx, 0);
        }
        if (ended & FIGURE_FX_DASH) {
            DashAura_Command(figure->idx, 1);
            Aura_Command(figure->idx, 1);
        }
    }
    if (fx & FIGURE_FX_DASH) {
        figure->glow += 0.16666668f;
        if (figure->glow > 1.0f) {
            figure->glow = 1.0f;
        }
    } else {
        figure->glow -= 0.33333335f;
        if (figure->glow < 0.0f) {
            figure->glow = 0.0f;
        }
    }
    if (figure->idx == 0) {
        s32 a = figure->glow * 8.0f;
        s32 b = figure->glow * 32.0f;
        s32 c = figure->glow * 128.0f;

        DashBlur_SetColorMiddle(figure->idx, 0x80, 0x80, 0x80, a);
        DashBlur_SetColorRing(figure->idx, 0x80, 0x80, 0x80, b);
        DashBlur_SetColorEdge(figure->idx, 0x80, 0x80, 0x80, c);
        if (fx & FIGURE_FX_DASH) {
            VuVec dir;

            sceVu0Normalize(dir, figure->move);
            DashBlur_SetDir(figure->idx, dir, 0);
        }
    }
    if (figure->model->chara == CHARA_2E) {
        if (begun & FIGURE_FX_SWARM) {
            SideSwarm_Start(figure->idx);
        }
        if (ended & FIGURE_FX_SWARM) {
            SideSwarm_Stop(figure->idx);
        }
    }
    if (CharaMotion_HasMark(figure->model, 0x20)) {
        figure->model->draw.flags |= 0x20;
    }
    if (CharaMotion_HasMark(figure->model, 0x40)) {
        figure->model->draw.flags &= ~0x20;
    }
    if (CharaMotion_HasMark(figure->model, 0x80000000000)) {
        figure->model->draw.flags |= 0x40;
    }
    if (CharaMotion_HasMark(figure->model, 0x100000000000)) {
        figure->model->draw.flags &= ~0x40;
    }
    if (figure->model->draw.flags & 0x200) {
        figure->model->draw.flags &= ~0x3E00;
        BodyRing_Start(figure->idx);
        Figure_AddSound(figure, 0x20);
    }
}

void Figure_ReadPad(MapFigure *figure) {
    f32 oldLeft[2];
    f32 oldRight[2];
    FigurePad *pad = &figure->pad;
    s32 player = figure->player;
    s32 now = 0;
    s32 old = pad->now;
    s32 isLocked = 0;

    if (gMapFigures->isEnemyTouched) {
        isLocked = 1;
    }
    if (gBattle->flags & 0x200) {
        isLocked = 1;
    }
    oldLeft[0] = pad->leftX;
    oldLeft[1] = pad->leftY;
    oldRight[0] = pad->rightX;
    oldRight[1] = pad->rightY;
    memset(pad, 0, sizeof(FigurePad));
    if (!isLocked) {
        if (player >= 0) {
            if (gPad[player].step != 0) {
                s32 stick[4] = { 0x80, 0x80, 0x80, 0x80 };

                stick[0] = Pad_GetStick(player, PAD_AXIS_LX);
                stick[1] = Pad_GetStick(player, PAD_AXIS_LY);
                stick[2] = Pad_GetStick(player, PAD_AXIS_RX);
                stick[3] = Pad_GetStick(player, PAD_AXIS_RY);
                now = gPad[player].now;
                pad->leftX = Pad_ScaleStick(stick[0], 50);
                pad->leftY = Pad_ScaleStick(stick[1], 50);
                pad->rightX = Pad_ScaleStick(stick[2], 50);
                pad->rightY = Pad_ScaleStick(stick[3], 50);
                pad->leftX = oldLeft[0] + (pad->leftX - oldLeft[0]) * 0.5f;
                pad->leftY = oldLeft[1] + (pad->leftY - oldLeft[1]) * 0.5f;
                pad->rightX = oldRight[0] + (pad->rightX - oldRight[0]) * 0.5f;
                pad->rightY = oldRight[1] + (pad->rightY - oldRight[1]) * 0.5f;
            }
        } else {
            pad->leftX = figure->input.leftX;
            pad->leftY = figure->input.leftY;
            pad->rightX = figure->input.rightX;
            pad->rightY = figure->input.rightY;
            now = figure->input.now;
        }
    }
    pad->moveX = pad->leftX;
    pad->moveY = pad->leftY;
    if (now & PAD_LEFT) {
        pad->moveX = -1.0f;
    }
    if (now & PAD_RIGHT) {
        pad->moveX = 1.0f;
    }
    if (now & PAD_UP) {
        pad->moveY = -1.0f;
    }
    if (now & PAD_DOWN) {
        pad->moveY = 1.0f;
    }
    pad->moveLen = sqrtf(pad->moveX * pad->moveX + pad->moveY * pad->moveY);
    if (pad->moveLen > 1.0f) {
        pad->moveX /= pad->moveLen;
        pad->moveY /= pad->moveLen;
        pad->moveLen = 1.0f;
    }
    pad->leftLen = sqrtf(pad->leftX * pad->leftX + pad->leftY * pad->leftY);
    if (pad->leftLen > 1.0f) {
        pad->leftX /= pad->leftLen;
        pad->leftY /= pad->leftLen;
        pad->leftLen = 1.0f;
    }
    pad->rightLen = sqrtf(pad->rightX * pad->rightX + pad->rightY * pad->rightY);
    if (pad->rightLen > 1.0f) {
        pad->rightX /= pad->rightLen;
        pad->rightY /= pad->rightLen;
        pad->rightLen = 1.0f;
    }
    if (pad->leftX < -0.1f) {
        now |= FIGURE_PAD_LX_LESS;
    }
    if (pad->leftX > 0.1f) {
        now |= FIGURE_PAD_LX_MORE;
    }
    if (pad->leftY < -0.1f) {
        now |= FIGURE_PAD_LY_LESS;
    }
    if (pad->leftY > 0.1f) {
        now |= FIGURE_PAD_LY_MORE;
    }
    if (pad->rightX < -0.1f) {
        now |= FIGURE_PAD_RX_LESS;
    }
    if (pad->rightX > 0.1f) {
        now |= FIGURE_PAD_RX_MORE;
    }
    if (pad->rightY < -0.1f) {
        now |= FIGURE_PAD_RY_LESS;
    }
    if (pad->rightY > 0.1f) {
        now |= FIGURE_PAD_RY_MORE;
    }
    if (now & (FIGURE_PAD_LX_LESS | FIGURE_PAD_LX_MORE | FIGURE_PAD_LY_LESS | FIGURE_PAD_LY_MORE)) {
        now |= FIGURE_PAD_L;
    }
    if (now & (FIGURE_PAD_RX_LESS | FIGURE_PAD_RX_MORE | FIGURE_PAD_RY_LESS | FIGURE_PAD_RY_MORE)) {
        now |= FIGURE_PAD_R;
    }
    if (now & (PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT)) {
        now |= FIGURE_PAD_CROSS;
    }
    pad->now = now;
    pad->pressed = now & ~old;
    pad->released = old & ~now;
}

/* The place of a follower: `turn` says at which side of the leader. */
static inline void Figure_GetPlace(f32 *target, MapFigure *figure, MapFigure *leader, f32 *dir, f32 back, f32 turn) {
    f32 angle = leader->yaw + turn;
    f32 side = 15.0f;

    if (MapFigure_GetState(figure) == FIGURE_DASH) {
        side = 20.0f;
    }
    target[0] = leader->pos[0] + dir[0] * back + sinf(angle) * side;
    target[1] = leader->pos[1] + dir[1] * back;
    target[2] = leader->pos[2] + dir[2] * back + cosf(angle) * side;
}

/* Two followers stay with the player, one at each side. */
void Figure_Follow(MapFigure *figure) {
    VuVec target;
    VuVec diff;
    VuVec dir;
    FigureInput *input = &figure->input;
    MapFigure *leader = MapFigure_Get(0);
    f32 half = MAP_HALF;
    f32 back = 100.0f;
    f32 dist;
    f32 height;
    f32 turn;

    if (figure->kind != FIGURE_FOLLOWER_A && figure->kind != FIGURE_FOLLOWER_B) {
        return;
    }
    input->now = 0;
    input->leftX = 0.0f;
    input->leftY = 0.0f;
    input->rightX = 0.0f;
    input->rightY = 0.0f;
    figure->speedRate = 1.0f;
    dir[0] = sinf(leader->yaw);
    dir[1] = 0.0f;
    dir[2] = cosf(leader->yaw);
    if (figure->kind == FIGURE_FOLLOWER_A) {
        Figure_GetPlace(target, figure, leader, dir, back, 2.3f);
    } else {
        Figure_GetPlace(target, figure, leader, dir, back, -2.3f);
    }
    sceVu0SubVector(diff, target, figure->pos);
    Figure_WrapDiff(diff, half);
    height = diff[1];
    dist = sqrtf(diff[0] * diff[0] + diff[2] * diff[2]);
    if (MapFigure_GetState(leader) == FIGURE_LAND) {
        height = 0.0f;
    }
    {
        f32 want;

        if (fabsf(diff[0]) > 0.0001f || fabsf(diff[2]) > 0.0001f) {
            want = atan2f(diff[0], diff[2]);
        } else {
            want = 0.0f;
        }
        turn = want - figure->cam.yaw;
    }
    WRAP_ANGLE(turn);
    dist -= back;
    figure->speedRate = (diff[0] * dir[0] + diff[2] * dir[2] - back) / 100.0f + 0.9f;
    if (figure->speedRate < 0.7f) {
        figure->speedRate = 0.7f;
    }
    if (figure->speedRate > 2.0f) {
        figure->speedRate = 2.0f;
    }
    switch (MapFigure_GetState(figure)) {
        case FIGURE_STAND:
            if (MapFigure_GetState(leader) == FIGURE_LAND) {
                if (MapFigure_GetStateTime(leader) > figure->idx * 5) {
                    input->now |= PAD_CROSS;
                }
            } else {
                if (dist > 20.0f) {
                    input->leftX = sinf(turn);
                    input->leftY = -cosf(turn);
                }
                if (height < -10.0f) {
                    input->now |= PAD_R1;
                }
                if (height > 10.0f) {
                    input->now |= PAD_R2;
                }
            }
            break;
        case FIGURE_FLY:
            if (MapFigure_GetState(leader) == FIGURE_LAND) {
                if (MapFigure_GetStateTime(leader) > figure->idx * 5) {
                    input->now |= PAD_CROSS;
                }
            } else {
                if (dist > 0.0f) {
                    input->leftX = sinf(turn);
                    input->leftY = -cosf(turn);
                }
                if (dist > 60.0f) {
                    input->now |= PAD_L2;
                }
                if (height < -10.0f) {
                    input->now |= PAD_R1;
                }
                if (height > 10.0f) {
                    input->now |= PAD_R2;
                }
            }
            break;
        case FIGURE_DASH:
            if (dist > 0.0f) {
                input->leftX = sinf(turn);
                input->leftY = -cosf(turn);
                input->now |= PAD_L2;
            }
            if (height < -10.0f) {
                input->now |= PAD_R1;
            }
            if (height > 10.0f) {
                input->now |= PAD_R2;
            }
            break;
        case FIGURE_RISE:
        case FIGURE_SINK:
            if (dist > 10.0f) {
                input->leftX = sinf(turn);
                input->leftY = -cosf(turn);
            }
            if (height < -10.0f) {
                input->now |= PAD_R1;
            }
            if (height > 10.0f) {
                input->now |= PAD_R2;
            }
            break;
    }
}

/* The enemy flees from the player. */
void Figure_ControlEnemy(MapFigure *figure) {
    VuVec diff;
    FigureInput *input = &figure->input;
    MapFigure *player = MapFigure_Get(0);
    f32 half = MAP_HALF;
    s32 level;
    f32 strength;
    f32 dist;
    f32 turn;
    f32 near;

    if (figure->kind != FIGURE_ENEMY) {
        return;
    }
    if (gGameWork == NULL) {
        level = 0;
    } else {
        level = gGameWork->unk2C.unkC;
        if (level < 0) {
            level = 0;
        }
        if (level > 2) {
            level = 2;
        }
    }
    strength = (f32)level * 0.5f;
    input->now = 0;
    input->leftX = 0.0f;
    input->leftY = 0.0f;
    input->rightX = 0.0f;
    input->rightY = 0.0f;
    sceVu0SubVector(diff, player->pos, figure->pos);
    Figure_WrapDiff(diff, half);
    dist = Vec_Length(diff);
    turn = atan2f(diff[0], diff[2]) - figure->yaw;
    WRAP_ANGLE(turn);
    figure->speedRate = strength * 0.2f + 0.5f;
    near = 2000.0f;
    near *= strength * 0.5f + 0.5f;
    switch (MapFigure_GetState(figure)) {
        case FIGURE_STAND:
            if (dist < 1000.0f) {
                turn = atan2f(-diff[0], -diff[2]) - figure->cam.yaw;
                turn += strength * 1.5707963f * (f32)(rand() & 0xFFFF) * 0.000015259022f;
                input->leftX = sinf(turn);
                input->leftY = -cosf(turn);
            }
            break;
        case FIGURE_FLY:
            input->now |= PAD_L2;
            break;
        case FIGURE_DASH:
            input->now |= PAD_L2;
            if (MapFigure_GetStateTime(figure) > 60) {
                if (dist > near) {
                    input->now &= ~PAD_L2;
                }
                if (fabsf(turn) < 1.5707963f) {
                    input->now &= ~PAD_L2;
                }
                if (dist < 300.0f) {
                    s32 odds[3] = { 10000, 1000, 100 };

                    if (rand() % odds[level] == 0) {
                        input->now &= ~PAD_L2;
                    }
                } else if (dist < 600.0f) {
                    if (turn > 0.0f) {
                        f32 angle = strength * 1.5707963f * 0.3f;

                        input->leftX = sinf(angle);
                        input->leftY = -cosf(angle);
                    } else {
                        f32 angle = strength * -1.5707963f * 0.3f;

                        input->leftX = sinf(angle);
                        input->leftY = -cosf(angle);
                    }
                }
            }
            break;
    }
}

s32 Figure_IsPressed(MapFigure *figure, s32 bits) {
    return (figure->pad.pressed & bits) != 0;
}

s32 Figure_IsHeld(MapFigure *figure, s32 bits) {
    return (figure->pad.now & bits) != 0;
}

void Figure_ReadModel(MapFigure *figure) {
    VuVec quat;
    PoseNode *node;

    sceVu0SubVector(figure->pos, figure->model->coord.nodePos, figure->offset);
    sceVu0CopyVector(figure->angle, figure->model->coord.angle);
    node = CharaModel_GetNode(figure->model, 0);
    sceVu0CopyVector(figure->nodePos, node->pos);
    sceVu0CopyVector(quat, node->turn);
    Quat_ToEuler(figure->nodeAngle, quat);
}

void Figure_SetModel(MapFigure *figure) {
    VuVec old;
    VuMtx mtx;
    VuVec pos;
    VuVec move;

    sceVu0CopyVector(old, figure->model->coord.pos);
    sceVu0AddVector(figure->model->coord.pos, figure->pos, figure->offset);
    sceVu0CopyVector(figure->model->coord.angle, figure->angle);
    if (!figure->isNew && !figure->isLooped) {
        sceVu0UnitMatrix(mtx);
        sceVu0RotMatrixY(mtx, mtx, FIGURE_PI);
        sceVu0RotMatrixY(mtx, mtx, figure->model->coord.angle[1]);
        sceVu0RotMatrixX(mtx, mtx, figure->model->coord.angle[0]);
        sceVu0RotMatrixZ(mtx, mtx, figure->model->coord.angle[2]);
        sceVu0ApplyMatrix(pos, mtx, figure->nodePos);
        sceVu0SubVector(figure->model->coord.pos, figure->model->coord.pos, pos);
    }
    sceVu0SubVector(move, figure->model->coord.pos, old);
    if (Vec_Length(move) < 0.001f) {
        sceVu0CopyVector(figure->model->coord.pos, old);
    }
    figure->model->coord.scale = figure->scale;
    CharaPose_MakeMatrix(figure->model);
}

/* kind: 0 ends the turn, 1 where the stick points, 2 along with the stick. */
void Figure_Turn(MapFigure *figure, s32 kind, f32 rate) {
    f32 yaw = figure->yaw;
    f32 diff;
    f32 step;
    f32 angleDiff;
    f32 angleStep;

    switch (kind) {
        case 0:
            break;
        case 1:
            if (Figure_IsHeld(figure, FIGURE_PAD_MOVE)) {
                yaw = atan2f(figure->pad.moveX, -figure->pad.moveY) + figure->cam.yaw;
                WRAP_ANGLE(yaw);
            }
            break;
        case 2:
            yaw = figure->yaw + rate * figure->pad.moveX;
            WRAP_ANGLE(yaw);
            break;
    }
    diff = yaw - figure->yaw;
    WRAP_ANGLE(diff);
    step = diff;
    if (fabsf(step) > rate) {
        if (step > 0.0f) {
            step = rate;
        } else {
            step = -rate;
        }
    }
    if (fabsf(step) < fabsf(diff)) {
        figure->yaw += step;
        WRAP_ANGLE(figure->yaw);
    } else {
        figure->yaw = yaw;
    }
    angleDiff = figure->yaw - figure->angle[1];
    WRAP_ANGLE(angleDiff);
    angleStep = angleDiff * 0.2f;
    if (fabsf(angleStep) < 0.31415922f) {
        /* at least this much, or the turn is over */
        if (angleStep > 0.0f) {
            angleStep = 0.31415922f;
        } else {
            angleStep = -0.31415922f;
        }
    }
    if (fabsf(angleStep) < fabsf(angleDiff)) {
        figure->angle[1] += angleStep;
        WRAP_ANGLE(figure->angle[1]);
    } else {
        figure->angle[1] = figure->yaw;
    }
}

void Figure_Move(MapFigure *figure, f32 speed, f32 step) {
    VuVec move;

    speed *= figure->speedRate; /* also when the rate is below 1 */
    if (figure->speedRate > 1.0f) {
        step *= figure->speedRate;
    }
    if (figure->speed + step < speed) {
        figure->speed += step;
    } else if (figure->speed - step > speed) {
        figure->speed -= step;
    } else {
        figure->speed = speed;
    }
    move[0] = sinf(figure->yaw) * figure->speed;
    move[1] = 0.0f;
    move[2] = cosf(figure->yaw) * figure->speed;
    move[3] = 0.0f;
    sceVu0AddVector(figure->pos, figure->pos, move);
}

void Figure_MoveY(MapFigure *figure, f32 speed, f32 step) {
    if (figure->speedY + step < speed) {
        figure->speedY += step;
    } else if (figure->speedY - step > speed) {
        figure->speedY -= step;
    } else {
        figure->speedY = speed;
    }
    figure->pos[1] += figure->speedY;
}

void Figure_Sway(MapFigure *figure, s32 kind) {
    f32 rate[4][3] = { { 0.8f, 1.1f, 1.2f }, { 1.3f, 1.5f, 1.4f }, { 1.1f, 0.7f, 1.1f }, { 0.9f, 1.2f, 1.0f } };

    if (kind == 0) {
        figure->sway[1] += rate[figure->idx][1] * 0.10471975f;
    }
    if (kind == 1) {
        figure->sway[0] += rate[figure->idx][0] * 0.10333333f;
        figure->sway[1] += rate[figure->idx][1] * 0.14f;
        figure->sway[2] -= rate[figure->idx][2] * 0.13f;
    }
    if (figure->sway[0] > FIGURE_PI) {
        figure->sway[0] -= FIGURE_TWO_PI;
    }
    if (figure->sway[0] < -FIGURE_PI) {
        figure->sway[0] += FIGURE_TWO_PI;
    }
    if (figure->sway[1] > FIGURE_PI) {
        figure->sway[1] -= FIGURE_TWO_PI;
    }
    if (figure->sway[1] < -FIGURE_PI) {
        figure->sway[1] += FIGURE_TWO_PI;
    }
    if (figure->sway[2] > FIGURE_PI) {
        figure->sway[2] -= FIGURE_TWO_PI;
    }
    if (figure->sway[2] < -FIGURE_PI) {
        figure->sway[2] += FIGURE_TWO_PI;
    }
    figure->offset[0] = sinf(figure->sway[0]);
    figure->offset[1] = sinf(figure->sway[1]);
    figure->offset[2] = sinf(figure->sway[2]);
}

#define SHIFT_POS(axis, op) \
    figure->pos[axis] op MAP_SIZE; \
    figure->oldPos[axis] op MAP_SIZE; \
    figure->cam.pos[axis] op MAP_SIZE

/* The map goes on at its other side: the player jumps there, and the others stay near the player. */
void Figure_WrapPos(MapFigure *figure) {
    f32 half = MAP_HALF;
    f32 top;

    if (figure->kind == FIGURE_PLAYER) {
        if (figure->pos[0] > half) {
            SHIFT_POS(0, -=);
        }
        if (figure->pos[0] < -half) {
            SHIFT_POS(0, +=);
        }
        if (figure->pos[2] > half) {
            SHIFT_POS(2, -=);
        }
        if (figure->pos[2] < -half) {
            SHIFT_POS(2, +=);
        }
    } else {
        MapFigure *player = MapFigure_Get(0);

        if (figure->pos[0] - player->pos[0] > half) {
            SHIFT_POS(0, -=);
        }
        if (figure->pos[0] - player->pos[0] < -half) {
            SHIFT_POS(0, +=);
        }
        if (figure->pos[2] - player->pos[2] > half) {
            SHIFT_POS(2, -=);
        }
        if (figure->pos[2] - player->pos[2] < -half) {
            SHIFT_POS(2, +=);
        }
    }
    if (MapFigure_GetState(figure) != FIGURE_LAND) {
        top = Stage_GetTop();
        if (figure->pos[1] < top) {
            figure->pos[1] = top;
        }
        top = StoryField_GetTop();
        if (figure->pos[1] > top) {
            figure->pos[1] = top;
        }
    }
}

void Figure_LimitPos(MapFigure *figure) {
    f32 limit = 70.0f;

    if (figure->kind == FIGURE_PLAYER) {
        if (figure->pos[0] > limit) {
            figure->pos[0] = limit;
            figure->oldPos[0] = limit;
        }
        if (figure->pos[0] < -limit) {
            figure->pos[0] = -limit;
            figure->oldPos[0] = -limit;
        }
        if (figure->pos[2] > limit) {
            figure->pos[2] = limit;
            figure->oldPos[2] = limit;
        }
        if (figure->pos[2] < -limit) {
            figure->pos[2] = -limit;
            figure->oldPos[2] = -limit;
        }
    }
}

void Figure_PushFigures(MapFigure *figure) {
    f32 radius[2];
    f32 dir[2];
    f32 dist;
    f32 gap;
    s32 i;

    radius[0] = 5.0f;
    for (i = 0; i < figure->idx; i++) {
        MapFigure *other = MapFigure_Get(i);

        if (!other->isUsed) {
            continue;
        }
        radius[1] = 5.0f;
        dir[0] = figure->pos[0] - other->pos[0];
        dir[1] = figure->pos[2] - other->pos[2];
        dist = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
        gap = dist;
        if (gap > 0.001f) {
            dir[0] /= gap;
            dir[1] /= gap;
        } else {
            dir[0] = 1.0f;
            dir[1] = 1.0f;
        }
        gap = dist - radius[0];
        gap -= radius[1];
        if (gap < 0.0f) {
            figure->pos[0] -= dir[0] * gap;
            figure->pos[2] -= dir[1] * gap;
            figure->figureMask |= 1 << other->idx;
            other->figureMask |= 1 << figure->idx;
        }
    }
}

void Figure_PushCharas(MapFigure *figure) {
    f32 radius[2];
    f32 dir[2];
    f32 front[2];
    f32 otherFront[2];
    f32 dot[2];
    f32 dist;
    f32 gap;
    s32 i;

    radius[0] = 5.0f;
    figure->touchedMask = 0;
    figure->facedMask = 0;
    front[0] = figure->model->coord.mtx[2][0];
    front[1] = figure->model->coord.mtx[2][2];
    for (i = MODEL_FIRST; i < MODEL_NUM; i++) {
        PoseChara *model = (PoseChara *)&gCharaModels->model[i];

        if (!(model->draw.flags & 2)) {
            continue;
        }
        if (!model->isUsed) {
            continue;
        }
        radius[1] = 5.0f;
        otherFront[0] = model->coord.mtx[2][0];
        otherFront[1] = model->coord.mtx[2][2];
        dir[0] = figure->pos[0] - model->coord.pos[0];
        dir[1] = figure->pos[2] - model->coord.pos[2];
        dist = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
        gap = dist;
        if (gap > 0.001f) {
            dir[0] /= gap;
            dir[1] /= gap;
        } else {
            dir[0] = 1.0f;
            dir[1] = 1.0f;
        }
        gap = dist - radius[0];
        gap -= radius[1];
        if (gap < 15.0f) {
            dot[0] = front[0] * dir[0] + front[1] * dir[1];
            dot[1] = -(otherFront[0] * dir[0] + otherFront[1] * dir[1]);
            if (dot[0] > 0.75f && dot[1] > 0.75f) {
                figure->facedMask |= 1 << (i - MODEL_FIRST);
            }
        }
        if (gap < 0.0f) {
            figure->pos[0] -= dir[0] * gap;
            figure->pos[2] -= dir[1] * gap;
            figure->touchedMask |= 1 << (i - MODEL_FIRST);
        }
    }
}

void Figure_GetVolume(f32 *pos, s32 *volume, s32 *pan) {
    VuVec diff;
    VuVec camPos;
    VuVec camAngle;
    f32 dist;
    f32 angle;
    s32 volumeValue;
    s32 panValue;

    sceVu0CopyVector(camPos, MapFigure_Get(0)->cam.pos);
    sceVu0CopyVector(camAngle, MapFigure_Get(0)->cam.angle);
    sceVu0SubVector(diff, pos, camPos);
    dist = Vec_Length(diff);
    angle = atan2f(diff[0], diff[2]) - camAngle[1];
    WRAP_ANGLE(angle);
    volumeValue = (1.0f - (dist - 200.0f) / 1300.0f) * 127.0f;
    if (volumeValue < 0) {
        volumeValue = 0;
    }
    if (volumeValue > 127) {
        volumeValue = 127;
    }
    panValue = sinf(angle) * 64.0f + 64.0f;
    if (panValue < 0) {
        panValue = 0;
    }
    if (panValue > 127) {
        panValue = 127;
    }
    *volume = volumeValue;
    *pan = panValue;
}

void Figure_AddSound(MapFigure *figure, s32 bits) {
    figure->sounds |= bits;
}

static inline void Figure_PlaySe(s32 se, s32 volume, s32 pan) {
    if (se >= 0) {
        Sound_Play(1, se, volume, pan, 0);
    }
}

void Figure_PlaySounds(MapFigure *figure) {
    s32 volume = 127;
    s32 pan = 64;
    s32 sounds = figure->sounds;
    s32 se = -1;
    s32 voice = -1;
    s32 voiceVolume;

    Figure_GetVolume(figure->pos, &volume, &pan);
    if (sounds & 1) {
        se = 0x1C;
    }
    if (sounds & 2) {
        se = 0x18;
    }
    if (sounds & 4) {
        se = 0x1A;
    }
    if (sounds & 8) {
        se = 0x31;
    }
    if (sounds & 0x10) {
        se = 0x2C;
    }
    if (sounds & 0x20) {
        voice = 0x3C25;
    }
    voiceVolume = ((f32)volume / 127.0f - 1.0f) * 200.0f;
    if (voiceVolume > 0) {
        voiceVolume = 0;
    }
    if (voiceVolume < -960) {
        voiceVolume = -960;
    }
    Figure_PlaySe(se, volume, pan);
    if (voice >= 0) {
        Voice_Play(voice, voiceVolume);
    }
}

MapFigure *MapFigure_Get(s32 idx) {
    return &gMapFigures->list[idx];
}

/* The nearest place of the map that is open and new. */
s32 MapFigure_FindPoint(MapFigure *figure) {
    VuVec pos;
    VuVec angle;
    VuVec diff;
    StoryScene *scene = &gStory.scene;
    f32 best = 300.0f;
    s32 found = -1;
    s32 i;

    for (i = 0; i < POINT_NUM; i++) {
        s32 bit = 1 << i;

        if (!(scene->openPoints & bit)) {
            continue;
        }
        if (!(scene->newPoints & bit)) {
            continue;
        }
        if (Stage_GetView(i, pos, angle) > 0) {
            f32 dist;

            sceVu0SubVector(diff, pos, figure->pos);
            dist = sqrtf(diff[0] * diff[0] + diff[2] * diff[2]);
            if (dist < best) {
                best = dist;
                found = i;
            }
        }
    }
    return found;
}

void Figure_FacePoint(MapFigure *figure) {
    if (figure->point >= 0) {
        VuVec pos;
        VuVec dir;

        Figure_GetPointPos(pos);
        sceVu0SubVector(dir, pos, figure->pos);
        if (fabsf(dir[0]) > 0.0001f || fabsf(dir[2]) > 0.0001f) {
            sceVu0Normalize(dir, dir);
            figure->cam.yaw = atan2f(dir[0], dir[2]);
            figure->cam.pitch = asinf(dir[1]) + 0.26179934f;
            figure->yaw = figure->cam.yaw;
        } else if (dir[1] > 0.0f) {
            figure->cam.pitch = 1.5707963f;
        } else {
            figure->cam.pitch = -1.5707963f;
        }
    }
}

void Figure_FaceEnemy(MapFigure *figure) {
    MapFigure *enemy = MapFigure_FindEnemy();

    if (enemy != NULL) {
        VuVec dir;

        sceVu0SubVector(dir, enemy->pos, figure->pos);
        sceVu0Normalize(dir, dir);
        figure->cam.yaw = atan2f(dir[0], dir[2]);
        figure->cam.pitch = asinf(dir[1]) + 0.26179934f;
        figure->yaw = figure->cam.yaw;
    }
}

s32 MapFigure_GetPoint(void) {
    if (gMapFigures == NULL) {
        return -1;
    }
    return MapFigure_Get(0)->point;
}

/* Where the place that the player is above lies. */
void Figure_GetPointPos(f32 *pos) {
    if (gMapFigures != NULL) {
        VuVec angle;
        s32 point = MapFigure_Get(0)->point;

        if (point < 0) {
            sceVu0CopyVector(pos, gVecZeroPoint);
        } else if (Stage_GetView(point, pos, angle) <= 0) {
            sceVu0CopyVector(pos, gVecZeroPoint);
        } else if (!gStory.run.isNamek && point == 21) {
            pos[1] = -305.0f;
        }
    }
}

void MapFigure_CheckEnemy(void) {
    MapFigure *player = MapFigure_Get(0);
    MapFigure *enemy = MapFigure_FindEnemy();

    if (enemy != NULL && ((player->figureMask >> enemy->idx) & 1)) {
        gMapFigures->isEnemyTouched = 1;
    }
}
