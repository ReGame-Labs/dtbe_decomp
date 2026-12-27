#include "common.h"
#include "engine/gfx/prim/build_poly_f3.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

typedef struct PolyF3Shape {
    u32 flags;
    SVECTOR *corners[3];
    u32 color;
} PolyF3Shape;

#define POLY_F3_CODE 0x20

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
            color |= (POLY_F3_CODE | PRIM_RAW_TEXTURE | ((s->flags >> 2) & PRIM_SEMI_TRANS)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_F3_CODE | ((s->flags >> 2) & (PRIM_RAW_TEXTURE | PRIM_SEMI_TRANS))) << 24;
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
