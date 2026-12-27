/* Arena 1's stage, st01.bin (StageNature and the entities of its scenery). Built as C++: where a VECTOR is passed by
 * value to an entity's constructor, the game copies it into a temporary after the allocation, as g++ does for the
 * argument of a constructor called by `new` (st01_spawnStepPuffs); cc1 passes the field itself. Every function keeps
 * its C name. */

#include "common.h"
#include "battle/game.h"
#include "battle/game_classes.h"
#include "battle/stage_objects.h"
#include "psyq.h"
#include "abs.h"
#include "gte.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/ordering_table.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/gfx/scene_graph.h"
#include "engine/gfx/look_at.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/divide.h"
#include "engine/math/sin_cos.h"
#include "engine/sound/sound_control.h"
#include "engine/task/entity.h"
#include "engine/system/memory.h"
#include "engine/math/block_copy.h"

EXTERN_C_BEGIN

/* the virtual tables the functions below install */
extern const EntityVtableData ST01_SWAY_QUAD_VTABLE;
extern const EntityVtableData ST01_FLYER_VTABLE;
extern const EntityVtableData ST01_OBJECT_PUFF_VTABLE;
extern const EntityVtableData ST01_FLAPPING_QUADS_VTABLE;
extern const EntityVtableData ST01_CHARACTER_PICTURE_VTABLE;
extern const EntityVtableData ST01_STEP_PUFF_VTABLE;
extern const EntityVtableData ST01_DEBRIS_VTABLE;
extern const EntityVtableData ST01_FOOT_QUADS_VTABLE;
extern const EntityVtableData ST01_RISING_QUADS_VTABLE;
extern const EntityVtableData ST01_HOVER_QUAD_VTABLE;
extern const EntityVtableData ST01_PULSE_GRID_VTABLE;
extern const EntityVtableData ST01_PULSE_SQUARE_VTABLE;
extern const VtableEntry STAGE_HIT_VTABLE[];
extern const VtableEntry STAGE_NATURE_VTABLE[];

/* The sounds the stage plays. */
enum {
    ST01_SOUND_START = 0x56,   /* first round only */
    ST01_SOUND_FALL = 0x58,    /* the fall event's, stopped when it ends */
    ST01_SOUND_AMBIENT = 0x5A, /* every 256 frames of scenery */
};

/* Arena 1's stage, "Nature" in STAGE_NAMES (StageNature_init, virtual table STAGE_NATURE_VTABLE): a Fight whose
 * scenery animates CLUTs and textures, swings a node, and runs a fall event (st01_tickFallEvent); it draws its own
 * group through its own camera (st01_drawGroup) and puts the fighters back where the scenery moved them. */
typedef struct StageNature {
    /* 0x000 */ Fight base;
    /* 0xD38 */ MeshScene *scene;
    /* 0xD3C */ s32 frames; /* the scenery's frames (StageNature_tickScenery) */
    /* 0xD40 */ s32 roundCount; /* the rounds started (StageNature_startRound counts them and plays its first round's
                                * sound only at 0); cleared by the constructor */
    /* 0xD44 */ u32 sound;     /* sound handles, stopped by the destructor */
    /* 0xD48 */ u32 fallSound; /* the fall event's (ST01_SOUND_FALL) */
    /* 0xD4C */ Camera camera; /* its table linked after the battle camera's (StageNature_drawWorld) */
    /* 0xD88 */ Group group;   /* the mesh of node ST01_GROUP_NODE (st01_moveGroupNode) */
    /* 0xDE8 */ s16 unkDE8;
    /* 0xDEA */ s16 blinkShown[4];  /* the blinking meshes, by blink: in the scene's group (1) or taken out (0) */
    /* 0xDF2 */ s16 unkDF2[4];      /* blinkShown's copy after each toggle of state 0 (func_800D5274) */
    /* 0xDFA */ s16 blinkFrames[4]; /* of the state */
    /* 0xE02 */ s16 blinkStates[4];
    /* 0xE0A */ s16 blinkWaits[4];  /* state 0's frames, an eighth of them while unkE12 is set */
    /* 0xE12 */ s16 unkE12; /* set to 1 while st01_tickFallEvent's entities fall */
    /* 0xE14 */ Mesh *blinkMeshes[4]; /* the scene's meshes of nodes ST01_BLINK_NODES */
    /* 0xE24 */ u16 swayState;  /* st01_tickSway: 0 waits, 1 picks a target, 2 eases to it, 3 eases back */
    /* 0xE26 */ u16 swayFrames; /* frames in the state */
    /* 0xE28 */ RECT clutRectA;     /* 16 by 2 pixels at (0x300, 0xF3): two CLUTs */
    /* 0xE30 */ RECT clutRectB;     /* 16 by 5 pixels at (0x300, 0xE5): five CLUTs */
    /* 0xE38 */ u16 clutsA[2][16]; /* those CLUTs read back from VRAM (st01_readAnimatedCluts), animated by */
    /* 0xE78 */ u16 clutsB[5][16]; /* func_800D5A50, which sets some colours and loads them again */
    /* 0xF18 */ RECT clutRect;  /* 16 by 1 pixels at (0x310, 0xFE): a CLUT */
    /* 0xF20 */ u16 clut[16];    /* that CLUT read back from VRAM (st01_readClut) */
    /* 0xF40 */ u16 clutCopy[16]; /* and a second copy */
    /* 0xF60 */ u16 unkF60; /* cleared with unkF70's reset (func_800D4BFC), set by func_800D4C54 */
    /* 0xF62 */ u8 unkF62[0xF64 - 0xF62];
    /* 0xF64 */ s32 unkF64[3];
    /* 0xF70 */ s32 unkF70[3]; /* -0xC49, -0xBF1, -0xB51 after func_800D4BFC; func_800D4C54 reads them */
    /* 0xF7C */ s16 fallingCount; /* the St01FallingObjects alive */
    /* 0xF7E */ s16 fallState;    /* st01_tickFallEvent's state */
    /* 0xF80 */ s32 fallTimer;    /* and its frames */
    /* 0xF84 */ s16 swayTargetX; /* random, -0x3E to 0x40 */
    /* 0xF86 */ s16 swayTargetY; /* random, -0x1F to 0x20 */
    /* 0xF88 */ s16 swayX;       /* eases towards the target less 7, then back to 0 (St01SwayQuad_draw reads it) */
    /* 0xF8A */ s16 swayY;
    /* 0xF8C */ u8 unkF8C[0xF94 - 0xF8C];
    /* 0xF94 */ VECTOR fighterPositions[2]; /* by side, saved after each tick (StageNature_tick) */
    /* 0xFB4 */ VECTOR lastPositions[2]; /* fighterPositions as st01_spawnStepPuffs last saw them (also set by
                                          * st01_saveFighterPositions) */
    /* 0xFD4 */ s16 continueShown; /* Fight_isContinueShown, each frame (StageNature_tickScenery) */
} StageNature;

/* this stage's functions that run each frame (StageNature_tickScenery) */
void st01_keepFightersInside(StageNature *stage);
void st01_tickSway(StageNature *stage);
void st01_spawnFallingObject(StageNature *stage);
void st01_spawnStepPuffs(StageNature *stage);
void st01_scrollTexture(StageNature *stage);
void func_800D5274(StageNature *stage);
void st01_tickFallEvent(StageNature *stage);
void func_800D5A50(StageNature *stage);
void func_800D5534(StageNature *stage);
void st01_cycleClut(StageNature *stage);
void func_800D4C54(StageNature *stage);

/* The overlay is one object. Its .rodata follows the functions in order, with these two tables first and the
 * virtual tables at the end of the file. */
extern const s32 ST01_HEIGHT_NODES[3] = { 2, 4, 6 };
extern const s32 ST01_BLINK_NODES[4] = { 14, 15, 12, 13 };

/* Constructs the stage: Fight, with virtual table STAGE_NATURE_VTABLE, its camera and group; the fight's camera gets
 * back colour 0x800 grey, its lights and far 0x3C00; the stage's camera the same field of view and far, and its own
 * lights (from above, the right and the left, all from behind) and back colour. The vectors are auto initializers
 * (their constant pool is D_800D3840..D_800D3880, the four 0x800 greys merged into one) copied where they are
 * declared, after groupInit; the match depends on fov kept an int until cameraSetFov narrows it. */
StageNature *StageNature_init(StageNature *stage) {
    Fight_init(&stage->base);
    stage->base.vtable = STAGE_NATURE_VTABLE;
    cameraInit(&stage->camera, 1);
    groupInit(&stage->group);
    {
        VECTOR direction0 = { 0, 0x1000, 0x800 };
        VECTOR direction1 = { 0x1000, 0, 0x800 };
        VECTOR direction2 = { -0x1000, 0, 0x800 };
        VECTOR color0 = { 0xC00, 0xC00, 0xC00 };
        VECTOR color1 = { 0x800, 0x800, 0x800 };
        VECTOR color2 = { 0x800, 0x800, 0x800 };
        VECTOR backColor = { 0x800, 0x800, 0x800 };
        VECTOR fightBackColor = { 0x800, 0x800, 0x800 };
        Camera *camera = Fight_getCamera(&stage->base);
        s32 fov;

        cameraSetBackColor(camera, &fightBackColor);
        cameraApplyLights(camera);
        cameraSetFar(camera, 0x3C00);
        fov = cameraGetFov(camera);
        cameraReset(&stage->camera);
        cameraSetFov(&stage->camera, fov);
        cameraSetFar(&stage->camera, 0x3C00);
        cameraSetLightDirection0(&stage->camera, &direction0);
        cameraSetLightDirection1(&stage->camera, &direction1);
        cameraSetLightDirection2(&stage->camera, &direction2);
        cameraSetLightColor0(&stage->camera, &color0);
        cameraSetLightColor1(&stage->camera, &color1);
        cameraSetLightColor2(&stage->camera, &color2);
        cameraSetBackColor(&stage->camera, &backColor);
    }
    stage->fallingCount = 0;
    stage->roundCount = 0;
    stage->sound = 0;
    stage->fallSound = 0;
    return stage;
}

/* The stage's destructor: stops its two sounds, destroys its group and camera, then the battle
 * object's (Fight_destroy). */
void StageNature_destroy(StageNature *stage, s32 flags) {
    stage->base.vtable = STAGE_NATURE_VTABLE;
    stopSound(stage->sound);
    stopSound(stage->fallSound);
    groupDestroy(&stage->group, DESTROY_BASES);
    cameraDestroy(&stage->camera, DESTROY_BASES);
    Fight_destroy(&stage->base, flags);
}

/* Where StageNature_startRound puts one St01PulseSquare (a 16-byte entry of its table, passed by value). */
typedef struct St01PulseSquarePlace {
    /* 0x00 */ s32 x;
    /* 0x04 */ s32 size; /* the grid's side */
    /* 0x08 */ s32 z;
    /* 0x0C */ s32 shade; /* the grey of its colour */
} St01PulseSquarePlace;

/* A square of the floor whose grey pulses (St01PulseSquare_init, virtual table ST01_PULSE_SQUARE_VTABLE): a 2 by 2
 * grid of quads with one grey colour. */
typedef struct St01PulseSquare {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u32 color;
    /* 0x1C */ u16 angle;
    /* 0x20 */ GridVertex grid[3][3]; /* the quads' corners: (x + column * size / 2, 0x80, z + row * size / 2) */
    /* 0x68 */ Vec3 position;
    /* 0x74 */ s32 shade;
} St01PulseSquare; /* size 0x78 (StageNature_startRound's allocation) */

/* A 3 by 9 grid of points around a position, with a pulsing level (St01PulseGrid_init, virtual table
 * ST01_PULSE_GRID_VTABLE). */
typedef struct St01PulseGrid {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u16 phase;
    /* 0x1A */ s16 level; /* 0x80 at first; the draw loads it signed (lh) */
    /* 0x1C */ GridVertex points[3][9]; /* position + (column * 0x100, row * 0xC0, 0) */
    /* 0xF4 */ VECTOR position;
} St01PulseGrid; /* size 0x104 (StageNature_startRound's allocation) */

/* A grey quad that hovers in a figure eight around a position and flickers (St01HoverQuad_init, virtual table
 * ST01_HOVER_QUAD_VTABLE). */
typedef struct St01HoverQuad {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u16 phase;     /* a random start; the tick steps it, the draw turns it into the offsets */
    /* 0x1A */ s16 amplitude; /* the offsets' scale */
    /* 0x1C */ s16 unk1C;
    /* 0x1E */ u8 pad1E[2];
    /* 0x20 */ u32 color; /* 0x808080 at first; the tick sets a grey level from the phase's sine */
    /* 0x24 */ Vec3 position;
    /* 0x30 */ u8 unk30[4];
} St01HoverQuad;

/* Eight grey quads that rise over a position and fade (St01RisingQuads_init, virtual table
 * ST01_RISING_QUADS_VTABLE; StageNature_startRound makes two). */
typedef struct St01RisingQuads {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner;
    /* 0x1C */ u16 frames;
    /* 0x1E */ u8 pad1E[2];
    /* 0x20 */ Vec3 position;
    /* 0x2C */ u8 unk2C[4];
    /* 0x30 */ u8 shades[8]; /* by quad: its grey level, 0x80 when it starts */
    /* 0x38 */ GridVertex quads[8]; /* by quad: vx a random x offset from the position, vy the height above it (rises
                                      * from 0 towards 0xF9, starts again at 0xC8), vz the position's z */
} St01RisingQuads; /* size 0x78 */

/* Four quads at a side's feet (St01FootQuads_init, virtual table ST01_FOOT_QUADS_VTABLE; StageNature_startRound
 * makes one per side): around the fighter at random offsets, dark once it leaves the floor. */
typedef struct St01FootQuads {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageNature *stage;
    /* 0x1C */ u16 side;
    /* 0x1E */ u16 frames;
    /* 0x20 */ Vec3 position;     /* the side's fighter's, followed every tick */
    /* 0x2C */ u8 unk2C[0x30 - 0x2C];
    /* 0x30 */ u8 shades[4];      /* 0x80 at first */
    /* 0x34 */ GridVertex quads[4]; /* offsets: x -0x40 to 0x3F, y 0 to 0x1F, z 0 to 0xFF */
} St01FootQuads;

/* Two quads that flap (St01FlappingQuads_init, virtual table ST01_FLAPPING_QUADS_VTABLE, 0x44 bytes;
 * StageNature_startRound makes two): St01FlappingQuads_draw tilts them by tilts[0] and tilts[1], a fast sine and its
 * negative, and the whole sways around center by sines of its phase (St01FlappingQuads_tick). */
typedef struct St01FlappingQuads {
    /* 0x00 */ Entity entity;
    /* 0x18 */ VECTOR position; /* center plus the sway */
    /* 0x28 */ VECTOR center;
    /* 0x38 */ s16 direction; /* -1 for the first, 1 for the second: the sign of the x and z sway */
    /* 0x3A */ u16 phase;     /* a random start, stepped each tick */
    /* 0x3C */ u8 sphere[4];
    /* 0x40 */ s16 tilts[2]; /* the two quads' z angles (St01FlappingQuads_draw): the sine of phase * 256, / 4, and
                              * its negative */
} St01FlappingQuads;

/* A picture of each side's character in turn (St01CharacterPicture_init, virtual table
 * ST01_CHARACTER_PICTURE_VTABLE): a quad showing ST01_PICTURES[picture] that takes the two sides' pictures in turn
 * (count & 1) and is not drawn while its picture is -1; St01CharacterPicture_tick opens and shuts it about y -0x29B
 * at random. */
typedef struct St01CharacterPicture {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u8 unk18[0x28 - 0x18];
    /* 0x28 */ s16 sidePictures[2]; /* ST01_CHARACTER_PICTURES of each side's character */
    /* 0x2C */ s16 picture;         /* sidePictures[count & 1]; -1: not drawn */
    /* 0x2E */ u16 wait;            /* the frames a state waits, random */
    /* 0x30 */ u16 count;
    /* 0x32 */ u16 frames;
    /* 0x34 */ u16 stateFrames;
    /* 0x36 */ u16 state;
    /* 0x38 */ u8 unk38[0x3A - 0x38];
    /* 0x3A */ s16 opening; /* 0x102 while open; the corners stand a third of it above and below y -0x29B */
    /* 0x3C */ SVECTOR corners[4];
} St01CharacterPicture; /* size 0x5C */

/* A quad of the scenery turned about y and swayed by its frames (St01SwayQuad_init, virtual table
 * ST01_SWAY_QUAD_VTABLE, 0x34 bytes); StageNature_startRound places thirteen from a table. */
typedef struct St01SwayQuad {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner;
    /* 0x1C */ u16 frames; /* counted by the tick: the sway's sine */
    /* 0x1E */ s16 kind;   /* 0 or 1: the square, picture and CLUT (0 for the first six StageNature_startRound
                            * places, 1 for the rest) */
    /* 0x20 */ s16 angle;  /* about y */
    /* 0x22 */ u8 pad22[2];
    /* 0x24 */ Vec3 position;
    /* 0x30 */ s32 unk30; /* 0x1000 at first */
} St01SwayQuad;

/* The angle occupies the low half of the fourth word, after the position. */
typedef struct St01SwayQuadPlace {
    Vec3 position;
    s32 angle;
} St01SwayQuadPlace;

typedef struct St01HoverPositions {
    VECTOR entries[5];
} St01HoverPositions;

typedef struct St01PulseSquarePlaces {
    St01PulseSquarePlace entries[3];
} St01PulseSquarePlaces;

typedef struct St01RisingPositions {
    VECTOR entries[2];
} St01RisingPositions;

typedef struct St01PulseGridPositions {
    VECTOR entries[3];
} St01PulseGridPositions;

