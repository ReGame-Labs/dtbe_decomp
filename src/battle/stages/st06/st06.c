#include "common.h"
#include <abs.h>
#include "battle/game.h"
#include "battle/game_classes.h"
#include "psyq.h"
#include "engine/gfx/box.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/color.h"
#include "engine/gfx/display.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/gfx/prim/alloc_dr_move.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim/build_line_g4.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"
#include "engine/math/random.h"
#include "engine/math/sin_cos.h"
#include "engine/math/vector.h"
#include "engine/sound/sound_control.h"
#include "engine/task/entity.h"

/* An entity the stage keeps by handle, with the level it last gave it (0 to 0xFF, st06_applyLevel). */
typedef struct St06LevelEntry {
    /* 0x0 */ u32 handle;
    /* 0x4 */ s32 level;
} St06LevelEntry;

/* The virtual table of the entities in StageBoss.levels: an entity's, then the slot that takes the level. */
typedef struct St06LevelVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry setLevel; /* (Entity *, s32 level) */
} St06LevelVtable;

/* an St06LevelVtable as defined in C: then the zero entry g++ ends a virtual table with */
typedef struct St06LevelVtableData {
    /* 0x00 */ St06LevelVtable entries;
    /* 0x28 */ VtableEntry end;
} St06LevelVtableData;

/* Arena 6's stage, "Boss" in STAGE_NAMES (StageBoss_init, virtual table STAGE_BOSS_VTABLE): a Fight whose arena
 * moves along x with the fighters on it (StageBoss_tick); it keeps four scenery entities by handle with a level. */
typedef struct StageBoss {
    /* 0x000 */ Fight base;
    /* 0xD38 */ St06LevelEntry levels[4]; /* st06_setLevel */
    /* 0xD58 */ MeshSceneLink collisionLink; /* lines of the arena itself, in COLLISION_LINKS (StageBoss_init) */
    /* 0xD70 */ s32 rounds; /* the rounds started (StageBoss_startRound) */
    /* 0xD74 */ s32 scrollX; /* the x its meshes are put at: the fighters' centre (StageBoss_tick) */
    /* 0xD78 */ s32 frames; /* the scenery ticks of the round (StageBoss_tickScenery) */
    /* 0xD7C */ u32 freezeFrame; /* set: copy the shown buffer once, a frozen frame (StageBoss_drawWorld) */
    /* 0xD80 */ u32 sound; /* a sound's handle (StageBoss_startRound plays it), stopped by the destructor */
} StageBoss;

void st06_applyLevel(St06LevelEntry *entry);
void st06_setLevel(StageBoss *this, s32 index, s32 level);

/* The entity class of virtual table D_800D3A4C (0x28 bytes). */
typedef struct Unk800D5164 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 unk18;
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 unk24;
} Unk800D5164;

extern const EntityVtableData D_800D3A4C;

/* The entity class func_800D5040 constructs (virtual table D_800D3A74). */
typedef struct Unk800D5040 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 level; /* St06LevelEntity_setLevel's (slot 0x20 of its virtual table) */
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 unk24;
} Unk800D5040;

extern const St06LevelVtableData D_800D3A74;

/* The entity class func_800D557C constructs (virtual table D_800D3A24): a sprite at the stage's scroll that comes
 * nearer, grows and spins (func_800D55D4) and adds a func_800D57C4 effect every 16 frames. */
typedef struct Unk800D557C {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position; /* x follows the stage's scrollX, z from 0x4000 down to 0x2000 */
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 scale;     /* up to 0x480, 0x18 a frame (func_800D5690's matrixScale) */
    /* 0x2C */ s32 angle;     /* 6 a frame (func_800D5690's matrixSetRotationZ) */
    /* 0x30 */ s32 frames;
} Unk800D557C;

extern const EntityVtableData D_800D3A24;

/* The base of the stage's level entities (St06LevelEntity_init, virtual table ST06_LEVEL_ENTITY_VTABLE, an
 * St06LevelVtable): no tick or draw of its own; St06Rings and the class of D_800D3A74 take its setLevel. No code of
 * the stage constructs one. */
typedef struct St06LevelEntity {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 level;
} St06LevelEntity;

extern const St06LevelVtableData ST06_LEVEL_ENTITY_VTABLE;

/* The stage's background (St06Background_init, virtual table ST06_BACKGROUND_VTABLE; StageBoss_startRound clears the
 * Fight's own and keeps this one as levels[0]): drawn into the camera's first-drawn slot, in the first round as the
 * frozen frame under a subtracted colour, in later rounds as turned quads; the level sets the colour. */
typedef struct St06Background {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 level; /* 0..0xFF (St06Background_setLevel); drawn while above 0 */
    /* 0x1C */ s16 hue;
    /* 0x1E */ u8 saturation;
    /* 0x1F */ u8 value;
    /* 0x20 */ s32 round; /* StageBoss's rounds at construction: 0 in the first round */
    /* 0x24 */ s32 frames;
} St06Background;

void St06Background_drawFirstRound(St06Background *this, s32 arg);
void St06Background_drawLaterRound(St06Background *this, s32 arg);

extern const VtableEntry STAGE_BOSS_VTABLE[];

/* An arena collision line as the stage defines it: its ends. */
typedef struct St06LineEnds {
    /* 0x0 */ DVECTOR from;
    /* 0x4 */ DVECTOR to;
} St06LineEnds;

/* The ends of the arena's collision line: the floor, from x -0x7000 to 0x7000. */
const St06LineEnds ST06_TERRAIN_LINE_ENDS[1] = { { { -0x7000, 0 }, { 0x7000, 0 } } };
/* The arena's collision line, built by StageBoss_init. */
TerrainLine ST06_TERRAIN_LINES[1] = { { 0 } };

/* Constructs the stage: Fight, with virtual table STAGE_BOSS_VTABLE, and its one collision line (the floor, from
 * x -0x7000 to 0x7000), built from ST06_TERRAIN_LINE_ENDS and linked into COLLISION_LINKS. */
StageBoss *StageBoss_init(StageBoss *this) {
    s32 i;

    Fight_init(&this->base);
    this->base.vtable = STAGE_BOSS_VTABLE;
    this->collisionLink.link.next = &this->collisionLink.link;
    this->collisionLink.link.prev = &this->collisionLink.link;
    for (i = 0; i < 1; i++) {
        initTerrainLine(&ST06_TERRAIN_LINES[i], &ST06_TERRAIN_LINE_ENDS[i].from, &ST06_TERRAIN_LINE_ENDS[i].to);
    }
    /* MeshSceneLink.lines is typed by the engine's own lines; the stage's are TerrainLines */
    addCollisionLink(&this->collisionLink, (s32 *)ST06_TERRAIN_LINES, 1);
    this->rounds = 0;
    this->sound = 0;
    return this;
}

