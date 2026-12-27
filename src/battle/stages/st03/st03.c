#include "common.h"
#include "strings.h"
#include "gte.h"
#include "battle/game.h"
#include "battle/game_classes.h"
#include "battle/stage_objects.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/display.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/gfx/prim/alloc_dr_load.h"
#include "engine/gfx/prim/alloc_poly_f3.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim/build_poly_f4.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/scene_graph.h"
#include "engine/gfx/sprite.h"
#include "engine/math/block_copy.h"
#include "engine/math/matrix.h"
#include "engine/math/vector.h"
#include "engine/math/sin_cos.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"

/* Arena 3's stage, "Shrine" in STAGE_NAMES (StageShrine_init, virtual table STAGE_SHRINE_VTABLE): a Fight whose
 * scenery has lifts, falling blocks, bolt sources and an animated palette. */
typedef struct StageShrine {
    /* 0x000 */ Fight base;
    /* 0xD38 */ MeshSceneLink collisionLink; /* lines of the arena itself, in COLLISION_LINKS (StageShrine_init) */
    /* 0xD50 */ s32 phase; /* the scenery's ST03_PHASE_* (StageShrine_tickScenery); past ST03_PHASE_LIT the lifts
                            * move out (St03Lift_moveOffset) */
    /* 0xD54 */ u32 phaseTimer; /* frames in the waiting phases */
    /* 0xD58 */ s32 brightness; /* 0x80, stepped down by 4 to 0x20 and back (StageShrine_tickScenery); the scenery
                                 * entities shade by it */
    /* 0xD5C */ s32 ticks;
    /* 0xD60 */ Sprite sprite; /* the 0xA0 by 0xAE TIM image at (0x240, 0) of VRAM, dithered */
    /* 0xD78 */ Group group; /* drawn by St03GroupDrawer (st03_drawGroup) */
} StageShrine;

/* The scenery's phases (StageShrine.phase), in the order StageShrine_tickScenery steps them. */
enum {
    ST03_PHASE_LIT,        /* 0x200 frames at full brightness */
    ST03_PHASE_DIMMING,    /* the brightness falls by 4 to 0x20 */
    ST03_PHASE_DARK,       /* 0x50 frames */
    ST03_PHASE_STRIKES,    /* 0xB4 frames: St03Pillars every 8 ticks, the bolt sources' St03Strikes */
    ST03_PHASE_AFTER,      /* 0x50 frames */
    ST03_PHASE_BRIGHTENING /* the brightness rises by 4 back to 0x80 */
};

/* The entity that draws the stage's group (St03GroupDrawer_draw). */
typedef struct St03GroupDrawer {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageShrine *stage;
} St03GroupDrawer;

/* A bolt source (St03BoltSource_init, made by StageShrine_createNodeEntity for nodes 0, 5 and 6): one node of a mesh
 * scene that hops between ST03_BOLT_POINTS, then shakes and spawns St03Strikes in the strike phase. */
typedef struct St03BoltSource {
    /* 0x00 */ Entity entity;
    /* 0x18 */ MeshScene *meshScene;
    /* 0x1C */ s32 node;
    /* 0x20 */ Mesh *mesh;         /* the node's mesh, put at position turned by roll */
    /* 0x24 */ VECTOR position;    /* only x, y and z set */
    /* 0x34 */ VECTOR target; /* x, y and z of ST03_BOLT_POINTS[point] */
    /* 0x44 */ s32 point;     /* an index into ST03_BOLT_POINTS */
    /* 0x48 */ s32 hop;       /* an angle: the height is half its sine while it moves to target */
    /* 0x4C */ s32 roll;      /* the mesh's turn about z */
    /* 0x50 */ s32 timer;
    /* 0x54 */ s32 state;
    /* 0x58 */ s32 strikeDelay; /* 0x20-frame steps left before the next St03Strike */
} St03BoltSource;

extern const EntityVtableData ST03_GROUP_DRAWER_VTABLE;

void st03_drawScenery(StageShrine *this);

/* the virtual tables the functions below install, and the data they read */
extern const EntityVtableData ST03_MESH_MOVER_VTABLE;

extern const VtableEntry STAGE_SHRINE_VTABLE[];

/* An arena collision line as the stage defines it: its ends. */
typedef struct St03LineEnds {
    /* 0x0 */ DVECTOR from;
    /* 0x4 */ DVECTOR to;
} St03LineEnds;

extern TerrainLine ST03_TERRAIN_LINES[2];
extern const RECT ST03_SPRITE_CLUT_RECT; /* the sprite's CLUT: 256 by 1 at (0, 0x1E0) */
extern const RECT ST03_SPRITE_IMAGE_RECT; /* its pixels: 0xA0 by 0xAE at (0x240, 0) */

/* The overlay is one object: its .rodata is the functions' data in their order (the C's jump tables among it), then
 * the virtual tables (at the end of the file) */

/* The endpoints of the arena's left and right walls. */
const St03LineEnds ST03_TERRAIN_LINE_ENDS[2] = {
    { { -0x504, 0x2000 }, { -0x504, 0 } },
    { { 0x3FC, 0 }, { 0x3FC, 0x2000 } },
};

const RECT ST03_SPRITE_CLUT_RECT = { 0, 0x1E0, 0x100, 1 };
const RECT ST03_SPRITE_IMAGE_RECT = { 0x240, 0, 0xA0, 0xAE };

/* Constructs the stage: Fight, with virtual table STAGE_SHRINE_VTABLE, its sprite, its group, its two collision
 * lines (the walls at x -0x504 and 0x3FC), built from ST03_TERRAIN_LINE_ENDS and linked into COLLISION_LINKS, and the
 * sprite's image already in VRAM, dithered. */
StageShrine *StageShrine_init(StageShrine *this) {
    TIM_IMAGE tim;
    s32 i;

    Fight_init(&this->base);
    this->base.vtable = STAGE_SHRINE_VTABLE;
    this->collisionLink.link.next = &this->collisionLink.link;
    this->collisionLink.link.prev = &this->collisionLink.link;
    spriteInit(&this->sprite);
    groupInit(&this->group);
    for (i = 0; i < 2; i++) {
        initTerrainLine(&ST03_TERRAIN_LINES[i], &ST03_TERRAIN_LINE_ENDS[i].from, &ST03_TERRAIN_LINE_ENDS[i].to);
    }
    /* MeshSceneLink.lines is typed by the engine's own lines; the stage's are TerrainLines */
    addCollisionLink(&this->collisionLink, (s32 *)ST03_TERRAIN_LINES, 2);
    tim.mode = 9; /* 8-bit, with a CLUT */
    tim.crect = (RECT *)&ST03_SPRITE_CLUT_RECT; /* TIM_IMAGE takes its rects as non-const */
    tim.prect = (RECT *)&ST03_SPRITE_IMAGE_RECT;
    spriteSetTim(&this->sprite, &tim, 0);
    this->sprite.flags |= SPRITE_DITHER;
    return this;
}

/* The stage's animated palette (St03PaletteLoad_init, virtual table ST03_PALETTE_LOAD_VTABLE, made by
 * StageShrine_startRound): twenty colour words and one more, all cleared. */
typedef struct St03PaletteLoad {
    /* 0x00 */ Entity entity;
    /* 0x18 */ union {
        s32 words[20];   /* cleared and uploaded as words */
        u16 colors[40];  /* 15-bit colours, worked out each tick */
    } palette;
    /* 0x68 */ s32 frames;
} St03PaletteLoad;

/* A scroller (St03Scroller_init, virtual table ST03_SCROLLER_VTABLE): quads moving left at a position, wrapping; the
 * fast scroller (St03FastScroller_init, ST03_FAST_SCROLLER_VTABLE) derives from it. */
typedef struct St03Scroller {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ u8 unk24[0x2C - 0x24];
    /* 0x2C */ s32 speed;     /* how far it moves left each tick: 4 plus a 256th of how far it is in front of
                               * z 0x1000 */
    /* 0x30 */ u8 brightness; /* the stage's, each tick: the quad's grey */
} St03Scroller;

extern const EntityVtableData ST03_SCROLLER_VTABLE;

extern const EntityVtableData ST03_FAST_SCROLLER_VTABLE;

St03Scroller *St03Scroller_init(St03Scroller *this, Vec3 *pos);
St03PaletteLoad *St03PaletteLoad_init(St03PaletteLoad *this);

/* Constructs a scroller at pos (St03Scroller_init). The game passes pos through an inline parameter, as
 * st03_initFastScroller does: its copy is the register the game keeps &pos in for every later call. */
static inline St03Scroller *st03_initScroller(St03Scroller *this, Vec3 *pos) {
    return St03Scroller_init(this, pos);
}

/* Constructs a St03FastScroller at pos: a St03Scroller with virtual table ST03_FAST_SCROLLER_VTABLE, moving twice as
 * fast; the body of St03FastScroller_init, which StageShrine_startRound inlines. */
static inline St03Scroller *st03_initFastScroller(St03Scroller *this, Vec3 *pos) {
    St03Scroller_init(this, pos);
    this->entity.vtable = &ST03_FAST_SCROLLER_VTABLE.entries;
    this->speed *= 2;
    return this;
}

extern const ItemSpawnPoint ST03_ITEM_SPAWN_POINTS[];

/* Starts a round: the base's start and node entities, no background, the arena's bounds, the animated palette, the
 * lifts lowered and the scenery at full brightness, three scrolling entities (one in front, two behind) and two
 * faster ones far behind on either side, then the item spawner (three items at most). The match depends on each
 * scroller in a local of its own block, allocated before its position is set. */
void StageShrine_startRound(StageShrine *this) {
    Vec3 pos;

    Fight_startRound(&this->base);
    Fight_createNodeEntities(&this->base);
    this->base.hasBackground = 0;
    Fight_setBounds(&this->base, -0xC80, 0xB80, -0x2000, -0x80, -0x300);
    Fight_addStageEntity(&this->base, &St03PaletteLoad_init(entityOperatorNew(sizeof(St03PaletteLoad)))->entity);
    this->phase = ST03_PHASE_LIT;
    this->phaseTimer = 0;
    this->brightness = 0x80;
    this->ticks = 0;
    {
        St03Scroller *scroller = entityOperatorNew(sizeof(St03Scroller));

        pos.vx = 0;
        pos.vy = -0x1F6;
        pos.vz = -0x3C0;
        Fight_addEntity(&this->base, &st03_initScroller(scroller, &pos)->entity);
    }
    {
        St03Scroller *scroller = entityOperatorNew(sizeof(St03Scroller));

        pos.vx = 0;
        pos.vy = -0xB8;
        pos.vz = 0x51A;
        Fight_addStageEntity(&this->base, &st03_initScroller(scroller, &pos)->entity);
    }
    {
        St03Scroller *scroller = entityOperatorNew(sizeof(St03Scroller));

        pos.vx = 0;
        pos.vy = 0x26;
        pos.vz = 0xB43;
        Fight_addStageEntity(&this->base, &st03_initScroller(scroller, &pos)->entity);
    }
    {
        St03Scroller *scroller = entityOperatorNew(sizeof(St03Scroller));

        pos.vx = -0x800;
        pos.vy = -0x100;
        pos.vz = 0x200;
        Fight_addStageEntity(&this->base, &st03_initFastScroller(scroller, &pos)->entity);
    }
    {
        St03Scroller *scroller = entityOperatorNew(sizeof(St03Scroller));

        pos.vx = 0x800;
        pos.vy = -0x180;
        pos.vz = 0x200;
        Fight_addStageEntity(&this->base, &st03_initFastScroller(scroller, &pos)->entity);
    }
    createItemSpawner(&this->base, ST03_ITEM_SPAWN_POINTS, 3);
}

/* A hit of the stage (St03Hit_init): game.bin's Hit has the same offsets, but not the same class: its 0x4 is a
 * character, where St03DropBlock_init stores 0x80001000, and its constructor takes the vector after the words. */
typedef struct St03Hit {
    /* 0x00 */ CollisionOwner base;
    /* 0x04 */ s32 damage; /* HIT_DAMAGE_MASK, with flags above it */
    /* 0x08 */ s32 kind;
    /* 0x0C */ s32 withEffect; /* St03Hit_apply gives the hit fighter a St03HitEffect_init entity */
    /* 0x10 */ Vec3 knockback;
} St03Hit;

/* A lift (St03Lift_init, made by StageShrine_createNodeEntity and derived by St03LiftPart): one node of a mesh
 * scene, put at position moved by offset every tick. */
typedef struct St03Lift {
    /* 0x00 */ Entity entity;
    /* 0x18 */ MeshScene *meshScene;
    /* 0x1C */ VECTOR position;    /* only x, y and z set */
    /* 0x2C */ VECTOR offset; /* the translation added to position */
    /* 0x3C */ s32 node;
} St03Lift; /* size 0x40 */

/* The class St03LiftPart_init constructs on St03Lift_init's entity (virtual table ST03_LIFT_PART_VTABLE, and
 * ST03_LIFT_PART_HIT_VTABLE for its St03Hit at 0x40), with a part at 0x60. */
typedef struct St03LiftPart {
    /* 0x00 */ St03Lift base;
    /* 0x40 */ St03Hit hit;
    /* 0x5C */ u8 unk5C[0x60 - 0x5C];
    /* 0x60 */ CollisionSphere part;
} St03LiftPart;

/* A screen (St03Screen_init, made by StageShrine_createNodeEntity for node 22): its mesh bobs at position, and its
 * draw puts a quad textured with the shown frame buffer in front, tinted by a hue that turns each tick. */
typedef struct St03Screen {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ s16 hue;        /* of the tint (convertHsvToRgb): 0x2C0, then 8 more a tick */
    /* 0x1E */ u8 saturation; /* 0x40 */
    /* 0x1F */ u8 value;      /* 0x80 */
    /* 0x20 */ VECTOR position;  /* its tick copies the four words, pad included */
    /* 0x30 */ s32 bob;     /* added to position.vy: the sine of frame, by 64 */
    /* 0x34 */ s32 frame;
} St03Screen; /* size 0x38 */

/* A spinner (St03Spinner_init, made by StageShrine_createNodeEntity for nodes 23-25), at position (StageMeshMover's
 * layout): the mesh turned about x and spun about y, scaled up in the dark phase and down after the strikes
 * (St03Spinner_tick). */
typedef struct St03Spinner {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ VECTOR position;
    /* 0x2C */ s32 scale; /* of the mesh: eases to 0x1000 in ST03_PHASE_DARK, to 0 in ST03_PHASE_AFTER */
    /* 0x30 */ s32 angle; /* about y */
    /* 0x34 */ s32 spin;  /* angle's step: 0x10, up to 0x60 once scale passes 0xC00, down to 0 in ST03_PHASE_AFTER */
} St03Spinner; /* size 0x38 */

/* A falling block (St03DropBlock_init, made by StageShrine_createNodeEntity for a node of a mesh scene): a St03Hit
 * at 0x18 and a CollisionSphere part at 0x38 for it, positions in 256ths, and a state (0xCC) its tick steps. */
