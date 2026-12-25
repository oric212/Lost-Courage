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
extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

void Fighter_StartMotion(Fighter *fighter, s32 arg1);
void func_001F9D68(Fighter *fighter, f32 arg1);
void func_001F9E90(Fighter *fighter);
void func_001FA360(Fighter *fighter, f32 arg1);
void func_001FA380(Fighter *fighter, f32 arg1);
f32 func_001FB810(Fighter *fighter);
void func_001FB830(Fighter *fighter);
void func_001FBEB0(Fighter *fighter);
void func_00201F90(void);
void func_00202078(Fighter *fighter);
s32 func_00202FC8(Fighter *fighter, s32 chara);
void func_00203040(Fighter *fighter, s32 chara);
s32 func_00203188(Fighter *fighter);
void func_002037C8(Fighter *fighter, s32 value);
void func_00203810(Fighter *fighter, s32 value);
void FighterFx_Update(Fighter *fighter);
void func_00206EA0(Fighter *fighter);
void func_00206F18(Fighter *fighter);
void FighterPad_InitMap(Fighter *fighter, s32 side);
void FighterPad_Update(Fighter *fighter, s32 side);
void func_0020D450(Fighter *fighter);
void func_0020D860(Fighter *fighter);
void func_0020DBC0(Fighter *fighter);
void func_0020DE38(Fighter *fighter);
void func_0020DEA0(void);
void func_0020E0E8(void);
void func_0020E1D0(Fighter *fighter);
void func_0020E520(void);
void func_0020E998(Fighter *fighter);
void Fighter_KeepPlace(Fighter *fighter, f32 *pos, f32 *dir, s32 step);
void StruggleScene_Update(void);
void func_00211028(Fighter *fighter);
f32 Angle_Wrap(f32 angle);
void func_002115D0(Fighter *fighter);
void func_00211688(Fighter *fighter, s32 arg1);
void func_00211908(Fighter *fighter);
void func_002119D0(void);
void func_00211D80(Fighter *fighter, s32 arg1);
void func_00211FC8(Fighter *fighter);
void func_002120A8(Fighter *fighter);
void func_00212170(Fighter *fighter);
void func_00212240(Fighter *fighter);
void func_002128D8(f32 arg0);
void FighterVoice_Init(void);
void Fighter_UpdateState(Fighter *fighter);
void func_00216990(Fighter *fighter);
void func_00216CF0(Fighter *fighter);
void Fighter_TurnEyes(Fighter *fighter);
s32 func_0023F498(Fighter *fighter);
s32 func_0023F520(Fighter *fighter);
s32 CharaInfo_GetHealth(Fighter *fighter);
s32 CharaInfo_GetKiBars(Fighter *fighter);
s32 func_0023FC78(Fighter *fighter);
s32 func_0023FC88(Fighter *fighter);
void CharaModel_SetVoices(Chara *chara);
void CharaPose_Update(Chara *chara);
void PoseChara_SetSpherePos(Chara *chara, f32 *arg1);
void CharaPose_KeepRest(Chara *chara, s32 arg1);
void CharaPose_MakeNodes(Chara *chara);
void CharaSway_SetMove(Chara *chara, f32 *arg1);
void CharaSway_Update(Chara *chara);
void BodyHit_Update(void);
void Fighter_UpdateShown(void);
void Fighter_ClearBonusA(Fighter *fighter);
void Fighter_SetBonusA(Fighter *fighter, s32 idx, s32 value, s32 isAdded);
void FighterView_Update(Fighter *fighter);
void func_00202BC8(void);
void FighterFx_UpdateHits(Fighter *fighter);
void func_00206F90(Fighter *fighter);
s32 func_0020A700(s32 side);
void func_0020EB10(Fighter *fighter, f32 *pos, s32 arg2, s32 arg3);
void func_0020EB80(Fighter *fighter, f32 *pos, s32 arg2);
void func_0020FCB0(Fighter *fighter);
void func_0020FF28(Fighter *fighter);
void func_00210110(Fighter *fighter);
void func_00210360(Fighter *fighter);
void func_00210410(Fighter *fighter);
void func_00210670(Fighter *fighter);
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void Fighter_UpdateShake(Fighter *fighter);
void Fighter_UpdateVoice(Fighter *fighter);
void func_00213050(Fighter *fighter);
void Fighter_UpdateAttackVoice(Fighter *fighter);
void func_00213310(Fighter *fighter);
void func_002134D0(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);

