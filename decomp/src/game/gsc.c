#include "common.h"
#include "game/gsc.h"
#include "game/gsc_arg.h"
#include "sys/file.h"
#include "sys/list.h"

/* The interpreter of the story's scripts; the other half stands in gsc_arg.c. */

/* One word of a script. */
typedef union {
    u32 word;
    struct {
        u16 head;
        u16 id; /* of the command */
    } h;
    struct {
        u16 head;
        s16 id; /* of the part that is started */
    } part;
} GscWord;

/* The kind of a word: its low 4 bits. */
#define GSC_KIND(cmd) ((cmd)->word & 0xF)
#define GSC_END 0
#define GSC_CMD 1
#define GSC_FORK 2 /* starts another part */
#define GSC_CALL 3 /* the same, and waits for its end */
#define GSC_IN_CMD 0x8

/* One part of a file. */
typedef struct {
    u32 magic; /* "GSAC" */
    s32 dataOfs;
    s32 size;
    s32 id;
} GscPart; /* 0x10 */

#define GSC_PART_MAGIC 0x47534143

#define PART_DATA(part) ((u32)(part) + (part)->dataOfs)

typedef struct {
    ListNode node;
    s32 unk8;
    s32 id;
    s32 startNum; /* 0x10: how many threads it has had */
    void *file;
    GscPart *head;
    GscPart *code;
    GscPart *consts; /* 0x20 */
} GscScript;         /* 0x24 */

typedef struct {
    ListNode node;
    s32 unk8;
    s32 id;
    s32 part; /* 0x10 */
    GscPart *consts;
    GscWord *cmd;
    GscWord *cur;
    s32 flags; /* 0x20 */
    s32 time;  /* 10 for each step of the command */
    s32 child;
    u8 work[0x20]; /* 0x2C: for the command's function */
} GscThread;       /* 0x4C */

#define THREAD_STARTED 1 /* the command's function has been called with GSC_CALL_START */

extern u8 gGscIsReady; /* 0x387DB4: before the 8-aligned start of this .sdata, so defined elsewhere */
void *gGscCmds = NULL;
s32 gGscLoadNum = 0;
s32 gGscScriptMax = 0;
GscScript *gGscScripts = NULL;
GscThread *gGscThread = NULL; /* the one that runs */
s32 gGscThreadMax = 0;
GscThread *gGscThreads = NULL;

extern List gGscRunning __attribute__((aligned(16)));
extern List gGscFreeScripts __attribute__((aligned(16)));
extern List gGscLoaded __attribute__((aligned(16)));
extern List gGscFreeThreads __attribute__((aligned(16)));

void *Gsc_FindCmd(s32 id);
s32 Gsc_GetIdGroup(s32 id);
void *Gsc_FindPart(void *file, s32 id, s32 a);
s32 Gsc_MakeGroup(s32 group);
s32 Gsc_MakeId(s32 group, s32 num);
GscWord *Gsc_GetNextCmd(GscWord *cmd);  /* the command behind it */
GscScript *Gsc_GetFreeScript(void);        /* a free script */
void Gsc_UseScript(GscScript *script); /* is loaded now */
void Gsc_FreeScript(GscScript *script); /* is free again, with its threads */
GscThread *Gsc_GetFreeThread(void);        /* a free thread */
void Gsc_UseThread(GscThread *thread); /* runs now */
void Gsc_FreeThread(GscThread *thread); /* is free again */

void GscThread_Run(GscThread *thread);
GscScript *Gsc_FindScript(s32 id);
GscThread *Gsc_FindThread(s32 id);
GscThread *Gsc_GetThread(void);
void Gsc_PrintCmd(GscWord *cmd, void *consts);
void Gsc_PrintScript(GscScript *script);

static __inline__ GscPart *GscPart_GetNext(GscPart *part) {
    u8 *data = (u8 *)part + part->size;

    return (GscPart *)(data + part->dataOfs + sizeof(GscPart));
}

static inline u32 Gsc_SwapBytes(u32 x) {
    u32 outer = ((x & 0xFF000000) >> 24) | (x << 24);
    u32 inner = ((x & 0xFF00) << 8) | ((x & 0xFF0000) >> 8);

    return outer | inner;
}

void Gsc_InitNum(void *cmds, s32 scriptMax, s32 threadMax) {
    s32 i;

    gGscIsReady = 1;
    gGscScripts = Mem_Alloc(scriptMax * sizeof(GscScript));
    gGscThreads = Mem_Alloc(threadMax * sizeof(GscThread));
    gGscCmds = cmds;
    gGscScriptMax = scriptMax;
    gGscLoadNum = 0;
    List_Init(&gGscLoaded);
    List_Init(&gGscFreeScripts);
    gGscThreadMax = threadMax;
    gGscThread = NULL;
    List_Init(&gGscRunning);
    List_Init(&gGscFreeThreads);
    for (i = 0; i < gGscScriptMax; i++) {
        List_AddLast(&gGscFreeScripts, &gGscScripts[i].node);
    }
    for (i = 0; i < gGscThreadMax; i++) {
        List_AddLast(&gGscFreeThreads, &gGscThreads[i].node);
    }
}

