#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/* Questions about the fighter of a side, asked by its number. */

#define NODE_BODY 17
#define CHARA_COSTUMES 9 /* numbers for each character (guess) */

#define KI_UNIT 100000 /* one bar */
#define TIME_SCALE 90.0f /* FighterSys.wait */

#define IS_FIGHTER(side) ((side) >= 0 && (side) < BATTLE_SIDES)
#define IS_EXTRA(side) ((side) >= 0 && (side) < 3)

/* The damage of a series of hits, at 0xBC0 of Fighter. */
typedef struct {
    s32 value;
    s32 num;
    s32 time; /* in pictures */
    s32 shownValue;
    s32 shownNum;
    u8 isNew;
    u8 isGuarded; /* guess */
} FighterDamage;

#define DAMAGE(fighter) ((FighterDamage *)&(fighter)->unkB94[0x2C])

#define CHARA_FLAG_2 0x2 /* CharaFlags */
#define CHARA_FLAG_100 0x100

typedef union {
    s32 all;
    struct {
        u32 bit0 : 1;
        u32 bit1 : 1;
        u32 bit2 : 3;
        u32 bit5 : 1;
        u32 bit6 : 2;
        u32 bit8 : 1;
        u32 bit9 : 23;
    } b;
} CharaFlags;

/* What the file of a character says about it. */
typedef struct {
    u8 costume[0x10]; /* guess */
    u8 other[0x20];
    s32 flags;
    u8 unk34[4];
    s32 unk38;
    u8 unk3C[3];
    s8 auraColor; /* 0x3F */
    u8 unk40[8];
    f32 radius; /* below 0: from the body */
    u8 unk4C[0x1C];
    s32 unk68;
} CharaInfo;

/* Another view of Chara. */
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 chara; /* the first number of the character */
    u8 unkC[0x934];
    u32 *unk940[6];
    CharaInfo *info; /* 0x958 */
    s32 unk95C;
    u32 *unk960[16];
    VuVec pos; /* 0x9A0 */
    VuVec angles;
    u8 unk9C0[0x130];
    CharaFlags flags; /* 0xAF0 */
    u8 unkAF4[0xEC];
    f32 animTime; /* 0xBE0 */
    u8 unkBE4[0x280];
    f32 groundY; /* 0xE64 */
    u8 unkE68[0x140];
    f32 unkFA8;
    f32 unkFAC;
    f32 unkFB0;
    f32 unkFB4;
    f32 radius;
} SideChara;

typedef struct {
    u8 unk0[0x38184];
    SideChara *chara[1];
} SideCharaWork;

#define SIDE_CHARAS ((SideCharaWork *)gCharaModels)

/* A part of the model. */
typedef struct {
    VuMtx mtx;
    VuMtx mtx40;
    VuVec unk80;
    VuVec unk90;
} SideNode;

/* The same part as it is drawn (guess). */
typedef struct {
    u8 unk0[0x40];
    f32 unk40[4];
    f32 unk50[3];
    f32 unk5C;
} SideNodeLook;

/* One of up to three that take part in a scene instead of a fighter (guess). */
typedef struct {
    u8 unk0[0x10];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    u8 unk20;
    u8 unk21;
    u8 unk22[0x10E];
    VuVec unk130;
    VuVec unk140;
    u8 unk150[4];
    f32 unk154;
    f32 unk158;
} SideExtra;

typedef struct {
    SideExtra *extra;
    s32 num;
    u8 unk8;
    u8 unk9;
    u8 unkA;
} SideExtraWork;

/* What one half of the screen shows. */
typedef struct {
    u8 unk0[0x254];
    s32 side;
    u8 unk258[0x6C];
    f32 unk2C4;
    u8 unk2C8[0x38];
} SideView; /* 0x300 */

typedef struct {
    u8 unk0[0x48];
    s32 unk48;
    f32 unk4C;
} SideSys; /* another view of FighterSys */

/* The rest of FighterBody.unk60 and FighterBody.unkC4. */
#define BODY_90(body) ((f32 *)&(body)->unk60[0x30])

extern SideView *gBattleView;
extern SideExtraWork *gMapFigures;
extern CharaWork *gCharaModels;
extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

void func_00209018(s32 side, f32 *pos, s32 node);
s32 func_00209B08(s32 side);
s32 func_0020A700(s32 side);
s32 func_0020A758(s32 side);
s32 func_0020A830(s32 side);
s32 func_0020A908(s32 side);
s32 func_00203188(Fighter *fighter);
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
s32 Fighter_GetOtherSide(Fighter *fighter);            /* side of the other one */
void func_00210F30(Fighter *fighter, f32 *pos, s32 node); /* of the other fighter */
void func_00211220(f32 *out, f32 *in); /* brings three angles between -pi and pi */
s32 func_00212320(Fighter *fighter);
s32 func_00212560(Fighter *fighter);
s32 func_00212690(Fighter *fighter, s32 idx, s32 arg2, s32 *out);
f32 FightRand_Float(void);     /* 0 to 1, at random */
s32 FightClock_Mod(s32 num);  /* the clock of the fight modulo that */
s32 func_0023F4C0(Fighter *fighter, s32 idx);
s32 Large_GetFileA(Fighter *fighter, s32 arg1);
s32 Large_GetFileB(Fighter *fighter, s32 arg1);
s32 CamAnim_CheckOn(void);
u8 CharaMotion_HasMark(SideChara *chara, s64 mark);
s32 CharaMotion_GetMarkNodes(SideChara *chara, s64 mark); /* the parts of the body it is for, one bit for each */
s32 NodeMask_GetNode(s32 bit);                    /* from a part's bit to its number */
s32 CharaMotion_GetMark(SideChara *chara, s32 arg1, s32 arg2, s32 arg3);
void PoseBody_PlaceSphere(SideChara *chara, CharaBody *body);
void CharaPose_GetMove(SideChara *chara, f32 *pos, s32 node);
SideNodeLook *CharaModel_FindPart(SideChara *chara, s32 node);
SideNode *CharaModel_GetNode(SideChara *chara, s32 node);
f32 CharaModel_GetLightRate(SideChara *chara);
f32 Vec_Length(f32 *v); /* length */
void Vec_TurnAround(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */
void Vec_TurnY(f32 *out, f32 *in, f32 angle);             /* turns it sideways (guess) */
s32 MapFigure_GetState(SideExtra *extra);
SideExtra *MapFigure_Get(s32 side);
s32 Fighter_GetBonus(Fighter *fighter, s32 kind); /* the bonus on one of its levels (guess) */
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
s32 func_00203118(Fighter *fighter);
s32 func_00203BE0(Fighter *fighter); /* no health left */
f32 func_0020DB08(Fighter *fighter, s32 kind);
s32 func_00211328(Fighter *fighter, s32 word, s32 bit); /* set now and in the last picture */
s32 func_00211360(Fighter *fighter, s32 word, s32 bit);
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
void func_00212A18(Fighter *fighter, f32 power, f32 time);
void func_00212A70(Fighter *fighter, f32 time);
s32 Fighter_CanBlast(Fighter *fighter, s32 kind);
s32 Fighter_CanUseSkill(Fighter *fighter, s32 kind);
s32 CharaInfo_GetFlags30(Fighter *fighter);
void CharaDraw_SetLightKind(SideChara *chara, s32 kind);
void CharaSway_Push(SideChara *chara, f32 *dir, f32 max);
s32 MapFigure_FindPoint(SideExtra *entry);
s32 MapFigure_GetPoint(void);

/* The character of a side. */
SideChara *Side_GetChara(s32 side) {
    return SIDE_CHARAS->chara[side];
}

s32 func_00207EC0(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->unk4;
    }
    return 0;
}

