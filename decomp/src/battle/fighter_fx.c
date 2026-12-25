#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/effect.h"
#include "battle/fighter.h"
#include "battle/focus_lines.h"
#include "battle/shot.h"
#include "gfx/bubble.h"
#include "gfx/water.h"
#include "sys/adx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * What the fighters do shows here: bits of FighterInput.unk88 and marks in the character's motions start and end
 * auras, blasts, bursts, dust, sounds and the shaking of the controller.
 */

#define PI 3.1415926f

#define FX_BIT(n) (1LL << (n))

/* The motion gives a mark at this time. */
#define HAS_MARK(chara, mark) CharaMotion_HasMark(chara, mark)

/* Bits of a motion, Motion_GetFlags. */
#define MOTION_8 0x8
#define MOTION_ON_OTHER 0x10 /* guess: what it does shows on the other fighter */

/* FxChara.flags */
#define CHARA_FLAG_2 0x2
#define CHARA_FLAG_20 0x20
#define CHARA_FLAG_40 0x40
#define CHARA_FLAG_40000 0x40000

/* EffectBlast.look, what a charge is made of. */
#define LOOK_7 7
#define LOOK_OBJ_A 0xE
#define LOOK_OBJ_B 0xF
#define LOOK_DISC 0x10
#define LOOK_THROWN 0x11

/* Points of the fighter. */
#define NODE_FOOT_L 0xB /* guess */
#define NODE_FOOT_R 0xF /* guess */
#define NODE_2E 0x2E

#define VOICE_VOLUME -40

#define BLAST_TURN_MAX 0.75f
#define BLAST_TURN_MIN 0.2f

/* Another view of Chara. */
typedef struct {
    s32 unk0;
    s32 num; /* of the character */
    u8 unk8[0x9F8];
    VuMtx mtx; /* 0xA00 */
    u8 unkA40[0xB0];
    s32 flags; /* 0xAF0 */
} FxChara;

#define FX_CHARA(fighter) ((FxChara *)(fighter)->chara)

/* The hand of a fighter who prepares an attack, see charge_fx.c. */
typedef struct {
    VuVec pos;
    s32 side; /* 0x10 */
    s32 node;
    s32 color;
    f32 size;
} ChargeFxParam; /* 0x20 */

/* A part of the model. */
typedef struct {
    u8 unk0[0x30];
    VuVec pos;
} FxNode;

s32 Aura_Command(s32 side, s32 command);
void Aura_SetAlphaMax(s32 side, f32 alphaMax);
void BlastObj_Create(EffectBlast *param);
void BodyRing_Start(s32 side);
s32 BodySpark_Start(s32 side, u8 kind);
EftTask *CharaBurst_Start(u8 kind, f32 *pos, s32 side);
s32 ChargeFx_Create(ChargeFxParam *param);
s32 DashAura_Command(s32 side, s32 command);
s32 EftStreak_AddBody(s32 side);
s32 EftStreak_AddBurst(s32 side, f32 *dir, s32 node);
EftTask *KiBlast_Create(EffectBlast *param);
s32 KiDisc_CreateHeld(s32 side, s32 node, s32 kind, u8 isRight);
void KiDisc_ThrowHeld(EffectBlast *blast);
void LimbFx_Start(f32 *pos, f32 *dir, s32 color, s32 side);
void LimbFx_Stop(s32 side);
void NodeSwarm_Begin(s32 side);
void NodeSwarm_End(s32 side);
void SideSwarm_Start(s32 side);
void SideSwarm_Stop(s32 side);
void SolarFlare_End(void);
void SolarFlare_Start(s32 side);
s32 StageFx_AddHitLit(s32 side, f32 *dir, u8 size, f32 light);
s32 StageFx_AddRingsLit(f32 *pos, f32 *dir, s32 side, f32 light);
s32 StageFx_AddStepLit(f32 *pos, f32 scale, f32 light);
s32 StageFx_SetLimbDustLit(s32 side, u8 isOff, f32 light);
s32 StageFx_SetWakeLit(s32 side, u8 isOff, f32 light);
s32 StageFx_StartTimerLit(s32 side, f32 light);
void Thrown_CreateBlast(EffectBlast *blast);
void TwinFx_Start(s32 side, s32 color);
void Voice_Play(s32 id, s32 volume);

