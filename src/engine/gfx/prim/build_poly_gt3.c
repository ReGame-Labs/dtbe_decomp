#include "common.h"
#include "engine/gfx/prim/build_poly_gt3.h"
#include <libgpu.h>
#include <libgte.h>
#include "gte.h"

#define POLY_GT3_CODE 0x34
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
#define gte_stsxy3_gt3(p) __asm__ volatile(                              \
    "swc2 $12, 8(%0)\n\tswc2 $13, 20(%0)\n\tswc2 $14, 32(%0)"            \
    : : "r"(p) : "memory")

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
            color |= (POLY_GT3_CODE | PRIM_RAW | ((s->flags >> 2) & PRIM_SEMI)) << 24;
        } while (0);
    } else {
        do {
            color |= (POLY_GT3_CODE | ((s->flags >> 2) & (PRIM_RAW | PRIM_SEMI))) << 24;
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
