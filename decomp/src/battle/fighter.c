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

extern CharaWork *D_00387A40;
extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

void func_001F9AC8(Fighter *fighter, s32 arg1);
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
void func_00206968(Fighter *fighter);
void func_00206EA0(Fighter *fighter);
void func_00206F18(Fighter *fighter);
void func_00207340(Fighter *fighter, s32 side);
void func_00207630(Fighter *fighter, s32 side);
void func_0020D450(Fighter *fighter);
void func_0020D860(Fighter *fighter);
void func_0020DBC0(Fighter *fighter);
void func_0020DE38(Fighter *fighter);
void func_0020DEA0(void);
void func_0020E0E8(void);
void func_0020E1D0(Fighter *fighter);
void func_0020E520(void);
void func_0020E998(Fighter *fighter);
void func_0020E9A0(Fighter *fighter, f32 *pos, f32 *dir, s32 step);
void func_0020F9D8(void);
void func_00211028(Fighter *fighter);
f32 func_002111E8(f32 angle);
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
void func_00212DB0(void);
void func_00214A08(Fighter *fighter);
void func_00216990(Fighter *fighter);
void func_00216CF0(Fighter *fighter);
void func_0023DE40(Fighter *fighter);
s32 func_0023F498(Fighter *fighter);
s32 func_0023F520(Fighter *fighter);
s32 func_0023F960(Fighter *fighter);
s32 func_0023F9B0(Fighter *fighter);
s32 func_0023FC78(Fighter *fighter);
s32 func_0023FC88(Fighter *fighter);
void func_0025DB98(Chara *chara);
void func_0025F2A0(Chara *chara);
void func_00260910(Chara *chara, f32 *arg1);
void func_00260BF8(Chara *chara, s32 arg1);
void func_00260D48(Chara *chara);
void func_0026A360(Chara *chara, f32 *arg1);
void func_0026A3B0(Chara *chara);
void BodyHit_Update(void);
void Fighter_UpdateShown(void);
void Fighter_ClearBonusA(Fighter *fighter);
void Fighter_SetBonusA(Fighter *fighter, s32 idx, s32 value, s32 isAdded);
void func_001FBF58(Fighter *fighter);
void func_00202BC8(void);
void func_00206A58(Fighter *fighter);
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
s32 func_00210DD8(Fighter *fighter); /* side of the other one */
void func_00212AD8(Fighter *fighter);
void func_00212DE0(Fighter *fighter);
void func_00213050(Fighter *fighter);
void func_002130B0(Fighter *fighter);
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
    func_002113C0(fighter, 0, 0x4000, 0);
    func_002113C0(fighter, 0, 0x1000, 0);
    func_002113C0(fighter, 0, 0x10000, 0);
    func_002113C0(fighter, 8, 1, 0);
}

/* Sets all fighters up for a new fight. */
void Fighter_InitAll(void) {
    Fighter *fighter;
    s32 i;
    s32 j;

    D_00387930->flags = 0;
    D_00387930->unkC = 0;
    D_00387930->unk10 = 0;
    D_00387930->frame = 0;
    D_00387930->wait = 0;
    memset(D_00387930->unk30, 0, sizeof(D_00387930->unk30));
    for (i = 0; i < func_00211270(); i++) {
        fighter = func_00211288(i);
        if (fighter->unk1434) {
            func_00206EA0(fighter);
        }
    }
    memset(D_00387930->fighter, 0, D_00387930->num * sizeof(Fighter));
    func_002128D8(0.5f);
    for (i = 0; i < func_00211270(); i++) {
        fighter = func_00211288(i);
        fighter->baseChara = &D_00387A40->chara[i];
        fighter->chara = &D_00387A40->chara[i];
        fighter->side = i;
        fighter->unk1538 = i;
        fighter->unk153C = i;
        func_00207340(fighter, i);
        func_00211D80(fighter, 0);
        fighter->unk150 = func_002111E8(fighter->unk150 + 0.2f);
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            fighter->unk204 = (((GameWorkPads *)gGameWork)->pad + i)->unk0;
            fighter->unk208 = (((GameWorkPads *)gGameWork)->pad + i)->unk4 == 0;
        } else {
            fighter->unk204 = ((SaveDataPads *)gSaveData)->unk1094;
            fighter->unk208 = ((SaveDataPads *)gSaveData)->unk1098 == 0;
        }
        func_002113C0(fighter, 0, 4, 1);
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
            FighterGauge *gauge = func_00202E60(fighter, j);
            FighterMember *member;

            gauge->health = (gBattle->side + i)->member[j].unk44;
            gauge->healthMax = (gBattle->side + i)->member[j].unk48;
            gauge->ki = (gBattle->side + i)->member[j].unk40;
            gauge->kiMax = KI_UNIT;
            gauge->unk14 = 0;
            gauge->unk18 = 0;
            member = func_00202DA0(fighter, j);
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
        func_00202E80(fighter)->unk18 = func_0023F9B0(fighter) * KI_UNIT;
        func_00202E80(fighter)->unk8 = func_0023F960(fighter);
        fighter->unk142C = -1;
    }
}

