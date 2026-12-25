#include "common.h"
#include "sys/mtx_stack.h"

/*
 * A current matrix, kept in vf28 to vf31 of the first vector unit, and a stack on which it can be kept. Two more
 * matrices have their place there: vf24 to vf27 from the stage to the screen, vf20 to vf23 a second one for the picture.
 */

#define DEGREE 0.0174532910f

s32 gMtxDepth = 0;
extern VuMtx gMtxStack[];

f32 cosf(f32 x);
f32 sinf(f32 x);

#define LOAD_MTX_20(mtx) \
    __asm__ volatile( \
        "lqc2 $vf20,0(%0)\n" \
        "lqc2 $vf21,16(%0)\n" \
        "lqc2 $vf22,32(%0)\n" \
        "lqc2 $vf23,48(%0)\n" \
        : : "r"(mtx) : "memory")

#define LOAD_MTX_24(mtx) \
    __asm__ volatile( \
        "lqc2 $vf24,0(%0)\n" \
        "lqc2 $vf25,16(%0)\n" \
        "lqc2 $vf26,32(%0)\n" \
        "lqc2 $vf27,48(%0)\n" \
        : : "r"(mtx) : "memory")

#define LOAD_CUR(mtx) \
    __asm__ volatile( \
        "lqc2 $vf28,0(%0)\n" \
        "lqc2 $vf29,16(%0)\n" \
        "lqc2 $vf30,32(%0)\n" \
        "lqc2 $vf31,48(%0)\n" \
        : : "r"(mtx) : "memory")

#define STORE_MTX_20(mtx) \
    __asm__ volatile( \
        "sqc2 $vf20,0(%0)\n" \
        "sqc2 $vf21,16(%0)\n" \
        "sqc2 $vf22,32(%0)\n" \
        "sqc2 $vf23,48(%0)\n" \
        : : "r"(mtx) : "memory")

#define STORE_MTX_24(mtx) \
    __asm__ volatile( \
        "sqc2 $vf24,0(%0)\n" \
        "sqc2 $vf25,16(%0)\n" \
        "sqc2 $vf26,32(%0)\n" \
        "sqc2 $vf27,48(%0)\n" \
        : : "r"(mtx) : "memory")

#define STORE_CUR(mtx) \
    __asm__ volatile( \
        "sqc2 $vf28,0(%0)\n" \
        "sqc2 $vf29,16(%0)\n" \
        "sqc2 $vf30,32(%0)\n" \
        "sqc2 $vf31,48(%0)\n" \
        : : "r"(mtx) : "memory")

#define UNIT_CUR() \
    __asm__ volatile( \
        "vsub.xyzw $vf31,$vf0,$vf0\n" \
        "vadd.w $vf31,$vf31,$vf0\n" \
        "vmr32.xyzw $vf30,$vf31\n" \
        "vmr32.xyzw $vf29,$vf30\n" \
        "vmr32.xyzw $vf28,$vf29\n" \
        : : )

#define UNIT_MTX(mtx) \
    __asm__ volatile( \
        "vsub.xyzw $vf1,$vf0,$vf0\n" \
        "vadd.w $vf1,$vf1,$vf0\n" \
        "vmr32.xyzw $vf2,$vf1\n" \
        "vmr32.xyzw $vf3,$vf2\n" \
        "vmr32.xyzw $vf4,$vf3\n" \
        "sqc2 $vf1,48(%0)\n" \
        "sqc2 $vf2,32(%0)\n" \
        "sqc2 $vf3,16(%0)\n" \
        "sqc2 $vf4,0(%0)\n" \
        : : "r"(mtx) : "memory")

/* The same for the turns; without the note about f12 the compiler would not load the angle again. */
#define UNIT_MTX_TURN(mtx) \
    __asm__ volatile( \
        "vsub.xyzw $vf1,$vf0,$vf0\n" \
        "vadd.w $vf1,$vf1,$vf0\n" \
        "vmr32.xyzw $vf2,$vf1\n" \
        "vmr32.xyzw $vf3,$vf2\n" \
        "vmr32.xyzw $vf4,$vf3\n" \
        "sqc2 $vf1,48(%0)\n" \
        "sqc2 $vf2,32(%0)\n" \
        "sqc2 $vf3,16(%0)\n" \
        "sqc2 $vf4,0(%0)\n" \
        : : "r"(mtx) : "$f12", "memory")

