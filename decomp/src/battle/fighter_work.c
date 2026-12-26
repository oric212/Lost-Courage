#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "game/game_work.h"
#include "sys/vu0.h"

/* The fighters, their bits, and where they are put. */

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define NODE_ROOT 0
#define NODE_BODY 47
#define NODE_POS 3 /* the vector with its place */
#define MODE_4 4 /* BattleSetup.mode */
#define KIND_NUM 21

/* The rest of FighterBody.unk60 and FighterBody.unkC4. */
#define BODY_60(body) ((f32 *)&(body)->unk60[0])
#define BODY_70(body) ((f32 *)&(body)->unk60[0x10])
#define BODY_80(body) ((f32 *)&(body)->unk60[0x20])
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)
#define BODY_90(body) ((f32 *)&(body)->unk60[0x30])

#define LOOK_POS(fighter) ((f32 *)&(fighter)->unk910[0])
#define LOOK_HEIGHT(fighter) (*(f32 *)&(fighter)->unk910[0x20])

s32 Fighter_GetMotion(Fighter *fighter);
f32 Fighter_GetMotionFrame(Fighter *fighter);
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
void Fighter_AddHealth(Fighter *fighter, s32 value);
void Fighter_AddKi(Fighter *fighter, s32 value);
s32 Fighter_DrainKi(Fighter *fighter, s32 value);
f32 Side_GetHeight(s32 side); /* the height of the fighter */
f32 Side_GetSceneTime(s32 side);
s32 Side_IsInHitScene(s32 side);
s32 Fighter_GetOtherSide(Fighter *fighter);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time);
void Tech_GetPlace(Fighter *fighter, s32 arg1, s32 arg2, f32 *pos, f32 *angles);
s32 Large_GetFlags(Fighter *fighter, s32 attack);
s32 CharaMotion_HasMark(Chara *chara, u64 mark);
void PoseChara_ResetSphere(Chara *chara);
void CharaPose_MakeMatrix(Chara *chara);
VuVec *CharaModel_GetNode(Chara *chara, s32 node); /* the vectors of a part of the model */
s32 StageZone_FindNear(s32 zone, f32 *pos); /* the zone of a place */
s32 Stage_GetStart(s32 side, f32 *pos, f32 *angles, u8 arg3); /* gives the zone */
s32 Stage_GetStartAgain(f32 *pos, f32 *angles);
void Quat_ToEuler(f32 *angle, f32 *in);
f32 Vec_Length(f32 *v); /* length */
void sceVu0RotMatrixX(VuMtx out, VuMtx in, f32 angle); /* sceVu0RotMatrixX (guess) */

/* Brings an angle back between -PI and PI. */
f32 Angle_Wrap(f32 angle) {
    if (angle < -PI) {
        angle += TWO_PI;
    }
    if (angle > PI) {
        angle -= TWO_PI;
    }
    return angle;
}

void Angle_Wrap3(f32 *out, f32 *in) {
    out[0] = Angle_Wrap(in[0]);
    out[1] = Angle_Wrap(in[1]);
    out[2] = Angle_Wrap(in[2]);
}

s32 Fighter_GetNum(void) {
    if (gFighterSys == NULL) {
        return 0;
    }
    return gFighterSys->num;
}

Fighter *Fighter_Get(s32 side) {
    return &gFighterSys->fighter[side];
}

/* The same with the sides exchanged while a flag is set. */
Fighter *Fighter_GetOfView(s32 side) {
    s32 idx = (gFighterSys->flags & 1) ? side == 0 : side;

    return &gFighterSys->fighter[idx];
}

FighterBody *Fighter_GetBody(Fighter *fighter) {
    return &fighter->body[0];
}

/* The state before; the one before that while a bit is set. */
FighterBody *Fighter_GetOldBody(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 1, 0x100)) {
        return &fighter->body[2];
    }
    return &fighter->body[1];
}

s32 Fighter_IsBit(Fighter *fighter, s32 word, s32 bit) {
    return (fighter->input.unk0[word] & bit) != 0;
}

/* Was it set before? */
s32 Fighter_WasBit(Fighter *fighter, s32 word, s32 bit) {
    s32 old;

    if (fighter->input.unk44[word] & bit) {
        old = fighter->prevInput.unk0[word];
    } else {
        old = fighter->oldInput.unk0[word];
    }
    return (old & bit) != 0;
}

/* Is it set now and was not before? */
s32 Fighter_IsBitNew(Fighter *fighter, s32 word, s32 bit) {
    s32 bits[2];

    bits[0] = fighter->input.unk0[word];
    if (fighter->input.unk44[word] & bit) {
        bits[1] = fighter->prevInput.unk0[word];
    } else {
        bits[1] = fighter->oldInput.unk0[word];
    }
    return (bits[0] & ~bits[1] & bit) != 0;
}

