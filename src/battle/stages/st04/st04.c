#include "common.h"
#include <abs.h>
#include "battle/game.h"
#include "battle/game_classes.h"
#include "battle/stage_objects.h"
#include "psyq.h"
#include "gte.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/prim/alloc_poly_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/sprite.h"
#include "engine/math/block_copy.h"
#include "engine/math/sin_cos.h"
#include "engine/sound/sound_control.h"
#include "engine/task/entity.h"
#include "engine/system/memory.h"

/* the virtual tables the functions below install */
extern const VtableEntry STAGE_HIT_VTABLE[];
extern const EntityVtableData ST04_GLOW_VTABLE;
extern const EntityVtableData ST04_FALL_SPLASH_VTABLE;
extern const EntityVtableData ST04_PLUNGE_VTABLE;
extern const EntityVtableData ST04_SIDE_SQUARE_VTABLE;
extern const EntityVtableData ST04_PART_IMPACT_VTABLE;
extern const EntityVtableData ST04_SNOWFALL_VTABLE;
extern const EntityVtableData ST04_PART_DUST_VTABLE;

/* Arena 4's stage, "Iceberg" in STAGE_NAMES (StageIceberg_init, virtual table STAGE_ICEBERG_VTABLE): a Fight whose
 * scenery scrolls and cycles textures, swings mesh nodes and throws objects; a fighter who goes below the water
 * (y 0) plunges (st04_checkPlunge) and is lifted back (st04_tickLiftBack). */
typedef struct StageIceberg {
    /* 0x000 */ Fight base;
    /* 0xD38 */ s32 frames; /* the scenery's frames (StageIceberg_tickScenery) */
    /* 0xD3C */ s32 roundsStarted; /* StageIceberg_startRound runs st04_initFalls the first time only */
    /* 0xD40 */ RECT imageRects[2]; /* two 32 by 32 texel 8-bit images in VRAM (st04_readImages) */
    /* 0xD50 */ u8 images[2][32][32]; /* sourceImages with each row shifted, loaded each frame (st04_waveImages) */
    /* 0x1550 */ u8 sourceImages[2][32][32]; /* the images as read back from VRAM (st04_readImages) */
    /* 0x1D50 */ s32 driftOffset; /* how far the two drifting nodes are out (func_800D42B4, func_800D4700) */
    /* 0x1D54 */ s32 driftState;  /* 0 out, 1 back (func_800D4700) */
    /* 0x1D58 */ SVECTOR driftHomes[2]; /* by node: its y and z, with x +-0x380 (func_800D42B4) */
    /* 0x1D68 */ RECT clutRect;     /* 16 by 1 pixels at (0x330, 0xE6): a CLUT */
    /* 0x1D70 */ u16 shownClut[16]; /* clut with entry 15 pulsing, loaded to VRAM each frame (st04_loadPulsingClut) */
    /* 0x1D90 */ u16 clut[16]; /* that CLUT, read back from VRAM by st04_readClut */
    /* 0x1DB0 */ s32 swayFrames; /* the frames of the swing, out and back (func_800D44D4) */
    /* 0x1DB4 */ s32 swayState;  /* 0 out, 1 back (func_800D44D4) */
    /* 0x1DB8 */ SVECTOR swayHomes[2]; /* by node: where it swings from (func_800D43D4) */
    /* 0x1DC8 */ MeshScene *meshScene; /* Fight_getMeshScene's, at init (StageIceberg_startRound) */
    /* 0x1DCC */ VECTOR fighterPositions[2]; /* by side, each frame (StageIceberg_tickScenery) */
    /* by side, st04_tickLiftBack's: */
    /* 0x1DEC */ s32 liftBackStates[2];
    /* 0x1DF4 */ s32 liftBackFrames[2];      /* the frames of state 1 (60) */
    /* 0x1DFC */ VECTOR liftBackPositions[2]; /* where the fighter is put, rising faster each frame */
    /* 0x1E1C */ s32 plunged[2]; /* by side: set once st04_checkPlunge has made the side's St04Plunge */
    /* the state of the six parts st04_initParts sets up (st04_resetPart resets one, st04_tickParts steps them) */
    /* 0x1E24 */ s32 partStates[6]; /* st04_tickParts's switch (0 to 5) */
    /* 0x1E3C */ s32 partFrames[6]; /* the frames before the part drops (0x3D) */
    /* 0x1E54 */ s16 partAngles[6]; /* the node's z turn (matrixRotateZ) */
    /* 0x1E60 */ u16 partScales[6]; /* the node's scale: random at set-up, 0 after a drop, grows back by 8 to 0x1000 */
    /* 0x1E6C */ VECTOR partPositions[6]; /* starts at the next one; st04_stepPart makes it fall */
    /* 0x1ECC */ VECTOR partHomes[6]; /* ST04_PART_HOMES's row at set-up: where st04_resetPart puts the part back */
    /* 0x1F2C */ VECTOR partForces[6]; /* gravity 0x71C a step (st04_stepPart) */
    /* 0x1F8C */ VECTOR partVelocities[6]; /* y cleared when the part lands */
    /* 0x1FEC */ s32 fallStates[2]; /* by side: the state st04_tickFalls switches on (0 to 4); 0 at round start */
    /* the per-side state st04_resetFall resets */
    /* 0x1FF4 */ s32 fallFrames[2];    /* the frames in the state (tilting 0x100, drifting 0x190) */
    /* 0x1FFC */ s16 fallStrengths[2]; /* 0x1000 at reset, less mass >> 13 of each fighter on it (st04_weighDownFall);
                                       * at 0 the fall tilts */
    /* 0x2000 */ s16 fallAngles[2];    /* the node's z turn while it tilts: fallFrames >> 5 */
    /* 0x2004 */ u16 fallScales[2];    /* the node's scale, 0x1000 at reset */
    /* by side, what st04_tickFalls drops (st04_stepFall steps it, st04_resetFall resets it): */
    /* 0x2008 */ VECTOR fallPosition[2]; /* reset to fallHome */
    /* 0x2028 */ VECTOR fallHome[2];
    /* 0x2048 */ VECTOR fallForce[2];    /* gravity 0x71C a step */
    /* 0x2068 */ VECTOR fallVelocity[2]; /* y cleared below the floor */
    /* 0x2088 */ u16 continueShown; /* Fight_isContinueShown, each frame (StageIceberg_tickScenery) */
} StageIceberg;

/* A square around a side's fighter, which follows him (St04SideSquare_init, virtual table ST04_SIDE_SQUARE_VTABLE). */
typedef struct St04SideSquare {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageIceberg *stage;
    /* 0x1C */ u16 side;
    /* 0x20 */ u32 color; /* of the drawn square: 0xF08080 at construction */
    /* 0x24 */ Vec3 position; /* the fighter's (Fighter_getTopPosition), each tick */
    /* 0x30 */ u8 unk30[0x34 - 0x30];
    /* 0x34 */ SVECTOR corners[4]; /* in the z = 0 plane */
} St04SideSquare;

/* The impact of a part that drops onto the ground or a fighter (St04PartImpact_init, virtual table
 * ST04_PART_IMPACT_VTABLE; made by st04_tickParts with sound 0x63): a quad standing at the part's position, whose top
 * edge St04PartImpact_tick moves by state. */
typedef struct St04PartImpact {
    /* 0x00 */ Entity entity;
    /* 0x18 */ VECTOR position; /* the draw's sphere centre */
    /* 0x28 */ u8 greys[2]; /* of the two pictures drawn over each other: 0x80 and 0 at construction;
                             * St04PartImpact_tick fades the first into the second */
    /* 0x2A */ u16 state; /* St04PartImpact_tick's switch */
    /* 0x2C */ u16 timer; /* frames in the state */
    /* 0x2E */ u16 picture; /* the first picture drawn (of the table ST04_PART_IMPACT_PICTURES), set to 1 and 2 by the tick */
    /* 0x30 */ SVECTOR bottom; /* the middle of the bottom edge at construction: the tick's base */
    /* 0x38 */ SVECTOR corners[4]; /* top left, top right, bottom left, bottom right */
} St04PartImpact;

extern const VtableEntry STAGE_ICEBERG_VTABLE[];

/* Constructs the stage: Fight, with virtual table STAGE_ICEBERG_VTABLE. */
StageIceberg *StageIceberg_init(StageIceberg *this) {
    Fight_init(&this->base);
    this->base.vtable = STAGE_ICEBERG_VTABLE;
    this->roundsStarted = 0;
    return this;
}

/* The stage's destructor: virtual table STAGE_ICEBERG_VTABLE, then Fight's destructor. */
void StageIceberg_destroy(StageIceberg *this, s32 flags) {
    this->base.vtable = STAGE_ICEBERG_VTABLE;
    Fight_destroy(&this->base, flags);
}

/* The mesh nodes of the six parts (st04_initParts, st04_tickParts). */
s32 ST04_PART_NODES[6] = { 4, 2, 3, 5, 7, 6 };

/* The mesh nodes of the two falls, by side (st04_initFalls, st04_tickFalls). */
s32 ST04_FALL_NODES[2] = { 0xE, 0x14 };

/* The items createItemSpawner's entity drops, at their spawn points (negative kinds: pools of ITEM_KIND_POOLS). */
ItemSpawnPoint ST04_ITEM_SPAWN_POINTS[6] = {
    /* flags, kind, x, y, z */
    { 0, -3, -0xB80, -0x800, 0 },
    { 0, -3, 0xB80, -0x800, 0 },
    { 0, -10, -0x8C0, -0xE40, 0 },
    { 0, -10, 0x8C0, -0xE40, 0 },
    { 0, -10, 0, -0x400, 0 },
    { -1 }, /* the end */
};

/* what the stage's init calls */
void st04_copyTexturesB(StageIceberg *this);
void st04_copyTexturesA(StageIceberg *this);
void st04_readImages(StageIceberg *this);
void st04_readClut(StageIceberg *this);
void st04_clearPlunged(StageIceberg *this);
void st04_clearLiftBack(StageIceberg *this);
void func_800D42B4(StageIceberg *this);
void func_800D43D4(StageIceberg *this);
void st04_initParts(StageIceberg *this);
void st04_initFalls(StageIceberg *this);
Entity *St04Snowfall_init(Entity *this, StageIceberg *stage, s32 layer);
Entity *St04Glow_init(Entity *this, StageIceberg *stage);

/* The stage's init: Fight_startRound, Fight_setBounds's bounds, its own state and VRAM copies (the falls,
 * st04_initFalls, only the first time, counted in roundsStarted: a dropped fall stays gone), the two St04Snowfalls
 * (0 through Fight_addStageEntity, 1 through Fight_addEntity), the pulsing St04Glow and createItemSpawner's entity
 * for ST04_ITEM_SPAWN_POINTS.
 * The match depends on the first two sharing `entity` and the third having a block variable of its own: a
 * variable set again later keeps the copy of the new value and the test after the constructor (a plain move to
 * v0 the first time, s0 the last time), a block-local one lets the allocation test jump past that test. */
void StageIceberg_startRound(StageIceberg *this) {
    Entity *entity;

    Fight_startRound(&this->base);
    Fight_setBounds(&this->base, -0x1000, 0x1000, -0x2000, 0x320, 0);
    this->frames = 0;
    this->continueShown = 0;
    this->meshScene = Fight_getMeshScene(&this->base);
    st04_initParts(this);
    st04_copyTexturesA(this);
    if (this->roundsStarted == 0) {
        st04_initFalls(this);
    }
    st04_readImages(this);
    st04_readClut(this);
    st04_clearLiftBack(this);
    func_800D42B4(this);
    func_800D43D4(this);
    st04_clearPlunged(this);
    st04_copyTexturesB(this);
    entity = NEW_ENTITY(0x320, St04Snowfall_init, this, 0);
    if (entity != NULL) {
        Fight_addStageEntity(&this->base, entity);
    }
    entity = NEW_ENTITY(0x320, St04Snowfall_init, this, 1);
    if (entity != NULL) {
        Fight_addEntity(&this->base, entity);
    }
    {
        Entity *pulse = NEW_ENTITY(0x3C8, St04Glow_init, this);

        if (pulse != NULL) {
            Fight_addStageEntity(&this->base, pulse);
        }
    }
    createItemSpawner(&this->base, ST04_ITEM_SPAWN_POINTS, 2);
    this->roundsStarted++;
}

/* the scenery's own steps */
void st04_scrollTexture(StageIceberg *this);
void st04_waveImages(StageIceberg *this);
void st04_loadPulsingClut(StageIceberg *this);
void st04_checkPlunge(StageIceberg *this);
void func_800D44D4(s32 that);
void func_800D4700(StageIceberg *this);
void st04_tickLiftBack(StageIceberg *this);
void st04_tickParts(StageIceberg *this);
void st04_tickFalls(StageIceberg *this);

/* The stage's override of Fight_tickScenery: the base step, both fighters' positions, continueShown; unless the
 * continue prompt is shown or Fight_isPlayHeld holds before the round is over, its nine steps, counted in frames
 * (st00's StageMachine_tickScenery). */
