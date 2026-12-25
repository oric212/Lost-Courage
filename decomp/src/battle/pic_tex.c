#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "battle/pic_anim.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * What the animated pictures (pic_anim.c) need: a list of the pictures that are sent to the graphics chip, the end of
 * parts that stretch, and quads cut off at the edges of the view.
 */

#define PIC_TEX_MAX 128
#define PIC_NO_CLUT 0xFF
#define PIC_FRONT_Z 0xFFFFFF
#define PIC_ALPHA_ADD 0x48
#define PIC_ALPHA_SUB 0x42
#define PIC_ALPHA_OVER 0x49 /* guess */
#define GS_REG_ALPHA 0x42

/* PicKeys.flags */
#define PIC_STRETCHES 0x1
#define PIC_STRETCHED 0x2

typedef struct {
    PicPlayer *player; /* one of the two */
    PicAnim *anim;
    TexSet *tex;
} PicTexUse; /* 0xC */

typedef struct {
    PicTexUse use[PIC_TEX_MAX];
    s32 num; /* 0x600 */
} PicTexList; /* 0x604 */

f32 func_0030D3C0(f32 x); /* floorf */

void PicTexList_Init(void);
void PicTexList_Term(void);
void PicTexList_Clear(void);
void PicTexList_Add(PicPlayer *player, PicAnim *anim, TexSet *tex);
void PicTex_Send(PicPart *part, TexSet *tex);
void PicTexList_Send(void);
s32 PicAnim_StretchPart(PicAnim *anim, PicPart *part);
void PicPart_Stretch(PicPart *part, s32 from, s32 to, f32 angle, f32 *color, f32 *size);
f32 PicAnim_GetLastEnd(PicAnim *anim);
void Pic_Sort(f32 *value, s32 first, s32 last);
s32 Pic_FindPivot(f32 *value, s32 first, s32 last);
s32 Pic_Split(f32 *value, s32 first, s32 last, f32 pivot);
void Pic_CopyVec3(f32 *out, f32 *in);
void PicAnim_Nothing(PicAnim *anim);
void PicPoly_Draw(PolyVtx *poly, VuMtx mtx, u64 tex0, s32 layer, s32 z, u8 isFront);
void PicPoly_DrawCur(ClipVtx *poly, u64 tex0, s32 layer, s32 z, u8 isFront);
void Pic_DrawQuad(VuVec *pos, f32 *stA, f32 *stB, u8 r, u8 g, u8 b, u8 a, s32 layer, s32 unused, u64 tex0, s32 z,
                  u8 isFront);
void PicTex_GetSize(f32 *out, TexEntry *tex, u8 idx);

f32 gPicTexSize[] = { 0.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 128.0f, 256.0f, 512.0f, 1024.0f };

PicTexList *gPicTexList = NULL;

void PicTexList_Init(void) {
    gPicTexList = EftHeap_Alloc(EftHeap_GetCur(), sizeof(PicTexList));
    memset(gPicTexList, 0, sizeof(PicTexList));
}

void PicTexList_Term(void) {
    EftHeap_Free(EftHeap_GetCur(), gPicTexList);
    gPicTexList = NULL;
}

void PicTexList_Clear(void) {
    gPicTexList->num = 0;
}

void PicTexList_Add(PicPlayer *player, PicAnim *anim, TexSet *tex) {
    if (player != NULL || anim != NULL) {
        PicTexUse *use = &gPicTexList->use[gPicTexList->num];

        use->player = player;
        use->anim = anim;
        use->tex = tex;
        gPicTexList->num++;
    }
}

/* Sends the pictures of all parts, each once, some with another palette of the same file. */
void PicTex_Send(PicPart *part, TexSet *tex) {
    u8 clut[TEX_SET_MAX] = { 0 };
    s32 send = 0;
    s32 needsOwn = 0;
    s32 i;

    for (i = 0; i < sizeof(clut); i++) {
        clut[i] = PIC_NO_CLUT;
    }
    for (i = 0; i < part->num; i++) {
        s32 bit = 1 << part[i].keys.tex;

        if (!(tex->isSent & bit)) {
            send |= bit;
        }
        tex->isSent |= bit;
        if (part[i].keys.hasClut) {
            clut[part[i].keys.tex] = part[i].keys.clut;
        }
    }
    for (i = 0; i < part->num; i++) {
        if (!part[i].keys.hasClut && clut[part[i].keys.tex] != PIC_NO_CLUT) {
            needsOwn |= 1 << part[i].keys.tex;
        }
    }
    for (i = 0; i < sizeof(clut); i++) {
        s32 bit = 1 << i;

        if (send & bit) {
            if (clut[i] == PIC_NO_CLUT) {
                tex->entry[i].tex0 = func_001F3830(&tex->entry[i], 1, 0);
            } else {
                u64 tex0 = func_001F3918(&tex->entry[i], 1, 0);

                tex0 |= func_001F39D8(&tex->entry[i + clut[i]]) << 37;
                tex->entry[i + clut[i]].tex0 = tex0;
                if (needsOwn & bit) {
                    tex->entry[i].tex0 = func_001F3830(&tex->entry[i], 1, 0);
                }
            }
        }
    }
}

