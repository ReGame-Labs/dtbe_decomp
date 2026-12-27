#include "common.h"
#include "engine/gfx/prim/build_poly_gt3.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

#define POLY_GT3_CODE 0x34

static inline u_char inline_fn(int arg0) {
    return (u_char)arg0;
}

/* Projects a textured, Gouraud-shaded triangle into a POLY_GT3 packet and
 * adds it to the ordering table at its depth >> shift. */
void *buildPolyGT3(void *shape, void *packet, u_long *ot, s32 shift) {
    PolyGT3Shape *s = (PolyGT3Shape *)shape;
    u32 color;
    u32 u0;
    u32 u1;
    u32 r1;
    u32 r2;
    s32 flag;
    s32 otz;

    gte_loadV3Array(s->corners);
    gte_rotTransPers3();
    gte_stsxy3_gt3((POLY_GT3 *)packet);
    gte_avsz3();
    gte_getFlag(flag);
    gte_getOtz(otz);
    if (flag < 0) {
        return packet;
    }
    ot += otz >> shift;
    setlen((POLY_GT3 *)packet, inline_fn(9));
    color = s->colors[0] & 0xFFFFFF;
    if (color == 0x808080) {
        do {
            color |= (POLY_GT3_CODE | PRIM_RAW_TEXTURE | ((s->flags >> 2) & PRIM_SEMI_TRANS)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_GT3_CODE | ((s->flags >> 2) & (PRIM_RAW_TEXTURE | PRIM_SEMI_TRANS))) << 24;
        } while (0);
    }
    do { *(u32 *)&((POLY_GT3 *)packet)->r0 = color; } while (0);
    u0 = *(u32 *)&s->uv0;
    r1 = s->colors[1];
    u1 = *(u32 *)&s->uv1;
    r2 = s->colors[2];
    *(u32 *)&((POLY_GT3 *)packet)->u0 = u0;
    *(u32 *)&((POLY_GT3 *)packet)->r1 = r1;
    *(u32 *)&((POLY_GT3 *)packet)->u1 = u1;
    *(u32 *)&((POLY_GT3 *)packet)->r2 = r2;
    u0 = *(u32 *)&s->uv2;
    AddPrim(ot, (POLY_GT3 *)packet);
    *(u32 *)&((POLY_GT3 *)packet)->u2 = u0;
    return (POLY_GT3 *)packet + 1;
}
