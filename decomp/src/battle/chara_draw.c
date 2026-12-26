#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_draw.h"
#include "gfx/gfx_reg.h"
#include "gfx/stage.h"
#include "pc_settings.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/*
 * Draws the models of fighters and things, in up to two views: light, fog, second layer, shadows. The parts go to the
 * second vector unit's programs as packets (0x29E460 and following).
 */

#define ZBUF 0xE0
#define NODE_CHEST 3
#define CLUT_BLOCK 0x3D40

typedef struct {
    u8 unk0[0x234];
    s32 frame; /* bit 0: the buffer that is drawn to */
} GfxState;

extern GfxState gGfxState;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
    GS_REG(b);
    GS_REG(c);
} GsPacket3;

/* What a vector unit's program gets for one part. */
typedef struct {
    s32 head[4];
    VuMtx mtx; /* 0x10 */
    VuMtx unk50;
    VuVec unk90;
    VuVec unkA0;
    VuMtx light; /* 0xB0 */
    VuMtx unkF0;
    VuMtx unk130;
    VuVec color; /* 0x170 */
    VuVec unk180;
    s32 unk190[8];
    s32 tex0Lo; /* 0x1B0 */
    s32 tex0Hi;
    s32 tex0Reg;
    s32 tex0Pad;
} PartPacket;

/* The same for a part in one colour. */
typedef struct {
    s32 head[4];
    VuMtx mtx; /* 0x10 */
    VuMtx unk50;
    VuVec unk90;
    VuVec unkA0;
    VuVec color; /* 0xB0 */
} FlatPacket;

typedef struct {
    s32 head[4];
    u8 unk10[0xB0];
    VuMtx unkC0;
    VuMtx unk100;
} FlatHead;

VuVec gCharaWhite[2] = { { 128.0f, 128.0f, 128.0f, 128.0f }, { 128.0f, 128.0f, 128.0f, 128.0f } };

void ColBox_GetCenter(ColBox *box, f32 *out);
void ColBox_GetHalf(ColBox *box, f32 *out);
s32 ColBox_HasPoint(ColBox *box, f32 *point);
void PoseChara_SwapSphere(DrawChara *chara);
s32 Stage_GetColor(s32 *color);
void PoseBody_Place(DrawChara *chara, s32 kind);
void Mtx_FromDir(VuMtx out, f32 *dir);
void Mtx_MakePlaneShadow(VuMtx out, f32 *plane, f32 *light, f32 dist); /* a shadow on a plane (guess) */
void CharaDraw_SetGlow(DrawChara *chara, DrawView *view);
void CharaDraw_DrawGlow(DrawChara *chara, CharaDraw *draw, DrawView *view);
void CharaDraw_SendTex(DrawChara *chara);
s32 CharaDraw_GetFlash(DrawChara *chara, f32 *rate);
void CharaDraw_FadeWhite(DrawChara *chara);
s32 CharaDraw_StepFlash(DrawChara *chara);
void CharaDraw_FadeA8(DrawChara *chara);
void CharaFace_Update(DrawChara *chara);
s32 CharaFace_GetMesh(DrawChara *chara);
void CharaReg_Begin(void);
void CharaReg_SetPaint(void);
void CharaReg_SetParts(s32 mask, u8 isLit);
void CharaReg_SetPicture(s32 mask, u64 alpha);
void CharaReg_BeginLayer(void);
void CharaReg_SetLayer(u64 tex0, s32 fix);
void CharaReg_BeginShadow(void);
void CharaReg_SetZbuf(s32 zbuf, s32 isLocked);
void CharaShadow_Collect(DrawChara *chara);
void CharaShadow_Stub(void);
void CharaShadow_Paint(DrawChara *chara, Camera *camera);
void CharaShadow_Draw(DrawChara *chara, Camera *camera);
void CharaShadow_EndFrame(void);
DrawNode *CharaModel_GetNode(DrawChara *chara, s32 id);
s32 CharaModel_IsNodeShown(DrawChara *chara, s32 id);
void PostFx_DrawModels(void);
s32 TexSize_GetLog2(s32 size); /* the exponent of a power of two */
void TexFile_SendOne(DrawTex *tex, s32 idx, s32 block, s32 clutBlock);
void TexFile_PlaceSome(DrawTex *tex, s32 first, s32 num, s32 block, s32 clutBlock);
void Mtx24_Get(VuMtx out);
void Mtx20_Get(VuMtx out);
void Mtx_ProjectVec(f32 *out, VuMtx mtx, f32 *in);
PartPacket *DrawProg_CallChara(void *mesh);
PartPacket *DrawProg_BeginChara(void);
PartPacket *DrawProg_CallLayer(DrawPart *part);
PartPacket *DrawProg_BeginLayer(void);
FlatPacket *DrawProg_CallFlat(DrawPart *part);
FlatHead *DrawProg_BeginFlat(u8 kind);

static __inline__ DrawChara *Fighter_GetModel(s32 idx) {
    return &gCharaModels->chara[idx].model;
}

#define CopyVec(out, in)                 \
    __asm__ volatile("lqc2 $vf1, 0(%1)\n" \
                     "sqc2 $vf1, 0(%0)\n" \
                     :                    \
                     : "r"(out), "r"(in)  \
                     : "memory")

#define CopyMtx(out, in)                    \
    __asm__ volatile("lqc2 $vf1, 0(%1)\n"    \
                     "lqc2 $vf2, 0x10(%1)\n" \
                     "lqc2 $vf3, 0x20(%1)\n" \
                     "lqc2 $vf4, 0x30(%1)\n" \
                     "sqc2 $vf1, 0(%0)\n"    \
                     "sqc2 $vf2, 0x10(%0)\n" \
                     "sqc2 $vf3, 0x20(%0)\n" \
                     "sqc2 $vf4, 0x30(%0)\n" \
                     :                       \
                     : "r"(out), "r"(in)     \
                     : "memory")

#define SEND(reg, value) \
    {                    \
        pkt[0] = (value); \
        pkt[1] = (reg);  \
        pkt += 2;        \
    }