void PicTexList_Send(void) {
    s32 i;
    TexSet *tex;

    for (i = 0; i < gPicTexList->num; i++) {
        tex = gPicTexList->use[i].tex;
        tex->isSent = 0;
    }
    for (i = 0; i < gPicTexList->num; i++) {
        PicTexUse *use = &gPicTexList->use[i];
        PicPlayer *player = use->player;
        PicAnim *anim = use->anim;

        tex = use->tex;
        if (player == NULL && anim == NULL) {
            continue;
        }
        if (player != NULL) {
            if (player->isOn) {
                PicTex_Send(player->clip.part, tex);
            }
        } else {
            if (anim->isOn) {
                PicTex_Send(anim->part, tex);
            }
        }
    }
}

/* A part that stretches gets its last times when it ends for the first time. 0: it is over. */
s32 PicAnim_StretchPart(PicAnim *anim, PicPart *part) {
    VuVec size;
    VuVec color;
    s32 flags;
    s32 isStretched;

    if (anim == NULL) {
        return 0;
    }
    flags = part->keys.flags;
    isStretched = flags & PIC_STRETCHED;
    flags &= PIC_STRETCHES;
    if (!flags) {
        return 0;
    }
    if (isStretched) {
        return 0;
    }
    {
        f32 to = part->keys.end;
        f32 now = anim->time;
        f32 angle = part->keys.angle[2];

        size[0] = part->keys.size[2][0];
        size[1] = part->keys.size[2][1];
        size[2] = part->keys.size[2][2];
        size[3] = part->keys.size[2][3];
        color[0] = part->keys.color[2][0];
        color[1] = part->keys.color[2][1];
        color[2] = part->keys.color[2][2];
        color[3] = 0.0f;
        PicPart_Stretch(part, now, (s32)to + part->stretch, angle, color, size);
    }
    anim->end = PicAnim_GetLastEnd(anim);
    part->keys.flags |= PIC_STRETCHED;
    return 1;
}

/* From how it looks now to `color`. */
void PicPart_Stretch(PicPart *part, s32 from, s32 to, f32 angle, f32 *color, f32 *size) {
    PicKeys *keys = &part->keys;

    keys->start = from;
    keys->middle = func_0030D3C0((to + from) * 0.5f);
    keys->end = to;
    keys->spanA = keys->middle - keys->start;
    keys->spanB = keys->end - keys->middle;
    COPY_VEC(keys->colorFrom, part->state.color)
    COPY_VEC(keys->color[0], part->state.color)
    COPY_VEC(keys->color[2], color)
    if (keys->spanA > 0.0f) {
        VuVec sum;

        sceVu0AddVector(sum, part->keys.color[2], part->keys.color[0]);
        sceVu0ScaleVector(part->keys.color[1], sum, 0.5f);
    } else {
        COPY_VEC(keys->color[1], part->state.color)
    }
    sceVu0SubVector(keys->colorStepA, keys->color[1], keys->color[0]);
    sceVu0SubVector(keys->colorStepB, keys->color[2], keys->color[1]);
    if (keys->spanA < 1.0f) {
        keys->spanA = 1.0f;
    }
    if (keys->spanB < 1.0f) {
        keys->spanB = 1.0f;
    }
    sceVu0DivVector(keys->colorStepA, keys->colorStepA, keys->spanA);
    sceVu0DivVector(keys->colorStepB, keys->colorStepB, keys->spanB);
    sceVu0ScaleVector(keys->colorStepA, keys->colorStepA, 1.0f);
    sceVu0ScaleVector(keys->colorStepB, keys->colorStepB, 1.0f);
    {
        f32 x = keys->sizeStepB[0];
        f32 y = keys->sizeStepB[1];
        f32 z = keys->sizeStepB[2];
        f32 w = keys->sizeStepB[3];

        keys->sizeStepA[0] = x;
        keys->sizeStepA[1] = y;
        keys->sizeStepA[2] = z;
        keys->sizeStepA[3] = w;
    }
    keys->angleStepA = keys->angleStepB;
}