s32 Fighter_GetMotion(Fighter *fighter); /* its motion */
f32 Fighter_GetMotionFrame(Fighter *fighter);
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
s32 Melee_PickSound(s32 strength); /* number of a sound, or -1 */
void FighterFx_UpdateVanish(Fighter *fighter);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_IsUsingBlast(s32 side);
s32 Side_IsInHitScene(s32 side);
s32 Side_IsUsingSkill(s32 side);
void Side_SetFadeLight(s32 side, u8 arg1);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void Sound_PlayAt(f32 *pos, s32 id); /* a sound */
void Fighter_AskCry(Fighter *fighter, s32 num);
void Sound_PlayCryAt(f32 *pos, s32 id, f32 arg2, f32 arg3);
void Fighter_AskLine(Fighter *fighter, s32 id);
void Fighter_GetOtherPos(Fighter *fighter, f32 *pos); /* of the other fighter */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
f32 Fighter_GetOtherDist(Fighter *fighter); /* how far away the other one is */
f32 Fighter_GetOtherRadius(Fighter *fighter);
s32 Fighter_GetOtherFlags38(Fighter *fighter);
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 Fighter_WasBit(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
void Fighter_FlipBit(Fighter *fighter, s32 word, s32 bit);
s32 Fighter_GetTechNum(Fighter *fighter);
s32 Fighter_GetRushStep(Fighter *fighter);
s32 FightRand_Bits(void);
f32 FightRand_Float(void); /* 0 to 1, at random */
s32 FightClock_Mod(s32 num);
void Fighter_ShakeSmall(Fighter *fighter, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 arg1);
f32 Fighter_GetGroundDist(Fighter *fighter); /* height above the ground */
s32 Melee_GetFlags(Fighter *fighter); /* bits of its attack */
s32 Melee_GetBurst(Fighter *fighter);
s32 Melee_GetSound(Fighter *fighter);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags38(Fighter *fighter);
s32 Fighter_GetShotKind(Fighter *fighter);
s32 Shot_GetFlags(Fighter *fighter);
f32 Shot_GetSpeed(Fighter *fighter);
f32 Shot_GetTurn(Fighter *fighter);
f32 Shot_GetTime(Fighter *fighter);
s32 Shot_GetSpread(Fighter *fighter);
s32 Shot_GetLook(Fighter *fighter);
s32 Shot_GetColor(Fighter *fighter);
s32 Shot_GetNum(Fighter *fighter);
f32 Shot_GetSize(Fighter *fighter);
f32 Shot_GetTrailTime(Fighter *fighter);
s32 Large_GetFlags(Fighter *fighter, s32 arg1);
f32 Large_GetTime(Fighter *fighter, s32 slot);
f32 Large_GetSpeed(Fighter *fighter, s32 slot);
f32 Large_GetTurn(Fighter *fighter, s32 slot);
s32 Large_GetFadeStep(Fighter *fighter, s32 arg1);
f32 Large_GetSize(Fighter *fighter, s32 slot);
s32 Small_GetKind(Fighter *fighter, s32 arg1);
f32 Small_GetSize(Fighter *fighter, s32 slot);
f32 Small_GetSpeed(Fighter *fighter, s32 slot);
s32 CharaMotion_HasMark(Chara *chara, u64 mark);
s32 CharaMotion_GetMarkNodes(Chara *chara, u64 mark); /* the parts of the body it is for, one bit for each */
s32 NodeMask_GetNode(s32 bit); /* from a part's bit to its number */
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3);
void CharaPose_GetMove(Chara *chara, f32 *pos, s32 node);
void CharaDraw_StartWhite(Chara *chara);
void CharaDraw_SetRatioA8(Chara *chara, s32 value, s32 max);
void CharaFace_Set(Chara *chara, s32 arg1, s32 arg2);
FxNode *CharaModel_GetNode(Chara *chara, s32 node);
s32 CharaModel_GetNodeKind(s32 node); /* on which side of the body it is */
f32 CharaModel_GetLightRate(Chara *chara);
void CharaSway_Push(Chara *chara, f32 *dir, f32 max);
s32 Stage_GetWater(f32 *height); /* of the water */
void FxFade_Start(s32 arg0, s32 arg1, f32 arg2);
void DashBlur_SetDir(s32 side, f32 *dir, u8 isInView);
void DashBlur_SetColorMiddle(s32 idx, s32 r, s32 g, s32 b, u8 alpha);
void DashBlur_SetColorRing(s32 idx, s32 r, s32 g, s32 b, u8 alpha);
void DashBlur_SetColorEdge(s32 idx, s32 r, s32 g, s32 b, u8 alpha);
f32 Vec_Length(f32 *v); /* length */
void Vec_TurnAround(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */
void Vec_TurnY(f32 *out, f32 *in, f32 angle); /* turns it sideways (guess) */
f32 fabsf(f32 x); /* built in */

/* The aura grows with the ki, or as the motion wants it. */
void FighterFx_UpdateAura(Fighter *fighter) {
    s64 now = fighter->input.fxBits;
    s64 prev = fighter->prevInput.fxBits;
    s64 ended = prev & ~now;
    s64 begun = now & ~prev;
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    f32 rate;

    if (gauge->kiMax > 0) {
        rate = (f32)gauge->ki / gauge->kiMax;
        if (rate < 0.5f) {
            rate = 0.0f;
        }
    } else {
        rate = 0.0f;
    }
    if (CharaInfo_GetFlags30(fighter) & 0x10) {
        rate = 0.0f;
    }
    if (FX_CHARA(fighter)->flags & CHARA_FLAG_40000) {
        rate = 1.0f;
    }
    if (Side_IsInHitScene(fighter->side)) {
        s32 flags = Motion_GetFlags(Fighter_GetMotion(fighter));
        s32 num = Fighter_GetTechNum(fighter);

        if (flags & MOTION_ON_OTHER) {
            if (Large_GetFlags(Fighter_Get(Fighter_GetOtherSide(fighter)), num) & 0x4000) {
                rate = 0.0f;
                Aura_Command(fighter->side, 7);
            }
        } else if (Large_GetFlags(fighter, num) & 0x2000) {
            rate = 0.0f;
            Aura_Command(fighter->side, 7);
        }
    }
    if (now & 0x10000) {
        rate = 0.0f;
        Aura_Command(fighter->side, 7);
    }
    if (rate > 0.0f) {
        Aura_Command(fighter->side, 0);
        Aura_SetAlphaMax(fighter->side, rate);
    } else {
        Aura_Command(fighter->side, 1);
    }
    if (!(CharaInfo_GetFlags30(fighter) & 0x10)) {
        if (begun & 0x40) {
            Aura_Command(fighter->side, 2);
            if (CharaInfo_GetFlags38(fighter) & 0x100) {
                NodeSwarm_Begin(fighter->side);
            }
        }
        if (ended & 0x40) {
            Aura_Command(fighter->side, 3);
            if (CharaInfo_GetFlags38(fighter) & 0x100) {
                NodeSwarm_End(fighter->side);
            }
        }
        if (now & 0x100) {
            Aura_Command(fighter->side, 4);
            if (CharaInfo_GetFlags38(fighter) & 0x100) {
                NodeSwarm_End(fighter->side);
            }
        }
    }
}

/* The aura of a dash, and the light on the fighter that comes with it. */
void FighterFx_UpdateDashAura(Fighter *fighter) {
    s64 now = fighter->input.fxBits;
    s64 prev = fighter->prevInput.fxBits;
    s64 ended = prev & ~now;
    s64 begun = now & ~prev;
    s32 a;
    s32 b;
    s32 c;

    if (!(CharaInfo_GetFlags30(fighter) & 0x10)) {
        if (now & 0x20) {
            DashAura_Command(fighter->side, 2);
            Aura_Command(fighter->side, 5);
        } else {
            if (begun & 8) {
                DashAura_Command(fighter->side, 0);
                Aura_Command(fighter->side, 6);
            }
            if (ended & 8) {
                DashAura_Command(fighter->side, 1);
                Aura_Command(fighter->side, 5);
            }
        }
    }
    if (now & 0x400) {
        fighter->unk900 += 0.16666668f;
        if (fighter->unk900 > 1.0f) {
            fighter->unk900 = 1.0f;
        }
    } else if (now & 0x800) {
        fighter->unk900 = 1.0f;
    } else {
        fighter->unk900 -= 0.33333335f;
        if (fighter->unk900 < 0.0f) {
            fighter->unk900 = 0.0f;
        }
    }
    a = fighter->unk900 * 8.0f;
    b = fighter->unk900 * 32.0f;
    c = fighter->unk900 * 128.0f;
    DashBlur_SetColorMiddle(fighter->viewIdx, 0x80, 0x80, 0x80, a);
    DashBlur_SetColorRing(fighter->viewIdx, 0x80, 0x80, 0x80, b);
    DashBlur_SetColorEdge(fighter->viewIdx, 0x80, 0x80, 0x80, c);
    if (now & 0x400) {
        DashBlur_SetDir(fighter->viewIdx, Fighter_GetBody(fighter)->dir, 0);
    }
}

/* Streaks along the body while it moves fast. */
void FighterFx_UpdateBodyStreaks(Fighter *fighter) {
    if (fighter->input.fxBits & 0x1000) {
        if (Fighter_GetBody(fighter)->speed > 0.01f) {
            if (Vec_Length(Fighter_GetBody(fighter)->move) / Fighter_GetBody(fighter)->speed > 0.5f) {
                EftStreak_AddBody(fighter->side);
            }
        }
    }
}

/* Streaks out of the parts of the body that the motion names. */
void FighterFx_UpdateBurstStreaks(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, 8)) {
        s32 i;
        s32 nodes = CharaMotion_GetMarkNodes(fighter->chara, 8);

        for (i = 0; i < 0x13; i++) {
            s32 bit = nodes & (1 << i);

            if (bit) {
                VuVec dir;
                s32 node = NodeMask_GetNode(bit);

                CharaPose_GetMove(fighter->chara, dir, node);
                dir[3] = 0.0f;
                sceVu0ApplyMatrix(dir, FX_CHARA(fighter)->mtx, dir);
                EftStreak_AddBurst(fighter->side, dir, node);
            }
        }
    }
}