/* SCE_GS_SET_TEX0 of the library. */
#define TEX0(tbp, tbw, psm, tw, th, tcc, tfx, cbp, cpsm, csm, csa, cld)                                              \
    ((u64)(tbp) | ((u64)(tbw) << 14) | ((u64)(psm) << 20) | ((u64)(tw) << 26) | ((u64)(th) << 30) | ((u64)(tcc) << 34) \
     | ((u64)(tfx) << 35) | ((u64)(cbp) << 37) | ((u64)(cpsm) << 51) | ((u64)(csm) << 55) | ((u64)(csa) << 56)         \
     | ((u64)(cld) << 61))

#define TAG(num) (0x1000000000000000 | (num))
#define TAG_QUAD 0x2400000000000001 /* two corners */
#define TAG_TEX_QUAD 0x4400000000000001
#define SHADE_FRAME ((u64)(draw->vramB >> 5 | 0x10000))
#define SHADE_FRAME_RGB ((u64)(draw->vramB >> 5 | 0x10000) | 0xFF00000000000000) /* the alpha stays */
#define CORNER_0 0x7E007E00
#define CORNER_1 0x82008200

/*
 * Mixes the model's palettes, which stand side by side as a picture of 64 x 64 points: the plain ones, with those for fog,
 * a flash or a colour laid over them.
 */
void CharaDraw_PaintShade(DrawChara *chara, CharaDraw *draw, DrawView *view, u8 isPlain, f32 white) {
    u64 *pkt = (u64 *)VifList_Begin();
    f32 flash;

    SEND(0xE, TAG(12));
    SEND(0x4C, SHADE_FRAME);
    SEND(0x4E, 0x1310000E0);
    SEND(0x18, 0x7E0000007E00);
    SEND(0x40, 0x3F0000003F0000);
    SEND(0x08, 0xFC000FC00A);
    SEND(0x47, 0x30000);
    SEND(0x42, 0x8000000064);
    SEND(0x14, 0);
    SEND(0x3F, 0);
    SEND(0x06, TEX0(draw->vramB + 0x40, 1, 0, TexSize_GetLog2(64), TexSize_GetLog2(64), 1, 1, 0, 0, 0, 0, 0));
    SEND(0x00, 0x156);
    SEND(0x01, 0x3F80000080808080);
    if (isPlain) {
        SEND(0xE, TAG(3));
        SEND(0x00, 0x46);
        SEND(0x01, 0x3F800000FF000000);
        SEND(0x42, 0x44);
        SEND(0x55, TAG_QUAD);
        SEND(CORNER_1, CORNER_0);
    } else {
        SEND(0x5353, TAG_TEX_QUAD);
        SEND(CORNER_0, 0);
        SEND(CORNER_1, 0x4000400);
        SEND(0xE, TAG(4));
        SEND(0x4C, SHADE_FRAME_RGB);
        SEND(0x42, ((u64)(u8)(u32)view->fog << 32) | 0x64);
        SEND(0x3F, 0);
        SEND(0x06, TEX0(draw->vramB + 0x80, 1, 0, TexSize_GetLog2(64), TexSize_GetLog2(64), 0, 0, 0, 0, 0, 0, 0));
        SEND(0x5353, TAG_TEX_QUAD);
        SEND(CORNER_0, 0);
        SEND(CORNER_1, 0x4000400);
    }
    if (CharaDraw_GetFlash(chara, &flash)) {
        s32 alpha = flash * 70.0f;

        SEND(0xE, TAG(4));
        SEND(0x4C, SHADE_FRAME_RGB);
        SEND(0x00, 0x46);
        SEND(0x01, 0x3F800000006644FF);
        SEND(0x42, ((u64)alpha << 32) | 0x64);
        SEND(0x55, TAG_QUAD);
        SEND(CORNER_1, CORNER_0);
    }
    if (chara->draw.flags.all & DRAW_LIGHT_COLOR) {
        u8 color[4];

        color[0] = (u32)chara->draw.color[0];
        color[1] = (u32)chara->draw.color[1];
        color[2] = (u32)chara->draw.color[2];
        color[3] = (u32)chara->draw.color[3];
        SEND(0xE, TAG(4));
        SEND(0x4C, SHADE_FRAME_RGB);
        SEND(0x00, 0x46);
        SEND(0x01, (u64)color[0] | ((u64)color[1] << 8) | ((u64)color[2] << 16) | 0x3F80000000000000);
        SEND(0x42, ((u64)color[3] << 32) | 0x64);
        SEND(0x55, TAG_QUAD);
        SEND(CORNER_1, CORNER_0);
    }
    if (white > 0.0f) {
        s32 alpha = white * 128.0f;

        if (alpha > 0x80) {
            alpha = 0x80;
        }
        SEND(0xE, TAG(4));
        SEND(0x4C, SHADE_FRAME_RGB);
        SEND(0x00, 0x46);
        SEND(0x01, 0x3F8000000000FFFF);
        SEND(0x42, ((u64)alpha << 32) | 0x68);
        SEND(0x55, TAG_QUAD);
        SEND(CORNER_1, CORNER_0);
    }
    VifList_End(pkt);
}

void DrawView_SetFog(DrawView *view, f32 near, f32 far) {
    f32 rate = 1.0f;

    if (!(gBattle->flags & BATTLE_FLAG_NO_FOG)) {
        if (view->flags.all & DRAW_40000000) {
            view->fog = 128.0f;
            return;
        }
        if (view->flags.all < 0) {
            view->fog = 0.0f;
            return;
        }
        if (!(view->depth > far)) {
            if (view->depth > near) {
                rate = (view->depth - near) / (far - near);
            } else {
                rate = 0.0f;
            }
        }
        view->fog = rate * 128.0f;
        return;
    }
    view->fog = 0.0f;
}

void DrawView_SetLayer(DrawView *view, f32 near, f32 far) {
    f32 layer;

    if (!(gBattle->flags & BATTLE_FLAG_NO_FOG)) {
        if (view->depth > far) {
            view->layer = 0.0f;
            view->flags.all &= ~DRAW_8;
            return;
        }
        if (view->depth > near) {
            layer = 128.0f - (view->depth - near) / (far - near) * 128.0f;
            view->layer = layer;
            if ((s32)layer == 0) {
                view->flags.all &= ~DRAW_8;
            } else {
                view->flags.all |= DRAW_8;
            }
            return;
        }
    }
    view->layer = 128.0f;
    view->flags.all |= DRAW_8;
}

