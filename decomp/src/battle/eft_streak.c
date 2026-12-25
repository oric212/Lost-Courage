#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Streaks of light: short ones around the body of a fighter that moves fast, and longer ones that fly away from one
 * place of it.
 */

#define STREAK_NUM 100
#define LINE_NUM 80
#define TEX_FILE 0x1C

#define SIZE_RATE 0.05f /* sizes are made for a fighter of height 20 */
#define FPS 30.0f

#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

typedef struct {
    f32 f[4];
} __attribute__((aligned(16))) StreakVec;

typedef struct Streak {
    VuVec pos;
    VuVec end; /* 0x10 */
    VuVec dir;
    s32 side; /* 0x30: the fighter's */
    f32 size;
    f32 alpha;
    f32 time; /* that is left */
    s32 flags; /* 0x40: 1: in use */
    u8 tex;
    u8 layer;
    struct Streak *prev; /* 0x48 */
    struct Streak *next;
} Streak; /* 0x50 */

typedef struct StreakLine {
    VuVec pos;
    VuVec end; /* 0x10 */
    VuVec dir;
    s32 side; /* 0x30 */
    f32 speed;
    f32 width;
    f32 alpha;
    f32 fade; /* 0x40 */
    s32 flags;
    u8 tex;
    u8 layer;
    struct StreakLine *prev; /* 0x4C */
    struct StreakLine *next;
} StreakLine; /* 0x60 */

typedef struct {
    Streak streak[STREAK_NUM];
    StreakLine line[LINE_NUM]; /* 0x1F40 */
    s32 streakNum; /* 0x3D40 */
    s32 lineNum;
    TexSet tex; /* 0x3D48 */
    u8 isTexSent; /* 0x3F50 */
    Streak *streakHead;
    Streak *streakTail;
    StreakLine *lineHead;
    StreakLine *lineTail; /* 0x3F60 */
} __attribute__((aligned(16))) StreakWork; /* 0x3F70 */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void func_00208B40(s32 side, f32 *move);
void func_00208BE0(s32 side, f32 *move);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
f32 func_00209110(s32 side, s32 node);
void func_0029D920(VuMtx mtx);

void EftStreak_Init(EftTask *task, void *param);
void EftStreak_Term(EftTask *task);
void EftStreak_Update(EftTask *task);
void EftStreak_PostUpdate(EftTask *task);
void EftStreak_Draw(EftTask *task);
f32 EftStreak_GetLength(f32 *v);
Streak *EftStreak_Alloc(void);
void EftStreak_Add(s32 side, StreakVec pos, StreakVec dir);
void EftStreak_UpdateAll(void);
s32 EftStreak_Move(Streak *streak);
void EftStreak_DrawAll(void);
StreakLine *EftStreak_AllocLine(void);
void EftStreak_AddLine(s32 side, StreakVec pos, StreakVec end, StreakVec dir, f32 speed, f32 time, f32 width);
void EftStreak_UpdateLines(void);
s32 EftStreak_MoveLine(StreakLine *line);
void EftStreak_DrawLines(void);
void EftStreak_GetQuad(VuVec *quad, Streak *streak);
void EftStreak_GetLineQuad(VuVec *quad, StreakLine *line);
void EftStreak_DrawQuad(VuVec *quad, VuMtx mtx, f32 r, f32 g, f32 b, f32 a, TexEntry *tex, u8 layer);
void EftStreak_DrawPoly(PolyVtx *poly, VuMtx unused, TexEntry *tex, u8 layer);
void EftStreak_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *stA, f32 *stB, f32 *stC, f32 *colorA, f32 *colorB,
                       f32 *colorC, TexEntry *tex, u8 layer);
void EftStreak_SendTex(s32 arg0, s32 arg1);

extern StreakWork *gEftStreak;
extern VuMtx *D_00387A34; /* the camera: from the world to the view */

