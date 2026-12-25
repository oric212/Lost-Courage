#include "common.h"
#include "gfx/camera.h"
#include "gfx/gfx_reg.h"
#include "gfx/picture.h"
#include "gfx/poly.h"
#include "menu/film_tex.h"
#include "sys/file.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/* Films as a texture (include/menu/film_tex.h). The decoder gives a picture in strips of 16 columns. */

#define FILM_STRIPS_SIZE 0x12D400 /* 40 strips of 480 lines with their headers */
#define STRIP_HEAD 0x60
#define STRIP_END 0x20

enum { FILM_TEX_IDLE, FILM_TEX_STARTS, FILM_TEX_RUNS };

/* The game's double buffer (GfxScreen in src/gfx/gfx_frame.c). */
typedef struct {
    u8 db[0x230];
    s32 field;
    s32 frame;
    u8 unk238[0x18];
} FilmScreen; /* 0x250 */

typedef struct {
    u32 word[8];
} StripEnd; /* 0x20 */

typedef struct {
    u32 word[24];
} StripHead; /* 0x60 */

typedef struct {
    u32 word[12];
} SendHead; /* 0x30 */

/* Six settings of the graphics chip. */
typedef struct {
    GS_PACKET_HEAD;
    GS_REG(alpha);
    GS_REG(zbuf);
    GS_REG(test);
    GS_REG(tex1);
    GS_REG(colclamp);
    GS_REG(clamp);
} DrawPacket; /* 0x80 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag; /* 0x10 */
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    PacketVtx vtx[4]; /* 0x30 */
} FilmQuad; /* 0x90 */

FilmTex *gFilmTex = NULL;

extern u8 *D_0038B950; /* the strips of the picture, as packets */
extern FilmScreen D_003B0850;

void mwPlyInitSfdFx(MWS_PLY_INIT_SFD *init);
void mwPlyFinishSfdFx(void);
s32 mwPlyCalcWorkCprmSfd(MWS_PLY_CPRM_SFD *cprm);
MWPLY mwPlyCreateSofdec(MWS_PLY_CPRM_SFD *cprm);
void mwPlyDestroy(MWPLY ply);
void mwPlySetFrmSync(MWPLY ply, s32 isOn);
void mwPlyPause(MWPLY ply, s32 isOn);
s32 mwPlyGetStat(MWPLY ply);
void mwPlyGetCurFrm(MWPLY ply, MWS_PLY_FRM *frm);
void mwPlyRelCurFrm(MWPLY ply);
void mwPlyStartAfs(MWPLY ply, s32 part, s32 file);
void mwPlyStartAfsLp(MWPLY ply, s32 part, s32 file);
void mwPlySetOutVol(MWPLY ply, s32 volume);
s32 mwPlyGetOutVol(MWPLY ply);
void func_002B7210(MWPLY ply); /* mwPlyStop (guess) */
void func_002B26C0(s32 a);
void func_002EF360(void);

void LineTimer_Start(void);
void GsReg_ShowBuffer(s32 field, s32 isOn);
void sceGsSwapDBuff(void *db, s32 frame);
void *memcpy(void *dst, const void *src, u32 size); /* memcpy */
s32 Picture_GetY(s32 y);
void func_00312710(s32 *out, f32 *in); /* to whole numbers */
void func_00312F18(s32 *out, VuMtx mtx, f32 *in, s32 mode); /* sceVu0RotTransPers (guess) */

void FilmTex_Create(FilmTexPlayer *player);
void FilmTex_Destroy(FilmTexPlayer *player);
void FilmTex_Step(FilmTexPlayer *player);
void FilmTex_DrawPlayer(FilmTexPlayer *player);
s32 FilmTex_BuildStrips(u8 *image, s32 width, s32 height);
void FilmTex_SendStrips(s32 size, s32 width, s32 height, s32 addr);
void FilmTex_DrawSprite(f32 *pos, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD, u32 width, u32 height, f32 s0,
                        f32 t0, f32 s1, f32 t1, f32 s2, f32 t2, f32 s3, f32 t3, s32 unused, u32 scale, f32 angle,
                        s32 unused2, s32 isAdded, PictureEntry *tex);
