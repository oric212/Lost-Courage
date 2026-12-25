#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_draw.h"
#include "gfx/gfx_reg.h"
#include "gfx/stage.h"
#include "sys/file.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/*
 * Shadows of the models on the stage: the model is drawn in one colour from the light into a picture of 256 x 256
 * points, which then lies on the triangles of the stage under it.
 */

#define SHADOW_PACKET_TRIS 0x120 /* the memory of a packet is for so many */
#define SHADOW_MAX_TRIS 0x90
#define SHADOW_BATCH 18 /* triangles that the vector unit takes at once */

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
    GS_REG(r3);
    GS_REG(r4);
    GS_REG(r5);
    GS_REG(r6);
    GS_REG(r7);
    GS_REG(r8);
    GS_REG(r9);
} GsPacket10;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(r0);
    GS_REG(r1);
    GS_REG(r2);
    GS_REG(r3);
    GS_REG(r4);
    GS_REG(r5);
    GS_REG(r6);
    GS_REG(r7);
    GS_REG(r8);
    GS_REG(r9);
    GS_REG(r10);
} GsPacket11;

/* What a vector unit's program gets for a part in one colour. */
typedef struct {
    s32 head[4];
    u8 unk10[0xB0];
    VuMtx unkC0;
    VuMtx unk100;
} FlatHead;

CharaShadowWork *gCharaShadow = NULL;

s32 Stage_HasFlag10Or11(void);
void ColBox_Set(ColBox *box, f32 *center, f32 *half);
void ColBox_GetCenter(ColBox *box, f32 *out);
void ColBox_GetHalf(ColBox *box, f32 *out);
void Mtx_MakePlaneShadow(VuMtx out, f32 *plane, f32 *light, f32 dist);
void CharaDraw_DrawParts(DrawChara *chara, DrawView *view, s32 mode, u64 tex0, s32 mask, u8 color);
DrawNode *CharaModel_GetNode(DrawChara *chara, s32 id);
void StgShadow_Collect(s32 zone, CharaShadowBox *shadow);
void Cur_SetUnit(void); /* the current matrix becomes the unit matrix */
void Cur_MoveTurn(f32 *pos, f32 *angle);
void Cur_Store(VuMtx out); /* stores it */
FlatHead *DrawProg_BeginFlat(u8 kind);
void DrawProg_CallShadow(u32 *packet);
void DrawProg_BeginShadow(Camera *camera, VuMtx mtx, f32 *color);
void func_00312A50(VuMtx out, f32 *pos, f32 *dir, f32 *up); /* sceVu0CameraMatrix (guess) */
void func_00312C28(VuMtx out, f32 screen, f32 aspectX, f32 aspectY, f32 centerX, f32 centerY, f32 minZ, f32 maxZ,
                   f32 near, f32 far); /* sceVu0ViewScreenMatrix (guess) */

#define SEND(reg, value)  \
    {                     \
        pkt[0] = (value); \
        pkt[1] = (reg);   \
        pkt += 2;         \
    }

#ifdef NON_MATCHING
/* 1 of 143 instructions differs: the left edge's step is a 64-bit addition here, a 32-bit one in the game. */
void CharaShadow_DrawFrame(void) {
    u64 *pkt = (u64 *)VifList_Begin();
    u64 *tag;
    s32 i;

    SEND(0xE, 0x100000000000000C);
    SEND(0x40, 0xFF000000FF0000);
    SEND(0x4C, 0x40150);
    SEND(0x4E, 0x1310000E0);
    SEND(0x18, 0x780000007800);
    SEND(0x08, 5);
    SEND(0x46, 1);
    SEND(0x4A, 0);
    SEND(0x14, 0x60);
    SEND(0x47, 0x30000);
    SEND(0x42, 0x8000000064);
    SEND(0x00, 6);
    SEND(0x01, 0x3F80000000000000);
    tag = pkt;
    pkt += 2;
    for (i = 0; i < 8; i++) {
        pkt[0] = ((u64)(0x780 + i * 32) << 4) | 0x78000000;
        pkt[1] = (u64)(0x7A00 + i * 0x200) | 0x88000000;
        pkt += 2;
    }
    tag[0] = 0x2400000000000008;
    tag[1] = 0x55;
    SEND(0xE, 0x1000000000008004);
    SEND(0x40, 0xFE000100FE0001);
    SEND(0x01, 0x3F80000080808080);
    SEND(0x1A, 0);
    SEND(0x1B, 0x48);
    VifList_End(pkt);
}
#else
void CharaShadow_DrawFrame(void);
INCLUDE_ASM("asm/nonmatchings/battle/chara_shadow", CharaShadow_DrawFrame);
#endif

