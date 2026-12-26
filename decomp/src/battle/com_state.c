#include "common.h"
#include "battle/com.h"
#include "battle/effect.h"
#include "battle/hud_gauge.h"
#include "battle/stg_col.h"
#include "sys/vu0.h"
#include "gfx/collision.h"

/* What a fighter controlled by the console knows about the fight. */

#define PI 3.1415926f

#define AROUND_HIT 1
#define AROUND_OUTSIDE 2
#define AROUND_OBJ 4
#define AROUND_FLAG_8 8

#define COL_OBJ 0x40000000

typedef struct {
    VuVec pos;
    u8 unk10[0x40];
    VuVec move;
    u8 unk60[0x54];
    f32 angle;
} ComBody;

typedef struct {
    u8 unk0[0xD7C];
    s8 unkD7C;
    s8 unkD7D;
    u8 unkD7E[0x1C2];
    VuVec *unkF40;
} ComModel;

typedef struct {
    u8 unk0[0x150];
    f32 faceAngle;
    u8 unk154[0x1318];
    s32 unk146C;
    s32 blastsTaken;
    s32 blastsGuarded;
    s32 blastsDeflected;
    s32 unk147C[8];
    s32 unk149C;
    s32 unk14A0;
    s32 unk14A4;
    s32 unk14A8;
    s32 unk14AC[10];
    s32 unk14D4[10];
    s32 unk14FC[5];
    s32 unk1510;
    u8 unk1514[0x1C];
    ComModel *model;
    s32 side;
} ComChara;

f32 Fighter_GetMotionFrame(ComChara *chara);
f32 Fighter_GetMotionRate(ComChara *chara);
s32 Fighter_GetMotion(ComChara *chara);
s32 Motion_GetFlags(s32 motion); /* its flags */
FighterStats *Side_GetGauge(s32 side);
f32 Side_GetHeight(s32 side);
f32 Side_GetRadius(s32 side); /* guess: radius of the fighter */
f32 Side_GetGroundY(s32 side);
s32 Side_IsRushing(s32 side);
s32 Side_GetAttackBonus(s32 side);
s32 Side_GetDefenseBonus(s32 side);
s32 Side_GetSpeedBonus(s32 side);
s32 Side_GetBlastBonus(s32 side);
void Fighter_GetOtherPos(ComChara *chara, f32 *pos); /* of the other fighter */
void Fighter_GetOtherAngles(ComChara *chara, f32 *pos);
void Fighter_GetOtherMove(ComChara *chara, f32 *move);
f32 Fighter_GetOtherDist(ComChara *chara);
f32 Fighter_GetOtherYaw(ComChara *chara);
f32 Fighter_GetOtherMidPitch(ComChara *chara);
f32 Fighter_GetMidHeightDiff(ComChara *chara);
f32 Fighter_GetOtherRadius(ComChara *chara);
s32 Fighter_GetOtherSide(ComChara *chara); /* side of the other fighter */
ComChara *Fighter_Get(s32 side);
ComBody *Fighter_GetBody(ComChara *chara);
u8 Fighter_IsBit(ComChara *chara, s32 word, s32 bit);
s32 Fighter_GetState(ComChara *chara); /* what it does */
s32 Tech_GetKind(ComChara *chara, s32 arg1);
s32 CharaMotion_GetMark(ComModel *model, s32 arg1, s32 arg2, s32 arg3);
f32 Stage_GetInnerRadius(void); /* radius of the stage */
f32 Stage_GetTop(void); /* its highest place */
f32 Stage_GetBottom(void); /* its lowest */
f32 Vec_Length(f32 *v); /* length */
f32 asinf(f32 x); /* asinf */

s32 Com_GetAction(ComChara *chara);
void Com_LookForThreat(ComWork *com);
void Com_UpdateTarget(ComWork *com);
void Com_LookAround(ComWork *com);

