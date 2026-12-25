#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_draw.h"

/*
 * Limbs that hang down and swing, such as tails: near copies of Chain_Init, Chain_Step and Chain_StepLink with other
 * settings (guess: the part they turn is not the one that hangs, but the one above it).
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

VuVec D_00344A00 = {0.1f, 0.0f, 0.0f, 0.0f}; /* the wind where there is no stage */

/* The next number of a row that looks like chance; stands still while the battle does. */
f32 CharaSway_GetRand(DrawChara *chara) {
    if (gBattle->flags & 0x3800) {
        return 0.0f;
    }
    if (chara->rand == 0.0f) {
        chara->rand = 0.5f;
    }
    chara->rand = chara->rand * 3.9999f * (1.0f - chara->rand);
    return chara->rand;
}

f32 Limb_WrapAngle(f32 angle) {
    if (angle < -PI) {
        angle += 2.0f * PI;
    }
    if (angle > PI) {
        angle -= 2.0f * PI;
    }
    return angle;
}

#ifdef NON_MATCHING
/* The code is the original's; only our assembler puts the load of -0.1 into the delay slot of `sinf`, where the
 * original has a nop. */
void Limb_StepLink(DrawChara *chara, SwayLink *link, VuMtx parent, VuMtx out) {
    VuVec pos;
    VuVec dir;
    VuVec move;
    VuVec wind;
    VuVec tmp;
    VuVec old;
    VuVec turn;
    VuVec rest;
    VuVec axis;
    VuMtx inverse;
    VuVec bend;
    VuVec quat;
    VuVec back;
    VuVec diff;
    f32 angle[2];
    VuMtx mtx;
    ChainSettings *settings;
    SwayLink *up;
    s32 node = link->node;
    s32 part;
    f32 rate = 1.0f;
    f32 scale = 1.0f;
    f32 fps = 30.0f;
    f32 limitA;
    f32 limitB;
    f32 limitC;
    f32 drag;
    f32 dragWind;
    f32 weight;
    f32 swing;
    f32 min;
    f32 max;
    f32 sum;
    f32 power;
    f32 value;
    f32 angleA;
    f32 angleB;
    f32 bent;
    f32 amount;
    f32 half;
    f32 low;
    f32 high;
    DrawNode *root;
    DrawNode *trunk;

    if (chara->draw.flags.all & DRAW_1000000) {
        fps = 60.0f;
        scale = 2.0f;
        rate = 0.5f;
    }
    settings = chara->files.chain;
    part = link->part;
    limitA = 0.523598671f;
    limitB = 0.08726646f;
    drag = 0.3f;
    limitC = 0.1f;
    dragWind = 0.5f;
    rest[0] = 0.0f;
    rest[1] = cosf(DEG(settings->limbAngle[part]));
    rest[2] = sinf(DEG(settings->limbAngle[part]));
    rest[3] = 0.0f;
    weight = settings->limbWeight[part];
    swing = settings->limbSwing[part];
    min = DEG(settings->limbMin[part]);
    max = DEG(settings->limbMax[part]);
    sceVu0CopyVector(old, link->turn);
    root = CharaModel_GetNode(chara, node);
    if (root == NULL) {
        return;
    }

    /* against the movement of the model and of the part */
    sceVu0CopyVector(pos, gVecZeroPoint);
    sceVu0CopyVector(move, gVecZeroPoint);
    sceVu0CopyVector(wind, gVecZeroPoint);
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
        sceVu0CopyVector(move, gVecZeroPoint);
    }
    sceVu0SubVector(pos, pos, move);

    if (D_00387AB0 != NULL) {
        StageWind *stage = D_00387AB0->wind;
        f32 length = Vec_Length(stage->dir);

        wind[0] = stage->dir[0] / length * stage->speed * 0.2f;
        wind[1] = stage->dir[1] / length * stage->speed * 0.2f;
        wind[2] = stage->dir[2] / length * stage->speed * 0.2f;
        wind[3] = 0.0f;
    } else if (chara->draw.flags.all & DRAW_1000000) {
        sceVu0CopyVector(wind, D_00344A00);
    }

    up = link->parent;
    if (up == NULL) {
        link->wind[0] = Limb_WrapAngle(link->wind[0] + rate * 0.1f);
        link->wind[1] = Limb_WrapAngle(link->wind[1] + rate * 0.23f);
        link->wind[2] = Limb_WrapAngle(link->wind[2] + rate * 0.27f);
    } else {
        link->wind[0] = Limb_WrapAngle(up->wind[0] - 0.9f);
        link->wind[1] = Limb_WrapAngle(up->wind[1] - 0.9f);
        link->wind[2] = Limb_WrapAngle(up->wind[2] - 0.9f);
    }
    sum = 0.0f;
    sum += sinf(link->wind[0]) * 0.25f + 0.25f;
    sum += sinf(link->wind[1]) * 0.125f + 0.125f;
    sum += sinf(link->wind[2]) * 0.125f + 0.125f;
    sceVu0ScaleVector(wind, wind, sum);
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
    power = Vec_Length(chara->move) * 2.0f * scale;
    power += Vec_Length(chara->push) * 4.0f;
    if (link->depth & 1) {
        link->swing[0] = Limb_WrapAngle(link->swing[0] + power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 0.9f) * rate);
        link->swing[1] = Limb_WrapAngle(link->swing[1] + power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 0.7f) * rate);
        link->swing[2] = Limb_WrapAngle(link->swing[2] + power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 1.3f) * rate);
    } else {
        link->swing[0] = Limb_WrapAngle(link->swing[0] - power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 0.9f));
        link->swing[1] = Limb_WrapAngle(link->swing[1] - power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 0.7f));
        link->swing[2] = Limb_WrapAngle(link->swing[2] - power * 0.1f * (CharaSway_GetRand(chara) * 0.3f + 1.3f));
    }
    half = 0.5f;
    sum = 0.0f;
    sum += sinf(link->swing[0]) * half;
    sum += sinf(link->swing[1]) * half;
    amount = power * swing * half;
    angleA = sum * amount;
    if (angleA < -limitA) {
        angleA = -limitA;
    }
    if (angleA > limitA) {
        angleA = 0.523598671f;
    }
    Vec_TurnAround(wind, wind, axis, angleA);
    sum = 0.0f;
    sum += sinf(link->swing[2]);
    angleB = sum * amount;
    if (angleB < -limitB) {
        angleB = -limitB;
    }
    if (angleB > limitB) {
        angleB = 0.08726646f;
    }
    Vec_TurnY(wind, wind, angleB);

    sceVu0AddVector(pos, pos, wind);
    pos[1] += weight;
    sceVu0InversMatrix(inverse, parent);
    pos[3] = 0.0f;
    sceVu0ApplyMatrix(pos, inverse, pos);
    value = Vec_Length(pos) * 0.2f;
    if (value < 0.1f) {
        value = 0.1f;
    }
    if (value > half) {
        value = half;
    }
    Quat_MoveInto(axis, rest, old);
    sceVu0Normalize(dir, pos);
    Quat_FromTwoDirs(bend, axis, dir, value);
    Quat_MoveInto(dir, axis, bend);
    Quat_FromMtx(quat, parent);
    Quat_Invert(back, quat);
    Quat_Mul(diff, back, link->last);
    Quat_MoveInto(dir, dir, diff);
    sceVu0CopyVector(link->last, quat);
    angle[0] = atan2f(rest[2], rest[1]);
    angle[1] = atan2f(dir[2], dir[1]);
    bent = Limb_WrapAngle(angle[1] - angle[0]);
    if (bent < min) {
        Vec_TurnX(dir, dir, min - bent);
    }
    if (bent > max) {
        Vec_TurnX(dir, dir, max - bent);
    }
    low = sinf(-0.1f);
    high = sinf(limitC);
    if (dir[0] < low) {
        dir[0] = low;
    }
    if (dir[0] > high) {
        dir[0] = high;
    }
    sceVu0Normalize(dir, dir);
    sceVu0Normalize(tmp, dir);
    Quat_FromTwoDirs(turn, rest, tmp, 1.0f);
    sceVu0CopyVector(root->turn, turn);
    sceVu0CopyVector(link->turn, turn);
    root->flags &= ~1;
    Quat_ToMtx(mtx, turn);
    sceVu0MulMatrix(out, parent, mtx);
}
#else
void Limb_StepLink(DrawChara *chara, SwayLink *link, VuMtx parent, VuMtx out);
__asm__(".section .lit4\n"
        ".globl D_00386F04\n"
        "D_00386F04: .word 0x40490FDA\n"
        ".globl D_00386F08\n"
        "D_00386F08: .word 0x3F060A90\n"
        ".globl D_00386F0C\n"
        "D_00386F0C: .word 0x3DB2B8C1\n"
        ".globl D_00386F10\n"
        "D_00386F10: .word 0x3E999999\n"
        ".globl D_00386F14\n"
        "D_00386F14: .word 0x44AD9C71\n"
        ".globl D_00386F18\n"
        "D_00386F18: .word 0x3E4CCCCC\n"
        ".globl D_00386F1C\n"
        "D_00386F1C: .word 0x3DCCCCCC\n"
        ".globl D_00386F20\n"
        "D_00386F20: .word 0x3E6B851E\n"
        ".globl D_00386F24\n"
        "D_00386F24: .word 0x3E8A3D70\n"
        ".globl D_00386F28\n"
        "D_00386F28: .word 0x3F666666\n"
        ".globl D_00386F2C\n"
        "D_00386F2C: .word 0x3E999999\n"
        ".globl D_00386F30\n"
        "D_00386F30: .word 0x3F666666\n"
        ".globl D_00386F34\n"
        "D_00386F34: .word 0x3DCCCCCC\n"
        ".globl D_00386F38\n"
        "D_00386F38: .word 0x3F333333\n"
        ".globl D_00386F3C\n"
        "D_00386F3C: .word 0x3FA66666\n"
        ".globl D_00386F40\n"
        "D_00386F40: .word 0x3E999999\n"
        ".globl D_00386F44\n"
        "D_00386F44: .word 0x3F666666\n"
        ".globl D_00386F48\n"
        "D_00386F48: .word 0x3DCCCCCC\n"
        ".globl D_00386F4C\n"
        "D_00386F4C: .word 0x3F333333\n"
        ".globl D_00386F50\n"
        "D_00386F50: .word 0x3FA66666\n"
        ".globl D_00386F54\n"
        "D_00386F54: .word 0x3F060A90\n"
        ".globl D_00386F58\n"
        "D_00386F58: .word 0x3DB2B8C1\n"
        ".globl D_00386F5C\n"
        "D_00386F5C: .word 0x3DCCCCCC\n"
        ".globl D_00386F60\n"
        "D_00386F60: .word 0x3E4CCCCC\n"
        ".globl D_00386F64\n"
        "D_00386F64: .word 0xBDCCCCCC\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/chara_limb", Limb_StepLink);