typedef struct St01SwayQuadPlaces {
    St01SwayQuadPlace entries[13];
} St01SwayQuadPlaces;

/* The four arrays passed by value have a common base. Each loop advances by one 16-byte entry. */
typedef struct St01RoundPlaces {
    St01HoverPositions hover;
    St01PulseSquarePlaces squares;
    St01RisingPositions rising;
    St01PulseGridPositions grid;
} St01RoundPlaces;

St01PulseSquare *St01PulseSquare_init(St01PulseSquare *object, Fight *owner, St01PulseSquarePlace place, s32 index);
St01PulseGrid *St01PulseGrid_init(St01PulseGrid *grid, Fight *owner, VECTOR position);
St01HoverQuad *St01HoverQuad_init(St01HoverQuad *quad, Fight *owner, VECTOR position);
St01RisingQuads *St01RisingQuads_init(St01RisingQuads *risingQuads, Fight *owner, VECTOR position);
St01FootQuads *St01FootQuads_init(St01FootQuads *object, StageNature *stage, s32 side);
St01FlappingQuads *St01FlappingQuads_init(St01FlappingQuads *object, Fight *owner, s32 index);
St01CharacterPicture *St01CharacterPicture_init(St01CharacterPicture *object, Fight *stage);
St01SwayQuad *St01SwayQuad_init(St01SwayQuad *object, Fight *owner, Vec3 *position, u16 *angle, s16 kind);
void st01_clearState(StageNature *stage);
void st01_saveFighterPositions(StageNature *stage);
void st01_hideFallingObjectNode(StageNature *stage);
void st01_moveGroupNode(StageNature *stage);
void func_800D512C(StageNature *stage);
void st01_stopFallEvent(StageNature *stage);
void st01_readAnimatedCluts(StageNature *stage);
void st01_readClut(StageNature *stage);
void func_800D4BFC(StageNature *stage);
void st01_spawnFlyers(StageNature *stage);

extern const St01HoverPositions ST01_HOVER_POSITIONS = {{
    { 0, -0x7E8, 0, -1 },
    { 0x200, -0x7E8, 0, -1 },
    { -0x200, -0x7E8, 0, 1 },
    { 0x200, -0x600, 0, -1 },
    { -0x200, -0x400, 0, 1 },
}};

extern const St01PulseSquarePlaces ST01_PULSE_SQUARE_PLACES = {{
    { 0x600, 0x800, -0x3E8, 0x60 },
    { 0x514, 0x400, 0, 0x70 },
    { -0xA00, 0x800, -0x3E8, 0x60 },
}};

extern const St01RisingPositions ST01_RISING_POSITIONS = {{
    { -0x9C0, 0, 0x100, 0 },
    { -0xAC0, -0x1C0, 0x100, 0 },
}};

extern const St01PulseGridPositions ST01_PULSE_GRID_POSITIONS = {{
    { -0x800, 0x20, -0x4B0, 0 },
    { -0x400, 0x20, -0x4B0, 0 },
    { 0, 0x20, -0x4B0, 0 },
}};

extern const St01SwayQuadPlaces ST01_SWAY_QUAD_PLACES = {{
    { { 0xE4F, -0x408, -0x366 }, 0xAB },
    { { 0xDE9, -0x4C0, -0x10A }, 0 },
    { { 0xD5F, -0x473, -0x1D5 }, 0 },
    { { 0xF4F, -0x41C, -0x376 }, 0x5B },
    { { -0x100F, -0x4C3, -0x1F6 }, 0 },
    { { -0xF38, -0x4C3, -0x166 }, -0xAB },
    { { 0xE0D, -0x4C8, 0x192 }, 0 },
    { { 0xD17, -0x4C8, 0x1CD }, 0 },
    { { 0xCEC, -0x4C8, 0x11C }, 0xE4 },
    { { -0xE0A, -0x4C8, 0x236 }, -0xE4 },
    { { -0xF14, -0x4C8, 0x2BB }, 0 },
    { { -0xD0A, -0x4C8, 0x2F8 }, 0 },
    { { -0xED7, -0x4C8, 0x192 }, 0 },
}};

/* The items of the stage's item spawner (createItemSpawner), at their spawn points (negative kinds: pools of
 * ITEM_KIND_POOLS). */
ItemSpawnPoint ST01_ITEM_SPAWN_POINTS[8] = {
    /* flags, kind, x, y, z */
    { 0, -10, -0xD40, -0x580, 0 },
    { 0, -10, 0xD40, -0x580, 0 },
    { 0, -10, -0x900, -0x900, 0 },
    { 0, -10, 0x900, -0x900, 0 },
    { 0x10, -10, 0, -0x100, 0 },
    { 0x10, -10, 0x3E8, -0x12C, 0 },
    { 0x10, -10, 0x3E8, -0x12C, 0 },
    { -1 }, /* the end */
};

/* Start a round, placing the scenery and the item spawner. Only the first round moves the group node and
 * starts the sound. The match depends on separate copies of each placement table and on walking them from
 * the same base, with each table offset folded into the loads. */
void StageNature_startRound(StageNature *stage) {
    St01RoundPlaces places;
    St01SwayQuadPlaces sway;
    u8 *square;
    Entity *entity;
    s32 i;

    places.hover = ST01_HOVER_POSITIONS;
    places.squares = ST01_PULSE_SQUARE_PLACES;
    places.rising = ST01_RISING_POSITIONS;
    places.grid = ST01_PULSE_GRID_POSITIONS;
    sway = ST01_SWAY_QUAD_PLACES;

    Fight_startRound(&stage->base);
#if VERSION_US
    Fight_setBounds(&stage->base, -0xE80, 0xE80, -0x1000, 0x500, -0x500);
#else
    Fight_setBounds(&stage->base, -0xE80, 0xE80, -0x1000, 0x640, -0x440);
#endif
    stage->base.unk318 |= 1;
    stage->base.hasBackground = 0;
    stage->frames = 0;
    stage->continueShown = 0;
    stage->scene = Fight_getMeshScene(&stage->base);
    Fighter_getPosition(Fight_getFighter(&stage->base, 0), (Vec3 *)&stage->fighterPositions[0]);
    Fighter_getPosition(Fight_getFighter(&stage->base, 1), (Vec3 *)&stage->fighterPositions[1]);

    for (i = 0; i < 13; i++) {
        s32 kind = i < 6 ? 0 : 1;

        entity = NEW_ENTITY_OF(St01SwayQuad, St01SwayQuad_init, &stage->base, &sway.entries[i].position,
                               (u16 *)&sway.entries[i].angle, kind);
        if (entity != NULL) {
            Fight_addStageEntity(&stage->base, entity);
        }
    }
    for (i = 0, square = (u8 *)&places; i < 3; i++, square += sizeof(St01PulseSquarePlace)) {
        entity = NEW_ENTITY_OF(St01PulseSquare, St01PulseSquare_init, &stage->base,
                               *(St01PulseSquarePlace *)(square + offsetof(St01RoundPlaces, squares)), i);
        if (entity != NULL) {
            Fight_addStageEntity(&stage->base, entity);
        }
    }
    {
        u8 *place = (u8 *)&places;

        for (i = 2; i >= 0; i--, place += sizeof(VECTOR)) {
            entity = NEW_ENTITY_OF(St01PulseGrid, St01PulseGrid_init, &stage->base,
                                   *(VECTOR *)(place + offsetof(St01RoundPlaces, grid)));
            if (entity != NULL) {
                Fight_addStageEntity(&stage->base, entity);
            }
        }
    }
    {
        u8 *place = (u8 *)&places;

        for (i = 4; i >= 0; i--, place += sizeof(VECTOR)) {
            entity = NEW_ENTITY_OF(St01HoverQuad, St01HoverQuad_init, &stage->base,
                                   *(VECTOR *)(place + offsetof(St01RoundPlaces, hover)));
            if (entity != NULL) {
                Fight_addStageEntity(&stage->base, entity);
            }
        }
    }
    {
        u8 *place = (u8 *)&places;

        for (i = 1; i >= 0; i--, place += sizeof(VECTOR)) {
            entity = NEW_ENTITY_OF(St01RisingQuads, St01RisingQuads_init, &stage->base,
                                   *(VECTOR *)(place + offsetof(St01RoundPlaces, rising)));
            if (entity != NULL) {
                Fight_addStageEntity(&stage->base, entity);
            }
        }
    }
    for (i = 0; i < 2; i++) {
        entity = NEW_ENTITY_OF(St01FootQuads, St01FootQuads_init, stage, i);
        if (entity != NULL) {
            Fight_addStageEntity(&stage->base, entity);
        }
    }
    for (i = 0; i < 2; i++) {
        entity = NEW_ENTITY_OF(St01FlappingQuads, St01FlappingQuads_init, &stage->base, i);
        if (entity != NULL) {
            Fight_addStageEntity(&stage->base, entity);
        }
    }
    entity = NEW_ENTITY_OF(St01CharacterPicture, St01CharacterPicture_init, &stage->base);
    if (entity != NULL) {
        Fight_addStageEntity(&stage->base, entity);
    }
    st01_clearState(stage);
    st01_saveFighterPositions(stage);
    if (stage->roundCount == 0) {
        st01_hideFallingObjectNode(stage);
        st01_moveGroupNode(stage);
        stage->sound = soundControlPlaySound(&SOUND_CONTROL, ST01_SOUND_START, 0);
    }
    func_800D512C(stage);
    st01_stopFallEvent(stage);
    st01_readAnimatedCluts(stage);
    st01_readClut(stage);
    func_800D4BFC(stage);
    st01_spawnFlyers(stage);
    createItemSpawner(&stage->base, ST01_ITEM_SPAWN_POINTS, 3);
    stage->roundCount++;
}

/* The stage's override of Fight_tick: the base tick and st01_keepFightersInside, then saves the positions of the
 * fighters of sides 0 and 1. */
void StageNature_tick(StageNature *stage) {
    Fight_tick(&stage->base);
    st01_keepFightersInside(stage);
    Fighter_getPosition(Fight_getFighter(&stage->base, 0), (Vec3 *)&stage->fighterPositions[0]);
    Fighter_getPosition(Fight_getFighter(&stage->base, 1), (Vec3 *)&stage->fighterPositions[1]);
}

#if VERSION_US
/* The stage's override of Fight_isFallen: whether position is more than 0x200 below the arena's bottom (y grows
 * downwards). */
s32 StageNature_isFallen(StageNature *stage, Vec3 *position) {
    return stage->base.boundBottom + 0x200 < position->vy;
}

/* The camera's eye of Fight, which Fight_updateCamera computes (as in st05). */
#define BASE_EYE(stage) ((stage)->base.eye)

/* The stage's override of Fight_updateCamera: the base update, then keeps the eye at y 0 or above it (lower y),
 * copying it into the LookAt when it moves it. The match depends on the eye read into locals before the copy, as in
 * StageVolcano_updateCamera (st05). */
void StageNature_updateCamera(StageNature *stage) {
    LookAt *lookAt;
    s32 x;
    s32 y;
    s32 z;

    Fight_updateCamera(&stage->base);
    if (BASE_EYE(stage).vy > 0) {
        BASE_EYE(stage).vy = 0;
        lookAt = Fight_getLookAt(&stage->base);
        lookAt->dirty = 1;
        x = BASE_EYE(stage).vx;
        y = BASE_EYE(stage).vy;
        z = BASE_EYE(stage).vz;
        lookAt->eye.vx = x;
        lookAt->eye.vy = y;
        lookAt->eye.vz = z;
    }
}
#endif

/* The stage's override of Fight_tickScenery: the base step, then, unless the continue prompt is shown or
 * Fight_isPlayHeld holds before the round is over, runs the stage's parts, plays ST01_SOUND_AMBIENT every 256 frames
 * and counts the frame. */
void StageNature_tickScenery(StageNature *stage) {
    Fight_tickScenery(&stage->base);
    if (Fight_isContinueShown(&stage->base)) {
        stage->continueShown = 1;
        return;
    }
    stage->continueShown = 0;
    if (Fight_isPlayHeld(&stage->base) && !Fight_isRoundOver(&stage->base)) {
        return;
    }
    st01_tickSway(stage);
    st01_spawnFallingObject(stage);
    st01_spawnStepPuffs(stage);
    st01_scrollTexture(stage);
    func_800D5274(stage);
    st01_tickFallEvent(stage);
    func_800D5A50(stage);
    func_800D5534(stage);
    st01_cycleClut(stage);
    func_800D4C54(stage);
    if ((u8)stage->frames == 0) {
        soundControlPlaySound(&SOUND_CONTROL, ST01_SOUND_AMBIENT, 0);
    }
    stage->frames++;
}

/* value brought within low..high */
static inline s32 clampBetween(s32 value, s32 low, s32 high) {
    value = value < high ? value : high;
    return value < low ? low : value;
}

/* Keeps both fighters inside the arena, by twice the character's height: no lower than -0xC00, x within 0xEC0 on
 * either side. */
void st01_keepFightersInside(StageNature *stage) {
    s32 side;

    for (side = 0; side < 2; side++) {
        s32 size = FIGHTER_PARAMS[Fighter_getCharacter(Fight_getFighter(&stage->base, side))].height * 2;
        Vec3 position;

        Fighter_getPosition(Fight_getFighter(&stage->base, side), &position);
        if (position.vy - size < -0xC00) {
            position.vy = size - 0xC00;
            Fighter_setPosition(Fight_getFighter(&stage->base, side), &position);
        }
        if (position.vx < size - 0xEC0 || 0xEC0 - size < position.vx) {
            position.vx = clampBetween(position.vx, size - 0xEC0, 0xEC0 - size);
        }
        Fighter_setPosition(Fight_getFighter(&stage->base, side), &position);
    }
}

void st01_drawGroup(StageNature *stage);

/* The stage's override of Fight_drawWorld: st01_drawGroup first, then links the stage's
 * own ordering table after the camera's first-drawn slot. */
void StageNature_drawWorld(StageNature *stage) {
    Camera *camera;

    st01_drawGroup(stage);
    camera = Fight_getCamera(&stage->base);
    Fight_drawWorld(stage);
    orderingTableLinkAfter(&stage->camera.ot, camera->ot.firstDrawn);
}

/* Clears the sway (st01_tickSway); called by StageNature_init. */
void st01_clearState(StageNature *stage) {
    stage->swayTargetX = 0;
    stage->swayTargetY = 0;
    stage->swayX = 0;
    stage->swayY = 0;
    stage->swayState = 0;
    stage->swayFrames = 0;
}

/* The size of value, as a halfword. */
static inline s16 st01_abs16(s16 value) {
    return abs(value);
}

/* Steps the stage's sway: after 0x80 frames it picks a random target, eases the sway an eighth of the way to the
 * target less 7 each frame for 0x100 frames, then eases it back by an eighth a frame until both are within 8 of 0 and
 * starts again. The match depends on the ease written target - (sway + 7) (fold turns it into the game's
 * (target - 7) - sway) and on the halfword abs (the game narrows the builtin's result again). */
void st01_tickSway(StageNature *stage) {
    switch (stage->swayState) {
    case 0:
        if (++stage->swayFrames < 0x80) {
            break;
        }
        stage->swayState++;
    case 1:
        stage->swayTargetX = ((Fight_random(&stage->base) & 0x3F) - 0x1F) * 2;
        stage->swayTargetY = (Fight_random(&stage->base) & 0x3F) - 0x1F;
        stage->swayFrames = 0;
        stage->swayState++;
    case 2:
        stage->swayFrames++;
        stage->swayX += (stage->swayTargetX - (stage->swayX + 7)) >> 3;
        stage->swayY += (stage->swayTargetY - (stage->swayY + 7)) >> 3;
        if (stage->swayFrames < 0x100) {
            break;
        }
        stage->swayState++;
    case 3:
        stage->swayX -= stage->swayX >> 3;
        stage->swayY -= stage->swayY >> 3;
        if (st01_abs16(stage->swayX) < 9 && st01_abs16(stage->swayY) < 9) {
            stage->swayTargetX = 0;
            stage->swayTargetY = 0;
            stage->swayX = 0;
            stage->swayY = 0;
            stage->swayFrames = 0;
            stage->swayState = 0;
        }
    }
}

/* A sprite of the scenery that flies (St01Flyer_init, virtual table ST01_FLYER_VTABLE, 0x3C bytes), sixteen of
 * which st01_spawnFlyers spreads over the stage: each waits, rises on a sine path about baseY in its direction, and
 * flies off when a fighter comes within 0x100 (St01Flyer_tick steps state 0 to 3). */
typedef struct St01Flyer {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *owner;
    /* 0x1C */ Vec3 position;
    /* 0x28 */ u8 unk28[0x2C - 0x28];
    /* 0x2C */ s16 baseY;     /* the start's vy, which the sine path is about */
    /* 0x2E */ s16 direction; /* 1 or -1 at random; turned around by the tick */
    /* 0x30 */ u16 state;
    /* 0x32 */ u16 frame;     /* the sprite's frame, from timer */
    /* 0x34 */ u16 timer;     /* random at the start */
    /* 0x36 */ s16 speed;     /* + direction a frame while flying off */
    /* 0x38 */ u8 unk38[0x3C - 0x38];
} St01Flyer;

St01Flyer *St01Flyer_init(St01Flyer *object, Fight *owner, Vec3 *start);

/* Adds 16 St01Flyers to the stage: eight with a random positive x and y -0x7D0, eight
 * with a random negative x and y -0x800. The match depends on each side's vy being a local set before the random
 * call: its constant then lives across the call and loop hoists it into a saved register, as in the game (a
 * plain `vec.vy = -0x7D0` after vx sets it next to its store and keeps it in the loop). */
