#include "common.h"
#include "battle/com.h"
#include "battle/stg_col.h"
#include "sys/vu0.h"
#include "gfx/collision.h"

/* How the opponent follows the path it has found. */

#define PI 3.1415926f

#define PAD_DOWN 0x200 /* guess: descend */
#define PAD_UP 0x800   /* guess: rise */
#define PAD_DASH 0x4000

#define MOVE_UP 1
#define MOVE_DOWN 2
#define MOVE_FAR 4

/* Where a fighter is and how it moves. */
typedef struct {
    VuVec pos;
    u8 unk10[0x40];
    VuVec move;
    u8 unk60[0x60];
    f32 speed;
    f32 fall; /* downwards; negative: rises */
} ComBody;

typedef struct {
    u8 unk0[0xE60];
    VuVec pos;
} ComModel;

typedef struct {
    u8 unk0[0x1530];
    ComModel *model;
} ComChara;

s32 Motion_GetFlags(s32 motion);     /* its flags */
f32 Side_GetHeight(s32 side);       /* guess: height of the fighter's head */
f32 func_00207F38(s32 side);       /* guess: height of its feet */
void Side_GetNodePos(s32 side, f32 *pos, s32 arg2);
void Fighter_GetWayToOther(ComChara *chara, f32 *move);
ComBody *Fighter_GetBody(ComChara *chara);
s32 Fighter_GetState(ComChara *chara); /* guess: what it does */
f32 func_00240D50(ComChara *chara, s32 arg1);
s32 func_00240E50(ComChara *chara, s32 arg1);
f32 func_00273000(void); /* the stage's highest place */
f32 Vec_Length(f32 *v); /* length */
f32 func_0030D1E8(f32 x); /* ceilf */
f32 floorf(f32 x); /* floorf */
f32 asinf(f32 x); /* asinf */

void Com_Follow(ComWork *com);

void Com_UpdatePath(ComWork *com) {
    ComMove *move = &com->move;
    ComState *state = &com->state;

    switch (move->goalKind) {
    case 0:
        sceVu0CopyVector(move->goal, com->find.to);
        break;
    case 1:
        if (state->target.isSeen) {
            sceVu0CopyVector(move->goal, state->target.pos);
            move->goal[1] -= 10.0f;
        }
        break;
    }
    Com_UpdateFind(com);
    Com_CutPath(com);
    Com_MeasurePath(com);
    Com_MeasurePathDist(com);
}

void Com_FollowPath(ComWork *com) {
    Com_Follow(com);
}

static f32 GetDistXYZ(f32 *a, f32 *b) {
    f32 dist;

    __asm__ volatile("lqc2 $vf1, 0(%1)\n"
                     "lqc2 $vf2, 0(%2)\n"
                     "vsub.xyz $vf1, $vf1, $vf2\n"
                     "vmul.xyz $vf1, $vf1, $vf1\n"
                     "vaddy.x $vf1, $vf1, $vf1y\n"
                     "vaddz.x $vf1, $vf1, $vf1z\n"
                     "vsqrt $Q, $vf1x\n"
                     "vwaitq\n"
                     "vaddq.x $vf1, $vf0, $Q\n"
                     "qmfc2.ni $2, $vf1\n"
                     "mtc1 $2, %0"
                     : "=f"(dist)
                     : "r"(a), "r"(b)
                     : "$2");
    return dist;
}

/* Without the height. */
static f32 GetDistXZ(f32 *a, f32 *b) {
    f32 dist;

    __asm__ volatile("lqc2 $vf1, 0(%1)\n"
                     "lqc2 $vf2, 0(%2)\n"
                     "vsub.xyz $vf1, $vf1, $vf2\n"
                     "vmul.xyz $vf1, $vf1, $vf1\n"
                     "vaddz.x $vf1, $vf1, $vf1z\n"
                     "vsqrt $Q, $vf1x\n"
                     "vwaitq\n"
                     "vaddq.x $vf1, $vf0, $Q\n"
                     "qmfc2.ni $2, $vf1\n"
                     "mtc1 $2, %0"
                     : "=f"(dist)
                     : "r"(a), "r"(b)
                     : "$2");
    return dist;
}

