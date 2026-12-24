#include "common.h"
#include "battle/battle_scene.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Many balls one after the other, spread around the direction to the opponent (30 kinds). A few of the patterns also
 * change size and speed of each ball or its target on the way, by a short list of commands.
 */

#define BALL_MAX 24

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define HALF_PI 1.5707963f
#define DEG(x) ((x) * PI / 180.0f)

#define KIND_SINGLE_FAN 0x153

#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_ALL_GONE 0x200

/* How the balls are spread. */
enum {
    SPREAD_RANDOM,
    SPREAD_ROW,
    SPREAD_ALTERNATE,
    SPREAD_DISC,
    SPREAD_OVAL,
    SPREAD_ARC,
    SPREAD_ARC_TWO,
    SPREAD_UP,
    SPREAD_UP_HOMING
};

/* What a command changes from one picture to another. */
enum { CMD_END, CMD_SIZE, CMD_SPEED, CMD_AIM, CMD_BEHIND, CMD_ABOVE, CMD_HOMING };

typedef struct {
    s32 op;
    u8 start; /* pictures since the ball left */
    u8 end;
    u8 a;
    u8 b;
} RushCmd; /* 0x8 */

typedef struct {
    ShotFxGroup fx;
} ShotRushSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 unk1C;
    u8 unk20[0x10];
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec path; /* 0x70 */
    VuVec pos;
    VuVec prevPos; /* 0x90 */
    VuVec move;
    ShotSlot *slot; /* 0xB0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x860 */
    EftTask *ball[BALL_MAX]; /* 0xAB0 */
    s32 ballNum; /* 0xB10: still there */
    s32 firedNum;
    u8 isWide; /* 0xB18 */
    u8 firstHand;
    RushCmd *cmd; /* 0xB1C */
    VuVec offset[BALL_MAX]; /* 0xB20: from the opponent, where the ball goes */
    u8 homing[BALL_MAX]; /* 0xCA0 */
} ShotRushWork; /* 0xCC0 */

/* A ball in flight, as its own module sees it. */
typedef struct {
    u8 unk0[0x10];
    VuVec dir;
    u8 unk20[0x20];
    f32 speed; /* 0x40 */
    f32 curSpeed;
    f32 size; /* 0x48 */
    f32 curSize;
} RushBall;

typedef struct RushBallParam {
    u8 flags; /* 1: wide, 4: the last one */
    u8 idx;
    u8 unk2;
    s16 time;
    f32 size; /* 0x8 */
    f32 unkC;
    u8 unk10;
    u8 unk11;
    u8 unk12;
    u8 unk13;
    u8 unk14;
    u8 unk15;
    void (*update)(struct RushBallParam *param, RushBall *ball, s32 time); /* 0x18 */
    s32 unk1C;
    EftTask *task; /* 0x20 */
    ShotRushSlotWork *group;
    ShotSlot *slot;
    VuVec pos; /* 0x30 */
    VuVec prevPos;
    VuVec front; /* 0x50 */
    VuVec dir;
    f32 speed; /* 0x70 */
    f32 maxSpeed;
    f32 turn;
    f32 maxTurn;
} RushBallParam; /* 0x80 */