void StageIceberg_tickScenery(StageIceberg *this) {
    Fight_tickScenery(&this->base);
    Fighter_getPosition(Fight_getFighter(&this->base, 0), (Vec3 *)&this->fighterPositions[0]);
    Fighter_getPosition(Fight_getFighter(&this->base, 1), (Vec3 *)&this->fighterPositions[1]);
    if (Fight_isContinueShown(&this->base)) {
        this->continueShown = 1;
    } else {
        this->continueShown = 0;
        if (!Fight_isPlayHeld(&this->base) || Fight_isRoundOver(&this->base)) {
            st04_tickParts(this);
            st04_tickFalls(this);
            st04_scrollTexture(this);
            st04_waveImages(this);
            st04_loadPulsingClut(this);
            st04_tickLiftBack(this);
            st04_checkPlunge(this);
            func_800D4700(this);
            func_800D44D4((s32)this);
            this->frames++;
        }
    }
}

/* Copies the 16 by 32 pixels at (0x2E0, 0x80) and at (0x2E0, 0xC0) in VRAM to (0x2E0, 0xA0) and (0x2E0, 0xE0);
 * the stage's init calls it. */
void st04_copyTexturesB(StageIceberg *this) {
    RECT rect;

    rect.x = 0x2E0;
    rect.y = 0x80;
    rect.w = 16;
    rect.h = 32;
    MoveImage(&rect, 0x2E0, 0xA0);
    rect.x = 0x2E0;
    rect.y = 0xC0;
    rect.w = 16;
    rect.h = 32;
    MoveImage(&rect, 0x2E0, 0xE0);
}

/* Copies the 16 by 64 pixels at (0x358, 0x30) in VRAM to (0x2E0, 0) and to (0x2E0, 0x40); the stage's init
 * calls it first. */
void st04_copyTexturesA(StageIceberg *this) {
    RECT rect;

    rect.x = 0x358;
    rect.y = 0x30;
    rect.w = 16;
    rect.h = 64;
    MoveImage(&rect, 0x2E0, 0);
    rect.x = 0x358;
    rect.y = 0x30;
    rect.w = 16;
    rect.h = 64;
    MoveImage(&rect, 0x2E0, 0x40);
}

/* On even ticks, copies the 16 by 64 pixels at (0x2E0, 63 - update % 64) in VRAM to (0x358, 0x30): a
 * texture that scrolls one line per two ticks. The even test is written "(count ^ 1) & 1" (xori, andi). */
void st04_scrollTexture(StageIceberg *this) {
    s32 count = this->frames;
    RECT rect;

    if ((count ^ 1) & 1) {
        rect.x = 0x2E0;
        rect.y = ~count & 0x3F;
        rect.w = 16;
        rect.h = 64;
        MoveImage(&rect, 0x358, 0x30);
    }
}

/* Reads the two images at (0x340, 0x90) and (0x340, 0xB0) back from VRAM into sourceImages. */
void st04_readImages(StageIceberg *this) {
    s32 i;

    for (i = 0; i < 2; i++) {
        this->imageRects[i].x = 0x340;
        this->imageRects[i].y = 0x90 + i * 0x20;
        this->imageRects[i].w = 0x10;
        this->imageRects[i].h = 0x20;
        StoreImage(&this->imageRects[i], (u_long *)this->sourceImages[i]);
    }
}

void st04_waveImages(StageIceberg *this) {
    s32 row;
    s32 col;
    s32 i;

    for (row = 0; row < 32; row++) {
        for (col = 0; col < 32; col++) {
            s32 idx = (this->frames * 16 + row * 128) & 0xFFF;
            s32 srcCol = (col + (COS_SIN_TABLE[idx].sin >> 9)) & 0x1F;

            for (i = 0; i < 2; i++) {
                this->images[i][row][col] = this->sourceImages[i][row][srcCol];
            }
        }
    }
    for (i = 0; i < 2; i++) {
        LoadImage(&this->imageRects[i], (u_long *)this->images[i]);
    }
}

/* Reads the 16-colour CLUT at (0x330, 0xE6) back from VRAM into clut. */
void st04_readClut(StageIceberg *this) {
    this->clutRect.x = 0x330;
    this->clutRect.y = 0xE6;
    this->clutRect.w = 16;
    this->clutRect.h = 1;
    StoreImage(&this->clutRect, (u_long *)this->clut);
}

/* Loads the CLUT back to VRAM with entry 15 pulsing: a grey-blue level that follows the sine of frames * 64. The
 * copy goes a word (two colours) at a time; the match depends on the do/while and on end set before dst. */
void st04_loadPulsingClut(StageIceberg *this) {
    u32 *src = (u32 *)this->clut;
    u32 *end = (u32 *)&this->clut[16];
    u32 *dst = (u32 *)this->shownClut;
    u8 level;

    do {
        *dst++ = *src++;
    } while (src != end);
    level = (COS_SIN_TABLE[(this->frames << 6) & 0xFFF].sin >> 9) + 0x10;
    this->shownClut[15] = level | ((level >> 2) << 5) | ((level >> 1) << 10);
    LoadImage(&this->clutRect, (u_long *)this->shownClut);
}

/* Clears the stage's plunged flags. */
void st04_clearPlunged(StageIceberg *this) {
    this->plunged[1] = 0;
    this->plunged[0] = 0;
}

/* The states of St04Plunge's quads (St04Plunge_tick): each rises to 0x200 high, falls back spreading out and fading,
 * then steps to done; the draw shows only the rising and falling ones. */
enum { SPLASH_RISING, SPLASH_FALLING, SPLASH_LANDED, SPLASH_DONE };

/* The splash of a fighter who goes below the water: four quads 0x200 wide around random points near where he went
 * in. */
typedef struct St04Plunge {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageIceberg *stage;
    /* 0x1C */ SVECTOR origin; /* the fighter's x and z when he went in, y 0 */
    /* 0x24 */ u16 side;
    /* 0x26 */ u16 frames;
    /* 0x28 */ u16 states[4]; /* by quad: SPLASH_* */
    /* 0x30 */ u8 shades[4]; /* the draw's color, 0x80 at first, fading while the quad falls */
    /* 0x34 */ u16 speeds[4]; /* by quad: random, 0x1F to 0x22, taken from or added to its corners' y */
    /* 0x3C */ s16 heights[4]; /* by quad: how far its top corners are from its center in y, up to 0x200 */
    /* 0x44 */ GridVertex centers[4]; /* within 0x80 of the origin in x and z; word-aligned like the grids' */
    /* 0x64 */ GridVertex corners[4][4];
} St04Plunge; /* size 0xE4 */

St04Plunge *St04Plunge_init(St04Plunge *this, StageIceberg *stage, u16 side);

/* The sound of a fighter who goes below the water. */
#define ST04_SOUND_PLUNGE 0x64

/* A stage step: once per side, when the fighter goes below the water (his y not negative), adds an St04Plunge for
 * that side to the stage and plays ST04_SOUND_PLUNGE. */
void st04_checkPlunge(StageIceberg *this) {
    s32 side;

    for (side = 0; side < 2; side++) {
        if (this->plunged[side] == 0 && this->fighterPositions[side].vy >= 0) {
            Entity *entity = NEW_ENTITY(0xE4, St04Plunge_init, this, side);

            if (entity != NULL) {
                Fight_addStageEntity(&this->base, entity);
            }
            soundControlPlaySound(&SOUND_CONTROL, ST04_SOUND_PLUNGE, 0);
            this->plunged[side] = 1;
        }
    }
}

/* Clears st04_tickLiftBack's state: liftBackStates, liftBackFrames and liftBackPositions. */
void st04_clearLiftBack(StageIceberg *this) {
    /* The match depends on the chained clears: the game stores [1] before [0]. */
    this->liftBackStates[0] = this->liftBackStates[1] = 0;
    this->liftBackFrames[0] = this->liftBackFrames[1] = 0;
    this->liftBackPositions[0].vx = 0;
    this->liftBackPositions[0].vy = 0;
    this->liftBackPositions[0].vz = 0;
    this->liftBackPositions[0].pad = 0;
    this->liftBackPositions[1].vx = 0;
    this->liftBackPositions[1].vy = 0;
    this->liftBackPositions[1].vz = 0;
    this->liftBackPositions[1].pad = 0;
}

/* Keeps the two drifting nodes' places (their y and z, with x +-0x380) and clears the drift. */
void func_800D42B4(StageIceberg *this) {
    MATRIX m;

    copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, 8));
    this->driftHomes[0].vx = 0x380;
    this->driftHomes[0].vy = m.t[1];
    this->driftHomes[0].vz = m.t[2];
    this->driftHomes[0].pad = 0;
    meshSceneSetLocalMatrix(this->meshScene, &m, 8);
    copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, 9));
    this->driftHomes[1].vx = -0x380;
    this->driftHomes[1].vy = m.t[1];
    this->driftHomes[1].vz = m.t[2];
    this->driftHomes[1].pad = 0;
    meshSceneSetLocalMatrix(this->meshScene, &m, 9);
    this->driftOffset = 0;
    this->driftState = 0;
}

/* Keeps the two swaying nodes' places (all three coordinates) and clears the swing. */
void func_800D43D4(StageIceberg *this) {
    MATRIX m;

    copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, 0x10));
    this->swayHomes[0].vx = m.t[0];
    this->swayHomes[0].vy = m.t[1];
    this->swayHomes[0].vz = m.t[2];
    this->swayHomes[0].pad = 0;
    copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, 0x11));
    this->swayHomes[1].vx = m.t[0];
    this->swayHomes[1].vy = m.t[1];
    this->swayHomes[1].vz = m.t[2];
    this->swayHomes[1].pad = 0;
    this->swayFrames = 0;
    this->swayState = 0;
}

/* Steps the two swaying nodes (0x10 and 0x11) and resets the third (0xF): swayState 0 counts swayFrames up, state 1
 * down to 0; each of the first two moves its x by its home's x less swayFrames >> 1 (>> 2 for the second) and its
 * y by its home's y plus a sine of swayFrames (>> 8), the sine shifted 0x100 for the second; the last takes the
 * second's sine. fake match: the parameter is taken as an integer, so its register is not marked a pointer and
 * sched1's alias check keeps the matrix's t[0] store (m.t[0] = y) before the swayHomes load that follows it; the
 * last call loads the scene into a local before the sway's store for the same reason. */
void func_800D44D4(s32 that) {
    MATRIX m;
    s32 swayA;
    s32 swayB;
    s32 y;
    MeshScene *scene;

    switch (((StageIceberg *)that)->swayState) {
    case 0:
        ((StageIceberg *)that)->swayFrames++;
        break;
    case 1:
        ((StageIceberg *)that)->swayFrames--;
        if (((StageIceberg *)that)->swayFrames < 0) {
            ((StageIceberg *)that)->swayState = 0;
        }
        break;
    }
    swayA = COS_SIN_TABLE[(((StageIceberg *)that)->swayFrames << 5) & 0xFFF].sin >> 8;
    swayB = COS_SIN_TABLE[((((StageIceberg *)that)->swayFrames + 0x100) << 5) & 0xFFF].sin >> 8;
    copy32BytesLocal(&m, meshSceneGetLocalMatrix(((StageIceberg *)that)->meshScene, 0x10));
    {
        MATRIX *local = &m;
        s32 x;

        scene = ((StageIceberg *)that)->meshScene;
        x = ((StageIceberg *)that)->swayFrames >> 1;
        y = ((StageIceberg *)that)->swayHomes[0].vx;
        y = y - x;
        m.t[0] = y;
        x = ((StageIceberg *)that)->swayHomes[0].vy;
        x = x + swayA;
        m.t[1] = x;
        meshSceneSetLocalMatrix(scene, local, 0x10);
    }
    copy32BytesLocal(&m, meshSceneGetLocalMatrix(((StageIceberg *)that)->meshScene, 0x11));
    {
        MATRIX *local = &m;
        s32 x;

        scene = ((StageIceberg *)that)->meshScene;
        x = ((StageIceberg *)that)->swayFrames >> 2;
        y = ((StageIceberg *)that)->swayHomes[1].vx;
        y = y - x;
        m.t[0] = y;
        x = ((StageIceberg *)that)->swayHomes[1].vy;
        x = x + swayB;
        m.t[1] = x;
        meshSceneSetLocalMatrix(scene, local, 0x11);
    }
    copy32BytesLocal(&m, meshSceneGetLocalMatrix(((StageIceberg *)that)->meshScene, 0xF));
    {
        MeshScene *ms = ((StageIceberg *)that)->meshScene;

        m.t[1] = swayB;
        meshSceneSetLocalMatrix(ms, &m, 0xF);
    }
}

/* fake match: the game keeps the four hoisted address pointers (the positions' x and y, the fighter positions'
 * x and y) in stack slots 0x50, 0x54, 0x58 and 0x5C. The five repeated `dx = adx; dy = ady;` copies before the
 * test are dead (the last pair folds into the test); they only change GCSE's expression buckets so those
 * pointers land in the game's slots. */
