#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "battle/stg_col.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/vu0.h"
#include "pc_settings.h"

/* The fighters in play: they are set up for a fight and updated here in every picture. */

#define KI_UNIT 100000 /* one bar */

#define FIGHTERS_READY 0x2 /* FighterSys.flags */
#define FIGHTERS_FLAG_8 0x8
#define FIGHTERS_FLAG_10 0x10

#define BATTLE_FLAG_2000 0x2000
#define BATTLE_FLAGS_NO_TIME 0x3800 /* the clock of the fight stands still (guess) */

/* Other views of shared structures. */
typedef struct {
    u8 unk0[0x468];
    struct {
        s32 unk0;
        s32 unk4;
    } pad[BATTLE_SIDES];
} GameWorkPads;

typedef struct {
    u8 unk0[0x1094];
    s32 unk1094;
    s32 unk1098;
} SaveDataPads;

typedef struct {
    u8 unk0[0x92C];
    u32 *file[3];
} CharaFiles; /* from 0x1C on */

typedef struct {
    s32 idx;
    s32 health;
    s32 healthMax;
    u8 unkC[0xAE4];
    s32 flags; /* 0xAF0 */
} CharaState;

#define CHARA_STATE(fighter) ((CharaState *)(fighter)->chara)

#define FIGHTERS_SWAPPED 0x1 /* FighterSys.flags */

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 flags;
    u8 unkAF4[0x368];
    u8 unkE5C;
} CharaMarks;

#define CHARA_MARKS(fighter) ((CharaMarks *)(fighter)->chara)

/* What BattleResult holds behind its two words, for each side. */
typedef struct {
    s64 flags[2];
    s32 unk10[4];
    s32 unk20[2];
    f32 health[2]; /* of the team, in percent */
} ResultSides;

extern CharaWork *gCharaModels;
extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

void Fighter_StartMotion(Fighter *fighter, s32 arg1);
void Fighter_SetMixRate(Fighter *fighter, f32 arg1);
void Fighter_ApplyNodeSkips(Fighter *fighter);
void Fighter_SetMotionSpeed(Fighter *fighter, f32 arg1);
void func_001FA380(Fighter *fighter, f32 arg1);
f32 FighterView_GetSwingMax(Fighter *fighter);
void FighterView_Steer(Fighter *fighter);
void FighterView_PlayAnims(Fighter *fighter);
void FighterHit_UpdateAll(void);
void FighterHit_Clear(Fighter *fighter);
s32 Fighter_FindMemberPlace(Fighter *fighter, s32 chara);
void Fighter_RemoveMember(Fighter *fighter, s32 chara);
s32 Fighter_GetNextMember(Fighter *fighter);
void Fighter_AddHealth(Fighter *fighter, s32 value);
void Fighter_AddKi(Fighter *fighter, s32 value);
void FighterFx_Update(Fighter *fighter);
void FighterModel_Free(Fighter *fighter);
void FighterModel_Update(Fighter *fighter);
void FighterPad_InitMap(Fighter *fighter, s32 side);
void FighterPad_Update(Fighter *fighter, s32 side);
void Fighter_UpdateGround(Fighter *fighter);
void Fighter_Circle(Fighter *fighter);
void Fighter_UpdateLock(Fighter *fighter);
void Fighter_ApplyLean(Fighter *fighter);
void Fighter_JoinHeld(void);
void Fighter_UpdateSight(void);
void Fighter_UpdateButtonTimes(Fighter *fighter);
void Fighter_UpdateKiSense(void);
void Fighter_ForgetPlaces(Fighter *fighter);
void Fighter_KeepPlace(Fighter *fighter, f32 *pos, f32 *dir, s32 step);
void StruggleScene_Update(void);
void Fighter_NoteOther(Fighter *fighter);
f32 Angle_Wrap(f32 angle);
void Fighter_ReadPlace(Fighter *fighter);
void Fighter_WritePlace(Fighter *fighter, u8 isMoved);
void Fighter_UpdateLook(Fighter *fighter);
void Fighter_DealPartDamage(void);
void Fighter_PutAtStart(Fighter *fighter, s32 arg1);
void Fighter_GoToAskedPlace(Fighter *fighter);
void Fighter_GoToStartAgain(Fighter *fighter);
void Fighter_GoToStartAlone(Fighter *fighter);
void Fighter_GoBackToStart(Fighter *fighter);
void FightRand_SetSeed(f32 arg0);
void FighterVoice_Init(void);
void Fighter_UpdateState(Fighter *fighter);
void Fighter_KeepBodyInStage(Fighter *fighter);
s32 Fighter_PushApart(Fighter *fighter);
void Fighter_TurnEyes(Fighter *fighter);
s32 CharaInfo_GetFormBonus(Fighter *fighter);
s32 CharaInfo_GetFusionBonus(Fighter *fighter);
s32 CharaInfo_GetHealth(Fighter *fighter);
s32 CharaInfo_GetStockMax(Fighter *fighter);
s32 CharaInfo_GetDashMax(Fighter *fighter);
s32 CharaInfo_GetVanishMax(Fighter *fighter);
void CharaModel_SetVoices(Chara *chara);
void CharaPose_Update(Chara *chara);
void PoseChara_SetSpherePos(Chara *chara, f32 *arg1);
void CharaPose_KeepRest(Chara *chara, u8 isRelative);
void CharaPose_MakeNodes(Chara *chara);
void CharaSway_SetMove(Chara *chara, f32 *arg1);
void CharaSway_Update(Chara *chara);
void BodyHit_Update(void);
void Fighter_UpdateShown(void);
void Fighter_ClearBonusA(Fighter *fighter);
void Fighter_SetBonusA(Fighter *fighter, s32 idx, s32 value, s32 isAdded);
void FighterView_Update(Fighter *fighter);
void FighterHit_CancelScenes(void);
void FighterFx_UpdateHits(Fighter *fighter);
void FighterModel_UpdateFx(Fighter *fighter);
s32 Side_IsUsingBlast(s32 side);
void Fighter_GetOldWay(Fighter *fighter, f32 *pos, s32 arg2, s32 arg3);
void Fighter_GetWaySince(Fighter *fighter, f32 *pos, s32 arg2);
void Fighter_PlaySounds(Fighter *fighter);
void Fighter_StopSounds(Fighter *fighter);
void Fighter_UpdateCries(Fighter *fighter);
void Fighter_PlaySkillSounds(Fighter *fighter);
void Fighter_PlayBlastSounds(Fighter *fighter);
void Fighter_PlayLines(Fighter *fighter);
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void Fighter_UpdateShake(Fighter *fighter);
void Fighter_UpdateVoice(Fighter *fighter);
void FighterVoice_Cut(Fighter *fighter);
void Fighter_UpdateAttackVoice(Fighter *fighter);
void FighterVoice_UpdateDance(Fighter *fighter);
void FighterVoice_UpdatePotara(Fighter *fighter);
s32 CharaInfo_GetFlags38(Fighter *fighter);