s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);
u8 func_0014EAD8(ShotFxGroup *group);
void func_00181F58(RushBall *ball, s32 side, f32 *offset, u8 homing);
EftTask *func_00182A80(RushBallParam *param);
void func_00182AB8(EftTask *ball);
s32 func_00182B10(EftTask *ball); /* is it gone? */
void func_001EEDB8(f32 *out, f32 *in, f32 length); /* gives a vector a length */
void func_001EEDE8(s32 side, f32 *out); /* from the fighter to the opponent */
f32 func_001EEE50(void); /* square of the distance between the fighters */
f32 func_001EEF18(f32 a, f32 b, f32 t);
void func_00208860(s32 side, f32 *pos);
s32 func_0020A440(s32 side);
void *func_00211288(s32 side); /* the fighter in play */
f32 func_00217330(void *chara); /* height above the ground */
f32 func_00272FA8(void); /* radius of the stage */
void func_0029E038(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */
void func_0029E208(f32 *out, f32 *in, f32 angle);
f32 func_0030D658(f32 x, f32 y); /* power */

void ShotRush_Init(EftTask *task, void *param);
void ShotRush_Term(EftTask *task);
void ShotRush_Update(EftTask *task);
void ShotRush_PostUpdate(EftTask *task);
void ShotRush_Reset(EftTask *task);
void ShotRushSlot_Init(EftTask *task, void *param);
void ShotRushSlot_Term(EftTask *task);
void ShotRushSlot_Update(EftTask *task);

EftClass gShotRushSlotClass = { ShotRushSlot_Update, ShotRushSlot_Init, ShotRushSlot_Term };
EftClass gShotRushClass = { ShotRush_Update, ShotRush_Init, ShotRush_Term, ShotRush_PostUpdate, ShotRush_Reset };

RushCmd gRushCmdUp[] = {
    { CMD_SPEED, 14, 24, 10, 4 }, { CMD_SPEED, 25, 35, 4, 10 },  { CMD_SIZE, 0, 13, 3, 10 }, { CMD_SIZE, 14, 22, 10, 80 },
    { CMD_SIZE, 23, 32, 80, 2 },  { CMD_SIZE, 44, 44, 40, 40 }, { CMD_AIM, 0, 0, 120, 6 },  { CMD_END },
};
RushCmd gRushCmdNear[] = {
    { CMD_SPEED, 14, 24, 10, 4 }, { CMD_SPEED, 25, 35, 4, 10 }, { CMD_SIZE, 0, 2, 20, 0 },
    { CMD_SIZE, 8, 16, 0, 10 },   { CMD_SIZE, 16, 20, 10, 80 }, { CMD_SIZE, 29, 33, 80, 10 },
    { CMD_BEHIND, 4, 4, 0, 0 },   { CMD_AIM, 16, 16, 80, 3 },   { CMD_HOMING, 32, 32, 1, 0 },
    { CMD_END },
};
RushCmd gRushCmdFar[] = {
    { CMD_SPEED, 14, 24, 10, 4 }, { CMD_SPEED, 25, 35, 4, 10 }, { CMD_SIZE, 0, 13, 40, 10 },
    { CMD_SIZE, 14, 22, 10, 80 }, { CMD_SIZE, 25, 30, 80, 10 }, { CMD_ABOVE, 0, 0, 2, 0 },
    { CMD_AIM, 16, 16, 80, 3 },   { CMD_HOMING, 32, 32, 1, 0 }, { CMD_END },
};
RushCmd *gRushCmd[] = { gRushCmdUp, gRushCmdNear, gRushCmdFar, NULL };


/* Called for each ball in each picture: carries out the commands. */
void ShotRush_UpdateBall(RushBallParam *param, RushBall *ball, s32 time) {
    ShotRushWork *work = param->task->work;
    ShotSlot *slot = work->slot;
    RushCmd *cmd = work->cmd;
    VuVec back;
    f32 *offset;
    f32 spread;

    if (cmd != NULL) {
        for (; cmd->op != CMD_END; cmd++) {
            if (time < cmd->start || time > cmd->end) {
                continue;
            }
            switch (cmd->op) {
            case CMD_SIZE: {
                f32 from = ball->size * cmd->a * 0.1f;
                f32 to = ball->size * cmd->b * 0.1f;
                f32 t = 1.0f;

                if (time != cmd->start) {
                    t = (f32)(time - cmd->start) / (f32)(cmd->end - cmd->start);
                }
                ball->curSize = func_001EEF18(from, to, t);
                break;
            }
            case CMD_SPEED: {
                f32 from = ball->speed * cmd->a * 0.1f;
                f32 to = ball->speed * cmd->b * 0.1f;
                f32 t = 1.0f;

                if (time != cmd->start) {
                    t = (f32)(time - cmd->start) / (f32)(cmd->end - cmd->start);
                }
                ball->curSpeed = func_001EEF18(from, to, t);
                break;
            }
            case CMD_AIM:
                offset = work->offset[param->idx];
                if (Rand_IntRange(0, cmd->b) == 0 || (param->flags & 4)) {
                    Vec4_Set(offset, 0.0f, 0.0f, 0.0f, 1.0f);
                    spread = cmd->a * 0.04f;
                } else if (Rand_IntRange(0, cmd->b / 2) == 0) {
                    Vec4_Set(offset, 0.0f, 0.0f, 0.0f, 1.0f);
                    spread = cmd->a * 0.4f;
                } else {
                    f32 distSq;
                    f32 dist;

                    func_001EEDE8(slot->req.side, offset);
                    distSq = Vec3_LengthSq(offset);
                    func_001EEDB8(offset, offset, (distSq < cmd->a * cmd->a ? sqrtf(distSq) : (f32)cmd->a) * -0.5f);
                    spread = cmd->a;
                }
                offset[0] += Rand_FloatRange(-spread, spread);
                offset[1] = 0.0f;
                offset[2] += Rand_FloatRange(-spread, spread);
                break;
            case CMD_BEHIND: {
                f32 *offset = work->offset[param->idx];
                func_001EEDE8(slot->req.side, offset);
                offset[1] = 0.0f;
                func_001EEDB8(offset, offset, -1000.0f);
                break;
            }
            case CMD_ABOVE: {
                f32 *offset = work->offset[param->idx];
                func_001EEDE8(slot->req.side, offset);
                offset[1] = 0.0f;
                func_001EEDB8(offset, offset, -1000.0f);
                Vec3_Normalize(back, ball->dir);
                back[1] = 0.0f;
                Vec4_Scale(back, back, -400.0f);
                Vec4_Add(offset, offset, back);
                offset[1] -= 1000.0f;
                break;
            }
            case CMD_HOMING:
                work->homing[param->idx] = cmd->a;
                break;
            }
        }
    }
    func_00181F58(ball, slot->req.side, work->offset[param->idx], work->homing[param->idx]);
}

void ShotRush_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotRushWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].start == 2) {
                continue;
            }
            if (!isBlast) {
                what = func_0014EFA8(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                     work->flags & SHOT_FLAG_ENDED);
            } else {
                what = func_0014F2B8(group, &work->fx, i, j);
            }
            if (work->flags & FLAG_RESET) {
                what = 2;
            }
            if (what) {
                func_001513D0(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotRush_FreeBalls(EftTask *task) {
    ShotRushWork *work = task->work;
    s32 i;

    for (i = 0; i < work->firedNum; i++) {
        if (work->ball[i] != NULL) {
            func_00182AB8(work->ball[i]);
            work->ball[i] = NULL;
        }
    }
    work->ballNum = 0;
    work->firedNum = 0;
}

void ShotRush_Fire(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRushWork *work = task->work;
    ShotRushSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    RushBallParam param;
    VuVec side;
    s32 num;
    s32 spread;
    s32 half;
    f32 dist;
    f32 yawRange;
    f32 pitchRange;
    f32 yawJitter;
    f32 pitchJitter;
    f32 yaw;
    f32 pitch;
    f32 angle;
    f32 scale;

    if (work->firedNum == 0) {
        switch (work->fireNode) {
        case 0x20:
        case 0x21:
        case 0x22:
        case 0x23:
        case 0x24:
        case 0x25:
        case 0x26:
        case 0x27:
        case 0x28:
        case 0x29:
        case 0x2A:
        case 0x2B:
        case 0x2C:
        case 0x2D:
            work->firstHand = 1;
            break;
        case 0x12:
        case 0x13:
        case 0x14:
        case 0x15:
        case 0x16:
        case 0x17:
        case 0x18:
        case 0x19:
        case 0x1A:
        case 0x1B:
        case 0x1C:
        case 0x1D:
        case 0x1E:
        case 0x1F:
        case 0x2E:
        case 0x2F:
        case 0x30:
        case 0x31:
        case 0x32:
        case 0x33:
        case 0x34:
        case 0x35:
        case 0x36:
            work->firstHand = 0;
            break;
        default:
            work->firstHand = 0;
            break;
        }
    }
    param.flags = work->isWide != 0;
    if (work->firedNum + 1 == slot->def->num) {
        param.flags |= 4;
    }
    param.idx = work->firedNum;
    param.unk2 = 0;
    param.time = slot->req.time * 30.0f;
    param.size = slot->state->size;
    param.unkC = 1.0f;
    param.unk10 = 0;
    param.unk11 = 0;
    param.unk12 = 1;
    param.unk13 = 0;
    param.unk14 = 0;
    param.unk15 = 0;
    param.update = ShotRush_UpdateBall;
    param.unk1C = 0;
    param.task = task;
    param.group = group;
    param.slot = slot;
    func_00208DE8(slot->req.side, param.pos, work->fireNode);
    Vec4_Copy(param.prevPos, param.pos);
    func_00208DE8(slot->req.side, param.front, NODE_FRONT);
    EftAim_GetDirOnce(slot, param.dir, work->path, slot->req.side);
    num = slot->def->num;
    spread = func_0014EAD8(&group->fx);
    dist = func_001EEE50();
    yawRange = DEG(10.0f);
    pitchRange = DEG(10.0f);
    yawJitter = DEG(1.0f);
    pitchJitter = DEG(1.0f);
    if (spread == SPREAD_UP) {
        yawRange *= 0.1f;
        pitchRange *= 0.1f;
    }
    if (work->isWide) {
        yawRange *= 2.0f;
        pitchRange *= 2.0f;
    }
    if (slot->def->kind == KIND_SINGLE_FAN) {
        spread = SPREAD_UP_HOMING;
        yawRange *= 10.0f;
    } else if (work->firedNum == 0) {
        yawRange *= 0.1f;
        pitchRange *= 0.1f;
    } else if (dist < 250000.0f) {
        if (dist > 10000.0f) {
            scale = func_001EEF18(0.5f, 1.0f, (dist - 10000.0f) / 240000.0f);
            yawRange *= scale;
            pitchRange *= scale;
        } else {
            yawRange *= 0.5f;
            pitchRange *= 0.5f;
        }
    }
    switch (spread) {
    case SPREAD_RANDOM:
        yaw = Rand_FloatRange(-yawRange - yawJitter, yawRange + yawJitter);
        pitch = Rand_FloatRange(-pitchRange - pitchJitter, pitchRange + pitchJitter);
        break;
    case SPREAD_ROW:
        yaw = (yawRange + yawRange) / num * work->firedNum - yawRange + Rand_FloatRange(-yawJitter, yawJitter);
        pitch = Rand_FloatRange(-pitchRange - pitchJitter, pitchRange + pitchJitter);
        break;
    case SPREAD_ALTERNATE:
        if (work->firedNum >= 4) {
            half = work->firedNum / 4;
            scale = func_0030D658(0.5f, half);
            yawRange *= scale;
            pitchRange *= scale;
        }
        yaw = yawRange + Rand_FloatRange(-yawJitter, yawJitter);
        if (work->firedNum % 2 != work->firstHand) {
            yaw = -yaw;
        }
        pitch = Rand_FloatRange(-pitchRange - pitchJitter, pitchRange + pitchJitter);
        break;
    case SPREAD_DISC:
        angle = Rand_FloatRange(-PI, PI);
        yaw = yawRange * sinf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        pitch = pitchRange * cosf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        break;
    case SPREAD_OVAL:
        angle = TWO_PI / (num + 2);
        half = work->firedNum / 2;
        if (work->firedNum % 2 == work->firstHand) {
            angle = angle * (half + 1) + -HALF_PI;
        } else {
            angle = Mathf_WrapAngle(-HALF_PI - angle * (half + 1));
        }
        yaw = yawRange * cosf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        pitch = pitchRange * sinf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        break;
    case SPREAD_ARC:
        angle = PI / (num - 1);
        half = work->firedNum / 2;
        if (work->firedNum % 2 == work->firstHand) {
            angle = angle * half;
        } else {
            angle = PI - angle * half;
        }
        yaw = yawRange * cosf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        pitch = pitchRange * sinf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        break;
    case SPREAD_ARC_TWO:
        angle = PI / (num - 1);
        half = work->firedNum / 2;
        if (work->firedNum % 2 == work->firstHand) {
            angle = angle * half;
        } else {
            angle = PI - angle * half;
        }
        if (work->firedNum / 2 % 2 == 1) {
            yawRange *= 0.5f;
            pitchRange *= 0.5f;
        }
        yaw = yawRange * cosf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        pitch = pitchRange * sinf(angle) + Rand_FloatRange(-yawJitter, yawJitter);
        break;
    case SPREAD_UP:
        yaw = Rand_FloatRange(-yawRange - yawJitter, yawRange + yawJitter);
        pitch = Rand_FloatRange(-pitchRange - pitchJitter, pitchRange + pitchJitter) + HALF_PI;
        param.dir[1] = 0.0f;
        work->cmd = gRushCmd[0];
        break;
    case SPREAD_UP_HOMING: {
        VuVec to;
        VuVec pos;
        f32 distSq;
        f32 radius;

        func_001EEDE8(slot->req.side, to);
        to[1] = 0.0f;
        func_001EEDB8(to, to, 800.0f);
        func_00208860(slot->req.side, pos);
        pos[1] = 0.0f;
        Vec4_Add(to, to, pos);
        distSq = Vec3_LengthSq(to);
        radius = func_00272FA8();
        if (distSq < radius * radius) {
            work->cmd = gRushCmd[1];
            pitch = Rand_FloatRange(-pitchRange - pitchJitter, pitchRange + pitchJitter) + 0.37699108f;
        } else {
            work->cmd = gRushCmd[2];
            pitch = Rand_FloatRange(-pitchRange - pitchJitter, pitchRange + pitchJitter) + 1.0995573f;
        }
        yaw = Rand_FloatRange(-yawRange - yawJitter, yawRange + yawJitter);
        param.dir[1] = 0.0f;
        break;
    }
    default:
        pitch = 0.0f;
        yaw = 0.0f;
        break;
    }
    if (spread != SPREAD_UP && spread != SPREAD_UP_HOMING) {
        if (func_00217330(func_00211288(slot->req.side)) < 30.0f && pitch < 0.0f) {
            pitch *= 0.4f;
        }
    }
    func_0029E208(side, param.dir, HALF_PI);
    func_0029E208(param.dir, param.dir, yaw);
    func_0029E038(param.dir, param.dir, side, pitch);
    param.speed = param.maxSpeed = slot->state->speed;
    param.turn = param.maxTurn = slot->def->unk18;
    if (slot->def->kind == KIND_SINGLE_FAN) {
        Vec4_Copy(work->dir, param.dir);
    }
    work->ball[work->firedNum] = func_00182A80(&param);
    if (work->ball[work->firedNum] != NULL) {
        work->ballNum++;
    }
    work->firedNum++;
}

void ShotRush_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotRushWork *work = task->work;
    ShotRushSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotRushWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->unk1C = work->baseSize;
    func_0014EAE8(&group->fx, &work->fx);
    if (func_0020A440(work->slot->req.side)) {
        work->isWide = 1;
    }
}

void ShotRush_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRushWork *work = task->work;
    ShotRushSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotRush_FreeBalls(task);
    func_0014EEF8(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotRush_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRushWork *work = task->work;
    ShotRushSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    s32 i;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    func_00152530(slot, &work->nodes);
    if (!(work->flags & FLAG_STARTED)) {
        if (Shot_TestBits(slot->req.side, 2)) {
            task->state = 0;
            work->flags |= FLAG_STARTED;
        } else if (Shot_TestBits(slot->req.side, 4)) {
            task->state = 2;
            work->flags |= FLAG_STARTED;
        }
    }
    if (work->flags & FLAG_STARTED) {
        switch (task->state) {
        case 0:
            if (Shot_TestBits(slot->req.side, 2)) {
                work->holdNode = work->nodes.line[0].node;
                func_00208DE8(slot->req.side, work->hold, work->holdNode);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            func_00208DE8(slot->req.side, work->hold, work->holdNode);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].node;
                func_00208DE8(slot->req.side, work->hand, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].node;
                func_00208DE8(slot->req.side, work->from, work->fireNode);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                func_00208DE8(slot->req.side, work->prevPos, NODE_FRONT);
                EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2)) {
                if (!(work->flags & FLAG_BLOCKED)) {
                    if (work->slot->def->unk18 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed,
                                      work->slot->def->unk18);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                }
            }
            func_00208DE8(slot->req.side, work->from, work->fireNode);
            if (Shot_TestBits(slot->req.side, 8)) {
                task->state = 5;
            }
            break;
        case 5:
            isNext = 1;
            break;
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            ShotRush_Fire(task);
        }
    }
    if (work->firedNum != 0 && slot->def->num == work->firedNum) {
        for (i = 0; i < work->firedNum; i++) {
            if (work->ball[i] != NULL && func_00182B10(work->ball[i])) {
                func_00182AB8(work->ball[i]);
                work->ball[i] = NULL;
                work->ballNum--;
            }
        }
        if (work->ballNum == 0) {
            work->flags |= FLAG_ALL_GONE | SHOT_FLAG_OVER | SHOT_FLAG_HIT;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= FLAG_ALL_GONE | SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    func_00151FB0(&work->fx);
    ShotRush_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = func_00152200(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
    } else if ((work->flags & SHOT_FLAG_OVER) && (work->flags & FLAG_ALL_GONE)) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotRush_PostUpdate(EftTask *task) {
    ShotRushWork *work = task->work;

    if (func_001264F0(work->slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        work->flags |= FLAG_BLOCKED;
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

/* The scene starts anew: ends all that is to be seen. */
void ShotRush_Reset(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRushWork *work = task->work;
    ShotRushSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotRush_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    func_001F3638(task);
}

void ShotRushSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotRushSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotRushSlotWork));
    memset(group, 0, sizeof(ShotRushSlotWork));
    func_0014E258(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotRushWork));
}

void ShotRushSlot_Term(EftTask *task) {
    ShotRushSlotWork *group = task->work;

    func_0014E968(&group->fx);
}

void ShotRushSlot_Update(EftTask *task) {
    ShotRushSlotWork *group = task->work;

    func_0014E970(&group->fx);
}