/* The stage's destructor: stops its sound, unlinks its collision link from COLLISION_LINKS, then Fight's
 * destructor. */
void StageBoss_destroy(StageBoss *this, s32 flags) {
    ListNode *node;

    this->base.vtable = STAGE_BOSS_VTABLE;
    stopSound(this->sound);
    /* listRemove(&this->collisionLink.link), in the access order of StageShrine_destroy's */
    node = &this->collisionLink.link;
    this->collisionLink.link.next->prev = this->collisionLink.link.prev;
    node->prev->next = this->collisionLink.link.next;
    this->collisionLink.link.next = node;
    this->collisionLink.link.prev = node;
    Fight_destroy(&this->base, flags);
}

/* The spawn points of the stage's item spawner (createItemSpawner): only the list's end, padded to a word at the end
 * of the stage's .rodata. */
typedef struct St06ItemSpawnPoints {
    /* 0x0 */ ItemSpawnPoint points[1];
    /* 0xA */ s16 pad;
} St06ItemSpawnPoints;

extern const St06ItemSpawnPoints ST06_ITEM_SPAWN_POINTS;

/* The stage's sounds when its first round starts. */
#define ST06_SOUND_START 0x6A
#define ST06_SOUND_LOOP 0x6B

St06Background *St06Background_init(St06Background *this, s32 round);
Unk800D557C *func_800D557C(Unk800D557C *this);
Unk800D5040 *func_800D5040(Unk800D5040 *this);

/* The stage's round start: Fight_startRound, the node entities, its bounds and scroll, an St06Background kept as
 * levels[0], then by round: the first plays ST06_SOUND_START and ST06_SOUND_LOOP (kept in sound) with every level 0;
 * the second gives levels[1] 0xFF; later ones give levels[0] 0x6E and add a func_800D557C sprite. Then it passes every
 * level on and makes the item spawner. */
void StageBoss_startRound(StageBoss *this) {
    Entity *entity;
    s32 i;

    Fight_startRound(&this->base);
    Fight_createNodeEntities(&this->base);
    this->base.hasBackground = 0;
    Fight_setBounds(&this->base, -0xA00, 0xA00, -0x4000, 0x400, 0);
    this->scrollX = 0;
    this->frames = 0;
    this->freezeFrame = 1;
    entity = &St06Background_init(entityOperatorNew(sizeof(St06Background)), this->rounds)->entity;
    Fight_addStageEntity(&this->base, entity);
    this->levels[0].handle = entityGetHandle(entity);
    switch (++this->rounds) {
    case 1:
        this->levels[0].level = 0;
        this->levels[1].level = 0;
        this->levels[2].level = 0;
        this->levels[3].level = 0;
        soundControlPlaySound(&SOUND_CONTROL, ST06_SOUND_START, 0);
        this->sound = soundControlPlaySound(&SOUND_CONTROL, ST06_SOUND_LOOP, 0);
        break;
    case 2:
        st06_setLevel(this, 0, 0);
        this->levels[1].level = 0xFF;
        this->levels[2].level = 0;
        this->levels[3].level = 0;
        break;
    default:
        st06_setLevel(this, 0, 0x6E);
        this->levels[1].level = 0;
        this->levels[2].level = 0;
        Fight_addStageEntity(&this->base, NEW_ENTITY(sizeof(Unk800D557C), func_800D557C));
        break;
    }
    for (i = 0; i < 4; i++) {
        st06_applyLevel(&this->levels[i]);
    }
    createItemSpawner(&this->base, ST06_ITEM_SPAWN_POINTS.points, 3);
}

/* Rings (St06Rings_init, virtual table ST06_RINGS_VTABLE; StageBoss_createNodeEntity keeps it as levels[2]): 18 rings
 * of 12 points each, drawn as Gouraud line strips turned about x, x from -0x2000 by
 * 0x3C3, z from -0x5D1 by 0x5D1, whose colors the tick sets from a hue that turns. */
typedef struct St06RingPoint {
    /* 0x0 */ Vec3 position;
    /* 0xC */ CVECTOR color;
} St06RingPoint;

typedef struct St06Rings {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 level; /* St06LevelEntity_setLevel sets it; the tick's value is half of it */
    /* 0x1C */ HsvColor hsv;
    /* 0x20 */ s32 scrollX; /* the stage's, each tick */
    /* 0x24 */ St06RingPoint points[18][12];
} St06Rings;

/* The four St06Spinners of the meshes of ST06_SPIN_NODES, by handle (St06SpinGroup_init, virtual table
 * ST06_SPIN_GROUP_VTABLE, 0x2C bytes). */
typedef struct St06SpinGroup {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 level; /* St06SpinGroup_setLevel's */
    /* 0x1C */ u32 children[4];
} St06SpinGroup;

St06Rings *St06Rings_init(St06Rings *this);
St06SpinGroup *St06SpinGroup_init(St06SpinGroup *this, Fight *stage, MeshScene *scene);

/* The stage's override of Fight_createNodeEntity: nodes 0, 1 and 3 hide their mesh and get one St06SpinGroup for
 * all of them (kept as levels[1].handle); node 2's mesh leaves the scene's list and the node is hidden; node 4
 * too, and gets an St06Rings (kept as levels[2].handle). Other nodes get no entity. */
Entity *StageBoss_createNodeEntity(StageBoss *this, s32 node, MeshScene *meshScene) {
    Entity *entity;
    ListNode *link;

    switch (node) {
        case 0:
        case 1:
        case 3:
            meshSceneHideNode(meshScene, node);
            entity = &St06SpinGroup_init(entityOperatorNew(sizeof(St06SpinGroup)), &this->base, meshScene)->entity;
            this->levels[1].handle = entityGetHandle(entity);
            return entity;
        case 2:
            link = (ListNode *)meshScene->meshes[node];
            link->next->prev = link->prev;
            link->prev->next = link->next;
            link->next = link;
            link->prev = link;
            meshSceneHideNode(meshScene, node);
            return NULL;
        case 4:
            link = (ListNode *)meshScene->meshes[node];
            link->next->prev = link->prev;
            link->prev->next = link->next;
            link->next = link;
            link->prev = link;
            meshSceneHideNode(meshScene, node);
            entity = &St06Rings_init(entityOperatorNew(sizeof(St06Rings)))->entity;
            this->levels[2].handle = entityGetHandle(entity);
            return entity;
    }
    return NULL;
}