/* Clears what belongs to one fight. */
void Fighter_Clear(Fighter *fighter) {
    CharaFiles *files;

    fighter->unk15C = FighterView_GetSwingMax(fighter);
    fighter->mixMotion = -1;
    memset(fighter->unk910, 0, sizeof(fighter->unk910));
    memset(fighter->unkA30, 0, sizeof(fighter->unkA30));
    memset(fighter->unkAC4, 0, sizeof(fighter->unkAC4));
    Fighter_ClearBonuses(fighter);
    fighter->dazzledTime = 0;
    fighter->blindTime = 0;
    fighter->unkB78 = 0;
    fighter->hitShakeTime = 0;
    memset(fighter->unk1514, 0, sizeof(fighter->unk1514));
    files = (CharaFiles *)((u8 *)fighter->chara + 0x1C);
    if (files->file[0] != NULL) {
        fighter->unk1540[0] = files->file[0] + (files->file[0][3] >> 2);
    }
    if (files->file[1] != NULL) {
        fighter->unk1540[1] = files->file[1] + (files->file[1][3] >> 2);
    }
    if (files->file[2] != NULL) {
        fighter->unk1540[2] = files->file[2] + (files->file[2][3] >> 2);
    }
    Fighter_SetBit(fighter, 0, 0x4000, 0);
    Fighter_SetBit(fighter, 0, 0x1000, 0);
    Fighter_SetBit(fighter, 0, 0x10000, 0);
    Fighter_SetBit(fighter, 8, 1, 0);
}

/* Sets all fighters up for a new fight. */
void Fighter_InitAll(void) {
    Fighter *fighter;
    s32 i;
    s32 j;

    gFighterSys->flags = 0;
    gFighterSys->unkC = 0;
    gFighterSys->unk10 = 0;
    gFighterSys->frame = 0;
    gFighterSys->wait = 0;
    memset(gFighterSys->unk30, 0, sizeof(gFighterSys->unk30));
    for (i = 0; i < Fighter_GetNum(); i++) {
        fighter = Fighter_Get(i);
        if (fighter->hasModel) {
            FighterModel_Free(fighter);
        }
    }
    memset(gFighterSys->fighter, 0, gFighterSys->num * sizeof(Fighter));
    FightRand_SetSeed(0.5f);
    for (i = 0; i < Fighter_GetNum(); i++) {
        fighter = Fighter_Get(i);
        fighter->baseChara = &gCharaModels->chara[i];
        fighter->chara = &gCharaModels->chara[i];
        fighter->side = i;
        fighter->viewIdx = i;
        fighter->port = i;
        FighterPad_InitMap(fighter, i);
        Fighter_PutAtStart(fighter, 0);
        fighter->unk150 = Angle_Wrap(fighter->unk150 + 0.2f);
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            fighter->unk204 = (((GameWorkPads *)gGameWork)->pad + i)->unk0;
            fighter->unk208 = (((GameWorkPads *)gGameWork)->pad + i)->unk4 == 0;
        } else {
            fighter->unk204 = ((SaveDataPads *)gSaveData)->unk1094;
            fighter->unk208 = ((SaveDataPads *)gSaveData)->unk1098 == 0;
        }
        Fighter_SetBit(fighter, 0, 4, 1);
        fighter->state = 0;
        fighter->react = 1;
        fighter->searchAngle = 0.5f;
        fighter->searchDist = 500.0f;
        fighter->unk1F0 = 1.0f;
        fighter->nextState = -1;
        fighter->subState = -1;
        fighter->unkBF4 = -1;
        Fighter_Clear(fighter);
        fighter->memberNum = (gBattle->side + i)->memberNum;
        for (j = 0; j < fighter->memberNum; j++) {
            fighter->member[j].chara = (gBattle->side + i)->member[j].chara / 9;
            fighter->member[j].variant = (gBattle->side + i)->member[j].chara % 9;
        }
        for (j = 0; j < BATTLE_TEAM_MAX; j++) {
            fighter->order[j] = -1;
        }
        for (j = 0; j < fighter->memberNum; j++) {
            fighter->member[j].isUsed = 1;
            fighter->order[j] = j;
            fighter->member[j].unk9 = 1;
            fighter->member[j].unk30 = (gBattle->side + i)->member[j].unk8;
            fighter->member[j].comLevel = (gBattle->side + i)->member[j].unkC;
            if ((gBattle->side + i)->unk1C4 && (gBattle->side + i)->member[j].unk10 == 0) {
                fighter->member[j].unk9 = 0;
            }
        }
        for (j = 0; j < fighter->memberNum; j++) {
            FighterGauge *gauge = Fighter_GetMemberGauge(fighter, j);
            FighterMember *member;

            gauge->health = (gBattle->side + i)->member[j].unk44;
            gauge->healthMax = (gBattle->side + i)->member[j].unk48;
            gauge->ki = (gBattle->side + i)->member[j].unk40;
            gauge->kiMax = KI_UNIT;
            gauge->stock = 0;
            gauge->stockMax = 0;
            member = Fighter_GetMember(fighter, j);
            member->kiLevel = (gBattle->side + i)->member[j].unk18;
            member->attackLevel = (gBattle->side + i)->member[j].unk1C;
            member->defenseLevel = (gBattle->side + i)->member[j].unk20;
            member->speedLevel = (gBattle->side + i)->member[j].unk24;
            member->stockLevel = (gBattle->side + i)->member[j].unk28;
            member->blastLevel = (gBattle->side + i)->member[j].unk2C;
            member->ultimateLevel = (gBattle->side + i)->member[j].unk30;
            member->itemFlags = (gBattle->side + i)->member[j].unk38;
            if (member->itemFlags & 0x100) {
                gauge->ki = gauge->kiMax;
            }
        }
        Fighter_GetGauge(fighter)->stockMax = CharaInfo_GetStockMax(fighter) * KI_UNIT;
        Fighter_GetGauge(fighter)->unk8 = CharaInfo_GetHealth(fighter);
        fighter->modelIdx = -1;
    }
}