void func_800D4700(StageIceberg *this) {
    MATRIX m;
    VECTOR positions[2];
    s32 step = 0;
    s32 node;
    s32 side;

    switch (this->driftState) {
    case 0:
        this->driftOffset += 8;
        step = 8;
        if (this->driftOffset < 0x190) {
            break;
        }
        this->driftState = 1;
        /* fallthrough */
    case 1:
        this->driftOffset -= 8;
        step = -8;
        if (this->driftOffset < -0x190) {
            this->driftState = 0;
        }
        break;
    }
    copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, 8));
    {
        MATRIX *local = &m;

        m.t[0] = this->driftHomes[0].vx - this->driftOffset;
        meshSceneSetLocalMatrix(this->meshScene, local, 8);
        positions[0].vx = m.t[0];
        positions[0].vy = m.t[1];
        positions[0].vz = m.t[2];
        copy32BytesLocal(local, meshSceneGetLocalMatrix(this->meshScene, 9));
    }
    m.t[0] = this->driftHomes[1].vx + this->driftOffset;
    meshSceneSetLocalMatrix(this->meshScene, &m, 9);
    positions[1].vx = m.t[0];
    positions[1].vy = m.t[1];
    positions[1].vz = m.t[2];
    for (node = 0; node < 2; node++) {
        step = -step;
        for (side = 0; side < 2; side++) {
            s32 dx = positions[node].vx - this->fighterPositions[side].vx;
            s32 dy;
            s32 adx;
            s32 ady;

            adx = ABS(dx);
            dy = positions[node].vy - this->fighterPositions[side].vy;
            ady = ABS(dy);
            dx = adx;
            dy = ady;
            dx = adx;
            dy = ady;
            dx = adx;
            dy = ady;
            dx = adx;
            dy = ady;
            dx = adx;
            dy = ady;
            if (dx < 0x260 && (u32)(dy - 1) < 0xA1 && Fighter_isOnGround(Fight_getFighter(&this->base, side))) {
                this->fighterPositions[side].vx += step;
                Fighter_setPosition(Fight_getFighter(&this->base, side), (Vec3 *)&this->fighterPositions[side]);
            }
        }
    }
}

St04SideSquare *St04SideSquare_init(St04SideSquare *this, StageIceberg *stage, u16 side);

/* Sets the three coordinates of a VECTOR. The match depends on this helper being a function: its arguments
 * (the address, then the values) are all evaluated before the stores, the address as base + index + offset. */
static inline void setVectorXYZ(VECTOR *v, s32 x, s32 y, s32 z) {
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

/* A stage step, per side: state 0 waits for the fighter's y not to be negative, then runs Fighter_takeHit on it, adds
 * an St04SideSquare for the side and keeps its position in liftBackPositions; state 1 moves that position by twice
 * liftBackFrames each frame and puts the character there, and ends after 60 frames. JP puts it there with
 * Fighter_setPosition, Fighter_hold and Fighter_lockSteering; US with Fight_unfreezeFighters and Fighter_setPosition,
 * unless Fight_isRoundOver holds, which ends state 1 at once. */
void st04_tickLiftBack(StageIceberg *this) {
    s32 side;

    for (side = 0; side < 2; side++) {
#if VERSION_US
        Fighter *fighter = Fight_getFighter(&this->base, side);

#endif
        switch (this->liftBackStates[side]) {
        case 0:
            if (this->fighterPositions[side].vy < 0) {
                break;
            }
            Fighter_takeHit(Fight_getFighter(&this->base, side), 0x2000001, (Vec3 *)&ZERO_VECTOR, 0);
            {
                Entity *entity = NEW_ENTITY(0x54, St04SideSquare_init, this, side);

                if (entity != NULL) {
                    Fight_addEntity(&this->base, entity);
                }
            }
            this->liftBackFrames[side] = 0;
            setVectorXYZ(&this->liftBackPositions[side], this->fighterPositions[side].vx, 0,
                         this->fighterPositions[side].vz);
            this->liftBackStates[side]++;
            /* fallthrough */
        case 1: {
#if VERSION_US
            this->liftBackPositions[side].vy += this->liftBackFrames[side] * 2;
            if (!Fight_isRoundOver(&this->base)) {
                Fight_unfreezeFighters(&this->base);
                Fighter_setPosition(fighter, (Vec3 *)&this->liftBackPositions[side]);
            } else {
                this->liftBackStates[side]++;
            }
#else
            Fighter *fighter;
            Vec3 position;

            this->liftBackPositions[side].vy += this->liftBackFrames[side] * 2;
            fighter = Fight_getFighter(&this->base, side);
            position.vx = this->liftBackPositions[side].vx;
            position.vy = this->liftBackPositions[side].vy;
            position.vz = this->liftBackPositions[side].vz;
            Fighter_setPosition(fighter, &position);
            Fighter_hold(Fight_getFighter(&this->base, side), 1);
            Fighter_lockSteering(Fight_getFighter(&this->base, side));
#endif
            if (++this->liftBackFrames[side] >= 60) {
                this->liftBackStates[side]++;
            }
            break;
        }
        }
    }
}

/* Home positions of the six falling parts, in ST04_PART_NODES order. */
const VECTOR ST04_PART_HOMES[6] = {
    { -0x777, -0xA8F, 0x140, 0x1000 },
    { -0x2C6, -0xA8F, -0x9B, 0x1000 },
    { 0x684, -0xA8F, -0x9B, 0x1000 },
    { 0x762, -0xA8F, 0x14C, 0x1000 },
    { -0x636, -0x60A, -0x9B, 0x1000 },
    { 0x9E, -8, -0xA7, 0x1000 },
};

struct St04PartHit;
struct St04PartHit *St04PartHit_init(struct St04PartHit *this, StageIceberg *stage, Vec3 *position, s32 index);

/* Clears the four words of a VECTOR. The match depends on this helper: it takes the vector's address once,
 * where the fields written out each add the offset to their store. */
static inline void clearVector(VECTOR *v) {
    v->vx = 0;
    v->vy = 0;
    v->vz = 0;
    v->pad = 0;
}

/* Sets up the six parts: each one's home (ST04_PART_HOMES) and position at its node of ST04_PART_NODES, a random scale
 * and its St04PartHit. The match depends on the home table being const and the position pointer local: without them
 * the compiler computes the position stores from addresses folded with their offsets, and reorders them. */
void st04_initParts(StageIceberg *this) {
    MatrixWords m;
    VECTOR zero;
    s32 part;

    clearVector(&zero);
    for (part = 0; part < 6; part++) {
        copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, ST04_PART_NODES[part]));
        this->partScales[part] = Fight_random(&this->base) & 0xFFF;
        this->partPositions[part].vx = this->partHomes[part].vx = ST04_PART_HOMES[part].vx;
        this->partPositions[part].vy = this->partHomes[part].vy = ST04_PART_HOMES[part].vy;
        this->partPositions[part].vz = this->partHomes[part].vz = ST04_PART_HOMES[part].vz;
        {
            s32 scale = this->partScales[part];

            m.words[1] = 0;
            m.words[3] = 0;
            m.words[0] = scale;
            m.words[2] = scale;
            m.words[4] = scale;
        }
        {
            VECTOR *position = &this->partPositions[part];

            m.m.t[0] = position->vx;
            m.m.t[1] = position->vy;
            m.m.t[2] = position->vz;
        }
        meshSceneSetLocalMatrix(this->meshScene, &m.m, ST04_PART_NODES[part]);
        clearVector(&this->partForces[part]);
        clearVector(&this->partVelocities[part]);
        this->partAngles[part] = 0;
        this->partStates[part] = 1;
        {
            Entity *entity = NEW_ENTITY(0xA0, St04PartHit_init, this, &zero, part);

            if (entity != NULL) {
                Fight_addStageEntity(&this->base, entity);
            }
        }
    }
}

/* Resets one part's state: its force, velocity, scale, angle and frames cleared, its position set back home. */
void st04_resetPart(StageIceberg *this, s32 part) {
    clearVector(&this->partForces[part]);
    clearVector(&this->partVelocities[part]);
    this->partScales[part] = 0;
    this->partAngles[part] = 0;
    this->partFrames[part] = 0;
    this->partPositions[part].vx = this->partHomes[part].vx;
    this->partPositions[part].vy = this->partHomes[part].vy;
    this->partPositions[part].vz = this->partHomes[part].vz;
}

/* Whether a fighter is under a part: within 0x100 of it in x and between its y and 0x200 below. Part 5 rides on
 * side 1's fall (its position is offset by that fallPosition) and counts only while that fall's state is below 4. */
s32 st04_isFighterUnderPart(StageIceberg *this, s32 part) {
    s32 i;

    if (part != 5) {
        for (i = 0; i < 2; i++) {
            if (ABS(this->fighterPositions[i].vx - this->partPositions[part].vx) < 0x100
                && ABS(this->fighterPositions[i].vy - (this->partPositions[part].vy + 0x100)) < 0x100) {
                return 1;
            }
        }
    } else {
        if (this->fallStates[1] >= 4) {
            return 0;
        }
        for (i = 0; i < 2; i++) {
            if (ABS(this->fighterPositions[i].vx - (this->partPositions[part].vx + this->fallPosition[1].vx)) < 0x100
                && ABS(this->fighterPositions[i].vy - (this->partPositions[part].vy + 0x100 + this->fallPosition[1].vy))
                       < 0x100) {
                return 1;
            }
        }
    }
    return 0;
}

struct St04PartDust;
struct St04PartImpact;
struct St04PartDust *St04PartDust_init(struct St04PartDust *this, StageIceberg *stage, VECTOR position);
struct St04PartImpact *St04PartImpact_init(struct St04PartImpact *this, StageIceberg *stage, VECTOR position);
s32 st04_stepPart(StageIceberg *this, s32 part);

/* The sound of a part that lands. */
#define ST04_SOUND_PART_LANDED 0x63

/* The stage taken row vectors further on, so that the first element of one of its VECTOR arrays is the array's row.
 * The match depends on this helper being a function and on its integer sum: the address is then a plain sum the
 * scheduler can't tell from the stack, which keeps each word's store before the next word's load in the copies of
 * st04_tickParts. */
static inline StageIceberg *stageAtRow(StageIceberg *stage, s32 row) {
    return (StageIceberg *)(row * sizeof(VECTOR) + (s32)stage);
}

/* Steps each part by its state: reset, grow back, wait for a fighter under it (St04PartDust), wait 0x3D frames, fall
 * until it lands (sound 0x63), then St04PartImpact; its node takes its position, scale and angle.
 * The match depends on the two effects being given a copy of the position made in the call (position). */
void st04_tickParts(StageIceberg *this) {
    MatrixWords m;
    VECTOR offset;
    VECTOR position;
    s32 part;

    for (part = 0; part < 6; part++) {
        switch (this->partStates[part]) {
        case 0:
            st04_resetPart(this, part);
            this->partStates[part]++;
            break;
        case 1:
            this->partScales[part] += 8;
            if ((s16)this->partScales[part] < 0x1000) {
                break;
            }
            this->partStates[part]++;
            /* fallthrough */
        case 2: {
            Entity *entity;

            if (st04_isFighterUnderPart(this, part) != 1) {
                break;
            }
            if (part == 5) {
                offset.vx = this->partPositions[5].vx + this->fallPosition[1].vx;
                offset.vy = this->partPositions[5].vy + this->fallPosition[1].vy;
                offset.vz = this->partPositions[5].vz;
                entity = NEW_ENTITY(0xE4, St04PartDust_init, this, position = offset);
            } else {
                entity =
                    NEW_ENTITY(0xE4, St04PartDust_init, this, position = stageAtRow(this, part)->partPositions[0]);
            }
            if (entity != NULL) {
                Fight_addStageEntity(&this->base, entity);
            }
            this->partStates[part]++;
            this->partFrames[part] = 0;
            /* fallthrough */
        }
        case 3:
            this->partFrames[part]++;
            if (this->partFrames[part] < 0x3D) {
                break;
            }
            this->partStates[part]++;
            /* fallthrough */
        case 4:
            if (st04_stepPart(this, part) != 1) {
                break;
            }
            this->partScales[part] = 0;
            soundControlPlaySound(&SOUND_CONTROL, ST04_SOUND_PART_LANDED, 0);
            this->partStates[part]++;
            /* fallthrough */
        case 5:
            this->partStates[part] = 0;
            {
                Entity *entity =
                    NEW_ENTITY(0x58, St04PartImpact_init, this, position = stageAtRow(this, part)->partPositions[0]);

                if (entity != NULL) {
                    Fight_addStageEntity(&this->base, entity);
                }
            }
            break;
        }
        copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, ST04_PART_NODES[part]));
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = this->partPositions[part].vx;
        m.m.t[1] = this->partPositions[part].vy;
        m.m.t[2] = this->partPositions[part].vz;
        {
            s32 scale = this->partScales[part];

            m.words[1] = 0;
            m.words[3] = 0;
            m.words[0] = scale;
            m.words[2] = scale;
            m.words[4] = scale;
        }
        {
            MATRIX *matrix = &m.m;

            matrixRotateZ(matrix, -this->partAngles[part]);
            meshSceneSetLocalMatrix(this->meshScene, matrix, ST04_PART_NODES[part]);
        }
    }
}

/* One fall step of a part (st04_stepFall's twin, with a mass of 2): gravity into its force, the force into the
 * velocity and the step (in 256ths) into the position. Then the segment from the old position to 0x100 below the new
 * one (for part 5, from its position plus side 1's fallPosition down 0x100) is cast at the map (testMapRay); on a
 * hit the part goes back to the segment's start and its fall stops. Returns whether it hit. */
