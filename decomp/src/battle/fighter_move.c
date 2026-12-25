#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "battle/stg_col.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* How the fighters move through the stage: the ground, the water and the borders, the way around the other fighter. */

#define GROUND_NONE 0x1000000 /* StgGround.flags (guess) */
#define GROUND_OBJECT 0x40000000 /* guess */
#define GROUND_SOFT 0xC0 /* guess */

#define BOX_HALF 185.0f /* the small stage (guess) */

#define OLD_NEWEST 7

/* Another view of FighterBody. */
typedef struct {
    VuVec pos;
    VuVec angle;
    VuVec unk20;
    VuVec unk30;
    u8 unk40[0x24];
    f32 height; /* above the ground (guess) */
    u8 unk68[0x38];
    VuVec push; /* 0xA0 */
    u8 unkB0[4];
    f32 yaw;
    u8 unkB8[0xC];
    f32 fall; /* 0xC4: speed (guess) */
    u8 unkC8[4];
    f32 near; /* 0xCC: how far away from the other fighter it keeps turning around that one */
    f32 far;
    f32 unkD4;
    u8 unkD8[8];
} MoveBody; /* 0xE0 */

#define BODY(fighter) ((MoveBody *)Fighter_GetBody(fighter))

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xBEC];
    f32 unkBEC;
    u8 unkBF0[0x130];
    u8 unkD20[0x60];
    s32 unkD80;
    u8 unkD84[0x228];
    f32 size; /* 0xFAC (guess) */
} MoveChara;

#define CHARA(fighter) ((MoveChara *)(fighter)->chara)

f32 Side_GetHeight(s32 side); /* the height of the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button);
s32 func_0020AA78(s32 side);
s32 func_0020AB00(s32 side);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void func_002107B0(Fighter *fighter, f32 *pos); /* of the other fighter */
f32 Fighter_GetOtherDist(Fighter *fighter); /* how far away the other one is */
f32 func_00210D50(Fighter *fighter); /* size of the other fighter */
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 func_00211328(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
void func_002115D0(Fighter *fighter);
void func_00211688(Fighter *fighter, s32 arg1);
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
s32 func_00212820(Fighter *fighter);
s32 func_00212878(void); /* the fight is of mode 4 */
s32 CharaInfo_GetFlags34(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);
s32 func_0023F898(Fighter *fighter);
void CharaPose_MakeNodes(Chara *chara);
f32 Stage_GetInnerRadius(void); /* radius of the stage */
f32 Stage_GetTop(void); /* its highest place */
f32 Stage_GetBottom(void); /* its lowest */
s32 Stage_GetWater(f32 *height); /* of the water */
void ColSeg_Set(ColSeg *seg, f32 *from, f32 *to);
void Quat_FromAxisAngle(void *out, f32 x, f32 y, f32 z, f32 angle); /* a turn around an axis (guess) */
f32 Vec_Length(f32 *v); /* length */
void func_0029E208(f32 *out, f32 *in, f32 angle); /* turns it sideways (guess) */

void Fighter_GetOldPos(Fighter *fighter, f32 *out, s32 step);
void func_0020EB10(Fighter *fighter, f32 *way, s32 from, s32 to);

/* Puts the fighter on the ground and finds out whether it is in the water. */
void func_0020D450(Fighter *fighter) {
    s32 isOff = 0;
    s32 isDown = 0;
    MoveBody *body = BODY(fighter);
    StgGround *below = &fighter->chara->contact.ground;
    VuVec ground;
    VuVec way;
    f32 water;
    f32 slack;
    f32 y;

    func_0020EB10(fighter, way, 0, 1);
    sceVu0CopyVector(ground, (f32 *)below);
    slack = 0.0f;
    if (below->flags & GROUND_OBJECT) {
        isOff = func_0020AB00(fighter->side) != 0;
        if (func_0020AA78(fighter->side)) {
            if (!(below->flags & GROUND_NONE)) {
                isOff = 1;
            }
        }
    }
    if (!isOff) {
        if (Fighter_IsBit(fighter, 0, 4) && (!func_00212878() || (below->flags & 0x80)) &&
            !Fighter_IsBit(fighter, 0, 2)) {
            slack = sqrtf(way[0] * way[0] + way[2] * way[2]) + 1.0f;
        }
        y = ground[1] - body->height;
        if (y - slack < body->pos[1]) {
            body->pos[1] = y;
            if (way[1] >= 0.0f) {
                body->fall = 0.0f;
                isDown = 1;
            }
        }
    }
    Fighter_SetBit(fighter, 0, 4, isDown);
    Fighter_SetBit(fighter, 0, 0x100, 0);
    Fighter_SetBit(fighter, 0, 0x200, 0);
    if (Stage_GetWater(&water)) {
        if (water < body->pos[1] - Side_GetHeight(fighter->side) * 0.5f) {
            Fighter_SetBit(fighter, 0, 0x100, 1);
        }
        if (water < fighter->chara->contact.ground.y) {
            f32 top = body->pos[1] - Side_GetHeight(fighter->side);
            f32 low = body->pos[1] + Side_GetHeight(fighter->side) * 0.1f;

            if (top < water && water < low) {
                Fighter_SetBit(fighter, 0, 0x200, 1);
            }
        }
    }
    if (Fighter_IsBit(fighter, 0, 0x100) && !func_00211328(fighter, 0, 0x100)) {
        BODY(fighter)->fall *= 0.5f;
    }
    if (func_00212878()) {
        if (ground[1] < -10.0f) {
            Fighter_SetBit(fighter, 0, 0x40, 0);
        }
        if ((fighter->chara->contact.unk4[0] & 0x20) && !(fighter->chara->contact.poly.flags & GROUND_SOFT)) {
            Fighter_SetBit(fighter, 0, 0x8000, 1);
        }
        if (fighter->chara->contact.unk4[0] & 0x40) {
            Fighter_SetBit(fighter, 0, 0x8000, 1);
        }
        if (isDown && !(below->flags & GROUND_SOFT)) {
            Fighter_SetBit(fighter, 0, 0x8000, 1);
        }
    }
}

/* Lets the fighter move around the other one, fully beyond `far` and not at all within `near`. */
void func_0020D7E8(Fighter *fighter, f32 near, f32 far) {
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_SetBit(fighter, 1, 0x80, 1);
        BODY(fighter)->near = near;
        BODY(fighter)->far = far;
    }
}

