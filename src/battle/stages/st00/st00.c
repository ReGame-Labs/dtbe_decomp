#include "common.h"
#include "battle/game.h"
#include "battle/game_classes.h"
#include "battle/stage_objects.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "psyq.h"
#include "abs.h"
#include "engine/gfx/camera.h"
#include "engine/math/matrix.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/sprite.h"
#include "engine/math/sin_cos.h"
#include "engine/math/vector.h"
#include "engine/task/entity.h"
#include "engine/gfx/scene_graph.h"
#include "gte.h"

/* Arena 0's stage, "Machine" in STAGE_NAMES (StageMachine_init, virtual table STAGE_MACHINE_VTABLE): a Fight
 * whose scenery animates the map's nodes, its CLUTs and its textures (StageMachine_tickScenery). */
typedef struct StageMachine {
    /* 0x000 */ Fight base;
    /* 0xD38 */ s32 scrollState; /* st00_tickAnimations: 0 picks a delay, 1 waits it, 2 starts a texture scroll, 3
                                * runs it */
    /* 0xD3C */ s32 frames; /* the scenery's frames (StageMachine_tickScenery) */
    /* 0xD40 */ s32 scrollWait;  /* the frames waited so far */
    /* 0xD44 */ s32 scrollDelay; /* 0..2: which of ST00_SCROLL_DELAYS's delays */
    /* 0xD48 */ u8 unkD48[0xD4C - 0xD48];
    /* 0xD4C */ u32 sound; /* a sound's handle, stopped before the next round */
    /* 0xD50 */ MeshSceneLink collisionLink; /* lines of the arena itself, in COLLISION_LINKS (StageMachine_init) */
    /* 0xD68 */ s32 unkD68;
    /* 0xD6C */ s32 unkD6C;
    /* 0xD70 */ s32 unkD70;
    /* 0xD74 */ s32 unkD74;
    /* 0xD78 */ u8 unkD78[0xD88 - 0xD78];
    /* 0xD88 */ s32 unkD88; /* -0x100: st00_keepFightersInside does not keep the fighters off the lower edges */
    /* 0xD8C */ u8 unkD8C[0xD90 - 0xD8C];
    /* 0xD90 */ RECT clutRects[3]; /* CLUTs at (0xF0, 0x1E0), (0x300, 0xF6) (2 rows) and (0x300, 0xEA) */
    /* 0xDA8 */ RECT clutRect; /* 16 by 1 pixels at (0x300, 0xFE): a CLUT */
    /* The CLUTs of clutRects, read back from VRAM by st00_readCluts and loaded each frame by st00_loadCluts: */
    /* 0xDB0 */ u16 clut0[16];           /* clut0Source turned by the frames */
    /* 0xDD0 */ u16 clut0Source[16];
    /* 0xDF0 */ u16 clut2[16];           /* clut2Source, partly turned, or clut2Alternate */
    /* 0xE10 */ u16 clut2Source[16];
    /* 0xE30 */ u16 clut2Alternate[16];  /* the CLUT at (0x370, 0xFF) */
    /* 0xE50 */ u16 clut1[2][16];        /* entry 3 of each row pulses */
    /* 0xE90 */ u16 clut[16]; /* that CLUT, read back from VRAM by st00_readClut */
    /* 0xEB0 */ u8 unkEB0[0xEC4 - 0xEB0];
    /* 0xEC4 */ MeshScene *meshScene; /* the stage's meshes */
    /* 0xEC8 */ u32 angle; /* 0..0xFFF, stepped by st00_turnAngle */
    /* 0xECC */ s32 turnFrames; /* the frames st00_turnAngle has run since func_800D5A68 cleared it */
    /* 0xED0 */ s32 unkED0; /* a random 0 or 1 for each texture scroll (st00_tickAnimations, read by func_800D5E30) */
    /* 0xED4 */ u8 unkED4[0xEF4 - 0xED4];
    /* 0xEF4 */ s16 unkEF4; /* which of CLUT entries 8 and 9 glow (st00_loadPulsingClut); St00MoverHitbox pushes by
                            * it times 0x80 in x */
    /* 0xEF6 */ u8 unkEF6[0xEF8 - 0xEF6];
    /* 0xEF8 */ s32 allReleased; /* set once st00_countReleased counts four; stops the scroll delays */
    /* 0xEFC */ s32 unkEFC;
    /* 0xF00 */ s32 unkF00;
    /* 0xF04 */ s16 lastReleased; /* the falling object func_800D5E30 released last: one more (mod 4) each time */
    /* 0xF06 */ u8 unkF06[0xF08 - 0xF06];
    /* The four falling objects (st00_resetFallingObject resets one, func_800D70E4 drops it): */
    /* 0xF08 */ s32 unkF08[4];
    /* 0xF18 */ s32 rollDirection[4]; /* from ST00_ROLL_DIRECTIONS: 0 rolls towards -x, 1 towards +x (func_800D70E4) */
    /* 0xF28 */ s16 rollAngle[4];     /* turned by 0x20 a step as it rolls, the other way for direction 1 */
    /* 0xF30 */ VECTOR position[4];
    /* 0xF70 */ VECTOR force[4];    /* integrateForce's force: gravity 0x71C, cleared after each step */
    /* 0xFB0 */ VECTOR velocity[4]; /* integrateForce's velocity, cleared on landing */
    /* 0xFF0 */ s32 unkFF0[4];
    /* 0x1000 */ s32 groundFrames[4]; /* the frames on the ground, up to 10 */
    /* 0x1010 */ s32 inAir[4];        /* set while testMapRay finds no ground under it */
    /* 0x1020 */ u32 releaseState[4]; /* 0 until func_800D5E30 releases the object (1), 3 later in the release;
                                     * st00_countReleased counts the non-zero ones */
    /* 0x1030 */ s32 unk1030;
    /* 0x1034 */ s32 directionOrder[4]; /* the ST00_ROLL_DIRECTIONS entry of each release in turn: (r + i) & 3 */
    /* 0x1044 */ s32 releaseCount;      /* the releases since st00_pickDirectionOrder: directionOrder's index */
    /* 0x1048 */ s16 unk1048;
    /* 0x104A */ u8 unk104A[0x104C - 0x104A];
    /* 0x104C */ s32 scrolling; /* set while func_800D5E30 scrolls the texture, cleared by it at the end */
    /* 0x1050 */ s32 unk1050; /* while set, St00SignalQuads turn red */
    /* 0x1054 */ s32 unk1054;
    /* 0x1058 */ s32 unk1058;
    /* 0x105C */ s32 unk105C; /* 0xFF: st00_loadCluts loads clut2Alternate */
    /* 0x1060 */ Group group;      /* node 28's mesh, drawn by St00GroupDrawer */
    /* 0x10C0 */ s32 continueShown; /* Fight_isContinueShown: the group is not drawn, the scenery stops */
} StageMachine;

void St00FallingObjectHitbox_track(void *this);
St00GroupDrawer *St00GroupDrawer_init(St00GroupDrawer *this, Fight *owner, MeshScene *meshScene, s32 arg3);
void st00_tickAnimations(StageMachine *this);

/* the virtual tables the functions below install, and the data they read */
extern EntityVtable ST00_SLIDING_SPRITES_VTABLE;
extern EntityVtable ST00_CROSSING_SPRITES_VTABLE;
extern EntityVtable ST00_COLOR_QUAD_VTABLE;
extern EntityVtable ST00_SIGNAL_QUADS_VTABLE;
extern EntityVtable ST00_LANDING_BURST_VTABLE;
extern EntityVtable ST00_GLOW_QUAD_VTABLE;
extern EntityVtable ST00_PULSE_STRIP_VTABLE;
extern EntityVtable ST00_BACKDROP_GRID_VTABLE;
extern EntityVtable ST00_GROUP_DRAWER_VTABLE;
extern const VtableEntry STAGE_HIT_VTABLE[];
extern VtableEntry STAGE_MACHINE_VTABLE[];

/* An arena collision line as the stage defines it: its ends (the rest of each entry is zero). */
typedef struct St00LineEnds {
    /* 0x00 */ DVECTOR from;
    /* 0x04 */ DVECTOR to;
    /* 0x08 */ u8 unk8[0x18 - 0x8];
} St00LineEnds;

extern St00LineEnds ST00_TERRAIN_LINE_ENDS[6];
extern TerrainLine ST00_TERRAIN_LINES[6];

INCLUDE_RODATA("st00/nonmatchings/st00", D_800D3824);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_TERRAIN_LINE_ENDS);