f32 Side_GetHeight(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->unkFAC;
    }
    return 0.0f;
}

f32 func_00207F10(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->unkFB0;
    }
    return 0.0f;
}

f32 func_00207F38(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->unkFB4;
    }
    return 0.0f;
}

f32 func_00207F60(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->radius;
    }
    return 0.0f;
}

s32 func_00207F88(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        if (chara->info != NULL) {
            return chara->info->unk38;
        }
        return 0;
    }
    return 0;
}

/* The colour of its aura (guess). */
s32 func_00207FC0(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        if (chara->flags.all & 0x40000) {
            return 3;
        }
        if (chara->info != NULL) {
            return chara->info->auraColor;
        }
        return 0;
    }
    return 0;
}

s32 func_00208008(s32 side, s32 idx) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        if (chara->info == NULL) {
            return 0;
        }
        return chara->info->costume[idx] * CHARA_COSTUMES + chara->chara;
    }
    return 0;
}

/* The number of a member of the team. */
s32 func_00208060(s32 side, s32 idx) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        s32 num = Fighter_GetMember(fighter, idx)->chara * CHARA_COSTUMES;

        num += Fighter_GetMember(fighter, idx)->variant;
        return num;
    }
    return 0;
}

s32 func_002080E0(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);
        s32 idx = 0;

        if (fighter->memberNum > 0) {
            idx = func_00203188(fighter);
        }
        return func_00208060(side, idx);
    }
    return 0;
}

s32 func_00208158(s32 side, s32 idx) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        if (chara->info == NULL) {
            return 0;
        }
        return chara->info->other[idx] * CHARA_COSTUMES;
    }
    return 0;
}

/* One of six characters. */
s32 func_002081A8(s32 side) {
    u8 table[6][2] = { { 0, 3 }, { 4, 1 }, { 9, 1 }, { 79, 1 }, { 8, 1 }, { 111, 0 } };
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        s32 i;

        if (chara->info == NULL) {
            return 0;
        }
        i = FightClock_Mod(6);
        return table[i][0] * CHARA_COSTUMES + table[i][1];
    }
    return 0;
}

/* Which character it changes into with what it does now; the three get its number without the costume. */
s32 func_00208228(s32 side, s32 *a, s32 *b, s32 *c) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);
        s32 chara = 0;
        s32 kind = 0;

        switch (Fighter_GetState(fighter)) {
            case 0x2E:
                chara = func_00208008(side, 0);
                kind = chara / CHARA_COSTUMES;
                break;
            case 0x2F:
                chara = func_00208008(side, 1);
                kind = chara / CHARA_COSTUMES;
                break;
            case 0x30:
                chara = func_00208008(side, 2);
                kind = chara / CHARA_COSTUMES;
                break;
            case 0x31:
                chara = func_00208008(side, 3);
                kind = chara / CHARA_COSTUMES;
                break;
            case 0x32:
            case 0x33:
                kind = 22;
                chara = func_002080E0(side);
                if (!Fighter_GetMemberGauge(fighter, func_00203188(fighter))->unk2C) {
                    kind = chara / CHARA_COSTUMES;
                }
                break;
            case 0x34:
            case 0x37:
                chara = func_00208158(side, 0);
                kind = chara / CHARA_COSTUMES;
                break;
            case 0x35:
            case 0x38:
                chara = func_00208158(side, 1);
                kind = chara / CHARA_COSTUMES;
                break;
            case 0x36:
            case 0x39:
                chara = func_00208158(side, 2);
                kind = chara / CHARA_COSTUMES;
                break;
            case 0xC3:
                kind = -1;
                chara = func_002081A8(side);
                break;
        }
        if (a != NULL) {
            *a = kind;
        }
        if (b != NULL) {
            *b = kind;
        }
        if (c != NULL) {
            *c = kind;
        }
        return chara;
    }
    return 0;
}

s32 func_00208470(s32 side, s32 idx) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);
        s32 costume;
        s32 chara = func_0023F4C0(fighter, idx);

        func_00212690(fighter, idx, 0, &costume);
        return chara * CHARA_COSTUMES + costume;
    }
    return 0;
}

s32 func_00208508(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        switch (Fighter_GetState(Fighter_Get(side))) {
            case 0x34:
            case 0x37:
                return func_00208470(side, 0);
            case 0x35:
            case 0x38:
                return func_00208470(side, 1);
            case 0x36:
            case 0x39:
                return func_00208470(side, 2);
        }
    }
    return 0;
}

s32 func_002085C8(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);
        s32 idx;
        s32 file[2];

        if (!func_0020A758(side)) {
            return 0;
        }
        idx = func_00212320(fighter);
        file[0] = Large_GetFileA(fighter, idx);
        file[1] = Large_GetFileB(fighter, idx);
        if (((SideChara *)fighter->chara)->unk4 != file[0]) {
            return file[0];
        }
        return file[1];
    }
    return 0;
}

f32 func_00208670(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return CharaModel_GetLightRate(chara);
    }
    return 1.0f;
}

/* Its radius (guess). */
f32 func_002086B0(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        f32 radius = chara->info->radius;

        if (radius < 0.0f) {
            radius = chara->unkFA8 * 1.8f;
        }
        return radius;
    }
    return 0.0f;
}

s32 func_00208700(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        if (chara->info != NULL) {
            return chara->info->unk68;
        }
        return 0;
    }
    return 0;
}

