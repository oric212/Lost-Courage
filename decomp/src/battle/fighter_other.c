#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "game/game_work.h"
#include "sys/vu0.h"

/* Questions about the other fighter: its place, the way to it, its size and what it does. */

#define NODE_BODY 47
#define NODE_POS 3 /* the vector with its place */

#define CHARA_FA8(chara) (*(f32 *)&(chara)->body.unkA0[0x18])
#define CHARA_FAC(chara) (*(f32 *)&(chara)->body.unkA0[0x1C])
#define LOOK_POS(fighter) ((f32 *)&(fighter)->unk910[0])
#define LOOK_HEIGHT(fighter) (*(f32 *)&(fighter)->unk910[0x20])

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

f32 Side_GetHeight(s32 side); /* the height of the fighter */
f32 Side_GetRadius(s32 side); /* its radius (guess) */
s32 Side_IsUsingBlast(s32 side);
void Fighter_GetOldPos(Fighter *fighter, f32 *out, s32 step);
void Fighter_GetOldAngles(Fighter *fighter, f32 *out, s32 step);
f32 Fighter_GetMidHeightDiff(Fighter *fighter);
f32 Angle_Wrap(f32 angle);
s32 Fighter_IsDown(Fighter *fighter);
s32 CharaInfo_GetFlags38(Fighter *fighter);
s32 CharaInfo_GetSize(Fighter *fighter);
VuVec *CharaModel_GetNode(Chara *chara, s32 node); /* the vectors of a part of the model */
f32 Vec_Length(f32 *v); /* length */
f32 asinf(f32 x); /* arc sine (guess) */

static __inline__ Fighter *GetOther(Fighter *fighter) {
    Fighter *other;

    if (fighter->side == 0) {
        other = Fighter_Get(1);
    } else {
        other = Fighter_Get(0);
    }
    return other;
}

/* Where it was seven pictures ago (guess). */
void Fighter_GetOtherPos(Fighter *fighter, f32 *pos) {
    Fighter_GetOldPos(GetOther(fighter), pos, 7);
}

void Fighter_GetOtherOldPos(Fighter *fighter, f32 *pos, s32 step) {
    Fighter_GetOldPos(GetOther(fighter), pos, step);
}

void Fighter_GetOtherAngles(Fighter *fighter, f32 *angle) {
    Fighter_GetOldAngles(GetOther(fighter), angle, 7);
}

void Fighter_GetOtherOldAngles(Fighter *fighter, f32 *angle, s32 step) {
    Fighter_GetOldAngles(GetOther(fighter), angle, step);
}

/* The way to it. */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way) {
    VuVec pos;

    Fighter_GetOtherPos(fighter, pos);
    sceVu0SubVector(way, pos, Fighter_GetBody(fighter)->pos);
}

void Fighter_GetOtherStep(Fighter *fighter, f32 *out) {
    sceVu0CopyVector(out, Fighter_GetBody(GetOther(fighter))->step);
}

void Fighter_GetOtherMove(Fighter *fighter, f32 *out) {
    sceVu0CopyVector(out, Fighter_GetBody(GetOther(fighter))->move);
}

/* How far away it is. */
f32 Fighter_GetOtherDist(Fighter *fighter) {
    VuVec way;

    Fighter_GetWayToOther(fighter, way);
    return Vec_Length(way);
}

/* The same without the height. */
f32 Fighter_GetOtherFlatDist(Fighter *fighter) {
    VuVec way;

    Fighter_GetWayToOther(fighter, way);
    return sqrtf(way[0] * way[0] + way[2] * way[2]);
}

/* How far the fighter must turn to face it. */
f32 Fighter_GetOtherYaw(Fighter *fighter) {
    VuVec way;
    f32 angle;

    Fighter_GetWayToOther(fighter, way);
    if (fabsf(way[0]) < 0.0001f && fabsf(way[2]) < 0.0001f) {
        return 0.0f;
    }
    angle = atan2f(way[0], way[2]);
    return Angle_Wrap(angle - Angle_Wrap(Fighter_GetBody(fighter)->angle[1] + Fighter_GetBody(fighter)->unk94));
}

/* The angle up or down to it. */
f32 Fighter_GetOtherPitch(Fighter *fighter) {
    VuVec way;
    f32 length;
    f32 angle;

    Fighter_GetWayToOther(fighter, way);
    length = Vec_Length(way);
    angle = 0.0f;
    if (length > 0.001f) {
        sceVu0ScaleVector(way, way, 1.0f / length);
        angle = -asinf(way[1]);
    }
    return angle;
}

