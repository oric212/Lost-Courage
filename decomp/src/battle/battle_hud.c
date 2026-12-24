#include "common.h"
#include "battle/battle_hud.h"
#include "battle/battle_main.h"
#include "game/save_data.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/gs.h"
#include "sys/lib.h"

typedef struct {
    f32 x;
    f32 y;
} HudPos;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(frame1);
    GS_REG(frame2);
    GS_REG(zbuf1);
    GS_REG(zbuf2);
    GS_REG(xyoffset1);
    GS_REG(xyoffset2);
    GS_REG(scissor1);
    GS_REG(scissor2);
    GS_REG(alpha1);
    GS_REG(alpha2);
    GS_REG(test1);
    GS_REG(test2);
    GS_REG(tex11);
    GS_REG(tex12);
    GS_REG(fba1);
    GS_REG(fba2);
    GS_REG(clamp1);
    GS_REG(clamp2);
    GS_REG(colclamp);
    GS_REG(prmodecont);
} HudDrawEnv; /* 0x160 */

s32 func_00111138(void);
void func_00111170(void);
s32 func_001125B0(void);
void func_00113528(void);
void func_00113598(HudPos *offset);
void func_00114328(void);
s32 func_001174B8(void);
s32 func_00117820(void);
s32 func_00117D10(void);
s32 func_00118200(void);
s32 func_001186F0(void);
s32 func_00118AB8(void);
s32 func_00118E80(void);
s32 func_00119258(void);
s32 func_00119630(void);
void func_00286568(void *a, void *b, void *c);
void func_0028B010(void *packet, s32 size);
void func_00297FE0(s32 a, s32 b, s32 c, s32 d, s32 e);

void BattleHud_SetDrawEnv(void);

BattleHud *gBattleHud = NULL;

void BattleHud_Reset(void) {
    memset(gBattleHud, 0, 0x1370);
    memset(gBattleHud->side, 0, 0x7E60);
}

void BattleHud_Init(void) {
    u32 *archive;
    BattleHud *hud;
    BattleHudFiles *files;
    BattleSide *side;
    void *face;
    s32 i;
    s32 j;

    archive = gBattle->unk24;
    gBattleHud = Mem_Alloc(sizeof(BattleHud));
    memset(gBattleHud, 0, sizeof(BattleHud));
    hud = gBattleHud;
    files = &hud->files;
    if (gBattle->setup.mode == 6) {
        files->unk14 = &archive[archive[1] / 4];
        func_00286568(&hud->files.unk14, files->unk14, files->unk14);
    } else {
        files->unk0 = &archive[archive[4] / 4];
        func_00286568(&hud->files.unk0, files->unk0, files->unk0);
        files->unk4 = &archive[archive[5] / 4];
        func_00286568(&hud->files.unk4, files->unk4, files->unk4);
        files->unk8 = &archive[archive[1] / 4];
        func_00286568(&hud->files.unk8, files->unk8, files->unk8);
        files->unkC = &archive[archive[2] / 4];
        func_00286568(&hud->files.unkC, files->unkC, files->unkC);
        files->unk10 = &archive[archive[3] / 4];
        func_00286568(&hud->files.unk10, files->unk10, files->unk10);
    }
    for (i = 0; i < BATTLE_SIDES; i++) {
        side = Battle_GetSide(i);
        if (side->memberNum >= 2) {
            for (j = 0; j < side->memberNum; j++) {
                face = side->member[j].faceFile;
                func_00286568(&face, face, face);
            }
        }
    }
}

void BattleHud_Exit(void) {
    Mem_Free(gBattleHud);
    gBattleHud = NULL;
}

void BattleHud_Update(void) {
}

void BattleHud_Draw(void) {
    BattleHud *hud = BattleHud_GetWork();
    HudPos offset = { 0.0f, 8.0f };

    if (gBattle->setup.mode != 6) {
        gBattleHud->unk91F0 = 0;
        gBattleHud->unk91F4 = 1;
        func_00113528();
        func_00113598(&offset);
        BattleHud_SetDrawEnv();
        func_00114328();
        if (hud->fightFunc != NULL && hud->fightFunc()) {
            hud->fightFunc = NULL;
        }
        if (hud->centerFunc != NULL && hud->centerFunc()) {
            hud->centerFunc = NULL;
        }
        if (hud->unkF70Func != NULL && hud->unkF70Func()) {
            hud->unkF70Func = NULL;
        }
        if (hud->unkD0Func != NULL && hud->unkD0Func()) {
            hud->unkD0Func = NULL;
        }
    }
}

void BattleHud_DrawBars(void) {
    HudPos offset = { 0.0f, 0.0f };

    func_00113528();
    func_00113598(&offset);
    BattleHud_SetDrawEnv();
    func_00114328();
    func_00111170();
}

s32 BattleHud_GetUnk91F0(s32 idx) {
    return (&gBattleHud->unk91F0)[idx];
}

BattleHud *BattleHud_GetWork(void) {
    return gBattleHud;
}

BattleHudFiles *BattleHud_GetFiles(void) {
    return &gBattleHud->files;
}

