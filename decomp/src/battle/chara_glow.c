#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_draw.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/*
 * What the drawing of the models needs: a glow over some triangles that the first processor turns itself (guess), the
 * matrices of a direction and of a shadow on a plane, and the pictures of the model.
 */

#define CLUT_BLOCK 0x3D40
#define GS_BITBLTBUF 0x50

/* A point of the glow. */
typedef struct {
    VuVec pos; /* w: how much it belongs to its part and not to the one above */
    VuVec normal; /* w is the number of the part */
    VuVec st;
    s32 xyz[4];   /* 0x30: on the screen; the last one: GLOW_CLIPPED */
    u8 unk40[0x10];
    VuVec stOut;  /* 0x50 */
    VuVec stGlow; /* 0x60: from the normal */
} GlowPoint; /* 0x70 */

#define GLOW_CLIPPED 0x8000

typedef s32 GlowColor[4] __attribute__((aligned(16)));

typedef struct {
    s32 point[4];
    u64 tex0;
    u64 tex0Glow;
} GlowTri; /* 0x20 */

typedef struct {
    s32 pointNum;
    s32 triNum;
    s32 points; /* places in the file of the model, in bytes */
    s32 tris;
} GlowFile;

#define GLOW_OFFSET(data) (*(s32 *)(data)->unk8)

/* What Glow_SetPoint works with. */
typedef struct {
    VuMtx turn[2]; /* the light for a part and the one above */
    VuMtx light;   /* 0x80 */
    VuVec unkC0;   /* w: a half */
} GlowWork;        /* 0xD0 */

/* DrawTexEntry, with what the graphics chip gets. */
typedef struct {
    u8 unk0[8];
    s32 size;
    s32 clutSize;
    u8 unk10[8];
    u32 format; /* 0x18: width and format for BITBLTBUF */
    u32 clutFormat;
    s32 block; /* 0x20: place in the memory of the graphics chip */
    s32 clutBlock;
    u8 unk28[0x10];
    u8 *pixels; /* 0x38 */
    u8 *clut;
} TexPicture; /* 0x40 */

typedef struct {
    u32 num;
    s32 unk4[3];
    TexPicture *entry;
} TexSet;

typedef struct {
    u32 bit0 : 16;
    u32 bit16 : 1;
    u32 bit17 : 1;
    u32 bit18 : 14;
} __attribute__((aligned(16))) DrawLightBits; /* the flags of a CharaDraw */

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(bitbltbuf);
} TexPacket;

extern VuVec D_00344C40; /* 0, -1, 0, 1 */

DrawPart *CharaModel_FindPart(DrawChara *chara, s32 id);
DrawNode *CharaModel_GetNode(DrawChara *chara, s32 id);
s32 CharaFace_GetPic(DrawChara *chara);
void TexFile_SendOne(DrawTex *tex, s32 idx, s32 block, s32 clutBlock);
void TexFile_PlaceSome(DrawTex *tex, s32 first, s32 num, s32 block, s32 clutBlock);