/* Fires one of its large attacks. */
void FighterFx_FireShot(Fighter *fighter) {
    s64 now = fighter->input.fxBits;
    s32 slot = -1;

    if (now & FX_BIT(51)) {
        slot = 0;
    }
    if (now & FX_BIT(52)) {
        slot = 1;
    }
    if (now & FX_BIT(53)) {
        slot = 2;
    }
    if (now & FX_BIT(54)) {
        slot = 3;
    }
    if (now & FX_BIT(55)) {
        slot = 4;
    }
    if (slot >= 0) {
        ShotRequest req;

        req.side = fighter->side;
        req.unk8 = fighter->chara->coord.zone;
        req.slot = slot;
        switch (slot) {
        case 0:
        case 1:
            req.size = Small_GetSize(fighter, slot);
            req.time = 0.0f;
            req.speed = Small_GetSpeed(fighter, slot);
            req.unk18 = 0.0f;
            break;
        case 2:
        case 3:
        case 4:
            req.size = Large_GetSize(fighter, slot);
            req.time = Large_GetTime(fighter, slot);
            req.speed = Large_GetSpeed(fighter, slot);
            req.unk18 = Large_GetTurn(fighter, slot);
            break;
        }
        Shot_Request(&req);
    }
}

/* What is seen at its hand while it charges a blast. */
void FighterFx_StartCharge(Fighter *fighter) {
    if (fighter->input.fxBits & 0x80000) {
        s32 look = Shot_GetLook(fighter);

        if (Fighter_GetGauge(fighter)->isBodyChanged) {
            look = LOOK_7;
        }
        if (look == LOOK_THROWN) {
        } else if (look == LOOK_DISC) {
            s32 isRight = CharaModel_GetNodeKind(fighter->shotNode) != 0;

            KiDisc_CreateHeld(fighter->side, fighter->shotNode, Shot_GetColor(fighter) != 1, isRight);
        } else if (look == LOOK_OBJ_A) {
        } else if (look == LOOK_OBJ_B) {
        } else {
            ChargeFxParam param;

            sceVu0CopyVector(param.pos, fighter->shotDir);
            param.side = fighter->side;
            param.node = fighter->shotNode;
            param.color = Shot_GetColor(fighter);
            param.size = Shot_GetSize(fighter);
            if (param.node == 0x15) {
                param.node = 0x1F;
            }
            if (param.node == 0x23) {
                param.node = 0x2D;
            }
            ChargeFx_Create(&param);
        }
    }
}

/* Fires its small blasts. */
void FighterFx_FireBlasts(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, 4)) {
        EffectBlast blast;
        VuVec pos;
        VuVec dir;
        s32 spread = Shot_GetSpread(fighter);
        s32 node = NodeMask_GetNode(CharaMotion_GetMarkNodes(fighter->chara, 4));
        s32 num;
        s32 i;

        sceVu0CopyVector(pos, fighter->shotDir);
        num = Shot_GetNum(fighter);
        if (num < 1) {
            num = 1;
        }
        blast.side = fighter->side;
        blast.from = fighter->side;
        blast.node = node;
        blast.unk16 = fighter->chara->coord.zone;
        blast.look = Shot_GetLook(fighter);
        blast.color = Shot_GetColor(fighter);
        blast.kind = Fighter_GetShotKind(fighter);
        blast.time = Shot_GetTime(fighter);
        blast.speed = Shot_GetSpeed(fighter);
        blast.turn = Shot_GetTurn(fighter);
        blast.size = Shot_GetSize(fighter);
        blast.trailTime = Shot_GetTrailTime(fighter);
        blast.unk34 = 1;
        blast.hits = 1;
        blast.isTied = (Shot_GetFlags(fighter) & 0x20) != 0;
        switch (blast.kind) {
        case 1:
        case 5:
        case 9:
            blast.power = 1;
            break;
        case 2:
        case 6:
        case 10:
            blast.power = 2;
            break;
        case 3:
        case 7:
        case 11:
            blast.power = 3;
            break;
        case 0:
        case 4:
        case 8:
        default:
            blast.power = 0;
            break;
        }
        if (Fighter_GetGauge(fighter)->isBodyChanged) {
            switch (blast.kind) {
            case 0:
            case 4:
            case 8:
                blast.look = 0;
                break;
            default:
                blast.look = LOOK_7;
                break;
            }
        }
        for (i = 0; i < num; i++) {
            sceVu0CopyVector((f32 *)&blast, pos);
            switch (spread) {
            case 0:
                if (!(Fighter_GetGroundDist(fighter) > Side_GetHeight(fighter->side) * 3.0f)) {
                    ((f32 *)&blast)[0] += (FightRand_Float() - 0.5f) * 0.4f;
                    ((f32 *)&blast)[1] += (FightRand_Float() - 1.0f) * 0.2f;
                    ((f32 *)&blast)[2] += (FightRand_Float() - 0.5f) * 0.4f;
                } else {
                    ((f32 *)&blast)[0] += (FightRand_Float() - 0.5f) * 0.4f;
                    ((f32 *)&blast)[1] += (FightRand_Float() - 0.5f) * 0.4f;
                    ((f32 *)&blast)[2] += (FightRand_Float() - 0.5f) * 0.4f;
                }
                break;
            case 1:
                break;
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
                if (Fighter_IsBit(fighter, 0, 1)) {
                    f32 angle = Fighter_GetOtherDist(fighter) * 0.8f / blast.speed * blast.turn;

                    angle *= 0.5f;
                    if (angle > BLAST_TURN_MAX) {
                        angle = BLAST_TURN_MAX;
                    }
                    if (angle < BLAST_TURN_MIN) {
                        angle = BLAST_TURN_MIN;
                    }
                    if (spread == 2) {
                        VuVec axis;

                        axis[0] = pos[2];
                        axis[1] = 0.0f;
                        axis[2] = -pos[0];
                        sceVu0Normalize(axis, axis);
                        Vec_TurnAround((f32 *)&blast, (f32 *)&blast, axis, angle);
                    } else {
                        s32 isBack = 0;

                        switch (spread) {
                        case 3:
                            isBack = Fighter_IsBit(fighter, 5, 0x80) != 0;
                            Fighter_FlipBit(fighter, 5, 0x80);
                            break;
                        case 4:
                            isBack = 1;
                            break;
                        case 5:
                            break;
                        case 6:
                            isBack = CharaModel_GetNodeKind(node) == 0;
                            break;
                        }
                        if (isBack) {
                            Vec_TurnY((f32 *)&blast, (f32 *)&blast, -angle);
                        } else {
                            Vec_TurnY((f32 *)&blast, (f32 *)&blast, angle);
                        }
                    }
                }
                break;
            }
            if (blast.look == LOOK_THROWN) {
                Thrown_CreateBlast(&blast);
            } else if (blast.look == LOOK_DISC) {
                KiDisc_ThrowHeld(&blast);
            } else if (blast.look == LOOK_OBJ_A) {
                BlastObj_Create(&blast);
            } else if (blast.look == LOOK_OBJ_B) {
                BlastObj_Create(&blast);
            } else {
                KiBlast_Create(&blast);
            }
            fighter->unk1448++;
            fighter->unk146C++;
        }
        switch (blast.look) {
        case LOOK_OBJ_A:
        case LOOK_OBJ_B:
            Fighter_AskSound(fighter, 1);
            break;
        default:
            Fighter_AskSound(fighter, FightClock_Mod(2) + 0xF);
            break;
        }
        switch (blast.kind) {
        case 1:
        case 2:
        case 3:
            break;
        default:
            Fighter_Say(fighter, 0xC);
            break;
        }
        Fighter_ShakeSmall(fighter, 0.1f);
        sceVu0ScaleVector(dir, pos, -1.0f);
        CharaSway_Push(fighter->chara, dir, 3.0f);
    }
}

