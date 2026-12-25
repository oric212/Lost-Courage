#include "common.h"
#include "sys/vu0.h"

/*
 * Vectors and matrices, calculated on the first vector unit. The routines around `__asm__` are written by hand in the
 * original as well: the compiler has no way to use the vector unit.
 *
 * Registers that keep their value between calls: vf13, vf14, vf15 = the axes z, y, x (Vu0_InitAxisRegs);
 * vf16 to vf19 = the current matrix (Vu0Cur_*); vf20 to vf23 = a second one; vi15 = the stack of matrices in the unit's
 * own memory.
 */

const f32 gVu0SinTable[4] __attribute__((aligned(16))) = {2.601887104e-06f, -0.0001980741436f, 0.008333025966f, -0.1666665748f};
const VuMtx gMtxIdentity = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
const VuVec gVecZero = {0.0f, 0.0f, 0.0f, 0.0f};
const VuVec gVecOne = {1.0f, 1.0f, 1.0f, 1.0f};
const VuVec gVecOrigin = {0.0f, 0.0f, 0.0f, 1.0f};
const VuVec gVecAxisX = {1.0f, 0.0f, 0.0f, 1.0f};
const VuVec gVecAxisY = {0.0f, 1.0f, 0.0f, 1.0f};
const VuVec gVecAxisZ = {0.0f, 0.0f, 1.0f, 1.0f};

__asm__(".section .lit4\n"
        "sHalfPi: .word 0x3FC90FDB\n"
        ".text\n");

/* Sine and cosine of the angle in f12 into the x and y of vf12; only for the assembly below. */
void Vu0_SinCos(void) {
    __asm__ volatile(
        ".set noreorder\n"
        "mtc1 $0,$f0\n"
        "c.lt.s $f12,$f0\n"
        "lwc1 $f0,%%gp_rel(sHalfPi)($28)\n"
        "bc1f 1f\n"
        "nop\n"
        "add.s $f12,$f0,$f12\n"
        "j 2f\n"
        "li $9,1\n"
        "1:\n"
        "sub.s $f12,$f0,$f12\n"
        "move $9,$0\n"
        "2:\n"
        "mfc1 $8,$f12\n"
        "qmtc2 $8,$vf4\n"
        "lqc2 $vf5,0(%0)\n"
        "vmr32.w $vf4,$vf4\n"
        "vaddx.x $vf12,$vf0,$vf4x\n"
        "vmul.x $vf4,$vf4,$vf4\n"
        "vmulx.yzw $vf12,$vf12,$vf0x\n"
        "vmulw.xyzw $vf6,$vf5,$vf4w\n"
        "vmulx.xyzw $vf6,$vf6,$vf4x\n"
        "vmulx.xyz $vf6,$vf6,$vf4x\n"
        "vaddw.x $vf12,$vf12,$vf6w\n"
        "vmulx.xy $vf6,$vf6,$vf4x\n"
        "vaddz.x $vf12,$vf12,$vf6z\n"
        "vmulx.x $vf6,$vf6,$vf4x\n"
        "vaddy.x $vf12,$vf12,$vf6y\n"
        "vaddx.x $vf12,$vf12,$vf6x\n"
        "vaddx.xy $vf12,$vf0,$vf12x\n"
        "vmul.x $vf7,$vf12,$vf12\n"
        "vsubx.w $vf7,$vf0,$vf7x\n"
        "vsqrt $Q,$vf7w\n"
        "vwaitq\n"
        "bnez $9,3f\n"
        "vaddq.x $vf7,$vf0,$Q\n"
        "b 4f\n"
        "vaddx.x $vf12,$vf0,$vf7x\n"
        "3:\n"
        "vsubx.x $vf12,$vf0,$vf7x\n"
        "4:\n"
        ".align 2\n"
        ".set reorder\n"
        :
        : "r"(gVu0SinTable)
        : "$8", "$9", "$f0", "$f12");
}

void Vu0_InitAxisRegs(void) {
    __asm__ volatile(
        "vmr32.xyzw $vf13,$vf0\n"
        "vmr32.xyzw $vf14,$vf13\n"
        "vmr32.xyzw $vf15,$vf14\n");
}

void Mtx_StoreIdentity(VuMtx out) {
    __asm__ volatile(
        "sqc2 $vf15,0(%0)\n"
        "sqc2 $vf14,16(%0)\n"
        "sqc2 $vf13,32(%0)\n"
        "sqc2 $vf0,48(%0)\n"
        :
        : "r"(out)
        : "memory");
}

void Mtx_StoreIdentityRot(VuMtx out) {
    __asm__ volatile(
        "sqc2 $vf15,0(%0)\n"
        "sqc2 $vf14,16(%0)\n"
        "sqc2 $vf13,32(%0)\n"
        :
        : "r"(out)
        : "memory");
}

void Mtx_ClearTrans(VuMtx out) {
    __asm__ volatile(
        "sqc2 $vf0,48(%0)\n"
        :
        : "r"(out)
        : "memory");
}

void Mtx_GetTrans(f32 *out, VuMtx in) {
    __asm__ volatile(
        "lq $8,48(%1)\n"
        "sq $8,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$8", "memory");
}

/* The angles that turn the z axis into that of the matrix. */
void Mtx_AxisZToEuler(f32 *angles, VuMtx in) {
    VuMtx mtx;
    VuVec dir;

    /* A copy without the row that moves. */
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "lq $9,16(%1)\n"
        "lq $10,32(%1)\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        "sqc2 $vf0,48(%0)\n"
        :
        : "r"(mtx), "r"(in)
        : "$8", "$9", "$10", "memory");
    /* The original then uses the whole matrix all the same. */
    Mtx_MulVec4(dir, in, (f32 *)gVecAxisZ);
    Vec3_DirToEuler(angles, dir);
}

void Mtx_SetTrans(VuMtx out, f32 *pos) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "sq $8,48(%0)\n"
        :
        : "r"(out), "r"(pos)
        : "$8", "memory");
}

void Mtx_Translate(VuMtx out, VuMtx in, f32 *move) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "lq $9,16(%1)\n"
        "lq $10,32(%1)\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        "lqc2 $vf4,0(%2)\n"
        "lqc2 $vf5,48(%1)\n"
        "vadd.xyz $vf5,$vf5,$vf4\n"
        "sqc2 $vf5,48(%0)\n"
        :
        : "r"(out), "r"(in), "r"(move)
        : "$8", "$9", "$10", "memory");
}

void Mtx_TranslateLocal(VuMtx out, VuMtx in, f32 *move) {
    __asm__ volatile(
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "lqc2 $vf7,48(%1)\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf7,$vf7,$vf8w\n"
        "sqc2 $vf4,0(%0)\n"
        "sqc2 $vf5,16(%0)\n"
        "sqc2 $vf6,32(%0)\n"
        "sqc2 $vf7,48(%0)\n"
        :
        : "r"(out), "r"(in), "r"(move)
        : "memory");
}

void Mtx_Mul(VuMtx out, VuMtx a, VuMtx b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "lqc2 $vf7,48(%1)\n"
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf9,16(%2)\n"
        "lqc2 $vf10,32(%2)\n"
        "lqc2 $vf11,48(%2)\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf8,$vf7,$vf8w\n"
        "vmulax.xyzw $ACC,$vf4,$vf9x\n"
        "vmadday.xyzw $ACC,$vf5,$vf9y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf9z\n"
        "vmaddw.xyzw $vf9,$vf7,$vf9w\n"
        "vmulax.xyzw $ACC,$vf4,$vf10x\n"
        "vmadday.xyzw $ACC,$vf5,$vf10y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf10z\n"
        "vmaddw.xyzw $vf10,$vf7,$vf10w\n"
        "vmulax.xyzw $ACC,$vf4,$vf11x\n"
        "vmadday.xyzw $ACC,$vf5,$vf11y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf11z\n"
        "vmaddw.xyzw $vf11,$vf7,$vf11w\n"
        "sqc2 $vf8,0(%0)\n"
        "sqc2 $vf9,16(%0)\n"
        "sqc2 $vf10,32(%0)\n"
        "sqc2 $vf11,48(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Mtx_Copy(VuMtx out, VuMtx in) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "lq $9,16(%1)\n"
        "lq $10,32(%1)\n"
        "lq $11,48(%1)\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        "sq $11,48(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$8", "$9", "$10", "$11", "memory");
}

void Mtx_Transpose(VuMtx out, VuMtx in) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "lq $9,16(%1)\n"
        "lq $10,32(%1)\n"
        "lq $11,48(%1)\n"
        "pextlw $12,$9,$8\n"
        "pextuw $13,$9,$8\n"
        "pextlw $14,$11,$10\n"
        "pextuw $15,$11,$10\n"
        "pcpyld $8,$14,$12\n"
        "pcpyud $9,$12,$14\n"
        "pcpyld $10,$15,$13\n"
        "pcpyud $11,$13,$15\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        "sq $11,48(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "memory");
}