/* Places a point between two parts and puts it on the screen, with a second place in the picture from its normal. */
void Glow_SetPoint(GlowPoint *point, GlowWork *work, VuMtx *mtx, VuVec *center) {
    __asm__ volatile(
        ".set noreorder\n"
        "lui $2, 0x4580\n"
        "dsll $2, $2, 16\n"
        "ori $2, $2, 0x4580\n"
        "dsll $2, $2, 16\n"
        "qmtc2.ni $2, $vf19\n"
        "ori $2, $0, 0x8000\n"
        "ctc2.ni $2, $vi1\n"
        "addiu $9, $0, 0x0\n"
        "lqc2 $vf1, 0x0(%2)\n"
        "lqc2 $vf2, 0x10(%2)\n"
        "lqc2 $vf3, 0x20(%2)\n"
        "lqc2 $vf4, 0x30(%2)\n"
        "lqc2 $vf5, 0x40(%2)\n"
        "lqc2 $vf6, 0x50(%2)\n"
        "lqc2 $vf7, 0x60(%2)\n"
        "lqc2 $vf8, 0x70(%2)\n"
        "lqc2 $vf9, 0x80(%1)\n"
        "lqc2 $vf10, 0x90(%1)\n"
        "lqc2 $vf11, 0xA0(%1)\n"
        "lqc2 $vf12, 0xB0(%1)\n"
        "vmulax.xyzw $ACC, $vf9, $vf1x\n"
        "vmadday.xyzw $ACC, $vf10, $vf1y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf1z\n"
        "vmaddw.xyzw $vf13, $vf12, $vf1w\n"
        "vmulax.xyzw $ACC, $vf9, $vf2x\n"
        "vmadday.xyzw $ACC, $vf10, $vf2y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf2z\n"
        "vmaddw.xyzw $vf14, $vf12, $vf2w\n"
        "vmulax.xyzw $ACC, $vf9, $vf3x\n"
        "vmadday.xyzw $ACC, $vf10, $vf3y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf3z\n"
        "vmaddw.xyzw $vf15, $vf12, $vf3w\n"
        "sqc2 $vf13, 0x0(%1)\n"
        "sqc2 $vf14, 0x10(%1)\n"
        "sqc2 $vf15, 0x20(%1)\n"
        "sqc2 $vf12, 0x30(%1)\n"
        "vmulax.xyzw $ACC, $vf9, $vf5x\n"
        "vmadday.xyzw $ACC, $vf10, $vf5y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf5z\n"
        "vmaddw.xyzw $vf13, $vf12, $vf5w\n"
        "vmulax.xyzw $ACC, $vf9, $vf6x\n"
        "vmadday.xyzw $ACC, $vf10, $vf6y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf6z\n"
        "vmaddw.xyzw $vf14, $vf12, $vf6w\n"
        "vmulax.xyzw $ACC, $vf9, $vf7x\n"
        "vmadday.xyzw $ACC, $vf10, $vf7y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf7z\n"
        "vmaddw.xyzw $vf15, $vf12, $vf7w\n"
        "sqc2 $vf13, 0x40(%1)\n"
        "sqc2 $vf14, 0x50(%1)\n"
        "sqc2 $vf15, 0x60(%1)\n"
        "sqc2 $vf12, 0x70(%1)\n"
        "lqc2 $vf13, 0x10(%0)\n"
        "lqc2 $vf16, 0x0(%0)\n"
        "lqc2 $vf9, 0x0(%1)\n"
        "lqc2 $vf10, 0x10(%1)\n"
        "lqc2 $vf11, 0x20(%1)\n"
        "lqc2 $vf12, 0x30(%1)\n"
        "vmulax.xyzw $ACC, $vf9, $vf13x\n"
        "vmadday.xyzw $ACC, $vf10, $vf13y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf13z\n"
        "vmaddw.xyzw $vf14, $vf12, $vf0w\n"
        "lqc2 $vf9, 0x40(%1)\n"
        "lqc2 $vf10, 0x50(%1)\n"
        "lqc2 $vf11, 0x60(%1)\n"
        "lqc2 $vf12, 0x70(%1)\n"
        "vmulax.xyzw $ACC, $vf9, $vf13x\n"
        "vmadday.xyzw $ACC, $vf10, $vf13y\n"
        "vmaddaz.xyzw $ACC, $vf11, $vf13z\n"
        "vmaddw.xyzw $vf15, $vf12, $vf0w\n"
        "vsub.xyzw $vf14, $vf14, $vf15\n"
        "vmulw.xyzw $vf14, $vf14, $vf16w\n"
        "vadd.xyz $vf14, $vf15, $vf14\n"
        "lqc2 $vf13, 0xC0(%1)\n"
        "vmulw.xyz $vf14, $vf14, $vf13w\n"
        "vaddw.xyz $vf14, $vf14, $vf13w\n"
        "vadd.x $vf15, $vf0, $vf14\n"
        "vadd.y $vf15, $vf0, $vf0\n"
        "vaddw.z $vf15, $vf0, $vf0w\n"
        "lqc2 $vf9, 0x0(%3)\n"
        "lqc2 $vf10, 0x10(%3)\n"
        "vsub.xyzw $vf11, $vf16, $vf9\n"
        "vsub.xyzw $vf12, $vf16, $vf10\n"
        "vmulax.xyzw $ACC, $vf1, $vf11x\n"
        "vmadday.xyzw $ACC, $vf2, $vf11y\n"
        "vmaddaz.xyzw $ACC, $vf3, $vf11z\n"
        "vmaddw.xyzw $vf13, $vf4, $vf0w\n"
        "vmulax.xyzw $ACC, $vf5, $vf12x\n"
        "vmadday.xyzw $ACC, $vf6, $vf12y\n"
        "vmaddaz.xyzw $ACC, $vf7, $vf12z\n"
        "vmaddw.xyzw $vf14, $vf8, $vf0w\n"
        "vsub.xyzw $vf9, $vf13, $vf14\n"
        "vmulw.xyzw $vf9, $vf9, $vf16w\n"
        "vadd.xyzw $vf9, $vf14, $vf9\n"
        "vmulax.xyzw $ACC, $vf24, $vf9x\n"
        "vmadday.xyzw $ACC, $vf25, $vf9y\n"
        "vmaddaz.xyzw $ACC, $vf26, $vf9z\n"
        "vmaddw.xyzw $vf9, $vf27, $vf9w\n"
        "vdiv $Q, $vf0w, $vf9w\n"
        "vwaitq\n"
        "vmulq.xyz $vf9, $vf9, $Q\n"
        "vftoi4.xyzw $vf10, $vf9\n"
        "vnop\n"
        "vnop\n"
        "ctc2.ni $0, $vi16\n"
        "vsub.xyw $vf0, $vf9, $vf0\n"
        "vsub.xy $vf0, $vf19, $vf9\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "sll $9, $9, 1\n"
        "andi $9, $9, 0x6\n"
        "cfc2.ni $2, $vi16\n"
        "andi $2, $2, 0xC0\n"
        "beqz $2, 1f\n"
        "nop\n"
        "ori $9, $9, 0x1\n"
        "1:\n"
        "beqz $9, 2f\n"
        "nop\n"
        "vmfir.w $vf10, $vi1\n"
        "2:\n"
        "lqc2 $vf11, 0x20(%0)\n"
        "vmulq.xyz $vf12, $vf11, $Q\n"
        "vmulq.xyz $vf14, $vf15, $Q\n"
        ".set reorder\n"
        "sqc2 $vf12, 0x50(%0)\n"
        "sqc2 $vf14, 0x60(%0)\n"
        "sqc2 $vf10, 0x30(%0)\n"
        :
        : "r"(point), "r"(work), "r"(mtx), "r"(center)
        : "$2", "$9", "memory");
}