/* The fighter became another one, by a change of its form or of the member in play. */
void Fighter_InitChanged(s32 side) {
    Fighter *fighter = Fighter_Get(side);
    FighterBody *body = &fighter->body[0];
    FighterGauge *gauge;
    s32 lost;

    memset(body, 0, sizeof(FighterBody));
    sceVu0CopyVector(body->pos, fighter->startPos);
    sceVu0CopyVector(fighter->body[0].angle, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.pos, fighter->startPos);
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.unk20, fighter->startPos);
    fighter->body[0].yaw = fighter->body[0].angle[1];
    fighter->body[1] = fighter->body[0];
    fighter->body[2] = fighter->body[0];
    sceVu0CopyVector(fighter->startPos, gVecZeroPoint);
    sceVu0CopyVector(fighter->startDir, gVecZeroPoint);
    Fighter_Clear(fighter);
    Fighter_SetBit(fighter, 3, 0x1000, 1);
    switch (Fighter_GetState(fighter)) {
    case 0x2E:
    case 0x2F:
    case 0x30:
    case 0x31:
        Fighter_GetCurMember(fighter)->chara = CHARA_STATE(fighter)->health;
        gauge = Fighter_GetGauge(fighter);
        lost = gauge->healthMax - gauge->unk8;
        gauge->unk8 = CharaInfo_GetHealth(fighter);
        gauge->healthMax = gauge->unk8 + lost;
        if (CharaInfo_GetFormBonus(fighter) & 1) {
            f32 rate = (f32)gauge->health / gauge->healthMax;

            gauge->health = gauge->healthMax * rate;
        }
        if (CharaInfo_GetFormBonus(fighter) & 2) {
            gauge->health += 10000;
        }
        if (CharaInfo_GetFormBonus(fighter) & 4) {
            gauge->health += 20000;
        }
        if (CharaInfo_GetFormBonus(fighter) & 8) {
            gauge->ki = gauge->kiMax;
        }
        if (CharaInfo_GetFormBonus(fighter) & 0x10) {
            gauge->isBattered = 0;
        }
        if (gauge->health <= 0) {
            gauge->health = 1;
        }
        if (gauge->health > gauge->healthMax) {
            gauge->health = gauge->healthMax;
        }
        Fighter_GetGauge(fighter)->stockMax = CharaInfo_GetStockMax(fighter) * KI_UNIT;
        if (gauge->isBattered) {
            CHARA_STATE(fighter)->flags |= 0x10000000;
        }
        break;
    case 0x32:
    case 0x33:
        if (fighter->memberNum > 0) {
            fighter->curMember = Fighter_GetNextMember(fighter);
        }
        gauge = Fighter_GetGauge(fighter);
        Fighter_SetBit(fighter, 1, 0x20000, 1);
        fighter->switchGauge = 0;
        if (Fighter_GetGauge(fighter)->stockMax == 0) {
            Fighter_GetGauge(fighter)->stockMax = CharaInfo_GetStockMax(fighter) * KI_UNIT;
        }
        if (Fighter_GetGauge(fighter)->unk8 == 0) {
            Fighter_GetGauge(fighter)->unk8 = CharaInfo_GetHealth(fighter);
        }
        if (Fighter_HasItemFlag(fighter, 0x800000000)) {
            gauge->stock = gauge->stockMax;
        }
        if (gauge->healthToAdd > 0) {
            Fighter_AddHealth(fighter, gauge->healthToAdd);
            gauge->healthToAdd = 0;
        }
        if (gauge->kiToAdd > 0) {
            Fighter_AddKi(fighter, gauge->kiToAdd);
            gauge->kiToAdd = 0;
        }
        if (Fighter_GetGauge(fighter)->isBodyChanged) {
            CharaModel_SetVoices(fighter->chara);
        }
        if (gauge->isBattered) {
            CHARA_STATE(fighter)->flags |= 0x10000000;
        }
        break;
    }
}

/* The fighter came back in a new form (guess). */
void Fighter_InitTransformed(s32 side) {
    Fighter *fighter = Fighter_Get(side);
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    FighterBody *body = &fighter->body[0];
    s32 lost;

    memset(body, 0, sizeof(FighterBody));
    sceVu0CopyVector(body->pos, fighter->startPos);
    sceVu0CopyVector(fighter->body[0].angle, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.pos, fighter->startPos);
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.unk20, fighter->startPos);
    fighter->body[0].yaw = fighter->body[0].angle[1];
    fighter->body[1] = fighter->body[0];
    fighter->body[2] = fighter->body[0];
    sceVu0CopyVector(fighter->startPos, gVecZeroPoint);
    sceVu0CopyVector(fighter->startDir, gVecZeroPoint);
    Fighter_Clear(fighter);
    CharaModel_SetVoices(fighter->chara);
    Fighter_SetBit(fighter, 3, 0x1000, 1);
    Fighter_GetCurMember(fighter)->chara = CHARA_STATE(fighter)->health;
    Fighter_GetCurMember(fighter)->variant = CHARA_STATE(fighter)->healthMax;
    lost = gauge->healthMax - gauge->unk8;
    gauge->unk8 = CharaInfo_GetHealth(fighter);
    gauge->healthMax = gauge->unk8 + lost;
    gauge->health = gauge->healthMax;
    Fighter_GetGauge(fighter)->stockMax = CharaInfo_GetStockMax(fighter) * KI_UNIT;
    Fighter_SetBit(fighter, 12, 0x40000, 1);
    Fighter_StartMotion(fighter, 0);
}

#define MIN_OF(a, max) ((a) > (max) ? (max) : (a))