void st01_spawnFlyers(StageNature *stage) {
    Vec3 vec;
    Entity *entity;
    s32 i;

    for (i = 0; i < 16; i++) {
        if (i < 8) {
            s32 vy = -0x7D0;

            vec.vx = ((Fight_random(&stage->base) & 0x1F) << 4) + 0x800;
            vec.vy = vy;
        } else {
            s32 vy = -0x800;

            vec.vx = -(((Fight_random(&stage->base) & 0x1F) << 4) + 0x800);
            vec.vy = vy;
        }
        vec.vz = 0;
        entity = NEW_ENTITY_OF(St01Flyer, St01Flyer_init, &stage->base, &vec);
        if (entity != NULL) {
            Fight_addStageEntity(&stage->base, entity);
        }
    }
}

/* Resets the three words at 0xF70 to -0xC49, -0xBF1 and -0xB51 and clears the halfword at 0xF60. The values are an
 * auto array initializer (its constant pool is D_800D3A30), copied by the loop. */
void func_800D4BFC(StageNature *stage) {
    s32 values[3] = { -0xC49, -0xBF1, -0xB51 };
    s32 i;

    for (i = 0; i < 3; i++) {
        stage->unkF70[i] = values[i];
    }
    stage->unkF60 = 0;
}

/* Keep the scene and height reads in order, and the source pointer live through the second node lookup. */
#define st01_keepHeight(height, scene) __asm__("" : "+g"(height) : "r"(scene))
#define st01_keepSource(node, height, src) __asm__("" : "+r"(node) : "r"(height), "r"(src))

/* Each of the three nodes tracks the battle camera in y. The match depends on the two barriers after the copy. */
void func_800D4C54(StageNature *stage) {
    MATRIX matrix;
    s32 *heights = stage->unkF64;
    s32 i;

    for (i = 0; i < 3; i++) {
        s32 eyeZ;
        s32 eyeY;
        s32 node;
        MATRIX *src;
        MeshScene *scene;
        s32 height;
        s32 destNode;

        eyeZ = ABS(stage->base.eye.vz);
        heights[i] = stage->unkF70[i] - ((0x1600 - eyeZ) >> 5);
        eyeY = ABS(stage->base.eye.vy);
        node = ST01_HEIGHT_NODES[i];
        heights[i] -= eyeY >> 2;
        src = meshSceneGetLocalMatrix(stage->scene, node);
        copy32BytesLocal(&matrix, src);
        scene = stage->scene;
        height = heights[i];
        st01_keepHeight(height, scene);
        destNode = ST01_HEIGHT_NODES[i];
        matrix.t[1] = height;
        st01_keepSource(destNode, height, src);
        meshSceneSetLocalMatrix(scene, &matrix, destNode);
    }
    stage->unkF60 = 1;
}

#undef st01_keepSource
#undef st01_keepHeight

/* Reads the 16-colour CLUT at (0x310, 0xFE) back from VRAM twice, into 0xF20 and 0xF40. */
void st01_readClut(StageNature *stage) {
    stage->clutRect.x = 0x310;
    stage->clutRect.y = 0xFE;
    stage->clutRect.w = 16;
    stage->clutRect.h = 1;
    StoreImage(&stage->clutRect, (u_long *)stage->clut);
    StoreImage(&stage->clutRect, (u_long *)stage->clutCopy);
}

/* Cycles entries 8 to 13 of the CLUT, two steps a frame, from the copy, and loads it back to VRAM. */
void st01_cycleClut(StageNature *stage) {
    s32 i;

    for (i = 0; i < 6; i++) {
        stage->clut[8 + i] = stage->clutCopy[(i + stage->frames * 2) % 6 + 8];
    }
    LoadImage(&stage->clutRect, (u_long *)stage->clut);
}

/* Saves the positions of the characters of sides 0 and 1 as their last positions. */
void st01_saveFighterPositions(StageNature *stage) {
    Fighter_getPosition(Fight_getFighter(&stage->base, 0), (Vec3 *)&stage->lastPositions[0]);
    Fighter_getPosition(Fight_getFighter(&stage->base, 1), (Vec3 *)&stage->lastPositions[1]);
}

/* A puff at a walking fighter's feet (St01StepPuff_init, virtual table ST01_STEP_PUFF_VTABLE, 0x54 bytes): a quad
 * near a position that rises by speed until it reaches peak, then spreads and fades (St01StepPuff_tick). */
typedef struct St01StepPuff {
    /* 0x00 */ Entity entity;
    /* 0x18 */ SVECTOR position;
    /* 0x20 */ s16 peak;      /* the rise at which it spreads: 0x100 - ST01_STEP_PUFF_LOW_PEAKS[character] * 0x80 */
    /* 0x22 */ u16 frames;
    /* 0x24 */ u16 state;
    /* 0x26 */ u8 brightness; /* 0x80, quartered each frame while it spreads */
    /* 0x28 */ u16 speed;     /* 0x3F..0x42 */
    /* 0x2A */ s16 rise;      /* how far the top corners are from center */
    /* 0x2C */ SVECTOR center; /* a random point within 0x80 in x and z */
    /* 0x34 */ SVECTOR corners[4];
} St01StepPuff; /* size 0x54 */
St01StepPuff *St01StepPuff_init(St01StepPuff *object, Fight *stage, VECTOR position, s32 side);

/* For each side whose character is near the floor (y within 0x7F) and has moved since the last tick, a St01StepPuff
 * at its feet every 4 frames, or at once when its height changed; then saves the position. The match depends on
 * g++: the by-value position is copied into a temporary after the allocation (the file header says how). */
void st01_spawnStepPuffs(StageNature *stage) {
    s32 side;

    for (side = 0; side < 2; side++) {
        if (stage->fighterPositions[side].vy >= -0x7F && stage->fighterPositions[side].vy <= 0x7F) {
            if (stage->fighterPositions[side].vx == stage->lastPositions[side].vx &&
                stage->fighterPositions[side].vy == stage->lastPositions[side].vy) {
                continue;
            }
            if ((stage->frames & 3) == 0 || stage->fighterPositions[side].vy != stage->lastPositions[side].vy) {
                Entity *entity =
                    NEW_ENTITY_OF(St01StepPuff, St01StepPuff_init, &stage->base, stage->fighterPositions[side], side);

                if (entity != NULL) {
                    Fight_addStageEntity(&stage->base, entity);
                }
            }
        }
        /* the match depends on the copy as a Vec3 (three words) */
        *(Vec3 *)&stage->lastPositions[side] = *(Vec3 *)&stage->fighterPositions[side];
    }
}

/* The node of the stage's scene whose mesh st01_moveGroupNode moves into the stage's group: the only code
 * difference of this function between the releases (the scene data behind it was not checked). */
#if VERSION_JP
#define ST01_GROUP_NODE 17
#else
#define ST01_GROUP_NODE 16
#endif

/* Copies the 8 by 64 pixels at (0x338, 0x80) in VRAM to (0x2E0, 0) and to (0x2E0, 0x40), then moves the mesh of
 * node ST01_GROUP_NODE of the stage's scene into the stage's group at 0xD88. */
void st01_moveGroupNode(StageNature *stage) {
    RECT rect;
    Mesh *mesh;

    rect.x = 0x338;
    rect.y = 0x80;
    rect.w = 8;
    rect.h = 64;
    MoveImage(&rect, 0x2E0, 0);
    rect.x = 0x338;
    rect.y = 0x80;
    rect.w = 8;
    rect.h = 64;
    MoveImage(&rect, 0x2E0, 0x40);
    mesh = stage->scene->meshes[ST01_GROUP_NODE];
    listRemove(&mesh->object.link);
    groupAddChild(&stage->group, &mesh->object);
}

/* Copies the 8 by 64 pixels at (0x2E0, (63 - frames) % 64) in VRAM to (0x338, 0x80) each tick: a texture that
 * scrolls one line per tick (st04_scrollTexture's, every tick). The match depends on the s32 copy of frames:
 * read in place, the front end narrows the halfword result to an lhu. */
void st01_scrollTexture(StageNature *stage) {
    s32 count = stage->frames;
    RECT rect;

    rect.x = 0x2E0;
    rect.y = (0x3F - count) & 0x3F;
    rect.w = 8;
    rect.h = 64;
    MoveImage(&rect, 0x338, 0x80);
}

/* The expression is evaluated twice. Even the sign test on a masked value consumes one
 * random number, so initializing each of the four meshes takes four calls. The match depends
 * on the signed cast and the negative case first. */
#define st01_abs(x) ((x) < 0 ? -(x) : (x))
#define st01_blinkRoll(stage) st01_abs((s32)(Fight_random(&(stage)->base) & 0x1F))

/* Copy the same picture to both halves of the scrolling texture and set up the four blinking meshes. */
void func_800D512C(StageNature *stage) {
    RECT rect;
    s32 i;

    rect.x = 0x318;
    rect.y = 0x20;
    rect.w = 0x10;
    rect.h = 0x40;
    MoveImage(&rect, 0x2E0, 0x80);
    rect.x = 0x318;
    rect.y = 0x20;
    rect.w = 0x10;
    rect.h = 0x40;
    MoveImage(&rect, 0x2E0, 0xC0);
    for (i = 0; i < 4; i++) {
        stage->blinkShown[i] = 1;
        stage->unkDF2[i] = 1;
        stage->blinkFrames[i] = st01_blinkRoll(stage);
        stage->blinkStates[i] = 0;
        stage->blinkWaits[i] = (st01_blinkRoll(stage) + 4) << 4;
        stage->blinkMeshes[i] = stage->scene->meshes[ST01_BLINK_NODES[i]];
    }
    stage->unkE12 = 0;
    stage->unkDE8 = 0;
}

/* Scrolls the 16 by 64 picture through the two copies above. Each mesh waits for its own count,
 * blinks for ten ticks and rejoins the group before waiting again. The match depends on taking
 * references to the three fields used across states, and indexing the wait directly. */
void func_800D5274(StageNature *stage) {
    RECT rect;
    s32 i;
    s16 limit;

    rect.x = 0x2E0;
    rect.y = ((~(stage->frames >> 1)) & 0x3F) + 0x80;
    rect.w = 0x10;
    rect.h = 0x40;
    MoveImage(&rect, 0x318, 0x20);

    for (i = 0; i < 4; i++) {
        s16 &state = stage->blinkStates[i];
        s16 &frames = stage->blinkFrames[i];
        s16 &shown = stage->blinkShown[i];

        switch (state) {
        case 0:
            frames++;
            if (stage->unkE12 != 0) {
                limit = stage->blinkWaits[i] >> 3;
            } else {
                limit = stage->blinkWaits[i];
            }
            if (frames < limit) {
                break;
            }
            frames = 0;
            state++;
            /* fall through */
        case 1:
            if (shown == 0) {
                groupAddChild(&stage->scene->group, &stage->blinkMeshes[i]->object);
                shown = 1;
            } else {
                listRemove(&stage->blinkMeshes[i]->object.link);
                shown = 0;
            }
            stage->unkDF2[i] = shown;
            frames++;
            if (frames < 10) {
                break;
            }
            state++;
            /* fall through */
        case 2:
            if (shown == 0) {
                groupAddChild(&stage->scene->group, &stage->blinkMeshes[i]->object);
                shown = 1;
            }
            frames = 0;
            stage->blinkWaits[i] = (st01_blinkRoll(stage) + 4) << 4;
            state++;
            /* fall through */
        case 3:
            state = 0;
            break;
        }
    }
}

#undef st01_blinkRoll
#undef st01_abs

/* Draws the stage's group through its own camera, set to the battle's view. */
void st01_drawGroup(StageNature *stage) {
    Camera *camera = &stage->camera;
    MATRIX view;

    cameraClearOt(camera);
    lookAtGetView(Fight_getLookAt(&stage->base), &view);
    cameraSetView(camera, &view);
    sceneObjectDrawInView(&stage->group.object, camera);
    groupInvalidate(&stage->group);
}

/* A gray particle that starts at a random place and falls (St01Debris_init) or starts around a position
 * (St01Debris_initAt); virtual table ST01_DEBRIS_VTABLE, made by st01_tickFallEvent and func_800D5534. */
typedef struct St01Debris {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *stage; /* a StageNature: its sway moves the anchor */
    /* 0x1C */ s16 swingShift; /* 4: the swing is the sine shifted by it; spinning, it grows as the particle falls */
    /* 0x1E */ u16 spinning;   /* a random bit: the swing narrows and the fall speeds up */
    /* 0x20 */ u32 color;      /* grey, brown once it lands */
    /* 0x24 */ u16 state;      /* St01Debris_tick: 0 falls, 1 settles back, 2 sinks; then deleted */
    /* 0x26 */ s16 swing;      /* x off the anchor, from the sine of angle */
    /* 0x28 */ u16 angle;      /* random, one step a frame */
    /* 0x2A */ u8 unk2A[0x2C - 0x2A];
    /* 0x2C */ Vec3 anchor;    /* follows the stage's sway */
    /* 0x38 */ u8 unk38[0x3C - 0x38];
    /* 0x3C */ Vec3 position;  /* where it is drawn: the anchor's x plus the swing, its own y and z */
    /* 0x48 */ s32 fallSpeed;  /* random, 6 to 13 */
} St01Debris;

St01Debris *St01Debris_init(St01Debris *debris, Fight *stage);
St01Debris *St01Debris_initAt(St01Debris *debris, Fight *stage, VECTOR pos);

/* Every 8 frames, when a fighter has fallen more than 0x8FB below the arena, leaves an St01Debris where it was.
 * The match depends on the byte pointer position, kept in a saved register from stage (the game's s1) while the
 * fall test reads the array by index, and on side set before it. */
void func_800D5534(StageNature *stage) {
    s32 side;
    u8 *position;

    side = 0;
    position = (u8 *)stage;
    for (; side < 2; side++, position += 16) {
        if (stage->fighterPositions[side].vy < -0x8FB && (stage->frames & 7) == 0) {
            Entity *entity =
                NEW_ENTITY_OF(St01Debris, St01Debris_initAt, &stage->base, *(VECTOR *)(position + 0xF94));

            if (entity != NULL) {
                Fight_addStageEntity(&stage->base, entity);
            }
        }
    }
}

/* Ends the fall event: clears its state and timer and stops its sound, if any. */
void st01_stopFallEvent(StageNature *stage) {
    u32 sound = stage->fallSound;

    stage->fallState = 0;
    stage->fallTimer = 0;
    if (sound != 0) {
        stopSound(sound);
        stage->fallSound = 0;
    }
}

/* An object that falls on the arena (St01FallingObject_init, virtual table ST01_FALLING_OBJECT_VTABLE): a mesh of
 * the stage's scene with a StageHit and a CollisionSphere. */
typedef struct St01FallingObject {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageNature *stage; /* counts them at 0xF7C */
    /* 0x1C */ MeshScene *scene;
    /* 0x20 */ Mesh *mesh; /* node 9 of the scene */
    /* 0x24 */ StageHit hit; /* damage 0x830002D8 */
    /* 0x38 */ u8 unk38[0x3C - 0x38];
    /* 0x3C */ CollisionSphere sphere;
    /* 0x84 */ s32 frames; /* counts every tick (St01FallingObject_tick) */
    /* 0x88 */ u8 unk88[0x8C - 0x88];
    /* 0x8C */ s16 pushes; /* how many times a fighter pushed it, up to 6 (St01FallingObject_touchFighter) */
    /* 0x8E */ s16 unk8E; /* cleared at construction */
    /* 0x90 */ s32 scale;      /* the model matrix's diagonal (func_800D607C): grows by scaleSpeed, up to
                                 * 0xFFF - kind * 0x400 (func_800D652C) */
    /* 0x94 */ s32 scaleSpeed; /* 0x100 - kind * 0x40 at first, then 0xFF */
    /* 0x98 */ u16 pushSpeed;  /* the pushing fighter's facing * 0xAA (St01FallingObject_touchFighter), slowing by
                                 * 1/32 a step */
    /* 0x9A */ u8 unk9A[0x9C - 0x9A];
    /* 0x9C */ Vec3 force; /* cleared after each step (St01FallingObject_fall); func_800D652C adds vx to the x
                            * each step and rolls the object by vz */
    /* 0xA8 */ s32 forcePad;
    /* 0xAC */ Vec3 velocity;
    /* 0xB8 */ s32 velocityPad;
    /* 0xBC */ u8 unkBC[0xC0 - 0xBC];
    /* 0xC0 */ s32 angleZ;     /* rolls by pushSpeed * 4 while pushed */
    /* 0xC4 */ s16 pushMargin; /* 0x200 once pushed: how much farther in x the object may go */
    /* 0xC6 */ s16 state;
    /* 0xC8 */ Vec3 position;
    /* 0xD4 */ u8 unkD4[0xD8 - 0xD4];
    /* 0xD8 */ s32 angleX; /* rolls towards the front (func_800D652C), 0x100 at first */
    /* 0xDC */ u8 unkDC[0xE8 - 0xDC];
    /* 0xE8 */ u16 kind; /* 0..2: indexes ST01_FLOOR_OFFSETS, and picks what a touch does
                          * (St01FallingObject_touchFighter) */
    /* 0xEA */ s16 touched[2]; /* per side: set when the object touches that fighter (St01FallingObject_touchFighter) */
    /* 0xEE */ s16 pushDirection; /* the facing of the fighter that pushed it (St01FallingObject_touchFighter); 0
                                   * again once it reaches the edge */
    /* 0xF0 */ s16 holdFrames[2]; /* per side: 90 after the object hits that fighter (St01FallingObject_touchFighter) */
    /* 0xF4 */
} St01FallingObject;

St01FallingObject *St01FallingObject_init(St01FallingObject *object, StageNature *stage, MeshScene *scene, Vec3 *vec);

