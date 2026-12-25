#include "common.h"
#include "engine/gfx/prim/build_line_f3.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct LineF3Shape {
    u32 flags;
    SVECTOR *corners[3];
    u32 color;
} LineF3Shape;

typedef struct PolyFT3Shape {
    u32 flags;
    SVECTOR *corners[3];
    u32 color;
    u32 uv0;
    u32 uv1;
    u32 uv2;
} PolyFT3Shape;

#define LINE_F3_CODE 0x48
#define POLY_G4_CODE 0x38
#define POLY_FT3_CODE 0x24
#define POLY_G3_CODE 0x30
#define PRIM_RAW 1
#define PRIM_SEMI 2

#define gte_loadV3Array(c) __asm__ volatile(                             \
    "lw $8, 0(%0)\n\tlw $9, 4(%0)\n\tlw $10, 8(%0)\n\t"                  \
    "lwc2 $0, 0($8)\n\tlwc2 $1, 4($8)\n\t"                               \
    "lwc2 $2, 0($9)\n\tlwc2 $3, 4($9)\n\t"                               \
    "lwc2 $4, 0($10)\n\tlwc2 $5, 4($10)"                                 \
    : : "r"(c) : "$8", "$9", "$10")
#define gte_loadV4Array(c) __asm__ volatile(                             \
    "lw $8, 0(%0)\n\tlw $9, 4(%0)\n\tlw $10, 8(%0)\n\tlw $11, 12(%0)\n\t" \
    "lwc2 $0, 0($8)\n\tlwc2 $1, 4($8)\n\t"                               \
    "lwc2 $2, 0($9)\n\tlwc2 $3, 4($9)\n\t"                               \
    "lwc2 $4, 0($10)\n\tlwc2 $5, 4($10)"                                 \
    : : "r"(c) : "$8", "$9", "$10", "$11")
#define gte_loadV4Last() __asm__ volatile(                               \
    "lwc2 $0, 0($11)\n\tlwc2 $1, 4($11)")
#define gte_rotTransPers4() __asm__ volatile("nop\n\tnop\n\tcop2 0x180001")
#define gte_avsz3() __asm__ volatile("nop\n\tnop\n\tcop2 0x158002D")
#define gte_getFlag(r) __asm__ volatile("cfc2 %0, $31" : "=r"(r))
#define gte_getOtz(r) __asm__ volatile("mfc2 %0, $7" : "=r"(r))
#define gte_stsxy3_f3(p) __asm__ volatile(                               \
    "swc2 $12, 8(%0)\n\tswc2 $13, 12(%0)\n\tswc2 $14, 16(%0)"            \
    : : "r"(p) : "memory")
#define gte_stsxy3_g3(p) __asm__ volatile(                               \
    "swc2 $12, 8(%0)\n\tswc2 $13, 16(%0)\n\tswc2 $14, 24(%0)"            \
    : : "r"(p) : "memory")
#define gte_stsxy3_ft3(p) __asm__ volatile(                              \
    "swc2 $12, 8(%0)\n\tswc2 $13, 16(%0)\n\tswc2 $14, 24(%0)"            \
    : : "r"(p) : "memory")
#define gte_stsxy3_g4a(p) __asm__ volatile(                              \
    "swc2 $12, 8(%0)\n\tswc2 $13, 16(%0)\n\tswc2 $14, 24(%0)"            \
    : : "r"(p) : "memory")
#define gte_stsxy1_g4b(p) __asm__ volatile(                              \
    "swc2 $14, 32(%0)"                                                    \
    : : "r"(p) : "memory")

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Projects a shape's three vertices into a LINE_F3 packet and adds it, plus
 * its DR_TPAGE when semi-transparent, to the ordering table. */