/* Keeps the distance from the other fighter while it moves sideways. */
void func_0020D860(Fighter *fighter) {
    f32 near = BODY(fighter)->near;
    f32 far = BODY(fighter)->far;

    if (Fighter_IsBit(fighter, 0, 1) && Fighter_IsBit(fighter, 1, 0x80)) {
        f32 rate = 1.0f;
        MoveBody *body = BODY(fighter);
        VuVec pos;
        VuVec old;
        VuVec other;
        VuVec oldWay;
        VuVec way;
        VuVec now;
        VuVec part;
        VuVec move;
        f32 dist;
        f32 oldDist;
        f32 nowDist;
        f32 cosine;
        f32 angle;

        Fighter_GetOldPos(fighter, old, 0);
        sceVu0CopyVector(pos, body->pos);
        func_002107B0(fighter, other);
        sceVu0SubVector(oldWay, other, old);
        oldWay[1] = 0.0f;
        sceVu0SubVector(way, other, pos);
        way[1] = 0.0f;
        oldDist = Vec_Length(oldWay);
        dist = Vec_Length(way);
        if (!(dist > far)) {
            if (!(dist > near)) {
                return;
            }
            rate = (dist - near) / (far - near);
        }
        if (oldDist < near) {
            return;
        }
        sceVu0ScaleVector(part, oldWay, 1.0f - sceVu0InnerProduct(oldWay, way) / (oldDist * oldDist));
        sceVu0AddVector(now, way, part);
        nowDist = Vec_Length(now);
        if (nowDist < 0.001f) {
            return;
        }
        sceVu0ScaleVector(move, now, (nowDist - oldDist) / nowDist * rate);
        sceVu0AddVector(body->pos, body->pos, move);
        cosine = sceVu0InnerProduct(oldWay, now) / (oldDist * nowDist);
        if (cosine > 1.0f) {
            cosine = 1.0f;
        }
        angle = acosf(cosine);
        if (rate < 1.0f) {
            angle *= rate;
            cosf(angle);
        }
        if (oldWay[2] * now[0] - oldWay[0] * now[2] < 0.0f) {
            angle = -angle;
        }
        func_0029E208(body->unk20, body->unk20, angle);
        func_0029E208(body->unk30, body->unk30, angle);
        body->angle[1] = Angle_Wrap(body->angle[1] + angle);
        body->yaw = Angle_Wrap(body->yaw + angle);
    }
}

/* The distance at which the two fighters are close to each other. */
f32 func_0020DB08(Fighter *fighter, s32 kind) {
    f32 dist = 0.0f;

    dist += CHARA(fighter)->size;
    dist += func_00210D50(fighter);
    switch (kind) {
    case 0:
        if (Fighter_IsBit(fighter, 1, 1)) {
            dist += 40.0f;
        } else {
            dist += 30.0f;
        }
        break;
    case 1:
        dist += 30.0f;
        break;
    case 2:
        dist += 30.0f;
        break;
    }
    return dist;
}