f32 Com_GetUpAngle(ComWork *com) {
    return 0.39269908f;
}

f32 Com_GetDownAngle(ComWork *com) {
    return -0.39269908f;
}

f32 Com_GetUpMargin(ComWork *com) {
    return 0.0f;
}

s32 func_00121698(ComWork *com) {
    return 1;
}

s32 func_001216A0(ComWork *com) {
    return 1;
}

s32 Com_CanDash(ComWork *com) {
    if (com->move.flags18 & 1) {
        return 1;
    }
    return 0;
}

s32 func_001216B8(ComWork *com) {
    return 1;
}

/* How far the fighter still rises or falls when it brakes. */
f32 Com_GetBrakeDist(ComWork *com) {
    f32 num = fabsf(Fighter_GetBody(Com_GetChara(com))->fall) / 0.92592591f;
    f32 whole = floorf(num);
    f32 steps = func_0030D1E8(num);

    return (num + (num - whole)) * (steps * 0.5f) * 0.92592591f;
}

/* The place on the path beside `pos`. Returns the index of the point behind it. */
s32 Com_FindOnPath(ComWork *com, f32 *pos, f32 *out, f32 *rate, u8 *isBeforeStart, u8 *isPastEnd) {
    ComPath *path = &com->path;
    VuVec dir;
    VuVec diff;
    s32 idx = com->move.aim;
    s32 before = 0;
    s32 past = 0;
    f32 len;
    f32 t;

    if (idx == 0) {
        sceVu0CopyVector(out, path->point[0]);
        t = 0.0f;
    } else {
        while (1) {
            sceVu0SubVector(dir, path->point[idx - 1], path->point[idx]);
            sceVu0SubVector(diff, pos, path->point[idx]);
            dir[1] = 0.0f;
            diff[1] = 0.0f;
            len = Vec_Length(dir);
            t = sceVu0InnerProduct(dir, diff) / (len * len);
if (t < 0.0f) {
t = 0.0f;
if (idx >= path->num - 1) {
before = 1;
}
} else if (t > 1.0f) {
if (idx < 2) {
idx = 1;
t = 1.0f;
past = 1;
break;
}
idx--;
continue;
}
break;
        }
        sceVu0SubVector(dir, path->point[idx - 1], path->point[idx]);
        sceVu0ScaleVector(dir, dir, t);
        sceVu0AddVector(out, dir, path->point[idx]);
    }
    if (rate != NULL) {
        *rate = t;
    }
    if (isBeforeStart != NULL) {
        *isBeforeStart = before;
    }
    if (isPastEnd != NULL) {
        *isPastEnd = past;
    }
    return idx;
}

/* Aims at a place a little ahead on the path. */
void Com_UpdateAim(ComWork *com) {
    ComPath *path = &com->path;
    ComMove *move = &com->move;
    VuVec onPath;
    VuVec pos;
    ColSeg seg;
    f32 rate;
    f32 dist;
    f32 ahead = 20.0f;
    s32 cur;
    s32 idx;

    sceVu0CopyVector(pos, Fighter_GetBody(Com_GetChara(com))->pos);
    cur = idx = Com_FindOnPath(com, pos, onPath, &rate, &move->isBeforeStart, &move->isPastEnd);
    GetDistXZ(onPath, pos);
    if (idx > 0) {
        ahead += GetDistXZ(path->point[idx - 1], path->point[idx]) * rate;
        do {
            dist = GetDistXZ(path->point[idx - 1], path->point[idx]);
            if (ahead < dist) {
                sceVu0InterVector(move->target, path->point[idx - 1], path->point[idx], ahead / dist);
                break;
            }
            idx--;
            ahead -= dist;
        } while (idx > 0);
    }
    if (idx <= 0) {
        sceVu0CopyVector(move->target, path->point[0]);
        idx = 1;
    }

    sceVu0CopyVector(seg.from, Fighter_GetBody(Com_GetChara(com))->pos);
    sceVu0CopyVector(seg.to, move->target);
    seg.from[1] -= 5.0f;
    seg.from[3] = 1.0f;
    seg.to[3] = 1.0f;
    if (StgCol_TraceSegment(&seg)) {
        move->hiddenFrame++;
    } else {
        move->hiddenFrame = 0;
    }

    move->prevPos = move->pos;
    move->pos = cur;
    move->rate = rate;
    move->aim = idx;
    sceVu0CopyVector(move->onPath, onPath);
    move->dist = GetDistXYZ(path->point[0], pos);
    move->target[3] = 1.0f;
}

