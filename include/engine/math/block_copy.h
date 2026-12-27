#ifndef DTBE_MATH_BLOCK_COPY_H
#define DTBE_MATH_BLOCK_COPY_H

#include "common.h"
#include <libgte.h>

/*
 * The game's 32-byte copy (a MATRIX, or anything word-aligned of that size):
 * four loads then four stores, twice, through the two addresses as they are,
 * in registers.
 *
 * GCC 2.95.2 never emits it from C. mips.c expand_block_move sends every
 * aligned copy of 32 bytes or less to move_by_pieces, which interleaves the
 * loads and stores and folds the addresses into the offsets; only unaligned
 * copies take movstrsi_internal, and those use lwl/lwr. So a struct
 * assignment, memcpy, casts or four C locals all give another sequence, and
 * so do the other GCC 2.95.x builds and the SDK's own.
 *
 * One asm statement with the four words as outputs gives every detail of
 * the game's copy: the addresses are never folded (they are "r" operands),
 * the words come out in descending registers (local-alloc gives the last
 * output of an asm the lowest free register), and the copy is one insn, so
 * no store goes into the jr slot.
 *
 * It matches when dst and src are already in registers (parameters, or dst
 * also returned in v0). Where an address is worked out in the same block,
 * the game has it in a register above the four words, and this macro gives
 * it one below them: those functions stay in asm for now.
 */
#define copy32Bytes(dst, src) \
    ({ \
        long w0_, w1_, w2_, w3_; \
        __asm__ volatile( \
            "lw %0, 0(%5); lw %1, 4(%5); lw %2, 8(%5); lw %3, 12(%5); " \
            "sw %0, 0(%4); sw %1, 4(%4); sw %2, 8(%4); sw %3, 12(%4); " \
            "lw %0, 16(%5); lw %1, 20(%5); lw %2, 24(%5); lw %3, 28(%5); " \
            "sw %0, 16(%4); sw %1, 20(%4); sw %2, 24(%4); sw %3, 28(%4)" \
            : "=&r"(w0_), "=&r"(w1_), "=&r"(w2_), "=&r"(w3_) \
            : "r"(dst), "r"(src) \
            : "memory"); \
    })

/*
 * The same copy where dst and src are worked out in the same block: the game
 * keeps the four words in the registers below the addresses, and GCC 2.95.2
 * allocates the asm's inputs after its outputs. These forms pin the word
 * registers and clobber them, leaving the addresses to the registers the game
 * uses. Use the one whose word registers match the function's.
 *
 * copy32BytesFixed: words in a2, a1, a0, v1; addresses in a3 and v0.
 * copy32BytesFixedLow: words in a1, a0, v1, v0; addresses in a3 and a2.
 */
#define copy32BytesFixed(dst, src) \
    ({ \
        __asm__ volatile( \
            "lw $a2, 0(%0); lw $a1, 4(%0); lw $a0, 8(%0); lw $v1, 12(%0); " \
            "sw $a2, 0(%1); sw $a1, 4(%1); sw $a0, 8(%1); sw $v1, 12(%1); " \
            "lw $a2, 16(%0); lw $a1, 20(%0); lw $a0, 24(%0); lw $v1, 28(%0); " \
            "sw $a2, 16(%1); sw $a1, 20(%1); sw $a0, 24(%1); sw $v1, 28(%1)" \
            : \
            : "r"(src), "r"(dst) \
            : "$3", "$4", "$5", "$6", "memory"); \
    })

#define copy32BytesFixedLow(dst, src) \
    ({ \
        __asm__ volatile( \
            "lw $a1, 0(%0); lw $a0, 4(%0); lw $v1, 8(%0); lw $v0, 12(%0); " \
            "sw $a1, 0(%1); sw $a0, 4(%1); sw $v1, 8(%1); sw $v0, 12(%1); " \
            "lw $a1, 16(%0); lw $a0, 20(%0); lw $v1, 24(%0); lw $v0, 28(%0); " \
            "sw $a1, 16(%1); sw $a0, 20(%1); sw $v1, 24(%1); sw $v0, 28(%1)" \
            : \
            : "r"(src), "r"(dst) \
            : "$2", "$3", "$4", "$5", "memory"); \
    })