/* A new St01FallingObject for the stage, in its scene (st01_tickFallEvent and st01_spawnFallingObject). The match
 * depends on vec going through this helper's parameter: its address is taken into a register before the allocation. */
static inline Entity *newFallingObject(StageNature *stage, Vec3 *vec) {
    return NEW_ENTITY_OF(St01FallingObject, St01FallingObject_init, stage, stage->scene, vec);
}

/* The fall event, one state at a time: after 0x400 frames, 20 St01Debris and ST01_SOUND_FALL; once no
 * St01FallingObject is alive, one more St01Debris every 8 frames and an St01FallingObject every 0x40 frames from
 * frame 0x5B, while 0x32C sways; it ends at frame 0x11B or when the round is over. */
void st01_tickFallEvent(StageNature *stage) {
    s32 i;
    s32 frame;

    switch (stage->fallState) {
    case 0:
        if (++stage->fallTimer < 0x400) {
            break;
        }
        for (i = 0; i < 20; i++) {
            Entity *entity = NEW_ENTITY_OF(St01Debris, St01Debris_init, &stage->base);
            if (entity != NULL) {
                Fight_addStageEntity(&stage->base, entity);
            }
        }
        stage->fallTimer = 0;
        stage->fallState++;
        if (stage->unkE12 == 0) {
            stage->unkE12 = 1;
        }
        if (stage->fallSound == 0) {
            stage->fallSound = soundControlPlaySound(&SOUND_CONTROL, ST01_SOUND_FALL, 0);
        }
        /* fall through */
    case 1:
        if (stage->fallingCount != 0) {
            break;
        }
        stage->fallState++;
        /* fall through */
    case 2:
        if ((stage->fallTimer & 7) == 0) {
            Entity *entity = NEW_ENTITY_OF(St01Debris, St01Debris_init, &stage->base);
            if (entity != NULL) {
                Fight_addStageEntity(&stage->base, entity);
            }
        }
        if ((stage->fallTimer & 0x3F) == 0 && stage->fallTimer >= 0x5B) {
            Vec3 vec;
            Entity *entity;

            vec.vx = 0;
            vec.vy = 0;
            vec.vz = 0x2000;
            entity = newFallingObject(stage, &vec);
            if (entity != NULL) {
                Fight_addStageEntity(&stage->base, entity);
            }
        }
        frame = ++stage->fallTimer;
        stage->base.target.vx += COS_SIN_TABLE[(frame << 10) & 0xFFF].sin >> 9;
        if (frame >= 0x11B || Fight_isRoundOver(&stage->base) != 0) {
            u32 sound;

            if (stage->unkE12 != 0) {
                stage->unkE12 = 0;
            }
            sound = stage->fallSound;

            stage->fallTimer = 0;
            stage->fallState = 0;
            if (sound != 0) {
                stopSound(sound);
                stage->fallSound = 0;
            }
        }
        break;
    }
}

/* Every 0x200 frames, when no St01FallingObject is alive and no fall event runs, adds a new one to the stage.
 * The two halfword tests are one word load: gcc merges tests of adjacent fields. */
void st01_spawnFallingObject(StageNature *stage) {
    Entity *entity;

    if (((stage->frames + 0x80) & 0x1FF) == 0 && stage->fallingCount == 0 && stage->fallState == 0
        && Fight_isRoundOver(&stage->base) == 0) {
        Vec3 vec;

        vec.vx = 0;
        vec.vy = 0;
        vec.vz = 0x2000;
        entity = newFallingObject(stage, &vec);
        if (entity != NULL) {
            Fight_addStageEntity(&stage->base, entity);
        }
    }
}

/* Takes the mesh of node 9 out of the stage's scene's group and hides that node. */
void st01_hideFallingObjectNode(StageNature *stage) {
    listRemove(&stage->scene->meshes[9]->object.link);
    meshSceneHideNode(stage->scene, 9);
}

/* Reads the two CLUTs at (0x300, 0xF3) and the five at (0x300, 0xE5) back from VRAM, for func_800D5A50 to
 * animate. */
void st01_readAnimatedCluts(StageNature *stage) {
    stage->clutRectA.x = 0x300;
    stage->clutRectA.y = 0xF3;
    stage->clutRectA.w = 16;
    stage->clutRectA.h = 2;
    StoreImage(&stage->clutRectA, (u_long *)stage->clutsA);
    stage->clutRectB.x = 0x300;
    stage->clutRectB.y = 0xE5;
    stage->clutRectB.w = 16;
    stage->clutRectB.h = 5;
    StoreImage(&stage->clutRectB, (u_long *)stage->clutsB);
}

/* a colour from its red, green and blue levels (five bits each) */
static inline s32 st01_clutColor(s32 r, s32 g, s32 b) {
    return r | (g << 5) | (b << 10);
}

/* Animates the two CLUTs of clutRectA and the five of clutRectB from the sine of the stage's frames: the entries
 * pick colours between blue and red, one group at 0x10 and one at 0x17. */
void func_800D5A50(StageNature *stage) {
    u8 level;
    u32 color;

    level = (COS_SIN_TABLE[(stage->frames << 6) & 0xFFF].sin >> 9) + 0x10;
    color = st01_clutColor(level, level >> 2, level >> 1);
    stage->clutsA[1][0] = color;
    stage->clutsA[0][13] = color;
    stage->clutsA[1][1] = st01_clutColor(level >> 2, level, level >> 1);
    LoadImage(&stage->clutRectA, (u_long *)stage->clutsA);
    level = (COS_SIN_TABLE[(stage->frames << 6) & 0xFFF].sin >> 9) + 0x17;
    stage->clutsB[3][15] = color;
    stage->clutsB[3][1] = color;
    stage->clutsB[2][7] = color;
    stage->clutsB[1][3] = color;
    stage->clutsB[0][15] = color;
    stage->clutsB[0][7] = color;
    stage->clutsB[0][9] = st01_clutColor(level, level, level >> 1);
    stage->clutsB[0][8] = st01_clutColor(level, level >> 1, (level >> 1) >> 2);
    {
        s32 r = level >> 2;
        s32 g = level << 5;
        s32 b = level << 10;
        s32 c = r | g | b;
        stage->clutsB[1][15] = c;
        stage->clutsB[3][12] = c;
        stage->clutsB[4][13] = c;
    }
    LoadImage(&stage->clutRectB, (u_long *)stage->clutsB);
}

/* Constructs a StageHit with its damage. */
StageHit *StageHit_init(StageHit *hit, s32 damage) {
    hit->vtable = STAGE_HIT_VTABLE;
    hit->damage = damage;
    return hit;
}

/* StageHit's slot 0x08: this stage's hit adds nothing into the sphere it touches. */
void StageHit_apply(StageHit *hit, CollisionSphere *sphere) {
}

extern const EntityVtableData ST01_FALLING_OBJECT_VTABLE;

void func_800D5E84(St01FallingObject *object);

/* Constructs a falling object of the stage at position: a copy of the scene's mesh node 9 added to the scene, a
 * StageHit with a CollisionSphere of radius 0x280 added to the fight's shapes; the stage counts one more. */
St01FallingObject *St01FallingObject_init(St01FallingObject *fallingObject, StageNature *stage, MeshScene *scene,
                                          Vec3 *position) {
    entityInit(&fallingObject->entity, ENTITY_KIND_STAGE_OBJECT);
    fallingObject->entity.vtable = &ST01_FALLING_OBJECT_VTABLE.entries;
    StageHit_init(&fallingObject->hit, 0x830002D8);
    CollisionSphere_init(&fallingObject->sphere, position, 0x280, &fallingObject->hit);
    fallingObject->scene = scene;
    fallingObject->stage = stage;
    stage->fallingCount++;
    fallingObject->mesh = meshInit((Mesh *)operatorNew(sizeof(Mesh)), meshSceneRelocateNodeTmd(fallingObject->scene, 9), 0);
    groupAddChild(&fallingObject->scene->group, &fallingObject->mesh->object);
    fallingObject->frames = 0;
    fallingObject->unk8E = 0;
    func_800D5E84(fallingObject);
    Fight_addStageShape(&fallingObject->stage->base, &fallingObject->sphere.link);
    transformSetParentKeepLocalInline(&fallingObject->mesh->object.transform, NULL);
    return fallingObject;
}


/* Deletes a scene object through its virtual destructor (engine scene_graph.c's inline). */
static inline void sceneObjectDelete(SceneObject *object) {
    if (object != NULL) {
        object->vtable->destroy.func((u8 *)object + object->vtable->destroy.delta, DESTROY_DELETE);
    }
}

/* St01FallingObject's destructor: one entity fewer for the stage, the mesh out of the scene and deleted, then its
 * member's and its base's destructors, inlined, and entityDestroy. */
void St01FallingObject_destroy(St01FallingObject *fallingObject, s32 flags) {
    ListNode *link;

    fallingObject->entity.vtable = &ST01_FALLING_OBJECT_VTABLE.entries;
    fallingObject->stage->fallingCount--;
    listRemove(&fallingObject->mesh->object.link);
    sceneObjectDelete(&fallingObject->mesh->object);
    fallingObject->sphere.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&fallingObject->sphere.link) written out: the match depends on this access order, as in st04's
     * func_800D8618 */
    link = &fallingObject->sphere.link;
    fallingObject->sphere.link.next->prev = fallingObject->sphere.link.prev;
    link->prev->next = fallingObject->sphere.link.next;
    fallingObject->sphere.link.next = link;
    fallingObject->sphere.link.prev = link;
    fallingObject->hit.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&fallingObject->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(fallingObject);
    }
}

void func_800D607C(St01FallingObject *object);
void func_800D67F8(St01FallingObject *object);
MATRIX *St01FallingObject_getLocalMatrix(St01FallingObject *fallingObject);
s32 St01FallingObject_getFloorY(St01FallingObject *object, s32 z);
void St01FallingObject_fall(St01FallingObject *object);
void func_800D6CA0(St01FallingObject *object, MATRIX *local);

/* St01FallingObject's tick: its two steps, then each fighter it hit is held while its hold frames count down. */
void St01FallingObject_tick(St01FallingObject *object) {
    s32 side;

    func_800D607C(object);
    func_800D67F8(object);
    for (side = 0; side < 2; side++) {
        if (object->touched[side] != 0 && object->holdFrames[side] != 0) {
            Fighter *fighter = Fight_getFighter(&object->stage->base, side);
            Vec3 position;

            Fighter_getPosition(fighter, &position);
            if (position.vz != 0) {
                Fighter_hold(fighter, 1);
            }
            object->holdFrames[side]--;
        }
    }
    object->frames++;
}

void func_800D5E84(St01FallingObject *object) {
    MatrixWords m;
    Vec3 *position = &object->position;
    u16 scale;
    s32 random;
    s32 vx;
    s32 vy;
    s32 vz;

    if (object->stage->fallState == 0) {
        object->kind = (Fight_random(&object->stage->base) & 1) + 1;
    } else {
        object->kind = 0;
    }
    object->pushes = 0;
    object->touched[1] = 0;
    object->touched[0] = 0;
    object->state = 0;
    object->force.vx = 0;
    object->force.vy = 0;
    object->force.vz = 0;
    object->forcePad = 0;
    object->velocity.vx = 0;
    object->velocity.vy = 0;
    object->velocity.vz = 0;
    object->velocityPad = 0;
    *(s32 *)&object->unkBC[0] = 0;
    object->angleZ = 0;
    object->pushMargin = 0;
    object->angleX = 0;
    *(s32 *)&object->unkDC[0] = 0;
    *(s32 *)&object->unkDC[4] = 0;
    *(s32 *)&object->unkDC[8] = 0;
    object->scale = 0;
    object->scaleSpeed = 0x100 - object->kind * 0x40;
    if (Fight_random(&object->stage->base) & 1) {
        object->force.vx = (Fight_random(&object->stage->base) & 7) * 2;
    } else {
        object->force.vx = -((Fight_random(&object->stage->base) & 7) * 2);
    }
    object->force.vz = object->kind + 6;
    random = Fight_random(&object->stage->base);
    position->vx = (random % 256) * 4;
    position->vy = -0x8D8;
    position->vz = 0x1000;
    position[1].vx = 0x1000;
    object->angleX = 0x100;
    object->pushDirection = 0;
    object->holdFrames[1] = 0;
    object->holdFrames[0] = 0;
    copy32BytesLocal(&m.m, St01FallingObject_getLocalMatrix(object));
    scale = object->scale;
    vx = position->vx;
    vy = position->vy;
    vz = position->vz;
    m.words[0] = scale;
    m.words[1] = 0;
    m.words[2] = scale;
    m.words[3] = 0;
    m.words[4] = scale;
    m.words[5] = vx;
    m.words[6] = vy;
    m.words[7] = vz;
    func_800D6CA0(object, &m.m);
    object->sphere.flags.bits.disabled = 1;
}

/* A puff a falling object leaves (St01ObjectPuff_init, virtual table ST01_OBJECT_PUFF_VTABLE; func_800D607C makes
 * one every 8 frames of its state 1): St01StepPuff's quad, rising by speed to 0x100 then spreading and fading (the
 * tick has St01StepPuff_tick's states), placed and scaled by size (the object's kind). */
typedef struct St01ObjectPuff {
    /* 0x00 */ Entity entity;
    /* 0x18 */ SVECTOR position; /* the object's, shifted by size and depth */
    /* 0x20 */ u16 size;         /* the falling object's kind */
    /* 0x22 */ s16 scale;        /* matrixScale's (St01ObjectPuff_draw): 0x1000 - size * 0x100 */
    /* 0x24 */ s16 frames;
    /* 0x26 */ u16 state;
    /* 0x28 */ u8 brightness;    /* 0x80, quartered each frame while it spreads */
    /* 0x29 */ u8 pad29;
    /* 0x2A */ u16 speed;        /* 0x3F..0x42 */
    /* 0x2C */ s16 rise;         /* how far the top corners are from the position */
    /* 0x2E */ s16 pad2E;
    /* 0x30 */ SVECTOR corners[4];
} St01ObjectPuff;

St01ObjectPuff *St01ObjectPuff_init(St01ObjectPuff *object, Fight *stage, VECTOR pos, u16 size);

void func_800D652C(St01FallingObject *object);

void func_800D607C(St01FallingObject *object) {
    Vec3 *position = &object->position;
    s32 *angleX = &object->angleX;
    s32 offset;

    if (object->state > 0) {
        func_800D652C(object);
    }
    switch (object->state) {
    case 0:
        object->state++;
        break;
    case 1: {
        s32 floorY;

        if ((object->frames & 7) == 0) {
            Entity *entity = NEW_ENTITY_OF(St01ObjectPuff, St01ObjectPuff_init, &object->stage->base,
                                           *(VECTOR *)&object->position, object->kind);
            if (entity != NULL) {
                Fight_addStageEntity(&object->stage->base, entity);
            }
        }
        floorY = St01FallingObject_getFloorY(object, position->vz);
        if (floorY < position->vy) {
            position->vy = floorY;
        }
        offset = COS_SIN_TABLE[(*angleX << 2) & 0xFFC].sin >> (object->kind + 5);
        if (offset > 0) {
            offset = 0;
        }
        *(s32 *)&object->unkBC[0] = position->vy + offset;
        {
            MatrixWords m;
            u16 scale;
            MATRIX *matrix;

            copy32BytesLocal(&m.m, St01FallingObject_getLocalMatrix(object));
            scale = object->scale;
            m.words[0] = scale;
            m.words[1] = 0;
            m.words[2] = scale;
            m.words[3] = 0;
            m.words[4] = scale;
            m.words[5] = 0;
            m.words[6] = 0;
            m.words[7] = 0;
            matrix = &m.m;
            if (object->pushDirection != 0) {
                matrixRotateZ(matrix, object->angleZ);
            }
            matrixRotateX(matrix, *angleX);
            m.m.t[0] = position->vx;
            m.m.t[1] = *(s32 *)&object->unkBC[0];
            m.m.t[2] = position->vz;
            func_800D6CA0(object, matrix);
        }
        if (position->vz >= -0x4A6) {
            break;
        }
        position->vy = *(s32 *)&object->unkBC[0];
        object->state++;
        /* fall through */
    }
    case 2: {
        MatrixWords m;
        u16 scale;
        MATRIX *matrix;

        St01FallingObject_fall(object);
        copy32BytesLocal(&m.m, St01FallingObject_getLocalMatrix(object));
        scale = object->scale;
        m.words[0] = scale;
        m.words[1] = 0;
        m.words[2] = scale;
        m.words[3] = 0;
        m.words[4] = scale;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        matrix = &m.m;
        if (object->pushDirection != 0) {
            matrixRotateZ(matrix, object->angleZ);
        }
        matrixRotateX(matrix, *angleX);
        m.m.t[0] = position->vx;
        m.m.t[1] = position->vy;
        m.m.t[2] = position->vz;
        func_800D6CA0(object, matrix);
        if (position->vy < 0x800) {
            break;
        }
        object->state++;
        /* fall through */
    }
    case 3:
        entityDelete(&object->entity);
        break;
    }
}

/* A point of the floor's profile under the falling objects: the floor's height at a depth. */
typedef struct St01FloorPoint {
    /* 0x0 */ s32 y;
    /* 0x4 */ s32 z;
} St01FloorPoint;

/* by decreasing depth */
St01FloorPoint ST01_FLOOR_PROFILE[4] = {
    { -0x8D800, 0x138600 },
    { 0, 0x4FB00 },
    { -0x4D00, -0x39000 },
    { -0x17B00, -0x4A700 },
};
s32 ST01_FLOOR_OFFSETS[3] = { 0x200, 0x180, 0xC0 }; /* by kind: how far above the floor the object stops */