#endif

void Limb_Init(DrawChara *chara) {
    SwayLink *parent[LIMB_LINKS];
    s32 nodes[32];
    SwayLimb *limb = &chara->limb;
    DrawPart *mesh = chara->files.mesh;
    s32 depth = 0;
    s32 num = 0;
    s32 part;
    s32 i;

    limb->num = 0;
    for (i = 0; i < LIMB_LINKS; i++) {
        limb->link[i].part = -1;
        limb->link[i].turn[0] = 0.0f;
        limb->link[i].turn[1] = 0.0f;
        limb->link[i].turn[2] = 0.0f;
        limb->link[i].turn[3] = 1.0f;
        limb->link[i].last[0] = 0.0f;
        limb->link[i].last[1] = 0.0f;
        limb->link[i].last[2] = 0.0f;
        limb->link[i].last[3] = 1.0f;
    }
    nodes[num] = -1;
    for (;;) {
        CharaModel_GetNode(chara, mesh->id);
        num++;
        nodes[num] = mesh->id;
        part = -1;
        if (nodes[num] >= NODE_FIRST) {
            for (i = 0; i < LIMB_LINKS; i++) {
                if (chara->files.chain->limbNode[i] == nodes[num]) {
                    part = i;
                    break;
                }
            }
        }
        if (part >= 0) {
            SwayLink *link = &limb->link[limb->num];

            link->part = part;
            link->node = nodes[num];
            link->unk22 = nodes[num - 1];
            parent[depth] = link;
            link->depth = depth;
            if (depth > 0) {
                link->parent = parent[depth - 1];
            } else {
                link->parent = NULL;
            }
            limb->num++;
            depth++;
            if (mesh->popNum != 0) {
                depth -= mesh->popNum;
                if (depth < 0) {
                    depth = 0;
                }
            }
        }
        if (mesh->popNum != 0) {
            num -= mesh->popNum;
        }
        if (mesh->isLast) {
            break;
        }
        mesh = NEXT_DRAW_PART(mesh);
    }
}

void Limb_Step(DrawChara *chara) {
    VuMtx mtx[LIMB_LINKS];
    DrawNode *root;
    s32 i;

    for (i = 0; i < chara->limb.num; i++) {
        s32 part = chara->limb.link[i].part;
        s32 node = chara->limb.link[i].node;
        s32 depth = chara->limb.link[i].depth;

        if (part < 0) {
            continue;
        }
        if (depth <= 0) {
            root = CharaModel_GetNode(chara, node);
            if (root != NULL) {
                Limb_StepLink(chara, &chara->limb.link[i], root->unk40, mtx[0]);
            }
        } else {
            Limb_StepLink(chara, &chara->limb.link[i], mtx[depth - 1], mtx[depth]);
        }
    }
}