BattleHudSide *BattleHud_GetSides(void) {
    return gBattleHud->side;
}

BattleHudSide *BattleHud_GetSide(s32 side) {
    return &gBattleHud->side[side];
}

void BattleHud_ShowReady(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->centerFunc == NULL) {
        Voice_Play(gBattle->setup.unkC * 7 + ((gSaveData->flags & 1) ? 0x3BF1 : 0x37D8), 0);
        memset(&hud->center, 0, sizeof(hud->center));
        hud->centerFunc = func_001174B8;
    }
}

void BattleHud_ShowFight(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->fightFunc == NULL) {
        Voice_Play(gBattle->setup.unkC * 7 + ((gSaveData->flags & 1) ? 0x3BF2 : 0x37D9), 0);
        memset(&hud->fight, 0, sizeof(hud->fight));
        hud->fightFunc = func_00117820;
    }
}

void BattleHud_ShowKo(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->centerFunc == NULL) {
        Voice_Play(gBattle->setup.unkC * 7 + ((gSaveData->flags & 1) ? 0x3BF3 : 0x37DA), 0);
        memset(&hud->center, 0, sizeof(hud->center));
        hud->centerFunc = func_00117D10;
    }
}

void BattleHud_ShowKo2(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->centerFunc == NULL) {
        Voice_Play(gBattle->setup.unkC * 7 + ((gSaveData->flags & 1) ? 0x3BF4 : 0x37DB), 0);
        memset(&hud->center, 0, sizeof(hud->center));
        hud->centerFunc = func_00118200;
    }
}

void BattleHud_ShowTimeUp(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->centerFunc == NULL) {
        Voice_Play(gBattle->setup.unkC * 7 + ((gSaveData->flags & 1) ? 0x3BF6 : 0x37DD), 0);
        memset(&hud->center, 0, sizeof(hud->center));
        hud->centerFunc = func_001186F0;
    }
}

void BattleHud_ShowRingOut(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->centerFunc == NULL) {
        Voice_Play(gBattle->setup.unkC * 7 + ((gSaveData->flags & 1) ? 0x3BF5 : 0x37DC), 0);
        memset(&hud->center, 0, sizeof(hud->center));
        hud->centerFunc = func_00118AB8;
    }
}

void BattleHud_ShowWin(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->centerFunc == NULL) {
        memset(&hud->center, 0, sizeof(hud->center));
        hud->centerFunc = func_00118E80;
    }
}

void BattleHud_ShowLose(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->centerFunc == NULL) {
        memset(&hud->center, 0, sizeof(hud->center));
        hud->centerFunc = func_00119258;
    }
}

void BattleHud_ShowUnk119630(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6) {
        memset(&hud->unk78, 0, sizeof(hud->unk78));
        func_00297FE0(1, 0x2C, 0x7F, 0x40, 1);
        hud->centerFunc = func_00119630;
    }
}

void BattleHud_StartUnkF70(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->unkF70Func == NULL) {
        memset(&hud->unkF70, 0, sizeof(hud->unkF70));
        hud->unkF70Func = func_001125B0;
    }
}

void BattleHud_StartUnkD0(void) {
    BattleHud *hud;

    hud = BattleHud_GetWork();
    if (gBattle->setup.mode != 6 && hud->unkD0Func == NULL) {
        memset(&hud->unkD0, 0, sizeof(hud->unkD0));
        hud->unkD0Func = func_00111138;
    }
}

void BattleHud_StopUnkF70(void) {
    BattleHud_GetWork()->unkF70Func = NULL;
}

void BattleHud_StopUnkD0(void) {
    BattleHud_GetWork()->unkD0Func = NULL;
}

void BattleHud_SetDrawEnv(void) {
    HudDrawEnv env;

    env = (HudDrawEnv){
        GS_HEAD(21),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0),
        GS_SET(GS_FRAME_2, GS_FRAME_DRAW, 0),
        GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 1),
        GS_SET(GS_ZBUF_2, GS_ZBUF_DRAW, 1),
        GS_SET(GS_XYOFFSET_1, 0x7000, 0x7200),
        GS_SET(GS_XYOFFSET_2, 0x7000, 0x7200),
        GS_SET(GS_SCISSOR_1, 0x1FF0000, 0x1BF0000),
        GS_SET(GS_SCISSOR_2, 0x1FF0000, 0x1BF0000),
        GS_SET(GS_ALPHA_1, 0x44, 0),
        GS_SET(GS_ALPHA_2, 0x44, 0),
        GS_SET(GS_TEST_1, 0x30000, 0),
        GS_SET(GS_TEST_2, 0x30000, 0),
        GS_SET(GS_TEX1_1, 0x60, 0),
        GS_SET(GS_TEX1_2, 0x60, 0),
        GS_SET(GS_FBA_1, 0, 0),
        GS_SET(GS_FBA_2, 0, 0),
        GS_SET(GS_CLAMP_1, 0, 0),
        GS_SET(GS_CLAMP_2, 0, 0),
        GS_SET(GS_COLCLAMP, 1, 0),
        GS_SET(GS_PRMODECONT, 1, 0),
    };
    func_0028B010(&env, sizeof(env));
}