/* Inverse of a matrix that only turns and moves. */
void Mtx_InverseRT(VuMtx out, VuMtx in) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "lq $9,16(%1)\n"
        "lq $10,32(%1)\n"
        "lqc2 $vf4,48(%1)\n"
        "vmove.xyzw $vf5,$vf4\n"
        "vmove.xyz $vf4,$vf0\n"
        "qmfc2 $11,$vf4\n"
        "pextlw $12,$9,$8\n"
        "pextuw $13,$9,$8\n"
        "pextlw $14,$11,$10\n"
        "pextuw $15,$11,$10\n"
        "pcpyld $8,$14,$12\n"
        "pcpyud $9,$12,$14\n"
        "pcpyld $10,$15,$13\n"
        "qmtc2 $8,$vf6\n"
        "qmtc2 $9,$vf7\n"
        "qmtc2 $10,$vf8\n"
        "vmulax.xyz $ACC,$vf6,$vf5x\n"
        "vmadday.xyz $ACC,$vf7,$vf5y\n"
        "vmaddz.xyz $vf4,$vf8,$vf5z\n"
        "vsub.xyz $vf4,$vf0,$vf4\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        "sqc2 $vf4,48(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "memory");
}

void Mtx_RotateZ(VuMtx out, VuMtx in, f32 angle) {
    __asm__ volatile(
        "move $6,$31\n"
        "jal Vu0_SinCos\n"
        "move $31,$6\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "lqc2 $vf7,48(%1)\n"
        "vsub.zw $vf8,$vf0,$vf0\n"
        "vaddy.x $vf8,$vf0,$vf12y\n"
        "vaddx.y $vf8,$vf0,$vf12x\n"
        "vsub.zw $vf9,$vf0,$vf0\n"
        "vsubx.x $vf9,$vf0,$vf12x\n"
        "vaddy.y $vf9,$vf0,$vf12y\n"
        "vmulax.xyzw $ACC,$vf8,$vf4x\n"
        "vmadday.xyzw $ACC,$vf9,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf4z\n"
        "vmaddw.xyzw $vf4,$vf0,$vf4w\n"
        "vmulax.xyzw $ACC,$vf8,$vf5x\n"
        "vmadday.xyzw $ACC,$vf9,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf5z\n"
        "vmaddw.xyzw $vf5,$vf0,$vf5w\n"
        "vmulax.xyzw $ACC,$vf8,$vf6x\n"
        "vmadday.xyzw $ACC,$vf9,$vf6y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf6z\n"
        "vmaddw.xyzw $vf6,$vf0,$vf6w\n"
        "vmulax.xyzw $ACC,$vf8,$vf7x\n"
        "vmadday.xyzw $ACC,$vf9,$vf7y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf7z\n"
        "vmaddw.xyzw $vf7,$vf0,$vf7w\n"
        "sqc2 $vf4,0(%0)\n"
        "sqc2 $vf5,16(%0)\n"
        "sqc2 $vf6,32(%0)\n"
        "sqc2 $vf7,48(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$6", "memory");
}

void Mtx_RotateX(VuMtx out, VuMtx in, f32 angle) {
    __asm__ volatile(
        "move $6,$31\n"
        "jal Vu0_SinCos\n"
        "move $31,$6\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "lqc2 $vf7,48(%1)\n"
        "vsub.xw $vf8,$vf0,$vf0\n"
        "vaddy.y $vf8,$vf0,$vf12y\n"
        "vaddx.z $vf8,$vf0,$vf12x\n"
        "vsub.xw $vf9,$vf0,$vf0\n"
        "vsubx.y $vf9,$vf0,$vf12x\n"
        "vaddy.z $vf9,$vf0,$vf12y\n"
        "vmulax.xyzw $ACC,$vf15,$vf4x\n"
        "vmadday.xyzw $ACC,$vf8,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf4z\n"
        "vmaddw.xyzw $vf4,$vf0,$vf4w\n"
        "vmulax.xyzw $ACC,$vf15,$vf5x\n"
        "vmadday.xyzw $ACC,$vf8,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf5z\n"
        "vmaddw.xyzw $vf5,$vf0,$vf5w\n"
        "vmulax.xyzw $ACC,$vf15,$vf6x\n"
        "vmadday.xyzw $ACC,$vf8,$vf6y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf6z\n"
        "vmaddw.xyzw $vf6,$vf0,$vf6w\n"
        "vmulax.xyzw $ACC,$vf15,$vf7x\n"
        "vmadday.xyzw $ACC,$vf8,$vf7y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf7z\n"
        "vmaddw.xyzw $vf7,$vf0,$vf7w\n"
        "sqc2 $vf4,0(%0)\n"
        "sqc2 $vf5,16(%0)\n"
        "sqc2 $vf6,32(%0)\n"
        "sqc2 $vf7,48(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$6", "memory");
}

void Mtx_RotateY(VuMtx out, VuMtx in, f32 angle) {
    __asm__ volatile(
        "move $6,$31\n"
        "jal Vu0_SinCos\n"
        "move $31,$6\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "lqc2 $vf7,48(%1)\n"
        "vsub.yw $vf8,$vf0,$vf0\n"
        "vaddy.x $vf8,$vf0,$vf12y\n"
        "vsubx.z $vf8,$vf0,$vf12x\n"
        "vsub.yw $vf9,$vf0,$vf0\n"
        "vaddx.x $vf9,$vf0,$vf12x\n"
        "vaddy.z $vf9,$vf0,$vf12y\n"
        "vmulax.xyzw $ACC,$vf8,$vf4x\n"
        "vmadday.xyzw $ACC,$vf14,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf4z\n"
        "vmaddw.xyzw $vf4,$vf0,$vf4w\n"
        "vmulax.xyzw $ACC,$vf8,$vf5x\n"
        "vmadday.xyzw $ACC,$vf14,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf5z\n"
        "vmaddw.xyzw $vf5,$vf0,$vf5w\n"
        "vmulax.xyzw $ACC,$vf8,$vf6x\n"
        "vmadday.xyzw $ACC,$vf14,$vf6y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf6z\n"
        "vmaddw.xyzw $vf6,$vf0,$vf6w\n"
        "vmulax.xyzw $ACC,$vf8,$vf7x\n"
        "vmadday.xyzw $ACC,$vf14,$vf7y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf7z\n"
        "vmaddw.xyzw $vf7,$vf0,$vf7w\n"
        "sqc2 $vf4,0(%0)\n"
        "sqc2 $vf5,16(%0)\n"
        "sqc2 $vf6,32(%0)\n"
        "sqc2 $vf7,48(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$6", "memory");
}

void Mtx_RotateZXY(VuMtx out, VuMtx in, f32 *angles) {
    Mtx_RotateZ(out, in, angles[2]);
    Mtx_RotateX(out, out, angles[0]);
    Mtx_RotateY(out, out, angles[1]);
}

void Mtx_RotateXYZ(VuMtx out, VuMtx in, f32 *angles) {
    Mtx_RotateX(out, in, angles[0]);
    Mtx_RotateY(out, out, angles[1]);
    Mtx_RotateZ(out, out, angles[2]);
}

void Mtx_ScaleDiag(VuMtx out, VuMtx in, f32 *scale) {
    __asm__ volatile(
        "lqc2 $vf7,0(%2)\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "vmulx.x $vf4,$vf4,$vf7x\n"
        "vmuly.y $vf5,$vf5,$vf7y\n"
        "vmulz.z $vf6,$vf6,$vf7z\n"
        "sqc2 $vf4,0(%0)\n"
        "sqc2 $vf5,16(%0)\n"
        "sqc2 $vf6,32(%0)\n"
        :
        : "r"(out), "r"(in), "r"(scale)
        : "memory");
}

void Mtx_ScaleDiagUniform(VuMtx out, VuMtx in, f32 scale) {
    __asm__ volatile(
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf7\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "vmulx.x $vf4,$vf4,$vf7x\n"
        "vmulx.y $vf5,$vf5,$vf7x\n"
        "vmulx.z $vf6,$vf6,$vf7x\n"
        "sqc2 $vf4,0(%0)\n"
        "sqc2 $vf5,16(%0)\n"
        "sqc2 $vf6,32(%0)\n"
        :
        : "r"(out), "r"(in), "f"(scale)
        : "$8", "memory");
}

void Mtx_MakeCamera(VuMtx out, f32 *pos, f32 *dir, f32 *up) {
    VuMtx mtx;
    VuVec side;

    Mtx_StoreIdentity(mtx);
    Vec3_Cross(side, up, dir);
    Vec3_Normalize(mtx[0], side);
    Vec3_Normalize(mtx[2], dir);
    Vec3_Cross(mtx[1], mtx[2], mtx[0]);
    Mtx_Translate(mtx, mtx, pos);
    Mtx_InverseRT(out, mtx);
}

