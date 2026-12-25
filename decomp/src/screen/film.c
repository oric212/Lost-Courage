#include "common.h"
#include "game/save_data.h"
#include "screen/film.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"

#define SCREEN_WIDTH 512
#define SCREEN_HEIGHT 448
#define FADE_FULL 0x80
#define FADE_END 0x90
#define FADE_STEP 8

/* Registers of the display circuits. */
#define GS_DISPFB1 ((volatile u64 *)0x12000070)
#define GS_DISPLAY1 ((volatile u64 *)0x12000080)
#define GS_DISPFB2 ((volatile u64 *)0x12000090)
#define GS_DISPLAY2 ((volatile u64 *)0x120000A0)
#define GS_BGCOLOR ((volatile u64 *)0x120000D0)
#define GS_CSR ((volatile u64 *)0x12001000)

/* Sony's double buffer: two display settings, two drawing settings with their clearing. */
typedef struct {
    u8 disp[2][0x28];
    u8 draw0[0xF0]; /* 0x50 */
    u8 draw1[0xF0]; /* 0x140 */
} __attribute__((aligned(16))) sceGsDBuff; /* 0x230 */

typedef struct {
    u8 unk0[0x60];
} __attribute__((aligned(16))) sceGsClear;

typedef struct {
    u8 unk0[0x60];
} __attribute__((aligned(16))) sceGsLoadImage;

typedef struct {
    f32 vhz;
    s32 disp_cycle;
    s32 disp_latency;
    s32 dec_svr;
    s32 reserve[4];
} MWS_PLY_INIT_SFD;

typedef struct {
    s32 ftype;
    s32 max_bps;
    s32 max_width;
    s32 max_height;
    s32 nfrm_pool_wk;
    s32 max_stm;
    void *work;
    s32 wksize;
    s32 compo_mode;
    s32 reserve[3];
} MWS_PLY_CPRM_SFD; /* 0x30 */

typedef struct {
    u8 *bufadr;
    s32 unk4;
    s32 unk8;
    s32 width;
    s32 height;
    u8 unk14[0x7C];
} MWS_PLY_FRM; /* 0x90 */

typedef struct MwPlyObj *MWPLY;
#define MWSFD_STAT_PLAYEND 3
#define MWSFD_STAT_ERROR 4

enum { FILM_FADE_IN = 1, FILM_FADE_OUT = 2 };

void mwPlyInitSfdFx(MWS_PLY_INIT_SFD *iprm);
s32 mwPlyCalcWorkCprmSfd(MWS_PLY_CPRM_SFD *cprm);
MWPLY mwPlyCreateSofdec(MWS_PLY_CPRM_SFD *cprm);
void mwPlySetOutVol(MWPLY ply, s32 vol);
void func_002B6E50(MWPLY ply, const char *name);
void func_002B7BD8(void);
void mwPlyGetCurFrm(MWPLY ply, MWS_PLY_FRM *frm);
void mwPlyRelCurFrm(MWPLY ply);
s32 mwPlyGetStat(MWPLY ply);
void mwPlyDestroy(MWPLY ply);
void mwPlyFinishSfdFx(void);

s32 Adx_BgmVolume(void);
void func_0028BDA0(void);
void *sceDmaGetChan(s32 id);
void sceDmaSend(void *chan, void *tag);
void sceGsSetDefClear(sceGsClear *clear, s32 ztest, s32 x, s32 y, s32 w, s32 h, s32 r, s32 g, s32 b, s32 a, s32 z);
void sceGsSwapDBuff(void *db, s32 id);
void sceGsSetDefLoadImage(sceGsLoadImage *li, s16 dbp, s16 dbw, s16 dpsm, s16 x, s16 y, s16 w, s16 h);
void sceGsExecLoadImage(sceGsLoadImage *li, void *image);
s32 File_VblankCallback(s32 a);

