#ifndef INCLUDE_ASM_H
#define INCLUDE_ASM_H

/* INCLUDE_ASM and INCLUDE_RODATA: the functions and rodata still in splat's assembly. Each goes back to the section
 * the compiler was in: cc1 does not see the switch, so a .data definition after one would otherwise land in .text.
 * The .section first (maspsx reads it), then .pushsection keeps it and the one before it across the included file's
 * own switches, and .previous after .popsection returns to the compiler's. */

#if !defined(M2CTX) && !defined(PERMUTER) && !defined(SKIP_ASM)

/*
 * FOLDER is relative to the version's splat output, ASM_DIR (asm/<version>),
 * which the Makefile defines: INCLUDE_ASM("main/nonmatchings/pad/pad", NAME)
 * includes asm/us/main/nonmatchings/pad/pad/NAME.s when building VERSION=us.
 */
#ifndef INCLUDE_ASM
#define INCLUDE_ASM(FOLDER, NAME) \
    __asm__( \
        ".section .text\n" \
        ".pushsection .text\n" \
        "    .set noat\n" \
        "    .set noreorder\n" \
        "    .include \"" ASM_DIR "/" FOLDER "/" #NAME ".s\"\n" \
        "    .set reorder\n" \
        "    .set at\n" \
        ".popsection\n" \
        ".previous" \
    )
#endif
#ifndef INCLUDE_RODATA
#define INCLUDE_RODATA(FOLDER, NAME) \
    __asm__( \
        ".section .rodata\n" \
        ".pushsection .rodata\n" \
        "    .include \"" ASM_DIR "/" FOLDER "/" #NAME ".s\"\n" \
        ".popsection\n" \
        ".previous" \
    )
#endif

/* The first virtual table of a unit when the rodata before it is C's: g++ 2.95 emits virtual tables with
 * .align 3, and splat gave the padding before them to the previous symbol (a jump table now emitted by C). */
#ifndef INCLUDE_RODATA_ALIGN8
#define INCLUDE_RODATA_ALIGN8(FOLDER, NAME) \
    __asm__( \
        ".section .rodata\n" \
        ".pushsection .rodata\n" \
        "    .align 3\n" \
        "    .include \"" ASM_DIR "/" FOLDER "/" #NAME ".s\"\n" \
        ".popsection\n" \
        ".previous" \
    )
#endif

#if defined(INCLUDE_ASM_USE_MACRO_INC) && INCLUDE_ASM_USE_MACRO_INC
__asm__(".include \"include/macro.inc\"\n");
#else
__asm__(".include \"include/labels.inc\"\n");
#endif

#else

#ifndef INCLUDE_ASM
#define INCLUDE_ASM(FOLDER, NAME)
#endif
#ifndef INCLUDE_RODATA
#define INCLUDE_RODATA(FOLDER, NAME)
#endif
#ifndef INCLUDE_RODATA_ALIGN8
#define INCLUDE_RODATA_ALIGN8(FOLDER, NAME)
#endif

#endif /* !defined(M2CTX) && !defined(PERMUTER) */

#endif /* INCLUDE_ASM_H */
