#include "common.h"
#include "battle/chara_draw.h"

/*
 * One link of the chains, the parts of a model that hang down and swing, such as hair and clothes. The code that goes
 * through the chains follows in gfx/chara_chain.c.
 */

#define PI 3.14159265f
#define DEG(x) ((x) / 180.0f * PI)
#define RATE_MAX 1388.8889f /* how far a part moves in a second at most */
#define NODE_FIRST 0x47     /* the parts before it never swing */

/* A wind, behind the work of the stage (guess). */
typedef struct {
    u8 unk0[0x20];
    f32 dir[3]; /* 0x20 */
    f32 speed;
} StageWind;

typedef struct {
    s32 unk0;
    StageWind *wind;
} StageView;

extern StageView *D_00387AB0;

DrawNode *CharaModel_GetNode(DrawChara *chara, s32 id);
f32 CharaSway_GetRand(DrawChara *chara);
void CharaPose_GetMove(DrawChara *chara, f32 *move, s32 id);
f32 atan2f(f32 y, f32 x);
f32 fabsf(f32 x);
f32 Vec_Length(f32 *v);
void Quat_FromAxisAngle(f32 *out, f32 x, f32 y, f32 z, f32 angle);
void Quat_FromTwoDirs(f32 *out, f32 *from, f32 *to, f32 rate);
void Quat_Scale(f32 *out, f32 *in, f32 rate);
f32 Quat_GetAngle(f32 *quat);
void Quat_Invert(f32 *out, f32 *in);
void Quat_Mul(f32 *out, f32 *a, f32 *b);
void Quat_Slerp(f32 *out, f32 *a, f32 *b, f32 rate);
void Quat_MoveInto(f32 *out, f32 *quat, f32 *frame);
void Quat_LimitAngle(f32 *out, f32 *in, f32 angle);
void Quat_ToMtx(VuMtx out, f32 *quat);
void Quat_FromMtx(f32 *out, VuMtx mtx);
void Vec_TurnAround(f32 *out, f32 *in, f32 *axis, f32 angle);
void Vec_TurnX(f32 *out, f32 *in, f32 angle);
void Vec_TurnY(f32 *out, f32 *in, f32 angle);

extern VuVec D_00344A00; /* the wind where there is no stage */

f32 Chain_WrapAngle(f32 angle) {
    if (angle < -PI) {
        angle += 2.0f * PI;
    }
    if (angle > PI) {
        angle -= 2.0f * PI;
    }
    return angle;
}

