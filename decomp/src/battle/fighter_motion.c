#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The motions of a fighter. */

#define MOTION_NUM 433

/* A part of the model (guess). */
typedef struct {
    u8 unk0[0x80];
    f32 now[8];
    f32 old[8];
} CharaNode;

/* The motion that runs. */
typedef struct {
    u8 unk0[8];
    f32 length;
    u8 unkC[4];
    f32 frame; /* 0x10 */
    f32 oldFrame;
    f32 speed;
    f32 stop; /* it stands still until this is 0 */
    f32 stopStep;
    f32 unk24;
    void *unk28;
    void *unk2C;
} CharaMotion; /* 0x30 */

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 flags;
    u8 unkAF4[0xDC];
    CharaMotion motion; /* 0xBD0 */
    u8 unkC00[0x184];
    f32 unkD84;
} CharaMoves;

#define CHARA_MOVES(fighter) ((CharaMoves *)(fighter)->chara)

s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void MotionFile_ClearMove(void *arg0, s32 arg1, s32 arg2, s32 arg3);
void MotionFile_MoveToStart(void *arg0);
void CharaMotion_Set(Chara *chara, s32 motion, s32 arg2);
void CharaMotion_SetMix(Chara *chara, s32 motion);
void CharaMotion_Borrow(Chara *chara, Chara *other, s32 motion);
void CharaMotion_UseMix(Chara *chara);
void CharaFace_Set(Chara *chara, s32 arg1, s32 arg2);
CharaNode *CharaModel_GetNode(Chara *chara, s32 idx);

/* Settings that a motion's flags ask for. */
void Motion_ApplyFlags(void *arg0, s32 motion) {
    if (arg0 == NULL) {
        return;
    }
    if (Motion_GetFlags(motion) & 0x100) {
        MotionFile_ClearMove(arg0, 1, 1, 1);
    } else if (Motion_GetFlags(motion) & 0x200) {
        MotionFile_MoveToStart(arg0);
        if (Motion_GetFlags(motion) & 2) {
            MotionFile_ClearMove(arg0, 1, 0, 0);
        }
    }
}

/* Starts a motion. */
void Fighter_StartMotion(Fighter *fighter, s32 motion) {
    if (Motion_GetFlags(motion) & 0x80) {
        CharaMotion_Borrow(fighter->baseChara, Fighter_Get(Fighter_GetOtherSide(fighter))->baseChara, motion);
    } else {
        CharaMotion_Set(fighter->baseChara, motion, 1);
    }
    CHARA_MOVES(fighter)->flags &= ~0x20;
    CHARA_MOVES(fighter)->flags &= ~0x40;
    if (Fighter_IsBit(fighter, 2, 0x600000)) {
        CharaFace_Set(fighter->chara, 0, 0);
    }
    Fighter_SetBit(fighter, 2, 0x200000, 0);
    Fighter_SetBit(fighter, 2, 0x400000, 0);
    Fighter_SetBit(fighter, 9, 0x100000, 0);
    Motion_ApplyFlags(CHARA_MOVES(fighter)->motion.unk28, motion);
    Fighter_SetBit(fighter, 2, 0x71, 0);
    Fighter_SetBit(fighter, 2, 2, 1);
    fighter->nextMotion = -1;
    fighter->motion = motion;
}

void Fighter_ReplaceMotion(Fighter *fighter, s32 motion) {
    CharaMotion_Set(fighter->baseChara, motion, 0);
    Motion_ApplyFlags(CHARA_MOVES(fighter)->motion.unk28, motion);
    Fighter_SetBit(fighter, 2, 0x71, 0);
    Fighter_SetBit(fighter, 2, 4, 1);
    fighter->nextMotion = -1;
    fighter->motion = motion;
}

/* Changes to the motion that Fighter_SetMixMotion set. */
void Fighter_UseMixMotion(Fighter *fighter) {
    CharaMotion_UseMix(fighter->baseChara);
    fighter->motion = fighter->mixMotion;
    CHARA_MOVES(fighter)->flags &= ~0x20;
    CHARA_MOVES(fighter)->flags &= ~0x40;
    Fighter_SetBit(fighter, 2, 0x71, 0);
    Fighter_SetBit(fighter, 2, 2, 1);
}

void Fighter_SetMixMotion(Fighter *fighter, s32 motion) {
    if (fighter->mixMotion != motion) {
        CharaMotion_SetMix(fighter->baseChara, motion);
        Motion_ApplyFlags(CHARA_MOVES(fighter)->motion.unk2C, motion);
    }
    fighter->mixMotion = motion;
}

void Fighter_SetMixRate(Fighter *fighter, f32 arg1) {
    CHARA_MOVES(fighter)->motion.unk24 = arg1;
}

void Fighter_SetNextMotion(Fighter *fighter, s32 motion) {
    Fighter_SetBit(fighter, 2, 0x10, 1);
    fighter->nextMotion = motion;
}

void Fighter_SetReplaceMotion(Fighter *fighter, s32 motion) {
    Fighter_SetBit(fighter, 2, 0x20, 1);
    fighter->nextMotion = motion;
}

void Fighter_AskBlend(Fighter *fighter, f32 arg1) {
    Fighter_SetBit(fighter, 2, 8, 1);
    fighter->blendTime = arg1;
}

/* Marks a part of the model for Fighter_ApplyNodeSkips. */
void Fighter_SkipNodeBlend(Fighter *fighter, s32 idx) {
    fighter->unk8F4[idx / 8] |= 1 << (idx % 8);
}

void Fighter_SkipBlend(Fighter *fighter) {
    Fighter_AskBlend(fighter, 0.0f);
}

