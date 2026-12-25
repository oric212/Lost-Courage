#ifndef GAME_GSC_H
#define GAME_GSC_H

#include "types.h"

/*
 * Runs the scripts of the story ("GSC"). A script has parts with numbers; each part that is started becomes a thread.
 * Scripts and threads are named by ids: the high half is the script's, the low half counts its threads.
 */

/* What a command's function is called for. */
#define GSC_CALL_START 0 /* 1: is over at once */
#define GSC_CALL_END 1
#define GSC_CALL_STEP 2 /* 1: is over */
#define GSC_CALL_DRAW 3

typedef s32 (*GscFunc)(s32 call, void *work);

void Gsc_InitNum(void *cmds, s32 scriptMax, s32 threadMax);
void Gsc_Init(void *cmds); /* for 10 scripts and 50 threads */
void Gsc_Term(void);
void func_0029F240(void);
void Gsc_SetCmds(void *cmds);
void Gsc_Step(void);
void Gsc_Draw(void);
s32 Gsc_Load(void *file); /* the id of the script */
void Gsc_Unload(s32 id);
s32 Gsc_IsLoaded(s32 id);
s32 Gsc_GetScriptNum(void);
s32 Gsc_IsRunning(s32 id);
s32 Gsc_GetThreadNum(void);
s32 Gsc_GetTime(s32 id);
s32 Gsc_StartFirst(s32 script);
s32 Gsc_Start(s32 script, s32 part); /* the id of the thread */
void Gsc_Stop(s32 id);
s32 Gsc_HasPart(s32 script, s32 part);
s32 Gsc_StartHere(s32 part); /* another part of the script that runs */
s32 Gsc_GetCurTime(void);

#endif