u32 *func_00208738(s32 side, s32 idx) {
    return Side_GetChara(side)->unk940[idx];
}

u32 *func_00208768(s32 side, s32 idx) {
    return Side_GetChara(side)->unk960[idx];
}

void func_00208798(s32 side, f32 *pos) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        sceVu0AddVector(pos, Fighter_GetBody(fighter)->pos, (f32 *)Fighter_GetBody(fighter)->unk60);
    } else {
        SideChara *chara = Side_GetChara(side);

        if (chara != NULL) {
            sceVu0CopyVector(pos, chara->pos);
        } else {
            sceVu0CopyVector(pos, D_00344BE0);
        }
    }
}

/* Where it is. */
void Side_GetPos(s32 side, f32 *pos) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        sceVu0CopyVector(pos, Fighter_GetBody(Fighter_Get(side))->pos);
    } else {
        SideChara *chara = Side_GetChara(side);

        if (chara != NULL) {
            sceVu0CopyVector(pos, chara->pos);
        } else {
            sceVu0CopyVector(pos, D_00344BE0);
        }
    }
}

/* Its angles. */
void func_002088F0(s32 side, f32 *angles) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        sceVu0CopyVector(angles, Fighter_GetBody(Fighter_Get(side))->unk10);
    } else {
        SideChara *chara = Side_GetChara(side);

        if (chara != NULL) {
            sceVu0CopyVector(angles, chara->angles);
        } else {
            sceVu0CopyVector(angles, D_00344BE0);
        }
    }
}

void func_00208980(s32 side, f32 *angles) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        sceVu0CopyVector(angles, Fighter_GetBody(fighter)->unk10);
        sceVu0AddVector(angles, angles, BODY_90(Fighter_GetBody(fighter)));
        func_00211220(angles, angles);
    } else {
        SideChara *chara = Side_GetChara(side);

        if (chara != NULL) {
            sceVu0CopyVector(angles, chara->angles);
        } else {
            sceVu0CopyVector(angles, D_00344BE0);
        }
    }
}

f32 func_00208A48(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return Fighter_GetBody(Fighter_Get(side))->unkB4;
    } else {
        SideChara *chara = Side_GetChara(side);

        if (chara != NULL) {
            return chara->angles[1];
        }
    }
    return 0.0f;
}

/* How it moves. */
void func_00208AA0(s32 side, f32 *move) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        sceVu0CopyVector(move, Fighter_GetBody(Fighter_Get(side))->unk40);
    } else if (gMapFigures != NULL && IS_EXTRA(side)) {
        sceVu0CopyVector(move, MapFigure_Get(side)->unk130);
    } else {
        func_00209018(side, move, 0);
    }
}

void func_00208B40(s32 side, f32 *move) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        sceVu0CopyVector(move, Fighter_GetBody(Fighter_Get(side))->unk50);
    } else if (gMapFigures != NULL && IS_EXTRA(side)) {
        sceVu0CopyVector(move, MapFigure_Get(side)->unk140);
    } else {
        func_00209018(side, move, 0);
    }
}

/* The direction in which it moves. */
void func_00208BE0(s32 side, f32 *dir) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        sceVu0CopyVector(dir, (f32 *)Fighter_GetBody(Fighter_Get(side))->unk30);
    } else if (gMapFigures != NULL && IS_EXTRA(side)) {
        sceVu0Normalize(dir, MapFigure_Get(side)->unk130);
    } else {
        f32 length;

        func_00209018(side, dir, 0);
        length = Vec_Length(dir);
        if (length > 0.0001f) {
            sceVu0ScaleVector(dir, dir, 1.0f / length);
        }
    }
}

/* How fast it moves. */
f32 func_00208CC8(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return Fighter_GetBody(Fighter_Get(side))->unkC0;
    } else if (gMapFigures != NULL && IS_EXTRA(side)) {
        return MapFigure_Get(side)->unk154;
    } else {
        VuVec move;

        func_00209018(side, move, 0);
        return Vec_Length(move);
    }
}

f32 func_00208D50(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return *(f32 *)Fighter_GetBody(Fighter_Get(side))->unkC4;
    } else if (gMapFigures != NULL && IS_EXTRA(side)) {
        return MapFigure_Get(side)->unk158;
    }
    return 0.0f;
}

/* The height of the ground below. */
f32 func_00208DC0(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->groundY;
    }
    return 0.0f;
}

/* Where a part of its body is. */
void Side_GetNodePos(s32 side, f32 *pos, s32 node) {
    SideChara *chara = Side_GetChara(side);
    SideNode *part;

    if (chara == NULL) {
        sceVu0CopyVector(pos, D_00344BE0);
        return;
    }
    part = CharaModel_GetNode(chara, node);
    if (part == NULL) {
        sceVu0CopyVector(pos, chara->pos);
        return;
    }
    sceVu0CopyVector(pos, part->mtx[3]);
}

void func_00208E88(s32 side, f32 *out, s32 node) {
    SideChara *chara = Side_GetChara(side);
    SideNode *part;

    if (chara == NULL) {
        sceVu0CopyVector(out, D_00344BE0);
        return;
    }
    part = CharaModel_GetNode(chara, node);
    if (part == NULL) {
        sceVu0CopyVector(out, D_00344BE0);
        return;
    }
    sceVu0CopyVector(out, part->unk80);
}

void func_00208F18(s32 side, VuMtx out, s32 node) {
    SideChara *chara = Side_GetChara(side);
    SideNode *part;

    if (chara == NULL) {
        sceVu0UnitMatrix(out);
        return;
    }
    part = CharaModel_GetNode(chara, node);
    if (part == NULL) {
        sceVu0UnitMatrix(out);
        return;
    }
    sceVu0CopyMatrix(out, part->mtx);
}

void func_00208F98(s32 side, VuMtx out, s32 node) {
    SideChara *chara = Side_GetChara(side);
    SideNode *part;

    if (chara == NULL) {
        sceVu0UnitMatrix(out);
        return;
    }
    part = CharaModel_GetNode(chara, node);
    if (part == NULL) {
        sceVu0UnitMatrix(out);
        return;
    }
    sceVu0CopyMatrix(out, part->mtx40);
}

void func_00209018(s32 side, f32 *pos, s32 node) {
    SideChara *chara = Side_GetChara(side);

    if (chara == NULL) {
        sceVu0CopyVector(pos, D_00344BE0);
        return;
    }
    CharaPose_GetMove(chara, pos, node);
}

