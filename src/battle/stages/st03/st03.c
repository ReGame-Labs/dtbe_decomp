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
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/scene_graph.h"
#include "engine/gfx/sprite.h"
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
    /* 0xD50 */ s32 liftRaised; /* the scenery's phase, 0 to 5 (StageShrine_tickScenery); while set, the lifts move
                                 * out (St03Lift_moveOffset); func_800D878C reads it */
    /* 0xD54 */ u32 phaseTimer; /* frames in the waiting phases */
    /* 0xD58 */ s32 brightness; /* 0x80, stepped down by 4 to 0x20 and back (StageShrine_tickScenery); the scenery
                                 * entities shade by it */
    /* 0xD5C */ s32 ticks;
    /* 0xD60 */ Sprite sprite; /* the 0xA0 by 0xAE TIM image at (0x240, 0) of VRAM, dithered */
    /* 0xD78 */ Group group; /* drawn by St03GroupDrawer (st03_drawGroup) */
} StageShrine;

/* The entity that draws the stage's group (St03GroupDrawer_draw). */
typedef struct St03GroupDrawer {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageShrine *stage;
} St03GroupDrawer;

/* The stage's entity func_800D59C8 constructs: it shows and hides one node of
 * a mesh scene (meshSceneShowNode/meshSceneHideNode). */
typedef struct Unk800D59C8 {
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
    /* 0x58 */ s32 strikeDelay; /* 0x20-frame steps left before the next Unk800D7534 */
} Unk800D59C8;

extern EntityVtable ST03_GROUP_DRAWER_VTABLE;

void st03_drawScenery(StageShrine *this);

/* the virtual tables the functions below install, and the data they read */
extern EntityVtable ST03_MESH_MOVER_VTABLE;

extern VtableEntry STAGE_SHRINE_VTABLE[];

/* An arena collision line as the stage defines it: its ends. */
typedef struct St03LineEnds {
    /* 0x0 */ DVECTOR from;
    /* 0x4 */ DVECTOR to;
} St03LineEnds;

extern St03LineEnds ST03_TERRAIN_LINE_ENDS[2];
extern TerrainLine ST03_TERRAIN_LINES[2];
extern RECT ST03_SPRITE_CLUT_RECT; /* the sprite's CLUT: 256 by 1 at (0, 0x1E0) */
extern RECT ST03_SPRITE_IMAGE_RECT; /* its pixels: 0xA0 by 0xAE at (0x240, 0) */

/* The overlay is one object: its .rodata is the functions' data in their order (the C's jump tables among it), then
 * the virtual tables (at the end of the file) */
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_TERRAIN_LINE_ENDS);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_SPRITE_CLUT_RECT);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_SPRITE_IMAGE_RECT);

/* Constructs the stage: Fight, with virtual table STAGE_SHRINE_VTABLE, its sprite, its group, its two collision
 * lines (the walls at x -0x504 and 0x3FC), built from ST03_TERRAIN_LINE_ENDS and linked into COLLISION_LINKS, and the sprite's
 * image already in VRAM, dithered. */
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
    tim.crect = &ST03_SPRITE_CLUT_RECT;
    tim.prect = &ST03_SPRITE_IMAGE_RECT;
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
    } unk18;
    /* 0x68 */ s32 frames;
} St03PaletteLoad;

/* The entity class func_800D69C4 constructs at a position (virtual table D_800D3B84); func_800D8B4C's
 * derives from it. 0x2C is 4 plus a 256th of how far the position is in front of z 0x1000. */
typedef struct Unk800D69C4 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ u8 unk24[0x2C - 0x24];
    /* 0x2C */ s32 unk2C;     /* how far it moves left each tick */
    /* 0x30 */ u8 brightness; /* the stage's, each tick: the quad's grey */
} Unk800D69C4;

extern EntityVtable D_800D3B84;

extern EntityVtable D_800D3B5C;

Unk800D69C4 *func_800D69C4(Unk800D69C4 *this, Vec3 *pos);
St03PaletteLoad *St03PaletteLoad_init(St03PaletteLoad *this);

/* Constructs a scroller at pos (func_800D69C4). The game passes pos through an inline parameter, as
 * st03_initFastScroller does: its copy is the register the game keeps &pos in for every later call. */
static inline Unk800D69C4 *st03_initScroller(Unk800D69C4 *this, Vec3 *pos) {
    return func_800D69C4(this, pos);
}

/* Constructs func_800D69C4's entity at pos with virtual table D_800D3B5C, moving twice as fast: the body of
 * func_800D8B4C, which StageShrine_startRound inlines. */
static inline Unk800D69C4 *st03_initFastScroller(Unk800D69C4 *this, Vec3 *pos) {
    func_800D69C4(this, pos);
    this->entity.vtable = &D_800D3B5C;
    this->unk2C *= 2;
    return this;
}

extern u8 ST03_ITEM_SPAWN_POINTS[];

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
    this->liftRaised = 0;
    this->phaseTimer = 0;
    this->brightness = 0x80;
    this->ticks = 0;
    {
        Unk800D69C4 *scroller = entityOperatorNew(sizeof(Unk800D69C4));

        pos.vx = 0;
        pos.vy = -0x1F6;
        pos.vz = -0x3C0;
        Fight_addEntity(&this->base, &st03_initScroller(scroller, &pos)->entity);
    }
    {
        Unk800D69C4 *scroller = entityOperatorNew(sizeof(Unk800D69C4));

        pos.vx = 0;
        pos.vy = -0xB8;
        pos.vz = 0x51A;
        Fight_addStageEntity(&this->base, &st03_initScroller(scroller, &pos)->entity);
    }
    {
        Unk800D69C4 *scroller = entityOperatorNew(sizeof(Unk800D69C4));

        pos.vx = 0;
        pos.vy = 0x26;
        pos.vz = 0xB43;
        Fight_addStageEntity(&this->base, &st03_initScroller(scroller, &pos)->entity);
    }
    {
        Unk800D69C4 *scroller = entityOperatorNew(sizeof(Unk800D69C4));

        pos.vx = -0x800;
        pos.vy = -0x100;
        pos.vz = 0x200;
        Fight_addStageEntity(&this->base, &st03_initFastScroller(scroller, &pos)->entity);
    }
    {
        Unk800D69C4 *scroller = entityOperatorNew(sizeof(Unk800D69C4));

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
    /* 0x0C */ s32 withEffect; /* St03Hit_apply gives the hit fighter a func_800D80DC entity */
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

/* The class St03LiftPart_init constructs on St03Lift_init's entity (virtual table ST03_LIFT_PART_VTABLE, and D_800D3C74
 * for its St03Hit at 0x40), with a part at 0x60. */
typedef struct St03LiftPart {
    /* 0x00 */ St03Lift base;
    /* 0x40 */ St03Hit unk40;
    /* 0x5C */ u8 unk5C[0x60 - 0x5C];
    /* 0x60 */ CollisionSphere part;
} St03LiftPart;

/* The entity func_800D5464 makes for a mesh of the stage (StageShrine_createNodeEntity), at position: 0x2C0, 0x40
 * and 0x80 at 0x1C-0x1F. */
typedef struct Unk800D5464 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ s16 unk1C;
    /* 0x1E */ u8 unk1E;
    /* 0x1F */ u8 unk1F;
    /* 0x20 */ VECTOR position;  /* its tick copies the four words, pad included */
    /* 0x30 */ s32 bob;     /* added to position.vy: the sine of 0x34, by 64 */
    /* 0x34 */ s32 counter;
} Unk800D5464; /* size 0x38 */

