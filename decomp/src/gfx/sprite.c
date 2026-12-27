#include "common.h"
#include "gfx/sprite.h"
#include "sys/gs.h"
#include "sys/lib.h"

#define GS_BITBLTBUF 0x50

extern SpriteRect gSpriteRect; /* the last sprite drawn, on the screen */

#ifdef BT2_PC
#include "pc_settings.h"

/*
 * The fight's display in widescreen. The window shows the 512 pixels of a line 4/3 wider, so every piece is made 3/4 as
 * wide here, towards its side of the screen: it keeps its shape, and the players' pieces stay at the edges.
 */
#define HUD_WIDTH 512
#define HUD_SLACK 8 /* a hit shakes the display: a piece may reach this far past the middle and stay on its side */
#define HUD_CLOCK 32 /* half the width of the clock's frame */

s32 gHudIsFight = 0;
s32 gHudIsAtMiddle = 0;

/* How wide a piece is made: 1, or 0.75 in a fight in widescreen (what the patch writes for the cameras). */
f32 Hud_GetNarrow(void) {
    return gHudIsFight ? WIDE_OR(0.75f, 1.0f) : 1.0f;
}

/* 0: left, 1: middle, 2: right. The digits of the clock are pieces of their own and belong to the middle. */
s32 Hud_GetSide(s32 flags, s32 left, s32 right) {
    s32 middle = HUD_WIDTH / 2;

    if (gHudIsAtMiddle) {
        return 1;
    }
    if ((flags & SPRITE_FLIP_U) && (flags & SPRITE_FLIP_V)) {
        flags &= ~SPRITE_FLIP_U; /* turned round, not mirrored: the lower arrow beside a team's next fighter */
    }
    if (!(flags & (SPRITE_FLIP_U | SPRITE_CONTEXT2)) && left >= middle - HUD_CLOCK - HUD_SLACK &&
        right <= middle + HUD_CLOCK + HUD_SLACK) {
        return 1;
    }
    if ((flags & SPRITE_FLIP_U) || left >= middle - HUD_SLACK) {
        return 2;
    }
    /* A health bar's mask reaches across the middle as the bar gets empty. */
    if (right <= middle + HUD_SLACK || (flags & SPRITE_CONTEXT2)) {
        return 0;
    }
    return 1;
}

static s32 Hud_PlaceX(s32 x, s32 side, f32 narrow) {
    f32 anchor = side * (HUD_WIDTH / 2);
    f32 placed = anchor + (x - anchor) * narrow;

    return placed < 0.0f ? (s32)(placed - 0.5f) : (s32)(placed + 0.5f);
}

static void Hud_PlaceSprite(Sprite *sprite) {
    f32 narrow = Hud_GetNarrow();
    s32 left = sprite->corner[0][0];
    s32 right = left;
    s32 side;
    s32 i;

    if (narrow >= 1.0f) {
        return;
    }
    for (i = 1; i < 4; i++) {
        left = sprite->corner[i][0] < left ? sprite->corner[i][0] : left;
        right = sprite->corner[i][0] > right ? sprite->corner[i][0] : right;
    }
    if (right - left >= HUD_WIDTH * 9 / 10) {
        return; /* the whole screen: a fade */
    }
    side = Hud_GetSide(sprite->flags, left, right);
    for (i = 0; i < 4; i++) {
        sprite->corner[i][0] = Hud_PlaceX(sprite->corner[i][0], side, narrow);
    }
}
#endif

void func_00112818(s32 (*dst)[4], Vec4 *src, s32 num);
s32 Picture_GetY(s32 y);
void VifList_Add(void *packet, s32 size);
void VifList_AddRef(void *data, s32 size);
u64 *VifList_Begin(void);
void VifList_End(u64 *end);
void Cur_SetUnit(void);
void Cur_Move(Vec4 *offset);
void Cur_TurnZ(f32 angle);
#ifdef BT2_PC
void Cur_MoveTurnZ(Vec4 *pos, f32 angle);
#else
void Cur_MoveTurnZ(Vec4 *pos);
#endif
void MtxStack_Reset(void);
void Cur_Store(void *mtx);
void Cur_Scale(f32 x, f32 y, f32 z);

