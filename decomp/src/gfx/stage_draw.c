#include "common.h"
#include "battle/battle_task.h"
#include "battle/battle_view.h"
#include "gfx/cloud.h"
#include "gfx/gfx_reg.h"
#include "gfx/stage.h"
#include "gfx/surface.h"
#include "sys/gs.h"

/* Draws the stage: its pieces by texture, in seven lists. */

#define STAGE_BLOCK 0x2A00 /* the textures' place in the graphics chip's memory */
#define STAGE_CLUT_BLOCK 0x32C0
#define ZBUF 0xE0
#define ANIM_ONE_WAY 1
#define ANIM_ON 4
#define ANIM_BACK 0x8000

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
} GsPacket1;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
    GS_REG(b);
    GS_REG(c);
} GsPacket3;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(frame);
    GS_REG(zbuf);
    GS_REG(alpha);
    GS_REG(test);
    GS_REG(tex1);
    GS_REG(fba);
    GS_REG(clamp);
    GS_REG(colclamp);
} GsPacket8;

void TexFile_SendOne(void *tex, s32 idx, s32 block, s32 clutBlock);
void VifList_Add(void *packet, s32 size);
void Cur_Set(VuMtx mtx);
void DrawProg_CallStage(void *model, f32 alpha);
void DrawProg_BeginStage(void);
void DrawProg_CallStill(void *model);
void DrawProg_BeginStill(VuMtx mtx);
void DrawProg_CallPlaced(void *model, VuMtx mtx);
void DrawProg_BeginPlaced(VuMtx mtx);

void StageDraw_SetBlend(void);
void StageDraw_SetSolid(void);
void StageDraw_SetGlow(void);
void StageDraw_BeginParts(void);
void StageDraw_EndParts(void);

void Stage_ChangeToNext(void) {
    Battle_ChangeStage(Stage_GetNext());
}

void StageDraw_SetTex(s32 idx) {
    GsReg_FlushTex();
    TexFile_SendOne(D_00387AB0->tex, idx, STAGE_BLOCK, STAGE_CLUT_BLOCK);
    GsReg_SetTex0(D_00387AB0->tex->entry[idx].tex0 | 0x6580400002A00);
}

#define IS_MARKED(mark, mesh) ((mark)[(mesh).idx])

/* The parts that fly off. Returns whether the settings have to be put back. */
s32 StageDraw_DrawParts(s32 isChanged, u8 *mark) {
    StageDrawList *list = STAGE_PART(StageDrawList, D_00387AB0->draw);
    StageDraw *draw;
    StageMesh *mesh;
    void *model;
    s32 i;
    s32 j;

    if (list[6].num != 0) {
        DrawProg_BeginStage();
        isChanged = 0;
        StageDraw_SetSolid();
        StageDraw_BeginParts();
        draw = STAGE_PART(StageDraw, list[6].draw);
        for (i = 0; i < list[6].num; i++) {
            mesh = STAGE_PART(StageMesh, draw[i].mesh);
            model = NULL;
            for (j = 0; j < draw[i].num; j++) {
                if (IS_MARKED(mark, mesh[j])) {
                    if (model == NULL) {
                        StageDraw_SetTex(draw[i].tex);
                    }
                    model = STAGE_PART(void, mesh[j].model);
                    Cur_Set(*STAGE_PART(VuMtx, mesh[j].mtx));
                    DrawProg_CallStage(model, (f32)mesh[j].alpha);
                }
            }
        }
        StageDraw_EndParts();
    }
    return isChanged;
}

#define DRAW_LIST(k)                                             \
    for (i = 0; i < list[k].num; i++) {                          \
        mesh = STAGE_PART(StageMesh, draw[i].mesh);              \
        model = NULL;                                            \
        for (j = 0; j < draw[i].num; j++) {                      \
            if (IS_MARKED(mark, mesh[j])) {                      \
                if (model == NULL) {                             \
                    StageDraw_SetTex(draw[i].tex);               \
                }                                                \
                model = STAGE_PART(void, mesh[j].model);         \
                DrawProg_CallStill(model);                            \
            }                                                    \
        }                                                        \
    }