/* x kept within low to high. StageBoss_tick's match depends on this single expression on a local (an if/else chain,
 * or a clamp of the position field itself, allocates otherwise). */
#define CLAMP(x, low, high) ((x) < (low) ? (low) : (x) > (high) ? (high) : (x))

/* The stage's scenery tick: Fight_tickScenery, a frozen frame each frame and, while the group at 0x5C is empty, the
 * levels by round and frame: the first round raises levels 2 and 1 and gives level 0 a falling cosine; the second
 * fades level 1 out over 0x100 frames, then sets level 0 to 0xA0 - frames clamped to 0x78..0xA0 (always 0x78 by
 * then), adds a func_800D5040 entity at frame 0x100 and a func_800D557C sprite at 0x180. */
void StageBoss_tickScenery(StageBoss *this) {
    Fight_tickScenery(&this->base);
    this->freezeFrame = 1;
    if (Fight_isEvolutionPlaying(&this->base)) {
        return;
    }
    switch (this->rounds) {
    case 1:
        st06_setLevel(this, 2, this->frames * 4);
        st06_setLevel(this, 1, this->frames);
        st06_setLevel(this, 0, (0x1000 - COS_SIN_TABLE[(this->frames * 4) & 0xFFF].sin) >> 4);
        break;
    case 2:
        if (this->frames >= 0x100) {
            st06_setLevel(this, 0, CLAMP(0xA0 - this->frames, 0x78, 0xA0));
        } else {
            st06_setLevel(this, 1, 0xFF - this->frames);
        }
        if (this->frames == 0x100) {
            Fight_addStageEntity(&this->base, NEW_ENTITY(sizeof(Unk800D5040), func_800D5040));
        }
        if (this->frames == 0x180) {
            Fight_addStageEntity(&this->base, NEW_ENTITY(sizeof(Unk800D557C), func_800D557C));
        }
        break;
    }
    this->frames++;
}

/* The stage's tick: after Fight_tick, unless the continue screen is up, keeps both fighters within x +-0x6800,
 * centres the arena's bounds (and scrollX) between them and, when they stand more than 0x1000 apart, puts them
 * 0x800 each side of that centre. */
void StageBoss_tick(StageBoss *this) {
    Fighter *fighter0;
    Fighter *fighter1;
    Vec3 position0;
    Vec3 position1;
    s32 x0;
    s32 x1;
    s32 center;

    Fight_tick(&this->base);
    if (Fight_isContinueShown(&this->base)) {
        return;
    }
    fighter0 = Fight_getFighter(&this->base, 0);
    fighter1 = Fight_getFighter(&this->base, 1);
    Fighter_getPosition(fighter0, &position0);
    Fighter_getPosition(fighter1, &position1);
    x0 = position0.vx;
    x1 = position1.vx;
    x0 = CLAMP(x0, -0x6800, 0x6800);
    x1 = CLAMP(x1, -0x6800, 0x6800);
    center = (x0 + x1) >> 1;
    Fight_setBounds(&this->base, center - 0xA00, center + 0xA00, -0x4000, 0x400, 0);
    this->scrollX = center;
    if (abs(x1 - x0) > 0x1000) { /* abs, not ABS: the match takes the builtin's bgez */
        if (x0 < x1) {
            x0 = center - 0x800;
            x1 = center + 0x800;
        } else {
            x0 = center + 0x800;
            x1 = center - 0x800;
        }
    }
    position0.vx = x0;
    position1.vx = x1;
    Fighter_setPosition(fighter0, &position0);
    Fighter_setPosition(fighter1, &position1);
}

/* The stage's override of Fight_drawWorld: after it, when freezeFrame is set, clears it and queues a copy of the
 * shown buffer to x 0x200 in the camera's first-drawn slot. */
void StageBoss_drawWorld(StageBoss *this) {
    u_long *ot;

    Fight_drawWorld(this);
    ot = Fight_getCamera(&this->base)->ot.firstDrawn;
    if (this->freezeFrame != 0) {
        this->freezeFrame = 0;
        AddPrim(ot, allocDrMove(getShownBufferRect(), 0x200, 0));
    }
}

/* Clamps *level to 0..0xFF. The match depends on the pointer (the caller reads the level again) and on the
 * value read again inside the first branch. */
static inline void clampLevel(s32 *level) {
    s32 value;

    if (*level >= 0) {
        value = *level;
        if (value > 0xFF) {
            value = 0xFF;
        }
    } else {
        value = 0;
    }
    *level = value;
}

/* Passes the entry's level, clamped to 0..0xFF, to its entity, or forgets the handle once the entity is gone. */
void st06_applyLevel(St06LevelEntry *entry) {
    Entity *entity = getEntityByHandle(entry->handle);
    St06LevelVtable *vtable;

    if (entity != NULL) {
        clampLevel(&entry->level);
        vtable = (St06LevelVtable *)entity->vtable;
        vtable->setLevel.func((u8 *)entity + vtable->setLevel.delta, entry->level);
    } else {
        entry->handle = 0;
    }
}

/* Sets the level of the stage's entity number index (a negative level keeps the last one) and passes it on. */
void st06_setLevel(StageBoss *this, s32 index, s32 level) {
    St06LevelEntry *entry = &this->levels[index];

    if (level >= 0) {
        entry->level = level;
    }
    st06_applyLevel(entry);
}

extern const St06LevelVtableData ST06_BACKGROUND_VTABLE;

/* Constructs the background for round (StageBoss's rounds so far), the rest cleared. */
St06Background *St06Background_init(St06Background *this, s32 round) {
    entityInit(&this->entity, 0);
    /* The match depends on clearing 0x18 before installing the virtual table. */
    this->level = 0;
    this->entity.vtable = &ST06_BACKGROUND_VTABLE.entries.entity;
    this->hue = 0;
    this->saturation = 0;
    this->value = 0;
    this->round = round;
    this->frames = 0;
    return this;
}

/* engine getCos, inlined.
 * The match depends on this s16 inline: a table read in the expression is narrowed to lhu + sll + sra. */
static inline s16 getCosInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].cos;
}

/* St06Background's tick: the hue climbs by 8 in the first round, else follows a cosine of the frame count. */
void St06Background_tick(St06Background *this) {
    if (this->round == 0) {
        this->hue += 8;
    } else {
        this->hue = -0x1C0 - (getCosInline(this->frames << 3) >> 5);
    }
    this->frames++;
}