/* Moves the current matrix by a vector; `field`: the parts of its last row that change. */
#define MOVE_CUR(pos, field) \
    __asm__ volatile( \
        "lqc2 $vf1,0(%0)\n" \
        "vmulax.xyzw $ACC,$vf28,$vf1x\n" \
        "vmadday.xyzw $ACC,$vf29,$vf1y\n" \
        "vmaddaz.xyzw $ACC,$vf30,$vf1z\n" \
        "vmaddw.xyzw $vf2,$vf31,$vf1w\n" \
        "vmove." field " $vf31,$vf2\n" \
        : : "r"(pos) : "memory")

/* Two rows of the current matrix after a turn around one axis. */
#define MUL_ROWS_YZ(mtx) \
    __asm__ volatile( \
        "lqc2 $vf1,16(%0)\n" \
        "lqc2 $vf2,32(%0)\n" \
        "vmulax.xyzw $ACC,$vf28,$vf1x\n" \
        "vmadday.xyzw $ACC,$vf29,$vf1y\n" \
        "vmaddaz.xyzw $ACC,$vf30,$vf1z\n" \
        "vmaddw.xyzw $vf3,$vf31,$vf1w\n" \
        "vmulax.xyzw $ACC,$vf28,$vf2x\n" \
        "vmadday.xyzw $ACC,$vf29,$vf2y\n" \
        "vmaddaz.xyzw $ACC,$vf30,$vf2z\n" \
        "vmaddw.xyzw $vf4,$vf31,$vf2w\n" \
        "vmove.xyzw $vf29,$vf3\n" \
        "vmove.xyzw $vf30,$vf4\n" \
        : : "r"(mtx) : "memory")

#define MUL_ROWS_XZ(mtx) \
    __asm__ volatile( \
        "lqc2 $vf1,0(%0)\n" \
        "lqc2 $vf2,32(%0)\n" \
        "vmulax.xyzw $ACC,$vf28,$vf1x\n" \
        "vmadday.xyzw $ACC,$vf29,$vf1y\n" \
        "vmaddaz.xyzw $ACC,$vf30,$vf1z\n" \
        "vmaddw.xyzw $vf3,$vf31,$vf1w\n" \
        "vmulax.xyzw $ACC,$vf28,$vf2x\n" \
        "vmadday.xyzw $ACC,$vf29,$vf2y\n" \
        "vmaddaz.xyzw $ACC,$vf30,$vf2z\n" \
        "vmaddw.xyzw $vf4,$vf31,$vf2w\n" \
        "vmove.xyzw $vf28,$vf3\n" \
        "vmove.xyzw $vf30,$vf4\n" \
        : : "r"(mtx) : "memory")

#define MUL_ROWS_XY(mtx) \
    __asm__ volatile( \
        "lqc2 $vf1,0(%0)\n" \
        "lqc2 $vf2,16(%0)\n" \
        "vmulax.xyzw $ACC,$vf28,$vf1x\n" \
        "vmadday.xyzw $ACC,$vf29,$vf1y\n" \
        "vmaddaz.xyzw $ACC,$vf30,$vf1z\n" \
        "vmaddw.xyzw $vf4,$vf31,$vf1w\n" \
        "vmulax.xyzw $ACC,$vf28,$vf2x\n" \
        "vmadday.xyzw $ACC,$vf29,$vf2y\n" \
        "vmaddaz.xyzw $ACC,$vf30,$vf2z\n" \
        "vmaddw.xyzw $vf3,$vf31,$vf2w\n" \
        "vmove.xyzw $vf28,$vf4\n" \
        "vmove.xyzw $vf29,$vf3\n" \
        : : "r"(mtx) : "memory")

#define TURN_X(angle) \
    UNIT_MTX_TURN(mtx); \
    mtx[1][1] = cosf(angle); \
    mtx[2][1] = sinf(angle); \
    mtx[1][2] = -mtx[2][1]; \
    mtx[2][2] = mtx[1][1]; \
    MUL_ROWS_YZ(mtx)