/* The height the object stops at for a depth: the floor's profile, interpolated between the first point nearer
 * than z and the one before it, less the kind's offset (func_800D607C keeps the object above it). The match
 * depends on the offset from the point computed first (the game addresses that point's z before the rest). */
s32 St01FallingObject_getFloorY(St01FallingObject *object, s32 z) {
    s32 found;
    s32 i;
    s32 offset;
    s32 slope;

    found = 0;
    for (i = 0; i < 4; i++) {
        if (ST01_FLOOR_PROFILE[i].z < z) {
            found = i;
            i = 0xFF;
        }
    }
    offset = (z << 8) - ST01_FLOOR_PROFILE[found].z;
    slope = (ST01_FLOOR_PROFILE[found - 1].y - ST01_FLOOR_PROFILE[found].y) /
            (ST01_FLOOR_PROFILE[found - 1].z - ST01_FLOOR_PROFILE[found].z);
    return ((ST01_FLOOR_PROFILE[found].y - offset * slope) >> 8) - ST01_FLOOR_OFFSETS[object->kind];
}

/* Falls one step: gravity into the force, the force over a mass of 5 into the vertical velocity, and 1/8 of that
 * velocity (in 1/256 units) into the height. The match depends on the step local (the operands' pseudo order
 * decides the schedule). */
void St01FallingObject_fall(St01FallingObject *object) {
    s32 step;

    object->force.vy += 0x238C;
    object->velocity.vy += divide16(object->force.vy, 0x50000);
    object->force.vy = 0;
    step = object->velocity.vy >> 3;
    object->position.vy = ((object->position.vy << 8) + step) >> 8;
}

void func_800D652C(St01FallingObject *object) {
    Vec3 *position = &object->position;
    s32 *angleX = &object->angleX;
    s32 moved = 0;

    if (object->pushDirection != 0) {
        u16 speed = object->pushSpeed;

        object->pushMargin = 0x200;
        object->angleZ += (s16)speed * 4;
        object->position.vx += (s16)speed;
        object->pushSpeed = speed - ((s16)speed >> 5);
        if (object->position.vx < -(object->kind << 7) - 0x680) {
            moved = 1;
            object->position.vx = -(object->kind << 7) - 0x680;
        }
        if (object->position.vx > (object->kind << 7) + (0x440 + object->pushMargin)) {
            moved = 1;
            object->position.vx = (object->kind << 7) + (0x440 + object->pushMargin);
        }
        if (moved != 0) {
            object->pushDirection = 0;
            object->force.vx = 0;
        }
    } else {
        u16 kind = object->kind;

        object->position.vx += object->force.vx;
        if (object->scale < (0xC00 >> (kind << 1))) {
            s32 force = object->force.vz << 2;

            if (kind != 2) {
                object->position.vy += force - (kind << 6);
                object->position.vz -= force - (object->kind << 6);
            } else {
                object->position.vy += force >> 4;
                object->position.vz -= force >> 4;
            }
            moved = force;
            *angleX += moved << 1;
        } else {
            s32 angle = object->position.vz;

            if (angle < 0x59) {
                angle = (object->force.vz << 3) + ((angle + 0x59) >> 5);
            } else {
                angle = object->force.vz << 3;
            }
            angle += object->kind << 3;
            if (angle < 0x20) {
                angle = 0x20;
            }
            if (object->kind != 2) {
                if (kind) {
                    position->vy += angle;
                    position->vz -= angle;
                } else {
                    position->vy += angle;
                    position->vz -= angle;
                }
            } else {
                position->vy += angle >> 1;
                position->vz -= angle >> 1;
            }
            *angleX += angle;
            if (object->kind == 2) {
                *angleX += 0x10;
            }
        }
    }
    *angleX &= 0xFFF;
    if (position->vx < -(object->kind << 7) - (0x480 + object->pushMargin)) {
        position->vx = -(object->kind << 7) - (0x480 + object->pushMargin);
    }
    if (position->vx > (object->kind << 7) + (0x440 + object->pushMargin)) {
        position->vx = (object->kind << 7) + (0x440 + object->pushMargin);
    }
    object->scale += object->scaleSpeed >> ((object->kind >> 1) + 2);
    if (++object->scaleSpeed >= 0x100) {
        object->scaleSpeed = 0xFF;
    }
    if (object->scale > (0xFFF - (object->kind << 10))) {
        object->scale = 0xFFF - (object->kind << 10);
    }
}

void St01FallingObject_touchFighter(St01FallingObject *object, s32 side);

/* A falling object participates in collisions only within the arena's depth range. When its sphere is touched,
 * check each fighter against the sphere plus 0x80. The match depends on adding the fighterPositions base
 * after the side offset, as in St01Flyer_tick. */
void func_800D67F8(St01FallingObject *object) {
    Vec3 center;
    VECTOR vec;
    s32 radius;
    s32 touched;
    s32 side;

    if ((u32)(object->position.vz + 0x200) >= 0x481) {
        if (object->unk8E == 0) {
            ListNode *link = &object->sphere.link;

            object->sphere.flags.bits.disabled = 1;
            object->sphere.link.next->prev = object->sphere.link.prev;
            link->prev->next = object->sphere.link.next;
            object->sphere.link.next = link;
            object->sphere.link.prev = link;
            object->unk8E = 1;
        }
    } else {
        if (object->unk8E != 0) {
            Fight_addStageShape(&object->stage->base, &object->sphere.link);
            object->unk8E = 0;
            object->sphere.flags.bits.disabled = 0;
        }
        touched = object->sphere.flags.bits.touched;
        center.vz = 0;
        center.vx = object->position.vx;
        center.vy = object->position.vy;
        object->sphere.position.vz = 0;
        object->sphere.position.vx = center.vx;
        object->sphere.position.vy = center.vy;
        radius = 0x280 - (object->kind << 7);
        object->sphere.radius = radius;
        if (touched) {
            for (side = 0; side < 2; side++) {
                VECTOR *position = (VECTOR *)(side * sizeof(VECTOR) + (u32)object->stage);
                position = (VECTOR *)((u8 *)position + offsetof(StageNature, fighterPositions));
                s32 cx = center.vx;
                s32 cy = center.vy;
                s32 cz = center.vz;
                s32 fx = position->vx;
                s32 fy = position->vy;
                s32 fz = position->vz;

                cx -= fx;
                cy -= fy;
                cz -= fz;
                vec.vx = cx;
                vec.vy = cy;
                vec.vz = cz;
                if (vecGetLength(&vec) < radius + 0x80 && object->touched[side] == 0) {
                    St01FallingObject_touchFighter(object, side);
                }
            }
        }
    }
}

/* Hits fighter at velocity: 0x2D80 damage for an object of kind 1, half of it for the others. The match depends on
 * this helper: the game takes &velocity once, before the kind test. */
static inline void st01_throwFighter(Fighter *fighter, u16 kind, Vec3 *velocity) {
    if (kind == 1) {
        Fighter_takeHit(fighter, 0x83002D80, velocity, 0);
    } else {
        Fighter_takeHit(fighter, 0x830016C0, velocity, 0);
    }
}

/* What the object does to the fighter of side that touches it, by kind: kind 0 hits it upward and back by its mass
 * (and holds the object 90 frames for that side); kind 2 is pushed along while the fighter is not attack idle, up to
 * 6 pushes; otherwise (kind 1, or kind 2 past that) it hits the fighter away from the object. A hit spark follows
 * two heights above the fighter's position, or at the object when pushed. */
void St01FallingObject_touchFighter(St01FallingObject *object, s32 side) {
    Fighter *fighter = Fight_getFighter(&object->stage->base, side);
    s32 pushed = 0;
    s32 hit = 0;
    Vec3 velocity;
    Vec3 position;
    VECTOR direction;
    Entity *spark;

    direction.vx = 0;
    direction.vy = 0;
    direction.vz = 0;
    direction.pad = 0;
    switch (object->kind) {
    case 0: {
        s32 mass;

        mass = fighter->mass;
        velocity.vx = 0;
        velocity.vy = -(s32)(((s64)mass * 0xAAA0) >> 16);
        velocity.vz = -(s32)(((s64)mass * 0x38E0) >> 16);
        fighter->rotation.vy = 0;
        fighter->targetRotation.vy = 0;
        fighter->velocity.vx = 0;
        fighter->velocity.vy = 0;
        fighter->velocity.vz = 0;
        fighter->velocityPad = 0;
        Fighter_takeHit(fighter, 0x43002D80, &velocity, 0);
        object->holdFrames[side] = 90;
        object->touched[side] = 1;
        break;
    }
    case 2:
        if (!Fighter_isAttackIdle(fighter) && object->pushes < 6) {
            object->pushDirection = Fighter_getFacing(fighter);
            object->pushSpeed = Fighter_getFacing(fighter) * 0xAA;
            pushed = 1;
            object->pushes++;
            break;
        }
        /* fallthrough */
    case 1:
        hit = 1;
        object->touched[side] = 1;
        break;
    }
    Fighter_getPosition(fighter, &position);
    if (hit) {
        s32 away;

        away = 1;
        if (object->position.vx > position.vx) {
            away = -1;
        }
        velocity.vx = away * 0x6388;
        velocity.vy = -0x38E0;
        velocity.vz = 0;
        st01_throwFighter(fighter, object->kind, &velocity);
    }
    if (!pushed) {
        position.vy -= FIGHTER_PARAMS[Fighter_getCharacter(fighter)].height * 2;
    } else {
        position = object->position;
    }
    spark = NEW_ENTITY_OF(HitSpark, HitSpark_init, &position, &direction, 0x80, 0x808080);
    entityAddSibling(&object->entity, spark);
}

/* Returns the local matrix of the mesh (transformGetLocal, inlined). */
MATRIX *St01FallingObject_getLocalMatrix(St01FallingObject *fallingObject) {
    return &fallingObject->mesh->object.transform.local.m;
}

/* Clears a word of the mesh's node (when it has one) and copies a MATRIX (32 bytes) into the one 0x24 further on
 * (copy32BytesFixedLow). func_800D636C of st09 has the same body. */
void func_800D6CA0(St01FallingObject *object, MATRIX *local) {
    Mesh *mesh = object->mesh;
    Transform *transform = NULL;
    if (mesh != NULL) {
        transform = &mesh->object.transform;
    }
    transform->valid = 0;
    copy32BytesFixedLow(&transform->local, local);
}

/* St01PulseSquare's constructor: the grid's corners at the place (the owner and the index StageNature_startRound
 * passes are not kept), the grey colour. The match depends on `step * row` in that operand order (the game's
 * mult). */
St01PulseSquare *St01PulseSquare_init(St01PulseSquare *object, Fight *owner, St01PulseSquarePlace place, s32 index) {
    s32 row;
    s32 column;
    s16 step;

    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_PULSE_SQUARE_VTABLE.entries;
    object->position.vx = place.x;
    object->position.vy = 0;
    object->position.vz = place.z;
    object->shade = place.shade;
    step = place.size >> 1;
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            object->grid[row][column].vx = object->position.vx + column * step;
            object->grid[row][column].vy = 0x80;
            object->grid[row][column].vz = object->position.vz + step * row;
        }
    }
    object->color = (u8)place.shade | ((u8)place.shade << 8) | ((u8)place.shade << 16);
    object->angle = 0;
    return object;
}

/* St01PulseSquare's destructor. */
void St01PulseSquare_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_PULSE_SQUARE_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* The sine of an angle, from COS_SIN_TABLE, as an int. The match depends on this being a function that returns an
 * int (getSinInline returns an s16 and loads it with lh, which this function's game code does not). */
static inline s32 sineOf(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* St01PulseSquare's tick: its grey follows a sine of the angle around its shade (blue 10 lower), then the angle
 * steps by 0x20. The match depends on the angle stepped after the color is stored: the game reads it again. */
void St01PulseSquare_tick(St01PulseSquare *object) {
    u32 level = ((u8)object->shade + (sineOf(object->angle << 4) >> 9)) & 0xFF;
    u32 blue = (level - 10) & 0xFF;

    object->color = level | (level << 8) | (blue << 16);
    object->angle += 0x20;
}

/* Loads the rotation and the translation of the MATRIX m into the GTE's control registers 0-7, four words at a
 * time through four temporaries shared by both halves, as gte_setMatrix does, with a memory clobber on each half
 * (so shape.flags written before the load is read again after it) and in-out operands in the second half (so m
 * is not given the temporaries' registers: declared r3 first, they get the game's $a1, $a0, $v1, $v0 and m $a2). */
#define gte_loadViewMatrix(m) {                                              \
    long r3, r2, r1, r0;                                                     \
    __asm__ volatile(                                                        \
        "lw %0, 0(%4)\n\tlw %1, 4(%4)\n\tlw %2, 8(%4)\n\tlw %3, 12(%4)\n\t"  \
        "ctc2 %0, $0\n\tctc2 %1, $1\n\tctc2 %2, $2\n\tctc2 %3, $3"           \
        : "=r"(r0), "=r"(r1), "=r"(r2), "=r"(r3) : "r"(m) : "memory");       \
    __asm__ volatile(                                                        \
        "lw %0, 16(%4)\n\tlw %1, 20(%4)\n\tlw %2, 24(%4)\n\tlw %3, 28(%4)\n\t" \
        "ctc2 %0, $4\n\tctc2 %1, $5\n\tctc2 %2, $6\n\tctc2 %3, $7"           \
        : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3) : "r"(m) : "memory");       \
}

/* Draws the square's 2 by 2 quads: the 8-wide cells of its grid at (u column * 8, v 0xD0 + row * 8) in its color,
 * from texture page 0x38 and CLUT 0x7FE0, semi-transparent. The match depends on the view matrix in a local with
 * shape.flags and the GTE load in a do { } while (0) block (the loop note gives the four temporaries their
 * registers and keeps the view matrix in $a2), and on the row counter cleared before the shape's fields are set. */
void St01PulseSquare_draw(St01PulseSquare *object, Camera *camera) {
    PolyFT4Shape shape;
    u16 u;
    u16 v;
    s32 row;
    s32 column;
    MATRIX *view = SCRATCH_VIEW_MATRIX;

    do {
        shape.flags = 0;
        gte_loadViewMatrix(view);
    } while (0);
    row = 0;
    shape.tpage = 0x38;
    shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    shape.clut = 0x7FE0;
    for (row = 0; row < 2; row++) {
        v = row * 8 + 0xD0;
        for (column = 0; column < 2; column++) {
            u = column * 8;
            shape.corners[0] = (SVECTOR *)&object->grid[row][column];
            shape.corners[1] = (SVECTOR *)&object->grid[row][column + 1];
            shape.corners[2] = (SVECTOR *)&object->grid[row + 1][column];
            shape.corners[3] = (SVECTOR *)&object->grid[row + 1][column + 1];
            shape.color = object->color;
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv0)[1] = v;
            UV_BYTES(shape.uv1)[0] = u + 7;
            UV_BYTES(shape.uv1)[1] = v;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv2)[1] = v + 7;
            UV_BYTES(shape.uv3)[0] = u + 7;
            UV_BYTES(shape.uv3)[1] = v + 7;
            PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        }
    }
}

/* St01PulseGrid's constructor: the grid's points from the VECTOR's position (the owner is not kept). */
St01PulseGrid *St01PulseGrid_init(St01PulseGrid *grid, Fight *owner, VECTOR position) {
    s32 row;
    s32 column;

    entityInit(&grid->entity, 0);
    grid->entity.vtable = &ST01_PULSE_GRID_VTABLE.entries;
    grid->phase = 0;
    grid->position.vx = position.vx;
    grid->position.vy = position.vy;
    grid->position.vz = position.vz;
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 9; column++) {
            grid->points[row][column].vx = grid->position.vx + column * 0x100;
            grid->points[row][column].vy = grid->position.vy + row * 0xC0;
            grid->points[row][column].vz = grid->position.vz;
        }
    }
    grid->level = 0x80;
    return grid;
}

/* St01PulseGrid's destructor. */
void St01PulseGrid_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_PULSE_GRID_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* St01PulseGrid's tick: the level follows a sine of the phase (64 to 96), and the phase steps. */
void St01PulseGrid_tick(St01PulseGrid *grid) {
    grid->level = ((COS_SIN_TABLE[(grid->phase << 4) & 0xFFF].sin >> 7) + 160) >> 1;
    grid->phase++;
}

/* Draws the grid as 2 by 8 quads: the 2-wide cells (u column * 2, v 0xD0 + row * 8, 8 tall) in level | level << 8 |
 * (level - 10) << 16, from texture page 0x38 and CLUT 0x7FE0, semi-transparent. The match depends on the view
 * matrix in a local with shape.flags and the GTE load in a do { } while (0) block, and on the row counter cleared
 * before the shape's fields are set. */
void St01PulseGrid_draw(St01PulseGrid *object, Camera *camera) {
    PolyFT4Shape shape;
    u16 u;
    u16 v;
    s32 row;
    s32 column;
    MATRIX *view = SCRATCH_VIEW_MATRIX;

    do {
        shape.flags = 0;
        gte_loadViewMatrix(view);
    } while (0);
    row = 0;
    shape.tpage = 0x38;
    shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    shape.clut = 0x7FE0;
    for (row = 0; row < 2; row++) {
        v = row * 8 + 0xD0;
        for (column = 0; column < 8; column++) {
            u = column * 2;
            shape.corners[0] = (SVECTOR *)&object->points[row][column];
            shape.corners[1] = (SVECTOR *)&object->points[row][column + 1];
            shape.corners[2] = (SVECTOR *)&object->points[row + 1][column];
            shape.corners[3] = (SVECTOR *)&object->points[row + 1][column + 1];
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv0)[1] = v;
            UV_BYTES(shape.uv1)[0] = u + 1;
            UV_BYTES(shape.uv1)[1] = v;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv2)[1] = v + 7;
            UV_BYTES(shape.uv3)[0] = u + 1;
            UV_BYTES(shape.uv3)[1] = v + 7;
            shape.color = object->level | (object->level << 8) | ((object->level - 10) << 16);
            PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        }
    }
}

