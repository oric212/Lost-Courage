#ifndef SYS_MWPLY_H
#define SYS_MWPLY_H

#include "types.h"

/* CRI's Sofdec player, as far as the game uses it. */

typedef struct {
    f32 vhz;
    s32 disp_cycle;
    s32 disp_latency;
    s32 dec_svr;
    s32 reserve[4];
} MWS_PLY_INIT_SFD; /* 0x20 */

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

#define MWSFD_STAT_STOP 0
#define MWSFD_STAT_PLAYING 2
#define MWSFD_STAT_PLAYEND 3
#define MWSFD_STAT_ERROR 4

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

#endif