/* Colours of three lights and of the light from everywhere. */
void Mtx_SetRows(VuMtx out, f32 *a, f32 *b, f32 *c, f32 *d) {
    sceVu0LightColorMatrix(out, a, b, c, d);
}

/* Directions of three lights. */
void Mtx_MakeNormalLight(VuMtx out, f32 *a, f32 *b, f32 *c) {
    sceVu0NormalLightMatrix(out, a, b, c);
}

void Mtx_MakeViewScreen(VuMtx out, f32 scrZ, f32 aspectX, f32 aspectY, f32 centerX, f32 centerY, f32 minZ, f32 maxZ, f32 nearZ,
                        f32 farZ) {
    VuMtx mtx;
    VuMtx screen;
    f32 w = (-maxZ * nearZ + minZ * farZ) / (farZ - nearZ);
    f32 z = farZ * nearZ * (maxZ - minZ) / (farZ - nearZ);

    Mtx_StoreIdentity(mtx);
    mtx[0][0] = scrZ;
    mtx[1][1] = scrZ;
    mtx[2][2] = 0.0f;
    mtx[3][3] = 0.0f;
    mtx[3][2] = 1.0f;
    mtx[2][3] = 1.0f;
    Mtx_StoreIdentity(screen);
    screen[0][0] = aspectX;
    screen[1][1] = aspectY;
    screen[2][2] = z;
    screen[3][0] = centerX;
    screen[3][1] = centerY;
    screen[3][2] = w;
    Mtx_Mul(out, screen, mtx);
}

void Mtx_MakeDropShadow(VuMtx out, f32 *light, f32 a, f32 b, f32 c, s32 mode) {
    sceVu0DropShadowMatrix(out, light, a, b, c, mode);
}

void Vu0_Init(void) {
    Rand_SeedVu0(0.1234141029f);
    Vu0_InitAxisRegs();
    Vu0Cur_Init();
    Vu0Cur_ResetStack();
}

void Vu0Cur_Init(void) {
    __asm__ volatile(
        "vmove.xyzw $vf19,$vf0\n"
        "vmr32.xyzw $vf18,$vf19\n"
        "vmr32.xyzw $vf17,$vf18\n"
        "vmr32.xyzw $vf16,$vf17\n"
        "viaddi $vi15,$vi0,0\n");
}

void Vu0Cur_LoadIdentity(void) {
    __asm__ volatile(
        "vmove.xyzw $vf16,$vf15\n"
        "vmove.xyzw $vf17,$vf14\n"
        "vmove.xyzw $vf18,$vf13\n"
        "vmove.xyzw $vf19,$vf0\n");
}

void Vu0Cur_Push(void) {
    __asm__ volatile(
        "vsqi.xyzw $vf16,($vi15++)\n"
        "vsqi.xyzw $vf17,($vi15++)\n"
        "vsqi.xyzw $vf18,($vi15++)\n"
        "vsqi.xyzw $vf19,($vi15++)\n");
}

void Vu0Cur_Pop(void) {
    __asm__ volatile(
        "vlqd.xyzw $vf19,(--$vi15)\n"
        "vlqd.xyzw $vf18,(--$vi15)\n"
        "vlqd.xyzw $vf17,(--$vi15)\n"
        "vlqd.xyzw $vf16,(--$vi15)\n");
}

void Vu0Cur_ResetStack(void) {
    __asm__ volatile(
        ".set noreorder\n"
        "ctc2 $0,$vi15\n"
        ".align 2\n"
        ".set reorder\n");
}

s32 Vu0Cur_GetStackDepth(void) {
    s16 pos;

    __asm__ volatile(".set noreorder\ncfc2 %0,$vi15\n.align 2\n.set reorder\n" : "=r"(pos));
    return pos / 4;
}

s32 Vu0Cur_IsStackUsed(void) {
    return Vu0Cur_GetStackDepth() != 0;
}

void Vu0Cur_LoadIdentityRot(void) {
    __asm__ volatile(
        "vmove.xyzw $vf16,$vf15\n"
        "vmove.xyzw $vf17,$vf14\n"
        "vmove.xyzw $vf18,$vf13\n");
}

void Vu0Cur_ClearTrans(void) {
    __asm__ volatile(
        "vmove.xyzw $vf19,$vf0\n");
}

void Vu0Cur_LoadMtx(VuMtx mtx) {
    __asm__ volatile(
        "lqc2 $vf16,0(%0)\n"
        "lqc2 $vf17,16(%0)\n"
        "lqc2 $vf18,32(%0)\n"
        "lqc2 $vf19,48(%0)\n"
        :
        : "r"(mtx)
        : "memory");
}

void Vu0Cur_StoreMtx(VuMtx mtx) {
    __asm__ volatile(
        "sqc2 $vf16,0(%0)\n"
        "sqc2 $vf17,16(%0)\n"
        "sqc2 $vf18,32(%0)\n"
        "sqc2 $vf19,48(%0)\n"
        :
        : "r"(mtx)
        : "memory");
}

void Vu0Cur_GetTrans(f32 *out) {
    __asm__ volatile(
        "sqc2 $vf19,0(%0)\n"
        :
        : "r"(out)
        : "memory");
}

void Vu0Cur_AxisZToEuler(f32 *angles) {
    VuVec dir;
    VuMtx mtx;

    Vu0Cur_StoreMtx(mtx);
    Mtx_MulVec4(dir, mtx, (f32 *)gVecAxisZ);
    Vec3_DirToEuler(angles, dir);
}

void Vu0Cur_SetTrans(f32 *pos) {
    __asm__ volatile(
        "lqc2 $vf19,0(%0)\n"
        :
        : "r"(pos)
        : "memory");
}

void Vu0Cur_Translate(f32 *move) {
    __asm__ volatile(
        "lqc2 $vf4,0(%0)\n"
        "vadd.xyz $vf19,$vf19,$vf4\n"
        :
        : "r"(move)
        : "memory");
}

void Vu0Cur_TranslateLocal(f32 *move) {
    __asm__ volatile(
        "lqc2 $vf4,0(%0)\n"
        "vmulax.xyzw $ACC,$vf16,$vf4x\n"
        "vmadday.xyzw $ACC,$vf17,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf18,$vf4z\n"
        "vmaddw.xyzw $vf19,$vf19,$vf4w\n"
        :
        : "r"(move)
        : "memory");
}

void Vu0Cur_MulMtxRev(VuMtx mtx) {
    __asm__ volatile(
        "lqc2 $vf4,0(%0)\n"
        "lqc2 $vf5,16(%0)\n"
        "lqc2 $vf6,32(%0)\n"
        "lqc2 $vf7,48(%0)\n"
        "vmulax.xyzw $ACC,$vf4,$vf16x\n"
        "vmadday.xyzw $ACC,$vf5,$vf16y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf16z\n"
        "vmaddw.xyzw $vf16,$vf7,$vf16w\n"
        "vmulax.xyzw $ACC,$vf4,$vf17x\n"
        "vmadday.xyzw $ACC,$vf5,$vf17y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf17z\n"
        "vmaddw.xyzw $vf17,$vf7,$vf17w\n"
        "vmulax.xyzw $ACC,$vf4,$vf18x\n"
        "vmadday.xyzw $ACC,$vf5,$vf18y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf18z\n"
        "vmaddw.xyzw $vf18,$vf7,$vf18w\n"
        "vmulax.xyzw $ACC,$vf4,$vf19x\n"
        "vmadday.xyzw $ACC,$vf5,$vf19y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf19z\n"
        "vmaddw.xyzw $vf19,$vf7,$vf19w\n"
        :
        : "r"(mtx)
        : "memory");
}

void Vu0Cur_MulMtx(VuMtx mtx) {
    __asm__ volatile(
        "lqc2 $vf4,0(%0)\n"
        "lqc2 $vf5,16(%0)\n"
        "lqc2 $vf6,32(%0)\n"
        "lqc2 $vf7,48(%0)\n"
        "vmove.xyzw $vf8,$vf16\n"
        "vmove.xyzw $vf9,$vf17\n"
        "vmove.xyzw $vf10,$vf18\n"
        "vmove.xyzw $vf11,$vf19\n"
        "vmulax.xyzw $ACC,$vf8,$vf4x\n"
        "vmadday.xyzw $ACC,$vf9,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf10,$vf4z\n"
        "vmaddw.xyzw $vf16,$vf11,$vf4w\n"
        "vmulax.xyzw $ACC,$vf8,$vf5x\n"
        "vmadday.xyzw $ACC,$vf9,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf10,$vf5z\n"
        "vmaddw.xyzw $vf17,$vf11,$vf5w\n"
        "vmulax.xyzw $ACC,$vf8,$vf6x\n"
        "vmadday.xyzw $ACC,$vf9,$vf6y\n"
        "vmaddaz.xyzw $ACC,$vf10,$vf6z\n"
        "vmaddw.xyzw $vf18,$vf11,$vf6w\n"
        "vmulax.xyzw $ACC,$vf8,$vf7x\n"
        "vmadday.xyzw $ACC,$vf9,$vf7y\n"
        "vmaddaz.xyzw $ACC,$vf10,$vf7z\n"
        "vmaddw.xyzw $vf19,$vf11,$vf7w\n"
        :
        : "r"(mtx)
        : "memory");
}