/* Sends a picture and up to six palettes that follow it without pictures of their own. */
void Sprite_LoadTexture(SpriteTex *tex, s32 idx, s32 addr, s32 clutAddr) {
    struct {
        GS_PACKET_HEAD;
        GS_REG(bitbltbuf);
    } packet = {
        GS_HEAD_VIF0(2, 0),
        GS_SET(GS_BITBLTBUF, 0, 0),
    };
    s32 i;

    if (tex->entry[idx].isLoaded) {
        return;
    }
    tex->entry[idx].isLoaded = 1;
    if (tex->entry[idx].size != 0) {
        u64 bitbltbuf = (u64)(tex->entry[idx].addr + addr) << 32;

        packet.bitbltbufLo = bitbltbuf;
        bitbltbuf |= (u64)tex->entry[idx].unk18 << 48;
        packet.bitbltbufHi = bitbltbuf >> 32;
        VifList_Add(&packet, sizeof(packet));
        VifList_AddRef(tex->entry[idx].data, tex->entry[idx].size);
    }
    if (tex->entry[idx].clutSize != 0) {
        u64 bitbltbuf = (u64)(tex->entry[idx].clutAddr + clutAddr) << 32;

        packet.bitbltbufLo = bitbltbuf;
        bitbltbuf |= (u64)tex->entry[idx].unk1C << 48;
        packet.bitbltbufHi = bitbltbuf >> 32;
        VifList_Add(&packet, sizeof(packet));
        VifList_AddRef(tex->entry[idx].clut, tex->entry[idx].clutSize);
    }
    for (i = 0; i < 6; i++) {
        idx++;
        if (idx >= tex->num || tex->entry[idx].isLoaded || tex->entry[idx].size != 0) {
            return;
        }
        if (tex->entry[idx].clutSize != 0) {
            u64 bitbltbuf = (u64)(tex->entry[idx].clutAddr + clutAddr) << 32;

            packet.bitbltbufLo = bitbltbuf;
            bitbltbuf |= (u64)tex->entry[idx].unk1C << 48;
            packet.bitbltbufHi = bitbltbuf >> 32;
            VifList_Add(&packet, sizeof(packet));
            VifList_AddRef(tex->entry[idx].clut, tex->entry[idx].clutSize);
        }
        tex->entry[idx].isLoaded = 1;
    }
}

/* Returns the number of sprites that can be seen. */
s32 Sprite_LoadTextures(SpriteTex *tex, Sprite *sprite, s32 addr, s32 clutAddr) {
    s32 i;
    s32 num;

    num = 0;
    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        if (sprite[i].flags & SPRITE_USED) {
            if (sprite[i].color.a != 0) {
                num++;
                if (!(sprite[i].flags & SPRITE_PLAIN)) {
                    Sprite_LoadTexture(tex, sprite[i].uv.tex, addr, clutAddr);
                }
            }
        }
    }
    return num;
}

void SpriteTex_Reset(SpriteTex *tex) {
    u32 i;

    for (i = 0; i < tex->num; i++) {
        tex->entry[i].isLoaded = 0;
    }
}

void SpriteTex_GetSize(SpriteTex *tex, s16 idx, s32 *width, s32 *height) {
    u64 tex0;

    tex0 = tex->entry[idx].tex0;
    if (width != NULL) {
        *width = 1 << ((s32)(tex0 >> 26) & 0xF);
    }
    if (height != NULL) {
        *height = 1 << ((s32)(tex0 >> 30) & 0xF);
    }
}

#define SPRITE_RGBA(color) ((u64)(color).r | ((u64)(color).g << 8) | ((u64)(color).b << 16) | ((u64)(color).a << 24))
#define SPRITE_UV(uv, half) ((u64)(((uv).u << 4) + (half)) | ((u64)(((uv).v << 4) + (half)) << 16))
#define SPRITE_XY(x, y) ((u64)(((x) << 4) + 0x7000) | ((u64)(((y) << 4) + 0x7200) << 16))

typedef struct {
    s32 u;
    s32 v;
} SpritePoint;

