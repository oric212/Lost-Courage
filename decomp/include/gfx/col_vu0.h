#ifndef GFX_COL_VU0_H
#define GFX_COL_VU0_H

/* Lengths on the first vector unit, as the collision library calculates them. */

/* x * x + y * y + z * z */
#define COL_LENGTH_SQ(result, vec) \
    __asm__ volatile( \
        ".set noreorder\n" \
        "lqc2 $vf5,0(%1)\n" \
        "vmul.xyz $vf5,$vf5,$vf5\n" \
        "vaddy.x $vf5,$vf5,$vf5y\n" \
        "vaddz.x $vf5,$vf5,$vf5z\n" \
        "qmfc2 $2,$vf5\n" \
        "mtc1 $2,%0\n" \
        ".set reorder\n" \
        : "=f"(result) \
        : "r"(vec) \
        : "$2")

/* Distance of two points. */
#define COL_DIST(result, a, b) \
    __asm__ volatile( \
        ".set noreorder\n" \
        "lqc2 $vf4,0(%1)\n" \
        "lqc2 $vf5,0(%2)\n" \
        "vsub.xyz $vf5,$vf5,$vf4\n" \
        "vmul.xyz $vf4,$vf5,$vf5\n" \
        "vmr32.xy $vf5,$vf4\n" \
        "vmr32.x $vf6,$vf5\n" \
        "vadd.x $vf7,$vf4,$vf5\n" \
        "vadd.x $vf5,$vf6,$vf7\n" \
        ".word 0x4A2503BD\n" /* vsqrt $Q,$vf5x, with a bit set that the assembler leaves out */ \
        "vwaitq\n" \
        "cfc2 $2,$vi22\n" \
        "mtc1 $2,%0\n" \
        ".set reorder\n" \
        : "=f"(result) \
        : "r"(a), "r"(b) \
        : "$2")

#endif