/* The entity func_800D5804 makes for a mesh of the stage (StageShrine_createNodeEntity), at position (StageMeshMover's
 * layout): the mesh turned about x and spun about y, scaled up while the stage's liftRaised is 2 and down at 4
 * (func_800D5880). */
typedef struct Unk800D5804 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ VECTOR position;
    /* 0x2C */ s32 scale; /* of the mesh: eases to 0x1000 at liftRaised 2, to 0 at 4 */
    /* 0x30 */ s32 angle; /* about y */
    /* 0x34 */ s32 spin;  /* angle's step: 0x10, up to 0x60 once scale passes 0xC00, down to 0 at liftRaised 4 */
} Unk800D5804; /* size 0x38 */

/* A falling block (St03DropBlock_init, made by StageShrine_createNodeEntity for a node of a mesh scene): a St03Hit
 * at 0x18 and a CollisionSphere part at 0x38 for it, positions in 256ths, and a state (0xCC) its tick steps. */
typedef struct St03DropBlock {
    /* 0x00 */ Entity entity;
    /* 0x18 */ St03Hit unk18;
    /* 0x34 */ u8 unk34[0x38 - 0x34];
    /* 0x38 */ CollisionSphere part;
    /* 0x80 */ Mesh *mesh;
    /* 0x84 */ MeshScene *meshScene;
    /* 0x88 */ s32 node;
    /* 0x8C */ VECTOR position;  /* in 256ths */
    /* 0x9C */ VECTOR home; /* the position at construction, in 256ths */
    /* 0xAC */ Fighter *riders[2]; /* their weights add to the entity's */
    /* 0xB4 */ s32 unkB4;
    /* 0xB8 */ s32 unkB8;
    /* 0xBC */ s32 unkBC;  /* the speed St03DropBlock_push keeps */
    /* 0xC0 */ s32 unkC0;
    /* 0xC4 */ s32 unkC4;   /* a countdown of state 2 */
    /* 0xC8 */ s32 unkC8;   /* counts the ticks from a random start */
    /* 0xCC */ s32 state;
} St03DropBlock; /* size 0xD0 */

St03Lift *St03Lift_init(St03Lift *this, MeshScene *meshScene, s32 node, Vec3 *pos);
St03LiftPart *St03LiftPart_init(St03LiftPart *this, MeshScene *meshScene, s32 node, Vec3 *pos);
StageMeshMover *St03MeshMover_init(StageMeshMover *this, Mesh *mesh, Vec3 *pos);
Unk800D5464 *func_800D5464(Unk800D5464 *this, Mesh *mesh, Vec3 *pos);
Unk800D5804 *func_800D5804(Unk800D5804 *this, Mesh *mesh, Vec3 *pos);
Unk800D59C8 *func_800D59C8(Unk800D59C8 *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos);
St03DropBlock *St03DropBlock_init(St03DropBlock *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos);
St03GroupDrawer *St03GroupDrawer_init(St03GroupDrawer *this, StageShrine *stage);

/* The `new` of each entity class StageShrine_createNodeEntity makes for a mesh: entityOperatorNew's memory, constructed
 * for the mesh (and its node) at pos. The match depends on pos passing through the inline's parameter, which puts its
 * address in a register before the allocation, as the game has it. */
static inline Entity *st03_newMeshMover(Mesh *mesh, Vec3 *pos) {
    return &St03MeshMover_init(entityOperatorNew(sizeof(StageMeshMover)), mesh, pos)->entity;
}

static inline Entity *st03_newUnk800D5464(Mesh *mesh, Vec3 *pos) {
    return &func_800D5464(entityOperatorNew(sizeof(Unk800D5464)), mesh, pos)->entity;
}

static inline Entity *st03_newUnk800D5804(Mesh *mesh, Vec3 *pos) {
    return &func_800D5804(entityOperatorNew(sizeof(Unk800D5804)), mesh, pos)->entity;
}

static inline Entity *st03_newUnk800D59C8(MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    return &func_800D59C8(entityOperatorNew(sizeof(Unk800D59C8)), meshScene, node, mesh, pos)->entity;
}

static inline Entity *st03_newDropBlock(MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    return &St03DropBlock_init(entityOperatorNew(sizeof(St03DropBlock)), meshScene, node, mesh, pos)->entity;
}

/* The stage's override of Fight_createNodeEntity: node 26's mesh moves from the scene's list to the stage's own group
 * (drawn by a St03GroupDrawer, added to the entities); 18 is a lift and 17 a lift part, at (-0x80, -0x600 or -0x602,
 * 0); 19-20 get a St03MeshMover, 22 a func_800D5464 entity, 23-25 a func_800D5804 one, 0, 5 and 6 a func_800D59C8 one
 * and 1-4 and 7-14 falling blocks, each at the node's world translation; 27 and 28 are hidden. Other nodes get no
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
            return st03_newUnk800D5464(mesh, &pos);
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
            return st03_newUnk800D5804(mesh, &pos);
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
            return st03_newUnk800D59C8(meshScene, node, mesh, &pos);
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

/* The entity class func_800D7B58 constructs (virtual table D_800D3B0C): an St03Hit base at 0x18 and a sphere at
 * 0x38 (CollisionSphere_init's class) that follows a point drifting toward its target, as high above it as height and
 * as wide as life. */
typedef struct Unk800D7B58 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ St03Hit unk18;
    /* 0x34 */ u8 unk34[0x38 - 0x34];
    /* 0x38 */ CollisionSphere unk38;
    /* 0x80 */ s32 ticks;
    /* 0x84 */ VECTOR position;
    /* 0x94 */ VECTOR target;
    /* 0xA4 */ s32 unkA4; /* 0..3 at random each tick */
    /* 0xA8 */ s32 life;  /* the sphere's radius, 2 less per tick */
    /* 0xAC */ s32 height; /* closes on 0x300 by a 16th per tick; above 0x400 the sphere is left out */
    /* 0xB0 */ s32 timer;
} Unk800D7B58;

Unk800D7B58 *func_800D7B58(Unk800D7B58 *this, StageShrine *stage, VECTOR *position);

/* The base's scenery tick, then, unless func_8006F144, one step of the scenery's six phases (liftRaised): wait 0x200
 * frames, dim by 4 down to 0x20, wait 0x50, for 0xB4 frames a func_800D7B58 spark every 8 ticks at (-0x80, -0x500, 0)
 * unless the round is over, wait 0x50, brighten by 4 back to 0x80. The match depends on the spark's position built in
 * one local and passed as a whole copy. */