typedef struct St03DropBlock {
    /* 0x00 */ Entity entity;
    /* 0x18 */ St03Hit hit;
    /* 0x34 */ u8 unk34[0x38 - 0x34];
    /* 0x38 */ CollisionSphere part;
    /* 0x80 */ Mesh *mesh;
    /* 0x84 */ MeshScene *meshScene;
    /* 0x88 */ s32 node;
    /* 0x8C */ VECTOR position;  /* in 256ths */
    /* 0x9C */ VECTOR home; /* the position at construction, in 256ths */
    /* 0xAC */ Fighter *riders[2]; /* their weights add to the entity's */
    /* 0xB4 */ s32 standFrames[2]; /* by side: 20 when it last stood on the block, counted down by
                                    * St03DropBlock_updateHit */
    /* 0xBC */ s32 speed;           /* the speed St03DropBlock_push keeps */
    /* 0xC0 */ s32 riddenFrames;    /* the ticks in a row with a rider (St03DropBlock_checkRiders) */
    /* 0xC4 */ s32 waitFrames;      /* a countdown of state 2 */
    /* 0xC8 */ s32 ticks;           /* counts the ticks from a random start: the mesh's tilt */
    /* 0xCC */ s32 state;
} St03DropBlock; /* size 0xD0 */

St03Lift *St03Lift_init(St03Lift *this, MeshScene *meshScene, s32 node, Vec3 *pos);
St03LiftPart *St03LiftPart_init(St03LiftPart *this, MeshScene *meshScene, s32 node, Vec3 *pos);
StageMeshMover *St03MeshMover_init(StageMeshMover *this, Mesh *mesh, Vec3 *pos);
St03Screen *St03Screen_init(St03Screen *this, Mesh *mesh, Vec3 *pos);
St03Spinner *St03Spinner_init(St03Spinner *this, Mesh *mesh, Vec3 *pos);
St03BoltSource *St03BoltSource_init(St03BoltSource *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos);
St03DropBlock *St03DropBlock_init(St03DropBlock *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos);
St03GroupDrawer *St03GroupDrawer_init(St03GroupDrawer *this, StageShrine *stage);

/* The `new` of each entity class StageShrine_createNodeEntity makes for a mesh: entityOperatorNew's memory, constructed
 * for the mesh (and its node) at pos. The match depends on pos passing through the inline's parameter, which puts its
 * address in a register before the allocation, as the game has it. */
static inline Entity *st03_newMeshMover(Mesh *mesh, Vec3 *pos) {
    return &St03MeshMover_init(entityOperatorNew(sizeof(StageMeshMover)), mesh, pos)->entity;
}

static inline Entity *st03_newScreen(Mesh *mesh, Vec3 *pos) {
    return &St03Screen_init(entityOperatorNew(sizeof(St03Screen)), mesh, pos)->entity;
}

static inline Entity *st03_newSpinner(Mesh *mesh, Vec3 *pos) {
    return &St03Spinner_init(entityOperatorNew(sizeof(St03Spinner)), mesh, pos)->entity;
}

static inline Entity *st03_newBoltSource(MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    return &St03BoltSource_init(entityOperatorNew(sizeof(St03BoltSource)), meshScene, node, mesh, pos)->entity;
}

static inline Entity *st03_newDropBlock(MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    return &St03DropBlock_init(entityOperatorNew(sizeof(St03DropBlock)), meshScene, node, mesh, pos)->entity;
}

/* The stage's override of Fight_createNodeEntity: node 26's mesh moves from the scene's list to the stage's own group
 * (drawn by a St03GroupDrawer, added to the entities); 18 is a lift and 17 a lift part, at (-0x80, -0x600 or -0x602,
 * 0); 19-20 get a St03MeshMover, 22 a St03Screen, 23-25 a St03Spinner, 0, 5 and 6 a St03BoltSource and 1-4 and 7-14
 * falling blocks, each at the node's world translation; 27 and 28 are hidden. Other nodes get no
 * entity. The match depends on each mesh case reading the translation into a matrix and x, y, z of its own block
 * (one-block pseudos, which local-alloc places as the game has them), with mesh shared by the whole function. */
Entity *StageShrine_createNodeEntity(StageShrine *this, s32 node, MeshScene *meshScene) {
    Mesh *mesh;
    Vec3 pos;

    switch (node) {
        case 26: {
            Mesh *grouped = meshScene->meshes[node];

            listRemove(&grouped->object.link);
            groupAddChild(&this->group, &grouped->object);
            Fight_addEntity(&this->base,
                            &St03GroupDrawer_init(entityOperatorNew(sizeof(St03GroupDrawer)), this)->entity);
            return NULL;
        }
        case 18: {
            St03Lift *lift = entityOperatorNew(sizeof(St03Lift));

            pos.vx = -0x80;
            pos.vy = -0x600;
            pos.vz = 0;
            return &St03Lift_init(lift, meshScene, node, &pos)->entity;
        }
        case 17: {
            St03LiftPart *part = entityOperatorNew(sizeof(St03LiftPart));

            pos.vx = -0x80;
            pos.vy = -0x602;
            pos.vz = 0;
            return &St03LiftPart_init(part, meshScene, node, &pos)->base.entity;
        }
        case 19:
        case 20: {
            MATRIX *matrix;
            s32 x, y, z;

            mesh = meshSceneGetMesh(meshScene, node);
            matrix = meshSceneGetWorldMatrix(meshScene, node);
            x = matrix->t[0];
            y = matrix->t[1];
            z = matrix->t[2];
            pos.vx = x;
            pos.vy = y;
            pos.vz = z;
            return st03_newMeshMover(mesh, &pos);
        }
        case 22: {
            MATRIX *matrix;
            s32 x, y, z;

            mesh = meshSceneGetMesh(meshScene, node);
            matrix = meshSceneGetWorldMatrix(meshScene, node);
            x = matrix->t[0];
            y = matrix->t[1];
            z = matrix->t[2];
            pos.vx = x;
            pos.vy = y;
            pos.vz = z;
            return st03_newScreen(mesh, &pos);
        }
        case 23:
        case 24:
        case 25: {
            MATRIX *matrix;
            s32 x, y, z;

            mesh = meshSceneGetMesh(meshScene, node);
            matrix = meshSceneGetWorldMatrix(meshScene, node);
            x = matrix->t[0];
            y = matrix->t[1];
            z = matrix->t[2];
            pos.vx = x;
            pos.vy = y;
            pos.vz = z;
            return st03_newSpinner(mesh, &pos);
        }
        case 0:
        case 5:
        case 6: {
            MATRIX *matrix;
            s32 x, y, z;

            mesh = meshSceneGetMesh(meshScene, node);
            matrix = meshSceneGetWorldMatrix(meshScene, node);
            x = matrix->t[0];
            y = matrix->t[1];
            z = matrix->t[2];
            pos.vx = x;
            pos.vy = y;
            pos.vz = z;
            return st03_newBoltSource(meshScene, node, mesh, &pos);
        }
        case 27:
        case 28:
            meshSceneHideNode(meshScene, node);
            return NULL;
        case 1:
        case 2:
        case 3:
        case 4:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14: {
            MATRIX *matrix;
            s32 x, y, z;

            mesh = meshSceneGetMesh(meshScene, node);
            matrix = meshSceneGetWorldMatrix(meshScene, node);
            x = matrix->t[0];
            y = matrix->t[1];
            z = matrix->t[2];
            pos.vx = x;
            pos.vy = y;
            pos.vz = z;
            return st03_newDropBlock(meshScene, node, mesh, &pos);
        }
    }
    return NULL;
}

/* A pillar (St03Pillar_init, virtual table ST03_PILLAR_VTABLE, made in the strike phase): a quad 0x2C0 high over a
 * point drifting toward its target (St03Pillar_draw), an St03Hit at 0x18 and its sphere, as high above the point as
 * height and as wide as life. */
typedef struct St03Pillar {
    /* 0x00 */ Entity entity;
    /* 0x18 */ St03Hit hit;
    /* 0x34 */ u8 unk34[0x38 - 0x34];
    /* 0x38 */ CollisionSphere sphere; /* CollisionSphere_init's class */
    /* 0x80 */ s32 ticks;
    /* 0x84 */ VECTOR position;
    /* 0x94 */ VECTOR target;
    /* 0xA4 */ s32 frame; /* 0..3 at random each tick: the 16-pixel column of the picture */
    /* 0xA8 */ s32 life;  /* the sphere's radius, 2 less per tick */
    /* 0xAC */ s32 height; /* closes on 0x300 by a 16th per tick; above 0x400 the sphere is left out */
    /* 0xB0 */ s32 timer;
} St03Pillar;

St03Pillar *St03Pillar_init(St03Pillar *this, StageShrine *stage, VECTOR *position);

/* The base's scenery tick, then, unless Fight_isPlayHeld, one step of the scenery's six phases (ST03_PHASE_*):
 * wait 0x200 frames, dim by 4 down to 0x20, wait 0x50, for 0xB4 frames a St03Pillar every 8 ticks at
 * (-0x80, -0x500, 0) unless the round is over, wait 0x50, brighten by 4 back to 0x80. The match depends on the
 * pillar's position built in one local and passed as a whole copy. */
void StageShrine_tickScenery(StageShrine *this) {
    Fight_tickScenery(&this->base);
    if (Fight_isPlayHeld(&this->base) != 0) {
        return;
    }
    switch (this->phase) {
        case ST03_PHASE_LIT:
            if (++this->phaseTimer >= 0x200) {
                this->phaseTimer = 0;
                this->phase = ST03_PHASE_DIMMING;
            }
            break;
        case ST03_PHASE_DIMMING:
            this->brightness -= 4;
            if (this->brightness <= 0x20) {
                this->phase = ST03_PHASE_DARK;
            }
            break;
        case ST03_PHASE_DARK:
            if (++this->phaseTimer > 0x50) {
                this->phaseTimer = 0;
                this->phase = ST03_PHASE_STRIKES;
            }
            break;
        case ST03_PHASE_STRIKES:
            if ((this->ticks & 7) == 0 && !Fight_isRoundOver(&this->base)) {
                VECTOR position;
                VECTOR offset;

                memset(&offset, 0, sizeof(offset));
                offset.vx = -0x80;
                offset.vy = -0x500;
                offset.pad = this->ticks >> 2;
                position = offset;
                Fight_addStageEntity(&this->base, NEW_ENTITY(sizeof(St03Pillar), St03Pillar_init, this, &position));
            }
            if (++this->phaseTimer > 0xB4) {
                this->phaseTimer = 0;
                this->phase = ST03_PHASE_AFTER;
            }
            break;
        case ST03_PHASE_AFTER:
            if (++this->phaseTimer > 0x50) {
                this->phaseTimer = 0;
                this->phase = ST03_PHASE_BRIGHTENING;
            }
            break;
        case ST03_PHASE_BRIGHTENING:
            this->brightness += 4;
            if (this->brightness >= 0x80) {
                this->phase = ST03_PHASE_LIT;
            }
            break;
    }
    this->ticks++;
}

/* projected for the scenery's screen height */
const SVECTOR ST03_SCENERY_POINT = { 0x80, 0x100, 0x1180, 0 };

/* The CLUT entries for the five cycling colours. */
const RECT D_800D38DC = { 0x200, 0xFC, 5, 1 };

/* The CLUT entries for the three colours that change hue. */
const RECT D_800D38E4 = { 0x201, 0xFD, 3, 1 };

/* The first run of pulsing colours in VRAM. */
const RECT D_800D38EC = { 0x200, 0xFA, 4, 1 };

/* The second run of pulsing colours in VRAM. */
const RECT D_800D38F4 = { 0x200, 0xFB, 3, 1 };

/* The last run of pulsing colours in VRAM. */
const RECT D_800D38FC = { 0x300, 0xFE, 5, 1 };

/* The CLUT entries shaded by the stage's brightness. */
const RECT D_800D3904 = { 0x300, 0xFF, 0x10, 1 };

/* The colours of entries 24-39 at full brightness. */
const CVECTOR D_800D390C[16] = {
    { 0xF8, 0xF0, 0xF0, 0 },
    { 0xE8, 0xD0, 0xD0, 0 },
    { 0xE0, 0xC0, 0xC0, 0 },
    { 0xD0, 0xB8, 0xB8, 0 },
    { 0xF8, 0xE0, 0xE8, 0 },
    { 0xF8, 0xF8, 0xF8, 0 },
    { 0xE8, 0xA8, 0xB0, 0 },
    { 0xC8, 0x98, 0xA0, 0 },
    { 0xF8, 0xB8, 0xC8, 0 },
    { 0xB8, 0x88, 0x90, 0 },
    { 0xF8, 0xB0, 0xB8, 0 },
    { 0xF8, 0xD8, 0xE0, 0 },
    { 0xD8, 0xA0, 0xA0, 0 },
    { 0xF8, 0xC8, 0xD0, 0 },
    { 0xE0, 0xA0, 0xA8, 0 },
    { 0xF8, 0xD0, 0xD8, 0 },
};

/* Brightness (HSV value) of the three colours that change hue. */
const u8 D_800D394C[4] = { 0xB0, 0xF7, 0xD3, 0 };

/* Bit 15 of each of the three colours that change hue. */
const u8 D_800D3950[4] = { 1, 0, 1, 0 };

/* Peak brightness (HSV value) of the pulsing colours at entries 10-23. */
const u8 D_800D3954[16] = {
    0x38, 0x4F, 0x71, 0x8F, 0x71, 0x9A, 0xB8, 0,
    0, 0x38, 0x71, 0x9A, 0xB8, 0, 0, 0,
};

/* One VRAM upload of St03PaletteLoad_draw, starting at a halfword offset
 * into the entity's colours and copying whole words. */
typedef struct St03PaletteUpload {
    /* 0x0 */ const RECT *rect;
    /* 0x4 */ s32 start;
    /* 0x8 */ s32 words;
} St03PaletteUpload;

/* The six uploads that put the animated colours in their CLUTs. */
const St03PaletteUpload ST03_PALETTE_LOADS[6] = {
    { &D_800D38DC, 0, 3 },
    { &D_800D38E4, 6, 2 },
    { &D_800D38EC, 10, 2 },
    { &D_800D38F4, 14, 2 },
    { &D_800D38FC, 18, 3 },
    { &D_800D3904, 24, 8 },
};

/* The corners of the quad St03Screen_draw textures with the shown frame. */
const SVECTOR ST03_SCREEN_CORNERS[4] = {
    { -0x280, -0x1A0, 0x40, 0 },
    { 0x280, -0x1A0, 0x40, 0 },
    { -0x280, 0x1A0, 0x40, 0 },
    { 0x280, 0x1A0, 0x40, 0 },
};

const VECTOR ST03_BOLT_POINTS[8] = {
    { -0xB00, -0xB00, 0, 0 },
    { -0xB00, -0x700, 0, 0 },
    { -0x8C0, -0x3C0, 0, 0 },
    { -0x600, -0x1C0, 0, 0 },
    { 0x440, -0x300, 0, 0 },
    { 0x800, -0x800, 0, 0 },
    { 0x380, -0xB00, 0, 0 },
    { -0x740, -0x800, 0, 0 },
};
const SVECTOR ST03_FAST_SCROLLER_CORNERS[4] = {
    { -0x369, -0x11A, 0, 0 },
    { 0x442, -0x11A, 0, 0 },
    { -0x369, 0x15C, 0, 0 },
    { 0x442, 0x15C, 0, 0 },
};

/* The left u and bottom v of each 16-pixel jitter line texture column. */
const u8 D_800D3A6C[7][4] = {
    { 0, 0, 0x3F, 0 },
    { 0x10, 0, 0x3F, 0 },
    { 0x20, 0, 0x3F, 0 },
    { 0x30, 0, 0x3F, 0 },
    { 0xC0, 0, 0x1F, 0 },
    { 0xD0, 0, 0x1F, 0 },
    { 0xE0, 0, 0x1F, 0 },
};