/* Draws sprites whose texture is set already. */
void Sprite_WriteCopy(Sprite *sprite, u8 isCentered) {
    SpritePoint uv[4];
    u64 *packet;
    u64 *tag;
    s32 half;
    s32 num;
    s32 i;

    half = 8;
    if (!isCentered) {
        half = 0;
    }
    num = 0;
    packet = VifList_Begin();
    *(u128 *)packet = 0;
    tag = packet;
    packet += 2;
    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        if (sprite[i].flags & SPRITE_USED) {
            if (!(sprite[i].flags & SPRITE_CORNERS)) {
                sprite[i].corner[0][0] = sprite[i].rect.x0;
                sprite[i].corner[0][1] = sprite[i].rect.y0;
                sprite[i].corner[1][0] = sprite[i].rect.x1;
                sprite[i].corner[1][1] = sprite[i].rect.y0;
                sprite[i].corner[2][0] = sprite[i].rect.x0;
                sprite[i].corner[2][1] = sprite[i].rect.y1;
                sprite[i].corner[3][0] = sprite[i].rect.x1;
                sprite[i].corner[3][1] = sprite[i].rect.y1;
            }
            if (sprite[i].flags & SPRITE_FLIP_U) {
                uv[1].u = uv[3].u = sprite[i].uv.u0;
                uv[0].u = uv[2].u = sprite[i].uv.u1;
            } else {
                uv[2].u = uv[0].u = sprite[i].uv.u0;
                uv[3].u = uv[1].u = sprite[i].uv.u1;
            }
            if (sprite[i].flags & SPRITE_FLIP_V) {
                uv[2].v = uv[3].v = sprite[i].uv.v0;
                uv[0].v = uv[1].v = sprite[i].uv.v1;
            } else {
                uv[1].v = uv[0].v = sprite[i].uv.v0;
                uv[3].v = uv[2].v = sprite[i].uv.v1;
            }
            packet[0] = SPRITE_RGBA(sprite[i].color);
            if (sprite[i].flags & SPRITE_CONTEXT2) {
                packet[1] = 0x354;
            } else {
                packet[1] = 0x154;
            }
            packet += 2;
            num++;
            packet[0] = SPRITE_UV(uv[0], half);
            packet[1] = SPRITE_XY(sprite[i].corner[0][0], Picture_GetY(sprite[i].corner[0][1]));
            packet += 2;
            packet[0] = SPRITE_UV(uv[1], half);
            packet[1] = SPRITE_XY(sprite[i].corner[1][0], Picture_GetY(sprite[i].corner[1][1]));
            packet += 2;
            packet[0] = SPRITE_UV(uv[2], half);
            packet[1] = SPRITE_XY(sprite[i].corner[2][0], Picture_GetY(sprite[i].corner[2][1]));
            packet += 2;
            packet[0] = SPRITE_UV(uv[3], half);
            packet[1] = SPRITE_XY(sprite[i].corner[3][0], Picture_GetY(sprite[i].corner[3][1]));
            packet += 2;
        }
    }
    tag[0] = 0xA400000000000000 | (num | 0x8000);
    tag[1] = 0x5353535301;
    VifList_End(packet);
}