/* Two members of the team became one: their values are added up. */
void Fighter_InitFused(s32 side) {
    Fighter *fighter = Fighter_Get(side);
    FighterMember *a;
    FighterMember *b;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s64 unk28;
    s32 health;
    s32 healthMax;
    s32 ki;
    s32 max;
    s32 idx;

    sceVu0CopyVector(fighter->chara->coord.pos, fighter->body[0].pos);
    sceVu0CopyVector(fighter->chara->coord.unk20, fighter->body[0].pos);
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, fighter->body[0].angle);
    Fighter_Clear(fighter);
    a = Fighter_FindMember(fighter, fighter->fusionChara);
    b = Fighter_FindMember(fighter, fighter->fusionPartner);
    unkC = a->kiLevel + b->kiLevel;
    unk10 = a->attackLevel + b->attackLevel;
    unk14 = a->defenseLevel + b->defenseLevel;
    unk18 = a->speedLevel + b->speedLevel;
    unk1C = a->stockLevel + b->stockLevel;
    unk20 = a->blastLevel + b->blastLevel;
    unk24 = a->ultimateLevel + b->ultimateLevel;
    unk28 = a->itemFlags | b->itemFlags;
    health = a->gauge.health + b->gauge.health;
    healthMax = a->gauge.healthMax + b->gauge.healthMax;
    ki = a->gauge.ki + b->gauge.ki;
    max = gBattle->side[fighter->side].unk1C4 ? 40 : 20;
    unkC = MIN_OF(unkC, max);
    unk10 = MIN_OF(unk10, max);
    unk14 = MIN_OF(unk14, max);
    unk18 = MIN_OF(unk18, max);
    unk1C = MIN_OF(unk1C, max);
    unk20 = MIN_OF(unk20, max);
    unk24 = MIN_OF(unk24, max);
    idx = Fighter_FindMemberPlace(fighter, fighter->fusionChara);
    if (idx >= 0) {
        Fighter_GetMember(fighter, idx)->chara = CHARA_STATE(fighter)->health;
        Fighter_GetMember(fighter, idx)->variant = CHARA_STATE(fighter)->healthMax;
    }
    Fighter_RemoveMember(fighter, fighter->fusionPartner);
    a = Fighter_GetCurMember(fighter);
    a->kiLevel = unkC;
    a->attackLevel = unk10;
    a->defenseLevel = unk14;
    a->speedLevel = unk18;
    a->stockLevel = unk1C;
    a->blastLevel = unk20;
    a->ultimateLevel = unk24;
    a->itemFlags = unk28;
    a->gauge.health = health;
    a->gauge.healthMax = healthMax;
    a->gauge.unk8 = CharaInfo_GetHealth(fighter);
    a->gauge.ki = ki;
    a->gauge.kiMax = KI_UNIT;
    a->gauge.stockMax = CharaInfo_GetStockMax(fighter) * KI_UNIT;
    if (CharaInfo_GetFusionBonus(fighter) & 2) {
        a->gauge.health += 10000;
    }
    if (CharaInfo_GetFusionBonus(fighter) & 4) {
        a->gauge.health += 20000;
    }
    if (CharaInfo_GetFusionBonus(fighter) & 8) {
        a->gauge.ki = a->gauge.kiMax;
    }
    if (CharaInfo_GetFusionBonus(fighter) & 0x10) {
        a->gauge.isBattered = 0;
    }
    if (CharaInfo_GetFusionBonus(fighter) & 0x20) {
        a->gauge.maxPower = 30000;
        a->gauge.ki = a->gauge.kiMax;
        Fighter_SetBit(fighter, 0, 0x800, 1);
    }
    if (a->gauge.health > a->gauge.healthMax) {
        a->gauge.health = a->gauge.healthMax;
    }
    if (a->gauge.ki > a->gauge.kiMax) {
        a->gauge.ki = a->gauge.kiMax;
    }
    if (a->gauge.stock > a->gauge.stockMax) {
        a->gauge.stock = a->gauge.stockMax;
    }
}

/* Puts the fighter back to its start, after a scene. */
void Fighter_Restart(Fighter *fighter) {
    FighterBody *body;

    if (fighter->hasModel) {
        FighterModel_Free(fighter);
    }
    Fighter_SetBit(fighter, 0, 2, 0);
    Fighter_SetBit(fighter, 0, 4, 1);
    Fighter_SetBit(fighter, 0, 1, 1);
    Fighter_SetBit(fighter, 0, 0x400000, 1);
    Fighter_SetBit(fighter, 9, 0x10000, 0);
    body = &fighter->body[0];
    memset(body, 0, sizeof(FighterBody));
    Fighter_PutAtStart(fighter, 0);
    fighter->body[1] = fighter->body[0];
    fighter->body[2] = fighter->body[0];
    fighter->state = 2;
    fighter->subState = fighter->nextState = -1;
    fighter->react = 1;
    fighter->searchAngle = 0.5f;
    fighter->searchDist = 500.0f;
    fighter->nextDelay = 0;
    fighter->unk98C = 0;
    fighter->delay = 0;
}

/* Puts all fighters into the pose at the start of a round. */
void Fighter_ResetAll(void) {
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter = Fighter_Get(i);

        memset(fighter->body, 0, sizeof(fighter->body));
        Fighter_PutAtStart(fighter, 0);
        fighter->state = 1;
        fighter->nextState = -1;
        fighter->subState = -1;
        fighter->unkAC4[0] = 0;
        Fighter_SetBit(fighter, 0, 2, 0);
        Fighter_SetBit(fighter, 0, 4, 1);
        memset(fighter->unk13C, 0, sizeof(fighter->unk13C));
        Fighter_WritePlace(fighter, 1);
        if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x10) || fighter->react >= 3) {
            Fighter_SetBit(fighter, 9, 0x2000000, 1);
        }
        fighter->react = 1;
        Fighter_StartMotion(fighter, 0);
        CharaPose_Update(fighter->chara);
        CharaPose_MakeNodes(fighter->chara);
    }
}

void Fighter_Init(s32 num) {
    s32 size = num * sizeof(Fighter);

    gFighterSys = Mem_Alloc(sizeof(FighterSys));
    memset(gFighterSys, 0, sizeof(FighterSys));
    gFighterSys->fighter = Mem_Alloc(size);
    memset(gFighterSys->fighter, 0, size);
    gFighterSys->num = num;
    gFighterSys->unk14 = gBattle->archive + (gBattle->archive[1] >> 2);
    gFighterSys->unk1C = gBattle->archive + (gBattle->archive[6] >> 2);
    FighterVoice_Init();
    Fighter_InitAll();
}

