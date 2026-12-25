#include "common.h"
#include "engine/gfx/prim/build_poly_f3.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct PolyF3Shape {
    u32 flags;
    SVECTOR *corners[3];
    u32 color;
} PolyF3Shape;

#define POLY_F3_CODE 0x20
#define PRIM_RAW 1
#define PRIM_SEMI 2

#define gte_loadV3Array(c) __asm__ volatile(                             \
    "lw $8, 0(%0)\n\tlw $9, 4(%0)\n\tlw $10, 8(%0)\n\t"                  \
    "lwc2 $0, 0($8)\n\tlwc2 $1, 4($8)\n\t"                               \
    "lwc2 $2, 0($9)\n\tlwc2 $3, 4($9)\n\t"                               \
    "lwc2 $4, 0($10)\n\tlwc2 $5, 4($10)"                                 \
    : : "r"(c) : "$8", "$9", "$10")
#define gte_avsz3() __asm__ volatile("nop\n\tnop\n\tcop2 0x158002D")
#define gte_getFlag(r) __asm__ volatile("cfc2 %0, $31" : "=r"(r))
#define gte_getOtz(r) __asm__ volatile("mfc2 %0, $7" : "=r"(r))
#define gte_stsxy3_f3(p) __asm__ volatile(                               \
    "swc2 $12, 8(%0)\n\tswc2 $13, 12(%0)\n\tswc2 $14, 16(%0)"            \
    : : "r"(p) : "memory")

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Projects a flat triangle into a POLY_F3 packet and adds it, plus its
 * DR_TPAGE when semi-transparent, to the ordering table. */
void *buildPolyF3(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyF3Shape *s = (PolyF3Shape *)shape;
    u32 color;
    u32 flags;
    s32 flag;
    s32 otz;
    void *next;

    gte_loadV3Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_f3((POLY_F3 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((POLY_F3 *)packet, inline_fn(4));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_F3_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_F3_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((POLY_F3 *)packet)->r0 = color; } while (0);
    AddPrim(ot, (POLY_F3 *)packet);
    next = (void *)((POLY_F3 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((POLY_F3 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((POLY_F3 *)packet + 1));
        return (void *)((DR_TPAGE *)((POLY_F3 *)packet + 1) + 1);
    }
    return next;
}