void Gsc_Init(void *cmds) {
    Gsc_InitNum(cmds, 10, 50);
}

void Gsc_Term(void) {
    List_Init(&gGscLoaded);
    List_Init(&gGscFreeScripts);
    List_Init(&gGscRunning);
    List_Init(&gGscFreeThreads);
    Mem_Free(gGscScripts);
    Mem_Free(gGscThreads);
    gGscIsReady = 0;
    gGscCmds = NULL;
    gGscThread = NULL;
}

void func_0029F240(void) {
}

void Gsc_SetCmds(void *cmds) {
    gGscCmds = cmds;
}

void Gsc_Step(void) {
    GscThread *thread;
    GscThread *next;

    if (gGscIsReady) {
        thread = (GscThread *)List_GetFirst(&gGscRunning);
        while (thread != NULL) {
            next = (GscThread *)List_GetNext(&thread->node);
            GscThread_Run(thread);
            thread = next;
        }
        gGscThread = NULL;
    }
}

void Gsc_Draw(void) {
    GscThread *thread;

    if (gGscIsReady) {
        thread = (GscThread *)List_GetFirst(&gGscRunning);
        while (thread != NULL) {
            GscWord *cmd;

            gGscThread = thread;
            cmd = thread->cmd;
            if (GSC_KIND(cmd) == GSC_CMD) {
                GscFunc func = Gsc_FindCmd(cmd->h.id);

                Gsc_Rewind();
                func(GSC_CALL_DRAW, thread->work);
            }
            thread = (GscThread *)List_GetNext(&thread->node);
        }
        gGscThread = NULL;
    }
}

static __inline__ s32 GscThread_Call(GscThread *thread, GscFunc func, s32 call) {
    Gsc_Rewind();
    return func(call, thread->work);
}

/* All commands up to one that takes longer. */
void GscThread_Run(GscThread *thread) {
    s32 goesOn = 1;
    GscWord *cmd;
    GscFunc func;
    s32 isOver;

    gGscThread = thread;
    do {
        cmd = thread->cmd;
        switch ((s32)GSC_KIND(cmd)) {
            case GSC_END:
                Gsc_FreeThread(thread);
                goesOn = 0;
                break;
            case GSC_FORK:
                Gsc_StartHere(cmd->part.id);
                thread->cmd++;
                thread->flags = 0;
                thread->time = 0;
                break;
            case GSC_CALL: {
                s32 id = cmd->part.id;

                if (!(thread->flags & THREAD_STARTED)) {
                    thread->child = Gsc_StartHere(id);
                    thread->flags |= THREAD_STARTED;
                }
                if (!Gsc_IsRunning(thread->child)) {
                    thread->flags = 0;
                    thread->time = 0;
                    thread->cmd++;
                } else {
                    goesOn = 0;
                }
                break;
            }
            case GSC_CMD:
                isOver = 0;
                func = Gsc_FindCmd(cmd->h.id);
                if (!(thread->flags & THREAD_STARTED)) {
                    isOver = GscThread_Call(thread, func, GSC_CALL_START);
                    thread->flags |= THREAD_STARTED;
                }
                if (isOver || GscThread_Call(thread, func, GSC_CALL_STEP)) {
                    GscThread_Call(thread, func, GSC_CALL_END);
                    thread->cmd = Gsc_GetNextCmd(thread->cmd);
                    thread->flags = 0;
                    thread->time = 0;
                } else {
                    goesOn = 0;
                    thread->time += 10;
                }
                break;
        }
    } while (goesOn);
}

s32 Gsc_Load(void *file) {
    GscScript *script = Gsc_GetFreeScript();
    GscPart *part;
    u8 *end;
    u8 *end2;

    script->id = Gsc_MakeGroup(gGscLoadNum);
    script->startNum = 0;
    gGscLoadNum++;
    script->file = file;
    part = (GscPart *)PART_DATA((GscPart *)file);
    script->head = part;
    end = (u8 *)part + part->size;
    end += part->dataOfs;
    part = (GscPart *)(end + sizeof(GscPart));
    script->code = part;
    end2 = (u8 *)part + part->size;
    end2 += part->dataOfs;
    part = (GscPart *)(end2 + sizeof(GscPart));
    script->consts = part;
    Gsc_UseScript(script);
    return script->id;
}

void Gsc_Unload(s32 id) {
    GscScript *script = Gsc_FindScript(id);

    if (script != NULL) {
        Gsc_FreeScript(script);
    }
}

GscScript *Gsc_FindScript(s32 id) {
    GscScript *cur = (GscScript *)List_GetFirst(&gGscLoaded);
    GscScript *script = NULL;

    while (cur != NULL) {
        if (cur->id == id) {
            script = cur;
            break;
        }
        cur = (GscScript *)List_GetNext(&cur->node);
    }
    return script;
}

s32 Gsc_IsLoaded(s32 id) {
    return Gsc_FindScript(id) != NULL;
}

