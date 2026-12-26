#include "common.h"
#include "game/gsc_arg.h"

/*
 * The scenes of the story are scripts ("GSC"): lists of words, each a command with its values and options. Here: the
 * functions with which a command reads them, and some lists of the interpreter.
 */

/* One word of a script. */
typedef union {
    u32 word; /* from bit 8 on: number of a constant */
    struct {
        u8 kind; /* the low 4 bits: GSC_* */
        u8 id;   /* an option: its letter; a command: how many words of values follow */
        u8 num;  /* an option: how many words of values follow */
        u8 unk3;
    } b;
} GscWord;

#define GSC_IN_CMD 0x8 /* the word still belongs to the command */
#define GSC_OPTION 0x8
#define GSC_CONST 0xA

typedef struct {
    u32 unk0;
    s32 constOfs;
} GscFile;

/* The interpreter's state. */
typedef struct {
    u8 unk0[0x14];
    GscFile *file;
    GscWord *cmd; /* the command that runs */
    GscWord *cur; /* its next value */
} GscState;

typedef struct {
    s32 id;
    void *func;
} GscCmd;

typedef struct GscItem {
    struct GscItem *prev;
    struct GscItem *next;
    s32 unk8;
    s32 id; /* high half: the same for all that belong together */
} GscItem;

typedef struct {
    GscItem *first;
    GscItem *last;
    s32 num;
} GscList;

/* One part of a file with several scripts. */
typedef struct {
    u32 magic; /* "GSAC" */
    s32 dataOfs;
    s32 size;
    s32 id;
} GscPart; /* 0x10 */

#define GSC_PART_MAGIC 0x47534143

extern GscCmd *gGscCmds;
extern GscState *gGscThread;
extern GscList gGscRunning __attribute__((aligned(16)));
extern GscList gGscFreeScripts __attribute__((aligned(16)));
extern GscList gGscLoaded __attribute__((aligned(16)));
extern GscList gGscFreeThreads __attribute__((aligned(16)));

GscItem *List_GetFirst(GscList *list);
void List_AddFirst(GscList *list, GscItem *item);
void List_AddLast(GscList *list, GscItem *item);
GscItem *List_Remove(GscList *list, GscItem *item);
GscItem *List_GetNext(GscItem *item);

void *Gsc_GetConst(GscState *state, s32 kind);
void *Gsc_ReadConst(GscState *state, s32 kind);
s32 Gsc_IsConst(void);
s32 Gsc_GetIdGroup(s32 id);
void Gsc_FreeThread(GscItem *item);

static inline u32 Gsc_SwapBytes(u32 x) {
    u32 outer = (x >> 24) | (x << 24);
    u32 inner = ((x & 0xFF00) << 8) | ((x >> 8) & 0xFF00);

    return outer | inner;
}

s32 Gsc_GetInt(void) {
    return *(s32 *)Gsc_ReadConst(gGscThread, 0);
}

f32 Gsc_GetFloat(void) {
    return *(f32 *)Gsc_ReadConst(gGscThread, 1);
}

u32 *Gsc_GetText(void) {
    return Gsc_ReadConst(gGscThread, 2);
}

s32 Gsc_GetIntOr(s32 usual) {
    s32 *value = Gsc_ReadConst(gGscThread, 0);

    if (value == NULL) {
        return usual;
    }
    return *value;
}

f32 Gsc_GetFloatOr(f32 usual) {
    f32 *value = Gsc_ReadConst(gGscThread, 1);

    return value != NULL ? *value : usual;
}

u32 *Gsc_GetTextOr(u32 *usual) {
    u32 *value = Gsc_ReadConst(gGscThread, 2);

    return value != NULL ? value : usual;
}

s32 Gsc_SkipConst(void) {
    s32 isConst = Gsc_IsConst();

    if (isConst) {
        gGscThread->cur++;
    }
    return isConst;
}

void Gsc_Rewind(void) {
    gGscThread->cur = gGscThread->cmd + 1;
}

s8 Gsc_HasOption(s8 letter) {
    return Gsc_FindOption(letter, 0);
}

s8 Gsc_FindOption(s8 letter, s32 idx) {
    GscState *state = gGscThread;
    s8 isFound = 0;
    u32 kind;
    s32 n = 0;
    GscWord *word = state->cmd + state->cmd->b.id + 1;

    for (;;) {
        kind = word->word & 0xF;
        if (!(word->word & GSC_IN_CMD)) {
            break;
        }
        if (kind == GSC_OPTION && word->b.id == letter) {
            if (n >= idx) {
                isFound = 1;
                state->cur = word + 1;
                break;
            }
            n++;
            word = word + word->b.num + 1;
        } else {
            word++;
        }
    }
    return isFound;
}

