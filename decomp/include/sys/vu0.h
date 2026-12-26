#ifndef SYS_VU0_H
#define SYS_VU0_H

#include "types.h"

/* Sony's libvu0: vectors and matrices, calculated on the first vector unit. */
typedef f32 VuVec[4] __attribute__((aligned(16)));

/* The same with names. Where the effects clear one inside of a parameter, only this one gives the original's code. */
typedef union {
    f32 f[4];
    struct {
        f32 x;
        f32 y;
        f32 z;
        f32 w;
    } v;
} __attribute__((aligned(16))) VuPoint;
typedef f32 VuMtx[4][4] __attribute__((aligned(16)));

void sceVu0ApplyMatrix(f32 *out, VuMtx mtx, f32 *in);
void sceVu0OuterProduct(f32 *out, f32 *a, f32 *b);
f32 sceVu0InnerProduct(f32 *a, f32 *b);
void sceVu0Normalize(f32 *out, f32 *in);
void sceVu0SubVector(f32 *out, f32 *a, f32 *b);
void sceVu0CopyVector(f32 *out, f32 *in);
void sceVu0CopyMatrix(VuMtx out, VuMtx in);
void sceVu0UnitMatrix(VuMtx out);
void sceVu0MulMatrix(VuMtx out, VuMtx a, VuMtx b);
void sceVu0InversMatrix(VuMtx out, VuMtx in);
void sceVu0RotMatrixZ(VuMtx out, VuMtx in, f32 angle);
void sceVu0RotMatrixY(VuMtx out, VuMtx in, f32 angle);
void sceVu0AddVector(f32 *out, f32 *a, f32 *b);
void sceVu0ScaleVector(f32 *out, f32 *in, f32 scale);
void sceVu0ScaleVectorXYZ(f32 *out, f32 *in, f32 scale); /* w stays */
void sceVu0DivVector(f32 *out, f32 *in, f32 value);
void sceVu0InterVector(f32 *out, f32 *a, f32 *b, f32 rate); /* a * rate + b * (1 - rate) */

void sceVu0NormalLightMatrix(VuMtx out, f32 *a, f32 *b, f32 *c);
void sceVu0LightColorMatrix(VuMtx out, f32 *a, f32 *b, f32 *c, f32 *ambient);
void sceVu0DropShadowMatrix(VuMtx out, f32 *light, f32 a, f32 b, f32 c, s32 mode);

/* The game's own library, src/sys/vu0.c. The "current matrix" of Vu0Cur_* stays in the unit's registers. */
typedef s32 IVec4[4] __attribute__((aligned(16)));

typedef struct {
    VuVec pos;
    VuVec st;
    VuVec color;
} ClipVtx; /* 0x30 */

extern const VuMtx gMtxIdentity;
extern const VuVec gVecZero;
extern const VuVec gVecOne;
extern const VuVec gVecOrigin;
extern const VuVec gVecAxisX;
extern const VuVec gVecAxisY;
extern const VuVec gVecAxisZ;

void Vu0_InitAxisRegs(void);
void Mtx_StoreIdentity(VuMtx out);
void Mtx_StoreIdentityRot(VuMtx out);
void Mtx_ClearTrans(VuMtx out);
void Mtx_GetTrans(f32 *out, VuMtx in);
void Mtx_AxisZToEuler(f32 *angles, VuMtx in);
void Mtx_SetTrans(VuMtx out, f32 *pos);
void Mtx_Translate(VuMtx out, VuMtx in, f32 *move);
void Mtx_TranslateLocal(VuMtx out, VuMtx in, f32 *move);
void Mtx_Mul(VuMtx out, VuMtx a, VuMtx b);
void Mtx_Copy(VuMtx out, VuMtx in);
void Mtx_Transpose(VuMtx out, VuMtx in);
void Mtx_InverseRT(VuMtx out, VuMtx in);
void Mtx_RotateZ(VuMtx out, VuMtx in, f32 angle);
void Mtx_RotateX(VuMtx out, VuMtx in, f32 angle);
void Mtx_RotateY(VuMtx out, VuMtx in, f32 angle);
void Mtx_RotateZXY(VuMtx out, VuMtx in, f32 *angles);
void Mtx_RotateXYZ(VuMtx out, VuMtx in, f32 *angles);
void Mtx_ScaleDiag(VuMtx out, VuMtx in, f32 *scale);
void Mtx_ScaleDiagUniform(VuMtx out, VuMtx in, f32 scale);
void Mtx_MakeCamera(VuMtx out, f32 *pos, f32 *dir, f32 *up);
void Mtx_SetRows(VuMtx out, f32 *a, f32 *b, f32 *c, f32 *d);
void Mtx_MakeNormalLight(VuMtx out, f32 *a, f32 *b, f32 *c);
void Mtx_MakeViewScreen(VuMtx out, f32 scrZ, f32 aspectX, f32 aspectY, f32 centerX, f32 centerY, f32 minZ, f32 maxZ, f32 nearZ,
                        f32 farZ);