void FighterFx_UpdateBodySpark(Fighter *fighter) {
    s64 now = fighter->input.fxBits;

    if (now & 0x2000) {
        BodySpark_Start(fighter->side, 0);
    }
    if (now & 0x4000) {
        BodySpark_Start(fighter->side, 1);
    }
}

void FighterFx_UpdateFade(Fighter *fighter) {
    s64 now = fighter->input.fxBits;
    s64 prev = fighter->prevInput.fxBits;

    if (Side_IsInHitScene(fighter->side)) {
        if (HAS_MARK(fighter->chara, 0x200)) {
            Fighter_SetBit(fighter, 7, 0x80, 1);
        }
        if (Fighter_IsBit(fighter, 2, 2)) {
            s32 time = Large_GetFadeStep(fighter, Fighter_GetTechNum(fighter));

            if (Fighter_GetRushStep(fighter) == time) {
                Fighter_SetBit(fighter, 7, 0x80, 0);
            }
        }
    } else {
        Fighter_SetBit(fighter, 7, 0x80, 0);
    }
    if (Fighter_IsBit(fighter, 7, 0x80)) {
        now |= 0x8000;
    }
    if (Fighter_WasBit(fighter, 7, 0x80)) {
        prev |= 0x8000;
    }
    if (now & 0x8000) {
        if (!(prev & 0x8000)) {
            FxFade_Start(0, 0, 0.2f);
        }
    } else if (prev & 0x8000) {
        FxFade_Start(0, 1, 0.2f);
    }
}

/* Focus lines over the screen: the more it turned away from the other fighter, the longer. */
void FighterFx_AddFocusLines(Fighter *fighter) {
    if (fighter->input.fxBits & 0x20000) {
        FocusParam param;
        f32 angle;

        param = (FocusParam){ { 0.0f, 0.0f, 0.0f, 1.0f }, { 0x80, 0x80, 0x80, 0x40 }, 1.0f, 800.0f, 1.5f, 0.0f, 50.0f,
                              FOCUS_TURN_FIGHT, 48, fighter->side, 1, FOCUS_IN_SCREEN, 0, 0, 1 };
        {
            VuVec way;

            angle = 0.0f;
            Fighter_GetWayToOther(fighter, way);
            if (fabsf(way[0]) > 0.001f || fabsf(way[2]) > 0.001f) {
                angle = Angle_Wrap(atan2f(way[0], way[2]) - fighter->unk150);
            }
            param.time = fabsf(angle) / PI * 0.5f + 0.3f;
            param.dist = -20.0f - Vec_Length(way) * 0.1f;
            if (param.dist < -50.0f) {
                param.dist = -50.0f;
            }
            FocusLines_CreateScreen(&param);
        }
    }
}

/* Dust of the ground and splashes. */
void FighterFx_UpdateDust(Fighter *fighter) {
    f32 light = CharaModel_GetLightRate(fighter->chara);
    s64 now;
    s64 prev;
    s64 begun;
    s64 ended;
    VuVec posA;
    VuVec posB;
    f32 height;

    if (fighter->chara->contact.ground.flags & 0x30000065) {
        fighter->input.fxBits &= ~0xFF00000000LL;
    }
    now = fighter->input.fxBits;
    prev = fighter->prevInput.fxBits;
    begun = now & ~prev;
    ended = prev & ~now;
    if (begun & FX_BIT(33)) {
        StageFx_SetWakeLit(fighter->side, 0, light);
    }
    if (ended & FX_BIT(33)) {
        StageFx_SetWakeLit(fighter->side, 1, light);
    }
    if (begun & FX_BIT(36)) {
        StageFx_SetLimbDustLit(fighter->side, 0, light);
    }
    if (ended & FX_BIT(36)) {
        StageFx_SetLimbDustLit(fighter->side, 1, light);
    }
    if (now & FX_BIT(37)) {
        StageFx_AddHitLit(fighter->side, &fighter->chara->contact.ground.x, 2, light);
    }
    if (now & FX_BIT(38)) {
        s32 isDry = 0;

        height = 0.0f;
        if (Stage_GetWater(&height) && fighter->chara->contact.ground.y > height) {
            isDry = 1;
        }
        if (isDry) {
            StageFx_AddHitLit(fighter->side, &fighter->chara->contact.ground.x, 2, light);
        } else {
            StageFx_AddRingsLit(Fighter_GetBody(fighter)->pos, &fighter->chara->contact.ground.x, fighter->side, light);
        }
    }
    if (now & FX_BIT(34)) {
        StageFx_StartTimerLit(fighter->side, light);
    }
    if (now & FX_BIT(35)) {
        Side_GetNodePos(fighter->side, posA, NODE_FOOT_R);
        posA[1] = fighter->chara->contact.ground.y;
        Side_GetNodePos(fighter->side, posB, NODE_FOOT_L);
        posB[1] = fighter->chara->contact.ground.y;
        StageFx_AddStepLit(posA, Side_GetHeight(fighter->side), light);
        StageFx_AddStepLit(posB, Side_GetHeight(fighter->side), light);
    }
}