void Fighter_SetBit(Fighter *fighter, s32 word, s32 bit, s32 isOn) {
    if ((u8)isOn) {
        fighter->input.unk0[word] |= bit;
    } else {
        fighter->input.unk0[word] &= ~bit;
    }
    fighter->input.unk44[word] |= bit;
}

/* Collects what the player does until all of the current group is done (guess: a lesson of the training). */
void Fighter_NoteLesson(Fighter *fighter, s32 bits) {
    s32 kind[KIND_NUM] = {
        0x7, 0x38, 0xC0, 0x300, 0x400, 0x800, 0x1000,
        0x6000, 0x18000, 0x20000, 0x40000, 0x80000, 0x100000, 0x200000,
        0x400000, 0x800000, 0x1000000, 0x2000000, 0x4000000, 0x8000000, 0x10000000,
    };

    if (gBattle->setup.mode == MODE_4) {
        if (Fighter_IsBit(fighter, 0, 0x400000)) {
            if ((u32)gGameWork->unk478.unkC < KIND_NUM) {
                bits &= kind[gGameWork->unk478.unkC];
                bits &= ~fighter->lessonBits;
                fighter->input.unkC0 |= bits;
                fighter->lessonBits |= bits;
                if (fighter->lessonBits == kind[gGameWork->unk478.unkC]) {
                    fighter->isLessonDone = 1;
                }
            }
        }
    }
}

void Fighter_FlipBit(Fighter *fighter, s32 word, s32 bit) {
    fighter->input.unk0[word] ^= bit;
}

/* Takes the place and the angles from the model. */
void Fighter_ReadPlace(Fighter *fighter) {
    VuVec *node;

    sceVu0SubVector(Fighter_GetBody(fighter)->pos, fighter->chara->coord.unk20, BODY_60(Fighter_GetBody(fighter)));
    sceVu0CopyVector(Fighter_GetBody(fighter)->angle, (f32 *)fighter->chara->coord.unk10);
    node = CharaModel_GetNode(fighter->chara, NODE_ROOT);
    sceVu0CopyVector(BODY_70(Fighter_GetBody(fighter)), node[8]);
    sceVu0CopyVector(BODY_80(Fighter_GetBody(fighter)), node[9]);
    Quat_ToEuler(BODY_90(Fighter_GetBody(fighter)), BODY_80(Fighter_GetBody(fighter)));
}

/* Gives them to the model. */
void Fighter_WritePlace(Fighter *fighter, u8 isMoved) {
    VuVec old;
    s32 isTurned;

    sceVu0CopyVector(old, fighter->chara->coord.pos);
    sceVu0AddVector(fighter->chara->coord.pos, Fighter_GetBody(fighter)->pos, BODY_60(Fighter_GetBody(fighter)));
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, Fighter_GetBody(fighter)->angle);
    isTurned = 0;
    if (!Fighter_IsBit(fighter, 2, 2)) {
        isTurned = 1;
    }
    if (Fighter_IsBit(fighter, 2, 0x400)) {
        isTurned = 1;
    }
    if (!isMoved) {
        isTurned = 1;
    }
    {
    if (isTurned) {
        VuMtx mtx;
        VuVec move;

        sceVu0UnitMatrix(mtx);
        sceVu0RotMatrixY(mtx, mtx, PI);
        sceVu0RotMatrixY(mtx, mtx, ((f32 *)fighter->chara->coord.unk10)[1]);
        sceVu0RotMatrixX(mtx, mtx, ((f32 *)fighter->chara->coord.unk10)[0]);
        sceVu0RotMatrixZ(mtx, mtx, ((f32 *)fighter->chara->coord.unk10)[2]);
        sceVu0ApplyMatrix(move, mtx, BODY_70(Fighter_GetBody(fighter)));
        sceVu0SubVector(fighter->chara->coord.pos, fighter->chara->coord.pos, move);
    }
    }
    {
        VuVec way;

        sceVu0SubVector(way, fighter->chara->coord.pos, old);
        if (Vec_Length(way) < 0.001f) {
            sceVu0CopyVector(fighter->chara->coord.pos, old);
        }
    }
    CharaPose_MakeMatrix(fighter->chara);
}

/* Keeps the place, to come back to it. */
void Fighter_SaveStart(Fighter *fighter) {
    sceVu0CopyVector(fighter->startPos, Fighter_GetBody(fighter)->pos);
    sceVu0CopyVector(fighter->startDir, Fighter_GetBody(fighter)->angle);
    if (fighter->chara->body.oldSphere != NULL) {
        sceVu0CopyVector(fighter->unk970, fighter->chara->body.oldSphere->pos);
    } else {
        sceVu0CopyVector(fighter->unk970, fighter->chara->body.sphere->pos);
    }
}