#ifdef NON_MATCHING
/* 2 of 696 instructions differ: the order of two loads where a link's swing follows from the one above it. */
void Chain_StepLink(DrawChara *chara, SwayLink *link, VuMtx parent, VuMtx out) {
    VuVec pos;
    VuVec move;
    VuVec wind;
    VuVec tmp;
    VuVec old;
    VuVec target;
    VuVec turn;
    VuVec rest;
    VuVec axis;
    VuMtx inverse;
    VuVec bend;
    VuVec quat;
    VuMtx mtx;
    ChainSettings *settings;
    SwayLink *up;
    s32 part = link->part;
    s32 node = link->node;
    DrawNode *root;
    DrawNode *trunk;
    f32 rate = 1.0f;
    f32 scale = 1.0f;
    f32 fps = 30.0f;
    f32 drag;
    f32 dragWind;
    f32 bendRate;
    f32 stiff;
    f32 weight;
    f32 bendLimit;
    f32 axisAngle;
    f32 pull;
    f32 pullRate;
    f32 windSpeed;
    f32 windAngle;
    f32 swingLimit;
    f32 swing;
    f32 axisLimit;
    f32 slow;
    s32 kind;
    f32 strength;
    f32 sum;
    f32 blend;
    f32 power;
    f32 amount;
    f32 value;
    f32 angleA;
    f32 angleB;
    f32 length;

    if (chara->draw.flags.all & DRAW_1000000) {
        fps = 60.0f;
        scale = 2.0f;
        rate = 0.5f;
    }
    settings = chara->files.chain;
    drag = 0.2f;
    dragWind = 0.5f;
    rest[0] = settings->restX[part];
    rest[1] = -settings->restY[part];
    rest[2] = -settings->restZ[part];
    rest[3] = 0.0f;
    kind = settings->axis[part];
    bendRate = settings->bend[part];
    stiff = settings->stiff[part];
    weight = settings->weight[part];
    bendLimit = DEG(settings->bendLimit[part]);
    axisAngle = DEG(settings->axisAngle[part]);
    axisLimit = DEG(settings->axisLimit[part]);
    pull = settings->pull[part];
    pullRate = settings->pullRate[part];
    windSpeed = DEG(settings->windSpeed[part]);
    windAngle = DEG(settings->windAngle[part]);
    swingLimit = DEG(settings->swingLimit[part]);
    swing = settings->swing[part];
    slow = settings->slow[part] * 0.01f;
    length = Vec_Length(rest);
    if (length > 0.001f) {
        sceVu0ScaleVector(rest, rest, 1.0f / length);
    }
    sceVu0CopyVector(old, link->turn);
    root = CharaModel_GetNode(chara, node);
    if (root == NULL) {
        return;
    }

    /* against the movement of the model and of the part */
    sceVu0CopyVector(pos, D_00344BE0);
    sceVu0CopyVector(move, D_00344BE0);
    sceVu0CopyVector(wind, D_00344BE0);
    if (link->parent == NULL) {
        CharaPose_GetMove(chara, tmp, node);
        tmp[3] = 0.0f;
        sceVu0ApplyMatrix(tmp, chara->mtx, tmp);
        sceVu0ScaleVector(tmp, tmp, scale * drag);
        sceVu0AddVector(move, move, tmp);
    }
    sceVu0ScaleVector(tmp, chara->move, scale * drag);
    sceVu0AddVector(move, move, tmp);
    if (Vec_Length(move) > RATE_MAX / fps) {
        sceVu0CopyVector(move, D_00344BE0);
    }
    sceVu0SubVector(pos, pos, move);

    if (D_00387AB0 != NULL) {
        StageWind *stage = D_00387AB0->wind;
        f32 length = Vec_Length(stage->dir);

        wind[0] = stage->dir[0] / length * stage->speed * drag;
        wind[1] = stage->dir[1] / length * stage->speed * drag;
        wind[2] = stage->dir[2] / length * stage->speed * drag;
        wind[3] = 0.0f;
    } else if (chara->draw.flags.all & DRAW_1000000) {
        sceVu0CopyVector(wind, D_00344A00);
    }

    up = link->parent;
    if (up == NULL) {
        link->wind[0] = Chain_WrapAngle(link->wind[0] + (windSpeed + 0.1f) * rate);
        link->wind[1] = Chain_WrapAngle(link->wind[1] + (windSpeed + 0.23f) * rate);
        link->wind[2] = Chain_WrapAngle(link->wind[2] + (windSpeed + 0.27f) * rate);
    } else {
        link->wind[0] = Chain_WrapAngle(up->wind[0] - 0.9f);
        link->wind[1] = Chain_WrapAngle(up->wind[1] - 0.9f);
        link->wind[2] = Chain_WrapAngle(up->wind[2] - 0.9f);
    }
    strength = 0.0f;
    strength += sinf(link->wind[0] + windAngle) * 0.25f + 0.25f;
    strength += sinf(link->wind[1] + windAngle) * 0.125f + 0.125f;
    strength += sinf(link->wind[2] + windAngle) * 0.125f + 0.125f;
    sceVu0ScaleVector(wind, wind, strength);
    sceVu0ScaleVector(tmp, move, dragWind * scale);
    sceVu0SubVector(wind, wind, tmp);
    sceVu0AddVector(wind, wind, chara->push);

    axis[0] = 1.0f;
    axis[1] = 0.0f;
    axis[2] = 0.0f;
    axis[3] = 0.0f;
    trunk = CharaModel_GetNode(chara, 3);
    if (trunk != NULL) {
        sceVu0CopyVector(axis, trunk->mtx[0]);
    }
    power = Vec_Length(chara->move) * scale;
    power += Vec_Length(chara->push) * 3.0f;
    up = link->parent;
    if (up == NULL) {
        link->swing[0] = Chain_WrapAngle(link->swing[0] + power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 0.9f) * rate);
        link->swing[1] = Chain_WrapAngle(link->swing[1] + power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 0.7f) * rate);
        link->swing[2] = Chain_WrapAngle(link->swing[2] + power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 1.3f) * rate);
    } else {
        link->swing[0] = Chain_WrapAngle(up->swing[0] - PI / 2.0f);
        link->swing[1] = Chain_WrapAngle(up->swing[1] - PI / 2.0f);
        link->swing[2] = Chain_WrapAngle(up->swing[2] - PI / 2.0f);
    }
    sum = 0.0f;
    sum += sinf(link->swing[0]) * 0.5f;
    sum += sinf(link->swing[1]) * 0.5f;
    amount = power * swing * 0.1f;
    angleA = sum * amount;
    if (angleA < -swingLimit) {
        angleA = -swingLimit;
    }
    if (angleA > swingLimit) {
        angleA = swingLimit;
    }
    Vec_TurnAround(wind, wind, axis, angleA);
    sum = 0.0f;
    sum += sinf(link->swing[2]);
    angleB = sum * amount;
    if (angleB < -swingLimit) {
        angleB = -swingLimit;
    }
    if (angleB > swingLimit) {
        angleB = swingLimit;
    }
    Vec_TurnY(wind, wind, angleB);

    sceVu0AddVector(pos, pos, wind);
    sceVu0InterVector(link->last, move, link->last, pullRate);
    sceVu0ScaleVector(tmp, link->last, pull);
    sceVu0AddVector(pos, pos, tmp);
    pos[1] += weight;
    sceVu0InversMatrix(inverse, parent);
    pos[3] = 0.0f;
    sceVu0ApplyMatrix(pos, inverse, pos);
    sceVu0ScaleVector(tmp, rest, stiff);
    sceVu0AddVector(pos, pos, tmp);
    sceVu0Normalize(tmp, pos);
    Quat_FromTwoDirs(target, rest, tmp, bendRate);
    if (slow > 0.0f) {
f32 reach = Vec_Length(pos) * 0.05f;

        blend = (1.0f - slow) * 0.5f + reach * slow;
        if (blend < 0.05f) {
            blend = 0.05f;
        }
        if (blend > 0.5f) {
            blend = 0.5f;
        }
        Quat_Slerp(turn, old, target, blend);
    } else {
        Quat_Slerp(turn, old, target, 0.5f);
    }
    Quat_LimitAngle(turn, turn, bendLimit);

    /* some links bend only one way */
    if (axisLimit > 0.0f) {
        switch (kind) {
            case 0:
                axis[0] = 0.0f;
                axis[1] = rest[2];
                axis[2] = -rest[1];
                axis[3] = 0.0f;
                break;
            case 1:
                axis[0] = -rest[2];
                axis[1] = 0.0f;
                axis[2] = rest[0];
                axis[3] = 0.0f;
                break;
            case 2:
                axis[0] = rest[1];
                axis[1] = -rest[0];
                axis[2] = 0.0f;
                axis[3] = 0.0f;
                break;
        }
        Quat_FromTwoDirs(bend, axis, turn, 1.0f);
        value = Quat_GetAngle(bend);
        if (sceVu0InnerProduct(rest, bend) < 0.0f) {
            value = -value;
        }
        value = Chain_WrapAngle(value + axisAngle);
        if (fabsf(value) > PI - axisLimit) {
            f32 rateC;

            if (value > 0.0f) {
                value = (PI - axisLimit) - value;
            } else {
                value = -(PI - axisLimit) - value;
            }
            rateC = cosf(value);
            if (rateC > 0.0f) {
                Quat_FromAxisAngle(quat, rest[0], rest[1], rest[2], value);
                Quat_MoveInto(turn, turn, quat);
                Quat_Scale(turn, turn, rateC);
            } else {
                sceVu0CopyVector(turn, D_00344BE0);
            }
        }
    }
    sceVu0CopyVector(root->turn, turn);
    sceVu0CopyVector(link->turn, turn);
    root->flags &= ~1;
    Quat_ToMtx(mtx, turn);
    sceVu0MulMatrix(out, parent, mtx);
}
#else
void Chain_StepLink(DrawChara *chara, SwayLink *link, VuMtx parent, VuMtx out);
__asm__(".section .lit4\n"
        ".globl D_00386F78\n"
        "D_00386F78: .word 0x40490FDA\n"
        ".globl D_00386F7C\n"
        "D_00386F7C: .word 0x3C23D70A\n"
        ".globl D_00386F80\n"
        "D_00386F80: .word 0x3E4CCCCC\n"
        ".globl D_00386F84\n"
        "D_00386F84: .word 0x3A83126E\n"
        ".globl D_00386F88\n"
        "D_00386F88: .word 0x44AD9C71\n"
        ".globl D_00386F8C\n"
        "D_00386F8C: .word 0x3DCCCCCC\n"
        ".globl D_00386F90\n"
        "D_00386F90: .word 0x3E6B851E\n"
        ".globl D_00386F94\n"
        "D_00386F94: .word 0x3E8A3D70\n"
        ".globl D_00386F98\n"
        "D_00386F98: .word 0x3F666666\n"
        ".globl D_00386F9C\n"
        "D_00386F9C: .word 0x3E999999\n"
        ".globl D_00386FA0\n"
        "D_00386FA0: .word 0x3F666666\n"
        ".globl D_00386FA4\n"
        "D_00386FA4: .word 0x3DCCCCCC\n"
        ".globl D_00386FA8\n"
        "D_00386FA8: .word 0x3F333333\n"
        ".globl D_00386FAC\n"
        "D_00386FAC: .word 0x3FA66666\n"
        ".globl D_00386FB0\n"
        "D_00386FB0: .word 0x3FC90FDA\n"
        ".globl D_00386FB4\n"
        "D_00386FB4: .word 0x3DCCCCCC\n"
        ".globl D_00386FB8\n"
        "D_00386FB8: .word 0x3D4CCCCC\n"
        ".globl D_00386FBC\n"
        "D_00386FBC: .word 0x40490FDA\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/chara_chain_link", Chain_StepLink);
#endif
