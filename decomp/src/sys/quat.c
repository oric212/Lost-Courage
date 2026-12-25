#include "common.h"
#include "sys/quat.h"

#define PI 3.141592503f
#define HALF_PI 1.570796252f
#define TWO_BY_PI 0.6366197467f
#define SQRT_2 1.414213539f
#define HALF_SQRT_2 0.7071067691f
#define EPSILON 0.000001f

f32 acosf(f32 x);
f32 asinf(f32 x);
f32 atan2f(f32 y, f32 x);
f32 cosf(f32 x);
f32 sinf(f32 x);
f32 fabsf(f32 x);
f32 Vec_Length(f32 *v);

f32 Quat_Acos(f32 x) {
    if (x > 1.0f) {
        x = 1.0f;
    }
    if (x < -1.0f) {
        x = -1.0f;
    }
    return acosf(x);
}

f32 Quat_Atan2(f32 y, f32 x) {
    if (fabsf(y) < 0.00001f && fabsf(x) < 0.00001f) {
        return 0.0f;
    }
    return atan2f(y, x);
}

/* Newton's method, from a power of two near the root. */
s32 Quat_IntSqrt(s32 n) {
    s32 root;
    s32 next;

    if (n <= 0) {
        return 0;
    }
    next = 1;
    root = n;
    while (next < root) {
        next <<= 1;
        root >>= 1;
    }
    do {
        root = next;
        next = (n / root + root) >> 1;
    } while (next < root);
    return root;
}

void Quat_FromAxisAngle(f32 *out, f32 x, f32 y, f32 z, f32 angle) {
    f32 length = sqrtf(x * x + y * y + z * z);

    if (length > EPSILON) {
        f32 half = angle * 0.5f;
        f32 sine = sinf(half);
        f32 scale = 1.0f / length;

        out[0] = x * scale * sine;
        out[1] = y * scale * sine;
        out[2] = z * scale * sine;
        out[3] = cosf(half);
    } else {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 1.0f;
    }
}

void Quat_FromTwoDirs(f32 *out, f32 *from, f32 *to, f32 rate) {
    VuVec a;
    VuVec b;
    VuVec axis;
    f32 root;
    f32 scale;

    sceVu0Normalize(a, from);
    sceVu0Normalize(b, to);
    sceVu0OuterProduct(axis, a, b);
    root = sqrtf((sceVu0InnerProduct(a, b) + 1.0f) * 2.0f);
    scale = 1.0f / root;
    out[0] = axis[0] * scale;
    out[1] = axis[1] * scale;
    out[2] = axis[2] * scale;
    out[3] = root * 0.5f;
    if (rate != 1.0f) {
        Quat_Scale(out, out, rate);
    }
}

f32 Quat_GetNorm(f32 *quat) {
    return quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2] + quat[3] * quat[3];
}

f32 Quat_GetLength(f32 *quat) {
    return sqrtf(Quat_GetNorm(quat));
}

void Quat_Scale(f32 *out, f32 *in, f32 rate) {
    f32 cosine = fabsf(in[3]);
    f32 angle;
    f32 sine;
    f32 a;
    f32 b;

    if (cosine > 1.0f) {
        cosine = 1.0f;
    }
    angle = acosf(cosine);
    sine = sinf(angle);
    if (sine < EPSILON) {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 1.0f;
    } else {
        sine = 1.0f / sine;
        a = sinf(angle * (1.0f - rate)) * sine;
        b = sinf(angle * rate) * sine;
        out[0] = in[0] * b;
        out[1] = in[1] * b;
        out[2] = in[2] * b;
        out[3] = a + in[3] * b;
    }
}

f32 Quat_GetAngle(f32 *quat) {
    f32 cosine = quat[3];

    if (cosine < -1.0f) {
        cosine = -1.0f;
    }
    if (cosine > 1.0f) {
        cosine = 1.0f;
    }
    return acosf(cosine) * 2.0f;
}

void Quat_Conjugate(f32 *out, f32 *in) {
    out[0] = -in[0];
    out[1] = -in[1];
    out[2] = -in[2];
    out[3] = in[3];
}

void Quat_Invert(f32 *out, f32 *in) {
    f32 scale = 1.0f / Quat_GetNorm(in);

    out[0] = -in[0] * scale;
    out[1] = -in[1] * scale;
    out[2] = -in[2] * scale;
    out[3] = in[3] * scale;
}