#define TURN_Y(angle) \
    UNIT_MTX_TURN(mtx); \
    mtx[0][0] = cosf(angle); \
    mtx[2][0] = sinf(angle); \
    mtx[0][2] = -mtx[2][0]; \
    mtx[2][2] = mtx[0][0]; \
    MUL_ROWS_XZ(mtx)

#define TURN_Z(angle) \
    UNIT_MTX_TURN(mtx); \
    mtx[0][0] = cosf(angle); \
    mtx[1][0] = sinf(angle); \
    mtx[0][1] = -mtx[1][0]; \
    mtx[1][1] = mtx[0][0]; \
    MUL_ROWS_XY(mtx)

/* The other way round. */
#define TURN_Y_BACK(angle) \
    UNIT_MTX_TURN(mtx); \
    mtx[0][0] = cosf(angle); \
    mtx[0][2] = sinf(angle); \
    mtx[2][0] = -mtx[0][2]; \
    mtx[2][2] = mtx[0][0]; \
    MUL_ROWS_XZ(mtx)

#define MUL_CUR(mtx) \
    __asm__ volatile( \
        "vmove.xyzw $vf1,$vf28\n" \
        "vmove.xyzw $vf2,$vf29\n" \
        "vmove.xyzw $vf3,$vf30\n" \
        "vmove.xyzw $vf4,$vf31\n" \
        "lqc2 $vf5,0(%0)\n" \
        "lqc2 $vf6,16(%0)\n" \
        "lqc2 $vf7,32(%0)\n" \
        "lqc2 $vf8,48(%0)\n" \
        "vmulax.xyzw $ACC,$vf1,$vf5x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf5y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf5z\n" \
        "vmaddw.xyzw $vf28,$vf4,$vf5w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf6x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf6y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf6z\n" \
        "vmaddw.xyzw $vf29,$vf4,$vf6w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf7x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf7y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf7z\n" \
        "vmaddw.xyzw $vf30,$vf4,$vf7w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf8x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf8y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf8z\n" \
        "vmaddw.xyzw $vf31,$vf4,$vf8w\n" \
        : : "r"(mtx) : "memory")

/* Products of two matrices. */
#define MUL_MTX_24(a, b) \
    __asm__ volatile( \
        "lqc2 $vf1,0(%0)\n" \
        "lqc2 $vf2,16(%0)\n" \
        "lqc2 $vf3,32(%0)\n" \
        "lqc2 $vf4,48(%0)\n" \
        "lqc2 $vf5,0(%1)\n" \
        "lqc2 $vf6,16(%1)\n" \
        "lqc2 $vf7,32(%1)\n" \
        "lqc2 $vf8,48(%1)\n" \
        "vmulax.xyzw $ACC,$vf1,$vf5x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf5y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf5z\n" \
        "vmaddw.xyzw $vf24,$vf4,$vf5w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf6x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf6y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf6z\n" \
        "vmaddw.xyzw $vf25,$vf4,$vf6w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf7x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf7y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf7z\n" \
        "vmaddw.xyzw $vf26,$vf4,$vf7w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf8x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf8y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf8z\n" \
        "vmaddw.xyzw $vf27,$vf4,$vf8w\n" \
        : : "r"(a), "r"(b) : "memory")

#define MUL_MTX_20(a, b) \
    __asm__ volatile( \
        "lqc2 $vf1,0(%0)\n" \
        "lqc2 $vf2,16(%0)\n" \
        "lqc2 $vf3,32(%0)\n" \
        "lqc2 $vf4,48(%0)\n" \
        "lqc2 $vf5,0(%1)\n" \
        "lqc2 $vf6,16(%1)\n" \
        "lqc2 $vf7,32(%1)\n" \
        "lqc2 $vf8,48(%1)\n" \
        "vmulax.xyzw $ACC,$vf1,$vf5x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf5y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf5z\n" \
        "vmaddw.xyzw $vf20,$vf4,$vf5w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf6x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf6y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf6z\n" \
        "vmaddw.xyzw $vf21,$vf4,$vf6w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf7x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf7y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf7z\n" \
        "vmaddw.xyzw $vf22,$vf4,$vf7w\n" \
        "vmulax.xyzw $ACC,$vf1,$vf8x\n" \
        "vmadday.xyzw $ACC,$vf2,$vf8y\n" \
        "vmaddaz.xyzw $ACC,$vf3,$vf8z\n" \
        "vmaddw.xyzw $vf23,$vf4,$vf8w\n" \
        : : "r"(a), "r"(b) : "memory")

