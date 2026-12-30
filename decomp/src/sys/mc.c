#include "common.h"
#include "sys/mc.h"
#include "sys/file.h"
#include "sys/vu0.h"

/*
 * The memory card. Each operation is a row of library calls; the library works in the background, so an operation
 * takes one step for each call of its function: start a library call, then ask until it has ended.
 */

/* Sony's libmc and newlib; the names in the symbol files are still the addresses. */

s32 sceMcInit(void);
s32 sceMcOpen(s32 port, s32 slot, const char *name, s32 mode);
s32 sceMcMkdir(s32 port, s32 slot, const char *name);
s32 sceMcClose(s32 fd);
s32 sceMcSeek(s32 fd, s32 offset, s32 origin);
s32 sceMcRead(s32 fd, void *buf, s32 size);
s32 sceMcWrite(s32 fd, const void *buf, s32 size);
s32 sceMcSync(s32 mode, s32 *cmd, s32 *result);
s32 sceMcGetInfo(s32 port, s32 slot, s32 *type, s32 *free, s32 *format);
s32 sceMcGetDir(s32 port, s32 slot, const char *name, u32 mode, s32 max, void *table);
s32 sceMcFormat(s32 port, s32 slot);
s32 sprintf(char *out, const char *format, ...);
char *strcpy(char *dst, const char *src);
void *memcpy(void *dst, const void *src, u32 size);

#define MC_RDONLY 1
#define MC_WRONLY 2
#define MC_RDWR 3
#define MC_CREAT 0x200

/* Results of the library. */
#define MC_DENIED -4 /* mkdir and open: it is there already */
#define MC_BUSY -200 /* another call is still running (guess) */

/* The operation that is running (the numbers without a function here are not used). */
enum {
    MC_OP_INFO = 0xA,
    MC_OP_CHECK = 0xB,
    MC_OP_FORMAT = 0xC,
    MC_OP_CREATE = 0xE,
    MC_OP_WRITE = 0xF,
    MC_OP_READ = 0x10,
    MC_OP_READ_ALLOC = 0x11,
    MC_OP_CHECK_FILES = 0x12,
    MC_OP_DIR = 0x16,
    MC_OP_FIND = 0x17,
    MC_OP_INFO_WAIT = 0x18,
    MC_OP_CHECK_WAIT = 0x19,
    MC_OP_NEEDED = 0x1A
};

/* icon.sys, the description of a save that the console's browser reads. */
typedef struct {
    char head[4]; /* "PS2D" */
    u16 unk4;
    u16 titleBreak;
    u32 unk8;
    u32 opacity;
    s32 bgColor[4][4];
    f32 lightDir[3][4];
    f32 lightColor[3][4];
    f32 ambient[4];
    char title[68];
    char iconName[64];
    char iconCopyName[64];
    char iconDelName[64];
    u8 unk1C4[512];
} McIconSys; /* 0x3C4 */

extern McIconSys gMcIconSys;

s32 gMcStep = 0;
s32 gMcOp = 0;

/* Another operation than the last one begins with its first step. */
#define MC_BEGIN(op) \
    if (gMcOp != 0 && gMcOp != (op)) { \
        gMcStep = 0; \
    }

s32 Mc_GetStep(void) {
    return gMcStep;
}

void Mc_ResetStep(void) {
    gMcStep = 0;
}

void Mc_Init(void) {
    memset(gMcPort, 0, sizeof(gMcPort));
    sceMcInit();
    Mc_CheckWait(0);
}

/* Type, free space and format of the card. */
s32 Mc_GetInfo(s32 port) {
    MC_BEGIN(MC_OP_INFO);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_INFO;
        gMcPort[port].ret = sceMcGetInfo(port, 0, &gMcPort[port].type, &gMcPort[port].free, &gMcPort[port].format);
        if (gMcPort[port].ret < 0) {
            if (gMcPort[port].ret == MC_BUSY) {
                sceMcSync(1, NULL, NULL);
            }
            return 0;
        }
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 1) {
            gMcStep++;
            return 1;
        }
        return 0;
    }
    return 1;
}

/* The same in one call. */
void Mc_GetInfoWait(s32 port) {
    gMcPort[port].result = 0;
    gMcOp = MC_OP_INFO_WAIT;
    gMcPort[port].ret = sceMcGetInfo(port, 0, &gMcPort[port].type, &gMcPort[port].free, &gMcPort[port].format);
    sceMcSync(0, NULL, &gMcPort[port].result);
}