void Mtx_MakeDropShadow(VuMtx out, f32 *light, f32 a, f32 b, f32 c, s32 mode);
void Vu0_Init(void);
void Vu0Cur_Init(void);
void Vu0Cur_LoadIdentity(void);
void Vu0Cur_Push(void);
void Vu0Cur_Pop(void);
void Vu0Cur_ResetStack(void);
s32 Vu0Cur_GetStackDepth(void);
s32 Vu0Cur_IsStackUsed(void);
void Vu0Cur_LoadIdentityRot(void);
void Vu0Cur_ClearTrans(void);
void Vu0Cur_LoadMtx(VuMtx mtx);
void Vu0Cur_StoreMtx(VuMtx mtx);
void Vu0Cur_GetTrans(f32 *out);
void Vu0Cur_AxisZToEuler(f32 *angles);
void Vu0Cur_SetTrans(f32 *pos);
void Vu0Cur_Translate(f32 *move);
void Vu0Cur_TranslateLocal(f32 *move);
void Vu0Cur_MulMtxRev(VuMtx mtx);
void Vu0Cur_MulMtx(VuMtx mtx);
void Vu0Cur_Transpose(void);
void Vu0Cur_InverseRT(void);
void Vu0Cur_RotateZ(f32 angle);
void Vu0Cur_RotateX(f32 angle);
void Vu0Cur_RotateY(f32 angle);
void Vu0Cur_RotateZXY(f32 *angles);
void Vu0Cur_RotateXYZ(f32 *angles);
void Vu0Cur_ScaleDiag(f32 *scale);
void Vu0Cur_ScaleDiagUniform(f32 scale);
void Vu0Second_MulVec4(f32 *out, f32 *in);
void Vu0Cur_MulVec4(f32 *out, f32 *in);
void Vu0Cur_RotEulerMulVec4(f32 *out, f32 *angles, f32 *in);
s32 Vu0Cur_ProjectPoint(s32 *out, f32 *in, s32 unused);
s32 Vu0Cur_ProjectPoints(s32 *out, VuVec *in, s32 num, s32 unused);
s32 Vu0Cur_ProjectPointStq(s32 *out, f32 *outSt, f32 *in, f32 *st);
s32 Vu0Cur_ProjectPointsStq(s32 *out, VuVec *outSt, VuVec *in, VuVec *st, s32 num);
void Vu0_Stub(void);
void ClipVtx_Set(ClipVtx *vtx, f32 *pos, f32 *st, f32 *color);
void ClipVtx_Copy(ClipVtx *out, ClipVtx *in);
void ClipVtx_SetArray(ClipVtx *vtx, VuVec *pos, VuVec *st, VuVec *color, s32 num);
void ClipVtx_CopyArray(ClipVtx *out, ClipVtx *in, s32 num);
s32 ClipPoly_ClipPlane(s32 unused, ClipVtx *poly, f32 *normal, s32 num);
void ClipVtx_Lerp(ClipVtx *out, ClipVtx *a, ClipVtx *b, f32 rate);
f32 ClipPlane_EdgeParam(f32 *normal, ClipVtx *a, ClipVtx *b, f32 dist);
void ClipPlane_DistArray(VuVec *dist, ClipVtx *vtx, f32 *normal, s32 num);
void ClipPoly_ProjectMtx(IVec4 *out, VuVec *outSt, VuMtx mtx, ClipVtx *vtx, s32 num);
void ClipPoly_ProjectCur(IVec4 *out, VuVec *outSt, ClipVtx *vtx, s32 num);
void Vec4_SetZeroW1(f32 *out);
void Vec4_SetZero(f32 *out);
void Vec4_Set(f32 *out, f32 x, f32 y, f32 z, f32 w);
void Vec3_Set(f32 *out, f32 x, f32 y, f32 z);
void Vec3_Normalize(f32 *out, f32 *in);
void Vec4_Swap(f32 *a, f32 *b);
void Vec4_Add(f32 *out, f32 *a, f32 *b);
void Vec3_Add(f32 *out, f32 *a, f32 *b);
void Vec4_Sub(f32 *out, f32 *a, f32 *b);
void Vec3_Sub(f32 *out, f32 *a, f32 *b);
void Vec4_Mul(f32 *out, f32 *a, f32 *b);
void Vec3_Mul(f32 *out, f32 *a, f32 *b);
void Vec4_Scale(f32 *out, f32 *in, f32 value);
void Vec3_Scale(f32 *out, f32 *in, f32 value);
void Vec4_Div(f32 *out, f32 *in, f32 value);
void Vec3_Div(f32 *out, f32 *in, f32 value);
void Vec4_Copy(f32 *out, f32 *in);
void Vec3_Copy(f32 *out, f32 *in);
void Mtx_MulVec4(f32 *out, VuMtx mtx, f32 *in);
void Vec4_RotateEuler(f32 *out, f32 *angles, f32 *in);
f32 Vec3_Dot(f32 *a, f32 *b);
void Vec3_Cross(f32 *out, f32 *a, f32 *b);
void Vec4_ToFixed12(s32 *out, f32 *in);
void Vec4_ToFixed4(s32 *out, f32 *in);
void Vec4_ToInt(s32 *out, f32 *in);
void Vec4_ToFixed4XY(s32 *out, f32 *in);
void Vec4_Clamp(f32 *out, f32 *in, f32 min, f32 max);
void Vec3_Clamp(f32 *out, f32 *in, f32 min, f32 max);
void Vec4_Lerp(f32 *out, f32 *a, f32 *b, f32 rate);
void Vec3_Lerp(f32 *out, f32 *a, f32 *b, f32 rate);
f32 Vec3_Length(f32 *v);
f32 Vec3_LengthSq(f32 *v);
f32 Vec3_Dist(f32 *a, f32 *b);
f32 Vec4_DistSq(f32 *a, f32 *b);
void Vec3_DirToEuler(f32 *angles, f32 *dir);
void Vec3_DiffToEuler(f32 *angles, f32 *a, f32 *b);
s32 Mtx_ProjectPoint(s32 *out, VuMtx mtx, f32 *in);
s32 Mtx_ProjectPoints(s32 *out, VuMtx mtx, VuVec *in, s32 num, s32 unused);
s32 Mtx_ProjectPointStq(s32 *out, f32 *outSt, VuMtx mtx, f32 *in, f32 *st);
s32 Mtx_ProjectPointsStq(s32 *out, VuVec *outSt, VuMtx mtx, VuVec *in, VuVec *st, s32 num);
s32 IVec4_InGsRange(s32 *a);
s32 IVec4_InGsRange3(s32 *a, s32 *b, s32 *c);
s32 IVec4_InGsRange4(s32 *a, s32 *b, s32 *c, s32 *d);
void Vec3_AddSub(f32 *out, f32 *a, f32 *b, f32 *c);
void Vec3_SubAdd(f32 *out, f32 *a, f32 *b, f32 *c);
void Vec3_ScaleAdd(f32 *out, f32 *a, f32 scale, f32 *b);
void Vec3_ScaleSub(f32 *out, f32 *a, f32 scale, f32 *b);
void Vec3_Add4(f32 *out, f32 *a, f32 *b, f32 *c, f32 *d);
void Vec4_AddClamp(f32 *out, f32 *a, f32 *b, f32 min, f32 max);

/* src/sys/rand.c */
void Rand_SeedVu0(f32 seed);
f32 Rand_Float01(void);
f32 Rand_FloatRange(f32 a, f32 b);
s32 Rand_Libc(void);
s32 Rand_IntRange(s32 a, s32 b);

/* src/sys/mathf.c */
f32 Mathf_SinFast(f32 x);
f32 Mathf_CosFast(f32 x);

/* newlib */
f32 sinf(f32 x);
f32 cosf(f32 x);
f32 atanf(f32 x);
f32 acosf(f32 x);
f32 atan2f(f32 y, f32 x);
f32 sqrtf(f32 x);

s32 rand(void);

#endif
