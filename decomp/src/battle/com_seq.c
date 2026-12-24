#include "common.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/com.h"
#include "sys/lib.h"

/* The player of the button sequences that the opponent is controlled with. */

typedef struct {
    u8 unk0[0x990];
    void *unk990;
} CharaFile;

typedef struct {
    u8 unk0[0xA30];
    f32 unkA30;
    u8 unkA34[0xAFC];
    CharaFile *file;
} ComChara;

typedef struct {
    u8 unk0[0xC];
    s32 unkC;
} ComGauge;

s32 func_00122EC0(ComWork *com, s32 arg1, s32 arg2);
void func_00120E98(ComWork *com, s32 arg1);
s32 func_00120CC8(ComWork *com);
void func_00121218(ComWork *com, s32 bit);
void func_00121270(ComWork *com);
void func_00121388(ComWork *com);
void func_00123CD8(ComWork *com, f32 *from, f32 *to);
void func_00124098(ComWork *com);
s32 func_001FA3A8(s32 motion); /* its flags */
ComGauge *func_00202E80(ComChara *chara);
s32 func_00203B88(ComChara *chara);
f32 func_00207EE8(s32 side);
void func_00208DE8(s32 side, f32 *pos, s32 arg2);
s32 func_0020A658(s32 side);
s32 func_0023F430(ComChara *chara);
s32 func_00241718(ComChara *chara, s32 arg1);

u8 Com_StartNext(ComWork *com, s32 motion);
void Com_StopCurrent(ComWork *com);

const s16 sMotionGroup[45][4] = {
    { 0, 1, 50, 51 },         { 67, 72, -1, -1 },       { 68, 73, -1, -1 },       { 69, 74, -1, -1 },
    { 70, 75, -1, -1 },       { 71, 76, -1, -1 },       { 86, 89, -1, -1 },       { 87, 90, -1, -1 },
    { 88, 91, -1, -1 },       { 2, 11, 14, -1 },        { 3, 12, 15, -1 },        { 50, 51, -1, -1 },
    { 24, 25, -1, -1 },       { 44, 45, -1, -1 },       { 41, 53, -1, -1 },       { 42, 54, -1, -1 },
    { 40, 52, -1, -1 },       { 35, 38, -1, -1 },       { 35, 38, 36, -1 },       { 243, 244, 251, 252 },
    { 245, 246, 247, 248 },   { 276, 278, 277, -1 },    { 235, 236, -1, -1 },     { 64, 65, -1, -1 },
    { 125, 126, -1, -1 },     { 256, 257, -1, -1 },     { 258, 259, -1, -1 },     { 260, 261, -1, -1 },
    { 262, 263, -1, -1 },     { 264, 265, -1, -1 },     { 210, 211, -1, -1 },     { 437, 438, -1, -1 },
    { 47, 48, -1, -1 },       { 131, 132, 133, -1 },    { 144, 147, 150, -1 },    { 145, 148, 151, -1 },
    { 146, 149, 152, -1 },    { 213, 214, -1, -1 },     { 204, 205, 207, 208 },   { 206, 209, -1, -1 },
    { 407, 408, -1, -1 },     { 286, 287, 288, 289 },   { 320, 321, 322, 323 },   { 354, 355, 356, 357 },
    { 287, 321, 355, -1 },
};

u8 Com_IsInGroup(ComWork *com, s32 motion, s32 group, u16 flags) {
    s32 isLoose;
    s32 i;

    if (group < 0) {
        goto none;
    }
    if (group >= 45) {
    none:
        group = 0;
    }
    isLoose = flags & 0x10;
    for (i = 0; i < 4; i++) {
        if (sMotionGroup[group][i] == motion) {
            if (func_00126058(com, 2, 2)) {
                return 1;
            }
            if (!isLoose) {
                break;
            }
            return 1;
        }
    }
    return 0;
}

u8 Com_IsMotion(ComWork *com, s32 motion, s32 wanted, u16 flags) {
    if (wanted >= 10000) {
        return Com_IsInGroup(com, motion, wanted - 10000, flags);
    }
    if (motion == wanted) {
        if (func_00126058(com, 2, 2)) {
            return 1;
        }
        if (flags & 0x10) {
            return 1;
        }
    }
    return 0;
}