void Com_UpdateState(ComWork *com) {
    Com_LookAround(com);
    Com_UpdateTarget(com);
    Com_LookForThreat(com);
    com->state.action = Com_GetAction(Com_GetChara(com));
}

/* The blasts of the other fighter that come closer. */
void Com_LookForThreat(ComWork *com) {
    ComThreat *threat = &com->state.threat;
    EffectWork *work = EftHit_GetList();
    Effect *effect;
    VuVec move;
    VuVec way;
    f32 dist;
    f32 speed;
    s32 i;

    threat->time = 99999999.0f;
    threat->blast = 0;
    threat->smallBlast = 0;
    threat->beam = 0;
    threat->unk10 = 0;
    threat->isAny = 0;
    for (i = 0; i < work->num; i++) {
        effect = &work->effect[i];
        if (effect->unk54 == 1 || effect->side == com->side) {
            continue;
        }
        sceVu0SubVector(move, effect->pos, effect->prevPos);
        sceVu0SubVector(way, Fighter_GetBody(Com_GetChara(com))->pos, effect->pos);
        if (sceVu0InnerProduct(way, move) < 0.0f) {
            continue;
        }
        dist = Vec_Length(way);
        speed = Vec_Length(move);
        if (speed < 0.001f) {
            continue;
        }
        dist -= Side_GetRadius(com->side);
        dist -= EftHit_GetRadiusA(effect);
        if (dist < 0.0f) {
            dist = 0.0f;
        }
        if (dist / speed < threat->time) {
            threat->time = dist / speed;
        }
        if (effect->type == 0) {
            if (effect->blast != NULL) {
                switch (effect->blast->kind) {
                case 0:
                case 4:
                case 8:
                    threat->blast++;
                    break;
                default:
                    threat->smallBlast++;
                    break;
                }
            }
        } else if (effect->data != NULL) {
            switch (effect->data->kind) {
            case 0:
            case 1:
                threat->unk10++;
                break;
            case 2:
            case 3:
            case 4:
                threat->beam++;
                break;
            }
        }
        threat->isAny = 1;
    }
}

/* Whether the fighter knows where the other one is. */
u8 Com_SeesTarget(ComWork *com) {
    ComChara *chara;
    f32 up;
    f32 side;
    f32 dist;

    if (Com_CheckFlag(com, 0, 1) || Com_CheckFlag(com, 0, 0x2000)) {
        return 1;
    }
    if (Com_CheckFlag(com, 0, 0x400)) {
        return 0;
    }
    chara = Com_GetChara(com);
    side = Fighter_GetOtherYaw(chara);
    up = Fighter_GetOtherMidPitch(chara);
    side = fabsf(side);
    dist = Fighter_GetOtherDist(chara);
    if (side < 0.69813165f && fabsf(up) < 0.5235987f && dist < 800.0f) {
        return 1;
    }
    return 0;
}

void Com_UpdateTargetPos(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *chara = Com_GetChara(com);
    f32 speed;

    Fighter_GetOtherPos(chara, target->pos);
    Fighter_GetOtherAngles(chara, target->unk20);
    sceVu0SubVector(target->dir, target->pos, Fighter_GetBody(chara)->pos);
    target->dir[1] += Fighter_GetMidHeightDiff(chara);
    target->dist = Vec_Length(target->dir);
    if (target->dist > 0.0001f) {
        sceVu0ScaleVector(target->dir, target->dir, 1.0f / target->dist);
    } else {
        target->dir[0] = sinf(Fighter_GetBody(chara)->angle);
        target->dir[1] = 0.0f;
        target->dir[2] = cosf(Fighter_GetBody(chara)->angle);
        target->dir[3] = 0.0f;
    }
    target->dist -= Side_GetRadius(chara->side);
    target->dist -= Fighter_GetOtherRadius(chara);
    if (target->dist < 0.0f) {
        target->dist = 0.0f;
    }
    target->viewAngle = atan2f(target->dir[0], target->dir[2]) - chara->faceAngle;
    if (target->viewAngle < -PI) {
        target->viewAngle += 2.0f * PI;
    }
    if (target->viewAngle > PI) {
        target->viewAngle -= 2.0f * PI;
    }
    target->faceAngle = atan2f(target->dir[0], target->dir[2]) - Fighter_GetBody(chara)->angle;
    if (target->faceAngle < -PI) {
        target->faceAngle += 2.0f * PI;
    }
    if (target->faceAngle > PI) {
        target->faceAngle -= 2.0f * PI;
    }
    target->upAngle = -asinf(target->dir[1]);
    Fighter_GetOtherMove(chara, target->move);
    target->speed = Vec_Length(target->move);
    speed = sceVu0InnerProduct(target->dir, Fighter_GetBody(chara)->move);
    speed -= sceVu0InnerProduct(target->dir, target->move);
    if (speed > 0.0001f) {
        target->time = target->dist / speed;
    } else {
        target->time = 100000.0f;
    }
    target->height = Side_GetGroundY(Fighter_GetOtherSide(chara)) - target->pos[1];
}