/* 4 of 691 differ: the registers of `view` and of the 1 for `isChanged` in the second block for list[3] are exchanged. */
#ifdef NON_MATCHING
void Stage_Draw(BattleView *view) {
    u8 *mark;
    s32 kind = -1;
    s32 isChanged = 0;
    StageDrawList *list;
    StageDraw *draw;
    StageMesh *mesh;
    void *model;
    s32 i;
    s32 j;
    s32 k;

    if ((gBattle->flags & BATTLE_FLAG_2000) || (D_00387AB0->flags & 1)) {
        return;
    }
    list = STAGE_PART(StageDrawList, D_00387AB0->draw);
    mark = STAGE_PART(u8, D_00387AB0->mark);
    StageDraw_SetSolid();
    if (!Stage_HasFlag10()) {
        if (list[0].num != 0) {
            kind = 0;
            DrawProg_BeginStill(view->camera.toGs);
            draw = STAGE_PART(StageDraw, list[0].draw);
            GsReg_SetZbuf(ZBUF, 1);
            DRAW_LIST(0);
            GsReg_SetZbuf(ZBUF, 0);
        }
        if (!(gBattle->flags & 4)) {
            GsReg_SetZbuf(ZBUF, 1);
            Cloud_Draw();
            GsReg_SetZbuf(ZBUF, 0);
        }
    }
    if (list[1].num != 0) {
        if (kind != 0) {
            kind = 0;
            DrawProg_BeginStill(view->camera.toGs);
        }
        draw = STAGE_PART(StageDraw, list[1].draw);
        GsReg_SetZbuf(ZBUF, 0);
        DRAW_LIST(1);
    }
    if (Stage_HasFlag10() == 1 && list[3].num != 0) {
        isChanged = 1;
        DrawProg_BeginStill(view->camera.toGs);
        GsReg_SetZbuf(ZBUF, 1);
        GsReg_FillRect(0x700, 0x720, 0x200, 0x1C0, 1, 0x3F80000000000000);
        draw = STAGE_PART(StageDraw, list[3].draw);
        StageDraw_SetBlend();
        GsReg_SetZbuf(ZBUF, 1);
        DRAW_LIST(3);
        GsReg_SetZbuf(ZBUF, 0);
    }
    if (Stage_HasFlag10() == 1) {
        Surface_DrawEffectView();
    }
    StageDraw_SetGlow();
    if (list[2].num != 0) {
        DrawProg_BeginStill(view->camera.toGs);
        draw = STAGE_PART(StageDraw, list[2].draw);
        for (i = 0; i < list[2].num; i++) {
            StageMesh *mesh = STAGE_PART(StageMesh, draw[i].mesh);
            model = NULL;
            for (j = 0; j < draw[i].num; j++) {
                if (IS_MARKED(mark, mesh[j])) {
                    if (model == NULL) {
                        if (draw[i].anim != 0) {
                            StageTexAnim *anim = STAGE_PART(StageTexAnim, draw[i].anim);

                            if ((anim->flags & ANIM_ON) && !(gBattle->flags & BATTLE_FLAG_100)) {
                                s32 *tex = STAGE_PART(s32, anim->tex);

                                for (k = 0; k < anim->num; k++) {
                                    if (tex[k] == (draw[i].cur & ~ANIM_BACK)) {
                                        if (anim->flags & ANIM_ONE_WAY) {
                                            if (k == anim->num - 1) {
                                                draw[i].cur = tex[0];
                                            } else {
                                                draw[i].cur = tex[k + 1];
                                            }
                                        } else if (draw[i].cur & ANIM_BACK) {
                                            if (k == 0) {
                                                draw[i].cur = tex[1];
                                            } else {
                                                draw[i].cur = (u16)tex[k - 1] | ANIM_BACK;
                                            }
                                        } else if (k == anim->num - 1) {
                                            draw[i].cur = (u16)tex[anim->num - 2] | ANIM_BACK;
                                        } else {
                                            draw[i].cur = tex[k + 1];
                                        }
                                        break;
                                    }
                                }
                            }
                            StageDraw_SetTex((u8)draw[i].cur);
                        } else {
                            StageDraw_SetTex(draw[i].tex);
                        }
                    }
                    model = STAGE_PART(void, mesh[j].model);
                    if (mesh[j].kind != kind) {
                        if (mesh[j].kind == 0) {
                            DrawProg_BeginStill(view->camera.toGs);
                        }
                        kind = mesh[j].kind;
                    }
                    if (mesh[j].kind == 0) {
                        DrawProg_CallStill(model);
                    }
                }
            }
        }
    }
    StageItem_Draw();
    if (Stage_GetKind() == 8) {
        isChanged = StageDraw_DrawParts(isChanged, mark);
    }
    if (!Stage_HasFlag10() && Stage_GetKind() != 5 && list[3].num != 0) {
        isChanged = 1;
        DrawProg_BeginStill(view->camera.toGs);
        GsReg_SetZbuf(ZBUF, 1);
        GsReg_FillRect(0x700, 0x720, 0x200, 0x1C0, 1, 0x3F80000000000000);
        draw = STAGE_PART(StageDraw, list[3].draw);
        StageDraw_SetBlend();
        GsReg_SetZbuf(ZBUF, 0);
        DRAW_LIST(3);
        GsReg_SetZbuf(ZBUF, 0);
    }
    if (list[4].num != 0) {
        isChanged = 1;
        DrawProg_BeginStill(view->camera.toGs);
        GsReg_SetZbuf(ZBUF, 1);
        GsReg_FillRect(0x700, 0x720, 0x200, 0x1C0, 1, 0x3F80000000000000);
        draw = STAGE_PART(StageDraw, list[4].draw);
        GsReg_SetZbuf(ZBUF, 1);
        StageDraw_SetBlend();
        DRAW_LIST(4);
        GsReg_SetZbuf(ZBUF, 0);
    }
    if (list[5].num != 0) {
        isChanged = 1;
        DrawProg_BeginStill(view->camera.toGs);
        GsReg_SetZbuf(ZBUF, 1);
        GsReg_FillRect(0x700, 0x720, 0x200, 0x1C0, 1, 0x3F80000000000000);
        draw = STAGE_PART(StageDraw, list[5].draw);
        StageDraw_SetBlend();
        DRAW_LIST(5);
        GsReg_SetZbuf(ZBUF, 0);
    }
    if (Stage_GetKind() != 8) {
        isChanged = StageDraw_DrawParts(isChanged, mark);
    }
    GsReg_SetZbuf(ZBUF, 0);
    if (isChanged) {
        StageDraw_SetSolid();
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/gfx/stage_draw", Stage_Draw);
#endif

/* What is far away, around the camera; only in the stages with `unk10` set. */
void Stage_DrawFar(BattleView *view) {
    VuMtx mtx;
    StageDrawList *list = STAGE_PART(StageDrawList, D_00387AB0->draw);
    u8 *mark = STAGE_PART(u8, D_00387AB0->mark);
    StageDraw *draw;
    StageMesh *mesh;
    void *model;
    s32 i;
    s32 j;

    if ((gBattle->flags & BATTLE_FLAG_2000) || (D_00387AB0->flags & 1) || !Stage_HasFlag10()) {
        return;
    }
    StageDraw_SetSolid();
    if (list[0].num != 0) {
        sceVu0UnitMatrix(mtx);
        mtx[3][0] = view->camera.pos[0];
        mtx[3][1] = 0;
        mtx[3][2] = view->camera.pos[2];
        DrawProg_BeginPlaced(view->camera.toGs);
        draw = STAGE_PART(StageDraw, list[0].draw);
        GsReg_SetZbuf(ZBUF, 1);
        for (i = 0; i < list[0].num; i++) {
            mesh = STAGE_PART(StageMesh, draw[i].mesh);
            model = NULL;
            for (j = 0; j < draw[i].num; j++) {
                if (IS_MARKED(mark, mesh[j])) {
                    if (model == NULL) {
                        StageDraw_SetTex(draw[i].tex);
                    }
                    model = STAGE_PART(void, mesh[j].model);
                    DrawProg_CallPlaced(model, mtx);
                }
            }
        }
        GsReg_SetZbuf(ZBUF, 0);
    }
    GsReg_SetZbuf(ZBUF, 1);
    Cloud_Draw();
    GsReg_SetZbuf(ZBUF, 0);
}

#define STAGE_PACKET(test)                                                                      \
    (GsPacket8){ GS_HEAD(9), GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0), GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 0), \
                 GS_SET(GS_ALPHA_1, 0x44, 0), GS_SET(GS_TEST_1, test, 0), GS_SET(GS_TEX1_1, 0x60, 0), \
                 GS_SET(GS_FBA_1, 0, 0), GS_SET(GS_CLAMP_1, 0, 0), GS_SET(GS_COLCLAMP, 1, 0) }