/* The buttons of a step, as the controller would report them. */
u32 Com_GetPad(ComStep *step, u32 dirs, s32 frame, s32 speed) {
    s32 period;
    u32 pad = 0;
    s32 hold;
    s32 press;
    s32 start;
    s32 isStart;

    period = 7 - speed;
    if (period < 3) {
        period = 3;
    }
    isStart = frame < period;
    hold = step->hold;
    press = step->press;
    if (hold & 1) {
        pad |= 0x2000;
    }
    if (hold & 2) {
        pad |= 0x4000;
    }
    if (hold & 4) {
        pad |= 0x1000;
    }
    if (hold & 8) {
        pad |= 0x8000;
    }
    if (hold & 0x10) {
        pad |= 0x10;
    }
    if (hold & 0x20) {
        pad |= 0x40;
    }
    if (hold & 0x40) {
        pad |= 0x80;
    }
    if (hold & 0x80) {
        pad |= 0x20;
    }
    if (hold & 0x100) {
        pad |= 0x400;
    }
    if (hold & 0x200) {
        pad |= 0x100;
    }
    if (hold & 0x400) {
        pad |= 2;
    }
    if (hold & 0x800) {
        pad |= 0x800;
    }
    if (hold & 0x1000) {
        pad |= 0x200;
    }
    if (hold & 0x2000) {
        pad |= 4;
    }
    start = press | step->start;
    if (isStart) {
        press = start;
    }
    if (frame % period == 1) {
        if (press & 1) {
            pad |= dirs ^ 0x2000;
        }
        if (press & 2) {
            pad |= dirs ^ 0x4000;
        }
        if (press & 4) {
            pad |= dirs ^ 0x1000;
        }
        if (press & 8) {
            pad |= dirs ^ 0x8000;
        }
        if (press & 0x10) {
            pad |= dirs ^ 0x10;
        }
        if (press & 0x20) {
            pad |= dirs ^ 0x40;
        }
        if (press & 0x40) {
            pad |= dirs ^ 0x80;
        }
        if (press & 0x80) {
            pad |= dirs ^ 0x20;
        }
        if (press & 0x100) {
            pad |= dirs ^ 0x400;
        }
        if (press & 0x200) {
            pad |= dirs ^ 0x100;
        }
        if (press & 0x400) {
            pad |= dirs ^ 2;
        }
        if (press & 0x800) {
            pad |= dirs ^ 0x800;
        }
        if (press & 0x1000) {
            pad |= dirs ^ 0x200;
        }
        if (press & 0x2000) {
            pad |= dirs ^ 4;
        }
    }
    return pad;
}

u8 Com_TestStep(ComWork *com, ComStep *step) {
    ComSeq *seq = &com->seq;
    ComState *state = &com->state;
    ComChara *chara = func_00126040(com);
    s32 arg = step->arg;
    f32 value = arg;

    switch (step->cond) {
    case 0:
        return 1;
    case 1:
        if (Com_GetMotionRate(com) + Com_GetMotionStep(com) * 2.0f >= value * 0.01f) {
            return 1;
        }
        return 0;
    case 2:
        if (state->dist < func_00207EE8(com->side) * (value * 0.1f)) {
            return 1;
        }
        return 0;
    case 3:
        return seq->frame > arg * 3;
    case 4:
        if (func_00126058(com, 1, 1)) {
            return 1;
        }
        if (state->unk8C & 0x40) {
            return 1;
        }
        return 0;
    case 5:
        return func_00126058(com, 2, 1) != 0;
    case 6:
        return func_00126058(com, 2, 0x200) == 0;
    case 7:
        return state->unk148 == 0;
    case 8:
        if ((state->unk18 & 1)) {
            return 0;
        }
        return 1;
    case 9:
        if (state->unk148 != 0) {
            break;
        }
    case 18:
        if (!state->unk124) {
            if (!state->unk125) {
                return 1;
            }
        }
        return 0;
    case 10:
        if (state->unk134 < value) {
            return 1;
        }
        return 0;
    case 11:
        if (state->unk120 > -1.0f && state->unk120 <= value + 0.01f) {
            if (state->unk90 != 26) {
                return 1;
            }
        }
        return 0;
    case 12:
        if (state->dist < value * 10.0f) {
            return 1;
        }
        return 0;
    case 13:
        if (func_00202E80(chara)->unkC < arg * 1000) {
            return 0;
        }
        return 1;
    case 14:
        if (state->unk84 < value) {
            return 1;
        }
        return 0;
    case 15:
        if (chara->unkA30 >= value * 0.01f) {
            return 1;
        }
        return 0;
    case 16:
        if (func_00202E80(chara)->unkC < func_00241718(chara, 2)) {
            return 0;
        }
        return 1;
    case 17:
        if (func_00202E80(chara)->unkC < func_00241718(chara, 3)) {
            return 0;
        }
        return 1;
    }
    return 0;
}

