#include "common.h"
#include "engine/gfx/prim/build_poly_f4.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct PolyF4Shape {
    u32 flags;
    SVECTOR *corners[4];
    u32 color;
} PolyF4Shape;

typedef struct TileShape {
    u32 flags;
    SVECTOR *corner;
    u32 color;
    u32 wh;
} TileShape;

#define POLY_F4_CODE 0x28
#define TILE_CODE 0x60
#define PRIM_RAW 1
#define PRIM_SEMI 2

#define gte_loadV4Array(c) __asm__ volatile(                             \
    "lw $8, 0(%0)\n\tlw $9, 4(%0)\n\tlw $10, 8(%0)\n\tlw $11, 12(%0)\n\t" \
    "lwc2 $0, 0($8)\n\tlwc2 $1, 4($8)\n\t"                               \
    "lwc2 $2, 0($9)\n\tlwc2 $3, 4($9)\n\t"                               \
    "lwc2 $4, 0($10)\n\tlwc2 $5, 4($10)"                                 \
    : : "r"(c) : "$8", "$9", "$10", "$11")
#define gte_loadV0(p) __asm__ volatile(                                  \
    "lwc2 $0, 0(%0)\n\tlwc2 $1, 4(%0)"                                   \
    : : "r"(p))
#define gte_loadV4Last() __asm__ volatile(                               \
    "lwc2 $0, 0($11)\n\tlwc2 $1, 4($11)")
#define gte_rotTransPers() __asm__ volatile("nop\n\tnop\n\tcop2 0x180001")
#define gte_avsz3() __asm__ volatile("nop\n\tnop\n\tcop2 0x158002D")
#define gte_getFlag(r) __asm__ volatile("cfc2 %0, $31" : "=r"(r))
#define gte_getOtz(r) __asm__ volatile("mfc2 %0, $7" : "=r"(r))
#define gte_getSz3(r) __asm__ volatile("mfc2 %0, $19" : "=r"(r))
#define gte_stsxy4_f4a(p) __asm__ volatile(                              \
    "swc2 $12, 8(%0)\n\tswc2 $13, 12(%0)\n\tswc2 $14, 16(%0)"            \
    : : "r"(p) : "memory")
#define gte_stsxy4_f4b(p) __asm__ volatile(                              \
    "swc2 $14, 20(%0)"                                                    \
    : : "r"(p) : "memory")
#define gte_stsxy1_tile(p) __asm__ volatile(                             \
    "swc2 $14, 8(%0)"                                                    \
    : : "r"(p) : "memory")

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Projects a shape's four vertices into a POLY_F4 packet and adds it, plus
 * its DR_TPAGE when semi-transparent, to the ordering table. */
void *buildPolyF4(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyF4Shape *s = (PolyF4Shape *)shape;
    u32 color;
    u32 flags;
    s32 flag;
    s32 otz;
    void *next;

    gte_loadV4Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy4_f4a((POLY_F4 *)packet);
    gte_loadV4Last();
    gte_rotTransPers();
    gte_stsxy4_f4b((POLY_F4 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((POLY_F4 *)packet, inline_fn(5));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_F4_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_F4_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((POLY_F4 *)packet)->r0 = color; } while (0);
    AddPrim(ot, (POLY_F4 *)packet);
    next = (void *)((POLY_F4 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((POLY_F4 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((POLY_F4 *)packet + 1));
        return (void *)((DR_TPAGE *)((POLY_F4 *)packet + 1) + 1);
    }
    return next;
}

/* Projects a shape's vertex into a TILE and adds it, plus its DR_TPAGE when
 * semi-transparent, to the ordering table. */
void *buildTile(void *shape, void *packet, u_long *ot, s32 shift) {
    TileShape *s = (TileShape *)shape;
    u32 color;
    u32 flags;
    s32 flag;
    s32 sz;
    u32 wh;
    void *next;

    gte_loadV0(s->corner);
    gte_rotTransPers();
    gte_stsxy1_tile((TILE *)packet);
    gte_getFlag(flag);
    gte_getSz3(sz);
    if (flag < 0) {
        return packet;
    }
    ot += sz >> shift;
    setlen((TILE *)packet, inline_fn(3));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (TILE_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (TILE_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((TILE *)packet)->r0 = color; } while (0);
    wh = s->wh;
    do { AddPrim(ot, (TILE *)packet); } while (0);
    *(u32 *)&((TILE *)packet)->w = wh;
    next = (void *)((TILE *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((TILE *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((TILE *)packet + 1));
        return (void *)((DR_TPAGE *)((TILE *)packet + 1) + 1);
    }
    return next;
}
