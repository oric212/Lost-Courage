#ifndef SYS_FILE_H
#define SYS_FILE_H

#include "sys/lib.h"

/* Files are numbered through both archives: ids from 0x33B2 (13234) on lie in the second one. */
#define FILE_PART1_FIRST 0x33B2
#define FILE_SECTOR 2048

extern s32 gFilePartId[2];     /* partition numbers of zs2us_1.afs and zs2us_2.afs */
extern void *gFilePartInfo[2]; /* their directories, kept by CRI */

/* The sound players, created together with the file system (sys/adx.c). */
extern ADXT gAdxSe[2];
extern ADXT gAdxVoice;
extern ADXT gAdxBgm;
extern ADXT gAdxMap;

void *Mem_Alloc(s32 size);
void Mem_Free(void *ptr);

void File_Init(void);
void *File_Load(s32 id);
s32 File_LoadStep(s32 id, void *buf, s32 restart);
void File_ResetQueue(void);
void *File_QueueAdd(s32 id, void *buf, s32 restart);
s32 File_QueueStep(s32 start);
s32 File_GetSize(s32 id);
void *File_LoadByName(const char *name);

#endif