/* The last step is done: goes on with the next sequence, or waits until the motion ends. */
void Com_EndSeq(ComWork *com) {
    ComSeq *seq = &com->seq;

    if (Com_StartNext(com, seq->motion)) {
        return;
    }
    if (!Com_IsMotion(com, Com_GetMotion(com), seq->motion, 0x10)) {
        Com_Stop(com);
    }
}

u8 Com_IsInterrupted(ComWork *com, u16 flags) {
    if (flags & 4) {
        if (func_00126058(com, 0, 2)) {
            return 1;
        }
    }
    if (flags & 8) {
        if (func_00126058(com, 0, 4)) {
            return 1;
        }
    }
    if (flags & 0x20) {
        if (!(func_001FA3A8(Com_GetMotion(com)) & 0x100010)) {
            return 1;
        }
    }
    if (flags & 0x40) {
        if (func_00126058(com, 0, 0x800)) {
            return 1;
        }
        if (func_00126058(com, 8, 1)) {
            return 1;
        }
        if (func_0023F430(func_00126040(com)) & 0x80) {
            if (!func_00203B88(func_00126040(com))) {
                return 1;
            }
        }
    }
    if (flags & 0x80) {
        if (func_00126058(com, 0, 1)) {
            return 1;
        }
    }
    return 0;
}

u8 Com_IsHit(ComWork *com, u16 flags) {
    if ((u16)(flags & 1)) {
        if (func_00126058(com, 4, 8) || func_00126058(com, 4, 4)) {
            return 1;
        }
    }
    if (!(flags & 2)) {
        if (func_001FA3A8(Com_GetMotion(com)) & 0x10) {
            return 1;
        }
    }
    return 0;
}

/* Sequences from 0xF6 on are not in the file. */
u8 Com_RunSpecial(ComWork *com, s32 id) {
    switch (id) {
    case 0xFC:
        if (com->state.unk20) {
            Com_Stop(com);
            func_00124098(com);
            if (com->state.unk8C & 0x20) {
                Com_Queue(com, 0xFA, 0);
            } else {
                if (!func_00126058(com, 0, 4)) {
                    Com_Queue(com, 0x7D, 0);
                }
                Com_Queue(com, 0xDD, 0);
            }
        } else if (com->unkBE4 > 0 && com->unk1030 < 50.0f) {
            Com_Stop(com);
            Com_Queue(com, 0xFC, 0);
        }
        return 1;
    case 0xFD:
        if (com->state.unk20) {
            Com_Stop(com);
            func_00124098(com);
            if (com->state.unk8C & 0x20) {
                Com_Queue(com, 0xFB, 0);
            } else {
                if (!func_00126058(com, 0, 4)) {
                    Com_Queue(com, 0x7D, 0);
                }
                Com_Queue(com, 0xDD, 0);
            }
        } else if (com->unkBE4 > 0 && com->unk1030 < 50.0f) {
            Com_Stop(com);
            Com_Queue(com, 0xFD, 0);
        }
        return 1;
    case 0xFA:
        if (com->state.unk20 && !(com->state.unk8C & 0x20)) {
            Com_Stop(com);
            func_00124098(com);
            if (!func_00126058(com, 0, 4)) {
                Com_Queue(com, 0x7D, 0);
            }
            Com_Queue(com, 0xDD, 0);
        } else if (com->unkBE4 > 0 && com->unk1030 < 50.0f) {
            Com_Stop(com);
            if (com->state.unk20) {
                Com_Queue(com, 0xFA, 0);
            } else {
                Com_Queue(com, 0xFC, 0);
            }
        }
        return 1;
    case 0xFB:
        if (com->state.unk20 && !(com->state.unk8C & 0x20)) {
            Com_Stop(com);
            func_00124098(com);
            if (!func_00126058(com, 0, 4)) {
                Com_Queue(com, 0x7D, 0);
            }
            Com_Queue(com, 0xDD, 0);
        } else if (com->unkBE4 > 0 && com->unk1030 < 50.0f) {
            Com_Stop(com);
            if (com->state.unk20) {
                Com_Queue(com, 0xFB, 0);
            } else {
                Com_Queue(com, 0xFD, 0);
            }
        }
        return 1;
    case 0xF9:
        if (com->state.unk130 == 0x48) {
            func_00121270(com);
            return 1;
        }
        break;
    case 0xF7:
        if (com->state.unk130 == 0x47) {
            func_00121388(com);
            return 1;
        }
        break;
    case 0xF8:
        if (com->state.unk130 == 0x47) {
            func_00121388(com);
            func_00121218(com, 0x100);
            return 1;
        }
        break;
    case 0xF6:
        if (func_00126058(com, 15, 1)) {
            func_00121218(com, 0x2000);
            return 1;
        }
        break;
    default:
        return 0;
    }
    Com_Stop(com);
    return 0;
}