/* Whether the fighter turns to the other one, and whether it is close to that one. */
void func_0020DBC0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 1, 0x10000)) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            if (FighterPad_IsHeld(fighter, 13) && FighterPad_IsPressed(fighter, 6)) {
                fighter->unk1018 = 1;
            }
            if (FighterPad_IsHeld(fighter, 6)) {
                if (fighter->unk1018 > 0) {
                    fighter->unk1018++;
                }
                if (fighter->unk1018 >= 3) {
                    Fighter_SetBit(fighter, 0, 1, 0);
                }
            } else {
                fighter->unk1018 = 0;
            }
        } else {
            fighter->unk1018 = 0;
        }
    }
    if (fighter->unkB8C > 0) {
        Fighter_SetBit(fighter, 0, 1, 0);
        if (Fighter_IsBit(fighter, 10, 0x200)) {
            Fighter_SetBit(fighter, 0, 0x10000, 1);
        }
    }
    if (Fighter_IsBit(fighter, 10, 0x80)) {
        Fighter_SetBit(fighter, 0, 1, 0);
    }
    Fighter_SetBit(fighter, 1, 1, 0);
    if (!Fighter_IsBit(fighter, 1, 0x800) && Fighter_IsBit(fighter, 0, 0x400000) && fighter->unkB8C <= 0 &&
        fighter->unkB48 < 3 && !Fighter_IsBit(fighter, 10, 0x80)) {
        f32 dist = func_0020DB08(fighter, 0);

        if (Fighter_GetOtherDist(fighter) < dist) {
            Fighter_SetBit(fighter, 1, 1, 1);
            Fighter_SetBit(fighter, 0, 1, 1);
        }
    }
    Fighter_SetBit(fighter, 1, 0x800, 0);
    if (!Fighter_IsBit(fighter, 0, 1) && func_00211328(fighter, 0, 1)) {
        Fighter_AskSound(fighter, 0x2D);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_SetBit(fighter, 0, 0x10000, 0);
    }
}

void func_0020DE38(Fighter *fighter) {
    VuVec axis;

    memset(axis, 0, sizeof(axis));
    axis[0] = 1.0f;
    Quat_FromAxisAngle(CHARA(fighter)->unkD20, axis[0], axis[1], axis[2], -BODY(fighter)->unkD4);
}