void func_00209080(s32 side, f32 *out, s32 node) {
    SideChara *chara = Side_GetChara(side);
    SideNode *part;

    if (chara == NULL) {
        sceVu0CopyVector(out, D_00344BE0);
        return;
    }
    part = CharaModel_GetNode(chara, node);
    if (part == NULL) {
        sceVu0CopyVector(out, D_00344BE0);
        return;
    }
    sceVu0CopyVector(out, part->unk90);
}

f32 func_00209110(s32 side, s32 node) {
    SideChara *chara = Side_GetChara(side);
    f32 value = 0.0f;

    if (chara != NULL) {
        SideNodeLook *part = CharaModel_FindPart(chara, node);

        value = 1.0f;
        if (part != NULL) {
            value = part->unk5C;
        }
    }
    return value;
}

void func_00209160(s32 side, f32 *out, s32 node) {
    SideChara *chara = Side_GetChara(side);
    SideNodeLook *part;

    if (chara == NULL) {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 0.0f;
        return;
    }
    part = CharaModel_FindPart(chara, node);
    if (part == NULL) {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 1.0f;
        return;
    }
    out[0] = part->unk40[0];
    out[1] = part->unk40[1];
    out[2] = part->unk40[2];
    out[3] = part->unk40[3];
}

void func_002091F8(s32 side, f32 *out, s32 node) {
    SideChara *chara = Side_GetChara(side);
    SideNodeLook *part;

    if (chara == NULL || (part = CharaModel_FindPart(chara, node)) == NULL) {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        return;
    }
    out[0] = part->unk50[0];
    out[1] = part->unk50[1];
    out[2] = part->unk50[2];
}

/* Puts the height of a direction to `sine` and keeps its length. */
#define SET_HEIGHT(dir, fighter, sine) \
    if (fabsf(dir[1]) < 0.999f) { \
        f32 rate = sqrtf(1.0f - sine * sine) / sqrtf(1.0f - dir[1] * dir[1]); \
\
        dir[0] *= rate; \
        dir[1] = sine; \
        dir[2] *= rate; \
    } else { \
        f32 rate = sqrtf(1.0f - sine * sine); \
\
        dir[0] = rate * sinf(Fighter_GetBody(fighter)->unk10[1]); \
        dir[1] = sine; \
        dir[2] = rate * cosf(Fighter_GetBody(fighter)->unk10[1]); \
    }

/* The direction from a point to a part of the other fighter, not steeper than between two angles. */
void func_00209268(s32 side, f32 *dir, f32 *pos, s32 node, f32 low, f32 high) {
    VuVec target;
    VuVec way;
    VuVec axis;
    Fighter *fighter;
    f32 length;

    if (gFighterSys == NULL || side < 0 || side >= BATTLE_SIDES) {
        sceVu0CopyVector(dir, D_00344BE0);
        return;
    }
    fighter = Fighter_Get(side);
    func_00210F30(fighter, target, node);
    sceVu0SubVector(dir, target, pos);
    length = Vec_Length(dir);
    if (length < 0.0001f) {
        dir[0] = sinf(Fighter_GetBody(fighter)->unk10[1]);
        dir[1] = 0.0f;
        dir[2] = cosf(Fighter_GetBody(fighter)->unk10[1]);
        dir[3] = 0.0f;
        return;
    }
    sceVu0ScaleVector(dir, dir, 1.0f / length);
    Fighter_GetWayToOther(fighter, way);
    if (func_0020A700(side) && (fabsf(dir[0]) > 0.0001f || fabsf(dir[2]) > 0.0001f)) {
        axis[0] = dir[2];
        axis[1] = 0.0f;
        axis[2] = -dir[0];
        axis[3] = 0.0f;
        sceVu0Normalize(axis, axis);
        Vec_TurnAround(dir, dir, axis, fighter->unkA30[1][1]);
        Vec_TurnY(dir, dir, fighter->unkA30[1][2]);
    }
    if (dir[0] * way[0] + dir[2] * way[2] < 0.0f) {
        dir[0] = -dir[0];
        dir[2] = -dir[2];
    }
    low = sinf(low);
    high = sinf(high);
    if (dir[1] < low) {
        SET_HEIGHT(dir, fighter, low);
    }
    if (dir[1] > high) {
        SET_HEIGHT(dir, fighter, high);
    }
    dir[3] = 0.0f;
}

void func_002096C0(s32 side, f32 *dir, f32 *pos) {
    func_00209268(side, dir, pos, NODE_BODY, -0.78539816f, 0.78539816f);
}

void func_002096E0(s32 side, f32 *out) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        do {
            sceVu0CopyVector(out, Fighter_Get(side)->unkA00);
        } while (0);
    }
}

/* The sphere around its body; gives the radius. */
f32 func_00209730(s32 side, f32 *pos) {
    SideChara *chara = Side_GetChara(side);
    CharaBody body;

    if (chara == NULL) {
        sceVu0CopyVector(pos, D_00344BE0);
        return 0.0f;
    }
    body.sphere = (ColSphere *)&body.unk4[0xC];
    body.radius = chara->radius;
    PoseBody_PlaceSphere(chara, &body);
    sceVu0CopyVector(pos, body.sphere->pos);
    return body.sphere->radius;
}

/* Its camera. */
void func_002097A8(s32 side, f32 *a, f32 *b, f32 *c, f32 *d) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        sceVu0CopyVector(a, fighter->unk180);
        sceVu0CopyVector(b, fighter->unk190);
        sceVu0CopyVector(c, fighter->unk1A0);
        do {
            sceVu0CopyVector(d, fighter->unk1B0);
        } while (0);
    }
}

s32 func_00209848(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return Fighter_Get(side)->unk1F8;
    }
    return 0;
}

s32 func_00209888(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);
        s32 mine;
        s32 others;

        if (func_0020A830(side)) {
            return 0;
        }
        if (func_0020A908(side)) {
            return 0;
        }
        if (CamAnim_CheckOn()) {
            return 1;
        }
        mine = func_00209B08(side);
        others = func_00209B08(Fighter_GetOtherSide(fighter));
        if (mine > others) {
            return 1;
        }
        if (mine < others) {
            return 0;
        }
        if (mine == others) {
            return (gBattle->flags & BATTLE_FLAG_SPLIT) ? 1 : side == 0;
        }
    }
    return 0;
}

