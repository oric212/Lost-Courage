#include "common.h"
#include "sys/vu0.h"

/* Sine and cosine from a short polynomial on the first vector unit, less exact than newlib's. */

#define PI 3.141592622f
#define HALF_PI 1.570796311f

extern const f32 gMathSinTable[4];

/* Brings an angle into the range from -half to half; half is that of a full turn. */
static __inline__ f32 Mathf_WrapAngle(f32 x, f32 half) {
    f32 result;

    /* The first loop runs too long, up to 2 * half; the second makes up for it. */
    __asm__ volatile(
        ".set noreorder\n"
        "mtc1 $0,$f1\n"
        "neg.s $f1,%2\n"
        "add.s $f1,%2,%2\n"
        "1:\n"
        "c.lt.s %1,$f1\n"
        "bc1f 2f\n"
        "nop\n"
        "b 1b\n"
        "add.s %1,%1,$f1\n"
        "2:\n"
        "c.lt.s %2,%1\n"
        "bc1f 3f\n"
        "nop\n"
        "b 2b\n"
        "sub.s %1,%1,$f1\n"
        "3:\n"
        "mov.s %0,%1\n"
        ".align 2\n"
        ".set reorder\n"
        : "=&f"(result)
        : "f"(x), "f"(half)
        : "$f1");
    return result;
}

f32 Mathf_SinFast(f32 x) {
    f32 result;

    x = Mathf_WrapAngle(x, PI);
    __asm__ volatile(
        "lqc2 $vf5,0(%1)\n"
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf4\n"
        "vmr32.w $vf4,$vf4\n"
        "vaddx.x $vf6,$vf0,$vf4x\n"
        "vmul.x $vf4,$vf4,$vf4\n"
        "vmulx.yzw $vf6,$vf6,$vf0x\n"
        "vmulw.xyzw $vf7,$vf5,$vf4w\n"
        "vmulx.xyzw $vf7,$vf7,$vf4x\n"
        "vmulx.xyz $vf7,$vf7,$vf4x\n"
        "vaddw.x $vf6,$vf6,$vf7w\n"
        "vmulx.xy $vf7,$vf7,$vf4x\n"
        "vaddz.x $vf6,$vf6,$vf7z\n"
        "vmulx.x $vf7,$vf7,$vf4x\n"
        "vaddy.x $vf6,$vf6,$vf7y\n"
        "vaddx.x $vf6,$vf6,$vf7x\n"
        "qmfc2 $8,$vf6\n"
        "mtc1 $8,$f0\n"
        : "=f"(result)
        : "r"(gMathSinTable), "f"(x)
        : "$8", "memory");
    return result;
}

f32 Mathf_CosFast(f32 x) {
    return Mathf_SinFast(x + HALF_PI);
}