/* Constructs the stage: Fight, with virtual table STAGE_MACHINE_VTABLE, its group, and its six collision lines,
 * built from ST00_TERRAIN_LINE_ENDS and linked into COLLISION_LINKS. */
StageMachine *StageMachine_init(StageMachine *this) {
    s32 i;

    Fight_init(&this->base);
    this->base.vtable = STAGE_MACHINE_VTABLE;
    this->collisionLink.link.next = &this->collisionLink.link;
    this->collisionLink.link.prev = &this->collisionLink.link;
    groupInit(&this->group);
    for (i = 0; i < 6; i++) {
        initTerrainLine(&ST00_TERRAIN_LINES[i], &ST00_TERRAIN_LINE_ENDS[i].from, &ST00_TERRAIN_LINE_ENDS[i].to);
    }
    /* MeshSceneLink.lines is typed by the engine's own lines; the stage's are TerrainLines */
    addCollisionLink(&this->collisionLink, (s32 *)ST00_TERRAIN_LINES, 6);
    return this;
}

/* The stage's destructor: its virtual table, the group, unlinks its collision link, then Fight's destructor. */
void StageMachine_destroy(StageMachine *this, s32 flags) {
    ListNode *node;

    this->base.vtable = STAGE_MACHINE_VTABLE;
    groupDestroy(&this->group, DESTROY_BASES);
    /* listRemove(&this->collisionLink.link), in the access order the game's compiler used */
    node = &this->collisionLink.link;
    this->collisionLink.link.next->prev = this->collisionLink.link.prev;
    node->prev->next = this->collisionLink.link.next;
    this->collisionLink.link.next = node;
    this->collisionLink.link.prev = node;
    Fight_destroy(&this->base, flags);
}

/* The items of the stage's item spawner (createItemSpawner), at their spawn points (negative kinds: pools of
 * ITEM_KIND_POOLS). */
ItemSpawnPoint ST00_ITEM_SPAWN_POINTS[5] = {
    /* flags, kind, x, y, z */
    { 0, -10, -0x8FC, -0x3E8, 0 },
    { 0, -10, 0x8FC, -0x3E8, 0 },
    { 0, -3, 0, -0xA28, 0 },
    { 8, -2, 0, -0x32, 0 },
    { -1 }, /* the end */
};

/* Clears the stage's state for a new round (the turn, the four falling objects back at (-0xC80, -0xA40, 0)) and
 * creates its item spawner. */
void st00_resetRound(StageMachine *this) {
    s32 i;

    this->scrollState = 0;
    this->frames = 0;
    this->scrollWait = 0;
    this->scrollDelay = 0;
    this->scrolling = 0;
    this->allReleased = 0;
    this->unk1050 = 0;
    this->unkD68 = 0;
    this->unkEFC = 0;
    this->unkF00 = 0;
    this->unkED0 = 0;
    this->unkD70 = 0;
    this->turnFrames = 0;
    this->unkD6C = 0;
    this->unk1058 = 0;
    this->unk1054 = 0;
    this->angle = 0;
    this->lastReleased = 0;
    for (i = 0; i < 4; i++) {
        this->releaseState[i] = 0;
        this->rollDirection[i] = 0;
        this->position[i].vx = -0xC80;
        this->position[i].vy = -0xA40;
        this->position[i].vz = 0;
        this->position[i].pad = 0;
        this->rollAngle[i] = 0;
        this->groundFrames[i] = 0;
        this->inAir[i] = 0;
        this->unkFF0[i] = 0;
    }
    this->unkD74 = 0;
    createItemSpawner(&this->base, ST00_ITEM_SPAWN_POINTS, 3);
    this->sound = 0;
}

/* Sets up clutRects[0..2] and reads the stage's CLUTs back from VRAM into clut0Source, clut1, clut2Source,
 * clut2 and clut2Alternate. */
void st00_readCluts(StageMachine *this) {
    RECT rect;
    RECT *clut1;
    RECT *clut2;

    setRECT(&this->clutRects[0], 0xF0, 0x1E0, 16, 1);
    setRECT(&this->clutRects[1], 0x300, 0xF6, 16, 2);
    setRECT(&this->clutRects[2], 0x300, 0xEA, 16, 1);
    clut1 = &this->clutRects[1];
    clut2 = &this->clutRects[2];
    StoreImage(&this->clutRects[0], (u_long *)this->clut0Source);
    StoreImage(clut1, (u_long *)this->clut1);
    StoreImage(clut2, (u_long *)this->clut2Source);
    StoreImage(clut2, (u_long *)this->clut2);
    setRECT(&rect, 0x370, 0xFF, 16, 1);
    StoreImage(&rect, (u_long *)this->clut2Alternate);
}

/* Whether bit `bit` of a value is clear. The match depends on the shift-and-mask form on an unsigned value returned
 * from an inline: the game tests it as `srl; xori 1; andi 1` rather than an andi with the mask. */
static inline s32 isBitClear(u32 value, s32 bit) {
    return !((value >> bit) & 1);
}

/* Loads the stage's animated CLUTs: clut0 turns clut0Source by the frames (except in some frames), clut2's entries 5
 * to 7 cycle (or the whole of clut2 is set from clut2Alternate when unk105C is 0xFF, from clut2Source when 1), and
 * entry 3 of both clut1 rows pulses with the frames' sine. */
void st00_loadCluts(StageMachine *this) {
    s32 i;
    u8 level;

    if (isBitClear(this->frames, 7) && isBitClear(this->frames, 5)) {
        for (i = 0; i < 16; i++) {
            this->clut0[i] = this->clut0Source[(i + (this->frames >> 1)) & 0xF];
        }
    }
    if (this->unk105C == 0) {
        for (i = 0; i < 3; i++) {
            s32 step = this->frames >> 2;

            this->clut2[5 + i] = this->clut2Source[(step - i >= 0 ? step - i : i - step) & 0xF];
        }
    } else {
        if (this->unk105C == 0xFF) {
            for (i = 0; i < 16; i++) {
                this->clut2[i] = this->clut2Alternate[i];
            }
        }
        if (this->unk105C == 1) {
            for (i = 0; i < 16; i++) {
                this->clut2[i] = this->clut2Source[i];
            }
        }
    }
    level = (COS_SIN_TABLE[(this->frames << 6) & 0xFFF].sin >> 9) + 0x10;
    this->clut1[0][3] = this->clut1[1][3] = (level >> 2) | (level << 5) | ((level >> 1) << 10);
    LoadImage(&this->clutRects[0], (u_long *)this->clut0);
    LoadImage(&this->clutRects[1], (u_long *)this->clut1);
    LoadImage(&this->clutRects[2], (u_long *)this->clut2);
}

/* Reads the 16-colour CLUT at (0x300, 0xFE) back from VRAM into clut. */
void st00_readClut(StageMachine *this) {
    this->clutRect.x = 0x300;
    this->clutRect.y = 0xFE;
    this->unkEF4 = 0;
    this->clutRect.w = 16;
    this->clutRect.h = 1;
    StoreImage(&this->clutRect, (u_long *)this->clut);
}

/* The glow level of the pulsing CLUT entries: 0x17 plus the sine of the scenery's frames, over 512. */
static inline u8 getGlowLevel(StageMachine *this) {
    return (COS_SIN_TABLE[(this->frames << 6) & 0xFFF].sin >> 9) + 0x17;
}

/* Loads the CLUT with its pulsing entries: entry 0 glows blue and entries 8/9 red; unkEF4 picks which of 8 and 9
 * glow (0 both, 1 entry 8, else entry 9). The game reads the sine again for the second colour. */
void st00_loadPulsingClut(StageMachine *this) {
    u8 level;
    u16 color;

    level = getGlowLevel(this);
    this->clut[0] = (level >> 2) | ((level >> 1) << 5) | (level << 10);
    level = getGlowLevel(this);
    color = level | ((level >> 1) << 5) | ((level >> 2) << 10);
    if (this->unkEF4 == 0) {
        this->clut[9] = color;
        this->clut[8] = color;
    } else if (this->unkEF4 == 1) {
        this->clut[9] = 0;
        this->clut[8] = color;
    } else {
        this->clut[9] = color;
        this->clut[8] = 0;
    }
    LoadImage(&this->clutRect, (u_long *)this->clut);
}

INCLUDE_ASM("st00/nonmatchings/st00", StageMachine_startRound);

INCLUDE_ASM("st00/nonmatchings/st00", func_800D468C);

INCLUDE_ASM("st00/nonmatchings/st00", func_800D47C8);

/* One frame of the scenery: Fight_tickScenery; while the continue prompt is not shown and (Fight_isPlayHeld is false
 * or the round is over), runs the animations (st00_tickAnimations) and counts the frame. */
