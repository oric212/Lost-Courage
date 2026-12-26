#ifndef SYS_MATH3D_H
#define SYS_MATH3D_H

#include "sys/vu0.h"

/* Palettes hold 256 colours of 4 bytes; a palette of normals has 128 for zero. */
void Clut_AddDiffuse(u8 *clut, u8 *normal, f32 *light, u8 r, u8 g, u8 b);
void Clut_AddSpecular(u8 *clut, u8 *normal, VuMtx view, VuMtx model, f32 *light, f32 strength);
void Clut_Lerp(u8 *out, u8 *a, u8 *b, f32 rate);

void Mtx_MakeTangent(VuMtx out, VuVec *pos, VuVec *st);
s32 Mtx_MakeFromDir(VuMtx out, f32 *dir, f32 roll);
s32 Mtx_MakeFromDirDown(VuMtx out, f32 *dir, f32 roll);
f32 Mathf_WrapAngle(f32 angle);

/* `t` runs from 0 to 1 between the two points in the middle (or between the first two, the last two). */
void Curve_CatmullRom(f32 *out, VuVec *point, f32 t);
void Curve_CatmullRomFirst(f32 *out, VuVec *point, f32 t);
void Curve_CatmullRomLast(f32 *out, VuVec *point, f32 t);
void Curve_Bezier(f32 *out, VuVec *point, f32 t);
void Curve_Line(f32 *out, VuVec *point, f32 t);
void Curve_KochanekBartels(f32 *out, VuVec *point, f32 t, f32 tension, f32 continuity, f32 bias);

#endif