/* words in a2, a1, a0, v0; addresses in a3 and v1 (cameraSetView). */
#define copy32BytesFixedV0(dst, src) \
    ({ \
        __asm__ volatile( \
            "lw $a2, 0(%0); lw $a1, 4(%0); lw $a0, 8(%0); lw $v0, 12(%0); " \
            "sw $a2, 0(%1); sw $a1, 4(%1); sw $a0, 8(%1); sw $v0, 12(%1); " \
            "lw $a2, 16(%0); lw $a1, 20(%0); lw $a0, 24(%0); lw $v0, 28(%0); " \
            "sw $a2, 16(%1); sw $a1, 20(%1); sw $a0, 24(%1); sw $v0, 28(%1)" \
            : \
            : "r"(src), "r"(dst) \
            : "$2", "$4", "$5", "$6", "memory"); \
    })

/*
 * copy32BytesFixedV0 with the source pointer as an input-output: the function
 * works the source address out again after the copy for each later use, not
 * keeping it in a register across the calls in between, so telling the
 * allocator that the copy changes the source gives that (cameraSetView's
 * second copy).
 */
#define copy32BytesFixedV0SrcOut(dst, src) \
    ({ \
        void *src_ = (void *)(src); \
        __asm__ volatile( \
            "lw $a2, 0(%0); lw $a1, 4(%0); lw $a0, 8(%0); lw $v0, 12(%0); " \
            "sw $a2, 0(%1); sw $a1, 4(%1); sw $a0, 8(%1); sw $v0, 12(%1); " \
            "lw $a2, 16(%0); lw $a1, 20(%0); lw $a0, 24(%0); lw $v0, 28(%0); " \
            "sw $a2, 16(%1); sw $a1, 20(%1); sw $a0, 24(%1); sw $v0, 28(%1)" \
            : "+r"(src_) \
            : "r"(dst) \
            : "$2", "$4", "$5", "$6", "memory"); \
    })

/*
 * The same copy with no register pinned: the first asm gives birth to the four
 * words and the second takes them as inputs, so local-alloc gives them the
 * lowest free registers before the addresses. The copy overwrites its four
 * inputs, which are dead after it. dst and src must already be in locals
 * (use copyMatrix): an address worked out between the two asms allocates
 * otherwise.
 */
#define copy32BytesScratch(dst, src) \
    ({ \
        long w0_, w1_, w2_, w3_; \
        __asm__ volatile("" : "=r"(w0_), "=r"(w1_), "=r"(w2_), "=r"(w3_)); \
        __asm__ volatile( \
            "lw %0, 0(%5); lw %1, 4(%5); lw %2, 8(%5); lw %3, 12(%5); " \
            "sw %0, 0(%4); sw %1, 4(%4); sw %2, 8(%4); sw %3, 12(%4); " \
            "lw %0, 16(%5); lw %1, 20(%5); lw %2, 24(%5); lw %3, 28(%5); " \
            "sw %0, 16(%4); sw %1, 20(%4); sw %2, 24(%4); sw %3, 28(%4)" \
            : \
            : "r"(w0_), "r"(w1_), "r"(w2_), "r"(w3_), "r"(dst), "r"(src) \
            : "memory"); \
    })

/*
 * The same copy into a local the function works on (a MATRIX on its stack it
 * changes and hands back): the game works the destination's address out again
 * for each use instead of keeping it in a saved register, so the destination
 * is a local of the macro's own, dead after the second asm. The first asm
 * gives birth to the four words (local-alloc puts them in the registers below
 * the source's), and the second takes them, then the source, then the
 * destination, which gets the register above them.
 */
#define copy32BytesLocal(dst, src) \
    ({ \
        long w0_, w1_, w2_, w3_; \
        long *src_ = (long *)(src); \
        long *dst_ = (long *)(dst); \
        __asm__ volatile("lw %0, 0(%4); lw %1, 4(%4); lw %2, 8(%4); lw %3, 12(%4)" \
                         : "=&r"(w0_), "=&r"(w1_), "=&r"(w2_), "=&r"(w3_) \
                         : "r"(src_)); \
        __asm__ volatile("sw %0, 0(%5); sw %1, 4(%5); sw %2, 8(%5); sw %3, 12(%5); " \
                         "lw %0, 16(%4); lw %1, 20(%4); lw %2, 24(%4); lw %3, 28(%4); " \
                         "sw %0, 16(%5); sw %1, 20(%5); sw %2, 24(%5); sw %3, 28(%5)" \
                         : \
                         : "r"(w0_), "r"(w1_), "r"(w2_), "r"(w3_), "r"(src_), "r"(dst_)); \
    })