/* Clears what belongs to one fight. */
void Fighter_Clear(Fighter *fighter) {
    CharaFiles *files;

    fighter->unk15C = func_001FB810(fighter);
    fighter->unk8EC = -1;
    memset(fighter->unk910, 0, sizeof(fighter->unk910));
    memset(fighter->unkA30, 0, sizeof(fighter->unkA30));
    memset(fighter->unkAC4, 0, sizeof(fighter->unkAC4));
    func_001F91F8(fighter);
    fighter->unkB8C = 0;
    fighter->unkB90 = 0;
    fighter->unkB78 = 0;
    fighter->unkB7C = 0;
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
        if (fighter->unk1434) {
            func_00206EA0(fighter);
        }
    }
    memset(gFighterSys->fighter, 0, gFighterSys->num * sizeof(Fighter));
    func_002128D8(0.5f);
    for (i = 0; i < Fighter_GetNum(); i++) {
        fighter = Fighter_Get(i);
        fighter->baseChara = &gCharaModels->chara[i];
        fighter->chara = &gCharaModels->chara[i];
        fighter->side = i;
        fighter->unk1538 = i;
        fighter->unk153C = i;
        FighterPad_InitMap(fighter, i);
        func_00211D80(fighter, 0);
        fighter->unk150 = Angle_Wrap(fighter->unk150 + 0.2f);
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            fighter->unk204 = (((GameWorkPads *)gGameWork)->pad + i)->unk0;
            fighter->unk208 = (((GameWorkPads *)gGameWork)->pad + i)->unk4 == 0;
        } else {
            fighter->unk204 = ((SaveDataPads *)gSaveData)->unk1094;
            fighter->unk208 = ((SaveDataPads *)gSaveData)->unk1098 == 0;
        }
        Fighter_SetBit(fighter, 0, 4, 1);
        fighter->unkC00 = 0;
        fighter->unkB48 = 1;
        fighter->unk101C = 0.5f;
        fighter->unk1020 = 500.0f;
        fighter->unk1F0 = 1.0f;
        fighter->unkC08 = -1;
        fighter->unkC0C = -1;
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
            fighter->member[j].unk8 = 1;
            fighter->order[j] = j;
            fighter->member[j].unk9 = 1;
            fighter->member[j].unk30 = (gBattle->side + i)->member[j].unk8;
            fighter->member[j].unk34 = (gBattle->side + i)->member[j].unkC;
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
            gauge->unk14 = 0;
            gauge->unk18 = 0;
            member = Fighter_GetMember(fighter, j);
            member->unkC = (gBattle->side + i)->member[j].unk18;
            member->unk10 = (gBattle->side + i)->member[j].unk1C;
            member->unk14 = (gBattle->side + i)->member[j].unk20;
            member->unk18 = (gBattle->side + i)->member[j].unk24;
            member->unk1C = (gBattle->side + i)->member[j].unk28;
            member->unk20 = (gBattle->side + i)->member[j].unk2C;
            member->unk24 = (gBattle->side + i)->member[j].unk30;
            member->unk28 = (gBattle->side + i)->member[j].unk38;
            if (member->unk28 & 0x100) {
                gauge->ki = gauge->kiMax;
            }
        }
        Fighter_GetGauge(fighter)->unk18 = CharaInfo_GetKiBars(fighter) * KI_UNIT;
        Fighter_GetGauge(fighter)->unk8 = CharaInfo_GetHealth(fighter);
        fighter->unk142C = -1;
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
    sceVu0CopyVector(fighter->body[0].unk10, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.pos, fighter->startPos);
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.unk20, fighter->startPos);
    fighter->body[0].unkB4 = fighter->body[0].unk10[1];
    fighter->body[1] = fighter->body[0];
    fighter->body[2] = fighter->body[0];
    sceVu0CopyVector(fighter->startPos, D_00344BE0);
    sceVu0CopyVector(fighter->startDir, D_00344BE0);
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
        if (func_0023F498(fighter) & 1) {
            f32 rate = (f32)gauge->health / gauge->healthMax;

            gauge->health = gauge->healthMax * rate;
        }
        if (func_0023F498(fighter) & 2) {
            gauge->health += 10000;
        }
        if (func_0023F498(fighter) & 4) {
            gauge->health += 20000;
        }
        if (func_0023F498(fighter) & 8) {
            gauge->ki = gauge->kiMax;
        }
        if (func_0023F498(fighter) & 0x10) {
            gauge->unk28 = 0;
        }
        if (gauge->health <= 0) {
            gauge->health = 1;
        }
        if (gauge->health > gauge->healthMax) {
            gauge->health = gauge->healthMax;
        }
        Fighter_GetGauge(fighter)->unk18 = CharaInfo_GetKiBars(fighter) * KI_UNIT;
        if (gauge->unk28) {
            CHARA_STATE(fighter)->flags |= 0x10000000;
        }
        break;
    case 0x32:
    case 0x33:
        if (fighter->memberNum > 0) {
            fighter->unk1180 = func_00203188(fighter);
        }
        gauge = Fighter_GetGauge(fighter);
        Fighter_SetBit(fighter, 1, 0x20000, 1);
        fighter->unk1188 = 0;
        if (Fighter_GetGauge(fighter)->unk18 == 0) {
            Fighter_GetGauge(fighter)->unk18 = CharaInfo_GetKiBars(fighter) * KI_UNIT;
        }
        if (Fighter_GetGauge(fighter)->unk8 == 0) {
            Fighter_GetGauge(fighter)->unk8 = CharaInfo_GetHealth(fighter);
        }
        if (func_00203C58(fighter, 0x800000000)) {
            gauge->unk14 = gauge->unk18;
        }
        if (gauge->unk20 > 0) {
            func_002037C8(fighter, gauge->unk20);
            gauge->unk20 = 0;
        }
        if (gauge->unk24 > 0) {
            func_00203810(fighter, gauge->unk24);
            gauge->unk24 = 0;
        }
        if (Fighter_GetGauge(fighter)->unk2C) {
            CharaModel_SetVoices(fighter->chara);
        }
        if (gauge->unk28) {
            CHARA_STATE(fighter)->flags |= 0x10000000;
        }
        break;
    }
}