void FilmTex_DrawQuad(f32 *posA, f32 *posB, f32 *posC, f32 *posD, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD,
                      f32 s0, f32 t0, f32 s1, f32 t1, f32 s2, f32 t2, f32 s3, f32 t3, s32 unused, s32 unused2,
                      s32 isAdded, PictureEntry *tex);
void FilmTex_DrawScreen(f32 *posA, f32 *posB, f32 *posC, f32 *posD, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD,
                        f32 s0, f32 t0, f32 s1, f32 t1, f32 s2, f32 t2, f32 s3, f32 t3, s32 unused, s32 unused2,
                        s32 isAdded, PictureEntry *tex);
void FilmTex_WriteQuad(s32 *posA, s32 *posB, s32 *posC, s32 *posD, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD,
                       f32 *stA, f32 *stB, f32 *stC, f32 *stD, u64 tex0, s32 unused, s32 isAdded);

#define INIT_FILM()                                    \
    gFilmTex = Mem_Alloc(sizeof(FilmTex));             \
    memset(gFilmTex, 0, sizeof(FilmTex));              \
    D_0038B950 = Mem_Alloc(FILM_STRIPS_SIZE);          \
    memset(D_0038B950, 0, FILM_STRIPS_SIZE);           \
    memset(&gFilmTex->init, 0, sizeof(gFilmTex->init)); \
    gFilmTex->init.vhz = 59.94f;                       \
    gFilmTex->init.disp_cycle = 1;                     \
    gFilmTex->init.disp_latency = 1;                   \
    gFilmTex->init.dec_svr = 0;                        \
    mwPlyInitSfdFx(&gFilmTex->init)

#define FREE(ptr)      \
    if (ptr != NULL) { \
        Mem_Free(ptr); \
        ptr = NULL;    \
    }

#define EACH_PLAYER(func)                \
    for (i = 0; i < FILM_TEX_NUM; i++) { \
        func(&gFilmTex->player[i]);      \
    }

void FilmTex_Init(void) {
    s32 i;

    INIT_FILM();
    EACH_PLAYER(FilmTex_Create)
}

void FilmTex_Term(void) {
    s32 i;

    for (i = 0; i < FILM_TEX_NUM; i++) {
        mwPlyDestroy(gFilmTex->player[i].ply);
    }
    mwPlyFinishSfdFx();
    EACH_PLAYER(FilmTex_Destroy)
    FREE(D_0038B950)
    FREE(gFilmTex)
}

void FilmTex_InitB(void) {
    s32 i;

    INIT_FILM();
    func_002B26C0(0);
    EACH_PLAYER(FilmTex_Create)
}

void FilmTex_TermB(void) {
    s32 i;

    for (i = 0; i < FILM_TEX_NUM; i++) {
        mwPlyDestroy(gFilmTex->player[i].ply);
    }
    func_002B26C0(1);
    mwPlyFinishSfdFx();
    EACH_PLAYER(FilmTex_Destroy)
    FREE(D_0038B950)
    FREE(gFilmTex)
}

void FilmTex_Update(void) {
    s32 i;

    ((s32 (*)(void))ADXM_ExecMain)(); /* returns a value */
    EACH_PLAYER(FilmTex_Step)
}

/* The same as Gfx_ShowFrame. */
void FilmTex_ShowFrame(void) {
    LineTimer_Start();
    sceGsSwapDBuff(&D_003B0850.db, D_003B0850.frame);
    GsReg_ShowBuffer(D_003B0850.field, 1);
    sceGsSyncPath(0, 0);
}

void FilmTex_WaitVsync(void) {
    sceGsSyncPath(0, 0);
    func_002EF360();
    D_003B0850.frame++;
}

void FilmTex_Draw(void) {
    s32 i;

    EACH_PLAYER(FilmTex_DrawPlayer)
}

#define SET_VEC(vec, x, y, z, w) \
    (vec)[0] = (x);              \
    (vec)[1] = (y);              \
    (vec)[2] = (z);              \
    (vec)[3] = (w)

#define ONE 1.0f
#define WHITE 128.0f