void StageMachine_tickScenery(StageMachine *this) {
    Fight_tickScenery(&this->base);
    if (Fight_isContinueShown(&this->base)) {
        this->continueShown = 1;
        return;
    }
    this->continueShown = 0;
    if (Fight_isPlayHeld(&this->base) && !Fight_isRoundOver(&this->base)) {
        return;
    }
    st00_tickAnimations(this);
    this->frames++;
}

/* Before the next round: stops the stage's sound. */
void StageMachine_prepareNextRound(StageMachine *this) {
    stopSound(this->sound);
}

/* Moves the mesh of node 28 out of the stage's meshes into its group, and creates the St00GroupDrawer that draws
 * that group, put into the entity group of this. */
void st00_createGroupDrawer(StageMachine *this) {
    Mesh *mesh = this->meshScene->meshes[28];
    Entity *entity;

    listRemove(&mesh->object.link);
    groupAddChild(&this->group, &mesh->object);
    entity = NEW_ENTITY(sizeof(St00GroupDrawer), St00GroupDrawer_init, &this->base, this->meshScene, 0x1C);
    if (entity != NULL) {
        Fight_addEntity(&this->base, entity);
    }
}

void st00_keepFightersInside(StageMachine *this);
void func_800D5154(StageMachine *this);
void func_800D55B4(StageMachine *this);
void func_800D5A68(StageMachine *this);
void func_800D5E30(StageMachine *this);
void func_800D6534(StageMachine *this);
void func_800D6D74(StageMachine *this);
void func_800D76FC(StageMachine *this);
s32 st00_countReleased(StageMachine *this);

/* x's magnitude, x evaluated twice: the match depends on it (the game draws a second random number for the
 * result, and tests the negative case first). */
#define ST00_ABS(x) ((x) < 0 ? -(x) : (x))

/* Stores a random 0, 1 or 2 in *roll (the fight's random numbers). The match depends on the pointer parameter: the
 * game keeps roll's address in a saved register across the calls. */
static inline void st00_rollThree(Fight *fight, s32 *roll) {
    *roll = ST00_ABS((s32)(Fight_random(fight) & 0xFF) % 3);
}

/* The frames the scenery waits before each of the three texture scrolls (scrollDelay picks one). */
s32 ST00_SCROLL_DELAYS[3] = { 300, 128, 64 };

/* The scenery's animations, one frame: waits a random one of ST00_SCROLL_DELAYS (none once all four falling objects
 * are released), then runs the texture scroll (func_800D5E30) until it clears scrolling; then the node animations,
 * the pushes and the CLUTs. */
void st00_tickAnimations(StageMachine *this) {
    switch (this->scrollState) {
    case 0:
        this->scrollState = 1;
        st00_rollThree(&this->base, &this->scrollDelay);
        this->scrollWait = 0;
        break;
    case 1:
        if (this->allReleased != 0) {
            break;
        }
        if (++this->scrollWait < ST00_SCROLL_DELAYS[this->scrollDelay]) {
            break;
        }
        this->scrollState = 2;
        /* fallthrough */
    case 2:
        this->unkED0 = Fight_random(&this->base) & 1;
        this->scrolling = 1;
        this->scrollState++;
        /* fallthrough */
    case 3:
        func_800D5E30(this);
        if (this->scrolling != 0) {
            break;
        }
        this->scrollState++;
        /* fallthrough */
    default:
        this->scrollState = 0;
        break;
    }
    func_800D55B4(this);
    func_800D5A68(this);
    func_800D6D74(this);
    func_800D76FC(this);
    func_800D6534(this);
    st00_keepFightersInside(this);
    if (st00_countReleased(this) >= 4 && this->allReleased == 0) {
        this->allReleased = 1;
    }
    st00_loadCluts(this);
    func_800D5154(this);
    st00_loadPulsingClut(this);
}

/* value brought within low..high */
static inline s32 st00_clampBetween(s32 value, s32 low, s32 high) {
    value = value < high ? value : high;
    return value < low ? low : value;
}

/* Whether the fighter's character can evolve (FIGHTER_PARAM_EVOLVED clear), as Fighter_canEvolve. The match depends
 * on the negated test (xori). */
static inline s32 st00_canEvolve(Fighter *fighter) {
    return !(FIGHTER_PARAMS[Fighter_getCharacter(fighter)].flags & FIGHTER_PARAM_EVOLVED);
}

/* Keeps both fighters inside the arena, by the character's height: no lower than -0xC00 (stopping it), x within
 * 0xB8C below -0xA00, raised to -0xA00 beyond 0xA8C between -0xA00 and -0x980, x within 0xA80 less its height
 * above that, and for the characters that cannot evolve, x within 0xA80 less its height anywhere. */
void st00_keepFightersInside(StageMachine *this) {
    s32 side;

    for (side = 0; side < 2; side++) {
        s32 size = FIGHTER_PARAMS[Fighter_getCharacter(Fight_getFighter(&this->base, side))].height * 2;
        /* The match depends on height taken back from size (sra), not read from the params. */
        s32 height = size >> 1;
        Vec3 position;

        Fighter_getPosition(Fight_getFighter(&this->base, side), &position);
        if (position.vy - size < -0xC00) {
            Fighter *fighter;

            position.vy = size - 0xC00;
            fighter = Fight_getFighter(&this->base, side);
            fighter->velocity.vx = 0;
            fighter->velocity.vy = 0;
            fighter->velocity.vz = 0;
            fighter->velocityPad = 0;
        }
        if (position.vy <= -0xA00) {
            if (abs(position.vx) >= 0xB8C) {
                position.vx = position.vx > 0 ? 0xB8C : -0xB8C;
            }
        }
        if (position.vy > -0xA00 && position.vy < -0x980) {
            if (abs(position.vx) >= 0xA8C) {
                position.vy = -0xA00;
            }
        }
        if (this->unkD88 != -0x100 && abs(position.vx) >= 0xA80 - height && position.vy > -0xA00) {
            if (position.vx > 0) {
                position.vx = 0xA80 - height;
            } else {
                position.vx = height - 0xA80;
            }
        }
        /* The match depends on the operands' order: the game tests x again after the block above. */
        if (0xA80 - height <= abs(position.vx) && position.vy > -0x800) {
            if (position.vx > 0) {
                position.vx = 0xA80 - height;
            } else {
                position.vx = height - 0xA80;
            }
        }
        Fighter_setPosition(Fight_getFighter(&this->base, side), &position);
        if (!st00_canEvolve(Fight_getFighter(&this->base, side))) {
            if (position.vx < height - 0xA80 || 0xA80 - height < position.vx) {
                position.vx = st00_clampBetween(position.vx, height - 0xA80, 0xA80 - height);
            }
            Fighter_setPosition(Fight_getFighter(&this->base, side), &position);
        }
    }
}

INCLUDE_ASM("st00/nonmatchings/st00", func_800D508C);

/* By release place (unk1030, the directionOrder entry being released): the x and y func_800D5154 eases node 14 to. */
s32 ST00_RELEASE_POINTS[4][2] = { { -0x740, -0x800 }, { -0x400, -0x500 }, { 0x400, -0x500 }, { 0x740, -0x800 } };

INCLUDE_ASM("st00/nonmatchings/st00", func_800D5154);

INCLUDE_ASM("st00/nonmatchings/st00", func_800D55B4);

/* Starts a new order of roll directions: four consecutive ST00_ROLL_DIRECTIONS entries (mod 4) from a random one,
 * no release counted yet; clears 0x1030 and sets 0x1048 to a random bit. */
void st00_pickDirectionOrder(StageMachine *this) {
    u16 value = Fight_random(&this->base) & 3;
    s32 i;

    for (i = 0; i < 4; i++) {
        this->directionOrder[i] = value++ & 3;
    }
    this->releaseCount = 0;
    this->unk1030 = 0;
    this->unk1048 = Fight_random(&this->base) & 1;
}

/* Returns how many of the four falling objects have been released. */
s32 st00_countReleased(StageMachine *this) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (this->releaseState[i] != 0) {
            count++;
        }
    }
    return count;
}

INCLUDE_ASM("st00/nonmatchings/st00", func_800D5A68);

/* By release place: the x func_800D5E30 slides node 4 to (0x40 a frame) before it releases that falling object. */
s32 ST00_RELEASE_XS[4] = { -0x740, -0x400, 0x400, 0x740 };

/* By release place: the way its falling object rolls (rollDirection): 1 towards +x, 0 towards -x, so toward the
 * middle. */