/* Asks only whether the card is the same as before, and waits for the answer. */
void Mc_CheckWait(s32 port) {
    gMcPort[port].result = 0;
    gMcOp = MC_OP_CHECK_WAIT;
    gMcPort[port].ret = sceMcGetInfo(port, 0, NULL, NULL, NULL);
    sceMcSync(0, NULL, &gMcPort[port].result);
}

s32 Mc_Check(s32 port) {
    MC_BEGIN(MC_OP_CHECK);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_CHECK;
        gMcPort[port].ret = sceMcGetInfo(port, 0, NULL, NULL, NULL);
        if (gMcPort[port].ret < 0) {
            if (gMcPort[port].ret == MC_BUSY) {
                sceMcSync(1, NULL, NULL);
            }
            return 0;
        }
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) != 0) {
            gMcStep++;
            return 1;
        }
        return 0;
    }
    return 1;
}

s32 Mc_Format(s32 port) {
    MC_BEGIN(MC_OP_FORMAT);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_FORMAT;
        gMcPort[port].ret = sceMcFormat(port, 0);
        if (gMcPort[port].ret < 0) {
            if (gMcPort[port].ret == MC_BUSY) {
                sceMcSync(1, NULL, NULL);
            }
            return 0;
        }
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        if (gMcPort[port].result < 0) {
            return 0;
        }
        /* fallthrough */
    default:
        gMcStep = 0;
        gMcOp = 0;
        return 1;
    }
}

/* Starts a library call whose result only has to be no error. */
#define MC_CALL(call) \
    gMcPort[port].ret = (call); \
    if (gMcPort[port].ret < 0) { \
        return 0; \
    }

/* The same, where the library may still be busy. */
#define MC_CALL_FIRST(call) \
    gMcPort[port].ret = (call); \
    if (gMcPort[port].ret < 0) { \
        if (gMcPort[port].ret == MC_BUSY) { \
            sceMcSync(1, NULL, NULL); \
            return 0; \
        } \
        return 0; \
    }

/* The same without the inner `return`: the compiler shares the ends of the steps in another way. */
#define MC_CALL_BUSY(call) \
    gMcPort[port].ret = (call); \
    if (gMcPort[port].ret < 0) { \
        if (gMcPort[port].ret == MC_BUSY) { \
            sceMcSync(1, NULL, NULL); \
        } \
        return 0; \
    }

/* Goes on when the call has ended without an error. */
#define MC_WAIT() \
    if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) { \
        return 0; \
    } \
    if (gMcPort[port].result < 0) { \
        return 0; \
    }

/* Creates the save's folder with icon.sys and the icon; what is there already is written anew. */
s32 Mc_CreateSave(s32 port, McSave *save) {
    IVec4 bgColor[4] = { { 255, 128, 0, 0 }, { 255, 128, 0, 0 }, { 128, 128, 128, 0 }, { 128, 128, 128, 0 } };
    VuVec lightDir[3] = { { 0.5f, 0.5f, 0.5f, 0.0f }, { 0.5f, 0.5f, 0.5f, 0.0f }, { 0.5f, 0.5f, 0.5f, 0.0f } };
    VuVec lightColor[3] = { { 0.3f, 0.3f, 0.03f, 0.0f }, { 0.3f, 0.2f, 0.2f, 0.0f }, { 0.14f, 0.14f, 0.2f, 0.0f } };
    VuVec ambient = { 0.25f, 0.25f, 0.25f, 0.0f };

    MC_BEGIN(MC_OP_CREATE);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_CREATE;
        MC_CALL_FIRST(sceMcMkdir(port, 0, save->dir));
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        if (gMcPort[port].result < 0) {
            if (gMcPort[port].result != MC_DENIED) {
                return 0;
            }
            gMcPort[port].result = 0;
        }
        gMcStep++;
        return 0;
    case 2:
        MC_CALL(sceMcOpen(port, 0, save->iconSysPath, MC_CREAT | MC_WRONLY));
        gMcStep++;
        return 0;
    case 3:
        MC_WAIT();
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep++;
        return 0;
    case 4:
        memset(&gMcIconSys, 0, sizeof(gMcIconSys));
        strcpy(gMcIconSys.head, "PS2D");
        strcpy(gMcIconSys.title, save->title);
        gMcIconSys.titleBreak = save->titleBreak;
        gMcIconSys.opacity = 0x60;
        memcpy(gMcIconSys.bgColor, bgColor, sizeof(bgColor));
        memcpy(gMcIconSys.lightDir, lightDir, sizeof(lightDir));
        memcpy(gMcIconSys.lightColor, lightColor, sizeof(lightColor));
        memcpy(gMcIconSys.ambient, ambient, sizeof(ambient));
        strcpy(gMcIconSys.iconName, save->iconName);
        strcpy(gMcIconSys.iconCopyName, save->iconCopyName);
        strcpy(gMcIconSys.iconDelName, save->iconDelName);
        MC_CALL(sceMcWrite(gMcPort[port].fd, &gMcIconSys, sizeof(gMcIconSys)));
        gMcStep++;
        return 0;
    case 5:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 6:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 7:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 8:
        MC_CALL(sceMcOpen(port, 0, save->iconPath, MC_CREAT | MC_WRONLY));
        gMcStep++;
        return 0;
    case 9:
        MC_WAIT();
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep++;
        return 0;
    case 10:
        MC_CALL(sceMcWrite(gMcPort[port].fd, save->icon[0], save->iconSize[0]));
        gMcStep++;
        return 0;
    case 11:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 12:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 13:
        MC_WAIT();
        gMcStep++;
        return 1;
    default:
        gMcStep = 0;
        gMcOp = 0;
        return 1;
    }
}