/* The burst and the sound of a hit. */
void FighterFx_AddHitBurst(Fighter *fighter) {
    s64 now = fighter->input.fxBits;
    s32 sound = -1;
    s32 burst = -1;

    if (now & 0x200000) {
        s32 isHeavy = 0;
        s32 strength;

        switch (Melee_GetBurst(fighter)) {
        case 1:
            burst = 0;
            break;
        case 2:
            burst = 1;
            break;
        case 3:
            burst = 2;
            break;
        case 6:
            burst = 4;
            break;
        case 7:
            burst = 5;
            break;
        case 8:
            burst = 6;
            break;
        case 11:
            burst = CharaInfo_GetFlags30(fighter) & 0x80 ? 0xB : 0xA;
            break;
        case 13:
            burst = 0xF;
            break;
        case 15:
            burst = 0x10;
            break;
        case 16:
            burst = 0x11;
            break;
        }
        strength = Melee_GetSound(fighter);
        if (CharaInfo_GetFlags30(fighter) & 0x40) {
            isHeavy = 1;
            if (!(FX_CHARA(fighter)->flags & CHARA_FLAG_2) || !(FX_CHARA(fighter)->flags & CHARA_FLAG_20)) {
                isHeavy = 0;
            }
            if (Melee_GetFlags(fighter) & 0x2000) {
                isHeavy = 0;
            }
        }
        if (isHeavy) {
            sound = strength < 5 ? 0x4D : 0x36;
        } else {
            switch (strength) {
            case 1:
                sound = FightClock_Mod(2) + 2;
                break;
            case 2:
                sound = 0x19;
                break;
            case 3:
                sound = 0x22;
                break;
            case 4:
                sound = 0x45;
                break;
            case 5:
                sound = FightClock_Mod(2) + 9;
                break;
            case 6:
                sound = 0x25;
                break;
            case 7:
                sound = 0x26;
                break;
            case 8:
                sound = 0x27;
                break;
            case 9:
                sound = 0x49;
                break;
            case 10:
                sound = 0x4E;
                break;
            case 11:
                sound = 0x50;
                break;
            case 12:
                sound = 0x4F;
                break;
            }
        }
    }
    if (now & 0x400000) {
        burst = 8;
        if (Melee_GetSound(fighter) < 5) {
            sound = FightClock_Mod(2) + 4;
        } else {
            sound = FightClock_Mod(2) + 0xC;
        }
    }
    if (now & 0x2000000) {
        burst = 0xD;
        sound = 0x24;
    }
    if (now & 0x10000000) {
        burst = 9;
        sound = 0x42;
    }
    if (now & 0x4000000) {
        if (Melee_GetBurst(fighter) < 6) {
            burst = 3;
            sound = FightClock_Mod(2) + 0xC;
        } else {
            burst = 7;
            sound = 0x24;
        }
    }
    if (burst >= 0) {
        if (now & 0xE0000000LL) {
            VuVec pos;
            VuVec other;
            f32 dist;

            Fighter_GetOtherPos(fighter, other);
            dist = Fighter_GetOtherRadius(fighter);
            pos[0] = other[0] - sinf(Fighter_GetBody(fighter)->yaw) * dist;
            pos[1] = Fighter_GetBody(fighter)->pos[1];
            dist = Fighter_GetOtherRadius(fighter);
            pos[2] = other[2] - cosf(Fighter_GetBody(fighter)->yaw) * dist;
            pos[3] = 1.0f;
            if (now & 0x40000000) {
                pos[1] -= Side_GetHeight(fighter->side) * 0.5f;
            } else if (now & 0x80000000LL) {
                pos[1] -= Side_GetHeight(fighter->side);
            }
            CharaBurst_Start(burst, pos, fighter->side);
        } else {
            s32 order[8] = { 0x800, 0x100, 0x400, 0x80, 0x20, 8, 0x10, 4 };
            s32 nodes = fighter->chara->attack.nodes;
            s32 bit;
            s32 i;

            for (i = 0; i < 8; i++) {
                bit = nodes & order[i];
                if (bit) {
                    break;
                }
            }
            if (!bit) {
                for (i = 0; i < 0x13; i++) {
                    bit = nodes & (1 << i);
                    if (bit) {
                        break;
                    }
                }
            }
            if (bit) {
                VuVec at;
                VuVec plane;
                VuVec front;
                VuVec move;
                f32 dist;

                Side_GetNodePos(fighter->side, at, NodeMask_GetNode(bit));
                plane[0] = sinf(Fighter_GetBody(fighter)->angle[1]);
                plane[1] = 0.0f;
                plane[2] = cosf(Fighter_GetBody(fighter)->angle[1]);
                sceVu0ScaleVector(move, plane, 5.0f);
                sceVu0AddVector(front, Fighter_GetBody(fighter)->pos, move);
                plane[3] = -sceVu0InnerProduct(plane, front);
                dist = sceVu0InnerProduct(plane, at) + plane[3];
                if (dist < 0.0f) {
                    sceVu0ScaleVector(move, plane, -dist);
                    sceVu0AddVector(at, at, move);
                }
                at[3] = 1.0f;
                CharaBurst_Start(burst, at, fighter->side);
            }
        }
    }
    if (sound >= 0) {
        Fighter_AskSound(fighter, sound);
    }
}

void FighterFx_AddBurst12(Fighter *fighter) {
    if (fighter->input.fxBits & 0x1000000) {
        VuVec pos;

        Side_GetNodePos(fighter->side, pos, NODE_2E);
        CharaBurst_Start(0x12, pos, fighter->side);
        Fighter_AskSound(fighter, 0x46);
    }
}

