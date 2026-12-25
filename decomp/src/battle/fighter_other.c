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

extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

f32 Side_GetHeight(s32 side); /* the height of the fighter */
f32 func_002086B0(s32 side); /* its radius (guess) */
s32 func_0020A700(s32 side);
void Fighter_GetOldPos(Fighter *fighter, f32 *out, s32 step);
void func_0020EAA8(Fighter *fighter, f32 *out, s32 step);
f32 func_00210C40(Fighter *fighter);
f32 Angle_Wrap(f32 angle);
s32 Fighter_IsDown(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);
s32 func_0023F440(Fighter *fighter);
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
void func_002107B0(Fighter *fighter, f32 *pos) {
    Fighter_GetOldPos(GetOther(fighter), pos, 7);
}

void func_00210808(Fighter *fighter, f32 *pos, s32 step) {
    Fighter_GetOldPos(GetOther(fighter), pos, step);
}

void func_00210868(Fighter *fighter, f32 *angle) {
    func_0020EAA8(GetOther(fighter), angle, 7);
}

void func_002108C0(Fighter *fighter, f32 *angle, s32 step) {
    func_0020EAA8(GetOther(fighter), angle, step);
}

/* The way to it. */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way) {
    VuVec pos;

    func_002107B0(fighter, pos);
    sceVu0SubVector(way, pos, Fighter_GetBody(fighter)->pos);
}

void func_00210970(Fighter *fighter, f32 *out) {
    sceVu0CopyVector(out, Fighter_GetBody(GetOther(fighter))->unk40);
}

void func_002109C8(Fighter *fighter, f32 *out) {
    sceVu0CopyVector(out, Fighter_GetBody(GetOther(fighter))->unk50);
}

/* How far away it is. */
f32 Fighter_GetOtherDist(Fighter *fighter) {
    VuVec way;

    Fighter_GetWayToOther(fighter, way);
    return Vec_Length(way);
}

/* The same without the height. */
f32 func_00210A48(Fighter *fighter) {
    VuVec way;

    Fighter_GetWayToOther(fighter, way);
    return sqrtf(way[0] * way[0] + way[2] * way[2]);
}

/* How far the fighter must turn to face it. */
f32 func_00210A98(Fighter *fighter) {
    VuVec way;
    f32 angle;

    Fighter_GetWayToOther(fighter, way);
    if (fabsf(way[0]) < 0.0001f && fabsf(way[2]) < 0.0001f) {
        return 0.0f;
    }
    angle = atan2f(way[0], way[2]);
    return Angle_Wrap(angle - Angle_Wrap(Fighter_GetBody(fighter)->unk10[1] + Fighter_GetBody(fighter)->unk94));
}

/* The angle up or down to it. */
f32 func_00210B40(Fighter *fighter) {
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
f32 func_00210BB0(Fighter *fighter) {
    VuVec way;
    f32 length;
    f32 angle;

    Fighter_GetWayToOther(fighter, way);
    way[1] += func_00210C40(fighter);
    length = Vec_Length(way);
    angle = 0.0f;
    if (length > 0.001f) {
        sceVu0ScaleVector(way, way, 1.0f / length);
        angle = -asinf(way[1]);
    }
    return angle;
}

/* How much higher the fighter's own middle is. */
f32 func_00210C40(Fighter *fighter) {
    Fighter *other = GetOther(fighter);

    return Side_GetHeight(fighter->side) * 0.5f - Side_GetHeight(other->side) * 0.5f;
}

f32 func_00210CC8(Fighter *fighter) {
    return CHARA_FA8(GetOther(fighter)->chara);
}

f32 func_00210D10(Fighter *fighter) {
    return func_002086B0(GetOther(fighter)->side);
}

f32 func_00210D50(Fighter *fighter) {
    return CHARA_FAC(GetOther(fighter)->chara);
}

s32 func_00210D98(Fighter *fighter) {
    return func_0023F430(GetOther(fighter));
}

s32 Fighter_GetOtherSide(Fighter *fighter) {
    return GetOther(fighter)->side;
}

/* What it does. */
s32 func_00210E18(Fighter *fighter) {
    Fighter *other = GetOther(fighter);

    if (Fighter_IsBit(fighter, 9, 2)) {
        return other->unkC04;
    }
    return Fighter_GetState(other);
}

f32 func_00210EA0(Fighter *fighter) {
    return LOOK_HEIGHT(GetOther(fighter));
}

void func_00210EE0(Fighter *fighter, f32 *pos) {
    sceVu0CopyVector(pos, LOOK_POS(GetOther(fighter)));
}

/* Where a part of its body is. */
void func_00210F30(Fighter *fighter, f32 *pos, s32 idx) {
    VuVec *node = CharaModel_GetNode(GetOther(fighter)->chara, idx);

    if (node == NULL) {
        sceVu0CopyVector(pos, D_00344BE0);
    } else {
        sceVu0CopyVector(pos, node[NODE_POS]);
    }
}

void func_00210FB8(Fighter *fighter, f32 *pos) {
    func_00210F30(fighter, pos, NODE_BODY);
}

void func_00210FD0(Fighter *fighter, f32 *pos) {
    sceVu0CopyVector(pos, GetOther(fighter)->chara->body.sphere->pos);
}

/* Notes what the other one does, as bits of word 10. */
void func_00211028(Fighter *fighter) {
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
    if (func_0020A700(other->side)) {
        Fighter_SetBit(fighter, 10, 0x10, 1);
    }
    if (func_0023F440(other) == 4) {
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
    if (func_00203C58(other, 0x40000)) {
        Fighter_SetBit(fighter, 10, 0x200, 1);
    }
}