/* Lets every marked part forget where it was, and clears the marks. */
void Fighter_ApplyNodeSkips(Fighter *fighter) {
    s32 i;
    s32 bit;

    for (i = 0; i < sizeof(fighter->unk8F4); i++) {
        if (fighter->unk8F4[i] == 0) {
            continue;
        }
        for (bit = 0; bit < 8; bit++) {
            if ((fighter->unk8F4[i] >> bit) & 1) {
                CharaNode *node = CharaModel_GetNode(fighter->chara, i * 8 + bit);

                if (node != NULL) {
                    node->old[0] = node->now[0];
                    node->old[1] = node->now[1];
                    node->old[2] = node->now[2];
                    node->old[3] = node->now[3];
                    node->old[4] = node->now[4];
                    node->old[5] = node->now[5];
                    node->old[6] = node->now[6];
                    node->old[7] = node->now[7];
                }
            }
        }
    }
    memset(fighter->unk8F4, 0, sizeof(fighter->unk8F4));
}

void Fighter_AskMixMotion(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x40, 1);
}

/* Moves the motion on by one picture. Returns 1 at its end. Bit 0 of `flags`: not while it is stopped. */
s32 Fighter_StepMotion(Fighter *fighter, s32 flags) {
    CharaMotion *motion = &CHARA_MOVES(fighter)->motion;
    s32 isEnd = 0;

    motion->stop -= motion->stopStep;
    if (motion->stop < 0.0f) {
        motion->stop = 0.0f;
        Fighter_SetBit(fighter, 2, 0x200, 0);
    } else {
        Fighter_SetBit(fighter, 2, 0x200, 1);
    }
    motion->oldFrame = motion->frame;
    if (!(flags & 1) || motion->stop == 0.0f) {
        motion->frame += motion->speed;
        if (motion->frame >= motion->length) {
            Fighter_SetBit(fighter, 2, 1, 1);
            motion->frame = motion->length;
            isEnd = 1;
        }
    }
    return isEnd;
}

/* The same, and asks for the next motion at the end. */
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags) {
    s32 isEnd = Fighter_StepMotion(fighter, flags);

    if (isEnd) {
        Fighter_SetNextMotion(fighter, next);
        Fighter_SetBit(fighter, 2, 1, 0);
    }
    return isEnd;
}

/* Moves a motion on that begins again at its end. */
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags) {
    CharaMotion *motion = &CHARA_MOVES(fighter)->motion;

    motion->stop -= motion->stopStep;
    if (motion->stop < 0.0f) {
        motion->stop = 0.0f;
        Fighter_SetBit(fighter, 2, 0x200, 0);
    } else {
        Fighter_SetBit(fighter, 2, 0x200, 1);
    }
    motion->oldFrame = motion->frame;
    if (!(flags & 1) || motion->stop == 0.0f) {
        motion->frame += 2.0f;
        if (motion->frame >= motion->length) {
            motion->frame = 0.0f;
        }
    }
}

/* Whether the motion passed this part of its length in this picture. */
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate) {
    CharaMotion *motion = &CHARA_MOVES(fighter)->motion;
    f32 frame = motion->length * rate;

    if (motion->frame >= motion->oldFrame) {
        if (motion->oldFrame <= frame && frame < motion->frame) {
            return 1;
        }
    } else if (motion->oldFrame <= frame || frame < motion->frame) {
        return 1;
    }
    return 0;
}

s32 Fighter_IsMotionAtFrame(Fighter *fighter, f32 frame) {
    CharaMotion *motion = &CHARA_MOVES(fighter)->motion;

    if (motion->frame >= motion->oldFrame) {
        if (motion->oldFrame <= frame && frame < motion->frame) {
            return 1;
        }
    } else if (motion->oldFrame <= frame || frame < motion->frame) {
        return 1;
    }
    return 0;
}

/* Whether this motion is at its end. */
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion) {
    if (Fighter_GetMotion(fighter) == motion && Fighter_IsBit(fighter, 2, 1)) {
        return 1;
    }
    return 0;
}

s32 Fighter_IsMotionNew(Fighter *fighter) {
    return Fighter_IsBit(fighter, 2, 2) != 0;
}

f32 Fighter_GetMotionFrame(Fighter *fighter) {
    return CHARA_MOVES(fighter)->motion.frame;
}

f32 Fighter_GetMotionRate(Fighter *fighter) {
    CharaMotion *motion = &CHARA_MOVES(fighter)->motion;

    return motion->frame / motion->length;
}

f32 Fighter_GetMotionLength(Fighter *fighter) {
    return CHARA_MOVES(fighter)->motion.length;
}

f32 Fighter_GetMotionSpeed(Fighter *fighter) {
    return CHARA_MOVES(fighter)->motion.speed;
}

void Fighter_SetMotionSpeed(Fighter *fighter, f32 speed) {
    CHARA_MOVES(fighter)->motion.speed = speed;
}

f32 func_001FA370(Fighter *fighter) {
    return CHARA_MOVES(fighter)->unkD84;
}

void func_001FA380(Fighter *fighter, f32 arg1) {
    CHARA_MOVES(fighter)->unkD84 = arg1;
}

s32 Fighter_GetMotion(Fighter *fighter) {
    return fighter->motion;
}

s32 Fighter_GetNextMotion(Fighter *fighter) {
    return fighter->nextMotion;
}

s32 Fighter_GetOldMotion(Fighter *fighter) {
    return fighter->oldMotion;
}

s32 Motion_GetFlags(s32 motion) {
    if (motion >= MOTION_NUM) {
        return 0;
    }
    return gFighterSys->unk14[motion];
}