/* St06Background's setLevel (0x20 of its virtual table): clamps the level to 0..0xFF and keeps it; in the first round,
 * the saturation gets half of it and the value the complement of three quarters, else both get it. */
void St06Background_setLevel(St06Background *this, s32 level) {
    if (level >= 0) {
        if (level >= 0x100) {
            level = 0xFF;
        }
    } else {
        level = 0;
    }
    this->level = level;
    if (this->round == 0) {
        this->saturation = level >> 1;
        this->value = ~((level * 3 << 6) >> 8);
    } else {
        this->saturation = level;
        this->value = level;
    }
}

/* The frozen frame at x 0x200, from its second line (StageBoss_drawWorld copies the shown buffer there). */
const RECT ST06_FROZEN_FRAME_RECT = { 0x200, 1, 0x140, 0xEF };

/* St06Background's draw: St06Background_drawFirstRound in the first round, St06Background_drawLaterRound after it. */
void St06Background_draw(St06Background *this, s32 arg) {
    if (this->round == 0) {
        St06Background_drawFirstRound(this, arg);
    } else {
        St06Background_drawLaterRound(this, arg);
    }
}

/* St06Background's draw in the first round: while it has a level, copies the frozen frame one line up into the buffer
 * being drawn, then subtracts its color from the whole screen. */
void St06Background_drawFirstRound(St06Background *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    CVECTOR rgb;
    RECT *shown;
    RECT frozen;
    u_long *ot;
    s32 y;
    DR_MOVE *move;
    DR_TPAGE *tpage;
    TileWords *tile;

    if (this->level > 0) {
        ot = camera->ot.firstDrawn;
        convertHsvToRgb(&rgb, this->hue, this->saturation, this->value);
        shown = getShownBufferRect();
        frozen = ST06_FROZEN_FRAME_RECT;
        y = 0;
        if (shown->y == 0) {
            y = 0xF0;
        }
        move = allocDrMove(&frozen, 0, y);
        tpage = allocDrTpage(getTPage(0, 2, 0x140, 0));
        tile = (TileWords *)allocTile();
        rgb.cd = ((TILE *)tile)->code | PRIM_SEMI_TRANS;
        tile->rgbCode = *(u32 *)&rgb; /* the color and code at once: a word on the stack */
        tile->xy = 0;
        tile->wh = 0xF00140;
        AddPrim(ot, tile);
        AddPrim(ot, tpage);
        AddPrim(ot, move);
    }
}

/* the tpage words (in the u1 word's upper half) of the two POLY_FT4 each of the five strips is drawn with */
const u32 D_800D3848[5] = { 0x01080000, 0x01090000, 0x010A0000, 0x010B0000, 0x010C0000 };

/* The corners of those quads in the space of the frozen frame: three rows of six. In .rodata by attribute:
 * matrixTransformVecs takes them as VECTOR *. */
VECTOR D_800D385C[0x12] __attribute__((section(".rodata"))) = {
    { -0xA0, -0x50, 0 }, { -0x60, -0x50, 0 }, { -0x20, -0x50, 0 },
    {  0x20, -0x50, 0 }, {  0x60, -0x50, 0 }, {  0xA0, -0x50, 0 },
    { -0xA0,  0x28, 0 }, { -0x60,  0x28, 0 }, { -0x20,  0x28, 0 },
    {  0x20,  0x28, 0 }, {  0x60,  0x28, 0 }, {  0xA0,  0x28, 0 },
    { -0xA0,  0xA0, 0 }, { -0x60,  0xA0, 0 }, { -0x20,  0xA0, 0 },
    {  0x20,  0xA0, 0 }, {  0x60,  0xA0, 0 }, {  0xA0,  0xA0, 0 },
};

/* St06Background's draw after the first round: while it has a level, ten quads of the frozen frame's texture, two per
 * strip, in the camera's first-drawn slot, under the round's colour. The match depends on the forms: the frame
 * corners walked by a pointer based at the strip's last corner (v[i + 13], negative offsets), the uv table read
 * through a local base before indexing, scale's 0x1000 in its initial expression, and the u1 mask first. */
void St06Background_drawLaterRound(St06Background *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR vecs[0x12];
    MatrixWords m;
    CVECTOR rgb;
    u_long *ot;
    s32 sign;
    s32 i;
    s32 angle;
    s32 scale;
    u32 u;
    POLY_FT4 *packet;
    VECTOR *v;
    VECTOR *p;

    ot = camera->ot.firstDrawn;
    sign = (this->frames & 0x100) ? 1 : -1;
    angle = (this->level >> 4) * sign;
    scale = (this->level >> 1) * sign + 0x1000;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = 0xA0;
    m.m.t[1] = 0x50;
    m.m.t[2] = 0;
    matrixSetRotationZ(&m.m, angle);
    matrixScale(&m.m, scale, scale, scale);
    matrixTransformVecs(&m.m, vecs, D_800D385C, 0x12);
    convertHsvToRgb(&rgb, this->hue, this->saturation, this->value);
    v = vecs;
    for (i = 0; i < 5; i++) {
        const u32 *d = D_800D3848;
        const u32 *uv = &d[i];
        VECTOR *p = &v[i + 13];

        u = 0x40;
        if (i == 4) {
            u = 0x3F;
        }
        packet = allocPolyFT4();
        rgb.cd = packet->code;
        *(u32 *)&packet->r0 = *(u32 *)&rgb;
        packet->x0 = p[-13].vx;
        packet->y0 = p[-13].vy;
        packet->x1 = p[-12].vx;
        packet->y1 = p[-12].vy;
        packet->x2 = p[-7].vx;
        packet->y2 = p[-7].vy;
        packet->x3 = p[-6].vx;
        packet->y3 = p[-6].vy;
        *(u32 *)&packet->u0 = 0x200;
        *(u32 *)&packet->u1 = (u | 0x200) | *uv;
        *(u32 *)&packet->u2 = 0x7800;
        *(u32 *)&packet->u3 = u | 0x7800;
        AddPrim(ot, packet);
        packet = allocPolyFT4();
        rgb.cd = packet->code;
        *(u32 *)&packet->r0 = *(u32 *)&rgb;
        packet->x0 = p[-7].vx;
        packet->y0 = p[-7].vy;
        packet->x1 = p[-6].vx;
        packet->y1 = p[-6].vy;
        packet->x2 = p[-1].vx;
        packet->y2 = p[-1].vy;
        packet->x3 = p[0].vx;
        packet->y3 = p[0].vy;
        *(u32 *)&packet->u0 = 0x7800;
        *(u32 *)&packet->u1 = (u | 0x7800) | *uv;
        *(u32 *)&packet->u2 = 0xED00;
        *(u32 *)&packet->u3 = u | 0xED00;
        AddPrim(ot, packet);
    }
}