s32 func_00209970(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        if (Fighter_IsBit(Fighter_Get(side), 14, 0x2000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_002099C0(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 14, 0x2000) && Fighter_IsBit(fighter, 9, 0x10000)) {
            switch (Fighter_GetState(fighter)) {
                case 0x2E:
                case 0x2F:
                case 0x30:
                case 0x31:
                case 0x32:
                case 0x33:
                case 0x50:
                case 0x51:
                case 0x52:
                case 0x53:
                case 0x54:
                case 0x55:
                    return 1;
            }
        }
    }
    return 0;
}

/* The same for any of the two. */
s32 func_00209A78(void) {
    if (gFighterSys != NULL) {
        if (func_002099C0(0) || func_002099C0(1)) {
            return 1;
        }
    }
    return 0;
}

f32 func_00209AC0(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return Fighter_Get(side)->unk1F4;
    }
    return 1.0f;
}

s32 func_00209B08(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 14, 0x1000)) {
            return -1;
        }
        if (Fighter_IsBit(fighter, 14, 0x800)) {
            return 1;
        }
    }
    return 0;
}

f32 func_00209B88(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return Fighter_Get(side)->unk170;
    }
    return 0.0f;
}

void func_00209BC8(s32 side, f32 *pos) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        do {
            sceVu0CopyVector(pos, Fighter_Get(side)->unk1C0);
        } while (0);
    }
}

s32 func_00209C18(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        switch (Fighter_GetState(Fighter_Get(side))) {
            case 0x10:
                return 1;
            case 0xF:
                return 2;
            case 0x13:
                return 3;
            case 0x14:
                return 4;
            case 0x33:
                return 1;
            case 0x32:
                return 3;
            case 0xC1:
            case 0xC2:
            case 0xC3:
                return 5;
        }
        return 0;
    }
    if (gMapFigures != NULL && IS_EXTRA(side)) {
        if (MapFigure_GetState(MapFigure_Get(side)) == 3) {
            return 1;
        }
    }
    return 0;
}

f32 func_00209D20(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        f32 value = *(f32 *)&Fighter_Get(side)->unkAC4[0];

        if (value < 0.5f) {
            value = 0.5f;
        }
        return value;
    }
    return 0.0f;
}

#define RAND_RANGE(min, max) (FightRand_Float() * ((max) - (min)) + (min))
#define RAND_AROUND(max) (FightRand_Float() * ((max) * 2.0f) - (max)) /* -max to max */

/* A direction in which something flies away from it, by its motion. */
void func_00209D78(s32 side, f32 *dir) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);
        VuVec right;
        VuVec front;

        front[0] = sinf(Fighter_GetBody(fighter)->unk10[1]);
        front[1] = 0.0f;
        front[2] = cosf(Fighter_GetBody(fighter)->unk10[1]);
        front[3] = 0.0f;
        right[0] = front[2];
        right[1] = 0.0f;
        right[2] = -front[0];
        right[3] = 0.0f;
        sceVu0CopyVector(dir, front);
        switch (Fighter_GetMotion(fighter)) {
            case 0x10F:
                Vec_TurnAround(dir, dir, right, RAND_RANGE(0.3f, 0.6f));
                Vec_TurnAround(dir, dir, front, -RAND_RANGE(0.5f, 1.3f));
                break;
            case 0x110:
                Vec_TurnAround(dir, dir, right, RAND_RANGE(0.3f, 0.6f));
                Vec_TurnAround(dir, dir, front, RAND_RANGE(0.5f, 1.3f));
                break;
            case 0x24:
            case 0x111:
                Vec_TurnAround(dir, dir, right, RAND_RANGE(2.5f, 3.0f));
                Vec_TurnAround(dir, dir, front, RAND_AROUND(0.9f));
                break;
            case 0x112:
                Vec_TurnAround(dir, dir, right, RAND_RANGE(0.3f, 0.6f));
                Vec_TurnAround(dir, dir, front, RAND_AROUND(0.6f));
                break;
            default:
                Fighter_GetWayToOther(fighter, front);
                sceVu0Normalize(front, front);
                right[0] = front[2];
                right[1] = 0.0f;
                right[2] = -front[0];
                right[3] = 0.0f;
                sceVu0Normalize(right, right);
                sceVu0CopyVector(dir, front);
                Vec_TurnAround(dir, dir, right, RAND_AROUND(0.3f));
                Vec_TurnAround(dir, dir, front, RAND_AROUND(3.1415926f));
                break;
        }
    }
}

f32 func_0020A068(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return Fighter_Get(side)->unkA30[0][0];
    }
    return 0.0f;
}

s32 func_0020A0A8(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        if (Fighter_IsBit(Fighter_Get(side), 7, 0x200)) {
            return 1;
        }
    }
    return 0;
}

f32 func_0020A0F8(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return Fighter_Get(side)->unkA30[0][2];
    }
    return 0.0f;
}

s32 func_0020A138(void) {
    if (gFighterSys != NULL) {
        return ((SideSys *)gFighterSys)->unk48;
    }
    return 0;
}

f32 func_0020A150(void) {
    if (gFighterSys != NULL) {
        return ((SideSys *)gFighterSys)->unk4C;
    }
    return 0.0f;
}

s32 func_0020A168(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        return *(s32 *)&Fighter_Get(side)->unkA30[0][3];
    }
    return 0;
}

f32 func_0020A1A8(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        f32 rate = Fighter_Get(side)->unkB90 / 90.0f;

        if (rate > 1.0f) {
            rate = 1.0f;
        }
        return rate;
    }
    return 0.0f;
}

s32 func_0020A218(s32 side, u64 mark) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return CharaMotion_HasMark(chara, mark);
    }
    return 0;
}

/* The parts of the body that a mark of the motion is for, one bit for each. */
s32 func_0020A258(s32 side, u64 mark) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return CharaMotion_GetMarkNodes(chara, mark);
    }
    return 0;
}

/* The number of that part. */
s32 func_0020A2A0(s32 side, u64 mark) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        s32 node = 0;
        s32 bit = CharaMotion_GetMarkNodes(chara, mark);

        if (bit) {
            node = NodeMask_GetNode(bit);
        }
        return node;
    }
    return 0;
}

f32 func_0020A3B8(s32 side);

/* The time of its motion with those before it. */
f32 func_0020A2F8(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);
        s32 num;
        f32 time;
        s32 i;

        if (!func_0020A758(side)) {
            return func_0020A3B8(side);
        }
        num = func_00212560(fighter);
        time = ((SideChara *)fighter->chara)->animTime;
        for (i = 0; i < num; i++) {
            time += fighter->unkA90[i + 1] + 1.0f;
        }
        return time;
    }
    return 0.0f;
}

f32 func_0020A3B8(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->animTime;
    }
    return 0.0f;
}