/* Makes a film ready; FilmTex_Start lets it run. */
FilmTexPlayer *FilmTex_Prepare(FilmTexParam *param) {
    FilmTexPlayer *player = FilmTex_GetPlayer();
    VuVec st[4];
    VuVec color[4];

    if (player == NULL) {
        return NULL;
    }
    player->param = *param;
    player->part = param->file < FILE_PART1_FIRST ? 0 : 1;
    player->param.file = param->file < FILE_PART1_FIRST ? param->file : param->file - FILE_PART1_FIRST;
    player->state = FILM_TEX_IDLE;
    player->wait = 2;
    player->stripSize = 0;
    mwPlyPause(player->ply, 1);
    FilmTex_SetVolume(player, player->param.volume);
    SET_VEC(st[0], 0.0f, 0.0f, ONE, ONE);
    SET_VEC(st[1], ONE, 0.0f, ONE, ONE);
    SET_VEC(st[2], 0.0f, ONE, ONE, ONE);
    SET_VEC(st[3], ONE, ONE, ONE, ONE);
    SET_VEC(color[0], WHITE, WHITE, WHITE, WHITE);
    SET_VEC(color[1], WHITE, WHITE, WHITE, WHITE);
    SET_VEC(color[2], WHITE, WHITE, WHITE, WHITE);
    SET_VEC(color[3], WHITE, WHITE, WHITE, WHITE);
    FilmTex_SetSt(player, st[0], st[1], st[2], st[3]);
    FilmTex_SetColor(player, color[0], color[1], color[2], color[3]);
    return player;
}

FilmTexPlayer *FilmTex_PrepareB(FilmTexParam *param) {
    FilmTexPlayer *player = FilmTex_GetPlayer();
    VuVec st[4];
    VuVec color[4];

    if (player == NULL) {
        return NULL;
    }
    player->param = *param;
    player->part = param->file < FILE_PART1_FIRST ? 0 : 1;
    player->param.file = param->file < FILE_PART1_FIRST ? param->file : param->file - FILE_PART1_FIRST;
    player->state = FILM_TEX_IDLE;
    player->wait = 2;
    player->stripSize = 0;
    mwPlyPause(player->ply, 1);
    FilmTex_SetVolume(player, player->param.volume);
    SET_VEC(st[0], 0.0f, 0.0f, ONE, ONE);
    SET_VEC(st[1], ONE, 0.0f, ONE, ONE);
    SET_VEC(st[2], 0.0f, ONE, ONE, ONE);
    SET_VEC(st[3], ONE, ONE, ONE, ONE);
    SET_VEC(color[0], WHITE, WHITE, WHITE, WHITE);
    SET_VEC(color[1], WHITE, WHITE, WHITE, WHITE);
    SET_VEC(color[2], WHITE, WHITE, WHITE, WHITE);
    SET_VEC(color[3], WHITE, WHITE, WHITE, WHITE);
    FilmTex_SetSt(player, st[0], st[1], st[2], st[3]);
    FilmTex_SetColor(player, color[0], color[1], color[2], color[3]);
    return player;
}

void FilmTex_Create(FilmTexPlayer *player) {
    MWS_PLY_CPRM_SFD *cprm = &player->cprm;

    memset(cprm, 0, sizeof(MWS_PLY_CPRM_SFD));
    player->cprm.compo_mode = 0;
    player->cprm.ftype = 1;
    player->cprm.max_bps = 8000000;
    player->cprm.max_width = 640;
    player->cprm.max_height = 480;
    player->cprm.nfrm_pool_wk = 3;
    player->cprm.max_stm = 4;
    player->cprm.reserve[0] = 0;
    player->cprm.wksize = mwPlyCalcWorkCprmSfd(cprm);
    player->cprm.work = Mem_Alloc(player->cprm.wksize);
    player->ply = mwPlyCreateSofdec(cprm);
    mwPlySetFrmSync(player->ply, 0);
    mwPlyPause(player->ply, 1);
}

void FilmTex_Destroy(FilmTexPlayer *player) {
    FREE(player->cprm.work)
}

FilmTexPlayer *FilmTex_GetPlayer(void) {
    s32 i;

    for (i = 0; i < FILM_TEX_NUM; i++) {
        FilmTexPlayer *player = &gFilmTex->player[i];

        mwPlyGetStat(player->ply);
        return player;
    }
    return NULL;
}