const SVECTOR ST03_HIT_EFFECT_CORNERS[4] = {
    { -0x1000, -0x1000, 0, 0 },
    { 0x1000, -0x1000, 0, 0 },
    { -0x1000, 0x1000, 0, 0 },
    { 0x1000, 0x1000, 0, 0 },
};

/* Initial center for the grid's row visibility tests, padded to the
 * first virtual table. */
const struct {
    /* 0x00 */ VECTOR center;
    /* 0x10 */ s32 pad;
} D_800D3AA8 = { { -0x1B00, 0, 0xC00, 0 }, 0 };

/* The base's Fight_drawWorld, then the stage's own part (st03_drawScenery). */
void StageShrine_drawWorld(void *this) {
    Fight_drawWorld(this);
    st03_drawScenery(this);
}


/* The smaller of a and b. */
static inline s32 min(s32 a, s32 b) {
    return a < b ? a : b;
}

/* The stage's own part of the world's draw, as st05's: the scenery's screen height is ST03_SCENERY_POINT's
 * projection. The sprite (0xAE high) goes 0x58 above it, shaded by the brightness; below the sprite a tile down to
 * the screen's bottom, and from the top of the screen to 0x2D below the sprite's top a sky band, light blue to dark
 * blue; their colours are the brightness scaled by fixed levels (/ 0x80). The match depends on red and blue reused
 * for the band's top colours (a variable set twice keeps its own register) and on min() as an inline (fold makes a
 * constant the second operand of a written-out MIN). */
void st03_drawScenery(StageShrine *this) {
    Camera *camera;
    u_long *ot;
    long screen;
    long depth;
    long flag;
    s16 top;
    s32 bottom;
    u8 grey;
    s32 brightness;
    s32 red;
    s32 green;
    s32 blue;
    s32 bottomRed;
    s32 bottomGreen;
    s32 bottomBlue;
    TILE *tile;
    POLY_G4 *band;

    camera = Fight_getCamera(&this->base);
    ot = camera->ot.firstDrawn;
    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    RotTransPers((SVECTOR *)&ST03_SCENERY_POINT, &screen, &depth, &flag); /* PsyQ takes it as non-const */
    grey = this->brightness;
    this->sprite.color = grey | (grey << 8) | (grey << 16);
    top = ((DVECTOR *)&screen)->vy - 0x58;
    this->sprite.y = top;
    PRIM_BUFFER_FREE = spriteDraw(&this->sprite, PRIM_BUFFER_FREE, ot);
    brightness = this->brightness;
    red = (brightness * 0xBC) >> 7;
    blue = (brightness * 0xD2) >> 7;
    green = (brightness * 0xD4) >> 7;
    tile = allocTile();
    setRGB0(tile, red, green, blue);
    setXY0(tile, 0, top + 0xAE);
    setWH(tile, SCREEN_WIDTH, 0x100 - top);
    AddPrim(ot, tile);
    red = (brightness * 0xA0) >> 7;
    blue = (brightness * 0xFF) >> 7;
    bottomRed = (brightness * 0x12) >> 7;
    bottomGreen = (brightness * 0x7A) >> 7;
    bottomBlue = (brightness * 0xC8) >> 7;
    band = allocPolyG4();
    setRGB0(band, red, red, blue);
    setRGB1(band, red, red, blue);
    setRGB2(band, bottomRed, bottomGreen, bottomBlue);
    setRGB3(band, bottomRed, bottomGreen, bottomBlue);
    bottom = top + 0x2D;
    setXY4(band, 0, 0, SCREEN_WIDTH, 0, 0, min(bottom, SCREEN_HEIGHT), SCREEN_WIDTH, min(bottom, SCREEN_HEIGHT));
    AddPrim(ot, band);
}

/* Draws the stage's group as camera sees it, then marks it to be worked out again. */
void st03_drawGroup(StageShrine *this, Camera *camera) {
    sceneObjectDrawInView(&this->group.object, camera);
    groupInvalidate(&this->group);
}

extern const EntityVtableData ST03_PALETTE_LOAD_VTABLE;

/* Constructs an St03PaletteLoad with everything cleared, the twenty words last first. */
St03PaletteLoad *St03PaletteLoad_init(St03PaletteLoad *this) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_PALETTE_LOAD_VTABLE.entries;
    for (i = 19; i >= 0; i--) {
        this->palette.words[i] = 0;
    }
    this->frames = 0;
    return this;
}

/* The five HSV colours St03PaletteLoad_tick cycles through colours 0-4, and a cleared sixth. */
HsvColor ST03_CYCLE_COLORS[6] = {
    { 0x2C0, 0xFF, 0x61 },
    { 0x2B7, 0xFF, 0x70 },
    { 0x2B3, 0xFF, 0x87 },
    { 0x2DA, 0xFF, 0xA8 },
    { 0x2D5, 0xFF, 0xB8 },
    { 0, 0, 0 },
};

/* The arena's two collision lines, built by StageShrine_init from ST03_TERRAIN_LINE_ENDS. */
TerrainLine ST03_TERRAIN_LINES[2] = { { 0 } };

static inline u16 rgbToColor(u8 r, u8 g, u8 b, u8 cd) {
    u16 color = r >> 3;
    color |= (g >> 3) << 5;
    color |= (b >> 3) << 10;
    color |= (cd & 0xFF) << 15;
    return color;
}

/* St03PaletteLoad's tick. Works out the 15-bit colours each frame in the four runs the loads upload
 * (ST03_PALETTE_LOADS): 0-4 cycle five HSV colours, 6-8 turn their hue with frames, 10-23 pulse their value on a
 * sine, 24-39 fade fixed colours by the stage's brightness. The match depends on the last run counting up (the
 * loop pass reverses it and makes the countdown), the u16 locals making the loop big enough that loop.c leaves the
 * 255 of 255 - rgb.r inside it, and the output pointer copy keeping the last run's colours in one register. */
void St03PaletteLoad_tick(St03PaletteLoad *this, s32 arg) {
    CVECTOR rgb;
    HsvColor *color;
    s32 i;
    s32 dim;
    s16 sin;
    u16 *dst;
    u16 *colors6 = &this->palette.colors[6];
    u16 *colors10 = &this->palette.colors[10];
    u16 *colors24 = &this->palette.colors[24];
    u8 brightness;
    CVECTOR *rgbPtr;

    i = 0;
    rgbPtr = &rgb;
    brightness = ((StageShrine *)arg)->brightness;
    dst = this->palette.colors;
    for (; i < 5; i++) {
        HsvColor *cycle = ST03_CYCLE_COLORS;

        color = &cycle[(u32)((-this->frames >> 1) + i) % 5];
        color->hue += 8;
        convertHsvToRgb(rgbPtr, color->hue, color->saturation, color->value);
        rgb.cd = 1;
        dst[i] = rgbToColor(rgb.r, rgb.g, rgb.b, rgb.cd);
    }
    dst = colors6;
    for (i = 0; i < 3; i++) {
        convertHsvToRgb(&rgb, this->frames << 3, 0x80, D_800D394C[i]);
        rgb.cd = D_800D3950[i];
        dst[i] = rgbToColor(rgb.r, rgb.g, rgb.b, rgb.cd);
    }
    rgb.cd = 1;
    dst = colors10;
    for (i = 0; i < 14; i++) {
        sin = COS_SIN_TABLE[(this->frames << 6) & 0xFC0].sin;
        convertHsvToRgb(&rgb, 0, 0xBD, ((D_800D3954[i] * (sin + 0x1000)) >> 13) & 0xFF);
        dst[i] = rgbToColor(rgb.r, rgb.g, rgb.b, rgb.cd);
    }
    dim = 0x80 - brightness;
    dst = colors24;
    for (i = 0; i < 16; i++) {
        s32 r, g, b;
        u16 packed, cd16, r16, g16, b16;
        u16 *out = dst;

        rgb = D_800D390C[i];
        r = rgb.r + (255 - rgb.r) * dim / 0x60;
        g = rgb.g - ((rgb.g >> 1) * dim) / 0x60;
        b = rgb.b - ((rgb.b >> 1) * dim) / 0x60;
        cd16 = rgb.cd;
        r16 = r;
        g16 = g;
        b16 = b;
        packed = (((u32)r16 & 0xFF) >> 3) | ((g16 << 2) & 0x3E0) | ((b16 << 7) & 0x7C00) | ((cd16 & 0xFF) << 15);
        *out++ = packed;
        dst = out;
        rgb.r = r;
        rgb.g = g;
        rgb.b = b;
    }
    this->frames++;
}

/* St03PaletteLoad's draw: one DR_LOAD per rectangle of ST03_PALETTE_LOADS, filled with its run of the colours at 0x18
 * and added to the camera's first-drawn slot. */
void St03PaletteLoad_draw(St03PaletteLoad *this, Camera *camera) {
    u_long *ot = camera->ot.firstDrawn;
    u32 colors = (u32)this->palette.words;
    const St03PaletteUpload *load = ST03_PALETTE_LOADS;

    do {
        DR_LOAD *prim = allocDrLoad(load->rect);
        u_long *dst = prim->p;
        /* The match depends on adding the halfword offset to the colours' address as integers, in this order
         * (pointer arithmetic adds them the other way round). */
        u_long *src = (u_long *)(load->start * 2 + colors);
        u_long *end = src + load->words;

        do {
            *dst++ = *src++;
        } while (src != end);
        AddPrim(ot, prim);
        load++;
    } while (load != ST03_PALETTE_LOADS + 6);
}

/* Constructs a St03GroupDrawer for the stage. */
St03GroupDrawer *St03GroupDrawer_init(St03GroupDrawer *this, StageShrine *stage) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_GROUP_DRAWER_VTABLE.entries;
    this->stage = stage;
    return this;
}

/* St03GroupDrawer's draw: draws the stage's group (st03_drawGroup) unless bit 8 of its flags is set. */
void St03GroupDrawer_draw(St03GroupDrawer *this, Camera *camera) {
    if (!Fight_isContinueShown(&this->stage->base)) {
        st03_drawGroup(this->stage, camera);
    }
}

extern const VtableEntry ST03_HIT_VTABLE[];

struct St03HitEffect *St03HitEffect_init(struct St03HitEffect *this, Fighter *fighter);

/* St03Hit's slot 0x08: when getHitFighter finds a fighter in sum, adds its damage (saturating at HIT_DAMAGE_MASK),
 * its kind and its knockback into sum, whose flags get its own; withEffect gives the fighter a new St03HitEffect
 * (Fighter_addEntity). */
void St03Hit_apply(St03Hit *this, CollisionSphere *sum) {
    Entity *fighter = getHitFighter(sum);
    u32 flags;
    s32 count;
    s32 x, y, z;

    if (fighter == NULL) {
        return;
    }
    /* The match depends on the flags taken before the count, and the vector's three words read before any
     * is written (Hit_apply's shape). */
    flags = (this->damage | sum->hitDamage) & ~HIT_DAMAGE_MASK;
    count = (this->damage & HIT_DAMAGE_MASK) + (sum->hitDamage & HIT_DAMAGE_MASK);
    if (count > HIT_DAMAGE_MASK) {
        count = HIT_DAMAGE_MASK;
    }
    sum->hitDamage = flags | count;
    sum->hitKind += this->kind;
    x = sum->hitKnockback.vx;
    y = sum->hitKnockback.vy;
    z = sum->hitKnockback.vz;
    x += this->knockback.vx;
    y += this->knockback.vy;
    z += this->knockback.vz;
    sum->hitKnockback.vx = x;
    sum->hitKnockback.vy = y;
    sum->hitKnockback.vz = z;
    if (this->withEffect != 0) {
        Fighter_addEntity((Fighter *)fighter, NEW_ENTITY(0x3C, St03HitEffect_init, (Fighter *)fighter));
    }
}

/* The virtual table of St03Lift (ST03_LIFT_VTABLE): Entity's four entries, then the class's own method, which
 * moves the offset (St03Lift_moveOffset; St03LiftPart's St03LiftPart_moveOffset). */
typedef struct St03LiftVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry moveOffset; /* (this, stage) */
    /* 0x28 */ VtableEntry end;
} St03LiftVtable;

/* The sound of a lift or a block that stops against something. */
#define ST03_SOUND_LAND 0x62
/* The sound of a bolt striking (St03BoltSource_tick). */
#define ST03_SOUND_STRIKE 0x61

extern const St03LiftVtable ST03_LIFT_VTABLE;

extern const VtableEntry ST03_LIFT_PART_HIT_VTABLE[];
extern const St03LiftVtable ST03_LIFT_PART_VTABLE;

/* Constructs an St03Lift for a node of a mesh scene and where it is, with no offset. */
St03Lift *St03Lift_init(St03Lift *this, MeshScene *meshScene, s32 node, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST03_LIFT_VTABLE.entity;
    this->meshScene = meshScene;
    this->node = node;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->offset.vx = 0;
    this->offset.vy = 0;
    this->offset.vz = 0;
    this->offset.pad = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    return this;
}

/* Sets the mesh's matrix to no rotation at pos, out of date. The match depends on reading pos before writing
 * the matrix. */
static inline void meshSetPosition(Mesh *mesh, VECTOR *pos) {
    s32 x, y, z;

    mesh->object.transform.valid = 0;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    mesh->object.transform.local.words[0] = ONE;
    mesh->object.transform.local.words[1] = 0;
    mesh->object.transform.local.words[2] = ONE;
    mesh->object.transform.local.words[3] = 0;
    mesh->object.transform.local.words[4] = ONE;
    mesh->object.transform.local.m.t[0] = x;
    mesh->object.transform.local.m.t[1] = y;
    mesh->object.transform.local.m.t[2] = z;
}

/* St03Lift's tick: runs the class's own method (0x20) with the stage, then puts the node's mesh at position
 * (no rotation) and translates it by offset. */
void St03Lift_tick(St03Lift *this, StageShrine *stage) {
    const St03LiftVtable *vtable = (const St03LiftVtable *)this->entity.vtable;
    Mesh *mesh;

    vtable->moveOffset.func((u8 *)this + vtable->moveOffset.delta, stage);
    mesh = meshSceneGetMesh(this->meshScene, this->node);
    meshSetPosition(mesh, &this->position);
    matrixTranslate(&mesh->object.transform.local.m, this->offset.vx, this->offset.vy, this->offset.vz);
}

/* St03Lift's own method: in the stage's lit phase, moves offset y back up to 0 by 8 a call; in the others, down by 8
 * to -0xF0. */
void St03Lift_moveOffset(St03Lift *this, StageShrine *stage) {
    if (stage->phase == ST03_PHASE_LIT) {
        this->offset.vy += 8;
        if (this->offset.vy >= 0) {
            this->offset.vy = 0;
        }
    } else {
        this->offset.vy -= 8;
        if (this->offset.vy <= -0xF0) {
            this->offset.vy = -0xF0;
        }
    }
}

/* Constructs an St03LiftPart: an St03Lift whose St03Hit (damage 0x80004000, kind 10, knockback 0x38E0 up) is the
 * owner of a sphere 0x62 under the lift's position. The match depends on the knockback and the centre being local
 * Vec3s copied by struct assignment (the game stores them on the stack too). */