/* Writes the data file, and the icon where it is missing or has another size. */
s32 Mc_Write(s32 port, void *data, s32 size, McSave *save) {
    MC_BEGIN(MC_OP_WRITE);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_WRITE;
        MC_CALL_BUSY(sceMcOpen(port, 0, save->dataPath, MC_CREAT | MC_WRONLY));
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        if (gMcPort[port].result < 0) {
            gMcPort[port].result = 0;
            gMcStep = 2;
            return 0;
        }
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep = 4;
        return 0;
    case 2:
        MC_CALL_BUSY(sceMcOpen(port, 0, save->dataPath, MC_WRONLY));
        gMcStep++;
        return 0;
    case 3:
        MC_WAIT();
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep++;
        return 0;
    case 4:
        MC_CALL(sceMcWrite(gMcPort[port].fd, data, size));
        gMcStep++;
        return 0;
    case 5:
        MC_WAIT();
        if (gMcPort[port].result != size) {
            gMcPort[port].result = -8;
            return 0;
        }
        gMcStep++;
        return 0;
    case 6:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 7:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 8:
        MC_CALL(sceMcOpen(port, 0, save->iconPath, MC_RDWR));
        gMcStep++;
        return 0;
    case 9:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        if (gMcPort[port].result < 0) {
            if (gMcPort[port].result == MC_DENIED) {
                gMcPort[port].result = 0;
#ifdef BT2_PC
                if (save->icon[0] == NULL) { /* saving by itself: the save is written without one */
                    gMcStep = 20;
                    return 1;
                }
#endif
                gMcStep++;
            }
            return 0;
        }
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep = 12;
        return 0;
    case 10:
        MC_CALL(sceMcOpen(port, 0, save->iconPath, MC_CREAT | MC_WRONLY));
        gMcStep++;
        return 0;
    case 11:
        MC_WAIT();
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep = 16;
        return 0;
    case 12:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 2));
        gMcStep++;
        return 0;
    case 13:
        MC_WAIT();
#ifdef BT2_PC
        if (save->icon[0] == NULL) { /* another icon stays */
            gMcStep = 18;
            return 0;
        }
#endif
        if (save->iconSize[0] != gMcPort[port].result) {
            gMcStep++;
            return 0;
        }
        gMcStep = 18;
        return 0;
    case 14:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 0));
        gMcStep++;
        return 0;
    case 15:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 16:
        MC_CALL(sceMcWrite(gMcPort[port].fd, save->icon[0], save->iconSize[0]));
        gMcStep++;
        return 0;
    case 17:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 18:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 19:
        MC_WAIT();
        gMcStep++;
        return 1;
    default:
        gMcStep = 0;
        gMcOp = 0;
        return 1;
    }
}

