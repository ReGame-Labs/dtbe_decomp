#ifndef DTBE_GFX_PRIM_ALLOC_POLY_F3_H
#define DTBE_GFX_PRIM_ALLOC_POLY_F3_H

/* Taking a POLY_F3, a POLY_G4 or a POLY_GT4 from the frame's primitive buffer. */

#include "common.h"
#include <libgpu.h>

EXTERN_C_BEGIN

/* A POLY_G4 as words, to set each corner's color and position a word at a time. */
typedef struct PolyG4Words {
    /* 0x00 */ u_long tag;
    /* 0x04 */ u32 rgbCode0; /* the first color, then the primitive's code */
    /* 0x08 */ u32 xy0;      /* y in the high half */
    /* 0x0C */ u32 rgb1;
    /* 0x10 */ u32 xy1;
    /* 0x14 */ u32 rgb2;
    /* 0x18 */ u32 xy2;
    /* 0x1C */ u32 rgb3;
    /* 0x20 */ u32 xy3;
} PolyG4Words;

/* A POLY_GT4 with its colors as words (each corner's color and the pad byte after it), to set a color at a time. */
typedef struct PolyGT4Words {
    /* 0x00 */ u_long tag;
    /* 0x04 */ u32 rgbCode0; /* the first color, then the primitive's code */
    /* 0x08 */ s16 x0, y0;
    /* 0x0C */ u8 u0, v0;
    /* 0x0E */ u16 clut;
    /* 0x10 */ u32 rgb1;
    /* 0x14 */ s16 x1, y1;
    /* 0x18 */ u8 u1, v1;
    /* 0x1A */ u16 tpage;
    /* 0x1C */ u32 rgb2;
    /* 0x20 */ s16 x2, y2;
    /* 0x24 */ u8 u2, v2;
    /* 0x26 */ u16 pad2;
    /* 0x28 */ u32 rgb3;
    /* 0x2C */ s16 x3, y3;
    /* 0x30 */ u8 u3, v3;
    /* 0x32 */ u16 pad3;
} PolyGT4Words;

POLY_F3 *allocPolyF3(void);
POLY_G4 *allocPolyG4(void);
POLY_GT4 *allocPolyGT4(void);

EXTERN_C_END

#endif /* DTBE_GFX_PRIM_ALLOC_POLY_F3_H */