St03LiftPart *St03LiftPart_init(St03LiftPart *this, MeshScene *meshScene, s32 node, Vec3 *pos) {
    s32 x, y, z;
    Vec3 knockback;
    Vec3 center;

    St03Lift_init(&this->base, meshScene, node, pos);
    /* St03Hit_init(&this->hit, 0x80004000, &ZERO_VECTOR, 10, 0), inline (the vector read before any store) */
    this->hit.base.vtable = ST03_HIT_VTABLE;
    this->hit.damage = 0x80004000;
    this->hit.kind = 10;
    this->hit.withEffect = 0;
    x = ZERO_VECTOR.vx;
    y = ZERO_VECTOR.vy;
    z = ZERO_VECTOR.vz;
    this->hit.knockback.vx = x;
    this->hit.knockback.vy = y;
    this->hit.knockback.vz = z;
    this->hit.base.vtable = ST03_LIFT_PART_HIT_VTABLE;
    this->base.entity.vtable = &ST03_LIFT_PART_VTABLE.entity;
    CollisionSphere_init(&this->part, pos, 0, &this->hit);
    knockback.vx = 0;
    knockback.vy = -0x38E0;
    knockback.vz = 0;
    this->hit.knockback = knockback;
    this->part.entity = &this->base.entity;
    center.vx = this->base.position.vx;
    center.vy = this->base.position.vy - 0x62;
    center.vz = this->base.position.vz;
    this->part.position = center;
    return this;
}

void St03LiftPart_relink(St03LiftPart *this, StageShrine *stage);

/* listIsAlone(&this->part.node), reading the fields through this (the match depends on it) */
static inline s32 partIsAlone(St03LiftPart *this) {
    ListNode *node = &this->part.link;

    return this->part.link.next == node && node == this->part.link.prev;
}

/* listRemove(&this->part.node), in the access order the game's compiler used (the match depends on it) */
static inline void partRemove(St03LiftPart *this) {
    ListNode *node = &this->part.link;

    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
}

/* St03LiftPart's own method (0x20): in the stage's lit phase, moves offset y down to 0 by 8 a call; in the others,
 * up by 8 to 0xF0. Between 9 and 0x7F the part follows it (and is put back in the stage's lists by
 * St03LiftPart_relink in the lit phase); outside, the part leaves its list with ST03_SOUND_LAND. The node shows
 * unless the offset is 0. */
void St03LiftPart_moveOffset(St03LiftPart *this, StageShrine *stage) {
    s32 phase = stage->phase;
    s32 y;

    if (phase == ST03_PHASE_LIT) {
        this->base.offset.vy -= 8;
        if (this->base.offset.vy <= 0) {
            this->base.offset.vy = 0;
        }
    } else {
        this->base.offset.vy += 8;
        if (this->base.offset.vy >= 0xF0) {
            this->base.offset.vy = 0xF0;
        }
    }
    y = this->base.offset.vy;
    if (y >= 9 && y < 0x80) {
        this->part.radius = y;
        if (phase == ST03_PHASE_LIT) {
            St03LiftPart_relink(this, stage);
        }
    } else if (!partIsAlone(this)) {
        partRemove(this);
        soundControlPlaySound(&SOUND_CONTROL, ST03_SOUND_LAND, 0);
    }
    if (this->base.offset.vy == 0) {
        meshSceneHideNode(this->base.meshScene, this->base.node);
    } else {
        meshSceneShowNode(this->base.meshScene, this->base.node);
    }
}

/* Puts the part back in the stage's lists by which characters stand on the node's matrix: the list at 0x228
 * when only the first does, 0x230 when only the second does, 0x238 when both do; none when neither does. */
void St03LiftPart_relink(St03LiftPart *this, StageShrine *stage) {
    MATRIX *matrix = meshSceneGetWorldMatrix(this->base.meshScene, this->base.node);
    s32 first = Fighter_isStandingOn(Fight_getFighter(&stage->base, 0), matrix);
    s32 second = Fighter_isStandingOn(Fight_getFighter(&stage->base, 1), matrix);

    partRemove(this);
    if (first != 0 && second == 0) {
        Fight_addSide1Shape(&stage->base, &this->part.link);
    } else if (first == 0 && second != 0) {
        Fight_addSide0Shape(&stage->base, &this->part.link);
    } else if (first != 0 && second != 0) {
        Fight_addStageShape(&stage->base, &this->part.link);
    }
}

/* Constructs a St03MeshMover for a mesh of the stage and where it is (StageShrine_createNodeEntity). */
StageMeshMover *St03MeshMover_init(StageMeshMover *this, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_MESH_MOVER_VTABLE.entries;
    this->mesh = mesh;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->motion = 0;
    this->frame = 0;
    return this;
}

/* getSin (engine/math/sin_cos.c), inline. */
static inline s16 getSinInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* St03MeshMover's tick: puts the mesh at position raised by motion (no rotation), then moves motion along a sine (128
 * frames a period). */
void St03MeshMover_tick(StageMeshMover *this) {
    /* stage_objects.h has position as a Vec3 and 0x28 apart, but the game copies the four words as a VECTOR */
    VECTOR pos = *(VECTOR *)&this->position;

    pos.vy += this->motion;
    meshSetPosition(this->mesh, &pos);
    /* The match depends on the sine read through getSin's inline (a sine read in the expression is narrowed to
     * an s16 shift, loaded with lhu). */
    this->motion = getSinInline(this->frame << 5) >> 7;
    this->frame++;
}

extern const EntityVtableData ST03_SCREEN_VTABLE;

/* Constructs a St03Screen for a mesh of the stage and where it is (StageShrine_createNodeEntity). */
St03Screen *St03Screen_init(St03Screen *this, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_SCREEN_VTABLE.entries;
    this->mesh = mesh;
    this->hue = 0x2C0;
    this->saturation = 0x40;
    this->value = 0x80;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->bob = 0;
    this->frame = 0;
    return this;
}

/* St03Screen's tick: puts the mesh at position raised by bob (no rotation), then moves bob along a sine (128 steps)
 * and the hue by 8. */
void St03Screen_tick(St03Screen *this) {
    VECTOR pos = this->position;

    pos.vy += this->bob;
    meshSetPosition(this->mesh, &pos);
    this->hue += 8;
    /* The match depends on getSin's inline, as in St03MeshMover_tick. */
    this->bob = getSinInline(this->frame << 5) >> 6;
    this->frame++;
}

/* transformGetWorld of a scene object's transform, inline. The match depends on the parent being read through object
 * and the rest through transform. */
static inline MATRIX *st03_getWorldMatrix(SceneObject *object) {
    Transform *transform = &object->transform;

    if (transform->valid) {
        return &transform->world;
    }
    if (object->transform.parent == NULL || object->transform.parent == transform) {
        return copyMatrix(&transform->world, &transform->local.m);
    }
    transform->valid = 1;
    return matrixMul(&transform->world, transformGetWorld(object->transform.parent), &transform->local.m);
}

/* The shape buildPolyF4 projects: four corners and a color. */
typedef struct PolyF4Shape {
    /* 0x00 */ u32 flags;
    /* 0x04 */ const SVECTOR *corners[4];
    /* 0x14 */ u32 color;
} PolyF4Shape;

/* St03Screen's draw: at the mesh's world matrix, a quad (ST03_SCREEN_CORNERS) textured with 0xC0 of the shown frame
 * buffer (getShownBufferRect), tinted by convertHsvToRgb of hue, saturation and value, over a black one
 * (buildPolyF4). */
void St03Screen_draw(St03Screen *this, Camera *camera) {
    MatrixWords m;
    CVECTOR rgb;
    PolyFT4Shape shape;
    PolyF4Shape black;
    MATRIX *matrix;
    RECT *shown;
    u_long *ot;
    void *packet;
    s32 depth;
    s16 vramY;
    u8 v;

    matrix = st03_getWorldMatrix(&this->mesh->object);
    m = *(MatrixWords *)matrix;
    setModelMatrix(&m.m);
    ot = camera->ot.slots;
    depth = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    shown = getShownBufferRect();
    vramY = (shown->y + 0xFF) & ~0xFF;
    v = (u8)shown->y + 0x3A;
    convertHsvToRgb(&rgb, this->hue, this->saturation, this->value);
    rgb.cd = 0;
    shape.flags = 0;
    shape.corners[0] = &ST03_SCREEN_CORNERS[0];
    shape.corners[1] = &ST03_SCREEN_CORNERS[1];
    shape.corners[2] = &ST03_SCREEN_CORNERS[2];
    shape.corners[3] = &ST03_SCREEN_CORNERS[3];
    shape.color = *(u32 *)&rgb;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xC0;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0x7C;
    shape.tpage = getTPage(2, 0, 0x40, vramY);
    packet = buildPolyFT4(&shape, packet, ot, depth);
    black.flags = 0;
    black.corners[0] = shape.corners[0];
    black.corners[1] = shape.corners[1];
    black.corners[2] = shape.corners[2];
    black.corners[3] = shape.corners[3];
    black.color = 0;
    PRIM_BUFFER_FREE = buildPolyF4(&black, packet, ot, depth);
}

extern const EntityVtableData ST03_SPINNER_VTABLE;

/* Constructs a St03Spinner for a mesh of the stage and where it is (StageShrine_createNodeEntity). */
St03Spinner *St03Spinner_init(St03Spinner *this, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_SPINNER_VTABLE.entries;
    this->mesh = mesh;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->scale = 0;
    this->angle = 0;
    this->spin = 0x10;
    return this;
}

/* St03Spinner's tick: the mesh at position, scaled by scale, turned 0x40 about x and angle about y; angle steps by
 * spin. In the stage's dark phase the scale eases an eighth of the way to 0x1000 and, past 0xC00, spin grows by 4 up
 * to 0x60; after the strikes spin falls by 2 down to 0 and the scale shrinks by a sixteenth. */
void St03Spinner_tick(St03Spinner *this, StageShrine *stage) {
    Mesh *mesh = this->mesh;
    MATRIX *matrix;
    VECTOR scale;

    /* The match depends on the scale going through a VECTOR: the game stores it on the stack and reads it back. */
    scale.vx = this->scale;
    scale.vy = this->scale;
    scale.vz = this->scale;
    meshSetPosition(mesh, &this->position);
    matrix = &mesh->object.transform.local.m;
    matrixScale(matrix, scale.vx, scale.vy, scale.vz);
    matrixRotateX(matrix, 0x40);
    matrixRotateY(matrix, this->angle);
    this->angle += this->spin;
    if (stage->phase == ST03_PHASE_DARK) {
        this->scale += (ONE - this->scale) >> 3;
        if (this->scale > 0xC00) {
            this->spin += 4;
            if (this->spin >= 0x60) {
                this->spin = 0x60;
            }
        }
    } else if (stage->phase == ST03_PHASE_AFTER) {
        this->spin -= 2;
        this->scale += -this->scale >> 4;
        if (this->spin <= 0) {
            this->spin = 0;
        }
    }
}

extern const EntityVtableData ST03_BOLT_SOURCE_VTABLE;

/* the eight points the St03BoltSources hop between */

/* Constructs a St03BoltSource for a node of a mesh scene (hidden) and where it is: nodes 5 and 6 start at points 2
 * and 4 of ST03_BOLT_POINTS (strikeDelay 1 and 2), the others at point 0. */
St03BoltSource *St03BoltSource_init(St03BoltSource *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;
    s32 tx, ty, tz;
    const VECTOR *point;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_BOLT_SOURCE_VTABLE.entries;
    this->meshScene = meshScene;
    this->node = node;
    this->mesh = mesh;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    switch (node) {
    case 0:
    default:
        this->point = 0;
        this->strikeDelay = 0;
        break;
    case 5:
        this->point = 2;
        this->strikeDelay = 1;
        break;
    case 6:
        this->point = 4;
        this->strikeDelay = 2;
        break;
    }
    point = &ST03_BOLT_POINTS[this->point];
    tx = point->vx;
    ty = point->vy;
    tz = point->vz;
    this->hop = 0;
    this->roll = 0;
    this->timer = 0;
    this->state = 0;
    this->target.vx = tx;
    this->target.vy = ty;
    this->target.vz = tz;
    meshSceneHideNode(meshScene, this->node);
    return this;
}

void St03BoltSource_showIfClear(St03BoltSource *this);
void St03BoltSource_hide(St03BoltSource *this);
struct St03Strike *St03Strike_init(struct St03Strike *this, VECTOR *position);

/* Aims the source at a point: its target, the point read whole before any of it is stored. */
static inline void setTarget(St03BoltSource *this, const VECTOR *point) {
    s32 x = point->vx;
    s32 y = point->vy;
    s32 z = point->vz;

    this->target.vx = x;
    this->target.vy = y;
    this->target.vz = z;
}

/* Shakes an angle: a random offset in -0x40..0x3F while shaking, none after. The match depends on the angle set
 * through the pointer: the game keeps its address in a saved register across the random call and stores once. */
static inline void setShake(s32 *angle, MersenneTwister *random, s32 shaking) {
    s32 offset = shaking ? (mersenneTwisterGenerate(random) & 0x7F) - 0x40 : 0;

    *angle = offset;
}

/* St03BoltSource's tick. By state: 0 hops between ST03_BOLT_POINTS (a new target every 0x80 frames) until the
 * scenery dims, 1 waits for the strike phase (unless the round is over), 2 shakes roll and every third 0x20-frame step
 * spawns an St03Strike (strikeDelay) until the strikes end; the lit phase resets it. Then the mesh goes to position
 * turned by roll about z. The match depends on the hop's delta read into locals set twice (the six loads grouped). */
void St03BoltSource_tick(St03BoltSource *this, StageShrine *stage) {
    MersenneTwister *random = &RANDOM;
    VECTOR delta;
    s32 sign;
    s32 x, y, z;
    Mesh *mesh;

    switch (this->state) {
    case 0:
        if (this->position.vz < 0x80) {
            St03BoltSource_showIfClear(this);
        } else {
            St03BoltSource_hide(this);
        }
        if ((this->timer & 0x7F) == 0) {
            setTarget(this, &ST03_BOLT_POINTS[this->point++]);
            this->point &= 7;
            this->hop = 0;
            if (stage->phase == ST03_PHASE_DIMMING) {
                meshSceneShowNode(this->meshScene, this->node);
                this->timer = 0;
                this->state++;
            }
        } else {
            sign = 1;
            x = this->target.vx;
            y = this->target.vy;
            z = this->target.vz;
            x -= this->position.vx;
            y -= this->position.vy;
            z -= this->position.vz;
            delta.vx = x;
            delta.vy = y;
            delta.vz = z;
            if (delta.vx < 0) {
                sign = -1;
            }
            delta.vx >>= 4;
            delta.vy >>= 4;
            this->position.vx += delta.vx;
            this->position.vy += delta.vy;
            this->position.vz += delta.vz;
            this->hop += 0x20;
            if (this->hop > 0x800) {
                this->hop = 0x800;
            }
            this->position.vz = COS_SIN_TABLE[this->hop & 0xFFF].sin >> 1;
            this->roll = (this->hop << 1) * sign;
        }
        break;
    case 1:
        if (stage->phase == ST03_PHASE_STRIKES && !Fight_isRoundOver(&stage->base)) {
            this->timer = -1;
            this->state++;
        }
        break;
    case 2:
        setShake(&this->roll, random, this->timer < 0xB0);
        if (this->timer < 0x80 && (this->timer & 0x1F) == 0) {
            if (this->strikeDelay == 0) {
                entityAddSibling(&this->entity, NEW_ENTITY(0x61C, St03Strike_init, &this->position));
                soundControlPlaySound(&SOUND_CONTROL, ST03_SOUND_STRIKE, 0);
            }
            if (--this->strikeDelay < 0) {
                this->strikeDelay = 2;
            }
        }
        if (stage->phase == ST03_PHASE_AFTER) {
            this->roll = 0;
            this->state++;
        }
        /* fall through */
    default:
        if (stage->phase == ST03_PHASE_LIT) {
            this->timer = 0;
            this->state = 0;
        }
        break;
    }
    mesh = this->mesh;
    meshSetPosition(mesh, &this->position);
    matrixRotateZ(&mesh->object.transform.local.m, this->roll);
    this->timer++;
}