s32 func_0020A3E0(s32 side, s32 arg1, s32 arg2) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return CharaMotion_GetMark(chara, arg1, 0, arg2);
    }
    return 0;
}

s32 func_0020A440(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        if (Fighter_IsBit(Fighter_Get(side), 0, 1)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020A490(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        if (gBattleView[fighter->unk1538].unk2C4 < 0.6f && gBattleView[fighter->unk1538].side == side) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020A508(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return !(chara->flags.all & 2);
    }
    return 0;
}

s32 func_0020A540(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 12, 0x1) || Fighter_IsBit(fighter, 12, 0x20)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020A5C0(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 12, 0x10) || Fighter_IsBit(fighter, 12, 0x800) ||
            Fighter_IsBit(fighter, 12, 0x80000)) {
            return 1;
        }
    }
    return 0;
}

/* Whether it stands still for some pictures. */
s32 func_0020A658(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        if (Fighter_Get(side)->delay > 0) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020A6A0(void) {
    s32 i;

    if (gFighterSys != NULL) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            if (func_0020A658(i)) {
                return 1;
            }
        }
    }
    return 0;
}

s32 func_0020A700(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        if (Motion_GetFlags(Fighter_GetMotion(Fighter_Get(side))) & 0x40) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020A758(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        switch (Fighter_GetState(Fighter_Get(side))) {
            case 0xC1:
            case 0xC2:
            case 0xC3:
            case 0xCD:
            case 0xCE:
            case 0xCF:
                return 1;
        }
    }
    return 0;
}

s32 func_0020A7D0(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        switch (Fighter_GetState(Fighter_Get(side))) {
            case 0xB8:
            case 0xB9:
            case 0xBA:
            case 0xBB:
            case 0xBC:
            case 0xBD:
            case 0xBE:
            case 0xBF:
            case 0xC0:
                return 1;
        }
    }
    return 0;
}

s32 func_0020A830(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        switch (Fighter_GetState(Fighter_Get(side))) {
            case 0xE0:
            case 0xE1:
            case 0xE2:
            case 0xE3:
                return 1;
        }
    }
    return 0;
}

s32 func_0020A890(s32 side) {
    if (gFighterSys != NULL && IS_FIGHTER(side)) {
        Fighter *fighter = Fighter_Get(side);

        if (func_0020A830(side) && Fighter_IsBit(fighter, 7, 0x40000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020A908(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_GetState(Fighter_Get(side)) == 0xE4) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020A960(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        switch (Fighter_GetState(Fighter_Get(side))) {
        case 0x7F:
        case 0x85:
            return 1;
        }
    }
    return 0;
}

s32 func_0020A9C0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        switch (Fighter_GetMotion(Fighter_Get(side))) {
        case 0x11A:
        case 0x11B:
            return 1;
        }
    }
    return 0;
}

s32 func_0020AA20(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Motion_GetFlags(Fighter_GetMotion(Fighter_Get(side))) & 0x10) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020AA78(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if ((CharaInfo_GetFlags30(fighter) & 0x800) && !Fighter_IsBit(fighter, 1, 0x1000)) {
            return 1;
        }
        if (Fighter_IsBit(fighter, 1, 0x2000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020AB00(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 1, 0x1000) && !Fighter_IsBit(fighter, 1, 0x4000)) {
            return !Fighter_IsBit(fighter, 1, 0x8000);
        }
    }
    return 0;
}

s32 func_0020AB90(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 7, 0x20)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020ABE0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        switch (Fighter_GetState(Fighter_Get(side))) {
        case 0x88:
        case 0x8A:
        case 0x8C:
            return 1;
        }
    }
    return 0;
}

/* Still in the state that prepares the attack (guess). */
s32 func_0020AC48(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 5, 0x400)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020AC98(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!(CharaInfo_GetFlags30(fighter) & 0x10) && Fighter_GetState(fighter) == 0x2D && Fighter_GetMotion(fighter) == 0x41) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020AD28(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!(CharaInfo_GetFlags30(fighter) & 0x10) && Fighter_GetMotion(fighter) == 0x42) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020ADA0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        switch (Fighter_GetMotion(fighter)) {
        case 0x19A:
        case 0x19C:
            return 1;
        case 0x19D:
            if (Fighter_IsBit(fighter, 2, 1)) {
                return 1;
            }
            break;
        }
    }
    return 0;
}

/* No health left. */
s32 Side_IsOut(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (func_00203BE0(Fighter_Get(side))) {
            return 1;
        }
    }
    return 0;
}

/* None of its team has health left. */
s32 Side_IsTeamOut(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);
        s32 isOut = 1;
        s32 i;

        for (i = 0; i < fighter->memberNum; i++) {
            if (Fighter_GetMemberGauge(fighter, i)->health > 0) {
                isOut = 0;
                break;
            }
        }
        return isOut;
    }
    return 0;
}

/* This one of its team has no health left. */
s32 Side_IsMemberOut(s32 side, s32 idx) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_GetMemberGauge(Fighter_Get(side), idx)->health <= 0) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020AF80(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 9, 0x200000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020AFD0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 1, 1)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B020(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0, 0x800)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B070(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_Get(side)->unkB74 > 0) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B0B8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0, 0x2000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B108(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0, 0x4000)) {
            return 1;
        }
    }
    return 0;
}

/* For either of the two. */
s32 func_0020B158(void) {
    if (gFighterSys != NULL) {
        if (Fighter_IsBit(Fighter_Get(0), 0, 0x400) || Fighter_IsBit(Fighter_Get(1), 0, 0x400)) {
            return 1;
        }
    }
    return 0;
}

/* The blade is swung (guess). */
s32 func_0020B1C0(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara == NULL) {
        return 0;
    }
    if (chara->info == NULL) {
        return 0;
    }
    if ((chara->info->flags & 0x40) && chara->flags.b.bit1 && chara->flags.b.bit5) {
        return 1;
    }
    return 0;
}

s32 func_0020B218(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0, 0x8000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B268(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0, 0x100)) {
            return 1;
        }
    }
    return 0;
}

/* At most half of its health is left, and FighterGauge.unk28 is set. */
s32 func_0020B2B8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        FighterGauge *gauge = Fighter_GetGauge(Fighter_Get(side));

        if (gauge->health > gauge->healthMax / 2) {
            return 0;
        }
        return gauge->unk28 != 0;
    }
    return 0;
}

s32 func_0020B328(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_GetGauge(Fighter_Get(side))->unk2C) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B378(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_GetState(Fighter_Get(side)) == 0x6F) {
            return 1;
        }
    }
    return 0;
}