/* St01HoverQuad's constructor: the VECTOR's three components are the position and its pad the amplitude. */
St01HoverQuad *St01HoverQuad_init(St01HoverQuad *quad, Fight *owner, VECTOR position) {
    entityInit(&quad->entity, 0);
    quad->entity.vtable = &ST01_HOVER_QUAD_VTABLE.entries;
    quad->unk1C = 0;
    quad->phase = Fight_random(owner) & 0xFFF;
    quad->color = 0x808080;
    quad->position.vx = position.vx;
    quad->position.vy = position.vy;
    quad->position.vz = position.vz;
    quad->amplitude = position.pad;
    return quad;
}

/* St01HoverQuad's destructor. */
void St01HoverQuad_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_HOVER_QUAD_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* getSin (engine/math/sin_cos.c), inline. */
static inline s16 getSinInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* St01HoverQuad's tick: sets the quad's color from the sine of the phase, a level of 0 to 0xFF around 0x80 in
 * green and blue and a quarter of it in red, then steps the phase. The match depends on the phase stepped after the
 * color is stored: the game reads it again for the step. */
void St01HoverQuad_tick(St01HoverQuad *quad) {
    u32 level = ((getSinInline(quad->phase) >> 6) - 0x80) & 0xFF;

    quad->color = (level >> 2) | (level << 8) | (level << 16);
    quad->phase++;
}

#define st01_keep3(a, b, c) __asm__ volatile("" : : "r"(a), "r"(b), "r"(c))

/* Draw a 64 by 64 quad in world coordinates, with the y and z offset cycling twice as fast as x. The match
 * depends on keeping the flags, view matrix pointer and CLUT in registers through the CLUT store. */
void St01HoverQuad_draw(St01HoverQuad *object, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    s16 swayX;
    s16 swayY;
    s16 x;
    s16 y;
    s16 z;
    s32 amplitude = object->amplitude;
    MATRIX *view;
    u16 clut;
    s32 flags;

    swayX = (COS_SIN_TABLE[(object->phase * 8) & 0xFFF].sin >> 2) * amplitude;
    swayY = (COS_SIN_TABLE[(object->phase * 16) & 0xFFF].sin >> 2) * amplitude;
    view = SCRATCH_VIEW_MATRIX;
    gte_loadViewMatrix(view);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[0] = 0xE0;
    UV_BYTES(shape.uv0)[1] = 0x30;
    UV_BYTES(shape.uv1)[0] = 0xEF;
    UV_BYTES(shape.uv1)[1] = 0x30;
    UV_BYTES(shape.uv2)[0] = 0xE0;
    UV_BYTES(shape.uv2)[1] = 0x3F;
    UV_BYTES(shape.uv3)[0] = 0xEF;
    UV_BYTES(shape.uv3)[1] = 0x3F;
    shape.tpage = 0x28;
    clut = 0x3DE0;
    flags = SPRITE_SEMI_TRANS | 1;
    shape.clut = clut;
    st01_keep3(flags, view, clut);
    shape.flags = flags;

    x = swayX + object->position.vx;
    y = swayY + object->position.vy;
    z = swayY + object->position.vz;
    corners[0].vx = corners[2].vx = x - 0x20;
    corners[1].vx = corners[3].vx = x + 0x20;
    corners[0].vy = corners[1].vy = y - 0x20;
    corners[2].vy = corners[3].vy = y + 0x20;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = z;
    shape.color = object->color;
    PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

#undef st01_keep3

/* St01RisingQuads's constructor: the VECTOR's position, and each quad at a random x and height. */
St01RisingQuads *St01RisingQuads_init(St01RisingQuads *risingQuads, Fight *owner, VECTOR position) {
    s32 i;

    entityInit(&risingQuads->entity, 0);
    risingQuads->entity.vtable = &ST01_RISING_QUADS_VTABLE.entries;
    risingQuads->owner = owner;
    risingQuads->position.vx = position.vx;
    risingQuads->position.vy = position.vy;
    risingQuads->position.vz = position.vz;
    for (i = 0; i < 8; i++) {
        risingQuads->shades[i] = 0x80;
        risingQuads->quads[i].vx = (Fight_random(owner) & 0xFF) - 0x7F;
        risingQuads->quads[i].vy = Fight_random(owner) & 0xFF;
        risingQuads->quads[i].vz = risingQuads->position.vz;
    }
    risingQuads->frames = 0;
    return risingQuads;
}

/* St01RisingQuads's destructor. */
void St01RisingQuads_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_RISING_QUADS_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* St01RisingQuads's tick: each quad rises an eighth of the way to 0xF9 and fades as it goes; at 0xC8 it starts again
 * from height 0 at a new random x. */
void St01RisingQuads_tick(St01RisingQuads *risingQuads) {
    u8 *shade = risingQuads->shades;
    GridVertex *quad = risingQuads->quads;
    s32 i;

    for (i = 0; i < 8; i++) {
        quad->vy += (0xF9 - quad->vy) >> 3;
        if (quad->vy < 0xFF) {
            *shade = (0xFF - quad->vy) >> 1;
        } else {
            *shade = 0;
        }
        if (quad->vy >= 0xC8) {
            quad->vx = (Fight_random(risingQuads->owner) & 0xFF) - 0x7F;
            quad->vy = 0;
            *shade = 0x80;
        }
        shade++;
        quad++;
    }
    risingQuads->frames++;
}

void St01RisingQuads_draw(St01RisingQuads *object, Camera *camera);
void St01RisingQuads_draw(St01RisingQuads *object, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    s32 i;

    shape.flags = 0;
    if (cameraIsSphereVisible(camera, (VECTOR *)&object->position, 0x87)) {
        gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
        UV_BYTES(shape.uv0)[0] = 0;
        UV_BYTES(shape.uv0)[1] = 0x10;
        UV_BYTES(shape.uv1)[0] = 0x3F;
        UV_BYTES(shape.uv1)[1] = 0x10;
        UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv2)[1] = 0x4F;
        UV_BYTES(shape.uv3)[0] = 0x3F;
        UV_BYTES(shape.uv3)[1] = 0x4F;
        shape.tpage = 0x28;
        shape.clut = 0x3F20;
        shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
        i = 0;
        u8 *shades = object->shades;
        for (; i < 8; i++) {
            s16 h;
            s16 x;
            s16 y;
            u8 grey;

            grey = shades[i];
            shape.corners[0] = &corners[0];
            shape.corners[1] = &corners[1];
            shape.corners[2] = &corners[2];
            shape.corners[3] = &corners[3];
            h = ((s16)object->quads[i].vy >> 1) + 0x80;
            y = object->position.vy - object->quads[i].vy;
            x = object->quads[i].vx + object->position.vx;
            corners[0].vx = corners[2].vx = x - h;
            corners[1].vx = corners[3].vx = x + h;
            corners[0].vy = corners[1].vy = y - h;
            corners[2].vy = corners[3].vy = y + h;
            corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = object->quads[i].vz;
            shape.color = grey | (grey << 8) | (grey << 16);
            PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        }
    }
}

/* Copies a position into a St01FootQuads, the three words read before any store (as vecCopy). */
static inline void footQuadsSetPosition(St01FootQuads *object, VECTOR *position) {
    s32 x, y, z;

    x = position->vx;
    y = position->vy;
    z = position->vz;
    object->position.vx = x;
    object->position.vy = y;
    object->position.vz = z;
}

/* St01FootQuads's constructor: at the side's fighter, four quads at random offsets. */
St01FootQuads *St01FootQuads_init(St01FootQuads *object, StageNature *stage, s32 side) {
    s32 i;

    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_FOOT_QUADS_VTABLE.entries;
    object->side = side;
    object->stage = stage;
    footQuadsSetPosition(object, &stage->fighterPositions[object->side]);
    for (i = 0; i < 4; i++) {
        object->shades[i] = 0x80;
        object->quads[i].vx = (Fight_random(&stage->base) & 0x7F) - 0x40;
        object->quads[i].vy = Fight_random(&stage->base) & 0x1F;
        object->quads[i].vz = Fight_random(&stage->base) & 0xFF;
    }
    object->frames = 0;
    return object;
}

/* St01FootQuads's destructor. */
void St01FootQuads_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_FOOT_QUADS_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* St01FootQuads's tick: follows the side's fighter; each quad rises a quarter of the way to 0x7D, fading as it goes,
 * and starts again at 0x78; the further the fighter is from y 0 the darker they are (none once it is above -0x80). */
void St01FootQuads_tick(St01FootQuads *object) {
    s32 i;

    footQuadsSetPosition(object, &object->stage->fighterPositions[object->side]);
    for (i = 0; i < 4; i++) {
        object->quads[i].vz += (0x7D - object->quads[i].vz) >> 2;
        if (object->quads[i].vz < 0x80) {
            object->shades[i] = 0x80 - object->quads[i].vz;
        } else {
            object->shades[i] = 0;
        }
        if (object->quads[i].vz >= 0x78) {
            object->quads[i].vz = 0;
            object->shades[i] = 0x80;
        }
        if (object->position.vy < -0x80) {
            object->shades[i] = 0;
        } else {
            object->shades[i] >>= (object->position.vy >= 0 ? object->position.vy : -object->position.vy) >> 3;
        }
    }
    object->frames++;
}

/* Draws the side's four quads while their shade is not 0: each 0x80-wide quad around its vertex at the side's
 * position, darkened by its shade, from texture page 0x68 and CLUT 0x3F20, semi-transparent with ABR. The match
 * depends on the view matrix in a local with shape.flags and the GTE load in a do { } while (0) block, and on the
 * loop counter cleared before the shape's fields are set. */