void Gfx_ShowFrame(void);
void Gfx_WaitFrame(void);
void GsReg_SetZbuf(s32 a, s32 b);
void GsReg_FillRect(s32 x, s32 y, s32 w, s32 h, s32 a, u64 color);
void func_0028B090(void);
void func_0028B218(void);

/* The packet that lays a black square over the picture. */
typedef struct {
    u32 dmaTag[4];
    u64 gifTag0[2]; /* 0x10 */
    u64 alpha[2];
    u64 gifTag1[2]; /* 0x30 */
    u32 color0[4];
    u32 pos0[4]; /* 0x50 */
    u32 color1[4];
    u32 pos1[4]; /* 0x70 */
    u32 dmaEnd[4];
    u32 unk90[0x1C];
} __attribute__((aligned(16))) FilmFade; /* 0x100 */

s32 func_0024B7F0(s32 n) {
    return (n - 1) * 2500;
}

void Film_InitScreen(void) {
    sceGsDBuff db;
    sceGsClear clear;

    sceGsResetGraph(0, 1, 2, 0);
    sceGsSetDefClear(&clear, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 0, 0);
    sceGsSetDefDBuff(&db, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 2, 0x30, 1);
    FlushCache(0);
    sceGsSwapDBuff(&db, 0);
    sceGsSyncVCallback(File_VblankCallback);
}

void Film_ResetScreen(void) {
    sceGsDBuff db;
    sceGsClear clear;

    sceGsSetDefDBuff(&db, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 2, 0x31, 1);
    FlushCache(0);
    sceGsPutDrawEnv(db.draw0);
    sceGsSyncPath(0, 0);
    sceGsPutDrawEnv(db.draw1);
    sceGsSyncPath(0, 0);
    sceGsResetGraph(0, 1, 2, 1);
    sceGsSetDefClear(&clear, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 0, 0);
    sceGsSetDefDBuff(&db, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 2, 0x30, 1);
    FlushCache(0);
    sceGsSwapDBuff(&db, 0);
    sceGsSyncVCallback(File_VblankCallback);
}

/* Sends a picture to the screen's memory in strips of 16 pixels, as the decoder lays them out. */
void Film_SendPicture(u8 *image, s32 width, s32 height) {
    sceGsLoadImage li;
    s32 i;
    s32 h = height > 512 ? 512 : height;

    for (i = 0; i < width / 16; i++) {
        sceGsSetDefLoadImage(&li, 0, width / 64, 0, i * 16, 0, 16, h);
        FlushCache(0);
        sceGsExecLoadImage(&li, image + i * height * 64);
    }
    sceGsSyncPath(0, 0);
}

