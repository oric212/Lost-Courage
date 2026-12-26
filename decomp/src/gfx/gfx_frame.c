#include "common.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/gs.h"
#ifdef BT2_PC
#include "sys/pad.h"
#endif

/* Start-up of the graphics chip and the change of its two frame buffers. */

/* The registers of a display setting and of a drawing setting, as Sony's library lays them out. */
typedef struct {
    u64 pmode, smode2, dispfb, display, bgcolor;
} GsDispEnv; /* 0x28 */

typedef struct {
    u64 value;
    u64 reg;
} GsReg;

typedef struct {
    u64 tag[2];
    GsReg frame1, zbuf1, xyoffset1, scissor1, prmodecont, colclamp, dthe, test1;
} GsDrawEnv1; /* 0x90 */

typedef struct {
    GsReg testa, prim, rgbaq, xyz2a, xyz2b, testb;
} GsClear;

typedef struct {
    GsDispEnv disp[2];
    GsDrawEnv1 draw0; /* 0x50 */
    GsClear clear0;
    GsDrawEnv1 draw1; /* 0x140 */
    GsClear clear1;
} GsDBuff; /* 0x230 */

typedef struct {
    GsDBuff db;
    s32 field; /* 0x230: 1 when the even field is shown */
    s32 frame; /* 0x234: frames since the start */
    u8 unk238[0x18];
} GfxScreen; /* 0x250 */

extern GfxScreen gGfxState;

void Curtain_Step(void);
void VifList_Reset(void);
void Dma_SendGifWait(void *packet, s32 num);
void LineTimer_Init(void);
void LineTimer_Start(void);
void LineTimer_Wait(void);
void GsReg_ShowBuffer(s32 field, s32 isOn);
s32 File_VblankCallback(s32 cause);
void sceGsSwapDBuff(void *db, s32 frame);

void Gfx_InitQueue(void) {
    u64 packet[] = {
        0x1000000000008003, 0xE,
        0, 0x49,
        0, 8,
        0, 9,
    };

    Dma_SendGifWait(packet, 4);
    memset(&gGfxState, 0, sizeof(GfxScreen));
    LineTimer_Init();
}

void Gfx_InitBuffers(void) {
    sceGsResetGraph(0, 1, 2, 0);
    sceGsSetDefDBuff(&gGfxState.db, 0, 512, 448, 3, 0x31, 1);
    gGfxState.db.clear1.xyz2a.value = gGfxState.db.clear0.xyz2a.value = 0x72007000;
    gGfxState.db.clear1.xyz2b.value = gGfxState.db.clear0.xyz2b.value = 0x8E009000;
    gGfxState.db.clear1.rgbaq.value = gGfxState.db.clear0.rgbaq.value = 0x3F80000000000000;
    gGfxState.db.disp[0].dispfb = 0x1000;
    gGfxState.db.draw0.frame1.value = 0x80000;
    gGfxState.db.disp[1].dispfb = 0x1070;
    gGfxState.db.draw1.frame1.value = 0x80070;
    gGfxState.db.draw1.xyoffset1.value = gGfxState.db.draw0.xyoffset1.value = 0x720000007000;
    gGfxState.db.draw1.scissor1.value = gGfxState.db.draw0.scissor1.value = 0x1BF000001FF0000;
    gGfxState.db.draw1.zbuf1.value = gGfxState.db.draw0.zbuf1.value = 0x310000E0;
    FlushCache(0);
    sceGsSyncVCallback(File_VblankCallback);
}

void Gfx_InitField(void) {
    gGfxState.field = sceGsSyncV(0) == 0;
}

void Gfx_ShowFrame(void) {
    LineTimer_Start();
    sceGsSwapDBuff(&gGfxState.db, gGfxState.frame);
    GsReg_ShowBuffer(gGfxState.field, 1);
    sceGsSyncPath(0, 0);
}

void Gfx_WaitFrame(void) {
    Curtain_Step();
    sceGsSyncPath(0, 0);
    LineTimer_Wait();
    gGfxState.field = sceGsSyncV(0) == 0;
    gGfxState.frame++;
}

void Gfx_WaitVsync(void) {
    sceGsSyncPath(0, 0);
    gGfxState.field = sceGsSyncV(0) == 0;
    gGfxState.frame++;
#ifdef BT2_PC
    Pad_UpdateAfterVsync();
#endif
}

void Gfx_EndFrame(void) {
    VifList_Reset();
    Gfx_ShowFrame();
    Gfx_WaitFrame();
}