void Fighter_Term(void) {
    if (gFighterSys != NULL) {
        if (gFighterSys->fighter != NULL) {
            Mem_Free(gFighterSys->fighter);
            gFighterSys->fighter = NULL;
        }
        Mem_Free(gFighterSys);
        gFighterSys = NULL;
    }
}

/* Decides which of the two waits when both want to act (guess). */
void Fighter_UpdateDelays(void) {
    s32 kind[BATTLE_SIDES] = { 0, 0 };
    Fighter *fighter;
    s32 max = 0;
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        fighter = Fighter_Get(i);
        if (Fighter_IsBit(fighter, 9, 0x10000)) {
            kind[i] = 2;
        } else if (Fighter_IsBit(fighter, 9, 0x20000)) {
            kind[i] = 1;
        }
        if (max < kind[i]) {
            max = kind[i];
        }
    }
    if (max > 0) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            fighter->nextDelay = 1;
            fighter->unk98C = 0;
        }
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            if (max == kind[i]) {
                fighter->nextDelay = 0;
                fighter->unk98C = 0;
                if (max >= 2) {
                    break;
                }
            }
            if (Fighter_IsBit(fighter, 9, 0x40000) && max == 1) {
                fighter->nextDelay = 0;
                fighter->unk98C = 0;
            }
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        fighter = Fighter_Get(i);
        if (fighter->delay > 0) {
            s32 delay = fighter->delay - 1;

            if (delay < 0) {
                delay = 0;
            }
            fighter->delay = delay;
        }
        if (fighter->nextDelay != 0) {
            if (fighter->unk98C != 0) {
                fighter->unk98C--;
            } else {
                fighter->delay = fighter->nextDelay;
                fighter->nextDelay = 0;
            }
        }
    }
}

/* Shows or hides the fighters' models (guess); while one is in the foreground, only that one may be shown. */
void Fighter_UpdateShown(void) {
    Fighter *fighter;
    s32 only = -1;
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        if (Fighter_IsBit(Fighter_Get(i), 9, 4)) {
            only = i;
            break;
        }
    }
    if (only < 0) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            if (Fighter_IsBit(fighter, 9, 0x100000) || Fighter_IsBit(fighter, 9, 0x4000)) {
                CHARA_STATE(fighter)->flags &= ~2;
            } else {
                CHARA_STATE(fighter)->flags |= 2;
            }
        }
    } else {
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            if (i == only) {
                if (Fighter_IsBit(fighter, 9, 0x100000) || Fighter_IsBit(fighter, 9, 0x4000)) {
                    CHARA_STATE(fighter)->flags &= ~2;
                } else {
                    CHARA_STATE(fighter)->flags |= 2;
                }
            } else {
                CHARA_STATE(fighter)->flags &= ~2;
            }
        }
    }
}

/* Tells the hit tests which fighters cannot be touched. */
void Fighter_UpdateTouch(void) {
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter = Fighter_Get(i);
        u32 *flags = &fighter->chara->contact.flags;

        *flags &= ~0x800;
        if (Side_IsFrozen(i)) {
            *flags |= 0x800;
        } else if (Fighter_IsBit(fighter, 5, 0x20) || Fighter_IsBit(fighter, 6, 2) ||
                   Fighter_IsBit(fighter, 3, 0x800)) {
            *flags |= 0x800;
        }
    }
}

/* Copies the last picture's state and clears the bits that hold for one picture. */
void Fighter_Update(void) {
    Fighter *fighter;
    s32 isReset;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return;
    }
    gFighterSys->flags &= ~(FIGHTERS_FLAG_8 | FIGHTERS_FLAG_10);
    if (BattleState_GetPhase() == 3 || BattleState_GetPhase() == 2) {
        if (!(gBattle->flags & BATTLE_FLAGS_NO_TIME)) {
            gFighterSys->frame++;
            gFighterSys->frame &= 0x3FFFFFFF;
        }
        if (gFighterSys->wait > 0) {
            gFighterSys->wait--;
        }
        if (!(gFighterSys->flags & FIGHTERS_READY)) {
            Fighter_InitAll();
        }
        gFighterSys->flags |= FIGHTERS_READY;
    }
    isReset = 0;
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (Fighter_IsBit(Fighter_Get(i), 11, 0x80)) {
            isReset = 1;
            break;
        }
    }
    if (isReset) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            Fighter_Restart(Fighter_Get(i));
        }
        BtlScene_Reset(4);
    }
    Fighter_UpdateDelays();
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            Fighter_NoteOther(Fighter_Get(i));
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (Side_IsFrozen(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        fighter->body[1] = fighter->body[0];
        fighter->prevInput = fighter->input;
        FighterPad_Update(fighter, fighter->port);
        Fighter_SetBit(fighter, 2, 0x1C02, 0);
        Fighter_SetBit(fighter, 3, 0x3FEBFF, 0);
        Fighter_SetBit(fighter, 1, 0x7F234C0, 0);
        Fighter_SetBit(fighter, 5, 0xD61, 0);
        Fighter_SetBit(fighter, 6, 0x1E, 0);
        Fighter_SetBit(fighter, 7, 0x80320, 0);
        Fighter_SetBit(fighter, 8, 6, 0);
        Fighter_SetBit(fighter, 9, 0x3DEF5E64, 0);
        Fighter_SetBit(fighter, 11, 0x80, 0);
        Fighter_SetBit(fighter, 13, 0x3F, 0);
        Fighter_SetBit(fighter, 14, 0x3FEF, 0);
        Fighter_SetBit(fighter, 15, 0x7FFC7F, 0);
        memset(fighter->input.unk44, 0, sizeof(fighter->input.unk44));
        Fighter_SetBit(fighter, 0, 0x100000, 0);
        Fighter_SetBit(fighter, 0, 0x200000, 0);
#ifdef BT2_PC
        /* Online each round starts with both locked on: from far away the two players would have to look for each other. */
        if (PC_SETTINGS->onlineSide && BattleState_GetPhase() == 3 && !Fighter_IsBit(fighter, 0, 0x400000)) {
            Fighter_SetBit(fighter, 0, 1, 1);
        }
#endif
        Fighter_SetBit(fighter, 0, 0x400000, 0);
        switch (BattleState_GetPhase()) {
        case 0:
        case 1:
            Fighter_SetBit(fighter, 0, 0x100000, 1);
            break;
        case 2:
            Fighter_SetBit(fighter, 0, 0x200000, 1);
            break;
        case 3:
            Fighter_SetBit(fighter, 0, 0x400000, 1);
            break;
        }
        Fighter_ReadPlace(fighter);
        Fighter_ForgetPlaces(fighter);
        fighter->input.fxBits = 0;
        fighter->input.unkC0 = 0;
        fighter->input.unkB8 = -1;
        fighter->input.soundStep = -1;
        memset(fighter->input.unk90, 0, sizeof(fighter->input.unk90));
        fighter->input.unkB0 = 0;
        fighter->input.unkB4 = 0;
        Fighter_SetMixRate(fighter, 0.0f);
        Fighter_SetMotionSpeed(fighter, 2.0f);
        Fighter_GetBody(fighter)->lean = 0.0f;
        fighter->unkC04 = fighter->state;
        func_001FA380(fighter, 1.0f);
        fighter->unkBD4 = 0;
        if (Fighter_IsBit(fighter, 0, 0x800)) {
            fighter->longDashMax = CharaInfo_GetDashMax(fighter);
            fighter->vanishMax = CharaInfo_GetVanishMax(fighter);
        } else {
            fighter->longDashMax = 1;
            fighter->vanishMax = 1;
        }
        if (Fighter_HasItemFlag(fighter, 2)) {
            fighter->longDashMax += 2;
        } else if (Fighter_HasItemFlag(fighter, 1)) {
            fighter->longDashMax += 1;
        }
        Fighter_SetBit(fighter, 1, 0x100, 1);
        if (Fighter_HasItemFlag(fighter, 0x800)) {
            gFighterSys->flags |= FIGHTERS_FLAG_8;
        }
        if (Fighter_HasItemFlag(fighter, 0x1000)) {
            gFighterSys->flags |= FIGHTERS_FLAG_10;
        }
        if (gBattle->setup.mode == 5) {
            Fighter_GetCurMember(fighter)->unk30 = (gBattle->side + i)->member[0].unk8;
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            FighterBody *body;

            fighter = Fighter_Get(i);
            body = Fighter_GetBody(fighter);
            Fighter_KeepPlace(fighter, body->pos, Fighter_GetBody(fighter)->angle, 0);
        }
    }
    Fighter_UpdateSight();
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            Fighter_UpdateLock(Fighter_Get(i));
        }
    }
}