/* Brings the one that holds and the one that is held together at the hand. */
void func_0020DEA0(void) {
    Fighter *held = NULL;
    Fighter *holder = NULL;
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter;

        if (func_0020A658(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        Fighter_SetBit(fighter, 1, 0x200, 0);
        if (Fighter_IsBit(fighter, 5, 0x20)) {
            holder = fighter;
        }
        if (Fighter_IsBit(fighter, 6, 2)) {
            held = fighter;
        }
    }
    if (holder != NULL && held != NULL && holder != held) {
        VuVec hand;
        VuVec at;
        VuVec move;
        s32 node = CHARA(held)->unkD80;

        Side_GetNodePos(holder->side, hand, 0x34);
        Side_GetNodePos(held->side, at, node);
        if (Fighter_IsBit(holder, 7, 0x100)) {
            sceVu0SubVector(move, at, hand);
            if (Fighter_IsBit(held, 2, 0x200)) {
                sceVu0ScaleVector(move, move, 1.0f - CHARA(held)->unkBEC);
            }
            sceVu0AddVector(BODY(holder)->pos, BODY(holder)->pos, move);
            func_00211688(holder, 0);
            CharaPose_MakeNodes(holder->chara);
            func_002115D0(holder);
        } else {
            sceVu0SubVector(move, hand, at);
            if (Fighter_IsBit(held, 2, 0x200)) {
                sceVu0ScaleVector(move, move, 1.0f - CHARA(held)->unkBEC);
            }
            sceVu0AddVector(BODY(held)->pos, BODY(held)->pos, move);
            func_00211688(held, 0);
            CharaPose_MakeNodes(held->chara);
            func_002115D0(held);
            Fighter_SetBit(held, 1, 0x200, 1);
        }
    }
}

/* Whether the stage stands between the two fighters. */
void func_0020E0E8(void) {
    Fighter *a = Fighter_Get(0);
    Fighter *b = Fighter_Get(1);
    ColSeg seg;
    VuVec from;
    VuVec to;

    Fighter_SetBit(a, 0, 0x400, 0);
    Fighter_SetBit(b, 0, 0x400, 0);
    Side_GetNodePos(a->side, from, 0x2F);
    Side_GetNodePos(b->side, to, 0x2F);
    ColSeg_Set(&seg, from, to);
    if (StgCol_TraceSegment(&seg)) {
        Fighter_SetBit(a, 0, 0x400, 1);
        Fighter_SetBit(b, 0, 0x400, 1);
    }
}

/* The times in which a button counts for the next action (guess). */
void func_0020E1D0(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 1, 0x1000000)) {
        fighter->unk1164 = -30;
        fighter->unk1168 = -30;
        fighter->unk1178 = -30;
    }
    fighter->unk1164--;
    if (fighter->unk1164 < -30) {
        fighter->unk1164 = -30;
        if (FighterPad_IsPressed(fighter, 2) && (CharaInfo_GetFlags34(fighter) & 0x400)) {
            fighter->unk1164 = 3;
        }
    } else {
        if (FighterPad_IsPressed(fighter, 2)) {
            fighter->unk1164 = -1;
        }
        if (fighter->unkB48 != 1) {
            fighter->unk1164 = -30;
        }
    }
    fighter->unk1168--;
    if (fighter->unk1168 < -30) {
        fighter->unk1168 = -30;
        if (FighterPad_IsPressed(fighter, 2) && (CharaInfo_GetFlags34(fighter) & 0x400)) {
            fighter->unk1168 = 2;
        }
    } else if (FighterPad_IsPressed(fighter, 2)) {
        fighter->unk1168 = -1;
    }
    fighter->unk116C--;
    if (fighter->unk116C < -30) {
        fighter->unk116C = -30;
        if (FighterPad_IsPressed(fighter, 12) && FighterPad_IsPressed(fighter, 0)) {
            fighter->unk116C = 1;
        }
    } else if (FighterPad_IsPressed(fighter, 12) && FighterPad_IsPressed(fighter, 0)) {
        fighter->unk116C = -1;
    }
    fighter->unk1170--;
    if (fighter->unk1170 < -15) {
        fighter->unk1170 = -15;
        if (FighterPad_IsPressed(fighter, 2) && (CharaInfo_GetFlags34(fighter) & 0x100)) {
            fighter->unk1170 = 5;
        }
    }
    fighter->unk1174--;
    if (fighter->unk1174 < -30) {
        fighter->unk1174 = -30;
        if (FighterPad_IsPressed(fighter, 2)) {
            fighter->unk1174 = 4;
        }
    }
    fighter->unk1178--;
    if (fighter->unk1178 < -30) {
        fighter->unk1178 = -30;
        if (FighterPad_IsPressed(fighter, 2) && (CharaInfo_GetFlags34(fighter) & 0x400)) {
            fighter->unk1178 = 2;
        }
    } else if (FighterPad_IsPressed(fighter, 2)) {
        fighter->unk1178 = -1;
    }
}

void func_0020E440(Fighter *fighter, f32 *move) {
    f32 *push = BODY(fighter)->push;

    sceVu0AddVector(push, push, move);
}

void func_0020E478(Fighter *fighter, f32 *dir, f32 speed) {
    VuVec move;

    sceVu0ScaleVector(move, dir, speed);
    func_0020E440(fighter, move);
}

void Fighter_PushYaw(Fighter *fighter, f32 yaw, f32 speed) {
    VuVec move;

    move[0] = sinf(yaw);
    move[1] = 0.0f;
    move[2] = cosf(yaw);
    move[3] = 0.0f;
    sceVu0ScaleVector(move, move, speed);
    func_0020E440(fighter, move);
}