void Fighter_SetStart(Fighter *fighter, f32 *pos, f32 *angles, f32 *center) {
    sceVu0CopyVector(fighter->startPos, pos);
    sceVu0CopyVector(fighter->startDir, angles);
    sceVu0CopyVector(fighter->unk970, center);
}

void Fighter_SetStartCenter(Fighter *fighter, f32 *center) {
    sceVu0CopyVector(fighter->unk970, center);
}

/* Lets the place that the camera looks at (guess) follow the body. */
void Fighter_UpdateLook(Fighter *fighter) {
    if (!(gBattle->flags & 0x3800)) {
        VuVec move;
        VuVec way;
        VuVec *node = CharaModel_GetNode(fighter->chara, NODE_BODY);

        LOOK_HEIGHT(fighter) += (fighter->chara->coord.unk20[1] - node[NODE_POS][1] - LOOK_HEIGHT(fighter)) * 0.2f;
        sceVu0SubVector(way, fighter->chara->coord.unk20, node[NODE_POS]);
        sceVu0SubVector(move, way, LOOK_POS(fighter));
        sceVu0ScaleVector(move, move, 0.2f);
        sceVu0AddVector(LOOK_POS(fighter), LOOK_POS(fighter), move);
    }
}

/* Deals the damage of throws and of attacks that take health or ki, bit by bit. */
void Fighter_DealPartDamage(void) {
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter;
        Fighter *other;
        s32 isDue;
        s32 frame;

        if (Side_IsFrozen(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        other = Fighter_Get(Fighter_GetOtherSide(fighter));
        if (CharaMotion_HasMark(fighter->chara, 0x200000000)) {
            s32 attack = -1;

            switch (Fighter_GetState(fighter)) {
            case 0:
                break;
            case 0xC1:
            case 0xCD:
                attack = 2;
                break;
            case 0xC2:
            case 0xCE:
                attack = 3;
                break;
            case 0xC3:
            case 0xCF:
                attack = 4;
                break;
            }
            if (fighter->hitDamageLeft > 0 && fighter->hitsLeft > 0) {
                s32 isShown;

                if (fighter->hitsLeft >= 2) {
                    Fighter_TakeHealth(other, fighter->hitDamageStep, fighter->hitDamageBits);
                    fighter->hitDamageLeft -= fighter->hitDamageStep;
                    Fighter_Shake(fighter, 1.0f, 0.1f);
                    Fighter_Shake(other, 1.0f, 0.1f);
                } else {
                    Fighter_TakeHealth(other, fighter->hitDamageLeft, fighter->hitDamageBits);
                    fighter->hitDamageLeft = 0;
                    Fighter_Shake(fighter, 1.0f, 0.3f);
                    Fighter_Shake(other, 1.0f, 0.3f);
                }
                fighter->hitsLeft--;
                isShown = 1;
                if (attack >= 0) {
                    if (Large_GetFlags(fighter, attack) & 0x20000000) {
                        isShown = 0;
                    } else {
                        isShown = 1;
                    }
                }
                if (isShown) {
                    other->unkB78 = 10;
                }
            }
        }
        isDue = 0;
        frame = 0;
        if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & 8) && !(Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x10)) {
            isDue = 1;
            frame = Fighter_GetMotionFrame(fighter);
        }
        if (Side_IsInHitScene(fighter->side)) {
            isDue = 1;
            frame = Side_GetSceneTime(fighter->side);
        }
        if (isDue && fighter->unk9F0 < frame) {
            if (fighter->healthStealLeft > 0) {
                s32 value = fighter->healthStealStep;

                if (value < fighter->healthStealLeft) {
                    fighter->healthStealLeft -= value;
                } else {
                    value = fighter->healthStealLeft;
                    fighter->healthStealLeft = 0;
                }
                Fighter_AddHealth(fighter, Fighter_TakeHealth(other, value, fighter->hitDamageBits | 0xB));
                other->unkB78 = 10;
            }
            if (fighter->kiStealLeft > 0) {
                s32 value = fighter->kiStealStep;

                if (value < fighter->kiStealLeft) {
                    fighter->kiStealLeft -= value;
                } else {
                    value = fighter->kiStealLeft;
                    fighter->kiStealLeft = 0;
                }
                Fighter_AddKi(fighter, Fighter_DrainKi(other, value));
                other->unkB78 = 10;
            }
        }
        if (Fighter_IsBit(fighter, 5, 0x100)) {
            if (fighter->hitDamageLeft > 0) {
                Fighter_TakeHealth(other, fighter->hitDamageLeft, fighter->hitDamageBits);
            }
            fighter->hitDamage = 0;
            fighter->hitDamageLeft = 0;
            fighter->hitsLeft = 0;
            fighter->hitDamageStep = 0;
            fighter->hitDamageBits = 0;
            fighter->healthSteal = 0;
            fighter->healthStealLeft = 0;
            fighter->healthStealStep = 0;
            fighter->kiSteal = 0;
            fighter->kiStealLeft = 0;
            fighter->kiStealStep = 0;
            fighter->unk9F0 = 0;
        }
    }
}