void *buildLineF3(void *shape, void *packet, u_long *ot, s32 shift) {
    LineF3Shape *s = (LineF3Shape *)shape;
    u32 color;
    u32 flags;
    s32 flag;
    s32 otz;
    void *next;

    gte_loadV3Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_f3((LINE_F3 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((LINE_F3 *)packet, inline_fn(5));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (LINE_F3_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (LINE_F3_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((LINE_F3 *)packet)->r0 = color; } while (0);
    ((LINE_F3 *)packet)->pad = 0x55555555;
    AddPrim(ot, (LINE_F3 *)packet);
    next = (void *)((LINE_F3 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((LINE_F3 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((LINE_F3 *)packet + 1));
        return (void *)((DR_TPAGE *)((LINE_F3 *)packet + 1) + 1);
    }
    return next;
}

/* Projects a shape's four vertices into a POLY_G4 packet and adds it, plus
 * its DR_TPAGE when semi-transparent, to the ordering table. */
void *buildPolyG4(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyG4Shape *s = (PolyG4Shape *)shape;
    u32 color;
    u32 r1;
    u32 r2;
    u32 r3;
    u32 flags;
    s32 flag;
    s32 otz;
    void *next;

    gte_loadV4Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_g4a((POLY_G4 *)packet);
    gte_loadV4Last();
    gte_rotTransPers4();
    gte_stsxy1_g4b((POLY_G4 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((POLY_G4 *)packet, inline_fn(8));
    color = s->colors[0] & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_G4_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_G4_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((POLY_G4 *)packet)->r0 = color; } while (0);
    r1 = s->colors[1];
    r2 = s->colors[2];
    r3 = s->colors[3];
    AddPrim(ot, (POLY_G4 *)packet);
    *(u32 *)&((POLY_G4 *)packet)->r1 = r1;
    *(u32 *)&((POLY_G4 *)packet)->r2 = r2;
    *(u32 *)&((POLY_G4 *)packet)->r3 = r3;
    next = (void *)((POLY_G4 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((POLY_G4 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((POLY_G4 *)packet + 1));
        return (void *)((DR_TPAGE *)((POLY_G4 *)packet + 1) + 1);
    }
    return next;
}

/* Projects a shape's three vertices into a POLY_FT3 packet and adds it to the
 * ordering table. */
void *buildPolyFT3(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyFT3Shape *s = (PolyFT3Shape *)shape;
    u32 color;
    u32 uv0;
    u32 uv1;
    u32 uv2;
    u32 *uvp;
    s32 flag;
    s32 otz;

    gte_loadV3Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_ft3((POLY_FT3 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((POLY_FT3 *)packet, inline_fn(7));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        color |= (POLY_FT3_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
    } else {
        color |= (POLY_FT3_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
    }
    do { *(u32 *)&((POLY_FT3 *)packet)->r0 = color; } while (0);
    uv0 = s->uv0;
    uv1 = s->uv1;
    uv2 = s->uv2;
    AddPrim(ot, (POLY_FT3 *)packet);
    uvp = (u32 *)&((POLY_FT3 *)packet)->u0;
    *uvp = uv0;
    *(u32 *)&((POLY_FT3 *)packet)->u1 = uv1;
    *(u32 *)&((POLY_FT3 *)packet)->u2 = uv2;
    return (POLY_FT3 *)packet + 1;
}

/* Projects a shape's three vertices into a POLY_G3 packet and adds it, plus
 * its DR_TPAGE when semi-transparent, to the ordering table. */
void *buildPolyG3(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyG3Shape *s = (PolyG3Shape *)shape;
    u32 color;
    u32 r1;
    u32 r2;
    u32 flags;
    s32 flag;
    s32 otz;
    void *next;

    gte_loadV3Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_g3((POLY_G3 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((POLY_G3 *)packet, inline_fn(6));
    color = s->colors[0] & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_G3_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_G3_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((POLY_G3 *)packet)->r0 = color; } while (0);
    r1 = s->colors[1];
    r2 = s->colors[2];
    AddPrim(ot, (POLY_G3 *)packet);
    *(u32 *)&((POLY_G3 *)packet)->r1 = r1;
    *(u32 *)&((POLY_G3 *)packet)->r2 = r2;
    next = (void *)((POLY_G3 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((POLY_G3 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((POLY_G3 *)packet + 1));
        return (void *)((DR_TPAGE *)((POLY_G3 *)packet + 1) + 1);
    }
    return next;
}