/* The fighter came back in a new form (guess). */
void Fighter_InitRestored(s32 side) {
    Fighter *fighter = Fighter_Get(side);
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    FighterBody *body = &fighter->body[0];
    s32 lost;

    memset(body, 0, sizeof(FighterBody));
    sceVu0CopyVector(body->pos, fighter->startPos);
    sceVu0CopyVector(fighter->body[0].unk10, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.pos, fighter->startPos);
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, fighter->startDir);
    sceVu0CopyVector(fighter->chara->coord.unk20, fighter->startPos);
    fighter->body[0].unkB4 = fighter->body[0].unk10[1];
    fighter->body[1] = fighter->body[0];
    fighter->body[2] = fighter->body[0];
    sceVu0CopyVector(fighter->startPos, D_00344BE0);
    sceVu0CopyVector(fighter->startDir, D_00344BE0);
    Fighter_Clear(fighter);
    CharaModel_SetVoices(fighter->chara);
    Fighter_SetBit(fighter, 3, 0x1000, 1);
    Fighter_GetCurMember(fighter)->chara = CHARA_STATE(fighter)->health;
    Fighter_GetCurMember(fighter)->variant = CHARA_STATE(fighter)->healthMax;
    lost = gauge->healthMax - gauge->unk8;
    gauge->unk8 = CharaInfo_GetHealth(fighter);
    gauge->healthMax = gauge->unk8 + lost;
    gauge->health = gauge->healthMax;
    Fighter_GetGauge(fighter)->unk18 = CharaInfo_GetKiBars(fighter) * KI_UNIT;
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
    sceVu0CopyVector((f32 *)fighter->chara->coord.unk10, fighter->body[0].unk10);
    Fighter_Clear(fighter);
    a = func_00202DD8(fighter, fighter->unk990);
    b = func_00202DD8(fighter, fighter->unk994);
    unkC = a->unkC + b->unkC;
    unk10 = a->unk10 + b->unk10;
    unk14 = a->unk14 + b->unk14;
    unk18 = a->unk18 + b->unk18;
    unk1C = a->unk1C + b->unk1C;
    unk20 = a->unk20 + b->unk20;
    unk24 = a->unk24 + b->unk24;
    unk28 = a->unk28 | b->unk28;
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
    idx = func_00202FC8(fighter, fighter->unk990);
    if (idx >= 0) {
        Fighter_GetMember(fighter, idx)->chara = CHARA_STATE(fighter)->health;
        Fighter_GetMember(fighter, idx)->variant = CHARA_STATE(fighter)->healthMax;
    }
    func_00203040(fighter, fighter->unk994);
    a = Fighter_GetCurMember(fighter);
    a->unkC = unkC;
    a->unk10 = unk10;
    a->unk14 = unk14;
    a->unk18 = unk18;
    a->unk1C = unk1C;
    a->unk20 = unk20;
    a->unk24 = unk24;
    a->unk28 = unk28;
    a->gauge.health = health;
    a->gauge.healthMax = healthMax;
    a->gauge.unk8 = CharaInfo_GetHealth(fighter);
    a->gauge.ki = ki;
    a->gauge.kiMax = KI_UNIT;
    a->gauge.unk18 = CharaInfo_GetKiBars(fighter) * KI_UNIT;
    if (func_0023F520(fighter) & 2) {
        a->gauge.health += 10000;
    }
    if (func_0023F520(fighter) & 4) {
        a->gauge.health += 20000;
    }
    if (func_0023F520(fighter) & 8) {
        a->gauge.ki = a->gauge.kiMax;
    }
    if (func_0023F520(fighter) & 0x10) {
        a->gauge.unk28 = 0;
    }
    if (func_0023F520(fighter) & 0x20) {
        a->gauge.unk1C = 30000;
        a->gauge.ki = a->gauge.kiMax;
        Fighter_SetBit(fighter, 0, 0x800, 1);
    }
    if (a->gauge.health > a->gauge.healthMax) {
        a->gauge.health = a->gauge.healthMax;
    }
    if (a->gauge.ki > a->gauge.kiMax) {
        a->gauge.ki = a->gauge.kiMax;
    }
    if (a->gauge.unk14 > a->gauge.unk18) {
        a->gauge.unk14 = a->gauge.unk18;
    }
}

