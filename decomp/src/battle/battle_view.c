#include "common.h"
#include "battle/battle_view.h"
#include "sys/file.h"
#include "pc_settings.h"

/* The two views of a battle: each follows a fighter and has the whole screen or half of it. */

#define PI 3.1415926f

BattleViewWork *gBattleView = NULL;

void Side_GetCamera(s32 side, f32 *pos, f32 *shakenPos, f32 *angle, f32 *unk290);
s32 Side_IsCameraBlocked(s32 side);
f32 Side_GetCameraRate(s32 side);
s32 Side_GetViewOrder(s32 side);
void GsReg_SetScissor(s32 left, s32 right, s32 top, s32 bottom);
void Cur_SetUnit(void); /* the current matrix becomes the unit matrix */
void Cur_Store(VuMtx mtx); /* stores it */
void Cur_SetView(f32 *pos, f32 *angle);
void FreeCam_Reset(void);
void FreeCam_Init(void);
void FreeCam_Term(void);
void FreeCam_SetTarget(f32 x, f32 y, f32 z);
void FreeCam_SetAngle(f32 x, f32 y, f32 z);
void FreeCam_SetDist(f32 dist);

void BattleView_SetProj(BattleView *view, u8 isLeft) {
    VuVec size;

    view->camera.unk220 = WIDE_OR(1.5555522f, 1.1666667f);
#ifdef BT2_PC
    if (!view->isHalf || PC_SETTINGS->onlineSide) {
#else
    if (!view->isHalf) {
#endif
        size[0] = 2047.0f;
        size[1] = 2047.0f;
        size[2] = 0.1f;
        size[3] = 16777215.0f;
        Camera_SetProj(&view->camera, size, WIDE_OR(577.33191f, 433.0f), 1.0f, view->camera.unk220, 2048.0f, 2048.0f,
                       1.0f, 10877000.0f, 0.3f, 65536.0f, 1.0f);
        view->camera.left = 0;
        view->camera.right = 511;
        view->camera.top = 0;
        view->camera.bottom = 447;
#ifdef BT2_PC
        /* Online both players have the whole screen. The renderer leaves out the other one's view, known by this line. */
        if (view->isHalf) {
            view->camera.top = isLeft == 1 ? 1 : 2;
        }
#endif
    } else {
        size[0] = 1919.0f;
        size[1] = 2047.0f;
        size[2] = 0.1f;
        size[3] = 16777215.0f;
        if (isLeft == 1) {
            Camera_SetProj(&view->camera, size, WIDE_OR(577.33191f, 433.0f), 1.0f, view->camera.unk220, 1920.0f, 2048.0f,
                           1.0f, 10877000.0f, 0.3f, 65536.0f, 1.0f);
            view->camera.left = 0;
            view->camera.right = 254;
            view->camera.top = 0;
            view->camera.bottom = 447;
        } else {
            Camera_SetProj(&view->camera, size, WIDE_OR(577.33191f, 433.0f), 1.0f, view->camera.unk220, 2176.0f, 2048.0f,
                           1.0f, 10877000.0f, 0.3f, 65536.0f, 1.0f);
            view->camera.left = 257;
            view->camera.right = 511;
            view->camera.top = 0;
            view->camera.bottom = 447;
        }
    }
}

void BattleView_InitAll(void) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        for (i = 0; i < BATTLE_SIDES; i++) {
            gBattleView->view[i].idx = i;
            gBattleView->view[i].isHalf = 1;
            BattleView_SetProj(&gBattleView->view[i], i == 0);
            gBattleView->view[i].unk25C = 0;
        }
    } else {
        for (i = 0; i < BATTLE_SIDES; i++) {
            gBattleView->view[i].idx = i;
            gBattleView->view[i].isHalf = 0;
            BattleView_SetProj(&gBattleView->view[i], 0);
            gBattleView->view[i].unk25C = 0;
        }
    }
}

void Camera_SetView(Camera *camera, f32 *pos, f32 *angle) {
    VuVec move;

    move[0] = -pos[0];
    move[1] = -pos[1];
    move[2] = -pos[2];
    move[3] = 1.0f;
    angle[3] = 1.0f;
    Cur_SetUnit();
    Cur_SetView(move, angle);
    Cur_Store(camera->view);
}

