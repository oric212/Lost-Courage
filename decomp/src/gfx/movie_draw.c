#include "common.h"
#include "gfx/movie_parts.h"
#include "sys/gs.h"

/* Sends a movie's pictures to the graphics chip and draws them as strips of two triangles. */

#define GS_BITBLTBUF 0x50
#define PIC_BLOCK 0x3000 /* where the picture is put in the chip's memory */

void GsReg_FlushTex(void); /* sends a TEXFLUSH */
s32 func_00277E68(s32 y);
void func_0028B010(void *packet, s32 size);
void func_0028B058(void *data, s32 size);
u64 *func_0028B1A8(void); /* the place for the next packet */
void func_0028B1C0(u64 *end);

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
    func_0028B010(&packet, sizeof(packet));
    func_0028B058(image->data, image->size);
    clutBlock = block + image->blocks + 0x40;
    packet.bitbltbufLo = 0;
    packet.bitbltbufHi = (((u64)clutBlock << 32) | ((u64)clut->clutFormat << 48)) >> 32;
    func_0028B010(&packet, sizeof(packet));
    func_0028B058(clut->clut, clut->clutSize);
    return image->tex0 | ((u64)1 << 34) | block | ((u64)clutBlock << 37);
}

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
    pkt[0] = GS_UV(rect.left << 4, rect.top << 4);
    pkt[1] = GS_XYZ(GS_X((s32)quad->corner[0].x), GS_Y(func_00277E68(quad->corner[0].y)), 0);
    pkt += 2;
    pkt[0] = GS_UV(rect.right << 4, rect.top << 4);
    pkt[1] = GS_XYZ(GS_X((s32)quad->corner[1].x), GS_Y(func_00277E68(quad->corner[1].y)), 0);
    pkt += 2;
    pkt[0] = GS_UV(rect.left << 4, rect.bottom << 4);
    pkt[1] = GS_XYZ(GS_X((s32)quad->corner[2].x), GS_Y(func_00277E68(quad->corner[2].y)), 0);
    pkt += 2;
    pkt[0] = GS_UV(rect.right << 4, rect.bottom << 4);
    pkt[1] = GS_XYZ(GS_X((s32)quad->corner[3].x), GS_Y(func_00277E68(quad->corner[3].y)), 0);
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
    pkt = func_0028B1A8();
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
    func_0028B1C0(pkt);
}
