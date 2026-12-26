#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "gfx/warp_ring.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/mtx_stack.h"

/* Rings of pressure: the picture is copied at half its size, and each ring shows the copy, pushed a little inwards. */

#define RING_PI 3.1415927f
#define RAND_RANGE 2147483647.0f
#define SCREEN_LEFT 1792.0f /* the screen's place in the graphics chip's coordinates */
#define SCREEN_TOP 1824.0f

typedef struct {
    WarpRing *ring;
    f32 dir[WARP_RING_POINTS][2]; /* 0x4 */
    s32 parts;                    /* 0xA4: 1: whole screen, 2: left half, 4: right half */
    s32 num[2];                   /* 0xA8: rings in each half */
} WarpRingWork; /* 0xB0 */

void func_00312EC0(IVec4 *out, VuMtx mtx, VuVec *in, s32 num, s32 mode); /* sceVu0RotTransPersN (guess) */
void func_00312720(f32 *out, s32 *in); /* sceVu0ITOF4Vector (guess) */
f32 sinf(f32 angle);
f32 cosf(f32 angle);

WarpRingWork *gWarpRing = NULL;

WarpRing *WarpRing_FindFree(void) {
    WarpRing *ring = NULL;
    s32 i;

    for (i = 0; i < WARP_RING_MAX; i++) {
        if (gWarpRing->ring[i].flags == 0) {
            ring = &gWarpRing->ring[i];
            break;
        }
    }
    return ring;
}

/* 1 if a place on the screen is inside of an area. */
s32 WarpRing_IsInside(f32 *pos, s32 kind) {
    switch (kind) {
        case 0:
            if (pos[2] <= 0.0f) {
                return 0;
            }
            if (pos[0] >= 2304.0f) {
                return 0;
            }
            if (pos[0] <= 1792.0f) {
                return 0;
            }
            if (pos[1] >= 2272.0f) {
                return 0;
            }
            if (pos[1] <= 1824.0f) {
                return 0;
            }
            break;
        case 1:
            if (pos[2] <= 0.0f) {
                return 0;
            }
            if (pos[0] >= 2368.0f) {
                return 0;
            }
            if (pos[0] <= 1728.0f) {
                return 0;
            }
            if (pos[1] >= 2328.0f) {
                return 0;
            }
            if (pos[1] <= 1768.0f) {
                return 0;
            }
            break;
        case 2:
            if (pos[2] <= 0.0f) {
                return 0;
            }
            if (pos[0] >= 4095.0f) {
                return 0;
            }
            if (pos[0] <= 0.0f) {
                return 0;
            }
            if (pos[1] >= 4095.0f) {
                return 0;
            }
            if (pos[1] <= 0.0f) {
                return 0;
            }
            break;
        default:
            if (pos[2] <= 0.0f) {
                return 0;
            }
            if (pos[0] >= 4095.0f) {
                return 0;
            }
            if (pos[0] <= 0.0f) {
                return 0;
            }
            if (pos[1] >= 4095.0f) {
                return 0;
            }
            if (pos[1] <= 0.0f) {
                return 0;
            }
            break;
    }
    return 1;
}

#define TEX_POINT(line, dist)                                                                            \
    ring->shape.tex[line][i][0] = ring->texPos[0] + gWarpRing->dir[i][0] * (dist) * 0.5f;                \
    ring->shape.tex[line][i][1] = ring->texPos[1] + gWarpRing->dir[i][1] * (dist) * 0.5f;                \
    if (ring->shape.tex[line][i][0] < 0.0f) {                                                            \
        ring->shape.tex[line][i][0] = 0.0f;                                                              \
    }                                                                                                    \
    if (ring->shape.tex[line][i][1] < 0.0f) {                                                            \
        ring->shape.tex[line][i][1] = 0.0f;                                                              \
    }

