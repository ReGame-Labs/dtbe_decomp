#include "common.h"
#include "engine/math/trig.h"
#include "engine/math/divide.h"
#include "engine/math/sin_cos.h"
#include "libgte.h"

/* Returns the tangent of an angle in 4096ths of a turn, in 4.12 fixed
 * point. */
s32 getTan(s32 angle) {
    s32 cos = COS_SIN_TABLE[angle & 0xFFF].cos;
    s32 sin = COS_SIN_TABLE[angle & 0xFFF].sin;

    return divideFixed(sin, cos, 12);
}

/* Returns the arc cosine of cos (4.12 fixed point) as an angle in 4096ths of
 * a turn, clamping cos to -1..1. */
s32 getArcCos(s32 cos) {
    if (cos > ONE) {
        return 0;
    }
    if (cos < -ONE) {
        return ONE / 2; /* half a turn */
    }
    return ARC_COS_TABLE[cos + ONE];
}
