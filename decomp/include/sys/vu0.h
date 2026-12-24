#ifndef SYS_VU0_H
#define SYS_VU0_H

#include "types.h"

/* Sony's libvu0: vectors and matrices, calculated on the first vector unit. */
typedef f32 VuVec[4] __attribute__((aligned(16)));
typedef f32 VuMtx[4][4] __attribute__((aligned(16)));

void sceVu0ApplyMatrix(f32 *out, VuMtx mtx, f32 *in);
void sceVu0OuterProduct(f32 *out, f32 *a, f32 *b);
f32 sceVu0InnerProduct(f32 *a, f32 *b);
void sceVu0Normalize(f32 *out, f32 *in);
void sceVu0SubVector(f32 *out, f32 *a, f32 *b);
void sceVu0CopyVector(f32 *out, f32 *in);
void sceVu0CopyMatrix(VuMtx out, VuMtx in);
void sceVu0UnitMatrix(VuMtx out);

/* newlib */
f32 sinf(f32 x);
f32 cosf(f32 x);
f32 atan2f(f32 y, f32 x);
f32 sqrtf(f32 x);

#endif
