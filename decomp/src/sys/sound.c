#include "common.h"
#include "battle/battle_work.h"
#include "game/save_data.h"
#include "sys/dma.h"
#include "sys/file.h"
#include "sys/sound.h"
#include "sys/spu_mem.h"

/* The banks of sound effects: what lies in the sound chip's memory and in that of the second processor. */

#define BANK_MAX 8
#define BANK_PLAYER1 3 /* guess: these two are exchanged when a fighter changes */
#define BANK_PLAYER2 4

/* Offsets in a bank, in bytes; the parts are those of Sony's sound library. */
#define BANK_BODY 1 /* the samples */
#define BANK_HEAD 2
#define BANK_SEQ 3
#define BANK_END 4
#define BANK_PART(bank, part) ((bank) + ((bank)[part] >> 2))

typedef struct {
    u32 body[BANK_MAX]; /* in the sound chip's memory */
    void *head[BANK_MAX];
    void *seq[BANK_MAX];
    s32 num;     /* 0x60 */
    s32 swapping; /* the bank that is being exchanged, or -1 */
    u32 *swapData;
    void *buf; /* where the samples stay on their way */
    s32 isSending; /* 0x70 */
} Sound; /* 0x74 */

extern Sound *gSound;

#define SOUND_BUF_SIZE 0x81800

/* From Sony's library. */
#define sceSifAllocIopHeap func_00336D60
#define sceSifFreeIopHeap func_00336EC8
#define sceSdRemote func_00314DC0
#define SD_VOICE_TRANS 0x80D0
#define SD_VOICE_TRANS_STATUS 0x80F0

void *sceSifAllocIopHeap(s32 size);
s32 sceSifFreeIopHeap(void *ptr);
s32 sceSdRemote(s32 mode, s32 func, ...);
void sceSdRemoteInit(void);
void func_00315148(s32 a);

void Sound_Init(void) {
    gSound = Mem_Alloc(sizeof(Sound));
    memset(gSound, 0, sizeof(Sound));
    gSound->buf = sceSifAllocIopHeap(SOUND_BUF_SIZE);
    gSound->swapping = -1;
    SpuMem_Init();
    sceSdRemoteInit();
    func_00315148(5);
    SndRpc_Init(1, 0x4000);
}

void Sound_Update(void) {
    SndRpc_SendQueue();
    if (gSound->swapping < 0) {
        return;
    }
    {
        if (gSound->isSending) {
            if (sceSdRemote(1, SD_VOICE_TRANS_STATUS, 1, 0) == 1) {
                gSound->isSending = 0;
                gSound->swapping = -1;
            }
        } else {
            Sound_SwapBank(gSound->swapping, gSound->swapData);
        }
    }
}

void Sound_SetStereo(s32 isStereo) {
    if (isStereo) {
        func_00297858(1);
        ADXT_SetOutputMono(0);
    } else {
        func_00297858(0);
        ADXT_SetOutputMono(1);
    }
}

void Sound_StopAll(void) {
    SndRpc_StopAll();
    gSound->swapping = -1;
    gSound->isSending = 0;
}

void Sound_LoadBank(s32 file, u32 *data) {
    Sound_LoadBankStep(file, data, 1);
}

void Sound_LoadBankStep(s32 file, u32 *data, s32 isWait) {
    u32 *bank = data;
    u32 body;
    void *head;
    void *seq;
    void *buf;
    s32 size;
    s32 headSize;
    s32 seqSize;

    if (data == NULL) {
        bank = File_Load(file);
    }
    /* Banks that will be exchanged get room for the largest. */
    if (gSound->num == 2 && (gBattle->flags & 0xB)) {
        size = 0x13800;
    } else if ((gSound->num == BANK_PLAYER1 || gSound->num == BANK_PLAYER2) && (gBattle->flags & 0xB)) {
        size = 0x73000;
    } else {
        size = bank[BANK_HEAD] - bank[BANK_BODY];
    }
    body = SpuMem_Alloc(size);
    buf = gSound->buf;
    Dma_SendIopWait(buf, BANK_PART(bank, BANK_BODY), bank[BANK_HEAD] - bank[BANK_BODY]);
    sceSdRemote(1, SD_VOICE_TRANS, 1, 0, buf, body, size);
    if (isWait) {
        sceSdRemote(1, SD_VOICE_TRANS_STATUS, 1, 1);
    }
    gSound->body[gSound->num] = body;
    if (gSound->num == 2 && (gBattle->flags & 0xB)) {
        headSize = 0x800;
    } else if ((gSound->num == BANK_PLAYER1 || gSound->num == BANK_PLAYER2) && (gBattle->flags & 0xB)) {
        headSize = 0x1000;
    } else {
        headSize = bank[BANK_SEQ] - bank[BANK_HEAD];
    }
    head = sceSifAllocIopHeap(headSize);
    Dma_SendIopWait(head, BANK_PART(bank, BANK_HEAD), bank[BANK_SEQ] - bank[BANK_HEAD]);
    gSound->head[gSound->num] = head;
    if (gSound->num == 2 && (gBattle->flags & 0xB)) {
        seqSize = 0x800;
    } else if ((gSound->num == BANK_PLAYER1 || gSound->num == BANK_PLAYER2) && (gBattle->flags & 0xB)) {
        seqSize = 0x800;
    } else {
        seqSize = bank[BANK_END] - bank[BANK_SEQ];
    }
    seq = sceSifAllocIopHeap(seqSize);
    Dma_SendIopWait(seq, BANK_PART(bank, BANK_SEQ), bank[BANK_END] - bank[BANK_SEQ]);
    gSound->seq[gSound->num] = seq;
    gSndArg.value[0] = body;
    gSndArg.value[1] = (s32)gSound->head[gSound->num];
    gSndArg.value[2] = (s32)gSound->seq[gSound->num];
    SndRpc_OpenBank();
    if (data == NULL) {
        Mem_Free(bank);
    }
    gSound->num++;
    data = NULL;
}