/* Reads the data file into `data`. */
s32 Mc_Read(s32 port, void *data, s32 size, McSave *save) {
    MC_BEGIN(MC_OP_READ);
    switch (gMcStep) {
    case 0:
        gMcPort[port].flags = 0;
        gMcPort[port].result = 0;
        gMcOp = MC_OP_READ;
        MC_CALL_BUSY(sceMcOpen(port, 0, save->dataPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        if (gMcPort[port].result < 0) {
            gMcStep = 0;
            return 0;
        }
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep++;
        return 0;
    case 2:
        MC_CALL(sceMcRead(gMcPort[port].fd, data, size));
        gMcStep++;
        return 0;
    case 3:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        if (gMcPort[port].result < 0) {
            gMcStep = 0;
            return 0;
        }
        if (gMcPort[port].result != size) {
            gMcPort[port].flags |= MC_SIZE_WRONG;
        } else {
            gMcPort[port].flags |= MC_SIZE_RIGHT;
        }
        gMcStep++;
        return 0;
    case 4:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 5:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        if (gMcPort[port].result < 0) {
            gMcStep = 0;
            return 0;
        }
        gMcStep++;
        return 1;
    }
    return 1;
}

/* Reads the whole data file into a new buffer, `buf` of the port. */
s32 Mc_ReadAlloc(s32 port, McSave *save) {
    MC_BEGIN(MC_OP_READ_ALLOC);
    switch (gMcStep) {
    case 0:
        gMcPort[port].buf = NULL;
        gMcPort[port].flags = 0;
        gMcPort[port].result = 0;
        gMcOp = MC_OP_READ_ALLOC;
        MC_CALL_FIRST(sceMcOpen(port, 0, save->dataPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 1:
        MC_WAIT();
        gMcPort[port].fd = gMcPort[port].result;
        gMcStep++;
        return 0;
    case 2:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 2));
        gMcStep++;
        return 0;
    case 3:
        MC_WAIT();
        gMcPort[port].size = gMcPort[port].result;
        gMcStep++;
        return 0;
    case 4:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 0));
        gMcStep++;
        return 0;
    case 5:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 6:
        gMcPort[port].buf = Mem_Alloc(gMcPort[port].size);
        MC_CALL(sceMcRead(gMcPort[port].fd, gMcPort[port].buf, gMcPort[port].size));
        gMcStep++;
        return 0;
    case 7:
        MC_WAIT();
        if (gMcPort[port].result != gMcPort[port].size) {
            gMcPort[port].flags |= MC_SIZE_WRONG;
        }
        gMcStep++;
        return 0;
    case 8:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 9:
        MC_WAIT();
        gMcStep++;
        return 1;
    }
    return 1;
}

/* Goes on when a file is open; `result` says when it is missing. */
#define MC_WAIT_OPEN() \
    if (sceMcSync(1, NULL, &gMcPort[port].result) != 1) { \
        return 0; \
    } \
    if (gMcPort[port].result < 0) { \
        return 0; \
    } \
    gMcPort[port].fd = gMcPort[port].result;