void Film_Play(const char *name) {
    FilmFade packet;
    MWS_PLY_INIT_SFD iprm;
    MWS_PLY_CPRM_SFD cprm;
    MWS_PLY_FRM frm;
    void *chan;
    MWPLY ply;
    s32 state = FILM_FADE_IN;
    s32 fade = FADE_FULL;
    s32 field;

    chan = sceDmaGetChan(2);
    Film_InitScreen();
    memset(&iprm, 0, sizeof(iprm));
    iprm.vhz = 59.94f;
    iprm.disp_cycle = 1;
    iprm.disp_latency = 0;
    iprm.dec_svr = 0;
    mwPlyInitSfdFx(&iprm);
    memset(&cprm, 0, sizeof(cprm));
    cprm.compo_mode = 0;
    cprm.ftype = 1;
    cprm.max_bps = 6000000;
    cprm.max_width = 640;
    cprm.max_height = 480;
    cprm.nfrm_pool_wk = 2;
    cprm.max_stm = 1;
    cprm.wksize = mwPlyCalcWorkCprmSfd(&cprm);
    cprm.work = Mem_Alloc(cprm.wksize);
    ply = mwPlyCreateSofdec(&cprm);
    mwPlySetOutVol(ply, Adx_BgmVolume());
    func_002B6E50(ply, name);
    while (1) {
        s32 stat;
        s32 x;
        s32 y;

        func_002B7BD8();
        func_0028BDA0();
        field = (*GS_CSR >> 13) & 1;
        if (field == 0) {
            mwPlyGetCurFrm(ply, &frm);
            if (frm.bufadr != NULL) {
                Film_SendPicture(frm.bufadr, frm.width, frm.height);
                mwPlyRelCurFrm(ply);
            }
        }
        y = gSaveData->screenY * 2 + 50;
        x = gSaveData->screenX * 4 + 636;
        *GS_DISPFB2 = 0x1000;
        *GS_DISPLAY2 = (u64)x | ((u64)y << 12) | 0x1BF9FF02000000;
        *GS_DISPFB1 = 0x1000;
        *GS_DISPLAY1 = (u64)x | ((u64)(y + 1) << 12) | 0x1BF9FF02000000;
        *GS_BGCOLOR = 0;
        if (field == 0) {
            s32 alpha = fade > FADE_FULL ? FADE_FULL : fade;

            *(u128 *)packet.dmaTag = 0;
            packet.dmaTag[0] = 0x10000007;
            packet.gifTag0[1] = 0xE;
            packet.gifTag0[0] = 0x1000000000000001;
            packet.alpha[0] = 0x44;
            packet.alpha[1] = 0x42;
            packet.gifTag1[0] = 0x4023400000008001;
            packet.gifTag1[1] = 0x4141;
            packet.color0[0] = 0;
            packet.color0[1] = 0;
            packet.color0[2] = 0;
            packet.color0[3] = alpha;
            packet.pos0[0] = 0x700;
            packet.pos0[1] = 0x720;
            packet.pos0[2] = 16;
            packet.pos0[3] = 0;
            packet.color1[0] = 0;
            packet.color1[1] = 0;
            packet.color1[2] = 0;
            packet.color1[3] = alpha;
            packet.pos1[0] = 0x900;
            packet.pos1[1] = 0x8E0;
            packet.pos1[2] = 16;
            packet.pos1[3] = 0;
            *(u128 *)packet.dmaEnd = 0;
            packet.dmaEnd[0] = 0x70000000;
            FlushCache(0);
            sceDmaSend(chan, &packet);
            sceGsSyncPath(0, 0);
        }
        stat = mwPlyGetStat(ply);
        if (stat == MWSFD_STAT_PLAYEND || stat == MWSFD_STAT_ERROR) {
            state = FILM_FADE_OUT;
        }
        if (gPad[0].pressed & 8) {
            state = FILM_FADE_OUT;
        }
        if (fade > FADE_END) {
            break;
        }
        if (state == FILM_FADE_IN) {
            if (fade != 0) {
                fade -= FADE_STEP;
            }
        }
        if (state == FILM_FADE_OUT) {
            fade += FADE_STEP;
        }
        ADXM_ExecMain();
    }
    mwPlyDestroy(ply);
    mwPlyFinishSfdFx();
    if (cprm.work != NULL) {
        Mem_Free(cprm.work);
        cprm.work = NULL;
    }
    Film_ResetScreen();
}

/* Clears the screen. */
void Film_ClearScreen(void) {
    Gfx_ShowFrame();
    func_0028B090();
    GsReg_SetZbuf(0xE0, 1);
    GsReg_FillRect(0x700, 0x720, SCREEN_WIDTH, SCREEN_HEIGHT, 1, 0x3F80000000000000);
    GsReg_SetZbuf(0xE0, 0);
    Gfx_WaitFrame();
    func_0028B218();
}

void Film_PlayOpening(void) {
    Film_Play("zs2usop.sfd");
    Film_ClearScreen();
    Film_ClearScreen();
}

void Film_PlayEnding(void) {
    Film_ClearScreen();
    Film_Play("zs2used.sfd");
    Film_ClearScreen();
    Film_ClearScreen();
}