void WarpRing_UpdateShape(WarpRing *ring) {
    s32 i;
    f32 inner;
    f32 mid;
    f32 outer;

    ring->shape.time -= 1.0f;
    if (ring->shape.time <= 0.0f || (ring->shape.radius += ring->shape.speed) > 600.0f) {
        ring->flags = 0;
        if (ring->side == 0) {
            gWarpRing->num[0]--;
        } else {
            gWarpRing->num[1]--;
        }
        return;
    }
    for (i = 0; i < WARP_RING_POINTS; i++) {
        inner = ring->shape.radius;
        mid = inner + ring->shape.width * 0.5f;
        outer = inner + ring->shape.width;
        TEX_POINT(0, inner);
        TEX_POINT(1, mid);
        TEX_POINT(2, outer);
        mid = inner + ring->shape.width * ring->shape.noise[i];
        ring->shape.pos[0][i][0] = ring->center[0] + gWarpRing->dir[i][0] * inner;
        ring->shape.pos[0][i][1] = ring->center[1] + gWarpRing->dir[i][1] * inner;
        ring->shape.pos[1][i][0] = ring->center[0] + gWarpRing->dir[i][0] * mid;
        ring->shape.pos[1][i][1] = ring->center[1] + gWarpRing->dir[i][1] * mid;
        ring->shape.pos[2][i][0] = ring->center[0] + gWarpRing->dir[i][0] * outer;
        ring->shape.pos[2][i][1] = ring->center[1] + gWarpRing->dir[i][1] * outer;
    }
    ring->shape.speed += ring->shape.accel;
    ring->shape.width += ring->shape.widthStep;
    if (ring->shape.time <= 6.0f) {
        ring->shape.alpha += ring->shape.alphaStep;
        if (ring->shape.alpha < 0.0f) {
            ring->shape.alpha = 0.0f;
        }
    }
}