void Vu0Cur_Transpose(void) {
    __asm__ volatile(
        "qmfc2 $8,$vf16\n"
        "qmfc2 $9,$vf17\n"
        "qmfc2 $10,$vf18\n"
        "qmfc2 $11,$vf19\n"
        "pextlw $12,$9,$8\n"
        "pextuw $13,$9,$8\n"
        "pextlw $14,$11,$10\n"
        "pextuw $15,$11,$10\n"
        "pcpyld $8,$14,$12\n"
        "pcpyud $9,$12,$14\n"
        "pcpyld $10,$15,$13\n"
        "pcpyud $11,$13,$15\n"
        "qmtc2 $8,$vf16\n"
        "qmtc2 $9,$vf17\n"
        "qmtc2 $10,$vf18\n"
        "qmtc2 $11,$vf19\n"
        :
        :
        : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15");
}

void Vu0Cur_InverseRT(void) {
    __asm__ volatile(
        "qmfc2 $8,$vf16\n"
        "qmfc2 $9,$vf17\n"
        "qmfc2 $10,$vf18\n"
        "vmove.xyzw $vf4,$vf19\n"
        "vmove.xyz $vf4,$vf0\n"
        "qmfc2 $11,$vf4\n"
        "pextlw $12,$9,$8\n"
        "pextuw $13,$9,$8\n"
        "pextlw $14,$11,$10\n"
        "pextuw $15,$11,$10\n"
        "pcpyld $8,$14,$12\n"
        "pcpyud $9,$12,$14\n"
        "pcpyld $10,$15,$13\n"
        "qmtc2 $8,$vf6\n"
        "qmtc2 $9,$vf7\n"
        "qmtc2 $10,$vf8\n"
        "vmulax.xyz $ACC,$vf6,$vf19x\n"
        "vmadday.xyz $ACC,$vf7,$vf19y\n"
        "vmaddz.xyz $vf4,$vf8,$vf19z\n"
        "vsub.xyz $vf4,$vf0,$vf4\n"
        "qmtc2 $8,$vf16\n"
        "qmtc2 $9,$vf17\n"
        "qmtc2 $10,$vf18\n"
        "vmove.xyzw $vf19,$vf4\n"
        :
        :
        : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15");
}

void Vu0Cur_RotateZ(f32 angle) {
    __asm__ volatile(
        "move $6,$31\n"
        "jal Vu0_SinCos\n"
        "move $31,$6\n"
        "vsub.zw $vf8,$vf0,$vf0\n"
        "vaddy.x $vf8,$vf0,$vf12y\n"
        "vaddx.y $vf8,$vf0,$vf12x\n"
        "vsub.zw $vf9,$vf0,$vf0\n"
        "vsubx.x $vf9,$vf0,$vf12x\n"
        "vaddy.y $vf9,$vf0,$vf12y\n"
        "vmulax.xyzw $ACC,$vf8,$vf16x\n"
        "vmadday.xyzw $ACC,$vf9,$vf16y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf16z\n"
        "vmaddw.xyzw $vf16,$vf0,$vf16w\n"
        "vmulax.xyzw $ACC,$vf8,$vf17x\n"
        "vmadday.xyzw $ACC,$vf9,$vf17y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf17z\n"
        "vmaddw.xyzw $vf17,$vf0,$vf17w\n"
        "vmulax.xyzw $ACC,$vf8,$vf18x\n"
        "vmadday.xyzw $ACC,$vf9,$vf18y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf18z\n"
        "vmaddw.xyzw $vf18,$vf0,$vf18w\n"
        "vmulax.xyzw $ACC,$vf8,$vf19x\n"
        "vmadday.xyzw $ACC,$vf9,$vf19y\n"
        "vmaddaz.xyzw $ACC,$vf13,$vf19z\n"
        "vmaddw.xyzw $vf19,$vf0,$vf19w\n"
        :
        :
        : "$6", "memory");
}

void Vu0Cur_RotateX(f32 angle) {
    __asm__ volatile(
        "move $6,$31\n"
        "jal Vu0_SinCos\n"
        "move $31,$6\n"
        "vsub.xw $vf8,$vf0,$vf0\n"
        "vaddy.y $vf8,$vf0,$vf12y\n"
        "vaddx.z $vf8,$vf0,$vf12x\n"
        "vsub.xw $vf9,$vf0,$vf0\n"
        "vsubx.y $vf9,$vf0,$vf12x\n"
        "vaddy.z $vf9,$vf0,$vf12y\n"
        "vmulax.xyzw $ACC,$vf15,$vf16x\n"
        "vmadday.xyzw $ACC,$vf8,$vf16y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf16z\n"
        "vmaddw.xyzw $vf16,$vf0,$vf16w\n"
        "vmulax.xyzw $ACC,$vf15,$vf17x\n"
        "vmadday.xyzw $ACC,$vf8,$vf17y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf17z\n"
        "vmaddw.xyzw $vf17,$vf0,$vf17w\n"
        "vmulax.xyzw $ACC,$vf15,$vf18x\n"
        "vmadday.xyzw $ACC,$vf8,$vf18y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf18z\n"
        "vmaddw.xyzw $vf18,$vf0,$vf18w\n"
        "vmulax.xyzw $ACC,$vf15,$vf19x\n"
        "vmadday.xyzw $ACC,$vf8,$vf19y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf19z\n"
        "vmaddw.xyzw $vf19,$vf0,$vf19w\n"
        :
        :
        : "$6", "memory");
}

void Vu0Cur_RotateY(f32 angle) {
    __asm__ volatile(
        "move $6,$31\n"
        "jal Vu0_SinCos\n"
        "move $31,$6\n"
        "vsub.yw $vf8,$vf0,$vf0\n"
        "vaddy.x $vf8,$vf0,$vf12y\n"
        "vsubx.z $vf8,$vf0,$vf12x\n"
        "vsub.yw $vf9,$vf0,$vf0\n"
        "vaddx.x $vf9,$vf0,$vf12x\n"
        "vaddy.z $vf9,$vf0,$vf12y\n"
        "vmulax.xyzw $ACC,$vf8,$vf16x\n"
        "vmadday.xyzw $ACC,$vf14,$vf16y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf16z\n"
        "vmaddw.xyzw $vf16,$vf0,$vf16w\n"
        "vmulax.xyzw $ACC,$vf8,$vf17x\n"
        "vmadday.xyzw $ACC,$vf14,$vf17y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf17z\n"
        "vmaddw.xyzw $vf17,$vf0,$vf17w\n"
        "vmulax.xyzw $ACC,$vf8,$vf18x\n"
        "vmadday.xyzw $ACC,$vf14,$vf18y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf18z\n"
        "vmaddw.xyzw $vf18,$vf0,$vf18w\n"
        "vmulax.xyzw $ACC,$vf8,$vf19x\n"
        "vmadday.xyzw $ACC,$vf14,$vf19y\n"
        "vmaddaz.xyzw $ACC,$vf9,$vf19z\n"
        "vmaddw.xyzw $vf19,$vf0,$vf19w\n"
        :
        :
        : "$6", "memory");
}

void Vu0Cur_RotateZXY(f32 *angles) {
    Vu0Cur_RotateZ(angles[2]);
    Vu0Cur_RotateX(angles[0]);
    Vu0Cur_RotateY(angles[1]);
}

void Vu0Cur_RotateXYZ(f32 *angles) {
    Vu0Cur_RotateX(angles[0]);
    Vu0Cur_RotateY(angles[1]);
    Vu0Cur_RotateZ(angles[2]);
}

void Vu0Cur_ScaleDiag(f32 *scale) {
    __asm__ volatile(
        "lqc2 $vf4,0(%0)\n"
        "vmulx.x $vf16,$vf16,$vf4x\n"
        "vmuly.y $vf17,$vf17,$vf4y\n"
        "vmulz.z $vf18,$vf18,$vf4z\n"
        :
        : "r"(scale)
        : "memory");
}

void Vu0Cur_ScaleDiagUniform(f32 scale) {
    __asm__ volatile(
        "mfc1 $8,%0\n"
        "qmtc2 $8,$vf4\n"
        "vmulx.x $vf16,$vf16,$vf4x\n"
        "vmulx.y $vf17,$vf17,$vf4x\n"
        "vmulx.z $vf18,$vf18,$vf4x\n"
        :
        : "f"(scale)
        : "$8");
}

void Vu0Second_MulVec4(f32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vmulax.xyzw $ACC,$vf20,$vf4x\n"
        "vmadday.xyzw $ACC,$vf21,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf22,$vf4z\n"
        "vmaddw.xyzw $vf4,$vf23,$vf4w\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Vu0Cur_MulVec4(f32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vmulax.xyzw $ACC,$vf16,$vf4x\n"
        "vmadday.xyzw $ACC,$vf17,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf18,$vf4z\n"
        "vmaddw.xyzw $vf4,$vf19,$vf4w\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Vu0Cur_RotEulerMulVec4(f32 *out, f32 *angles, f32 *in) {
    Vu0Cur_LoadIdentity();
    Vu0Cur_RotateZXY(angles);
    Vu0Cur_MulVec4(out, in);
}

/* The four below give 1 when every point lies on the drawing area (0 to 4096); coordinates get 4 bits of fraction. */
s32 Vu0Cur_ProjectPoint(s32 *out, f32 *in, s32 unused) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf4,0(%2)\n"
        "vmulax.xyzw $ACC,$vf16,$vf4x\n"
        "vmadday.xyzw $ACC,$vf17,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf18,$vf4z\n"
        "vmaddw.xyzw $vf5,$vf19,$vf4w\n"
        "vdiv $Q,$vf0w,$vf5w\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "vwaitq\n"
        "vmulq.xyz $vf5,$vf5,$Q\n"
        "vnop\n"
        "vnop\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf5,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf5\n"
        "vftoi4.xy $vf6,$vf5\n"
        "vftoi0.zw $vf6,$vf5\n"
        "sqc2 $vf6,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags)
        : "r"(out), "r"(in)
        : "$8", "memory");
    return flags == 0;
}