void DrawView_SetNear(DrawView *view) {
    if (view->depth > 120.0f) {
        view->unk30 = 0.0f;
    } else if (view->depth > 40.0f) {
        view->unk30 = 1.0f - (view->depth - 40.0f) / 80.0f;
    } else {
        view->unk30 = 1.0f;
    }
}

#define SET_COLOR(r, g, b)      \
    {                           \
        view->color[0] = (r);   \
        view->color[1] = (g);   \
        view->color[2] = (b);   \
        view->color[3] = 128.0f; \
    }

void DrawView_SetColor(DrawChara *chara, CharaShadowBox *shadow, DrawView *view) {
    s32 color[4];

    Stage_GetColor(color);
    if (view->flags.all & DRAW_LIGHT_STAGE) {
        SET_COLOR(color[0], color[1], color[2]);
    } else if (view->flags.all & DRAW_LIGHT_EYE) {
        SET_COLOR(128.0f, 128.0f, 128.0f);
    } else if (view->flags.all & DRAW_LIGHT_FADE) {
        SET_COLOR(color[0], color[1], color[2]);
    } else if (view->flags.all & DRAW_LIGHT_SIDE) {
        SET_COLOR(0.0f, 0.0f, 0.0f);
    } else if (view->flags.all & DRAW_LIGHT_100000) {
        SET_COLOR(color[0], color[1], color[2]);
    } else if (view->flags.all & DRAW_LIGHT_COLOR) {
        SET_COLOR(128.0f, 128.0f, 128.0f);
    } else {
        SET_COLOR(color[0], color[1], color[2]);
    }
    if (shadow != NULL && shadow->out != NULL) {
        if (shadow->out->rate == 0.0f) {
            shadow->out->rate = 1.0f;
        }
        sceVu0ScaleVectorXYZ(view->color, view->color, shadow->out->rate);
    } else {
        sceVu0CopyVector(view->color, view->color);
    }
}

#define SET_CORNER(i, x, y, z) \
    {                          \
        corner[i][0] = (x);    \
        corner[i][1] = (y);    \
        corner[i][2] = (z);    \
        corner[i][3] = 1.0f;   \
    }

/* All corners of its box are on the same side outside of the picture. */
s32 CharaDraw_IsOffScreen(DrawChara *chara) {
    VuVec corner[8];
    VuVec pos;
    VuVec screen;
    VuVec center;
    VuVec half;
    VuMtx mtx;
    s32 out[5] = { 0, 0, 0, 0, 0 };
    ColBox *box = &chara->box;
    s32 num = 0;
    s32 all = 0;
    s32 i;

    ColBox_GetCenter(box, center);
    ColBox_GetHalf(box, half);
    SET_CORNER(0, half[0], half[1], half[2]);
    SET_CORNER(1, -half[0], half[1], half[2]);
    SET_CORNER(2, half[0], -half[1], half[2]);
    SET_CORNER(3, -half[0], -half[1], half[2]);
    SET_CORNER(4, half[0], half[1], -half[2]);
    SET_CORNER(5, -half[0], half[1], -half[2]);
    SET_CORNER(6, half[0], -half[1], -half[2]);
    SET_CORNER(7, -half[0], -half[1], -half[2]);
    Mtx24_Get(mtx);
    for (i = 0; i < 8; i++) {
        s32 old;

        sceVu0AddVector(corner[i], corner[i], center);
        Mtx_ProjectVec(pos, mtx, corner[i]);
        screen[0] = pos[0] - 1792.0f;
        screen[1] = pos[1] - 1824.0f;
        screen[2] = pos[2];
        old = num;
        if (screen[2] < 0.0f) {
            out[4]++;
            num++;
        }
        if (screen[0] < gCamera->left) {
            out[0]++;
            num++;
        }
        if (screen[0] > gCamera->right + 1) {
            out[1]++;
            num++;
        }
        if (screen[1] < gCamera->top) {
            out[2]++;
            num++;
        }
        if (screen[1] > gCamera->bottom + 1) {
            out[3]++;
            num++;
        }
        if (old != num) {
            all++;
        }
    }
    if (all == 8) {
        if (out[0] == 8) {
            return 1;
        }
        if (out[1] == 8) {
            return 1;
        }
        if (out[2] == 8) {
            return 1;
        }
        if (out[3] == 8) {
            return 1;
        }
        if (out[4] == 8) {
            return 1;
        }
    }
    return 0;
}

/* Looks at every part once, without a result. */
void CharaDraw_FindNodes(DrawChara *chara) {
    DrawPart *part = chara->files.mesh;

    for (;;) {
        CharaModel_GetNode(chara, part->id);
        if (part->isLast) {
            break;
        }
        part = NEXT_DRAW_PART(part);
    }
}

/* Whether and how it is seen in the view that is set. `idx`: whose eyes the camera has, 99: things. */
void CharaDraw_SetView(DrawChara *chara, s32 idx, f32 dist) {
    CharaDraw *draw = &chara->draw;
    DrawView *view = chara->draw.cur;
    CharaShadowBox *shadow = &chara->shadow;
    DrawFiles *files = &chara->files;
    DrawNode *node;
    VuMtx mtx;

    memset(view, 0, sizeof(DrawView));
    view->flags.all = draw->flags.all;
    if (!(chara->files.data->flags & DRAW_FILE_NO_NODE_2E)) {
        node = CharaModel_GetNode(chara, 0x2E);
        view->depth = Camera_GetDepth(node->mtx[3]);
    } else {
        node = CharaModel_GetNode(chara, 0);
        view->depth = Camera_GetDepth(node->mtx[3]);
    }
    CharaDraw_FindNodes(chara);
    if (view->flags.all & DRAW_2) {
        if (CharaDraw_IsOffScreen(chara)) {
            view->flags.all &= ~DRAW_2;
            return;
        }
        if (!(gBattle->flags & BATTLE_FLAG_NO_FOG)) {
            if (idx == 99) {
                sceVu0InversMatrix(mtx, gCamera->view);
                if (ColBox_HasPoint(&chara->box, mtx[3])) {
                    view->flags.all &= ~DRAW_2;
                    return;
                }
            } else if (dist < 0.6f && idx == chara->idx) {
                view->flags.all = (view->flags.all & ~DRAW_LIGHTS) | DRAW_LIGHT_200000;
            }
        }
        DrawView_SetFog(view, draw->fogNear, draw->fogFar);
        DrawView_SetColor(chara, shadow, view);
        DrawView_SetNear(view);
        if (files->data->flags & DRAW_FILE_FOG) {
            DrawView_SetLayer(view, draw->layerNear, draw->layerFar);
        } else {
            view->layer = 128.0f;
        }
    }
}