void FighterFx_AddBurstD(Fighter *fighter) {
    if (fighter->input.fxBits & 0x8000000) {
        VuVec pos;

        Side_GetNodePos(fighter->side, pos, NODE_2E);
        CharaBurst_Start(0xD, pos, fighter->side);
        Fighter_AskSound(fighter, 0xA);
    }
}

void FighterFx_StartTwinFx(Fighter *fighter) {
    if (fighter->input.fxBits & FX_BIT(41)) {
        s32 color = 0;

        if (FX_CHARA(fighter)->num != 0x27) {
            color = FX_CHARA(fighter)->num == 0x28;
        }
        TwinFx_Start(fighter->side, color);
    }
}

void FighterFx_StartBodyRing(Fighter *fighter) {
    if (fighter->input.fxBits & FX_BIT(42)) {
        Fighter_AskLine(fighter, 0x3C25);
        BodyRing_Start(fighter->side);
    }
}

/* Character 0x2E: what flies around it, flickering while something hits it (guess). */
void FighterFx_UpdateSideSwarm(Fighter *fighter) {
    s64 now = fighter->input.fxBits;
    u8 isOn = 0;

    if (FX_CHARA(fighter)->num == 0x2E) {
        if (now & FX_BIT(43)) {
            isOn = 1;
        } else if (!(now & FX_BIT(44))) {
            if (Fighter_IsBit(fighter, 0, 2)) {
                isOn = FightRand_Bits() & 3 ? fighter->unk908 : fighter->unk908 ^ 1;
                if (Fighter_IsBit(fighter, 0, 0x100)) {
                    isOn = 0;
                }
            }
        }
        if (isOn) {
            if (!fighter->unk908) {
                SideSwarm_Start(fighter->side);
            }
            fighter->unk908 = 1;
        } else {
            if (fighter->unk908 == 1) {
                SideSwarm_Stop(fighter->side);
            }
            fighter->unk908 = 0;
        }
    }
}

void FighterFx_UpdateSolarFlare(Fighter *fighter) {
    s64 now = fighter->input.fxBits;

    if (now & FX_BIT(56)) {
        SolarFlare_Start(fighter->side);
    }
    if (now & FX_BIT(57)) {
        SolarFlare_End();
    }
}

/* Hits of a throw or a sequence: burst, sound and shaking (guess). */
void FighterFx_AddMotionBurst(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, 0x100)) {
        s32 isShown = 1;

        if (FX_CHARA(fighter)->flags & CHARA_FLAG_2) {
            VuVec pos;

            Side_GetNodePos(fighter->side, pos, NodeMask_GetNode(CharaMotion_GetMarkNodes(fighter->chara, 0x100)));
            CharaBurst_Start(0, pos, fighter->side);
            FighterView_Shake(fighter, 5.0f, 0.1f);
            if ((CharaInfo_GetFlags30(fighter) & 0x40) && (FX_CHARA(fighter)->flags & CHARA_FLAG_2) &&
                (FX_CHARA(fighter)->flags & CHARA_FLAG_20)) {
                Fighter_AskSound(fighter, 0x4D);
            } else {
                Fighter_AskSound(fighter, FightClock_Mod(2) + 2);
            }
        }
        if (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_ON_OTHER) {
            Fighter *other = Fighter_Get(Fighter_GetOtherSide(fighter));

            if (Side_IsUsingBlast(other->side)) {
                if (Large_GetFlags(other, Fighter_GetTechNum(other)) & 0x20000000) {
                    isShown = 0;
                } else {
                    isShown = 1;
                }
            }
            if (isShown) {
                Fighter_Say(fighter, 0);
            }
        } else {
            if (Side_IsUsingBlast(fighter->side)) {
                if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x20000000) {
                    isShown = 0;
                } else {
                    isShown = 1;
                }
            }
            if (isShown) {
                Fighter_Say(Fighter_Get(Fighter_GetOtherSide(fighter)), 0);
            }
        }
    }
    if (HAS_MARK(fighter->chara, 0x80)) {
        s32 isShown = 1;

        if (FX_CHARA(fighter)->flags & CHARA_FLAG_2) {
            VuVec pos;

            Side_GetNodePos(fighter->side, pos, NodeMask_GetNode(CharaMotion_GetMarkNodes(fighter->chara, 0x80)));
            CharaBurst_Start(6, pos, fighter->side);
            FighterView_Shake(fighter, 10.0f, 0.2f);
        }
        if ((CharaInfo_GetFlags30(fighter) & 0x40) && (FX_CHARA(fighter)->flags & CHARA_FLAG_2) &&
            (FX_CHARA(fighter)->flags & CHARA_FLAG_20)) {
            Fighter_AskSound(fighter, 0x36);
        } else {
            Fighter_AskSound(fighter, 0x49);
        }
        if (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_ON_OTHER) {
            Fighter *other = Fighter_Get(Fighter_GetOtherSide(fighter));

            if (Side_IsUsingBlast(other->side)) {
                if (Large_GetFlags(other, Fighter_GetTechNum(other)) & 0x20000000) {
                    isShown = 0;
                } else {
                    isShown = 1;
                }
            }
            if (isShown) {
                Fighter_Say(fighter, 1);
            }
        } else {
            if (Side_IsUsingBlast(fighter->side)) {
                if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x20000000) {
                    isShown = 0;
                } else {
                    isShown = 1;
                }
            }
            if (isShown) {
                Fighter_Say(Fighter_Get(Fighter_GetOtherSide(fighter)), 1);
            }
        }
    }
}

void FighterFx_StartMotionSpark(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, FX_BIT(42))) {
        BodySpark_Start(fighter->side, 0);
    }
}

void FighterFx_UpdateHeldMove(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, 0x2000000)) {
        Fighter_SetBit(fighter, 9, 0x100000, 1);
    }
    if (HAS_MARK(fighter->chara, 0x4000000)) {
        Fighter_SetBit(fighter, 9, 0x100000, 0);
    }
}