EftClass gEftStreakClass = { EftStreak_Update, EftStreak_Init, EftStreak_Term, EftStreak_PostUpdate, NULL, EftStreak_Draw };

/* Not called: it only keeps the functions in use. */
void EftStreak_Test(void) {
    VuVec v;

    EftStreak_Alloc();
    EftStreak_AllocLine();
    EftStreak_GetLength(v);
}

s32 EftStreak_IsReady(void) {
    return gEftStreak != NULL;
}

s32 EftStreak_IsReady2(void) {
    return gEftStreak != NULL;
}

/* Streaks around the whole body, against the way it moves. */
s32 EftStreak_AddBody(s32 side) {
    static const s32 node[][2] = {
        { 0xA, 8 },     { 8, -1 },      { 0xE, 0xC },   { 0xC, -1 },    { 0x13, 0x14 }, { 0x14, 0x15 },
        { 0x21, 0x22 }, { 0x22, 0x23 }, { 0x10, 0x11 }, { 0x11, 0x30 }, { 0x30, -1 },
    };
    StreakVec pos;
    VuVec center;
    StreakVec dir;
    VuVec move;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec axisY;
    VuVec axisX;
    VuVec diff;
    f32 num = 0.0f;
    s32 i;
    s32 j;

    if (gEftStreak == NULL) {
        return 0;
    }
    func_00208BE0(side, move);
    Vec4_Scale(dir.f, move, -1.0f);
    Vec3_Normalize(dir.f, dir.f);
    Vec3_Cross(axisX, dir.f, up);
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisY, dir.f, axisX);
    Vec3_Normalize(axisY, axisY);
    for (i = 0; i < sizeof(node) / sizeof(node[0]); i++) {
        f32 angle;
        f32 radius;

        Side_GetNodePos(side, center, node[i][0]);
        if (node[i][1] >= 0) {
            f32 len;

            Side_GetNodePos(side, diff, node[i][1]);
            Vec4_Sub(diff, diff, center);
            len = Vec3_Length(diff);
            if (len > 6.0f) {
                num = len / 6.0f;
            }
        }
        angle = RAND_FLOAT() * 6.2831853f;
        radius = RAND_FLOAT() + 0.0f;
        Vec4_Scale(move, axisX, Mathf_CosFast(angle) * radius * (Side_GetHeight(side) * SIZE_RATE));
        Vec4_Add(pos.f, center, move);
        Vec4_Scale(move, axisY, Mathf_SinFast(angle) * radius * (Side_GetHeight(side) * SIZE_RATE));
        Vec4_Add(pos.f, pos.f, move);
        Vec4_Scale(move, dir.f, (RAND_FLOAT() * 5.0f + 1.5f) * (Side_GetHeight(side) * SIZE_RATE));
        Vec4_Add(pos.f, pos.f, move);
        EftStreak_Add(side, pos, dir);
        if (num > 0.0f) {
            for (j = 0; j < (s32)num; j++) {
                angle = RAND_FLOAT() * 6.2831853f;
                radius = RAND_FLOAT() + 0.0f;
                Vec4_Scale(move, axisX, Mathf_CosFast(angle) * radius * (Side_GetHeight(side) * SIZE_RATE));
                Vec4_Add(pos.f, center, move);
                Vec4_Scale(move, axisY, Mathf_SinFast(angle) * radius * (Side_GetHeight(side) * SIZE_RATE));
                Vec4_Add(pos.f, pos.f, move);
                Vec4_Scale(move, dir.f, (RAND_FLOAT() * 5.0f + 1.5f) * (Side_GetHeight(side) * SIZE_RATE));
                Vec4_Add(pos.f, pos.f, move);
                EftStreak_Add(side, pos, dir);
            }
        }
    }
    return 1;
}