/* Takes over the place that a step has led to, for every fighter (guess). */
#define SEND_STEP(step) \
    for (i = 0; i < Fighter_GetNum(); i++) { \
        if (!Side_IsFrozen(i)) { \
            FighterBody *body; \
\
            fighter = Fighter_Get(i); \
            body = Fighter_GetBody(fighter); \
            Fighter_KeepPlace(fighter, body->pos, Fighter_GetBody(fighter)->angle, step); \
        } \
    }

/* Moves the fighters, step by step for all of them. */
void Fighter_PostUpdate(void) {
    Fighter *fighter;
    s32 canHit = 1;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return;
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (Side_IsFrozen(i) || (Fighter_Get(i)->chara->contact.flags & 0x800)) {
            canHit = 0;
            break;
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            Fighter_SetBit(Fighter_Get(i), 9, 2, 1);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            fighter = Fighter_Get(i);
            Fighter_UpdateState(fighter);
            Fighter_UpdateButtonTimes(fighter);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            Fighter_SetBit(Fighter_Get(i), 9, 2, 0);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            fighter = Fighter_Get(i);
            Fighter_SetBit(fighter, 1, 0x100, 0);
            if (Fighter_IsBit(fighter, 2, 2)) {
                CharaPose_KeepRest(fighter->chara, 1);
            } else {
                CharaPose_KeepRest(fighter->chara, 0);
            }
            Fighter_WritePlace(fighter, 1);
            Fighter_GoToAskedPlace(fighter);
            Fighter_GoToStartAgain(fighter);
            Fighter_GoToStartAlone(fighter);
            Fighter_GoBackToStart(fighter);
            CharaPose_Update(fighter->chara);
            Fighter_ApplyNodeSkips(fighter);
            Fighter_ApplyLean(fighter);
            CharaPose_MakeNodes(fighter->chara);
            Fighter_ReadPlace(fighter);
            Fighter_UpdateLook(fighter);
            FighterModel_Update(fighter);
            FighterView_PlayAnims(fighter);
        }
    }
    Fighter_JoinHeld();
    SEND_STEP(1)
    Fighter_UpdateTouch();
    Fighter_UpdateKiSense();
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            fighter = Fighter_Get(i);
            Fighter_PushApart(fighter);
            Fighter_Circle(fighter);
            Fighter_KeepBodyInStage(fighter);
            Fighter_WritePlace(fighter, 0);
            CharaPose_MakeNodes(fighter->chara);
            Fighter_ReadPlace(fighter);
        }
    }
    SEND_STEP(2)
    for (i = 0; i < Fighter_GetNum(); i++) {
        s32 isReset = 1;

        if (!Side_IsFrozen(i)) {
            fighter = Fighter_Get(i);
            Fighter_SetBit(fighter, 4, -0x990, 0);
            Fighter_SetBit(fighter, 6, 1, 0);
            Fighter_SetBit(fighter, 7, 0x1FC00, 0);
            if (Fighter_IsBit(fighter, 3, 0x1000)) {
                isReset = 0;
                PoseChara_SetSpherePos(fighter->chara, fighter->unk970);
                Fighter_SetBit(fighter, 3, 0x1000, 0);
            }
            StgCol_UpdateFighter(fighter->chara, isReset);
            StgGround_UpdateFighter(fighter->chara);
            Fighter_ReadPlace(fighter);
        }
    }
    SEND_STEP(3)
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            Fighter_UpdateGround(Fighter_Get(i));
        }
    }
    SEND_STEP(4)
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            fighter = Fighter_Get(i);
            Fighter_WritePlace(fighter, 0);
            CharaPose_MakeNodes(fighter->chara);
            Fighter_ReadPlace(fighter);
        }
    }
    SEND_STEP(5)
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            fighter = Fighter_Get(i);
            CharaSway_SetMove(fighter->chara, (f32 *)((u8 *)Fighter_GetBody(fighter) + 0x40));
            CharaSway_Update(fighter->chara);
            Fighter_TurnEyes(fighter);
            CharaPose_MakeNodes(fighter->chara);
            FighterView_Steer(fighter);
            FighterFx_Update(fighter);
        }
    }
    Fighter_DealPartDamage();
    if (canHit) {
        BodyHit_Update();
        FighterHit_UpdateAll();
    } else {
        for (i = 0; i < Fighter_GetNum(); i++) {
            if (!Side_IsFrozen(i)) {
                FighterHit_Clear(Fighter_Get(i));
            }
        }
    }
    StruggleScene_Update();
}

