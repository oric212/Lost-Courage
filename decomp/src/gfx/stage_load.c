#include "common.h"
#include "gfx/stage.h"
#include "sys/file.h"

/* Loads a stage's file. Two of them are kept in a place of their own. */

#define KEPT_SIZE 0x4B0800
#define KEPT_FIRST 0x3E07 /* the two files */

/* The start of the battle's work. */
typedef struct {
    void *unk0;
    void *file;
    void *kept; /* the place for the two files */
} StageFiles;

u8 gStageIsKeptLoaded = 0;
u8 gStageIsKept = 0; /* `file` is `kept` */

void StageFile_Free(void) {
    StageFiles *files;

    if (gStageIsKept != 1) {
        files = (StageFiles *)gBattle;
        if (files->file != NULL) {
            Stage_Term();
            Mem_Free(files->file);
            files->file = NULL;
        }
    }
}

void StageFile_Init(void) {
    StageFiles *files = (StageFiles *)gBattle;

    files->kept = Mem_Alloc(KEPT_SIZE);
    gStageIsKeptLoaded = 0;
    Stage_ClearFileId();
}

void StageFile_Term(void) {
    StageFiles *files = (StageFiles *)gBattle;

    Stage_Term();
    if (files->kept != NULL) {
        Mem_Free(files->kept);
        files->kept = NULL;
    }
    if (gStageIsKept == 1) {
        files->file = NULL;
        return;
    }
    if (files->file != NULL) {
        Mem_Free(files->file);
        files->file = NULL;
    }
    Stage_ClearFileId();
}

/* Returns whether something is loaded. */
s32 StageFile_Load(u8 isFirst, s32 id) {
    StageFiles *files = (StageFiles *)gBattle;

    if ((u32)(id - KEPT_FIRST) < 2) {
        if (gStageIsKeptLoaded == 1) {
            files->file = files->kept;
            gStageIsKept = 1;
            return 0;
        }
        gStageIsKeptLoaded = 1;
        files->file = files->kept = File_QueueAdd(id, files->kept, isFirst != 0);
        gStageIsKept = 1;
    } else {
        if (!gStageIsKept && files->file != NULL) {
            Mem_Free(files->file);
            files->file = NULL;
        }
        files->file = File_QueueAdd(id, NULL, isFirst != 0);
        gStageIsKept = 0;
    }
    return 1;
}

void StageFile_Use(void) {
    Stage_InitFile();
}