/* Fifteen lines that fly away from one place of the fighter, against `dir`. */
s32 EftStreak_AddBurst(s32 side, f32 *dir, s32 node) {
    StreakVec pos;
    StreakVec end;
    StreakVec back;
    VuVec move;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec axisY;
    VuVec axisX;
    f32 min;
    f32 size;
    s32 i;

    if (gEftStreak == NULL) {
        return 0;
    }
    min = 0.8f;
    size = func_00209110(side, node) * 0.4f;
    if (size < min) {
        size = Side_GetHeight(side) * SIZE_RATE * min;
    }
    Vec4_Scale(back.f, dir, -1.0f);
    Vec3_Normalize(back.f, back.f);
    Vec3_Cross(axisX, back.f, up);
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisY, back.f, axisX);
    Vec3_Normalize(axisY, axisY);
    for (i = 0; i < 15; i++) {
        f32 angle;
        f32 radius;
        f32 dist;

        Side_GetNodePos(side, pos.f, node);
        angle = RAND_FLOAT() * 6.2831853f;
        radius = (RAND_FLOAT() * 1.8f + 0.1f) * size;
        dist = (RAND_FLOAT() * 2.0f + 1.5f) * size;
        Vec4_Scale(move, axisX, Mathf_CosFast(angle) * radius);
        Vec4_Add(pos.f, pos.f, move);
        Vec4_Scale(move, axisY, Mathf_SinFast(angle) * radius);
        Vec4_Add(pos.f, pos.f, move);
        Vec4_Scale(move, back.f, dist);
        Vec4_Sub(pos.f, pos.f, move);
        Vec4_Scale(move, back.f, (RAND_FLOAT() * 3.0f + 3.0f) * size);
        Vec4_Add(end.f, pos.f, move);
        EftStreak_AddLine(side, pos, end, back, (RAND_FLOAT() * 2.0f + 1.0f) * (Side_GetHeight(side) * SIZE_RATE),
                          RAND_FLOAT() * 0.09f + 0.06f, 0.2f);
    }
    return 1;
}

/* The same with thinner lines, as many and as long in sight as wanted. */
s32 EftStreak_AddBurstNum(s32 side, f32 *dir, s32 node, s32 num, f32 unused, f32 time, f32 timeRange) {
    StreakVec pos;
    StreakVec end;
    StreakVec back;
    VuVec move;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec axisY;
    VuVec axisX;
    f32 min;
    f32 size;
    s32 i;

    if (gEftStreak == NULL) {
        return 0;
    }
    min = 0.8f;
    size = func_00209110(side, node) * 0.4f;
    if (size < min) {
        size = Side_GetHeight(side) * SIZE_RATE * min;
    }
    Vec4_Scale(back.f, dir, -1.0f);
    Vec3_Normalize(back.f, back.f);
    Vec3_Cross(axisX, back.f, up);
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisY, back.f, axisX);
    Vec3_Normalize(axisY, axisY);
    for (i = 0; i < num; i++) {
        f32 angle;
        f32 radius;
        f32 dist;

        Side_GetNodePos(side, pos.f, node);
        angle = RAND_FLOAT() * 6.2831853f;
        radius = (RAND_FLOAT() * 1.8f + 0.1f) * size;
        dist = (RAND_FLOAT() * 2.0f + 1.5f) * size;
        Vec4_Scale(move, axisX, Mathf_CosFast(angle) * radius);
        Vec4_Add(pos.f, pos.f, move);
        Vec4_Scale(move, axisY, Mathf_SinFast(angle) * radius);
        Vec4_Add(pos.f, pos.f, move);
        Vec4_Scale(move, back.f, dist);
        Vec4_Sub(pos.f, pos.f, move);
        Vec4_Scale(move, back.f, (RAND_FLOAT() * 3.0f + 2.0f) * size);
        Vec4_Add(end.f, pos.f, move);
        EftStreak_AddLine(side, pos, end, back, (RAND_FLOAT() * 2.0f + 0.5f) * (Side_GetHeight(side) * SIZE_RATE),
                          RAND_FLOAT() * timeRange + time, 0.075f);
    }
    return 1;
}