void Com_UpdateTargetStats(ComWork *com) {
    ComTarget *target = &com->state.target;
    FighterStats *stats = Side_GetGauge(Fighter_GetOtherSide(Com_GetChara(com)));

    target->health = (f32)stats->health / stats->unk4;
    target->ki = (f32)stats->ki / stats->kiMax;
    target->blast = stats->blast;
}

void Com_UpdateTargetFlags(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(Com_GetChara(com)));
    s32 num;

    target->flags = 0;
    if (Fighter_IsBit(other, 0, 0x800)) {
        target->flags |= 1;
    }
    if (Fighter_IsBit(other, 0, 2)) {
        target->flags |= 4;
    }
    if (Fighter_IsBit(other, 0, 4)) {
        target->flags |= 8;
    }
    if (Fighter_IsBit(other, 0, 0x4000)) {
        target->flags |= 0x10;
    }
    if (Fighter_IsBit(other, 0, 0x400)) {
        target->flags |= 0x20;
    }
    num = Side_GetAttackBonus(other->side);
    num += Side_GetDefenseBonus(other->side);
    num += Side_GetSpeedBonus(other->side);
    num += Side_GetBlastBonus(other->side);
    if (num > 0) {
        target->flags |= 2;
    }
    if (Com_CheckFlag(com, 4, 0x80)) {
        target->flags |= 0x40;
    }
    if (target->flags & 0x20) {
        target->unkFC++;
    } else {
        target->unkFC = 0;
    }
}

void Com_UpdateTargetHits(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *chara = Com_GetChara(com);
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(chara));

    if (chara->unk146C != 0) {
        target->unk88[0] = (f32)other->blastsTaken / chara->unk146C;
        target->unk88[1] = (f32)other->blastsGuarded / chara->unk146C;
        target->unk88[2] = (f32)other->blastsDeflected / chara->unk146C;
    } else {
        target->unk88[0] = 0.0f;
        target->unk88[1] = 0.0f;
    }
}

void Com_UpdateTargetParts(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(Com_GetChara(com)));
    s32 sum;

    sum = other->unk147C[0] + other->unk147C[1];
    sum += other->unk147C[2];
    sum += other->unk147C[3];
    sum += other->unk147C[4];
    sum += other->unk147C[5];
    sum += other->unk147C[6];
    sum += other->unk147C[7];
    if (sum != 0) {
        target->unk94[0] = (f32)other->unk147C[0] / sum;
        target->unk94[1] = (f32)other->unk147C[1] / sum;
        target->unk94[2] = (f32)other->unk147C[2] / sum;
        target->unk94[3] = (f32)other->unk147C[3] / sum;
        target->unk94[4] = (f32)other->unk147C[4] / sum;
        target->unk94[5] = (f32)other->unk147C[5] / sum;
        target->unk94[6] = (f32)other->unk147C[6] / sum;
        target->unk94[7] = (f32)other->unk147C[7] / sum;
    } else {
        target->unk94[0] = 0.0f;
        target->unk94[1] = 0.0f;
        target->unk94[2] = 0.0f;
        target->unk94[3] = 0.0f;
        target->unk94[4] = 0.0f;
        target->unk94[5] = 0.0f;
        target->unk94[6] = 0.0f;
        target->unk94[7] = 0.0f;
    }
}