/* Puts the fighter on one of the stage's places. */
void Fighter_PutAtStart(Fighter *fighter, s32 kind) {
    VuVec pos;
    VuVec angles;
    s32 zone = 0;

    switch (kind) {
    case 0:
        zone = Stage_GetStart(fighter->side, pos, angles, 0);
        break;
    case 1:
        zone = Stage_GetStartAgain(pos, angles);
        break;
    case 2:
        zone = Stage_GetStart(fighter->side, pos, angles, 1);
        break;
    }
    sceVu0CopyVector(Fighter_GetBody(fighter)->pos, pos);
    sceVu0CopyVector(Fighter_GetBody(fighter)->angle, angles);
    sceVu0CopyVector(fighter->chara->coord.pos, pos);
    sceVu0CopyVector(fighter->chara->coord.unk20, pos);
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, angles);
    fighter->chara->coord.zone = zone;
    Fighter_GetBody(fighter)->yaw = angles[1];
    Fighter_GetBody(fighter)->pitch = 0.0f;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    fighter->unk180[0] = pos[0];
    fighter->unk180[1] = pos[1] - Side_GetHeight(fighter->side);
    fighter->unk180[2] = pos[2];
    fighter->unk150 = angles[1];
    PoseChara_ResetSphere(fighter->chara);
}

/* Asks for a place from the file of an attack: of the fighter's own or of the other one's. */
void Fighter_AskPlace(Fighter *fighter, s32 arg1, s32 arg2, u8 isOwn) {
    VuVec pos;
    VuVec angles;

    if (isOwn) {
        Tech_GetPlace(fighter, arg1, arg2, pos, angles);
    } else {
        Tech_GetPlace(Fighter_Get(Fighter_GetOtherSide(fighter)), arg1, arg2, pos, angles);
    }
    sceVu0CopyVector(fighter->unkA50, pos);
    sceVu0CopyVector(fighter->unkA60, angles);
    Fighter_SetBit(fighter, 7, 0x40, 1);
}

/* Moves the model at once. */
#define PUT_FIGHTER(fighter, pos, angles, zone_) \
    sceVu0CopyVector(fighter->chara->coord.pos, pos); \
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, angles); \
    fighter->chara->coord.zone = zone_; \
    Fighter_GetBody(fighter)->yaw = angles[1]; \
    Fighter_GetBody(fighter)->pitch = 0.0f; \
    fighter->unk150 = angles[1]; \
    PoseChara_ResetSphere(fighter->chara); \
    CharaPose_MakeMatrix(fighter->chara);

/* To the place that was asked for. */
void Fighter_GoToAskedPlace(Fighter *fighter) {
    VuVec pos;
    VuVec angles;
    s32 zone;

    if (Fighter_IsBit(fighter, 7, 0x40)) {
        sceVu0CopyVector(pos, fighter->unkA50);
        sceVu0CopyVector(angles, fighter->unkA60);
        zone = StageZone_FindNear(-1, pos);
        PUT_FIGHTER(fighter, pos, angles, zone)
        Fighter_SetBit(fighter, 7, 0x40, 0);
    }
}

void Fighter_GoToStartAgain(Fighter *fighter) {
    VuVec pos;
    VuVec angles;
    s32 zone;

    if (Fighter_IsBit(fighter, 9, 0x400000)) {
        zone = Stage_GetStartAgain(pos, angles);
        PUT_FIGHTER(fighter, pos, angles, zone)
        Fighter_SetBit(fighter, 9, 0x400000, 0);
    }
}

void Fighter_GoToStartAlone(Fighter *fighter) {
    VuVec pos;
    VuVec angles;
    s32 zone;

    if (Fighter_IsBit(fighter, 9, 0x1000000)) {
        zone = Stage_GetStart(fighter->side, pos, angles, 1);
        PUT_FIGHTER(fighter, pos, angles, zone)
        Fighter_SetBit(fighter, 9, 0x1000000, 0);
    }
}

/* Back to the place that was kept. */
void Fighter_GoBackToStart(Fighter *fighter) {
    VuVec pos;
    VuVec angles;
    s32 zone;

    if (Fighter_IsBit(fighter, 9, 0x800000)) {
        sceVu0CopyVector(pos, fighter->startPos);
        sceVu0CopyVector(angles, fighter->startDir);
        zone = StageZone_FindNear(-1, pos);
        PUT_FIGHTER(fighter, pos, angles, zone)
        Fighter_SetBit(fighter, 9, 0x800000, 0);
    }
}
