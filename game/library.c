/* The PS2 library's small functions that the game's C calls thousands of times a picture (docs/plan.md, "How it works").
 * Here they are part of the block, so that such a call is a call and not a way out through the runtime. Each gives what
 * the PS2's own code gives, to the bit, in memory and in the vector unit's registers; `tools/run.py --check` compares them.
 */
#include "types.h"
#include "sys/vu0.h"

typedef long long Sixteen __attribute__((vector_size(16), aligned(1), may_alias));

/* Forwards, as the PS2's: where the areas overlap, the same bytes result. */
void *memcpy(void *dst, const void *src, u32 size) {
    u8 *to = dst;
    const u8 *from = src;

    if ((u32)to - (u32)from >= 16) {
        while (size >= 16) {
            *(Sixteen *)to = *(const Sixteen *)from;
            to += 16;
            from += 16;
            size -= 16;
        }
    }
    while (size != 0) {
        *to++ = *from++;
        size--;
    }
    return dst;
}

/* strcmp */
s32 func_00325B74(const char *a, const char *b) {
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }
    return *(const u8 *)a - *(const u8 *)b;
}

extern u8 *D_0036A600; /* The library's own state. */

s32 rand(void) {
    u64 *seed = (u64 *)(D_0036A600 + 0xA8);

    *seed = *seed * 0x5851F42D4C957F2DULL + 1;
    return (s32)((*seed >> 32) & 0x7FFFFFFF);
}

void sceVu0CopyVector(f32 *out, f32 *in) {
    __asm__ volatile("lq $6,0(%1)\n"
                     "sq $6,0(%0)\n"
                     :
                     : "r"(out), "r"(in)
                     : "$6", "memory");
}

void sceVu0CopyMatrix(VuMtx out, VuMtx in) {
    __asm__ volatile("lq $6,0(%1)\n"
                     "lq $7,16(%1)\n"
                     "lq $8,32(%1)\n"
                     "lq $9,48(%1)\n"
                     "sq $6,0(%0)\n"
                     "sq $7,16(%0)\n"
                     "sq $8,32(%0)\n"
                     "sq $9,48(%0)\n"
                     :
                     : "r"(out), "r"(in)
                     : "$6", "$7", "$8", "$9", "memory");
}

void sceVu0UnitMatrix(VuMtx out) {
    __asm__ volatile("vsub.xyzw $vf4,$vf0,$vf0\n"
                     "vadd.w $vf4,$vf4,$vf0\n"
                     "vmr32.xyzw $vf5,$vf4\n"
                     "vmr32.xyzw $vf6,$vf5\n"
                     "vmr32.xyzw $vf7,$vf6\n"
                     "sqc2 $vf4,48(%0)\n"
                     "sqc2 $vf5,32(%0)\n"
                     "sqc2 $vf6,16(%0)\n"
                     "sqc2 $vf7,0(%0)\n"
                     :
                     : "r"(out)
                     : "memory");
}

void sceVu0ApplyMatrix(f32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "lqc2 $vf5,16(%1)\n"
                     "lqc2 $vf6,32(%1)\n"
                     "lqc2 $vf7,48(%1)\n"
                     "lqc2 $vf8,0(%2)\n"
                     "vmulax.xyzw $ACC,$vf4,$vf8x\n"
                     "vmadday.xyzw $ACC,$vf5,$vf8y\n"
                     "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
                     "vmaddw.xyzw $vf9,$vf7,$vf8w\n"
                     "sqc2 $vf9,0(%0)\n"
                     :
                     : "r"(out), "r"(mtx), "r"(in)
                     : "memory");
}

#define ROW(at)                         \
    "lqc2 $vf8," #at "(%2)\n"           \
    "vmulax.xyzw $ACC,$vf4,$vf8x\n"     \
    "vmadday.xyzw $ACC,$vf5,$vf8y\n"    \
    "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"    \
    "vmaddw.xyzw $vf9,$vf7,$vf8w\n"     \
    "sqc2 $vf9," #at "(%0)\n"

void sceVu0MulMatrix(VuMtx out, VuMtx a, VuMtx b) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "lqc2 $vf5,16(%1)\n"
                     "lqc2 $vf6,32(%1)\n"
                     "lqc2 $vf7,48(%1)\n"
                     ROW(0) ROW(16) ROW(32) ROW(48)
                     :
                     : "r"(out), "r"(a), "r"(b)
                     : "memory");
}