void CharaDraw_UseCamera(s32 view) {
    Camera *camera = gCharaModels->camera[view];

    GsReg_SetScissor(camera->left, camera->right, camera->top, camera->bottom);
    Camera_Load(camera);
}

#define FRAME(mask) (((u64)(u32)(mask) << 32) | (!(gGfxState.frame & 1) ? 0x80070 : 0x80000))
#define ID_33 0x33
#define ID_30 0x30

static __inline__ u16 Part_HasLayer(DrawPart *part) {
    return part->flags & 1;
}

#define COPY_PART(packet)                    \
    {                                        \
        CopyMtx(packet->unk50, node->unk40); \
        CopyMtx(packet->mtx, node->mtx);     \
        CopyVec(packet->unk90, part->unk10); \
        CopyVec(packet->unkA0, part->unk20); \
    }

#ifdef BT2_PC
/* The unit's program does not read these words: the pictures in between find the same part by them. */
#define NAME_PART(packet, mode)                                   \
    if (PC_SETTINGS->namesParts) {                                \
        (packet)->unk190[0] = 0x50325442;                         \
        (packet)->unk190[1] = (s32)chara;                         \
        (packet)->unk190[2] = (s32)view;                          \
        (packet)->unk190[3] = part->id | ((mode) << 16);          \
    }
#else
#define NAME_PART(packet, mode)
#endif

/* `mode` 0: the parts, 1: their second layer, 2: in one colour, for shadows. */
void CharaDraw_DrawParts(DrawChara *chara, DrawView *view, s32 mode, u64 tex0, s32 mask, u8 color) {
    DrawPart *part;
    DrawFiles *files;
    VuMtx toEye;
    VuMtx mtx;
    VuMtx light;

    if (mode == 1) {
        VuVec dir;

        dir[0] = gCamera->view[0][2];
        dir[1] = gCamera->view[1][2];
        dir[2] = gCamera->view[2][2];
        dir[3] = 1.0f;
        Mtx_FromDir(toEye, dir);
        sceVu0InversMatrix(toEye, toEye);
    }
    files = &chara->files;
    files = &chara->files;
    part = chara->files.mesh;
    part = chara->files.mesh;
    while (1) {
        if (part->hasMesh) {
            DrawNode *node = CharaModel_GetNode(chara, part->id);
            s32 isShown = 1;

            if (part->id == 0x76) {
                if (chara->draw.flags.b.bit1 && chara->draw.flags.b.bit28) {
                    isShown = 0;
                }
            }
            if (CharaModel_IsNodeShown(chara, node->id) == 1 && isShown) {
                if (mode == 0) {
                    PartPacket *packet;
                    void *mesh;

                    if (part->id == ID_33) {
                        GsPacket3 reg = (GsPacket3){ GS_HEAD(4), GS_SET64(GS_FRAME_1, FRAME(mask | 0xFF000000)), GS_SET(GS_ALPHA_1, 0x44, 0),
                                           GS_SET(GS_TEST_1, 0x50000, 0) };
                        VifList_Add(&reg, sizeof(reg));
                    }
                    if (part->id == ID_30 && CharaFace_GetMesh(chara) != -1) {
                        mesh = files->unk738[CharaFace_GetMesh(chara)];
                    } else {
                        mesh = part->mesh;
                    }
                    packet = DrawProg_CallChara(mesh);
                    COPY_PART(packet);
                    NAME_PART(packet, 0)
                    sceVu0NormalLightMatrix(packet->light, view->light, gVecZeroPoint, gVecZeroPoint);
                    CopyVec(packet->color, view->color);
                    CopyVec(packet->unk180, gCharaWhite[0]);
                    Mtx24_Get(packet->unkF0);
                    Mtx20_Get(packet->unk130);
                    if (part->id == ID_33) {
                        GsPacket3 reg = (GsPacket3){ GS_HEAD(4), GS_SET64(GS_FRAME_1, FRAME(mask)),
                                           GS_SET(GS_ALPHA_1, 0x64, 0x80), GS_SET(GS_TEST_1, 0x50000, 0) };
                        VifList_Add(&reg, sizeof(reg));
                    }
                } else if (mode == 1) {
                    if (Part_HasLayer(part)) {
                        PartPacket *packet = DrawProg_CallLayer(part);

                        packet->tex0Lo = tex0;
                        packet->tex0Hi = tex0 >> 32;
                        packet->tex0Reg = 7;
                        packet->tex0Pad = 0;
                        COPY_PART(packet);
                        NAME_PART(packet, 1)
                        packet->color[0] = 128.0f;
                        packet->color[1] = 128.0f;
                        packet->color[2] = 128.0f;
                        packet->color[3] = view->layer;
                        packet->unk180[0] = 128.0f;
                        packet->unk180[1] = 128.0f;
                        packet->unk180[2] = 128.0f;
                        packet->unk180[3] = 128.0f;
                        sceVu0CopyMatrix(mtx, node->mtx);
                        mtx[3][0] = 0.0f;
                        mtx[3][1] = 0.0f;
                        mtx[3][2] = 0.0f;
                        sceVu0MulMatrix(light, toEye, mtx);
                        sceVu0CopyMatrix(packet->light, light);
                        packet->light[3][0] = 0.0f;
                        packet->light[3][1] = 0.0f;
                        packet->light[3][2] = 0.0f;
                        Mtx24_Get(packet->unkF0);
                        Mtx20_Get(packet->unk130);
                    }
                } else if (mode == 2) {
                    FlatPacket *packet;

                    if (gBattle->flags & 3) {
                        s32 id = node->id;

                        if (!(id >= 0x31 && id <= 0x33) && id != 0x15 && id != 0x16 && id != 0x17 && id != 0x18
                            && id != 0x19 && id != 0x1A && id != 0x1B && id != 0x1C && id != 0x1D && id != 0x1E
                            && id != 0x23 && id != 0x24 && id != 0x25 && id != 0x26 && id != 0x27 && id != 0x28
                            && id != 0x29 && id != 0x2A && id != 0x2B && id != 0x2C) {
                            packet = DrawProg_CallFlat(part);

                            COPY_PART(packet);
                            packet->color[0] = color;
                            packet->color[1] = color;
                            packet->color[2] = color;
                            packet->color[3] = 128.0f;
                        }
                    } else {
                        packet = DrawProg_CallFlat(part);

                        COPY_PART(packet);
                        packet->color[0] = color;
                        packet->color[1] = color;
                        packet->color[2] = color;
                        packet->color[3] = 128.0f;
                    }
                }
            }
        }
        if (part->isLast) {
            break;
        }
        part = NEXT_DRAW_PART(part);
    }
}

