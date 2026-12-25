#ifndef SYS_SOUND_H
#define SYS_SOUND_H

#include "types.h"

/* Sound effects: banks of sounds, played by the game's own driver on the second processor (SOUNDS.IRX). */

/* The sounds to start, collected over a picture. */
#define SND_QUEUE_MAX 32
typedef struct {
    u8 num;
    u8 bank[SND_QUEUE_MAX];
    u8 se[SND_QUEUE_MAX];
    u8 volume[SND_QUEUE_MAX];
    u8 pan[SND_QUEUE_MAX];
    s16 unk82[SND_QUEUE_MAX];
} SndQueue; /* 0xC2 */

/* What is sent with a call to the driver. */
typedef union {
    s32 value[0x40];
    SndQueue queue;
} SndArg; /* 0x100 */

extern SndArg gSndArg;

/* snd_rpc.c: the calls to the driver. */
s32 SndRpc_CallPointer(s32 func, void *arg);
s32 SndRpc_CallNoWait(s32 func, void *arg);
s32 SndRpc_Call(s32 func, void *arg);
s32 SndRpc_IsBusy(void);
s32 SndRpc_Init(s32 a, s32 b);
s32 SndRpc_OpenBank(void);
s32 SndRpc_SwapBank(void);
s32 SndRpc_CloseBank(void);
void SndRpc_Queue(s32 bank, s32 se, s32 volume, s32 pan, s32 e);
void SndRpc_SendQueue(void);
s32 func_00297828(s32 a, s32 b);
s32 SndRpc_SetStereo(s32 a);
s32 func_00297880(s32 a);
void SndRpc_StopAll(void);
s32 func_002978E0(s32 a);

/* sound.c */
void Sound_Init(void);
void Sound_Update(void); /* once a picture */
void Sound_SetStereo(s32 isStereo);
void Sound_StopAll(void);
void Sound_LoadBank(s32 file, u32 *data);                 /* `data` or, if NULL, the file with that number */
void Sound_LoadBankStep(s32 file, u32 *data, s32 isWait); /* guess */
s32 Sound_IsSending(void);
s32 Sound_SwapBank(s32 bank, u32 *data); /* 1 */
void Sound_FreeBank(void); /* the last one */
s32 Sound_ScaleVolume(s32 volume, s32 isSe);
void Sound_Play(s32 bank, s32 se, s32 volume, s32 pan, s32 e);
void Sound_RequestSwap(s32 bank, u32 *data);
s32 Sound_IsSwapOver(void);
void func_00298130(s32 a, s32 b);
void func_00298158(s32 a);
u32 *SndBank_GetVagInfo(u32 *head);
s32 SndBank_GetLastVag(u32 *bank);
void SndBank_GetLoops(u32 *bank, u8 *isLoop);
void SndBank_SetLoopBits(u32 *bank, u8 *bits);

#endif
