#include "common.h"
#include "engine/gfx/prim/build_poly_f4.h"
#include "engine/gfx/prim/alloc_sprt.h"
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
            color |= (POLY_F4_CODE | PRIM_RAW_TEXTURE | ((s->flags >> 2) & PRIM_SEMI_TRANS)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_F4_CODE | ((s->flags >> 2) & (PRIM_RAW_TEXTURE | PRIM_SEMI_TRANS))) << 24;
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
            color |= (TILE_CODE | PRIM_RAW_TEXTURE | ((s->flags >> 2) & PRIM_SEMI_TRANS)) << 24;
        } while (0);
    } else {
        do {
            color |= (TILE_CODE | ((s->flags >> 2) & (PRIM_RAW_TEXTURE | PRIM_SEMI_TRANS))) << 24;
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