void Mtx24_Set(VuMtx mtx) {
    LOAD_MTX_24(mtx);
}

void Mtx20_Set(VuMtx mtx) {
    LOAD_MTX_20(mtx);
}

void Mtx24_Store(VuMtx out) {
    STORE_MTX_24(out);
}

void Mtx20_Store(VuMtx out) {
    STORE_MTX_20(out);
}

void Cur_SetUnit(void) {
    UNIT_CUR();
}

void Cur_Move(f32 *pos) {
    MOVE_CUR(pos, "xyzw");
}

void Cur_TurnZ(f32 angle) {
    VuMtx mtx;

    TURN_Z(angle);
}

void Cur_MoveTurnOrder(f32 *pos, f32 *angle, s32 order) {
    VuMtx mtx;

    MOVE_CUR(pos, "xyzw");
    switch (order) {
        case MTX_ORDER_YXZ:
            TURN_Y(angle[1]);
            TURN_X(angle[0]);
            TURN_Z(angle[2]);
            break;
        case MTX_ORDER_YZX:
            TURN_Y(angle[1]);
            TURN_Z(angle[2]);
            TURN_X(angle[0]);
            break;
        case MTX_ORDER_ZYX:
            TURN_Z(angle[2]);
            TURN_Y(angle[1]);
            TURN_X(angle[0]);
            break;
        case MTX_ORDER_ZXY:
            TURN_Z(angle[2]);
            TURN_X(angle[0]);
            TURN_Y(angle[1]);
            break;
        case MTX_ORDER_XYZ:
            TURN_X(angle[0]);
            TURN_Y(angle[1]);
            TURN_Z(angle[2]);
            break;
        case MTX_ORDER_XZY:
            TURN_X(angle[0]);
            TURN_Z(angle[2]);
            TURN_Y(angle[1]);
            break;
    }
}

void Cur_MoveTurn(f32 *pos, f32 *angle) {
    VuMtx mtx;

    MOVE_CUR(pos, "xyzw");
    TURN_Y(angle[1]);
    TURN_X(angle[0]);
    TURN_Z(angle[2]);
}

void Cur_MoveTurnZ(f32 *pos, f32 angle) {
    VuMtx mtx;

    MOVE_CUR(pos, "xyzw");
    TURN_Z(angle);
}

void MtxStack_Reset(void) {
    gMtxDepth = 0;
}

void MtxStack_Push(void) {
    __asm__ volatile(
        "la $2,gMtxDepth\n"
        "lw $3,0($2)\n"
        "sll $4,$3,6\n"
        "addiu $3,$3,1\n"
        "sw $3,0($2)\n"
        "la $4,gMtxStack($4)\n"
        "sqc2 $vf28,0($4)\n"
        "sqc2 $vf29,16($4)\n"
        "sqc2 $vf30,32($4)\n"
        "sqc2 $vf31,48($4)\n"
        : : : "$2", "$3", "$4", "memory");
}

void MtxStack_Pop(s32 num) {
    gMtxDepth -= num;
    LOAD_CUR(gMtxStack[gMtxDepth]);
}

void Cur_Store(VuMtx out) {
    STORE_CUR(out);
}

void Cur_Set(VuMtx mtx) {
    LOAD_CUR(mtx);
}

void Cur_Scale(f32 x, f32 y, f32 z) {
    VuMtx mtx;

    UNIT_MTX(mtx);
    mtx[0][0] = x;
    mtx[1][1] = y;
    mtx[2][2] = z;
    MUL_CUR(mtx);
}

void Cur_Mul(VuMtx mtx) {
    MUL_CUR(mtx);
}

void Cur_SetView(f32 *pos, f32 *angle) {
    VuMtx mtx;

    UNIT_CUR();
    TURN_X(angle[0]);
    TURN_Z(angle[2]);
    TURN_Y_BACK(angle[1]);
    MOVE_CUR(pos, "xyz");
}