/* vecGetLength through an inline. The match depends on it: the inline's parameter is the one pseudo for &offset
 * that the loop keeps in a saved register (hypothesis: an inline length method in the original). */
static inline s32 vecLengthInline(VECTOR *v) {
    return vecGetLength(v);
}

/* Shows the node once no character is within reach of position (0xC0 plus the high half of the first word of the
 * character's record); does nothing while one is. */
void St03BoltSource_showIfClear(St03BoltSource *this) {
    Fight *stage = CURRENT_FIGHT;
    VECTOR offset;
    s32 x, y, z;
    s32 side;

    for (side = 0; side < 2; side++) {
        Fighter *fighter = Fight_getFighter(stage, side);
        s32 reach = Fighter_getParams(fighter)->height + 0xC0;

        Fighter_getTopPosition(fighter, (Vec3 *)&offset);
        /* The match depends on reading the whole offset before subtracting (as vecSubInPlace). */
        x = offset.vx;
        y = offset.vy;
        z = offset.vz;
        x -= this->position.vx;
        y -= this->position.vy;
        z -= this->position.vz;
        offset.vx = x;
        offset.vy = y;
        offset.vz = z;
        if (vecLengthInline(&offset) < reach) {
            return;
        }
    }
    meshSceneShowNode(this->meshScene, this->node);
}

/* Hides the source's node of its mesh scene. */
void St03BoltSource_hide(St03BoltSource *this) {
    meshSceneHideNode(this->meshScene, this->node);
}

extern const EntityVtableData ST03_DROP_BLOCK_VTABLE;

/* Constructs an St03DropBlock for a node of a mesh scene, its mesh and where it is (the node's world translation),
 * in state 0. */
St03DropBlock *St03DropBlock_init(St03DropBlock *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    s32 vx, vy, vz;
    s32 x, y;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST03_DROP_BLOCK_VTABLE.entries;
    /* St03Hit_init(&this->hit, 0x80001000, &ZERO_VECTOR, 6, 0), inline (the vector read before any store) */
    this->hit.base.vtable = ST03_HIT_VTABLE;
    this->hit.damage = 0x80001000;
    this->hit.kind = 6;
    this->hit.withEffect = 0;
    vx = ZERO_VECTOR.vx;
    vy = ZERO_VECTOR.vy;
    vz = ZERO_VECTOR.vz;
    this->hit.knockback.vx = vx;
    this->hit.knockback.vy = vy;
    this->hit.knockback.vz = vz;
    CollisionSphere_init(&this->part, pos, 0x70, &this->hit);
    this->part.entity = &this->entity;
    this->mesh = mesh;
    this->meshScene = meshScene;
    this->node = node;
    x = pos->vx;
    y = pos->vy;
    this->position.vz = 0;
    this->home.vz = 0;
    this->riders[0] = NULL;
    this->riders[1] = NULL;
    this->standFrames[0] = 0;
    this->standFrames[1] = 0;
    this->speed = 0;
    this->riddenFrames = 0;
    this->waitFrames = 0;
    this->position.vx = x << 8;
    this->position.vy = y << 8;
    this->home.vx = x << 8;
    this->home.vy = y << 8;
    this->ticks = mersenneTwisterGenerate(&RANDOM);
    this->state = 0;
    return this;
}

/* listRemove(&this->part.node), in the access order the game's compiler used (as partRemove) */
static inline void unk800D5F58PartRemove(St03DropBlock *this) {
    ListNode *node = &this->part.link;

    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
}

/* Sets the mesh's matrix to no rotation at x and y of pos, given in 256ths (z 0), out of date: meshSetPosition's
 * order (pos read after the flag store). */
static inline void meshSetPosition256(Mesh *mesh, VECTOR *pos) {
    s32 x, y;

    mesh->object.transform.valid = 0;
    x = pos->vx;
    y = pos->vy;
    mesh->object.transform.local.words[0] = ONE;
    mesh->object.transform.local.words[1] = 0;
    mesh->object.transform.local.words[2] = ONE;
    mesh->object.transform.local.words[3] = 0;
    mesh->object.transform.local.words[4] = ONE;
    mesh->object.transform.local.m.t[0] = x >> 8;
    mesh->object.transform.local.m.t[1] = y >> 8;
    mesh->object.transform.local.m.t[2] = 0;
}

/* The destructor of St03DropBlock: puts the mesh back at home (no rotation), then destroys the part, the
 * St03Hit and the entity. */
void St03DropBlock_destroy(St03DropBlock *this, s32 flags) {
    this->entity.vtable = &ST03_DROP_BLOCK_VTABLE.entries;
    meshSetPosition256(this->mesh, &this->home);
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    unk800D5F58PartRemove(this);
    this->hit.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

s32 St03DropBlock_checkRiders(St03DropBlock *this, StageShrine *stage);
s32 St03DropBlock_move(St03DropBlock *this, s32 speed);
void St03DropBlock_stayOnGround(St03DropBlock *this, StageShrine *stage);
void St03DropBlock_placeMesh(St03DropBlock *this);
void St03DropBlock_updateHit(St03DropBlock *this, StageShrine *stage);

/* St03DropBlock's tick, by state: 0 moves by an eighth of the way from 0x100 above position to home until a fighter
 * has ridden it for 9 ticks; 1 updates the hit and falls at 0x71C (St03DropBlock_move) until it stops, then leaves
 * the part's list, waiting 0x1E; 2 stays on the ground, counts that down and shows the node again (state 0) once no
 * one rides it. */
void St03DropBlock_tick(St03DropBlock *this, StageShrine *stage) {
    s32 ridden = St03DropBlock_checkRiders(this, stage);
    s32 top;

    switch (this->state) {
    case 0:
        this->speed = 0;
        top = this->position.vy + 0x100;
        St03DropBlock_move(this, (this->home.vy - top) >> 3);
        if (this->riddenFrames >= 9) {
            this->speed = 0;
            this->state++;
        }
        break;
    case 1:
        St03DropBlock_updateHit(this, stage);
        if (St03DropBlock_move(this, 0x71C) != 0) {
            unk800D5F58PartRemove(this);
            this->standFrames[1] = 0;
            this->standFrames[0] = 0;
            this->waitFrames = 0x1E;
            this->state++;
        }
        break;
    case 2:
        St03DropBlock_stayOnGround(this, stage);
        this->ticks = 0;
        if (--this->waitFrames <= 0 && ridden == 0) {
            meshSceneShowNode(this->meshScene, this->node);
            this->state = 0;
        }
        break;
    }
    St03DropBlock_placeMesh(this);
    this->ticks++;
}

/* The riders of the block: for each side, the fighter standing on the node's world matrix (Fighter_isStandingOn) gets
 * its standFrames set to 20 and is kept in riders, else the slot is cleared; riddenFrames counts the ticks with a
 * rider (returns whether there is one). */
s32 St03DropBlock_checkRiders(St03DropBlock *this, StageShrine *stage) {
    MATRIX *matrix = st03_getWorldMatrix(&this->mesh->object);
    s32 i;

    for (i = 0; i < 2; i++) {
        Fighter *fighter = Fight_getFighter(&stage->base, i);

        if (Fighter_isStandingOn(fighter, matrix)) {
            this->standFrames[i] = 20;
            this->riders[i] = fighter;
        } else {
            this->riders[i] = NULL;
        }
    }
    if (this->riders[0] != NULL || this->riders[1] != NULL) {
        this->riddenFrames++;
        return 1;
    }
    this->riddenFrames = 0;
    return 0;
}

void St03DropBlock_push(St03DropBlock *this, s32 speed);
void St03DropBlock_spawnBurst(St03DropBlock *this);

/* Moves the block by speed (St03DropBlock_push) and stops it: at home (returns whether it was going down), at
 * 0x40000 (hides the node; returns whether it was going up), or where its point (0x40 right, 0x10 up)
 * hits something on the way (St03DropBlock_spawnBurst, ST03_SOUND_LAND; returns whether it was going up). */
s32 St03DropBlock_move(St03DropBlock *this, s32 speed) {
    /* VECTORs: the frame keeps them 0x10 apart, and castMapRay reads the first three words of each */
    VECTOR from;
    VECTOR to;

    from.vz = 0;
    from.vx = (this->position.vx >> 8) + 0x40;
    from.vy = (this->position.vy >> 8) - 0x10;
    St03DropBlock_push(this, speed);
    to.vz = 0;
    to.vx = (this->position.vx >> 8) + 0x40;
    to.vy = (this->position.vy >> 8) - 0x10;
    if (this->position.vy < this->home.vy) {
        this->position.vy = this->home.vy;
        this->speed = 0;
        return speed < 0;
    }
    if (this->position.vy > 0x40000) {
        this->position.vy = 0x40000;
        this->speed = 0;
        if (speed < 0) {
            return 0;
        }
        meshSceneHideNode(this->meshScene, this->node);
        return 1;
    }
    if (castMapRay((Vec3 *)&to, (Vec3 *)&from) != 0) {
        this->speed = 0;
        this->position.vy = to.vy << 8;
        St03DropBlock_spawnBurst(this);
        soundControlPlaySound(&SOUND_CONTROL, ST03_SOUND_LAND, 0);
        return speed >= 0;
    }
    return 0;
}

/* State 2's move: puts the block on what its point hits within 0xF0 below (in whole units), else pushes it down
 * with 0x71C (St03DropBlock_push). */
void St03DropBlock_stayOnGround(St03DropBlock *this, StageShrine *stage) {
    /* VECTORs, as in St03DropBlock_move */
    VECTOR from;
    VECTOR to;
    s32 x = (this->position.vx >> 8) + 0x40;
    s32 y = this->position.vy >> 8;

    from.vx = x;
    from.vy = y - 0x10;
    from.vz = 0;
    to.vx = x;
    to.vy = y + 0xF0;
    to.vz = 0;
    if (castMapRay((Vec3 *)&to, (Vec3 *)&from) != 0) {
        this->speed = 0;
        this->position.vy = to.vy << 8;
    } else {
        St03DropBlock_push(this, 0x71C);
    }
}

/* Pushes the block up or down by force: its mass is 0x20000 plus the riders' weights (0x4 of their record), its
 * speed kept in speed. */
void St03DropBlock_push(St03DropBlock *this, s32 force) {
    /* VECTORs: the frame keeps them 0x10 apart, and integrateForce reads the first three words of each */
    VECTOR move;
    VECTOR velocity;
    VECTOR push;
    s32 mass = 0x20000;
    s32 i;

    for (i = 0; i < 2; i++) {
        if (this->riders[i] != NULL) {
            mass += Fighter_getParams(this->riders[i])->mass;
        }
    }
    velocity.vx = 0;
    velocity.vy = this->speed;
    velocity.vz = 0;
    push.vx = 0;
    push.vy = force;
    push.vz = 0;
    integrateForce((Vec3 *)&move, (Vec3 *)&velocity, (Vec3 *)&push, mass);
    this->speed = velocity.vy;
    this->position.vy += move.vy;
}

/* Puts the mesh at position (no rotation), then tilts it about x along a sine of the tick count (64 steps of
 * 0x40, a 32nd of the sine). */
void St03DropBlock_placeMesh(St03DropBlock *this) {
    Mesh *mesh = this->mesh;

    meshSetPosition256(mesh, &this->position);
    matrixRotateX(&mesh->object.transform.local.m, COS_SIN_TABLE[(this->ticks << 6) & 0xFFF].sin >> 5);
}

/* State 1's hit: puts the part 0x70 below the block and gives the St03Hit a knockback (a random x below 0x1000,
 * y -0x38E0), counts standFrames down and puts the part back in the stage's lists by which of them were running:
 * the stage's shapes when neither was, side 0's when only side 0's was, side 1's when only side 1's was; none when
 * both were. */
void St03DropBlock_updateHit(St03DropBlock *this, StageShrine *stage) {
    ListNode *node = &this->part.link;
    VECTOR v;
    s32 wait0, wait1;

    v.vz = 0;
    v.vx = this->position.vx >> 8;
    v.vy = (this->position.vy >> 8) + 0x70;
    this->part.position.vx = v.vx;
    this->part.position.vy = v.vy;
    this->part.position.vz = v.vz;
    v.vx = (s32)mersenneTwisterGenerate(&RANDOM) % 0x1000;
    v.vy = -0x38E0;
    v.vz = 0;
    this->hit.knockback.vx = v.vx;
    this->hit.knockback.vy = v.vy;
    this->hit.knockback.vz = v.vz;
    wait0 = this->standFrames[0] > 0;
    wait1 = this->standFrames[1] > 0;
    if (this->standFrames[0] > 0) {
        this->standFrames[0]--;
    }
    if (this->standFrames[1] > 0) {
        this->standFrames[1]--;
    }
    unk800D5F58PartRemove(this);
    if (!wait0 && !wait1) {
        Fight_addStageShape(&stage->base, node);
    } else if (wait0 && !wait1) {
        Fight_addSide0Shape(&stage->base, node);
    } else if (!wait0 && wait1) {
        Fight_addSide1Shape(&stage->base, node);
    }
}

/* The block's landing burst: 8 white particles (func_8006D524_init) in a ring around its position, an eighth of a
 * turn apart, each moving outward. The match depends on the ring point read into x/y/z and then moved by vel (the
 * center loads are then not births, so sched1 hoists them as in the game). */
void St03DropBlock_spawnBurst(St03DropBlock *this) {
    VECTOR center;
    VECTOR pos;
    VECTOR vel;
    Entity *child;
    s32 angle;
    s32 x, y, z;

    center.vx = this->position.vx >> 8;
    center.vy = this->position.vy >> 8;
    center.vz = this->position.vz >> 8;
    for (angle = 0; angle < ONE; angle += ONE / 8) {
        vel.vx = COS_SIN_TABLE[angle & 0xFFF].sin >> 7;
        vel.vy = 0;
        vel.vz = COS_SIN_TABLE[angle & 0xFFF].cos >> 7;
        x = center.vx;
        y = center.vy;
        z = center.vz;
        x += vel.vx;
        y += vel.vy;
        z += vel.vz;
        pos.vx = x;
        pos.vy = y;
        pos.vz = z;
        child = allocEntityMemory(sizeof(Particle));
        if (child != NULL) {
            func_8006D524_init(entityOperatorNewAt(sizeof(Particle), child), &pos, &vel, 0x60, 0xFFFFFF);
        }
        entityAddSibling(&this->entity, child);
    }
}

/* Constructs a St03Scroller at pos: it moves 4 plus a 256th of how far pos is in front of z 0x1000. */
St03Scroller *St03Scroller_init(St03Scroller *this, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_SCROLLER_VTABLE.entries;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->speed = ((0x1000 - pos->vz) >> 8) + 4;
    return this;
}

/* St03Scroller's tick: copies the stage's brightness and moves x left by speed, wrapping from -0x300 to 0x300. */
void St03Scroller_tick(St03Scroller *this, StageShrine *stage) {
    s32 x = this->position.vx - this->speed;

    this->brightness = stage->brightness;
    this->position.vx = x;
    if (x <= -0x300) {
        this->position.vx = x + 0x600;
    }
}

/* Sets a matrix translation t to pos. The match depends on reading the whole position before writing it (as
 * vecCopy). */
static inline void st03_setTranslation(long *t, Vec3 *pos) {
    s32 x = pos->vx;
    s32 y = pos->vy;
    s32 z = pos->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* St03Scroller's draw, unless the continue prompt is shown: six quads 0x600 wide side by side from x -0x1200 to
 * 0x1200 around the position (u 0xA0 to 0xBF, texture page 0xB), grey by the brightness, each one drawn only where
 * the camera sees a sphere of 0x300 at its middle. Behind z 0 they are semi-transparent and one slot deeper. */
void St03Scroller_draw(St03Scroller *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    VECTOR sphere;
    VECTOR center;
    u8 *prims;
    u_long *ot;
    s32 depth;
    s32 x;
    u8 b;

    if (Fight_isContinueShown(CURRENT_FIGHT)) {
        return;
    }
    depth = camera->zShift;
    prims = PRIM_BUFFER_FREE;
    st03_setTranslation(m.m.t, &this->position);
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    ot = camera->ot.slots;
    setModelMatrix(&m.m);
    corners[0].vy = corners[1].vy = -0xC0;
    corners[2].vy = corners[3].vy = 0x180;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.flags = 0;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv2)[1] = 0;
    UV_BYTES(shape.uv1)[1] = UV_BYTES(shape.uv3)[1] = 0x7F;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv1)[0] = 0xBF;
    UV_BYTES(shape.uv2)[0] = UV_BYTES(shape.uv3)[0] = 0xA0;
    shape.clut = 0x3FA0;
    shape.tpage = 0xB;
    b = this->brightness;
    shape.color = b | (b << 8) | (b << 16);
    if (this->position.vz < 0) {
        shape.flags = SPRITE_SEMI_TRANS;
        depth++;
    }
    memset(&center, 0, sizeof(center));
    center.vx = this->position.vx - 0x1500;
    center.vy = this->position.vy + 0x60;
    center.vz = this->position.vz;
    sphere = center;
    for (x = -0x1200; x < 0x1200; x += 0x600) {
        sphere.vx += 0x600;
        if (cameraIsSphereVisible(camera, &sphere, 0x300)) {
            corners[0].vx = corners[2].vx = x;
            corners[1].vx = corners[3].vx = x + 0x600;
            prims = buildPolyFT4(&shape, prims, ot, depth);
        }
    }
    PRIM_BUFFER_FREE = prims;
}