void CharaShadow_BeginDraw(void) {
    GsPacket10 packet;

    packet = (GsPacket10){
        GS_HEAD(11),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0),
        GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 1),
        GS_SET(GS_ALPHA_1, 0xA1, 0x80),
        GS_SET(GS_TEST_1, 0x5400F, 0),
        GS_SET(GS_TEX1_1, 0, 0),
        GS_SET(GS_FBA_1, 1, 0),
        GS_SET(GS_CLAMP_1, 5, 0),
        GS_SET(GS_COLCLAMP, 1, 0),
        GS_SET(0x3B, 0x8080, 0x80),
        GS_SET(GS_TEX0_1, 0x20112A00, 6),
    };
    VifList_Add(&packet, sizeof(packet));
}

void CharaShadow_BeginPicture(void) {
    GsPacket11 packet;

    packet = (GsPacket11){
        GS_HEAD(12),
        GS_SET(GS_FRAME_1, GS_FRAME_DRAW, 0),
        GS_SET(GS_ZBUF_1, GS_ZBUF_DRAW, 0),
        GS_SET(GS_ALPHA_1, 0x44, 0),
        GS_SET(GS_TEST_1, 0x50000, 0),
        GS_SET(GS_TEX1_1, 0x60, 0),
        GS_SET(GS_FBA_1, 0, 0),
        GS_SET(GS_CLAMP_1, 0, 0),
        GS_SET(GS_COLCLAMP, 1, 0),
        GS_SET(0x01, 0x80808080, 0x3F800000),
        GS_SET(GS_PRMODECONT, 1, 0),
        GS_SET(GS_XYOFFSET_1, GS_X(0), GS_Y(0)),
    };
    VifList_Add(&packet, sizeof(packet));
}

/* Counts 36 words for a triangle; CharaShadow_MakePacket writes 48. */
s32 CharaShadow_GetSize(s32 num) {
    s32 i = 0;
    s32 size = 8;
    s32 j;
    s32 rest;

    do {
        size += 14;
        j = 0;
        do {
            size += 36;
            i++;
            j++;
        } while (i < num && j < SHADOW_BATCH);
        size++;
    } while (i < num);
    rest = size % 4;
    if (rest != 0) {
        s32 k;

        for (k = 0; k < 4 - rest; k++) {
            size++;
        }
    }
    return size + 4;
}

/* How much a ball of the size `radius` at `pos`, seen from `eye`, is enlarged to fill `size` (guess). */
f32 CharaShadow_GetZoom(f32 *eye, f32 *pos, f32 radius, f32 size) {
    VuVec dir;
    f32 dist;
    f32 ratio;

    sceVu0SubVector(dir, eye, pos);
    dist = sqrtf(sceVu0InnerProduct(dir, dir));
    ratio = radius / dist;
    return dist * sqrtf(1.0f - ratio * ratio) * size / (radius + radius);
}

void CharaShadow_SetSize(DrawChara *chara, CharaShadow *shadow) {
    DrawPlace *place = &chara->place;

    if (chara->unkFAC <= 23.0f) {
        shadow->height = 18.0f;
        shadow->alpha = 0.055f;
    } else if (chara->unkFAC <= 50.0f) {
        shadow->height = 24.399901f;
        shadow->alpha = 0.042f;
    } else if (chara->unkFAC <= 70.0f) {
        shadow->height = 50.0f;
        shadow->alpha = 0.021f;
    } else {
        shadow->height = 85.0f;
        shadow->alpha = 0.012f;
    }
    sceVu0CopyVector(gCharaShadow->light, place->unk20);
}

void CharaShadow_SetView(DrawChara *chara, CharaShadow *shadow) {
    VuMtx mtx;

    shadow->eye[0] = gCharaShadow->light[0];
    shadow->eye[1] = gCharaShadow->light[1] + 1000.0f;
    shadow->eye[2] = gCharaShadow->light[2];
    shadow->eye[3] = 1.0f;
    sceVu0UnitMatrix(mtx);
    mtx[1][1] = -1.0f;
    {
        VuVec angle = { -1.5707963f, -1.5707963f, 0.0f, 1.0f };

        Cur_SetUnit();
        Cur_MoveTurn(D_00344BE0, angle);
        Cur_Store(mtx);
    }
    mtx[3][0] = shadow->eye[0];
    mtx[3][1] = shadow->eye[1];
    mtx[3][2] = shadow->eye[2];
    sceVu0InversMatrix(shadow->view, mtx);
}

