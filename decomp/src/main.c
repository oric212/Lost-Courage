#include "common.h"
#include "sys/lib.h"

/* Start-up: resets the I/O processor, loads its modules, initialises every subsystem and runs the menu overlay. */

typedef struct {
    char *name;
    char *path;
} OverlayPath;

/* Set by the overlay: what to do once it returns. */
typedef struct {
    u8 unk0[0x18];
    s32 flags;
} GameWork;

#define GAME_FLAG_200 0x200

extern u8 gOverlayBase[];
extern GameWork *gGameWork;

void func_0028B290(void);
void func_00270FF0(void);
void func_0028BA70(void);
void func_0028AFA0(void);
void func_00298438(void);
void func_00297908(void);
void func_0028BCF8(void);
void func_00288350(void);
void File_Init(void);
void func_00271178(void);
void func_00271078(void);
s64 func_00339410(void);
void func_001021E8(void);
void func_00297A60(s32 a, s32 b);
void Overlay_Main(s32 a);
void func_002A8A38(s32 a);
void func_00103000(void);

OverlayPath gOverlayPaths[] = {
    { "PROGRESS\n", "cdrom0:\\BIN\\DBZP.BIN;1" },
};

/* Clears both frame buffers to black. */
void Gfx_InitScreen(void) {
    u8 db[0x230]; /* sceGsDBuff */

    sceGsResetGraph(0, 1, 2, 1);
    sceGsSetDefDBuff(db, 0, 640, 448, 2, 0x31, 1);
    FlushCache(0);
    sceGsSyncV(0);
    sceGsPutDrawEnv(db + 0x50);
    sceGsSyncPath(0, 0);
    sceGsPutDrawEnv(db + 0x140);
    sceGsSyncPath(0, 0);
}

/* Reads a whole overlay file to its fixed address. */
s32 Overlay_Load(s32 idx) {
    s32 fd;
    s32 size;

    do {
        fd = sceOpen(gOverlayPaths[idx].path, 1);
    } while (fd < 0);
    size = sceLseek(fd, 0, 2);
    sceLseek(fd, 0, 0);
    FlushCache(0);
    while (sceRead(fd, gOverlayBase, size) != size) {
    }
    FlushCache(2);
    sceClose(fd);
    return 0;
}

#define LOAD_MODULE(path) \
    while (sceSifLoadModule(path, 0, NULL) < 0) { \
    }

/*
 * One instruction differs: the branch on the clock's first word is `bnez` in the original and `bnezl` here. The read
 * has to be volatile for the delay slot in front of it to come out right, so the original line looks different.
 */
#ifdef NON_MATCHING
int main(void) {
    sceCdCLOCK clock;

    sceSifInitRpc(0);
    sceCdInit(0);
    sceCdMmode(2);
    while (!sceSifRebootIop("cdrom0:\\IRX\\IOPRP300.IMG;1")) {
    }
    while (!sceSifSyncIop()) {
    }
    Gfx_InitScreen();
    sceSifInitRpc(0);
    sceCdInit(0);
    sceCdMmode(2);
    sceFsReset();
    LOAD_MODULE("cdrom0:\\IRX\\SIO2MAN.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\MCMAN.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\MCSERV.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\DBCMAN.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\SIO2D.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\DS2U_D.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\LIBSD.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\SDRDRV.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\MODHSYN.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\MODSESQ2.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\CDVDSTM.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\SOUNDS.IRX;1");
    LOAD_MODULE("cdrom0:\\IRX\\CRI_ADXI.IRX;1");
    sceSifInitIopHeap();
    sceCdReadClock(&clock);
    func_0028B290();
    sceGsResetPath();
    sceGsResetGraph(0, 1, 2, 1);
    func_00270FF0();
    ChangeThreadPriority(GetThreadId(), 2);
    func_0028BA70();
    func_0028AFA0();
    func_00298438();
    func_00297908();
    func_0028BCF8();
    func_00288350();
    File_Init();
    Gfx_InitScreen();
    func_00271178();
    if (sceCdReadClock(&clock) < 0) {
        return 0;
    }
    if (*(volatile s32 *)&clock.stat == 0) {
        func_00271078();
        srand((s32)func_00339410());
        func_001021E8();
        func_00297A60(0x543, 0);
        for (;;) {
            Overlay_Load(0);
            Overlay_Main(0);
            if (gGameWork->flags & GAME_FLAG_200) {
                gGameWork->flags ^= GAME_FLAG_200;
                func_002A8A38(0);
            } else {
                func_00103000();
            }
        }
    }
    return 0;
}
#else
INCLUDE_ASM("asm/nonmatchings/main", main);
#endif