s16 ST00_ROLL_DIRECTIONS[4] = { 1, 1, 0, 0 };

INCLUDE_ASM("st00/nonmatchings/st00", func_800D5E30);

INCLUDE_RODATA("st00/nonmatchings/st00", D_800D38E4);

/* The four CLUT rows func_800D6534 copies in turn (by frame) to (0x300, 0xFA). */
VramPoint ST00_CYCLE_CLUTS[4] = { { 0x300, 0xE4 }, { 0x300, 0xE3 }, { 0x300, 0xE2 }, { 0x300, 0xE1 } };

/* The mesh nodes whose area pushes a fighter standing in it (func_800D6534): by 10 toward +x on the first two, -x on
 * the last two, along the stage's slope. */
s32 ST00_PUSH_NODES[4] = { 8, 9, 10, 11 };

INCLUDE_ASM("st00/nonmatchings/st00", func_800D6534);

INCLUDE_ASM("st00/nonmatchings/st00", func_800D6D74);

/* Turns the stage's angle by 0x40. */
void st00_turnAngle(StageMachine *this) {
    this->angle = (this->angle + 0x40) & 0xFFF;
}

/* vector_ops.c's vecClear, inlined: the match depends on clearing through a pointer. */
static inline VECTOR *clearVector(VECTOR *v) {
    v->vx = 0;
    v->vy = 0;
    v->vz = 0;
    v->pad = 0;
    return v;
}

/* Puts falling object `index` back at its start, high over the arena's left side, at rest. */
void st00_resetFallingObject(StageMachine *this, s32 index) {
    this->unkF08[index] = 0;
    clearVector(&this->force[index]);
    clearVector(&this->velocity[index]);
    this->rollAngle[index] = 0;
    this->groundFrames[index] = 0;
    this->inAir[index] = 0;
    this->position[index].vx = -0xC80;
    this->position[index].vy = -0xA40;
    this->position[index].vz = 0;
    this->position[index].pad = 0;
}

/* A rolling object's step (func_800D70E4): turned by the stage's slope, then added or taken from its position by its
 * roll direction, as its rollAngle turns by 0x2A. */
VECTOR ST00_ROLL_STEP = { 0x2A, 0, 0, 0x1000 };

INCLUDE_ASM("st00/nonmatchings/st00", func_800D70E4);

INCLUDE_ASM("st00/nonmatchings/st00", func_800D76FC);

/* Constructs a St00GroupDrawer for the Fight whose entity group will hold it, and the stage's MeshScene
 * (st00_createGroupDrawer, which also passes 0x1C, unused). */
St00GroupDrawer *St00GroupDrawer_init(St00GroupDrawer *this, Fight *owner, MeshScene *meshScene, s32 arg3) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_GROUP_DRAWER_VTABLE;
    this->owner = owner;
    this->meshScene = meshScene;
    return this;
}

/* St00GroupDrawer's destructor. */
void St00GroupDrawer_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_GROUP_DRAWER_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St00GroupDrawer's draw: unless the continue prompt is shown, draws the stage's group in view of camera and marks
 * its matrices out of date. */
void St00GroupDrawer_draw(St00GroupDrawer *this, Camera *camera) {
    if (((StageMachine *)this->owner)->continueShown == 0) {
        sceneObjectDrawInView(&((StageMachine *)this->owner)->group.object, camera);
        groupInvalidate(&((StageMachine *)this->owner)->group);
    }
}

/* A static backdrop of grey textured quads: an 8 by 6 grid of vertices at depth 0x64D behind the arena and a 5 by
 * 3 one at depth 0xA00 (St00BackdropGrid_draw builds them with buildPolyFT4). */
typedef struct St00BackdropGrid {
    /* 0x000 */ Entity entity;
    /* 0x018 */ u32 color;
    /* 0x01C */ GridVertex back[8][6];
    /* 0x19C */ GridVertex front[5][3];
} St00BackdropGrid; /* size 0x214 */

/* Constructs the backdrop: back vertex (row, column) at (column * 0x466 - 0xB00, row * 0x230 - 0xC80, 0x64D), front
 * vertex (row, column) at (column * 0x708 - 0x708, row * 0x384 - 0xC00, 0xA00), all grey. */
St00BackdropGrid *St00BackdropGrid_init(St00BackdropGrid *this) {
    s32 row;
    s32 column;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_BACKDROP_GRID_VTABLE;
    for (row = 0; row < 8; row++) {
        for (column = 0; column < 6; column++) {
            this->back[row][column].vx = column * 0x466 - 0xB00;
            this->back[row][column].vy = row * 0x230 - 0xC80;
            this->back[row][column].vz = 0x64D;
        }
    }
    for (row = 0; row < 5; row++) {
        for (column = 0; column < 3; column++) {
            this->front[row][column].vx = column * 0x708 - 0x708;
            this->front[row][column].vy = row * 0x384 - 0xC00;
            this->front[row][column].vz = 0xA00;
        }
    }
    this->color = 0x808080;
    return this;
}

/* The destructor of the entity class of vtable ST00_BACKDROP_GRID_VTABLE, which St00BackdropGrid_init installs. */
void St00BackdropGrid_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_BACKDROP_GRID_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void St00BackdropGrid_tick(void) {
}

/* Adds a shape's POLY_FT4 to the camera's ordering table. */
static inline void st00_drawShape(PolyFT4Shape *shape, Camera *camera) {
    PRIM_BUFFER_FREE = buildPolyFT4(shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* St00BackdropGrid's draw: the front grid's 4 by 2 quads, then the back grid's 7 by 5, in the grid's color, each a
 * 64 by 32 cell of an 8-bit picture: u 0 or 0x40 by the column's parity, v by the row (the front grid's from 0x60);
 * the front grid in texture page x 512 with the CLUT at (0, 0x1E1), the back grid in the page of its column pair
 * from x 0x240 with the CLUT at (0, 0x1E0). The match depends on the shape drawn through st00_drawShape (its pointer
 * parameter keeps &shape in one register for both loops) and on v computed in the inner loop (loop.c hoists it after
 * the column's start). */
void St00BackdropGrid_draw(St00BackdropGrid *this, Camera *camera) {
    PolyFT4Shape shape;
    s32 row;
    s32 column;
    u16 v;
    u8 u;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    for (row = 0; row < 4; row++) {
        for (column = 0; column < 2; column++) {
            u = (column & 1) << 6;
            v = row << 5;
            shape.flags = 0;
            shape.corners[0] = (SVECTOR *)&this->front[row][column];
            shape.corners[1] = (SVECTOR *)&this->front[row][column + 1];
            shape.corners[2] = (SVECTOR *)&this->front[row + 1][column];
            shape.corners[3] = (SVECTOR *)&this->front[row + 1][column + 1];
            shape.color = this->color;
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv0)[1] = v + 0x60;
            UV_BYTES(shape.uv1)[0] = u + 0x3F;
            UV_BYTES(shape.uv1)[1] = v + 0x60;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv2)[1] = v + 0x7F;
            UV_BYTES(shape.uv3)[0] = u + 0x3F;
            UV_BYTES(shape.uv3)[1] = v + 0x7F;
            shape.tpage = getTPage(1, 0, 0x200, 0);
            shape.clut = getClut(0, 0x1E1);
            st00_drawShape(&shape, camera);
        }
    }
    for (row = 0; row < 7; row++) {
        for (column = 0; column < 5; column++) {
            u = (column & 1) << 6;
            v = row << 5;
            shape.flags = 0;
            shape.corners[0] = (SVECTOR *)&this->back[row][column];
            shape.corners[1] = (SVECTOR *)&this->back[row][column + 1];
            shape.corners[2] = (SVECTOR *)&this->back[row + 1][column];
            shape.corners[3] = (SVECTOR *)&this->back[row + 1][column + 1];
            shape.color = this->color;
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv0)[1] = v;
            UV_BYTES(shape.uv1)[0] = u + 0x3F;
            UV_BYTES(shape.uv1)[1] = v;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv2)[1] = v + 0x1F;
            UV_BYTES(shape.uv3)[0] = u + 0x3F;
            UV_BYTES(shape.uv3)[1] = v + 0x1F;
            shape.tpage = getTPage(1, 0, 0x240 + (column >> 1) * 0x40, 0);
            shape.clut = getClut(0, 0x1E0);
            st00_drawShape(&shape, camera);
        }
    }
}

/* A row of four textured quads (5 by 2 vertices, 0x600 to each side at depth -0x300) whose colour pulses red with
 * the sine of phase (St00PulseStrip_tick). */