void Com_UpdateTargetRates(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(Com_GetChara(com)));
    s32 sum;

    if (other->unk149C != 0) {
        target->unkB4 = (f32)other->unk14A0 / other->unk149C;
    } else {
        target->unkB4 = 0.0f;
    }
    sum = other->unk14A4 + other->unk14A8;
    if (sum != 0) {
        target->unkB8 = (f32)other->unk14A8 / sum;
    } else {
        target->unkB8 = 0.0f;
    }
}

#define SET_PART(i) \
    sum = other->unk14AC[i] + other->unk14D4[i]; \
    if (sum != 0) { \
        target->unkBC[i] = (f32)other->unk14D4[i] / sum; \
    } else { \
        target->unkBC[i] = 0.0f; \
    }

void Com_UpdateTargetPairs(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(Com_GetChara(com)));
    s32 sum;

    SET_PART(0)
    SET_PART(1)
    SET_PART(2)
    SET_PART(3)
    SET_PART(4)
    SET_PART(5)
    SET_PART(6)
    SET_PART(7)
    SET_PART(8)
    SET_PART(9)
}

void Com_UpdateTargetShares(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(Com_GetChara(com)));
    s32 sum;

    sum = other->unk14FC[0] + other->unk14FC[1];
    sum += other->unk14FC[2];
    sum += other->unk14FC[3];
    sum += other->unk14FC[4];
    if (sum != 0) {
        target->unkE4[0] = (f32)other->unk14FC[0] / sum;
        target->unkE4[1] = (f32)other->unk14FC[1] / sum;
        target->unkE4[2] = (f32)other->unk14FC[2] / sum;
        target->unkE4[3] = (f32)other->unk14FC[3] / sum;
        target->unkE4[4] = (f32)other->unk14FC[4] / sum;
    } else {
        target->unkE4[0] = 0.0f;
        target->unkE4[1] = 0.0f;
        target->unkE4[2] = 0.0f;
        target->unkE4[3] = 0.0f;
        target->unkE4[4] = 0.0f;
    }
}

void Com_UpdateTargetMotion(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(Com_GetChara(com)));

    target->action = Com_GetAction(other);
    target->motion = Fighter_GetMotion(other);
    target->motionRate = Fighter_GetMotionRate(other);
    target->unkF8 = other->unk1510;
}

void Com_UpdateTargetAttack(ComWork *com) {
    ComTarget *target = &com->state.target;
    ComChara *other = Fighter_Get(Fighter_GetOtherSide(Com_GetChara(com)));
    f32 time;

    target->isAttack = 0;
    target->isBlast = 0;
    if (Motion_GetFlags(Fighter_GetMotion(other)) & 0x400) {
        if (!(Motion_GetFlags(Fighter_GetMotion(other)) & 0x2000) || other->model->unkD7D != ~other->model->unkD7C) {
            target->isAttack = 1;
        }
    }
    if (Motion_GetFlags(Fighter_GetMotion(other)) & 0x8000) {
        target->isBlast = 1;
    }
    if (Side_IsRushing(other->side)) {
        target->isBlast = 1;
    }
    if (Fighter_IsBit(other, 5, 0x800)) {
        target->isBlast = 1;
    }
    if (target->isAttack) {
        time = CharaMotion_GetMark(other->model, 1, 0, 0);
        time -= Fighter_GetMotionFrame(other);
        time *= 0.5f;
        target->hitTime = time;
        if (time < -1.0f) {
            target->hitTime = -1.0f;
        }
    } else {
        target->hitTime = -1.0f;
    }
}