s8 Gsc_GetOption(s32 idx) {
    GscState *state = gGscThread;
    s8 letter = 0;
    u32 kind;
    s32 n = 0;
    GscWord *word = state->cmd + state->cmd->b.id + 1;

    for (;;) {
        kind = word->word & 0xF;
        if (!(word->word & GSC_IN_CMD)) {
            break;
        }
        if (kind == GSC_OPTION) {
            if (n >= idx) {
                state->cur = word + 1;
                letter = word->b.id;
                break;
            }
            n++;
            word = word + word->b.num + 1;
        } else {
            word++;
        }
    }
    return letter;
}

s8 Gsc_CountOptions(void) {
    GscState *state = gGscThread;
    s8 num = 0;
    GscWord *word = state->cmd + state->cmd->b.id + 1;

    while (word->word & GSC_IN_CMD) {
        if ((word->word & 0xF) == GSC_OPTION) {
            num++;
            word = word + word->b.num + 1;
        } else {
            word++;
        }
    }
    return num;
}

s8 Gsc_CountOption(s8 letter) {
    GscState *state = gGscThread;
    s8 num = 0;
    GscWord *word = state->cmd + state->cmd->b.id + 1;

    while (word->word & GSC_IN_CMD) {
        if ((word->word & 0xF) == GSC_OPTION) {
            if (word->b.id == letter) {
                num++;
            }
            word = word + word->b.num + 1;
        } else {
            word++;
        }
    }
    return num;
}

s32 Gsc_IsConst(void) {
    return (gGscThread->cur->word & 0xF) == GSC_CONST;
}

s32 Gsc_MakeGroup(s32 group) {
    return group << 16;
}

s32 Gsc_MakeId(s32 group, s32 num) {
    return group | (num & 0xFFFF);
}

s32 Gsc_GetIdGroup(s32 id) {
    return id & 0xFFFF0000;
}

GscWord *Gsc_GetNextCmd(GscWord *cmd) {
    s32 num = cmd->b.id;
    s32 size;
    GscWord *word = cmd + num + 1;

    while (word->word & GSC_IN_CMD) {
        if ((word->word & 0xF) == GSC_OPTION) {
            size = word->b.num + 1;
            num += size;
            word = word + word->b.num + 1;
        } else {
            word++;
        }
    }
    return cmd + num + 1;
}

void *Gsc_GetConst(GscState *state, s32 kind) {
    u32 word = state->cur->word;
    s32 *base = (s32 *)((u32)state->file + state->file->constOfs);
    void *value = NULL;

    if ((word & 0xF) == GSC_CONST) {
        value = base + (word >> 8);
    }
    return value;
}

void *Gsc_ReadConst(GscState *state, s32 kind) {
    void *value = Gsc_GetConst(state, kind);

    if (value != NULL) {
        state->cur++;
    }
    return value;
}

void *Gsc_FindCmd(s32 id) {
    GscCmd *cmd;
    void *func = NULL;

    for (cmd = gGscCmds; cmd->func != NULL; cmd++) {
        if (cmd->id == id) {
            func = cmd->func;
            break;
        }
    }
    return func;
}

GscItem *Gsc_GetFreeScript(void) {
    return List_GetFirst(&gGscFreeScripts);
}

void Gsc_UseScript(GscItem *item) {
    List_Remove(&gGscFreeScripts, item);
    List_AddLast(&gGscLoaded, item);
}

void Gsc_FreeScript(GscItem *item) {
    GscItem *cur = List_GetFirst(&gGscRunning);
    GscItem *next;

    while (cur != NULL) {
        next = List_GetNext(cur);
        if (Gsc_GetIdGroup(cur->id) == item->id) {
            Gsc_FreeThread(cur);
        }
        cur = next;
    }
    List_Remove(&gGscLoaded, item);
    List_AddLast(&gGscFreeScripts, item);
}

GscItem *Gsc_GetFreeThread(void) {
    return List_GetFirst(&gGscFreeThreads);
}

void Gsc_UseThread(GscItem *item) {
    List_Remove(&gGscFreeThreads, item);
    List_AddFirst(&gGscRunning, item);
}

void Gsc_FreeThread(GscItem *item) {
    List_Remove(&gGscRunning, item);
    List_AddLast(&gGscFreeThreads, item);
}

void *Gsc_FindPart(void *file, s32 id) {
    GscPart *part = (GscPart *)((u32)file + ((s32 *)file)[1]);
    void *data = NULL;
    u8 *end;

    while (Gsc_SwapBytes(part->magic) == GSC_PART_MAGIC) {
        if (part->id == id) {
            data = (void *)((u32)part + part->dataOfs);
            break;
        }
        end = (u8 *)part + part->size;
        end += part->dataOfs;
        part = (GscPart *)(end + 0x10);
    }
    return data;
}