/* When the last part ends. */
f32 PicAnim_GetLastEnd(PicAnim *anim) {
    f32 end[PIC_PART_MAX];
    PicPart *part;
    s32 i;

    if (anim == NULL) {
        return 0.0f;
    }
    part = anim->part;
    for (i = 0; i < anim->num; i++, part++) {
        end[i] = part->keys.end;
    }
    Pic_Sort(end, 0, anim->num - 1);
    return end[anim->num - 1];
}

/* Quicksort. */
void Pic_Sort(f32 *value, s32 first, s32 last) {
    s32 pivot;
    s32 mid;

    if (first == last) {
        return;
    }
    pivot = Pic_FindPivot(value, first, last);
    if (pivot != -1) {
        mid = Pic_Split(value, first, last, value[pivot]);
        Pic_Sort(value, first, mid - 1);
        Pic_Sort(value, mid, last);
    }
}

/* The larger one of the first two different values; -1: all are the same. */
s32 Pic_FindPivot(f32 *value, s32 first, s32 last) {
    s32 i = first + 1;

    while (i <= last && value[first] == value[i]) {
        i++;
    }
    if (i > last) {
        return -1;
    }
    if (value[first] >= value[i]) {
        return first;
    }
    return i;
}

/* Smaller values to the front; returns where the others begin. */
s32 Pic_Split(f32 *value, s32 first, s32 last, f32 pivot) {
    s32 left = first;
    s32 right = last;
    f32 temp;

    while (left <= right) {
        while (left <= last && value[left] < pivot) {
            left++;
        }
        while (right >= first && value[right] >= pivot) {
            right--;
        }
        if (left > right) {
            break;
        }
        temp = value[left];
        value[left] = value[right];
        value[right] = temp;
        left++;
        right--;
    }
    return left;
}

void Pic_CopyVec3(f32 *out, f32 *in) {
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[2];
}

void PicAnim_Nothing(PicAnim *anim) {
}

#define SET_COLOR_Q(n, color, stq) \
    tri->vtx[n].r = (color)[0]; \
    tri->vtx[n].g = (color)[1]; \
    tri->vtx[n].b = (color)[2]; \
    tri->vtx[n].a = (color)[3]; \
    tri->vtx[n].q = (stq)[2];

#define SET_POS(n, pos) \
    tri->vtx[n].x = (pos)[0]; \
    tri->vtx[n].y = (pos)[1]; \
    tri->vtx[n].z = (pos)[2]; \
    tri->vtx[n].f = 0xFF;

#define SET_ST(n, stq) \
    tri->vtx[n].s = (stq)[0]; \
    tri->vtx[n].t = (stq)[1];

/* `layer` 2 and 3: layer 1 with another way to blend. */
#define DRAW_FAN(colorOf) \
    for (i = 2; i < num; i++) { \
        s32 isOther; \
        PacketReg *reg; \
        PacketTri *tri; \
\
        if (screen[0][2] > ORDER_Z_MAX) { \
            screen[0][2] = ORDER_Z_MAX; \
        } \
        if (screen[i - 1][2] > ORDER_Z_MAX) { \
            screen[i - 1][2] = ORDER_Z_MAX; \
        } \
        if (screen[i][2] > ORDER_Z_MAX) { \
            screen[i][2] = ORDER_Z_MAX; \
        } \
        if (isFront) { \
            screen[0][2] = PIC_FRONT_Z; \
            screen[i - 1][2] = PIC_FRONT_Z; \
            screen[i][2] = PIC_FRONT_Z; \
        } \
        switch (layer) { \
        case 2: \
            layer = 1; \
            isOther = 1; \
            ADD_REG(reg, PIC_ALPHA_SUB, GS_REG_ALPHA, z, 1) \
            break; \
        case 3: \
            layer = 1; \
            isOther = 1; \
            ADD_REG(reg, PIC_ALPHA_OVER, GS_REG_ALPHA, z, 1) \
            break; \
        default: \
            isOther = 0; \
            break; \
        } \
        tri = (PacketTri *)gPacketCur; \
        gPacketCur += sizeof(PacketTri); \
        tri->prim = 0x1B | POLY_ALPHA_BLEND; \
        tri->tag = PACKET_TAG(7); \
        tri->gifTag = PACKET_GIF_TRI; \
        tri->gifRegs = PACKET_TRI_REGS; \
        SET_COLOR_Q(0, colorOf(0), stq[0]) \
        SET_COLOR_Q(1, colorOf(i - 1), stq[i - 1]) \
        SET_COLOR_Q(2, colorOf(i), stq[i]) \
        SET_POS(0, screen[0]) \
        SET_POS(1, screen[i - 1]) \
        SET_POS(2, screen[i]) \
        SET_ST(0, stq[0]) \
        SET_ST(1, stq[i - 1]) \
        SET_ST(2, stq[i]) \
        tri->tex0 = tex0; \
        Packet_Add(tri, z, layer); \
        if (isOther) { \
            ADD_REG(reg, PIC_ALPHA_ADD, GS_REG_ALPHA, z, 1) \
            layer = oldLayer; \
        } \
    }