#ifdef NON_MATCHING
/* Finds out whether the fighter has to rise or descend for what lies ahead. */
void Com_CheckHeight(ComWork *com) {
    ComMove *move = &com->move;
    ComPath *path = &com->path;
    VuVec ceilPos;
    VuVec floorPos;
    VuVec pos;
    VuVec a;
    VuVec d;
    VuVec b;
    VuVec e;
    f32 ceils[3];
    f32 floors[3];
    s32 idx[2];
    s32 isNew[2];
    VuVec plane;
    VuVec hit;
    f32 floor;
    f32 ceil;
    f32 up;
    f32 down;
    f32 maxUp;
    f32 maxDown;
    f32 rate;
    f32 dot;
    s32 floorIdx;
    s32 ceilIdx;
    s32 cur;
    s32 isDone;
    s32 i;
    s32 j;

    move->flags &= ~MOVE_DOWN;
    move->flags &= ~MOVE_UP;
    if (Com_CheckFlag(com, 0, 2)) {
        Side_GetNodePos(com->side, pos, 3);
    } else if (func_00121698(com)) {
        Side_GetNodePos(com->side, pos, 3);
    } else {
        sceVu0CopyVector(pos, ((ComChara *)Com_GetChara(com))->model->pos);
    }
    down = 0.0f;
    up = 0.0f;
    cur = move->pos;
    floor = 30000.0f;
    ceil = -30000.0f;
    floorIdx = cur;
    ceilIdx = cur;
    if (move->isBeforeStart) {
        ceil = path->ceil[cur];
        ceil += Side_GetHeight(com->side);
        floor = path->floor[cur];
        if (floor < pos[1] - func_00207F38(com->side)) {
            up = -PI / 2;
        }
        if (pos[1] < ceil) {
            down = PI / 2;
        }
        sceVu0CopyVector(floorPos, path->point[cur]);
        floorPos[1] = floor;
        floorPos[3] = 1.0f;
        sceVu0CopyVector(ceilPos, path->point[cur]);
        ceilPos[3] = 1.0f;
        ceilPos[1] = ceil;
    }
    for (i = cur; i > 0; i--) {
        isDone = 0;
        for (j = 0; j < 2; j++) {
            ceils[j] = -30000.0f;
            floors[j] = 30000.0f;
        }
        if (i < move->pos || move->rate < 0.5f) {
            floors[0] = path->midFloor[i];
        }
        ceils[0] = func_00273000();
        floors[1] = path->floor[i - 1];
        ceils[1] = path->ceil[i - 1];
        ceils[1] += Side_GetHeight(com->side);
        if (floors[1] < ceils[1]) {
            ceils[1] = floors[1];
        }
        for (j = 0; j < 2; j++) {
            floors[2] = floor;
            ceils[2] = ceil;
            idx[0] = floorIdx;
            idx[1] = ceilIdx;
            isNew[0] = 0;
            isNew[1] = 0;
            if (floors[j] < floors[2]) {
                floors[2] = floors[j];
                idx[0] = i;
                isNew[0] = 1;
            }
            if (ceils[2] < ceils[j]) {
                ceils[2] = ceils[j];
                idx[1] = i;
                isNew[1] = 1;
            }
            if (floors[2] < ceils[2]) {
                isDone = 1;
                break;
            }
            if (floors[j] < pos[1] - func_00207F38(com->side)) {
                switch (j) {
                case 0:
                    sceVu0InterVector(a, path->point[i - 1], path->point[i], 0.5f);
                    a[1] = floors[j];
                    sceVu0CopyVector(b, path->point[i]);
                    b[1] = floors[j];
                    break;
                case 1:
                    sceVu0CopyVector(a, path->point[i - 1]);
                    a[1] = floors[j];
                    sceVu0InterVector(b, path->point[i - 1], path->point[i], 0.5f);
                    b[1] = floors[j];
                    break;
                }
                sceVu0SubVector(d, b, pos);
                sceVu0SubVector(e, a, b);
                if (sceVu0InnerProduct(d, e) < 0.0f) {
                    if (up > -1.0f) {
                        up = -1.0f;
                    }
                } else {
                    sceVu0Normalize(d, d);
                    if (up > d[1]) {
                        up = d[1];
                    }
                }
            }
            if (pos[1] < ceils[j]) {
                switch (j) {
                case 0:
                    sceVu0InterVector(a, path->point[i - 1], path->point[i], 0.5f);
                    a[1] = ceils[j];
                    sceVu0CopyVector(b, path->point[i]);
                    b[1] = ceils[j];
                    break;
                case 1:
                    sceVu0CopyVector(a, path->point[i - 1]);
                    a[1] = ceils[j];
                    sceVu0InterVector(b, path->point[i - 1], path->point[i], 0.5f);
                    b[1] = ceils[j];
                    break;
                }
                sceVu0SubVector(d, b, pos);
                sceVu0SubVector(e, a, b);
                if (sceVu0InnerProduct(d, e) < 0.0f) {
                    if (down < 1.0f) {
                        down = 1.0f;
                    }
                } else {
                    sceVu0Normalize(d, d);
                    if (up > d[1]) {
                        up = d[1];
                    }
                }
                sceVu0SubVector(d, a, pos);
                sceVu0Normalize(d, d);
                if (down < d[1]) {
                    down = d[1];
                }
            }
            floor = floors[2];
            ceil = ceils[2];
            floorIdx = idx[0];
            ceilIdx = idx[1];
            if (isNew[0]) {
                switch (j) {
                case 0:
                    sceVu0InterVector(floorPos, path->point[i - 1], path->point[i], 0.5f);
                    floorPos[1] = floor;
                    break;
                case 1:
                    sceVu0CopyVector(floorPos, path->point[i - 1]);
                    floorPos[1] = floor;
                    break;
                }
                floorPos[3] = 1.0f;
            }
            if (isNew[1]) {
                switch (j) {
                case 0:
                    sceVu0InterVector(ceilPos, path->point[i - 1], path->point[i], 0.5f);
                    ceilPos[1] = ceil;
                    break;
                case 1:
                    sceVu0CopyVector(ceilPos, path->point[i - 1]);
                    ceilPos[1] = ceil;
                    break;
                }
                ceilPos[3] = 1.0f;
            }
        }
        if (isDone) {
            break;
        }
    }

    up = asinf(-up);
    down = asinf(-down);
    maxUp = Com_GetUpAngle(com);
    maxDown = Com_GetDownAngle(com);
    if (maxUp < up) {
        move->floor = floor;
        move->flags |= MOVE_UP;
        if (Com_CheckFlag(com, 0, 1) && func_001216A0(com)) {
            sceVu0CopyVector(a, pos);
            a[1] = floor;
            Fighter_GetWayToOther(Com_GetChara(com), d);
            d[3] = 0.0f;
            sceVu0CopyVector(plane, d);
            plane[1] = 0.0f;
            sceVu0Normalize(plane, plane);
            plane[3] = -sceVu0InnerProduct(plane, floorPos);
            dot = sceVu0InnerProduct(plane, d);
            if (fabsf(dot) > 0.001f) {
                rate = -(sceVu0InnerProduct(plane, a) + plane[3]) / dot;
                if (rate > 0.0f && rate < 1.0f) {
                    sceVu0ScaleVector(hit, d, rate);
                    sceVu0AddVector(hit, hit, a);
                    if (hit[1] > floorPos[1]) {
                        move->floor -= hit[1] - floorPos[1];
                    }
                }
            }
        }
        move->floor += Com_GetUpMargin(com);
        if (move->floor < ceil) {
            move->floor = ceil;
        }
    } else if (down < maxDown) {
        if (!Com_CheckFlag(com, 0, 4)) {
            move->ceil = ceil;
            move->flags |= MOVE_DOWN;
        }
    }
}
#else
/* The constants of the function below. */
__asm__(".section .lit4\n"
        ".globl D_003840E8\nD_003840E8: .word 0x46EA6000\n"
        ".globl D_003840EC\nD_003840EC: .word 0xC6EA6000\n"
        ".globl D_003840F0\nD_003840F0: .word 0xBFC90FDA\n"
        ".globl D_003840F4\nD_003840F4: .word 0x3FC90FDA\n"
        ".globl D_003840F8\nD_003840F8: .word 0xC6EA6000\n"
        ".globl D_003840FC\nD_003840FC: .word 0x46EA6000\n"
        ".globl D_00384100\nD_00384100: .word 0x3A83126E\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/com_move", Com_CheckHeight);