s32 st04_stepPart(StageIceberg *this, s32 part) {
    Vec3 start;
    Vec3 end;
    Vec3 step;

    start.vx = this->partPositions[part].vx;
    start.vy = this->partPositions[part].vy;
    start.vz = 0;
    this->partForces[part].vy += 0x71C;
    integrateForce(&step, (Vec3 *)&this->partVelocities[part], (Vec3 *)&this->partForces[part], 0x20000);
    clearVector(&this->partForces[part]);
    this->partPositions[part].vx += step.vx >> 8;
    this->partPositions[part].vy += step.vy >> 8;
    if (part != 5) {
        end.vx = this->partPositions[part].vx;
        end.vy = this->partPositions[part].vy + 0x100;
    } else {
        start.vx = this->partPositions[5].vx + this->fallPosition[1].vx;
        start.vy = this->partPositions[5].vy + this->fallPosition[1].vy;
        end.vx = this->partPositions[5].vx + this->fallPosition[1].vx;
        /* The match depends on this order of the sum (fold turns it into pos + (fall + 0x100)). */
        end.vy = this->partPositions[5].vy + 0x100 + this->fallPosition[1].vy;
    }
    end.vz = 0;
    if (testMapRay(&start, &end)) {
        this->partPositions[part].vx = start.vx;
        this->partPositions[part].vy = start.vy;
        this->partVelocities[part].vy = 0;
        return 1;
    }
    return 0;
}

/* Sets up both sides' falls: each one's home and position from its node of ST04_FALL_NODES, which it shows. */
void st04_initFalls(StageIceberg *this) {
    MATRIX m;
    s32 side;

    for (side = 0; side < 2; side++) {
        copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, ST04_FALL_NODES[side]));
        this->fallPosition[side].vx = this->fallHome[side].vx = m.t[0];
        this->fallPosition[side].vy = this->fallHome[side].vy = m.t[1];
        this->fallPosition[side].vz = this->fallHome[side].vz = m.t[2];
        clearVector(&this->fallForce[side]);
        clearVector(&this->fallVelocity[side]);
        this->fallAngles[side] = 0;
        this->fallStates[side] = 0;
        this->fallStrengths[side] = 0x1000;
        meshSceneShowNode(this->meshScene, ST04_FALL_NODES[side]);
    }
}

/* Resets one side's fall: its force, velocity, frames and angle cleared, its scale and strength set to 0x1000, its
 * position set back to its home. */
void st04_resetFall(StageIceberg *this, s32 side) {
    clearVector(&this->fallForce[side]);
    clearVector(&this->fallVelocity[side]);
    this->fallScales[side] = 0x1000;
    this->fallAngles[side] = 0;
    this->fallFrames[side] = 0;
    this->fallStrengths[side] = 0x1000;
    this->fallPosition[side].vx = this->fallHome[side].vx;
    this->fallPosition[side].vy = this->fallHome[side].vy;
    this->fallPosition[side].vz = this->fallHome[side].vz;
}

/* By side, the area where fighters on the ground weigh the fall down (st04_weighDownFall): x past [0].vx toward the
 * side, y between [1].vy and [0].vy. */
VECTOR ST04_FALL_AREAS[2][2] = {
    { { -0x780, -0x580, 0, 0 }, { -0xCC0, -0x800, 0, 0 } },
    { { 0x780, -0x580, 0, 0 }, { 0xCC0, -0x800, 0, 0 } },
};

/* Lowers side's fall strength by mass >> 13 of each fighter on the ground in its area of ST04_FALL_AREAS (in x past
 * [side][0] toward the side, in y between [side][1] and [side][0]) and returns it. */
s32 st04_weighDownFall(StageIceberg *this, s32 side) {
    s32 strength = this->fallStrengths[side];
    s32 i;

    for (i = 0; i < 2; i++) {
        if (side == 0) {
            if (this->fighterPositions[i].vx > ST04_FALL_AREAS[side][0].vx) {
                continue;
            }
        } else if (this->fighterPositions[i].vx < ST04_FALL_AREAS[side][0].vx) {
            continue;
        }
        if (this->fighterPositions[i].vy > ST04_FALL_AREAS[side][0].vy
            || this->fighterPositions[i].vy < ST04_FALL_AREAS[side][1].vy) {
            continue;
        }
        if (Fighter_isOnGround(Fight_getFighter(&this->base, i))) {
            strength -= Fight_getFighter(&this->base, i)->mass >> 13;
        }
    }
    this->fallStrengths[side] = strength;
    return strength;
}

struct St04FallSplash;
struct St04FallSplash *St04FallSplash_init(struct St04FallSplash *this, StageIceberg *stage, VECTOR position);
s32 st04_stepFall(StageIceberg *this, s32 side);

/* Stores the absolute value of value. The match depends on this helper taking a pointer (as setCornerHeight's height):
 * the instructions it adds before the addresses are folded change the size of GCSE's table, whose order gives the
 * addresses kept on the stack their slots. */
static inline void storeAbs(s32 *absolute, s32 value) {
    *absolute = ABS(value);
}

/* Steps each side's fall by its state: reset, wear down (st04_weighDownFall), tilt for 0x100 frames, drop until it is
 * below the water (three St04FallSplashes and sound 0x64, as a plunge), then drift outwards for 0x190 frames, its node
 * hidden at 0x15E; the node takes the fall's position, scale and angle. While it drifts, it carries the fighters who
 * stand on it. */
void st04_tickFalls(StageIceberg *this) {
    MatrixWords m;
    Vec3 position;
    s32 step = 0;
    s32 side;

    for (side = 0; side < 2; side++) {
        switch (this->fallStates[side]) {
        case 0:
            st04_resetFall(this, side);
            this->fallStates[side]++;
            break;
        case 1:
            if (st04_weighDownFall(this, side) > 0) {
                break;
            }
            this->fallStates[side]++;
            this->fallFrames[side] = 0;
            /* fallthrough */
        case 2:
            this->fallAngles[side] = this->fallFrames[side] >> 5;
            if (side != 0) {
                this->fallAngles[side] = -this->fallAngles[side];
            }
            if (++this->fallFrames[side] < 0x100) {
                break;
            }
            this->fallStates[side]++;
            /* fallthrough */
        case 3: {
            s32 i;

            if (st04_stepFall(this, side) != 1) {
                break;
            }
            for (i = 0; i < 3; i++) {
                VECTOR splashPosition;
                VECTOR passedPosition; /* the match depends on passing a copy */
                Entity *entity;

                splashPosition.vx = i * 0x1C0 + 0x7D0;
                splashPosition.vy = 0;
                splashPosition.vz = -0x400;
                if (side == 0) {
                    splashPosition.vx = -splashPosition.vx;
                }
                entity = NEW_ENTITY(0x6C, St04FallSplash_init, this, passedPosition = splashPosition);
                if (entity != NULL) {
                    Fight_addStageEntity(&this->base, entity);
                }
            }
            this->fallFrames[side] = 0;
            soundControlPlaySound(&SOUND_CONTROL, ST04_SOUND_PLUNGE, 0);
            this->fallStates[side]++;
            /* fallthrough */
        }
        case 4:
            if (side != 0) {
                step = 8;
                this->fallPosition[side].vx += 8;
            } else {
                step = -8;
                this->fallPosition[0].vx -= 8;
            }
            if (++this->fallFrames[side] == 0x15E) {
                meshSceneHideNode(this->meshScene, ST04_FALL_NODES[side]);
            }
            if (this->fallFrames[side] >= 0x190) {
                this->fallStates[side]++;
            }
            break;
        }
        copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, ST04_FALL_NODES[side]));
        {
            s32 x = this->fallPosition[side].vx;
            s32 y = this->fallPosition[side].vy;
            s32 z = this->fallPosition[side].vz;

            m.words[0] = ONE;
            m.words[1] = 0;
            m.words[2] = ONE;
            m.words[3] = 0;
            m.words[4] = ONE;
            m.m.t[0] = x;
            m.m.t[1] = y;
            m.m.t[2] = z;
        }
        {
            s32 scale = this->fallScales[side];

            m.words[1] = 0;
            m.words[3] = 0;
            m.words[0] = scale;
            m.words[2] = scale;
            m.words[4] = scale;
        }
        {
            MATRIX *matrix = &m.m;

            matrixRotateZ(matrix, -this->fallAngles[side]);
            meshSceneSetLocalMatrix(this->meshScene, matrix, ST04_FALL_NODES[side]);
        }
        position.vx = m.m.t[0];
        position.vy = m.m.t[1];
        position.vz = m.m.t[2];
        if (this->fallStates[side] == 4) {
            s32 i;

            for (i = 0; i < 2; i++) {
                s32 dx;
                s32 dy;
                s32 isOnFall = 0;

                storeAbs(&dx, position.vx - this->fighterPositions[i].vx);
                storeAbs(&dy, position.vy - this->fighterPositions[i].vy);
                if (side == 0) {
                    if (dx < 0x500 && (u32)(dy - 1) < 0xE8) {
                        isOnFall = 1;
                    }
                } else {
                    if (dx < 0x500 && (u32)(dy - 1) < 0xF5) {
                        isOnFall = 1;
                    }
                }
                if (isOnFall && Fighter_isOnGround(Fight_getFighter(&this->base, i))) {
                    this->fighterPositions[i].vx += step;
                    Fighter_setPosition(Fight_getFighter(&this->base, i), (Vec3 *)&this->fighterPositions[i]);
                }
            }
        }
    }
}

/* One fall step of a side's fallPosition: gravity into the force, the force over a mass of 3 into the velocity and
 * the step (in 256ths) into the position. Returns whether it is below the floor (y > 0), stopping its fall there. */
s32 st04_stepFall(StageIceberg *this, s32 side) {
    /* The match depends on landed's initialisation here (the game keeps it in a saved register across the call). */
    Vec3 step;
    s32 landed = 0;

    this->fallForce[side].vy += 0x71C;
    integrateForce(&step, (Vec3 *)&this->fallVelocity[side], (Vec3 *)&this->fallForce[side], 0x30000);
    clearVector(&this->fallForce[side]);
    this->fallPosition[side].vx += step.vx >> 8;
    this->fallPosition[side].vy += step.vy >> 8;
    this->fallPosition[side].vz += step.vz >> 8;
    if (this->fallPosition[side].vy > 0) {
        this->fallVelocity[side].vy = 0;
        landed = 1;
    }
    return landed;
}

/* The states of St04PartDust's quads (St04PartDust_tick); they are drawn until done. */
enum { QUAD_SHOWING, QUAD_FADING, QUAD_DONE };

/* The dust that falls from a part once a fighter is under it, 0x3D frames before it drops (St04PartDust_init, virtual
 * table ST04_PART_DUST_VTABLE, 0xE4 bytes; st04_tickParts): four 0x80-wide quads around the part's position,
 * each at a random x within 0x40 of it. */
typedef struct St04PartDust {
    /* 0x00 */ Entity entity;
    /* 0x18 */ VECTOR position; /* cut to 16 bits at construction */
    /* 0x28 */ u16 states[4];   /* by quad: QUAD_*, drawn until QUAD_DONE */
    /* 0x30 */ s16 greys[4];    /* by quad: its color's grey (the low byte) */
    /* 0x38 */ u16 frames;      /* one more a tick (St04PartDust_tick) */
    /* 0x3A */ u16 speeds[4];   /* by quad: 3 to 10 at random, added to its corners' y */
    /* 0x42 */ s16 unk42;
    /* 0x44 */ GridVertex centers[4];    /* word-aligned: see GridVertex (St04PartDust_tick's match depends on it) */
    /* 0x64 */ GridVertex corners[4][4];
} St04PartDust; /* size 0xE4 */

/* Constructs the quads at a part's position (cut to 16 bits): per quad a random speed of 3 to 10, a center at a random
 * x within 0x40 of the position and the 0x80 square around it at z -0x100. */
St04PartDust *St04PartDust_init(St04PartDust *this, StageIceberg *stage, VECTOR position) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST04_PART_DUST_VTABLE.entries;
    this->frames = 0;
    this->position.vx = (s16)position.vx;
    this->position.vy = (s16)position.vy;
    this->position.vz = (s16)position.vz;
    for (i = 0; i < 4; i++) {
        this->states[i] = QUAD_SHOWING;
        this->speeds[i] = (Fight_random(&stage->base) & 7) + 3;
        this->greys[i] = 0;
        /* The match depends on a signed random (St04Plunge_init's sum: fold makes it random + (x - 0x40)). */
        this->centers[i].vx = ((s32)Fight_random(&stage->base) & 0x7F) - 0x40 + this->position.vx;
        this->centers[i].vy = this->position.vy;
        this->corners[i][0].vx = this->corners[i][2].vx = this->centers[i].vx - 0x40;
        this->corners[i][1].vx = this->corners[i][3].vx = this->centers[i].vx + 0x40;
        this->corners[i][0].vy = this->corners[i][1].vy = this->centers[i].vy - 0x40;
        this->corners[i][2].vy = this->corners[i][3].vy = this->centers[i].vy + 0x40;
        this->corners[i][0].vz = this->corners[i][1].vz = this->corners[i][2].vz = this->corners[i][3].vz = -0x100;
    }
    return this;
}

/* St04PartDust's destructor. */
void St04PartDust_destroy(Entity *this, s32 flags) {
    this->vtable = &ST04_PART_DUST_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St04PartDust's tick. Each showing quad moves by its speed and brightens (twice its distance from its center, at most
 * 0x80) until it is 0x80 away, then fades as it moves on over the next 0x80; there it goes back around its center, to
 * show again while the entity is younger than 41 frames, else done. Once no quad moves and the entity is 41 frames
 * old, it deletes itself. The match depends on the parameter copied into this (the game's this keeps the lower
 * register) and on the done state's own case (GCC then pivots the switch's compare tree on 1). */