/* Puts the fighter back to its start, after a scene. Not matching yet: unkC0C is stored in front of unkC00. */
#ifdef NON_MATCHING
void Fighter_Restart(Fighter *fighter) {
    FighterBody *body;

    if (fighter->unk1434) {
        func_00206EA0(fighter);
    }
    Fighter_SetBit(fighter, 0, 2, 0);
    Fighter_SetBit(fighter, 0, 4, 1);
    Fighter_SetBit(fighter, 0, 1, 1);
    Fighter_SetBit(fighter, 0, 0x400000, 1);
    Fighter_SetBit(fighter, 9, 0x10000, 0);
    body = &fighter->body[0];
    memset(body, 0, sizeof(FighterBody));
    func_00211D80(fighter, 0);
    fighter->body[1] = fighter->body[0];
    fighter->body[2] = fighter->body[0];
    fighter->unkC00 = 2;
    fighter->unkB48 = 1;
    fighter->unk101C = 0.5f;
    fighter->unk1020 = 500.0f;
    fighter->delay = 0;
    fighter->unkC08 = -1;
    fighter->nextDelay = 0;
    fighter->unk98C = 0;
    fighter->unkC0C = -1;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/fighter", Fighter_Restart);
#endif

/* Puts all fighters into the pose at the start of a round. */
void Fighter_ResetAll(void) {
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter = Fighter_Get(i);

        memset(fighter->body, 0, sizeof(fighter->body));
        func_00211D80(fighter, 0);
        fighter->unkC00 = 1;
        fighter->unkC08 = -1;
        fighter->unkC0C = -1;
        fighter->unkAC4[0] = 0;
        Fighter_SetBit(fighter, 0, 2, 0);
        Fighter_SetBit(fighter, 0, 4, 1);
        memset(fighter->unk13C, 0, sizeof(fighter->unk13C));
        func_00211688(fighter, 1);
        if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x10) || fighter->unkB48 >= 3) {
            Fighter_SetBit(fighter, 9, 0x2000000, 1);
        }
        fighter->unkB48 = 1;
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
        if (func_0020A658(i)) {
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
        if (!func_0020A658(i)) {
            func_00211028(Fighter_Get(i));
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (func_0020A658(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        fighter->body[1] = fighter->body[0];
        fighter->prevInput = fighter->input;
        FighterPad_Update(fighter, fighter->unk153C);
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
        func_002115D0(fighter);
        func_0020E998(fighter);
        fighter->input.unk88 = 0;
        fighter->input.unkC0 = 0;
        fighter->input.unkB8 = -1;
        fighter->input.unkBC = -1;
        memset(fighter->input.unk90, 0, sizeof(fighter->input.unk90));
        fighter->input.unkB0 = 0;
        fighter->input.unkB4 = 0;
        func_001F9D68(fighter, 0.0f);
        func_001FA360(fighter, 2.0f);
        Fighter_GetBody(fighter)->unkD4 = 0.0f;
        fighter->unkC04 = fighter->unkC00;
        func_001FA380(fighter, 1.0f);
        fighter->unkBD4 = 0;
        if (Fighter_IsBit(fighter, 0, 0x800)) {
            fighter->unk9A4 = func_0023FC78(fighter);
            fighter->unk9AC = func_0023FC88(fighter);
        } else {
            fighter->unk9A4 = 1;
            fighter->unk9AC = 1;
        }
        if (func_00203C58(fighter, 2)) {
            fighter->unk9A4 += 2;
        } else if (func_00203C58(fighter, 1)) {
            fighter->unk9A4 += 1;
        }
        Fighter_SetBit(fighter, 1, 0x100, 1);
        if (func_00203C58(fighter, 0x800)) {
            gFighterSys->flags |= FIGHTERS_FLAG_8;
        }
        if (func_00203C58(fighter, 0x1000)) {
            gFighterSys->flags |= FIGHTERS_FLAG_10;
        }
        if (gBattle->setup.mode == 5) {
            Fighter_GetCurMember(fighter)->unk30 = (gBattle->side + i)->member[0].unk8;
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            FighterBody *body;

            fighter = Fighter_Get(i);
            body = Fighter_GetBody(fighter);
            Fighter_KeepPlace(fighter, body->pos, Fighter_GetBody(fighter)->unk10, 0);
        }
    }
    func_0020E0E8();
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            func_0020DBC0(Fighter_Get(i));
        }
    }
}

