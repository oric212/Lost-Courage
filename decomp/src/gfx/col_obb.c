#include "common.h"
#include "gfx/col.h"

/* Boxes that are turned. */

#define SET_CORNER(i, x, y, z) \
    obb->corner[i][0] = x; \
    obb->corner[i][1] = y; \
    obb->corner[i][2] = z; \
    obb->corner[i][3] = 1.0f

/* Half of its size on each axis; ColObb_Place then gives it a place. */
void ColObb_Set(ColObb *box, f32 *center, f32 x, f32 y, f32 z) {
    ColObbFull *obb = (ColObbFull *)box;

    obb->center[0] = center[0];
    obb->center[1] = center[1];
    obb->center[2] = center[2];
    obb->center[3] = 1.0f;
    obb->half[0] = x;
    obb->half[1] = y;
    obb->half[2] = z;
    obb->half[3] = 1.0f;
    SET_CORNER(0, x, y, z);
    SET_CORNER(1, -x, y, z);
    SET_CORNER(2, x, -y, z);
    SET_CORNER(3, -x, -y, z);
    SET_CORNER(4, x, y, -z);
    SET_CORNER(5, -x, y, -z);
    SET_CORNER(6, x, -y, -z);
    SET_CORNER(7, -x, -y, -z);
}

void ColObb_Place(ColObb *box, VuMtx mtx) {
    ColObbFull *obb = (ColObbFull *)box;

    sceVu0CopyMatrix(obb->mtx, mtx);
    obb->axis[0][0] = obb->mtx[0][0];
    obb->axis[0][1] = obb->mtx[0][1];
    obb->axis[0][2] = obb->mtx[0][2];
    obb->axis[1][0] = obb->mtx[1][0];
    obb->axis[1][1] = obb->mtx[1][1];
    obb->axis[1][2] = obb->mtx[1][2];
    obb->axis[2][0] = obb->mtx[2][0];
    obb->axis[2][1] = obb->mtx[2][1];
    obb->axis[2][2] = obb->mtx[2][2];
    obb->center[0] = obb->mtx[3][0];
    obb->center[1] = obb->mtx[3][1];
    obb->center[2] = obb->mtx[3][2];
    sceVu0ApplyMatrix(obb->placed[0], obb->mtx, obb->corner[0]);
    sceVu0ApplyMatrix(obb->placed[1], obb->mtx, obb->corner[1]);
    sceVu0ApplyMatrix(obb->placed[2], obb->mtx, obb->corner[2]);
    sceVu0ApplyMatrix(obb->placed[3], obb->mtx, obb->corner[3]);
    sceVu0ApplyMatrix(obb->placed[4], obb->mtx, obb->corner[4]);
    sceVu0ApplyMatrix(obb->placed[5], obb->mtx, obb->corner[5]);
    sceVu0ApplyMatrix(obb->placed[6], obb->mtx, obb->corner[6]);
    sceVu0ApplyMatrix(obb->placed[7], obb->mtx, obb->corner[7]);
}