void St01FootQuads_draw(St01FootQuads *object, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    s32 h;
    s16 x;
    s16 y;
    s16 z;
    s32 i;
    u8 grey;
    MATRIX *view = SCRATCH_VIEW_MATRIX;

    do {
        shape.flags = 0;
        gte_loadViewMatrix(view);
    } while (0);
    i = 0;
    UV_BYTES(shape.uv0)[0] = 0;
    UV_BYTES(shape.uv0)[1] = 0x10;
    UV_BYTES(shape.uv1)[0] = 0x3F;
    UV_BYTES(shape.uv1)[1] = 0x10;
    UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv2)[1] = 0x4F;
    UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv3)[1] = 0x4F;
    shape.tpage = 0x68;
    shape.clut = 0x3F20;
    shape.flags |= SPRITE_SEMI_TRANS | SPRITE_ABR_MASK;
    for (i = 0; i < 4; i++) {
        if (object->shades[i] == 0) {
            continue;
        }
        shape.corners[0] = &corners[0];
        shape.corners[1] = &corners[1];
        shape.corners[2] = &corners[2];
        shape.corners[3] = &corners[3];
        h = ((s16)object->quads[i].vy >> 2) + 0x40;
        x = object->quads[i].vx + object->position.vx;
        y = (s16)object->quads[i].vy;
        z = -object->quads[i].vz + 0x40;
        corners[0].vx = corners[2].vx = x - h - 0x40;
        corners[1].vx = corners[3].vx = x + h + 0x40;
        corners[0].vy = corners[1].vy = y + 0x40;
        corners[2].vy = corners[3].vy = y;
        corners[0].vz = corners[1].vz = z - h;
        corners[2].vz = corners[3].vz = z + h;
        grey = object->shades[i];
        shape.color = grey | (grey << 8) | (grey << 16);
        PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* Constructs a particle of the stage at a random x (-0x800 to 0x7FF) and z (0 to 0x3FF), at y -0xD00. */
St01Debris *St01Debris_init(St01Debris *debris, Fight *stage) {
    entityInit(&debris->entity, 0);
    debris->entity.vtable = &ST01_DEBRIS_VTABLE.entries;
    debris->stage = stage;
    debris->position.vx = debris->anchor.vx = (Fight_random(stage) & 0xFFF) - 0x800;
    debris->position.vy = debris->anchor.vy = -0xD00;
    debris->position.vz = debris->anchor.vz = Fight_random(stage) & 0x3FF;
    debris->fallSpeed = (Fight_random(stage) & 7) + 6;
    debris->spinning = ((s32)Fight_random(stage) >> 3) & 1;
    debris->state = debris->swing = 0;
    debris->angle = Fight_random(stage) & 0xFFF;
    debris->color = 0x808080;
    debris->swingShift = 4;
    return debris;
}

/* St01Debris_init with the place given: x and z around it (x - 0xFF + 0..0x1FF, z - 0x80 + 0..0xFF) and y as it
 * is. The position is a VECTOR passed by value (debris, stage, then x and y in $a2 and $a3 and z and the pad on the
 * stack): that is why the game reloads them from the stack after each Fight_random call. */
St01Debris *St01Debris_initAt(St01Debris *debris, Fight *stage, VECTOR pos) {
    entityInit(&debris->entity, 0);
    debris->entity.vtable = &ST01_DEBRIS_VTABLE.entries;
    debris->stage = stage;
    debris->position.vx = debris->anchor.vx = pos.vx + (((s32)Fight_random(stage) & 0x1FF) - 0xFF);
    debris->position.vy = debris->anchor.vy = pos.vy;
    debris->position.vz = debris->anchor.vz = pos.vz + (((s32)Fight_random(stage) & 0xFF) - 0x80);
    debris->fallSpeed = (Fight_random(stage) & 7) + 6;
    debris->spinning = ((s32)Fight_random(stage) >> 3) & 1;
    debris->state = debris->swing = 0;
    debris->angle = Fight_random(stage) & 0xFFF;
    debris->color = 0x808080;
    debris->swingShift = 4;
    return debris;
}

/* St01Debris's destructor. */
void St01Debris_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_DEBRIS_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* St01Debris's tick. Falling, it swings about its anchor (spinning, narrower and faster each frame); landed at y 0
 * it turns brown (it is deleted if x is off the ground, -0x93F to 0x8BF), its swing dies down while z goes back
 * to -0x300, then it sinks to y 0x800 and is deleted. Until then the anchor follows the stage's sway. */
void St01Debris_tick(St01Debris *debris, Fight *stage) {
    StageNature *nature;

    switch (debris->state) {
    case 0:
        if (debris->spinning == 0) {
            debris->swing = COS_SIN_TABLE[(debris->angle << 6) & 0xFFF].sin >> 4;
            debris->position.vy += debris->fallSpeed;
            debris->position.vx = debris->anchor.vx + debris->swing;
        } else {
            s32 y = debris->position.vy;

            debris->swingShift += (y + 0x800) >> 11;
            debris->fallSpeed += (y + 0x800) >> 10;
            debris->swing = COS_SIN_TABLE[(debris->angle << 6) & 0xFFF].sin >> debris->swingShift;
            debris->position.vy = y + debris->fallSpeed;
            debris->position.vx = debris->anchor.vx + debris->swing;
        }
        if (debris->position.vy < 0) {
            break;
        }
        debris->color = 0x805020;
        if (debris->position.vx < -0x93F || debris->position.vx > 0x8BF) {
            entityDelete(&debris->entity);
            return;
        }
        debris->state++;
        /* fallthrough */
    case 1:
        debris->swing += -debris->swing >> 2;
        debris->position.vz -= 0x20;
        if (debris->position.vz > -0x300) {
            break;
        }
        debris->state++;
        /* fallthrough */
    case 2:
        debris->position.vy += 0x20;
        if (debris->position.vy < 0x800) {
            break;
        }
        debris->position.vy = debris->anchor.vy;
        debris->position.vx = debris->anchor.vx = (Fight_random(stage) & 0xFFF) - 0x800;
        debris->state = 0xFF;
        debris->position.vz = debris->anchor.vz;
        entityDelete(&debris->entity);
        return;
    }
    nature = (StageNature *)debris->stage;
    debris->anchor.vx += nature->swayX;
    debris->anchor.vy += nature->swayY;
    debris->angle++;
}

/* Where St01Debris's two pictures and their CLUTs are in video memory. */
VramPoint ST01_DEBRIS_PICTURES[2] = { { 0x200, 0 }, { 0x200, 0 } };
VramPoint ST01_DEBRIS_CLUTS[2] = { { 0x200, 0xFF }, { 0x200, 0xFF } };

/* Copies v into a matrix's translation, the three words read before any is stored. */
static inline void st01_setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws St01Debris's quad at its position when a sphere of radius 0xB4 is in view: the 0x40 square rotated by
 * its swing about z, its picture from ST01_DEBRIS_PICTURES and CLUT from ST01_DEBRIS_CLUTS. */
void St01Debris_draw(St01Debris *object, Camera *camera) {
    SVECTOR corners[4];
    MatrixWords m;
    PolyFT4Shape shape;
    u16 u;
    u16 v;

    if (cameraIsSphereVisible(camera, (VECTOR *)&object->position, 0xB4)) {
        u = ((u16)ST01_DEBRIS_PICTURES[0].x - 0x200) * 4;
        v = (u16)ST01_DEBRIS_PICTURES[0].y;
        corners[0].vx = corners[2].vx = -0x20;
        corners[1].vx = corners[3].vx = 0x20;
        corners[0].vy = corners[1].vy = -0x20;
        corners[2].vy = corners[3].vy = 0x20;
        corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = object->position.vz;
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        matrixSetRotationZ(&m.m, -object->swing);
        st01_setTranslation(m.m.t, &object->position);
        setModelMatrix(&m.m);
        shape.flags = 0;
        shape.corners[0] = &corners[0];
        shape.corners[1] = &corners[1];
        shape.corners[2] = &corners[2];
        shape.corners[3] = &corners[3];
        UV_BYTES(shape.uv0)[0] = u;
        UV_BYTES(shape.uv0)[1] = v;
        UV_BYTES(shape.uv1)[0] = u + 0xF;
        UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv2)[0] = u;
        UV_BYTES(shape.uv2)[1] = v + 0xF;
        UV_BYTES(shape.uv3)[0] = u + 0xF;
        UV_BYTES(shape.uv3)[1] = v + 0xF;
        shape.color = object->color;
        shape.tpage = 8;
        shape.clut = getClut(ST01_DEBRIS_CLUTS[0].x, (u16)ST01_DEBRIS_CLUTS[0].y);
        PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* By character: 1 or 0, the peak of its step puffs is 0x80 or 0x100. */
s32 ST01_STEP_PUFF_LOW_PEAKS[24] = { 1, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0 };

/* St01StepPuff's constructor: at position (y 0x4C) for side's fighter: its peak from the character, a random speed
 * and center, the corners a 0x100-wide line through the center. */
St01StepPuff *St01StepPuff_init(St01StepPuff *object, Fight *stage, VECTOR position, s32 side) {
    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_STEP_PUFF_VTABLE.entries;
    object->peak = ST01_STEP_PUFF_LOW_PEAKS[Fighter_getCharacter(Fight_getFighter(stage, side))];
    object->position.vx = position.vx;
    object->position.vy = 0x4C;
    object->position.vz = position.vz;
    object->frames = 0;
    object->state = 0;
    object->speed = (Fight_random(stage) & 3) + 0x3F;
    object->brightness = 0x80;
    object->rise = 0;
    object->center.vx = (Fight_random(stage) & 0xFF) - 0x80;
    object->center.vy = 0;
    object->center.vz = (Fight_random(stage) & 0xFF) - 0x80;
    object->corners[0].vx = object->corners[2].vx = object->center.vx - 0x80;
    object->corners[1].vx = object->corners[3].vx = object->center.vx + 0x80;
    object->corners[0].vy = object->corners[1].vy = object->corners[2].vy = object->corners[3].vy = object->center.vy;
    object->corners[0].vz = object->corners[1].vz = object->corners[2].vz = object->corners[3].vz = object->center.vz;
    object->peak = 0x100 - (object->peak << 7);
    return object;
}

/* St01StepPuff's destructor. */
void St01StepPuff_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_STEP_PUFF_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* Sets *distance to how far apart *a and *b are. */
static inline void setDistance(s16 *distance, s16 *a, s16 *b) {
    *distance = ABS(*a - *b);
}

/* St01StepPuff's tick: state 0 raises the top corners by speed until rise (the top's height above the center) reaches
 * peak; state 1 lowers them back while the left and right corners spread by speed and the brightness falls by a
 * quarter a frame, until rise is 0; state 2 deletes it. Frames count while it rises or spreads. The match depends on
 * rise set through setDistance (stored through its pointer, then read back) and on speed read after it in state 0
 * but before it in state 1. */
void St01StepPuff_tick(St01StepPuff *object) {
    s32 speed;

    switch (object->state) {
    case 0:
        setDistance(&object->rise, &object->center.vy, &object->corners[1].vy);
        speed = object->speed;
        object->corners[0].vy -= speed;
        object->corners[1].vy -= speed;
        if (object->rise < object->peak) {
            break;
        }
        object->rise = object->peak;
        object->brightness = 0x80;
        object->state++;
    case 1:
        speed = object->speed;
        setDistance(&object->rise, &object->center.vy, &object->corners[1].vy);
        object->corners[0].vy += speed;
        object->corners[1].vy += speed;
        object->corners[0].vx -= speed;
        object->corners[2].vx -= speed;
        object->corners[1].vx += speed;
        object->corners[3].vx += speed;
        object->brightness -= object->brightness >> 2;
        if (object->rise > 0) {
            break;
        }
        object->rise = 0;
        object->brightness = 0;
        object->state++;
    case 2:
        object->state++;
        entityDelete(&object->entity);
        return;
    }
    object->frames++;
}

/* A place in video memory, a halfword per coordinate: a picture's x is read unsigned (the u the texture's cell
 * starts at) and its y signed. */
typedef struct ShortVramPoint {
    /* 0x0 */ u16 x;
    /* 0x2 */ s16 y;
} ShortVramPoint;

/* A CLUT's place, both coordinates unsigned (getClut). */
typedef struct ShortVramClut {
    /* 0x0 */ u16 x;
    /* 0x2 */ u16 y;
} ShortVramClut;

/* Where St01StepPuff's three pictures and their CLUTs are in video memory. */
ShortVramPoint ST01_STEP_PUFF_PICTURES[3] = { { 0x220, 0x10 }, { 0x210, 0x10 }, { 0x200, 0x10 } };
ShortVramClut ST01_STEP_PUFF_CLUTS[3] = { { 0x200, 0xFD }, { 0x200, 0xFE }, { 0x200, 0xFC } };

void St01StepPuff_draw(St01StepPuff *object, Camera *camera);

/* Draws the puff's quad while it lives (its states 0 and 1): the 0x100-wide square of its corners at its position,
 * the picture its rise picks of the three and the CLUT there, grey by half its brightness. The match depends on
 * the uv and the picture's x held in halfwords (the game narrows u to 16 bits) and on u computed before the grey
 * (the game keeps u in $a1 and the grey in $v0). */
void St01StepPuff_draw(St01StepPuff *object, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    s32 index;
    s16 u;
    s16 v;
    u8 grey;

    if (object->state >= 2) {
        return;
    }
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    m.m.t[0] = object->position.vx;
    m.m.t[1] = object->position.vy;
    m.m.t[2] = object->position.vz;
    setModelMatrix(&m.m);
    shape.flags = 0;
    index = (object->peak - object->rise) / object->peak;
    if (index < 0) {
        index = 0;
    }
    shape.corners[0] = &object->corners[0];
    shape.corners[1] = &object->corners[1];
    shape.corners[2] = &object->corners[2];
    shape.corners[3] = &object->corners[3];
    shape.tpage = 0x28;
    shape.flags = SPRITE_SEMI_TRANS | 1;
    u = (ST01_STEP_PUFF_PICTURES[index].x - 0x200) * 4;
    grey = object->brightness >> 1;
    shape.color = grey | (grey << 8) | (grey << 16);
    v = ST01_STEP_PUFF_PICTURES[index].y;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv0)[1] = v;
    UV_BYTES(shape.uv1)[0] = u + 0x3F;
    UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv2)[1] = v + 0x3F;
    UV_BYTES(shape.uv3)[0] = u + 0x3F;
    UV_BYTES(shape.uv3)[1] = v + 0x3F;
    shape.clut = getClut(ST01_STEP_PUFF_CLUTS[index].x, ST01_STEP_PUFF_CLUTS[index].y);
    PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* By character: the ST01_PICTURES entry St01CharacterPicture shows for it (-1: none). */
extern const s32 ST01_CHARACTER_PICTURES[];
const s32 ST01_CHARACTER_PICTURES[24] = {
    0, 6, 1, 6, 3, 4, 0xA, -1,
    -1, 1, 9, 2, 8, 8, 7, 2,
    5, 3, 7, 4, 5, 0, -1, -1,
};

/* St01CharacterPicture's constructor: each side's picture from its character, its corners (a quad at x 0x9DE..0xAA8
 * slanting from z 0x297 to 0x25D, y -0x29B), the rest cleared and a random first wait below 0x20. */
St01CharacterPicture *St01CharacterPicture_init(St01CharacterPicture *object, Fight *stage) {
    s32 side;

    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_CHARACTER_PICTURE_VTABLE.entries;
    for (side = 0; side < 2; side++) {
        object->sidePictures[side] = ST01_CHARACTER_PICTURES[Fighter_getCharacter(Fight_getFighter(stage, side))];
    }
    object->corners[0].vx = object->corners[2].vx = 0x9DE;
    object->corners[1].vx = object->corners[3].vx = 0xAA8;
    object->corners[0].vy = object->corners[1].vy = object->corners[2].vy = object->corners[3].vy = -0x29B;
    object->corners[0].vz = object->corners[2].vz = 0x297;
    object->corners[1].vz = object->corners[3].vz = 0x25D;
    object->frames = 0;
    object->state = 0;
    object->stateFrames = 0;
    object->opening = 0;
    object->count = 0;
    object->picture = 0;
    object->wait = Fight_random(stage) & 0x1F;
    return object;
}

/* St01CharacterPicture's destructor. */
void St01CharacterPicture_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_CHARACTER_PICTURE_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* St01CharacterPicture's tick: waits a random time, opens the quad (opening 0x102), waits again, then closes it,
 * takes the other side's picture and starts over; the corners follow it. */
void St01CharacterPicture_tick(St01CharacterPicture *object, Fight *stage) {
    switch (object->state) {
    case 0:
        if (++object->stateFrames < object->wait) {
            break;
        }
        object->wait = Fight_random(stage) & 0xF;
        object->stateFrames = 0;
        object->state++;
    case 1:
        object->opening = 0x102;
        object->state++;
    case 2:
        if (++object->stateFrames < object->wait) {
            break;
        }
        object->stateFrames = 0;
        object->state++;
    case 3:
        object->opening = 0;
        object->wait = Fight_random(stage) & 0x1F;
        object->count++;
        object->picture = object->sidePictures[object->count & 1];
        object->opening = 0; /* cleared again after the call, as the game does */
        object->state = 0;
    }
    object->frames++;
    object->corners[0].vy = object->corners[1].vy = -0x29B - object->opening / 3;
    object->corners[2].vy = object->corners[3].vy = object->opening / 3 - 0x29B;
}

/* The center of the sphere used to test the character picture's visibility. */
extern const VECTOR D_800D3A9C = { 0xA43, -0x29B, 0x22E, 0x1000 };

/* A picture of St01CharacterPicture: its texture page, its place (u, v) in the page and its CLUT. */
typedef struct St01Picture {
    /* 0x00 */ VramPoint page;
    /* 0x08 */ s32 u;
    /* 0x0C */ s32 v;
    /* 0x10 */ VramPoint clut;
} St01Picture;

St01Picture ST01_PICTURES[2] = {
    { { 0x240, 0x100 }, 0, 0, { 0x240, 0x178 } },
    { { 0x260, 0x100 }, 0x80, 0, { 0x260, 0x178 } },
};

void St01CharacterPicture_draw(St01CharacterPicture *object, Camera *camera);
void St01CharacterPicture_draw(St01CharacterPicture *object, Camera *camera) {
    PolyFT4Shape shape;
    s32 index;
    u8 u;
    u8 v;

    shape.flags = 0;
    if (object->picture == -1) {
        return;
    }
    if (cameraIsSphereVisible(camera, (VECTOR *)&D_800D3A9C, 0x169) == 0) {
        return;
    }
    index = object->count & 1;
    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    shape.corners[0] = &object->corners[0];
    shape.corners[1] = &object->corners[1];
    shape.corners[2] = &object->corners[2];
    shape.corners[3] = &object->corners[3];
    shape.color = 0x808080;
    u = (u8)ST01_PICTURES[index].u;
    v = (u8)ST01_PICTURES[index].v;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv0)[1] = v;
    UV_BYTES(shape.uv1)[0] = u + 0x5F;
    UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv2)[1] = v + 0x77;
    UV_BYTES(shape.uv3)[0] = u + 0x5F;
    UV_BYTES(shape.uv3)[1] = v + 0x77;
    {
        u16 x = (u16)ST01_PICTURES[index].page.x;
        u16 y = (u16)ST01_PICTURES[index].page.y;

        shape.tpage = getTPage(0, 0, x, y);
    }
    {
        u16 cx = (u16)ST01_PICTURES[index].clut.x;
        u16 cy = (u16)ST01_PICTURES[index].clut.y;

        shape.clut = getClut(cx, cy);
    }
    shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS;
    PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.lastDrawn, camera->zShift);
}

/* St01FlappingQuads's constructor: both at (-0x900, -0x580, -0x200), the second (index 1) swaying the other way. */
St01FlappingQuads *St01FlappingQuads_init(St01FlappingQuads *object, Fight *owner, s32 index) {
    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_FLAPPING_QUADS_VTABLE.entries;
    object->position.vx = object->center.vx = -0x900;
    object->position.vy = object->center.vy = -0x580;
    object->position.vz = object->center.vz = -0x200;
    object->direction = (index == 0) ? -1 : 1;
    object->tilts[1] = 0;
    object->tilts[0] = 0;
    object->phase = Fight_random(owner);
    return object;
}

/* St01FlappingQuads's destructor. */
void St01FlappingQuads_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_FLAPPING_QUADS_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* St01FlappingQuads's tick: position sways around center by sines of the phase (x and z by direction, cut to 16 bits),
 * tilts follow a faster sine, and the phase steps. The match depends on the x and z sways reading the table directly
 * (lhu, then shifts) while the others go through getSin (lh). */
void St01FlappingQuads_tick(St01FlappingQuads *object) {
    s32 swayX;
    s32 swayZ;
    s32 swayY;
    s32 sine;

    sine = getSinInline(object->phase * 256) >> 2;
    swayY = getSinInline(object->phase * 32) >> 5;
    swayX = (COS_SIN_TABLE[(object->phase * 8) & 0xFFF].sin >> 2) * object->direction;
    swayZ = (COS_SIN_TABLE[(object->phase * 16) & 0xFFF].sin >> 2) * object->direction;
    object->tilts[0] = sine;
    object->tilts[1] = -sine;
    object->phase++;
    object->position.vy = object->center.vy + swayY;
    object->position.vx = object->center.vx + (s16)swayX;
    object->position.vz = object->center.vz + (s16)swayZ;
}

/* The corners of a St01FlappingQuads quad (pad 0x1000). */
SVECTOR ST01_FLAPPING_QUAD_CORNERS[4] = {
    { 0, -0x40, -0x20, 0x1000 },
    { 0, 0, -0x20, 0x1000 },
    { 0, -0x40, 0x20, 0x1000 },
    { 0, 0, 0x20, 0x1000 },
};

void St01FlappingQuads_draw(St01FlappingQuads *object, Camera *camera);
void St01FlappingQuads_draw(St01FlappingQuads *object, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    MATRIX *matrix;
    VECTOR *position;
    Camera *cam = camera;
    s32 i;

    shape.flags = 0;
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = 0xCF;
    UV_BYTES(shape.uv0)[1] = 0x10;
    UV_BYTES(shape.uv1)[0] = 0xC0;
    UV_BYTES(shape.uv1)[1] = 0x10;
    UV_BYTES(shape.uv2)[0] = 0xCF;
    UV_BYTES(shape.uv2)[1] = 0x2F;
    UV_BYTES(shape.uv3)[0] = 0xC0;
    UV_BYTES(shape.uv3)[1] = 0x2F;
    shape.tpage = 8;
    shape.clut = 0x3EE0;
    shape.corners[0] = &ST01_FLAPPING_QUAD_CORNERS[0];
    shape.corners[1] = &ST01_FLAPPING_QUAD_CORNERS[1];
    shape.corners[2] = &ST01_FLAPPING_QUAD_CORNERS[2];
    shape.corners[3] = &ST01_FLAPPING_QUAD_CORNERS[3];
    for (i = 0; i < 2; i++) {
        position = &object->position;
        if (cameraIsSphereVisible(cam, position, 0x5A)) {
            s32 x;
            s32 y;
            s32 z;

            matrix = &m.m;
            m.words[0] = 0x1000;
            m.words[1] = 0;
            m.words[2] = 0x1000;
            m.words[3] = 0;
            m.words[4] = 0x1000;
            m.words[5] = 0;
            m.words[6] = 0;
            m.words[7] = 0;
            matrixSetRotationY(matrix, (object->phase * 8) & 0xFF8);
            matrixRotateZ(matrix, object->tilts[i]);
            x = object->position.vx;
            y = position->vy;
            z = position->vz;
            m.m.t[0] = x;
            m.m.t[1] = y;
            m.m.t[2] = z;
            setModelMatrix(matrix);
            PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, cam->ot.slots, cam->zShift);
        }
    }
}

/* St01ObjectPuff's constructor. The position is a VECTOR passed by value (x and y in $a2 and $a3, z and the pad on
 * the stack, size after them as a u16), as in St01Debris_initAt. */
St01ObjectPuff *St01ObjectPuff_init(St01ObjectPuff *object, Fight *stage, VECTOR pos, u16 size) {
    s16 shift;
    s32 zOff;
    s32 yOff;

    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_OBJECT_PUFF_VTABLE.entries;
    object->frames = 0;
    object->state = 0;
    object->size = size;
    object->position.vx = pos.vx;
    object->scale = 0x1000 - (size << 8);
    shift = ((0x800 - pos.vz) >> 4) >> object->size;
    zOff = shift - 0x40;
    object->position.vz = pos.vz + zOff - (size << 7);
    yOff = shift + 0x140;
    object->position.vy = pos.vy + yOff - (size << 6);
    object->speed = (Fight_random(stage) & 3) + 0x3F;
    object->brightness = 0x80;
    object->rise = 0;
    object->corners[0].vx = object->corners[2].vx = -0x80;
    object->corners[1].vx = object->corners[3].vx = 0x80;
    object->corners[0].vy = object->corners[1].vy = object->corners[2].vy = object->corners[3].vy = 0;
    object->corners[0].vz = object->corners[1].vz = object->corners[2].vz = object->corners[3].vz = 0;
    return object;
}


/* St01ObjectPuff's destructor. */
void St01ObjectPuff_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_OBJECT_PUFF_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

