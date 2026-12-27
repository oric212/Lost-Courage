#include "common.h"
#include "sys/file.h"

/* The file layer: two AFS archives on the disc, read through CRI ADXF; one blocking and two step-wise loaders. */

typedef struct {
    char *rootDir;
    s32 unk4;
    s32 unk8;
    s32 unkC;
    s32 unk10;
} AdxDvdFsParam;

typedef struct {
    char *fname;
    s32 numDir;
    void *work;
    s32 numEntry;
} AdxFcacheParam;

extern AdxDvdFsParam gAdxDvdFsParam;
extern AdxFcacheParam gAdxFcacheParam;

/* Three words per file: sectors, buffer, id; three times -1 ends the list. */
extern s32 gFileQueue[0x186];

/* Vertical blank callback. */
s32 File_VblankCallback(s32 cause) {
    ADXM_ExecVint(0);
#ifndef BT2_PC /* there the runtime ends the interrupt */
    __asm__ volatile("sync.l; ei");
#endif
    return 0;
}

/* CRI's error callback: the retail game ignores errors. */
void File_AdxErrorCallback(void *obj, char *msg) {
}

#define PART_OF(id) ((id) < FILE_PART1_FIRST ? 0 : 1)
#define INDEX_OF(id) ((id) < FILE_PART1_FIRST ? (id) : (id) - FILE_PART1_FIRST)

/* Starts CRI's libraries, opens the first archive and creates the sound players. */
void File_Init(void) {
    s32 i;

    memset(&gAdxDvdFsParam, 0, sizeof(gAdxDvdFsParam));
    gAdxDvdFsParam.rootDir = "data/";
    ADXPS2_SetupDvdFs(&gAdxDvdFsParam);
    memset(&gAdxFcacheParam, 0, sizeof(gAdxFcacheParam));
    gAdxFcacheParam.fname = "zs2us.dir";
    gAdxFcacheParam.numDir = 16;
    gAdxFcacheParam.numEntry = 400;
    gAdxFcacheParam.work = malloc(400);
    ADXPS2_LoadFcacheDvd(&gAdxFcacheParam);
    ADXT_Init();
    ADXM_SetupThrd(NULL);
    sceGsSyncVCallback(File_VblankCallback);
    ADXM_SetCbErr(File_AdxErrorCallback, NULL);
    gFilePartInfo[0] = Mem_Alloc(0x6880);
    gFilePartId[0] = 0;
    ADXF_LoadPartitionNw(0, "zs2us_1.afs", NULL, gFilePartInfo[0]);
    while (ADXF_GetPtStat(gFilePartId[0]) != 3) {
        ADXM_ExecMain();
    }
    gFilePartInfo[1] = Mem_Alloc(0xFD04);
    gAdxBgm = ADXT_Create(2, Mem_Alloc(0x659E4), 0x659E4);
    ADXT_SetReloadSct(gAdxBgm, 40);
    gAdxMap = ADXT_Create(2, Mem_Alloc(0x299E4), 0x299E4);
    ADXT_SetReloadSct(gAdxMap, 20);
    gAdxVoice = ADXT_Create(2, Mem_Alloc(0x301E4), 0x301E4);
    ADXT_SetReloadSct(gAdxVoice, 40);
    for (i = 0; i < 2; i++) {
        gAdxSe[i] = ADXT_Create(2, Mem_Alloc(0x301E4), 0x301E4);
        ADXT_SetReloadSct(gAdxSe[i], 40);
    }
    ADXT_SetSvrFreq(gAdxBgm, 30);
    ADXT_SetSvrFreq(gAdxMap, 30);
    ADXT_SetSvrFreq(gAdxVoice, 30);
    for (i = 0; i < 2; i++) {
        ADXT_SetSvrFreq(gAdxSe[i], 30);
    }
}