/* Marks the fighters whose opponent has at least half of its ki. */
void func_0020E520(void) {
    u8 isStrong[BATTLE_SIDES];
    s32 size = sizeof(isStrong);
    s32 i;
    Fighter *fighter;

    memset(isStrong, 0, size);
    for (i = 0; i < Fighter_GetNum(); i++) {
        fighter = Fighter_Get(i);
        if (func_0023F430(fighter) & 0x80) {
            continue;
        }
        if (fighter->unkAC4[11] > 0) {
            continue;
        }
        if (Fighter_GetMotion(fighter) == 0x41) {
            isStrong[i] = 1;
        }
        if ((f32)Fighter_GetGauge(fighter)->ki / Fighter_GetGauge(fighter)->kiMax >= 0.5f) {
            isStrong[i] = 1;
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (func_0020A658(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        Fighter_SetBit(fighter, 0, 0x2000, 0);
        if (isStrong[Fighter_GetOtherSide(fighter)] && func_0023F898(fighter)) {
            Fighter_SetBit(fighter, 0, 0x2000, 1);
        }
    }
}

/* Keeps the fighter within the borders of the stage. */
void Fighter_KeepInStage(Fighter *fighter) {
    f32 dist = sqrtf(fighter->chara->coord.pos[0] * fighter->chara->coord.pos[0] +
                     fighter->chara->coord.pos[2] * fighter->chara->coord.pos[2]);
    f32 max = Stage_GetInnerRadius() - fighter->chara->body.sphere->radius;

    if (max < dist) {
        f32 rate = max / dist;

        fighter->chara->coord.pos[0] *= rate;
        fighter->chara->coord.pos[2] *= rate;
        Fighter_SetBit(fighter, 0, 8, 1);
    } else {
        Fighter_SetBit(fighter, 0, 8, 0);
    }
    if (!Fighter_IsBit(fighter, 1, 0x100000)) {
        f32 top = Stage_GetTop();

        top += Side_GetHeight(fighter->side) * 0.5f;
        if (fighter->chara->coord.pos[1] < top) {
            fighter->chara->coord.pos[1] = top;
            Fighter_SetBit(fighter, 0, 0x10, 1);
        } else {
            Fighter_SetBit(fighter, 0, 0x10, 0);
        }
    }
    if (!Fighter_IsDown(fighter)) {
        f32 low = Stage_GetBottom();

        low += Side_GetHeight(fighter->side) * 0.5f;
        if (fighter->chara->coord.pos[1] > low) {
            fighter->chara->coord.pos[1] = low;
            Fighter_SetBit(fighter, 0, 0x20, 1);
        } else {
            Fighter_SetBit(fighter, 0, 0x20, 0);
        }
    }
    Fighter_SetBit(fighter, 0, 0x40, 0);
    if (func_00212878()) {
        if (func_00212820(fighter) && !Fighter_IsBit(fighter, 1, 0x2000000) && !Fighter_IsBit(fighter, 0, 0x8000) &&
            fighter->chara->coord.pos[1] > -10.0f) {
            fighter->chara->coord.pos[1] = -10.0f;
            Fighter_SetBit(fighter, 0, 0x40, 1);
        }
        if (Fighter_IsBit(fighter, 0, 0x200000)) {
            f32 half = BOX_HALF;

            if (fighter->chara->coord.pos[0] < -half) {
                fighter->chara->coord.pos[0] = -half;
            }
            if (fighter->chara->coord.pos[2] < -half) {
                fighter->chara->coord.pos[2] = -half;
            }
            if (fighter->chara->coord.pos[0] > half) {
                fighter->chara->coord.pos[0] = half;
            }
            if (fighter->chara->coord.pos[2] > half) {
                fighter->chara->coord.pos[2] = half;
            }
        }
    }
}

/* Forgets the places kept. */
void func_0020E998(Fighter *fighter) {
    fighter->oldMask = 0;
}

/* Keeps place and angles under a number, and as the newest ones. */
void Fighter_KeepPlace(Fighter *fighter, f32 *pos, f32 *dir, s32 step) {
    sceVu0CopyVector(fighter->oldPos[step], pos);
    sceVu0CopyVector(fighter->oldDir[step], dir);
    fighter->oldMask |= 1 << step;
    sceVu0CopyVector(fighter->oldPos[OLD_NEWEST], pos);
    sceVu0CopyVector(fighter->oldDir[OLD_NEWEST], dir);
    fighter->oldMask |= 1 << OLD_NEWEST;
}

/* The place kept, or the present one. */
void Fighter_GetOldPos(Fighter *fighter, f32 *out, s32 step) {
    s32 bit = 1 << step;

    if (fighter->oldMask & bit) {
        sceVu0CopyVector(out, fighter->oldPos[step]);
    } else {
        sceVu0CopyVector(out, BODY(fighter)->pos);
    }
}

void func_0020EAA8(Fighter *fighter, f32 *out, s32 step) {
    s32 bit = 1 << step;

    if (fighter->oldMask & bit) {
        sceVu0CopyVector(out, fighter->oldDir[step]);
    } else {
        sceVu0CopyVector(out, BODY(fighter)->angle);
    }
}

/* The way between two places kept. */
void func_0020EB10(Fighter *fighter, f32 *way, s32 from, s32 to) {
    VuVec a;
    VuVec b;

    Fighter_GetOldPos(fighter, a, from);
    Fighter_GetOldPos(fighter, b, to);
    sceVu0SubVector(way, b, a);
}

/* The way since then. */
void func_0020EB80(Fighter *fighter, f32 *way, s32 from) {
    VuVec old;

    Fighter_GetOldPos(fighter, old, from);
    sceVu0SubVector(way, BODY(fighter)->pos, old);
}
