#include "common.h"
#include "engine/math/block_copy.h"
#include "engine/math/divide.h"
#include "engine/math/matrix.h"
#include "engine/math/quaternion.h"
#include "engine/math/sin_cos.h"
#include "engine/math/vector.h"
#include "inline_c.h"
#include "gte.h"

/* Swaps the two words at a with the two at b, by xor, without a third
 * buffer. */
#define SWAP_WORD_PAIRS(a, b)       \
    {                               \
        u32 a0 = (a)[0];            \
        u32 b0 = (b)[0];            \
        u32 a1 = (a)[1];            \
        u32 b1 = (b)[1];            \
                                    \
        b0 ^= a0;                   \
        b1 ^= a1;                   \
        a0 ^= b0;                   \
        a1 ^= b1;                   \
        b0 ^= a0;                   \
        b1 ^= a1;                   \
        (a)[0] = a0;                \
        (b)[0] = b0;                \
        (a)[1] = a1;                \
        (b)[1] = b1;                \
    }

/* Swaps four words at a with four at b. */
void swapFourWords(u32 *a, u32 *b) {
    SWAP_WORD_PAIRS(a, b);
    SWAP_WORD_PAIRS(a + 2, b + 2);
}

/* Swaps two words at a with two at b. */
void swapTwoWords(u32 *a, u32 *b) {
    SWAP_WORD_PAIRS(a, b);
}

/* Sets out to m in, translation included, in is a VECTOR: the macros of one
 * turn of matrixTransformVecs's loop. */
void matrixTransformVec(MATRIX *m, VECTOR *out, const VECTOR *in) {
    gte_loadRotTransFixed(m);
    gte_transformLongVec(in, out);
}

/* Sets the count VECTORs out to m times the VECTORs in, translation included.
 * The loop around the macros is GCC's: count - 1 tested against -1 in $v0 at
 * the top and the bottom, in++ in the bne's delay slot, the form an unsigned
 * while (count--) takes (a signed count gives a jump to the test instead). */
void matrixTransformVecs(MATRIX *m, VECTOR *out, VECTOR *in, u32 count) {
    gte_loadRotTransFixed(m);
    while (count--) {
        gte_transformLongVec(in, out);
        out++;
        in++;
    }
}

/* Meant to set out to m in, translation included; gte_setMatrixUnsafe
 * overwrites m with its first word, so the GTE gets the words at that
 * address instead. Compiled: the bug is GCC's register allocation. */
void matrixTransformSvec(MATRIX *m, VECTOR *out, SVECTOR *in) {
    gte_setMatrixUnsafe(m);
    gte_ldv0(in);
    gte_rotTransV0();
    gte_stlvnl(out);
}

/* Sets the count VECTORs out to m times the SVECTORs in, translation
 * included. The loop is GCC's u32 while (count--) around the game's GTE
 * pipeline, which reads each SVECTOR into $8 and $9 while the GTE works on the
 * one before it. The match depends on the words staying in $8 and $9 from one
 * asm to the next, which the loop's own code leaves alone. */
void matrixTransformSvecs(MATRIX *m, VECTOR *out, SVECTOR *in, u32 count) {
    gte_loadRotTransFixed(m);
    gte_loadSVecNext(in);
    while (count--) {
        gte_transformSVecNext(in, out);
    }
}

/* Sets out to the 3x3 part of m times in, in is a VECTOR: the macros of one
 * turn of matrixRotateVecs's loop. */
void matrixRotateVec(MATRIX *m, VECTOR *out, VECTOR *in) {
    gte_loadRotFixed(m);
    gte_rotateLongVec(in, out);
}

/* Sets the count VECTORs out to the 3x3 part of m times the VECTORs in, with
 * matrixTransformVecs's loop. */
void matrixRotateVecs(MATRIX *m, VECTOR *out, VECTOR *in, u32 count) {
    gte_loadRotFixed(m);
    while (count--) {
        gte_rotateLongVec(in, out);
        out++;
        in++;
    }
}

