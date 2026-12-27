#include "common.h"
#include "engine/gfx/prim/build_line_g3.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct LineG3Shape {
    u32 flags;
    SVECTOR *corners[3];
    u32 colors[3];
} LineG3Shape;

#define LINE_G3_CODE 0x58

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Projects a shape's three vertices into a LINE_G3 packet and adds it, plus
 * its DR_TPAGE when semi-transparent, to the ordering table. */
void *buildLineG3(void *shape, void *packet, u_long *ot, s32 shift) {
    LineG3Shape *s = (LineG3Shape *)shape;
    u32 color;
    u32 r1;
    u32 r2;
    u32 flags;
    s32 flag;
    s32 otz;
    void *next;

    gte_loadV3Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_g3((LINE_G3 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((LINE_G3 *)packet, inline_fn(7));
    color = s->colors[0] & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (LINE_G3_CODE | PRIM_RAW_TEXTURE | ((s->flags >> 2) & PRIM_SEMI_TRANS)) << 24;
        } while (0);
    } else {
        do {
            color |= (LINE_G3_CODE | ((s->flags >> 2) & (PRIM_RAW_TEXTURE | PRIM_SEMI_TRANS))) << 24;
        } while (0);
    }
    do { *(u32 *)&((LINE_G3 *)packet)->r0 = color; } while (0);
    r1 = s->colors[1];
    r2 = s->colors[2];
    *(u32 *)&((LINE_G3 *)packet)->r1 = r1;
    ((LINE_G3 *)packet)->pad = 0x55555555;
    *(u32 *)&((LINE_G3 *)packet)->r2 = r2;
    ((LINE_G3 *)packet)->p2 = 0;
    AddPrim(ot, (LINE_G3 *)packet);
    next = (void *)((LINE_G3 *)packet + 1);
    flags = s->flags;
    if (flags & 8) {
        setDrawTPage((DR_TPAGE *)((LINE_G3 *)packet + 1), 0, 1, (flags & 3) << 5);
        AddPrim(ot, (DR_TPAGE *)((LINE_G3 *)packet + 1));
        return (void *)((DR_TPAGE *)((LINE_G3 *)packet + 1) + 1);
    }
    return next;
}