/* The film pauses for its first two pictures. */
void FilmTex_Step(FilmTexPlayer *player) {
    s32 stat = mwPlyGetStat(player->ply);

    if (player->state == FILM_TEX_STARTS) {
        if (stat == MWSFD_STAT_PLAYING) {
            player->wait--;
        }
        if (player->wait <= 0) {
            mwPlyPause(player->ply, 0);
            player->state = FILM_TEX_RUNS;
        }
    }
    if (stat == MWSFD_STAT_PLAYEND) {
        do {
            func_002B7210(player->ply);
        } while (0);
    }
}

/* Takes the film's present picture, if there is a new one. */
#define TAKE_PICTURE(player)                                                                       \
    mwPlyGetCurFrm((player)->ply, &(player)->frm);                                                 \
    if ((player)->frm.bufadr != NULL) {                                                            \
        (player)->stripSize =                                                                      \
            FilmTex_BuildStrips((player)->frm.bufadr, (player)->frm.width, (player)->frm.height); \
        mwPlyRelCurFrm((player)->ply);                                                             \
    }

s32 FilmTex_Send(FilmTexPlayer *player, s32 addr) {
    if (player == NULL) {
        return 0;
    }
    TAKE_PICTURE(player)
    if (mwPlyGetStat(player->ply) != MWSFD_STAT_PLAYING) {
        return 0;
    }
    FilmTex_SendStrips(player->stripSize, player->frm.width, player->frm.height, addr);
    return 1;
}

/* Goes on with the last picture when the film is over. */
s32 FilmTex_SendAlways(FilmTexPlayer *player, s32 addr) {
    s32 stat;

    if (player == NULL) {
        return 0;
    }
    TAKE_PICTURE(player)
    stat = mwPlyGetStat(player->ply);
    if (stat == 2 || stat == 3 || stat == 0) {
        FilmTex_SendStrips(player->stripSize, player->frm.width, player->frm.height, addr);
        return 1;
    }
    return 0;
}

#define ST_UNIT (1.0f / 1024.0f)
/* 1024 x 1024, with alpha */
#define FILM_TEX0(addr, width) ((u64)(addr) | ((u64)((width) / 64) << 14) | 0x6A8000000)
#define FILM_ST(player)                                                                            \
    (player)->st[0][0] * ST_UNIT, (player)->st[0][1] * ST_UNIT, (player)->st[1][0] * ST_UNIT,       \
    (player)->st[1][1] * ST_UNIT, (player)->st[2][0] * ST_UNIT, (player)->st[2][1] * ST_UNIT,       \
    (player)->st[3][0] * ST_UNIT, (player)->st[3][1] * ST_UNIT

void FilmTex_DrawPlayer(FilmTexPlayer *player) {
    PictureEntry tex;
    s32 stat;

    if (player == NULL) {
        return;
    }
    stat = mwPlyGetStat(player->ply);
    if (stat != MWSFD_STAT_PLAYING) {
        return;
    }
    TAKE_PICTURE(player)
    stat = mwPlyGetStat(player->ply);
    if (stat != MWSFD_STAT_PLAYING) {
        return;
    }
    memset(&tex, 0, sizeof(tex));
    FilmTex_SendStrips(player->stripSize, player->frm.width, player->frm.height, player->param.addr);
    tex.tex0 = FILM_TEX0(player->param.addr, player->frm.width);
    switch (player->param.shape) {
    case FILM_TEX_SPRITE:
        FilmTex_DrawSprite(player->pos[0], player->color[0], player->color[1], player->color[2], player->color[3],
                           player->width, player->height, FILM_ST(player), 0, 0x1000, 0.0f, 0, 0, &tex);
        break;
    case FILM_TEX_QUAD:
        FilmTex_DrawQuad(player->pos[0], player->pos[1], player->pos[2], player->pos[3], player->color[0],
                         player->color[1], player->color[2], player->color[3], FILM_ST(player), 0, 0, 0, &tex);
        break;
    case FILM_TEX_SCREEN:
        FilmTex_DrawScreen(player->pos[0], player->pos[1], player->pos[2], player->pos[3], player->color[0],
                           player->color[1], player->color[2], player->color[3], FILM_ST(player), 0, 0, 0, &tex);
        break;
    }
}

