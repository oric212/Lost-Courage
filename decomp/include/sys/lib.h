#ifndef SYS_LIB_H
#define SYS_LIB_H

#include "types.h"

/* Library functions the game calls: only what is needed so far. */

s32 sceOpen(const char *name, s32 flags);
s32 sceClose(s32 fd);
s32 sceLseek(s32 fd, s32 offset, s32 where);
s32 sceRead(s32 fd, void *buf, s32 size);
void FlushCache(s32 mode);
void sceSifInitRpc(s32 mode);
s32 sceSifLoadModule(const char *path, s32 argSize, const char *args);
s32 sceSifRebootIop(const char *path);
s32 sceSifSyncIop(void);
void sceSifInitIopHeap(void);
void sceFsReset(void);
s32 sceCdInit(s32 mode);
s32 sceCdMmode(s32 media);

typedef struct {
    u8 stat, second, minute, hour, pad, day, month, year;
} sceCdCLOCK;
s32 sceCdReadClock(sceCdCLOCK *clock);

void sceGsResetGraph(s32 mode, s32 inter, s32 omode, s32 ffmode);
void sceGsResetPath(void);
void sceGsSetDefDBuff(void *db, s32 psm, s32 w, s32 h, s32 ztest, s32 zpsm, s32 clear);
void sceGsPutDrawEnv(void *giftag);
s32 sceGsSyncV(s32 mode);
s32 sceGsSyncPath(s32 mode, s32 timeout);
void *sceGsSyncVCallback(s32 (*func)(s32));

s32 GetThreadId(void);
s32 ChangeThreadPriority(s32 id, s32 priority);

void *malloc(u32 size);
void *memset(void *dst, s32 value, u32 size);
void srand(u32 seed);
s32 rand(void);

/* CRI ADX: files in AFS archives (partitions) and streamed sound. */
typedef struct AdxfObj *ADXF;
typedef struct AdxtObj *ADXT;
#define ADXF_STAT_READEND 3

s32 ADXF_LoadPartitionNw(s32 ptid, const char *fname, const char *dir, void *ptinfo);
s32 ADXF_GetPtStat(s32 ptid);
ADXF ADXF_Open(const char *fname, void *atr);
ADXF ADXF_OpenAfs(s32 ptid, s32 flid);
void ADXF_Close(ADXF adxf);
s32 ADXF_ReadNw(ADXF adxf, s32 nsct, void *buf);
s32 ADXF_Stop(ADXF adxf);
s32 ADXF_GetFsizeSct(ADXF adxf);
s32 ADXF_GetStat(ADXF adxf);
void ADXM_SetCbErr(void (*func)(void *, char *), void *obj);
void ADXM_SetupThrd(void *priorities);
void ADXM_ExecVint(s32 mode);
void ADXM_ExecMain(void);
void ADXPS2_SetupDvdFs(void *param);
void ADXPS2_LoadFcacheDvd(void *param);
void ADXT_Init(void);
ADXT ADXT_Create(s32 maxChannels, void *work, s32 size);
void ADXT_Stop(ADXT adxt);
s32 ADXT_GetStat(ADXT adxt);
void ADXT_SetOutPan(ADXT adxt, s32 channel, s32 pan);
void ADXT_SetOutVol(ADXT adxt, s32 volume);
s32 ADXT_GetOutVol(ADXT adxt);
void ADXT_SetSvrFreq(ADXT adxt, s32 freq);
void ADXT_SetReloadSct(ADXT adxt, s32 sectors);
void ADXT_Pause(ADXT adxt, s32 on);
void ADXT_SetOutputMono(s32 on);
void ADXT_StartAfs(ADXT adxt, s32 ptid, s32 flid);

#endif