/* Rotates m by angle about axis: m = m R, translation kept. */
MATRIX *matrixRotateAxis(MATRIX *m, VECTOR *axis, s32 angle) {
    MATRIX rotation;

    gte_mulMatrix(m, matrixSetRotationAxis(&rotation, axis, angle));
    return m;
}

/* Rotates m by angle about its x axis: m = m R, translation kept. */
MATRIX *matrixRotateX(MATRIX *m, s32 angle) {
    MATRIX rotation;

    gte_mulMatrix(m, matrixSetRotationX(&rotation, angle));
    return m;
}

/* Rotates m by angle about its y axis: m = m R, translation kept. */
MATRIX *matrixRotateY(MATRIX *m, s32 angle) {
    MATRIX rotation;

    gte_mulMatrix(m, matrixSetRotationY(&rotation, angle));
    return m;
}

/* Rotates m by angle about its z axis: m = m R, translation kept. */
MATRIX *matrixRotateZ(MATRIX *m, s32 angle) {
    MATRIX rotation;

    gte_mulMatrix(m, matrixSetRotationZ(&rotation, angle));
    return m;
}

/* Scales the columns of m's 3x3 part by sx, sy and sz (4.12): m = m S. */
MATRIX *matrixScale(MATRIX *m, s32 sx, s32 sy, s32 sz) {
    MatrixWords scale;

    scale.words[0] = (u16)sx;
    scale.words[1] = 0;
    scale.words[2] = (u16)sy;
    scale.words[3] = 0;
    scale.words[4] = (u16)sz;
    gte_mulMatrix(m, &scale.m);
    return m;
}

/* Moves m by (x, y, z), given in m's own axes: m->t = m (x, y, z) + m->t, with
 * matrixTransformVec's steps on the arguments' registers. GCC keeps m in $v0,
 * the return register, from the start. */
MATRIX *matrixTranslate(MATRIX *m, s32 x, s32 y, s32 z) {
    gte_loadRotTransFixed(m);
    gte_transformLongXYZ(x, y, z, m->t);
    return m;
}

/* Sets out to the composition of a and b (out = a b, out's translation
 * a b->t + a->t), as PsyQ's CompMatrix. */
MATRIX *matrixMul(MATRIX *out, MATRIX *a, MATRIX *b) {
    gte_compMatrix(a, b, out);
    return out;
}

/* Sets m to the rotation by -angle about axis, a unit vector in 4.12 of which
 * only the low 16 bits of each component are read, without translation: the
 * transpose of the matrix of matrixSetRotationAxis, its products taken >> 12
 * one by one. */
MATRIX *matrixInitInverseRotationAxis(MATRIX *m, VECTOR *axis, s32 angle) {
    s16 x, y, z, c;
    s16 yy, zz, xy, cz, xz, cy, xx, yz, cx;

    angle /= 2;
    x = ((s16)axis->vx * COS_SIN_TABLE[angle & 0xFFF].sin) >> 12;
    y = ((s16)axis->vy * COS_SIN_TABLE[angle & 0xFFF].sin) >> 12;
    z = ((s16)axis->vz * COS_SIN_TABLE[angle & 0xFFF].sin) >> 12;
    /* The match depends on the cosine going through cz. */
    c = cz = COS_SIN_TABLE[angle & 0xFFF].cos;
    yy = (y * y) >> 12;
    zz = (z * z) >> 12;
    xy = (x * y) >> 12;
    cz = (c * z) >> 12;
    xz = (x * z) >> 12;
    cy = (c * y) >> 12;
    xx = (x * x) >> 12;
    yz = (y * z) >> 12;
    cx = (c * x) >> 12;
    m->m[0][0] = ONE - ((yy + zz) << 1);
    m->m[0][1] = (xy + cz) << 1;
    m->m[0][2] = (xz - cy) << 1;
    m->m[1][0] = (xy - cz) << 1;
    m->m[1][1] = ONE - ((xx + zz) << 1);
    m->m[1][2] = (yz + cx) << 1;
    m->m[2][0] = (xz + cy) << 1;
    m->m[2][1] = (yz - cx) << 1;
    m->m[2][2] = ONE - ((xx + yy) << 1);
    m->t[0] = 0;
    m->t[1] = 0;
    m->t[2] = 0;
    return m;
}