/* The fighter became another one, by a change of its form or of the member in play. */
void Fighter_InitChanged(s32 side) {
    Fighter *fighter = func_00211288(side);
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
    func_002113C0(fighter, 3, 0x1000, 1);
    switch (func_00217488(fighter)) {
    case 0x2E:
    case 0x2F:
    case 0x30:
    case 0x31:
        func_00202DC0(fighter)->chara = CHARA_STATE(fighter)->health;
        gauge = func_00202E80(fighter);
        lost = gauge->healthMax - gauge->unk8;
        gauge->unk8 = func_0023F960(fighter);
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
        func_00202E80(fighter)->unk18 = func_0023F9B0(fighter) * KI_UNIT;
        if (gauge->unk28) {
            CHARA_STATE(fighter)->flags |= 0x10000000;
        }
        break;
    case 0x32:
    case 0x33:
        if (fighter->memberNum > 0) {
            fighter->unk1180 = func_00203188(fighter);
        }
        gauge = func_00202E80(fighter);
        func_002113C0(fighter, 1, 0x20000, 1);
        fighter->unk1188 = 0;
        if (func_00202E80(fighter)->unk18 == 0) {
            func_00202E80(fighter)->unk18 = func_0023F9B0(fighter) * KI_UNIT;
        }
        if (func_00202E80(fighter)->unk8 == 0) {
            func_00202E80(fighter)->unk8 = func_0023F960(fighter);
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
        if (func_00202E80(fighter)->unk2C) {
            func_0025DB98(fighter->chara);
        }
        if (gauge->unk28) {
            CHARA_STATE(fighter)->flags |= 0x10000000;
        }
        break;
    }
}

/* The fighter came back in a new form (guess). */
void Fighter_InitRestored(s32 side) {
    Fighter *fighter = func_00211288(side);
    FighterGauge *gauge = func_00202E80(fighter);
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
    func_0025DB98(fighter->chara);
    func_002113C0(fighter, 3, 0x1000, 1);
    func_00202DC0(fighter)->chara = CHARA_STATE(fighter)->health;
    func_00202DC0(fighter)->variant = CHARA_STATE(fighter)->healthMax;
    lost = gauge->healthMax - gauge->unk8;
    gauge->unk8 = func_0023F960(fighter);
    gauge->healthMax = gauge->unk8 + lost;
    gauge->health = gauge->healthMax;
    func_00202E80(fighter)->unk18 = func_0023F9B0(fighter) * KI_UNIT;
    func_002113C0(fighter, 12, 0x40000, 1);
    func_001F9AC8(fighter, 0);
}

#define MIN_OF(a, max) ((a) > (max) ? (max) : (a))

/* Two members of the team became one: their values are added up. */
void Fighter_InitFused(s32 side) {
    Fighter *fighter = func_00211288(side);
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
        func_00202DA0(fighter, idx)->chara = CHARA_STATE(fighter)->health;
        func_00202DA0(fighter, idx)->variant = CHARA_STATE(fighter)->healthMax;
    }
    func_00203040(fighter, fighter->unk994);
    a = func_00202DC0(fighter);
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
    a->gauge.unk8 = func_0023F960(fighter);
    a->gauge.ki = ki;
    a->gauge.kiMax = KI_UNIT;
    a->gauge.unk18 = func_0023F9B0(fighter) * KI_UNIT;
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
        func_002113C0(fighter, 0, 0x800, 1);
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
    func_002113C0(fighter, 0, 2, 0);
    func_002113C0(fighter, 0, 4, 1);
    func_002113C0(fighter, 0, 1, 1);
    func_002113C0(fighter, 0, 0x400000, 1);
    func_002113C0(fighter, 9, 0x10000, 0);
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

    for (i = 0; i < func_00211270(); i++) {
        Fighter *fighter = func_00211288(i);

        memset(fighter->body, 0, sizeof(fighter->body));
        func_00211D80(fighter, 0);
        fighter->unkC00 = 1;
        fighter->unkC08 = -1;
        fighter->unkC0C = -1;
        fighter->unkAC4[0] = 0;
        func_002113C0(fighter, 0, 2, 0);
        func_002113C0(fighter, 0, 4, 1);
        memset(fighter->unk13C, 0, sizeof(fighter->unk13C));
        func_00211688(fighter, 1);
        if ((func_001FA3A8(func_001FA390(fighter)) & 0x10) || fighter->unkB48 >= 3) {
            func_002113C0(fighter, 9, 0x2000000, 1);
        }
        fighter->unkB48 = 1;
        func_001F9AC8(fighter, 0);
        func_0025F2A0(fighter->chara);
        func_00260D48(fighter->chara);
    }
}