void Com_UpdateTarget(ComWork *com) {
    ComTarget *target = &com->state.target;

    target->isSeen = Com_SeesTarget(com);
    if (target->isSeen) {
        Com_UpdateTargetPos(com);
        Com_UpdateTargetStats(com);
        Com_UpdateTargetFlags(com);
        Com_UpdateTargetHits(com);
        Com_UpdateTargetParts(com);
        Com_UpdateTargetRates(com);
        Com_UpdateTargetPairs(com);
        Com_UpdateTargetShares(com);
        Com_UpdateTargetMotion(com);
        Com_UpdateTargetAttack(com);
    }
}

/* What lies between a place and another. */
void Com_LookAlong(u32 *out, ColSeg *seg, f32 height) {
    f32 radius = Stage_GetInnerRadius();
    f32 top = Stage_GetTop() - height;
    f32 bottom = Stage_GetBottom();
    VuVec pos;

    *out = 0;
    seg->from[3] = 1.0f;
    seg->to[3] = 1.0f;
    if (StgCol_TraceSegment(seg)) {
        sceVu0CopyVector(pos, StgCol_GetHit()->pos);
        if (pos[0] * pos[0] + pos[2] * pos[2] > radius * radius) {
            *out |= AROUND_OUTSIDE;
        }
        if (pos[1] < top) {
            *out |= AROUND_OUTSIDE;
        }
        if (pos[1] > bottom) {
            *out |= AROUND_OUTSIDE;
        }
        if (*out == 0) {
            *out = AROUND_HIT;
            if (StgCol_GetHit()->poly.flags & COL_OBJ) {
                *out |= AROUND_OBJ;
            }
            if (StgCol_GetHit()->poly.flags & 0x10000000) {
                *out |= AROUND_FLAG_8;
            }
        }
    } else {
        if (seg->to[0] * seg->to[0] + seg->to[2] * seg->to[2] > radius * radius) {
            *out |= AROUND_OUTSIDE;
        }
        if (seg->to[1] < top) {
            *out |= AROUND_OUTSIDE;
        }
        if (seg->to[1] > bottom) {
            *out |= AROUND_OUTSIDE;
        }
    }
}

void Com_LookAround(ComWork *com) {
    ComChara *chara = Com_GetChara(com);
    f32 height = Side_GetHeight(chara->side);
    VuVec front;
    VuVec side;
    VuVec up;
    VuVec face;
    ColSeg seg;

    front[0] = sinf(chara->faceAngle) * 100.0f;
    front[1] = 0.0f;
    front[2] = cosf(chara->faceAngle) * 100.0f;
    front[3] = 0.0f;
    side[0] = front[2];
    side[1] = 0.0f;
    side[2] = -front[0];
    side[3] = 0.0f;
    up[0] = 0.0f;
    up[1] = -100.0f;
    up[2] = 0.0f;
    up[3] = 0.0f;
    face[0] = sinf(Fighter_GetBody(chara)->angle) * 100.0f;
    face[1] = 0.0f;
    face[2] = cosf(Fighter_GetBody(chara)->angle) * 100.0f;
    face[3] = 0.0f;
    sceVu0CopyVector(seg.from, *chara->model->unkF40);
    sceVu0AddVector(seg.to, seg.from, front);
    Com_LookAlong(&com->state.around[0], &seg, height);
    sceVu0SubVector(seg.to, seg.from, front);
    Com_LookAlong(&com->state.around[1], &seg, height);
    sceVu0AddVector(seg.to, seg.from, side);
    Com_LookAlong(&com->state.around[3], &seg, height);
    sceVu0SubVector(seg.to, seg.from, side);
    Com_LookAlong(&com->state.around[2], &seg, height);
    sceVu0AddVector(seg.to, seg.from, up);
    Com_LookAlong(&com->state.around[4], &seg, height);
    sceVu0SubVector(seg.to, seg.from, up);
    Com_LookAlong(&com->state.around[5], &seg, height);
    sceVu0AddVector(seg.to, seg.from, face);
    Com_LookAlong(&com->state.around[6], &seg, height);
}