/* Sets m to a rotation by angle about the x axis, without translation. */
MATRIX *matrixInitRotationX(MATRIX *m, s32 angle) {
    matrixSetRotationX(m, angle);
    m->t[0] = 0;
    m->t[1] = 0;
    m->t[2] = 0;
    return m;
}

/* Sets m to a rotation by angle about the y axis, without translation. */
MATRIX *matrixInitRotationY(MATRIX *m, s32 angle) {
    matrixSetRotationY(m, angle);
    m->t[0] = 0;
    m->t[1] = 0;
    m->t[2] = 0;
    return m;
}

/* Sets m to a rotation by angle about the z axis, without translation. */
MATRIX *matrixInitRotationZ(MATRIX *m, s32 angle) {
    matrixSetRotationZ(m, angle);
    m->t[0] = 0;
    m->t[1] = 0;
    m->t[2] = 0;
    return m;
}

/* Normalizes v in place. The match depends on it: the inline's parameter is
 * what holds v's address for both arguments of vecNormalize. */
static inline void vecNormalizeSelf(VECTOR *v) {
    vecNormalize(v, v);
}

/* Sets out to a - b. The match depends on the elements of a being read into
 * locals, then b subtracted from them in place. */
static inline void vecSubtract(VECTOR *out, const VECTOR *a, const VECTOR *b) {
    s32 x = a->vx;
    s32 y = a->vy;
    s32 z = a->vz;

    x -= b->vx;
    y -= b->vy;
    z -= b->vz;
    out->vx = x;
    out->vy = y;
    out->vz = z;
}

/* Sets m to the view matrix of eye looking at target, in 4.12: its rows are x,
 * the unit vector up x z, then y = z x x, then z, the unit vector target - eye,
 * with up replaced by (z.vy, 0, 0) when nearly parallel to z, and its
 * translation is -(x, y, z) . eye. */
MATRIX *matrixInitLookAt(MATRIX *m, VECTOR *eye, VECTOR *target, VECTOR *up) {
    VECTOR unitUp;
    VECTOR x;
    VECTOR y;
    VECTOR z;
    s32 cos;

    vecSubtract(&z, target, eye);
    vecNormalizeSelf(&z);
    *(Vec3 *)&unitUp = *(Vec3 *)up;
    vecNormalizeSelf(&unitUp);
    cos = vecDot12(&unitUp, &z);
    if (cos < 0) {
        cos = -cos;
    }
    if (cos >= ONE - 1) {
        unitUp.vx = z.vy;
        unitUp.vy = 0;
        unitUp.vz = 0;
    }
    gte_outerProductSteps12(&unitUp, &z, &x);
    vecNormalizeSelf(&x);
    gte_outerProductSteps12(&z, &x, &y);
    m->m[0][0] = x.vx;
    m->m[1][0] = y.vx;
    m->m[2][0] = z.vx;
    m->m[0][1] = x.vy;
    m->m[1][1] = y.vy;
    m->m[2][1] = z.vy;
    m->m[0][2] = x.vz;
    m->m[1][2] = y.vz;
    m->m[2][2] = z.vz;
    m->t[0] = -vecDot12(&x, eye);
    m->t[1] = -vecDot12(&y, eye);
    m->t[2] = -vecDot12(&z, eye);
    return m;
}

/* Sets out to the inverse of the rigid transform m: the transposed rotation
 * and the negated translation turned by it. The match depends on negated, a
 * copy of &translation: the game takes the address before the negation (addiu
 * $s1, $sp, 0x10) and keeps it in $s1 across TransposeMatrix, where
 * &translation written at the call, or the negation written through negated,
 * computes it after. matrixInvert also takes it first (it keeps it at
 * 0x40(sp)). */