/* St03FastScroller's tick: copies the stage's brightness and moves x left by speed; past -0x1800 it wraps to the
 * right at a new random depth (0x200 to 0x9FF), which sets the speed again. */
void St03FastScroller_tick(St03Scroller *this, StageShrine *stage) {
    s32 x = this->position.vx - this->speed;
    /* The match depends on the generator's address taken here, before the test. */
    MersenneTwister *random = &RANDOM;

    this->brightness = stage->brightness;
    this->position.vx = x;
    if (x <= -0x1800) {
        s32 z;

        this->position.vx = x + 0x3000;
        z = (mersenneTwisterGenerate(random) & 0x7FF) + 0x200;
        this->position.vz = z;
        this->speed = ((0x1000 - z) >> 8) + 4;
    }
}


/* St03FastScroller's draw: one quad (ST03_FAST_SCROLLER_CORNERS) at the position (u 0x80 to 0x9F, texture page
 * 0xB), grey by the brightness, when the camera sees a sphere of 0x400 there. */
void St03FastScroller_draw(St03Scroller *this, Camera *camera) {
    Vec3 *pos = &this->position;

    if (cameraIsSphereVisible(camera, (VECTOR *)pos, 0x400)) {
        MatrixWords m;
        PolyFT4Shape shape;
        u_long *ot;
        s32 depth;
        u8 b;

        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.m.t[0] = this->position.vx;
        m.m.t[1] = pos->vy;
        m.m.t[2] = pos->vz;
        ot = camera->ot.slots;
        depth = camera->zShift;
        setModelMatrix(&m.m);
        shape.corners[0] = &ST03_FAST_SCROLLER_CORNERS[0];
        shape.corners[1] = &ST03_FAST_SCROLLER_CORNERS[1];
        shape.corners[2] = &ST03_FAST_SCROLLER_CORNERS[2];
        shape.corners[3] = &ST03_FAST_SCROLLER_CORNERS[3];
        shape.flags = 0;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv2)[1] = 0;
        UV_BYTES(shape.uv1)[1] = UV_BYTES(shape.uv3)[1] = 0x7F;
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv1)[0] = 0x9F;
        UV_BYTES(shape.uv2)[0] = UV_BYTES(shape.uv3)[0] = 0x80;
        shape.clut = 0x3FA0;
        shape.tpage = 0xB;
        b = this->brightness;
        shape.color = b | (b << 8) | (b << 16);
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, depth);
    }
}

/* A jittering line through up to 8 points (four of them sit at 0x18 of a St03Strike, 0x14C apart):
 * St03JitterLine_layOut lays the targets out, St03JitterLine_move moves each point toward its target plus a random
 * offset, St03JitterLine_draw draws the segments between the points. */
typedef struct St03JitterLine {
    /* 0x000 */ VECTOR target[8];
    /* 0x080 */ VECTOR point[8];
    /* 0x100 */ s32 unk100[8];
    /* 0x120 */ u32 color[8]; /* r, g, b bytes; word-aligned (lw), so not a CVECTOR */
    /* 0x140 */ s32 count;
    /* 0x144 */ s32 jitter; /* the range of the random offset */
    /* 0x148 */ s32 width; /* scales the segments' width (St03JitterLine_drawSegment) */
} St03JitterLine; /* size 0x14C */

void St03JitterLine_drawSegment(St03JitterLine *this, Camera *camera, VECTOR *point, u32 *color, s32 unk100);
void St03JitterLine_layOut(St03JitterLine *this, VECTOR *from, VECTOR *to);
void St03JitterLine_fadeColor(St03JitterLine *this, u32 from, u32 to);

/* Copies the components of src to dst, reading the three words before storing any (vecCopy, inlined). */
static inline void vecCopyInline(VECTOR *dst, VECTOR *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;

    dst->vx = x;
    dst->vy = y;
    dst->vz = z;
}

/* Lays the line out between from and to (St03JitterLine_layOut), gives it the color 0xFF8040 and starts every point
 * at its target, with a random 4 to 6 in each unk100 (a random mod 3, plus 4); its jitter is 0x200 and its width
 * 0x20. The match depends on the copy taking its pointers as arguments incremented after (point++, target++),
 * and on a loop that counts up: GCC then counts it down from 7 after the constant of the modulo. */
void St03JitterLine_reset(St03JitterLine *this, VECTOR *from, VECTOR *to) {
    VECTOR *target;
    VECTOR *point;
    s32 *unk100;
    s32 i;
    MersenneTwister *random;

    St03JitterLine_layOut(this, from, to);
    St03JitterLine_fadeColor(this, 0xFF8040, 0xFF8040);
    random = &RANDOM;
    target = this->target;
    point = this->point;
    unk100 = this->unk100;
    for (i = 0; i < 8; i++) {
        vecCopyInline(point++, target++);
        *unk100++ = mersenneTwisterGenerate(random) % 3 + 4;
    }
    this->jitter = 0x200;
    this->width = 0x20;
}

/* Moves each point a sixteenth of the way toward its target plus a random offset in x and y (the tick passes the
 * stage too, unused). */
void St03JitterLine_move(St03JitterLine *this, StageShrine *stage) {
    MersenneTwister *random = &RANDOM;
    /* The match depends on taking point before target (point comes from $a0, target keeps this's copy). */
    VECTOR *point = this->point;
    VECTOR *target = this->target;
    s32 jitter = this->jitter;
    s32 count = this->count;
    s32 i;
    s32 dx;
    s32 dy;

    if (jitter <= 0) {
        jitter = 1;
    }
    for (i = 0; i < count; i++) {
        dx = (s32)mersenneTwisterGenerate(random) % jitter;
        dy = (s32)mersenneTwisterGenerate(random) % jitter;
        point->vx += (target->vx + dx - point->vx) >> 4;
        point->vy += (target->vy + dy - point->vy) >> 4;
        target++;
        point++;
    }
}

/* Draws the segments between consecutive points. */
void St03JitterLine_draw(St03JitterLine *this, Camera *camera) {
    VECTOR *point = this->point;
    s32 *unk100 = this->unk100;
    u32 *color = this->color;
    s32 segments = this->count - 1;
    s32 i = 0;

    /* The match depends on counting the segment before drawing it: the counter steps at the top of the loop. */
    while (i < segments) {
        i++;
        St03JitterLine_drawSegment(this, camera, point, color, *unk100);
        point++;
        unk100++;
        color++;
    }
}

/* Draws the segment from point to the next one: a buildPolyGT4 band across it, as wide as width scales, in the two
 * points' colors, textured with the 16-pixel column of D_800D3A6C's entry unk100. The match depends on reading
 * point[1] whole before subtracting point[0], on z0 and z1, and on the ordering table read between u and v. */
void St03JitterLine_drawSegment(St03JitterLine *this, Camera *camera, VECTOR *point, u32 *color, s32 unk100) {
    VECTOR delta;
    SVECTOR corners[4];
    PolyGT4Shape shape;
    s32 length;
    s32 x, y, z;
    s16 dx, dy;
    s16 z0, z1;
    u_long *ot;
    u8 u;
    u8 v;

    x = point[1].vx;
    y = point[1].vy;
    z = point[1].vz;
    x -= point[0].vx;
    y -= point[0].vy;
    z -= point[0].vz;
    delta.vx = x;
    delta.vy = y;
    delta.vz = z;
    length = vecGetLength(&delta);
    if (length == 0) {
        return;
    }
    dx = (delta.vy * this->width) / length;
    dy = -(delta.vx * this->width) / length;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.v0 = shape.v1 = 0;
    corners[0].vx = point[0].vx - dx;
    corners[0].vy = point[0].vy - dy;
    z0 = point[0].vz;
    corners[0].vz = z0;
    corners[1].vx = point[0].vx + dx;
    corners[1].vy = point[0].vy + dy;
    corners[1].vz = z0;
    corners[2].vx = point[1].vx - dx;
    corners[2].vy = point[1].vy - dy;
    z1 = point[1].vz;
    corners[2].vz = z1;
    corners[3].vx = point[1].vx + dx;
    corners[3].vy = point[1].vy + dy;
    corners[3].vz = z1;
    u = D_800D3A6C[unk100][0];
    ot = camera->ot.slots;
    v = D_800D3A6C[unk100][2];
    shape.u0 = shape.u2 = u;
    shape.u1 = shape.u3 = u + 0xF;
    shape.v2 = shape.v3 = v;
    shape.colors[0] = shape.colors[1] = color[0];
    shape.clut = 0x3FE0;
    shape.colors[2] = shape.colors[3] = color[1];
    shape.tpage = getTPage(0, 1, 512, 0);
    shape.flags = SPRITE_SEMI_TRANS | 1;
    PRIM_BUFFER_FREE = buildPolyGT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
}

/* Lays the targets out evenly from from to to, one per 128 units of length (3 to 8 of them); when their count
 * changes, the points jump straight to their targets. */
void St03JitterLine_layOut(St03JitterLine *this, VECTOR *from, VECTOR *to) {
    VECTOR delta;
    s32 x, y, z;
    s32 count;
    s32 i;

    x = to->vx;
    y = to->vy;
    z = to->vz;
    x -= from->vx;
    y -= from->vy;
    z -= from->vz;
    delta.vx = x;
    delta.vy = y;
    delta.vz = z;
    count = vecGetLength(&delta) / 128 + 1;
    if (count > 8) {
        count = 8;
    }
    if (count < 3) {
        count = 3;
    }
    for (i = 0; i < count; i++) {
        vecLerp(&this->target[i], from, to, (i << 12) / (count - 1));
    }
    if (this->count != count) {
        for (i = 0; i < count; i++) {
            /* The match depends on a three-word copy (Vec3): the loop then walks the points, not the targets. */
            *(Vec3 *)&this->point[i] = *(Vec3 *)&this->target[i];
        }
    }
    this->count = count;
}

/* Gives the inner points color and blacks out both ends. */
void St03JitterLine_setColor(St03JitterLine *this, u32 color) {
    s32 last = this->count - 1;
    s32 i;

    for (i = 1; i < last; i++) {
        this->color[i] = color;
    }
    this->color[last] = 0;
    this->color[0] = 0;
}

/* Fades the points' colors from from (first point) to to (last point); a color is r, g, b in its low three bytes. */
void St03JitterLine_fadeColor(St03JitterLine *this, u32 from, u32 to) {
    VECTOR fromRgb;
    VECTOR toRgb;
    VECTOR rgb;
    u8 *fromBytes = (u8 *)&from;
    u8 *toBytes = (u8 *)&to;
    s32 last;
    s32 i;

    fromRgb.vx = fromBytes[0];
    fromRgb.vy = fromBytes[1];
    fromRgb.vz = fromBytes[2];
    toRgb.vx = toBytes[0];
    toRgb.vy = toBytes[1];
    toRgb.vz = toBytes[2];
    last = this->count - 1;
    for (i = 0; i <= last; i++) {
        vecLerp(&rgb, &fromRgb, &toRgb, (i << 12) / last);
        this->color[i] = rgb.vx | (rgb.vy << 8) | (rgb.vz << 16);
    }
}

/* The entity St03Strike_init constructs (virtual table ST03_STRIKE_VTABLE: St03Strike_tick, St03Strike_draw and
 * St03Strike_destroy): four jittering lines (St03Strike_draw draws all four), a St03Hit (virtual table
 * ST03_HIT_VTABLE) and two collision spheres that join the stage's shapes (St03Strike_tick). */
typedef struct St03Strike {
    /* 0x000 */ Entity entity;
    /* 0x018 */ St03JitterLine lines[4];
    /* 0x548 */ St03Hit hit;
    /* 0x564 */ u8 unk564[4];
    /* 0x568 */ CollisionSphere spheres[2];
    /* 0x5F8 */ s32 width;    /* eased toward spread; the spheres sit width either side of position */
    /* 0x5FC */ VECTOR position;
    /* 0x60C */ s32 spread;   /* how far the lines reach either side of position */
    /* 0x610 */ s32 level;    /* the spheres' radius, the lines' width and their color */
    /* 0x614 */ s32 state;    /* 0 while it grows, 1 once the spheres joined the stage's shapes */
    /* 0x618 */ s32 frames;
} St03Strike; /* size 0x61C */

extern const EntityVtableData ST03_STRIKE_VTABLE;

/* St03JitterLine's empty constructor (St03JitterLine_init), inlined. */
static inline St03JitterLine *St03JitterLine_initInline(St03JitterLine *this) {
    return this;
}

/* Sets the line's jitter (St03JitterLine_setJitter), inlined. */
static inline void St03JitterLine_setJitterInline(St03JitterLine *this, s32 jitter) {
    this->jitter = jitter;
}

/* Clears the hit's knockback (ZERO_VECTOR) and puts both spheres at position, owned by the hit. The match depends on
 * owner being a parameter: its copy (this + 0x548) is made before the ZERO_VECTOR read. */
static inline void unk800D7534InitSpheres(St03Strike *this, Vec3 *position, St03Hit *owner) {
    s32 vx, vy, vz;

    vx = ZERO_VECTOR.vx;
    vy = ZERO_VECTOR.vy;
    vz = ZERO_VECTOR.vz;
    this->hit.knockback.vx = vx;
    this->hit.knockback.vy = vy;
    this->hit.knockback.vz = vz;
    CollisionSphere_init(&this->spheres[0], position, 0, owner);
    CollisionSphere_init(&this->spheres[1], position, 0, owner);
}