s32 Gsc_GetScriptNum(void) {
    return List_GetNum(&gGscLoaded);
}

GscThread *Gsc_FindThread(s32 id) {
    GscThread *cur = (GscThread *)List_GetFirst(&gGscRunning);
    GscThread *thread = NULL;

    while (cur != NULL) {
        if (cur->id == id) {
            thread = cur;
            break;
        }
        cur = (GscThread *)List_GetNext(&cur->node);
    }
    return thread;
}

s32 Gsc_IsRunning(s32 id) {
    return Gsc_FindThread(id) != NULL;
}

s32 Gsc_GetThreadNum(void) {
    return List_GetNum(&gGscRunning);
}

s32 Gsc_GetTime(s32 id) {
    GscThread *thread = Gsc_FindThread(id);
    s32 time = 0;

    if (thread != NULL) {
        time = thread->time;
    }
    return time;
}

s32 Gsc_StartFirst(s32 script) {
    return Gsc_Start(script, -1);
}

s32 Gsc_Start(s32 scriptId, s32 part) {
    GscScript *script = Gsc_FindScript(scriptId);
    GscThread *thread = Gsc_GetFreeThread();

    thread->part = part;
    thread->id = Gsc_MakeId(scriptId, script->startNum);
    script->startNum++;
    thread->consts = script->consts;
    thread->cmd = Gsc_FindPart(script->code, part, 1);
    thread->cur = NULL;
    thread->flags = 0;
    thread->time = 0;
    thread->child = 0;
    Gsc_UseThread(thread);
    return thread->id;
}

void Gsc_Stop(s32 id) {
    GscThread *thread = Gsc_FindThread(id);

    if (thread != NULL) {
        Gsc_FreeThread(thread);
    }
}

s32 Gsc_HasPart(s32 scriptId, s32 part) {
    GscScript *script = Gsc_FindScript(scriptId);

    return Gsc_FindPart(script->code, part, 0) != NULL;
}

GscThread *Gsc_GetThread(void) {
    return gGscThread;
}

s32 Gsc_StartHere(s32 part) {
    GscThread *last = Gsc_GetThread();
    s32 id = Gsc_Start(Gsc_GetIdGroup(last->id), part);

    GscThread_Run(Gsc_FindThread(id));
    gGscThread = last;
    return id;
}

s32 Gsc_GetCurTime(void) {
    return Gsc_GetTime(Gsc_GetThread()->id);
}

/* What follows once printed scripts for the programmers; only the steps through the words are left. */
void Gsc_PrintLoaded(s32 id) {
    Gsc_PrintScript(Gsc_FindScript(id));
}

void Gsc_PrintCurCmd(void) {
    Gsc_PrintCmd(gGscThread->cmd, (void *)PART_DATA(gGscThread->consts));
}

/*
 * Of its body only a test of the kind is left, whose result nothing uses. `text` stands for what the ten kinds once
 * printed (guess): the assignments leave no code, but go late enough to keep the test.
 */
void Gsc_PrintCmd(GscWord *cmd, void *consts) {
    char *names[5] = { "int   ", "float ", "string", NULL, NULL };
    char *name = names[0];
    char *text = name;

    do {
        switch (GSC_KIND(cmd)) {
            case 1:
                text = name;
                break;
            case 2:
                text = name;
                break;
            case 3:
                text = name;
                break;
            case 4:
                text = name;
                break;
            case 5:
                text = name;
                break;
            case 6:
                text = name;
                break;
            case 7:
                text = name;
                break;
            case 8:
                text = name;
                break;
            case 9:
                text = name;
                break;
            case 10:
                text = name;
                break;
            default:
                text = NULL;
                break;
        }
        cmd++;
    } while (cmd->word & GSC_IN_CMD);
}

void Gsc_PrintScript(GscScript *script) {
    GscPart *part = (GscPart *)PART_DATA(script->code);
    void *consts = (void *)PART_DATA(script->consts);
    GscWord *cmd;

    while (Gsc_SwapBytes(part->magic) == GSC_PART_MAGIC) {
        cmd = (GscWord *)PART_DATA(part);
        while (GSC_KIND(cmd) != GSC_END) {
            Gsc_PrintCmd(cmd, consts);
            cmd = Gsc_GetNextCmd(cmd);
        }
        part = GscPart_GetNext(part);
    }
}

/* Only the commands with that number. */
void Gsc_PrintCmds(GscScript *script, s32 id) {
    GscPart *part = (GscPart *)PART_DATA(script->code);
    void *consts = (void *)PART_DATA(script->consts);
    GscWord *cmd;

    while (Gsc_SwapBytes(part->magic) == GSC_PART_MAGIC) {
        cmd = (GscWord *)PART_DATA(part);
        while (GSC_KIND(cmd) != GSC_END) {
            if (GSC_KIND(cmd) == GSC_CMD && cmd->h.id == id) {
                Gsc_PrintCmd(cmd, consts);
            }
            cmd = Gsc_GetNextCmd(cmd);
        }
        part = GscPart_GetNext(part);
    }
}