MATRIX *matrixInvertRigid(MATRIX *out, MATRIX *m) {
    VECTOR translation;
    VECTOR *negated = &translation;

    translation.vx = -m->t[0];
    translation.vy = -m->t[1];
    translation.vz = -m->t[2];
    TransposeMatrix(m, out);
    /* t laid out as the vx, vy, vz of a VECTOR, all matrixRotateVec stores */
    matrixRotateVec(out, (VECTOR *)out->t, negated);
    return out;
}

/* matrixInvert copies a MATRIX as a block move (see "Block moves" in
 * TODO.md): the copy from the local is copy32BytesScratch, whose source
 * pointer is taken before it so GCC allocates it as the game does. */
MATRIX *matrixInvert(MATRIX *out, MATRIX *m) {
    VECTOR translation;
    MATRIX copy;
    VECTOR *negated = &translation;
    MATRIX *src;
    s32 a, b, c, d, e, f;
    s32 scale;

    translation.vx = -m->t[0];
    translation.vy = -m->t[1];
    translation.vz = -m->t[2];
    src = m;
    if (src == out) {
        MATRIX *dst = &copy;
        src = dst;
        copy32BytesScratch(dst, m);
    }
    a = mul12(src->m[0][0], src->m[1][1]);
    b = mul12(src->m[0][2], src->m[1][1]);
    c = mul12(src->m[0][1], src->m[1][2]);
    d = mul12(src->m[0][0], src->m[1][2]);
    e = mul12(src->m[0][2], src->m[1][0]);
    f = mul12(src->m[0][1], src->m[1][0]);
    scale = divide12(ONE, (a * src->m[2][2] + c * src->m[2][0] + e * src->m[2][1] - d * src->m[2][1] -
                           f * src->m[2][2] - b * src->m[2][0]) >> 12);
    out->m[0][0] = mul12((src->m[1][1] * src->m[2][2] - src->m[1][2] * src->m[2][1]) >> 12, scale);
    out->m[0][1] = mul12((-src->m[0][1] * src->m[2][2] + src->m[0][2] * src->m[2][1]) >> 12, scale);
    out->m[0][2] = mul12(c - b, scale);
    out->m[1][0] = mul12((-src->m[1][0] * src->m[2][2] + src->m[1][2] * src->m[2][0]) >> 12, scale);
    out->m[1][1] = mul12((src->m[0][0] * src->m[2][2] - src->m[0][2] * src->m[2][0]) >> 12, scale);
    out->m[1][2] = mul12(e - d, scale);
    out->m[2][0] = mul12((src->m[1][0] * src->m[2][1] - src->m[1][1] * src->m[2][0]) >> 12, scale);
    out->m[2][1] = mul12((-src->m[0][0] * src->m[2][1] + src->m[0][1] * src->m[2][0]) >> 12, scale);
    out->m[2][2] = mul12(a - f, scale);
    matrixRotateVec(out, (VECTOR *)out->t, negated);
    return out;
}

/* Sets m to the rotation of a unit quaternion, without translation. The
 * products are in 8.24 fixed point: >> 11 takes them back to 4.12 doubled. */
MATRIX *matrixInitFromQuaternion(MATRIX *m, Quaternion *q) {
    s32 yy = q->y * q->y;
    s32 zz = q->z * q->z;
    s32 xy = q->x * q->y;
    s32 wz = q->w * q->z;
    s32 xz = q->x * q->z;
    s32 wy = q->w * q->y;
    s32 xx = q->x * q->x;
    s32 yz = q->y * q->z;
    s32 wx = q->w * q->x;

    m->m[0][0] = ONE - ((yy + zz) >> 11);
    m->m[0][1] = (xy - wz) >> 11;
    m->m[0][2] = (xz + wy) >> 11;
    m->m[1][0] = (xy + wz) >> 11;
    m->m[1][1] = ONE - ((xx + zz) >> 11);
    m->m[1][2] = (yz - wx) >> 11;
    m->m[2][0] = (xz - wy) >> 11;
    m->m[2][1] = (yz + wx) >> 11;
    m->m[2][2] = ONE - ((xx + yy) >> 11);
    m->t[0] = 0;
    m->t[1] = 0;
    m->t[2] = 0;
    return m;
}