/* Takes over the place that a step has led to, for every fighter (guess). */
#define SEND_STEP(step) \
    for (i = 0; i < Fighter_GetNum(); i++) { \
        if (!func_0020A658(i)) { \
            FighterBody *body; \
\
            fighter = Fighter_Get(i); \
            body = Fighter_GetBody(fighter); \
            Fighter_KeepPlace(fighter, body->pos, Fighter_GetBody(fighter)->unk10, step); \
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
        if (func_0020A658(i) || (Fighter_Get(i)->chara->contact.flags & 0x800)) {
            canHit = 0;
            break;
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            Fighter_SetBit(Fighter_Get(i), 9, 2, 1);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            fighter = Fighter_Get(i);
            Fighter_UpdateState(fighter);
            func_0020E1D0(fighter);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            Fighter_SetBit(Fighter_Get(i), 9, 2, 0);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            fighter = Fighter_Get(i);
            Fighter_SetBit(fighter, 1, 0x100, 0);
            if (Fighter_IsBit(fighter, 2, 2)) {
                CharaPose_KeepRest(fighter->chara, 1);
            } else {
                CharaPose_KeepRest(fighter->chara, 0);
            }
            func_00211688(fighter, 1);
            func_00211FC8(fighter);
            func_002120A8(fighter);
            func_00212170(fighter);
            func_00212240(fighter);
            CharaPose_Update(fighter->chara);
            func_001F9E90(fighter);
            func_0020DE38(fighter);
            CharaPose_MakeNodes(fighter->chara);
            func_002115D0(fighter);
            func_00211908(fighter);
            func_00206F18(fighter);
            func_001FBEB0(fighter);
        }
    }
    func_0020DEA0();
    SEND_STEP(1)
    Fighter_UpdateTouch();
    func_0020E520();
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            fighter = Fighter_Get(i);
            func_00216CF0(fighter);
            func_0020D860(fighter);
            func_00216990(fighter);
            func_00211688(fighter, 0);
            CharaPose_MakeNodes(fighter->chara);
            func_002115D0(fighter);
        }
    }
    SEND_STEP(2)
    for (i = 0; i < Fighter_GetNum(); i++) {
        s32 isReset = 1;

        if (!func_0020A658(i)) {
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
            func_002115D0(fighter);
        }
    }
    SEND_STEP(3)
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            func_0020D450(Fighter_Get(i));
        }
    }
    SEND_STEP(4)
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            fighter = Fighter_Get(i);
            func_00211688(fighter, 0);
            CharaPose_MakeNodes(fighter->chara);
            func_002115D0(fighter);
        }
    }
    SEND_STEP(5)
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            fighter = Fighter_Get(i);
            CharaSway_SetMove(fighter->chara, (f32 *)((u8 *)Fighter_GetBody(fighter) + 0x40));
            CharaSway_Update(fighter->chara);
            Fighter_TurnEyes(fighter);
            CharaPose_MakeNodes(fighter->chara);
            func_001FB830(fighter);
            FighterFx_Update(fighter);
        }
    }
    func_002119D0();
    if (canHit) {
        BodyHit_Update();
        func_00201F90();
    } else {
        for (i = 0; i < Fighter_GetNum(); i++) {
            if (!func_0020A658(i)) {
                func_00202078(Fighter_Get(i));
            }
        }
    }
    StruggleScene_Update();
}