#endif

/* Finds out whether the straight way ahead is long enough for a dash. */
void Com_CheckDash(ComWork *com) {
    ComMove *move = &com->move;
    ComPath *path = &com->path;
    VuVec pos;
    f32 speed;
    f32 need;
    f32 dist;
    s32 i;

    move->flags &= ~MOVE_FAR;
    Side_GetNodePos(com->side, pos, 3);
    if (Com_CanDash(com)) {
        if (Com_CheckFlag(com, 0, 0x100)) {
            speed = func_00240D50(Com_GetChara(com), 5);
            need = speed * func_00240E50(Com_GetChara(com), 3);
        } else {
            speed = func_00240D50(Com_GetChara(com), 4);
            need = speed * func_00240E50(Com_GetChara(com), 1);
        }
        if (need < 100.0f) {
            need = 100.0f;
        }
        dist = path->dist[move->pos] * (1.0f - move->rate);
        for (i = 1; i < path->step[move->pos]; i++) {
            dist += path->dist[move->pos - i];
        }
        if (dist < need) {
            return;
        }
        if (GetDistXZ(pos, move->onPath) > 50.0f) {
            return;
        }
        move->flags |= MOVE_FAR;
    }
}

/* Whether the fighter has hardly moved for half a second. */
s32 Com_CheckStuck(ComWork *com) {
    ComMove *move = &com->move;
    ComBody *a = Fighter_GetBody(Com_GetChara(com));
    ComBody *b = Fighter_GetBody(Com_GetChara(com));
    f32 speed = (a->speed + fabsf(b->fall)) * 0.25f;

    if (Vec_Length(Fighter_GetBody(Com_GetChara(com))->move) < speed) {
        move->slowFrame++;
    } else {
        move->slowFrame = 0;
    }
    if (move->slowFrame > 30) {
        return 1;
    }
    return 0;
}