void FilmTex_Start(FilmTexPlayer *player) {
    if (player == NULL) {
        return;
    }
    if (mwPlyGetStat(player->ply) == MWSFD_STAT_PLAYING) {
        func_002B7210(player->ply);
    }
    player->state = FILM_TEX_STARTS;
    player->wait = 2;
    if (player->param.isLoop) {
        mwPlyStartAfsLp(player->ply, player->part, player->param.file);
    } else {
        mwPlyStartAfs(player->ply, player->part, player->param.file);
    }
}

void FilmTex_Stop(FilmTexPlayer *player) {
    if (player != NULL) {
        func_002B7210(player->ply);
    }
}

void FilmTex_SetVolume(FilmTexPlayer *player, s32 volume) {
    if (player != NULL) {
        if (volume > 0) {
            volume = 0;
        }
        if (volume < -960) {
            volume = -960;
        }
        mwPlySetOutVol(player->ply, volume);
    }
}

s32 FilmTex_GetVolume(FilmTexPlayer *player) {
    if (player == NULL) {
        return 0;
    }
    return mwPlyGetOutVol(player->ply);
}

s32 FilmTex_GetStat(FilmTexPlayer *player) {
    if (player == NULL) {
        return MWSFD_STAT_ERROR;
    }
    return mwPlyGetStat(player->ply);
}

void FilmTex_SetSt(FilmTexPlayer *player, f32 *a, f32 *b, f32 *c, f32 *d) {
    if (player != NULL) {
        sceVu0CopyVector(player->st[0], a);
        sceVu0CopyVector(player->st[1], b);
        sceVu0CopyVector(player->st[2], c);
        sceVu0CopyVector(player->st[3], d);
    }
}

void FilmTex_SetPos(FilmTexPlayer *player, f32 *a, f32 *b, f32 *c, f32 *d) {
    if (player != NULL) {
        sceVu0CopyVector(player->pos[0], a);
        sceVu0CopyVector(player->pos[1], b);
        sceVu0CopyVector(player->pos[2], c);
        sceVu0CopyVector(player->pos[3], d);
    }
}

void FilmTex_SetColor(FilmTexPlayer *player, f32 *a, f32 *b, f32 *c, f32 *d) {
    if (player != NULL) {
        sceVu0CopyVector(player->color[0], a);
        sceVu0CopyVector(player->color[1], b);
        sceVu0CopyVector(player->color[2], c);
        sceVu0CopyVector(player->color[3], d);
    }
}

void FilmTex_SendLockDepth(void);
void FilmTex_SendResetDraw(void);

void FilmTex_LockDepth(void) {
    FilmTex_SendLockDepth();
}

void FilmTex_ResetDraw(void) {
    FilmTex_SendResetDraw();
}

#define LOW(value) (u32)(value)
#define HIGH(value) (u32)((u64)(value) >> 32)
#define TRXPOS(x) ((u64)(x) << 32)
#define TRXREG(width, height) ((u64)(width) | ((u64)(height) << 32))

#ifdef NON_MATCHING
/* 3 of 179 instructions: the stores of head.word[0] and [3] stand at other places among the 24. With [3] set behind the
   initialiser as well only [0] is left: the original stores it first, here it comes behind the values. */