/* A matrix whose third line is the direction. */
void Mtx_FromDir(VuMtx out, f32 *dir) {
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec right;

    sceVu0OuterProduct(right, dir, up);
    sceVu0Normalize(right, right);
    sceVu0OuterProduct(up, right, dir);
    sceVu0Normalize(up, up);
    sceVu0UnitMatrix(out);
    out[0][0] = right[0];
    out[1][0] = up[0];
    out[2][0] = dir[0];
    out[0][1] = right[1];
    out[1][1] = up[1];
    out[2][1] = dir[1];
    out[0][2] = right[2];
    out[1][2] = up[2];
    out[2][2] = dir[2];
}

/* Throws points along the light, which comes half from above, on a plane. */
void Mtx_MakePlaneShadow(VuMtx out, f32 *plane, f32 *light, f32 offset) {
    VuVec dir;
    f32 a, b, c, d;
    f32 x, y, z;
    f32 ax, by, cz;

    sceVu0CopyVector(dir, light);
    sceVu0AddVector(dir, dir, D_00344C40);
    sceVu0ScaleVectorXYZ(dir, dir, 0.5f);
    x = -dir[0];
    y = -dir[1];
    z = -dir[2];
    ax = plane[0] * x;
    by = plane[1] * y;
    cz = plane[2] * z;
    a = -plane[0];
    b = -plane[1];
    c = -plane[2];
    d = -(plane[3] + offset);
    out[0][0] = by + cz;
    out[0][1] = a * y;
    out[0][2] = a * z;
    out[0][3] = 0.0f;
    out[1][0] = b * x;
    out[1][1] = ax + cz;
    out[1][2] = b * z;
    out[1][3] = 0.0f;
    out[2][0] = c * x;
    out[2][1] = c * y;
    out[2][2] = ax + by;
    out[2][3] = 0.0f;
    out[3][0] = d * x;
    out[3][1] = d * y;
    out[3][2] = d * z;
    out[3][3] = ax + by + cz;
}