/* Starts reading the second archive's directory. */
s32 File_LoadPartition1(s32 part) {
    gFilePartId[part] = 1;
    return ADXF_LoadPartitionNw(1, "zs2us_2.afs", NULL, gFilePartInfo[part]);
}

s32 File_WaitPartition(s32 part) {
    while (ADXF_GetPtStat(gFilePartId[part]) != 3) {
        ADXM_ExecMain();
    }
    return 1;
}

/* The same, giving up after 2400 rounds. */
void File_WaitPartitionTimeout(s32 part) {
    s32 i;

    for (i = 0; i < 2400; i++) {
        if (ADXF_GetPtStat(gFilePartId[part]) == 3) {
            break;
        }
        ADXM_ExecMain();
    }
}

/* File_Init without opening an archive: used after the disc was changed or the drive reset. */
void File_InitNoPartition(void) {
    s32 i;

    memset(&gAdxDvdFsParam, 0, sizeof(gAdxDvdFsParam));
    gAdxDvdFsParam.rootDir = "data/";
    ADXPS2_SetupDvdFs(&gAdxDvdFsParam);
    memset(&gAdxFcacheParam, 0, sizeof(gAdxFcacheParam));
    gAdxFcacheParam.fname = "zs2us.dir";
    gAdxFcacheParam.numDir = 16;
    gAdxFcacheParam.numEntry = 400;
    gAdxFcacheParam.work = malloc(400);
    ADXPS2_LoadFcacheDvd(&gAdxFcacheParam);
    ADXT_Init();
    ADXM_SetupThrd(NULL);
    sceGsSyncVCallback(File_VblankCallback);
    ADXM_SetCbErr(File_AdxErrorCallback, NULL);
    gAdxBgm = ADXT_Create(2, Mem_Alloc(0x659E4), 0x659E4);
    ADXT_SetReloadSct(gAdxBgm, 40);
    gAdxMap = ADXT_Create(2, Mem_Alloc(0x299E4), 0x299E4);
    ADXT_SetReloadSct(gAdxMap, 20);
    gAdxVoice = ADXT_Create(2, Mem_Alloc(0x301E4), 0x301E4);
    ADXT_SetReloadSct(gAdxVoice, 40);
    for (i = 0; i < 2; i++) {
        gAdxSe[i] = ADXT_Create(2, Mem_Alloc(0x301E4), 0x301E4);
        ADXT_SetReloadSct(gAdxSe[i], 40);
    }
    ADXT_SetSvrFreq(gAdxBgm, 30);
    ADXT_SetSvrFreq(gAdxMap, 30);
    ADXT_SetSvrFreq(gAdxVoice, 30);
    for (i = 0; i < 2; i++) {
        ADXT_SetSvrFreq(gAdxSe[i], 30);
    }
}

/* Opens the first archive, the part File_InitNoPartition leaves out. */
void File_LoadPartition0(void) {
    gFilePartInfo[0] = Mem_Alloc(0x6880);
    gFilePartId[0] = 0;
    ADXF_LoadPartitionNw(0, "zs2us_1.afs", NULL, gFilePartInfo[0]);
    while (ADXF_GetPtStat(gFilePartId[0]) != 3) {
        ADXM_ExecMain();
    }
    gFilePartInfo[1] = Mem_Alloc(0xFD04);
}

/* The original declares these here: they follow File_Init's "data/" in small data. */
s32 gFileState = 0;
ADXF gFileHandle = NULL;
s32 gFileSectors = 0;
void *gFileBuf = NULL;
s32 gFileQueuePos = 0;
s32 gFileQueueState = 0;