typedef struct St00PulseStrip {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner;
    /* 0x1C */ u32 color;  /* r | (r / 4) << 8 | (r / 4) << 16 */
    /* 0x20 */ u16 phase;  /* + 8 per frame, the COS_SIN_TABLE index */
    /* 0x22 */ u8 unk22[0x24 - 0x22];
    /* 0x24 */ GridVertex vertices[2][5];
} St00PulseStrip; /* size 0x74 */

/* Constructs the strip of owner: vertex (row, column) at (column * 0x300 - 0x600, row * 0x100, -0x300). */
St00PulseStrip *St00PulseStrip_init(St00PulseStrip *this, Fight *owner) {
    s32 row;
    s32 column;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_PULSE_STRIP_VTABLE;
    this->owner = owner;
    for (row = 0; row < 2; row++) {
        for (column = 0; column < 5; column++) {
            this->vertices[row][column].vx = column * 0x300 - 0x600;
            this->vertices[row][column].vy = row << 8;
            this->vertices[row][column].vz = -0x300;
        }
    }
    this->color = 0;
    this->phase = 0;
    return this;
}

/* St00PulseStrip's destructor. */
void St00PulseStrip_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_PULSE_STRIP_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The sine of an angle, from COS_SIN_TABLE, as an int. The match depends on this being a function that returns an
 * int (one that returns an s16 loads the sine with lh, and the game's lhu plus shifts). */
static inline s32 sineOf(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* The strip's tick: its red follows the sine of the phase, a level of 0 to 0xFF around 0x80, and green and blue a
 * quarter of it; then the phase steps by 8. The match depends on the phase stepped after the color is stored: the
 * game reads it again for the step. */
void St00PulseStrip_tick(St00PulseStrip *this) {
    u32 level = ((sineOf(this->phase) >> 6) - 0x80) & 0xFF;
    u32 quarter = level >> 2;

    this->color = level | (quarter << 8) | (quarter << 16);
    this->phase += 8;
}

INCLUDE_ASM("st00/nonmatchings/st00", St00PulseStrip_draw);

/* A screen-wide translucent tile and a 1024-wide quad of the owner, from height -0xA8E to -0x68E, that glow
 * while the stage's angle turns (St00GlowQuad_tick). */
typedef struct St00GlowQuad {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner;
    /* 0x1C */ u8 brightness; /* the tile's red, and the quad's (half of it in green and blue) */
    /* 0x1D */ u8 unk1D[0x40 - 0x1D];
    /* 0x40 */ SVECTOR corners[4];
} St00GlowQuad; /* size 0x60 */

/* Constructs the stage's quad entity of owner: corners from (-0x200, -0xA8E) to (0x200, -0x68E). */
St00GlowQuad *St00GlowQuad_init(St00GlowQuad *this, Fight *owner) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_GLOW_QUAD_VTABLE;
    this->owner = owner;
    /* The match depends on these chained assignments, as in st07's BonusThrower_init. */
    this->corners[0].vx = this->corners[2].vx = -0x200;
    this->corners[1].vx = this->corners[3].vx = 0x200;
    this->corners[0].vy = this->corners[1].vy = -0xA8E;
    this->corners[2].vy = this->corners[3].vy = -0x68E;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = 0;
    this->brightness = 0;
    return this;
}

/* St00GlowQuad's destructor. */
void St00GlowQuad_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_GLOW_QUAD_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St00GlowQuad's tick: while the stage's angle turns, the brightness follows the sine of that angle (0 to 64);
 * otherwise it is dark. */
void St00GlowQuad_tick(St00GlowQuad *this) {
    StageMachine *stage = (StageMachine *)this->owner;

    if (stage->turnFrames != 0) {
        this->brightness = ((COS_SIN_TABLE[stage->angle & 0xFFF].sin >> 5) + 0x80) >> 2;
    } else {
        this->brightness = 0;
    }
}

INCLUDE_ASM("st00/nonmatchings/st00", St00GlowQuad_draw);

/* What a falling object leaves where it lands hard (func_800D70E4 makes it): four quads around points near the
 * landing spot, which grow until they vanish. */
typedef struct St00LandingBurst {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u16 frame;  /* 0 to 2 at random: the picture and its CLUT (St00LandingBurst_draw) */
    /* 0x1A */ s16 spread; /* the last center's random x offset, -0x100..0xFE */
    /* 0x1C */ s16 size;   /* 0x40 at construction, eases to 0xF9 (St00LandingBurst_tick) */
    /* 0x1E */ u16 frames;
    /* 0x20 */ u32 color;  /* 0x808080 */
    /* 0x24 */ GridVertex centers[4];
    /* 0x44 */ GridVertex corners[4][4]; /* each quad's, around its center */
} St00LandingBurst; /* size 0xC4 */

/* Constructs a landing burst at position: a random picture, and four centers 0x100 below it, up to 0x100 to either
 * side in x and up to 0xFF nearer in z, each with a quad of size 0x40 (half of it above the center).
 * The match depends on the word-aligned GridVertex: with SVECTOR's halfword alignment gcc folds each array's offset
 * into the loop's pointers, where the game keeps it in the stores. */
St00LandingBurst *St00LandingBurst_init(St00LandingBurst *this, Fight *owner, VECTOR position) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_LANDING_BURST_VTABLE;
    this->frames = 0;
    this->size = 0x40;
    this->frame = (s32)(Fight_random(owner) & 0xFF) % 3;
    for (i = 0; i < 4; i++) {
        this->spread = ((Fight_random(owner) & 0xFF) - 0x80) * 2;
        this->centers[i].vx = position.vx + this->spread;
        this->centers[i].vy = position.vy + 0x100;
        this->centers[i].vz = position.vz - (Fight_random(owner) & 0xFF);
        this->corners[i][0].vx = this->corners[i][2].vx = this->centers[i].vx - this->size;
        this->corners[i][1].vx = this->corners[i][3].vx = this->centers[i].vx + this->size;
        this->corners[i][0].vy = this->corners[i][1].vy = this->centers[i].vy - (this->size >> 1) - 0x100;
        this->corners[i][2].vy = this->corners[i][3].vy = this->centers[i].vy;
        this->corners[i][0].vz = this->corners[i][1].vz = this->corners[i][2].vz = this->corners[i][3].vz
            = this->centers[i].vz;
    }
    this->color = 0x808080;
    return this;
}

/* St00LandingBurst's destructor. */
void St00LandingBurst_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_LANDING_BURST_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The landing burst's tick: the quads grow (size eases toward 0xF9, twice as wide as high) until size passes 0xC8,
 * when the burst deletes itself. */
void St00LandingBurst_tick(St00LandingBurst *this) {
    s32 i;

    this->size += (0xF9 - this->size) >> 3;
    for (i = 0; i < 4; i++) {
        this->corners[i][0].vx = this->corners[i][2].vx = this->centers[i].vx - (this->size << 1);
        this->corners[i][1].vx = this->corners[i][3].vx = this->centers[i].vx + (this->size << 1);
        this->corners[i][0].vy = this->corners[i][1].vy = this->centers[i].vy - (this->size >> 1) - 0x100;
        this->corners[i][2].vy = this->corners[i][3].vy = this->centers[i].vy;
        this->corners[i][0].vz = this->corners[i][1].vz = this->corners[i][2].vz = this->corners[i][3].vz
            = this->centers[i].vz;
    }
    if (this->size > 0xC8) {
        entityDelete(&this->entity);
    } else {
        this->frames++;
    }
}

/* The CLUTs of St00LandingBurst's quads, in video memory. */
VramPoint ST00_LANDING_BURST_CLUTS[3] = { { 0x200, 0xFF }, { 0x200, 0xFD }, { 0x200, 0xFE } };

INCLUDE_ASM("st00/nonmatchings/st00", St00LandingBurst_draw);

/* Two quads side by side at z -0x400 (StageMachine_startRound makes it), teal while the stage's 0x1050 is clear
 * and red while it is set. */
typedef struct St00SignalQuads {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageMachine *stage;
    /* 0x1C */ s32 red; /* the color below is the red one */
    /* 0x20 */ u32 color;
    /* 0x24 */ SVECTOR corners[2][4]; /* two quads */
} St00SignalQuads;

/* Constructs the St00SignalQuads: x from -0x540 to -0x240 and from 0x240 to 0x540, y from 0x60 to
 * 0x360, z -0x400. */