void St04PartDust_tick(St04PartDust *entity) {
    St04PartDust *this = entity;
    s32 moving = 0;
    s32 i;
    s16 distance;
    s32 speed;

    for (i = 0; i < 4; i++) {
        switch (this->states[i]) {
        case QUAD_SHOWING:
            moving = 1;
            distance = ABS(this->corners[i][0].vy - this->centers[i].vy);
            speed = this->speeds[i];
            this->greys[i] = distance * 2;
            if (this->greys[i] > 0x80) {
                this->greys[i] = 0x80;
            }
            this->corners[i][0].vy += speed;
            this->corners[i][1].vy += speed;
            this->corners[i][2].vy += speed;
            this->corners[i][3].vy += speed;
            if (distance < 0x80) {
                break;
            }
            this->states[i]++;
            /* fall through */
        case QUAD_FADING:
            moving = 1;
            distance = ABS(this->corners[i][0].vy - this->centers[i].vy) - 0x80;
            speed = this->speeds[i];
            this->greys[i] = 0x80 - distance;
            if (this->greys[i] < 0) {
                this->greys[i] = 0;
            }
            this->corners[i][0].vy += speed;
            this->corners[i][1].vy += speed;
            this->corners[i][2].vy += speed;
            this->corners[i][3].vy += speed;
            if (distance >= 0x80) {
                if (this->frames < 41) {
                    this->states[i] = QUAD_SHOWING;
                } else {
                    this->states[i]++;
                }
                this->corners[i][0].vy = this->corners[i][1].vy = this->centers[i].vy - 0x40;
                this->corners[i][2].vy = this->corners[i][3].vy = this->centers[i].vy + 0x40;
                this->greys[i] = 0;
            }
            break;
        case QUAD_DONE:
            break;
        }
    }
    if (this->frames >= 41 && !moving) {
        entityDelete(&this->entity);
    } else {
        this->frames++;
    }
}

/* St04PartDust's draw, when a sphere of radius 0x5A at its position is in view: each quad not done yet,
 * in its grey, with the 32 by 32 picture at (0, 0x20) of the texture page at x 0x200 and the CLUT at (0x230, 0xF6),
 * semi-transparent (abr 3: a quarter of it added). */
void St04PartDust_draw(St04PartDust *this, Camera *camera) {
    PolyFT4Shape shape;
    u8 grey;
    s32 i;

    shape.flags = 0;
    if (cameraIsSphereVisible(camera, &this->position, 0x5A)) {
        gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
        UV_BYTES(shape.uv0)[0] = 0;
        UV_BYTES(shape.uv0)[1] = 0x20;
        UV_BYTES(shape.uv1)[0] = 0x1F;
        UV_BYTES(shape.uv1)[1] = 0x20;
        UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv2)[1] = 0x3F;
        UV_BYTES(shape.uv3)[0] = 0x1F;
        UV_BYTES(shape.uv3)[1] = 0x3F;
        shape.tpage = getTPage(0, 3, 0x200, 0);
        shape.clut = getClut(0x230, 0xF6);
        shape.flags |= SPRITE_SEMI_TRANS | 3;
        for (i = 0; i < 4; i++) {
            if (this->states[i] < QUAD_DONE) {
                /* a GridVertex has an SVECTOR's layout */
                shape.corners[0] = (SVECTOR *)&this->corners[i][0];
                shape.corners[1] = (SVECTOR *)&this->corners[i][1];
                shape.corners[2] = (SVECTOR *)&this->corners[i][2];
                shape.corners[3] = (SVECTOR *)&this->corners[i][3];
                grey = this->greys[i];
                shape.color = grey | grey << 8 | grey << 16;
                PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
            }
        }
    }
}

/* Snow (St04Snowfall_init, virtual table ST04_SNOWFALL_VTABLE), two made by StageIceberg_startRound: layer 0 behind
 * the arena (z 0x500), layer 1 in front of it (z -0x500); 32 flakes that fall, sway by their phases and drift with a
 * wind whose random target the tick's states change; a flake below y 0x680 starts again at -0x1100. */
typedef struct St04Snowfall {
    /* 0x000 */ Entity entity;
    /* 0x018 */ StageIceberg *stage;
    /* 0x01C */ u16 timer; /* the state's frames (0x200 in state 0, 0x400 in state 2) */
    /* 0x01E */ u16 state; /* 0 to 3 (St04Snowfall_tick) */
    /* 0x020 */ VECTOR target; /* random x and y in state 1, which drift eases toward */
    /* 0x030 */ VECTOR drift; /* added to every point's x each tick */
    /* 0x040 */ u16 phases[32];
    /* 0x080 */ u8 greys[32]; /* each point's grey (St04Snowfall_draw) */
    /* 0x0A0 */ u16 speeds[32]; /* 8 to 39 at random: added to the point's y and phase each tick */
    /* 0x0E0 */ s16 startXs[32]; /* each point's start x */
    /* 0x120 */ VECTOR points[32];
} St04Snowfall; /* size 0x320 */

/* Constructs an St04Snowfall: initializes 32 flakes across x and y (at z 0x500 for layer 0, -0x500 otherwise)
 * with random speeds and initial greys, then clears the wind state and vectors. */
Entity *St04Snowfall_init(Entity *entity, StageIceberg *stage, s32 layer) {
    St04Snowfall *this = (St04Snowfall *)entity;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST04_SNOWFALL_VTABLE.entries;
    this->stage = stage;
    for (i = 0; i < 32; i++) {
        s32 grey;

        this->startXs[i] = ((Fight_random(&stage->base) & 0x1F) - 15) << 7;
        this->points[i].vx = this->startXs[i];
        this->points[i].vy = i << 6;
        if (layer != 0) {
            this->points[i].vz = -0x500;
        } else {
            this->points[i].vz = 0x500;
        }
        this->speeds[i] = (Fight_random(&stage->base) & 0x1F) + 8;
        grey = (COS_SIN_TABLE[(this->phases[i] << 1) & 0xFFF].sin >> 6) - 0x80;
        this->greys[i] = grey;
        this->phases[i] = 0;
    }
    this->state = 0;
    this->timer = 0;
    this->target.vx = 0;
    this->target.vy = 0;
    this->target.vz = 0;
    this->target.pad = 0;
    this->drift.vx = 0;
    this->drift.vy = 0;
    this->drift.vz = 0;
    this->drift.pad = 0;
    return &this->entity;
}

/* St04Snowfall's destructor. */
void St04Snowfall_destroy(Entity *this, s32 flags) {
    this->vtable = &ST04_SNOWFALL_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The match depends on the phases pointer local: loop.c sees its array base as invariant, leaving the loop's
 * movable budget for the two points bases it strength-reduces. */
void St04Snowfall_tick(St04Snowfall *this, Fight *fight) {
    s32 i;
    u16 *phases;

    switch (this->state) {
    case 0:
        if (++this->timer < 0x200) {
            break;
        }
        this->state++;
        /* fallthrough */
    case 1:
        this->target.vx = ((Fight_random(fight) & 0x3F) - 0x1F) << 1;
        this->target.vy = (Fight_random(fight) & 0x3F) - 0x1F;
        this->state++;
        /* fallthrough */
    case 2: {
        s32 targetX = this->target.vx - 7;
        s32 targetY = this->target.vy - 7;

        this->timer++;
        this->drift.vx += (targetX - this->drift.vx) >> 3;
        this->drift.vy += (targetY - this->drift.vy) >> 3;
        if (this->timer < 0x400) {
            break;
        }
        this->state++;
        /* fallthrough */
    }
    case 3:
        this->drift.vx -= (this->drift.vx + 7) >> 3;
        this->drift.vy -= (this->drift.vy + 7) >> 3;
        if (this->drift.vx == 0 && this->drift.vy == 0) {
            this->target.vx = 0;
            this->target.vy = 0;
            this->target.vz = 0;
            this->target.pad = 0;
            this->drift.vx = 0;
            this->drift.vy = 0;
            this->drift.vz = 0;
            this->drift.pad = 0;
            this->timer = 0;
            this->state = 0;
        }
        break;
    }
    phases = this->phases;
    for (i = 0; i < 32; i++) {
        s32 sine = COS_SIN_TABLE[phases[i] & 0xFFF].sin;

        this->points[i].vx += (sine >> 9) + this->drift.vx;
        this->points[i].vy += this->speeds[i];
        if (this->points[i].vy >= 0x681) {
            this->points[i].vx = this->startXs[i];
            this->points[i].vy = -0x1100;
        }
        this->greys[i] = (COS_SIN_TABLE[(phases[i] << 1) & 0xFFE].sin >> 6) - 0x80;
        phases[i] += this->speeds[i];
    }
}

/* Corners of a snowflake's quad relative to its center, in texture order. */
const SVECTOR ST04_SNOWFLAKE_CORNERS[4] = {
    { -0x20, -0x20, 0, 0x1000 },
    { 0x20, -0x20, 0, 0x1000 },
    { -0x20, 0x20, 0, 0x1000 },
    { 0x20, 0x20, 0, 0x1000 },
};

/* St04Snowfall's draw: unless the continue prompt is shown, each of the 32 flakes as a square with the 32 by 32
 * picture at (0, 0) of the texture page at x 0x200 and the CLUT at (0x230, 0xFF), added in the point's grey.
 * The match depends on the camera parameter typed Camera * and on matrix taken inside the loop (loop hoists it into
 * a saved register after i's start; the translation is stored straight into m). */
void St04Snowfall_draw(St04Snowfall *this, Camera *camera) {
    MatrixWords m;
    MATRIX *matrix;
    PolyFT4Shape shape;
    VECTOR *point;
    s32 x, y, z;
    s32 i;

    if (this->stage->continueShown == 0) {
        shape.corners[0] = &ST04_SNOWFLAKE_CORNERS[0];
        shape.corners[1] = &ST04_SNOWFLAKE_CORNERS[1];
        shape.corners[2] = &ST04_SNOWFLAKE_CORNERS[2];
        shape.corners[3] = &ST04_SNOWFLAKE_CORNERS[3];
        UV_BYTES(shape.uv0)[0] = 0;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[0] = 0x1F;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv2)[1] = 0x1F;
        UV_BYTES(shape.uv3)[0] = 0x1F;
        UV_BYTES(shape.uv3)[1] = 0x1F;
        shape.tpage = getTPage(0, 1, 0x200, 0);
        shape.clut = getClut(0x230, 0xFF);
        shape.flags = SPRITE_SEMI_TRANS | 1;
        for (i = 0; i < 32; i++) {
            u8 grey;

            matrix = &m.m;
            point = &this->points[i];
            x = point->vx;
            y = point->vy;
            z = point->vz;
            m.words[0] = ONE;
            m.words[1] = 0;
            m.words[2] = ONE;
            m.words[3] = 0;
            m.words[4] = ONE;
            m.m.t[0] = x;
            m.m.t[1] = y;
            m.m.t[2] = z;
            setModelMatrix(matrix);
            grey = this->greys[i];
            shape.color = grey | grey << 8 | grey << 16;
            PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        }
    }
}

/* Constructs an St04PartImpact at a part's position (the stage is not kept): a 0x200 by 0x200 quad whose bottom edge
 * is 0x180 below the position. The position is cut to 16 bits, as the quad's SVECTORs hold it. */
St04PartImpact *St04PartImpact_init(St04PartImpact *this, StageIceberg *stage, VECTOR position) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST04_PART_IMPACT_VTABLE.entries;
    this->state = this->timer = 0;
    this->picture = 0;
    this->position.vx = (s16)position.vx;
    this->position.vy = (s16)position.vy;
    this->position.vz = (s16)position.vz;
    this->greys[0] = 0x80;
    this->greys[1] = 0;
    this->bottom.vx = this->position.vx;
    this->bottom.vy = this->position.vy + 0x180;
    this->bottom.vz = this->position.vz;
    this->corners[0].vx = this->corners[2].vx = this->position.vx - 0x100;
    this->corners[1].vx = this->corners[3].vx = this->position.vx + 0x100;
    this->corners[0].vy = this->corners[1].vy = this->bottom.vy - 0x200;
    this->corners[2].vy = this->corners[3].vy = this->bottom.vy;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = this->bottom.vz;
    return this;
}

/* St04PartImpact's destructor. */
void St04PartImpact_destroy(Entity *this, s32 flags) {
    this->vtable = &ST04_PART_IMPACT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St04PartImpact's tick: the quad rises off its base and sinks back. State 0 waits two frames and shows picture 1;
 * state 1 moves the four corners up (y less) by a quarter of what the rise lacks to 0x79, the first picture's grey
 * 0x80 less the rise and the second's the rise; state 2 moves them up by 1 and, while the timer is below 9 (always:
 * state 1 clears it), shows picture 2 and goes on to state 3 at once; state 3 moves them down by 8 a frame, the second
 * picture's grey the height above the base, until it is back, then deletes the quad. */
