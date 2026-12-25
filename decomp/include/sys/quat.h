#ifndef SYS_QUAT_H
#define SYS_QUAT_H

#include "sys/vu0.h"

/* Turns as quaternions: x, y, z, w, with w the cosine of half the angle. */
f32 Quat_Acos(f32 x); /* takes values a little outside of -1 to 1 */
f32 Quat_Atan2(f32 y, f32 x);
s32 Quat_IntSqrt(s32 n);
void Quat_FromAxisAngle(f32 *out, f32 x, f32 y, f32 z, f32 angle);
void Quat_FromTwoDirs(f32 *out, f32 *from, f32 *to, f32 rate);
f32 Quat_GetNorm(f32 *quat);
f32 Quat_GetLength(f32 *quat);
void Quat_Scale(f32 *out, f32 *in, f32 rate); /* the same turn, but only a part of it */
f32 Quat_GetAngle(f32 *quat);
void Quat_Conjugate(f32 *out, f32 *in);
void Quat_Invert(f32 *out, f32 *in);
void Quat_Mul(f32 *out, f32 *a, f32 *b);
void Quat_Slerp(f32 *out, f32 *a, f32 *b, f32 rate);
void Quat_MoveInto(f32 *out, f32 *quat, f32 *frame);
void Quat_LimitAngle(f32 *out, f32 *in, f32 angle);
void Quat_Normalize(f32 *out, f32 *in);

/* Packed: the three smaller values and the number of the largest one, or a direction and w. */
u32 Quat_Pack32(f32 *quat);
void Quat_Unpack32(f32 *out, u32 packed);
u64 Quat_Pack64(f32 *quat);
void Quat_Unpack64(f32 *out, u64 packed);
u32 Quat_PackDir32(f32 *quat);
void Quat_UnpackDir32(f32 *out, u32 packed);
u64 Quat_PackDir64(f32 *quat);
void Quat_UnpackDir64(f32 *out, u64 packed);

void Quat_ToMtx(VuMtx out, f32 *quat);
void Quat_FromEuler(f32 *out, f32 *angle);
void Mtx_ToEuler(f32 *angle, VuMtx mtx);
void Quat_ToEuler(f32 *angle, f32 *quat);
void Quat_FromMtx(f32 *out, VuMtx mtx);

#endif
