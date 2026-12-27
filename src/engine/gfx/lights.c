#include "common.h"
#include "engine/gfx/lights.h"
#include "engine/math/matrix.h"
#include "engine/math/vector.h"
#include "gte.h"

/* Sets the lights to their defaults and hands them to the GTE. */
void lightsReset(Lights *this) {
    /* both matrices start as the identity, set two elements at a time */
    this->light.words[0] = ONE;
    this->light.words[1] = 0;
    this->light.words[2] = ONE;
    this->light.words[3] = 0;
    this->light.words[4] = ONE;
    this->light.words[5] = 0;
    this->light.words[6] = 0;
    this->light.words[7] = 0;
    this->color.words[0] = ONE;
    this->color.words[1] = 0;
    this->color.words[2] = ONE;
    this->color.words[3] = 0;
    this->color.words[4] = ONE;
    this->color.words[5] = 0;
    this->color.words[6] = 0;
    this->color.words[7] = 0;
    lightsSetDirection0(this, &LIGHTS_DEFAULT_DIRECTION0);
    lightsSetDirection1(this, &LIGHTS_DEFAULT_DIRECTION1);
    lightsSetDirection2(this, &LIGHTS_DEFAULT_DIRECTION2);
    lightsSetColor0(this, &LIGHTS_DEFAULT_COLOR0);
    lightsSetColor1(this, &LIGHTS_DEFAULT_COLOR1);
    lightsSetColor2(this, &LIGHTS_DEFAULT_COLOR2);
    lightsSetBackColor(this, &LIGHTS_DEFAULT_BACK_COLOR);
    lightsSetGteColors(this);
}

/* Sets the color of light 0. */
void lightsSetColor0(Lights *this, const VECTOR *color) {
    this->color.m.m[0][0] = color->vx;
    this->color.m.m[1][0] = color->vy;
    this->color.m.m[2][0] = color->vz;
}

/* Sets the color of light 1. */
void lightsSetColor1(Lights *this, const VECTOR *color) {
    this->color.m.m[0][1] = color->vx;
    this->color.m.m[1][1] = color->vy;
    this->color.m.m[2][1] = color->vz;
}

/* Sets the color of light 2. */
void lightsSetColor2(Lights *this, const VECTOR *color) {
    this->color.m.m[0][2] = color->vx;
    this->color.m.m[1][2] = color->vy;
    this->color.m.m[2][2] = color->vz;
}

/* Turns a color component in 4.12 fixed point into 0 to 255. */
s32 convertColorComponent(s32 value) {
    value /= 16;
    if (value > 255) {
        value = 255;
    } else if (value < 0) {
        value = 0;
    }
    return value;
}

/* Sets the back color. */
void lightsSetBackColor(Lights *this, const VECTOR *color) {
    this->color.m.t[0] = convertColorComponent(color->vx);
    this->color.m.t[1] = convertColorComponent(color->vy);
    this->color.m.t[2] = convertColorComponent(color->vz);
}

/* Points light 0 in direction: its row of the light matrix is the unit
 * vector the other way, towards the light. */
void lightsSetDirection0(Lights *this, const VECTOR *direction) {
    VECTOR unit;

    vecNormalize(&unit, direction);
    this->light.m.m[0][0] = -unit.vx;
    this->light.m.m[0][1] = -unit.vy;
    this->light.m.m[0][2] = -unit.vz;
}

/* the defaults lightsReset gives the lights: the directions of lights 0, 1 and 2, their colors, then the back
 * color */
VECTOR LIGHTS_DEFAULT_DIRECTION0 __attribute__((section(".rodata"))) = { 0, 0x800, 0x1000, 0 };
VECTOR LIGHTS_DEFAULT_DIRECTION1 __attribute__((section(".rodata"))) = { 0x1000, 0, 0x800, 0 };
VECTOR LIGHTS_DEFAULT_DIRECTION2 __attribute__((section(".rodata"))) = { -0x1000, 0, 0x800, 0 };
VECTOR LIGHTS_DEFAULT_COLOR0 __attribute__((section(".rodata"))) = { 0x1000, 0x1000, 0x1000, 0 };
VECTOR LIGHTS_DEFAULT_COLOR1 __attribute__((section(".rodata"))) = { 0x800, 0x800, 0x800, 0 };
VECTOR LIGHTS_DEFAULT_COLOR2 __attribute__((section(".rodata"))) = { 0x800, 0x800, 0x800, 0 };
VECTOR LIGHTS_DEFAULT_BACK_COLOR __attribute__((section(".rodata"))) = { 0x400, 0x400, 0x400, 0 };

/* a zero vector, then the vectors that follow it in the same block: an origin and the axes and corners of the
 * light and sprite code */
VECTOR ZERO_VECTOR __attribute__((section(".rodata"))) = { 0, 0, 0, 0 };
VECTOR D_80010824 __attribute__((section(".rodata"))) = { 0, 0, 0, 0x1000 };
static const VECTOR D_80010834 = { 0xF000, 0, 0, 0x1000 };
static const VECTOR D_80010844 = { 0x1000, 0, 0, 0x1000 };
static const VECTOR D_80010854 = { 0, 0xF000, 0, 0x1000 };

VECTOR AXIS_Y __attribute__((section(".rodata"))) = { 0, 0x1000, 0, 0x1000 };
static const VECTOR D_80010874 = { 0, 0, 0xF000, 0x1000 };
VECTOR AXIS_Z __attribute__((section(".rodata"))) = { 0, 0, 0x1000, 0x1000 };