/* Writes each strip of a picture as a packet of its own; returns the size of one. */
s32 FilmTex_BuildStrips(u8 *image, s32 width, s32 height) {
    u32 dataSize = height * 64;
    u32 size = dataSize + STRIP_HEAD + STRIP_END;
    StripEnd end = { { 0x8001, 0x10000000, 0xE, 0, 0, 0, 0x3F, 0 } };
    StripHead head = { { 0, 0, 0, 0x50000000 + size / 16 - 1, 0x8003, 0x10000000, 0xE, 0, 0, 0, 0x51, 0,
                         LOW(TRXREG(16, height)), HIGH(TRXREG(16, height)), 0x52, 0, 0, 0, 0x53, 0,
                         0, 0x8000000, 0, 0 } };
    s32 i;
    s32 from = 0;
    s32 to = 0;

    head.word[20] = 0x8000 | (dataSize / 16);
    for (i = 0; i < width / 16; i++) {
        head.word[8] = LOW(TRXPOS(i * 16));
        head.word[9] = HIGH(TRXPOS(i * 16));
        *(StripHead *)(D_0038B950 + to) = head;
        memcpy(D_0038B950 + to + STRIP_HEAD, image + from, dataSize);
        from += dataSize;
        *(StripEnd *)(D_0038B950 + (to + dataSize) + STRIP_HEAD) = end;
        to += size;
    }
    return size;
}
#else
__asm__(".section .rodata\n"
        ".globl D_004217D8\nD_004217D8: .word 0x8001, 0x10000000, 0xE, 0, 0, 0, 0x3F, 0\n"
        ".text\n");
INCLUDE_ASM("asm/nonmatchings/menu/film_tex", FilmTex_BuildStrips);
#endif

void FilmTex_SendStrips(s32 size, s32 width, s32 height, s32 addr) {
    SendHead head = { { 0x10000002, 0, 0, 0x50000002, 0x8001, 0x10000000, 0xE, 0, 0, 0, 0x50, 0 } };
    s32 i;
    s32 offset;

    if (size <= 0) {
        return;
    }
    GsReg_FlushTex();
    if (addr < 0) {
        return;
    }
    offset = 0;
    for (i = 0; i < width / 16; i++) {
        u64 value = ((u64)addr << 32) | ((u64)(width / 64) << 48);

        head.word[8] = LOW(value);
        head.word[9] = HIGH(value);
        VifList_Add(&head, sizeof(head));
        VifList_AddRef(D_0038B950 + offset, size);
        offset += size;
    }
}

void FilmTex_SendLockDepth(void) {
    DrawPacket packet = { GS_HEAD(7), GS_SET(GS_ALPHA_1, 0x44, 0), GS_SET(GS_ZBUF_1, 0x310000E0, 1),
                          GS_SET(GS_TEST_1, 0x30000, 0), GS_SET(GS_TEX1_1, 0x60, 0), GS_SET(GS_COLCLAMP, 1, 0),
                          GS_SET(GS_CLAMP_1, 5, 0) };

    VifList_Add(&packet, sizeof(packet));
}

void FilmTex_SendResetDraw(void) {
    DrawPacket packet = { GS_HEAD(7), GS_SET(GS_ALPHA_1, 0x44, 0), GS_SET(GS_ZBUF_1, 0x310000E0, 0),
                          GS_SET(GS_TEST_1, 0x70000, 0), GS_SET(GS_TEX1_1, 0, 0), GS_SET(GS_COLCLAMP, 1, 0),
                          GS_SET(GS_CLAMP_1, 5, 0) };

    VifList_Add(&packet, sizeof(packet));
}

#define FILM_SCREEN_MAX 0xFFEF

static s32 FilmTex_IsOffScreen(s32 x, s32 y, s32 z) {
    if (z <= 0) {
        return 1;
    }
    if (x > FILM_SCREEN_MAX) {
        return 1;
    }
    if (x <= 0) {
        return 1;
    }
    if (y > FILM_SCREEN_MAX) {
        return 1;
    }
    if (y <= 0) {
        return 1;
    }
    return 0;
}

#define FILM_PI 3.14159265f
#define FILM_TWO_PI 6.2831853f

/* The same as Mathf_WrapAngle. */
f32 FilmTex_WrapAngle(f32 angle) {
    if (angle >= FILM_PI) {
        angle -= abs((s32)((angle - FILM_PI) / FILM_TWO_PI)) * FILM_TWO_PI + FILM_TWO_PI;
    } else if (angle <= -FILM_PI) {
        angle += abs((s32)((angle + FILM_PI) / FILM_TWO_PI)) * FILM_TWO_PI + FILM_TWO_PI;
    }
    return angle;
}