/*
 * The same copy into a local, with the destination's pointer declared before the source's: the declaration
 * order gives the destination the register above the source's (Fighter_prepare, BonusFight_initNodes,
 * BonusThrower_draw).
 */
#define copy32BytesLocalDstFirst(dst, src) \
    ({ \
        long w0_, w1_, w2_, w3_; \
        long *dst_ = (long *)(dst); \
        long *src_ = (long *)(src); \
        __asm__ volatile("lw %0, 0(%4); lw %1, 4(%4); lw %2, 8(%4); lw %3, 12(%4)" \
                         : "=&r"(w0_), "=&r"(w1_), "=&r"(w2_), "=&r"(w3_) \
                         : "r"(src_)); \
        __asm__ volatile("sw %0, 0(%5); sw %1, 4(%5); sw %2, 8(%5); sw %3, 12(%5); " \
                         "lw %0, 16(%4); lw %1, 20(%4); lw %2, 24(%4); lw %3, 28(%4); " \
                         "sw %0, 16(%5); sw %1, 20(%5); sw %2, 24(%5); sw %3, 28(%5)" \
                         : \
                         : "r"(w0_), "r"(w1_), "r"(w2_), "r"(w3_), "r"(src_), "r"(dst_)); \
    })

/*
 * copy32BytesFixedLow with the destination given first: GCC then puts the destination in $a3 and the source
 * in $a2 (BonusThrower_place, PatamonSpecial1Hitbox_draw, ImperialdramonPaladinMode's draws).
 */
#define copy32BytesFixedLowDstFirst(dst, src) \
    ({ \
        __asm__ volatile( \
            "lw $a1, 0(%1); lw $a0, 4(%1); lw $v1, 8(%1); lw $v0, 12(%1); " \
            "sw $a1, 0(%0); sw $a0, 4(%0); sw $v1, 8(%0); sw $v0, 12(%0); " \
            "lw $a1, 16(%1); lw $a0, 20(%1); lw $v1, 24(%1); lw $v0, 28(%1); " \
            "sw $a1, 16(%0); sw $a0, 20(%0); sw $v1, 24(%0); sw $v0, 28(%0)" \
            : \
            : "r"(dst), "r"(src) \
            : "$2", "$3", "$4", "$5", "memory"); \
    })

/* copy32BytesFixed followed by an empty asm. The match depends on the empty asm: GCC 2.95's CSE forgets every
 * value at a volatile asm with no operands, so the game works out the address of dst again after each copy
 * (st00, st09). */
#define copy32BytesFixedBarrier(dst, src) \
    { \
        copy32BytesFixed(dst, src); \
        __asm__ volatile("" : :); \
    }

/* A 32-byte copy from a returned pointer (DukemonSpecial3Effect_draw). The tied input copies result_ into
 * src_. The second use of result_ and the early clobber keep that copy distinct from the return register,
 * and both addresses stay above the word registers. As in copy32BytesFixedBarrier, forget dst afterwards. */
#define copy32BytesFromResult(dst, result) \
    { \
        const void *result_ = (result); \
        void *dst_ = (dst); \
        const void *src_; \
        __asm__ volatile("" : "=&r"(src_) : "0"(result_), "r"(result_), "r"(dst_)); \
        __asm__ volatile( \
            "lw $a2, 0(%0); lw $a1, 4(%0); lw $a0, 8(%0); lw $v1, 12(%0); " \
            "sw $a2, 0(%1); sw $a1, 4(%1); sw $a0, 8(%1); sw $v1, 12(%1); " \
            "lw $a2, 16(%0); lw $a1, 20(%0); lw $a0, 24(%0); lw $v1, 28(%0); " \
            "sw $a2, 16(%1); sw $a1, 20(%1); sw $a0, 24(%1); sw $v1, 28(%1)" \
            : \
            : "r"(src_), "r"(dst_) \
            : "$2", "$3", "$4", "$5", "$6", "memory"); \
        __asm__ volatile("" : :); \
    }

/* matrixCopy, inline: copies src into dst and returns dst. */
static inline MATRIX *copyMatrix(MATRIX *dst, MATRIX *src) {
    copy32BytesScratch(dst, src);
    return dst;
}

#endif /* DTBE_MATH_BLOCK_COPY_H */