void Mtx24_SetProduct(VuMtx a, VuMtx b) {
    MUL_MTX_24(a, b);
}

/* The same as Mtx24_Store. */
void Mtx24_Get(VuMtx out) {
    STORE_MTX_24(out);
}

void Mtx20_SetProduct(VuMtx a, VuMtx b) {
    MUL_MTX_20(a, b);
}

void Mtx20_Get(VuMtx out) {
    STORE_MTX_20(out);
}

void Cur_MoveTurnZXY(f32 *pos, f32 *angle) {
    VuMtx mtx;

    MOVE_CUR(pos, "xyzw");
    TURN_Z(angle[2]);
    TURN_X(angle[0]);
    TURN_Y(angle[1]);
}

/* A second set of functions for quaternions; the angle in degrees. */
void Turn_FromAxisAngle(f32 *out, f32 *axis, f32 angle) {
    f32 length = sqrtf(sceVu0InnerProduct(axis, axis));
    f32 half;
    f32 sine;
    f32 scale;

    if (length != 0.0f) {
        half = angle * DEGREE * 0.5f;
        sine = sinf(half);
        scale = 1.0f / length;
        out[0] = axis[0] * scale * sine;
        out[1] = axis[1] * scale * sine;
        out[2] = axis[2] * scale * sine;
        out[3] = cosf(half);
    } else {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 1.0f;
    }
}

