#include "common.h"
#include "engine/gfx/prim/build_line_f4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct LineF4Shape {
    u32 flags;
    SVECTOR *corners[4];
    u32 color;
} LineF4Shape;

#define LINE_F4_CODE 0x4C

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
    gte_rotTransPers();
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
            color |= (LINE_F4_CODE | PRIM_RAW_TEXTURE | ((s->flags >> 2) & PRIM_SEMI_TRANS)) << 24;
        } while (0);
    } else {
        do {
            color |= (LINE_F4_CODE | ((s->flags >> 2) & (PRIM_RAW_TEXTURE | PRIM_SEMI_TRANS))) << 24;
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
