#include "common.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/com.h"
#include "sys/file.h"
#include "sys/lib.h"

/* The opponent controlled by the console: set-up and one frame of it. */

typedef struct ComChara ComChara;

typedef struct {
    u8 unk0[0x30];
    s32 unk30;
    s32 unk34;
} ComMember;

f32 Fighter_GetMotionRate(ComChara *chara);
f32 Fighter_GetMotionLength(ComChara *chara);
f32 Fighter_GetMotionSpeed(ComChara *chara);
s32 Fighter_GetMotion(ComChara *chara);
ComMember *Fighter_GetCurMember(ComChara *chara);
s32 Side_IsCharaChanged(s32 side);
s32 Side_IsFrozen(s32 side);
s32 func_0023FCE8(ComChara *chara, s32 level);
s32 func_0023FD38(ComChara *chara, s32 level);
s32 func_0023FD58(ComChara *chara, s32 level);
s32 func_0023FD78(ComChara *chara, s32 level);
s32 func_0023FD98(ComChara *chara, s32 level);

ComSys *gCom = NULL;

void Com_BindFiles(void) {
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        Com_BindData();
        Com_BindNodes();
    }
}

void Com_ResetAll(void) {
    s32 i;

    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        gCom->frame = 0;
        for (i = 0; i < gCom->num; i++) {
            ComWork *com = Com_Get(i);
            ComChara *chara;

            com->side = i;
            com->chara = i;
            Com_InitSeq(com);
            Com_BindSide(com);
            com->pad.stick[0] = 0x80;
            com->pad.stick[1] = 0x80;
            com->pad.stick[2] = 0x80;
            com->pad.stick[3] = 0x80;
            com->prevPad.stick[0] = 0x80;
            com->prevPad.stick[1] = 0x80;
            com->prevPad.stick[2] = 0x80;
            com->prevPad.stick[3] = 0x80;
            chara = Com_GetChara(com);
            com->speed = Fighter_GetCurMember(chara)->unk30;
            com->level = Fighter_GetCurMember(chara)->unk34;
            com->unk11D8 = func_0023FCE8(chara, com->level);
            com->unk11DC = func_0023FD38(chara, com->level);
            com->unk11E0 = func_0023FD58(chara, com->level);
            com->unk11E4 = func_0023FD78(chara, com->level);
            com->unk11E8 = func_0023FD98(chara, com->level);
        }
    }
}

void Com_Rebind(void) {
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        Com_BindNodes();
    }
}

void Com_RebindSide(s32 side) {
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        Com_BindSide(Com_Get(side));
    }
}

void Com_Init(s32 num) {
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        gCom = Mem_Alloc(sizeof(ComSys));
        memset(gCom, 0, sizeof(ComSys));
        gCom->num = num;
        gCom->work = Mem_Alloc(gCom->num * sizeof(ComWork));
        memset(gCom->work, 0, gCom->num * sizeof(ComWork));
        Com_BindFiles();
        Com_ResetAll();
    }
}

void Com_Term(void) {
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT) && gCom != NULL) {
        if (gCom->work != NULL) {
            Mem_Free(gCom->work);
            gCom->work = NULL;
        }
        Mem_Free(gCom);
        gCom = NULL;
    }
}

void Com_Update(void) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return;
    }
    if (gBattle->flags & 0x2000) {
        return;
    }
    if (gBattle->flags & 0x100) {
        return;
    }
    if (BattleState_GetPhase() < 2) {
        return;
    }
    gCom->frame++;
    if (gCom->frame < 23) {
        return;
    }
    for (i = 0; i < gCom->num; i++) {
        if ((gBattle->side + i)->unk1C4 && !Side_IsFrozen(i)) {
            ComWork *com = &gCom->work[i];
            ComChara *chara = Com_GetChara(com);

            com->speed = Fighter_GetCurMember(chara)->unk30;
            com->level = Fighter_GetCurMember(chara)->unk34;
            if (Side_IsCharaChanged(i)) {
                com->unk11D8 = func_0023FCE8(chara, com->level);
                com->unk11DC = func_0023FD38(chara, com->level);
                com->unk11E0 = func_0023FD58(chara, com->level);
                com->unk11E4 = func_0023FD78(chara, com->level);
                com->unk11E8 = func_0023FD98(chara, com->level);
            }
            Com_ClearPad(com);
            Com_UpdateState(com);
            Com_Think(com);
            com->seq.isBusy = Com_RunSeq(com);
            Com_UpdatePath(com);
            Com_FollowPath(com);
        }
    }
}

s32 Com_GetMotion(ComWork *com) {
    return Fighter_GetMotion(Com_GetChara(com));
}

/* How far its motion is, 0 .. 1. */
f32 Com_GetMotionRate(ComWork *com) {
    return Fighter_GetMotionRate(Com_GetChara(com));
}

f32 Com_GetMotionLength(ComWork *com) {
    return Fighter_GetMotionLength(Com_GetChara(com));
}

f32 Com_GetMotionSpeed(ComWork *com) {
    return Fighter_GetMotionSpeed(Com_GetChara(com));
}

f32 Com_GetMotionStep(ComWork *com) {
    return Com_GetMotionSpeed(com) / Com_GetMotionLength(com);
}
