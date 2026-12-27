#include "common.h"
#include "engine/game/character.h"
#include "engine/cd/file_load.h"
#include "engine/gfx/animator.h"
#include "engine/gfx/color.h"
#include "engine/gfx/color_shift.h"
#include "engine/gfx/tmd.h"
#include "engine/lib/list.h"
#include "engine/system/memory.h"
#include "stdio.h"
#include "psyq.h"
#include "vtable.h"

/* Refers to file, which is ours to free unless it is NULL; returns fileRef. */
FileRef *fileRefInit(FileRef *fileRef, void *file) {
    fileRef->owned = file != NULL;
    fileRef->file = file;
    return fileRef;
}

/* Destroys the reference, freeing the file if it is ours, and frees the
 * reference itself if flags has DESTROY_FREE. */
void fileRefDestroy(FileRef *fileRef, s32 flags) {
    if (fileRef->owned) {
        mainHeapFree(fileRef->file);
    }
    if (flags & DESTROY_FREE) {
        operatorDelete(fileRef);
    }
}

/* Refers to the file of other, which stays other's to free; returns fileRef. */
FileRef *fileRefSetBorrowed(FileRef *fileRef, FileRef *other) {
    fileRef->owned = 0;
    fileRef->file = other->file;
    return fileRef;
}

/* Refers to file, which is ours to free; returns fileRef. */
FileRef *fileRefSetOwned(FileRef *fileRef, void *file) {
    fileRef->owned = 1;
    fileRef->file = file;
    return fileRef;
}

/* the loaded characters */
List LOADED_CHARAS;

/* The extensions of a character's files. They are small data: declared without
 * their sizes first, so that this file addresses them absolutely, as the
 * original does. */
extern char D_8006435C[];
char D_8006435C[8] = ".tim";
extern char D_80064364[];
char D_80064364[8] = ".mop";
extern char D_8006436C[];
char D_8006436C[8] = ".loop";
extern char D_80064374[];
char D_80064374[5] = ".tmd";

/* Builds a character with no file loaded, untinted, and adds it to the
 * loaded characters. */
Chara *charaInit(Chara *chara, s32 id) {
    ListNode *head;

    chara->link.next = &chara->link;
    chara->link.prev = &chara->link;
    fileRefInit(&chara->tmd, NULL);
    fileRefInit(&chara->mop, NULL);
    fileRefInit(&chara->loop, NULL);
    chara->id = id;
    chara->pack = NULL;
    chara->lowerHalf = 0;
    chara->tint.hue = 0;
    chara->tint.saturation = TINT_SCALE_ONE;
    chara->tint.value = TINT_SCALE_ONE;
    /* add it at the end of the loaded characters */
    head = &LOADED_CHARAS;
    chara->link.next = head;
    chara->link.prev = LOADED_CHARAS.prev;
    head->prev->next = &chara->link;
    LOADED_CHARAS.prev = &chara->link;
    return chara;
}

/* Destroys the character, freeing its files, and frees it if flags has
 * DESTROY_FREE. */
void charaDestroy(Chara *chara, s32 flags) {
    mainHeapFree(chara->pack);
    fileRefDestroy(&chara->loop, DESTROY_BASES);
    fileRefDestroy(&chara->mop, DESTROY_BASES);
    fileRefDestroy(&chara->tmd, DESTROY_BASES);
    chara->link.next->prev = chara->link.prev;
    chara->link.prev->next = chara->link.next;
    chara->link.next = &chara->link;
    chara->link.prev = &chara->link;
    if (flags & DESTROY_FREE) {
        operatorDelete(chara);
    }
}

/* Another loaded character with the same id, or NULL. */
Chara *charaFindSameId(Chara *chara) {
    ListNode *head = &LOADED_CHARAS;
    ListNode *node;

    for (node = head->next; node != head; node = node->next) {
        if ((Chara *)node != chara && ((Chara *)node)->id == chara->id) {
            return (Chara *)node;
        }
    }
    return NULL;
}

/* Sets where the textures go (player 1 puts them in the lower half of VRAM)
 * and the tint they get. */