void BattleView_Reset(void) {
    memset(gBattleView, 0, sizeof(BattleViewWork));
    BattleView_InitAll();
    gBattleView->cur = &gBattleView->view[0];
    FreeCam_Reset();
    FreeCam_SetTarget(0.0f, -15.0f, 0.0f);
    FreeCam_SetAngle(0.0f, PI, 0.0f);
    FreeCam_SetDist(50.0f);
}

void BattleView_Init(void) {
    gBattleView = Mem_Alloc(sizeof(BattleViewWork));
    FreeCam_Init();
    BattleView_Reset();
}

void BattleView_Term(void) {
    Mem_Free(gBattleView);
    gBattleView = NULL;
    FreeCam_Term();
}

void BattleView_Select(s32 side) {
    gBattleView->cur = &gBattleView->view[side];
}

void BattleView_Use(void) {
#ifdef BT2_PC
    gBattleView->cur->camera.unk220 = WIDE_OR(1.5555522f, 1.1666667f);
    Camera_FollowShape(&gBattleView->cur->camera, gBattleView->cur->camera.unk220);
#endif
    if (gBattleView->cur->isShaken) {
        Camera_SetView(&gBattleView->cur->camera, gBattleView->cur->shakenPos, gBattleView->cur->angle);
        Camera_Use(&gBattleView->cur->camera, gBattleView->cur->shakenPos);
    } else {
        Camera_SetView(&gBattleView->cur->camera, gBattleView->cur->pos, gBattleView->cur->angle);
        Camera_Use(&gBattleView->cur->camera, gBattleView->cur->pos);
    }
}

void BattleView_SetHalf(s32 isHalf) {
    if ((gBattle->flags & BATTLE_FLAG_SPLIT) && isHalf != gBattleView->cur->isHalf) {
        gBattleView->cur->isHalf = isHalf;
        if (isHalf == 1) {
            BattleView_SetProj(gBattleView->cur, gBattleView->cur->idx == 0);
        } else {
            BattleView_SetProj(gBattleView->cur, 0);
        }
        BattleView_Use();
    }
}

/* The view that has the whole screen, -1: none. */
s32 BattleView_GetWhole(void) {
    s32 i;

    for (i = 0; i < BATTLE_SIDES; i++) {
        if (!gBattleView->view[i].isHalf) {
            return i;
        }
    }
    return -1;
}

void BattleView_Load(void) {
    BattleView *view = gBattleView->cur;

    GsReg_SetScissor(view->camera.left, view->camera.right, view->camera.top, view->camera.bottom);
    Camera_Load(&view->camera);
}

void BattleView_Update(s32 side) {
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        gBattleView->cur->isHalf = 1;
        BattleView_SetProj(gBattleView->cur, gBattleView->cur->idx == 0);
    }
    gBattleView->cur->side = side;
    Side_GetCamera(side, gBattleView->cur->pos, gBattleView->cur->shakenPos, gBattleView->cur->angle, gBattleView->cur->unk290);
    gBattleView->cur->isShaken = Side_IsCameraBlocked(side);
    gBattleView->cur->unk2C4 = Side_GetCameraRate(side);
    gBattleView->cur->order = Side_GetViewOrder(side);
#ifdef BT2_PC
    gBattleView->cur->camera.unk220 = WIDE_OR(1.5555522f, 1.1666667f);
    Camera_FollowShape(&gBattleView->cur->camera, gBattleView->cur->camera.unk220);
#endif
    if (gBattleView->cur->isShaken) {
        Camera_SetView(&gBattleView->cur->camera, gBattleView->cur->shakenPos, gBattleView->cur->angle);
        Camera_Use(&gBattleView->cur->camera, gBattleView->cur->shakenPos);
    } else {
        Camera_SetView(&gBattleView->cur->camera, gBattleView->cur->pos, gBattleView->cur->angle);
        Camera_Use(&gBattleView->cur->camera, gBattleView->cur->pos);
    }
}

s32 BattleView_GetFirst(void) {
    s32 best = -1;
    s32 order = -9999;
    s32 num = 0;
    s32 i;

    for (i = 0; i < BATTLE_SIDES; i++) {
        if (gBattleView->view[i].order > order) {
            order = gBattleView->view[i].order;
            best = i;
            num = 1;
        } else if (gBattleView->view[i].order == order) {
            num++;
        }
    }
    if (num >= 2) {
        return order > 0 ? 0 : -1;
    }
    return best;
}