/* The sounds of a motion. */
void FighterFx_PlayMotionSounds(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, 0x10)) {
        Fighter_AskSound(fighter, FightClock_Mod(3) + 0x28);
    }
    if (HAS_MARK(fighter->chara, 0x10000000)) {
        Fighter_AskSound(fighter, 0x1E);
    }
    if (HAS_MARK(fighter->chara, 0x20000000)) {
        Fighter_AskSound(fighter, FightClock_Mod(2));
    }
    if (HAS_MARK(fighter->chara, 0x40000000)) {
        Fighter_AskSound(fighter, FightClock_Mod(3) + 6);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(35))) {
        Fighter_AskSound(fighter, 0x20);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(36))) {
        Fighter_AskSound(fighter, 0x4D);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(37))) {
        Fighter_AskSound(fighter, 0x25);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(38))) {
        s32 sound = 0x33;

        if (CharaInfo_GetFlags30(fighter) & 0x8000) {
            sound = 0xB;
        }
        Fighter_AskSound(fighter, sound);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(40))) {
        Fighter_AskSound(fighter, 0x30);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(41))) {
        Voice_Play(0x3C26, VOICE_VOLUME);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(55))) {
        Voice_Play(0x3C28, VOICE_VOLUME);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(47))) {
        Fighter_AskSound(fighter, 0x48);
    }
    if (HAS_MARK(fighter->chara, 2)) {
        if (!Fighter_IsBit(fighter, 4, 1) || Fighter_IsBit(fighter, 4, 8)) {
            s32 sound = Melee_PickSound(Melee_GetSound(fighter));

            if (sound >= 0) {
                Fighter_AskSound(fighter, sound);
            }
        }
    }
    if (HAS_MARK(fighter->chara, FX_BIT(48))) {
        Fighter_AskSound(fighter, 0x12);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(49))) {
        Fighter_AskSound(fighter, 0x18);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(50))) {
        Fighter_AskSound(fighter, 0x2C);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(51))) {
        Fighter_AskSound(fighter, 0x1F);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(52))) {
        Fighter_AskSound(fighter, 0x31);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(53))) {
        Fighter_AskSound(fighter, FightClock_Mod(2) + 4);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(31))) {
        Fighter_AskCry(fighter, FightClock_Mod(2));
    }
}

void FighterFx_ShakeView(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, FX_BIT(46))) {
        FighterView_Shake(fighter, 3.0f, 0.3f);
    }
}

void FighterFx_ShakePad(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, FX_BIT(45))) {
        Fighter_Shake(fighter, 1.0f, 0.2f);
    }
}

void FighterFx_SetFace(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, FX_BIT(56))) {
        CharaFace_Set(fighter->chara, 0, 0);
        CharaFace_Set(fighter->chara, 0xE, 0);
        Fighter_SetBit(fighter, 2, 0x200000, 1);
        Fighter_SetBit(fighter, 2, 0x400000, 0);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(57))) {
        CharaFace_Set(fighter->chara, 0, 0);
        CharaFace_Set(fighter->chara, 0xC, 0);
        Fighter_SetBit(fighter, 2, 0x200000, 0);
        Fighter_SetBit(fighter, 2, 0x400000, 1);
    }
    if (HAS_MARK(fighter->chara, FX_BIT(58))) {
        CharaFace_Set(fighter->chara, 0, 0);
        Fighter_SetBit(fighter, 2, 0x200000, 0);
        Fighter_SetBit(fighter, 2, 0x400000, 0);
    }
}

void FighterFx_StartWhite(Fighter *fighter) {
    if (fighter->input.fxBits & 0x800000) {
        CharaDraw_StartWhite(fighter->chara);
    }
}

void FighterFx_UpdateChargeGlow(Fighter *fighter) {
    s32 value = 0;

    if (fighter->input.fxBits & 0x40000) {
        s32 now = fighter->chargeRate * 30000.0f;

        if (now >= 30000) {
            now = 29999;
        }
        if (now > 0) {
            value = now;
        }
    }
    if (!Fighter_IsBit(fighter, 0, 0x800)) {
        s32 min = Fighter_GetGauge(fighter)->maxPower;

        if (value < min) {
            value = min;
        }
    }
    if (value > 0) {
        CharaDraw_SetRatioA8(fighter->chara, value, 30000);
    }
}

void FighterFx_UpdateCharaFlags(Fighter *fighter) {
    if (HAS_MARK(fighter->chara, 0x20)) {
        FX_CHARA(fighter)->flags |= CHARA_FLAG_20;
    }
    if (HAS_MARK(fighter->chara, 0x40)) {
        FX_CHARA(fighter)->flags &= ~CHARA_FLAG_20;
    }
    if (HAS_MARK(fighter->chara, FX_BIT(43))) {
        FX_CHARA(fighter)->flags |= CHARA_FLAG_40;
    }
    if (HAS_MARK(fighter->chara, FX_BIT(44))) {
        FX_CHARA(fighter)->flags &= ~CHARA_FLAG_40;
    }
}

void FighterFx_SetSkillLight(Fighter *fighter) {
    if (!Side_IsUsingSkill(fighter->side)) {
        return;
    }
    switch (Small_GetKind(fighter, Fighter_GetTechNum(fighter))) {
    case 0x16:
    case 0x17:
        if (HAS_MARK(fighter->chara, 0x400)) {
            Side_SetFadeLight(fighter->side, 1);
        }
        break;
    }
}

/* Splashes when it enters or leaves the water, and the wake behind it. */
void FighterFx_UpdateWater(Fighter *fighter) {
    s32 isFast = 0;
    u8 isChanged = Fighter_IsBit(fighter, 0, 0x100) ^ Fighter_WasBit(fighter, 0, 0x100);

    if (isChanged == 1 && !Fighter_IsBit(fighter, 1, 0x20000)) {
        VuVec pos;
        f32 height;

        if (Stage_GetWater(&height)) {
            pos[0] = Fighter_GetBody(fighter)->pos[0];
            pos[1] = height;
            pos[2] = Fighter_GetBody(fighter)->pos[2];
            pos[3] = 1.0f;
            Water_AddSplash(fighter->side, pos, Fighter_GetBody(fighter)->move[1], 0);
            if (Fighter_IsBit(fighter, 0, 0x100)) {
                Fighter_AskSound(fighter, 0x3A);
            } else {
                Fighter_AskSound(fighter, 0x3B);
            }
            if (Fighter_IsBit(fighter, 0, 0x100)) {
                Bubble_StartBurst(fighter->side);
            }
        }
    }
    if (Fighter_IsBit(fighter, 0, 0x200)) {
        f32 x = Fighter_GetBody(fighter)->move[0];
        f32 z = Fighter_GetBody(fighter)->move[2];

        if (sqrtf(x * x + z * z) > 6.481481f) {
            isFast = 1;
        }
    }
    if (isFast) {
        Water_SetWake(fighter->side, 0);
    } else {
        Water_SetWake(fighter->side, 1);
    }
}