void charaSetPlayerTint(Chara *chara, s32 player, const HsvColor *tint) {
    chara->lowerHalf = player == 1;
    chara->tint = *tint;
}

/* Loads the character's files: puts its textures in VRAM, shares the
 * animations of a character with the same id already loaded, if any, and
 * loads its model. */
void charaLoad(Chara *chara) {
    FileRef tims;
    Chara *other;

    fileRefInit(&tims, charaLoadFile(chara, D_8006435C));
    charaLoadTims(chara, (u32 *)tims.file);
    fileRefDestroy(&tims, DESTROY_BASES);
    other = charaFindSameId(chara);
    if (other != NULL && other->mop.file != NULL) {
        fileRefSetBorrowed(&chara->mop, &other->mop);
        fileRefSetBorrowed(&chara->loop, &other->loop);
    } else {
        fileRefSetOwned(&chara->mop, charaLoadRawFile(chara, D_80064364));
        fileRefSetOwned(&chara->loop, charaLoadFile(chara, D_8006436C));
    }
    fileRefSetOwned(&chara->tmd, charaLoadFile(chara, D_80064374));
    tmdHeaderRelocate((TmdHeader *)chara->tmd.file);
    if (chara->lowerHalf) {
        tmdHeaderMoveTexturesDown((TmdHeader *)chara->tmd.file);
    }
}

/* Loads the character's file with extension ext. */
void *charaLoadFile(Chara *chara, char *ext) {
    char path[32];

    sprintf(path, CHARA_PATH_FORMAT, chara->id, ext);
    return loadFile(path);
}

/* Loads the character's file with extension ext, with loadRawFile. */
void *charaLoadRawFile(Chara *chara, char *ext) {
    char path[32];

    sprintf(path, CHARA_PATH_FORMAT, chara->id, ext);
    return loadRawFile(path);
}

/* Puts the run of TIMs tims in VRAM, moved and tinted as the character
 * wants. */
void charaLoadTims(Chara *chara, u32 *tims) {
    TIM_IMAGE tim;

    OpenTIM((u_long *)tims);
    while (ReadTIM(&tim) != NULL) {
        if (chara->lowerHalf) {
            tim.crect->y += 256;
            tim.prect->y += 256;
        }
        if (chara->tint.value != 0) {
            tintTim(&tim, &chara->tint);
        }
        if (tim.caddr != NULL) {
            LoadImage2(tim.crect, tim.caddr);
        }
        if (tim.paddr != NULL) {
            LoadImage2(tim.prect, tim.paddr);
        }
    }
}

/* Pointers in a CharaPack are offsets from its start until relocated. */
#define RELOCATE(pack, offset) ((s32)(offset) + (s32)(pack))

/* Loads the character from the CharaPack at path: puts its textures in VRAM,
 * frees them, and prepares its model. If bounds is not NULL, it gets the
 * rectangle around the CLUTs of the textures. */
void charaLoadPack(Chara *chara, char *path, s32 unused, RECT *bounds) {
    CharaPack *pack = (CharaPack *)loadRawFile(path);
    TmdHeader *tmd;

    chara->pack = pack;
    pack->mop = (AnimData *)RELOCATE(pack, pack->mop);
    pack->unkC = (void *)RELOCATE(pack, pack->unkC);
    if (pack->unk10 != NULL) {
        pack->unk10 = (void *)RELOCATE(pack, pack->unk10);
    }
    pack->tmd = (TmdHeader *)RELOCATE(pack, pack->tmd);
    pack->tims = (u32 *)RELOCATE(pack, pack->tims);
    pack->loops = (CharaLoop *)RELOCATE(pack, pack->loops);
    if (bounds != NULL) {
        s32 left = 0x7FFF;
        s32 top = 0x7FFF;
        s32 right = -0x8000;
        s32 bottom = -0x8000;
        TIM_IMAGE tim;

        OpenTIM((u_long *)pack->tims);
        while (ReadTIM(&tim) != NULL) {
            if (tim.caddr != NULL) {
                RECT *clut = tim.crect;

                if (clut->x < left) {
                    left = clut->x;
                }
                if (clut->y < top) {
                    top = clut->y;
                }
                if (clut->x + clut->w > right) {
                    right = clut->x + clut->w;
                }
                if (clut->y + clut->h > bottom) {
                    bottom = clut->y + clut->h;
                }
            }
        }
        bounds->x = left;
        bounds->y = top;
        bounds->w = right - left;
        bounds->h = bottom - top;
    }
    charaLoadTims(chara, pack->tims);
    /* the TIMs come last: drop them */
    mainHeapShrink(pack, (u8 *)pack->tims - (u8 *)pack);
    tmd = pack->tmd;
    tmdHeaderRelocate(tmd);
    if (chara->lowerHalf) {
        tmdHeaderMoveTexturesDown(tmd);
    }
}