/* The flags from 0x10000 on and 0x10 choose another palette. */
u64 *Sprite_Write(u64 *packet, SpriteTex *tex, Sprite *sprite, u8 isCentered, s32 unused, s32 unused2, s32 addr,
                  s32 clutAddr) {
    s32 pos[4][4];
    SpritePoint uv[4];
    u64 *tag;
    s32 half;
    s32 num;
    s32 tbp;
    s32 cbp;
    s32 i = 0;
    s32 j;

    half = 8;
    if (!isCentered) {
        half = 0;
    }
    num = 0;
    *(u128 *)packet = 0;
    tag = packet;
    packet += 2;
    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        if (sprite[i].flags & SPRITE_USED) {
            if (!(sprite[i].flags & SPRITE_CORNERS)) {
                sprite[i].corner[0][0] = sprite[i].rect.x0;
                sprite[i].corner[0][1] = sprite[i].rect.y0;
                sprite[i].corner[1][0] = sprite[i].rect.x1;
                sprite[i].corner[1][1] = sprite[i].rect.y0;
                sprite[i].corner[2][0] = sprite[i].rect.x0;
                sprite[i].corner[2][1] = sprite[i].rect.y1;
                sprite[i].corner[3][0] = sprite[i].rect.x1;
                sprite[i].corner[3][1] = sprite[i].rect.y1;
            }
            for (j = 0; j < 4; j++) {
                pos[j][0] = sprite[i].corner[j][0];
                pos[j][1] = Picture_GetY(sprite[i].corner[j][1]);
            }
            gSpriteRect.x0 = pos[0][0];
            gSpriteRect.y0 = pos[0][1];
            gSpriteRect.x1 = pos[1][0];
            gSpriteRect.y1 = pos[2][1];
            if ((sprite[i].flags & SPRITE_FLIP_U) && !(sprite->flags & SPRITE_NO_FLIP)) {
                uv[1].u = uv[3].u = sprite[i].uv.u0;
                uv[0].u = uv[2].u = sprite[i].uv.u1;
            } else {
                uv[2].u = uv[0].u = sprite[i].uv.u0;
                uv[3].u = uv[1].u = sprite[i].uv.u1;
            }
            if ((sprite[i].flags & SPRITE_FLIP_V) && !(sprite->flags & SPRITE_NO_FLIP)) {
                uv[2].v = uv[3].v = sprite[i].uv.v0;
                uv[0].v = uv[1].v = sprite[i].uv.v1;
            } else {
                uv[1].v = uv[0].v = sprite[i].uv.v0;
                uv[3].v = uv[2].v = sprite[i].uv.v1;
            }
            packet[0] = SPRITE_RGBA(sprite[i].color);
            if (sprite[i].flags & SPRITE_PLAIN) {
                packet[1] = 0;
                packet += 2;
                packet[0] = 0;
                if (sprite[i].flags & SPRITE_CONTEXT2) {
                    packet[1] = 0x244;
                } else {
                    packet[1] = 0x44;
                }
            } else {
                tbp = tex->entry[sprite[i].uv.tex].addr + addr;
                cbp = tex->entry[sprite[i].uv.tex].clutAddr + clutAddr;
                if (sprite[i].flags & 0x10) {
                    cbp += 1;
                }
                if (sprite[i].flags & 0x10000) {
                    cbp += 4;
                }
                if (sprite[i].flags & 0x20000) {
                    cbp += 8;
                }
                if (sprite[i].flags & 0x40000) {
                    cbp += 0xC;
                }
                if (sprite[i].flags & 0x80000) {
                    cbp += 0x10;
                }
                if (sprite[i].flags & 0x100000) {
                    cbp += 0x14;
                }
                if (sprite[i].flags & 0x200000) {
                    cbp += 0x18;
                }
                if (sprite[i].flags & 0x400000) {
                    cbp += 1;
                }
                if (sprite[i].flags & 0x800000) {
                    cbp += 2;
                }
                if (sprite[i].flags & SPRITE_DECAL) {
                    packet[1] = tex->entry[sprite[i].uv.tex].tex0;
                    packet[1] |= (u64)cbp << 37;
                    packet[1] |= (u64)tbp;
                    packet[1] |= 0xC00000000;
                } else {
                    packet[1] = tex->entry[sprite[i].uv.tex].tex0;
                    packet[1] |= (u64)cbp << 37;
                    packet[1] |= (u64)tbp;
                    packet[1] |= 0x400000000;
                }
                packet += 2;
                if (sprite[i].flags & SPRITE_DECAL) {
                    packet[0] = tex->entry[sprite[i].uv.tex].tex0;
                    packet[0] |= (u64)cbp << 37;
                    packet[0] |= (u64)tbp;
                    packet[0] |= 0xC00000000;
                } else {
                    packet[0] = tex->entry[sprite[i].uv.tex].tex0;
                    packet[0] |= (u64)cbp << 37;
                    packet[0] |= (u64)tbp;
                    packet[0] |= 0x400000000;
                }
                if (sprite[i].flags & SPRITE_CONTEXT2) {
                    packet[1] = 0x354;
                } else {
                    packet[1] = 0x154;
                }
            }
            packet += 2;
            num++;
            packet[0] = SPRITE_UV(uv[0], half);
            packet[1] = SPRITE_XY(pos[0][0], pos[0][1]);
            packet += 2;
            packet[0] = SPRITE_UV(uv[1], half);
            packet[1] = SPRITE_XY(pos[1][0], pos[1][1]);
            packet += 2;
            packet[0] = SPRITE_UV(uv[2], half);
            packet[1] = SPRITE_XY(pos[2][0], pos[2][1]);
            packet += 2;
            packet[0] = SPRITE_UV(uv[3], half);
            packet[1] = SPRITE_XY(pos[3][0], pos[3][1]);
            packet += 2;
        }
    }
    tag[0] = 0xC400000000000000 | (num | 0x8000);
    tag[1] = 0x535353530671;
    return packet;
}