void St04PartImpact_tick(St04PartImpact *this) {
    s16 height;
    s32 step;

    switch (this->state) {
    case 0:
        if (++this->timer < 2) {
            break;
        }
        this->picture = 1;
        this->state++;
    case 1:
        height = ABS(this->bottom.vy - this->corners[3].vy);
        this->greys[0] = 0x80 - height;
        step = (0x79 - height) >> 2;
        this->greys[1] = height;
        this->corners[0].vy -= step;
        this->corners[1].vy -= step;
        this->corners[2].vy -= step;
        this->corners[3].vy -= step;
        if (step > 0) {
            break;
        }
        this->greys[0] = 0;
        this->greys[1] = 0x80;
        this->timer = 0;
        this->state++;
    case 2:
        this->corners[0].vy--;
        this->corners[1].vy--;
        this->corners[2].vy--;
        this->corners[3].vy--;
        if (++this->timer >= 9) {
            break;
        }
        this->picture = 2;
        this->state++;
    case 3:
        height = this->bottom.vy - this->corners[3].vy;
        this->greys[1] = height;
        this->corners[0].vy += 8;
        this->corners[1].vy += 8;
        this->corners[2].vy += 8;
        this->corners[3].vy += 8;
        if (height > 0) {
            break;
        }
        this->greys[1] = 0;
        this->greys[0] = 0;
        this->state++;
        entityDelete(&this->entity);
        break;
    }
}

/* Where St04PartImpact's three pictures and their CLUTs are in video memory (its picture field indexes both). */
VramPoint ST04_PART_IMPACT_PICTURES[3] = { { 0x228, 0x40 }, { 0x218, 0x40 }, { 0x228, 0x80 } };
VramPoint ST04_PART_IMPACT_CLUTS[3] = { { 0x230, 0xF5 }, { 0x230, 0xFA }, { 0x230, 0xF4 } };

/* St04PartImpact's draw, when a sphere of radius 0xB4 at its position is in view: each of its two pictures
 * with a grey (drawn over each other), in its grey, semi-transparent, with the 64 by 64 picture of
 * ST04_PART_IMPACT_PICTURES and the CLUT of ST04_PART_IMPACT_CLUTS (the picture field picks the pair) on
 * the texture page at x 0x200. */
void St04PartImpact_draw(St04PartImpact *this, Camera *camera) {
    PolyFT4Shape shape;
    u8 grey;
    u16 index;
    u16 u;
    u16 v;
    s32 i;

    Camera *cam = camera;

    if (cameraIsSphereVisible(cam, &this->position, 0xB4)) {
        gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
        for (i = 0; i < 2; i++) {
            if (this->greys[i] != 0) {
                PolyFT4Shape *p = &shape;

                index = this->picture + i;
                shape.flags = 0;
                if (index >= 3) {
                    index = 2;
                }
                grey = this->greys[i];
                shape.corners[0] = (SVECTOR *)&this->corners[0];
                shape.corners[1] = (SVECTOR *)&this->corners[1];
                shape.corners[2] = (SVECTOR *)&this->corners[2];
                shape.corners[3] = (SVECTOR *)&this->corners[3];
                u = (ST04_PART_IMPACT_PICTURES[index].x - 0x200) << 2;
                shape.color = grey | grey << 8 | grey << 16;
                shape.tpage = getTPage(0, 1, 0x200, 0);
                v = ST04_PART_IMPACT_PICTURES[index].y;
                UV_BYTES(shape.uv0)[0] = u;
                UV_BYTES(shape.uv0)[1] = v;
                UV_BYTES(shape.uv1)[0] = u + 0x3F;
                UV_BYTES(shape.uv1)[1] = v;
                UV_BYTES(shape.uv2)[0] = u;
                UV_BYTES(shape.uv2)[1] = v + 0x3F;
                UV_BYTES(shape.uv3)[0] = u + 0x3F;
                UV_BYTES(shape.uv3)[1] = v + 0x3F;
                shape.flags = SPRITE_SEMI_TRANS | 1;
                shape.clut = getClut(ST04_PART_IMPACT_CLUTS[index].x, ST04_PART_IMPACT_CLUTS[index].y);
                PRIM_BUFFER_FREE = buildPolyFT4(p, PRIM_BUFFER_FREE, cam->ot.slots, cam->zShift);
            }
        }
    }
}

/* Constructs an St04SideSquare for a side: its corners are +-2 * 0x2 of the character's record.
 * The match depends on the record taken as "table + index" (an index or a record pointer local swaps
 * the address registers) and on the chained corner stores (the game stores the last first). */
St04SideSquare *St04SideSquare_init(St04SideSquare *this, StageIceberg *stage, u16 side) {
    Vec3 position;
    s32 size;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST04_SIDE_SQUARE_VTABLE.entries;
    this->stage = stage;
    this->side = side;
    this->color = 0xF08080;
    Fighter_getTopPosition(Fight_getFighter(&stage->base, side), &position);
    size = (FIGHTER_PARAMS + Fighter_getCharacter(Fight_getFighter(&this->stage->base, this->side)))->height * 2;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = 0;
    this->corners[0].vx = this->corners[2].vx = -size;
    this->corners[1].vx = this->corners[3].vx = size;
    this->corners[0].vy = this->corners[1].vy = -size;
    this->corners[2].vy = this->corners[3].vy = size;
    return this;
}

/* St04SideSquare's destructor. */
void St04SideSquare_destroy(Entity *this, s32 flags) {
    this->vtable = &ST04_SIDE_SQUARE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Not matched yet. Copies the side's fighter position (stage->fighterPositions[side]) into a Vec3 on the stack, puts
 * the fighter's point (Fighter_getTopPosition) in position, then deletes itself when that copy's y is negative, setting
 * the side's liftBackStates to 0 first if it is 2 or more. A draft (a pointer to the position, the three words read
 * before they are stored) is 10 differences off: the game loads side into $a1 and stage into $a0 at once, the arguments
 * of Fight_getFighter, and reloads both after the call; the draft moves side through $v0. */
void St04SideSquare_tick(St04SideSquare *this) {
    Vec3 position;
    {
        VECTOR *src = (VECTOR *)((this->side * 16) + (u32)this->stage);
        s32 x;
        s32 y;
        s32 z;

        src = (VECTOR *)((u32)src + 0x1DCC);
        x = src->vx;
        y = src->vy;
        z = src->vz;
        position.vx = x;
        position.vy = y;
        position.vz = z;
    }
    Fighter_getTopPosition(Fight_getFighter(&this->stage->base, this->side), &this->position);
    if (this->stage->liftBackStates[this->side] >= 2) {
        if (position.vy < 0) {
            this->stage->liftBackStates[this->side] = 0;
            entityDelete(&this->entity);
        }
    } else {
        if (position.vy < 0) {
            entityDelete(&this->entity);
        }
    }
}

/* St04SideSquare's draw: unless the continue prompt is shown, the square at the fighter's position, with the 64 by
 * 64 picture at (0x20, 0) of the texture page at x 0x200 and the CLUT at (0x230, 0xFC), semi-transparent. */
void St04SideSquare_draw(St04SideSquare *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    MatrixWords m;
    PolyFT4Shape shape;
    Vec3 *position;
    s32 x, y, z;

    if (this->stage->continueShown == 0) {
        position = &this->position;
        x = position->vx;
        y = position->vy;
        z = position->vz;
        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
        setModelMatrix(&m.m);
        shape.corners[0] = &this->corners[0];
        shape.corners[1] = &this->corners[1];
        shape.corners[2] = &this->corners[2];
        shape.corners[3] = &this->corners[3];
        UV_BYTES(shape.uv0)[0] = 0x20;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[0] = 0x5F;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = 0x20;
        UV_BYTES(shape.uv2)[1] = 0x3F;
        UV_BYTES(shape.uv3)[0] = 0x5F;
        UV_BYTES(shape.uv3)[1] = 0x3F;
        shape.tpage = getTPage(0, 0, 0x200, 0);
        shape.clut = getClut(0x230, 0xFC);
        shape.flags = SPRITE_SEMI_TRANS;
        shape.color = this->color;
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
    }
}

/* Constructs the splash for the side's fighter at his x and z, with its quads at random points around them. */
St04Plunge *St04Plunge_init(St04Plunge *this, StageIceberg *stage, u16 side) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST04_PLUNGE_VTABLE.entries;
    this->side = side;
    this->stage = stage;
    this->origin.vx = stage->fighterPositions[this->side].vx;
    this->origin.vz = stage->fighterPositions[this->side].vz;
    this->origin.vy = 0;
    this->frames = 0;
    for (i = 0; i < 4; i++) {
        this->states[i] = SPLASH_RISING;
        this->speeds[i] = (Fight_random(&stage->base) & 3) + 0x1F;
        this->shades[i] = 0x80;
        this->heights[i] = 0;
        /* The match depends on a signed random byte (with a u32 one, the sum narrowed to a halfword loads 0xFF80 into a
         * register) and on this order of the sum (fold turns it into random + (origin - 0x80)). */
        this->centers[i].vx = ((s32)Fight_random(&stage->base) & 0xFF) - 0x80 + this->origin.vx;
        this->centers[i].vy = 0;
        this->centers[i].vz = ((s32)Fight_random(&stage->base) & 0xFF) - 0x80 + this->origin.vz;
        this->corners[i][0].vx = this->corners[i][2].vx = this->centers[i].vx - 0x100;
        this->corners[i][1].vx = this->corners[i][3].vx = this->centers[i].vx + 0x100;
        this->corners[i][0].vy = this->corners[i][1].vy = this->corners[i][2].vy = this->corners[i][3].vy =
            this->centers[i].vy;
        this->corners[i][0].vz = this->corners[i][1].vz = this->corners[i][2].vz = this->corners[i][3].vz =
            this->centers[i].vz;
    }
    return this;
}

/* St04Plunge's destructor. */
void St04Plunge_destroy(Entity *this, s32 flags) {
    this->vtable = &ST04_PLUNGE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The splash's tick: raises each quad's top corners to 0x200 above its center, then lets them fall back while the
 * quad widens and fades; once no quad moves and the side's fighter is above the water again (his y negative), the
 * side may plunge again and the splash deletes itself. */
void St04Plunge_tick(St04Plunge *this) {
    s32 moving = 0;
    s32 i;
    s32 speed;

    for (i = 0; i < 4; i++) {
        switch (this->states[i]) {
        case SPLASH_RISING:
            moving = 1;
            this->heights[i] = ABS(this->centers[i].vy - this->corners[i][1].vy);
            speed = this->speeds[i];
            this->corners[i][0].vy -= speed;
            this->corners[i][1].vy -= speed;
            if (this->heights[i] < 0x200) {
                break;
            }
            this->heights[i] = 0x200;
            this->shades[i] = 0x80;
            this->states[i]++;
            /* fall through */
        case SPLASH_FALLING:
            moving = 1;
            speed = this->speeds[i];
            this->heights[i] = ABS(this->centers[i].vy - this->corners[i][1].vy);
            this->corners[i][0].vy += speed;
            this->corners[i][1].vy += speed;
            this->corners[i][0].vx -= speed;
            this->corners[i][2].vx -= speed;
            this->corners[i][1].vx += speed;
            this->corners[i][3].vx += speed;
            this->shades[i] -= this->shades[i] >> 2;
            if (this->heights[i] > 0) {
                break;
            }
            this->heights[i] = 0;
            this->shades[i] = 0;
            this->states[i]++;
            /* fall through */
        case SPLASH_LANDED:
            this->states[i]++;
            break;
        }
    }
    if (!moving && this->stage->fighterPositions[this->side].vy < 0) {
        this->stage->plunged[this->side] = 0;
        entityDelete(&this->entity);
    } else {
        this->frames++;
    }
}

/* Where St04Plunge's three pictures and their CLUTs are in video memory. */
VramPoint ST04_PLUNGE_PICTURES[3] = { { 0x218, 0 }, { 0x228, 0 }, { 0x208, 0x40 } };
VramPoint ST04_PLUNGE_CLUTS[3] = { { 0x230, 0xFB }, { 0x230, 0xFE }, { 0x230, 0xFD } };

/* The splash's draw: each quad still rising or falling, in its shade, semi-transparent, with one of the three 64 by 64
 * pictures of ST04_PLUNGE_PICTURES (and its CLUT), picked by how far the quad has still to rise, on the texture page
 * at x 0x200. The match depends on the camera parameter taken as an integer (its register is then not marked a pointer
 * and sched1 keeps the camera's loads after the shape's stores) and on the order of the shape's statements. */
void St04Plunge_draw(St04Plunge *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    PolyFT4Shape shape;
    u8 shade;
    s32 index;
    s16 u;
    s16 v;
    s32 i;

    gte_loadRotTransScratch(SCRATCH_VIEW_MATRIX);
    for (i = 0; i < 4; i++) {
        if (this->states[i] < SPLASH_LANDED) {
            PolyFT4Shape *p = &shape;

            shape.flags = 0;
            index = (0x200 - this->heights[i]) >> 8;
            if (index < 0) {
                index = 0;
            }
            shape.corners[0] = (SVECTOR *)&this->corners[i][0];
            shape.corners[1] = (SVECTOR *)&this->corners[i][1];
            shape.corners[2] = (SVECTOR *)&this->corners[i][2];
            shape.corners[3] = (SVECTOR *)&this->corners[i][3];
            u = (ST04_PLUNGE_PICTURES[index].x - 0x200) << 2;
            shade = this->shades[i];
            shape.color = shade | shade << 8 | shade << 16;
            shape.tpage = getTPage(0, 1, 0x200, 0);
            v = ST04_PLUNGE_PICTURES[index].y;
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv0)[1] = v;
            UV_BYTES(shape.uv1)[0] = u + 0x3F;
            UV_BYTES(shape.uv1)[1] = v;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv2)[1] = v + 0x3F;
            UV_BYTES(shape.uv3)[0] = u + 0x3F;
            UV_BYTES(shape.uv3)[1] = v + 0x3F;
            shape.flags = SPRITE_SEMI_TRANS | 1;
            shape.clut = getClut(ST04_PLUNGE_CLUTS[index].x, ST04_PLUNGE_CLUTS[index].y);
            PRIM_BUFFER_FREE = buildPolyFT4(p, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        }
    }
}