extern const St06LevelVtableData ST06_RINGS_VTABLE;

/* Constructs an St06Rings entity: 18 rings of 12 points each, x from -0x2000 by 0x3C3 and z from -0x5D1 by 0x5D1. */
St06Rings *St06Rings_init(St06Rings *this) {
    s32 x;
    s32 i;
    u32 rowBase;

    entityInit(&this->entity, 0);
    x = -0x2000;
    i = 0;
    rowBase = (u32)this->points[0];
    this->entity.vtable = &ST06_RINGS_VTABLE.entries.entity;
    this->level = 0;
    this->scrollX = 0;
    this->hsv.hue = 0;
    this->hsv.saturation = 0xFF;
    this->hsv.value = 0;
    while (i < 18) {
        s32 z = -0x5D1;
        s32 nextI = i + 1;
        s32 nextX = x + 0x3C3;
        St06RingPoint *p = (St06RingPoint *)((i * sizeof(St06RingPoint[12])) + rowBase);
        s32 j;

        for (j = 11; j >= 0; j--) {
            p->position.vx = x;
            p->position.vy = 0;
            p->position.vz = z;
            p++;
            z += 0x5D1;
        }
        x = nextX;
        i = nextI;
    }
    return this;
}

/* Converts a hsv color into rgb and returns rgb as a word. */
static inline u32 hsvToRgbWord(CVECTOR *rgb, s32 hue, s32 saturation, u8 value) {
    convertHsvToRgb(rgb, hue, saturation, value);
    return *(u32 *)rgb;
}

/* The color of the ring point at (row, column). */
static inline CVECTOR *ringPointColor(St06Rings *this, s32 row, s32 column) {
    return &this->points[row][column].color;
}

/* St06Rings's tick: follows the stage's scroll, turns the hue by 8 and colors each ring point with the hue at half
 * the level, darker by the row's sine and towards the last column. */
void St06Rings_tick(St06Rings *this, StageBoss *stage) {
    s32 row;
    s32 column;
    s32 brightness;

    this->scrollX = stage->scrollX;
    this->hsv.hue += 8;
    this->hsv.value = this->level >> 1;
    {
        HsvColor hsv = this->hsv;
        CVECTOR rgb = { 0, 0, 0, 0 };

        for (row = 0; row < 18; row++) {
            brightness = (this->hsv.value * COS_SIN_TABLE[((row << 11) / 17) & 0xFFF].sin) >> 12;
            for (column = 0; column < 12; column++) {
                hsv.value = brightness * (11 - column) / 11;
                /* The match depends on the color's address coming from an inline: returned as a value, the address
                 * starts with `this`, so the row's start adds 0x30 to row * 192 and then `this` (in place, the row's
                 * multiply comes first and 0x30 lands on `this`). */
                *(u32 *)ringPointColor(this, row, column) = hsvToRgbWord(&rgb, hsv.hue, hsv.saturation, hsv.value);
            }
        }
    }
}

/* St06Rings's draw: while it has a level, the rings as 11 by 17 Gouraud line strips turned about x, at the stage's
 * scroll, in the frame's primitive buffer. The match depends on the right-hand corner's reads: y3 as u16, and z3
 * as s16 through point[1], keeping the signed reload the original makes instead of reusing z2. */
void St06Rings_draw(St06Rings *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    MATRIX matrix;
    SVECTOR corners[4];
    PolyG4Shape shape;
    HsvColor hsv;
    s16 z3;
    u_long *ot;
    s32 shift;
    u8 *packet;
    s32 row;
    s32 column;
    s16 x0, y0, z0;
    u16 y3;
    s16 x1, y1, z1;
    s16 x2, y2, z2;

    if (this->level > 0) {
        ot = camera->ot.slots;
        shift = camera->zShift;
        packet = PRIM_BUFFER_FREE;
        matrixInitRotationX(&matrix, 0x100 - this->level);
        matrixTranslate(&matrix, this->scrollX / 0x3C3 * 0x3C3, 0, 0);
        matrixScale(&matrix, this->level << 4, 0x1000, this->level << 4);
        setModelMatrix(&matrix);
        shape.corners[0] = &corners[0];
        shape.corners[1] = &corners[1];
        shape.corners[2] = &corners[2];
        shape.corners[3] = &corners[3];
        shape.colors[3] = 0;
        shape.flags = 9;
        hsv = this->hsv;
        column = 0;
        do {
            if (isPrimBufferNearlyFull()) {
                break;
            }
            for (row = 0; row < 17; row++) {
                St06RingPoint *point = &this->points[row][column];
                St06RingPoint *below = &this->points[row + 1][column];
                St06RingPoint *right = &this->points[row][column + 1];

                x0 = point->position.vx;
                y0 = point->position.vy;
                z0 = point->position.vz;
                corners[0].vx = x0;
                corners[0].vy = y0;
                corners[0].vz = z0;
                x1 = below->position.vx;
                y1 = below->position.vy;
                z1 = below->position.vz;
                corners[1].vx = x1;
                corners[1].vy = y1;
                corners[1].vz = z1;
                x2 = right->position.vx;
                y2 = right->position.vy;
                z2 = right->position.vz;
                corners[2].vx = x2;
                corners[2].vy = y2;
                corners[2].vz = z2;
                y3 = right->position.vy;
                z3 = point[1].position.vz;
                corners[3].vx = x2;
                corners[3].vy = y3 + 0x800;
                corners[3].vz = z3;
                shape.colors[0] = *(u32 *)&point->color;
                shape.colors[1] = *(u32 *)&below->color;
                shape.colors[2] = *(u32 *)&right->color;
                packet = buildLineG4(&shape, packet, ot, shift);
            }
            column++;
        } while (column < 11);
        PRIM_BUFFER_FREE = packet;
    }
}

/* One mesh of the stage, scaled and spun about a random axis (St06Spinner_init, virtual table ST06_SPINNER_VTABLE,
 * 0x38 bytes). */
typedef struct St06Spinner {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ VECTOR axis;  /* random, normalized */
    /* 0x2C */ s32 angle;    /* about axis */
    /* 0x30 */ s32 speed;    /* the angle's step, 1 to 8 */
    /* 0x34 */ s32 scale;    /* of the three axes (St06SpinGroup_setLevel) */
} St06Spinner;