void Com_SetMoveState(ComWork *com, s32 state) {
    ComMove *move = &com->move;

    move->state = state;
    move->step = 0;
    move->stepFrame = 0;
}

/* Presses a button that was not held in the last frame. */
void Com_Press(ComWork *com, s32 button) {
    com->pad.pad |= ~com->prevPad.pad & button;
}

void Com_Hold(ComWork *com, s32 button) {
    com->pad.pad |= button;
}

void Com_MoveGround(ComWork *com) {
    ComMove *move = &com->move;

    Com_StickTo(com, move->target, 0.1f, 0.2f);
    if (move->flags & MOVE_FAR) {
        Com_SetMoveState(com, 3);
    }
    if (move->flags & MOVE_UP) {
        Com_SetMoveState(com, 1);
    }
    if (move->flags & MOVE_DOWN) {
        Com_SetMoveState(com, 2);
    }
}

void Com_MoveUp(ComWork *com) {
    ComMove *move = &com->move;
    VuVec pos;
    f32 height;

    Side_GetNodePos(com->side, pos, 3);
    height = func_00207F38(com->side);
    Com_StickTo(com, move->target, 10.0f, 0.2f);
    if (!Com_CheckFlag(com, 0, 2)) {
        if (!Com_CheckFlag(com, 0, 4)) {
            if (pos[1] < move->floor) {
                if (Fighter_GetBody(Com_GetChara(com))->fall > 0.0f) {
                    if (pos[1] + Com_GetBrakeDist(com) > move->floor) {
                        Com_Press(com, PAD_UP);
                    }
                }
                if (GetDistXZ(move->onPath, pos) > 150.0f) {
                    Com_Press(com, PAD_UP);
                }
            } else if (Fighter_GetBody(Com_GetChara(com))->fall > 0.0f) {
                Com_Press(com, PAD_UP);
            }
        } else {
            Com_Press(com, PAD_UP);
        }
    } else if (Fighter_GetState(Com_GetChara(com)) != 0x11) {
        move->frame++;
        if (move->frame & 1) {
            Com_Hold(com, PAD_UP);
        }
    } else {
        Com_Hold(com, PAD_UP);
    }
    if (pos[1] < move->floor + Com_GetBrakeDist(com) - height) {
        if (Com_CheckFlag(com, 0, 2)) {
            Com_SetMoveState(com, 0);
        }
    }
    if (move->flags & MOVE_FAR) {
        if (pos[1] < move->floor) {
            Fighter_GetState(Com_GetChara(com));
        }
    }
}