s32 Vu0Cur_ProjectPoints(s32 *out, VuVec *in, s32 num, s32 unused) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf4,0(%2)\n"
        "2:\n"
        "vmulax.xyzw $ACC,$vf16,$vf4x\n"
        "vmadday.xyzw $ACC,$vf17,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf18,$vf4z\n"
        "vmaddw.xyzw $vf5,$vf19,$vf4w\n"
        "vdiv $Q,$vf0w,$vf5w\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "addi %2,%2,16\n"
        "lqc2 $vf4,0(%2)\n"
        "vwaitq\n"
        "vmulq.xyz $vf5,$vf5,$Q\n"
        "vnop\n"
        "vnop\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf5,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf5\n"
        "vftoi4.xy $vf6,$vf5\n"
        "vftoi0.zw $vf6,$vf5\n"
        "sqc2 $vf6,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        "bne $0,%0,1f\n"
        "nop\n"
        "addi %3,%3,-1\n"
        "bne $0,%3,2b\n"
        "addi %1,%1,16\n"
        "1:\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags), "+r"(out), "+r"(in), "+r"(num)
        :
        : "$8", "memory");
    return flags == 0;
}

s32 Vu0Cur_ProjectPointStq(s32 *out, f32 *outSt, f32 *in, f32 *st) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf4,0(%3)\n"
        "lqc2 $vf3,0(%4)\n"
        "vmulax.xyzw $ACC,$vf16,$vf4x\n"
        "vmadday.xyzw $ACC,$vf17,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf18,$vf4z\n"
        "vmaddw.xyzw $vf5,$vf19,$vf4w\n"
        "vdiv $Q,$vf0w,$vf5w\n"
        "vmove.z $vf3,$vf13\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "vwaitq\n"
        "vmulq.xyz $vf5,$vf5,$Q\n"
        "vmulq.xyz $vf3,$vf3,$Q\n"
        "vnop\n"
        "vnop\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf5,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf5\n"
        "vftoi4.xy $vf6,$vf5\n"
        "vftoi0.zw $vf6,$vf5\n"
        "sqc2 $vf3,0(%2)\n"
        "sqc2 $vf6,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags)
        : "r"(out), "r"(outSt), "r"(in), "r"(st)
        : "$8", "memory");
    return flags == 0;
}

s32 Vu0Cur_ProjectPointsStq(s32 *out, VuVec *outSt, VuVec *in, VuVec *st, s32 num) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf4,0(%3)\n"
        "lqc2 $vf3,0(%4)\n"
        "2:\n"
        "vmulax.xyzw $ACC,$vf16,$vf4x\n"
        "vmadday.xyzw $ACC,$vf17,$vf4y\n"
        "vmaddaz.xyzw $ACC,$vf18,$vf4z\n"
        "vmaddw.xyzw $vf5,$vf19,$vf4w\n"
        "vdiv $Q,$vf0w,$vf5w\n"
        "vmove.z $vf3,$vf13\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "addi %3,%3,16\n"
        "lqc2 $vf4,0(%3)\n"
        "vwaitq\n"
        "vmulq.xyz $vf5,$vf5,$Q\n"
        "vmulq.xyz $vf2,$vf3,$Q\n"
        "addi %4,%4,16\n"
        "lqc2 $vf3,0(%4)\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf5,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf5\n"
        "vftoi4.xy $vf6,$vf5\n"
        "vftoi0.zw $vf6,$vf5\n"
        "sqc2 $vf2,0(%2)\n"
        "sqc2 $vf6,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        "bne $0,%0,1f\n"
        "addi %1,%1,16\n"
        "addi %5,%5,-1\n"
        "bne $0,%5,2b\n"
        "addi %2,%2,16\n"
        "1:\n"
        ".align 2\n"
        ".set reorder\n"
        : "=&r"(flags)
        : "r"(out), "r"(outSt), "r"(in), "r"(st), "r"(num)
        : "$8", "memory");
    return flags == 0;
}

void Vu0_Stub(void) {
}

void ClipVtx_Set(ClipVtx *vtx, f32 *pos, f32 *st, f32 *color) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "lq $9,0(%2)\n"
        "lq $10,0(%3)\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        :
        : "r"(vtx), "r"(pos), "r"(st), "r"(color)
        : "$8", "$9", "$10", "memory");
}

void ClipVtx_Copy(ClipVtx *out, ClipVtx *in) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "lq $9,16(%1)\n"
        "lq $10,32(%1)\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$8", "$9", "$10", "memory");
}

void ClipVtx_SetArray(ClipVtx *vtx, VuVec *pos, VuVec *st, VuVec *color, s32 num) {
    __asm__ volatile(
        ".set noreorder\n"
        "beq $0,%4,1f\n"
        "nop\n"
        "2:\n"
        "lq $8,0(%1)\n"
        "lq $9,0(%2)\n"
        "lq $10,0(%3)\n"
        "addi %1,%1,16\n"
        "addi %2,%2,16\n"
        "addi %3,%3,16\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        "addi %4,%4,-1\n"
        "bne $0,%4,2b\n"
        "addi %0,%0,48\n"
        "1:\n"
        ".align 2\n"
        ".set reorder\n"
        : "+r"(vtx), "+r"(pos), "+r"(st), "+r"(color), "+r"(num)
        :
        : "$8", "$9", "$10", "memory");
}

void ClipVtx_CopyArray(ClipVtx *out, ClipVtx *in, s32 num) {
    __asm__ volatile(
        ".set noreorder\n"
        "beq $0,%2,1f\n"
        "nop\n"
        "2:\n"
        "lq $8,0(%1)\n"
        "lq $9,16(%1)\n"
        "lq $10,32(%1)\n"
        "addi %1,%1,48\n"
        "sq $8,0(%0)\n"
        "sq $9,16(%0)\n"
        "sq $10,32(%0)\n"
        "addi %2,%2,-1\n"
        "bne $0,%2,2b\n"
        "addi %0,%0,48\n"
        "1:\n"
        ".align 2\n"
        ".set reorder\n"
        : "+r"(out), "+r"(in), "+r"(num)
        :
        : "$8", "$9", "$10", "memory");
}

/* Cuts off what lies behind a plane; gives the new number of corners. */
s32 ClipPoly_ClipPlane(s32 unused, ClipVtx *poly, f32 *normal, s32 num) {
    ClipVtx out[9];
    VuVec dist[9];
    s32 isOutside[9];
    ClipVtx *dst;
    ClipVtx *cur;
    ClipVtx *other;
    s32 numOutside;
    s32 flag;
    u32 count;
    f32 rate;
    s32 next;
    s32 i;

    if (num == 0) {
        return 0;
    }
    ClipPlane_DistArray(dist, poly, normal, num);
    numOutside = 0;
    for (i = 0; i < num; i++) {
        flag = dist[i][0] < 0.0f;
        isOutside[i] = flag;
        numOutside += flag;
    }
    if (numOutside == 0) {
        return num;
    }
    if (num == numOutside) {
        return 0;
    }
    dst = out;
    for (i = 0, next = 1; i < num; i++, next++) {
        if (next >= num) {
            next = 0;
        }
        cur = &poly[i];
        other = &poly[next];
        if (!isOutside[i]) {
            ClipVtx_Copy(dst++, cur);
            if (isOutside[next]) {
                rate = ClipPlane_EdgeParam(normal, cur, other, dist[i][0]);
                ClipVtx_Lerp(dst, other, cur, rate);
                dst++;
            }
        } else if (!isOutside[next]) {
            rate = ClipPlane_EdgeParam(normal, cur, other, dist[i][0]);
            ClipVtx_Lerp(dst, other, cur, rate);
            dst++;
        }
    }
    count = ((u32)dst - (u32)out) / sizeof(ClipVtx);
    ClipVtx_CopyArray(poly, out, count);
    return count;
}

