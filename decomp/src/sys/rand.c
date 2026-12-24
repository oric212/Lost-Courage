#include "common.h"
#include "sys/vu0.h"

/* Random numbers: fractions from the generator of the first vector unit, integers from newlib. */

void Rand_SeedVu0(f32 seed) {
    __asm__ volatile(
        "mfc1 $8,%0\n"
        "qmtc2 $8,$vf5\n"
        "vrinit $R,$vf5x\n"
        :
        : "f"(seed)
        : "$8");
}

/* 0 to 1; the result starts the row anew in the middle, which mixes it more. */
f32 Rand_Float01(void) {
    f32 result;

    __asm__ volatile(
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrinit $R,$vf5x\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vrnext.x $vf5,$R\n"
        "vsubw.x $vf5,$vf5,$vf0w\n"
        "qmfc2 $8,$vf5\n"
        "mtc1 $8,%0\n"
        : "=f"(result)
        :
        : "$8");
    return result;
}

f32 Rand_FloatRange(f32 a, f32 b) {
    f32 swap;

    if (b == a) {
        return b;
    }
    if (a > b) {
        swap = a;
        a = b;
        b = swap;
    }
    return a + Rand_Float01() * (b - a);
}

s32 Rand_Libc(void) {
    return rand();
}

/* Both ends are possible. */
s32 Rand_IntRange(s32 a, s32 b) {
    s32 swap;

    if (b == a) {
        return a;
    }
    if (b < a) {
        swap = a;
        a = b;
        b = swap;
    }
    return a + Rand_Libc() % (b - a + 1);
}
