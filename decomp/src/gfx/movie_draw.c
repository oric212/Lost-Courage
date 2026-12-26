#include "common.h"
#include "gfx/movie_parts.h"
#include "sys/gs.h"

/* Sends a movie's pictures to the graphics chip and draws them as strips of two triangles. */

#define GS_BITBLTBUF 0x50
#define PIC_BLOCK 0x3000 /* where the picture is put in the chip's memory */

void GsReg_FlushTex(void); /* sends a TEXFLUSH */
s32 Picture_GetY(s32 y);
void VifList_Add(void *packet, s32 size);
void VifList_AddRef(void *data, s32 size);
u64 *VifList_Begin(void); /* the place for the next packet */
void VifList_End(u64 *end);

/* Sends a picture and a palette; the value for the register TEX0. A picture without data uses the first one's. */
u64 MoviePic_Send(MoviePic *pic, s32 idx, s32 block) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(bitbltbuf);
    } packet = {
        GS_HEAD_VIF0(2, 0),
        GS_SET(GS_BITBLTBUF, 0, 0),
    };
    MoviePic *clut = (MoviePic *)(idx * sizeof(MoviePic) + (s32)pic);
    MoviePic *image;
    s32 clutBlock;

    if (clut->size == 0) {
        idx = 0;
    }
    image = (MoviePic *)(idx * sizeof(MoviePic) + (s32)pic);
    packet.bitbltbufLo = 0;
    packet.bitbltbufHi = (((u64)block << 32) | ((u64)image->format << 48)) >> 32;
    VifList_Add(&packet, sizeof(packet));
    VifList_AddRef(image->data, image->size);
    clutBlock = block + image->blocks + 0x40;
    packet.bitbltbufLo = 0;
    packet.bitbltbufHi = (((u64)clutBlock << 32) | ((u64)clut->clutFormat << 48)) >> 32;
    VifList_Add(&packet, sizeof(packet));
    VifList_AddRef(clut->clut, clut->clutSize);
    return image->tex0 | ((u64)1 << 34) | block | ((u64)clutBlock << 37);
}

#ifdef BT2_PC
/* PC: to a sixteenth of a pixel. The original's whole ones make slow movements uneven: 1, 2, 2, 3, 2 pixels. */
#define CORNER_XYZ(corner) GS_XYZ(GS_X(0) + (s32)((corner).x * 16.0f), GS_Y(0) + (s32)((corner).y * 16.0f), 0)
#define CORNER_UV(u, v) GS_UV(((u) << 4) + SCROLL_FRACTION_X(quad->flags), ((v) << 4) + SCROLL_FRACTION_Y(quad->flags))
#else
#define CORNER_UV(u, v) GS_UV((u) << 4, (v) << 4)
#define CORNER_XYZ(corner) GS_XYZ(GS_X((s32)(corner).x), GS_Y(Picture_GetY((corner).y)), 0)
#endif

u64 *MovieQuad_Write(u64 *pkt, MovieQuad *quad, u64 tex0) {
    MovieRect rect;

    pkt[0] = 0xC400000000008001;
    pkt[1] = 0x5353535306E1;
    pkt += 2;
    pkt[0] = GS_RGBAQ(quad->color[0], quad->color[1], quad->color[2], quad->color[3], 0);
    pkt[1] = 0;
    pkt += 2;
    pkt[0] = tex0;
    pkt[1] = 0x154;
    pkt += 2;
    rect = quad->rect;
    if (quad->flags & DRAW_FLIP_X) {
        rect.left = quad->rect.right;
        rect.right = quad->rect.left;
    }
    if (quad->flags & DRAW_FLIP_Y) {
        rect.top = quad->rect.bottom;
        rect.bottom = quad->rect.top;
    }
    pkt[0] = CORNER_UV(rect.left, rect.top);
    pkt[1] = CORNER_XYZ(quad->corner[0]);
    pkt += 2;
    pkt[0] = CORNER_UV(rect.right, rect.top);
    pkt[1] = CORNER_XYZ(quad->corner[1]);
    pkt += 2;
    pkt[0] = CORNER_UV(rect.left, rect.bottom);
    pkt[1] = CORNER_XYZ(quad->corner[2]);
    pkt += 2;
    pkt[0] = CORNER_UV(rect.right, rect.bottom);
    pkt[1] = CORNER_XYZ(quad->corner[3]);
    pkt += 2;
    return pkt;
}

void MovieQuad_Draw(MoviePic *pic, MovieQuad *quad) {
    u64 tex0 = 0;
    u64 *pkt;

    if (pic != NULL) {
        tex0 = MoviePic_Send(pic, quad->rect.clut, PIC_BLOCK);
        GsReg_FlushTex();
    }
    pkt = VifList_Begin();
    pkt[0] = 0x1000000000008005;
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = 1;
    pkt[1] = GS_COLCLAMP;
    pkt += 2;
    if (quad->flags & DRAW_ADD) {
        pkt[0] = 0x48;
    } else if (quad->flags & DRAW_SUB) {
        pkt[0] = 0x42;
    } else {
        pkt[0] = 0x44;
    }
    pkt[1] = GS_ALPHA_1;
    pkt += 2;
    pkt[0] = 0x60;
    pkt[1] = GS_TEX1_1;
    pkt += 2;
    pkt[0] = 0x30000;
    pkt[1] = GS_TEST_1;
    pkt += 2;
    if (quad->flags & DRAW_REPEAT) {
        pkt[0] = 0;
    } else {
        pkt[0] = 5;
    }
    pkt[1] = GS_CLAMP_1;
    pkt += 2;
    pkt = MovieQuad_Write(pkt, quad, tex0);
    VifList_End(pkt);
}