void ClipVtx_Lerp(ClipVtx *out, ClipVtx *a, ClipVtx *b, f32 rate) {
    __asm__ volatile(
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf2\n"
        "vsubx.w $vf3,$vf0,$vf2x\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "lqc2 $vf6,16(%1)\n"
        "lqc2 $vf7,16(%2)\n"
        "lqc2 $vf8,32(%1)\n"
        "lqc2 $vf9,32(%2)\n"
        "vmulax.xyzw $ACC,$vf4,$vf2x\n"
        "vmaddw.xyzw $vf10,$vf5,$vf3w\n"
        "vmulax.xyzw $ACC,$vf6,$vf2x\n"
        "vmaddw.xyzw $vf11,$vf7,$vf3w\n"
        "vmulax.xyzw $ACC,$vf8,$vf2x\n"
        "vmaddw.xyzw $vf12,$vf9,$vf3w\n"
        "sqc2 $vf10,0(%0)\n"
        "sqc2 $vf11,16(%0)\n"
        "sqc2 $vf12,32(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "f"(rate)
        : "$8", "memory");
}

f32 ClipPlane_EdgeParam(f32 *normal, ClipVtx *a, ClipVtx *b, f32 dist) {
    f32 rate;

    __asm__ volatile(
        "lqc2 $vf6,0(%3)\n"
        "lqc2 $vf5,0(%2)\n"
        "lqc2 $vf4,0(%1)\n"
        "vsub.xyz $vf5,$vf5,$vf6\n"
        "vmul.xyz $vf5,$vf4,$vf5\n"
        "vadday.x $ACC,$vf5,$vf5y\n"
        "vmaddz.x $vf5,$vf15,$vf5z\n"
        ".set noreorder\n"
        "qmfc2 $8,$vf5\n"
        "mtc1 $8,%0\n"
        ".align 2\n"
        ".set reorder\n"
        "div.s %0,%4,%0\n"
        : "=f"(rate)
        : "r"(normal), "r"(a), "r"(b), "f"(dist)
        : "$8", "memory");
    return rate;
}

void ClipPlane_DistArray(VuVec *dist, ClipVtx *vtx, f32 *normal, s32 num) {
    __asm__ volatile(
        ".set noreorder\n"
        "beq $0,%2,1f\n"
        "nop\n"
        "lqc2 $vf4,0(%3)\n"
        "lqc2 $vf5,0(%1)\n"
        "2:\n"
        "vmul.xyz $vf5,$vf4,$vf5\n"
        "vadday.x $ACC,$vf5,$vf5y\n"
        "vmaddaz.x $ACC,$vf15,$vf5z\n"
        "vmaddw.x $vf6,$vf15,$vf4w\n"
        "addi %1,%1,48\n"
        "lqc2 $vf5,0(%1)\n"
        "sqc2 $vf6,0(%0)\n"
        "addi %2,%2,-1\n"
        "bne $0,%2,2b\n"
        "addi %0,%0,16\n"
        "1:\n"
        ".align 2\n"
        ".set reorder\n"
        : "+r"(dist), "+r"(vtx), "+r"(num)
        : "r"(normal)
        : "memory");
}

void ClipPoly_ProjectMtx(IVec4 *out, VuVec *outSt, VuMtx mtx, ClipVtx *vtx, s32 num) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf3,16(%2)\n"
        "lqc2 $vf4,0(%4)\n"
        "lqc2 $vf5,16(%4)\n"
        "lqc2 $vf6,32(%4)\n"
        "lqc2 $vf7,48(%4)\n"
        "1:\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf9,$vf7,$vf8w\n"
        "vdiv $Q,$vf0w,$vf9w\n"
        "vmove.z $vf3,$vf13\n"
        "addi %2,%2,48\n"
        "lqc2 $vf8,0(%2)\n"
        "vwaitq\n"
        "vmulq.xyz $vf9,$vf9,$Q\n"
        "vmulq.xyz $vf2,$vf3,$Q\n"
        "lqc2 $vf3,16(%2)\n"
        "vftoi4.xy $vf10,$vf9\n"
        "vftoi0.zw $vf10,$vf9\n"
        "sqc2 $vf2,0(%1)\n"
        "sqc2 $vf10,0(%0)\n"
        "addi %3,%3,-1\n"
        "addi %0,%0,16\n"
        "bne $0,%3,1b\n"
        "addi %1,%1,16\n"
        ".align 2\n"
        ".set reorder\n"
        : "+r"(out), "+r"(outSt), "+r"(vtx), "+r"(num)
        : "r"(mtx)
        : "memory");
}

void ClipPoly_ProjectCur(IVec4 *out, VuVec *outSt, ClipVtx *vtx, s32 num) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf3,16(%2)\n"
        "1:\n"
        "vmulax.xyzw $ACC,$vf16,$vf8x\n"
        "vmadday.xyzw $ACC,$vf17,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf18,$vf8z\n"
        "vmaddw.xyzw $vf9,$vf19,$vf8w\n"
        "vdiv $Q,$vf0w,$vf9w\n"
        "vmove.z $vf3,$vf13\n"
        "addi %2,%2,48\n"
        "lqc2 $vf8,0(%2)\n"
        "vwaitq\n"
        "vmulq.xyz $vf9,$vf9,$Q\n"
        "vmulq.xyz $vf2,$vf3,$Q\n"
        "lqc2 $vf3,16(%2)\n"
        "vftoi4.xy $vf10,$vf9\n"
        "vftoi0.zw $vf10,$vf9\n"
        "sqc2 $vf2,0(%1)\n"
        "sqc2 $vf10,0(%0)\n"
        "addi %3,%3,-1\n"
        "addi %0,%0,16\n"
        "bne $0,%3,1b\n"
        "addi %1,%1,16\n"
        ".align 2\n"
        ".set reorder\n"
        : "+r"(out), "+r"(outSt), "+r"(vtx), "+r"(num)
        :
        : "memory");
}

void Vec4_SetZeroW1(f32 *out) {
    __asm__ volatile(
        "sqc2 $vf0,0(%0)\n"
        :
        : "r"(out)
        : "memory");
}

void Vec4_SetZero(f32 *out) {
    __asm__ volatile(
        "sq $0,0(%0)\n"
        :
        : "r"(out)
        : "memory");
}

void Vec4_Set(f32 *out, f32 x, f32 y, f32 z, f32 w) {
    out[0] = x;
    out[1] = y;
    out[2] = z;
    out[3] = w;
}

void Vec3_Set(f32 *out, f32 x, f32 y, f32 z) {
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

void Vec3_Normalize(f32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vmul.xyz $vf5,$vf4,$vf4\n"
        "vadday.x $ACC,$vf5,$vf5y\n"
        "vmaddz.x $vf5,$vf15,$vf5z\n"
        "vrsqrt $Q,$vf0w,$vf5x\n"
        "vwaitq\n"
        "vmulq.xyz $vf4,$vf4,$Q\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Vec4_Swap(f32 *a, f32 *b) {
    __asm__ volatile(
        "lq $8,0(%0)\n"
        "lq $9,0(%1)\n"
        "sq $8,0(%1)\n"
        "sq $9,0(%0)\n"
        :
        : "r"(a), "r"(b)
        : "$8", "$9", "memory");
}

void Vec4_Add(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vadd.xyzw $vf4,$vf4,$vf5\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Vec3_Add(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vadd.xyz $vf4,$vf4,$vf5\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Vec4_Sub(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vsub.xyzw $vf4,$vf4,$vf5\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Vec3_Sub(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vsub.xyz $vf4,$vf4,$vf5\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Vec4_Mul(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vmul.xyzw $vf4,$vf4,$vf5\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Vec3_Mul(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vmul.xyz $vf4,$vf4,$vf5\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Vec4_Scale(f32 *out, f32 *in, f32 value) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf5\n"
        "vmulx.xyzw $vf4,$vf4,$vf5x\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in), "f"(value)
        : "$8", "memory");
}

void Vec3_Scale(f32 *out, f32 *in, f32 value) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf5\n"
        "vmulx.xyz $vf4,$vf4,$vf5x\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in), "f"(value)
        : "$8", "memory");
}

void Vec4_Div(f32 *out, f32 *in, f32 value) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf5\n"
        "vdiv $Q,$vf0w,$vf5x\n"
        "vwaitq\n"
        "vmulq.xyzw $vf4,$vf4,$Q\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in), "f"(value)
        : "$8", "memory");
}

void Vec3_Div(f32 *out, f32 *in, f32 value) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf5\n"
        "vdiv $Q,$vf0w,$vf5x\n"
        "vwaitq\n"
        "vmulq.xyz $vf4,$vf4,$Q\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in), "f"(value)
        : "$8", "memory");
}