void Com_MoveDown(ComWork *com) {
    ComMove *move = &com->move;
    VuVec pos;
    f32 height;

    Side_GetNodePos(com->side, pos, 3);
    height = func_00207F38(com->side);
    Com_StickTo(com, move->target, 10.0f, 0.2f);
    if (Com_CheckFlag(com, 0, 2)) {
        if (Fighter_GetState(Com_GetChara(com)) != 0x12) {
            move->frame++;
            if (move->frame & 1) {
                Com_Hold(com, PAD_DOWN);
            }
        } else {
            Com_Hold(com, PAD_DOWN);
        }
    } else if (!Com_CheckFlag(com, 0, 4)) {
        if (Fighter_GetBody(Com_GetChara(com))->fall > 0.0f) {
            if (pos[1] + Com_GetBrakeDist(com) > move->ceil) {
                Com_Press(com, PAD_UP);
            }
        }
    }
    if (pos[1] > move->ceil - Com_GetBrakeDist(com) - height) {
        Com_SetMoveState(com, 0);
    }
    if (Com_CheckFlag(com, 0, 4)) {
        Com_SetMoveState(com, 0);
    }
    if (move->flags & MOVE_FAR) {
        if (pos[1] > move->ceil) {
            Fighter_GetState(Com_GetChara(com));
        }
    }
}