/* One frame of the current sequence. Returns whether there is one. */
u8 Com_RunSeq(ComWork *com) {
    ComSeq *seq = &com->seq;
    ComData *data = gCom->data;
    ComStep *step;
    s32 stepNum;
    s32 motion;
    s32 isDone;

    if (seq->id == -1) {
        if (!Com_StartNext(com, -1)) {
            return 0;
        }
    }
    if (seq->id >= 0xED) {
        return Com_RunSpecial(com, seq->id);
    }
    if (seq->id >= data->num) {
        return 0;
    }
    if (seq->step == -1) {
        Com_EndSeq(com);
        if (seq->step == -1) {
            return 1;
        }
        if (seq->id == -1) {
            return 0;
        }
        if (seq->id >= 0xED) {
            return 1;
        }
    }
    stepNum = data->stepNum[seq->id];
    step = &data->step[seq->id][seq->step];
    seq->frame++;
    isDone = 0;
    motion = Com_GetMotion(com);
    if (step->motion < 0) {
        if (Com_TestStep(com, step)) {
            isDone = 1;
        }
    } else {
        isDone = Com_IsMotion(com, motion, step->motion, step->flags) != 0;
    }
    if (Com_IsHit(com, step->flags)) {
        Com_Stop(com);
    } else if (Com_IsInterrupted(com, step->flags)) {
        Com_StopCurrent(com);
    } else if (isDone) {
        seq->frame = 0;
        seq->wait = 0;
        seq->step++;
        seq->motion = step->motion;
        if (seq->step >= stepNum) {
            seq->step = -1;
        }
    } else if (!Com_IsMotion(com, Com_GetMotion(com), seq->motion, 0x10) && !func_0020A658(com->side)) {
        s32 waitMax = 30;

        seq->wait++;
        if (waitMax < seq->wait) {
            Com_Stop(com);
        }
    }
    if (seq->id != -1 && seq->step != -1) {
        com->pad = Com_GetPad(&data->step[seq->id][seq->step], com->dirs, seq->frame, com->speed);
    }
    return 1;
}

void Com_BindData(void) {
    u32 *archive = gBattle->archive;
    ComData *data = (ComData *)&archive[archive[5] / 4];
    s32 i;

    data->stepNum = (s32 *)((u8 *)data + (s32)data->stepNum);
    data->step = (ComStep **)((u8 *)data + (s32)data->step);
    for (i = 0; i < data->num; i++) {
        data->step[i] = (ComStep *)((u8 *)data + (s32)data->step[i]);
    }
    gCom->data = data;
}

void Com_InitSeq(ComWork *com) {
    Com_Stop(com);
}

