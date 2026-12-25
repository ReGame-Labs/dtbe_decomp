#include "common.h"
#include "engine/gfx/prim/build_line_f4.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct LineF4Shape {
    u32 flags;
    SVECTOR *corners[4];
    u32 color;
} LineF4Shape;

#define LINE_F4_CODE 0x4C
#define PRIM_RAW 1
#define PRIM_SEMI 2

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
#define gte_stsxy3_f4a(p) __asm__ volatile(                              \
    "swc2 $12, 8(%0)\n\tswc2 $13, 12(%0)\n\tswc2 $14, 16(%0)"            \
    : : "r"(p) : "memory")
#define gte_stsxy1_f4b(p) __asm__ volatile(                              \
    "swc2 $14, 20(%0)"                                                    \
    : : "r"(p) : "memory")

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Projects a shape's four vertices into a LINE_F4 packet and adds it, plus
 * its DR_TPAGE when semi-transparent, to the ordering table. */
void *buildLineF4(void *shape, void *packet, u_long *ot, s32 shift) {
    LineF4Shape *s = (LineF4Shape *)shape;
    u32 color;
    u32 flags;
    s32 flag;
    s32 otz;
    void *next;

    gte_loadV4Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_f4a((LINE_F4 *)packet);
    gte_loadV4Last();
    gte_rotTransPers4();
    gte_stsxy1_f4b((LINE_F4 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((LINE_F4 *)packet, inline_fn(6));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (LINE_F4_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (LINE_F4_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((LINE_F4 *)packet)->r0 = color; } while (0);
    ((LINE_F4 *)packet)->pad = 0x55555555;
    AddPrim(ot, (LINE_F4 *)packet);
    next = (void *)((LINE_F4 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((LINE_F4 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((LINE_F4 *)packet + 1));
        return (void *)((DR_TPAGE *)((LINE_F4 *)packet + 1) + 1);
    }
    return next;
}