/* Constructs an St03Strike at position: its St03Hit (damage 0x40002000, kind 4, with effect) knocks 0x238C to a
 * random side and 0x4718 up, both spheres at position with radius 0 belong to it, and the four lines start as
 * points at position (jitter 0x300). */
St03Strike *St03Strike_init(St03Strike *this, VECTOR *position) {
    St03JitterLine *line;
    s32 left;
    s32 x, y, z;
    Vec3 knockback;
    VECTOR from;
    VECTOR to;
    s32 i;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST03_STRIKE_VTABLE.entries;
    for (line = this->lines, left = 3; left != -1; left--, line++) {
        St03JitterLine_initInline(line);
    }
    this->hit.base.vtable = ST03_HIT_VTABLE;
    this->hit.damage = 0x40002000;
    this->hit.kind = 4;
    this->hit.withEffect = 1;
    unk800D7534InitSpheres(this, (Vec3 *)position, &this->hit);
    knockback.vx = 0x238C;
    knockback.vy = -0x4718;
    knockback.vz = 0;
    if (mersenneTwisterGenerate(&RANDOM) & 1) {
        knockback.vx = -knockback.vx;
    }
    this->spheres[0].entity = &this->entity;
    this->spheres[1].entity = &this->entity;
    this->width = 0;
    this->hit.knockback = knockback;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->spread = 0;
    this->level = 0;
    this->frames = 0;
    this->state = 0;
    vecCopyInline(&from, position);
    vecCopyInline(&to, position);
    for (i = 0; i < 2; i++) {
        St03JitterLine_reset(&this->lines[i], &from, &to);
        St03JitterLine_setJitterInline(&this->lines[i], 0x300);
    }
    from.vx = position->vx;
    from.vy = position->vy - this->spread;
    from.vz = position->vz;
    to.vx = position->vx;
    to.vy = position->vy + this->spread;
    to.vz = position->vz;
    for (i = 0; i < 2; i++) {
        St03JitterLine_reset(&this->lines[i + 2], &from, &to);
        St03JitterLine_setJitterInline(&this->lines[i + 2], 0x300);
    }
    return this;
}

/* listRemove(&this->spheres[i].link), in the access order the game's compiler used (the match depends on it) */
static inline void unk800D7534SphereRemove(St03Strike *this, s32 i) {
    ListNode *link = &this->spheres[i].link;

    this->spheres[i].link.next->prev = this->spheres[i].link.prev;
    link->prev->next = this->spheres[i].link.next;
    this->spheres[i].link.next = link;
    this->spheres[i].link.prev = link;
}

/* St03Strike's tick: while it grows (state 0) level rises by 2 and spread by 0xC and the lines lay out as a cross
 * of spread around position (two across, two up); past level 0x40 the spheres join the stage's shapes and level
 * jumps to 0x80. Then, while level is above 0x60, the spheres sit width either side of position, across on odd
 * frames and up on even ones, with radius level; below, they leave the lists. level falls by 3 a tick and the entity
 * deletes itself when it runs out. The lines take level and a color made of it (red and green swap halves each
 * frame) and move. The match depends on the second lay-out loop indexing lines[i + 2] while the last two loops
 * run one pointer through the four lines, and on the spheres as an array (the inline's index folds into this). */
void St03Strike_tick(St03Strike *this, StageShrine *stage) {
    VECTOR center;
    VECTOR left;
    VECTOR right;
    VECTOR down;
    VECTOR up;
    s32 spread;
    s32 level;
    s32 width;
    u32 color;
    St03JitterLine *line;
    s32 i;

    center = this->position;
    spread = this->spread;
    level = this->level;
    if (this->state == 0) {
        level += 2;
        spread += 0xC;
        if (level > 0x40) {
            spread = 0x600;
            Fight_addStageShape(&stage->base, &this->spheres[0].link);
            Fight_addStageShape(&stage->base, &this->spheres[1].link);
            level = 0x80;
            this->state++;
        }
        left.vx = center.vx - spread;
        left.vy = center.vy;
        left.vz = center.vz;
        right.vx = center.vx + spread;
        right.vy = center.vy;
        right.vz = center.vz;
        down.vx = center.vx;
        down.vy = center.vy - spread;
        down.vz = center.vz;
        up.vx = center.vx;
        up.vy = center.vy + spread;
        up.vz = center.vz;
        for (i = 0; i < 2; i++) {
            St03JitterLine_layOut(&this->lines[i], &left, &right);
        }
        for (i = 0; i < 2; i++) {
            St03JitterLine_layOut(&this->lines[i + 2], &down, &up);
        }
    } else {
        if (level > 0x60) {
            this->width += (spread - this->width) >> 3;
            width = this->width;
            if (this->frames & 1) {
                left.vx = center.vx - width;
                left.vy = center.vy;
                left.vz = center.vz;
                right.vx = center.vx + width;
                right.vy = center.vy;
                right.vz = center.vz;
            } else {
                left.vx = center.vx;
                left.vy = center.vy - width;
                left.vz = center.vz;
                right.vx = center.vx;
                right.vy = center.vy + width;
                right.vz = center.vz;
            }
            this->spheres[0].radius = level;
            this->spheres[1].radius = level;
            this->spheres[0].position.vx = left.vx;
            this->spheres[0].position.vy = left.vy;
            this->spheres[0].position.vz = left.vz;
            this->spheres[1].position.vx = right.vx;
            this->spheres[1].position.vy = right.vy;
            this->spheres[1].position.vz = right.vz;
        } else {
            unk800D7534SphereRemove(this, 0);
            unk800D7534SphereRemove(this, 1);
        }
        level -= 3;
        if (level < 0) {
            entityDelete(&this->entity);
            return;
        }
    }
    if (this->frames++ & 1) {
        color = level | ((level >> 1) << 8) | ((level + 0x7F) << 16);
    } else {
        color = (level >> 1) | (level << 8) | ((level + 0x7F) << 16);
    }
    line = this->lines;
    for (i = 0; i < 2; i++) {
        line->width = level;
        St03JitterLine_setColor(line, color);
        St03JitterLine_move(line, stage);
        line++;
    }
    for (i = 0; i < 2; i++) {
        line->width = level;
        St03JitterLine_setColor(line, color);
        St03JitterLine_move(line, stage);
        line++;
    }
    this->spread = spread;
    this->level = level;
}

/* St03Strike's draw: loads the scratchpad's view matrix (SCRATCH_VIEW_MATRIX) into the GTE and draws the four
 * St03JitterLines. */
void St03Strike_draw(St03Strike *this, Camera *camera) {
    St03JitterLine *line;
    s32 i;

    gte_loadRotTransTempA1(SCRATCH_VIEW_MATRIX);
    line = this->lines;
    for (i = 3; i >= 0; i--) {
        St03JitterLine_draw(line, camera);
        line++;
    }
}

extern const EntityVtableData ST03_PILLAR_VTABLE;

/* Constructs an St03Pillar at position (the stage's tickScenery passes the stage too, unused): its St03Hit (damage
 * 0x40000400, kind 1, with effect) and its sphere (radius 0x60) for it; the point starts at position and drifts toward
 * a random target up to 0xFF away (half a turn of angles), life 0x40 to 0x5F, timer 0x40, ticks from position's pad.
 * The hit first knocks 0x38E0 to a random side and 0x5550 up, then 64 times the drift in x and 0x4000 up. The match
 * depends on the sine and cosine read before the target's stores and on each read of position having its own
 * locals. */
St03Pillar *St03Pillar_init(St03Pillar *this, StageShrine *stage, VECTOR *position) {
    s32 vx, vy, vz;
    s32 x, y, z;
    s32 px, py, pz;
    Vec3 knockback;
    VECTOR push;
    s32 distance;
    s32 angle;
    s32 offsetX, offsetZ;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST03_PILLAR_VTABLE.entries;
    /* St03Hit_init(&this->hit, 0x40000400, &ZERO_VECTOR, 1, 1), inline (the vector read before any store) */
    this->hit.base.vtable = ST03_HIT_VTABLE;
    this->hit.damage = 0x40000400;
    this->hit.kind = 1;
    this->hit.withEffect = 1;
    vx = ZERO_VECTOR.vx;
    vy = ZERO_VECTOR.vy;
    vz = ZERO_VECTOR.vz;
    this->hit.knockback.vx = vx;
    this->hit.knockback.vy = vy;
    this->hit.knockback.vz = vz;
    CollisionSphere_init(&this->sphere, (Vec3 *)position, 0x60, &this->hit);
    knockback.vx = 0x38E0;
    knockback.vy = -0x5550;
    knockback.vz = 0;
    if (mersenneTwisterGenerate(&RANDOM) & 1) {
        knockback.vx = -knockback.vx;
    }
    this->sphere.entity = &this->entity;
    this->hit.knockback = knockback;
    distance = (s32)mersenneTwisterGenerate(&RANDOM) % 256;
    angle = mersenneTwisterGenerate(&RANDOM) & 0x7FF;
    offsetX = (distance * COS_SIN_TABLE[angle].sin) >> 12;
    offsetZ = (distance * COS_SIN_TABLE[angle].cos) >> 12;
    this->target.vx = offsetX;
    this->target.vy = 0;
    this->target.vz = offsetZ;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    px = position->vx;
    py = position->vy;
    pz = position->vz;
    this->target.vx += px;
    this->target.vy += py;
    this->target.vz += pz;
    this->frame = 0;
    this->life = (mersenneTwisterGenerate(&RANDOM) & 0x1F) + 0x40;
    this->height = 0;
    this->timer = 0x40;
    /* one local for the sphere's position, then the hit's knockback (the game's stack keeps its last values) */
    push = *position;
    this->sphere.position.vx = push.vx;
    this->sphere.position.vy = push.vy;
    this->sphere.position.vz = push.vz;
    push.vx = (this->target.vx - position->vx) << 6;
    push.vy = -0x4000;
    push.vz = 0;
    this->hit.knockback.vx = push.vx;
    this->hit.knockback.vy = push.vy;
    this->hit.knockback.vz = push.vz;
    this->ticks = position->pad;
    return this;
}

/* listRemove(&this->sphere.link), in the access order the game's compiler used (the match depends on it) */
static inline void unk800D7B58SphereRemove(St03Pillar *this) {
    ListNode *link = &this->sphere.link;

    this->sphere.link.next->prev = this->sphere.link.prev;
    link->prev->next = this->sphere.link.next;
    this->sphere.link.next = link;
    this->sphere.link.prev = link;
}

/* St03Pillar's tick: the point drifts a 16th of the way to its target in x and z and height a 16th of the way to
 * 0x300; while height is above 0x400 the sphere is out of the lists, else it moves height above the point with radius
 * life and every eighth tick joins the stage's shapes (out of the lists the other ticks). The entity deletes itself
 * when its life or its timer runs out. */
void St03Pillar_tick(St03Pillar *this, StageShrine *stage) {
    VECTOR center;
    ListNode *link;

    this->position.vx += (this->target.vx - this->position.vx) >> 4;
    this->position.vz += (this->target.vz - this->position.vz) >> 4;
    this->height += (0x300 - this->height) >> 4;
    this->frame = mersenneTwisterGenerate(&RANDOM) & 3;
    if (this->height > 0x400) {
        unk800D7B58SphereRemove(this);
    } else {
        center = this->position;
        center.vy -= this->height;
        this->sphere.position.vx = center.vx;
        this->sphere.position.vy = center.vy;
        this->sphere.position.vz = center.vz;
        this->sphere.radius = this->life;
        /* The match depends on link taken here: the second remove shares it and is not merged with the first. */
        link = &this->sphere.link;
        this->ticks++;
        if ((this->ticks & 7) == 0) {
            Fight_addStageShape(&stage->base, link);
        } else {
            unk800D7B58SphereRemove(this);
        }
    }
    this->life -= 2;
    if (this->life <= 0 || --this->timer <= 0) {
        entityDelete(&this->entity);
    }
}

/* An empty asm with no operands: GCC 2.95 moves no instruction across it, so the camera's two loads stay before the
 * position's. */
#define cseBarrier() __asm__ volatile("" : :)

/* St03Pillar's draw: at the position, a semi-transparent quad 0x2C0 high and twice life wide, with frame's 16-pixel
 * column of the picture (CLUT 0x3FE0); its color flickers between two tints as the timer runs out. The match depends
 * on cseBarrier, on x read through this and y and z through position, and on the shape's fields in this order. */
void St03Pillar_draw(St03Pillar *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    MATRIX *matrix;
    VECTOR *position;
    u_long *ot;
    s32 zShift;
    s32 x, y, z;
    u32 level;
    u32 color;
    u8 u;

    gte_loadRotTransTempA2(SCRATCH_VIEW_MATRIX);
    matrix = &m.m;
    position = &this->position;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    cseBarrier();
    x = this->position.vx;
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
    setModelMatrix(matrix);
    corners[0].vy = corners[1].vy = -0x2C0;
    corners[2].vy = corners[3].vy = 0;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    corners[0].vx = corners[2].vx = -this->life;
    corners[1].vx = corners[3].vx = this->life;
    level = this->timer * 2;
    if (level & 2) {
        color = (level + 0x7F) | ((level >> 1) << 8) | (level << 16);
    } else {
        color = (level >> 1) | (level << 8) | ((level + 0x7F) << 16);
    }
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = color;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x3F;
    shape.clut = 0x3FE0;
    shape.tpage = getTPage(0, 1, 512, 0);
    shape.flags = SPRITE_SEMI_TRANS | 1;
    u = this->frame << 4;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0xF;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

extern const EntityVtableData ST03_HIT_EFFECT_VTABLE;

/* The effect St03Hit_apply gives a fighter its withEffect hit (St03HitEffect_init, virtual table
 * ST03_HIT_EFFECT_VTABLE): a flickering square that follows the fighter by its handle and fades. */
typedef struct St03HitEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u32 fighterHandle; /* the fighter's (entityGetHandle) */
    /* 0x1C */ Vec3 position; /* the character's, at construction */
    /* 0x28 */ u8 unk28[0x2C - 0x28];
    /* 0x2C */ s32 scale;      /* the character's height (Fighter_getParams), the square's scale */
    /* 0x30 */ s32 frame;      /* 0, 1, 2: the picture's row */
    /* 0x34 */ s32 angle;      /* random each tick, the square's turn about z */
    /* 0x38 */ s32 brightness; /* 0xFF at construction, fades by 4 a tick */
} St03HitEffect;

/* Constructs a St03HitEffect for a character: its handle, its position and its height. */
St03HitEffect *St03HitEffect_init(St03HitEffect *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_HIT_EFFECT_VTABLE.entries;
    this->fighterHandle = entityGetHandle(&fighter->entity);
    Fighter_getTopPosition(fighter, &this->position);
    this->scale = Fighter_getParams(fighter)->height;
    this->frame = 0;
    this->angle = 0;
    this->brightness = 0xFF;
    return this;
}

/* St03HitEffect's tick: follows the character; deletes itself once the character is gone or brightness has faded
 * out (4 a frame); meanwhile takes the character's position, a new random angle and steps frame through 0, 1, 2. */