void EftStreak_Init(EftTask *task, void *param) {
    if (gEftStreak == NULL) {
        gEftStreak = EftHeap_Alloc(EftHeap_GetCur(), sizeof(StreakWork));
        memset(gEftStreak, 0, sizeof(StreakWork));
    }
    TexSet_Read(&gEftStreak->tex, BtlScene_GetCommonEntry(TEX_FILE));
}

void EftStreak_Term(EftTask *task) {
    if (gEftStreak != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gEftStreak);
        gEftStreak = NULL;
    }
}

void EftStreak_Update(EftTask *task) {
    EftStreak_UpdateAll();
    EftStreak_UpdateLines();
    EftStreak_SendTex(1, 0);
}

void EftStreak_PostUpdate(EftTask *task) {
}

void EftStreak_Draw(EftTask *task) {
    EftStreak_DrawAll();
    EftStreak_DrawLines();
}

f32 EftStreak_GetLength(f32 *v) {
    f32 result;

    __asm__ volatile(
        "lqc2 $vf1,0(%1)\n"
        "vmul.xyz $vf1,$vf1,$vf1\n"
        "vaddy.x $vf1,$vf1,$vf1y\n"
        "vaddz.x $vf1,$vf1,$vf1z\n"
        "vsqrt $Q,$vf1x\n"
        "vwaitq\n"
        "vaddq.x $vf1,$vf0,$Q\n"
        "qmfc2 $2,$vf1\n"
        "mtc1 $2,%0\n"
        : "=f"(result)
        : "r"(v)
        : "$2", "memory");
    return result;
}

Streak *EftStreak_Alloc(void) {
    Streak *streak = gEftStreak->streak;
    s32 i;

    for (i = 0; i < STREAK_NUM; i++, streak++) {
        if (streak->flags == 0) {
            memset(streak, 0, sizeof(Streak));
            return streak;
        }
    }
    return NULL;
}

/* Puts an entry at the end of its list. */
#define LIST_ADD(entry, head, tail) \
    if (gEftStreak->head == NULL) { \
        gEftStreak->head = entry; \
        entry->prev = NULL; \
        entry->next = NULL; \
    } else { \
        entry->prev = gEftStreak->tail; \
        entry->next = NULL; \
    } \
    if (gEftStreak->tail != NULL) { \
        gEftStreak->tail->next = entry; \
    } \
    gEftStreak->tail = entry;

#define LIST_REMOVE(entry, head, tail) \
    if (entry->prev == NULL) { \
        gEftStreak->head = entry->next; \
    } else { \
        entry->prev->next = entry->next; \
    } \
    if (entry->next == NULL) { \
        gEftStreak->tail = entry->prev; \
    } else { \
        entry->next->prev = entry->prev; \
    } \
    entry->prev = NULL; \
    entry->next = NULL

void EftStreak_Add(s32 side, StreakVec pos, StreakVec dir) {
    Streak *streak = EftStreak_Alloc();

    if (streak == NULL) {
        return;
    }
    LIST_ADD(streak, streakHead, streakTail)
    streak->side = side;
    Vec4_Copy(streak->pos, pos.f);
    Vec4_Copy(streak->end, pos.f);
    Vec4_Copy(streak->dir, dir.f);
    streak->size = (RAND_FLOAT() * 0.1f + SIZE_RATE) * (Side_GetHeight(side) * SIZE_RATE);
    streak->alpha = 64.0f;
    streak->time = 2.0f;
    streak->flags = 1;
    streak->tex = 0;
    streak->layer = 0;
    gEftStreak->streakNum++;
}

void EftStreak_UpdateAll(void) {
    Streak *streak;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    streak = gEftStreak->streakHead;
    while (streak != NULL) {
        Streak *cur = streak;
        s32 isOver = EftStreak_Move(streak);

        streak = streak->next;
        if (isOver) {
            cur->flags = 0;
            LIST_REMOVE(cur, streakHead, streakTail);
            gEftStreak->streakNum--;
        }
    }
}