void Fighter_Init(s32 num) {
    s32 size = num * sizeof(Fighter);

    D_00387930 = Mem_Alloc(sizeof(FighterSys));
    memset(D_00387930, 0, sizeof(FighterSys));
    D_00387930->fighter = Mem_Alloc(size);
    memset(D_00387930->fighter, 0, size);
    D_00387930->num = num;
    D_00387930->unk14 = gBattle->archive + (gBattle->archive[1] >> 2);
    D_00387930->unk1C = gBattle->archive + (gBattle->archive[6] >> 2);
    func_00212DB0();
    Fighter_InitAll();
}

void Fighter_Term(void) {
    if (D_00387930 != NULL) {
        if (D_00387930->fighter != NULL) {
            Mem_Free(D_00387930->fighter);
            D_00387930->fighter = NULL;
        }
        Mem_Free(D_00387930);
        D_00387930 = NULL;
    }
}

/* Decides which of the two waits when both want to act (guess). */
void Fighter_UpdateDelays(void) {
    s32 kind[BATTLE_SIDES] = { 0, 0 };
    Fighter *fighter;
    s32 max = 0;
    s32 i;

    for (i = 0; i < func_00211270(); i++) {
        fighter = func_00211288(i);
        if (func_00211310(fighter, 9, 0x10000)) {
            kind[i] = 2;
        } else if (func_00211310(fighter, 9, 0x20000)) {
            kind[i] = 1;
        }
        if (max < kind[i]) {
            max = kind[i];
        }
    }
    if (max > 0) {
        for (i = 0; i < func_00211270(); i++) {
            fighter = func_00211288(i);
            fighter->nextDelay = 1;
            fighter->unk98C = 0;
        }
        for (i = 0; i < func_00211270(); i++) {
            fighter = func_00211288(i);
            if (max == kind[i]) {
                fighter->nextDelay = 0;
                fighter->unk98C = 0;
                if (max >= 2) {
                    break;
                }
            }
            if (func_00211310(fighter, 9, 0x40000) && max == 1) {
                fighter->nextDelay = 0;
                fighter->unk98C = 0;
            }
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        fighter = func_00211288(i);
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

    for (i = 0; i < func_00211270(); i++) {
        if (func_00211310(func_00211288(i), 9, 4)) {
            only = i;
            break;
        }
    }
    if (only < 0) {
        for (i = 0; i < func_00211270(); i++) {
            fighter = func_00211288(i);
            if (func_00211310(fighter, 9, 0x100000) || func_00211310(fighter, 9, 0x4000)) {
                CHARA_STATE(fighter)->flags &= ~2;
            } else {
                CHARA_STATE(fighter)->flags |= 2;
            }
        }
    } else {
        for (i = 0; i < func_00211270(); i++) {
            fighter = func_00211288(i);
            if (i == only) {
                if (func_00211310(fighter, 9, 0x100000) || func_00211310(fighter, 9, 0x4000)) {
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

    for (i = 0; i < func_00211270(); i++) {
        Fighter *fighter = func_00211288(i);
        u32 *flags = &fighter->chara->contact.flags;

        *flags &= ~0x800;
        if (func_0020A658(i)) {
            *flags |= 0x800;
        } else if (func_00211310(fighter, 5, 0x20) || func_00211310(fighter, 6, 2) ||
                   func_00211310(fighter, 3, 0x800)) {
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
    D_00387930->flags &= ~(FIGHTERS_FLAG_8 | FIGHTERS_FLAG_10);
    if (BattleState_GetPhase() == 3 || BattleState_GetPhase() == 2) {
        if (!(gBattle->flags & BATTLE_FLAGS_NO_TIME)) {
            D_00387930->frame++;
            D_00387930->frame &= 0x3FFFFFFF;
        }
        if (D_00387930->wait > 0) {
            D_00387930->wait--;
        }
        if (!(D_00387930->flags & FIGHTERS_READY)) {
            Fighter_InitAll();
        }
        D_00387930->flags |= FIGHTERS_READY;
    }
    isReset = 0;
    for (i = 0; i < func_00211270(); i++) {
        if (func_00211310(func_00211288(i), 11, 0x80)) {
            isReset = 1;
            break;
        }
    }
    if (isReset) {
        for (i = 0; i < func_00211270(); i++) {
            Fighter_Restart(func_00211288(i));
        }
        BtlScene_Reset(4);
    }
    Fighter_UpdateDelays();
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            func_00211028(func_00211288(i));
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (func_0020A658(i)) {
            continue;
        }
        fighter = func_00211288(i);
        fighter->body[1] = fighter->body[0];
        fighter->prevInput = fighter->input;
        func_00207630(fighter, fighter->unk153C);
        func_002113C0(fighter, 2, 0x1C02, 0);
        func_002113C0(fighter, 3, 0x3FEBFF, 0);
        func_002113C0(fighter, 1, 0x7F234C0, 0);
        func_002113C0(fighter, 5, 0xD61, 0);
        func_002113C0(fighter, 6, 0x1E, 0);
        func_002113C0(fighter, 7, 0x80320, 0);
        func_002113C0(fighter, 8, 6, 0);
        func_002113C0(fighter, 9, 0x3DEF5E64, 0);
        func_002113C0(fighter, 11, 0x80, 0);
        func_002113C0(fighter, 13, 0x3F, 0);
        func_002113C0(fighter, 14, 0x3FEF, 0);
        func_002113C0(fighter, 15, 0x7FFC7F, 0);
        memset(fighter->input.unk44, 0, sizeof(fighter->input.unk44));
        func_002113C0(fighter, 0, 0x100000, 0);
        func_002113C0(fighter, 0, 0x200000, 0);
        func_002113C0(fighter, 0, 0x400000, 0);
        switch (BattleState_GetPhase()) {
        case 0:
        case 1:
            func_002113C0(fighter, 0, 0x100000, 1);
            break;
        case 2:
            func_002113C0(fighter, 0, 0x200000, 1);
            break;
        case 3:
            func_002113C0(fighter, 0, 0x400000, 1);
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
        func_002112C8(fighter)->unkD4 = 0.0f;
        fighter->unkC04 = fighter->unkC00;
        func_001FA380(fighter, 1.0f);
        fighter->unkBD4 = 0;
        if (func_00211310(fighter, 0, 0x800)) {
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
        func_002113C0(fighter, 1, 0x100, 1);
        if (func_00203C58(fighter, 0x800)) {
            D_00387930->flags |= FIGHTERS_FLAG_8;
        }
        if (func_00203C58(fighter, 0x1000)) {
            D_00387930->flags |= FIGHTERS_FLAG_10;
        }
        if (gBattle->setup.mode == 5) {
            func_00202DC0(fighter)->unk30 = (gBattle->side + i)->member[0].unk8;
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            FighterBody *body;

            fighter = func_00211288(i);
            body = func_002112C8(fighter);
            func_0020E9A0(fighter, body->pos, func_002112C8(fighter)->unk10, 0);
        }
    }
    func_0020E0E8();
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            func_0020DBC0(func_00211288(i));
        }
    }
}

/* Takes over the place that a step has led to, for every fighter (guess). */
#define SEND_STEP(step) \
    for (i = 0; i < func_00211270(); i++) { \
        if (!func_0020A658(i)) { \
            FighterBody *body; \
\
            fighter = func_00211288(i); \
            body = func_002112C8(fighter); \
            func_0020E9A0(fighter, body->pos, func_002112C8(fighter)->unk10, step); \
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
    for (i = 0; i < func_00211270(); i++) {
        if (func_0020A658(i) || (func_00211288(i)->chara->contact.flags & 0x800)) {
            canHit = 0;
            break;
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            func_002113C0(func_00211288(i), 9, 2, 1);
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            fighter = func_00211288(i);
            func_00214A08(fighter);
            func_0020E1D0(fighter);
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            func_002113C0(func_00211288(i), 9, 2, 0);
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            fighter = func_00211288(i);
            func_002113C0(fighter, 1, 0x100, 0);
            if (func_00211310(fighter, 2, 2)) {
                func_00260BF8(fighter->chara, 1);
            } else {
                func_00260BF8(fighter->chara, 0);
            }
            func_00211688(fighter, 1);
            func_00211FC8(fighter);
            func_002120A8(fighter);
            func_00212170(fighter);
            func_00212240(fighter);
            func_0025F2A0(fighter->chara);
            func_001F9E90(fighter);
            func_0020DE38(fighter);
            func_00260D48(fighter->chara);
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
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            fighter = func_00211288(i);
            func_00216CF0(fighter);
            func_0020D860(fighter);
            func_00216990(fighter);
            func_00211688(fighter, 0);
            func_00260D48(fighter->chara);
            func_002115D0(fighter);
        }
    }
    SEND_STEP(2)
    for (i = 0; i < func_00211270(); i++) {
        s32 isReset = 1;

        if (!func_0020A658(i)) {
            fighter = func_00211288(i);
            func_002113C0(fighter, 4, -0x990, 0);
            func_002113C0(fighter, 6, 1, 0);
            func_002113C0(fighter, 7, 0x1FC00, 0);
            if (func_00211310(fighter, 3, 0x1000)) {
                isReset = 0;
                func_00260910(fighter->chara, fighter->unk970);
                func_002113C0(fighter, 3, 0x1000, 0);
            }
            StgCol_UpdateFighter(fighter->chara, isReset);
            StgGround_UpdateFighter(fighter->chara);
            func_002115D0(fighter);
        }
    }
    SEND_STEP(3)
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            func_0020D450(func_00211288(i));
        }
    }
    SEND_STEP(4)
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            fighter = func_00211288(i);
            func_00211688(fighter, 0);
            func_00260D48(fighter->chara);
            func_002115D0(fighter);
        }
    }
    SEND_STEP(5)
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            fighter = func_00211288(i);
            func_0026A360(fighter->chara, (f32 *)((u8 *)func_002112C8(fighter) + 0x40));
            func_0026A3B0(fighter->chara);
            func_0023DE40(fighter);
            func_00260D48(fighter->chara);
            func_001FB830(fighter);
            func_00206968(fighter);
        }
    }
    func_002119D0();
    if (canHit) {
        BodyHit_Update();
        func_00201F90();
    } else {
        for (i = 0; i < func_00211270(); i++) {
            if (!func_0020A658(i)) {
                func_00202078(func_00211288(i));
            }
        }
    }
    func_0020F9D8();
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
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            func_002115D0(func_00211288(i));
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            FighterBody *body;

            fighter = func_00211288(i);
            body = func_002112C8(fighter);
            func_0020E9A0(fighter, body->pos, func_002112C8(fighter)->unk10, 6);
        }
    }
    for (i = 0; i < func_00211270(); i++) {
        if (func_0020A658(i)) {
            continue;
        }
        fighter = func_00211288(i);
        func_00206F90(fighter);
        func_00206A58(fighter);
        func_00212AD8(fighter);
        func_0020EB10(fighter, func_002112C8(fighter)->unk40, 0, 1);
        func_0020EB80(fighter, func_002112C8(fighter)->unk50, 0);
        if (func_00202E80(fighter)->health < 20000) {
            func_00202E80(fighter)->unk2B = 1;
            if (func_00211310(fighter, 6, 0x10) && !func_00202E80(fighter)->unk28) {
                func_00202E80(fighter)->unk28 = 1;
                CHARA_MARKS(fighter)->flags |= 0x10000000;
            }
            if (!(func_0023F430(fighter) & 0x80) && fighter->unkAC4[5] <= 0 && fighter->unkAC4[6] <= 0 &&
                !func_00211310(fighter, 0, 0x800)) {
                func_00202E80(fighter)->unk29 = 1;
            } else {
                func_00202E80(fighter)->unk29 = 0;
            }
        } else {
            func_00202E80(fighter)->unk29 = 0;
            func_00202E80(fighter)->unk2B = 0;
        }
        func_002113C0(fighter, 11, 0x3F, 0);
        fighter->body[2] = fighter->body[1];
        fighter->oldInput = fighter->prevInput;
    }
    for (i = 0; i < func_00211270(); i++) {
        if (func_0020A658(i)) {
            continue;
        }
        fighter = func_00211288(i);
        if (func_00211310(fighter, 6, 2)) {
            if (!func_00211310(fighter, 9, 0x100000)) {
                if (func_0020A700(fighter->side)) {
                    func_0020EB10(fighter, func_00211288(func_00210DD8(fighter))->unkBE0, 1, 3);
                } else {
                    func_0020EB10(fighter, func_00211288(func_00210DD8(fighter))->unkBE0, 1, 4);
                }
            } else {
                sceVu0CopyVector(func_00211288(func_00210DD8(fighter))->unkBE0, D_00344BE0);
            }
        } else {
            sceVu0CopyVector(func_00211288(func_00210DD8(fighter))->unkBE0, D_00344BE0);
        }
        func_001FBF58(fighter);
    }
}