/* Opens and closes the three files of the save: 1 when all are there. */
s32 Mc_CheckFiles(s32 port, McSave *save) {
    MC_BEGIN(MC_OP_CHECK_FILES);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_CHECK_FILES;
        MC_CALL_FIRST(sceMcOpen(port, 0, save->dataPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 1:
        MC_WAIT_OPEN();
        gMcStep++;
        return 0;
    case 2:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 3:
        MC_WAIT();
#ifdef BT2_PC
        /* The data is the save. The icon files are for the PS2's browser: Mc_RestoreIcon makes missing ones. */
        gMcStep = 12;
        return 1;
#endif
        gMcStep++;
        return 0;
    case 4:
        MC_CALL_FIRST(sceMcOpen(port, 0, save->iconSysPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 5:
        MC_WAIT_OPEN();
        gMcStep++;
        return 0;
    case 6:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 7:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 8:
        MC_CALL_FIRST(sceMcOpen(port, 0, save->iconPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 9:
        MC_WAIT_OPEN();
        gMcStep++;
        return 0;
    case 10:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 11:
        MC_WAIT();
        gMcStep++;
        return 1;
    }
    return 1;
}

/* The names of a save's files, for this game or its predecessor; a number below 0 leaves both numbers out. */
void Mc_SetNames(McSave *save, char *name, s32 a, s32 b, s32 isBt2) {
    if (b >= 0 && a >= 0) {
        memset(save->dir, 0, sizeof(save->dir));
        if (!isBt2) {
            sprintf(save->dir, "%s%s%02d%02d", "BASLUS-21227", name, a, b);
        } else {
            sprintf(save->dir, "%s%s%02d%02d", "BASLUS-21441", name, a, b);
        }
    } else {
        memset(save->dir, 0, sizeof(save->dir));
        if (!isBt2) {
            sprintf(save->dir, "%s%s", "BASLUS-21227", name);
        } else {
            sprintf(save->dir, "%s%s", "BASLUS-21441", name);
        }
    }
    memset(save->iconSysPath, 0, sizeof(save->iconSysPath));
    sprintf(save->iconSysPath, "/%s/icon.sys", save->dir);
    memset(save->iconPath, 0, sizeof(save->iconPath));
    if (!isBt2) {
        sprintf(save->iconPath, "/%s/dbzs.ico", save->dir);
    } else {
        sprintf(save->iconPath, "/%s/dbzsn.ico", save->dir);
    }
    memset(save->iconCopyPath, 0, sizeof(save->iconCopyPath));
    if (!isBt2) {
        sprintf(save->iconCopyPath, "/%s/dbzs.ico", save->dir);
    } else {
        sprintf(save->iconCopyPath, "/%s/dbzsn.ico", save->dir);
    }
    memset(save->iconDelPath, 0, sizeof(save->iconDelPath));
    if (!isBt2) {
        sprintf(save->iconDelPath, "/%s/dbzs.ico", save->dir);
    } else {
        sprintf(save->iconDelPath, "/%s/dbzsn.ico", save->dir);
    }
    memset(save->dataPath, 0, sizeof(save->dataPath));
    sprintf(save->dataPath, "/%s/%s", save->dir, save->dir);
    memset(save->iconName, 0, sizeof(save->iconName));
    if (!isBt2) {
        strcpy(save->iconName, "dbzs.ico");
    } else {
        strcpy(save->iconName, "dbzsn.ico");
    }
    memset(save->iconCopyName, 0, sizeof(save->iconCopyName));
    if (!isBt2) {
        strcpy(save->iconCopyName, "dbzs.ico");
    } else {
        strcpy(save->iconCopyName, "dbzsn.ico");
    }
    memset(save->iconDelName, 0, sizeof(save->iconDelName));
    if (!isBt2) {
        strcpy(save->iconDelName, "dbzs.ico");
    } else {
        strcpy(save->iconDelName, "dbzsn.ico");
    }
}

/* Whether a result means that the card is gone or does not work, unlike a missing file. */
s32 Mc_IsError(s32 result) {
    if (result >= -19 && result <= -11) {
        return 1;
    }
    if (result >= -49 && result <= -40) {
        return 1;
    }
    if (result >= -59 && result <= -50) {
        return 1;
    }
    if (result >= -79 && result <= -70) {
        return 1;
    }
    return 0;
}

/* Lists the files of the card's first folder; their number is the `result`. */
s32 Mc_GetDir(s32 port, s32 max, void *table) {
    MC_BEGIN(MC_OP_DIR);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_DIR;
        MC_CALL_FIRST(sceMcGetDir(port, 0, "*", 0, max, table));
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 0) {
            return 0;
        }
        /* fallthrough */
    default:
        gMcStep = 0;
        gMcOp = 0;
        return 1;
    }
}

/* Looks for the save of this game or its predecessor: `result` is the number of files found. */
s32 Mc_FindSave(s32 port, s32 isBt2) {
    MC_BEGIN(MC_OP_FIND);
    switch (gMcStep) {
    case 0:
        gMcPort[port].result = 0;
        gMcOp = MC_OP_FIND;
        if (!isBt2) {
            gMcPort[port].ret = sceMcGetDir(port, 0, "BASLUS-21227DBZT", 0, -1, NULL);
        } else {
            gMcPort[port].ret = sceMcGetDir(port, 0, "BASLUS-21441DBZT2", 0, -1, NULL);
        }
        if (gMcPort[port].ret < 0) {
            if (gMcPort[port].ret == MC_BUSY) {
                sceMcSync(1, NULL, NULL);
            }
            return 0;
        }
        gMcStep++;
        return 0;
    case 1:
        if (sceMcSync(1, NULL, &gMcPort[port].result) == 1) {
            gMcStep++;
            return 1;
        }
        return 0;
    }
    return 1;
}

/*
 * Sets or tests the sum in the first two words of the data; the sum's lowest byte stands apart. Returns 1 for data
 * that is not in order. The original lets it pass when one of the two words is right.
 */
s32 Mc_Checksum(u32 *data, s32 size, s32 set) {
    u32 sum = 0;
    s32 i;
    u8 *byte;

    if (size <= 0) {
        return 1;
    }
    byte = (u8 *)&data[2];
    size -= 8;
    if (set == 1) {
        data[0] = 0;
        data[1] = 0;
    }
    for (i = 0; i < size; i++) {
        if (i & 1) {
            sum += *byte << 8;
        } else {
            sum += *byte;
        }
        sum += (sum > 0xFFFF) * 0xFFFF0000;
        byte++;
    }
    if (set == 1) {
        data[0] = sum >> 8;
        data[1] = sum & 0xFF;
#ifdef BT2_PC
    } else if (data[0] != sum >> 8 || data[1] != (sum & 0xFF)) {
#else
    } else if (data[0] != sum >> 8 && data[1] != (sum & 0xFF)) { /* lets most damaged data pass */
#endif
        return 1;
    }
    return 0;
}

/* Clusters of 1 KB that a file fills. */
#define MC_CLUSTERS(bytes) (((bytes) + 1023) / 1024)

#ifdef BT2_PC
#define NEEDED_OVER 24

/* MC_WAIT_OPEN for an icon file: a save may lack it, and all its clusters then count as missing. */
#define MC_WAIT_ICON(clusters, next)                               \
    if (sceMcSync(1, NULL, &gMcPort[port].result) != 1) {          \
        return 0;                                                  \
    }                                                              \
    if (gMcPort[port].result == MC_DENIED) {                       \
        gMcPort[port].result = 0;                                  \
        gMcPort[port].size += (clusters);                          \
        gMcStep = (next);                                          \
        return gMcStep == NEEDED_OVER;                             \
    }                                                              \
    if (gMcPort[port].result < 0) {                                \
        return 0;                                                  \
    }                                                              \
    gMcPort[port].fd = gMcPort[port].result;
#endif

/* How many clusters are missing for a save, less what its files fill already: `size` of the port. */
s32 Mc_GetNeeded(s32 port, McSave *save) {
    MC_BEGIN(MC_OP_NEEDED);
    switch (gMcStep) {
    case 0:
        gMcPort[port].size = 0;
        gMcPort[port].result = 0;
        gMcOp = MC_OP_NEEDED;
        MC_CALL_FIRST(sceMcOpen(port, 0, save->dataPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 1:
        MC_WAIT_OPEN();
        gMcStep++;
        return 0;
    case 2:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 2));
        gMcStep++;
        return 0;
    case 3:
        MC_WAIT();
        gMcPort[port].size += 16 - MC_CLUSTERS(gMcPort[port].result);
        gMcStep++;
        return 0;
    case 4:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 0));
        gMcStep++;
        return 0;
    case 5:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 6:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 7:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 8:
        MC_CALL_FIRST(sceMcOpen(port, 0, save->iconSysPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 9:
#ifdef BT2_PC
        MC_WAIT_ICON(1, 16)
#else
        MC_WAIT_OPEN();
#endif
        gMcStep++;
        return 0;
    case 10:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 2));
        gMcStep++;
        return 0;
    case 11:
        MC_WAIT();
        gMcPort[port].size += 1 - MC_CLUSTERS(gMcPort[port].result);
        gMcStep++;
        return 0;
    case 12:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 0));
        gMcStep++;
        return 0;
    case 13:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 14:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 15:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 16:
        MC_CALL_FIRST(sceMcOpen(port, 0, save->iconPath, MC_RDONLY));
        gMcStep++;
        return 0;
    case 17:
#ifdef BT2_PC
        MC_WAIT_ICON(54, NEEDED_OVER)
#else
        MC_WAIT_OPEN();
#endif
        gMcStep++;
        return 0;
    case 18:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 2));
        gMcStep++;
        return 0;
    case 19:
        MC_WAIT();
        gMcPort[port].size += 54 - MC_CLUSTERS(gMcPort[port].result);
        gMcStep++;
        return 0;
    case 20:
        MC_CALL(sceMcSeek(gMcPort[port].fd, 0, 0));
        gMcStep++;
        return 0;
    case 21:
        MC_WAIT();
        gMcStep++;
        return 0;
    case 22:
        MC_CALL(sceMcClose(gMcPort[port].fd));
        gMcStep++;
        return 0;
    case 23:
        MC_WAIT();
        gMcStep++;
        return 1;
    }
    return 1;
}