void Sprite_Draw(SpriteTex *tex, Sprite *sprite, u8 isCentered, s32 addr, s32 clutAddr, s32 unused, s32 unused2) {
    if (tex != NULL && !Sprite_LoadTextures(tex, sprite, addr, clutAddr)) {
        return;
    }
    VifList_End(Sprite_Write(VifList_Begin(), tex, sprite, isCentered, unused, unused2, addr, clutAddr));
}

void Sprite_GetLastRect(SpriteRect *rect) {
    *rect = gSpriteRect;
#ifdef BT2_PC
    if (Hud_GetNarrow() < 1.0f) {
        s32 side = Hud_GetSide(0, rect->x0, rect->x1);

        rect->x0 = Hud_PlaceX(rect->x0, side, Hud_GetNarrow());
        rect->x1 = Hud_PlaceX(rect->x1, side, Hud_GetNarrow());
    }
#endif
}

void SpriteMtx_Push(void) {
    MtxStack_Reset();
    Cur_SetUnit();
}

void SpriteMtx_SetPos(Vec2 *pos, f32 unused) {
    Vec4 vec;

    vec = (Vec4){ pos->x, pos->y, 0.0f, 1.0f };
#ifdef BT2_PC
    Cur_MoveTurnZ(&vec, unused); /* On the PS2 the angle is still in its register. */
#else
    Cur_MoveTurnZ(&vec);
#endif
}

void SpriteMtx_Translate(Vec2 *offset) {
    Vec4 vec;

    vec = (Vec4){ offset->x, offset->y, 0.0f, 1.0f };
    Cur_Move(&vec);
}

void SpriteMtx_RotateZ(f32 angle) {
    Cur_TurnZ(angle);
}

void SpriteMtx_Scale(f32 x, f32 y) {
    Cur_Scale(x, y, 1.0f);
}

/*
 * Applies the matrix to the corners; mode 1: around the middle of the sprite. The empty tests leave no code, but decide
 * the registers of `width` and `height`; what stood there is not known.
 */
void Sprite_Transform(Sprite *sprite, s32 mode) {
    Vec4 vec[4];
    f32 width;
    f32 height;
    f32 half;
    s32 i;

    memset(vec, 0, sizeof(vec));
    half = 0.5f;
    width = (sprite->rect.x1 - sprite->rect.x0) * half;
    height = (sprite->rect.y1 - sprite->rect.y0) * half;
    vec[0].x = -width;
    vec[0].y = -height;
    vec[0].w = 1.0f;
    vec[1].x = width;
    vec[1].y = -height;
    vec[1].w = 1.0f;
    vec[2].x = -width;
    vec[2].y = height;
    vec[2].w = 1.0f;
    vec[3].x = width;
    if ((u32)width) {
    }
    vec[3].y = height;
    vec[3].w = 1.0f;
    func_00112818(sprite->corner, vec, 4);
    if (mode == 1) {
        for (i = 0; i < 4; i++) {
            sprite->corner[i][0] += sprite->rect.x0 + (s32)width;
            sprite->corner[i][1] += sprite->rect.y0 + (s32)height;
        }
        if (height) {
            if (height) {
            }
        }
    }
    sprite->flags |= SPRITE_CORNERS;
#ifdef BT2_PC
    Hud_PlaceSprite(sprite);
#endif
}

void Sprite_TransformAll(Sprite *sprite, s32 mode) {
    s32 i;

    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        if (sprite[i].flags & SPRITE_USED) {
            Sprite_Transform(&sprite[i], mode);
        }
    }
}

void Sprite_TransformNum(Sprite *sprite, s32 mode, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        if (sprite[i].flags & SPRITE_USED) {
            Sprite_Transform(&sprite[i], mode);
        }
    }
}

void SpriteMtx_Get(void *mtx) {
    Cur_Store(mtx);
}