void CharaDraw_SetGlow(DrawChara *chara, DrawView *view) {
    DrawFile *data = chara->files.data;
    GlowWork work;

    if (GLOW_OFFSET(data) != 0) {
        GlowFile *file = (GlowFile *)((u8 *)data + GLOW_OFFSET(data));
        GlowPoint *points = (GlowPoint *)((u8 *)data + file->points);
        GlowPoint *point;
        s32 i;

        sceVu0NormalLightMatrix(work.light, view->light, gVecZeroPoint, gVecZeroPoint);
        work.unkC0[3] = 0.5f;
        for (i = 0; i < file->pointNum; i++) {
            DrawPart *part;
            DrawNode *node;

            point = &points[i];
            part = CharaModel_FindPart(chara, *(s32 *)&point->normal[3]);
            node = CharaModel_GetNode(chara, *(s32 *)&point->normal[3]);

            Glow_SetPoint(point, &work, &node->mtx, &part->unk10);
        }
    }
}

#define COPY_Q(out, in) (*(u128 *)(out) = *(u128 *)(in))

#define GLOW_REGS 0x412 /* ST, RGBAQ, XYZF2 */
#define GLOW_DMA 0x1000000000000002
#define GS_TEX0 6
#define GS_TEX0_2 7
#define GS_TEXFLUSH 0x3F
#define TEX0_ALPHA 0x400000000 /* the picture's alpha counts too */

