#include "common.h"
#include "engine/gfx/prim/build_line_g2.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct PolyFT4Shape {
    u32 flags;
    SVECTOR *corners[4];
    u32 color;
    u32 uv[4];
} PolyFT4Shape;

extern RECT DEFAULT_TEX_WINDOW[];

#define LINE_G2_CODE 0x50
#define POLY_FT4_CODE 0x2C
#define POLY_GT4_CODE 0x3C
#define PRIM_RAW 1
#define PRIM_SEMI 2

#define gte_loadV2Array(c) __asm__ volatile(                             \
    "lw $8, 0(%0)\n\tlw $9, 4(%0)\n\t"                                   \
    "mtc2 $0, $4\n\tmtc2 $0, $5\n\t"                                     \
    "lwc2 $0, 0($8)\n\tlwc2 $1, 4($8)\n\t"                               \
    "lwc2 $2, 0($9)\n\tlwc2 $3, 4($9)"                                   \
    : : "r"(c) : "$8", "$9")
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
#define gte_getSz12(r1, r2) __asm__ volatile("mfc2 %1, $17\n\tmfc2 %0, $18" : "=r"(r1), "=r"(r2))
#define gte_stsxy2_g2(p) __asm__ volatile(                               \
    "swc2 $12, 8(%0)\n\tswc2 $13, 16(%0)"                                \
    : : "r"(p) : "memory")
#define gte_stsxy3_ft4a(p) __asm__ volatile(                             \
    "swc2 $12, 8(%0)\n\tswc2 $13, 16(%0)\n\tswc2 $14, 24(%0)"            \
    : : "r"(p) : "memory")
#define gte_stsxy1_ft4b(p) __asm__ volatile(                             \
    "swc2 $14, 32(%0)"                                                    \
    : : "r"(p) : "memory")
#define gte_stsxy3_gt4a(p) __asm__ volatile(                             \
    "swc2 $12, 8(%0)\n\tswc2 $13, 0x14(%0)\n\tswc2 $14, 0x20(%0)"        \
    : : "r"(p) : "memory")
#define gte_stsxy1_gt4b(p) __asm__ volatile(                             \
    "swc2 $14, 0x2C(%0)"                                                 \
    : : "r"(p) : "memory")

#define barrier() __asm__ volatile("")
#define pin_var(x) __asm__ volatile("" : "+r"(x))

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Builds a Gouraud LINE_G2 packet and adds it, plus its DR_TPAGE when
 * semi-transparent, to the ordering table. */