s32 Sound_IsSending(void) {
    return sceSdRemote(1, SD_VOICE_TRANS_STATUS, 1, 0);
}

s32 Sound_SwapBank(s32 bank, u32 *data) {
    u32 body;
    void *buf;
    s32 size;

    if (gSound->isSending) {
        return 1;
    }
    size = data[BANK_HEAD] - data[BANK_BODY];
    body = gSound->body[bank];
    buf = gSound->buf;
    Dma_SendIopWait(buf, BANK_PART(data, BANK_BODY), size);
    sceSdRemote(1, SD_VOICE_TRANS, 1, 0, buf, body, size);
    size = data[BANK_SEQ] - data[BANK_HEAD];
    Dma_SendIopWait(gSound->head[bank], BANK_PART(data, BANK_HEAD), size);
    size = data[BANK_END] - data[BANK_SEQ];
    Dma_SendIopWait(gSound->seq[bank], BANK_PART(data, BANK_SEQ), size);
    gSndArg.value[0] = body;
    gSndArg.value[1] = (s32)gSound->head[bank];
    gSndArg.value[2] = (s32)gSound->seq[bank];
    gSndArg.value[3] = bank;
    SndRpc_SwapBank();
    gSound->isSending = 1;
    return 1;
}

void Sound_FreeBank(void) {
    if (gSound->num) {
        gSound->num--;
        sceSifFreeIopHeap(gSound->head[gSound->num]);
        gSound->head[gSound->num] = NULL;
        sceSifFreeIopHeap(gSound->seq[gSound->num]);
        gSound->seq[gSound->num] = NULL;
        SndRpc_CloseBank();
    }
}

/* By the player's options. */
s32 Sound_ScaleVolume(s32 volume, s32 isVoice) {
    s32 level;
    s32 result;
    f32 scaled;

    if (isVoice) {
        level = gSaveData->voiceVolume;
    } else {
        level = gSaveData->seVolume;
    }
    if (level == 0) {
        return 0;
    }
    if (level == 9) {
        scaled = volume;
    } else {
        scaled = (f32)volume - (f32)volume * ((f32)(9 - level) / 10.0f);
    }
    result = scaled;
    if (result > 0x7F) {
        result = 0x7F;
    }
    if (result < 0) {
        result = 0;
    }
    return result;
}

void Sound_Play(s32 bank, s32 se, s32 volume, s32 pan, s32 e) {
    if (bank == BANK_PLAYER1 || bank == BANK_PLAYER2) {
        if (se < 37) {
            volume = Sound_ScaleVolume(volume, 1);
        } else {
            volume = Sound_ScaleVolume(volume, 0);
        }
    } else {
        volume = Sound_ScaleVolume(volume, 0);
    }
    if (gSound->swapping != bank) {
        SndRpc_Queue(bank, se, volume, pan, e);
    }
}

void Sound_RequestSwap(s32 bank, u32 *data) {
    gSound->swapping = bank;
    gSound->swapData = data;
}

/* Does the same as Sound_Update for the exchange. */
s32 Sound_IsSwapOver(void) {
    if (gSound->swapping >= 0) {
        if (gSound->isSending) {
            if (sceSdRemote(1, SD_VOICE_TRANS_STATUS, 1, 0) == 1) {
                gSound->isSending = 0;
                gSound->swapping = -1;
                return 1;
            }
        } else {
            Sound_SwapBank(gSound->swapping, gSound->swapData);
        }
        return 0;
    }
    return 1;
}

void func_00298130(s32 a, s32 b) {
    func_00297828(a, b);
    func_002978E0(b);
}

void func_00298158(s32 a) {
    func_00298130(a, 0x1F);
}

/* The bank's list of samples (VagInfo in Sony's format). */
u32 *SndBank_GetVagInfo(u32 *head) {
    return head + (head[12] >> 2);
}

s32 SndBank_GetLastVag(u32 *bank) {
    return SndBank_GetVagInfo(BANK_PART(bank, BANK_HEAD))[3];
}

/* An entry has 8 bytes: offset, rate, and in the byte at 6 bit 0 if the sample goes on until it is stopped. */
void SndBank_GetLoops(u32 *bank, u8 *isLoop) {
    u32 *info = SndBank_GetVagInfo(BANK_PART(bank, BANK_HEAD));
    s32 num = info[3];
    u8 *vag = (u8 *)(info + num + 5);
    s32 i;

    for (i = 0; i <= num; i++) {
        vag += 6;
        if (isLoop != NULL) {
            if (*vag & 1) {
                isLoop[i] = 1;
            } else {
                isLoop[i] = 0;
            }
        }
        vag += 2;
    }
}

void SndBank_SetLoopBits(u32 *bank, u8 *bits) {
    u8 isLoop[128];
    s32 num;
    s32 i;

    num = SndBank_GetLastVag(bank);
    SndBank_GetLoops(bank, isLoop);
    for (i = 0; i < num; i++) {
        if (isLoop[i] & 1) {
            bits[i / 8] |= 1 << (i % 8);
        }
    }
}