/* Goes with the fighter and trails behind. Returns whether it is over. */
s32 EftStreak_Move(Streak *streak) {
    VuVec move;
    VuVec speed;

    if (streak->flags & 1) {
        func_00208B40(streak->side, speed);
        Vec4_Scale(move, speed, Side_GetHeight(streak->side) * SIZE_RATE * 0.2f);
        Vec4_Add(streak->pos, streak->pos, move);
        Vec4_Scale(move, speed, -((RAND_FLOAT() * 0.8f + 0.8f) * (Side_GetHeight(streak->side) * SIZE_RATE)));
        Vec4_Add(streak->end, streak->pos, move);
        streak->time -= 1.0f;
    }
    if (streak->time <= 0.0f) {
        streak->time = 0.0f;
        return 1;
    }
    return 0;
}

void EftStreak_DrawAll(void) {
    VuMtx mtx;
    VuVec quad[4];
    Streak *streak;

    func_0029D920(mtx);
    for (streak = gEftStreak->streakHead; streak != NULL; streak = streak->next) {
        if (streak->flags & 1) {
            EftStreak_GetQuad(quad, streak);
            EftStreak_DrawQuad(quad, mtx, 255.0f, 255.0f, 255.0f, streak->alpha, &gEftStreak->tex.entry[streak->tex],
                               streak->layer);
        }
    }
}

StreakLine *EftStreak_AllocLine(void) {
    StreakLine *line = gEftStreak->line;
    s32 i;

    for (i = 0; i < LINE_NUM; i++, line++) {
        if (line->flags == 0) {
            memset(line, 0, sizeof(StreakLine));
            return line;
        }
    }
    return NULL;
}

void EftStreak_AddLine(s32 side, StreakVec pos, StreakVec end, StreakVec dir, f32 speed, f32 time, f32 width) {
    StreakLine *line = EftStreak_AllocLine();

    if (line == NULL) {
        return;
    }
    LIST_ADD(line, lineHead, lineTail)
    line->side = side;
    Vec4_Copy(line->pos, pos.f);
    Vec4_Copy(line->end, end.f);
    Vec4_Copy(line->dir, dir.f);
    line->speed = speed;
    line->width = width;
    line->alpha = 160.0f;
    line->flags = 1;
    line->fade = 160.0f / (time * FPS);
    line->tex = 0;
    line->layer = 0;
    gEftStreak->lineNum++;
}

void EftStreak_UpdateLines(void) {
    StreakLine *line;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    line = gEftStreak->lineHead;
    while (line != NULL) {
        StreakLine *cur = line;
        s32 isOver = EftStreak_MoveLine(line);

        line = line->next;
        if (isOver) {
            cur->flags = 0;
            LIST_REMOVE(cur, lineHead, lineTail);
            gEftStreak->lineNum--;
        }
    }
}

s32 EftStreak_MoveLine(StreakLine *line) {
    VuVec move;

    if (line->flags & 1) {
        Vec4_Scale(move, line->dir, line->speed);
        Vec4_Add(line->pos, line->pos, move);
        Vec4_Add(line->end, line->end, move);
        line->alpha -= line->fade;
    }
    if (line->alpha <= 0.0f) {
        line->alpha = 0.0f;
        return 1;
    }
    return 0;
}

void EftStreak_DrawLines(void) {
    VuMtx mtx;
    VuVec quad[4];
    StreakLine *line;

    if (!gEftStreak->isTexSent) {
        return;
    }
    func_0029D920(mtx);
    for (line = gEftStreak->lineHead; line != NULL; line = line->next) {
        if (line->flags & 1) {
            EftStreak_GetLineQuad(quad, line);
            EftStreak_DrawQuad(quad, mtx, 0.0f, 0.0f, 0.0f, line->alpha, &gEftStreak->tex.entry[line->tex], line->layer);
        }
    }
}