f32 sceVu0InnerProduct(f32 *a, f32 *b) {
    f32 result;

    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "lqc2 $vf5,0(%2)\n"
                     "vmul.xyz $vf5,$vf4,$vf5\n"
                     "vaddy.x $vf5,$vf5,$vf5y\n"
                     "vaddz.x $vf5,$vf5,$vf5z\n"
                     "qmfc2.ni $2,$vf5\n"
                     "mtc1 $2,%0\n"
                     : "=f"(result)
                     : "r"(a), "r"(b)
                     : "$2", "memory");
    return result;
}

void sceVu0OuterProduct(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "lqc2 $vf5,0(%2)\n"
                     "vopmula.xyz $ACC,$vf4,$vf5\n"
                     "vopmsub.xyz $vf6,$vf5,$vf4\n"
                     "vsub.w $vf6,$vf6,$vf6\n"
                     "sqc2 $vf6,0(%0)\n"
                     :
                     : "r"(out), "r"(a), "r"(b)
                     : "memory");
}

void sceVu0Normalize(f32 *out, f32 *in) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "vmul.xyz $vf5,$vf4,$vf4\n"
                     "vaddy.x $vf5,$vf5,$vf5y\n"
                     "vaddz.x $vf5,$vf5,$vf5z\n"
                     "vsqrt $Q,$vf5x\n"
                     "vwaitq\n"
                     "vaddq.x $vf5,$vf0,$Q\n"
                     "vdiv $Q,$vf0w,$vf5x\n"
                     "vsub.xyzw $vf6,$vf0,$vf0\n"
                     "vwaitq\n"
                     "vmulq.xyz $vf6,$vf4,$Q\n"
                     "sqc2 $vf6,0(%0)\n"
                     :
                     : "r"(out), "r"(in)
                     : "memory");
}

#define EACH_LANE(name, op)                                 \
    void name(f32 *out, f32 *a, f32 *b) {                   \
        __asm__ volatile("lqc2 $vf4,0(%1)\n"                \
                         "lqc2 $vf5,0(%2)\n"                \
                         op ".xyzw $vf6,$vf4,$vf5\n"        \
                         "sqc2 $vf6,0(%0)\n"                \
                         :                                  \
                         : "r"(out), "r"(a), "r"(b)         \
                         : "memory");                       \
    }

EACH_LANE(sceVu0AddVector, "vadd")
EACH_LANE(sceVu0SubVector, "vsub")
EACH_LANE(func_00312668, "vmul")

void sceVu0ScaleVector(f32 *out, f32 *in, f32 scale) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "mfc1 $8,%2\n"
                     "qmtc2.ni $8,$vf5\n"
                     "vmulx.xyzw $vf6,$vf4,$vf5x\n"
                     "sqc2 $vf6,0(%0)\n"
                     :
                     : "r"(out), "r"(in), "f"(scale)
                     : "$8", "memory");
}

void sceVu0ScaleVectorXYZ(f32 *out, f32 *in, f32 scale) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "mfc1 $8,%2\n"
                     "qmtc2.ni $8,$vf5\n"
                     "vmulx.xyz $vf4,$vf4,$vf5x\n"
                     "sqc2 $vf4,0(%0)\n"
                     :
                     : "r"(out), "r"(in), "f"(scale)
                     : "$8", "memory");
}

void sceVu0DivVector(f32 *out, f32 *in, f32 value) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "mfc1 $8,%2\n"
                     "qmtc2.ni $8,$vf5\n"
                     "vdiv $Q,$vf0w,$vf5x\n"
                     "vwaitq\n"
                     "vmulq.xyzw $vf4,$vf4,$Q\n"
                     "sqc2 $vf4,0(%0)\n"
                     :
                     : "r"(out), "r"(in), "f"(value)
                     : "$8", "memory");
}

void sceVu0InterVector(f32 *out, f32 *a, f32 *b, f32 rate) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "lqc2 $vf5,0(%2)\n"
                     "mfc1 $8,%3\n"
                     "qmtc2.ni $8,$vf6\n"
                     "vaddw.x $vf7,$vf0,$vf0w\n"
                     "vsub.x $vf8,$vf7,$vf6\n"
                     "vmulax.xyzw $ACC,$vf4,$vf6x\n"
                     "vmaddx.xyzw $vf9,$vf5,$vf8x\n"
                     "sqc2 $vf9,0(%0)\n"
                     :
                     : "r"(out), "r"(a), "r"(b), "f"(rate)
                     : "$8", "memory");
}

/* Floats to whole numbers. */
void func_00312710(s32 *out, f32 *in) {
    __asm__ volatile("lqc2 $vf4,0(%1)\n"
                     "vftoi0.xyzw $vf5,$vf4\n"
                     "sqc2 $vf5,0(%0)\n"
                     :
                     : "r"(out), "r"(in)
                     : "memory");
}