/* Updates what follows from the fighters' state; while the fight stands still, only the part that goes on. */
void func_001F8420(void) {
    Fighter *fighter;
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        for (i = 0; i < func_00211270(); i++) {
            func_0020FF28(func_00211288(i));
        }
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        for (i = 0; i < func_00211270(); i++) {
            func_0020FF28(func_00211288(i));
        }
        return;
    }
    for (i = 0; i < func_00211270(); i++) {
        if (func_0020A658(i)) {
            func_0020FF28(func_00211288(i));
            continue;
        }
        fighter = func_00211288(i);
        func_0020FCB0(fighter);
        func_00210110(fighter);
        func_00210670(fighter);
        func_00210360(fighter);
        func_00210410(fighter);
        func_00212DE0(fighter);
        func_00213050(fighter);
        func_002130B0(fighter);
        func_00213310(fighter);
        func_002134D0(fighter);
        if (func_00211310(fighter, 6, 8) || fighter->unkB78 > 0) {
            CHARA_MARKS(fighter)->flags |= 0x2000000;
        } else {
            CHARA_MARKS(fighter)->flags &= ~0x2000000;
        }
        Fighter_ClearBonusA(fighter);
        if (func_00202E80(fighter)->unk2C) {
            CHARA_MARKS(fighter)->unkE5C = 1;
            Fighter_SetBonusA(fighter, 0, -10, 1);
            Fighter_SetBonusA(fighter, 1, -10, 1);
            Fighter_SetBonusA(fighter, 2, -10, 1);
            Fighter_SetBonusA(fighter, 3, -10, 1);
        } else {
            CHARA_MARKS(fighter)->unkE5C = 0;
        }
        if (D_00387930->flags & FIGHTERS_FLAG_8) {
            Fighter_SetBonusA(fighter, 2, -20, 1);
        }
        if (func_00211310(fighter, 9, 0x20000000)) {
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
    for (i = 0; i < func_00211270(); i++) {
        if (!func_0020A658(i)) {
            func_00211288(i);
        }
    }
}

#define COPY_BIT(from, bit, to) \
    if (func_00211310(from, 16, bit)) { \
        *flags |= to; \
    }

/*
 * Notes for each side what its fighter did in the battle, and how much health the team has left.
 * 96 of 578 instructions differ: ours keeps the addresses of the results in other registers and steps other ones.
 */
#ifdef NON_MATCHING
void func_001F8760(BattleResult *result) {
    ResultSides *sides = (ResultSides *)result->unk8;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < func_00211270(); i++) {
        Fighter *fighter = func_00211288(i);
        Fighter *other = func_00211288(func_00210DD8(fighter));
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
        if (func_00211310(fighter, 16, 0x40) && func_00211310(fighter, 16, 0x80) &&
            func_00211310(fighter, 16, 0x100) && func_00211310(fighter, 16, 0x200) &&
            func_00211310(fighter, 16, 0x400)) {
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
        if (!func_00211310(fighter, 16, 0x80000) && (gBattle->side + i)->memberNum > 1) {
            sides->flags[i] |= 0x2000000;
        }
        if (!func_00211310(fighter, 16, 0x100000)) {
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
        if (func_00202E80(fighter)->health == 1) {
            *flags |= 0x40;
        }
        if (func_00211310(fighter, 0, 0x100)) {
            *flags |= 0x80;
        }
        sum = 0;
        for (j = 0; j < fighter->memberNum; j++) {
            for (k = 0; k < 5; k++) {
                sum += func_00202E60(fighter, j)->unk30[k];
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
            if (func_00202E60(fighter, j)->unk30[0] > 0 && func_00202E60(fighter, j)->unk30[1] > 0 &&
                func_00202E60(fighter, j)->unk30[2] > 0 && func_00202E60(fighter, j)->unk30[3] > 0 &&
                func_00202E60(fighter, j)->unk30[4] > 0) {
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
            health += func_00202E60(fighter, j)->health;
            healthMax += func_00202E60(fighter, j)->healthMax;
        }
        sides->health[i] = (f32)health / healthMax * 100.0f;
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/fighter", func_001F8760);
#endif

/* Lets the players steer each other's fighter, or their own again (guess). */
void Fighter_SwapSides(void) {
    Fighter *fighter;
    s32 i;

    D_00387930->flags ^= FIGHTERS_SWAPPED;
    if (D_00387930->flags & FIGHTERS_SWAPPED) {
        for (i = 0; i < func_00211270(); i++) {
            fighter = func_00211288(i);
            fighter->side = i;
            fighter->unk1538 = i ^ 1;
            fighter->unk153C = i ^ 1;
            func_00207340(fighter, i ^ 1);
        }
    } else {
        for (i = 0; i < func_00211270(); i++) {
            fighter = func_00211288(i);
            fighter->side = i;
            fighter->unk1538 = i;
            fighter->unk153C = i;
            func_00207340(fighter, i);
        }
    }
}