void SpriteRect_Set(SpriteRect *rect, s16 x0, s16 y0, s16 x1, s16 y1) {
    rect->x0 = x0;
    rect->y0 = y0;
    rect->x1 = x1;
    rect->y1 = y1;
}

void SpriteUv_Set(SpriteUv *uv, s16 u0, s16 v0, s16 u1, s16 v1, s16 tex) {
    uv->u0 = u0;
    uv->v0 = v0;
    uv->u1 = u1;
    uv->v1 = v1;
    uv->tex = tex;
}

void SpriteUv_SetWhole(SpriteUv *uv, SpriteTex *tex, s16 idx) {
    u64 tex0;

    tex0 = tex->entry[idx].tex0;
    uv->u0 = 0;
    uv->v0 = 0;
    uv->u1 = 1 << ((s32)(tex0 >> 26) & 0xF);
    uv->v1 = 1 << ((s32)(tex0 >> 30) & 0xF);
    uv->tex = idx;
}

void SpriteColor_Set(SpriteColor *color, u8 r, u8 g, u8 b, u8 a) {
    color->r = r;
    color->g = g;
    color->b = b;
    color->a = a;
}

void Sprite_SetColorAll(Sprite *sprite, u8 r, u8 g, u8 b, u8 a) {
    s32 i;

    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        if (sprite[i].flags & SPRITE_USED) {
            SpriteColor_Set(&sprite[i].color, r, g, b, a);
        }
    }
}

void Sprite_SetColorNum(Sprite *sprite, u8 r, u8 g, u8 b, u8 a, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        if (sprite[i].flags & SPRITE_USED) {
            SpriteColor_Set(&sprite[i].color, r, g, b, a);
        }
    }
}

void SpriteColor_Reset(SpriteColor *color) {
    color->r = 0x80;
    color->g = 0x80;
    color->b = 0x80;
    color->a = 0x80;
}

/* Moves the part of the picture that is shown by a share of its size, and by the whole size to stay in it. */
void Sprite_ScrollUv(Sprite *sprite, Vec2 *amount) {
    s16 width;
    s16 height;
    s16 u;
    s16 v;

    width = sprite->uv.u1 - sprite->uv.u0;
    height = sprite->uv.v1 - sprite->uv.v0;
    u = -amount->x * width;
    v = amount->y * height;
    if (u >= 0) {
        sprite->uv.u0 += u;
        sprite->uv.u1 += u;
    } else {
        sprite->uv.u0 += u + width;
        sprite->uv.u1 += u + width;
    }
    if (v >= 0) {
        sprite->uv.v0 += v;
        sprite->uv.v1 += v;
    } else {
        sprite->uv.v0 += v + height;
        sprite->uv.v1 += v + height;
    }
}

void Sprite_Move(Sprite *sprite, s32 x, s32 y) {
    if (sprite->flags & SPRITE_USED) {
        sprite->rect.x0 += x;
        sprite->rect.x1 += x;
        sprite->rect.y0 += y;
        sprite->rect.y1 += y;
    }
}

/* isStair: every sprite is moved one step further than the one before it. */
void Sprite_MoveAll(Sprite *sprite, u8 isStair, s32 x, s32 y) {
    s32 i;
    s32 dx;
    s32 dy;

    dx = x;
    dy = y;
    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        if (sprite[i].flags & SPRITE_USED) {
            sprite[i].rect.x0 += dx;
            sprite[i].rect.x1 += dx;
            sprite[i].rect.y0 += dy;
            sprite[i].rect.y1 += dy;
            if (isStair == 1) {
                dx += x;
                dy += y;
            }
        }
    }
}

void Sprite_Clear(Sprite *sprite, u8 isEnd) {
    sprite->flags = isEnd ? SPRITE_END : SPRITE_USED;
    SpriteRect_Set(&sprite->rect, 0, 0, 0, 0);
    SpriteUv_Set(&sprite->uv, 0, 0, 0, 0, 0);
    SpriteColor_Reset(&sprite->color);
}

void Sprite_ClearAll(Sprite *sprite, u8 isEnd) {
    s32 i;

    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        Sprite_Clear(&sprite[i], isEnd);
    }
}

