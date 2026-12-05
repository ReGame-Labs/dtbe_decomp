#ifndef DTBE_GFX_LIGHTS_H
#define DTBE_GFX_LIGHTS_H

/* The three lights of a scene, as the GTE takes them: their directions and colors. */

#include "common.h"
#include <libgte.h>
#include "engine/math/matrix.h"

EXTERN_C_BEGIN

/* The three lights of a scene, as the GTE takes them. */
typedef struct {
    /* 0x00 */ MatrixWords light; /* the direction of light i in row i */
    /* 0x20 */ MatrixWords color; /* the color of light i in column i, the
                                   * back color (0 to 255) in t */
} Lights;

/* the defaults lightsReset gives the lights: the directions of lights 0,
 * 1 and 2, their colors, then the back color */
extern VECTOR LIGHTS_DEFAULT_DIRECTION0;
extern VECTOR LIGHTS_DEFAULT_DIRECTION1;
extern VECTOR LIGHTS_DEFAULT_DIRECTION2;
extern VECTOR LIGHTS_DEFAULT_COLOR0;
extern VECTOR LIGHTS_DEFAULT_COLOR1;
extern VECTOR LIGHTS_DEFAULT_COLOR2;
extern VECTOR LIGHTS_DEFAULT_BACK_COLOR;
/* a zero vector, right after LIGHTS_DEFAULT_BACK_COLOR (its rodata block runs
 * on with 0x40 bytes no code names); the battle code reads it as a VECTOR
 * (Particle_initById, Fighter_getNodePosition), and the calls that take a
 * Vec3 read its first three words through a cast */
extern VECTOR ZERO_VECTOR;
/* the next zero vector in the same block: an origin (Fight_showContinue's fighter position, a node offset of
 * Holydramon) */
extern VECTOR D_80010824;
/* the unit y and z axes, in 4.12 fixed point */
extern VECTOR AXIS_Y; /* the y axis */
extern VECTOR AXIS_Z; /* the z axis */
/* the corners of a square of side 2, centered, in 4.12 fixed point (spriteAnimBuildShape's shape) */
extern SVECTOR SQUARE_CORNERS[4];

void lightsReset(Lights *lights);
void lightsSetColor0(Lights *lights, const VECTOR *color);
void lightsSetColor1(Lights *lights, const VECTOR *color);
void lightsSetColor2(Lights *lights, const VECTOR *color);
s32 convertColorComponent(s32 value);
void lightsSetBackColor(Lights *lights, const VECTOR *color);
void lightsSetDirection0(Lights *lights, const VECTOR *direction);

void lightsSetDirection1(Lights *lights, const VECTOR *direction);
void lightsSetDirection2(Lights *lights, const VECTOR *direction);
void lightsSetGteColors(Lights *lights);
void setGteLightMatrix(MATRIX *light, MATRIX *rotation);

EXTERN_C_END

#endif /* DTBE_GFX_LIGHTS_H */