/* Draws the quad unless one of its corners is off the screen. */
#define DRAW_CORNERS()                                                                                         \
    {                                                                                                          \
        s32 x0 = screen[0][0], y0 = screen[0][1], z0 = screen[0][2];                                           \
                                                                                                               \
        if (!FilmTex_IsOffScreen(x0, y0, z0)) {                                                                \
            s32 x1 = screen[1][0], y1 = screen[1][1], z1 = screen[1][2];                                       \
                                                                                                               \
            if (!FilmTex_IsOffScreen(x1, y1, z1)) {                                                            \
                s32 x2 = screen[2][0], y2 = screen[2][1], z2 = screen[2][2];                                   \
                                                                                                               \
                if (!FilmTex_IsOffScreen(x2, y2, z2)) {                                                        \
                    s32 x3 = screen[3][0], y3 = screen[3][1], z3 = screen[3][2];                               \
                                                                                                               \
                    if (!FilmTex_IsOffScreen(x3, y3, z3)) {                                                    \
                        VuVec st[4];                                                                           \
                        IVec4 pos[4];                                                                          \
                                                                                                               \
                        SET_VEC(pos[0], x0, y0, z0, 0);                                                        \
                        SET_VEC(pos[1], x1, y1, z1, 0);                                                        \
                        SET_VEC(pos[2], x2, y2, z2, 0);                                                        \
                        SET_VEC(pos[3], x3, y3, z3, 0);                                                        \
                        SET_VEC(st[0], s0, t0, ONE, ONE);                                                      \
                        SET_VEC(st[1], s1, t1, ONE, ONE);                                                      \
                        SET_VEC(st[2], s2, t2, ONE, ONE);                                                      \
                        SET_VEC(st[3], s3, t3, ONE, ONE);                                                      \
                        FilmTex_WriteQuad(pos[0], pos[1], pos[2], pos[3], colorA, colorB, colorC, colorD, st[0], \
                                          st[1], st[2], st[3], tex->tex0, 1, isAdded);                         \
                    }                                                                                          \
                }                                                                                              \
            }                                                                                                  \
        }                                                                                                      \
    }

/* A rectangle at `pos` that faces the camera. The unit of `scale` is 1 / 4096, that of the sizes 1 / 16. */
void FilmTex_DrawSprite(f32 *pos, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD, u32 width, u32 height, f32 s0,
                        f32 t0, f32 s1, f32 t1, f32 s2, f32 t2, f32 s3, f32 t3, s32 unused, u32 scale, f32 angle,
                        s32 unused2, s32 isAdded, PictureEntry *tex) {
    IVec4 screen[4];
    VuVec quad[4];
    VuMtx turn;
    VuMtx view;
    f32 unit;

    sceVu0UnitMatrix(turn);
    sceVu0RotMatrixZ(turn, turn, FilmTex_WrapAngle(angle));
    sceVu0InversMatrix(view, gCamera->view);
    view[3][0] = 0.0f;
    view[3][1] = 0.0f;
    view[3][2] = 0.0f;
    unit = scale * (1.0f / 4096.0f) * (1.0f / 16.0f);
    SET_VEC(quad[0], -(width * unit), -(height * unit), 0.0f, 1.0f);
    SET_VEC(quad[1], width * unit, -(height * unit), 0.0f, 1.0f);
    SET_VEC(quad[2], -(width * unit), height * unit, 0.0f, 1.0f);
    SET_VEC(quad[3], width * unit, height * unit, 0.0f, 1.0f);
    sceVu0MulMatrix(turn, view, turn);
    sceVu0ApplyMatrix(quad[0], turn, quad[0]);
    sceVu0ApplyMatrix(quad[1], turn, quad[1]);
    sceVu0ApplyMatrix(quad[2], turn, quad[2]);
    sceVu0ApplyMatrix(quad[3], turn, quad[3]);
    sceVu0AddVector(quad[0], quad[0], pos);
    sceVu0AddVector(quad[1], quad[1], pos);
    sceVu0AddVector(quad[2], quad[2], pos);
    sceVu0AddVector(quad[3], quad[3], pos);
    func_00312F18(screen[0], gCamera->toScreen, quad[0], 1);
    func_00312F18(screen[1], gCamera->toScreen, quad[1], 1);
    func_00312F18(screen[2], gCamera->toScreen, quad[2], 1);
    func_00312F18(screen[3], gCamera->toScreen, quad[3], 1);
    DRAW_CORNERS()
}

