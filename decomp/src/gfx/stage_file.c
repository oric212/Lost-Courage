#include "common.h"
#include "gfx/stage.h"

/* Which file the stage is read from, and the places of the camera in the scenes. */

typedef struct {
    VuVec pos;
    VuVec angle; /* in degrees */
} ScenePlace; /* 0x20 */

typedef struct {
    u8 unk0[0x3C];
    s32 unk3C;
    u8 unk40[0xC];
    s32 unk4C;
} SceneWork;

extern SceneWork D_003B2654;
extern u8 gBattleFlagA8;

void func_00280BC0(void);

s32 D_00387AB8 = 0;

void StageFile_Request(s32 id) {
    D_00387AB8 = id;
    if (StageFile_Load(gBattleFlagA8, id)) {
        gBattleFlagA8 = 0;
    }
}

void StageFile_Start(void) {
    StageFile_Use();
    func_00280BC0();
}

void StageFile_GetView(s32 idx, f32 *pos, f32 *angle) {
    Stage_GetView(idx, pos, angle);
}

ScenePlace D_00344A40[] = {
    { { -47.0f, 0.0f, 48.8f, 1.0f }, { 0.0f, 169.3f, 0.0f, 1.0f } },
    { { 1.2f, 0.0f, 44.3f, 1.0f }, { 0.0f, 179.3f, 0.0f, 1.0f } },
    { { -30.8f, 0.0f, 18.8f, 1.0f }, { 0.0f, 169.3f, 0.0f, 1.0f } },
    { { 18.2f, 0.0f, 16.0f, 1.0f }, { 0.0f, 221.3f, 0.0f, 1.0f } },
    { { 43.0f, 0.0f, 44.3f, 1.0f }, { 0.0f, 213.3f, 0.0f, 1.0f } },
};

ScenePlace D_00344AE0[] = {
    { { 35.3f, 0.0f, -46.3f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
    { { -0.5f, 0.0f, -46.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
    { { -48.0f, 0.0f, -55.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
    { { 15.3f, 0.0f, -15.8f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
    { { -21.0f, 0.0f, 34.7f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
    { { 43.0f, 0.0f, 19.4f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } },
};

void func_00272CC8(f32 *pos, f32 *angle) {
    s32 idx = 0;

    switch (D_003B2654.unk3C) {
        case 0:
            switch (D_003B2654.unk4C) {
                case 4:
                case 13:
                case 17:
                case 18:
                    idx = 0;
                    break;
                case 9:
                    idx = 1;
                    break;
                case 5:
                case 6:
                case 7:
                case 8:
                case 19:
                case 20:
                    idx = 2;
                    break;
                case 14:
                case 15:
                case 16:
                case 21:
                    idx = 3;
                    break;
                case 11:
                    idx = 4;
                    break;
                case 0:
                case 25:
                    break;
            }
            break;
        case 1:
            switch (D_003B2654.unk4C) {
                case 11:
                    idx = 0;
                    break;
                case 5:
                case 6:
                case 9:
                    idx = 1;
                    break;
                case 1:
                case 2:
                case 3:
                    idx = 2;
                    break;
                case 12:
                case 13:
                case 14:
                    idx = 3;
                    break;
                case 15:
                    idx = 4;
                    break;
                case 0:
                    break;
            }
            break;
    }
    sceVu0CopyVector(pos, D_00344A40[idx].pos);
    sceVu0CopyVector(angle, D_00344A40[idx].angle);
    angle[0] = angle[0] / 180.0f * STAGE_PI;
    angle[1] = angle[1] / 180.0f * STAGE_PI;
    angle[2] = angle[2] / 180.0f * STAGE_PI;
}

void func_00272E10(f32 *pos, f32 *angle) {
    s32 idx = rand() % 6;

    sceVu0CopyVector(pos, D_00344AE0[idx].pos);
    sceVu0CopyVector(angle, D_00344AE0[idx].angle);
}

s32 Stage_GetFileId(void) {
    return D_00387AB8;
}

void Stage_ClearFileId(void) {
    D_00387AB8 = 0;
}