/* The glow in its colour, then the light on it. */
void CharaDraw_DrawGlow(DrawChara *chara, CharaDraw *draw, DrawView *view) {
    GlowColor color = { 128, 128, 128, 128 };
    DrawFile *data = chara->files.data;

    if (GLOW_OFFSET(data) != 0) {
        GlowFile *file = (GlowFile *)((u8 *)data + GLOW_OFFSET(data));
        GlowTri *tris = (GlowTri *)((u8 *)data + file->tris);
        GlowPoint *points = (GlowPoint *)((u8 *)data + file->points);
        u64 tex0 = tris->tex0;
        u64 tex0Glow = tris->tex0Glow;
        u64 newTex0;
        u64 newGlow;
        s32 block = (s32)(tex0 & 0x3FFF) + draw->vramA;
        s32 clut = (s32)((tex0 >> 37) & 0x3FFF) + draw->vramB;
        s32 blockGlow = (s32)(tex0Glow & 0x3FFF) + CLUT_BLOCK;
        s32 clutGlow = (s32)((tex0Glow >> 37) & 0x3FFF) + draw->vramE;
        u64 *p;
        s32 i;

        newTex0 = (tex0 & ~0x3FFF) | block;
        newTex0 = (newTex0 & 0xFFF8001FFFFFFFFF) | ((u64)clut << 37);
        newGlow = (tex0Glow & ~0x3FFF) | blockGlow;
        newGlow = (newGlow & 0xFFF8001FFFFFFFFF) | ((u64)clutGlow << 37);
        p = VifList_Begin();
        for (i = 0; i < 2; i++) {
            u64 *head;
            s32 num;
            s32 j;

            if (i == 0) {
                color[0] = view->color[0];
                color[1] = view->color[1];
                color[2] = view->color[2];
                p[0] = GLOW_DMA;
                p[1] = 0xE;
                p += 2;
                p[0] = 0;
                p[1] = GS_TEXFLUSH;
                p += 2;
                p[0] = newTex0 | TEX0_ALPHA;
                p[1] = GS_TEX0;
                p += 2;
                head = p;
                p += 2;
                for (j = 0, num = 0; j < file->triNum; j++) {
                    if (!(points[tris[j].point[0]].xyz[3] & GLOW_CLIPPED) && !(points[tris[j].point[1]].xyz[3] & GLOW_CLIPPED) &&
                        !(points[tris[j].point[2]].xyz[3] & GLOW_CLIPPED)) {
                        num++;
                        COPY_Q(p, points[tris[j].point[0]].stOut);
                        p += 2;
                        COPY_Q(p, color);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[0]].xyz);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[1]].stOut);
                        p += 2;
                        COPY_Q(p, color);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[1]].xyz);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[2]].stOut);
                        p += 2;
                        COPY_Q(p, color);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[2]].xyz);
                        p += 2;
                    }
                }
                head[0] = (num * 3) | 0x8000 | ((u64)0xC0B7 << 46);
                head[1] = GLOW_REGS;
            } else if (i == 1) {
                p[0] = GLOW_DMA;
                p[1] = 0xE;
                p += 2;
                p[0] = 0;
                p[1] = GS_TEXFLUSH;
                p += 2;
                p[0] = newGlow | TEX0_ALPHA;
                p[1] = GS_TEX0_2;
                p += 2;
                head = p;
                p += 2;
                for (j = 0, num = 0; j < file->triNum; j++) {
                    if (!(points[tris[j].point[0]].xyz[3] & GLOW_CLIPPED) && !(points[tris[j].point[1]].xyz[3] & GLOW_CLIPPED) &&
                        !(points[tris[j].point[2]].xyz[3] & GLOW_CLIPPED)) {
                        num++;
                        COPY_Q(p, points[tris[j].point[0]].stGlow);
                        p += 2;
                        COPY_Q(p, color);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[0]].xyz);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[1]].stGlow);
                        p += 2;
                        COPY_Q(p, color);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[1]].xyz);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[2]].stGlow);
                        p += 2;
                        COPY_Q(p, color);
                        p += 2;
                        COPY_Q(p, points[tris[j].point[2]].xyz);
                        p += 2;
                    }
                }
                head[0] = (num * 3) | 0x8000 | ((u64)0xC4B7 << 46);
                head[1] = GLOW_REGS;
            }
        }
        VifList_End(p);
    }
}

#define SEND_TEX(packet, dest, form, data, bytes)          \
    {                                                      \
        u64 bitbltbuf = (u64)(dest) << 32;                 \
                                                           \
        packet.bitbltbufLo = bitbltbuf;                    \
        bitbltbuf |= (u64)(form) << 48;                    \
        packet.bitbltbufHi = bitbltbuf >> 32;              \
        VifList_Add(&packet, sizeof(TexPacket));           \
        VifList_AddRef(data, bytes);                       \
    }