extern const St06LevelVtableData ST06_SPIN_GROUP_VTABLE;
extern const EntityVtableData ST06_SPINNER_VTABLE;

St06Spinner *St06Spinner_init(St06Spinner *this, Mesh *mesh);

/* the nodes of the four meshes St06SpinGroup_init spins: 0 to 3 */
const s32 ST06_SPIN_NODES[4] = { 0, 1, 2, 3 };

/* Constructs an St06SpinGroup: an St06Spinner for each of the four meshes of
 * ST06_SPIN_NODES in scene, each put into the stage's entity group. */
St06SpinGroup *St06SpinGroup_init(St06SpinGroup *this, Fight *stage, MeshScene *scene) {
    s32 i;

    entityInit(&this->entity, 0);
    this->level = 0;
    this->entity.vtable = &ST06_SPIN_GROUP_VTABLE.entries.entity;
    for (i = 0; i < 4; i++) {
        Mesh *mesh = meshSceneGetMesh(scene, ST06_SPIN_NODES[i]);
        St06Spinner *child = St06Spinner_init(entityOperatorNew(sizeof(St06Spinner)), mesh);

        this->children[i] = entityGetHandle(&child->entity);
        Fight_addStageEntity(stage, &child->entity);
    }
    return this;
}

/* St06SpinGroup's setLevel (0x20 of its virtual table): keeps the level and scales the four meshes by 40 times
 * it. */
void St06SpinGroup_setLevel(St06SpinGroup *this, s32 level) {
    s32 scale = level * 40;
    s32 i;

    this->level = level;
    for (i = 0; i < 4; i++) {
        ((St06Spinner *)getEntityByHandle(this->children[i]))->scale = scale;
    }
}

/* Constructs an St06Spinner for mesh: a random axis, a random angle and a random
 * step of 1 to 8. */
St06Spinner *St06Spinner_init(St06Spinner *this, Mesh *mesh) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST06_SPINNER_VTABLE.entries;
    this->mesh = mesh;
    x = mersenneTwisterGenerate(&RANDOM);
    y = mersenneTwisterGenerate(&RANDOM);
    z = mersenneTwisterGenerate(&RANDOM);
    this->axis.vx = x;
    this->axis.vy = y;
    this->axis.vz = z;
    vecNormalize(&this->axis, &this->axis);
    this->angle = mersenneTwisterGenerate(&RANDOM) & 0xFFF;
    this->speed = (s32)mersenneTwisterGenerate(&RANDOM) % 8;
    if (this->speed == 0) {
        this->speed = 8;
    }
    return this;
}

/* Sets the mesh's matrix to no rotation at (x, y, z), out of date. */
static inline void meshSetPosition(Mesh *mesh, s32 x, s32 y, s32 z) {
    mesh->object.transform.valid = 0;
    mesh->object.transform.local.words[0] = ONE;
    mesh->object.transform.local.words[1] = 0;
    mesh->object.transform.local.words[2] = ONE;
    mesh->object.transform.local.words[3] = 0;
    mesh->object.transform.local.words[4] = ONE;
    mesh->object.transform.local.m.t[0] = x;
    mesh->object.transform.local.m.t[1] = y;
    mesh->object.transform.local.m.t[2] = z;
}

/* Sets the rotation part of the mesh's matrix to a scale of the three axes (element pairs written as words). */
static inline void meshSetScale(Mesh *mesh, u16 scale) {
    mesh->object.transform.local.words[1] = 0;
    mesh->object.transform.local.words[3] = 0;
    mesh->object.transform.local.words[0] = scale;
    mesh->object.transform.local.words[2] = scale;
    mesh->object.transform.local.words[4] = scale;
}

/* St06Spinner's tick: steps the angle, then sets the mesh's matrix at (the stage's scrollX, 0, 0),
 * scaled by 0x34, turned by the angle about the axis and by twice it about y. The match depends on reading
 * the stage's x before the angle step. */
void St06Spinner_tick(St06Spinner *this, StageBoss *stage) {
    s32 x = stage->scrollX;
    Mesh *mesh;

    this->angle += this->speed;
    mesh = this->mesh;
    meshSetPosition(mesh, x, 0, 0);
    meshSetScale(mesh, this->scale);
    matrixRotateAxis(&mesh->object.transform.local.m, &this->axis, this->angle);
    matrixRotateY(&mesh->object.transform.local.m, this->angle << 1);
}

/* Constructs an entity of the class of virtual table D_800D3A74, 0x24 set to 0x100. */
Unk800D5040 *func_800D5040(Unk800D5040 *this) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3A74.entries.entity;
    this->level = 0;
    this->unk1C = 0;
    this->unk20 = 0;
    this->unk24 = 0x100;
    return this;
}

Unk800D5164 *func_800D5164(Unk800D5164 *this, s32 arg);

/* Tick of Unk800D5040: spawns alternating Unk800D5164 entities as unk20 reaches 0x800 and deletes itself when unk24
 * expires. */
void func_800D508C(Unk800D5040 *this, Fight *stage) {
    this->unk20 += this->unk24;
    if (this->unk20 >= 0x800) {
        this->unk20 -= 0x800;
        Fight_addStageEntity(stage, NEW_ENTITY(sizeof(Unk800D5164), func_800D5164, this->unk1C));
        this->unk1C = (u32)this->unk1C < 1;
    }
    this->unk24--;
    if (this->unk24 <= 0) {
        do {
            if (this != NULL) {
                (&this->entity)->vtable->destroy.func((u8 *)&this->entity + (&this->entity)->vtable->destroy.delta, DESTROY_DELETE);
            }
        } while (0);
    }
}

void func_800D515C(void) {
}

/* Constructs an entity of the class of virtual table D_800D3A4C; func_800D508C
 * makes them, passing 0 and 1 in turn as arg. */
Unk800D5164 *func_800D5164(Unk800D5164 *this, s32 arg) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3A4C.entries;
    this->unk18 = 0;
    this->unk1C = 0x10;
    this->unk20 = arg;
    this->unk24 = 0;
    return this;
}

/* Tick of Unk800D5164: moves unk18 up by 0x30 to at most 0x280 and unk1C down by half of unk24, then deletes itself
 * from 0x118 on, else adds 1 to unk24. The match depends on the game's reload of unk24 in the else branch, as if the
 * store to unk1C could alias it: reading unk24 through a volatile gives it. */