/* Sets the 3x3 part of m to the rotation by angle about axis: the rotation
 * of the quaternion quaternionInitRotationAxis makes, as matrixInitFromQuaternion turns it into a
 * matrix. */
MATRIX *matrixSetRotationAxis(MATRIX *m, VECTOR *axis, s32 angle) {
    s16 x, y, z, w;
    s32 yy, zz, xy, wz, xz, wy, xx, yz, wx;

    angle /= 2;
    x = ((s16)axis->vx * COS_SIN_TABLE[angle & 0xFFF].sin) >> 12;
    y = ((s16)axis->vy * COS_SIN_TABLE[angle & 0xFFF].sin) >> 12;
    z = ((s16)axis->vz * COS_SIN_TABLE[angle & 0xFFF].sin) >> 12;
    w = COS_SIN_TABLE[angle & 0xFFF].cos;
    yy = y * y;
    zz = z * z;
    xy = x * y;
    wz = w * z;
    xz = x * z;
    wy = w * y;
    xx = x * x;
    yz = y * z;
    wx = w * x;
    m->m[0][0] = ONE - ((yy + zz) >> 11);
    m->m[0][1] = (xy - wz) >> 11;
    m->m[0][2] = (xz + wy) >> 11;
    m->m[1][0] = (xy + wz) >> 11;
    m->m[1][1] = ONE - ((xx + zz) >> 11);
    m->m[1][2] = (yz - wx) >> 11;
    m->m[2][0] = (xz - wy) >> 11;
    m->m[2][1] = (yz + wx) >> 11;
    m->m[2][2] = ONE - ((xx + yy) >> 11);
    return m;
}

/* Sets the 3x3 part of m to a rotation by angle about the x axis. The
 * words write two elements at once, as the game did. */
MATRIX *matrixSetRotationX(MATRIX *m, s32 angle) {
    MatrixWords *words = (MatrixWords *)m;
    s16 cos = COS_SIN_TABLE[angle & 0xFFF].cos;
    s16 sin = COS_SIN_TABLE[angle & 0xFFF].sin;

    words->words[0] = ONE;
    words->words[1] = 0;
    words->words[2] = (-sin << 16) | (u16)cos;
    words->words[3] = sin << 16;
    words->words[4] = (u16)cos;
    return m;
}

/* Sets the 3x3 part of m to a rotation by angle about the y axis. */
MATRIX *matrixSetRotationY(MATRIX *m, s32 angle) {
    MatrixWords *words = (MatrixWords *)m;
    s16 cos = COS_SIN_TABLE[angle & 0xFFF].cos;
    s16 sin = COS_SIN_TABLE[angle & 0xFFF].sin;

    words->words[0] = (u16)cos;
    words->words[2] = ONE;
    words->words[1] = (u16)sin;
    words->words[3] = (u16)-sin;
    words->words[4] = (u16)cos;
    return m;
}

/* Sets the 3x3 part of m to a rotation by angle about the z axis. */
MATRIX *matrixSetRotationZ(MATRIX *m, s32 angle) {
    MatrixWords *words = (MatrixWords *)m;
    u16 cos = COS_SIN_TABLE[angle & 0xFFF].cos;
    s16 sin = COS_SIN_TABLE[angle & 0xFFF].sin;

    words->words[3] = 0;
    words->words[4] = ONE;
    words->words[0] = (-sin << 16) | cos;
    words->words[1] = sin << 16;
    words->words[2] = cos;
    return m;
}