#define SET_LIGHT_EYE()                         \
    {                                           \
        view->light[0] = gCamera->view[0][2];   \
        view->light[1] = gCamera->view[1][2];   \
        view->light[2] = gCamera->view[2][2];   \
        view->light[3] = 1.0f;                  \
    }

#define SET_LIGHT_WORK()                          \
    {                                             \
        view->light[0] = gCharaModels->light[0];  \
        view->light[1] = gCharaModels->light[1];  \
        view->light[2] = gCharaModels->light[2];  \
        view->light[3] = 1.0f;                    \
    }

#define ALPHA_LAYER 0x8000000062
#define ALPHA_SIDE 0x8000000048

/* Sets the direction of the light and how the parts are blended. Returns which bits of the picture stay. */
s32 CharaDraw_SetLight(DrawChara *chara, DrawView *view) {
    s32 mask = 0xFF000000;

    if (chara->draw.flags.b.bit1 && chara->draw.flags.b.bit2) {
        mask = 0;
    }
    if (view->flags.all & DRAW_LIGHT_STAGE) {
        sceVu0CopyVector(view->light, gCharaModels->light);
        CharaReg_SetParts(mask, 0);
        CharaReg_SetPicture(0xFF000000, ALPHA_LAYER);
        CharaReg_SetZbuf(ZBUF, 0);
    } else if (view->flags.all & DRAW_LIGHT_EYE) {
        SET_LIGHT_EYE();
        CharaReg_SetParts(mask, 0);
        CharaReg_SetPicture(0xFF000000, ALPHA_LAYER);
        CharaReg_SetZbuf(ZBUF, 0);
    } else if (view->flags.all & DRAW_LIGHT_COLOR) {
        SET_LIGHT_EYE();
        CharaReg_SetParts(mask, 0);
        CharaReg_SetPicture(0xFF000000, ALPHA_LAYER);
        CharaReg_SetZbuf(ZBUF, 0);
    } else if (view->flags.all & DRAW_LIGHT_SIDE) {
        view->light[0] = -gCamera->view[0][0] - gCamera->view[0][2] * -0.7f;
        view->light[1] = -gCamera->view[1][0] - gCamera->view[1][2] * -0.7f;
        view->light[2] = -gCamera->view[2][0] - gCamera->view[2][2] * -0.7f;
        view->light[3] = 1.0f;
        sceVu0Normalize(view->light, view->light);
        CharaReg_SetParts(mask, 0);
        CharaReg_SetPicture(0xFF000000, ALPHA_SIDE);
        CharaReg_SetZbuf(ZBUF, 0);
    } else if (view->flags.all & DRAW_LIGHT_FADE) {
        VuVec a;
        VuVec b;
        VuMtx mtx;
        f32 rate;
        DrawNode *node;

        CharaDraw_GetFlash(chara, &rate);
        node = CharaModel_GetNode(chara, NODE_CHEST);
        sceVu0InversMatrix(mtx, gCamera->view);
        sceVu0SubVector(a, mtx[3], node->mtx[3]);
        sceVu0Normalize(a, a);
        a[0] = a[0] + gCamera->view[0][0] * 0.7f;
        a[1] = gCamera->view[1][0];
        a[2] = a[2] + gCamera->view[2][0] * 0.7f;
        a[3] = 1.0f;
        sceVu0Normalize(a, a);
        sceVu0ScaleVectorXYZ(a, a, rate);
        b[0] = gCharaModels->light[0] * (1.0f - rate);
        b[1] = gCharaModels->light[1] * (1.0f - rate);
        b[2] = gCharaModels->light[2] * (1.0f - rate);
        b[3] = 1.0f;
        sceVu0AddVector(view->light, a, b);
        sceVu0Normalize(view->light, view->light);
        CharaReg_SetParts(mask, 0);
        CharaReg_SetPicture(0xFF000000, ALPHA_LAYER);
        CharaReg_SetZbuf(ZBUF, 0);
    } else if (view->flags.all & DRAW_LIGHT_100000) {
        SET_LIGHT_WORK();
        mask |= 0xFFFFFF;
        CharaReg_SetParts(mask | 0xFFFFFF, 0);
        CharaReg_SetPicture(0xFFFFFFFF, ALPHA_LAYER);
        CharaReg_SetZbuf(ZBUF, 0);
    } else {
        SET_LIGHT_WORK();
        mask |= 0xFFFFFF;
        CharaReg_SetParts(0xFFFFFF, 1);
        CharaReg_SetPicture(0xFFFFFFFF, ALPHA_LAYER);
        CharaReg_SetZbuf(ZBUF, 1);
    }
    return mask;
}

