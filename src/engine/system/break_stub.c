#include "common.h"
#include "engine/system/break_stub.h"

/* Stops on a break instruction forever. Its instructions are what GCC makes
 * of a loop around an asm break, but the object ends with a padding nop no
 * compiled object has (main.c starts right after it), so it stays the
 * hand-written assembly it was. */
INCLUDE_ASM("main/nonmatchings/system/break_stub", breakForever);