St00SignalQuads *St00SignalQuads_init(St00SignalQuads *this, StageMachine *stage) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_SIGNAL_QUADS_VTABLE;
    this->stage = stage;
    this->red = 0;
    this->corners[0][0].vx = this->corners[0][2].vx = -0x540;
    this->corners[0][1].vx = this->corners[0][3].vx = -0x240;
    this->corners[0][0].vy = this->corners[0][1].vy = 0x60;
    this->corners[0][2].vy = this->corners[0][3].vy = 0x360;
    this->corners[0][0].vz = this->corners[0][1].vz = this->corners[0][2].vz = this->corners[0][3].vz = -0x400;
    this->corners[1][0].vx = this->corners[1][2].vx = 0x240;
    this->corners[1][1].vx = this->corners[1][3].vx = 0x540;
    this->corners[1][0].vy = this->corners[1][1].vy = 0x60;
    this->corners[1][2].vy = this->corners[1][3].vy = 0x360;
    this->corners[1][0].vz = this->corners[1][1].vz = this->corners[1][2].vz = this->corners[1][3].vz = -0x400;
    this->color = 0x808010;
    return this;
}

/* St00SignalQuads's destructor. */
void St00SignalQuads_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_SIGNAL_QUADS_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St00SignalQuads's tick: follows the stage's 0x1050: red (0x101080) while it is set, teal (0x808010) otherwise. */
void St00SignalQuads_tick(St00SignalQuads *this) {
    if (this->stage->unk1050) {
        if (this->red != 1) {
            this->color = 0x101080;
            this->red = 1;
        }
    } else if (this->red != 0) {
        this->color = 0x808010;
        this->red = 0;
    }
}

INCLUDE_ASM("st00/nonmatchings/st00", St00SignalQuads_draw);

/* A 512 by 512 quad at depth -0x200, color 0x208080 (nothing calls St00ColorQuad_init). */
typedef struct St00ColorQuad {
    /* 0x00 */ Entity entity;
    /* 0x18 */ void *unk18;
    /* 0x1C */ u16 phase; /* + 0x20 per frame, the COS_SIN_TABLE index */
    /* 0x1E */ u8 unk1E[0x20 - 0x1E];
    /* 0x20 */ u32 color;
    /* 0x24 */ SVECTOR corners[4];
} St00ColorQuad;

/* Constructs the St00ColorQuad: corners from (-0x100, -0x100) to (0x100, 0x100) at z -0x200. */
St00ColorQuad *St00ColorQuad_init(St00ColorQuad *this, void *arg) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_COLOR_QUAD_VTABLE;
    this->unk18 = arg;
    this->phase = 0;
    /* The match depends on these chained assignments, as in st07's BonusThrower_init. */
    this->corners[0].vx = this->corners[2].vx = -0x100;
    this->corners[1].vx = this->corners[3].vx = 0x100;
    this->corners[0].vy = this->corners[1].vy = -0x100;
    this->corners[2].vy = this->corners[3].vy = 0x100;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = -0x200;
    this->color = 0x208080;
    return this;
}

/* St00ColorQuad's destructor. */
void St00ColorQuad_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_COLOR_QUAD_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St00ColorQuad's tick: its green and red follow the sine of the phase, a level of 0 to 0xFF around 0x80, and its
 * blue is a quarter of it; then the phase steps by 0x20. */
void St00ColorQuad_tick(St00ColorQuad *this) {
    u32 level = ((sineOf(this->phase) >> 6) - 0x80) & 0xFF;
    u32 quarter = level >> 2;

    this->color = level | (level << 8) | (quarter << 16);
    this->phase += 0x20;
}

/* The two mesh nodes St00ColorQuad is drawn at. */
s32 ST00_COLOR_QUAD_NODES[2] = { 0xC, 0xD };

INCLUDE_ASM("st00/nonmatchings/st00", St00ColorQuad_draw);

/* Up to 16 sprites, each crossing the arena's square from a random side (St00CrossingSprites_placeSprite picks its
 * start, St00CrossingSprites_moveSprite moves it); one more starts every 8 frames. */
typedef struct St00CrossingSprites {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner;
    /* 0x1C */ u16 frames;
    /* 0x1E */ u8 pad1E[2];
    /* 0x20 */ SVECTOR corners[4]; /* a flat 512 by 512 square */
    /* 0x40 */ u16 count;          /* the sprites under way */
    /* 0x42 */ u16 states[16];     /* by sprite: 0 to start, 1 crossing, 2 done (back to 0) */
    /* 0x62 */ u16 sides[16];      /* by sprite: the side it starts from, 0 to 3 */
    /* 0x82 */ u8 pad82[2];
    /* 0x84 */ VECTOR positions[16];
} St00CrossingSprites; /* size 0x184 */

/* St00CrossingSprites's constructor: the square, and each sprite waiting to start from a random side at height
 * 0x400. */
St00CrossingSprites *St00CrossingSprites_init(St00CrossingSprites *this, Fight *owner) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_CROSSING_SPRITES_VTABLE;
    this->owner = owner;
    this->frames = 0;
    this->count = 0;
    this->corners[0].vx = this->corners[2].vx = -0x100;
    this->corners[1].vx = this->corners[3].vx = 0x100;
    this->corners[0].vy = this->corners[1].vy = this->corners[2].vy = this->corners[3].vy = 0;
    this->corners[0].vz = this->corners[1].vz = 0x100;
    this->corners[2].vz = this->corners[3].vz = -0x100;
    for (i = 0; i < 16; i++) {
        this->sides[i] = Fight_random(this->owner) & 3;
        this->positions[i].vy = 0x400;
        this->states[i] = 0;
    }
    return this;
}

/* St00CrossingSprites's destructor. */
void St00CrossingSprites_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_CROSSING_SPRITES_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void St00CrossingSprites_placeSprite(St00CrossingSprites *this, s32 index);
void St00CrossingSprites_moveSprite(St00CrossingSprites *this, s32 index);

/* St00CrossingSprites's tick: every 8 frames one more sprite (up to 16); each one under way starts
 * (St00CrossingSprites_placeSprite), crosses (St00CrossingSprites_moveSprite), or, once done, waits to start again. */
void St00CrossingSprites_tick(St00CrossingSprites *this) {
    s32 i;

    if ((this->frames & 7) == 0) {
        if (++this->count > 16) {
            this->count = 16;
        }
    }
    for (i = 0; i < this->count; i++) {
        switch (this->states[i]) {
            case 0:
                St00CrossingSprites_placeSprite(this, i);
                this->states[i]++;
                /* fall through: a sprite moves on its first frame too */
            case 1:
                St00CrossingSprites_moveSprite(this, i);
                break;
            case 2:
                this->states[i] = 0;
                break;
        }
    }
    this->frames++;
}

/* Puts a sprite at the start of its crossing: on its side's edge (0 at z 0xB54, 1 at z -0xB54, 2 at x 0xB54, 3 at x
 * -0xB54), at a random place along it. */
void St00CrossingSprites_placeSprite(St00CrossingSprites *this, s32 index) {
    switch (this->sides[index]) {
        case 0:
            this->positions[index].vx = (Fight_random(this->owner) & 0xFFF) - 0x800;
            this->positions[index].vz = 0xB54;
            break;
        case 1:
            this->positions[index].vx = (Fight_random(this->owner) & 0xFFF) - 0x800;
            this->positions[index].vz = -0xB54;
            break;
        case 2:
            this->positions[index].vx = 0xB54;
            this->positions[index].vz = (Fight_random(this->owner) & 0xFFF) - 0x800;
            break;
        case 3:
            this->positions[index].vx = -0xB54;
            this->positions[index].vz = (Fight_random(this->owner) & 0xFFF) - 0x800;
            break;
    }
}

/* Moves a sprite 0x80 towards the opposite edge; past it, the sprite is done. */
void St00CrossingSprites_moveSprite(St00CrossingSprites *this, s32 index) {
    switch (this->sides[index]) {
        case 0:
            this->positions[index].vz -= 0x80;
            if (this->positions[index].vz < -0xB54) {
                this->states[index]++;
            }
            break;
        case 1:
            this->positions[index].vz += 0x80;
            if (this->positions[index].vz > 0xB54) {
                this->states[index]++;
            }
            break;
        case 2:
            this->positions[index].vx -= 0x80;
            if (this->positions[index].vx < -0xB54) {
                this->states[index]++;
            }
            break;
        case 3:
            this->positions[index].vx += 0x80;
            if (this->positions[index].vx > 0xB54) {
                this->states[index]++;
            }
            break;
    }
}