void CharaDraw_DrawViews(DrawChara *chara, s32 num, u8 isPrepared) {
    s32 i;

    if (isPrepared) {
        CharaDraw_SendTex(chara);
    }
    CharaReg_Begin();
    CharaReg_SetPaint();
    for (i = 0; i < num; i++) {
        DrawView *view = &chara->draw.view[i];
        s32 mask;

        if (view->flags.all & DRAW_2) {
            if (num >= 2) {
                CharaDraw_UseCamera(i);
            }
            CharaDraw_PaintShade(chara, &chara->draw, view, (view->flags.all >> 21) & 1, chara->white);
            CharaReg_Begin();
            CharaReg_SetPaint();
            mask = CharaDraw_SetLight(chara, view);
            DrawProg_BeginChara();
            CharaDraw_SetGlow(chara, view);
            CharaDraw_DrawParts(chara, view, 0, 0, mask, 0);
            CharaDraw_DrawGlow(chara, &chara->draw, view);
        }
    }
}

void CharaDraw_DrawView(DrawChara *chara, s32 idx) {
    CharaDraw *draw = &chara->draw;
    DrawView *view = &chara->draw.view[idx];
    s32 mask;

    if (view->flags.all & DRAW_2) {
        CharaReg_Begin();
        CharaReg_SetPaint();
        CharaDraw_PaintShade(chara, draw, view, (view->flags.all >> 21) & 1, chara->white);
        CharaReg_Begin();
        CharaReg_SetPaint();
        mask = CharaDraw_SetLight(chara, view);
        DrawProg_BeginChara();
        CharaDraw_SetGlow(chara, view);
        CharaDraw_DrawParts(chara, view, 0, 0, mask, 0);
        CharaDraw_DrawGlow(chara, draw, view);
    }
}

/* The second layer of its picture, for example something that shines. */
void CharaDraw_DrawLayer(DrawChara *chara, s32 num) {
    CharaDraw *draw = &chara->draw;
    PartPacket *packet;
    u64 value;
    u64 tex0;
    s32 i;

    if (!(chara->files.data->flags & DRAW_FILE_FOG)) {
        return;
    }
    if (!(draw->flags.b.bit1 && draw->flags.b.bit3)) {
        return;
    }
    if (draw->flags.all & DRAW_LIGHT_200000) {
        return;
    }
    TexFile_SendOne(chara->files.tex, chara->files.data->tex2, draw->vramC, draw->vramD);
    GsReg_FlushTex();
    TexFile_PlaceSome(chara->files.tex, chara->files.data->tex2Idx, chara->files.data->tex2Num, draw->vramA, draw->vramB);
    GsReg_FlushTex();
    value = chara->files.tex->entry[chara->files.data->tex2].tex0;
    value |= (u64)draw->vramD << 37;
    value |= draw->vramC;
    tex0 = value | 0xC00000000;
    packet = DrawProg_BeginLayer();
    Mtx24_Get(packet->unkF0);
    Mtx20_Get(packet->unk130);
    for (i = 0; i < num; i++) {
        DrawView *view;

        if (num >= 2) {
            CharaDraw_UseCamera(i);
        }
        view = &chara->draw.view[i];
        if (view->flags.b.bit1 && view->flags.b.bit3) {
            if (!(view->flags.all & DRAW_LIGHT_100000)) {
                if (!(view->flags.all & DRAW_LIGHT_200000)) {
                    CharaReg_SetLayer(tex0, (s32)view->layer);
                    CharaDraw_DrawParts(chara, view, 1, tex0, 0, 0);
                }
            }
        }
    }
}

void CharaDraw_DrawFighters(u8 isSorted, s32 num) {
    DrawChara *chara;
    CharaDraw *draw;
    DrawView *view;
    s32 i;
    s32 v;

    for (i = 0; i < gCharaModels->charaNum; i++) {
        chara = Fighter_GetModel(i);

        if (chara->draw.viewFlags & DRAW_2) {
            CharaDraw_SendTex(chara);
        }
    }
    if (isSorted) {
        for (v = 0; v < num; v++) {
            if (num >= 2) {
                CharaDraw_UseCamera(v);
            }
            for (i = 0; i < gCharaModels->charaNum; i++) {
                chara = Fighter_GetModel(i);
                draw = &chara->draw;
                view = &draw->view[v];

                if (draw->viewFlags & DRAW_2) {
                    if (!(view->flags.all & DRAW_LIGHT_200000)) {
                        CharaDraw_DrawView(chara, v);
                    }
                }
            }
            for (i = 0; i < gCharaModels->charaNum; i++) {
                chara = Fighter_GetModel(i);
                draw = &chara->draw;
                view = &draw->view[v];

                if (draw->viewFlags & DRAW_2) {
                    if (view->flags.all & DRAW_LIGHT_200000) {
                        CharaDraw_DrawView(chara, v);
                    }
                }
            }
        }
    } else {
        for (i = 0; i < gCharaModels->charaNum; i++) {
            chara = Fighter_GetModel(i);

            if (chara->draw.viewFlags & DRAW_2) {
                CharaDraw_DrawViews(chara, num, 0);
            }
        }
    }
}

void CharaDraw_DrawModels(s32 num) {
    DrawChara *chara;
    CharaDraw *draw;
    s32 i;

    for (i = 0; i < gCharaModels->modelNum; i++) {
        chara = &gCharaModels->model[i];
        draw = &chara->draw;

        if (chara->isUsed && (draw->viewFlags & DRAW_2)) {
            CharaDraw_DrawViews(chara, num, 1);
        }
    }
}

void CharaDraw_DrawFighterLayers(s32 num) {
    s32 i;

    for (i = 0; i < gCharaModels->charaNum; i++) {
        CharaDraw_DrawLayer(Fighter_GetModel(i), num);
    }
}

void CharaDraw_DrawModelLayers(s32 num) {
    DrawChara *chara;
    CharaDraw *draw;
    s32 i;

    for (i = 0; i < gCharaModels->modelNum; i++) {
        chara = &gCharaModels->model[i];
        draw = &chara->draw;

        if (chara->isUsed && (draw->viewFlags & DRAW_2)) {
            CharaDraw_DrawLayer(chara, num);
        }
    }
}