/* A sprite of the size of its picture, in the corner or the middle of the screen. */
void Sprite_InitTexture(Sprite *sprite, u8 isCentered, SpriteTex *tex, s16 idx) {
    s32 x;
    s32 y;

    sprite->flags = SPRITE_USED;
    SpriteUv_SetWhole(&sprite->uv, tex, idx);
    if (isCentered) {
        x = (512 - sprite->uv.u1) >> 1;
        y = (448 - sprite->uv.v1) >> 1;
        sprite->rect.x0 = x;
        sprite->rect.y0 = y;
        sprite->rect.x1 = sprite->uv.u1 + x;
        sprite->rect.y1 = sprite->uv.v1 + y;
    } else {
        sprite->rect.x0 = 0;
        sprite->rect.x1 = sprite->uv.u1 - sprite->uv.u0;
        sprite->rect.y0 = 0;
        sprite->rect.y1 = sprite->uv.v1 - sprite->uv.v0;
    }
    SpriteColor_Reset(&sprite->color);
}

void Sprite_FitUv(Sprite *sprite, u8 isCentered) {
    s32 x;
    s32 y;

    sprite->flags = SPRITE_USED;
    if (isCentered) {
        x = (512 - sprite->uv.u1) >> 1;
        y = (448 - sprite->uv.v1) >> 1;
        sprite->rect.x0 = x;
        sprite->rect.y0 = y;
        sprite->rect.x1 = sprite->uv.u1 + x;
        sprite->rect.y1 = sprite->uv.v1 + y;
    } else {
        sprite->rect.x0 = 0;
        sprite->rect.y0 = 0;
        sprite->rect.x1 = sprite->uv.u1 - sprite->uv.u0;
        sprite->rect.y1 = sprite->uv.v1 - sprite->uv.v0;
    }
    SpriteColor_Reset(&sprite->color);
}

void Sprite_AddFlags(Sprite *sprite, u8 isSet, s32 flags) {
    if (isSet) {
        sprite->flags = flags;
    } else {
        sprite->flags |= flags;
    }
}

void Sprite_AddFlagsAll(Sprite *sprite, u8 isSet, s32 flags) {
    s32 i;

    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        Sprite_AddFlags(&sprite[i], isSet, flags);
    }
}

/* A value of 0 or less leaves that side as it is. The right side takes x0: a mistake of the original. */
void Sprite_SetCorners(Sprite *sprite, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (x0 > 0) {
        sprite->corner[0][0] = x0;
        sprite->corner[2][0] = x0;
    }
    if (x1 > 0) {
        sprite->corner[1][0] = x0;
        sprite->corner[3][0] = x0;
    }
    if (y0 > 0) {
        sprite->corner[0][1] = y0;
        sprite->corner[1][1] = y0;
    }
    if (y1 > 0) {
        sprite->corner[2][1] = y1;
        sprite->corner[3][1] = y1;
    }
}

void Sprite_SetCornersAll(Sprite *sprite, s16 x0, s16 y0, s16 x1, s16 y1) {
    s32 i;

    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        if (sprite[i].flags & SPRITE_USED) {
            Sprite_SetCorners(&sprite[i], x0, y0, x1, y1);
        }
    }
}

/* Puts a sprite on the other side of the screen; isY does nothing. */
void Sprite_Mirror(Sprite *sprite, u8 useCorners, u8 isX, u8 isY) {
    SpriteRect rect;
    s32 x;
    s32 width;

    if (useCorners) {
        if (isX) {
            x = 512 - sprite->corner[1][0];
            width = sprite->corner[1][0] - sprite->corner[0][0];
            sprite->corner[2][0] = x;
            sprite->corner[0][0] = x;
            sprite->corner[1][0] = x + width;
            sprite->corner[3][0] = x + width;
            if (!(sprite->flags & SPRITE_FLIP_U)) {
                sprite->flags |= SPRITE_FLIP_U;
            } else {
                sprite->flags &= ~SPRITE_FLIP_U;
            }
        }
    } else {
        rect = sprite->rect;
        if (isX) {
            sprite->rect.x0 = 512 - rect.x1;
            sprite->rect.x1 = sprite->rect.x0 + (rect.x1 - rect.x0);
            if (!(sprite->flags & SPRITE_FLIP_U)) {
                sprite->flags |= SPRITE_FLIP_U;
            } else {
                sprite->flags &= ~SPRITE_FLIP_U;
            }
        }
    }
}