/* The four corners, turned to the camera. */
void EftStreak_GetQuad(VuVec *quad, Streak *streak) {
    VuVec eye;
    VuVec toEye;
    VuVec across;
    VuMtx view;
    f32 *rightA = quad[1];
    f32 *rightB = quad[3];

    Mtx_InverseRT(view, *D_00387A34);
    Vec4_Copy(eye, view[3]);
    Vec4_Sub(toEye, eye, streak->end);
    Vec3_Normalize(toEye, toEye);
    Vec3_Cross(across, streak->dir, toEye);
    Vec3_Normalize(across, across);
    Vec4_Scale(across, across, streak->size);
    Vec4_Add(quad[0], streak->end, across);
    Vec4_Sub(rightA, streak->end, across);
    quad[0][3] = rightA[3] = 1.0f;
    Vec4_Sub(toEye, eye, streak->pos);
    Vec3_Normalize(toEye, toEye);
    Vec3_Cross(across, streak->dir, toEye);
    Vec3_Normalize(across, across);
    Vec4_Scale(across, across, streak->size);
    Vec4_Add(quad[2], streak->pos, across);
    Vec4_Sub(rightB, streak->pos, across);
    quad[2][3] = rightB[3] = 1.0f;
}

void EftStreak_GetLineQuad(VuVec *quad, StreakLine *line) {
    VuVec eye;
    VuVec toEye;
    VuVec across;
    VuMtx view;
    f32 *rightA = quad[1];
    f32 *rightB = quad[3];

    Mtx_InverseRT(view, *D_00387A34);
    Vec4_Copy(eye, view[3]);
    Vec4_Sub(toEye, eye, line->pos);
    Vec3_Normalize(toEye, toEye);
    Vec3_Cross(across, line->dir, toEye);
    Vec3_Normalize(across, across);
    Vec4_Scale(across, across, line->width * 0.5f);
    Vec4_Add(quad[0], line->pos, across);
    Vec4_Sub(rightA, line->pos, across);
    quad[0][3] = rightA[3] = 1.0f;
    Vec4_Sub(toEye, eye, line->end);
    Vec3_Normalize(toEye, toEye);
    Vec3_Cross(across, line->dir, toEye);
    Vec3_Normalize(across, across);
    Vec4_Scale(across, across, line->width * 0.5f);
    Vec4_Add(quad[2], line->end, across);
    Vec4_Sub(rightB, line->end, across);
    quad[2][3] = rightB[3] = 1.0f;
}