void CharaDraw_EndFrame(void) {
    DrawChara *chara;
    s32 *hit;
    s32 i;

    for (i = 0; i < gCharaModels->charaNum; i++) {
        chara = Fighter_GetModel(i);
        hit = &chara->unkE50;

        if (!(gBattle->flags & BATTLE_FLAG_100)) {
            PoseChara_SwapSphere(chara);
            hit[1] = hit[0];
            hit[0] = 0;
        }
    }
    for (i = 0; i < gCharaModels->modelNum; i++) {
        chara = &gCharaModels->model[i];
        hit = &chara->unkE50;

        chara->draw.viewFlags = 0;
        if (chara->isUsed && !(gBattle->flags & BATTLE_FLAG_100)) {
            PoseChara_SwapSphere(chara);
            hit[1] = hit[0];
            hit[0] = 0;
        }
    }
}

#define SET_LIGHT_KIND(bit) chara->draw.flags.all = (chara->draw.flags.all & ~DRAW_LIGHTS) | (bit)

void CharaDraw_SetLightKind(DrawChara *chara, s32 kind) {
    DrawFiles *files = &chara->files;

    switch (kind) {
        case 5:
            SET_LIGHT_KIND(DRAW_LIGHT_EYE);
            break;
        case 0:
            SET_LIGHT_KIND(DRAW_LIGHT_FADE);
            break;
        case 1:
            SET_LIGHT_KIND(DRAW_LIGHT_SIDE);
            break;
        case 2:
            SET_LIGHT_KIND(DRAW_LIGHT_100000);
            break;
        case 3:
            SET_LIGHT_KIND(DRAW_LIGHT_200000);
            break;
        case 6:
            SET_LIGHT_KIND(DRAW_LIGHT_COLOR);
            break;
        default:
            if (files->data->flags & DRAW_FILE_1000000) {
                SET_LIGHT_KIND(DRAW_LIGHT_EYE);
                break;
            }
        case 4:
            SET_LIGHT_KIND(DRAW_LIGHT_STAGE);
            break;
    }
}

void CharaDraw_Update(void) {
    DrawChara *chara;
    CharaDraw *draw;
    s32 i;

    if ((gBattle->flags & 3) && !Stage_IsUsed()) {
        return;
    }
    for (i = 0; i < gCharaModels->charaNum; i++) {
        chara = Fighter_GetModel(i);
        draw = &chara->draw;

        draw->viewFlags = 0;
        PoseBody_Place(chara, 2);
        CharaFace_Update(chara);
        CharaDraw_FadeWhite(chara);
        CharaDraw_StepFlash(chara);
        CharaDraw_FadeA8(chara);
        if (draw->flags.all & DRAW_10) {
            CharaShadow_Collect(chara);
        }
    }
    for (i = 0; i < gCharaModels->modelNum; i++) {
        chara = &gCharaModels->model[i];
        draw = &chara->draw;

        draw->viewFlags = 0;
        if (chara->isUsed) {
            PoseBody_Place(chara, 2);
            CharaFace_Update(chara);
            CharaDraw_FadeWhite(chara);
            CharaDraw_StepFlash(chara);
            CharaDraw_FadeA8(chara);
            if (draw->flags.all & DRAW_10) {
                CharaShadow_Collect(chara);
            }
        }
    }
}

void CharaDraw_SetViews(s32 view, s32 idx, f32 dist) {
    DrawChara *chara;
    CharaDraw *draw;
    s32 i;

    if ((gBattle->flags & 3) && !Stage_IsUsed()) {
        return;
    }
    gCharaModels->camera[view] = gCamera;
    for (i = 0; i < gCharaModels->charaNum; i++) {
        chara = Fighter_GetModel(i);
        draw = &chara->draw;

        draw->cur = &draw->view[view];
        CharaDraw_SetView(chara, idx, dist);
    }
    for (i = 0; i < gCharaModels->modelNum; i++) {
        chara = &gCharaModels->model[i];
        draw = &chara->draw;

        if (chara->isUsed) {
            draw->cur = &draw->view[view];
            if (chara->unk14 == 1) {
                CharaDraw_SetView(chara, 99, 0.0f);
            } else {
                CharaDraw_SetView(chara, -1, 0.0f);
            }
        }
    }
}

#define FRAME_ADDR (!(gGfxState.frame & 1) ? 0x70 : 0)

/* The alpha of the whole picture becomes 0. */
static __inline__ void ClearAlpha(void) {
    GsReg_SetFrame(FRAME_ADDR, 8, 0xFFFFFF);
    GsReg_SetScissor(0, 0x1FF, 0, 0x1BF);
    GsReg_SetZbuf(ZBUF, 1);
    GsReg_FillRect(0x700, 0x720, 0x200, 0x1C0, 1, 0x3F80000000000000);
    GsReg_SetZbuf(ZBUF, 0);
    GsReg_SetFrame(FRAME_ADDR, 8, 0);
}

#define DrawFlatShadow(chara, view) {                                       \
    VuMtx mtx;                                                              \
    FlatHead *head = DrawProg_BeginFlat(0);                                      \
    VuVec plane = { 0.0f, -1.0f, 0.0f, 0.0f };                              \
                                                                            \
    Mtx_MakePlaneShadow(mtx, plane, gCharaModels->light, -0.01f);                 \
    Mtx24_Get(head->unkC0);                                             \
    sceVu0MulMatrix(head->unkC0, head->unkC0, mtx);                         \
    Mtx20_Get(head->unk100);                                            \
    sceVu0MulMatrix(head->unk100, head->unk100, mtx);                       \
    CharaDraw_DrawParts(chara, view, 2, 0, 0, 0);                           \
}