/* Reads a whole file into a new buffer and waits for it. */
void *File_Load(s32 id) {
    s32 stat;

    gFileHandle = ADXF_OpenAfs(gFilePartId[PART_OF(id)], INDEX_OF(id));
    gFileSectors = ADXF_GetFsizeSct(gFileHandle);
    gFileBuf = Mem_Alloc(gFileSectors * FILE_SECTOR);
    ADXF_ReadNw(gFileHandle, gFileSectors, gFileBuf);
    do {
        stat = ADXF_GetStat(gFileHandle);
        ADXM_ExecMain();
    } while (stat != ADXF_STAT_READEND);
    ADXF_Close(gFileHandle);
    gFileHandle = NULL;
    return gFileBuf;
}

/* One step of loading a file, into `buf` or a new buffer. Returns the buffer once it is loaded, before that 0. */
s32 File_LoadStep(s32 id, void *buf, s32 restart) {
    if (restart) {
        gFileState = 0;
        gFileHandle = NULL;
        gFileSectors = 0;
    }
    switch (gFileState) {
    case 0:
        gFileHandle = ADXF_OpenAfs(gFilePartId[PART_OF(id)], INDEX_OF(id));
        gFileSectors = ADXF_GetFsizeSct(gFileHandle);
        if (buf != NULL) {
            gFileBuf = buf;
        } else {
            gFileBuf = Mem_Alloc(gFileSectors * FILE_SECTOR);
        }
        gFileState++;
        break;
    case 1:
        if (ADXF_ReadNw(gFileHandle, gFileSectors, gFileBuf) == gFileSectors) {
            gFileState++;
        }
        break;
    case 2:
        if (ADXF_GetStat(gFileHandle) == ADXF_STAT_READEND) {
            ADXF_Close(gFileHandle);
            gFileHandle = NULL;
            gFileState++;
        }
        break;
    case 3:
        return (s32)gFileBuf;
    }
    return 0;
}

/* Drops the file being read and empties the queue. */
void File_ResetQueue(void) {
    if (gFileHandle != NULL) {
        ADXF_Stop(gFileHandle);
        ADXF_Close(gFileHandle);
    }
    memset(gFileQueue, 0, sizeof(gFileQueue));
    gFileState = 0;
    gFileHandle = NULL;
    gFileSectors = 0;
    gFileQueuePos = 0;
    gFileQueueState = 0;
}

/* Puts a file into the queue; its size is looked up at once, for the buffer. Returns the buffer. */
void *File_QueueAdd(s32 id, void *buf, s32 restart) {
    void *dst;

    if (restart) {
        File_ResetQueue();
    }
    do {
        gFileHandle = ADXF_OpenAfs(gFilePartId[PART_OF(id)], INDEX_OF(id));
    } while (gFileHandle == NULL);
    gFileSectors = ADXF_GetFsizeSct(gFileHandle);
    if (buf != NULL) {
        dst = buf;
    } else {
        dst = Mem_Alloc(gFileSectors * FILE_SECTOR);
    }
    ADXF_Close(gFileHandle);
    gFileHandle = NULL;
    gFileQueue[gFileQueuePos++] = gFileSectors;
    gFileQueue[gFileQueuePos++] = (s32)dst;
    gFileQueue[gFileQueuePos++] = id;
    return dst;
}

/* One step of reading the queue; `start` closes the list and goes to its beginning. Returns 1 when all is read. */
s32 File_QueueStep(s32 start) {
    s32 id;

    if (start) {
        gFileQueue[gFileQueuePos++] = -1;
        gFileQueue[gFileQueuePos++] = -1;
        gFileQueue[gFileQueuePos++] = -1;
        gFileState = 0;
        gFileQueuePos = 0;
        gFileQueueState = 1;
    }
    switch (gFileState) {
    case 0:
        gFileSectors = gFileQueue[gFileQueuePos++];
        gFileBuf = (void *)gFileQueue[gFileQueuePos++];
        id = gFileQueue[gFileQueuePos++];
        do {
            gFileHandle = ADXF_OpenAfs(gFilePartId[PART_OF(id)], INDEX_OF(id));
        } while (gFileHandle == NULL);
        gFileState++;
        /* fallthrough */
    case 1:
        if (ADXF_ReadNw(gFileHandle, gFileSectors, gFileBuf) == gFileSectors) {
            gFileState++;
        } else {
            gFileState = 0;
        }
        break;
    case 2:
        if (ADXF_GetStat(gFileHandle) == ADXF_STAT_READEND) {
            ADXF_Close(gFileHandle);
            gFileHandle = NULL;
            if (gFileQueue[gFileQueuePos] != -1) {
                gFileState = 0;
            } else {
                gFileState++;
            }
        }
        break;
    case 3:
        gFileQueueState = 2;
        return 1;
    }
    return 0;
}