/* The splash of a side's fall that drops below the water (St04FallSplash_init, virtual table ST04_FALL_SPLASH_VTABLE,
 * 0x6C bytes; three made by st04_tickFalls): one quad and two points around a random center near a position. Its tick
 * raises the quad's top corners, waits, lets them fall back and lowers the points before deleting it. */
typedef struct St04FallSplash {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageIceberg *stage;
    /* 0x1C */ GridVertex origin; /* the position it was made at, height 0 */
    /* 0x24 */ s16 unk24;
    /* 0x26 */ u16 stateFrames;   /* the frames of the current state (the wait lasts 6) */
    /* 0x28 */ u16 frames;        /* one more a tick */
    /* 0x2A */ u16 state;         /* 0 rising, 1 waiting, 2 falling, 3 lowering the points, then deleted */
    /* 0x2C */ u16 speed;         /* 0x1F to 0x22 at random, taken from or added to the corners' y */
    /* 0x2E */ s16 height;        /* how far the top corners are from the center in y, up to 0x200 */
    /* 0x30 */ GridVertex center; /* origin moved by -0x80 to 0x7F in x and z at random */
    /* 0x38 */ GridVertex corners[4]; /* center's x -0x180 and +0x180 */
    /* 0x58 */ GridVertex points[2];  /* center's x moved at random, 0x200 nearer; word-aligned (see GridVertex) */
    /* 0x68 */ s16 pointsHeight;      /* 0xFF at first, lowered by 8 a tick in state 3 */
    /* 0x6A */ u8 unk6A[0x6C - 0x6A];
} St04FallSplash; /* size 0x6C */

/* Constructs a splash for the stage at position (its x and z): a center moved from it at random, a quad 0x300 wide
 * about the center and two points near the center, 0x200 nearer. */
St04FallSplash *St04FallSplash_init(St04FallSplash *this, StageIceberg *stage, VECTOR position) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST04_FALL_SPLASH_VTABLE.entries;
    this->stage = stage;
    this->origin.vx = position.vx;
    this->origin.vy = 0;
    this->origin.vz = position.vz;
    this->stateFrames = 0;
    this->frames = 0;
    this->state = 0;
    this->speed = (Fight_random(&stage->base) & 3) + 0x1F;
    this->height = 0;
    this->pointsHeight = 0xFF;
    /* The match depends on these two sums (fold makes the first random + (x - 0x80), keeps the second
     * (x - 0x80) + random) and on a signed random (St04Plunge_init). */
    this->center.vx = ((s32)Fight_random(&stage->base) & 0xFF) - 0x80 + this->origin.vx;
    this->center.vy = 0;
    this->center.vz = ((s32)Fight_random(&stage->base) & 0xFF) - 0x80 + this->origin.vz;
    this->corners[0].vx = this->corners[2].vx = this->center.vx - 0x180;
    this->corners[1].vx = this->corners[3].vx = this->center.vx + 0x180;
    this->corners[0].vy = this->corners[1].vy = this->corners[2].vy = this->corners[3].vy = this->center.vy;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = this->center.vz;
    for (i = 0; i < 2; i++) {
        this->points[i].vx = this->center.vx + (((s32)Fight_random(&stage->base) & 0xFF) - 0x80);
        this->points[i].vy = this->center.vy;
        this->points[i].vz = this->center.vz - 0x200;
    }
    return this;
}

/* St04FallSplash's destructor. */
void St04FallSplash_destroy(Entity *this, s32 flags) {
    this->vtable = &ST04_FALL_SPLASH_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Stores in height how far corner is from center in y. The match depends on the pointer parameters: the store after
 * ABS's branches goes through the height's address taken before them, so the caller's next read of it is a load. */
static inline void setCornerHeight(s16 *height, GridVertex *center, GridVertex *corner) {
    *height = ABS(center->vy - corner->vy);
}

/* The splash's tick: raises its top corners by four times its speed until they are 0x200 from the center, waits 6
 * frames, lets them fall back by half its speed while the quad widens, lowers its points by 8 a frame, then deletes
 * itself. Every frame it lives, its points' x jitter about the center. */
void St04FallSplash_tick(St04FallSplash *this) {
    s32 i;
    s32 step;

    switch (this->state) {
    case 0:
        setCornerHeight(&this->height, &this->center, &this->corners[1]);
        step = this->speed * 4;
        this->corners[0].vy -= step;
        this->corners[1].vy -= step;
        if (this->height < 0x200) {
            break;
        }
        this->stateFrames = 0;
        this->height = 0x200;
        this->state++;
        /* fall through */
    case 1:
        if (++this->stateFrames < 6) {
            break;
        }
        this->state++;
        /* fall through */
    case 2:
        step = this->speed >> 1;
        this->height = this->center.vy - this->corners[1].vy;
        this->corners[0].vy += step;
        this->corners[1].vy += step;
        this->corners[0].vx -= step;
        this->corners[2].vx -= step;
        this->corners[1].vx += step;
        this->corners[3].vx += step;
        if (this->height > 0) {
            break;
        }
        this->height = 0;
        this->state++;
        /* fall through */
    case 3:
        this->pointsHeight -= 8;
        if (this->pointsHeight > 0) {
            break;
        }
        this->pointsHeight = 0;
        this->state++;
        /* fall through */
    case 4:
        this->state++;
        /* fall through */
    default:
        entityDelete(&this->entity);
        return;
    }
    if (this->state < 4) {
        for (i = 0; i < 2; i++) {
            this->points[i].vx = this->center.vx + (((s32)Fight_random(&this->stage->base) & 0xFF) - 0x80);
        }
    }
    this->frames++;
}

/* Where St04FallSplash's three pictures and their CLUTs are in video memory. */
VramPoint ST04_FALL_SPLASH_PICTURES[3] = { { 0x208, 0x80 }, { 0x208, 0xA0 }, { 0x208, 0xC0 } };
VramPoint ST04_FALL_SPLASH_CLUTS[3] = { { 0x230, 0xF9 }, { 0x230, 0xF8 }, { 0x230, 0xF7 } };

void St04FallSplash_draw(St04FallSplash *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    s16 u;
    s16 v;
    s32 index;
    s32 i;

    Camera *cam = camera;

    {
        MATRIX *view = (MATRIX *)0x1F800000;

        gte_setMatrixA2A1A0V1(view);
    }
    if (this->state < 4) {
        shape.color = 0x808080;
        shape.flags = SPRITE_SEMI_TRANS;
        index = (0x200 - this->height) >> 8;
        if (index < 0) {
            index = 0;
        }
        shape.corners[0] = (SVECTOR *)&this->corners[0];
        shape.corners[1] = (SVECTOR *)&this->corners[1];
        shape.corners[2] = (SVECTOR *)&this->corners[2];
        shape.corners[3] = (SVECTOR *)&this->corners[3];
        shape.tpage = getTPage(0, 0, 0x200, 0);
        u = (ST04_FALL_SPLASH_PICTURES[index].x - 0x200) << 2;
        v = ST04_FALL_SPLASH_PICTURES[index].y;
        UV_BYTES(shape.uv0)[0] = u;
        UV_BYTES(shape.uv0)[1] = v;
        UV_BYTES(shape.uv1)[0] = u + 0x7F;
        UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv2)[0] = u;
        UV_BYTES(shape.uv2)[1] = v + 0x1F;
        UV_BYTES(shape.uv3)[0] = u + 0x7F;
        UV_BYTES(shape.uv3)[1] = v + 0x1F;
        shape.clut = getClut(ST04_FALL_SPLASH_CLUTS[index].x, ST04_FALL_SPLASH_CLUTS[index].y);
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, cam->ot.slots, cam->zShift);
        UV_BYTES(shape.uv0)[0] = 0x20;
        UV_BYTES(shape.uv0)[1] = 0xC0;
        UV_BYTES(shape.uv1)[0] = 0x9F;
        UV_BYTES(shape.uv1)[1] = 0xC0;
        UV_BYTES(shape.uv2)[0] = 0x20;
        UV_BYTES(shape.uv2)[1] = 0xDF;
        UV_BYTES(shape.uv3)[0] = 0x9F;
        UV_BYTES(shape.uv3)[1] = 0xDF;
        shape.tpage = getTPage(0, 0, 0x200, 0);
        shape.clut = getClut(0x230, 0xF7);
        for (i = 0; i < 2; i++) {
            shape.corners[0] = &corners[0];
            shape.corners[1] = &corners[1];
            shape.corners[2] = &corners[2];
            shape.corners[3] = &corners[3];
            corners[0].vx = corners[2].vx = this->points[i].vx - 0x180;
            corners[1].vx = corners[3].vx = this->points[i].vx + 0x180;
            corners[0].vy = corners[1].vy = this->points[i].vy - this->pointsHeight;
            corners[2].vy = corners[3].vy = this->points[i].vy;
            corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = this->points[i].vz;
            PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, cam->ot.slots, cam->zShift);
        }
    }
}

/* Semi-transparent Gouraud quads with a pulsing level (St04Glow_init, virtual table ST04_GLOW_VTABLE). */
typedef struct St04Glow {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u16 phase;
    /* 0x1A */ u8 level;
    /* 0x1B */ u8 unk1B;
    /* 0x1C */ s16 unk1C;
    /* 0x1E */ u8 unk1E[0x20 - 0x1E];
    /* 0x20 */ GridVertex vertices[3][3][13]; /* three grids of 3 rows of 13 points (St04Glow_init); GridVertex, as
                                               * St04Glow_draw keeps each point's address with the 0x20/0x22 offsets */
} St04Glow; /* size 0x3C8 */

static inline s32 parabola(s32 x, s32 width) {
    return x * (width - x);
}

/* Constructs the glow: virtual table, phase and unk1C 0, level 0x80, and the points of its three grids of 3 rows of
 * 13 (g, r, c): x = c * (r * 2 + 0x20 - c) - r * 0x10 + g * 0x32, z 0,
 * y = r * 0x28 + (COS_SIN_TABLE[(g * 0x800 + c * 0x200) & 0xFFF].sin >> 9) + c * (6 - r * 2) - g * 0x14. */
/* fake match: writing 0x10 to vx and reading it back as the row term, reading vy through &vertices..., and the
 * grid * 0x14 and grid * 0x800 temporaries force the loop preheader's scheduling and the row pointer reload; natural
 * forms differ by 7 to 14 instructions. */
Entity *St04Glow_init(Entity *entity, StageIceberg *stage) {
    St04Glow *this = (St04Glow *)entity;
    s32 grid;
    s32 row;
    s32 column;
    s32 angle;
    s32 yTerm;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST04_GLOW_VTABLE.entries;
    this->phase = 0;
    this->unk1C = 0;
    for (grid = 0; grid < 3; grid++) {
        for (row = 0; row < 3; row++) {
            for (column = 0; column < 13; column++) {
                this->vertices[grid][row][column].vx = 0x10;
                this->vertices[grid][row][column].vx = (parabola(column, row * 2 + 0x20)
                                                        - row * this->vertices[grid][row][column].vx)
                                                       + grid * 0x32;
                yTerm = grid * 0x14;
                angle = grid * 0x800;
                (*(&this->vertices[grid][row][column])).vy = row * 0x28
                                                              + (COS_SIN_TABLE[(angle + column * 0x200) & 0xFFF].sin
                                                                 >> 9)
                                                              + column * (6 - row * 2) - yTerm;
                this->vertices[grid][row][column].vz = 0;
            }
        }
    }
    this->level = 0x80;
    return &this->entity;
}

