#include "common.h"
#include "sys/file.h"
#include "sys/sound.h"

/* The calls to the sound driver on the second processor (SOUNDS.IRX). */

#define SND_RPC_ID 0x2000004

/* Numbers of the driver's functions. */
#define SND_RPC_INIT 0x10
#define SND_RPC_OPEN_BANK 0x20
#define SND_RPC_CLOSE_BANK 0x30
#define SND_RPC_PLAY 0x40
#define SND_RPC_SWAP_BANK 0x80
#define SND_RPC_STOP_ALL 0x100

/* From Sony's library. */
typedef struct {
    u8 unk0[0x24];
    void *serve;
} sceSifClientData; /* 0x28 */

#define sceSifBindRpc func_00332790
#define sceSifCallRpc func_00332970
#define sceSifCheckStatRpc func_00332B70

s32 sceSifBindRpc(sceSifClientData *client, u32 id, u32 mode);
s32 sceSifCallRpc(sceSifClientData *client, u32 func, u32 mode, void *send, s32 sendSize, void *recv, s32 recvSize,
                  void (*end)(void *), void *arg);
s32 sceSifCheckStatRpc(sceSifClientData *client);

typedef struct {
    s32 result[0x10]; /* the driver's answer */
    sceSifClientData client; /* 0x40 */
    SndArg next;             /* 0x68: the sounds of this picture */
} SndRpc; /* 0x168 */

extern SndRpc *gSndRpc;

/* Sends the pointer's address, not what it points to. */
s32 SndRpc_CallPointer(s32 func, void *arg) {
    gSndArg.value[0] = (s32)arg;
    FlushCache(0);
    sceSifCallRpc(&gSndRpc->client, func, 0, &gSndArg, sizeof(SndArg), gSndRpc, 0x40, NULL, NULL);
    return gSndRpc->result[0];
}

s32 SndRpc_CallNoWait(s32 func, void *arg) {
    FlushCache(0);
    sceSifCallRpc(&gSndRpc->client, func, 1, arg, sizeof(SndArg), gSndRpc, 0x40, NULL, NULL);
    return gSndRpc->result[0];
}

s32 SndRpc_Call(s32 func, void *arg) {
    FlushCache(0);
    sceSifCallRpc(&gSndRpc->client, func, 0, arg, sizeof(SndArg), gSndRpc, 0x40, NULL, NULL);
    return gSndRpc->result[0];
}

s32 SndRpc_IsBusy(void) {
    return sceSifCheckStatRpc(&gSndRpc->client);
}

s32 SndRpc_Init(s32 a, s32 b) {
    s32 i;

    gSndRpc = Mem_Alloc(sizeof(SndRpc));
    memset(gSndRpc, 0, sizeof(SndRpc));
    sceSifInitRpc(0);
    while (1) {
        sceSifBindRpc(&gSndRpc->client, SND_RPC_ID, 0);
        if (gSndRpc->client.serve != NULL) {
            break;
        }
        i = 10000;
        while (i--) {
        }
    }
    gSndArg.value[1] = a;
    gSndArg.value[2] = b;
    return SndRpc_Call(SND_RPC_INIT, &gSndArg);
}

s32 SndRpc_OpenBank(void) {
    return SndRpc_Call(SND_RPC_OPEN_BANK, &gSndArg);
}

s32 SndRpc_SwapBank(void) {
    return SndRpc_Call(SND_RPC_SWAP_BANK, &gSndArg);
}

s32 SndRpc_CloseBank(void) {
    return SndRpc_CallPointer(SND_RPC_CLOSE_BANK, &gSndArg);
}

void SndRpc_Queue(s32 bank, s32 se, s32 volume, s32 pan, s32 e) {
    if (gSndRpc->next.queue.num < SND_QUEUE_MAX) {
        gSndRpc->next.queue.bank[gSndRpc->next.queue.num] = bank;
        gSndRpc->next.queue.se[gSndRpc->next.queue.num] = se;
        gSndRpc->next.queue.volume[gSndRpc->next.queue.num] = volume;
        gSndRpc->next.queue.pan[gSndRpc->next.queue.num] = pan;
        gSndRpc->next.queue.unk82[gSndRpc->next.queue.num] = e;
        gSndRpc->next.queue.num++;
    }
}

void SndRpc_SendQueue(void) {
    if (gSndRpc->next.queue.num) {
        gSndArg.queue = gSndRpc->next.queue;
        SndRpc_Call(SND_RPC_PLAY, &gSndArg);
        memset(&gSndRpc->next, 0, sizeof(SndArg));
    }
}

s32 func_00297828(s32 a, s32 b) {
    gSndArg.value[0] = a;
    gSndArg.value[3] = b;
    return SndRpc_Call(0x50, &gSndArg);
}

s32 func_00297858(s32 a) {
    gSndArg.value[0] = a;
    return SndRpc_Call(0x60, &gSndArg);
}

s32 func_00297880(s32 a) {
    gSndArg.value[0] = a;
    return SndRpc_Call(0x70, &gSndArg);
}

void SndRpc_StopAll(void) {
    memset(&gSndRpc->next, 0, sizeof(SndArg));
    SndRpc_Call(SND_RPC_STOP_ALL, &gSndArg);
}

s32 func_002978E0(s32 a) {
    gSndArg.value[3] = a;
    return SndRpc_Call(0x200, &gSndArg);
}