/* Sets the translation t of a matrix to v, reading all three words before writing any. */
static inline void st00_setTranslation(long *t, VECTOR *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* St00CrossingSprites's draw: unless the continue prompt is shown, each sprite under way that is outside the arena
 * (x beyond 0x540 or z beyond 0x3C8 either side) as the flat square at its position, with the 16 by 16 picture at
 * (0, 0x70) of the texture page at x 0x340 and the CLUT at (0x300, 0xE0), semi-transparent: red for sides 0 and 1,
 * blue and turned a quarter for sides 2 and 3. The match depends on the camera cast from arg inside the drawing block
 * (cast at the top, or taken as a Camera * parameter, it gets a saved register) and on the color kept in a local and
 * stored after the if/else. */
void St00CrossingSprites_draw(St00CrossingSprites *this, s32 arg) {
    MatrixWords m;
    PolyFT4Shape shape;
    u32 color;
    s32 i;

    if (((StageMachine *)this->owner)->continueShown == 0) {
        UV_BYTES(shape.uv0)[0] = 0;
        UV_BYTES(shape.uv0)[1] = 0x70;
        UV_BYTES(shape.uv1)[0] = 0xF;
        UV_BYTES(shape.uv1)[1] = 0x70;
        UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv2)[1] = 0x7F;
        UV_BYTES(shape.uv3)[0] = 0xF;
        UV_BYTES(shape.uv3)[1] = 0x7F;
        shape.flags = SPRITE_SEMI_TRANS | 1;
        shape.tpage = getTPage(0, 1, 0x340, 0);
        shape.clut = getClut(0x300, 0xE0);
        for (i = 0; i < this->count; i++) {
            if (abs(this->positions[i].vx) >= 0x540 || abs(this->positions[i].vz) >= 0x3C8) {
                Camera *camera = (Camera *)arg;

                m.words[0] = ONE;
                m.words[1] = 0;
                m.words[2] = ONE;
                m.words[3] = 0;
                m.words[4] = ONE;
                st00_setTranslation(m.m.t, &this->positions[i]);
                setModelMatrix(&m.m);
                if ((this->sides[i] >> 1) == 0) {
                    shape.corners[0] = &this->corners[0];
                    shape.corners[1] = &this->corners[1];
                    shape.corners[2] = &this->corners[2];
                    shape.corners[3] = &this->corners[3];
                    color = 0x804040;
                } else {
                    shape.corners[0] = &this->corners[1];
                    shape.corners[1] = &this->corners[3];
                    shape.corners[2] = &this->corners[0];
                    shape.corners[3] = &this->corners[2];
                    color = 0x404080;
                }
                shape.color = color;
                PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
            }
        }
    }
}

/* Up to 16 sprites that slide out from x = 0x880 (even) or -0x880 (odd), brightest at x = +-0xA80. */
typedef struct St00SlidingSprites {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner;
    /* 0x1C */ u16 frame;
    /* 0x1E */ u16 count; /* sprites moving: 2 more every 16 frames, up to 16 */
    /* 0x20 */ u16 speed[16];
    /* 0x40 */ u8 brightness[16];
    /* 0x50 */ u16 unk50[16]; /* the sprite stays still when set */
    /* 0x70 */ VECTOR position[16];
} St00SlidingSprites;

/* Whether sprite i is an even one (they move right).
 * The match depends on this inline: its store-flag gives the game's xori/andi test. */
static inline s32 isEven(s32 i) {
    return (i & 1) == 0;
}

/* Constructs the St00SlidingSprites of owner: even ones at x 0x880, odd ones at -0x880, all at y -0x900, still. */
St00SlidingSprites *St00SlidingSprites_init(St00SlidingSprites *this, Fight *owner) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST00_SLIDING_SPRITES_VTABLE;
    this->owner = owner;
    for (i = 0; i < 16; i++) {
        /* The match depends on a whole setVector in each arm (the stores before the join). */
        if (isEven(i)) {
            setVector(&this->position[i], 0x880, -0x900, 0);
        } else {
            setVector(&this->position[i], -0x880, -0x900, 0);
        }
        this->brightness[i] = 0;
        this->speed[i] = 0;
        this->unk50[i] = 0;
    }
    this->frame = 0;
    this->count = 0;
    return this;
}

/* St00SlidingSprites's destructor. */
void St00SlidingSprites_destroy(Entity *this, s32 flags) {
    this->vtable = &ST00_SLIDING_SPRITES_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}


/* St00SlidingSprites's tick: every 16 frames two more sprites move; each speeds up, outwards, its brightness
 * falling with the distance to +-0xA80, and starts again from +-0x880 past it. */
void St00SlidingSprites_tick(St00SlidingSprites *this, s32 arg) {
    s32 i;

    if ((this->frame & 0xF) == 0) {
        this->count += 2;
        if (this->count > 16) {
            this->count = 16;
        }
    }
    for (i = 0; i < this->count; i++) {
        if (this->unk50[i] != 0) {
            continue;
        }
        if (isEven(i)) {
            /* The match depends on step and x being local to each arm (step before the position, abs()):
             * x then stays in one block and shares the position load's register. */
            s32 step = (s16)++this->speed[i] >> 2;
            s32 x = this->position[i].vx + step;

            this->position[i].vx = x;
            this->brightness[i] = 0x80 - (abs(x - 0xA80) >> 2);
            if (this->position[i].vx > 0xA80) {
                this->position[i].vx = 0x880;
                this->brightness[i] = 0;
                this->speed[i] = 0;
            }
        } else {
            s32 step = (s16)++this->speed[i] >> 2;
            s32 x = this->position[i].vx - step;

            this->position[i].vx = x;
            this->brightness[i] = 0x80 - (abs(x + 0xA80) >> 2);
            if (this->position[i].vx < -0xA80) {
                this->position[i].vx = -0x880;
                this->brightness[i] = 0;
                this->speed[i] = 0;
            }
        }
    }
    this->frame++;
}

/* The two squares (across y and z, 0x100 wide) a sliding sprite's four sides join: at x -0x20 and at x 0x20. */
SVECTOR ST00_SLIDING_SPRITE_SQUARES[2][4] = {
    {
        { -0x20, 0x80, 0x80, 0x1000 },
        { -0x20, -0x80, 0x80, 0x1000 },
        { -0x20, -0x80, -0x80, 0x1000 },
        { -0x20, 0x80, -0x80, 0x1000 },
    },
    {
        { 0x20, 0x80, 0x80, 0x1000 },
        { 0x20, -0x80, 0x80, 0x1000 },
        { 0x20, -0x80, -0x80, 0x1000 },
        { 0x20, 0x80, -0x80, 0x1000 },
    },
};

/* The arena's six collision lines, built by StageMachine_init from ST00_TERRAIN_LINE_ENDS. */
TerrainLine ST00_TERRAIN_LINES[6] = { { 0 } };

/* A sliding sprite's color from its brightness: green and blue at it, red at half of it. */
static inline u32 st00_slidingSpriteColor(u8 *brightness, s32 i) {
    return (brightness[i] >> 1) | (brightness[i] << 8) | (brightness[i] << 16);
}

/* St00SlidingSprites's draw: unless the continue prompt is shown or the stage's unk105C is set, each moving
 * sprite as a box of four sides between two squares (ST00_SLIDING_SPRITE_SQUARES) at its position, in its color, with the 16 by 16
 * picture at (0x40, 0x20) of the texture page at x 0x200 and the CLUT at (0x200, 0xFB), semi-transparent. The match
 * depends on the color read through st00_slidingSpriteColor (the array and the index: the game adds them after
 * taking the array's address), on the two squares as one table (the second one's address folds into the first's) and
 * on the primitive cursor kept in prim and written back once. */
void St00SlidingSprites_draw(St00SlidingSprites *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    StageMachine *stage = (StageMachine *)this->owner;
    MatrixWords m;
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    void *prim;
    s32 i;
    s32 side;

    if (stage->continueShown == 0 && stage->unk105C == 0) {
        prim = PRIM_BUFFER_FREE;
        UV_BYTES(shape.uv0)[0] = 0x40;
        UV_BYTES(shape.uv0)[1] = 0x2F;
        UV_BYTES(shape.uv1)[0] = 0x40;
        UV_BYTES(shape.uv1)[1] = 0x20;
        UV_BYTES(shape.uv2)[0] = 0x4F;
        UV_BYTES(shape.uv2)[1] = 0x2F;
        UV_BYTES(shape.uv3)[0] = 0x4F;
        UV_BYTES(shape.uv3)[1] = 0x20;
        shape.tpage = getTPage(0, 1, 0x200, 0);
        shape.clut = getClut(0x200, 0xFB);
        shape.flags = SPRITE_SEMI_TRANS | 1;
        ot = camera->ot.slots;
        zShift = camera->zShift;
        for (i = 0; i < this->count; i++) {
            shape.color = st00_slidingSpriteColor(this->brightness, i);
            m.words[0] = ONE;
            m.words[1] = 0;
            m.words[2] = ONE;
            m.words[3] = 0;
            m.words[4] = ONE;
            m.m.t[0] = 0;
            m.m.t[1] = 0;
            m.m.t[2] = 0;
            st00_setTranslation(m.m.t, &this->position[i]);
            setModelMatrix(&m.m);
            for (side = 0; side < 4; side++) {
                shape.corners[0] = &ST00_SLIDING_SPRITE_SQUARES[0][side];
                shape.corners[1] = &ST00_SLIDING_SPRITE_SQUARES[0][(side + 1) & 3];
                shape.corners[2] = &ST00_SLIDING_SPRITE_SQUARES[1][side];
                shape.corners[3] = &ST00_SLIDING_SPRITE_SQUARES[1][(side + 1) & 3];
                prim = buildPolyFT4(&shape, prim, ot, zShift);
            }
        }
        PRIM_BUFFER_FREE = prim;
    }
}