void CharaShadow_SetProj(DrawChara *chara, CharaShadow *shadow) {
    VuVec side;
    VuVec dir;
    VuMtx proj;
    VuMtx look;
    VuVec up = { 0.0f, 0.0f, 1.0f, 0.0f };

    sceVu0SubVector(dir, gCharaShadow->light, shadow->eye);
    sceVu0Normalize(dir, dir);
    sceVu0OuterProduct(side, dir, up);
    sceVu0Normalize(side, side);
    func_00312C28(proj, CharaShadow_GetZoom(gCharaShadow->light, shadow->eye, shadow->height, 254.0f), 1.0f, 1.0f, 2048.0f,
                  2048.0f, 1.0f, 16777216.0f, 1.0f, 16777216.0f);
    func_00312A50(look, shadow->eye, dir, side);
    sceVu0MulMatrix(shadow->proj, proj, look);
}

void CharaShadow_DrawChara(DrawChara *chara, CharaShadow *shadow) {
    VuMtx mtx;
    VuVec plane = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec light = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuMtx inverse;
    FlatHead *head = DrawProg_BeginFlat(1);

    sceVu0InversMatrix(inverse, CharaModel_GetNode(chara, 0)->mtx);
    sceVu0MulMatrix(head->unkC0, inverse, shadow->proj);
    plane[3] = gCharaShadow->light[1];
    if (shadow->isSplit) {
        Mtx_MakePlaneShadow(mtx, plane, light, -0.01f);
    } else {
        Mtx_MakePlaneShadow(mtx, plane, gCharaModels->light, -0.01f);
    }
    sceVu0CopyMatrix(head->unkC0, shadow->proj);
    sceVu0MulMatrix(head->unkC0, head->unkC0, mtx);
    sceVu0CopyMatrix(head->unk100, head->unkC0);
    CharaDraw_DrawParts(chara, &chara->draw.view[0], 2, 0, 0, 0xA0);
}

s32 CharaShadow_MakePacket(u32 *packet, s32 num, ColTri *tri) {
    u32 *p = packet;
    s32 i = 0;
    s32 j;
    s32 k;
    s32 rest;

    p[0] = 0x60000000;
    p[1] = 0;
    p[2] = 0x6C018000;
    p[3] = 0x8000;
    p[4] = 0x302EC000;
    p[5] = 0x412;
    p[6] = 0;
    p[7] = 0x17000000;
    p += 8;
    do {
        u32 *tag;
        f32 *f;

        *p++ = 0x6C038000;
        *p++ = 0x8001;
        *p++ = 0x10000000;
        *p++ = 6;
        *p++ = 0;
        *p++ = 0;
        *p++ = 0;
        *p++ = 0;
        *p++ = 0;
        tag = p;
        *p++ = 0;
        *p++ = 0x302E4000;
        *p++ = 0x412;
        *p++ = 0;
        *p++ = 0;
        f = (f32 *)p;
        j = 0;
        do {
            for (k = 0; k < 3; k++) {
                *f++ = tri[i].vert[k][0] + tri[i].normal[0] * 0.02f;
                *f++ = tri[i].vert[k][1] + tri[i].normal[1] * 0.02f;
                *f++ = tri[i].vert[k][2] + tri[i].normal[2] * 0.02f;
                p = (u32 *)f;
                if (k < 2 && j != 0) {
                    *p++ = 1;
                } else {
                    *p++ = 0;
                }
                f = (f32 *)p;
                *f++ = tri[i].normal[0];
                *f++ = tri[i].normal[1];
                *f++ = tri[i].normal[2];
                *f++ = 1.0f;
                *f++ = tri[i].vert[0][3];
                *f++ = tri[i].vert[0][3];
                *f++ = tri[i].vert[0][3];
                *f++ = 128.0f;
                *f++ = 0.0f;
                *f++ = 0.0f;
                *f++ = 1.0f;
                *f++ = 0.0f;
            }
            i++;
            j++;
        } while (i < num && j < SHADOW_BATCH);
        p = (u32 *)f;
        tag[0] = 0x8000 | (j * 3);
        tag[4] = 0x6C008003 | ((j * 3) << 18);
        *p++ = 0x17000000;
    } while (i < num);
    rest = (p - packet) % 4;
    if (rest != 0) {
        s32 n;

        for (n = 0; n < 4 - rest; n++) {
            *p++ = 0;
        }
    }
    *p++ = 0x70000000;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0;
    packet[0] = 0x60000000 + ((p - packet) / 4 - 2);
    return 1;
}

/* 26 up to a height of 20, 0 from 50 on. Nothing calls it. */
f32 CharaShadow_GetFar(f32 height) {
    f32 far = 26.0f;

    if (height > 50.0f) {
        return 0.0f;
    }
    if (height > 20.0f) {
        return far - (height - 20.0f) / 30.0f * far;
    }
    return far;
}

