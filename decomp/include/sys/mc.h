#ifndef SYS_MC_H
#define SYS_MC_H

#include "types.h"

/* The memory card: one operation at a time, advanced by one step for each call. */

/* What a save consists of: its icon in memory and the names of its files on the card. */
typedef struct {
    void *icon[3];    /* the models for list, copying and deleting; only the first is used */
    s32 iconSize[3];
    char dir[128];
    char iconSysPath[128];
    char iconPath[128];
    char iconCopyPath[128];
    char iconDelPath[128];
    char dataPath[128];
    char title[68];
    char iconName[64];
    char iconCopyName[64];
    char iconDelName[64];
    s32 titleBreak; /* where the title's second line begins */
} McSave;           /* 0x420 */

typedef struct {
    s32 flags;  /* what reading found: MC_SIZE_* */
    s32 ret;    /* what the last library call returned */
    s32 result; /* what the finished operation returned; below 0: an error */
    s32 type;   /* 2: a PS2 memory card */
    s32 free;   /* free clusters of 1 KB */
    s32 format; /* 0: not formatted (guess) */
    s32 fd;
    s32 size; /* bytes to read, or the clusters that a new save needs */
    void *buf;
} McPort; /* 0x24 */

#define MC_SIZE_WRONG 1
#define MC_SIZE_RIGHT 2

extern McPort gMcPort[2];

/* Unless noted, these return 1 when the operation has ended and 0 before; errors stay in `result`. */
s32 Mc_GetStep(void);
void Mc_ResetStep(void);
void Mc_Init(void);
s32 Mc_GetInfo(s32 port);
void Mc_GetInfoWait(s32 port);
void Mc_CheckWait(s32 port);
s32 Mc_Check(s32 port);
s32 Mc_Format(s32 port);
s32 Mc_CreateSave(s32 port, McSave *save);
s32 Mc_Write(s32 port, void *data, s32 size, McSave *save);
s32 Mc_Read(s32 port, void *data, s32 size, McSave *save);
s32 Mc_ReadAlloc(s32 port, McSave *save);
s32 Mc_CheckFiles(s32 port, McSave *save);
void Mc_SetNames(McSave *save, char *name, s32 a, s32 b, s32 isBt2);
s32 Mc_IsError(s32 result);
s32 Mc_GetDir(s32 port, s32 max, void *table);
s32 Mc_FindSave(s32 port, s32 isBt2);
s32 Mc_Checksum(u32 *data, s32 size, s32 set);
s32 Mc_GetNeeded(s32 port, McSave *save);

#ifdef BT2_PC
/*
 * Saving without a window. The game's own windows are only for what these cannot settle: no card, no save on it, an
 * error, or a game the player began without saving it.
 */
#define GAME_FLAG_ON_CARD 0x400 /* gGameWork->flags: the save on the card is the one of this game */

s32 Mc_HasSave(McSave *save);     /* 1 also when the card does not say: ask before writing */
s32 Mc_RestoreIcon(McSave *save); /* makes the icon files again that an imported save may lack */
s32 Mc_SaveQuietly(McSave *save); /* writes gSaveData, and makes the save if there is none and it has an icon */
s32 Mc_AutoSave(void);            /* 1: the card holds the game as it is now */
void Mc_SetOnCard(void);          /* the card has the game as it is now: it was just written or loaded */
void SaveIcon_Show(void);         /* an icon in the corner for two seconds: the game saved */
#endif

#endif