void St03HitEffect_tick(St03HitEffect *this) {
    Fighter *fighter = (Fighter *)getEntityByHandle(this->fighterHandle);

    if (fighter == NULL) {
        entityDelete(&this->entity);
        return;
    }
    Fighter_getTopPosition(fighter, &this->position);
    this->angle = mersenneTwisterGenerate(&RANDOM);
    this->frame++;
    if (this->frame >= 3) {
        this->frame = 0;
    }
    this->brightness -= 4;
    if (this->brightness <= 0) {
        entityDelete(&this->entity);
    }
}


/* St03HitEffect's draw: the square of ST03_HIT_EFFECT_CORNERS turned about z by angle and scaled by scale at the
 * character's position, with frame's 32-pixel row of the 32 by 32 picture at (0xA0, 0) of the texture page at
 * (512, 256) and the CLUT at (528, 504), semi-transparent in brightness grey. The match depends on the depth read
 * first and the ordering table after the matrix's translation, on the matrix passed through one pointer, and on the
 * shape's fields in this order with the uv bytes stored as chains. */
void St03HitEffect_draw(St03HitEffect *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    s32 depth = camera->zShift + 1;
    u_long *ot;
    MatrixWords m;
    MATRIX *matrix;
    PolyFT4Shape shape;
    Vec3 *position;
    s32 x, y, z;
    u8 v;

    matrix = &m.m;
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    position = &this->position;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    ot = camera->ot.slots;
    matrixSetRotationZ(matrix, this->angle);
    matrixScale(matrix, this->scale, this->scale, this->scale);
    setModelMatrix(matrix);
    shape.corners[0] = &ST03_HIT_EFFECT_CORNERS[0];
    shape.corners[1] = &ST03_HIT_EFFECT_CORNERS[1];
    shape.corners[2] = &ST03_HIT_EFFECT_CORNERS[2];
    shape.corners[3] = &ST03_HIT_EFFECT_CORNERS[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xA0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xBF;
    shape.clut = getClut(528, 504);
    shape.tpage = getTPage(0, 1, 512, 256);
    shape.flags = SPRITE_SEMI_TRANS | 1;
    shape.color = this->brightness | (this->brightness << 8) | (this->brightness << 16);
    v = this->frame << 5;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0x1F;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, depth);
}

/* The entity class func_800D8374 constructs (virtual table D_800D3ABC). */
typedef struct Unk800D8374 {
    /* 0x000 */ Entity entity;
    /* 0x018 */ u32 colors[9][7]; /* greys, by row and column: 0x80 at column 0 down to the stage's brightness */
    /* 0x114 */ s32 unk114;
    /* 0x118 */ Vec3 unk118;
} Unk800D8374;

extern const EntityVtableData D_800D3ABC;

/* Constructs an entity of the class of virtual table D_800D3ABC: 0x114 0x200, the vector at 0x118 zero. */
Unk800D8374 *func_800D8374(Unk800D8374 *this) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3ABC.entries;
    this->unk114 = 0x200;
    this->unk118.vx = 0;
    this->unk118.vy = 0;
    this->unk118.vz = 0;
    return this;
}

/* Unk800D8374's tick: each row of colors fades from grey 0x80 to the stage's brightness across its columns; unk114
 * steps and unk118 adds its sine and cosine to vx and vy, and 1 to vz. */
void func_800D83C0(Unk800D8374 *this, StageShrine *stage) {
    s32 row;
    s32 column;
    s32 level;
    s32 fade = 0x80 - stage->brightness;

    for (row = 0; row < 9; row++) {
        for (column = 0; column < 7; column++) {
            level = 0x80 - column * fade / 6;
            this->colors[row][column] = level | (level << 8) | (level << 16);
        }
    }
    this->unk114++;
    this->unk118.vx += COS_SIN_TABLE[this->unk114 & 0xFFF].sin;
    this->unk118.vy += COS_SIN_TABLE[this->unk114 & 0xFFF].cos;
    this->unk118.vz++;
}

/* Unk800D8374's draw: an 8 by 6 grid of grey quads, each cell coloured by the four colours around it in colors,
 * a row at a time at x -0x1800 stepping 0x600 and z -0xC00 stepping 0x400, while its center (D_800D3AA8 moved
 * 0x600 in x a row) is visible; the 0x3F square picture at (u, v) of the 4-bit texture page at x 512 and the
 * CLUT at (0x3FE1). The match depends on z stepped in the inner loop's increment with column. */
void func_800D849C(Unk800D8374 *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    MatrixWords m;
    SVECTOR corners[4];
    PolyGT4Shape shape;
    VECTOR center;
    u_long *ot;
    s32 zShift;
    s32 row;
    s32 column;
    s32 x;
    s32 z;
    void *packet;
    u8 u;
    u8 v;

    packet = PRIM_BUFFER_FREE;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = 0x80;
    m.m.t[1] = 0x100;
    m.m.t[2] = 0x580;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setModelMatrix(&m.m);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    corners[0].vy = corners[1].vy = corners[2].vy = corners[3].vy = 0;
    shape.flags = 0;
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.clut = 0x3FE1;
    shape.tpage = 0x28;
    u = 0x80 | ((this->unk118.vx >> 11) & 0x3F);
    v = 0x80 | ((this->unk118.vy >> 10) & 0x3F);
    shape.u0 = shape.u2 = u;
    shape.u1 = shape.u3 = u + 0x3F;
    shape.v0 = shape.v1 = v;
    shape.v2 = shape.v3 = v + 0x3F;
    center = D_800D3AA8.center;
    x = -0x1800;
    for (row = 0; row < 8; row++) {
        center.vx += 0x600;
        if (cameraIsSphereVisible(camera, &center, 0x600)) {
            z = -0xC00;
            for (column = 0; column < 6; column++, z += 0x400) {
                corners[0].vx = corners[2].vx = x;
                corners[1].vx = corners[3].vx = x + 0x600;
                corners[0].vz = corners[1].vz = z;
                corners[2].vz = corners[3].vz = z + 0x400;
                shape.colors[0] = this->colors[row][column];
                shape.colors[1] = this->colors[row + 1][column];
                shape.colors[2] = this->colors[row][column + 1];
                shape.colors[3] = this->colors[row + 1][column + 1];
                packet = buildPolyGT4(&shape, packet, ot, zShift);
            }
        }
        x += 0x600;
    }
    PRIM_BUFFER_FREE = packet;
}

/* The stage's destructor: the group, the sprite, unlinks its collision link, then Fight's destructor. */
void StageShrine_destroy(StageShrine *this, s32 flags) {
    ListNode *node;

    groupDestroy(&this->group, DESTROY_BASES);
    spriteDestroy(&this->sprite, DESTROY_BASES);
    /* listRemove(&this->collisionLink.link), in the access order the game's compiler used */
    node = &this->collisionLink.link;
    this->collisionLink.link.next->prev = this->collisionLink.link.prev;
    node->prev->next = this->collisionLink.link.next;
    this->collisionLink.link.next = node;
    this->collisionLink.link.prev = node;
    Fight_destroy(&this->base, flags);
}

/* Returns the stage's phase. */
s32 StageShrine_getPhase(StageShrine *this) {
    return this->phase;
}

/* St03PaletteLoad's destructor. */
void St03PaletteLoad_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03GroupDrawer's destructor. */
void St03GroupDrawer_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03Hit's destructor: CollisionOwner's, inlined. */
void St03Hit_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Constructs a St03Hit with its damage, knockback, kind and withEffect.
 * The match depends on reading the vector's three words before storing any, as vecCopy does. */
St03Hit *St03Hit_init(St03Hit *this, s32 damage, Vec3 *knockback, s32 kind, s32 withEffect) {
    s32 x, y, z;

    this->base.vtable = ST03_HIT_VTABLE;
    this->damage = damage;
    this->kind = kind;
    this->withEffect = withEffect;
    x = knockback->vx;
    y = knockback->vy;
    z = knockback->vz;
    this->knockback.vx = x;
    this->knockback.vy = y;
    this->knockback.vz = z;
    return this;
}

/* Sets the hit's knockback, reading all three components before writing any (game.bin's Hit_setKnockback is the
 * same function). */
void St03Hit_setKnockback(St03Hit *this, VECTOR *knockback) {
    s32 x, y, z;

    x = knockback->vx;
    y = knockback->vy;
    z = knockback->vz;
    this->knockback.vx = x;
    this->knockback.vy = y;
    this->knockback.vz = z;
}

/* St03Lift's destructor. */
void St03Lift_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of St03LiftPart (virtual tables ST03_LIFT_PART_VTABLE and ST03_LIFT_PART_HIT_VTABLE). */
void St03LiftPart_destroy(St03LiftPart *this, s32 flags) {
    this->hit.base.vtable = ST03_LIFT_PART_HIT_VTABLE;
    this->base.entity.vtable = &ST03_LIFT_PART_VTABLE.entity;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    partRemove(this);
    this->hit.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->base.entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03MeshMover's destructor. */
void St03MeshMover_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03Screen's destructor. */
void St03Screen_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03Spinner's destructor. */
void St03Spinner_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03BoltSource's destructor. */
void St03BoltSource_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03Scroller's destructor. */
void St03Scroller_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03FastScroller's destructor. */
void St03FastScroller_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs a St03FastScroller at pos: a St03Scroller with virtual table ST03_FAST_SCROLLER_VTABLE, speed doubled. */
St03Scroller *St03FastScroller_init(St03Scroller *this, Vec3 *pos) {
    return st03_initFastScroller(this, pos);
}

/* St03JitterLine_layOut from point to the last point. */
void St03JitterLine_layOutFrom(St03JitterLine *this, VECTOR *point) {
    St03JitterLine_layOut(this, point, &this->point[this->count - 1]);
}

/* St03JitterLine_layOut from the last point to point. */
void St03JitterLine_layOutTo(St03JitterLine *this, VECTOR *point) {
    St03JitterLine_layOut(this, &this->point[this->count - 1], point);
}

/* St03JitterLine_fadeColor from color to the last point's color. */
void St03JitterLine_fadeColorFrom(St03JitterLine *this, u32 color) {
    St03JitterLine_fadeColor(this, color, this->color[this->count - 1]);
}

/* St03JitterLine_fadeColor from the last point's color to color. */
void St03JitterLine_fadeColorTo(St03JitterLine *this, u32 color) {
    St03JitterLine_fadeColor(this, this->color[this->count - 1], color);
}

/* Sets the range of the points' random offset. */
void St03JitterLine_setJitter(St03JitterLine *this, s32 jitter) {
    this->jitter = jitter;
}

/* Sets width. */
void St03JitterLine_setWidth(St03JitterLine *this, s32 width) {
    this->width = width;
}

/* Returns this: an empty constructor of St03JitterLine (hypothesis: it follows its methods; nothing calls it). */
St03JitterLine *St03JitterLine_init(St03JitterLine *this) {
    return this;
}

/* St03Strike's destructor: its spheres' (last first) and its St03Hit's, inlined. */
void St03Strike_destroy(St03Strike *this, s32 flags) {
    this->spheres[1].vtable = COLLISION_SHAPE_VTABLE;
    unk800D7534SphereRemove(this, 1);
    this->spheres[0].vtable = COLLISION_SHAPE_VTABLE;
    unk800D7534SphereRemove(this, 0);
    this->hit.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03Pillar's destructor: its member's and its base's inlined, then entityDestroy. */
void St03Pillar_destroy(St03Pillar *this, s32 flags) {
    this->sphere.vtable = COLLISION_SHAPE_VTABLE;
    unk800D7B58SphereRemove(this);
    this->hit.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St03HitEffect's destructor. */
void St03HitEffect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3ABC, which func_800D8374 installs. */
void func_800D8DF4(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* the virtual tables, then the item spawner's points */

/* The grid entity's virtual table, installed by func_800D8374. */
const EntityVtableData D_800D3ABC VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800D83C0),
        VTABLE_ENTRY(0, func_800D849C),
        VTABLE_ENTRY(0, func_800D8DF4),
    },
    VTABLE_END,
};

const EntityVtableData ST03_HIT_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03HitEffect_tick),
        VTABLE_ENTRY(0, St03HitEffect_draw),
        VTABLE_ENTRY(0, St03HitEffect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_PILLAR_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03Pillar_tick),
        VTABLE_ENTRY(0, St03Pillar_draw),
        VTABLE_ENTRY(0, St03Pillar_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_STRIKE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03Strike_tick),
        VTABLE_ENTRY(0, St03Strike_draw),
        VTABLE_ENTRY(0, St03Strike_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_FAST_SCROLLER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03FastScroller_tick),
        VTABLE_ENTRY(0, St03FastScroller_draw),
        VTABLE_ENTRY(0, St03FastScroller_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_SCROLLER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03Scroller_tick),
        VTABLE_ENTRY(0, St03Scroller_draw),
        VTABLE_ENTRY(0, St03Scroller_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_DROP_BLOCK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03DropBlock_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St03DropBlock_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_BOLT_SOURCE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03BoltSource_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St03BoltSource_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_SPINNER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03Spinner_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St03Spinner_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_SCREEN_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03Screen_tick),
        VTABLE_ENTRY(0, St03Screen_draw),
        VTABLE_ENTRY(0, St03Screen_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_MESH_MOVER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03MeshMover_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St03MeshMover_destroy),
    },
    VTABLE_END,
};

const VtableEntry ST03_LIFT_PART_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x40),
    VTABLE_ENTRY(0, St03Hit_apply),
    VTABLE_ENTRY(-0x40, St03LiftPart_destroy),
    VTABLE_END,
};

/* The lift part's virtual table with its own destructor and offset motion. */
const St03LiftVtable ST03_LIFT_PART_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03Lift_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St03LiftPart_destroy),
    },
    VTABLE_ENTRY(0, St03LiftPart_moveOffset),
    VTABLE_END,
};

/* The base lift's virtual table, including its offset motion. */
const St03LiftVtable ST03_LIFT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03Lift_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St03Lift_destroy),
    },
    VTABLE_ENTRY(0, St03Lift_moveOffset),
    VTABLE_END,
};

const VtableEntry ST03_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, St03Hit_apply),
    VTABLE_ENTRY(0, St03Hit_destroy),
    VTABLE_END,
};

const EntityVtableData ST03_GROUP_DRAWER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, entityTick),
        VTABLE_ENTRY(0, St03GroupDrawer_draw),
        VTABLE_ENTRY(0, St03GroupDrawer_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST03_PALETTE_LOAD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St03PaletteLoad_tick),
        VTABLE_ENTRY(0, St03PaletteLoad_draw),
        VTABLE_ENTRY(0, St03PaletteLoad_destroy),
    },
    VTABLE_END,
};

const VtableEntry STAGE_SHRINE_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageShrine_startRound),
    VTABLE_ENTRY(0, Fight_tick),
    VTABLE_ENTRY(0, Fight_createController),
    VTABLE_ENTRY(0, StageShrine_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, Fight_prepareNextRound),
    VTABLE_ENTRY(0, StageShrine_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, StageShrine_createNodeEntity),
    VTABLE_ENTRY(0, Fight_isFallen),
    VTABLE_ENTRY(0, Fight_updateCamera),
    VTABLE_ENTRY(0, StageShrine_destroy),
    VTABLE_END,
};
const ItemSpawnPoint ST03_ITEM_SPAWN_POINTS[6] = {
    /* flags, kind, x, y, z */
    { 0, -7, -0x980, -0x700, 0 },
    { 0, -7, 0x780, -0x700, 0 },
    { 0, -4, -0x800, -0x300, 0 },
    { 0, -4, 0x780, -0x400, 0 },
    { 0, -0xA, -0x80, -0xB00, 0 },
    { -1, 0, 0, 0, 0 },
};
