#include "common.h"
#include "engine/math/divide.h"

/* Returns numerator / denominator in 4.12 fixed point. */
s32 divide12(s32 numerator, s32 denominator) {
    return divideFixed(numerator, denominator, 12);
}

/* Returns numerator / denominator in 16.16 fixed point. */
s32 divide16(s32 numerator, s32 denominator) {
    return divideFixed(numerator, denominator, 16);
}