/* The last step of a picture: the state of now becomes the last one. */
void func_001F7FE0(void) {
    Fighter *fighter;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return;
    }
    func_00202BC8();
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            func_002115D0(Fighter_Get(i));
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (!func_0020A658(i)) {
            FighterBody *body;

            fighter = Fighter_Get(i);
            body = Fighter_GetBody(fighter);
            Fighter_KeepPlace(fighter, body->pos, Fighter_GetBody(fighter)->unk10, 6);
        }
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (func_0020A658(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        func_00206F90(fighter);
        FighterFx_UpdateHits(fighter);
        Fighter_UpdateShake(fighter);
        func_0020EB10(fighter, Fighter_GetBody(fighter)->unk40, 0, 1);
        func_0020EB80(fighter, Fighter_GetBody(fighter)->unk50, 0);
        if (Fighter_GetGauge(fighter)->health < 20000) {
            Fighter_GetGauge(fighter)->unk2B = 1;
            if (Fighter_IsBit(fighter, 6, 0x10) && !Fighter_GetGauge(fighter)->unk28) {
                Fighter_GetGauge(fighter)->unk28 = 1;
                CHARA_MARKS(fighter)->flags |= 0x10000000;
            }
            if (!(func_0023F430(fighter) & 0x80) && fighter->unkAC4[5] <= 0 && fighter->unkAC4[6] <= 0 &&
                !Fighter_IsBit(fighter, 0, 0x800)) {
                Fighter_GetGauge(fighter)->unk29 = 1;
            } else {
                Fighter_GetGauge(fighter)->unk29 = 0;
            }
        } else {
            Fighter_GetGauge(fighter)->unk29 = 0;
            Fighter_GetGauge(fighter)->unk2B = 0;
        }
        Fighter_SetBit(fighter, 11, 0x3F, 0);
        fighter->body[2] = fighter->body[1];
        fighter->oldInput = fighter->prevInput;
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (func_0020A658(i)) {
            continue;
        }
        fighter = Fighter_Get(i);
        if (Fighter_IsBit(fighter, 6, 2)) {
            if (!Fighter_IsBit(fighter, 9, 0x100000)) {
                if (func_0020A700(fighter->side)) {
                    func_0020EB10(fighter, Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, 1, 3);
                } else {
                    func_0020EB10(fighter, Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, 1, 4);
                }
            } else {
                sceVu0CopyVector(Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, D_00344BE0);
            }
        } else {
            sceVu0CopyVector(Fighter_Get(Fighter_GetOtherSide(fighter))->unkBE0, D_00344BE0);
        }
        FighterView_Update(fighter);
    }
}