void Vec4_Copy(f32 *out, f32 *in) {
    __asm__ volatile(
        "lq $8,0(%1)\n"
        "sq $8,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "$8", "memory");
}

void Vec3_Copy(f32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%0)\n"
        "vmove.xyz $vf5,$vf4\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Mtx_MulVec4(f32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,16(%1)\n"
        "lqc2 $vf6,32(%1)\n"
        "lqc2 $vf7,48(%1)\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf8,$vf7,$vf8w\n"
        "sqc2 $vf8,0(%0)\n"
        :
        : "r"(out), "r"(mtx), "r"(in)
        : "memory");
}

void Vec4_RotateEuler(f32 *out, f32 *angles, f32 *in) {
    VuMtx mtx;

    Mtx_RotateZXY(mtx, (f32(*)[4])gMtxIdentity, angles);
    Mtx_MulVec4(out, mtx, in);
}

f32 Vec3_Dot(f32 *a, f32 *b) {
    f32 result;

    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vmul.xyz $vf5,$vf4,$vf5\n"
        "vadday.x $ACC,$vf5,$vf5y\n"
        "vmaddz.x $vf5,$vf15,$vf5z\n"
        "qmfc2 $8,$vf5\n"
        "mtc1 $8,%0\n"
        : "=f"(result)
        : "r"(a), "r"(b)
        : "$8", "memory");
    return result;
}

void Vec3_Cross(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vopmula.xyz $ACC,$vf4,$vf5\n"
        "vopmsub.xyz $vf5,$vf5,$vf4\n"
        "vsub.w $vf5,$vf5,$vf5\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Vec4_ToFixed12(s32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vftoi12.xyzw $vf5,$vf4\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Vec4_ToFixed4(s32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vftoi4.xyzw $vf5,$vf4\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Vec4_ToInt(s32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vftoi0.xyzw $vf5,$vf4\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Vec4_ToFixed4XY(s32 *out, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vftoi4.xy $vf5,$vf4\n"
        "vftoi0.z $vf5,$vf4\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(in)
        : "memory");
}

void Vec4_Clamp(f32 *out, f32 *in, f32 min, f32 max) {
    __asm__ volatile(
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf5\n"
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf6\n"
        "lqc2 $vf4,0(%1)\n"
        "vmaxx.xyzw $vf4,$vf4,$vf5x\n"
        "vminix.xyzw $vf4,$vf4,$vf6x\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in), "f"(min), "f"(max)
        : "$8", "memory");
}

void Vec3_Clamp(f32 *out, f32 *in, f32 min, f32 max) {
    __asm__ volatile(
        "mfc1 $8,%2\n"
        "qmtc2 $8,$vf5\n"
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf6\n"
        "lqc2 $vf4,0(%1)\n"
        "vmaxx.xyz $vf4,$vf4,$vf5x\n"
        "vminix.xyz $vf4,$vf4,$vf6x\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(in), "f"(min), "f"(max)
        : "$8", "memory");
}

void Vec4_Lerp(f32 *out, f32 *a, f32 *b, f32 rate) {
    __asm__ volatile(
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf6\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vsubx.w $vf7,$vf0,$vf6x\n"
        "vmulax.xyzw $ACC,$vf4,$vf6x\n"
        "vmaddw.xyzw $vf6,$vf5,$vf7w\n"
        "sqc2 $vf6,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "f"(rate)
        : "$8", "memory");
}

void Vec3_Lerp(f32 *out, f32 *a, f32 *b, f32 rate) {
    __asm__ volatile(
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf6\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vsubx.w $vf7,$vf0,$vf6x\n"
        "vmulax.xyz $ACC,$vf4,$vf6x\n"
        "vmaddw.xyz $vf6,$vf5,$vf7w\n"
        "sqc2 $vf6,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "f"(rate)
        : "$8", "memory");
}

f32 Vec3_Length(f32 *v) {
    f32 result;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf4,0(%1)\n"
        "vmul.xyz $vf4,$vf4,$vf4\n"
        "vadday.x $ACC,$vf4,$vf4y\n"
        "vmaddz.x $vf4,$vf15,$vf4z\n"
        "vsqrt $Q,$vf4x\n"
        "vwaitq\n"
        "cfc2 $8,$vi22\n"
        "mtc1 $8,%0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=f"(result)
        : "r"(v)
        : "$8", "memory");
    return result;
}

f32 Vec3_LengthSq(f32 *v) {
    f32 result;

    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "vmul.xyz $vf4,$vf4,$vf4\n"
        "vadday.x $ACC,$vf4,$vf4y\n"
        "vmaddz.x $vf4,$vf15,$vf4z\n"
        "qmfc2 $8,$vf4\n"
        "mtc1 $8,%0\n"
        : "=f"(result)
        : "r"(v)
        : "$8", "memory");
    return result;
}

f32 Vec3_Dist(f32 *a, f32 *b) {
    f32 result;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vsub.xyzw $vf4,$vf4,$vf5\n"
        "vmul.xyz $vf4,$vf4,$vf4\n"
        "vadday.x $ACC,$vf4,$vf4y\n"
        "vmaddz.x $vf4,$vf15,$vf4z\n"
        "vsqrt $Q,$vf4x\n"
        "vwaitq\n"
        "cfc2 $8,$vi22\n"
        "mtc1 $8,%0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=f"(result)
        : "r"(a), "r"(b)
        : "$8", "memory");
    return result;
}

f32 Vec4_DistSq(f32 *a, f32 *b) {
    f32 result;

    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vsub.xyzw $vf4,$vf4,$vf5\n"
        "vmul.xyz $vf4,$vf4,$vf4\n"
        "vadday.x $ACC,$vf4,$vf4y\n"
        "vmaddz.x $vf4,$vf15,$vf4z\n"
        "qmfc2 $8,$vf4\n"
        "mtc1 $8,%0\n"
        : "=f"(result)
        : "r"(a), "r"(b)
        : "$8", "memory");
    return result;
}

/* The angles that turn the z axis into a direction. */
void Vec3_DirToEuler(f32 *angles, f32 *dir) {
    VuVec flat;

    angles[1] = atan2f(dir[0], dir[2]);
    Vec3_Set(flat, dir[0], 0.0f, dir[2]);
    angles[0] = -atan2f(dir[1], Vec3_Length(flat));
    angles[2] = 0.0f;
}

void Vec3_DiffToEuler(f32 *angles, f32 *a, f32 *b) {
    VuVec dir;

    Vec3_Sub(dir, a, b);
    Vec3_DirToEuler(angles, dir);
}

s32 Mtx_ProjectPoint(s32 *out, VuMtx mtx, f32 *in) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf8,0(%3)\n"
        "lqc2 $vf4,0(%2)\n"
        "lqc2 $vf5,16(%2)\n"
        "lqc2 $vf6,32(%2)\n"
        "lqc2 $vf7,48(%2)\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf9,$vf7,$vf8w\n"
        "vdiv $Q,$vf0w,$vf9w\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "vwaitq\n"
        "vmulq.xyz $vf9,$vf9,$Q\n"
        "vnop\n"
        "vnop\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf9,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf9\n"
        "vftoi4.xy $vf10,$vf9\n"
        "vftoi0.zw $vf10,$vf9\n"
        "sqc2 $vf10,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags)
        : "r"(out), "r"(mtx), "r"(in)
        : "$8", "memory");
    return flags == 0;
}

s32 Mtx_ProjectPoints(s32 *out, VuMtx mtx, VuVec *in, s32 num, s32 unused) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf4,0(%4)\n"
        "lqc2 $vf5,16(%4)\n"
        "lqc2 $vf6,32(%4)\n"
        "lqc2 $vf7,48(%4)\n"
        "2:\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf9,$vf7,$vf8w\n"
        "vdiv $Q,$vf0w,$vf9w\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "addi %2,%2,16\n"
        "lqc2 $vf8,0(%2)\n"
        "vwaitq\n"
        "vmulq.xyz $vf9,$vf9,$Q\n"
        "vnop\n"
        "vnop\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf9,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf9\n"
        "vftoi4.xy $vf10,$vf9\n"
        "vftoi0.zw $vf10,$vf9\n"
        "sqc2 $vf10,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        "bne $0,%0,1f\n"
        "addi %3,%3,-1\n"
        "bne $0,%3,2b\n"
        "addi %1,%1,16\n"
        "1:\n"
        ".align 2\n"
        ".set reorder\n"
        : "=&r"(flags)
        : "r"(out), "r"(in), "r"(num), "r"(mtx)
        : "$8", "memory");
    return flags == 0;
}