void Sprite_MirrorNum(Sprite *sprite, u8 useCorners, u8 isX, u8 isY, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        if (sprite[i].flags & SPRITE_USED) {
            Sprite_Mirror(&sprite[i], useCorners, isX, isY);
        }
    }
}

void Sprite_ClearAlpha(Sprite *sprite, u8 useCorners) {
    u64 *packet;

    packet = VifList_Begin();
    packet[0] = 0x1000000000000005;
    packet[1] = 0xE;
    packet += 2;
    packet[0] = 0x44;
    packet[1] = GS_ALPHA_1;
    packet += 2;
    packet[0] = 0x30000;
    packet[1] = GS_TEST_1;
    packet += 2;
    packet[0] = 0;
    packet[1] = GS_FBA_1;
    packet += 2;
    packet[0] = 0x3F80000000000000;
    packet[1] = 1;
    packet += 2;
    if (useCorners) {
        packet[0] = 0x44;
        packet[1] = 0;
        packet += 2;
        packet[0] = 0x4400000000008001;
        packet[1] = 0x5555;
        packet += 2;
        packet[0] = SPRITE_XY(sprite->corner[0][0], Picture_GetY(sprite->corner[0][1]));
        packet[1] = SPRITE_XY(sprite->corner[1][0], Picture_GetY(sprite->corner[1][1]));
        packet += 2;
        packet[0] = SPRITE_XY(sprite->corner[2][0], Picture_GetY(sprite->corner[2][1]));
        packet[1] = SPRITE_XY(sprite->corner[3][0], Picture_GetY(sprite->corner[3][1]));
        packet += 2;
    } else {
        packet[0] = 0x46;
        packet[1] = 0;
        packet += 2;
        packet[0] = 0x2400000000008001;
        packet[1] = 0x55;
        packet += 2;
        packet[0] = ((u64)(sprite->rect.x0 + 0x700) << 4) | ((u64)((Picture_GetY(sprite->rect.y0) << 4) + 0x7200) << 16);
        packet[1] = ((u64)(sprite->rect.x1 + 0x700) << 4) | ((u64)((Picture_GetY(sprite->rect.y1) << 4) + 0x7200) << 16);
        packet += 2;
    }
    VifList_End(packet);
}

void Sprite_ClearScreenAlpha(void) {
    u64 *packet;
    u64 *tag;
    s32 x = 0;
    s32 i;

    packet = VifList_Begin();
    packet[0] = 0x1000000000000003;
    packet[1] = 0xE;
    packet += 2;
    packet[0] = 0x3F80000000000000;
    packet[1] = 1;
    packet += 2;
    packet[0] = 0x310000E0;
    packet[1] = GS_ZBUF_1;
    packet += 2;
    packet[0] = 0x46;
    packet[1] = 0;
    packet += 2;
    tag = packet;
    packet += 2;
    for (i = 0; i < 16; i++) {
        packet[0] = (u64)GS_X(x) | 0x72000000;
        packet[1] = (u64)GS_X(x + 32) | 0x8E000000;
        packet += 2;
        x += 32;
    }
    tag[0] = 0x2400000000008010;
    tag[1] = 0x55;
    packet[0] = 0x1000000000000002;
    packet[1] = 0xE;
    packet += 2;
    packet[0] = 0x3F80000080808080;
    packet[1] = 1;
    packet += 2;
    packet[0] = 0x1310000E0;
    packet[1] = GS_ZBUF_1;
    packet += 2;
    VifList_End(packet);
}

void Sprite_SetFlags(Sprite *sprite, s32 flags, u8 isAdded) {
    if (isAdded) {
        sprite->flags |= flags;
    } else {
        sprite->flags = flags;
    }
}

void Sprite_SetFlagsAll(Sprite *sprite, s32 flags, u8 isAdded) {
    s32 i;

    for (i = 0; !(sprite[i].flags & SPRITE_END); i++) {
        Sprite_SetFlags(&sprite[i], flags, isAdded);
    }
}

void Sprite_SetFlagsNum(Sprite *sprite, s32 flags, u8 isAdded, s32 num) {
    s32 i;

    for (i = 0; i < num; i++) {
        Sprite_SetFlags(&sprite[i], flags, isAdded);
    }
}