/* The other side; without fighters the first other one of the third kind, or -1. */
s32 Side_GetOther(s32 side) {
    s32 i;

    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_GetOtherSide(Fighter_Get(side));
    }
    if (gMapFigures != NULL && (u32)side < 3) {
        for (i = 0; i < gMapFigures->num; i++) {
            if (i != side && MapFigure_Get(i)->unk10 == 3) {
                return i;
            }
        }
    }
    return -1;
}

/* The target (guess). */
s32 func_0020B498(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (fighter->unk142C >= 0) {
            return fighter->unk1430;
        }
    }
    return -1;
}

/* How much of the wait is left, 0 to 1. */
f32 func_0020B4E8(void) {
    if (gFighterSys != NULL) {
        f32 rate = gFighterSys->wait / TIME_SCALE;

        if (rate > 1.0f) {
            rate = 1.0f;
        }
        if (rate < 0.0f) {
            rate = 0.0f;
        }
        return rate;
    }
    return 1.0f;
}

void func_0020B550(s32 side, f32 *a, f32 *b) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (a != NULL) {
            *a = fighter->unk0[0];
        }
        if (b != NULL) {
            *b = fighter->unk0[1];
        }
    }
}

void func_0020B5C0(s32 side, f32 *a, f32 *b) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (a != NULL) {
            *a = fighter->unk0[2];
        }
        if (b != NULL) {
            *b = fighter->unk0[3];
        }
    }
}

void func_0020B630(s32 side, f32 *a, f32 *b) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (a != NULL) {
            *a = fighter->unk0[4];
        }
        if (b != NULL) {
            *b = fighter->unk0[5];
        }
    }
}

s32 func_0020B6A0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return DAMAGE(Fighter_Get(side))->shownNum;
    }
    return 0;
}

s32 func_0020B6E0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return DAMAGE(Fighter_Get(side))->shownValue;
    }
    return 0;
}

s32 func_0020B720(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return DAMAGE(Fighter_Get(side))->num;
    }
    return 0;
}

s32 func_0020B760(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return DAMAGE(Fighter_Get(side))->value;
    }
    return 0;
}

s32 func_0020B7A0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return DAMAGE(Fighter_Get(side))->time;
    }
    return 0;
}

s32 func_0020B7E0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return DAMAGE(Fighter_Get(side))->isNew;
    }
    return 0;
}

s32 func_0020B820(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return DAMAGE(Fighter_Get(side))->isGuarded;
    }
    return 0;
}

s32 func_0020B860(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 1)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B8E8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 2)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B970(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 4)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020B9F8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 8)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BA80(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 0x8000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BB08(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 0x10000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BB90(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 0x20000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BC18(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && !func_0020A658(side) && Fighter_IsBit(fighter, 0xF, 0x40000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BCA0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (!Fighter_IsDown(fighter) && Fighter_IsBit(fighter, 0xF, 0x10)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BD10(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0xF, 0x20)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BD60(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (func_00211360(Fighter_Get(side), 0x10, 0x4000000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BDB0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 4, 0x20)) {
            return 1;
        }
    }
    return 0;
}

/* Only since this picture. */
s32 func_0020BE00(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 0, 0x800) && !func_00211328(fighter, 0, 0x800)) {
            return 1;
        }
    }
    return 0;
}

/* Only since this picture. */
s32 func_0020BE80(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 0, 1) && !func_00211328(fighter, 0, 1)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BF00(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_Get(side)->input.unkC0) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BF48(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0xF, 0x80000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BF98(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0xF, 0x100000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020BFE8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_IsBit(Fighter_Get(side), 0xD, 0x20)) {
            return 1;
        }
    }
    return 0;
}

/* Which of five bits is set, or -1. */
s32 func_0020C038(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES && !func_0020A658(side)) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 0xF, 0x400)) {
            return 0;
        }
        if (Fighter_IsBit(fighter, 0xF, 0x800)) {
            return 1;
        }
        if (Fighter_IsBit(fighter, 0xF, 0x1000)) {
            return 2;
        }
        if (Fighter_IsBit(fighter, 0xF, 0x2000)) {
            return 3;
        }
        if (Fighter_IsBit(fighter, 0xF, 0x4000)) {
            return 4;
        }
    }
    return -1;
}

f32 func_0020C108(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_Get(side)->unk101C;
    }
    return 0.0f;
}

f32 func_0020C148(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return func_0020DB08(Fighter_Get(side), 1);
    }
    return 0.0f;
}

f32 func_0020C198(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return func_0020DB08(Fighter_Get(side), 2);
    }
    return 0.0f;
}

f32 func_0020C1E8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 0xF, 0x40)) {
            switch (Fighter_GetState(fighter)) {
            case 0xAF:
            case 0xB0:
            case 0xB1:
                return fighter->unkA30[0][0];
            }
            if (fighter->unkA10[3] < fighter->unk9B0) {
                return fighter->unk9B0;
            }
            return fighter->unkA10[3];
        }
    }
    return 0.0f;
}

/* In bars of ki. */
f32 func_0020C288(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_Get(side)->unk9B4 / (f32)KI_UNIT;
    }
    return 0.0f;
}

s32 func_0020C2E0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        if (Fighter_IsBit(fighter, 0xF, 0x200000)) {
            return -1;
        }
        if (Fighter_IsBit(fighter, 0xF, 0x400000)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020C360(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (!Fighter_CanUseSkill(Fighter_Get(side), 0)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020C3B8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (!Fighter_CanUseSkill(Fighter_Get(side), 1)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020C410(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (!Fighter_CanBlast(Fighter_Get(side), 2)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020C468(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (!Fighter_CanBlast(Fighter_Get(side), 3)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020C4C0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (!Fighter_CanBlast(Fighter_Get(side), 4)) {
            return 1;
        }
    }
    return 0;
}

s32 func_0020C518(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        if (Fighter_GetGauge(Fighter_Get(side))->unk2C) {
            return 1;
        }
    }
    return 0;
}

s32 Side_GetMemberNum(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_Get(side)->memberNum;
    }
    return 1;
}

s32 func_0020C5A8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_Get(side)->unk1188;
    }
    return 0;
}

/* The one in play, by its place in the team. */
s32 func_0020C5E8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        return fighter->order[fighter->unk1180];
    }
    return 0;
}

s32 func_0020C638(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        return fighter->order[fighter->unk118C];
    }
    return 0;
}

s32 func_0020C688(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return func_00203118(Fighter_Get(side));
    }
    return 0;
}