void *buildLineG2(void *shape, void *packet, u_long *ot, s32 shift) {
    LineG2Shape *s = (LineG2Shape *)shape;
    u32 color;
    u32 r1;
    u32 flags;
    s32 flag;
    s32 sz1;
    s32 sz2;
    s32 depth;
    void *next;

    gte_loadV2Array(s->ends);
    gte_rotTransPers3();
    gte_getSz12(sz2, sz1);
    gte_stsxy2_g2((LINE_G2 *)packet);
    depth = sz1 + sz2;
    barrier();
    gte_getFlag(flag);
    depth >>= 3;
    barrier();
    if (flag < 0) {
        return packet;
    }
    ot += depth >> shift;
    setlen((LINE_G2 *)packet, inline_fn(4));
    color = s->colors[0] & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (LINE_G2_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (LINE_G2_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((LINE_G2 *)packet)->r0 = color; } while (0);
    r1 = s->colors[1];
    do { AddPrim(ot, (LINE_G2 *)packet); } while (0);
    *(u32 *)&((LINE_G2 *)packet)->r1 = r1;
    next = (void *)((LINE_G2 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((LINE_G2 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((LINE_G2 *)packet + 1));
        return (void *)((DR_TPAGE *)((LINE_G2 *)packet + 1) + 1);
    }
    return next;
}

/* Projects a textured quad into a POLY_FT4 packet and adds it to the ordering
 * table. */
void *buildPolyFT4(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyFT4Shape *s = (PolyFT4Shape *)shape;
    u32 color;
    u32 u0;
    u32 u1;
    u32 u2;
    u32 u3;
    s32 flag;
    s32 otz;

    gte_loadV4Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_ft4a((POLY_FT4 *)packet);
    gte_loadV4Last();
    gte_rotTransPers4();
    gte_stsxy1_ft4b((POLY_FT4 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((POLY_FT4 *)packet, inline_fn(9));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_FT4_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_FT4_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((POLY_FT4 *)packet)->r0 = color; } while (0);
    u0 = s->uv[0];
    u1 = s->uv[1];
    u2 = s->uv[2];
    u3 = s->uv[3];
    *(u32 *)&((POLY_FT4 *)packet)->u0 = u0;
    *(u32 *)&((POLY_FT4 *)packet)->u1 = u1;
    *(u32 *)&((POLY_FT4 *)packet)->u2 = u2;
    *(u32 *)&((POLY_FT4 *)packet)->u3 = u3;
    AddPrim(ot, (POLY_FT4 *)packet);
    return (POLY_FT4 *)packet + 1;
}

/* Builds a POLY_FT4 between two DR_TWINs: the default texture window, the
 * POLY_FT4, then the window tw. */
void *buildPolyFT4Windowed(void *shape, void *packet, u_long *ot, s32 shift, RECT *tw) {
    PolyFT4Shape *s = (PolyFT4Shape *)shape;
    DR_TWIN *twin = (DR_TWIN *)packet;
    POLY_FT4 *poly = (POLY_FT4 *)(twin + 1);
    u32 color;
    u32 u0;
    u32 u1;
    u32 u2;
    u32 u3;
    s32 flag;
    s32 otz;
    RECT def;
    DR_TWIN *twin2;

    gte_loadV4Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_ft4a(poly);
    gte_loadV4Last();
    gte_rotTransPers4();
    gte_stsxy1_ft4b(poly);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return poly;
    }
    ot += otz >> shift;
    def = DEFAULT_TEX_WINDOW[0];
    setTexWindow(twin, &def);
    AddPrim(ot, twin);
    setlen(poly, inline_fn(9));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_FT4_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_FT4_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&poly->r0 = color; } while (0);
    u0 = s->uv[0];
    u1 = s->uv[1];
    u2 = s->uv[2];
    u3 = s->uv[3];
    *(u32 *)&poly->u0 = u0;
    *(u32 *)&poly->u1 = u1;
    *(u32 *)&poly->u2 = u2;
    *(u32 *)&poly->u3 = u3;
    AddPrim(ot, poly);
    twin2 = (DR_TWIN *)(poly + 1);
    setlen((DR_TWIN *)(poly + 1), 2);
    ((u_long *)((DR_TWIN *)(poly + 1)))[1] = _get_tw(tw);
    ((u_long *)twin2)[2] = 0;
    AddPrim(ot, twin2);
    return twin2 + 1;
}

/* Projects a textured, Gouraud-shaded quad into a POLY_GT4 packet and adds it
 * to the ordering table. */
void *buildPolyGT4(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyGT4Shape *s = (PolyGT4Shape *)shape;
    SVECTOR **corners = s->corners;
    POLY_GT4 *poly = (POLY_GT4 *)packet;
    u32 color;
    u32 u0;
    u32 r1;
    u32 u1;
    u32 r2;
    s32 flag;
    s32 otz;

    pin_var(s);
    gte_loadV4Array(corners);
    pin_var(poly);
    gte_rotTransPers3();
    gte_stsxy3_gt4a(poly);
    gte_loadV4Last();
    gte_rotTransPers4();
    gte_stsxy1_gt4b(poly);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return poly;
    }
    ot += otz >> shift;
    setlen(poly, inline_fn(12));
    color = s->colors[0] & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_GT4_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_GT4_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&poly->r0 = color; } while (0);
    u0 = *(u32 *)&s->u0;
    r1 = s->colors[1];
    u1 = *(u32 *)&s->u1;
    r2 = s->colors[2];
    *(u32 *)&poly->u0 = u0;
    *(u32 *)&poly->r1 = r1;
    *(u32 *)&poly->u1 = u1;
    *(u32 *)&poly->r2 = r2;
    u0 = *(u32 *)&s->u2;
    r1 = s->colors[3];
    u1 = *(u32 *)&s->u3;
    AddPrim(ot, poly);
    *(u32 *)&poly->u2 = u0;
    *(u32 *)&poly->r3 = r1;
    *(u32 *)&poly->u3 = u1;
    return poly + 1;
}