/* The character's model. */
TmdHeader *charaGetTmd(Chara *chara) {
    if (chara->pack != NULL) {
        return chara->pack->tmd;
    }
    return (TmdHeader *)chara->tmd.file;
}

/* The character's animations. */
AnimData *charaGetAnimData(Chara *chara) {
    if (chara->pack != NULL) {
        return chara->pack->mop;
    }
    return (AnimData *)chara->mop.file;
}

/* The frame where clip's loops start again, from the .loop. */
u16 charaGetLoopFrame(Chara *chara, s32 clip) {
    if (chara->pack != NULL) {
        return chara->pack->loops[clip].loopFrame;
    }
    /* a FileRef holds a file of any kind */
    return ((CharaLoop *)chara->loop.file)[clip].loopFrame;
}

/* How many times clip plays, from the .loop. */
u16 charaGetClipPlays(Chara *chara, s32 clip) {
    if (chara->pack != NULL) {
        return chara->pack->loops[clip].plays;
    }
    /* a FileRef holds a file of any kind */
    return ((CharaLoop *)chara->loop.file)[clip].plays;
}

/* What tmdHeaderGetObjectCount gives for the character's model. */
s32 charaGetTmdObjectCount(Chara *chara) {
    return tmdHeaderGetObjectCount(charaGetTmd(chara));
}

/* Returns 0. */
s32 func_80031300(void) {
    return 0;
}

/* Returns 0. */
s32 func_80031308(void) {
    return 0;
}

/* Save $fp and $sp in the last two words of the scratchpad and point both
 * at 0x1F8003F8. C cannot switch stacks around the calls to shiftColors. */
#define scratchStackEnter(top)                                                                              \
    __asm__ volatile("addiu %0, %0, -8; sw $fp, 0(%0); sw $sp, 4(%0); "                                     \
                     "addu $sp, %0, $zero; addu $fp, $sp, $zero"                                            \
                     : "+r"(top)                                                                            \
                     :                                                                                      \
                     : "memory")
#define scratchStackLeave() __asm__ volatile("lw $fp, 0($sp); lw $sp, 4($sp)" : : : "memory")

/* Shifts the colors of a TIM's CLUT and, for 16-bit pixels (mode 2), the
 * pixels themselves. Both shifts run in place on the scratchpad stack. */
void tintTim(TIM_IMAGE *tim, HsvColor *tint) {
    u32 *scratch = (u32 *)0x1F800400;

    scratchStackEnter(scratch);
    if (tim->caddr != NULL) {
        shiftColors((u16 *)tim->caddr, (u16 *)tim->caddr, tim->crect->w * tim->crect->h, tint);
    }
    if (tim->mode == 2 && tim->paddr != NULL) {
        shiftColors((u16 *)tim->paddr, (u16 *)tim->paddr, tim->prect->w * tim->prect->h, tint);
    }
    scratchStackLeave();
}

/* a character's file: /chara/<id><extension>. Defined after fileRefInit: g++
 * names this file's static initializers after its first public symbol, and
 * system/main lists them by that name. */
char CHARA_PATH_FORMAT[16] __attribute__((section(".rodata"))) = "/chara/%02d%s";
