/* The fight's loading screen (system/load%02d.tim, system/bonus%02d.tim), a class derived from the
 * executable's loading screen. */

#include "common.h"
/* Not battle/game_classes.h: it declares FIGHT_LOADING_SCREEN_VTABLE as a LoadingScreenVtable (the entries alone,
 * as game_main.c points at them), and this file defines it with its end entry. */
#include "engine/game/game_state.h"
#include "engine/game/loading_screen.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/math/random.h"
#include "stdio.h"

extern u_long *D_8005F844; /* an ordering table: FightLoadingScreen_draw draws in the slot before it */
extern const LoadingScreenVtableData FIGHT_LOADING_SCREEN_VTABLE;

const char PATH_BONUS_LOADING_FORMAT[] = "system/bonus%02d.tim";
const char PATH_LOADING_FORMAT[] = "system/load%02d.tim";

static inline s32 clampCharacter(s32 character) {
    s32 idx;

    if (character >= 0) {
        idx = character;
        if (idx > CHARACTER_COUNT) {
            idx = CHARACTER_COUNT;
        }
    } else {
        idx = 0;
    }
    return idx;
}

/* The fight's loading screen: the executable's, with one more sprite. */
typedef struct FightLoadingScreen {
    /* 0x00 */ LoadingScreen base;
    /* 0x14 */ s32 unk14; /* draws the sprite of FightLoadingScreen_draw when not 0 */
} FightLoadingScreen;

/* Loads the loading screen's TIM: a bonus arena's, or the chosen side's character. */
void FightLoadingScreen_load(FightLoadingScreen *this) {
    char path[32];
    s32 character;
    GameState *state = &GAME_STATE;
    s32 computer0 = state->fighters[0].computer;
    s32 computer1 = state->fighters[1].computer;
    MersenneTwister *random = &RANDOM;

    if (state->arena >= ARENA_BONUS) {
        character = mersenneTwisterGenerate(random) % ARENA_FIGHT_COUNT;
        sprintf(path, PATH_BONUS_LOADING_FORMAT, character);
        this->unk14 = 0;
    } else {
        if (computer0 && computer1) {
            character = state->fighters[1].character;
            this->unk14 = 1;
        } else if (!computer0 && !computer1) {
            character = state->fighters[mersenneTwisterGenerate(random) & 1].character;
            this->unk14 = 0;
        } else {
            s32 offset;

            if (computer0) {
                offset = 0;
            } else {
                offset = 0x18;
            }
            /* The match depends on selecting the byte offset separately: the state base is then added once. */
            character = *(s32 *)((u8 *)state + offset + 0x324);
            this->unk14 = 1;
        }
        character = clampCharacter(character);
        sprintf(path, PATH_LOADING_FORMAT, character);
    }
    loadingScreenLoadTim(&this->base, path);
}

/* Draws a 56x32 sprite at (8, 16) in front of the loading screen when unk14 is set, then the loading screen. */
void FightLoadingScreen_draw(FightLoadingScreen *this) {
    SPRT *sprite;

    if (this->unk14 != 0) {
        sprite = allocSprt();
        /* The match depends on writing each field pair as one word through its address (not through
         * SpriteWords): the scheduler then keeps the code read ahead of the stores. */
        *(u32 *)&sprite->r0 = (sprite->code << 24) | 0x01808080; /* the color and the code */
        *(u32 *)&sprite->x0 = PACK16(8, 16);
        *(u32 *)&sprite->u0 = PACK16(PACK8(160, 64), getClut(944, 125)); /* u, v and the clut */
        *(u32 *)&sprite->w = PACK16(56, 32);
        AddPrim(D_8005F844 - 1, sprite);
    }
    loadingScreenDraw(&this->base);
}

/* Constructs the fight's loading screen on the executable's. */
LoadingScreen *FightLoadingScreen_init(LoadingScreen *this) {
    loadingScreenInit(this);
    this->vtable = &FIGHT_LOADING_SCREEN_VTABLE.entries;
    return this;
}

/* the virtual table of FightLoadingScreen */
const LoadingScreenVtableData FIGHT_LOADING_SCREEN_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, FightLoadingScreen_load),
        VTABLE_ENTRY(0, FightLoadingScreen_draw),
    },
    VTABLE_END,
};
