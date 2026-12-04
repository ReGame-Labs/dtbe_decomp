#include "common.h"
#include "engine/gfx/prim/build_line_f3.h"

/* Projects a shape's three vertices and adds its LINE_F3, and a DR_TPAGE when
 * the shape is semi-transparent, to the ordering table. Compiled C, the
 * template of buildPolyFT3 with the same early length load into a1: left asm
 * for the same reason. */
INCLUDE_ASM("main/nonmatchings/gfx/prim/build_line_f3", buildLineF3);

/* Projects a shape's four vertices and adds its POLY_G4, and a DR_TPAGE when
 * the shape is semi-transparent, to the ordering table. Compiled C, the
 * template of buildPolyFT3 with the same early length load into a1: left asm
 * for the same reason. */
INCLUDE_ASM("main/nonmatchings/gfx/prim/build_line_f3", buildPolyG4);

/* Projects a shape's three vertices and adds its POLY_FT3 to the ordering
 * table. Compiled C (GCC frame and registers), the same in cc1 and cc1plus.
 * A C draft over GTE macros with typed parameters (no packet copy) and
 * `color |= code << 24` (the game ORs into the register it loaded) has two
 * differences left. The length 7 is loaded first in its block and into a1:
 * skipping sched1's birth boost of that one insn gives the game's block, so
 * its pseudo was set more than once, and no meaningful source sets a constant
 * twice. The first uv word is loaded before `move a0`: sched2 regroups the
 * three loads ahead of the argument moves whatever sched1 does, so the game
 * had a scheduling-region boundary between that load and the call's
 * arguments, which is not a set count either (see BLOCKED.md). */
INCLUDE_ASM("main/nonmatchings/gfx/prim/build_line_f3", buildPolyFT3);

/* Projects a shape's three vertices and adds its POLY_G3, and a DR_TPAGE when
 * the shape is semi-transparent, to the ordering table. Compiled C, the
 * template of buildPolyFT3 with the same early length load into a1: left asm
 * for the same reason. */
INCLUDE_ASM("main/nonmatchings/gfx/prim/build_line_f3", buildPolyG3);