/* The group of motions a fighter is in. */
s32 Com_GetAction(ComChara *chara) {
    s32 motion;

    switch (Fighter_GetState(chara)) {
    case 0x07:
    case 0x08:
        return 2;
    case 0x09:
    case 0x0A:
        return 5;
    case 0x0D:
        return 3;
    case 0x0E:
        return 4;
    case 0x0F:
        return 8;
    case 0x10:
        return 9;
    case 0x0C:
    case 0x11:
        return 6;
    case 0x12:
        return 7;
    case 0x13:
        return 10;
    case 0x14:
        return 11;
    case 0x15:
    case 0x16:
    case 0x18:
    case 0x19:
    case 0x1A:
        return 12;
    case 0x17:
        return 13;
    case 0x1B:
        return 15;
    case 0x1C:
    case 0x1D:
    case 0x1E:
    case 0x1F:
        return 14;
    case 0x20:
        return 82;
    case 0x21:
        return 83;
    case 0x2D:
        return 16;
    case 0x2E:
    case 0x2F:
    case 0x30:
    case 0x31:
        return 21;
    case 0x32:
    case 0x33:
        return 23;
    case 0x34:
    case 0x35:
    case 0x36:
    case 0x37:
    case 0x38:
    case 0x39:
        return 22;
    case 0x3A:
    case 0x3B:
    case 0x3C:
    case 0x3D:
    case 0x3E:
    case 0x3F:
    case 0x40:
    case 0x81:
        return 24;
    case 0x41:
        return 25;
    case 0x42:
        return 17;
    case 0x43:
    case 0x44:
    case 0x45:
    case 0x46:
        return 19;
    case 0x47:
        return 20;
    case 0x48:
        return 18;
    case 0x49:
        return 26;
    case 0x4A:
    case 0x4B:
    case 0x4C:
    case 0x4D:
    case 0x4E:
    case 0x4F:
        return 27;
    case 0x50:
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x55:
        return 28;
    case 0x56:
        return 29;
    case 0x57:
    case 0x58:
        return 30;
    case 0x0B:
        return 54;
    case 0x6D:
        return 57;
    case 0x59:
        return 55;
    case 0x5A:
        return 56;
    case 0x5D:
    case 0x5E:
    case 0x5F:
    case 0x60:
    case 0x61:
    case 0x62:
        return 40;
    case 0x63:
    case 0x64:
        return 31;
    case 0x76:
        return 46;
    case 0x77:
        return 47;
    case 0x65:
        return 32;
    case 0x66:
    case 0x67:
    case 0x68:
    case 0x69:
        return 39;
    case 0x6A:
        return 34;
    case 0x6B:
        return 45;
    case 0x6C:
        return 33;
    case 0x6E:
        return 42;
    case 0x6F:
        return 43;
    case 0x70:
        return 41;
    case 0x71:
        return 35;
    case 0x74:
    case 0x75:
        return 36;
    case 0x78:
        return 51;
    case 0x79:
        return 52;
    case 0x7A:
        return 53;
    case 0x7B:
        return 48;
    case 0x7C:
        return 49;
    case 0x7D:
        return 50;
    case 0x5B:
    case 0x5C:
    case 0x72:
    case 0x73:
        return 44;
    case 0x7E:
    case 0x7F:
    case 0x85:
        return 37;
    case 0x80:
    case 0x84:
    case 0x86:
        return 89;
    case 0x82:
    case 0x83:
        return 38;
    case 0x87:
    case 0x8D:
        return 58;
    case 0x88:
        return 59;
    case 0x89:
        return 62;
    case 0x8A:
        return 63;
    case 0x8B:
        return 60;
    case 0x8C:
        return 61;
    case 0x8E:
        return 73;
    case 0x8F:
        return 74;
    case 0x90:
    case 0x91:
    case 0x92:
    case 0x93:
        return 75;
    case 0x94:
        return 77;
    case 0x95:
        return 79;
    case 0x96:
        return 80;
    case 0x97:
    case 0x98:
    case 0xA0:
    case 0xA4:
        return 86;
    case 0x99:
        switch (Fighter_GetMotion(chara)) {
        case 210:
        case 211:
        case 249:
        case 250:
            return 87;
        }
        return 85;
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
        return 85;
    case 0x9A:
        return 88;
    case 0x9C:
        return 78;
    case 0x9D:
        return 90;
    case 0x9E:
        return 91;
    case 0x9F:
        return 92;
    case 0xA1:
        return 93;
    case 0xA2:
    case 0xA3:
        return 81;
    case 0xA5:
    case 0xA6:
    case 0xA7:
    case 0xA8:
    case 0xAA:
    case 0xAB:
        return 84;
    case 0x9B:
    case 0xA9:
        return 76;
    case 0xAC:
    case 0xAF:
    case 0xB2:
    case 0xB5:
        if (Tech_GetKind(chara, 2) == 7) {
            return 66;
        }
        motion = Fighter_GetMotion(chara);
        if (motion == 284 || motion == 290) {
            return 1;
        }
        return 64;
    case 0xAD:
    case 0xB0:
    case 0xB3:
    case 0xB6:
        if (Tech_GetKind(chara, 3) == 7) {
            return 66;
        }
        motion = Fighter_GetMotion(chara);
        if (motion == 318 || motion == 324) {
            return 1;
        }
        return 64;
    case 0xAE:
    case 0xB1:
    case 0xB4:
    case 0xB7:
        if (Tech_GetKind(chara, 4) == 7) {
            return 66;
        }
        motion = Fighter_GetMotion(chara);
        if (motion == 352 || motion == 358) {
            return 1;
        }
        return 64;
    case 0x06:
    case 0xD9:
        return 1;
    case 0xB8:
    case 0xB9:
    case 0xBA:
    case 0xBB:
    case 0xBC:
    case 0xBD:
    case 0xBE:
    case 0xBF:
    case 0xC0:
    case 0xC1:
    case 0xC2:
    case 0xC3:
    case 0xCA:
    case 0xCB:
    case 0xCC:
    case 0xCD:
    case 0xCE:
    case 0xCF:
        return 65;
    case 0xC4:
    case 0xC5:
    case 0xC6:
    case 0xC7:
    case 0xC8:
    case 0xC9:
    case 0xD0:
    case 0xD1:
    case 0xD2:
    case 0xD3:
    case 0xD4:
    case 0xD5:
    case 0xD6:
    case 0xD7:
    case 0xD8:
        return 67;
    case 0xDA:
        switch (Tech_GetKind(chara, 0)) {
        case 1:
        case 2:
        case 4:
            return 69;
        }
        return 68;
    case 0xDB:
        switch (Tech_GetKind(chara, 1)) {
        case 1:
        case 2:
        case 4:
            return 69;
        }
        return 68;
    case 0xDE:
    case 0xDF:
        return 68;
    case 0xDC:
    case 0xDD:
        return 70;
    case 0xE0:
    case 0xE1:
    case 0xE2:
    case 0xE3:
        return 71;
    case 0xE4:
        return 72;
    }
    return 0;
}

ComWork *Com_Get(s32 idx) {
    if (gCom == NULL) {
        return NULL;
    }
    if (idx >= 0 && idx < gCom->num) {
        return &gCom->work[idx];
    }
    return NULL;
}

void *Com_GetChara(ComWork *com) {
    return Fighter_Get(com->chara);
}

s32 Com_CheckFlag(ComWork *com, s32 word, s32 bit) {
    return Fighter_IsBit(Com_GetChara(com), word, bit);
}