void StageShrine_tickScenery(StageShrine *this) {
    Fight_tickScenery(&this->base);
    if (func_8006F144(&this->base) != 0) {
        return;
    }
    switch (this->liftRaised) {
        case 0:
            if (++this->phaseTimer >= 0x200) {
                this->phaseTimer = 0;
                this->liftRaised = 1;
            }
            break;
        case 1:
            this->brightness -= 4;
            if (this->brightness <= 0x20) {
                this->liftRaised = 2;
            }
            break;
        case 2:
            if (++this->phaseTimer > 0x50) {
                this->phaseTimer = 0;
                this->liftRaised = 3;
            }
            break;
        case 3:
            if ((this->ticks & 7) == 0 && !Fight_isRoundOver(&this->base)) {
                VECTOR position;
                VECTOR offset;

                memset(&offset, 0, sizeof(offset));
                offset.vx = -0x80;
                offset.vy = -0x500;
                offset.pad = this->ticks >> 2;
                position = offset;
                Fight_addStageEntity(&this->base, NEW_ENTITY(sizeof(Unk800D7B58), func_800D7B58, this, &position));
            }
            if (++this->phaseTimer > 0xB4) {
                this->phaseTimer = 0;
                this->liftRaised = 4;
            }
            break;
        case 4:
            if (++this->phaseTimer > 0x50) {
                this->phaseTimer = 0;
                this->liftRaised = 5;
            }
            break;
        case 5:
            this->brightness += 4;
            if (this->brightness >= 0x80) {
                this->liftRaised = 0;
            }
            break;
    }
    this->ticks++;
}

INCLUDE_RODATA("st03/nonmatchings/st03", ST03_SCENERY_POINT);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D38DC);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D38E4);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D38EC);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D38F4);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D38FC);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3904);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D390C);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D394C);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3950);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3954);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_PALETTE_LOADS);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D39AC);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_BOLT_POINTS);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3A4C);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3A6C);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3A88);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3AA8);

/* The base's Fight_drawWorld, then the stage's own part (st03_drawScenery). */
void StageShrine_drawWorld(void *this) {
    Fight_drawWorld(this);
    st03_drawScenery(this);
}

extern SVECTOR ST03_SCENERY_POINT; /* projected for the scenery's screen height */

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
    RotTransPers(&ST03_SCENERY_POINT, &screen, &depth, &flag);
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

extern EntityVtable ST03_PALETTE_LOAD_VTABLE;

/* Constructs an St03PaletteLoad with everything cleared, the twenty words last first. */
St03PaletteLoad *St03PaletteLoad_init(St03PaletteLoad *this) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST03_PALETTE_LOAD_VTABLE;
    for (i = 19; i >= 0; i--) {
        this->unk18.words[i] = 0;
    }
    this->frames = 0;
    return this;
}

/* Not matched yet (BLOCKED.md): St03PaletteLoad's tick. Works out the 15-bit colours each frame in the four runs the
 * loads upload (ST03_PALETTE_LOADS): 0-4 cycle five HSV colours, 6-8 turn their hue with frames, 10-23 pulse their
 * value on a sine, 24-39 fade fixed colours by the stage's brightness. */
INCLUDE_ASM("st03/nonmatchings/st03", St03PaletteLoad_tick);

/* One VRAM upload of St03PaletteLoad_draw: the rectangle, the first halfword of the entity's colours (0x18) and
 * how many words to copy from there. */
typedef struct Unk800D3964 {
    /* 0x0 */ RECT *rect;
    /* 0x4 */ s32 start;
    /* 0x8 */ s32 words;
} Unk800D3964;

extern Unk800D3964 ST03_PALETTE_LOADS[6];

/* St03PaletteLoad's draw: one DR_LOAD per rectangle of ST03_PALETTE_LOADS, filled with its run of the colours at 0x18
 * and added to the camera's first-drawn slot. */
void St03PaletteLoad_draw(St03PaletteLoad *this, Camera *camera) {
    u_long *ot = camera->ot.firstDrawn;
    u32 colors = (u32)this->unk18.words;
    Unk800D3964 *load = ST03_PALETTE_LOADS;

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
    this->entity.vtable = &ST03_GROUP_DRAWER_VTABLE;
    this->stage = stage;
    return this;
}

/* St03GroupDrawer's draw: draws the stage's group (st03_drawGroup) unless bit 8 of its flags is set. */
void St03GroupDrawer_draw(St03GroupDrawer *this, Camera *camera) {
    if (!Fight_isContinueShown(&this->stage->base)) {
        st03_drawGroup(this->stage, camera);
    }
}

extern VtableEntry ST03_HIT_VTABLE[];

struct Unk800D80DC *func_800D80DC(struct Unk800D80DC *this, Fighter *fighter);

/* St03Hit's slot 0x08: when getHitFighter finds a fighter in sum, adds its damage (saturating at HIT_DAMAGE_MASK),
 * its kind and its knockback into sum, whose flags get its own; withEffect gives the fighter a new Unk800D80DC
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
        Fighter_addEntity((Fighter *)fighter, NEW_ENTITY(0x3C, func_800D80DC, (Fighter *)fighter));
    }
}

/* The virtual table of St03Lift (ST03_LIFT_VTABLE): Entity's four entries, then the class's own method, which
 * moves the offset (St03Lift_moveOffset; St03LiftPart's St03LiftPart_moveOffset). */
typedef struct St03LiftVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry unk20; /* (this, stage) */
} St03LiftVtable;

/* The sound of a lift or a block that stops against something. */
#define ST03_SOUND_LAND 0x62
/* The sound of a bolt striking (func_800D5ADC). */
#define ST03_SOUND_STRIKE 0x61

extern St03LiftVtable ST03_LIFT_VTABLE;

extern VtableEntry D_800D3C74[];
extern St03LiftVtable ST03_LIFT_PART_VTABLE;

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
    St03LiftVtable *vtable = (St03LiftVtable *)this->entity.vtable;
    Mesh *mesh;

    vtable->unk20.func((u8 *)this + vtable->unk20.delta, stage);
    mesh = meshSceneGetMesh(this->meshScene, this->node);
    meshSetPosition(mesh, &this->position);
    matrixTranslate(&mesh->object.transform.local.m, this->offset.vx, this->offset.vy, this->offset.vz);
}

/* St03Lift's own method: while the stage's liftRaised is clear, moves offset y back up to 0 by 8 a call;
 * while it is set, down by 8 to -0xF0. */