void StageDraw_SetSolid(void) {
    GsPacket8 packet;

    packet = STAGE_PACKET(0x5001B);
    VifList_Add(&packet, sizeof(packet));
}

void StageDraw_SetBlend(void) {
    GsPacket3 packet = { GS_HEAD(4), GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 1), GS_SET(GS_TEST_1, 0x54000, 0),
                         GS_SET(GS_FBA_1, 1, 0) };

    VifList_Add(&packet, sizeof(packet));
}

void StageDraw_SetGlow(void) {
    GsPacket1 packet = { GS_HEAD(2), GS_SET(GS_TEST_1, 0x507FB, 0) };

    VifList_Add(&packet, sizeof(packet));
}

void StageDraw_BeginParts(void) {
    GsPacket1 packet = { GS_HEAD(2), GS_SET(GS_TEST_1, 0x51809, 0) };

    VifList_Add(&packet, sizeof(packet));
}

void StageDraw_EndParts(void) {
    GsPacket1 packet = { GS_HEAD(2), GS_SET(GS_TEST_1, 0x5001B, 0) };

    VifList_Add(&packet, sizeof(packet));
}

void StageDraw_SetItems(void) {
    GsPacket8 packet;

    packet = STAGE_PACKET(0x507FB);
    VifList_Add(&packet, sizeof(packet));
}