void Com_MoveDash(ComWork *com) {
    ComMove *move = &com->move;
    ComPath *path = &com->path;
    VuVec target;
    VuVec pos;

    Side_GetNodePos(com->side, pos, 3);
    sceVu0CopyVector(target, path->point[move->pos - path->step[move->pos]]);
    Com_StickTo(com, target, 10.0f, 0.2f);
    switch (move->step) {
    case 0:
        move->stepFrame++;
        if (move->stepFrame > 30) {
            Com_SetMoveState(com, 0);
        }
        move->step = 1;
        move->stepFrame = 0;
        break;
    case 1:
        Com_Press(com, PAD_DASH);
        move->stepFrame++;
        if (move->stepFrame > 30) {
            Com_SetMoveState(com, 0);
        }
        if (Fighter_GetState(Com_GetChara(com)) == 0xD || Fighter_GetState(Com_GetChara(com)) == 0xE) {
            move->stepFrame = 0;
            move->step = 2;
        }
        break;
    case 2:
        if (func_001216B8(com)) {
            if (GetDistXZ(pos, move->onPath) > 50.0f) {
                Com_Press(com, PAD_DASH);
            }
            if (move->slowFrame > 15) {
                Com_Press(com, PAD_DASH);
            }
        }
        if (Com_GetMotion(com) == 0x20) {
            move->step = 3;
        } else if (move->flags & MOVE_UP) {
            Com_SetMoveState(com, 1);
        } else if (move->flags & MOVE_DOWN) {
            Com_SetMoveState(com, 2);
        } else if (Fighter_GetState(Com_GetChara(com)) != 0xD && Fighter_GetState(Com_GetChara(com)) != 0xE) {
            if (move->flags & MOVE_FAR) {
                move->step = 0;
            } else {
                Com_SetMoveState(com, 0);
            }
        }
        break;
    case 3:
        if (move->flags & MOVE_UP) {
            Com_SetMoveState(com, 1);
        } else if (move->flags & MOVE_DOWN) {
            Com_SetMoveState(com, 2);
        } else if (Com_GetMotion(com) != 0x20) {
            if (move->flags & MOVE_FAR) {
                move->step = 0;
            } else {
                Com_SetMoveState(com, 0);
            }
        } else if (Fighter_GetState(Com_GetChara(com)) != 0xD && Fighter_GetState(Com_GetChara(com)) != 0xE) {
            if (move->flags & MOVE_FAR) {
                move->step = 0;
            } else {
                Com_SetMoveState(com, 0);
            }
        }
        break;
    }
}

void Com_InitMove(ComWork *com, s32 flags, s32 goalKind) {
    ComPath *path = &com->path;
    ComMove *move = &com->move;

    move->pathId = path->id;
    move->pos = path->num - 1;
    move->prevPos = path->num - 1;
    move->aim = path->num - 1;
    move->flags18 = flags;
    move->goalKind = goalKind;
    move->frame = 0;
    move->slowFrame = 0;
    move->idleFrame = 0;
    move->hiddenFrame = 0;
    move->unk24 = 0;
    move->flags = 0;
    move->unk6 = 0;
    move->state = 0;
    move->step = 0;
}

#define IS_MIDDLE(x) ((x) > 0x40 && (x) < 0xC0)

/* Moves along the path; starts a new search when that does not work. */
void Com_Follow(ComWork *com) {
    ComPath *path = &com->path;
    ComMove *move = &com->move;
    VuVec from;
    VuVec to;
    s32 isLost;

    if (com->path.num <= 0) {
        return;
    }
    if (path->num == 1) {
        return;
    }
    if (path->id != move->pathId) {
        Com_InitMove(com, move->flags18, move->goalKind);
    }
    Com_UpdateAim(com);
    Com_CheckHeight(com);
    Com_CheckDash(com);
    switch (move->state) {
    case 0:
        Com_MoveGround(com);
        break;
    case 1:
        Com_MoveUp(com);
        break;
    case 2:
        Com_MoveDown(com);
        break;
    case 3:
        Com_MoveDash(com);
        break;
    }
    isLost = 0;
    if (path->isDone) {
        isLost = Com_CheckStuck(com) != 0;
        if (com->pad.pad == 0 && IS_MIDDLE(com->pad.stick[0]) && IS_MIDDLE(com->pad.stick[1]) &&
            IS_MIDDLE(com->pad.stick[2]) && IS_MIDDLE(com->pad.stick[3])) {
            move->idleFrame++;
            if (move->idleFrame > 30) {
                isLost = 1;
            }
        } else {
            move->idleFrame = 0;
        }
        if (Motion_GetFlags(Com_GetMotion(com)) & 0x10) {
            isLost = 1;
        }
        if (move->unk6) {
            isLost = 1;
        }
        if (move->hiddenFrame > 90) {
            isLost = 1;
        }
    }
    if (isLost) {
        Side_GetNodePos(com->side, from, 0x11);
        sceVu0CopyVector(to, move->goal);
        Com_StartFind(com, from, to);
    }
}