/* The last step of a picture: the state of now becomes the last one. */
void Fighter_FinishUpdate(void) {
    Fighter *fighter;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return;
    }
    FighterHit_CancelScenes();
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            Fighter_ReadPlace(Fighter_Get(i));
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            FighterBody *body;

            fighter = Fighter_Get(i);
            body = Fighter_GetBody(fighter);
            Fighter_KeepPlace(fighter, body->pos, Fighter_GetBody(fighter)->angle, 6);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (Side_IsFrozen(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        FighterModel_UpdateFx(fighter);
        FighterFx_UpdateHits(fighter);
        Fighter_UpdateShake(fighter);
        Fighter_GetOldWay(fighter, Fighter_GetBody(fighter)->step, 0, 1);
        Fighter_GetWaySince(fighter, Fighter_GetBody(fighter)->move, 0);
        if (Fighter_GetGauge(fighter)->health < 20000) {
            Fighter_GetGauge(fighter)->unk2B = 1;
            if (Fighter_IsBit(fighter, 6, 0x10) && !Fighter_GetGauge(fighter)->isBattered) {
                Fighter_GetGauge(fighter)->isBattered = 1;
                CHARA_MARKS(fighter)->flags |= 0x10000000;
            }
            if (!(CharaInfo_GetFlags38(fighter) & 0x80) && fighter->unkAC4[5] <= 0 && fighter->unkAC4[6] <= 0 &&
                !Fighter_IsBit(fighter, 0, 0x800)) {
                Fighter_GetGauge(fighter)->isWeak = 1;
            } else {
                Fighter_GetGauge(fighter)->isWeak = 0;
            }
        } else {
            Fighter_GetGauge(fighter)->isWeak = 0;
            Fighter_GetGauge(fighter)->unk2B = 0;
        }
        Fighter_SetBit(fighter, 11, 0x3F, 0);
        fighter->body[2] = fighter->body[1];
        fighter->oldInput = fighter->prevInput;
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (Side_IsFrozen(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        if (Fighter_IsBit(fighter, 6, 2)) {
            if (!Fighter_IsBit(fighter, 9, 0x100000)) {
                if (Side_IsUsingBlast(fighter->side)) {
                    Fighter_GetOldWay(fighter, Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, 1, 3);
                } else {
                    Fighter_GetOldWay(fighter, Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, 1, 4);
                }
            } else {
                sceVu0CopyVector(Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, gVecZeroPoint);
            }
        } else {
            sceVu0CopyVector(Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, gVecZeroPoint);
        }
        FighterView_Update(fighter);
    }
}

/* Updates what follows from the fighters' state; while the fight stands still, only the part that goes on. */
void Fighter_UpdateSounds(void) {
    Fighter *fighter;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            Fighter_StopSounds(Fighter_Get(i));
        }
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            Fighter_StopSounds(Fighter_Get(i));
        }
        return;
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (Side_IsFrozen(i)) {
            Fighter_StopSounds(Fighter_Get(i));
            continue;
        }
        fighter = Fighter_Get(i);
        Fighter_PlaySounds(fighter);
        Fighter_UpdateCries(fighter);
        Fighter_PlayLines(fighter);
        Fighter_PlaySkillSounds(fighter);
        Fighter_PlayBlastSounds(fighter);
        Fighter_UpdateVoice(fighter);
        FighterVoice_Cut(fighter);
        Fighter_UpdateAttackVoice(fighter);
        FighterVoice_UpdateDance(fighter);
        FighterVoice_UpdatePotara(fighter);
        if (Fighter_IsBit(fighter, 6, 8) || fighter->unkB78 > 0) {
            CHARA_MARKS(fighter)->flags |= 0x2000000;
        } else {
            CHARA_MARKS(fighter)->flags &= ~0x2000000;
        }
        Fighter_ClearBonusA(fighter);
        if (Fighter_GetGauge(fighter)->isBodyChanged) {
            CHARA_MARKS(fighter)->unkE5C = 1;
            Fighter_SetBonusA(fighter, 0, -10, 1);
            Fighter_SetBonusA(fighter, 1, -10, 1);
            Fighter_SetBonusA(fighter, 2, -10, 1);
            Fighter_SetBonusA(fighter, 3, -10, 1);
        } else {
            CHARA_MARKS(fighter)->unkE5C = 0;
        }
        if (gFighterSys->flags & FIGHTERS_FLAG_8) {
            Fighter_SetBonusA(fighter, 2, -20, 1);
        }
        if (Fighter_IsBit(fighter, 9, 0x20000000)) {
            CHARA_MARKS(fighter)->flags |= 0x8000000;
        } else {
            CHARA_MARKS(fighter)->flags &= ~0x8000000;
        }
        if (Fighter_HasItemFlag(fighter, 0x40000000000)) {
            CHARA_MARKS(fighter)->flags |= 0x80;
        } else {
            CHARA_MARKS(fighter)->flags &= ~0x80;
        }
    }
    Fighter_UpdateShown();
}

/* Has no effect: what its loop did is gone. */
void func_001F86F8(void) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_2000) {
        return;
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!Side_IsFrozen(i)) {
            Fighter_Get(i);
        }
    }
}

/* The flags of one side; written out each time, a pointer to them does not match. */
#define SIDE_FLAGS ((s64 *)sides)[i]
#define COPY_BIT(from, bit, to) \
    if (Fighter_IsBit(from, 16, bit)) { \
        SIDE_FLAGS |= to; \
    }