void func_800D51BC(Unk800D5164 *this) {
    this->unk18 += 0x30;
    if (this->unk18 > 0x280) {
        this->unk18 = 0x280;
    }
    this->unk1C += ((volatile Unk800D5164 *)this)->unk24 >> 1;
    if (this->unk1C >= 0x118) {
        entityDelete(&this->entity);
    } else {
        this->unk24++;
    }
}

/* the uv words (with clut and tpage) of func_800D5254's quads: u0 to u3 */
const u32 D_800D398C[4] = { 0x3DF410E0, 0x000D10FF, 0x000017E0, 0x000017FF };

/* The corners of those quads: two rows of three. In .rodata by attribute: matrixTransformVecs takes them as
 * VECTOR *. */
VECTOR D_800D399C[6] __attribute__((section(".rodata"))) = {
    { -0x7F2, -0x100, 0 }, { 0, -0x100, 0 }, { 0x7F2, -0x100, 0 },
    { -0x7F2,  0x100, 0 }, { 0,  0x100, 0 }, { 0x7F2,  0x100, 0 },
};

/* The match depends on these empty asm statements: they give the ring UVs and
 * the low byte of the color a pair of registers live across the UV loads, so
 * the shared UV base is loaded into $a1 rather than $v1, and the byte is
 * extended in $v0 as in the original. */
#define st06_ringCarry(a, b, base) __asm__("" : "=r"(a), "=r"(b) : "r"(base))
#define st06_ringTieCd(cd, a, b, c, x, y) \
    __asm__("" : "+r"(cd) : "r"(a), "r"(b), "r"(c), "r"(x), "r"(y))
#define st06_ringKeep(cd) __asm__("" : "+r"(cd))

void func_800D5254(Unk800D5164 *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR vecs[6];
    SVECTOR scale;
    s16 tmp;
    CVECTOR rgb;
    MatrixWords m;
    s32 tx;
    s32 ty;
    s32 angle;
    s32 rot;
    u_long *ot;
    s32 sign;
    s32 shade;
    s32 i;
    const u32 *uvs;
    POLY_FT4 *packet;
    MATRIX *matrix;
    u32 uv0;
    u32 uv1;
    u32 uv2;
    VECTOR *uvVecs;
    u32 uv3;
    ot = camera->ot.lastDrawn;
    sign = this->unk20 ? -1 : 1;
    i = 0;
    tx = 0xA0;
    ty = 0x50;
    shade = this->unk1C * 0xFF / 0x46 / 4;
    scale.vx = this->unk1C * sign;
    tmp = this->unk1C;
    scale.vy = tmp;
    scale.vz = tmp;
    matrix = &m.m;
    rgb.r = shade;
    rgb.g = shade;
    rgb.b = (shade >> 1) - 0x80;
    angle = (this->unk24 << 5) * sign;
    rot = -this->unk18;
    uv0 = D_800D398C[0];
    for (; i < 7; i++) {
        uvVecs = D_800D399C;
        uvs = D_800D398C;
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = tx;
        m.m.t[1] = ty;
        m.m.t[2] = 0;
        matrixSetRotationZ(matrix, (i << 12) / 7 - angle);
        matrixScale(matrix, scale.vx, scale.vy, scale.vz);
        matrixTranslate(matrix, 0, 0xE6A, 0);
        matrixRotateZ(matrix, rot);
        matrixTransformVecs(matrix, vecs, uvVecs, 6);
        packet = allocPolyFT4();
        {
            u32 d1; u32 d2;
            st06_ringCarry(d1, d2, packet);
            uv1 = uvs[1];
            uv2 = uvs[2];
            uv3 = uvs[3];
            {
                u32 cd = packet->code;
                st06_ringTieCd(cd, uv1, uv2, uv3, d1, d2);
                st06_ringKeep(cd);
                rgb.cd = cd | 2;
            }
        }
        *(u32 *)&packet->r0 = *(u32 *)&rgb;
        packet->x0 = vecs[0].vx;
        packet->y0 = vecs[0].vy;
        packet->x1 = vecs[2].vx;
        packet->y1 = vecs[2].vy;
        packet->x2 = vecs[3].vx;
        packet->y2 = vecs[3].vy;
        packet->x3 = vecs[5].vx;
        packet->y3 = vecs[5].vy;
        *(u32 *)&packet->u0 = uv0;
        *(u32 *)&packet->u1 = uv1;
        *(u32 *)&packet->u2 = uv2;
        *(u32 *)&packet->u3 = uv3;
        AddPrim(ot, packet);
        matrixRotateZ(matrix, -rot << 1);
        matrixTransformVecs(matrix, vecs, D_800D399C, 6);
        packet = allocPolyFT4();
        rgb.cd = packet->code | 2;
        *(u32 *)&packet->r0 = *(u32 *)&rgb;
        packet->x0 = vecs[0].vx;
        packet->y0 = vecs[0].vy;
        packet->x1 = vecs[1].vx;
        packet->y1 = vecs[1].vy;
        packet->x2 = vecs[3].vx;
        packet->y2 = vecs[3].vy;
        packet->x3 = vecs[4].vx;
        packet->y3 = vecs[4].vy;
        *(u32 *)&packet->u0 = uv0;
        *(u32 *)&packet->u1 = uv1;
        *(u32 *)&packet->u2 = uv2;
        *(u32 *)&packet->u3 = uv3;
        AddPrim(ot, packet);
    }
}

/* Constructs the sprite at (0, -0x200, 0x4000), unscaled and unturned. */
Unk800D557C *func_800D557C(Unk800D557C *this) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3A24.entries;
    this->position.vx = 0;
    this->position.vy = -0x200;
    this->position.vz = 0x4000;
    this->scale = 0;
    this->angle = 0;
    this->frames = 0;
    return this;
}

Flare *func_800D57C4(Flare *this, s32 size, s32 color);

/* The sprite's tick: follows the stage's scrollX, comes nearer (z - 3 down to 0x2000), grows (up to 0x480) and
 * turns, and every 16 frames adds a func_800D57C4 effect beside it. */
void func_800D55D4(Unk800D557C *this, StageBoss *stage) {
    this->position.vx = stage->scrollX;
    if (this->position.vz > 0x2000) {
        this->position.vz -= 3;
    }
    if (this->scale < 0x480) {
        this->scale += 0x18;
    }
    this->angle += 6;
    if ((this->frames & 0xF) == 0) {
        entityAddSibling(&this->entity, NEW_ENTITY(0x54, func_800D57C4, 0x2000, 0x801008));
    }
    this->frames++;
}