void CharaDraw_Draw(s32 isSplit) {
    s32 isReady;
    DrawChara *chara;
    CharaDraw *draw;
    DrawView *view;
    s32 num;
    s32 isMany;
    s32 flags;
    s32 i;
    s32 v;

    if ((gBattle->flags & 3) && !Stage_IsUsed()) {
        ClearAlpha();
        PostFx_DrawModels();
        CharaDraw_EndFrame();
        return;
    }
    num = !isSplit ? 1 : 2;
    isMany = num < 2;
    isMany = !isMany;
    flags = 0;
    for (v = 0; v < num; v++) {
        for (i = 0; i < gCharaModels->charaNum; i++) {
            chara = Fighter_GetModel(i);
            view = &chara->draw.view[v];
            draw = &chara->draw;

            draw->viewFlags |= view->flags.all;
            flags |= view->flags.all;
        }
        for (i = 0; i < gCharaModels->modelNum; i++) {
            chara = &gCharaModels->model[i];
            view = &chara->draw.view[v];
            draw = &chara->draw;

            if (chara->isUsed) {
                draw->viewFlags |= view->flags.all;
                flags |= view->flags.all;
            }
        }
    }
    if (!(flags & DRAW_2)) {
        ClearAlpha();
        PostFx_DrawModels();
        CharaDraw_EndFrame();
        return;
    }
    ClearAlpha();
    CharaReg_Begin();
    TexFile_SendOne(gCharaModels->tex, 0, CLUT_BLOCK, -1);
    CharaReg_SetPaint();
    CharaDraw_DrawModels(num);
    CharaDraw_DrawFighters((flags >> 21) & 1, num);
    CharaReg_SetPaint();
    PostFx_DrawModels();
    if (flags & DRAW_8) {
        CharaReg_BeginLayer();
        GsReg_SetZbuf(ZBUF, 1);
        CharaDraw_DrawModelLayers(num);
        CharaDraw_DrawFighterLayers(num);
        GsReg_SetZbuf(ZBUF, 0);
    }
    if ((flags & (DRAW_2 | DRAW_10)) == (DRAW_2 | DRAW_10) && !(gBattle->flags & BATTLE_FLAG_2000) && !Stage_HasFlag10()) {
        if ((flags & DRAW_20000000) || Stage_HasFlag11()) {
            CharaReg_Begin();
            ClearAlpha();
            CharaReg_BeginShadow();
            for (i = 0; i < gCharaModels->charaNum; i++) {
                chara = Fighter_GetModel(i);

                for (v = 0; v < num; v++) {
                    view = &chara->draw.view[v];

                    if (view->flags.b.bit1 && view->flags.b.bit4) {
                        if (isMany) {
                            CharaDraw_UseCamera(v);
                        }
                        if (view->flags.b.bit1 && view->flags.b.bit4) {
                            DrawFlatShadow(chara, view);
                        }
                    }
                }
            }
            for (i = 0; i < gCharaModels->modelNum; i++) {
                chara = &gCharaModels->model[i];
                view = &chara->draw.view[0];

                if (chara->isUsed && view->flags.b.bit1 && view->flags.b.bit4) {
                    if (isMany) {
                        CharaDraw_UseCamera(0);
                    }
                    if (view->flags.b.bit1 && view->flags.b.bit4) {
                        DrawFlatShadow(chara, view);
                    }
                }
            }
        } else {
            CharaShadow_Stub();
            ClearAlpha();
            for (i = 0; i < gCharaModels->charaNum; i++) {
                chara = Fighter_GetModel(i);
                isReady = 0;

                for (v = 0; v < num; v++) {
                    if (isMany) {
                        CharaDraw_UseCamera(v);
                    }
                    view = &chara->draw.view[v];
                    if (view->flags.b.bit1 && view->flags.b.bit4) {
                        if (!isReady) {
                            CharaShadow_Paint(chara, gCharaModels->camera[v]);
                            isReady = 1;
                        }
                        CharaShadow_Draw(chara, gCharaModels->camera[v]);
                    }
                }
            }
            for (i = 0; i < gCharaModels->modelNum; i++) {
                chara = &gCharaModels->model[i];
                draw = &chara->draw;

                if (chara->isUsed && (draw->viewFlags & DRAW_2)) {
                    isReady = 0;

                    for (v = 0; v < num; v++) {
                        if (isMany) {
                            CharaDraw_UseCamera(v);
                        }
                        view = &chara->draw.view[v];
                        if (view->flags.b.bit1 && view->flags.b.bit4) {
                            if (!isReady) {
                                CharaShadow_Paint(chara, gCharaModels->camera[v]);
                                isReady = 1;
                            }
                            CharaShadow_Draw(chara, gCharaModels->camera[v]);
                        }
                    }
                }
            }
            CharaShadow_EndFrame();
            }
        }
    CharaReg_Begin();
    CharaDraw_EndFrame();
}

/* Nothing calls it. */
void CharaDraw_StartWhite(DrawChara *chara) {
    chara->white = 0.2f;
}

void CharaDraw_FadeWhite(DrawChara *chara) {
    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        chara->white -= 0.033333333f;
        if (chara->white < 0.0f) {
            chara->white = 0.0f;
        }
    }
}

s32 CharaDraw_StepFlash(DrawChara *chara) {
    f32 *flash = &chara->flash;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return 0;
    }
    if (chara->draw.flags.all & DRAW_LIGHT_FADE) {
        *flash += 0.1f;
        if (*flash > 1.0f) {
            *flash = 1.0f;
        }
    } else {
        *flash -= 0.1f;
        if (*flash < 0.0f) {
            *flash = 0.0f;
        }
    }
    return 0;
}

s32 CharaDraw_GetFlash(DrawChara *chara, f32 *rate) {
    s32 isOn = 0;

    if (chara->flash != 0.0f) {
        *rate = chara->flash;
        isOn = 1;
    }
    return isOn;
}

void CharaDraw_SetRatioA8(DrawChara *chara, s32 value, s32 max) {
    if (value != max) {
        chara->draw.unkA8 = (f32)value / (f32)max;
    }
}

void CharaDraw_SetA8(DrawChara *chara, f32 value) {
    chara->draw.unkA8 = value;
}

void CharaDraw_FadeA8(DrawChara *chara) {
    CharaDraw *draw = &chara->draw;

    draw->unkA8 -= 0.04f;
    if (draw->unkA8 < 0.0f) {
        draw->unkA8 = 0.0f;
    }
}