void FilmTex_DrawQuad(f32 *posA, f32 *posB, f32 *posC, f32 *posD, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD,
                      f32 s0, f32 t0, f32 s1, f32 t1, f32 s2, f32 t2, f32 s3, f32 t3, s32 unused, s32 unused2,
                      s32 isAdded, PictureEntry *tex) {
    IVec4 screen[4];

    func_00312F18(screen[0], gCamera->toScreen, posA, 1);
    func_00312F18(screen[1], gCamera->toScreen, posB, 1);
    func_00312F18(screen[2], gCamera->toScreen, posC, 1);
    func_00312F18(screen[3], gCamera->toScreen, posD, 1);
    DRAW_CORNERS()
}

#define TO_SCREEN(pos)                             \
    (pos)[0] = ((pos)[0] << 4) + 0x7000;           \
    (pos)[1] = (Picture_GetY((pos)[1]) << 4) + 0x7200; \
    (pos)[2] = 0xFFFFFF

void FilmTex_DrawScreen(f32 *posA, f32 *posB, f32 *posC, f32 *posD, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD,
                        f32 s0, f32 t0, f32 s1, f32 t1, f32 s2, f32 t2, f32 s3, f32 t3, s32 unused, s32 unused2,
                        s32 isAdded, PictureEntry *tex) {
    IVec4 screen[4];

    func_00312710(screen[0], posA);
    func_00312710(screen[1], posB);
    func_00312710(screen[2], posC);
    func_00312710(screen[3], posD);
    TO_SCREEN(screen[0]);
    TO_SCREEN(screen[1]);
    TO_SCREEN(screen[2]);
    TO_SCREEN(screen[3]);
    DRAW_CORNERS()
}

#define SET_COLOR(vtx, color, st) \
    (vtx).r = (color)[0];         \
    (vtx).g = (color)[1];         \
    (vtx).b = (color)[2];         \
    (vtx).a = (color)[3];         \
    (vtx).q = (st)[2]

#define SET_ST(vtx, st) \
    (vtx).s = (st)[0];  \
    (vtx).t = (st)[1]

#define SET_POS(vtx, pos) \
    (vtx).x = (pos)[0];   \
    (vtx).y = (pos)[1];   \
    (vtx).z = (pos)[2];   \
    (vtx).f = 0xFF

void FilmTex_WriteQuad(s32 *posA, s32 *posB, s32 *posC, s32 *posD, f32 *colorA, f32 *colorB, f32 *colorC, f32 *colorD,
                       f32 *stA, f32 *stB, f32 *stC, f32 *stD, u64 tex0, s32 unused, s32 isAdded) {
    FilmQuad quad;
    u64 *pkt;
    u64 alpha = 0x44;

    if (isAdded) {
        alpha = 0x48;
    }
    pkt = VifList_Begin();
    pkt[0] = 0x1000000000000001;
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = alpha;
    pkt[1] = GS_ALPHA_1;
    pkt += 2;
    VifList_End(pkt);
    pkt = VifList_Begin();
    memset(&quad, 0, sizeof(quad));
    quad.prim = 0x5C;
    quad.tag = PACKET_TAG(8);
    quad.gifTag = 0xE400000000008001;
    quad.gifRegs = 0x42142142142160;
    SET_COLOR(quad.vtx[0], colorA, stA);
    SET_COLOR(quad.vtx[1], colorB, stB);
    SET_COLOR(quad.vtx[2], colorC, stC);
    SET_COLOR(quad.vtx[3], colorD, stD);
    quad.tex0 = tex0;
    SET_ST(quad.vtx[0], stA);
    SET_ST(quad.vtx[1], stB);
    SET_ST(quad.vtx[2], stC);
    SET_ST(quad.vtx[3], stD);
    SET_POS(quad.vtx[0], posA);
    SET_POS(quad.vtx[1], posB);
    SET_POS(quad.vtx[2], posC);
    SET_POS(quad.vtx[3], posD);
    memcpy(pkt, &quad.gifTag, (u16)quad.tag * 16);
    VifList_End((u8 *)pkt + (u16)quad.tag * 16);
}