/* Updates what follows from the fighters' state; while the fight stands still, only the part that goes on. */
void func_001F8420(void) {
    Fighter *fighter;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            func_0020FF28(Fighter_Get(i));
        }
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            func_0020FF28(Fighter_Get(i));
        }
        return;
    }
    for (i = 0; i < Fighter_GetNum(); i++) {
        if (func_0020A658(i)) {
            func_0020FF28(Fighter_Get(i));
            continue;
        }
        fighter = Fighter_Get(i);
        func_0020FCB0(fighter);
        func_00210110(fighter);
        func_00210670(fighter);
        func_00210360(fighter);
        func_00210410(fighter);
        Fighter_UpdateVoice(fighter);
        func_00213050(fighter);
        Fighter_UpdateAttackVoice(fighter);
        func_00213310(fighter);
        func_002134D0(fighter);
        if (Fighter_IsBit(fighter, 6, 8) || fighter->unkB78 > 0) {
            CHARA_MARKS(fighter)->flags |= 0x2000000;
        } else {
            CHARA_MARKS(fighter)->flags &= ~0x2000000;
        }
        Fighter_ClearBonusA(fighter);
        if (Fighter_GetGauge(fighter)->unk2C) {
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
        if (func_00203C58(fighter, 0x40000000000)) {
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
        if (!func_0020A658(i)) {
            Fighter_Get(i);
        }
    }
}

#define COPY_BIT(from, bit, to) \
    if (Fighter_IsBit(from, 16, bit)) { \
        *flags |= to; \
    }

/*
 * Notes for each side what its fighter did in the battle, and how much health the team has left.
 * 96 of 578 instructions differ: ours keeps the addresses of the results in other registers and steps other ones.
 */
#ifdef NON_MATCHING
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
        s64 *flags = &sides->flags[i];

        *flags = 0;
        COPY_BIT(other, 1, 0x1)
        COPY_BIT(other, 2, 0x2)
        COPY_BIT(other, 4, 0x4)
        COPY_BIT(other, 8, 0x8)
        COPY_BIT(other, 0x10, 0x10)
        COPY_BIT(other, 0x20, 0x20)
        if (Fighter_IsBit(fighter, 16, 0x40) && Fighter_IsBit(fighter, 16, 0x80) &&
            Fighter_IsBit(fighter, 16, 0x100) && Fighter_IsBit(fighter, 16, 0x200) &&
            Fighter_IsBit(fighter, 16, 0x400)) {
            *flags |= 0x800;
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
            sides->flags[i] |= 0x2000000;
        }
        if (!Fighter_IsBit(fighter, 16, 0x100000)) {
            *flags |= 0x8000000;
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
            *flags |= 0x40;
        }
        if (Fighter_IsBit(fighter, 0, 0x100)) {
            *flags |= 0x80;
        }
        sum = 0;
        for (j = 0; j < fighter->memberNum; j++) {
            for (k = 0; k < 5; k++) {
                sum += Fighter_GetMemberGauge(fighter, j)->unk30[k];
            }
        }
        if (fighter->unk1438 > 0 && fighter->unk1448 == 0 && fighter->unk144C == 0 && sum == 0) {
            *flags |= 0x100;
        }
        if (fighter->unk143C + fighter->unk1440 >= 150) {
            *flags |= 0x200;
        }
        if (other->unk1440 >= 30) {
            *flags |= 0x10000000;
        }
        if (fighter->unk1444 >= 5) {
            *flags |= 0x400;
        }
        if (fighter->unk1454 > 0) {
            *flags |= 0x1000;
        }
        if (fighter->unk1438 == 0 && fighter->unk144C == 0 && fighter->unk1448 > 0 && sum == 0) {
            *flags |= 0x40000;
        }
        if (fighter->unk1438 == 0 && fighter->unk1448 == 0 && fighter->unk144C == 0 && sum > 0) {
            *flags |= 0x100000;
        }
        for (j = 0; j < fighter->memberNum; j++) {
            if (Fighter_GetMemberGauge(fighter, j)->unk30[0] > 0 && Fighter_GetMemberGauge(fighter, j)->unk30[1] > 0 &&
                Fighter_GetMemberGauge(fighter, j)->unk30[2] > 0 && Fighter_GetMemberGauge(fighter, j)->unk30[3] > 0 &&
                Fighter_GetMemberGauge(fighter, j)->unk30[4] > 0) {
                *flags |= 0x200000;
                break;
            }
        }
        if (fighter->unk1438 <= fighter->unk1450 && fighter->unk1448 == 0 && sum == 0) {
            *flags |= 0x400000;
        }
        if (fighter->unk1458 > 0) {
            *flags |= 0x4000000;
        }
        if (!fighter->unk1464) {
            *flags |= 0x4000000000000;
        }
        if (fighter->unk1465) {
            *flags |= 0x8000000000000;
        }
        sides->unk10[i] = other->unk145C;
        sides->unk20[i] = other->unk1460;
        health = 0;
        healthMax = 0;
        for (j = 0; j < fighter->memberNum; j++) {
            health += Fighter_GetMemberGauge(fighter, j)->health;
            healthMax += Fighter_GetMemberGauge(fighter, j)->healthMax;
        }
        sides->health[i] = (f32)health / healthMax * 100.0f;
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/fighter", Fighter_FillResult);
#endif

/* Lets the players steer each other's fighter, or their own again (guess). */
void Fighter_SwapSides(void) {
    Fighter *fighter;
    s32 i;

    gFighterSys->flags ^= FIGHTERS_SWAPPED;
    if (gFighterSys->flags & FIGHTERS_SWAPPED) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            fighter->side = i;
            fighter->unk1538 = i ^ 1;
            fighter->unk153C = i ^ 1;
            FighterPad_InitMap(fighter, i ^ 1);
        }
    } else {
        for (i = 0; i < Fighter_GetNum(); i++) {
            fighter = Fighter_Get(i);
            fighter->side = i;
            fighter->unk1538 = i;
            fighter->unk153C = i;
            FighterPad_InitMap(fighter, i);
        }
    }
}