void EftStreak_DrawQuad(VuVec *quad, VuMtx mtx, f32 r, f32 g, f32 b, f32 a, TexEntry *tex, u8 layer) {
    PolyVtx poly;
    VuVec pos[4];
    VuVec st[4];
    VuVec color[4];
    s32 i;

    Vec4_Copy(pos[0], quad[0]);
    Vec4_Copy(pos[1], quad[1]);
    Vec4_Copy(pos[2], quad[2]);
    Vec4_Copy(pos[3], quad[3]);
    Vec4_Set(st[0], 0.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(st[1], 1.0f, 0.0f, 1.0f, 0.0f);
    Vec4_Set(st[2], 0.0f, 1.0f, 1.0f, 0.0f);
    Vec4_Set(st[3], 1.0f, 1.0f, 1.0f, 0.0f);
    Vec4_Set(color[0], r, g, b, a);
    Vec4_Set(color[1], r, g, b, a);
    Vec4_Set(color[2], r, g, b, a);
    Vec4_Set(color[3], r, g, b, a);
    memset(&poly, 0, sizeof(poly));
    for (i = 0; i < 3; i++) {
        Vec4_Copy(poly.pos[i], pos[i]);
        Vec4_Copy(poly.st[i], st[i]);
        Vec4_Copy(poly.color[i], color[i]);
    }
    EftStreak_DrawPoly(&poly, mtx, tex, layer);
    memset(&poly, 0, sizeof(poly));
    for (i = 0; i < 3; i++) {
        Vec4_Copy(poly.pos[i], pos[i + 1]);
        Vec4_Copy(poly.st[i], st[i + 1]);
        Vec4_Copy(poly.color[i], color[i + 1]);
    }
    EftStreak_DrawPoly(&poly, mtx, tex, layer);
}

void EftStreak_DrawPoly(PolyVtx *poly, VuMtx unused, TexEntry *tex, u8 layer) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuMtx mtx;
    VuVec *plane;
    s32 num = 3;
    s32 i;

    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = PolyVtx_ClipPlane(plane[i], num, poly);
    }
    if (num == 0) {
        return;
    }
    func_0029D920(mtx);
    Mtx_ProjectPointsStq((s32 *)pos, st, mtx, poly->pos, poly->st, num);
    for (i = 2; i < num; i++) {
        EftStreak_DrawTri(pos[0], pos[i - 1], pos[i], st[0], st[i - 1], st[i], poly->color[0], poly->color[i - 1],
                          poly->color[i], tex, layer);
    }
}

void EftStreak_DrawTri(s32 *posA, s32 *posB, s32 *posC, f32 *stA, f32 *stB, f32 *stC, f32 *colorA, f32 *colorB,
                       f32 *colorC, TexEntry *tex, u8 layer) {
    PacketTri *tri = (PacketTri *)gPacketCur;

    gPacketCur += sizeof(PacketTri);
    tri->prim = 0x1B | POLY_ALPHA_BLEND;
    tri->tag = PACKET_TAG(7);
    tri->gifTag = PACKET_GIF_TRI;
    tri->gifRegs = PACKET_TRI_REGS;
    tri->vtx[0].r = colorA[0];
    tri->vtx[0].g = colorA[1];
    tri->vtx[0].b = colorA[2];
    tri->vtx[0].a = colorA[3];
    tri->vtx[0].q = stA[2];
    tri->vtx[1].r = colorB[0];
    tri->vtx[1].g = colorB[1];
    tri->vtx[1].b = colorB[2];
    tri->vtx[1].a = colorB[3];
    tri->vtx[1].q = stB[2];
    tri->vtx[2].r = colorC[0];
    tri->vtx[2].g = colorC[1];
    tri->vtx[2].b = colorC[2];
    tri->vtx[2].a = colorC[3];
    tri->vtx[2].q = stC[2];
    tri->vtx[0].x = posA[0];
    tri->vtx[0].y = posA[1];
    tri->vtx[0].z = posA[2];
    tri->vtx[0].f = 0xFF;
    tri->vtx[1].x = posB[0];
    tri->vtx[1].y = posB[1];
    tri->vtx[1].z = posB[2];
    tri->vtx[1].f = 0xFF;
    tri->vtx[2].x = posC[0];
    tri->vtx[2].y = posC[1];
    tri->vtx[2].z = posC[2];
    tri->vtx[2].f = 0xFF;
    tri->vtx[0].s = stA[0];
    tri->vtx[0].t = stA[1];
    tri->vtx[1].s = stB[0];
    tri->vtx[1].t = stB[1];
    tri->vtx[2].s = stC[0];
    tri->vtx[2].t = stC[1];
    tri->tex0 = tex->tex0;
    Packet_Add(tri, (posA[2] + posB[2] + posC[2]) / 3 >> 8, layer);
}

void EftStreak_SendTex(s32 arg0, s32 arg1) {
    if (gEftStreak->streakNum + gEftStreak->lineNum) {
        func_001F3B10(&gEftStreak->tex, arg0, arg1);
        gEftStreak->isTexSent = 1;
    } else {
        gEftStreak->isTexSent = 0;
    }
}