/* Size of a file in bytes, rounded up to whole sectors. */
s32 File_GetSize(s32 id) {
    s32 size;
    ADXF adxf;

    do {
        adxf = ADXF_OpenAfs(gFilePartId[PART_OF(id)], INDEX_OF(id));
    } while (adxf == NULL);
    size = ADXF_GetFsizeSct(adxf) * FILE_SECTOR;
    ADXF_Close(adxf);
    return size;
}

/* File_Load for a file on the disc outside the archives. */
void *File_LoadByName(const char *name) {
    s32 stat;

    gFileHandle = ADXF_Open(name, NULL);
    gFileSectors = ADXF_GetFsizeSct(gFileHandle);
    gFileBuf = Mem_Alloc(gFileSectors * FILE_SECTOR);
    ADXF_ReadNw(gFileHandle, gFileSectors, gFileBuf);
    do {
        stat = ADXF_GetStat(gFileHandle);
        ADXM_ExecMain();
    } while (stat != ADXF_STAT_READEND);
    ADXF_Close(gFileHandle);
    gFileHandle = NULL;
    return gFileBuf;
}

ADXF File_GetHandle(void) {
    return gFileHandle;
}

s32 *File_GetQueue(void) {
    return gFileQueue;
}

s32 File_GetQueuePos(void) {
    return gFileQueuePos;
}

s32 File_GetQueueState(void) {
    return gFileQueueState;
}

#ifdef BT2_PC
/*
 * PC: the unpacker of the game's archives, a library function that is not in C otherwise. Recompiled, its loops took 8 to 17
 * pictures at each new screen, which stood still meanwhile. Blocks of byte pairs: a table of 256 entries, each a byte
 * itself or two others, then the packed bytes. Before them the unpacked size and the packed one.
 */
u32 *func_002B24C8(void *file, void *dst, s32 size) {
    u8 left[0x100];
    u8 right[0x100];
    u8 stack[0x100];
    u8 *src = (u8 *)file + 8;
    u8 *end = src + ((s32 *)file)[1];
    u8 *out;
    s32 code;
    s32 count;
    s32 depth;
    s32 i;

    if (size != 0) {
        *(s32 *)size = *(s32 *)file;
    }
    if (dst == NULL) {
        dst = Mem_Alloc(*(s32 *)file);
    }
    out = dst;
    while (src != end) {
        for (i = 0; i < 0x100; i++) {
            left[i] = i;
        }
        code = 0;
        while (1) {
            count = *src++;
            if (count >= 0x80) {
                code += count - 0x7F;
                count = 0;
            }
            if (code == 0x100) {
                break;
            }
            for (i = 0; i <= count; i++, code++) {
                left[code] = *src++;
                if (left[code] != code) {
                    right[code] = *src++;
                }
            }
            if (code == 0x100) {
                break;
            }
        }
        count = src[0] << 8 | src[1];
        src += 2;
        while (count-- > 0) {
            depth = 0;
            code = *src++;
            while (1) {
                if (left[code] == code) {
                    *out++ = code;
                    if (depth == 0) {
                        break;
                    }
                } else {
                    stack[depth++] = right[code];
                    stack[depth++] = left[code];
                }
                code = stack[--depth];
            }
        }
    }
    return dst;
}
#endif