s32 func_0020C6D0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        switch (Fighter_GetState(Fighter_Get(side))) {
        case 0x32:
        case 0x33:
            return 1;
        }
    }
    return 0;
}

s32 func_0020C730(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_GetBonus(Fighter_Get(side), 0);
    }
    return 0;
}

s32 func_0020C780(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_GetBonus(Fighter_Get(side), 1);
    }
    return 0;
}

s32 func_0020C7D0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_GetBonus(Fighter_Get(side), 2);
    }
    return 0;
}

s32 func_0020C820(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_GetBonus(Fighter_Get(side), 3);
    }
    return 0;
}

s32 func_0020C870(void) {
    if (gMapFigures != NULL) {
        return gMapFigures->unk9;
    }
    return 0;
}

s32 func_0020C888(void) {
    if (gMapFigures != NULL) {
        return gMapFigures->unk8;
    }
    return 0;
}

s32 func_0020C8A0(void) {
    if (gMapFigures != NULL) {
        return gMapFigures->unkA;
    }
    return 0;
}

s32 func_0020C8B8(void) {
    if (gMapFigures != NULL) {
        return MapFigure_Get(0)->unk21;
    }
    return 0;
}

s32 func_0020C8E8(void) {
    if (gMapFigures != NULL) {
        return MapFigure_GetPoint();
    }
    return -1;
}

s32 func_0020C918(void) {
    if (gMapFigures != NULL) {
        return MapFigure_FindPoint(MapFigure_Get(0));
    }
    return -1;
}

s32 func_0020C950(void) {
    if (gMapFigures != NULL) {
        return MapFigure_Get(0)->unk18;
    }
    return 0;
}

s32 func_0020C980(void) {
    if (gMapFigures != NULL) {
        return MapFigure_Get(0)->unk14;
    }
    return 0;
}

void func_0020C9B0(s32 side, u8 isOn) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        CharaDraw_SetLightKind(chara, isOn ? 1 : 7);
    }
}

void func_0020C9F8(s32 side, u8 isOn) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        CharaDraw_SetLightKind(chara, isOn ? 0 : 7);
    }
}

void func_0020CA40(s32 side, u8 isOn) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        if (isOn) {
            chara->flags.all |= CHARA_FLAG_2;
        } else {
            chara->flags.all &= ~CHARA_FLAG_2;
        }
    }
}

/* Sets the bit of this one only. */
void func_0020CA90(s32 side) {
    s32 i;

    for (i = 0; i < gCharaModels->num; i++) {
        SideChara *chara = Side_GetChara(i);

        if (chara != NULL) {
            if (i == side) {
                chara->flags.all |= CHARA_FLAG_2;
            } else {
                chara->flags.all &= ~CHARA_FLAG_2;
            }
        }
    }
}

/* Sets it for all. */
void func_0020CB20(void) {
    s32 i;

    for (i = 0; i < gCharaModels->num; i++) {
        SideChara *chara = Side_GetChara(i);

        if (chara != NULL) {
            chara->flags.all |= CHARA_FLAG_2;
        }
    }
}

void func_0020CB88(s32 side, u8 isOn) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        if (isOn) {
            chara->flags.all |= CHARA_FLAG_100;
        } else {
            chara->flags.all &= ~CHARA_FLAG_100;
        }
    }
}

s32 func_0020CBD8(s32 side) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        return chara->flags.b.bit1 && chara->flags.b.bit8;
    }
    return 0;
}

void func_0020CC10(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 7, 1, 1);
    }
}

void func_0020CC68(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 7, 2, 1);
    }
}

void func_0020CCC0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 7, 8, 1);
    }
}

void func_0020CD18(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 7, 0x10, 1);
    }
}

void func_0020CD70(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 7, 0x400, 1);
    }
}

void func_0020CDC8(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 0xB, 1, 1);
    }
}

void func_0020CE20(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 0xB, 2, 1);
    }
}

void func_0020CE78(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 0xB, 4, 1);
    }
}

void func_0020CED0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 0xB, 8, 1);
    }
}

void func_0020CF28(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 0xB, 0x10, 1);
    }
}

void func_0020CF80(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_SetBit(Fighter_Get(side), 0xB, 0x20, 1);
    }
}

void func_0020CFD8(s32 side, f32 power, f32 time) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        FighterView_Shake(Fighter_Get(side), power, time);
    }
}

/* The same for all near a point, less with the distance. */
void func_0020D048(f32 *pos, f32 near, f32 far, f32 power, f32 time) {
    VuVec diff;
    s32 i;

    if (gFighterSys != NULL) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            if (!func_0020A658(i)) {
                Fighter *fighter = Fighter_Get(i);
                f32 dist;

                sceVu0SubVector(diff, fighter->unk180, pos);
                dist = Vec_Length(diff);
                if (dist < far) {
                    f32 rate = 1.0f - (dist - near) / (far - near);

                    if (rate > 1.0f) {
                        rate = 1.0f;
                    }
                    if (rate < 0.0f) {
                        rate = 0.0f;
                    }
                    FighterView_Shake(fighter, power * rate, time * rate);
                }
            }
        }
    }
}

void func_0020D178(s32 side, f32 power, f32 time) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        func_00212A18(Fighter_Get(side), power, time);
    }
}

void func_0020D1E8(s32 side, f32 time) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        func_00212A70(Fighter_Get(side), time);
    }
}

/* Both for all near a point, less with the distance. */
void func_0020D240(f32 *pos, f32 near, f32 far, f32 power, f32 time) {
    VuVec diff;
    s32 i;

    if (gFighterSys != NULL) {
        for (i = 0; i < Fighter_GetNum(); i++) {
            Fighter *fighter = Fighter_Get(i);
            f32 rate;

            sceVu0SubVector(diff, Fighter_GetBody(fighter)->pos, pos);
            rate = 1.0f - (sqrtf(sceVu0InnerProduct(diff, diff)) - near) / (far - near);
            if (rate < 0.0f) {
                continue;
            }
            if (rate > 1.0f) {
                rate = 1.0f;
            }
            func_00212A18(fighter, power * rate, time * rate);
            if (rate > 0.5f) {
                func_00212A70(fighter, time * rate);
            }
        }
    }
}

void func_0020D3B0(s32 side, f32 *dir, f32 max) {
    SideChara *chara = Side_GetChara(side);

    if (chara != NULL) {
        CharaSway_Push(chara, dir, max);
    }
}

void func_0020D408(s32 side, s32 value) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter_Get(side)->input.unkBC = value;
    }
}
