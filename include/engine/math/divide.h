#ifndef DTBE_MATH_DIVIDE_H
#define DTBE_MATH_DIVIDE_H

/* Division into 4.12 and 16.16 fixed point, and the 4.12 product. */

#include "common.h"
#include "gte.h"

/* The two halves of a division: the div, and the read of its quotient from LO.
 * GCC's own division tests the divisor for zero with a break and reads LO right
 * after the div; the game's fixed point divisions have neither, they test the
 * divisor themselves while the div runs. */
#define startDivide(dividend, divisor) \
    __asm__ volatile("div\t$zero,%0,%1" : : "r"(dividend), "r"(divisor))
#define getQuotient(out) __asm__ volatile("mflo\t%0" : "=r"(out))

EXTERN_C_BEGIN

s32 divide12(s32 numerator, s32 denominator); /* in 4.12 fixed point */
s32 divide16(s32 numerator, s32 denominator); /* in 16.16 fixed point */

/* numerator / denominator with shift fractional bits: divide12, divide16 and
 * getTan. numerator is shifted up only as far as its leading zeros allow, and
 * denominator down by the rest. A numerator of 0 gives 0, a denominator that is
 * or becomes 0 the largest or the smallest value, by the sign of numerator. The
 * match depends on the quotient going back into numerator, its first value kept
 * in dividend. */
static inline s32 divideFixed(s32 numerator, s32 denominator, s32 shift) {
    s32 dividend = numerator;
    s32 leadingZeros;
    s32 up;

    if (numerator == 0) {
        return 0;
    }
    if (denominator == 0) {
        return numerator < 0 ? 0x80000000 : 0x7FFFFFFF;
    }
    gte_leadingZeros(numerator, leadingZeros);
    up = leadingZeros - 1;
    if (up > shift) {
        up = shift;
    } else if (up < shift) {
        denominator >>= shift - up;
    }
    startDivide(dividend << up, denominator);
    if (denominator == 0) {
        return dividend < 0 ? 0x80000000 : 0x7FFFFFFF;
    }
    getQuotient(numerator);
    return numerator;
}

/* The product of a and b in 4.12 fixed point, taken in 64 bits. */
static inline s32 mul12(s32 a, s32 b) {
    return ((s64)a * b) >> 12;
}

EXTERN_C_END

#endif /* DTBE_MATH_DIVIDE_H */