/* Copies the picture, or one half of it, at half its size to block 0x2A00. */
void WarpRing_CopyScreen(u8 isSplit, s32 side) {
    s32 block;
    s32 texW;
    s32 w;
    s32 texH = 448;
    s32 h = 224;
    s32 strip;
    s32 num;
    s32 step;
    s32 i;
    u64 *pkt;

    if (isSplit) {
        texW = 256;
        w = 128;
        if (side == 0) {
            block = !(gGfxState.frame & 1) ? 0xE00 : 0;
        } else {
            block = !(gGfxState.frame & 1) ? 0xE80 : 0x80;
        }
    } else {
        block = !(gGfxState.frame & 1) ? 0xE00 : 0;
        texW = 512;
        w = 256;
    }
    pkt = VifList_Begin();
    strip = 32;
    PUT(0x1000000000000008, PKT_AD);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_FBA_1);
    PUT(0x60, GS_TEX1_1);
    PUT((u64)block | 0x24020000 | 0x240000000, GS_TEX0_1);
    PUT(0x40150, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(((u64)(w - 1) << 16) | ((u64)(h - 1) << 48), GS_SCISSOR_1);
    PUT(((u64)(texW - 1) << 14) | ((u64)(texH - 1) << 34) | 0xA, GS_CLAMP_1);
    PUT(0x1000000000000002, PKT_AD);
    PUT(0x116, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    num = texW / strip;
    step = w / num;
    PUT((u64)(num | 0x8000) | 0x4400000000000000, PKT_UV_XYZ2);
    for (i = 0; i < num; i++) {
        pkt[0] = (i * strip) << 4;
        pkt[1] = (u64)(((i * step) << 4) + 0x7000) | 0x72000000;
        pkt += 2;
        pkt[0] = (u64)(((i + 1) * strip) << 4) | 0x1C000000;
        pkt[1] = (u64)((((i + 1) * step) << 4) + 0x7000) | 0x80000000;
        pkt += 2;
    }
    VifList_End(pkt);
}

/* One word of a packet whose registers are named by its tag. */
#define PUSH(value)          \
    {                        \
        u64 *out = &pkt[at]; \
                             \
        *out = (value);      \
        at++;                \
        if (at >= 2) {       \
            pkt += 2;        \
            at = 0;          \
        }                    \
    }

void WarpRing_DrawAll(u8 isSplit, s32 side) {
    s32 left = 0;
    s32 right;
    s32 bottom = 448;
    s32 texW = 256;
    s32 texH = 224;
    s32 i;
    u64 *pkt;

    if (isSplit) {
        texW = 128;
        if (side == 0) {
            right = 256;
        } else {
            left = 256;
            right = 512;
        }
    } else {
        right = 512;
    }
    pkt = VifList_Begin();
    PUT(0x1000000000000006, PKT_AD);
    PUT(0x80000 | DRAW_BUFFER, GS_FRAME_1);
    PUT((u64)left | ((u64)(right - 1) << 16) | ((u64)(bottom - 1) << 48), GS_SCISSOR_1);
    PUT(0x220012A00, GS_TEX0_1);
    PUT(((u64)(texW - 1) << 14) | ((u64)(texH - 1) << 34) | 0xA, GS_CLAMP_1);
    PUT(0x60, GS_TEX1_1);
    PUT(0x44, GS_ALPHA_1);
    for (i = 0; i < WARP_RING_MAX; i++) {
        WarpRing *ring = &gWarpRing->ring[i];

        if (ring->flags != 0) {
            s32 alpha = ring->shape.alpha * 255.0f;
            s32 edge = alpha / 8;
            s32 at = 0;
            s32 band;
            s32 j;

            PUT(0x1000000000000001, PKT_AD);
#ifdef BT2_PC
            /* ST in the place of UV: the renderer then smooths between the copy's pixels, as the PS2 does. With UV it reads
             * the samples of each pixel, which are all alike after the shrinking, and shows blocks. */
            PUT(0x5C, GS_PRIM);
#else
            PUT(0x15C, GS_PRIM);
#endif
            for (band = 0; band < WARP_RING_LINES - 1; band++) {
#ifdef BT2_PC
                PUT(0x340000000000802A, 0x521);
#else
                PUT(0x340000000000802A, 0x531);
#endif
                for (j = 0; j < (WARP_RING_POINTS + 1) * 2; j++) {
                    s32 line = (j & 1) ? band + 1 : band;
                    s32 point = j / 2;
                    s32 a;
                    s32 x;
                    s32 y;
                    s32 u;
                    s32 v;

                    if (point >= WARP_RING_POINTS) {
                        point -= WARP_RING_POINTS;
                    }
                    if (line == 0) {
                        a = edge;
                        x = ring->shape.pos[0][point][0];
                        y = ring->shape.pos[0][point][1];
                        u = ring->shape.tex[0][point][0];
                        v = ring->shape.tex[0][point][1];
                    } else if (line == 1) {
                        a = alpha;
                        x = ring->shape.pos[1][point][0];
                        y = ring->shape.pos[1][point][1];
                        u = ring->shape.tex[1][point][0];
                        v = ring->shape.tex[1][point][1];
                    } else {
                        a = edge;
                        x = ring->shape.pos[2][point][0];
                        y = ring->shape.pos[2][point][1];
                        u = ring->shape.tex[2][point][0];
                        v = ring->shape.tex[2][point][1];
                    }
                    PUSH(((u64)a << 24) | 0x3F80000000808080);
#ifdef BT2_PC
                    {
                        union {
                            f32 st[2];
                            u64 bits;
                        } tex;

                        /* Half a pixel of the screen back: a pixel of the copy is the mean over its whole area at a
                         * higher resolution, on the PS2 it is the colour at its corner. */
                        tex.st[0] = (u - 0.25f) / 256.0f;
                        tex.st[1] = (v - 0.25f) / 256.0f;
                        PUSH(tex.bits);
                    }
                    /* A depth that is not flat, and not used: the renderer takes flat triangles for menu pictures and gives
                     * them one colour for each of the PS2's pixels, which are blocks at a higher resolution. */
                    PUSH((u64)(x << 4) | ((u64)(y << 4) << 16) | ((u64)(j & 1) << 32));
#else
                    PUSH((u64)(u << 4) | ((u64)(v << 4) << 16));
                    PUSH((u64)(x << 4) | ((u64)(y << 4) << 16));
#endif
                }
            }
        }
    }
    PUT(0x1000000000008002, PKT_AD);
    PUT(GS_ZBUF_DRAW, GS_ZBUF_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    VifList_End(pkt);
}

void WarpRing_Init(void) {
    f32 angle;
    f32 step;
    s32 i;

    gWarpRing = Mem_Alloc(sizeof(WarpRingWork));
    memset(gWarpRing, 0, sizeof(WarpRingWork));
    gWarpRing->ring = Mem_Alloc(sizeof(WarpRing) * WARP_RING_MAX);
    memset(gWarpRing->ring, 0, sizeof(WarpRing) * WARP_RING_MAX);
    angle = -RING_PI;
    step = RING_PI * 2 / WARP_RING_POINTS;
    for (i = 0; i < WARP_RING_POINTS; i++) {
        gWarpRing->dir[i][0] = sinf(angle);
        gWarpRing->dir[i][1] = cosf(angle);
        angle += step;
        if (angle >= RING_PI) {
            angle -= RING_PI * 2;
        }
    }
}

void WarpRing_Term(void) {
    if (gWarpRing != NULL) {
        Mem_Free(gWarpRing->ring);
        Mem_Free(gWarpRing);
        gWarpRing = NULL;
    }
}

void WarpRing_Reset(void) {
    s32 i;

    if (gWarpRing != NULL) {
        for (i = 0; i < WARP_RING_MAX; i++) {
            WarpRing *ring = &gWarpRing->ring[i];

            if (ring->flags != 0) {
                ring->flags = 0;
            }
        }
        gWarpRing->num[0] = 0;
        gWarpRing->num[1] = 0;
    }
}

void WarpRing_Update(void) {
    VuMtx mtx;
    IVec4 out;
    s32 i;

    if (gWarpRing != NULL && !(gBattle->flags & BATTLE_FLAG_100) && gWarpRing->num[0] + gWarpRing->num[1] > 0) {
        Mtx24_Get(mtx);
        for (i = 0; i < WARP_RING_MAX; i++) {
            WarpRing *ring = &gWarpRing->ring[i];

            if (ring->flags != 0) {
                if (!(ring->flags & 2)) {
                    func_00312EC0(&out, mtx, &ring->pos, 1, 0);
                    func_00312720(ring->texPos, out);
                    if (!WarpRing_IsInside(ring->texPos, 0)) {
                        ring->flags = 0;
                        if (ring->side == 0) {
                            gWarpRing->num[0]--;
                        } else {
                            gWarpRing->num[1]--;
                        }
                        return;
                    }
                    ring->center[0] = ring->texPos[0];
                    ring->center[1] = ring->texPos[1];
                    ring->texPos[0] -= SCREEN_LEFT;
                    ring->texPos[1] -= SCREEN_TOP;
                    ring->texPos[0] *= 0.5f;
                    ring->texPos[1] *= 0.5f;
                    ring->flags |= 2;
                }
                WarpRing_UpdateShape(ring);
            }
        }
    }
}

void WarpRing_Draw(void) {
    if (gWarpRing != NULL && gWarpRing->num[0] + gWarpRing->num[1] != 0) {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            if (gWarpRing->num[0] != 0) {
                gWarpRing->parts |= 2;
            }
            if (gWarpRing->num[1] != 0) {
                gWarpRing->parts |= 4;
            }
            if (BtlScene_IsSingleView()) {
                gWarpRing->parts = 1;
            }
        } else {
            gWarpRing->parts |= 1;
        }
        if (gWarpRing->parts & 1) {
            WarpRing_CopyScreen(0, 0);
            WarpRing_DrawAll(0, 0);
        } else {
            if (gWarpRing->parts & 2) {
                WarpRing_CopyScreen(1, 0);
                WarpRing_DrawAll(1, 0);
            }
            if (gWarpRing->parts & 4) {
                WarpRing_CopyScreen(1, 1);
                WarpRing_DrawAll(1, 1);
            }
        }
        gWarpRing->parts = 0;
    }
}

/* `noise`: how uneven the ring is, 0 to 1; returns 0 if there are too many. */
s32 WarpRing_Add(s32 side, f32 *pos, f32 seconds, f32 radius, f32 speed, f32 width, f32 noise) {
    WarpRing *ring;
    f32 base;
    s32 isSplit;
    s32 i;

    if (gWarpRing == NULL) {
        return 0;
    }
    ring = WarpRing_FindFree();
    if (ring == NULL) {
        return 0;
    }
    ring->flags |= 1;
    isSplit = BtlScene_IsWholeScreen() ^ 1;
    ring->side = isSplit ? side : 0;
    ring->shape.time = seconds * 30.0f;
    sceVu0CopyVector(ring->pos, pos);
    ring->shape.radius = radius;
    ring->shape.width = speed;
    ring->shape.speed = width;
    ring->shape.accel = -(width * 0.3f / ring->shape.time);
    ring->shape.widthStep = speed * 3.2f / ring->shape.time;
    ring->shape.alpha = 0.5019608f;
    ring->shape.alphaStep = -0.08366013f;
    base = 0.5f - noise * 0.5f;
    for (i = 0; i < WARP_RING_POINTS; i++) {
        ring->shape.noise[i] = base + (f32)rand() / RAND_RANGE * noise;
    }
    if (side == 0) {
        gWarpRing->num[0]++;
    } else {
        gWarpRing->num[1]++;
    }
    return 1;
}