void CharaShadow_Collect(DrawChara *chara) {
    CharaShadowBox *shadow = &chara->shadow;
    CharaShadow *out = shadow->out;
    DrawPlace *place = &chara->place;
    VuVec center;
    VuVec half;

    if (out == NULL) {
        return;
    }
    if (!Stage_IsUsed()) {
        return;
    }
    if (Stage_HasFlag10Or11() == 1) {
        return;
    }
    out->num = 0;
    out->unk18 = 0;
    shadow->box = chara->box;
    shadow->area = chara->box;
    ColBox_GetCenter(&shadow->area, center);
    ColBox_GetHalf(&shadow->area, half);
    if (gBattle->flags & 2) {
        out->isSplit = 1;
        half[0] *= 1.1f;
        half[2] *= 1.1f;
    } else if (chara->unkFAC > 50.0f) {
        out->isSplit = 1;
        half[0] *= 1.1f;
        half[2] *= 1.1f;
    } else {
        out->isSplit = 0;
        half[0] *= 2.3f;
        half[2] *= 2.3f;
    }
    ColBox_Set(&shadow->area, center, half);
    half[1] = (half[1] * 2.0f + 50.0f) * 0.5f;
    center[1] = shadow->area.min[1] + half[1];
    ColBox_Set(&shadow->area, center, half);
    StgShadow_Collect(place->zone, shadow);
}

void CharaShadow_Init(void) {
    s32 size;
    s32 i;

    gCharaShadow = Mem_Alloc(sizeof(CharaShadowWork));
    memset(gCharaShadow, 0, sizeof(CharaShadowWork));
    size = CharaShadow_GetSize(SHADOW_PACKET_TRIS) * 4;
    for (i = 0; i < SHADOW_NUM; i++) {
        gCharaShadow->shadow[i].packet[0] = Mem_Alloc(size);
        gCharaShadow->shadow[i].packet[1] = Mem_Alloc(size);
        memset(gCharaShadow->shadow[i].packet[0], 0, size);
        memset(gCharaShadow->shadow[i].packet[1], 0, size);
    }
}

CharaShadow *CharaShadow_Alloc(void) {
    s32 i;

    for (i = 0; i < SHADOW_NUM; i++) {
        if (!gCharaShadow->shadow[i].isUsed) {
            gCharaShadow->shadow[i].isUsed = 1;
            return &gCharaShadow->shadow[i];
        }
    }
    return NULL;
}

void CharaShadow_Term(void) {
    s32 i;

    for (i = 0; i < SHADOW_NUM; i++) {
        Mem_Free(gCharaShadow->shadow[i].packet[0]);
        Mem_Free(gCharaShadow->shadow[i].packet[1]);
    }
    Mem_Free(gCharaShadow);
    gCharaShadow = NULL;
}

void CharaShadow_Stub(void) {
    if (!Stage_IsUsed()) {
        return;
    }
}

/* Draws the model as the light sees it. */
void CharaShadow_Paint(DrawChara *chara, Camera *camera) {
    CharaShadow *shadow = chara->shadow.out;

    if (!Stage_IsUsed()) {
        return;
    }
    if (Stage_HasFlag10Or11() == 1) {
        return;
    }
    if (shadow == NULL) {
        return;
    }
    if (shadow->num == 0) {
        return;
    }
    CharaShadow_BeginPicture();
    CharaShadow_SetSize(chara, shadow);
    CharaShadow_SetView(chara, shadow);
    CharaShadow_SetProj(chara, shadow);
    CharaShadow_DrawFrame();
    CharaShadow_DrawChara(chara, shadow);
}

/* Draws the triangles of the stage with that picture. */
void CharaShadow_Draw(DrawChara *chara, Camera *camera) {
    CharaShadow *shadow = chara->shadow.out;

    if (!Stage_IsUsed()) {
        return;
    }
    if (Stage_HasFlag10Or11() == 1) {
        return;
    }
    if (shadow == NULL) {
        return;
    }
    if (shadow->num == 0) {
        return;
    }
    GsReg_SetScissor(camera->left, camera->right, camera->top, camera->bottom);
    CharaShadow_BeginPicture();
    if (shadow->num >= SHADOW_MAX_TRIS) {
        shadow->num = SHADOW_MAX_TRIS - 1;
    }
    CharaShadow_MakePacket(shadow->packet[gCharaShadow->buffer], shadow->num, shadow->tri);
    CharaShadow_BeginDraw();
    DrawProg_BeginShadow(camera, shadow->view, &shadow->alpha);
    DrawProg_CallShadow(shadow->packet[gCharaShadow->buffer]);
    GsReg_FlushTex();
}

void CharaShadow_EndFrame(void) {
    if (!Stage_IsUsed()) {
        return;
    }
    if (Stage_HasFlag10Or11() == 1) {
        return;
    }
    GsReg_SetScissor(0, 0x1FF, 0, 0x1BF);
    CharaShadow_BeginPicture();
    gCharaShadow->buffer ^= 1;
}
