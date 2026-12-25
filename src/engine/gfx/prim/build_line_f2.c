#include "common.h"
#include "engine/gfx/prim/build_line_f2.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct LineF2Shape {
    u32 flags;
    SVECTOR *ends[2];
    u32 color;
} LineF2Shape;

#define LINE_F2_CODE 0x40
#define PRIM_RAW 1
#define PRIM_SEMI 2

#define gte_loadV2Array(c) __asm__ volatile(                             \
    "lw $8, 0(%0)\n\tlw $9, 4(%0)\n\t"                                   \
    "mtc2 $0, $4\n\tmtc2 $0, $5\n\t"                                     \
    "lwc2 $0, 0($8)\n\tlwc2 $1, 4($8)\n\t"                               \
    "lwc2 $2, 0($9)\n\tlwc2 $3, 4($9)"                                   \
    : : "r"(c) : "$8", "$9")
#define gte_getFlag(r) __asm__ volatile("cfc2 %0, $31" : "=r"(r))
#define gte_getSz12(r1, r2) __asm__ volatile("mfc2 %1, $17\n\tmfc2 %0, $18" : "=r"(r1), "=r"(r2))
#define gte_stsxy2_f2(p) __asm__ volatile(                               \
    "swc2 $12, 8(%0)\n\tswc2 $13, 12(%0)"                                \
    : : "r"(p) : "memory")

#define barrier() __asm__ volatile("")

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Projects a line into a LINE_F2 packet and adds it, plus its DR_TPAGE when
 * semi-transparent, to the ordering table. */
void *buildLineF2(void *shape, void *packet, u_long *ot, s32 shift) {
    LineF2Shape *s = (LineF2Shape *)shape;
    u32 color;
    u32 flags;
    s32 sz1;
    s32 sz2;
    s32 depth;
    s32 flag;
    void *next;

    gte_loadV2Array(s->ends);
    gte_rotTransPers3();
    gte_getSz12(sz2, sz1);
    gte_stsxy2_f2((LINE_F2 *)packet);
    depth = sz1 + sz2;
    barrier();
    gte_getFlag(flag);
    depth >>= 3;
    barrier();
    if (flag < 0) {
        return packet;
    }
    ot += depth >> shift;
    setlen((LINE_F2 *)packet, inline_fn(3));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (LINE_F2_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (LINE_F2_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
        } while (0);
    }
    do { *(u32 *)&((LINE_F2 *)packet)->r0 = color; } while (0);
    AddPrim(ot, (LINE_F2 *)packet);
    next = (void *)((LINE_F2 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((LINE_F2 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((LINE_F2 *)packet + 1));
        return (void *)((DR_TPAGE *)((LINE_F2 *)packet + 1) + 1);
    }
    return next;
}