#ifdef BT2_PC
#include "game/game_work.h"
#include "game/save_data.h"

#define QUIET_SAVE_SIZE 0x4000
#define QUIET_ICON_SIZE 0xD74E
#define QUIET_CLUSTERS 75 /* what a new save needs */
#define QUIET_STEPS 100000 /* a card that does not answer */

/* Does an operation to its end; leaves with 0 at an error. */
#define MC_FINISH(call)                                 \
    Mc_ResetStep();                                     \
    gMcPort[0].result = 0;                              \
    for (i = 0; !(call); i++) {                         \
        if (gMcPort[0].result < 0 || i > QUIET_STEPS) { \
            Mc_ResetStep();                             \
            return 0;                                   \
        }                                               \
    }                                                   \
    Mc_ResetStep()

static u32 sWrittenHash; /* of the save as the card has it */

static u32 Mc_HashSave(void) {
    const u32 *word = (const u32 *)gSaveData;
    u32 hash = 0x811C9DC5;
    s32 i;

    /* The first two words are the checksum, which the save screens renew. */
    for (i = 2; i < QUIET_SAVE_SIZE / 4; i++) {
        hash = (hash ^ word[i]) * 0x01000193;
    }
    return hash;
}

void Mc_SetOnCard(void) {
    sWrittenHash = Mc_HashSave();
    gGameWork->flags |= GAME_FLAG_ON_CARD;
}