void Com_Queue(ComWork *com, s32 id, s32 mask) {
    ComSeq *seq = &com->seq;

    if (seq->head == (seq->tail + 1) % COM_QUEUE_MAX) {
        return;
    }
    if (id < 0) {
        return;
    }
    if (id < 0xED) {
        seq->queue[seq->tail] = id;
        seq->queueMask[seq->tail] = mask;
        seq->tail++;
        if (seq->tail >= COM_QUEUE_MAX) {
            seq->tail = 0;
        }
    } else if (id < 0xF6) {
        return;
    } else if (id >= 0xFE) {
        if (id == 0xFE) {
            Com_Stop(com);
            func_00124098(com);
        }
    } else {
        seq->queue[seq->tail] = id;
        seq->queueMask[seq->tail] = mask;
        seq->tail++;
        if (seq->tail >= COM_QUEUE_MAX) {
            seq->tail = 0;
        }
    }
}

u8 Com_StartNext(ComWork *com, s32 motion) {
    ComSeq *seq = &com->seq;
    s32 id;
    s32 mask;

    if (seq->head == seq->tail) {
        return 0;
    }
    id = seq->queue[seq->head];
    mask = seq->queueMask[seq->head];
    seq->head++;
    if (seq->head >= COM_QUEUE_MAX) {
        seq->head = 0;
    }
    if (id == -1) {
        return 0;
    }
    seq->id = id;
    seq->mask = mask;
    seq->step = 0;
    seq->frame = 0;
    seq->wait = 0;
    seq->motion = motion;
    switch (id) {
    case 0xFA:
    case 0xFB: {
        VuVec pos;

        func_00208DE8(com->side, pos, 3);
        func_00123CD8(com, pos, com->state.unk30);
        func_00122EC0(com, id != 0xFA, 1);
        break;
    }
    case 0xFC:
    case 0xFD: {
        ComNodes *nodes = gCom->nodes;
        VuVec pos;
        VuVec to;

        func_00208DE8(com->side, pos, 3);
        sceVu0CopyVector(to, nodes->point[rand() % nodes->num]);
        func_00123CD8(com, pos, to);
        func_00122EC0(com, id != 0xFC, 0);
        break;
    }
    }
    return 1;
}

void Com_Stop(ComWork *com) {
    ComSeq *seq = &com->seq;

    seq->id = -1;
    seq->mask = 1;
    seq->step = 0;
    seq->frame = 0;
    seq->wait = 0;
    seq->motion = -1;
    seq->head = 0;
    seq->tail = 0;
}

/* Those that wait stay. */
void Com_StopCurrent(ComWork *com) {
    ComSeq *seq = &com->seq;

    seq->id = -1;
    seq->step = 0;
    seq->frame = 0;
    seq->wait = 0;
    seq->motion = -1;
}

/* The groups of decisions that may be taken while the current sequences last. */
s32 Com_GetMask(ComWork *com) {
    ComSeq *seq = &com->seq;
    s32 result;
    s32 i;

    if (seq->head == seq->tail) {
        if (com->seq.isBusy) {
            return seq->mask;
        }
        return 1;
    }
    result = seq->mask;
    i = seq->head;
    do {
        result &= seq->queueMask[i];
        i++;
        if (i >= COM_QUEUE_MAX) {
            i = 0;
        }
    } while (i != seq->tail);
    return result;
}

void Com_BindSide(ComWork *com) {
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        if (gBattle->setup.mode == 4) {
            com->unk11D0 = &gBattle->archive[gBattle->archive[7] / 4];
        } else {
            com->unk11D0 = ((ComChara *)func_00126040(com))->file->unk990;
        }
        com->unk11D4 = (u8 *)com->unk11D0 + 0x10;
    }
}

/* Decides what to do next. */
void Com_Think(ComWork *com) {
    s32 next;

    if (com->unk11D0 == NULL) {
        return;
    }
    if (gBattle->setup.mode == 5) {
        if (gBattle->side[com->side].isCpu) {
            if (!com->unk11EC) {
                Com_Stop(com);
                func_00124098(com);
            }
            com->unk11EC = 1;
            if (!com->seq.isBusy) {
                if (com->state.unk130 == 0x52) {
                    Com_Queue(com, 0x77, 0);
                    Com_Queue(com, 0x77, 0);
                    Com_Queue(com, 0xB0, 0);
                }
            }
            return;
        }
        com->unk11EC = 0;
    }
    next = func_00120CC8(com);
    if (next >= 0) {
        func_00120E98(com, next);
    }
}