/* Notes for each side what its fighter did in the battle, and how much health the team has left. */
void Fighter_FillResult(BattleResult *result) {
    ResultSides *sides = (ResultSides *)result->unk8;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter = Fighter_Get(i);
        Fighter *other = Fighter_Get(Fighter_GetOtherSide(fighter));
        s32 sum;
        s32 health;
        s32 healthMax;

        SIDE_FLAGS = 0;
        COPY_BIT(other, 1, 0x1)
        COPY_BIT(other, 2, 0x2)
        COPY_BIT(other, 4, 0x4)
        COPY_BIT(other, 8, 0x8)
        COPY_BIT(other, 0x10, 0x10)
        COPY_BIT(other, 0x20, 0x20)
        if (Fighter_IsBit(fighter, 16, 0x40) && Fighter_IsBit(fighter, 16, 0x80) &&
            Fighter_IsBit(fighter, 16, 0x100) && Fighter_IsBit(fighter, 16, 0x200) &&
            Fighter_IsBit(fighter, 16, 0x400)) {
            SIDE_FLAGS |= 0x800;
        }
        COPY_BIT(fighter, 0x800, 0x2000)
        COPY_BIT(fighter, 0x1000, 0x4000)
        COPY_BIT(fighter, 0x2000, 0x8000)
        COPY_BIT(fighter, 0x4000, 0x10000)
        COPY_BIT(fighter, 0x8000, 0x20000)
        COPY_BIT(other, 0x10000, 0x80000)
        COPY_BIT(fighter, 0x20000, 0x800000)
        COPY_BIT(fighter, 0x40000, 0x1000000)
        if (!Fighter_IsBit(fighter, 16, 0x80000) && (gBattle->side + i)->memberNum > 1) {
            SIDE_FLAGS |= 0x2000000;
        }
        if (!Fighter_IsBit(fighter, 16, 0x100000)) {
            SIDE_FLAGS |= 0x8000000;
        }
        COPY_BIT(fighter, 0x200000, 0x20000000)
        COPY_BIT(fighter, 0x400000, 0x40000000)
        COPY_BIT(fighter, 0x800000, 0x80000000)
        COPY_BIT(fighter, 0x1000000, 0x100000000)
        COPY_BIT(fighter, 0x2000000, 0x200000000)
        COPY_BIT(fighter, 0x4000000, 0x400000000)
        COPY_BIT(other, 0x8000000, 0x800000000)
        COPY_BIT(fighter, 0x10000000, 0x1000000000)
        COPY_BIT(fighter, 0x20000000, 0x2000000000)
        COPY_BIT(fighter, 0x40000000, 0x8000000000)
        COPY_BIT(fighter, 0x80000000, 0x10000000000)
        if (Fighter_GetGauge(fighter)->health == 1) {
            SIDE_FLAGS |= 0x40;
        }
        if (Fighter_IsBit(fighter, 0, 0x100)) {
            SIDE_FLAGS |= 0x80;
        }
        sum = 0;
        for (j = 0; j < fighter->memberNum; j++) {
            for (k = 0; k < 5; k++) {
                sum += Fighter_GetMemberGauge(fighter, j)->techCount[k];
            }
        }
        if (fighter->unk1438 > 0 && fighter->unk1448 == 0 && fighter->throwTryNum == 0 && sum == 0) {
            SIDE_FLAGS |= 0x100;
        }
        if (fighter->landedNum + fighter->stoppedNum >= 150) {
            SIDE_FLAGS |= 0x200;
        }
        if (other->stoppedNum >= 30) {
            SIDE_FLAGS |= 0x10000000;
        }
        if (fighter->unk1444 >= 5) {
            SIDE_FLAGS |= 0x400;
        }
        if (fighter->unk1454 > 0) {
            SIDE_FLAGS |= 0x1000;
        }
        if (fighter->unk1438 == 0 && fighter->throwTryNum == 0 && fighter->unk1448 > 0 && sum == 0) {
            SIDE_FLAGS |= 0x40000;
        }
        if (fighter->unk1438 == 0 && fighter->unk1448 == 0 && fighter->throwTryNum == 0 && sum > 0) {
            SIDE_FLAGS |= 0x100000;
        }
        for (j = 0; j < fighter->memberNum; j++) {
            if (Fighter_GetMemberGauge(fighter, j)->techCount[0] > 0 && Fighter_GetMemberGauge(fighter, j)->techCount[1] > 0 &&
                Fighter_GetMemberGauge(fighter, j)->techCount[2] > 0 && Fighter_GetMemberGauge(fighter, j)->techCount[3] > 0 &&
                Fighter_GetMemberGauge(fighter, j)->techCount[4] > 0) {
                SIDE_FLAGS |= 0x200000;
                break;
            }
        }
        if (fighter->unk1438 <= fighter->throwNum && fighter->unk1448 == 0 && sum == 0) {
            SIDE_FLAGS |= 0x400000;
        }
        if (fighter->unk1458 > 0) {
            SIDE_FLAGS |= 0x4000000;
        }
        if (!fighter->unk1464) {
            SIDE_FLAGS |= 0x4000000000000;
        }
        if (fighter->isLessonDone) {
            SIDE_FLAGS |= 0x8000000000000;
        }
        ((ResultSides *)result->unk8)->unk10[i] = other->mostDamage;
        ((ResultSides *)result->unk8)->unk20[i] = other->mostHits;
        health = 0;
        healthMax = 0;
        for (j = 0; j < fighter->memberNum; j++) {
            health += Fighter_GetMemberGauge(fighter, j)->health;
            healthMax += Fighter_GetMemberGauge(fighter, j)->healthMax;
        }
        result->unk30[i] = (f32)health / healthMax * 100.0f;
    }
}

/* Lets the players steer each other's fighter, or their own again (guess). */
void Fighter_SwapSides(void) {
    Fighter *fighter;
    s32 i;

    gFighterSys->flags ^= FIGHTERS_SWAPPED;
    if (gFighterSys->flags & FIGHTERS_SWAPPED) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            fighter->side = i;
            fighter->viewIdx = i ^ 1;
            fighter->port = i ^ 1;
            FighterPad_InitMap(fighter, i ^ 1);
        }
    } else {
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            fighter->side = i;
            fighter->viewIdx = i;
            fighter->port = i;
            FighterPad_InitMap(fighter, i);
        }
    }
}