void St03Lift_moveOffset(St03Lift *this, StageShrine *stage) {
    if (stage->liftRaised == 0) {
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
    /* St03Hit_init(&this->unk40, 0x80004000, &ZERO_VECTOR, 10, 0), inline (the vector read before any store) */
    this->unk40.base.vtable = ST03_HIT_VTABLE;
    this->unk40.damage = 0x80004000;
    this->unk40.kind = 10;
    this->unk40.withEffect = 0;
    x = ZERO_VECTOR.vx;
    y = ZERO_VECTOR.vy;
    z = ZERO_VECTOR.vz;
    this->unk40.knockback.vx = x;
    this->unk40.knockback.vy = y;
    this->unk40.knockback.vz = z;
    this->unk40.base.vtable = D_800D3C74;
    this->base.entity.vtable = &ST03_LIFT_PART_VTABLE.entity;
    CollisionSphere_init(&this->part, pos, 0, &this->unk40);
    knockback.vx = 0;
    knockback.vy = -0x38E0;
    knockback.vz = 0;
    this->unk40.knockback = knockback;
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

/* St03LiftPart's own method (0x20): while the stage's liftRaised is clear, moves offset y down to 0 by 8 a call;
 * while it is set, up by 8 to 0xF0. Between 9 and 0x7F the part follows it (and is put back in the stage's
 * lists by St03LiftPart_relink while liftRaised is clear); outside, the part leaves its list with
 * ST03_SOUND_LAND. The node shows unless the offset is 0. */
void St03LiftPart_moveOffset(St03LiftPart *this, StageShrine *stage) {
    s32 flag = stage->liftRaised;
    s32 y;

    if (flag == 0) {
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
        if (flag == 0) {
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
    this->entity.vtable = &ST03_MESH_MOVER_VTABLE;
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

extern EntityVtable D_800D3C24;

/* Constructs an entity of D_800D3C24 for a mesh of the stage and where it is (StageShrine_createNodeEntity). */
Unk800D5464 *func_800D5464(Unk800D5464 *this, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3C24;
    this->mesh = mesh;
    this->unk1C = 0x2C0;
    this->unk1E = 0x40;
    this->unk1F = 0x80;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->bob = 0;
    this->counter = 0;
    return this;
}

/* The tick of func_800D5464's entity: puts the mesh at position raised by bob (no rotation), then moves bob along a
 * sine (128 steps) and 0x1C by 8. */
void func_800D54F0(Unk800D5464 *this) {
    VECTOR pos = this->position;

    pos.vy += this->bob;
    meshSetPosition(this->mesh, &pos);
    this->unk1C += 8;
    /* The match depends on getSin's inline, as in St03MeshMover_tick. */
    this->bob = getSinInline(this->counter << 5) >> 6;
    this->counter++;
}

INCLUDE_ASM("st03/nonmatchings/st03", func_800D5594);

extern EntityVtable D_800D3BFC;

/* Constructs an entity of D_800D3BFC for a mesh of the stage and where it is (StageShrine_createNodeEntity). */
Unk800D5804 *func_800D5804(Unk800D5804 *this, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3BFC;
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

/* func_800D5804's tick: the mesh at position, scaled by scale, turned 0x40 about x and angle about y; angle steps by
 * spin. At the stage's liftRaised 2 the scale eases an eighth of the way to 0x1000 and, past 0xC00, spin grows by 4 up
 * to 0x60; at 4 spin falls by 2 down to 0 and the scale shrinks by a sixteenth. */
void func_800D5880(Unk800D5804 *this, StageShrine *stage) {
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
    if (stage->liftRaised == 2) {
        this->scale += (ONE - this->scale) >> 3;
        if (this->scale > 0xC00) {
            this->spin += 4;
            if (this->spin >= 0x60) {
                this->spin = 0x60;
            }
        }
    } else if (stage->liftRaised == 4) {
        this->spin -= 2;
        this->scale += -this->scale >> 4;
        if (this->spin <= 0) {
            this->spin = 0;
        }
    }
}

extern EntityVtable D_800D3BD4;

/* the eight points of func_800D59C8's entities */
extern VECTOR ST03_BOLT_POINTS[8];

/* Constructs an entity of D_800D3BD4 for a node of a mesh scene (hidden) and where it is: nodes 5 and 6 start
 * at points 2 and 4 of ST03_BOLT_POINTS (0x58 1 and 2), the others at point 0. */
Unk800D59C8 *func_800D59C8(Unk800D59C8 *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;
    s32 tx, ty, tz;
    VECTOR *point;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3BD4;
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

void func_800D5E48(Unk800D59C8 *this);
void func_800D5F2C(Unk800D59C8 *this);
struct Unk800D7534 *func_800D7534(struct Unk800D7534 *this, VECTOR *position);

/* Aims the bolt at a point: its target, the point read whole before any of it is stored. */
static inline void setTarget(Unk800D59C8 *this, VECTOR *point) {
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

/* Unk800D59C8's tick. By state: 0 hops between ST03_BOLT_POINTS (a new target every 0x80 frames) until the lift
 * rises (liftRaised 1), 1 waits for liftRaised 3, 2 shakes roll and every third 0x20-frame step spawns an
 * Unk800D7534 (strikeDelay) until liftRaised 4; liftRaised 0 resets it. Then the mesh goes to position turned by roll
 * about z. The match depends on the hop's delta read into locals set twice (the six loads grouped). */
void func_800D5ADC(Unk800D59C8 *this, StageShrine *stage) {
    MersenneTwister *random = &RANDOM;
    VECTOR delta;
    s32 sign;
    s32 x, y, z;
    Mesh *mesh;

    switch (this->state) {
    case 0:
        if (this->position.vz < 0x80) {
            func_800D5E48(this);
        } else {
            func_800D5F2C(this);
        }
        if ((this->timer & 0x7F) == 0) {
            setTarget(this, &ST03_BOLT_POINTS[this->point++]);
            this->point &= 7;
            this->hop = 0;
            if (stage->liftRaised == 1) {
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
        if (stage->liftRaised == 3 && !Fight_isRoundOver(&stage->base)) {
            this->timer = -1;
            this->state++;
        }
        break;
    case 2:
        setShake(&this->roll, random, this->timer < 0xB0);
        if (this->timer < 0x80 && (this->timer & 0x1F) == 0) {
            if (this->strikeDelay == 0) {
                entityAddSibling(&this->entity, NEW_ENTITY(0x61C, func_800D7534, &this->position));
                soundControlPlaySound(&SOUND_CONTROL, ST03_SOUND_STRIKE, 0);
            }
            if (--this->strikeDelay < 0) {
                this->strikeDelay = 2;
            }
        }
        if (stage->liftRaised == 4) {
            this->roll = 0;
            this->state++;
        }
        /* fall through */
    default:
        if (stage->liftRaised == 0) {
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
void func_800D5E48(Unk800D59C8 *this) {
    Fight *stage = CURRENT_FIGHT;
    VECTOR offset;
    s32 x, y, z;
    s32 side;

    for (side = 0; side < 2; side++) {
        Fighter *fighter = Fight_getFighter(stage, side);
        s32 reach = Fighter_getParams(fighter)->height + 0xC0;

        func_8007A650(fighter, (Vec3 *)&offset);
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

/* Hides the entity's node of its mesh scene. */
void func_800D5F2C(Unk800D59C8 *this) {
    meshSceneHideNode(this->meshScene, this->node);
}

extern EntityVtable ST03_DROP_BLOCK_VTABLE;

/* Constructs an St03DropBlock for a node of a mesh scene, its mesh and where it is (the node's world translation),
 * in state 0. */
St03DropBlock *St03DropBlock_init(St03DropBlock *this, MeshScene *meshScene, s32 node, Mesh *mesh, Vec3 *pos) {
    s32 vx, vy, vz;
    s32 x, y;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST03_DROP_BLOCK_VTABLE;
    /* St03Hit_init(&this->unk18, 0x80001000, &ZERO_VECTOR, 6, 0), inline (the vector read before any store) */
    this->unk18.base.vtable = ST03_HIT_VTABLE;
    this->unk18.damage = 0x80001000;
    this->unk18.kind = 6;
    this->unk18.withEffect = 0;
    vx = ZERO_VECTOR.vx;
    vy = ZERO_VECTOR.vy;
    vz = ZERO_VECTOR.vz;
    this->unk18.knockback.vx = vx;
    this->unk18.knockback.vy = vy;
    this->unk18.knockback.vz = vz;
    CollisionSphere_init(&this->part, pos, 0x70, &this->unk18);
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
    this->unkB4 = 0;
    this->unkB8 = 0;
    this->unkBC = 0;
    this->unkC0 = 0;
    this->unkC4 = 0;
    this->position.vx = x << 8;
    this->position.vy = y << 8;
    this->home.vx = x << 8;
    this->home.vy = y << 8;
    this->unkC8 = mersenneTwisterGenerate(&RANDOM);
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
    this->entity.vtable = &ST03_DROP_BLOCK_VTABLE;
    meshSetPosition256(this->mesh, &this->home);
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    unk800D5F58PartRemove(this);
    this->unk18.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

s32 func_800D62B4(St03DropBlock *this, StageShrine *stage);
s32 func_800D6440(St03DropBlock *this, s32 speed);
void func_800D6550(St03DropBlock *this, StageShrine *stage);
void func_800D66B4(St03DropBlock *this);
void func_800D6738(St03DropBlock *this, StageShrine *stage);

/* St03DropBlock's tick, by state: 0 moves by an eighth of the way from 0x100 above position to home until 0xC0
 * passes 8; 1 moves (func_800D6738) and at 0x71C (func_800D6440) leaves the part's list, waiting 0x1E; 2
 * counts that down and shows the node again (state 0) once func_800D62B4 said 0. */
void St03DropBlock_tick(St03DropBlock *this, StageShrine *stage) {
    s32 busy = func_800D62B4(this, stage);
    s32 top;

    switch (this->state) {
    case 0:
        this->unkBC = 0;
        top = this->position.vy + 0x100;
        func_800D6440(this, (this->home.vy - top) >> 3);
        if (this->unkC0 >= 9) {
            this->unkBC = 0;
            this->state++;
        }
        break;
    case 1:
        func_800D6738(this, stage);
        if (func_800D6440(this, 0x71C) != 0) {
            unk800D5F58PartRemove(this);
            this->unkB8 = 0;
            this->unkB4 = 0;
            this->unkC4 = 0x1E;
            this->state++;
        }
        break;
    case 2:
        func_800D6550(this, stage);
        this->unkC8 = 0;
        if (--this->unkC4 <= 0 && busy == 0) {
            meshSceneShowNode(this->meshScene, this->node);
            this->state = 0;
        }
        break;
    }
    func_800D66B4(this);
    this->unkC8++;
}

INCLUDE_ASM("st03/nonmatchings/st03", func_800D62B4);

void St03DropBlock_push(St03DropBlock *this, s32 speed);
void func_800D6874(St03DropBlock *this);

/* Moves the entity by speed (St03DropBlock_push) and stops it: at home (returns whether it was going down), at
 * 0x40000 (hides the node; returns whether it was going up), or where its point (0x40 right, 0x10 down)
 * hits something on the way (func_800D6874, ST03_SOUND_LAND; returns whether it was going up). */
s32 func_800D6440(St03DropBlock *this, s32 speed) {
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
        this->unkBC = 0;
        return speed < 0;
    }
    if (this->position.vy > 0x40000) {
        this->position.vy = 0x40000;
        this->unkBC = 0;
        if (speed < 0) {
            return 0;
        }
        meshSceneHideNode(this->meshScene, this->node);
        return 1;
    }
    if (castMapRay((Vec3 *)&to, (Vec3 *)&from) != 0) {
        this->unkBC = 0;
        this->position.vy = to.vy << 8;
        func_800D6874(this);
        soundControlPlaySound(&SOUND_CONTROL, ST03_SOUND_LAND, 0);
        return speed >= 0;
    }
    return 0;
}

/* State 2's move: drops the entity by 0xF0 (in whole units) when nothing is in the way of its point, else
 * pushes it with 0x71C (St03DropBlock_push). */
void func_800D6550(St03DropBlock *this, StageShrine *stage) {
    /* VECTORs, as in func_800D6440 */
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
        this->unkBC = 0;
        this->position.vy = to.vy << 8;
    } else {
        St03DropBlock_push(this, 0x71C);
    }
}

/* Pushes the entity up or down by force: its mass is 0x20000 plus the riders' weights (0x4 of their record),
 * its speed kept at 0xBC. */
void St03DropBlock_push(St03DropBlock *this, s32 force) {
    /* VECTORs: the frame keeps them 0x10 apart, and func_80079C1C reads the first three words of each */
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
    velocity.vy = this->unkBC;
    velocity.vz = 0;
    push.vx = 0;
    push.vy = force;
    push.vz = 0;
    func_80079C1C((Vec3 *)&move, (Vec3 *)&velocity, (Vec3 *)&push, mass);
    this->unkBC = velocity.vy;
    this->position.vy += move.vy;
}

/* Puts the mesh at position (no rotation), then tilts it about x along a sine of the tick count (64 steps of
 * 0x40, a 32nd of the sine). */
void func_800D66B4(St03DropBlock *this) {
    Mesh *mesh = this->mesh;

    meshSetPosition256(mesh, &this->position);
    matrixRotateX(&mesh->object.transform.local.m, COS_SIN_TABLE[(this->unkC8 << 6) & 0xFFF].sin >> 5);
}

/* State 1's move: sets the part's vector at 0x34 (0x70 above the entity) and the St03Hit's (a random x
 * below 0x1000, y -0x38E0), counts down 0xB4 and 0xB8 and puts the part back in the stage's lists by which of
 * them were running: 0x238 when neither was, 0x230 when only 0xB4 was, 0x228 when only 0xB8 was; none when
 * both were. */
void func_800D6738(St03DropBlock *this, StageShrine *stage) {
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
    this->unk18.knockback.vx = v.vx;
    this->unk18.knockback.vy = v.vy;
    this->unk18.knockback.vz = v.vz;
    wait0 = this->unkB4 > 0;
    wait1 = this->unkB8 > 0;
    if (this->unkB4 > 0) {
        this->unkB4--;
    }
    if (this->unkB8 > 0) {
        this->unkB8--;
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
void func_800D6874(St03DropBlock *this) {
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

/* Constructs an entity of D_800D3B84 at pos: it moves 4 plus a 256th of how far pos is in front of z 0x1000. */
Unk800D69C4 *func_800D69C4(Unk800D69C4 *this, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3B84;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->unk2C = ((0x1000 - pos->vz) >> 8) + 4;
    return this;
}

/* Unk800D69C4's tick: copies the stage's 0xD58 and moves x left by 0x2C, wrapping from -0x300 to 0x300. */
void func_800D6A38(Unk800D69C4 *this, StageShrine *stage) {
    s32 x = this->position.vx - this->unk2C;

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

/* Unk800D69C4's draw, unless the continue prompt is shown: six quads 0x600 wide side by side from x -0x1200 to
 * 0x1200 around the position (u 0xA0 to 0xBF, texture page 0xB), grey by the brightness, each one drawn only where
 * the camera sees a sphere of 0x300 at its middle. Behind z 0 they are semi-transparent and one slot deeper. */
void func_800D6A6C(Unk800D69C4 *this, Camera *camera) {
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

/* The tick of func_800D8B4C's entity: copies the stage's 0xD58 and moves x left by 0x2C; past -0x1800 it
 * wraps to the right at a new random depth (0x200 to 0x9FF), which sets the speed again. */
void func_800D6C94(Unk800D69C4 *this, StageShrine *stage) {
    s32 x = this->position.vx - this->unk2C;
    /* The match depends on the generator's address taken here, before the test. */
    MersenneTwister *random = &RANDOM;

    this->brightness = stage->brightness;
    this->position.vx = x;
    if (x <= -0x1800) {
        s32 z;

        this->position.vx = x + 0x3000;
        z = (mersenneTwisterGenerate(random) & 0x7FF) + 0x200;
        this->position.vz = z;
        this->unk2C = ((0x1000 - z) >> 8) + 4;
    }
}

extern SVECTOR D_800D3A4C[4];

void func_800D6D0C(Unk800D69C4 *this, Camera *camera) {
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
        shape.corners[0] = &D_800D3A4C[0];
        shape.corners[1] = &D_800D3A4C[1];
        shape.corners[2] = &D_800D3A4C[2];
        shape.corners[3] = &D_800D3A4C[3];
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

/* A jittering line through up to 8 points (three of them sit at 0x18 of func_800D7AC4's object, 0x14C apart):
 * St03JitterLine_layOut lays the targets out, St03JitterLine_move moves each point toward its target plus a random
 * offset, St03JitterLine_draw draws the segments between the points. */
typedef struct St03JitterLine {
    /* 0x000 */ VECTOR target[8];
    /* 0x080 */ VECTOR point[8];
    /* 0x100 */ s32 unk100[8];
    /* 0x120 */ u32 color[8]; /* r, g, b bytes; word-aligned (lw), so not a CVECTOR */
    /* 0x140 */ s32 count;
    /* 0x144 */ s32 jitter; /* the range of the random offset */
    /* 0x148 */ s32 unk148; /* scales the segments' width (func_800D70BC) */
} St03JitterLine; /* size 0x14C */

void func_800D70BC(St03JitterLine *this, Camera *camera, VECTOR *point, u32 *color, s32 unk100);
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
 * at its target, with a random 4 to 6 in each unk100 (a random mod 3, plus 4); its jitter is 0x200 and its unk148
 * 0x20. The match depends on the copy taking its pointers as arguments incremented after (point++, target++),
 * and on a loop that counts up: GCC then counts it down from 7 after the constant of the modulo. */
void func_800D6E38(St03JitterLine *this, VECTOR *from, VECTOR *to) {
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
    this->unk148 = 0x20;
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
        func_800D70BC(this, camera, point, color, *unk100);
        point++;
        unk100++;
        color++;
    }
}

INCLUDE_ASM("st03/nonmatchings/st03", func_800D70BC);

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

/* The entity func_800D7534 constructs (virtual table D_800D3B34: func_800D7764, func_800D7AC4 and
 * func_800D8C74): four jittering lines (func_800D7AC4 draws all four), a St03Hit (virtual table
 * ST03_HIT_VTABLE) and two collision spheres that join the stage's shapes (func_800D7764). */
typedef struct Unk800D7534 {
    /* 0x000 */ Entity entity;
    /* 0x018 */ St03JitterLine lines[4];
    /* 0x548 */ St03Hit unk548;
    /* 0x564 */ u8 unk564[4];
    /* 0x568 */ CollisionSphere spheres[2];
    /* 0x5F8 */ s32 width;    /* eased toward spread; the spheres sit width either side of position */
    /* 0x5FC */ VECTOR position;
    /* 0x60C */ s32 spread;   /* how far the lines reach either side of position */
    /* 0x610 */ s32 level;    /* the spheres' radius, the lines' unk148 and their color */
    /* 0x614 */ s32 state;    /* 0 while it grows, 1 once the spheres joined the stage's shapes */
    /* 0x618 */ s32 frames;
} Unk800D7534; /* size 0x61C */

extern EntityVtable D_800D3B34;

/* St03JitterLine's empty constructor (func_800D8C6C), inlined. */
static inline St03JitterLine *St03JitterLine_initInline(St03JitterLine *this) {
    return this;
}

/* Sets the line's jitter (func_800D8C5C), inlined. */
static inline void St03JitterLine_setJitterInline(St03JitterLine *this, s32 jitter) {
    this->jitter = jitter;
}

/* Clears the hit's knockback (ZERO_VECTOR) and puts both spheres at position, owned by the hit. The match depends on
 * owner being a parameter: its copy (this + 0x548) is made before the ZERO_VECTOR read. */
static inline void unk800D7534InitSpheres(Unk800D7534 *this, Vec3 *position, St03Hit *owner) {
    s32 vx, vy, vz;

    vx = ZERO_VECTOR.vx;
    vy = ZERO_VECTOR.vy;
    vz = ZERO_VECTOR.vz;
    this->unk548.knockback.vx = vx;
    this->unk548.knockback.vy = vy;
    this->unk548.knockback.vz = vz;
    CollisionSphere_init(&this->spheres[0], position, 0, owner);
    CollisionSphere_init(&this->spheres[1], position, 0, owner);
}

/* Constructs an Unk800D7534 at position: its St03Hit (damage 0x40002000, kind 4, with effect) knocks 0x238C to a
 * random side and 0x4718 up, both spheres at position with radius 0 belong to it, and the four lines start as
 * points at position (jitter 0x300). */
Unk800D7534 *func_800D7534(Unk800D7534 *this, VECTOR *position) {
    St03JitterLine *line;
    s32 left;
    s32 x, y, z;
    Vec3 knockback;
    VECTOR from;
    VECTOR to;
    s32 i;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &D_800D3B34;
    for (line = this->lines, left = 3; left != -1; left--, line++) {
        St03JitterLine_initInline(line);
    }
    this->unk548.base.vtable = ST03_HIT_VTABLE;
    this->unk548.damage = 0x40002000;
    this->unk548.kind = 4;
    this->unk548.withEffect = 1;
    unk800D7534InitSpheres(this, (Vec3 *)position, &this->unk548);
    knockback.vx = 0x238C;
    knockback.vy = -0x4718;
    knockback.vz = 0;
    if (mersenneTwisterGenerate(&RANDOM) & 1) {
        knockback.vx = -knockback.vx;
    }
    this->spheres[0].entity = &this->entity;
    this->spheres[1].entity = &this->entity;
    this->width = 0;
    this->unk548.knockback = knockback;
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
        func_800D6E38(&this->lines[i], &from, &to);
        St03JitterLine_setJitterInline(&this->lines[i], 0x300);
    }
    from.vx = position->vx;
    from.vy = position->vy - this->spread;
    from.vz = position->vz;
    to.vx = position->vx;
    to.vy = position->vy + this->spread;
    to.vz = position->vz;
    for (i = 0; i < 2; i++) {
        func_800D6E38(&this->lines[i + 2], &from, &to);
        St03JitterLine_setJitterInline(&this->lines[i + 2], 0x300);
    }
    return this;
}

/* listRemove(&this->spheres[i].link), in the access order the game's compiler used (the match depends on it) */
static inline void unk800D7534SphereRemove(Unk800D7534 *this, s32 i) {
    ListNode *link = &this->spheres[i].link;

    this->spheres[i].link.next->prev = this->spheres[i].link.prev;
    link->prev->next = this->spheres[i].link.next;
    this->spheres[i].link.next = link;
    this->spheres[i].link.prev = link;
}

/* Unk800D7534's tick: while it grows (state 0) level rises by 2 and spread by 0xC and the lines lay out as a cross
 * of spread around position (two across, two up); past level 0x40 the spheres join the stage's shapes and level
 * jumps to 0x80. Then, while level is above 0x60, the spheres sit width either side of position, across on odd
 * frames and up on even ones, with radius level; below, they leave the lists. level falls by 3 a tick and the entity
 * deletes itself when it runs out. The lines take level and a color made of it (red and green swap halves each
 * frame) and move. The match depends on the second lay-out loop indexing lines[i + 2] while the last two loops
 * run one pointer through the four lines, and on the spheres as an array (the inline's index folds into this). */
void func_800D7764(Unk800D7534 *this, StageShrine *stage) {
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
        line->unk148 = level;
        St03JitterLine_setColor(line, color);
        St03JitterLine_move(line, stage);
        line++;
    }
    for (i = 0; i < 2; i++) {
        line->unk148 = level;
        St03JitterLine_setColor(line, color);
        St03JitterLine_move(line, stage);
        line++;
    }
    this->spread = spread;
    this->level = level;
}

/* Not matched yet. Loads the scratchpad's view matrix (SCRATCH_VIEW_MATRIX) into the GTE (gte_setMatrix) and draws
 * the four St03JitterLines of the entity from 0x18, 0x14C apart. A draft is 11 differences off, all in the
 * registers of the eight loads: the game has the matrix address in $a3 and the temporaries in $a2, $a1, $v1 and
 * $v0, GCC puts it in $v0. It matches with the address in a register variable pinned to $a3, which the project
 * does not allow (tools/hacks.py); the temporaries' declaration order does not give it. */
INCLUDE_ASM("st03/nonmatchings/st03", func_800D7AC4);

extern EntityVtable D_800D3B0C;

/* Constructs an Unk800D7B58 at position (the stage's tickScenery passes the stage too, unused): its St03Hit (damage
 * 0x40000400, kind 1, with effect) and its sphere (radius 0x60) for it; the point starts at position and drifts toward
 * a random target up to 0xFF away (half a turn of angles), life 0x40 to 0x5F, timer 0x40, ticks from position's pad.
 * The hit first knocks 0x38E0 to a random side and 0x5550 up, then 64 times the drift in x and 0x4000 up. The match
 * depends on the sine and cosine read before the target's stores and on each read of position having its own
 * locals. */
Unk800D7B58 *func_800D7B58(Unk800D7B58 *this, StageShrine *stage, VECTOR *position) {
    s32 vx, vy, vz;
    s32 x, y, z;
    s32 px, py, pz;
    Vec3 knockback;
    VECTOR push;
    s32 distance;
    s32 angle;
    s32 offsetX, offsetZ;

    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &D_800D3B0C;
    /* St03Hit_init(&this->unk18, 0x40000400, &ZERO_VECTOR, 1, 1), inline (the vector read before any store) */
    this->unk18.base.vtable = ST03_HIT_VTABLE;
    this->unk18.damage = 0x40000400;
    this->unk18.kind = 1;
    this->unk18.withEffect = 1;
    vx = ZERO_VECTOR.vx;
    vy = ZERO_VECTOR.vy;
    vz = ZERO_VECTOR.vz;
    this->unk18.knockback.vx = vx;
    this->unk18.knockback.vy = vy;
    this->unk18.knockback.vz = vz;
    CollisionSphere_init(&this->unk38, (Vec3 *)position, 0x60, &this->unk18);
    knockback.vx = 0x38E0;
    knockback.vy = -0x5550;
    knockback.vz = 0;
    if (mersenneTwisterGenerate(&RANDOM) & 1) {
        knockback.vx = -knockback.vx;
    }
    this->unk38.entity = &this->entity;
    this->unk18.knockback = knockback;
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
    this->unkA4 = 0;
    this->life = (mersenneTwisterGenerate(&RANDOM) & 0x1F) + 0x40;
    this->height = 0;
    this->timer = 0x40;
    /* one local for the sphere's position, then the hit's knockback (the game's stack keeps its last values) */
    push = *position;
    this->unk38.position.vx = push.vx;
    this->unk38.position.vy = push.vy;
    this->unk38.position.vz = push.vz;
    push.vx = (this->target.vx - position->vx) << 6;
    push.vy = -0x4000;
    push.vz = 0;
    this->unk18.knockback.vx = push.vx;
    this->unk18.knockback.vy = push.vy;
    this->unk18.knockback.vz = push.vz;
    this->ticks = position->pad;
    return this;
}

/* listRemove(&this->unk38.link), in the access order the game's compiler used (the match depends on it) */
static inline void unk800D7B58SphereRemove(Unk800D7B58 *this) {
    ListNode *link = &this->unk38.link;

    this->unk38.link.next->prev = this->unk38.link.prev;
    link->prev->next = this->unk38.link.next;
    this->unk38.link.next = link;
    this->unk38.link.prev = link;
}

/* Unk800D7B58's tick: the point drifts a 16th of the way to its target in x and z and height a 16th of the way to
 * 0x300; while height is above 0x400 the sphere is out of the lists, else it moves height above the point with radius
 * life and every eighth tick joins the stage's shapes (out of the lists the other ticks). The entity deletes itself
 * when its life or its timer runs out. */
void func_800D7D88(Unk800D7B58 *this, StageShrine *stage) {
    VECTOR center;
    ListNode *link;

    this->position.vx += (this->target.vx - this->position.vx) >> 4;
    this->position.vz += (this->target.vz - this->position.vz) >> 4;
    this->height += (0x300 - this->height) >> 4;
    this->unkA4 = mersenneTwisterGenerate(&RANDOM) & 3;
    if (this->height > 0x400) {
        unk800D7B58SphereRemove(this);
    } else {
        center = this->position;
        center.vy -= this->height;
        this->unk38.position.vx = center.vx;
        this->unk38.position.vy = center.vy;
        this->unk38.position.vz = center.vz;
        this->unk38.radius = this->life;
        /* The match depends on link taken here: the second remove shares it and is not merged with the first. */
        link = &this->unk38.link;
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

INCLUDE_ASM("st03/nonmatchings/st03", func_800D7F20);

extern EntityVtable D_800D3AE4;

/* The stage's entity of func_800D80DC (virtual table D_800D3AE4), which keeps a fighter's handle. */
typedef struct Unk800D80DC {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u32 fighterHandle; /* the fighter's (entityGetHandle) */
    /* 0x1C */ Vec3 position; /* the character's, at construction */
    /* 0x28 */ u8 unk28[0x2C - 0x28];
    /* 0x2C */ s32 scale;      /* the character's height (Fighter_getParams), the square's scale */
    /* 0x30 */ s32 frame;      /* 0, 1, 2: the picture's row */
    /* 0x34 */ s32 angle;      /* random each tick, the square's turn about z */
    /* 0x38 */ s32 brightness; /* 0xFF at construction, fades by 4 a tick */
} Unk800D80DC;

/* Constructs the stage's entity for a character: its handle, its position and a value of its record. */
Unk800D80DC *func_800D80DC(Unk800D80DC *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3AE4;
    this->fighterHandle = entityGetHandle(&fighter->entity);
    func_8007A650(fighter, &this->position);
    this->scale = Fighter_getParams(fighter)->height;
    this->frame = 0;
    this->angle = 0;
    this->brightness = 0xFF;
    return this;
}

/* Follows the character: deletes itself once the character is gone or brightness has faded out (4 a frame);
 * meanwhile takes the character's position, a new random angle and steps frame through 0, 1, 2. */
void func_800D8158(Unk800D80DC *this) {
    Fighter *fighter = (Fighter *)getEntityByHandle(this->fighterHandle);

    if (fighter == NULL) {
        entityDelete(&this->entity);
        return;
    }
    func_8007A650(fighter, &this->position);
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

extern SVECTOR D_800D3A88[4];

/* Unk800D80DC's draw: the square of D_800D3A88 turned about z by angle and scaled by scale at the character's
 * position, with frame's 32-pixel row of the 32 by 32 picture at (0xA0, 0) of the texture page at (512, 256) and
 * the CLUT at (528, 504), semi-transparent in brightness grey. The match depends on the depth read first and the
 * ordering table after the matrix's translation, on the matrix passed through one pointer, and on the shape's fields
 * in this order with the uv bytes stored as chains. */
void func_800D8224(Unk800D80DC *this, s32 arg) {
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
    shape.corners[0] = &D_800D3A88[0];
    shape.corners[1] = &D_800D3A88[1];
    shape.corners[2] = &D_800D3A88[2];
    shape.corners[3] = &D_800D3A88[3];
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

extern EntityVtable D_800D3ABC;

/* Constructs an entity of the class of virtual table D_800D3ABC: 0x114 0x200, the vector at 0x118 zero. */
Unk800D8374 *func_800D8374(Unk800D8374 *this) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3ABC;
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

INCLUDE_ASM("st03/nonmatchings/st03", func_800D849C);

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

/* Returns the stage's liftRaised. */
s32 func_800D878C(StageShrine *this) {
    return this->liftRaised;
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

/* The destructor of St03LiftPart (virtual tables ST03_LIFT_PART_VTABLE and D_800D3C74). */
void St03LiftPart_destroy(St03LiftPart *this, s32 flags) {
    this->unk40.base.vtable = D_800D3C74;
    this->base.entity.vtable = &ST03_LIFT_PART_VTABLE.entity;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    partRemove(this);
    this->unk40.base.vtable = COLLISION_OWNER_VTABLE;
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

/* The destructor of the entity class of vtable D_800D3C24, which func_800D5464 installs. */
void func_800D89E4(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3BFC, which func_800D5804 installs. */
void func_800D8A2C(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3BD4, which func_800D59C8 installs. */
void func_800D8A74(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3B84, which func_800D69C4 installs. */
void func_800D8ABC(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3B5C, which StageShrine_startRound and func_800D8B4C install. */
void func_800D8B04(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs func_800D69C4's entity at pos with virtual table D_800D3B5C, 0x2C doubled. */
Unk800D69C4 *func_800D8B4C(Unk800D69C4 *this, Vec3 *pos) {
    return st03_initFastScroller(this, pos);
}

/* St03JitterLine_layOut from point to the last point. */
void func_800D8B8C(St03JitterLine *this, VECTOR *point) {
    St03JitterLine_layOut(this, point, &this->point[this->count - 1]);
}

/* St03JitterLine_layOut from the last point to point. */
void func_800D8BBC(St03JitterLine *this, VECTOR *point) {
    St03JitterLine_layOut(this, &this->point[this->count - 1], point);
}

/* St03JitterLine_fadeColor from color to the last point's color. */
void func_800D8BEC(St03JitterLine *this, u32 color) {
    St03JitterLine_fadeColor(this, color, this->color[this->count - 1]);
}

/* St03JitterLine_fadeColor from the last point's color to color. */
void func_800D8C24(St03JitterLine *this, u32 color) {
    St03JitterLine_fadeColor(this, this->color[this->count - 1], color);
}

/* Sets the range of the points' random offset. */
void func_800D8C5C(St03JitterLine *this, s32 jitter) {
    this->jitter = jitter;
}

/* Sets unk148. */
void func_800D8C64(St03JitterLine *this, s32 unk148) {
    this->unk148 = unk148;
}

/* Returns this: an empty constructor of St03JitterLine (hypothesis: it follows its methods; nothing calls it). */
St03JitterLine *func_800D8C6C(St03JitterLine *this) {
    return this;
}

/* The destructor of Unk800D7534: its parts' (last first) and its St03Hit's, inlined. */
void func_800D8C74(Unk800D7534 *this, s32 flags) {
    this->spheres[1].vtable = COLLISION_SHAPE_VTABLE;
    unk800D7534SphereRemove(this, 1);
    this->spheres[0].vtable = COLLISION_SHAPE_VTABLE;
    unk800D7534SphereRemove(this, 0);
    this->unk548.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Unk800D7B58's destructor: its member's and its base's inlined, then entityDestroy. */
void func_800D8D24(Unk800D7B58 *this, s32 flags) {
    this->unk38.vtable = COLLISION_SHAPE_VTABLE;
    unk800D7B58SphereRemove(this);
    this->unk18.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3AE4, which func_800D80DC installs. */
void func_800D8DAC(Entity *this, s32 flags) {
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
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3ABC);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3AE4);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3B0C);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3B34);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3B5C);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3B84);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_DROP_BLOCK_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3BD4);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3BFC);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3C24);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_MESH_MOVER_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", D_800D3C74);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_LIFT_PART_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_LIFT_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_HIT_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_GROUP_DRAWER_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_PALETTE_LOAD_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", STAGE_SHRINE_VTABLE);
INCLUDE_RODATA("st03/nonmatchings/st03", ST03_ITEM_SPAWN_POINTS);