void Turn_Mul(f32 *out, f32 *a, f32 *b) {
    out[0] = a[3] * b[0] + a[0] * b[0] + a[1] * b[2] - a[2] * b[1]; /* (sic): a[0] * b[3] would be right */
    out[1] = a[3] * b[1] + a[1] * b[3] + a[2] * b[0] - a[0] * b[2];
    out[2] = a[3] * b[2] + a[2] * b[3] + a[0] * b[1] - a[1] * b[0];
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

void Turn_ToMtx3(f32 *out, f32 *turn) {
    f32 x2 = turn[0] + turn[0];
    f32 y2 = turn[1] + turn[1];
    f32 z2 = turn[2] + turn[2];
    f32 xx = turn[0] * x2;
    f32 yy = turn[1] * y2;
    f32 zz = turn[2] * z2;
    f32 xy = turn[0] * y2;
    f32 yz = turn[1] * z2;
    f32 zx = turn[2] * x2;
    f32 wx = turn[3] * x2;
    f32 wy = turn[3] * y2;
    f32 wz = turn[3] * z2;

    out[0] = 1.0f - (yy + zz);
    out[3] = xy - wz;
    out[6] = zx + wy;
    out[1] = xy + wz;
    out[4] = 1.0f - (xx + zz);
    out[7] = yz - wx;
    out[2] = zx - wy;
    out[5] = yz + wx;
    out[8] = 1.0f - (xx + yy);
}

void Mtx3_Apply(f32 *out, f32 *mtx, f32 *in) {
    out[0] = mtx[0] * in[0] + mtx[1] * in[1] + mtx[2] * in[2];
    out[1] = mtx[3] * in[0] + mtx[4] * in[1] + mtx[5] * in[2];
    out[2] = mtx[6] * in[0] + mtx[7] * in[1] + mtx[8] * in[2];
    out[3] = in[3];
}

/* Without the vector unit. The last row is added in any case: for vectors with 0 as the fourth value. */
void Mtx_ApplyPoint(f32 *out, VuMtx mtx, f32 *in) {
    out[0] = in[0] * mtx[0][0] + in[1] * mtx[1][0] + in[2] * mtx[2][0] + in[3] * mtx[3][0] + mtx[3][0];
    out[1] = in[0] * mtx[0][1] + in[1] * mtx[1][1] + in[2] * mtx[2][1] + in[3] * mtx[3][1] + mtx[3][1];
    out[2] = in[0] * mtx[0][2] + in[1] * mtx[1][2] + in[2] * mtx[2][2] + in[3] * mtx[3][2] + mtx[3][2];
    out[3] = in[0] * mtx[0][3] + in[1] * mtx[1][3] + in[2] * mtx[2][3] + in[3] * mtx[3][3] + mtx[3][3];
}

f32 Vec_Length(f32 *v) {
    f32 length;

    __asm__ volatile(
        "lqc2 $vf1,0(%1)\n"
        "vmul.xyz $vf1,$vf1,$vf1\n"
        "vaddy.x $vf1,$vf1,$vf1y\n"
        "vaddz.x $vf1,$vf1,$vf1z\n"
        "vsqrt $Q,$vf1x\n"
        "vwaitq\n"
        "vaddq.x $vf1,$vf0,$Q\n"
        "qmfc2 $2,$vf1\n"
        "mtc1 $2,%0\n"
        : "=f"(length) : "r"(v) : "$2", "memory");
    return length;
}

f32 Vec_GetDistance(f32 *a, f32 *b) {
    f32 length;

    __asm__ volatile(
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,0(%2)\n"
        "vsub.xyz $vf1,$vf1,$vf2\n"
        "vmul.xyz $vf1,$vf1,$vf1\n"
        "vaddy.x $vf1,$vf1,$vf1y\n"
        "vaddz.x $vf1,$vf1,$vf1z\n"
        "vsqrt $Q,$vf1x\n"
        "vwaitq\n"
        "vaddq.x $vf1,$vf0,$Q\n"
        "qmfc2 $2,$vf1\n"
        "mtc1 $2,%0\n"
        : "=f"(length) : "r"(a), "r"(b) : "$2", "memory");
    return length;
}

void Vec_TurnAround(f32 *out, f32 *in, f32 *axis, f32 angle) {
    VuVec a;
    VuVec b;
    VuVec c;
    f32 cosine = cosf(angle);
    f32 sine = sinf(angle);

    sceVu0ScaleVector(a, in, cosine);
    sceVu0OuterProduct(b, axis, in);
    sceVu0ScaleVector(b, b, sine);
    sceVu0ScaleVector(c, axis, sceVu0InnerProduct(axis, in) * (1.0f - cosine));
    sceVu0AddVector(out, a, b);
    sceVu0AddVector(out, out, c);
    out[3] = in[3];
}

void Vec_TurnX(f32 *out, f32 *in, f32 angle) {
    VuVec a;
    VuVec b;
    VuVec c;
    f32 cosine = cosf(angle);
    f32 sine = sinf(angle);

    sceVu0ScaleVector(a, in, cosine);
    b[0] = 0.0f;
    b[1] = -in[2] * sine;
    b[2] = in[1] * sine;
    b[3] = 0.0f;
    c[0] = in[0] * (1.0f - cosine);
    c[1] = 0.0f;
    c[2] = 0.0f;
    c[3] = 0.0f;
    sceVu0AddVector(out, a, b);
    sceVu0AddVector(out, out, c);
    out[3] = in[3];
}

void Vec_TurnY(f32 *out, f32 *in, f32 angle) {
    VuVec a;
    VuVec b;
    VuVec c;
    f32 cosine = cosf(angle);
    f32 sine = sinf(angle);

    sceVu0ScaleVector(a, in, cosine);
    b[0] = in[2] * sine;
    b[1] = 0.0f;
    b[2] = -in[0] * sine;
    b[3] = 0.0f;
    c[0] = 0.0f;
    c[1] = in[1] * (1.0f - cosine);
    c[2] = 0.0f;
    c[3] = 0.0f;
    sceVu0AddVector(out, a, b);
    sceVu0AddVector(out, out, c);
    out[3] = in[3];
}

void Mtx_ProjectVec(f32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile(
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,16(%1)\n"
        "lqc2 $vf3,32(%1)\n"
        "lqc2 $vf4,48(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vmulax.xyzw $ACC,$vf1,$vf5x\n"
        "vmadday.xyzw $ACC,$vf2,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf3,$vf5z\n"
        "vmaddw.xyzw $vf6,$vf4,$vf0w\n"
        "vdiv $Q,$vf0w,$vf6w\n"
        "vwaitq\n"
        "vmulq.xyz $vf6,$vf6,$Q\n"
        "sqc2 $vf6,0(%0)\n"
        : : "r"(out), "r"(mtx), "r"(in) : "memory");
}