void Quat_Mul(f32 *out, f32 *a, f32 *b) {
    VuVec r;

    r[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    r[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    r[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    r[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    out[3] = r[3];
    out[0] = r[0];
    out[1] = r[1];
    out[2] = r[2];
}

#ifdef NON_MATCHING
/* Not equal yet: the original keeps `cosine` in another register than f12, in which acosf gets it. */
void Quat_Slerp(f32 *out, f32 *a, f32 *b, f32 rate) {
    VuVec from;
    VuVec to;
    f32 cosine;
    f32 angle;
    f32 sine;
    f32 k0;
    f32 k1;

    sceVu0CopyVector(from, a);
    sceVu0CopyVector(to, b);
    cosine = from[0] * to[0] + from[1] * to[1] + from[2] * to[2] + from[3] * to[3];
    if (cosine < 0.0f) {
        to[0] = -to[0];
        to[1] = -to[1];
        to[2] = -to[2];
        to[3] = -to[3];
        cosine = from[0] * to[0] + from[1] * to[1] + from[2] * to[2] + from[3] * to[3];
    }
    if (cosine > 1.0f) {
        cosine = 1.0f;
    }
    angle = acosf(cosine);
    sine = sinf(angle);
    if (sine < EPSILON) {
        out[0] = from[0];
        out[1] = from[1];
        out[2] = from[2];
        out[3] = from[3];
    } else {
        sine = 1.0f / sine;
        k0 = sinf(angle * (1.0f - rate)) * sine;
        k1 = sinf(angle * rate) * sine;
        out[0] = from[0] * k0 + to[0] * k1;
        out[1] = from[1] * k0 + to[1] * k1;
        out[2] = from[2] * k0 + to[2] * k1;
        out[3] = from[3] * k0 + to[3] * k1;
    }
}
#else
__asm__(".section .lit4\n"
        ".globl D_00387230\nD_00387230: .word 0x358637BD\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/sys/quat", Quat_Slerp);
#endif

/* frame * quat / frame */
void Quat_MoveInto(f32 *out, f32 *quat, f32 *frame) {
    VuVec inverse;
    VuVec result;

    Quat_Invert(inverse, frame);
    Quat_Mul(result, quat, inverse);
    Quat_Mul(result, frame, result);
    out[3] = result[3];
    out[0] = result[0];
    out[1] = result[1];
    out[2] = result[2];
}

void Quat_LimitAngle(f32 *out, f32 *in, f32 angle) {
    if (fabsf(angle) >= PI) {
        sceVu0CopyVector(out, in);
    } else if (fabsf(in[3]) > 0.999999f) {
        sceVu0CopyVector(out, in);
    } else if (cosf(angle * 0.5f) < in[3]) {
        sceVu0CopyVector(out, in);
    } else {
        Quat_FromAxisAngle(out, in[0], in[1], in[2], angle);
    }
}

void Quat_Normalize(f32 *out, f32 *in) {
    VuVec result;
    f32 scale = 1.0f / Quat_GetLength(out); /* (sic): the length of `out`, right only when both are the same */

    result[3] = in[3] * scale;
    result[0] = in[0] * scale;
    result[1] = in[1] * scale;
    result[2] = in[2] * scale;
    sceVu0CopyVector(out, result);
}

u32 Quat_Pack32(f32 *quat) {
    VuVec v;
    u32 packed;
    f32 max;
    s32 largest;
    s32 i;

    sceVu0CopyVector(v, quat);
    largest = 0;
    max = fabsf(v[0]);
    for (i = 1; i < 4; i++) {
        if (fabsf(v[i]) > max) {
            max = fabsf(v[i]);
            largest = i;
        }
    }
    if (v[largest] < 0.0f) {
        v[0] = -v[0];
        v[1] = -v[1];
        v[2] = -v[2];
        v[3] = -v[3];
    }
    for (i = largest; i < 3; i++) {
        v[i] = v[i + 1];
    }
    packed = 0;
    for (i = 0; i < 3; i++) {
        s32 n = (v[i] * HALF_SQRT_2 + 0.5f) * 1023.0f;

        if (n < 0) {
            n = 0;
        }
        if (n > 0x3FF) {
            n = 0x3FF;
        }
        packed |= n << (i * 10);
    }
    return packed | (largest << 30);
}

void Quat_Unpack32(f32 *out, u32 packed) {
    VuVec v;
    f32 rest;
    s32 largest = packed >> 30;
    s32 i;

    for (i = 0; i < 3; i++) {
        u32 n = (packed >> (i * 10)) & 0x3FF;

        rest = n;
        v[i] = (rest * (1.0f / 1023.0f) - 0.5f) * SQRT_2;
    }
    rest = 0.0f;
    for (i = 0; i < 3; i++) {
        rest += v[i] * v[i];
    }
    rest = sqrtf(1.0f - rest);
    for (i = 3; i > largest; i--) {
        v[i] = v[i - 1];
    }
    v[largest] = rest;
    sceVu0CopyVector(out, v);
}

u64 Quat_Pack64(f32 *quat) {
    VuVec v;
    u64 packed;
    f32 max;
    s32 largest;
    s32 i;

    sceVu0CopyVector(v, quat);
    largest = 0;
    max = fabsf(v[0]);
    for (i = 1; i < 4; i++) {
        if (fabsf(v[i]) > max) {
            max = fabsf(v[i]);
            largest = i;
        }
    }
    if (v[largest] < 0.0f) {
        v[0] = -v[0];
        v[1] = -v[1];
        v[2] = -v[2];
        v[3] = -v[3];
    }
    for (i = largest; i < 3; i++) {
        v[i] = v[i + 1];
    }
    packed = 0;
    for (i = 0; i < 3; i++) {
        s32 n = (v[i] * HALF_SQRT_2 + 0.5f) * 1048575.0f;

        if (n < 0) {
            n = 0;
        }
        if (n > 0xFFFFF) {
            n = 0xFFFFF;
        }
        packed |= (s64)n << (i * 20);
    }
    return packed | ((u64)largest << 60);
}

void Quat_Unpack64(f32 *out, u64 packed) {
    VuVec v;
    f32 rest;
    s32 largest = packed >> 60;
    s32 i;

    for (i = 0; i < 3; i++) {
        u32 n = (u32)(packed >> (i * 20)) & 0xFFFFF;

        rest = n;
        v[i] = (rest * (1.0f / 1048575.0f) - 0.5f) * SQRT_2;
    }
    rest = 0.0f;
    for (i = 0; i < 3; i++) {
        rest += v[i] * v[i];
    }
    rest = sqrtf(1.0f - rest);
    for (i = 3; i > largest; i--) {
        v[i] = v[i - 1];
    }
    v[largest] = rest;
    sceVu0CopyVector(out, v);
}

/*
 * The direction of the axis as a place on an eighth of a sphere, in rings around the y axis: ring n has 2 * n + 1 places,
 * so the number of a place is n * n and its place in the ring. The signs stand in the highest three bits.
 */
#define PACK_DIR(steps)                                                    \
    sceVu0CopyVector(v, quat);                                             \
    if (v[3] < 0.0f) {                                                     \
        v[0] = -v[0];                                                      \
        v[1] = -v[1];                                                      \
        v[2] = -v[2];                                                      \
        v[3] = -v[3];                                                      \
    }                                                                      \
    sceVu0CopyVector(dir, v);                                              \
    dir[3] = 0.0f;                                                         \
    length = Vec_Length(dir);                                              \
    if (length > EPSILON) {                                                \
        sceVu0ScaleVector(dir, dir, 1.0f / length);                        \
    } else {                                                               \
        dir[0] = 1.0f;                                                     \
        dir[1] = 0.0f;                                                     \
        dir[2] = 0.0f;                                                     \
    }                                                                      \
    signs = 0;                                                             \
    for (i = 0; i < 3; i++) {                                              \
        if (dir[i] < 0.0f) {                                               \
            signs |= 1 << i;                                               \
        }                                                                  \
        dir[i] = fabsf(dir[i]);                                            \
        if (dir[i] > 1.0f) {                                               \
            dir[i] = 1.0f;                                                 \
        }                                                                  \
    }                                                                      \
    height = asinf(dir[1]);                                                \
    cosine = cosf(height);                                                 \
    around = 0.0f;                                                         \
    if (!(cosine < 0.00001f)) {                                            \
        cosine = dir[0] / cosine;                                          \
        if (cosine > 1.0f) {                                               \
            cosine = 1.0f;                                                 \
        }                                                                  \
        around = acosf(cosine);                                            \
    }                                                                      \
    ring = (steps) - (u32)(height * TWO_BY_PI * (f32)(steps) + 0.5f);      \
    n = around * TWO_BY_PI * (f32)(ring * 2) + 0.5f;                       \
    place = ring * ring + n;                                               \
    root = sqrtf(1.0f - v[3]);                                             \
    if (root < 0.0f) {                                                     \
        root = 0.0f;                                                       \
    }

#ifdef NON_MATCHING
/* Not equal yet: the original keeps `cosine` in another register than f12, in which acosf gets it. */
u32 Quat_PackDir32(f32 *quat) {
    VuVec v;
    VuVec dir;
    f32 length;
    f32 height;
    f32 cosine;
    f32 around;
    f32 root;
    u32 last;
    u32 signs;
    u32 ring;
    u32 n;
    u32 place;
    s32 i;

    PACK_DIR(511)
    last = root * 2047.0f;
    return (signs << 29) | (place << 11) | last;
}
#else
__asm__(".section .lit4\n"
        ".globl D_0038725C\nD_0038725C: .word 0x358637BD\n"
        ".globl D_00387260\nD_00387260: .word 0x3727C5AC\n"
        ".globl D_00387264\nD_00387264: .word 0x3F22F983\n"
        ".globl D_00387268\nD_00387268: .word 0x43FF8000\n"
        ".globl D_0038726C\nD_0038726C: .word 0x3F22F983\n"
        ".globl D_00387270\nD_00387270: .word 0x44FFE000\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/sys/quat", Quat_PackDir32);
#endif

#define UNPACK_DIR(steps)                                                  \
    num = root * 2 + 1;                                                    \
    n = place - root * root;                                               \
    ring = (steps) - root;                                                 \
    height = (f32)ring * (1.0f / (f32)(steps)) * HALF_PI;                  \
    around = (f32)n * (1.0f / (f32)(num - 1)) * HALF_PI;                   \
    cosHeight = cosf(height);                                              \
    sinHeight = sqrtf(1.0f - cosHeight * cosHeight);                       \
    cosAround = cosf(around);                                              \
    sinAround = sqrtf(1.0f - cosAround * cosAround);                       \
    dir[0] = cosAround * cosHeight;                                        \
    dir[1] = sinHeight;                                                    \
    dir[2] = sinAround * cosHeight;                                        \
    for (i = 0; i < 3; i++) {                                              \
        if (signs & (1 << i)) {                                            \
            dir[i] = -dir[i];                                              \
        }                                                                  \
    }                                                                      \
    scale = sqrtf(1.0f - v[3] * v[3]);                                     \
    v[0] = dir[0] * scale;                                                 \
    v[1] = dir[1] * scale;                                                 \
    v[2] = dir[2] * scale;                                                 \
    sceVu0CopyVector(out, v)

void Quat_UnpackDir32(f32 *out, u32 packed) {
    VuVec v;
    VuVec dir;
    f32 height;
    f32 around;
    f32 cosHeight;
    f32 sinHeight;
    f32 cosAround;
    f32 sinAround;
    f32 scale;
    u32 signs = packed >> 29;
    u32 place = (packed >> 11) & 0x3FFFF;
    u32 last = packed & 0x7FF;
    u32 root;
    u32 ring;
    u32 n;
    u32 num;
    s32 i;

    scale = last;
    scale *= 1.0f / 2047.0f;
    scale *= scale;
    v[3] = 1.0f - scale;
    root = sqrtf((f32)place + 0.5f);
    UNPACK_DIR(511);
}

#ifdef NON_MATCHING
/* Not equal yet: the original keeps `cosine` in another register than f12, in which acosf gets it. */
u64 Quat_PackDir64(f32 *quat) {
    VuVec v;
    VuVec dir;
    f32 length;
    f32 height;
    f32 cosine;
    f32 around;
    f32 root;
    u32 last;
    u32 signs;
    u32 ring;
    u32 n;
    u32 place;
    s32 i;

    PACK_DIR(0x7FFF)
    last = root * 2147483647.0f;
    return ((u64)signs << 61) | ((u64)place << 31) | last;
}
#else
__asm__(".section .lit4\n"
        ".globl D_00387284\nD_00387284: .word 0x358637BD\n"
        ".globl D_00387288\nD_00387288: .word 0x3727C5AC\n"
        ".globl D_0038728C\nD_0038728C: .word 0x3F22F983\n"
        ".globl D_00387290\nD_00387290: .word 0x46FFFE00\n"
        ".globl D_00387294\nD_00387294: .word 0x3F22F983\n"
        ".globl D_00387298\nD_00387298: .word 0x4EFFFFFF\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/sys/quat", Quat_PackDir64);
#endif

void Quat_UnpackDir64(f32 *out, u64 packed) {
    VuVec v;
    VuVec dir;
    f32 height;
    f32 around;
    f32 cosHeight;
    f32 sinHeight;
    f32 cosAround;
    f32 sinAround;
    f32 scale;
    u32 signs = packed >> 61;
    u32 place = (u32)(packed >> 31) & 0x3FFFFFFF;
    u32 last = (u32)packed & 0x7FFFFFFF;
    u32 root;
    u32 ring;
    u32 n;
    u32 num;
    s32 i;

    scale = last;
    scale *= 1.0f / 2147483647.0f;
    scale *= scale;
    v[3] = 1.0f - scale;
    root = Quat_IntSqrt(place);
    UNPACK_DIR(0x7FFF);
}

void Quat_ToMtx(VuMtx out, f32 *quat) {
    f32 x = quat[0];
    f32 y = quat[1];
    f32 z = quat[2];
    f32 w = quat[3];
    f32 xx = x * x;
    f32 yy = y * y;
    f32 zz = z * z;

    sceVu0UnitMatrix(out);
    out[0][0] = 1.0f - 2.0f * yy - 2.0f * zz;
    out[0][1] = 2.0f * x * y + 2.0f * w * z;
    out[0][2] = 2.0f * x * z - 2.0f * w * y;
    out[1][0] = 2.0f * x * y - 2.0f * w * z;
    out[1][1] = 1.0f - 2.0f * xx - 2.0f * zz;
    out[1][2] = 2.0f * y * z + 2.0f * w * x;
    out[2][0] = 2.0f * x * z + 2.0f * w * y;
    out[2][1] = 2.0f * y * z - 2.0f * w * x;
    out[2][2] = 1.0f - 2.0f * xx - 2.0f * yy;
}

void Quat_FromEuler(f32 *out, f32 *angle) {
    VuVec x;
    VuVec y;
    VuVec z;

    Quat_FromAxisAngle(x, 1.0f, 0.0f, 0.0f, angle[0]);
    Quat_FromAxisAngle(y, 0.0f, 1.0f, 0.0f, angle[1]);
    Quat_FromAxisAngle(z, 0.0f, 0.0f, 1.0f, angle[2]);
    Quat_Mul(out, x, z);
    Quat_Mul(out, y, out);
}

void Mtx_ToEuler(f32 *angle, VuMtx mtx) {
    angle[0] = asinf(mtx[2][1]);
    if (mtx[2][1] < 0.9999f) {
        if (mtx[2][1] > -0.9999f) {
            angle[1] = atan2f(mtx[2][0], mtx[2][2]);
            angle[2] = atan2f(-mtx[0][1], mtx[1][1]);
        } else {
            angle[1] = -atan2f(mtx[1][0], mtx[0][0]);
            angle[2] = 0.0f;
        }
    } else {
        angle[1] = atan2f(mtx[1][0], mtx[0][0]);
        angle[2] = 0.0f;
    }
    angle[3] = 0.0f;
}

void Quat_ToEuler(f32 *angle, f32 *quat) {
    VuMtx mtx;

    Quat_ToMtx(mtx, quat);
    Mtx_ToEuler(angle, mtx);
}

void Quat_FromMtx(f32 *out, VuMtx mtx) {
    f32 trace = mtx[0][0] + 1.0f + mtx[1][1] + mtx[2][2];
    f32 scale;

    if (trace > 0.0001f) {
        scale = 0.5f / sqrtf(trace);
        out[3] = 0.25f / scale;
        out[0] = (mtx[1][2] - mtx[2][1]) * scale;
        out[1] = (mtx[2][0] - mtx[0][2]) * scale;
        out[2] = (mtx[0][1] - mtx[1][0]) * scale;
    } else if (mtx[0][0] > mtx[1][1] && mtx[0][0] > mtx[2][2]) {
        scale = sqrtf(mtx[0][0] + 1.0f - mtx[1][1] - mtx[2][2]) * 2.0f;
        out[0] = scale * 0.25f;
        out[1] = (mtx[1][0] + mtx[0][1]) / scale;
        out[2] = (mtx[2][0] + mtx[0][2]) / scale;
        out[3] = (mtx[1][2] - mtx[2][1]) / scale;
    } else if (mtx[1][1] > mtx[2][2]) {
        scale = sqrtf(mtx[1][1] + 1.0f - mtx[0][0] - mtx[2][2]) * 2.0f;
        out[0] = (mtx[1][0] + mtx[0][1]) / scale;
        out[1] = scale * 0.25f;
        out[2] = (mtx[2][1] + mtx[1][2]) / scale;
        out[3] = (mtx[2][0] - mtx[0][2]) / scale;
    } else {
        scale = sqrtf(mtx[2][2] + 1.0f - mtx[0][0] - mtx[1][1]) * 2.0f;
        out[0] = (mtx[2][0] + mtx[0][2]) / scale;
        out[1] = (mtx[2][1] + mtx[1][2]) / scale;
        out[2] = scale * 0.25f;
        out[3] = (mtx[0][1] - mtx[1][0]) / scale;
    }
}