/* Sends the pictures that have a second palette, the mouth as it is now, and the palettes for the light. */
void CharaDraw_SendTex(DrawChara *chara) {
    CharaDraw *draw = &chara->draw;
    TexPacket packet = {
        GS_HEAD_VIF0(2, 0),
        GS_SET(GS_BITBLTBUF, 0, 0),
    };
    TexSet *tex;
    TexSet *mouths;
    s32 num;
    s32 first;
    s32 i;
    s32 j;
    s32 block;
    s32 clut;
    s32 clutA;
    s32 clutB;
    s32 pic;

    if (draw->flags.b.bit1 && draw->flags.b.bit28 && chara->files.texB != NULL) {
        tex = (TexSet *)chara->files.texB;
    } else {
        tex = (TexSet *)chara->files.tex;
    }
    mouths = (TexSet *)chara->files.texC;
    first = chara->files.data->texFirst;
    num = chara->files.data->texNum;
    for (i = 0; i < tex->num; i++) {
        if (i >= first && i < first + num && i != chara->files.data->unk8[0x1A]) {
            block = tex->entry[i].block + draw->vramA;
            clut = tex->entry[i].clutBlock + draw->vramB;
            clutA = clut + 0x40;
            clutB = clut + 0x80;
            SEND_TEX(packet, block, tex->entry[i].format, tex->entry[i].pixels, tex->entry[i].size);
            SEND_TEX(packet, clutA, tex->entry[i].clutFormat, tex->entry[i].clut, tex->entry[i].clutSize);
            SEND_TEX(packet, clutB, tex->entry[i + num].clutFormat, tex->entry[i + num].clut, tex->entry[i + num].clutSize);
        } else if (i >= first && i < first + num && i == chara->files.data->unk8[0x1A]) {
            block = tex->entry[i].block + draw->vramA;
            clut = tex->entry[i].clutBlock + draw->vramB;
            clutA = clut + 0x40;
            clutB = clut + 0x80;
            pic = CharaFace_GetPic(chara);
            if (pic != -1 && chara->files.texC != NULL) {
                SEND_TEX(packet, block, mouths->entry[pic].format, mouths->entry[pic].pixels, mouths->entry[pic].size);
                SEND_TEX(packet, clutA, mouths->entry[pic].clutFormat, mouths->entry[pic].clut, mouths->entry[pic].clutSize);
                SEND_TEX(packet, clutB, tex->entry[i + num].clutFormat, tex->entry[i + num].clut, tex->entry[i + num].clutSize);
            } else {
                SEND_TEX(packet, block, tex->entry[i].format, tex->entry[i].pixels, tex->entry[i].size);
                SEND_TEX(packet, clutA, tex->entry[i].clutFormat, tex->entry[i].clut, tex->entry[i].clutSize);
                SEND_TEX(packet, clutB, tex->entry[i + num].clutFormat, tex->entry[i + num].clut, tex->entry[i + num].clutSize);
            }
        }
    }
    if (((DrawLightBits *)&chara->draw.flags)->bit16 || ((DrawLightBits *)&chara->draw.flags)->bit17) {
        for (j = 0; j < chara->files.data->unk27; j++) {
            TexFile_PlaceSome(chara->files.tex, chara->files.data->unk26, chara->files.data->unk27, draw->vramE, -1);
        }
    } else if (chara->draw.flags.all & DRAW_LIGHT_SIDE) {
        for (j = 0; j < chara->files.data->unk27; j++) {
            TexFile_SendOne(gCharaModels->tex, 1, draw->vramE + j * 4, -1);
        }
    } else if (chara->draw.flags.all & DRAW_LIGHT_FADE) {
        for (j = 0; j < chara->files.data->unk27; j++) {
            TexFile_PlaceSome(chara->files.tex, chara->files.data->unk26, chara->files.data->unk27, draw->vramE, -1);
        }
    } else if (chara->draw.flags.all & DRAW_LIGHT_COLOR) {
        for (j = 0; j < chara->files.data->unk27; j++) {
            TexFile_PlaceSome(chara->files.tex, chara->files.data->unk26, chara->files.data->unk27, draw->vramE, -1);
        }
    }
}