void func_800D5690(Unk800D557C *this, Camera *camera) {
    MatrixWords m;
    MATRIX *model = &m.m;
    Vec3 *pos = &this->position;
    PolyFT4Shape shape;
    s32 scale;
    u_long *ot;
    s32 zShift;

    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = pos->vx;
    m.m.t[1] = pos->vy;
    m.m.t[2] = pos->vz;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixSetRotationZ(model, this->angle);
    scale = this->scale;
    matrixScale(model, scale, scale, scale);
    setModelMatrix(model);
    shape.corners[0] = &SQUARE_CORNERS[0];
    shape.corners[1] = &SQUARE_CORNERS[1];
    shape.corners[2] = &SQUARE_CORNERS[2];
    shape.corners[3] = &SQUARE_CORNERS[3];
    shape.color = 0x404040;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x20;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x5F;
    shape.clut = 0x3DB4;
    shape.tpage = 0x2D;
    shape.flags = 9;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

extern const EntityVtableData D_800D39FC;

/* Constructs the entity of virtual table D_800D39FC, derived from Flare_init's at the zero vector, with
 * a life of 0x60 to 0x7F frames at random. */
Flare *func_800D57C4(Flare *this, s32 size, s32 color) {
    Flare_init(this, (Vec3 *)&ZERO_VECTOR, size, color);
    this->entity.vtable = &D_800D39FC.entries;
    this->life = (mersenneTwisterGenerate(&RANDOM) & 0x1F) + 0x60;
    return this;
}

/* The tick of func_800D57C4's entity: Flare_tick, then puts it at (the stage's scrollX, -0x200,
 * 0x4000). */
void func_800D5824(Flare *this, StageBoss *stage) {
    Flare_tick(this);
    this->position.vx = stage->scrollX;
    this->position.vy = -0x200;
    this->position.vz = 0x4000;
}

/* Returns the stage's camera eye. */
Vec3 *st06_getEye(StageBoss *this) {
    return &this->base.eye;
}

/* Returns the stage's scrollX (the x its meshes are put at). */
s32 st06_getScrollX(StageBoss *this) {
    return this->scrollX;
}

/* St06LevelEntity's destructor. */
void St06LevelEntity_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St06SpinGroup's tick: nothing. */
void St06SpinGroup_tick(void) {
}

/* St06SpinGroup's draw: nothing. */
void St06SpinGroup_draw(void) {
}

/* Constructs an St06LevelEntity, level 0. */
St06LevelEntity *St06LevelEntity_init(St06LevelEntity *this) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST06_LEVEL_ENTITY_VTABLE.entries.entity;
    this->level = 0;
    return this;
}

/* St06LevelEntity's setLevel (0x20 of the virtual tables D_800D3A74, ST06_RINGS_VTABLE and ST06_LEVEL_ENTITY_VTABLE):
 * keeps the level at 0x18. */
void St06LevelEntity_setLevel(St06LevelEntity *this, s32 level) {
    this->level = level;
}

/* St06Background's destructor. */
void St06Background_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St06Rings's destructor. */
void St06Rings_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St06SpinGroup's destructor. */
void St06SpinGroup_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St06Spinner's destructor. */
void St06Spinner_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3A74, which func_800D5040 installs. */
void func_800D5A3C(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3A4C, which func_800D5164 installs. */
void func_800D5A84(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3A24, which func_800D557C installs. */
void func_800D5ACC(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D39FC, which func_800D57C4 installs. */
void func_800D5B14(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* the virtual tables and the data after them, in the object's order */
const EntityVtableData D_800D39FC VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800D5824),
        VTABLE_ENTRY(0, Flare_draw),
        VTABLE_ENTRY(0, func_800D5B14),
    },
    VTABLE_END,
};

const EntityVtableData D_800D3A24 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800D55D4),
        VTABLE_ENTRY(0, func_800D5690),
        VTABLE_ENTRY(0, func_800D5ACC),
    },
    VTABLE_END,
};

const EntityVtableData D_800D3A4C VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800D51BC),
        VTABLE_ENTRY(0, func_800D5254),
        VTABLE_ENTRY(0, func_800D5A84),
    },
    VTABLE_END,
};

const St06LevelVtableData D_800D3A74 VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, func_800D508C),
            VTABLE_ENTRY(0, func_800D515C),
            VTABLE_ENTRY(0, func_800D5A3C),
        },
        VTABLE_ENTRY(0, St06LevelEntity_setLevel),
    },
    VTABLE_END,
};

const EntityVtableData ST06_SPINNER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St06Spinner_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St06Spinner_destroy),
    },
    VTABLE_END,
};

const St06LevelVtableData ST06_SPIN_GROUP_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, St06SpinGroup_tick),
            VTABLE_ENTRY(0, St06SpinGroup_draw),
            VTABLE_ENTRY(0, St06SpinGroup_destroy),
        },
        VTABLE_ENTRY(0, St06SpinGroup_setLevel),
    },
    VTABLE_END,
};

const St06LevelVtableData ST06_RINGS_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, St06Rings_tick),
            VTABLE_ENTRY(0, St06Rings_draw),
            VTABLE_ENTRY(0, St06Rings_destroy),
        },
        VTABLE_ENTRY(0, St06LevelEntity_setLevel),
    },
    VTABLE_END,
};

const St06LevelVtableData ST06_BACKGROUND_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, St06Background_tick),
            VTABLE_ENTRY(0, St06Background_draw),
            VTABLE_ENTRY(0, St06Background_destroy),
        },
        VTABLE_ENTRY(0, St06Background_setLevel),
    },
    VTABLE_END,
};

const St06LevelVtableData ST06_LEVEL_ENTITY_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, St06SpinGroup_tick),
            VTABLE_ENTRY(0, St06SpinGroup_draw),
            VTABLE_ENTRY(0, St06LevelEntity_destroy),
        },
        VTABLE_ENTRY(0, St06LevelEntity_setLevel),
    },
    VTABLE_END,
};

const VtableEntry STAGE_BOSS_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageBoss_startRound),
    VTABLE_ENTRY(0, StageBoss_tick),
    VTABLE_ENTRY(0, Fight_createController),
    VTABLE_ENTRY(0, StageBoss_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, Fight_prepareNextRound),
    VTABLE_ENTRY(0, StageBoss_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, StageBoss_createNodeEntity),
    VTABLE_ENTRY(0, Fight_isFallen),
    VTABLE_ENTRY(0, Fight_updateCamera),
    VTABLE_ENTRY(0, StageBoss_destroy),
    VTABLE_END,
};

const St06ItemSpawnPoints ST06_ITEM_SPAWN_POINTS = { { { -1 } } };