#define COLOR_OF_POLY(n) poly->color[n]
#define COLOR_OF_CLIP(n) poly[n].color

void PicPoly_Draw(PolyVtx *poly, VuMtx mtx, u64 tex0, s32 layer, s32 z, u8 isFront) {
    IVec4 screen[POLY_MAX];
    VuVec pos[POLY_MAX];
    VuVec color[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec stq[POLY_MAX];
    s32 oldLayer = layer;
    VuVec *plane;
    s32 num;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = PolyVtx_ClipPlaneSce(plane[i], num, poly);
    }
    if (num == 0) {
        return;
    }
    for (i = 0; i < num; i++) {
        sceVu0CopyVector(pos[i], poly->pos[i]);
        sceVu0CopyVector(color[i], poly->color[i]);
        sceVu0CopyVector(st[i], poly->st[i]);
        pos[i][3] = 1.0f;
        st[i][2] = 1.0f;
        st[i][3] = 0.0f;
    }
    PolyVtx_Project(screen, mtx, pos, num, stq, st);
    DRAW_FAN(COLOR_OF_POLY)
}

/* With the current matrix. */
void PicPoly_DrawCur(ClipVtx *poly, u64 tex0, s32 layer, s32 z, u8 isFront) {
    IVec4 screen[POLY_MAX];
    VuVec stq[POLY_MAX];
    s32 oldLayer = layer;
    VuVec *plane;
    s32 num;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur(screen, stq, poly, num);
    DRAW_FAN(COLOR_OF_CLIP)
}

/* `stA`, `stB`: the texture coordinates of two corners each. */
void Pic_DrawQuad(VuVec *pos, f32 *stA, f32 *stB, u8 r, u8 g, u8 b, u8 a, s32 layer, s32 unused, u64 tex0, s32 z,
                  u8 isFront) {
    ClipVtx poly[POLY_MAX] = { { { 0.0f } } };
    VuVec st[4];
    VuVec color[4];

    Vec4_Set(st[0], stA[0], stA[1], 1.0f, 1.0f);
    Vec4_Set(st[1], stA[2], stA[3], 1.0f, 1.0f);
    Vec4_Set(st[2], stB[0], stB[1], 1.0f, 1.0f);
    Vec4_Set(st[3], stB[2], stB[3], 1.0f, 1.0f);
    Vec4_Set(color[0], r, g, b, a);
    Vec4_Copy(color[1], color[0]);
    Vec4_Copy(color[2], color[0]);
    Vec4_Copy(color[3], color[0]);
    ClipVtx_SetArray(poly, pos, st, color, 3);
    PicPoly_DrawCur(poly, tex0, layer, z, isFront);
    ClipVtx_SetArray(poly, pos + 1, st + 1, color + 1, 3);
    PicPoly_DrawCur(poly, tex0, layer, z, isFront);
}

/* The width and height of a picture. */
void PicTex_GetSize(f32 *out, TexEntry *tex, u8 idx) {
    u64 mask = 0xF;

    tex += idx;
    out[0] = gPicTexSize[(s32)((tex->tex0 >> 26) & mask)];
    out[1] = gPicTexSize[(s32)((tex->tex0 >> 30) & mask)];
    out[2] = 0.0f;
    out[3] = 1.0f;
}
