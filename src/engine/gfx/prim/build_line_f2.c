#include "common.h"
#include "engine/gfx/prim/build_line_f2.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct LineF2Shape {
    u32 flags;
    SVECTOR *ends[2];
    u32 color;
} LineF2Shape;

#define LINE_F2_CODE 0x40

#define cseBarrier() __asm__ volatile("")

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
    cseBarrier();
    gte_getFlag(flag);
    depth >>= 3;
    cseBarrier();
    if (flag < 0) {
        return packet;
    }
    ot += depth >> shift;
    setlen((LINE_F2 *)packet, inline_fn(3));
    color = s->color & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (LINE_F2_CODE | PRIM_RAW_TEXTURE | ((s->flags >> 2) & PRIM_SEMI_TRANS)) << 24;
        } while (0);
    } else {
        do {
            color |= (LINE_F2_CODE | ((s->flags >> 2) & (PRIM_RAW_TEXTURE | PRIM_SEMI_TRANS))) << 24;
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