/* The same from middle to middle. */
f32 Fighter_GetOtherMidPitch(Fighter *fighter) {
    VuVec way;
    f32 length;
    f32 angle;

    Fighter_GetWayToOther(fighter, way);
    way[1] += Fighter_GetMidHeightDiff(fighter);
    length = Vec_Length(way);
    angle = 0.0f;
    if (length > 0.001f) {
        sceVu0ScaleVector(way, way, 1.0f / length);
        angle = -asinf(way[1]);
    }
    return angle;
}

/* How much higher the fighter's own middle is. */
f32 Fighter_GetMidHeightDiff(Fighter *fighter) {
    Fighter *other = GetOther(fighter);

    return Side_GetHeight(fighter->side) * 0.5f - Side_GetHeight(other->side) * 0.5f;
}

f32 func_00210CC8(Fighter *fighter) {
    return CHARA_FA8(GetOther(fighter)->chara);
}

f32 Fighter_GetOtherRadius(Fighter *fighter) {
    return Side_GetRadius(GetOther(fighter)->side);
}

f32 Fighter_GetOtherHeight(Fighter *fighter) {
    return CHARA_FAC(GetOther(fighter)->chara);
}

s32 Fighter_GetOtherFlags38(Fighter *fighter) {
    return CharaInfo_GetFlags38(GetOther(fighter));
}

s32 Fighter_GetOtherSide(Fighter *fighter) {
    return GetOther(fighter)->side;
}

/* What it does. */
s32 Fighter_GetOtherState(Fighter *fighter) {
    Fighter *other = GetOther(fighter);

    if (Fighter_IsBit(fighter, 9, 2)) {
        return other->unkC04;
    }
    return Fighter_GetState(other);
}

f32 Fighter_GetOtherLookHeight(Fighter *fighter) {
    return LOOK_HEIGHT(GetOther(fighter));
}

void Fighter_GetOtherLookPos(Fighter *fighter, f32 *pos) {
    sceVu0CopyVector(pos, LOOK_POS(GetOther(fighter)));
}

/* Where a part of its body is. */
void Fighter_GetOtherNodePos(Fighter *fighter, f32 *pos, s32 idx) {
    VuVec *node = CharaModel_GetNode(GetOther(fighter)->chara, idx);

    if (node == NULL) {
        sceVu0CopyVector(pos, gVecZeroPoint);
    } else {
        sceVu0CopyVector(pos, node[NODE_POS]);
    }
}

void Fighter_GetOtherEyePos(Fighter *fighter, f32 *pos) {
    Fighter_GetOtherNodePos(fighter, pos, NODE_BODY);
}

void Fighter_GetOtherSpherePos(Fighter *fighter, f32 *pos) {
    sceVu0CopyVector(pos, GetOther(fighter)->chara->body.sphere->pos);
}

/* Notes what the other one does, as bits of word 10. */
void Fighter_NoteOther(Fighter *fighter) {
    Fighter *other = GetOther(fighter);

    Fighter_SetBit(fighter, 10, -1, 0);
    if (Fighter_IsBit(other, 9, 0x4000)) {
        Fighter_SetBit(fighter, 10, 1, 1);
    }
    if (Fighter_IsBit(other, 1, 0x40)) {
        Fighter_SetBit(fighter, 10, 4, 1);
    }
    if (Fighter_IsBit(other, 3, 0x800)) {
        Fighter_SetBit(fighter, 10, 8, 1);
    }
    if (Side_IsUsingBlast(other->side)) {
        Fighter_SetBit(fighter, 10, 0x10, 1);
    }
    if (CharaInfo_GetSize(other) == 4) {
        Fighter_SetBit(fighter, 10, 0x20, 1);
    }
    if (Fighter_IsDown(other)) {
        Fighter_SetBit(fighter, 10, 0x40, 1);
    }
    if (Fighter_IsBit(other, 1, 0x4000000)) {
        Fighter_SetBit(fighter, 10, 0x80, 1);
    }
    if (other->unkAC4[11] > 0) {
        Fighter_SetBit(fighter, 10, 0x100, 1);
    }
    if (Fighter_HasItemFlag(other, 0x40000)) {
        Fighter_SetBit(fighter, 10, 0x200, 1);
    }
}
