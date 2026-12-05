#ifndef VTABLE_H
#define VTABLE_H

/* The virtual tables of g++ 2.95, as the C files see them: their entries, destructor flags, static init priority. */

#include "common.h"

EXTERN_C_BEGIN

/* An entry of a g++ 2.95 virtual table: how far to move `this` to reach the
 * object the function belongs to, and the function. */
typedef struct {
    /* 0x0 */ s16 delta;
    /* 0x2 */ s16 index;
#ifdef __cplusplus
    /* 0x4 */ void (*func)(...); /* C++ has no unprototyped functions */
#else
    /* 0x4 */ void (*func)();
#endif
} VtableEntry;

/* An entry of a g++ 2.95 virtual table whose function returns a value. */
typedef struct {
    /* 0x0 */ s16 delta;
    /* 0x2 */ s16 index;
#ifdef __cplusplus
    /* 0x4 */ s32 (*func)(...);
#else
    /* 0x4 */ s32 (*func)();
#endif
} VtableEntryS32;

/* A g++ 2.95 pointer to member function: index -1 for a non-virtual function, which is then func; else virtual,
 * entry index - 1 of the virtual table at vtableOffset in the object. The game keeps such constants in .rodata
 * (game_0f's FIGHTER_STATE_RUN_* step pointers, each {0xFFFF0000, function}). */
typedef struct MemberFunction {
    /* 0x0 */ s16 delta; /* how far to move `this` */
    /* 0x2 */ s16 index;
    union {
#ifdef __cplusplus
        /* 0x4 */ void (*func)(...);
#else
        /* 0x4 */ void (*func)();
#endif
        /* 0x4 */ s16 vtableOffset;
    } u;
} MemberFunction;

/* A MemberFunction constant of a non-virtual function. */
#ifdef __cplusplus
#define NONVIRTUAL_MEMBER(function) { 0, -1, { (void (*)(...))(function) } }
#else
#define NONVIRTUAL_MEMBER(function) { 0, -1, { (void (*)())(function) } }
#endif

/* The rows of a virtual table defined in C, as g++ 2.95 emits one: aligned to 8 (.align 3); a first entry with no
 * function (the game has no type info) but the table's delta; an entry per virtual function, with the delta that
 * moves `this` from the object holding the table to the class that defines the function; then 8 zero bytes
 * (.space 8). */
#define VTABLE_ALIGN __attribute__((aligned(8)))
#define VTABLE_START(delta) { (delta), 0, NULL }
#ifdef __cplusplus
#define VTABLE_ENTRY(delta, function) { (delta), 0, (void (*)(...))(function) }
#else
#define VTABLE_ENTRY(delta, function) { (delta), 0, (void (*)())(function) }
#endif
#define VTABLE_END { 0, 0, NULL }

/* A virtual table entry that fits a register pair (g++ keeps the one a pointer to member function reaches in
 * one). */
typedef union VirtualFunction {
    VtableEntry entry;
    u64 pair;
} VirtualFunction;

/* The entry of a method only the subclasses define (Printer's putChar, SoundFile's setData): an empty function.
 * It follows __builtin_vec_new in the library code, so probably libgcc's __pure_virtual (unverified). */
void func_8003DF08(void);

/* the flags a deleting destructor is called with */
#define DESTROY_FREE 1   /* free the object's memory afterwards */
#define DESTROY_BASES 2  /* destroy the virtual bases too: a whole object */
#define DESTROY_DELETE 3 /* what `delete` passes */

/* the priority of the global objects without init_priority (g++'s
 * DEFAULT_INIT_PRIORITY): a file's _GLOBAL_.I and _GLOBAL_.D pass it to its
 * __static_initialization_and_destruction_0, which builds or destroys them
 * only for it */
#define INIT_PRIORITY_DEFAULT 0xFFFF

EXTERN_C_END

#endif /* VTABLE_H */