void St01ObjectPuff_tick(St01ObjectPuff *object, s32 arg);
void St01ObjectPuff_tick(St01ObjectPuff *object, s32 arg) {
    s32 speed;

    switch (object->state) {
    case 0: {
        u16 vy = object->corners[1].vy;
        s32 absY = ((s16)vy > 0) ? vy : -vy;
        object->rise = absY;
        speed = object->speed;
        object->corners[0].vy -= speed;
        object->corners[1].vy = vy - speed;
        if (object->rise < 0x100) {
            break;
        }
        object->rise = 0x100;
        object->brightness = 0x80;
        object->state++;
    }
    case 1: {
        u16 vy;
        s32 absY;

        speed = object->speed;
        vy = object->corners[1].vy;
        absY = ((s16)vy > 0) ? vy : -vy;
        object->rise = absY;
        object->corners[1].vy = vy + speed;
        object->corners[0].vy += speed;
        object->corners[0].vx -= speed;
        object->corners[2].vx -= speed;
        object->corners[1].vx += speed;
        object->corners[3].vx += speed;
        object->brightness -= object->brightness >> 2;
        if (object->rise > 0) {
            break;
        }
        object->rise = 0;
        object->brightness = 0;
        object->state++;
    }
    case 2:
        object->state++;
        entityDelete(&object->entity);
        return;
    }
    object->frames++;
}

/* Where St01ObjectPuff's three pictures and their CLUTs are in video memory. */
VramPoint ST01_OBJECT_PUFF_PICTURES[3] = { { 0x220, 0x10 }, { 0x210, 0x10 }, { 0x200, 0x10 } };
VramPoint ST01_OBJECT_PUFF_CLUTS[3] = { { 0x200, 0xFD }, { 0x200, 0xFE }, { 0x200, 0xFC } };

/* Draw the puff as four camera-tested quads. The first row's two quads turn a quarter turn in
 * opposite directions. The match depends on the local copy of the camera, reading brightness
 * between u and v, and using the same temporary for the rotation and the packed colour. */
void St01ObjectPuff_draw(St01ObjectPuff *object, Camera *camera) {
    MatrixWords m;
    VECTOR sphere;
    PolyFT4Shape shape;
    s32 row;
    s32 column;
    s32 index;
    s32 grey;
    s16 offY;
    MATRIX *matrix;
    s16 u;
    s16 v;
    Camera *cam = camera;

    if (object->state >= 2) {
        return;
    }
    shape.flags = 0;
    index = (0x100 - object->rise) >> 8;
    if (index < 0) {
        index = 0;
    }
    offY = (s16)(0x80 - object->size * 0x20);
    u = ((u16)ST01_OBJECT_PUFF_PICTURES[index].x - 0x200) * 4;
    grey = object->brightness >> 1;
    v = ST01_OBJECT_PUFF_PICTURES[index].y;
    for (row = 0; row < 2; row++) {
        for (column = 0; column < 2; column++) {
            s32 angle = 0;

            if (row == 0) {
                angle = -0x400;
                if (column != 0) {
                    angle = 0x400;
                }
            }
            sphere.vx = object->position.vx + column * 0x100 - 0x80;
            sphere.vy = object->position.vy + row * offY;
            sphere.vz = object->position.vz - row * offY;
            if (cameraIsSphereVisible(cam, &sphere, 0x16A)) {
                s32 value;

                matrix = &m.m;
                m.words[0] = ONE;
                m.words[1] = 0;
                m.words[2] = ONE;
                m.words[3] = 0;
                m.words[4] = ONE;
                m.words[5] = 0;
                m.words[6] = 0;
                m.words[7] = 0;
                value = angle;
                matrixSetRotationZ(matrix, value);
                matrixScale(matrix, object->scale, object->scale, object->scale);
                m.m.t[0] = sphere.vx;
                m.m.t[1] = sphere.vy;
                m.m.t[2] = sphere.vz;
                setModelMatrix(matrix);
                value = grey | (grey << 8) | (grey << 16);
                shape.corners[0] = &object->corners[0];
                shape.corners[1] = &object->corners[1];
                shape.corners[2] = &object->corners[2];
                shape.corners[3] = &object->corners[3];
                shape.color = value;
                UV_BYTES(shape.uv0)[0] = u;
                UV_BYTES(shape.uv0)[1] = v;
                UV_BYTES(shape.uv1)[0] = u + 0x3F;
                UV_BYTES(shape.uv1)[1] = v;
                UV_BYTES(shape.uv2)[0] = u;
                UV_BYTES(shape.uv2)[1] = v + 0x3F;
                UV_BYTES(shape.uv3)[0] = u + 0x3F;
                UV_BYTES(shape.uv3)[1] = v + 0x3F;
                shape.tpage = 0x28;
                shape.clut = getClut(ST01_OBJECT_PUFF_CLUTS[index].x, ST01_OBJECT_PUFF_CLUTS[index].y);
                shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
                PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, cam->ot.slots, cam->zShift);
            }
        }
    }
}

/* St01Flyer's constructor: at start, in a random direction and with a random timer. */
St01Flyer *St01Flyer_init(St01Flyer *object, Fight *owner, Vec3 *start) {
    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_FLYER_VTABLE.entries;
    object->owner = owner;
    /* The match depends on a store in each arm (a ternary puts the value in another register). */
    if ((Fight_random(owner) & 1) == 0) {
        object->direction = -1;
    } else {
        object->direction = 1;
    }
    object->position.vx = start->vx;
    object->position.vy = object->baseY = start->vy;
    object->position.vz = start->vz;
    object->timer = Fight_random(owner);
    object->state = 0;
    object->frame = 0;
    object->speed = 0;
    return object;
}

/* St01Flyer's destructor. */
void St01Flyer_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_FLYER_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

void St01Flyer_tick(St01Flyer *object, s32 arg);
void St01Flyer_tick(St01Flyer *object, s32 arg) {
    Vec3 delta;
    s32 side;
    s16 offset;
    s16 negOffset;

    switch (object->state) {
    case 0:
        if (object->timer & 0x40) {
            break;
        }
        object->state = 1;
    case 1:
        offset = st01_abs16(sineOf(object->timer * 32) >> 7);
        negOffset = -offset;
        object->position.vy = object->baseY + negOffset;
        object->frame = ((object->timer + 2) >> 1) & 1;
        object->position.vx += object->direction * 2;
        if (object->timer & 0x40) {
            object->direction = -object->direction;
            object->state = 0;
        }
        break;
    case 2:
        object->frame = object->timer & 1;
        object->speed += object->direction;
        object->position.vy -= st01_abs16(object->speed) >> 1;
        object->position.vx += object->speed;
        if (object->position.vy >= -0xFFF) {
            break;
        }
        object->state++;
    case 3:
        entityDelete(&object->entity);
        return;
    }
    if (object->state < 2) {
        for (side = 0; side < 2; side++) {
            VECTOR *pos = (VECTOR *)(side * 16 + (u32)object->owner);
            s32 dx;
            s32 dy;
            s32 dz;

            pos = (VECTOR *)((u8 *)pos + 0xF94);
            delta = object->position;
            dx = pos->vx;
            dy = pos->vy;
            dz = pos->vz;
            delta.vx -= dx;
            pos = (VECTOR *)&delta;
            delta.vy -= dy;
            delta.vz -= dz;
            if (vecGetLength(pos) < 0x100) {
                object->state = 2;
            }
        }
    }
    object->timer++;
}

/* The corners of the flyer's quad, relative to its position. */
extern const SVECTOR D_800D3AAC[4] = {
    { -0x20, -0x40, 0, 0x1000 },
    { 0x20, -0x40, 0, 0x1000 },
    { -0x20, 0, 0, 0x1000 },
    { 0x20, 0, 0, 0x1000 },
};

/* Where St01Flyer's two pictures are in video memory. */
VramPoint ST01_FLYER_PICTURES[2] = { { 0x238, 0x10 }, { 0x238, 0x20 } };

/* Draws St01Flyer's sprite as a quad at its position when it is in view: the frame picks the picture in
 * ST01_FLYER_PICTURES, its u flipped by the direction. */
void St01Flyer_draw(St01Flyer *object, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    u16 u;
    u16 v;

    shape.flags = 0;
    if (cameraIsSphereVisible(camera, (VECTOR *)&object->position, 0x5A)) {
        shape.color = 0x808080;
        u = ((u16)ST01_FLYER_PICTURES[object->frame].x - 0x200) * 4;
        v = (u16)ST01_FLYER_PICTURES[object->frame].y;
        if (object->direction > 0) {
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv1)[0] = u + 0xF;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv3)[0] = u + 0xF;
        } else {
            UV_BYTES(shape.uv0)[0] = u + 0xF;
            UV_BYTES(shape.uv1)[0] = u;
            UV_BYTES(shape.uv2)[0] = u + 0xF;
            UV_BYTES(shape.uv3)[0] = u;
        }
        UV_BYTES(shape.uv0)[1] = v;
        UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv2)[1] = v + 0xF;
        UV_BYTES(shape.uv3)[1] = v + 0xF;
        shape.tpage = 8;
        shape.clut = 0x3DA0;
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        st01_setTranslation(m.m.t, &object->position);
        setModelMatrix(&m.m);
        shape.corners[0] = &D_800D3AAC[0];
        shape.corners[1] = &D_800D3AAC[1];
        shape.corners[2] = &D_800D3AAC[2];
        shape.corners[3] = &D_800D3AAC[3];
        PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
    }
}

/* St01SwayQuad's constructor: the owner, a copy of the position, the angle from *angle and the kind
 * (StageNature_startRound passes a table entry's position and the u16 at its 0xC). */
St01SwayQuad *St01SwayQuad_init(St01SwayQuad *object, Fight *owner, Vec3 *position, u16 *angle, s16 kind) {
    s32 x, y, z;

    entityInit(&object->entity, 0);
    object->entity.vtable = &ST01_SWAY_QUAD_VTABLE.entries;
    object->owner = owner;
    object->kind = kind;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    object->position.vx = x;
    object->position.vy = y;
    object->position.vz = z;
    object->angle = *angle;
    object->unk30 = 0x1000;
    object->frames = 0;
    return object;
}

/* St01SwayQuad's destructor. */
void St01SwayQuad_destroy(Entity *entity, s32 flags) {
    entity->vtable = &ST01_SWAY_QUAD_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* St01SwayQuad's tick: counts the frames. */
void St01SwayQuad_tick(St01SwayQuad *object) {
    object->frames++;
}

/* Each row is copied as four aligned words. */
struct St01SwayRow {
    SVECTOR left;
    SVECTOR right;
} __attribute__((aligned(4)));

/* The two sizes of swaying quad, their pictures and their CLUTs. */
extern const St01SwayRow ST01_SWAY_LARGE[2] = {
    { { -0xC0, -0x180, 0, 0x1000 }, { 0xC0, -0x180, 0, 0x1000 } },
    { { -0xC0, 0, 0, 0x1000 }, { 0xC0, 0, 0, 0x1000 } },
};

extern const St01SwayRow ST01_SWAY_SMALL[2] = {
    { { -0x80, -0x100, 0, 0x1000 }, { 0x80, -0x100, 0, 0x1000 } },
    { { -0x80, 0, 0, 0x1000 }, { 0x80, 0, 0, 0x1000 } },
};

extern const DVECTOR ST01_SWAY_PICTURES[2] = { { 0x200, 0x50 }, { 0x210, 0x50 } };
extern const DVECTOR ST01_SWAY_CLUTS[2] = { { 0x200, 0xF9 }, { 0x200, 0xF8 } };

/* Orient the quad about y and shift its top edge by the stage's sway plus a sine. The match depends on
 * copying each row through a local source pointer and on the picture table being const. */
void St01SwayQuad_draw(St01SwayQuad *object, Camera *camera) {
    St01SwayRow rows[2];
    MatrixWords m;
    PolyFT4Shape shape;
    u16 u;
    u16 v;
    s16 sway;
    s32 kind;
    Vec3 *position = &object->position;

    if (cameraIsSphereVisible(camera, (VECTOR *)position, 0x100)) {
        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        kind = object->kind;
        u = ((u16)ST01_SWAY_PICTURES[kind].vx - 0x200) * 4;
        v = (u16)ST01_SWAY_PICTURES[kind].vy;
        matrixSetRotationY(&m.m, object->angle);
        st01_setTranslation(m.m.t, position);
        setModelMatrix(&m.m);
        shape.flags = 0;
        shape.color = 0x808080;
        if (kind == 0) {
            const St01SwayRow *src = ST01_SWAY_SMALL;

            rows[0] = src[0];
            rows[1] = src[1];
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv0)[1] = v;
            UV_BYTES(shape.uv1)[0] = u + 0x3F;
            UV_BYTES(shape.uv1)[1] = v;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv2)[1] = v + 0x3F;
            UV_BYTES(shape.uv3)[0] = u + 0x3F;
            UV_BYTES(shape.uv3)[1] = v + 0x3F;
        } else {
            const St01SwayRow *src = ST01_SWAY_LARGE;

            rows[0] = src[0];
            rows[1] = src[1];
            UV_BYTES(shape.uv0)[0] = u;
            UV_BYTES(shape.uv0)[1] = v;
            UV_BYTES(shape.uv1)[0] = u + 0x1F;
            UV_BYTES(shape.uv1)[1] = v;
            UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv2)[1] = v + 0x1F;
            UV_BYTES(shape.uv3)[0] = u + 0x1F;
            UV_BYTES(shape.uv3)[1] = v + 0x1F;
        }
        sway = ((StageNature *)object->owner)->swayX + (COS_SIN_TABLE[(object->frames * 32) & 0xFFF].sin >> 6);
        shape.corners[0] = &rows[0].left;
        shape.corners[1] = &rows[0].right;
        shape.corners[2] = &rows[1].left;
        shape.corners[3] = &rows[1].right;
        shape.tpage = 8;
        shape.clut = getClut(ST01_SWAY_CLUTS[kind].vx, ST01_SWAY_CLUTS[kind].vy);
        rows[0].left.vx += sway;
        rows[0].right.vx += sway;
        PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* StageHit's destructor: CollisionOwner's, inlined. */
void StageHit_destroy(CollisionOwner *owner, s32 flags) {
    owner->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(owner);
    }
}

/* Sets the hit's knockback, reading all three components before writing any (as vecCopy does). */
void StageHit_setKnockback(StageHit *hit, Vec3 *knockback) {
    s32 x, y, z;

    x = knockback->vx;
    y = knockback->vy;
    z = knockback->vz;
    hit->knockback.vx = x;
    hit->knockback.vy = y;
    hit->knockback.vz = z;
}

/* the virtual tables */
const EntityVtableData ST01_SWAY_QUAD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01SwayQuad_tick),
        VTABLE_ENTRY(0, St01SwayQuad_draw),
        VTABLE_ENTRY(0, St01SwayQuad_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_FLYER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01Flyer_tick),
        VTABLE_ENTRY(0, St01Flyer_draw),
        VTABLE_ENTRY(0, St01Flyer_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_OBJECT_PUFF_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01ObjectPuff_tick),
        VTABLE_ENTRY(0, St01ObjectPuff_draw),
        VTABLE_ENTRY(0, St01ObjectPuff_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_FLAPPING_QUADS_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01FlappingQuads_tick),
        VTABLE_ENTRY(0, St01FlappingQuads_draw),
        VTABLE_ENTRY(0, St01FlappingQuads_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_CHARACTER_PICTURE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01CharacterPicture_tick),
        VTABLE_ENTRY(0, St01CharacterPicture_draw),
        VTABLE_ENTRY(0, St01CharacterPicture_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_STEP_PUFF_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01StepPuff_tick),
        VTABLE_ENTRY(0, St01StepPuff_draw),
        VTABLE_ENTRY(0, St01StepPuff_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_DEBRIS_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01Debris_tick),
        VTABLE_ENTRY(0, St01Debris_draw),
        VTABLE_ENTRY(0, St01Debris_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_FOOT_QUADS_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01FootQuads_tick),
        VTABLE_ENTRY(0, St01FootQuads_draw),
        VTABLE_ENTRY(0, St01FootQuads_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_RISING_QUADS_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01RisingQuads_tick),
        VTABLE_ENTRY(0, St01RisingQuads_draw),
        VTABLE_ENTRY(0, St01RisingQuads_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_HOVER_QUAD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01HoverQuad_tick),
        VTABLE_ENTRY(0, St01HoverQuad_draw),
        VTABLE_ENTRY(0, St01HoverQuad_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_PULSE_GRID_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01PulseGrid_tick),
        VTABLE_ENTRY(0, St01PulseGrid_draw),
        VTABLE_ENTRY(0, St01PulseGrid_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_PULSE_SQUARE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01PulseSquare_tick),
        VTABLE_ENTRY(0, St01PulseSquare_draw),
        VTABLE_ENTRY(0, St01PulseSquare_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST01_FALLING_OBJECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St01FallingObject_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St01FallingObject_destroy),
    },
    VTABLE_END,
};

const VtableEntry STAGE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageHit_apply),
    VTABLE_ENTRY(0, StageHit_destroy),
    VTABLE_END,
};
/* the US version overrides isFallen and updateCamera */
const VtableEntry STAGE_NATURE_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageNature_startRound),
    VTABLE_ENTRY(0, StageNature_tick),
    VTABLE_ENTRY(0, Fight_createController),
    VTABLE_ENTRY(0, StageNature_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, Fight_prepareNextRound),
    VTABLE_ENTRY(0, StageNature_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, Fight_createNodeEntity),
#if VERSION_US
    VTABLE_ENTRY(0, StageNature_isFallen),
    VTABLE_ENTRY(0, StageNature_updateCamera),
#else
    VTABLE_ENTRY(0, Fight_isFallen),
    VTABLE_ENTRY(0, Fight_updateCamera),
#endif
    VTABLE_ENTRY(0, StageNature_destroy),
    VTABLE_END,
};

EXTERN_C_END