/* the corners of a square of side 2, centered, in 4.12 fixed point, then four more corners no code names */
SVECTOR SQUARE_CORNERS[4] __attribute__((section(".rodata"))) = {
    { -0x1000, -0x1000, 0, 0x1000 },
    { 0x1000, -0x1000, 0, 0x1000 },
    { -0x1000, 0x1000, 0, 0x1000 },
    { 0x1000, 0x1000, 0, 0x1000 },
};
static const SVECTOR D_80010B4[4] = {
    { 0x1000, 0, 0, 0 },
    { 0x1000, 0, 0, 0 },
    { 0x1000, 0, 0, 0 },
    { 0, 0, 0, 0 },
};

/* Points light 1 in direction (see lightsSetDirection0). */
void lightsSetDirection1(Lights *this, const VECTOR *direction) {
    VECTOR unit;

    vecNormalize(&unit, direction);
    this->light.m.m[1][0] = -unit.vx;
    this->light.m.m[1][1] = -unit.vy;
    this->light.m.m[1][2] = -unit.vz;
}

/* Points light 2 in direction (see lightsSetDirection0). */
void lightsSetDirection2(Lights *this, const VECTOR *direction) {
    VECTOR unit;

    vecNormalize(&unit, direction);
    this->light.m.m[2][0] = -unit.vx;
    this->light.m.m[2][1] = -unit.vy;
    this->light.m.m[2][2] = -unit.vz;
}

/* Loads the colors of the lights, the back color and the far color into the
 * GTE. C: the addiu that makes &this->color in $a0 for the macro, rather
 * than offsets from this in the loads, is what GCC emits. */
void lightsSetGteColors(Lights *this) {
    gte_loadLightColors(&this->color.m);
}

/* gte_mulMatrix with its product in the light matrix: the same column
 * packing, but the five words end in ctc2s to the light matrix (control
 * registers 8 to 12) rather than sws to m0. Written by hand, so it is one
 * fixed-register sequence; it belongs in engine/gte.h with the others. */
#define gte_mulLightMatrix(m0, m1) __asm__ volatile(                         \
    "lui $2, 0xFFFF\n\t"                                                     \
    "lw $8, 0(%0)\n\tlw $9, 4(%0)\n\tlw $10, 8(%0)\n\tlw $11, 12(%0)\n\t"    \
    "lw $12, 16(%0)\n\t"                                                     \
    "ctc2 $8, $0\n\tctc2 $9, $1\n\tctc2 $10, $2\n\tctc2 $11, $3\n\t"         \
    "ctc2 $12, $4\n\t"                                                       \
    "lhu $14, 0(%1)\n\tlw $3, 4(%1)\n\tlw $15, 12(%1)\n\t"                   \
    "and $3, $3, $2\n\tor $14, $14, $3\n\t"                                  \
    "mtc2 $14, $0\n\tmtc2 $15, $1\n\t"                                       \
    "nop\n\tnop\n\tcop2 0x486012\n\t"                                        \
    "lhu $14, 2(%1)\n\tlw $3, 8(%1)\n\tlhu $15, 14(%1)\n\t"                  \
    "sll $3, $3, 16\n\tor $14, $14, $3\n\t"                                  \
    "mfc2 $8, $9\n\tmfc2 $9, $10\n\tmfc2 $10, $11\n\t"                       \
    "mtc2 $14, $0\n\tmtc2 $15, $1\n\t"                                       \
    "nop\n\tnop\n\tcop2 0x486012\n\t"                                        \
    "andi $8, $8, 0xFFFF\n\tsll $9, $9, 16\n\tandi $10, $10, 0xFFFF\n\t"     \
    "lhu $14, 4(%1)\n\tlw $3, 8(%1)\n\tlw $15, 16(%1)\n\t"                   \
    "and $3, $3, $2\n\tor $14, $14, $3\n\t"                                  \
    "mfc2 $11, $9\n\tmfc2 $12, $10\n\tmfc2 $13, $11\n\t"                     \
    "mtc2 $14, $0\n\tmtc2 $15, $1\n\t"                                       \
    "nop\n\tnop\n\tcop2 0x486012\n\t"                                        \
    "sll $11, $11, 16\n\tandi $12, $12, 0xFFFF\n\tsll $13, $13, 16\n\t"      \
    "or $8, $11, $8\n\tor $10, $13, $10\n\t"                                 \
    "mfc2 $13, $9\n\tmfc2 $14, $10\n\tmfc2 $15, $11\n\t"                     \
    "andi $13, $13, 0xFFFF\n\tsll $14, $14, 16\n\t"                          \
    "or $13, $13, $9\n\tor $14, $14, $12\n\t"                                \
    "ctc2 $8, $8\n\tctc2 $13, $9\n\tctc2 $14, $10\n\t"                       \
    "ctc2 $10, $11\n\tctc2 $15, $12"                                         \
    : : "r"(m0), "r"(m1)                                                     \
    : "$2", "$3", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15")

/* Sets the GTE's light matrix to light times rotation. Written by hand: the
 * whole body is one fixed-register sequence (gte_mulMatrix's column packing,
 * ending in ctc2s to the light matrix instead of sws), with nothing a
 * compiler chose around it. */
void setGteLightMatrix(MATRIX *light, MATRIX *rotation) {
    gte_mulLightMatrix(light, rotation);
}