/* What trails behind a limb during a strike. */
void FighterFx_UpdateLimbFx(Fighter *fighter) {
    if (!(Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_8) || (Fighter_GetOtherFlags38(fighter) & 0x80)) {
        return;
    }
    if (HAS_MARK(fighter->chara, 0x20000)) {
        FxNode *node = CharaModel_GetNode(fighter->chara, NodeMask_GetNode(CharaMotion_GetMarkNodes(fighter->chara, 0x20000)));
        s32 color;

        if (CharaInfo_GetFlags38(fighter) & 0x80) {
            color = 0;
        } else {
            color = 1;
        }
        LimbFx_Start(node->pos, Fighter_GetBody(fighter)->dir, color, fighter->side);
    }
    if (Fighter_GetMotionFrame(fighter) > CharaMotion_GetMark(fighter->chara, 0x20000, 0, 0) &&
        Fighter_GetMotionFrame(fighter) < CharaMotion_GetMark(fighter->chara, 0x40000, 0, 1)) {
        Fighter_AskSound(fighter, 0x51);
    }
    if (HAS_MARK(fighter->chara, 0x40000)) {
        LimbFx_Stop(fighter->side);
        Fighter_AskSound(fighter, 0x52);
    }
}

void FighterFx_SetBits(Fighter *fighter, u64 bits) {
    fighter->input.fxBits |= bits;
}

void FighterFx_Update(Fighter *fighter) {
    FighterFx_UpdateVanish(fighter);
    FighterFx_UpdateAura(fighter);
    FighterFx_UpdateDashAura(fighter);
    FighterFx_UpdateBodyStreaks(fighter);
    FighterFx_UpdateBurstStreaks(fighter);
    FighterFx_FireShot(fighter);
    FighterFx_StartCharge(fighter);
    FighterFx_FireBlasts(fighter);
    FighterFx_UpdateBodySpark(fighter);
    FighterFx_UpdateFade(fighter);
    FighterFx_AddFocusLines(fighter);
    FighterFx_UpdateDust(fighter);
    FighterFx_UpdateChargeGlow(fighter);
    FighterFx_StartBodyRing(fighter);
    FighterFx_UpdateSideSwarm(fighter);
    FighterFx_UpdateSolarFlare(fighter);
    FighterFx_AddMotionBurst(fighter);
    FighterFx_StartMotionSpark(fighter);
    FighterFx_UpdateHeldMove(fighter);
    FighterFx_PlayMotionSounds(fighter);
    FighterFx_ShakeView(fighter);
    FighterFx_ShakePad(fighter);
    FighterFx_SetFace(fighter);
    FighterFx_UpdateCharaFlags(fighter);
    FighterFx_SetSkillLight(fighter);
    FighterFx_UpdateWater(fighter);
    FighterFx_UpdateLimbFx(fighter);
}

void FighterFx_UpdateHits(Fighter *fighter) {
    FighterFx_AddHitBurst(fighter);
    FighterFx_AddBurst12(fighter);
    FighterFx_AddBurstD(fighter);
    FighterFx_StartWhite(fighter);
    FighterFx_StartTwinFx(fighter);
}

/* The same marks for a character that is not in the fight at this moment (guess): only flags, sounds and voices. */
void FighterFx_UpdateChara(Chara *chara, Fighter *fighter) {
    VuVec pos;
    s32 flags;
    s32 line;

    if (HAS_MARK(chara, 0x2000000)) {
        ((FxChara *)chara)->flags &= ~CHARA_FLAG_2;
    }
    if (HAS_MARK(chara, 0x4000000)) {
        ((FxChara *)chara)->flags |= CHARA_FLAG_2;
    }
    if (HAS_MARK(chara, 0x20)) {
        ((FxChara *)chara)->flags |= CHARA_FLAG_20;
    }
    if (HAS_MARK(chara, 0x40)) {
        ((FxChara *)chara)->flags &= ~CHARA_FLAG_20;
    }
    if (HAS_MARK(chara, FX_BIT(43))) {
        ((FxChara *)chara)->flags |= CHARA_FLAG_40;
    }
    if (HAS_MARK(chara, FX_BIT(44))) {
        ((FxChara *)chara)->flags &= ~CHARA_FLAG_40;
    }
    sceVu0CopyVector(pos, chara->coord.pos);
    if (HAS_MARK(chara, 0x10)) {
        Sound_PlayAt(pos, rand() % 3 + 0x28);
    }
    if (HAS_MARK(chara, 0x10000000)) {
        Sound_PlayAt(pos, 0x1E);
    }
    if (HAS_MARK(chara, 0x20000000)) {
    }
    if (HAS_MARK(chara, 0x40000000)) {
    }
    if (HAS_MARK(chara, FX_BIT(35))) {
        Sound_PlayAt(pos, 0x20);
    }
    if (HAS_MARK(chara, FX_BIT(36))) {
        Sound_PlayAt(pos, 0x4D);
    }
    if (HAS_MARK(chara, FX_BIT(37))) {
        Sound_PlayAt(pos, 0x25);
    }
    if (HAS_MARK(chara, FX_BIT(38))) {
        Sound_PlayAt(pos, 0x33);
    }
    if (HAS_MARK(chara, FX_BIT(40))) {
        Sound_PlayAt(pos, 0x30);
    }
    if (HAS_MARK(chara, FX_BIT(47))) {
        Sound_PlayAt(pos, 0x48);
    }
    if (HAS_MARK(chara, FX_BIT(31))) {
        Sound_PlayCryAt(pos, rand() % 2, 200.0f, 1500.0f);
    }
    line = -1;
    flags = Motion_GetFlags(Fighter_GetMotion(fighter));
    if (flags & 0x20000000) {
        line = 0x53;
    }
    if (flags & 0x40000000) {
        line = 0x55;
    }
    if (flags & 0x4000000) {
        line = 0x57;
    }
    if (flags & 0x8000000) {
        line = 0x59;
    }
    if (flags & 0x10000000) {
        line = 0x5B;
    }
    if (line >= 0) {
        if (HAS_MARK(chara, 0x8000)) {
            AdxSe_Play(fighter->side, FX_CHARA(fighter)->num, line, 0, 0);
        }
        if (HAS_MARK(chara, FX_BIT(39))) {
            AdxSe_Play(fighter->side, FX_CHARA(fighter)->num, line + 1, 0, 0);
        }
    }
    if (Fighter_GetMotion(fighter) == 0x1B6) {
        line = -1;
        if (HAS_MARK(chara, 0x8000)) {
            line = 0x62;
        }
        if (HAS_MARK(chara, FX_BIT(39))) {
            line = 0x63;
        }
        if (line >= 0) {
            AdxSe_Play(fighter->side, ((FxChara *)chara)->num, line, 0, 0);
            CharaFace_Set(chara, 2, line);
        }
    }
}