/* Only a card that says so has none: what cannot be read is not written over without a question. */
s32 Mc_HasSave(McSave *save) {
    s32 has = 1;
    s32 i;

    Mc_ResetStep();
    gMcPort[0].result = 0;
    for (i = 0; !Mc_CheckFiles(0, save); i++) {
        if (gMcPort[0].result < 0 || i > QUIET_STEPS) {
            has = gMcPort[0].result != MC_DENIED;
            break;
        }
    }
    Mc_ResetStep();
    return has;
}

s32 Mc_RestoreIcon(McSave *save) {
    s32 i;

    if (!Mc_HasSave(save)) {
        return 0;
    }
    MC_FINISH(Mc_GetInfo(0));
    MC_FINISH(Mc_GetNeeded(0, save));
    if (gMcPort[0].size > 0) {
        if (save->icon[0] == NULL || gMcPort[0].free < gMcPort[0].size) {
            return 0;
        }
        MC_FINISH(Mc_CreateSave(0, save));
    }
    return 1;
}

s32 Mc_SaveQuietly(McSave *save) {
    s32 i;

    MC_FINISH(Mc_GetInfo(0));
    if (gMcPort[0].type != 2 || gMcPort[0].format == 0) {
        return 0;
    }
    if (Mc_HasSave(save)) {
        Mc_RestoreIcon(save); /* saved also without it */
    } else {
        if (save->icon[0] == NULL || gMcPort[0].free < QUIET_CLUSTERS) {
            return 0;
        }
        MC_FINISH(Mc_CreateSave(0, save));
    }
    Mc_Checksum((u32 *)gSaveData, QUIET_SAVE_SIZE, 1);
    MC_FINISH(Mc_Write(0, gSaveData, QUIET_SAVE_SIZE, save));
    Mc_SetOnCard();
    SaveIcon_Show();
    gGameWork->flags &= ~1; /* the options have no change to save */
    return 1;
}

s32 Mc_AutoSave(void) {
    McSave save;

    if (!(gGameWork->flags & GAME_FLAG_ON_CARD)) {
        return 0;
    }
    if (sWrittenHash == Mc_HashSave()) {
        gGameWork->flags &= ~1;
        return 1;
    }
    memset(&save, 0, sizeof(save));
    save.iconSize[0] = QUIET_ICON_SIZE;
    Mc_SetNames(&save, "DBZT2", -1, -1, 1);
    return Mc_SaveQuietly(&save);
}
#endif