s32 Mtx_ProjectPointStq(s32 *out, f32 *outSt, VuMtx mtx, f32 *in, f32 *st) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf8,0(%4)\n"
        "lqc2 $vf3,0(%5)\n"
        "lqc2 $vf4,0(%3)\n"
        "lqc2 $vf5,16(%3)\n"
        "lqc2 $vf6,32(%3)\n"
        "lqc2 $vf7,48(%3)\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf9,$vf7,$vf8w\n"
        "vdiv $Q,$vf0w,$vf9w\n"
        "vmove.z $vf3,$vf13\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "vwaitq\n"
        "vmulq.xyz $vf9,$vf9,$Q\n"
        "vmulq.xyz $vf3,$vf3,$Q\n"
        "vnop\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf9,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf9\n"
        "vftoi4.xy $vf10,$vf9\n"
        "vftoi0.zw $vf10,$vf9\n"
        "sqc2 $vf3,0(%2)\n"
        "sqc2 $vf10,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags)
        : "r"(out), "r"(outSt), "r"(mtx), "r"(in), "r"(st)
        : "$8", "memory");
    return flags == 0;
}

s32 Mtx_ProjectPointsStq(s32 *out, VuVec *outSt, VuMtx mtx, VuVec *in, VuVec *st, s32 num) {
    u8 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf8,0(%3)\n"
        "lqc2 $vf3,0(%5)\n"
        "lqc2 $vf4,0(%6)\n"
        "lqc2 $vf5,16(%6)\n"
        "lqc2 $vf6,32(%6)\n"
        "lqc2 $vf7,48(%6)\n"
        "2:\n"
        "vmulax.xyzw $ACC,$vf4,$vf8x\n"
        "vmadday.xyzw $ACC,$vf5,$vf8y\n"
        "vmaddaz.xyzw $ACC,$vf6,$vf8z\n"
        "vmaddw.xyzw $vf9,$vf7,$vf8w\n"
        "vdiv $Q,$vf0w,$vf9w\n"
        "vmove.z $vf3,$vf13\n"
        "vsub.xyzw $vf11,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf12\n"
        "addi %3,%3,16\n"
        "addi %5,%5,16\n"
        "lqc2 $vf8,0(%3)\n"
        "vwaitq\n"
        "vmulq.xyz $vf9,$vf9,$Q\n"
        "vmulq.xyz $vf2,$vf3,$Q\n"
        "lqc2 $vf3,0(%5)\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf9,$vf11\n"
        "vsub.xy $vf0,$vf12,$vf9\n"
        "vftoi4.xy $vf10,$vf9\n"
        "vftoi0.zw $vf10,$vf9\n"
        "sqc2 $vf2,0(%2)\n"
        "sqc2 $vf10,0(%1)\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        "bne $0,%0,1f\n"
        "addi %1,%1,16\n"
        "addi %4,%4,-1\n"
        "bne $0,%4,2b\n"
        "addi %2,%2,16\n"
        "1:\n"
        ".align 2\n"
        ".set reorder\n"
        : "=&r"(flags)
        : "r"(out), "r"(outSt), "r"(in), "r"(num), "r"(st), "r"(mtx)
        : "$8", "memory");
    return flags == 0;
}

s32 IVec4_InGsRange(s32 *a) {
    s32 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf7,0(%1)\n"
        "vsub.xyzw $vf4,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf5\n"
        "vitof4.xy $vf7,$vf7\n"
        "vitof0.zw $vf7,$vf7\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf7,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf7\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags)
        : "r"(a)
        : "$8", "memory");
    return flags == 0;
}

s32 IVec4_InGsRange3(s32 *a, s32 *b, s32 *c) {
    s32 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf7,0(%1)\n"
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf9,0(%3)\n"
        "vsub.xyzw $vf4,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf5\n"
        "vitof4.xy $vf7,$vf7\n"
        "vitof0.zw $vf7,$vf7\n"
        "vitof4.xy $vf8,$vf8\n"
        "vitof0.zw $vf8,$vf8\n"
        "vitof4.xy $vf9,$vf9\n"
        "vitof0.zw $vf9,$vf9\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf7,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf7\n"
        "vsub.xyw $vf0,$vf8,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf8\n"
        "vsub.xyw $vf0,$vf9,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf9\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags)
        : "r"(a), "r"(b), "r"(c)
        : "$8", "memory");
    return flags == 0;
}

/* The original tests the third point twice and never the fourth. */
s32 IVec4_InGsRange4(s32 *a, s32 *b, s32 *c, s32 *d) {
    s32 flags;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf7,0(%1)\n"
        "lqc2 $vf8,0(%2)\n"
        "lqc2 $vf9,0(%3)\n"
        "lqc2 $vf10,0(%3)\n"
        "vsub.xyzw $vf4,$vf0,$vf0\n"
        "lui $8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "ori $8,$8,0x4580\n"
        "dsll $8,$8,0x10\n"
        "qmtc2 $8,$vf5\n"
        "vitof4.xy $vf7,$vf7\n"
        "vitof0.zw $vf7,$vf7\n"
        "vitof4.xy $vf8,$vf8\n"
        "vitof0.zw $vf8,$vf8\n"
        "vitof4.xy $vf9,$vf9\n"
        "vitof0.zw $vf9,$vf9\n"
        "vitof4.xy $vf10,$vf10\n"
        "vitof0.zw $vf10,$vf10\n"
        "ctc2 $0,$vi16\n"
        "vsub.xyw $vf0,$vf7,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf7\n"
        "vsub.xyw $vf0,$vf8,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf8\n"
        "vsub.xyw $vf0,$vf9,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf9\n"
        "vsub.xyw $vf0,$vf10,$vf4\n"
        "vsub.xy $vf0,$vf5,$vf10\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "cfc2 %0,$vi16\n"
        "andi %0,%0,0xc0\n"
        ".align 2\n"
        ".set reorder\n"
        : "=r"(flags)
        : "r"(a), "r"(b), "r"(c)
        : "$8", "memory");
    return flags == 0;
}

void Vec3_AddSub(f32 *out, f32 *a, f32 *b, f32 *c) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "lqc2 $vf6,0(%3)\n"
        "vadda.xyz $ACC,$vf4,$vf5\n"
        "vmsubw.xyz $vf4,$vf6,$vf0w\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "r"(c)
        : "memory");
}

void Vec3_SubAdd(f32 *out, f32 *a, f32 *b, f32 *c) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "lqc2 $vf6,0(%3)\n"
        "vsuba.xyz $ACC,$vf4,$vf5\n"
        "vmaddw.xyz $vf4,$vf6,$vf0w\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "r"(c)
        : "memory");
}

void Vec3_ScaleAdd(f32 *out, f32 *a, f32 scale, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf6\n"
        "lqc2 $vf5,0(%2)\n"
        "vmulax.xyz $ACC,$vf4,$vf6x\n"
        "vmaddw.xyz $vf5,$vf5,$vf0w\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "f"(scale)
        : "$8", "memory");
}

void Vec3_ScaleSub(f32 *out, f32 *a, f32 scale, f32 *b) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf6\n"
        "lqc2 $vf5,0(%2)\n"
        "vmulax.xyz $ACC,$vf4,$vf6x\n"
        "vmsubw.xyz $vf5,$vf5,$vf0w\n"
        "sqc2 $vf5,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "f"(scale)
        : "$8", "memory");
}

void Vec3_Add4(f32 *out, f32 *a, f32 *b, f32 *c, f32 *d) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "lqc2 $vf6,0(%3)\n"
        "lqc2 $vf7,0(%4)\n"
        "vadda.xyz $ACC,$vf4,$vf5\n"
        "vmaddaw.xyz $ACC,$vf6,$vf0w\n"
        "vmaddw.xyz $vf4,$vf7,$vf0w\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "r"(c), "r"(d)
        : "memory");
}

void Vec4_AddClamp(f32 *out, f32 *a, f32 *b, f32 min, f32 max) {
    __asm__ volatile(
        "lqc2 $vf4,0(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "mfc1 $8,%3\n"
        "qmtc2 $8,$vf6\n"
        "mfc1 $8,%4\n"
        "qmtc2 $8,$vf7\n"
        "vadd.xyzw $vf4,$vf4,$vf5\n"
        "vmaxx.xyzw $vf4,$vf4,$vf6x\n"
        "vminix.xyzw $vf4,$vf4,$vf7x\n"
        "sqc2 $vf4,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b), "f"(min), "f"(max)
        : "$8", "memory");
}