/* Constructs a StageHit with damage and the knockback (0x40, 0, 0). */
StageHit *StageHit_init(StageHit *this, s32 damage) {
    Vec3 vec;

    /* The match depends on vec, a whole vector copied in (its stores stay on the stack), and on filling it
     * after the vtable store. */
    this->vtable = STAGE_HIT_VTABLE;
    vec.vx = 0x40;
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

/* The hit sphere of one falling object (virtual table ST00_FALLING_OBJECT_HITBOX_VTABLE; StageMachine_startRound
 * makes one per object): St00FallingObjectHitbox_track keeps it on the object while it is released and in the air,
 * out of the stage's shapes otherwise, and sparks at the fighters near it when it touches. */
typedef struct St00FallingObjectHitbox {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner; /* the StageMachine */
    /* 0x1C */ u32 index;    /* the falling object's */
    /* 0x20 */ Vec3 position; /* the object's, copied each tick */
    /* 0x2C */ u8 unk2C[0x30 - 0x2C];
    /* 0x30 */ Vec3 velocity;
    /* 0x3C */ u8 unk3C[0x40 - 0x3C];
    /* 0x40 */ s32 detached; /* set while part is out of the stage's shapes */
    /* 0x44 */ StageHit hit;
    /* 0x58 */ u8 unk58[0x5C - 0x58];
    /* 0x5C */ CollisionSphere part;
} St00FallingObjectHitbox;

extern EntityVtable ST00_FALLING_OBJECT_HITBOX_VTABLE;


/* Constructs the hit sphere of falling object index at its position (radius 0x80, disabled) and adds it to the
 * owner's stage shapes; its hit's knockback is the velocity scaled and lifted as HolydramonSpecial1Hitbox_init does
 * it. */
St00FallingObjectHitbox *St00FallingObjectHitbox_init(St00FallingObjectHitbox *this, Fight *owner, Vec3 *position,
                                                      u16 index) {
    VECTOR velocity;
    VECTOR v;
    s32 x, y, z;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST00_FALLING_OBJECT_HITBOX_VTABLE;
    StageHit_init(&this->hit, 0x80002800);
    CollisionSphere_init(&this->part, position, 0x80, &this->hit);
    this->owner = owner;
    this->index = index;
    Fight_addStageShape(owner, &this->part.link);
    this->detached = 0;
    this->part.flags.bits.disabled = 1;
    /* The match depends on velocity and v being whole VECTORs on the stack (v = velocity copies its pad
     * word) and on copying the position before the velocity */
    velocity.vx = 0x20;
    velocity.vy = 0;
    velocity.vz = 0;
    v = velocity;
    v.vx <<= 5;
    v.vy -= 0x3000;
    v.vz <<= 5;
    this->hit.knockback.vx = v.vx;
    this->hit.knockback.vy = v.vy;
    this->hit.knockback.vz = v.vz;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->velocity.vx = velocity.vx;
    this->velocity.vy = velocity.vy;
    this->velocity.vz = velocity.vz;
    return this;
}

/* St00FallingObjectHitbox's destructor: its part's and its hit's inlined, then entityDestroy. */
void St00FallingObjectHitbox_destroy(St00FallingObjectHitbox *this, s32 flags) {
    ListNode *link;

    this->entity.vtable = &ST00_FALLING_OBJECT_HITBOX_VTABLE;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node) written out: the match depends on this
     * access order (soundControlDestroy's) */
    link = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    link->prev->next = this->part.link.next;
    this->part.link.next = link;
    this->part.link.prev = link;
    this->hit.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

INCLUDE_ASM("st00/nonmatchings/st00", St00FallingObjectHitbox_track);

/* St00FallingObjectHitbox's tick: St00FallingObjectHitbox_track. */
void St00FallingObjectHitbox_tick(void *this) {
    St00FallingObjectHitbox_track(this);
}

/* The hit sphere of the stage's mover (virtual table ST00_MOVER_HITBOX_VTABLE; StageMachine_startRound makes it):
 * St00MoverHitbox_tick keeps it 0x100 below the point at the stage's 0xEE4, which func_800D5E30 moves, enables it
 * while that runs and 0xEF4 is set (pushing by 0xEF4 * 0x80 in x), and sparks at the fighters near it when it
 * touches. */
typedef struct St00MoverHitbox {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner; /* the StageMachine */
    /* 0x1C */ Vec3 position;
    /* 0x28 */ u8 unk28[0x2C - 0x28];
    /* 0x2C */ Vec3 velocity;
    /* 0x38 */ u8 unk38[0x3C - 0x38];
    /* 0x3C */ StageHit hit;
    /* 0x50 */ u8 unk50[0x54 - 0x50];
    /* 0x54 */ CollisionSphere part;
} St00MoverHitbox;

extern EntityVtable ST00_MOVER_HITBOX_VTABLE;

/* Constructs the mover's hit sphere at position and adds it to the owner's stage shapes: the twin of
 * St00FallingObjectHitbox_init, with its hit's knockback at four times the velocity. */
St00MoverHitbox *St00MoverHitbox_init(St00MoverHitbox *this, Fight *owner, Vec3 *position) {
    VECTOR velocity;
    VECTOR v;
    s32 x, y, z;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST00_MOVER_HITBOX_VTABLE;
    StageHit_init(&this->hit, 0x80002800);
    CollisionSphere_init(&this->part, position, 0x80, &this->hit);
    this->owner = owner;
    Fight_addStageShape(owner, &this->part.link);
    this->part.flags.bits.disabled = 1;
    /* The match depends on the same velocity, v copy and order as in St00FallingObjectHitbox_init */
    velocity.vx = 0x20;
    velocity.vy = 0;
    velocity.vz = 0;
    v = velocity;
    v.vx <<= 2;
    v.vy <<= 2;
    v.vz <<= 2;
    this->hit.knockback.vx = v.vx;
    this->hit.knockback.vy = v.vy;
    this->hit.knockback.vz = v.vz;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->velocity.vx = velocity.vx;
    this->velocity.vy = velocity.vy;
    this->velocity.vz = velocity.vz;
    return this;
}

/* St00MoverHitbox's destructor: its part's and its hit's inlined, then entityDestroy. */
void St00MoverHitbox_destroy(St00MoverHitbox *this, s32 flags) {
    ListNode *link;

    this->entity.vtable = &ST00_MOVER_HITBOX_VTABLE;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node) written out: the match depends on this
     * access order (soundControlDestroy's) */
    link = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    link->prev->next = this->part.link.next;
    this->part.link.next = link;
    this->part.link.prev = link;
    this->hit.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

INCLUDE_ASM("st00/nonmatchings/st00", St00MoverHitbox_tick);

/* Returns whether the stage's 0x1050 is set. */
s32 func_800DA140(StageMachine *this) {
    return this->unk1050 != 0;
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

/* Sets the hit's damage. */
void StageHit_setDamage(StageHit *this, s32 damage) {
    this->damage = damage;
}

/* the virtual tables and the data after them, in the object's order */
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_SLIDING_SPRITES_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_CROSSING_SPRITES_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_COLOR_QUAD_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_SIGNAL_QUADS_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_LANDING_BURST_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_GLOW_QUAD_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_PULSE_STRIP_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_BACKDROP_GRID_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_MOVER_HITBOX_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_FALLING_OBJECT_HITBOX_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", ST00_GROUP_DRAWER_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", STAGE_HIT_VTABLE);
INCLUDE_RODATA("st00/nonmatchings/st00", STAGE_MACHINE_VTABLE);