/* St04Glow's destructor. */
void St04Glow_destroy(Entity *this, s32 flags) {
    this->vtable = &ST04_GLOW_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St04Glow's tick: the level follows a sine of the phase (0x6F +- 16), and the phase steps. */
void St04Glow_tick(St04Glow *this) {
    this->level = (COS_SIN_TABLE[(this->phase << 4) & 0xFFF].sin >> 8) + 0x6F;
    this->phase++;
}

/* Where the glow's two textures are in video memory (grids 0 and 2 use the first, grid 1 the second). */
VramPoint ST04_GLOW_PICTURES[2] = { { 0x2E0, 0xC0 }, { 0x2E0, 0x80 } };
/* Where the glow's two CLUTs are, picked as the textures. */
VramPoint ST04_GLOW_CLUTS[2] = { { 0x230, 0xF2 }, { 0x230, 0xF3 } };

/* St04Glow's draw: each grid's 2 bands of 12 semi-transparent Gouraud quads, grey at the level and faded to black
 * at the edges (the first and last column and the bottom row), the texture scrolling down with the phase. The match
 * depends on the word-aligned GridVertex (an SVECTOR makes gcc hoist each field's base out of the loops), on the
 * shift in the u (a multiply keeps the texture x a word), and on the loop counters declared inner first (their
 * stack slots). */
void St04Glow_draw(St04Glow *this, Camera *camera) {
    u_long *ot = camera->ot.head;
    s32 column;
    s32 row;
    s32 grid;
    s16 u;
    s16 v;
    POLY_GT4 *poly;
    u8 level;

    for (grid = 0; grid < 3; grid++) {
        for (row = 0; row < 2; row++) {
            for (column = 0; column < 12; column++) {
                u = ((ST04_GLOW_PICTURES[grid & 1].x - 0x2C0) << 2) + row * 32;
                v = ST04_GLOW_PICTURES[grid & 1].y + (((this->phase >> 2) + column * 16) & 0x1F);
                poly = allocPolyGT4();
                poly->x0 = this->vertices[grid][row][column].vx;
                poly->y0 = this->vertices[grid][row][column].vy;
                poly->x1 = this->vertices[grid][row][column + 1].vx;
                poly->y1 = this->vertices[grid][row][column + 1].vy;
                poly->x2 = this->vertices[grid][row + 1][column].vx;
                poly->y2 = this->vertices[grid][row + 1][column].vy;
                poly->x3 = this->vertices[grid][row + 1][column + 1].vx;
                poly->y3 = this->vertices[grid][row + 1][column + 1].vy;
                setUV4(poly, u, v + 15, u, v, u + 31, v + 15, u + 31, v);
                level = this->level;
                setRGB0(poly, level, level, level);
                setRGB1(poly, level, level, level);
                setRGB2(poly, level, level, level);
                setRGB3(poly, level, level, level);
                if (column == 0) {
                    setRGB0(poly, 0, 0, 0);
                    setRGB2(poly, 0, 0, 0);
                }
                if (column == 11) {
                    setRGB1(poly, 0, 0, 0);
                    setRGB3(poly, 0, 0, 0);
                }
                if (row == 1) {
                    setRGB2(poly, 0, 0, 0);
                    setRGB3(poly, 0, 0, 0);
                }
                poly->tpage = 0x2B;
                SetSemiTrans(poly, 1);
                poly->clut = getClut(ST04_GLOW_CLUTS[grid & 1].x, ST04_GLOW_CLUTS[grid & 1].y);
                AddPrim(ot, poly);
            }
        }
    }
}

/* Constructs a StageHit with damage and the knockback (0x60, 0, 0). */
StageHit *StageHit_init(StageHit *this, s32 damage) {
    Vec3 vec;

    /* The match depends on vec, a whole vector copied in, and on filling it after the vtable store. */
    this->vtable = STAGE_HIT_VTABLE;
    vec.vx = 0x60;
    vec.vy = 0;
    vec.vz = 0;
    this->damage = damage;
    this->knockback = vec;
    return this;
}

/* StageHit's slot 0x08 (collideShapes calls it with the sphere its own touched): adds its damage and knockback
 * into the sphere's. */
void StageHit_apply(StageHit *this, CollisionSphere *part) {
    s32 x, y, z;

    part->hitDamage += this->damage;
    /* The match depends on the vector sum reading everything before writing (as vecAddInPlace). */
    x = part->hitKnockback.vx;
    y = part->hitKnockback.vy;
    z = part->hitKnockback.vz;
    x += this->knockback.vx;
    y += this->knockback.vy;
    z += this->knockback.vz;
    part->hitKnockback.vx = x;
    part->hitKnockback.vy = y;
    part->hitKnockback.vz = z;
}

/* The hit of one of the stage's six parts (St04PartHit_init, virtual table ST04_PART_HIT_VTABLE; st04_initParts): a
 * StageHit at 0x18 and CollisionSphere_init's object at 0x30. */
typedef struct St04PartHit {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageHit hit;
    /* 0x2C */ u8 unk2C[0x30 - 0x2C];
    /* 0x30 */ CollisionSphere sphere;
    /* 0x78 */ StageIceberg *stage;
    /* 0x7C */ u16 index; /* the part, 0 to 5 */
    /* 0x7E */ s16 removed; /* set while the sphere is out of the stage's shapes: while the part is not falling */
    /* 0x80 */ Vec3 position; /* the part's position (partPositions), 0x100 lower */
    /* 0x8C */ u8 unk8C[0x90 - 0x8C];
    /* 0x90 */ Vec3 knockback; /* (0x60, 0, 0) at construction: StageHit_init's knockback */
    /* 0x9C */ u8 unk9C[0xA0 - 0x9C];
} St04PartHit;

extern const EntityVtableData ST04_PART_HIT_VTABLE;

/* Constructs part index of the stage at position: a StageHit of damage 0x2D8 (and flag 0x2000000) whose knockback is
 * cleared and kept apart in knockback, the sphere of radius 0x80 owned by it, added to the stage's shapes disabled. */
St04PartHit *St04PartHit_init(St04PartHit *this, StageIceberg *stage, Vec3 *position, s32 index) {
    Vec3 knockback;
    VECTOR zero;
    s32 x, y, z;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST04_PART_HIT_VTABLE.entries;
    StageHit_init(&this->hit, 0x20002D8);
    CollisionSphere_init(&this->sphere, position, 0x80, &this->hit);
    /* The match depends on both vectors built on the stack before either is copied: the game keeps their stores,
     * and building the zero vector later moves its stores; copying it through a Vec3 helper gives other code. */
    knockback.vx = 0x60;
    knockback.vy = 0;
    knockback.vz = 0;
    clearVector(&zero);
    this->hit.knockback.vx = zero.vx;
    this->hit.knockback.vy = zero.vy;
    this->hit.knockback.vz = zero.vz;
    this->stage = stage;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->knockback = knockback;
    this->index = index;
    this->removed = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    Fight_addStageShape(&stage->base, &this->sphere.link);
    this->sphere.flags.bits.disabled = 1;
    return this;
}

/* St04PartHit's destructor: its member's and its base's inlined, then entityDestroy. */
void St04PartHit_destroy(St04PartHit *this, s32 flags) {
    ListNode *link;

    this->entity.vtable = &ST04_PART_HIT_VTABLE.entries;
    this->sphere.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->sphere.link) written out: the match depends on this
     * access order (soundControlDestroy's); the inline gives 12 diffs */
    link = &this->sphere.link;
    this->sphere.link.next->prev = this->sphere.link.prev;
    link->prev->next = this->sphere.link.next;
    this->sphere.link.next = link;
    this->sphere.link.prev = link;
    this->hit.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St04PartHit's tick: its sphere follows the part and is in the stage's shapes only while the part falls; on a contact
 * with a fighter within 0x100 the part ends its fall (state 5) and an effect is made.
 * The match depends on the difference in the loop being worked out in a block of locals: the part's position is read
 * first, then the fighter's position is subtracted from those locals and they are written out to the offset. */
void St04PartHit_tick(St04PartHit *this) {
    ListNode *link;
    s32 i;
    s32 touched;

    if (this->stage->partStates[this->index] < 4) {
        if (this->removed != 0) {
            return;
        }
        this->sphere.flags.bits.disabled = 1;
        link = &this->sphere.link;
        this->sphere.link.next->prev = this->sphere.link.prev;
        link->prev->next = this->sphere.link.next;
        this->sphere.link.next = link;
        this->sphere.link.prev = link;
        this->removed = 1;
        return;
    }
    if (this->removed != 0) {
        Fight_addStageShape(&this->stage->base, &this->sphere.link);
        this->sphere.flags.bits.disabled = 0;
        this->removed = 0;
    }
    {
        s32 x, y, z;
        Vec3 *position;
        u8 *p;

        p = (u8 *)((s32)this->index * 16 + (s32)this->stage);
        p += 0x1E6C;
        position = (Vec3 *)p;
        x = position->vx;
        y = position->vy;
        z = position->vz;
        this->position.vx = x;
        this->position.vz = z;
        this->position.vy = y + 0x100;
    }
    if (this->index == 5) {
        this->position.vx += this->stage->fallPosition[1].vx;
        this->position.vy += this->stage->fallPosition[1].vy;
    }
    this->position.vz = 0;
    this->sphere.position.vx = this->position.vx;
    this->sphere.position.vy = this->position.vy;
    this->sphere.position.vz = this->position.vz;
    touched = this->sphere.flags.bits.touched;
    if (touched) {
        VECTOR zero;
        VECTOR offset;
        VECTOR *zeroPtr;
        Entity *entity;

        if (this->stage->partStates[this->index] < 4) {
            return;
        }
        this->sphere.flags.bits.disabled = 1;
        i = 0;
        zeroPtr = &zero;
        for (; i < 2; i++) {
            s32 x0, y0, z0;
            Vec3 *fighterPosition;
            u8 *p;

            x0 = this->position.vx;
            y0 = this->position.vy;
            z0 = this->position.vz;
            p = (u8 *)((s32)i * 16 + (s32)this->stage);
            p += 0x1DCC;
            fighterPosition = (Vec3 *)p;
            zero.vx = 0;
            zero.vy = 0;
            zero.vz = 0;
            zero.pad = 0;
            x0 -= fighterPosition->vx;
            y0 -= fighterPosition->vy;
            z0 -= fighterPosition->vz;
            offset.vx = x0;
            offset.vy = y0;
            offset.vz = z0;
            if (vecGetLength(&offset) < 0x100) {
                this->stage->partStates[this->index] = 5;
                entity = NEW_ENTITY(0x48, HitSpark_init, (Vec3 *)&this->stage->fighterPositions[i], zeroPtr, 0x80, 0x808080);
                if (entity != NULL) {
                    Fight_addEntity(&this->stage->base, entity);
                }
            }
        }
        this->sphere.flags.bits.touched = 0;
    }
}

/* StageHit's destructor: CollisionOwner's, inlined. */
void StageHit_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Sets the hit's knockback, reading all three components before writing any (as vecCopy does). */
void StageHit_setKnockback(StageHit *this, Vec3 *knockback) {
    s32 x, y, z;

    x = knockback->vx;
    y = knockback->vy;
    z = knockback->vz;
    this->knockback.vx = x;
    this->knockback.vy = y;
    this->knockback.vz = z;
}

/* Virtual table for a falling part's hit sphere. */
const EntityVtableData ST04_PART_HIT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04PartHit_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St04PartHit_destroy),
    },
    VTABLE_END,
};

/* Virtual table for the collision owner of a stage hit. */
const VtableEntry STAGE_HIT_VTABLE[4] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageHit_apply),
    VTABLE_ENTRY(0, StageHit_destroy),
    VTABLE_END,
};

/* Virtual table for the pulsing Gouraud quads. */
const EntityVtableData ST04_GLOW_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04Glow_tick),
        VTABLE_ENTRY(0, St04Glow_draw),
        VTABLE_ENTRY(0, St04Glow_destroy),
    },
    VTABLE_END,
};

/* Virtual table for a splash made by a stage object hitting the water. */
const EntityVtableData ST04_FALL_SPLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04FallSplash_tick),
        VTABLE_ENTRY(0, St04FallSplash_draw),
        VTABLE_ENTRY(0, St04FallSplash_destroy),
    },
    VTABLE_END,
};

/* Virtual table for a fighter's splash on entering the water. */
const EntityVtableData ST04_PLUNGE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04Plunge_tick),
        VTABLE_ENTRY(0, St04Plunge_draw),
        VTABLE_ENTRY(0, St04Plunge_destroy),
    },
    VTABLE_END,
};

/* Virtual table for the square that follows a fighter. */
const EntityVtableData ST04_SIDE_SQUARE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04SideSquare_tick),
        VTABLE_ENTRY(0, St04SideSquare_draw),
        VTABLE_ENTRY(0, St04SideSquare_destroy),
    },
    VTABLE_END,
};

/* Virtual table for a falling part's impact. */
const EntityVtableData ST04_PART_IMPACT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04PartImpact_tick),
        VTABLE_ENTRY(0, St04PartImpact_draw),
        VTABLE_ENTRY(0, St04PartImpact_destroy),
    },
    VTABLE_END,
};

/* Virtual table for one layer of falling snow. */
const EntityVtableData ST04_SNOWFALL_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04Snowfall_tick),
        VTABLE_ENTRY(0, St04Snowfall_draw),
        VTABLE_ENTRY(0, St04Snowfall_destroy),
    },
    VTABLE_END,
};

/* Virtual table for the dust around a falling part. */
const EntityVtableData ST04_PART_DUST_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St04PartDust_tick),
        VTABLE_ENTRY(0, St04PartDust_draw),
        VTABLE_ENTRY(0, St04PartDust_destroy),
    },
    VTABLE_END,
};

/* Virtual table for the Iceberg stage. */
const VtableEntry STAGE_ICEBERG_VTABLE[15] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageIceberg_startRound),
    VTABLE_ENTRY(0, Fight_tick),
    VTABLE_ENTRY(0, Fight_createController),
    VTABLE_ENTRY(0, StageIceberg_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, Fight_prepareNextRound),
    VTABLE_ENTRY(0, Fight_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, Fight_createNodeEntity),
    VTABLE_ENTRY(0, Fight_isFallen),
    VTABLE_ENTRY(0, Fight_updateCamera),
    VTABLE_ENTRY(0, StageIceberg_destroy),
    VTABLE_END,
};
