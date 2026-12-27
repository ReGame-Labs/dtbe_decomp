#include "common.h"
#include "strings.h"
#include "battle/game.h"
#include "battle/stage_objects.h"
#include "gte.h"
#include "battle/game_classes.h"
#include "engine/gfx/display.h"
#include "engine/gfx/look_at.h"
#include "engine/gfx/prim/alloc_dr_load.h"
#include "engine/gfx/prim/alloc_dr_mode.h"
#include "engine/gfx/prim/alloc_line_g2.h"
#include "engine/gfx/prim/alloc_poly_f3.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim/build_line_g4.h"
#include "engine/gfx/prim/build_poly_gt3.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/sprite.h"
#include "engine/math/random.h"
#include "engine/math/sin_cos.h"
#include "engine/math/vector.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"

/* Arena 5's stage, "Volcano" in STAGE_NAMES (StageVolcano_init, virtual table STAGE_VOLCANO_VTABLE): a Fight that
 * lights its fighters (StageVolcano_lightFighter), keeps them within its x range, burns them in its lava (St05Lava)
 * and erupts (St05EruptionHit); embers rise. */
/* A sprite of the stage's backdrop, drawn at its offset from the scenery's screen height (st05_drawBackdropSprites). */
typedef struct St05OffsetSprite {
    /* 0x00 */ Sprite sprite;
    /* 0x18 */ VECTOR offset; /* ST05_BACKDROP_SPRITE_OFFSETS's at construction */
} St05OffsetSprite; /* size 0x28 */

/* A backdrop sprite that sways about its home (st05_swaySprites; StageVolcano_init: home = offset =
 * ST05_SWAYING_SPRITE_HOMES's, sway ST05_SWAYING_SPRITE_SWAYS's). */
typedef struct St05SwayingSprite {
    /* 0x00 */ St05OffsetSprite base;
    /* 0x28 */ VECTOR home;
    /* 0x38 */ VECTOR sway; /* the reach of the sway: offset = home + sway * sine */
} St05SwayingSprite; /* size 0x48 */

typedef struct StageVolcano {
    /* 0x000 */ Fight base;
    /* 0xD38 */ MeshSceneLink collisionLink; /* lines of the arena itself, in COLLISION_LINKS (StageVolcano_init) */
    /* 0xD50 */ VECTOR eruptionPoints[2]; /* where the eruption's two St05EruptionHits appear (ST05_ERUPTION_POINTS) */
    /* 0xD70 */ s32 erupting;      /* set at random with ST05_SOUND_ERUPTION and the red flash; cleared at
                                   * eruptionTime 0x1000 */
    /* 0xD74 */ s32 eruptionTime;  /* 8 more a frame: the hits at 0x400 and 0xA00 */
    /* 0xD78 */ s32 frames; /* the scenery's frames: 0 at each round, one more per tick (StageVolcano_tickScenery) */
    /* 0xD7C */ s32 riseBoost; /* adds 4 per unit to the embers' rise (St05Ember_tick) */
    /* 0xD80 */ u32 sound; /* ST05_SOUND_ERUPTION's handle (st05_startSound, st05_stopSound) */
    /* 0xD84 */ Sprite backdrop; /* drawn at the scenery's screen height (st05_drawBackdrop) */
    /* 0xD9C */ Sprite backdropGlow; /* drawn 0x1F below backdrop, tinted by glowRed and glowGreen */
    /* 0xDB4 */ u8 glowRed;   /* backdropGlow's red and green: they fade (by 4 and 2 a frame) after a random flash */
    /* 0xDB5 */ u8 glowGreen; /* (StageVolcano_tickScenery) */
    /* 0xDB6 */ u8 unkDB6;
    /* 0xDB7 */ u8 unkDB7;
    /* 0xDB8 */ St05OffsetSprite backdropSprites[5]; /* st05_drawBackdropSprites */
    /* 0xE80 */ St05SwayingSprite swayingSprites[3]; /* st05_swaySprites moves them, st05_drawBackdropSprites */
} StageVolcano; /* size 0xF58 (game_main.c) */

/* The stage's sounds: the eruption's (StageVolcano_tickScenery: st05_startSound when it starts, st05_stopSound when it
 * ends), the lava's loop (St05Lava, stopped by its destructor) and each St05EruptionHit's. */
#define ST05_SOUND_LAVA 0x66
#define ST05_SOUND_ERUPTION 0x67
#define ST05_SOUND_ERUPTION_HIT 0x69

void st05_drawScenery(StageVolcano *this);

/* the virtual tables the functions below install */
extern const VtableEntry ST05_HIT_VTABLE[];
extern const VtableEntry STAGE_VOLCANO_VTABLE[];

void st05_stopSound(StageVolcano *this);

/* The endpoints of the arena's left and right collision lines. */
const DVECTOR ST05_TERRAIN_LINE_ENDS[2][2] = {
    { { -0xD42, -0xBF9 }, { -0xD42, -0x5C6 } },
    { { 0xE09, -0x4CA }, { 0xE09, -0xA38 } },
};

/* The CLUTs of the backdrop and its glow in VRAM. */
const RECT ST05_BACKDROP_CLUT_RECTS[2] = {
    { 0, 0x1E1, 0x100, 1 },
    { 0x200, 0xE1, 0x10, 1 },
};

/* The images of the backdrop and its glow in VRAM. */
const RECT ST05_BACKDROP_IMAGE_RECTS[2] = {
    { 0x240, 0x74, 0xA0, 0x7B },
    { 0x210, 0x60, 0x1E, 0x40 },
};

/* Each fixed backdrop sprite's CLUT and image in VRAM. */
const RECT ST05_BACKDROP_SPRITE_RECTS[5][2] = {
    { { 0x200, 0xE8, 0x10, 1 }, { 0x200, 0x40, 0xE, 0x20 } },
    { { 0x200, 0xEA, 0x10, 1 }, { 0x234, 0x20, 8, 0x20 } },
    { { 0x200, 0xEC, 0x10, 1 }, { 0x20E, 0x40, 8, 0x20 } },
    { { 0x200, 0xEE, 0x10, 1 }, { 0x21A, 0x40, 8, 0x20 } },
    { { 0x200, 0xEF, 0x10, 1 }, { 0x22C, 0, 8, 0x20 } },
};

/* Positions of the fixed sprites relative to the backdrop. */
const VECTOR ST05_BACKDROP_SPRITE_OFFSETS[5] = {
    { 8, 0x44, 0, 0 },
    { 0x27, 0x26, 0, 0 },
    { 0x6A, 0x4C, 0, 0 },
    { 0xE8, 0x3E, 0, 0 },
    { 0x106, 0x20, 0, 0 },
};

/* Each swaying backdrop sprite's CLUT and image in VRAM. */
const RECT ST05_SWAYING_SPRITE_RECTS[3][2] = {
    { { 0x200, 0xE9, 0x10, 1 }, { 0x216, 0x40, 4, 0x20 } },
    { { 0x200, 0xEB, 0x10, 1 }, { 0x224, 0x30, 4, 0x10 } },
    { { 0x200, 0xE7, 0x10, 1 }, { 0x228, 0x30, 4, 0x10 } },
};

/* The positions the three sprites sway about on the backdrop. */
const VECTOR ST05_SWAYING_SPRITE_HOMES[3] = {
    { 0x1C, 0x46, 0, 0 },
    { 0x2F, 0x2E, 0, 0 },
    { 0x10E, 0x2A, 0, 0 },
};

/* Sway from home, horizontal for the first sprite and vertical for the rest. */
const VECTOR ST05_SWAYING_SPRITE_SWAYS[3] = {
    { 0x14, 0, 0, 0 },
    { 0, 0xA, 0, 0 },
    { 0, 0xA, 0, 0 },
};

/* The arena's two collision lines, built by StageVolcano_init from ST05_TERRAIN_LINE_ENDS. */
TerrainLine ST05_TERRAIN_LINES[2] = { { 0 } };

static inline void setOffset(St05OffsetSprite *sprite, const VECTOR *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;

    sprite->offset.vx = x;
    sprite->offset.vy = y;
    sprite->offset.vz = z;
}

static inline void setPlace(St05SwayingSprite *sprite, const VECTOR *home, const VECTOR *sway) {
    s32 x = home->vx;
    s32 y = home->vy;
    s32 z = home->vz;

    sprite->home.vx = x;
    sprite->home.vy = y;
    sprite->home.vz = z;
    sprite->base.offset.vx = x;
    sprite->base.offset.vy = y;
    sprite->base.offset.vz = z;
    x = sway->vx;
    y = sway->vy;
    z = sway->vz;
    sprite->sway.vx = x;
    sprite->sway.vy = y;
    sprite->sway.vz = z;
}

static inline void setSway(St05SwayingSprite *sprite, const VECTOR *sway) {
    s32 x = sway->vx;
    s32 y = sway->vy;
    s32 z = sway->vz;

    sprite->sway.vx = x;
    sprite->sway.vy = y;
    sprite->sway.vz = z;
}

static inline void setHome(St05SwayingSprite *sprite, const VECTOR *home) {
    s32 x = home->vx;
    s32 y = home->vy;
    s32 z = home->vz;

    sprite->home.vx = x;
    sprite->home.vy = y;
    sprite->home.vz = z;
    sprite->base.offset.vx = x;
    sprite->base.offset.vy = y;
    sprite->base.offset.vz = z;
}

static inline void setHome2(St05SwayingSprite *sprite, const VECTOR *home) {
    s32 x = home->vx;
    s32 y = home->vy;
    s32 z = home->vz;

    sprite->home.vx = x;
    sprite->home.vy = y;
    sprite->home.vz = z;
    x = sprite->home.vx;
    y = sprite->home.vy;
    z = sprite->home.vz;
    sprite->base.offset.vx = x;
    sprite->base.offset.vy = y;
    sprite->base.offset.vz = z;
}

StageVolcano *StageVolcano_init(StageVolcano *this) {
    TIM_IMAGE tim;
    St05OffsetSprite *offsetSprite;
    St05SwayingSprite *swayingSprite;
    s32 left;
    s32 i;
    s32 line;

    Fight_init(&this->base);
    this->base.vtable = STAGE_VOLCANO_VTABLE;
    this->collisionLink.link.next = &this->collisionLink.link;
    this->collisionLink.link.prev = &this->collisionLink.link;
    spriteInit(&this->backdrop);
    spriteInit(&this->backdropGlow);
    for (offsetSprite = this->backdropSprites, left = 4; left != -1; left--, offsetSprite++) {
        spriteInit(&offsetSprite->sprite);
    }
    for (swayingSprite = this->swayingSprites, left = 2; left != -1; left--, swayingSprite++) {
        spriteInit(&swayingSprite->base.sprite);
    }
    for (line = 0; line < 2; line++) {
        initTerrainLine(&ST05_TERRAIN_LINES[line], &ST05_TERRAIN_LINE_ENDS[line][0], &ST05_TERRAIN_LINE_ENDS[line][1]);
    }
    addCollisionLink(&this->collisionLink, (s32 *)ST05_TERRAIN_LINES, 2);
    tim.mode = 9; /* 8-bit, with a CLUT */
    tim.crect = (RECT *)&ST05_BACKDROP_CLUT_RECTS[0];
    tim.prect = (RECT *)&ST05_BACKDROP_IMAGE_RECTS[0];
    spriteSetTim(&this->backdrop, &tim, 0);
    this->backdrop.flags |= SPRITE_DITHER;
    tim.mode = 8; /* 4-bit, with a CLUT */
    tim.crect = (RECT *)&ST05_BACKDROP_CLUT_RECTS[1];
    tim.prect = (RECT *)&ST05_BACKDROP_IMAGE_RECTS[1];
    spriteSetTim(&this->backdropGlow, &tim, 0);
    this->backdropGlow.flags |= SPRITE_DITHER;
    this->backdropGlow.x = 0x66;
    tim.mode = 8;
    for (i = 0; i < 5; i++) {
        St05OffsetSprite *sprite;

        tim.crect = (RECT *)&ST05_BACKDROP_SPRITE_RECTS[i][0];
        tim.prect = (RECT *)&ST05_BACKDROP_SPRITE_RECTS[i][1];
        sprite = &this->backdropSprites[i];
        spriteSetTim(&sprite->sprite, &tim, 0);
        sprite->sprite.flags |= SPRITE_DITHER;
        setOffset(sprite, &ST05_BACKDROP_SPRITE_OFFSETS[i]);
    }
    for (i = 0; i < 3; i++) {
        St05SwayingSprite *sprite;

        tim.crect = (RECT *)&ST05_SWAYING_SPRITE_RECTS[i][0];
        tim.prect = (RECT *)&ST05_SWAYING_SPRITE_RECTS[i][1];
        sprite = &this->swayingSprites[i];
        spriteSetTim(&sprite->base.sprite, &tim, 0);
        sprite->base.sprite.flags |= SPRITE_DITHER;
        setHome2(sprite, &ST05_SWAYING_SPRITE_HOMES[i]);
        setSway(sprite, &ST05_SWAYING_SPRITE_SWAYS[i]);
    }
    this->sound = 0;
    return this;
}

/* the background's CLUT: 256 by 1 at (0, 0x1E0) */
const RECT ST05_BACKGROUND_CLUT_RECT = { 0, 0x1E0, 0x100, 1 };
/* the background's picture: 160 by 116 at (0x240, 0) */
const RECT ST05_BACKGROUND_IMAGE_RECT = { 0x240, 0, 0xA0, 0x74 };
const VECTOR ST05_LIGHT_DIRECTION = { 0, -0x800, 0x400, 0 };
const VECTOR ST05_LIGHT_COLOR = { 0x1000, 0x800, 0x400, 0 };

/* The six ordered pairs of sites for an eruption's two hits. */
const VECTOR ST05_ERUPTION_POINTS[6][2] = {
    { { -0x580, 0x100, 0, 0 }, { 0x20, 0x100, 0, 0 } },
    { { 0x20, 0x100, 0, 0 }, { -0x580, 0x100, 0, 0 } },
    { { 0x20, 0x100, 0, 0 }, { 0x840, 0x100, 0, 0 } },
    { { 0x840, 0x100, 0, 0 }, { 0x20, 0x100, 0, 0 } },
    { { -0x580, 0x100, 0, 0 }, { 0x840, 0x100, 0, 0 } },
    { { 0x840, 0x100, 0, 0 }, { -0x580, 0x100, 0, 0 } },
};

/* projected for the scenery's screen height */
const SVECTOR ST05_SCENERY_POINT = { 0x300, 0x80, 0x1400, 0 };

/* The stage's destructor: stops its sound, destroys its sprites (each array from the last), unlinks its collision
 * link from COLLISION_LINKS, then Fight's destructor. */
void StageVolcano_destroy(StageVolcano *this, s32 flags) {
    ListNode *node;

    this->base.vtable = STAGE_VOLCANO_VTABLE;
    st05_stopSound(this);
    /* g++'s destructor of a member array, written out: the match depends on its test of the array's address and on
     * the walk from the end, compared with the array each step. */
    if (this->swayingSprites != NULL) {
        St05SwayingSprite *sprite = this->swayingSprites + 3;

        while (this->swayingSprites != sprite) {
            sprite--;
            spriteDestroy(&sprite->base.sprite, DESTROY_BASES);
        }
    }
    if (this->backdropSprites != NULL) {
        St05OffsetSprite *sprite = this->backdropSprites + 5;

        while (this->backdropSprites != sprite) {
            sprite--;
            spriteDestroy(&sprite->sprite, DESTROY_BASES);
        }
    }
    spriteDestroy(&this->backdropGlow, DESTROY_BASES);
    spriteDestroy(&this->backdrop, DESTROY_BASES);
    /* listRemove(&this->collisionLink.link), in the access order of StageShrine_destroy's */
    node = &this->collisionLink.link;
    this->collisionLink.link.next->prev = this->collisionLink.link.prev;
    node->prev->next = this->collisionLink.link.next;
    this->collisionLink.link.next = node;
    this->collisionLink.link.prev = node;
    Fight_destroy(&this->base, flags);
}

/* The lava under the arena (St05Lava_init, virtual table ST05_LAVA_VTABLE; StageVolcano_startRound), whose surface
 * st05_burnFighter burns: a 14x10 grid of vertices at y 0xC0 that the tick waves, the colour tint of each vertex,
 * then the handle of ST05_SOUND_LAVA. A tint is a GridVertex too: vx and vy are the vertex's wave offset at a smaller
 * scale (set by the tick), pad its shade; the draw (St05Lava_draw) pulls the corner's uv in by vx and vy and colours
 * it a grey of the shade. */
typedef struct St05Lava {
    /* 0x000 */ Entity entity;
    /* 0x018 */ GridVertex vertices[14][10];
    /* 0x478 */ GridVertex tints[14][10];
    /* 0x8D8 */ u32 sound; /* soundControlPlaySound's handle */
    /* 0x8DC */ s32 frame; /* counts the ticks: the waves' phase, and the CLUT's on odd frames */
} St05Lava; /* size 0x8E0 */

/* the background's picture, the stage's lights and item spawn points, in its .rodata */
extern const ItemSpawnPoint ST05_ITEM_SPAWN_POINTS[];

St05Lava *St05Lava_init(St05Lava *this);

/* The stage's round start: Fight_startRound, its own state cleared and the sound stopped, the background picture, the
 * lights (directions 1 and 2 from above, colours 1 and 2 orange), Fight_setBounds's bounds, the St05Lava_init entity
 * and createItemSpawner's entity. */
void StageVolcano_startRound(StageVolcano *this) {
    TIM_IMAGE tim;
    Camera *camera;

    Fight_startRound(&this->base);
    this->eruptionPoints[0].vx = 0;
    this->eruptionPoints[0].vy = 0;
    this->eruptionPoints[0].vz = 0;
    this->eruptionPoints[0].pad = 0;
    this->eruptionPoints[1].vx = 0;
    this->eruptionPoints[1].vy = 0;
    this->eruptionPoints[1].vz = 0;
    this->eruptionPoints[1].pad = 0;
    this->erupting = 0;
    this->eruptionTime = 0;
    this->frames = 0;
    this->riseBoost = 0;
    st05_stopSound(this);
    this->glowRed = 0;
    this->glowGreen = 0;
    this->unkDB6 = 0;
    tim.mode = 9; /* 8-bit, with a CLUT */
    tim.crect = (RECT *)&ST05_BACKGROUND_CLUT_RECT; /* TIM_IMAGE takes its rects as non-const */
    tim.prect = (RECT *)&ST05_BACKGROUND_IMAGE_RECT;
    spriteSetTim(&this->base.background, &tim, 0);
    camera = Fight_getCamera(&this->base);
    cameraSetLightDirection1(camera, &ST05_LIGHT_DIRECTION);
    cameraSetLightDirection2(camera, &ST05_LIGHT_DIRECTION);
    cameraSetLightColor1(camera, &ST05_LIGHT_COLOR);
    cameraSetLightColor2(camera, &ST05_LIGHT_COLOR);
    Fight_setBounds(&this->base, -0xF00, 0xFC0, -0x1B00, 0x200, 0);
    Fight_addStageEntity(&this->base, (Entity *)St05Lava_init(entityOperatorNew(sizeof(St05Lava))));
    createItemSpawner(&this->base, ST05_ITEM_SPAWN_POINTS, 3);
}

void StageVolcano_tickScenery(StageVolcano *this);
struct St05EruptionHit *St05EruptionHit_init(struct St05EruptionHit *this, Fight *stage, Vec3 *position);
struct St05Ember *St05Ember_init(struct St05Ember *this);
void st05_startSound(StageVolcano *this);
void st05_shakeCamera(StageVolcano *this);
void st05_swaySprites(s32 stage);

static inline s16 st05_getCos(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].cos;
}

static inline void st05_setEruptionPoint(StageVolcano *this, s32 i, const VECTOR *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;

    this->eruptionPoints[i].vx = x;
    this->eruptionPoints[i].vy = y;
    this->eruptionPoints[i].vz = z;
}

static inline void st05_setGlow(u8 *glow, s32 red, s32 green) {
    glow[0] = red;
    glow[1] = green;
}

void StageVolcano_tickScenery(StageVolcano *this) {
    u8 *glow;

    Fight_tickScenery(&this->base);
    if (Fight_isPlayHeld(&this->base)) {
        return;
    }
    glow = &this->glowRed;
    if (this->erupting == 0) {
        if (this->glowGreen != 0) {
            this->glowGreen -= 2;
        } else if (glow[0] != 0) {
            glow[0] -= 4;
        }
        if (glow[0] == 0 && (Fight_random(&this->base) & 0x1FF) == 0) {
            s32 pair = Fight_random(&this->base) % 6;

            st05_setEruptionPoint(this, 0, &ST05_ERUPTION_POINTS[pair][0]);
            st05_setEruptionPoint(this, 1, &ST05_ERUPTION_POINTS[pair][1]);
            this->erupting = 1;
            this->eruptionTime = 0;
            st05_startSound(this);
        }
    } else {
        this->riseBoost = 8 - (st05_getCos(this->eruptionTime) >> 9);
        if (this->eruptionTime <= 0x100) {
            this->glowRed = this->glowGreen = this->eruptionTime >> 1;
        } else {
            this->glowGreen -= 0x10;
        }
        if (this->eruptionTime == 0x400) {
            Fight_addStageEntity(&this->base, NEW_ENTITY(0x94, St05EruptionHit_init, &this->base,
                                                         (Vec3 *)&this->eruptionPoints[0]));
        }
        if (this->eruptionTime == 0xA00) {
            Fight_addStageEntity(&this->base, NEW_ENTITY(0x94, St05EruptionHit_init, &this->base,
                                                         (Vec3 *)&this->eruptionPoints[1]));
        }
        if (this->eruptionTime >= 0x1000) {
            this->riseBoost = 0;
            this->erupting = 0;
            st05_setGlow(glow, 0x80, 0x80);
            st05_stopSound(this);
        }
        this->eruptionTime += 8;
    }
    if ((this->frames & 3) == 0) {
        Fight_addStageEntity(&this->base, NEW_ENTITY(0x70, St05Ember_init));
    }
    st05_shakeCamera(this);
    st05_swaySprites((s32)this);
    this->frames++;
}

/* the stage's steps for one fighter */
void st05_clampFighterX(StageVolcano *this, Fighter *fighter);
void st05_burnFighter(StageVolcano *this, Fighter *fighter);

/* The stage's override of Fight_tick: the base tick, then for each side st05_clampFighterX and, unless
 * Fight_isPlayHeld or Fight_isRoundOver holds, st05_burnFighter. */
void StageVolcano_tick(StageVolcano *this) {
    s32 held;
    s32 side;
    Fighter *fighter;

    Fight_tick(&this->base);
    held = 0;
    if (Fight_isPlayHeld(&this->base)) {
        held = 1;
    } else if (Fight_isRoundOver(&this->base)) {
        held = 1;
    }
    for (side = 0; side < 2; side++) {
        fighter = Fight_getFighter(&this->base, side);
        st05_clampFighterX(this, fighter);
        if (!held) {
            st05_burnFighter(this, fighter);
        }
    }
}

/* Keeps a fighter's x within -0xE00..0xF00 (gcc folds the in-range test into one unsigned compare).
 * The match depends on the clamp testing the low bound first, with the high one inside it. */
void st05_clampFighterX(StageVolcano *this, Fighter *fighter) {
    Vec3 position;
    s32 x;

    Fighter_getPosition(fighter, &position);
    x = position.vx;
    if (x >= -0xE00 && x <= 0xF00) {
        return;
    }
    if (x >= -0xE00) {
        if (x > 0xF00) {
            x = 0xF00;
        }
    } else {
        x = -0xE00;
    }
    position.vx = x;
    Fighter_setPosition(fighter, &position);
}

/* A quad whose size closes toward its target while its alpha falls (St05Fade_init, virtual table
 * ST05_FADE_VTABLE). */
typedef struct St05Fade {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ u8 unk24[4];
    /* 0x28 */ s32 halfWidth; /* the quad spans -halfWidth to halfWidth in x */
    /* 0x2C */ s32 height;    /* and -height to height / 4 in y */
    /* 0x30 */ s32 targetHalfWidth;
    /* 0x34 */ s32 targetHeight;
    /* 0x38 */ s32 brightness; /* 0xFF at construction, 0x18 less each tick */
} St05Fade;

St05Fade *St05Fade_init(St05Fade *this, Vec3 *position, s32 targetHalfWidth, s32 targetHeight);
s32 st05_getBurnDamage(Fighter *fighter);

/* The lava: a fighter below y 0x80 is burnt. Every fourth frame an St05Fade rises at his x (z -0x80), sized by his
 * height; his velocity is pushed back (an eighth in x, half in y), his side takes st05_getBurnDamage's damage, he is
 * held in clip 0xD and, unless his last y was below 0x8000, takes a hit. */
void st05_burnFighter(StageVolcano *this, Fighter *fighter) {
    Vec3 position;
    Vec3 push;
    s32 height;

    Fighter_getPosition(fighter, &position);
    if (position.vy <= 0x80) {
        return;
    }
    if ((this->frames & 3) == 0) {
        height = Fighter_getParams(fighter)->height;
        position.vz = -0x80;
        Fight_addEntity(&this->base, NEW_ENTITY(sizeof(St05Fade), St05Fade_init, &position, height * 3, height * 5));
    }
    push.vx = -fighter->velocity.vx >> 3;
    push.vy = -fighter->velocity.vy >> 1;
    push.vz = 0;
    BattleSide_takeDamage(Fighter_getBattleSide(fighter), st05_getBurnDamage(fighter));
    /* The match depends on adding the push as vecAddInPlace does: the three force words read first. */
    {
        s32 x = fighter->force.vx;
        s32 y = fighter->force.vy;
        s32 z = fighter->force.vz;

        x += push.vx;
        y += push.vy;
        z += push.vz;
        fighter->force.vx = x;
        fighter->force.vy = y;
        fighter->force.vz = z;
    }
    Fighter_hold(fighter, 1);
    Fighter_setClip(fighter, 0xD, 0, 0);
    if ((fighter->lastPosition.vy >> 8) <= 0x80) {
        Fighter_takeHit(fighter, 0x1000000, (Vec3 *)&ZERO_VECTOR, 0);
    }
}

/* A value by bits 8-9 of 0x0 of the character's table (Fighter_getParams): 0xC0, 0x40, 0x80 or 0x100. */
s32 st05_getBurnDamage(Fighter *fighter) {
    switch (Fighter_getParams(fighter)->flags & 0x300) {
    case 0x000:
        return 0xC0;
    case 0x100:
        return 0x40;
    case 0x200:
        return 0x80;
    case 0x300:
        return 0x100;
    }
    return 0xC0;
}

/* The stage's override of Fight_isFallen: whether a
 * fighter's position (Fight_catchFalls passes it) has a y greater than 0x400. */
s32 StageVolcano_isFallen(StageVolcano *this, Vec3 *position) {
    return position->vy > 0x400;
}

/* The stage's override of Fight_drawWorld: the base's, then the stage's own part (st05_drawScenery). */
void StageVolcano_drawWorld(void *this) {
    Fight_drawWorld(this);
    st05_drawScenery(this);
}

void StageVolcano_lightFighter(StageVolcano *this, Fighter *fighter);
static inline s32 st05_clampBetween(s32 value, s32 low, const s32 high) {
    if (value < low) {
        value = low;
    } else if (value > high) {
        value = high;
    }
    return value;
}
static inline s32 st05_dim(s32 value, s32 level) {
    return value - ((value * level) >> 12);
}
void StageVolcano_lightFighter(StageVolcano *this, Fighter *fighter) {
    s32 wave;
    s32 level;
    s32 x;
    VECTOR color;
    VECTOR light;
    VECTOR back;
    VECTOR direction;

    Fight_lightFighter(&this->base, fighter);
    if (Fight_isContinueShown(&this->base)) {
        return;
    }
    wave = COS_SIN_TABLE[(this->frames << 6) & 0xFFF].sin >> 2;
    level = -fighter->position.vy >> 7;
    x = fighter->position.vx >> 8;
    x = x < -0x1000 ? -0x1000 : x > 0x1000 ? 0x1000 : x;
    level = level < 0 ? 0 : level > 0x1000 ? 0x1000 : level;
    memset(&color, 0, sizeof(color));
    color.vx = level;
    color.vy = level;
    color.vz = level;
    memset(&light, 0, sizeof(light));
    light.vx = st05_dim(0x1000, level);
    light.vy = st05_dim(wave + 0xC00, level);
    light.vz = st05_dim(wave + 0x600, level);
    memset(&back, 0, sizeof(back));
    back.vx = 0x800;
    back.vy = (level >> 2) + 0x400;
    back.vz = level >> 1;
    memset(&direction, 0, sizeof(direction));
    direction.vx = x;
    direction.vy = -0x400;
    direction.vz = 0x400;
    lightsSetColor0(&fighter->lights, &color);
    lightsSetColor1(&fighter->lights, &light);
    lightsSetColor2(&fighter->lights, &light);
    lightsSetBackColor(&fighter->lights, &back);
    lightsSetDirection1(&fighter->lights, &direction);
    lightsSetDirection2(&fighter->lights, &direction);
}

/* The stage's override of Fight_updateCamera: the base update, then keeps the eye at y -0x300 or above it (lower
 * y), copying it into the LookAt when it moves it. The match depends on the eye read into locals before the copy
 * (the LookAt's stores could alias the stage, so a direct copy interleaves the loads). */
void StageVolcano_updateCamera(StageVolcano *this) {
    LookAt *lookAt;
    s32 x;
    s32 y;
    s32 z;

    Fight_updateCamera(&this->base);
    if (this->base.eye.vy > -0x300) {
        this->base.eye.vy = -0x300;
        lookAt = Fight_getLookAt(&this->base);
        lookAt->dirty = 1;
        x = this->base.eye.vx;
        y = this->base.eye.vy;
        z = this->base.eye.vz;
        lookAt->eye.vx = x;
        lookAt->eye.vy = y;
        lookAt->eye.vz = z;
    }
}

/* Shakes the camera: with riseBoost not 0, adds a Vec3 of Fight_random % riseBoost in x and in y (z 0) to the target.
 * The match depends on the whole Vec3 added, z included, through locals (the target's three loads, then the sums). */
void st05_shakeCamera(StageVolcano *this) {
    if (this->riseBoost != 0) {
        Vec3 offset;
        s32 boost = this->riseBoost;
        s32 dx = (s32)Fight_random(&this->base) % boost;
        s32 dy = (s32)Fight_random(&this->base) % boost;
        s32 x = this->base.target.vx;
        s32 y = this->base.target.vy;
        s32 z = this->base.target.vz;

        offset.vx = dx;
        offset.vy = dy;
        offset.vz = 0;
        x += offset.vx;
        y += offset.vy;
        z += offset.vz;
        this->base.target.vx = x;
        this->base.target.vy = y;
        this->base.target.vz = z;
    }
}

/* Puts each of swayingSprites's three sprites at its home plus its sway scaled by the sine of (i << 10) +
 * (frames << 5) + 0x10 (COS_SIN_TABLE), z 0. That point also goes to a local Vec3 that nothing reads, as in the
 * game's stack frame. The match depends on the stage taken as an s32 (for all the compiler knows, its frames may then
 * overlap the local, which gives the game's order), on the offset's own pointer (the loop steps it, not the sprite)
 * and on the order of the stores. */
void st05_swaySprites(s32 stage) {
    s32 i;

    for (i = 0; i < 3; i++) {
        St05SwayingSprite *sprite = &((StageVolcano *)stage)->swayingSprites[i];
        VECTOR *offset = &sprite->base.offset;
        s32 swayX = sprite->sway.vx;
        s32 swayY = sprite->sway.vy;
        s32 sine = COS_SIN_TABLE[((i << 10) + (((StageVolcano *)stage)->frames << 5) + 0x10) & 0xFFF].sin;
        s32 x = sprite->home.vx + ((swayX * sine) >> 12);
        s32 y = sprite->home.vy + ((swayY * sine) >> 12);
        Vec3 point;

        point.vz = 0;
        offset->vx = x;
        offset->vz = 0;
        offset->vy = y;
        point.vx = x;
        point.vy = y;
    }
}

void st05_drawBackdrop(StageVolcano *this, u_long *ot, s32 y);
void func_800D4E04(StageVolcano *this, u_long *ot, s32 y);
void st05_loadPulsingCluts(StageVolcano *this);
void st05_drawBackdropSprites(StageVolcano *this, u_long *ot, s32 y);
void st05_drawRedGlow(StageVolcano *this, u_long *ot, s32 y);

/* The stage's own part of the world's draw: the scenery's screen height is ST05_SCENERY_POINT's projection, and 0xA0
 * above it st05_drawBackdrop's backdrop, func_800D4E04, the pulsing CLUTs and the backdrop sprites are drawn into the
 * camera's first-drawn slot, over a dark orange band from y 0x74 to the screen's bottom; then the red glow, at the
 * scenery's height, into its last-drawn slot. */
void st05_drawScenery(StageVolcano *this) {
    Camera *camera;
    u_long *ot;
    long screen;
    long depth;
    long flag;
    s16 sceneryY;
    s16 backdropY;
    POLY_G4 *band;

    camera = Fight_getCamera(&this->base);
    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.firstDrawn;
    RotTransPers((SVECTOR *)&ST05_SCENERY_POINT, &screen, &depth, &flag); /* PsyQ takes it as non-const */
    /* The match depends on the projection kept as RotTransPers' long and read through a DVECTOR (lhu, then the sign
     * extension). */
    sceneryY = ((DVECTOR *)&screen)->vy;
    backdropY = sceneryY - 0xA0;
    st05_drawBackdrop(this, ot, backdropY);
    func_800D4E04(this, ot, backdropY);
    st05_loadPulsingCluts(this);
    st05_drawBackdropSprites(this, ot, backdropY);
    band = allocPolyG4();
    setRGB0(band, 0x40, 0x28, 0x20);
    setRGB1(band, 0x40, 0x28, 0x28);
    setRGB2(band, 0, 0, 0);
    setRGB3(band, 0, 0, 0);
    setXY4(band, 0, 0x74, SCREEN_WIDTH, 0x74, 0, SCREEN_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT);
    AddPrim(ot, band);
    st05_drawRedGlow(this, camera->ot.lastDrawn, sceneryY);
}

/* Draws the backdrop at the scenery's screen height y: backdropGlow (tinted by the glow) 0x1F below backdrop, then a
 * dark red tile from 0x7B below y down to the bottom of the screen. */
void st05_drawBackdrop(StageVolcano *this, u_long *ot, s32 y) {
    TILE *tile;
    s32 top;

    this->backdropGlow.y = y + 0x1F;
    this->backdropGlow.color = this->glowRed | (this->glowGreen << 8);
    this->backdrop.y = y;
    PRIM_BUFFER_FREE = spriteDraw(&this->backdrop, spriteDraw(&this->backdropGlow, PRIM_BUFFER_FREE, ot), ot);
    top = y + 0x7B;
    tile = allocTile();
    setRGB0(tile, 8, 0, 0);
    setXY0(tile, 0, top);
    setWH(tile, 0x140, 0x100 - top);
    AddPrim(ot, tile);
}

typedef struct St05BackdropLine {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 width;
    /* 0x6 */ s16 step;
} St05BackdropLine;

/* Two pairs of lines that light up in opposite directions on the backdrop. */
const St05BackdropLine D_800D3A7C[4] = {
    { 0x75, 0x59, 6, 1 },
    { 0x75, 0x5C, 6, -1 },
    { 0xEF, 0x49, 0x13, 1 },
    { 0xEF, 0x4A, 0x13, -1 },
};

static inline const St05BackdropLine *getLine(const St05BackdropLine *lines, s32 i) {
    return lines + i;
}

void func_800D4E04(StageVolcano *this, u_long *ot, s32 y) {
    s32 i;
    s32 top = y;

    for (i = 0; i < 4; i++) {
        const St05BackdropLine *line = getLine(D_800D3A7C, i);
        s16 progress = (this->frames >> 2) % line->width;
        s16 left = line->x;
        s16 right = left + line->width;
        s16 lineY = line->y + top;
        LINE_G2 *head = allocLineG2();
        LINE_G2 *tail = allocLineG2();
        s32 level;

        setRGB0(head, 0, 0, 0);
        setRGB0(tail, 0, 0, 0);
        level = (line->width - progress) * 0xF0 / line->width;
        if (i & 2) {
            setRGB1(head, 0, 0xF0, 0xFF);
            setRGB1(tail, 0, level, level);
        } else {
            setRGB1(head, 0xFF, 0xF0, 0);
            setRGB1(tail, level, level, 0);
        }
        if (line->step > 0) {
            s16 middle = left + progress;

            setXY2(head, left, lineY, middle, lineY);
            setXY2(tail, middle, lineY, right, lineY);
        } else {
            s16 middle = right - progress;

            setXY2(head, right, lineY, middle, lineY);
            setXY2(tail, middle, lineY, left, lineY);
        }
        AddPrim(ot, head);
        AddPrim(ot, tail);
    }
}

const RECT ST05_PULSING_CLUT_RECTS[5] = {
    { 0x20D, 0xE8, 3, 1 },
    { 0x20D, 0xE9, 3, 1 },
    { 0x20E, 0xEA, 2, 1 },
    { 0x20D, 0xEB, 3, 1 },
    { 0x20D, 0xE7, 3, 1 },
};

void func_800D4FFC(void) {
}

/* the CLUT rectangles st05_loadPulsingCluts loads: each takes the last `w` of its three pulsing colours */

/* Loads three pulsing colours into the CLUT rectangles ST05_PULSING_CLUT_RECTS: levels 1 to 31 of the sine of
 * frames << 6 at thirds of a turn apart, as cyan, yellow and red, each rectangle taking the last `w` of them. The
 * match depends on the end pointer read into a local, as in St03PaletteLoad_draw. */
void st05_loadPulsingCluts(StageVolcano *this) {
    u_long *ot = Fight_getCamera(&this->base)->ot.firstDrawn;
    u16 colors[3];
    s32 levels[3];
    s32 angle;
    s32 i;
    const RECT *rect;
    const RECT *end;

    memset(colors, 0, sizeof(colors));
    angle = this->frames << 6;
    for (i = 0; i < 3; i++) {
        levels[i] = ((COS_SIN_TABLE[angle & 0xFFF].sin * 15) >> 12) + 16;
        angle -= 0x555;
    }
    colors[0] = (levels[0] << 5) | (levels[0] << 10);
    colors[1] = levels[1] | (levels[1] << 5);
    colors[2] = levels[2];
    rect = ST05_PULSING_CLUT_RECTS;
    end = rect + 5;
    do {
        DR_LOAD *prim = allocDrLoad(rect);
        u16 *dst = (u16 *)prim->p;

        for (i = 3 - rect->w; i < 3; i++) {
            *dst++ = colors[i];
        }
        AddPrim(ot, prim);
        rect++;
    } while (rect != end);
}

/* Draws the backdrop's sprites at the scenery's screen height y: each one at its offset, the swaying ones first. */
void st05_drawBackdropSprites(StageVolcano *this, u_long *ot, s32 y) {
    u8 *prims = PRIM_BUFFER_FREE;
    St05OffsetSprite *sprite;
    VECTOR offset;
    s32 i;

    for (i = 0; i < 3; i++) {
        sprite = &this->swayingSprites[i].base;
        offset = sprite->offset;
        sprite->sprite.x = offset.vx;
        sprite->sprite.y = offset.vy + y;
        prims = spriteDraw(&sprite->sprite, prims, ot);
    }
    for (i = 0; i < 5; i++) {
        sprite = &this->backdropSprites[i];
        offset = sprite->offset;
        sprite->sprite.x = offset.vx;
        sprite->sprite.y = offset.vy + y;
        prims = spriteDraw(&sprite->sprite, prims, ot);
    }
    PRIM_BUFFER_FREE = prims;
}

/* Adds a red glow over the bottom of the screen: a quad, black at its top and red at its bottom, added to the screen
 * (semi-transparent, abr 1), its top 0x28 above the scenery's screen height y, bobbing with the scenery's frames,
 * down to the screen's bottom and at least 0xB4 high. */
void st05_drawRedGlow(StageVolcano *this, u_long *ot, s32 y) {
    DR_MODE *mode;
    POLY_G4 *quad;
    s32 top;
    s32 height;

    top = y - (COS_SIN_TABLE[(this->frames << 6) & 0xFFF].sin >> 8) - 0x28;
    height = SCREEN_HEIGHT - top;
    if (height < 0xB4) {
        height = 0xB4;
    }
    mode = allocDrMode(getTPage(0, 1, 512, 0), NULL);
    quad = allocPolyG4();
    setSemiTrans(quad, 1);
    setRGB0(quad, 0, 0, 0);
    setRGB1(quad, 0, 0, 0);
    setRGB2(quad, 0x80, 0, 0);
    setRGB3(quad, 0x80, 0, 0);
    setXY4(quad, 0, top, SCREEN_WIDTH, top, 0, top + height, SCREEN_WIDTH, top + height);
    AddPrim(ot, quad);
    AddPrim(ot, mode);
}

/* Starts ST05_SOUND_ERUPTION into the stage's sound, unless one is playing there. */
void st05_startSound(StageVolcano *this) {
    if (this->sound == 0) {
        this->sound = soundControlPlaySound(&SOUND_CONTROL, ST05_SOUND_ERUPTION, 0);
    }
}

/* Stops the stage's sound, if there is one. */
void st05_stopSound(StageVolcano *this) {
    if (this->sound != 0) {
        stopSound(this->sound);
        this->sound = 0;
    }
}

extern const EntityVtableData ST05_LAVA_VTABLE;

/* Constructs an St05Lava: the inner rows shade from 200 at column 0 down to 0 at column 9, the first and last
 * rows unshaded; then starts ST05_SOUND_LAVA. */
St05Lava *St05Lava_init(St05Lava *this) {
    s32 row;
    s32 column;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST05_LAVA_VTABLE.entries;
    for (row = 1; row < 13; row++) {
        for (column = 0; column < 10; column++) {
            this->tints[row][column].pad = (0x708 - column * 0xC8) / 9; /* the shade */
        }
    }
    for (column = 0; column < 10; column++) {
        this->tints[0][column].pad = 0;
        this->tints[13][column].pad = 0;
    }
    this->sound = soundControlPlaySound(&SOUND_CONTROL, ST05_SOUND_LAVA, 0);
    this->frame = 0;
    return this;
}

/* St05Lava's destructor: stops its sound. */
void St05Lava_destroy(St05Lava *this, s32 flags) {
    this->entity.vtable = &ST05_LAVA_VTABLE.entries;
    stopSound(this->sound);
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A grid point's length, which is its distance from the grid's center. The match depends on reading it through this
 * inline: its pointer parameter keeps &point in one saved register for the whole loop. */
static inline s32 distanceFromCenter(VECTOR *point) {
    return vecGetLength12(point);
}

/* The match depends on the vertex copy going through this inline: the destination parameter keeps the vertices'
 * 0x18 offset as an add of its own instead of folding it into the stores. */
static inline void copyGridVertex(GridVertex *dst, GridVertex *src) {
    *dst = *src;
}

/* the grid's CLUT: 16 by 1 at (512, 255) */
const RECT ST05_LAVA_CLUT_RECT = { 0x200, 0xFF, 0x10, 1 };
/* a ramp from red to yellow and back that the grid's CLUT cycles through */
const u16 ST05_LAVA_CLUT_RAMP[32] = {
    5, 9, 0xE, 0x12, 0x16, 0x1B, 0x1F, 0x7F,
    0xFF, 0x15F, 0x1DF, 0x23F, 0x2BF, 0x31F, 0x39F, 0x3FF,
    0x3FF, 0x39F, 0x31F, 0x2BF, 0x23F, 0x1DF, 0x15F, 0xFF,
    0x7F, 0x1F, 0x1B, 0x16, 0x12, 0xE, 9, 5,
};

/* St05Lava's tick: each vertex of the 14 by 10 grid (x from -0x1080 by 0x29D, z from -0x980 by 0x31C, y 0xC0)
 * moves along a wave of its distance from the center: x by cos >> 5, y up and z by sin >> 6, and its tint takes
 * cos >> 9 and sin >> 9; then the frame counts. The match depends on x and z stepped in the for headers and on the
 * distance's phase computed in a statement before the frame's: sched1 then places the frame load one insn after the
 * vertex address's temporary dies, so local-alloc gives both the same register. */
void St05Lava_tick(St05Lava *this) {
    VECTOR point;
    GridVertex vertex;
    s32 row;
    s32 column;
    s32 x;
    s32 z;
    s32 distancePhase;
    s32 angle;
    s16 cos;
    s16 sin;

    for (x = -0x1080, row = 0; row < 14; row++, x += 0x29D) {
        for (z = -0x980, column = 0; column < 10; column++, z += 0x31C) {
            point.vx = x;
            point.vy = 0xC0;
            point.vz = z;
            distancePhase = distanceFromCenter(&point) * 2;
            angle = ((this->frame << 4) + distancePhase) & 0xFFF;
            cos = COS_SIN_TABLE[angle].cos;
            sin = COS_SIN_TABLE[angle].sin;
            vertex.vx = point.vx + (cos >> 5);
            vertex.vy = point.vy - (sin >> 6);
            vertex.vz = point.vz + (sin >> 6);
            copyGridVertex(&this->vertices[row][column], &vertex);
            this->tints[row][column].vx = cos >> 9;
            this->tints[row][column].vy = sin >> 9;
        }
    }
    this->frame++;
}


/* St05Lava's draw: the 13 by 9 Gouraud quads between the grid's vertices, each corner's uv pulled in by its
 * tint's wave offset and its colour a grey of its shade, with the 4-bit picture of page x 512 and the CLUT
 * ST05_LAVA_CLUT_RECT; on odd frames, also loads 16 colours of ST05_LAVA_CLUT_RAMP from frame / 2 into that CLUT.
 * The match depends on the camera taken as an s32 and copied (the game spills the copy to its own slot), on the
 * tint pointers set first in the body (the loop then sets up their one induction pointer after the corners') and
 * on the CLUT's colours indexed (a walking pointer is set up before the ramp's address). */
void St05Lava_draw(St05Lava *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    u_long *ot;
    s32 zShift;
    u8 *packet;
    PolyGT4Shape shape;
    s32 row;
    s32 column;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    shape.flags = 0;
    shape.tpage = getTPage(0, 0, 512, 0);
    shape.clut = getClut(ST05_LAVA_CLUT_RECT.x, ST05_LAVA_CLUT_RECT.y);
    for (row = 0; row < 13; row++) {
        for (column = 0; column < 9; column++) {
            GridVertex *tint0 = &this->tints[row][column];
            GridVertex *tint1 = &this->tints[row + 1][column];
            GridVertex *tint2 = &this->tints[row][column + 1];
            GridVertex *tint3 = &this->tints[row + 1][column + 1];
            u8 shade0, shade1, shade2, shade3;

            /* buildPolyGT4 reads a corner's vx, vy and vz: a GridVertex is laid out as an SVECTOR */
            shape.corners[0] = (SVECTOR *)&this->vertices[row][column];
            shape.corners[1] = (SVECTOR *)&this->vertices[row + 1][column];
            shape.corners[2] = (SVECTOR *)&this->vertices[row][column + 1];
            shape.corners[3] = (SVECTOR *)&this->vertices[row + 1][column + 1];
            shape.u0 = 8 - tint0->vx;
            shape.v0 = 8 - tint0->vy;
            shape.u1 = 0x37 - tint1->vx;
            shape.v1 = 8 - tint1->vy;
            shape.u2 = 8 - tint2->vx;
            shape.v2 = 0x37 - tint2->vy;
            shape.u3 = 0x37 - tint3->vx;
            shape.v3 = 0x37 - tint3->vy;
            shade0 = tint0->pad;
            shade1 = tint1->pad;
            shade2 = tint2->pad;
            shade3 = tint3->pad;
            shape.colors[0] = shade0 | (shade0 << 8) | (shade0 << 16);
            shape.colors[1] = shade1 | (shade1 << 8) | (shade1 << 16);
            shape.colors[2] = shade2 | (shade2 << 8) | (shade2 << 16);
            shape.colors[3] = shade3 | (shade3 << 8) | (shade3 << 16);
            packet = buildPolyGT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
    if (this->frame & 1) {
        DR_LOAD *load = allocDrLoad(&ST05_LAVA_CLUT_RECT);
        s32 i;

        for (i = 0; i < 16; i++) {
            ((u16 *)load->p)[i] = ST05_LAVA_CLUT_RAMP[((this->frame >> 1) + i) & 0x1F];
        }
        AddPrim(camera->ot.firstDrawn, load);
    }
}

/* An ember: a rising particle that keeps its last four positions, drawn as a line strip (St05Ember_init, virtual
 * table ST05_EMBER_VTABLE). */
typedef struct St05Ember {
    /* 0x00 */ Entity entity;
    /* 0x18 */ VECTOR positions[4]; /* a ring; current indexes the newest */
    /* 0x58 */ VECTOR velocity;
    /* 0x68 */ s32 current;
    /* 0x6C */ s32 life; /* 128 to 255 at construction, 2 less per tick */
} St05Ember;

extern const EntityVtableData ST05_EMBER_VTABLE;

/* Constructs an ember at a random point of the floor (x 0x80..0x117F, z 0x480..0x127F, y 0), every one of its
 * positions there, at rest, with a life of 128 to 255. The match depends on each random value taken whole and
 * then reduced in a statement of its own. */
St05Ember *St05Ember_init(St05Ember *this) {
    MersenneTwister *random;
    Vec3 start;
    s32 x;
    s32 z;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST05_EMBER_VTABLE.entries;
    random = &RANDOM;
    x = mersenneTwisterGenerate(random);
    x %= 0x1100;
    z = mersenneTwisterGenerate(random);
    z %= 0xE00;
    start.vx = x + 0x80;
    start.vy = 0;
    start.vz = z + 0x480;
    for (i = 0; i < 4; i++) {
        copyVector(&this->positions[i], &start);
    }
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->velocity.pad = 0;
    this->current = 0;
    this->life = (mersenneTwisterGenerate(random) & 0x7F) + 0x80;
    return this;
}

/* St05Ember's tick: the next position is the newest plus the velocity, then the velocity
 * drifts by -3..3 in x and z and its y becomes -(16 + 4 * the stage's riseBoost) minus 0..7; the entity
 * deletes itself when its life runs out. The match depends on the newest position read before the
 * velocity is added, on riseBoost read before the random calls, and on the y's two parts in locals of their
 * own (an inline "- (extra + 0x10)" folds the 0x10 elsewhere). */
void St05Ember_tick(St05Ember *this, StageVolcano *stage) {
    VECTOR *newest;
    VECTOR *position;
    s32 next;
    s32 x;
    s32 y;
    s32 z;
    s32 extra;
    s32 jitter;
    s32 rise;

    newest = &this->positions[this->current];
    next = (this->current + 1) & 3;
    x = newest->vx;
    y = newest->vy;
    z = newest->vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    position = &this->positions[next];
    position->vx = x;
    position->vy = y;
    position->vz = z;
    this->current = next;
    extra = stage->riseBoost * 4;
    this->velocity.vx += (s32)mersenneTwisterGenerate(&RANDOM) % 4;
    jitter = -(mersenneTwisterGenerate(&RANDOM) & 7);
    rise = extra + 0x10;
    this->velocity.vy = jitter - rise;
    this->velocity.vz += (s32)mersenneTwisterGenerate(&RANDOM) % 4;
    this->life -= 2;
    if (this->life <= 0) {
        entityDelete(&this->entity);
    }
}

/* St05Ember's draw: the line strip from the newest position back through the four, additive, its yellow of life
 * fading to two thirds, one third and black. The match depends on the camera taken as an s32 and copied (its loads
 * then stay after the shape's stores), on the corner taken as &corners[i] in the body (one induction pointer), on the
 * index stepped in two statements, and on the packet kept in a local before it is stored. */
void St05Ember_draw(St05Ember *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyG4Shape shape;
    s32 index;
    s32 i;
    u_long *ot;
    u32 shade;
    void *packet;

    gte_loadRotTransTempA1A0(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    index = this->current;
    for (i = 0; i < 4; i++) {
        SVECTOR *corner = &corners[i];
        s16 x = this->positions[index].vx;
        s16 y = this->positions[index].vy;
        s16 z = this->positions[index].vz;

        corner->vx = x;
        corner->vy = y;
        corner->vz = z;
        index--;
        index &= 3;
    }
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.colors[3] = 0;
    shape.flags = SPRITE_SEMI_TRANS | 1;
    shade = this->life;
    shape.colors[0] = shade | ((shade >> 2) << 8);
    shape.colors[1] = (shade * 2 / 3) | (((shade * 2 / 3) >> 2) << 8);
    shape.colors[2] = (shade / 3) | (((shade / 3) >> 2) << 8);
    packet = buildLineG4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
    PRIM_BUFFER_FREE = packet;
}

/* The hit of the stage's shots (St05Hit_init): StageHit's layout, but its slot 0x08 (St05Hit_apply) pushes the
 * touched sphere away from center (its knockback gets 32 times its offset from center in x, 16 times in y) and adds
 * the damage. */
typedef struct St05Hit {
    /* 0x0 */ const VtableEntry *vtable;
    /* 0x4 */ s32 damage;
    /* 0x8 */ Vec3 center;
} St05Hit;

/* A hit of the eruption (St05EruptionHit_init, virtual table ST05_ERUPTION_HIT_VTABLE; StageVolcano_tickScenery makes
 * one at each of eruptionPoints): an St05Hit at a position with its CollisionSphere, which grows and fades; its tick
 * throws St05Debris, St05Fade and St05Shard. */
typedef struct St05EruptionHit {
    /* 0x00 */ Entity entity;
    /* 0x18 */ St05Hit hit; /* centred on the position */
    /* 0x2C */ u8 unk2C[0x30 - 0x2C];
    /* 0x30 */ CollisionSphere sphere; /* in the stage's shapes (Fight_addStageShape) */
    /* 0x78 */ Vec3 position;
    /* 0x84 */ s32 positionPad;
    /* 0x88 */ s32 size;   /* grows towards 0x800, then follows a cosine; the sphere leaves its list under 0x200 */
    /* 0x8C */ s32 state;  /* 0 growing, 1 waiting 120 frames, 2 shrinking */
    /* 0x90 */ s32 frames; /* in the state */
} St05EruptionHit; /* size 0x94 */

extern const EntityVtableData ST05_ERUPTION_HIT_VTABLE;

/* St05EruptionHit's constructor: an St05Hit of damage 0x41001000 centred on the position, its sphere added to the
 * stage's shapes, and ST05_SOUND_ERUPTION_HIT. */
St05EruptionHit *St05EruptionHit_init(St05EruptionHit *this, Fight *stage, Vec3 *position) {
    entityInit(&this->entity, 0x40000);
    this->entity.vtable = &ST05_ERUPTION_HIT_VTABLE.entries;
    this->hit.vtable = ST05_HIT_VTABLE;
    this->hit.damage = 0x41001000;
    CollisionSphere_init(&this->sphere, position, 0, &this->hit);
    Fight_addStageShape(stage, &this->sphere.link);
    /* The match depends on reading each copy's three words before storing any (as vecCopy does), each copy in its
     * own block. */
    {
        s32 x = position->vx;
        s32 y = position->vy;
        s32 z = position->vz;

        this->hit.center.vx = x;
        this->hit.center.vy = y;
        this->hit.center.vz = z;
    }
    this->sphere.entity = &this->entity;
    {
        s32 x = position->vx;
        s32 y = position->vy;
        s32 z = position->vz;

        this->position.vx = x;
        this->position.vy = y;
        this->position.vz = z;
    }
    this->size = 0;
    this->state = 0;
    this->frames = 0;
    soundControlPlaySound(&SOUND_CONTROL, ST05_SOUND_ERUPTION_HIT, 0);
    return this;
}

struct St05Debris *St05Debris_init(struct St05Debris *this, Vec3 *position, Vec3 *velocity);
struct St05Shard *St05Shard_init(struct St05Shard *this, Vec3 *position, s32 angle, s32 growth);

static inline void st05_setVec(Vec3 *vec, s32 x, s32 y, s32 z) {
    vec->vx = x;
    vec->vy = y;
    vec->vz = z;
}

/* St05EruptionHit's tick: grows size, waits 120 frames, then follows the cosine down (the sphere leaves its list
 * under 0x200, the entity goes at 0). The sphere stands half of size above position, a quarter of size its radius, and
 * hits one frame in four. Every 8th frame it throws an St05Debris, every other one shows an St05Fade and every 4th an
 * St05Shard, about position at random. The match depends on the cosine kept in an s16, on the random numbers of the
 * debris's velocity as an inline function's arguments (its remainders then get their own registers), on where in a
 * local of its own, and on the St05Fade's x and z built in steps, x done first. */
void St05EruptionHit_tick(St05EruptionHit *this, s32 arg) {
    Fight *stage = (Fight *)arg;
    MersenneTwister *random = &RANDOM;
    Vec3 *position;
    VECTOR point;

    switch (this->state) {
    case 0:
        this->size += (0x800 - this->size) >> 3;
        if (this->size > 0x7F8) {
            this->state = 1;
        }
        break;
    case 1:
        if (this->frames >= 120) {
            this->frames = 0;
            this->state = 2;
        }
        break;
    case 2: {
        s16 wave = COS_SIN_TABLE[(this->frames << 4) & 0xFFF].cos;

        this->size = (wave >> 2) + 0x400;
        if (this->size < 0x200) {
            /* listRemove(&this->sphere.link) written out, as in St05EruptionHit_destroy */
            ListNode *link = &this->sphere.link;

            this->sphere.link.next->prev = this->sphere.link.prev;
            link->prev->next = this->sphere.link.next;
            this->sphere.link.next = link;
            this->sphere.link.prev = link;
        }
        if (this->size <= 0) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    }
    position = &this->position;
    {
        s32 x = this->position.vx;
        s32 y = this->position.vy;
        s32 z = this->position.vz;
        s32 pad = this->positionPad;

        point.vx = x;
        point.vy = y;
        point.vz = z;
        point.pad = pad;
    }
    point.vy -= this->size >> 1;
    {
        s32 x = point.vx;
        s32 y = point.vy;
        s32 z = point.vz;

        this->sphere.position.vx = x;
        this->sphere.position.vy = y;
        this->sphere.position.vz = z;
    }
    this->sphere.radius = this->size >> 2;
    this->sphere.flags.bits.disabled = (this->frames & 3) != 0;
    if ((this->frames & 7) == 0) {
        Vec3 velocity;
        s32 range = (this->size >> 5) + 0x14;

        st05_setVec(&velocity, (s32)mersenneTwisterGenerate(random) % 8, -(mersenneTwisterGenerate(random) % range),
                    (s32)mersenneTwisterGenerate(random) % 8);
        Fight_addStageEntity(stage, NEW_ENTITY(0x48, St05Debris_init, position, &velocity));
    }
    this->frames++;
    if (this->frames & 1) {
        s32 dx = mersenneTwisterGenerate(random) & 0xFF;
        s32 dz = mersenneTwisterGenerate(random) & 0x1FF;
        Vec3 *where = (Vec3 *)&point;
        s32 x = this->position.vx + dx;
        s32 z;

        x -= 0x80;
        z = this->position.vz + dz;
        z -= 0x100;
        point.vx = x;
        point.vy = 0;
        point.vz = z;
        Fight_addStageEntity(stage, NEW_ENTITY(0x3C, St05Fade_init, where, this->size / 3, this->size));
    }
    if ((this->frames & 3) == 0) {
        s32 dx = mersenneTwisterGenerate(random) & 0x1FF;
        s32 dz = mersenneTwisterGenerate(random) & 0x1FF;
        Vec3 *where = (Vec3 *)&point;
        s32 angle;

        point.vx = this->position.vx + dx - 0x100;
        point.vy = 0;
        point.vz = this->position.vz - dz;
        angle = (mersenneTwisterGenerate(random) & 0x3FF) - 0x200;
        Fight_addStageEntity(stage, NEW_ENTITY(0x38, St05Shard_init, where, angle, this->size >> 3));
    }
}

#define st05_keepReg(r) __asm__("" : "+r"(r))

/* St05Hit's slot 0x08: pushes the touched sphere away from center and adds the damage. The push also goes through a
 * local Vec3 (z 0), as in the game's stack frame. The match depends on the sphere taken as an s32 (the reads of its
 * hit fields then wait for the push's stores), on the offset from center in locals, read whole before the push is
 * stored, and on st05_keepReg between the knockback's sum and its store (the scheduler's order, which gives the
 * damage its registers). */
void St05Hit_apply(St05Hit *this, s32 sphere) {
    CollisionSphere *part = (CollisionSphere *)sphere;
    Vec3 push;
    s32 x = part->hitKnockback.vx;
    s32 y = part->hitKnockback.vy;
    s32 dx = part->position.vx - this->center.vx;
    s32 dy;

    push.vz = 0;
    dy = part->position.vy - this->center.vy;
    push.vx = dx << 5;
    push.vy = dy << 4;
    x += push.vx;
    y += push.vy;
    part->hitDamage += this->damage;
    st05_keepReg(x);
    part->hitKnockback.vx = x;
    part->hitKnockback.vy = y;
}

extern const EntityVtableData ST05_FADE_VTABLE;

/* Constructs an St05Fade at position, growing toward targetHalfWidth and targetHeight; brightness 0xFF.
 * The match depends on reading the three words before storing any, as vecCopy does. */
St05Fade *St05Fade_init(St05Fade *this, Vec3 *position, s32 targetHalfWidth, s32 targetHeight) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST05_FADE_VTABLE.entries;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->halfWidth = 0;
    this->height = 0;
    this->targetHalfWidth = targetHalfWidth;
    this->targetHeight = targetHeight;
    this->brightness = 0xFF;
    return this;
}

/* St05Fade's tick: halfWidth and height close a quarter of their distance to their targets, and brightness falls
 * by 0x18; the entity deletes itself when it runs out. */
void St05Fade_tick(St05Fade *this) {
    this->halfWidth += (this->targetHalfWidth - this->halfWidth) >> 2;
    this->height += (this->targetHeight - this->height) >> 2;
    this->brightness -= 0x18;
    if (this->brightness <= 0) {
        entityDelete(&this->entity);
    }
}

/* Draws the fading flash: a textured rectangle at position with half-width halfWidth, height above and a
 * quarter of height below, faded by brightness. */
void St05Fade_draw(St05Fade *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    Vec3 *pos;
    s32 x, y, z;
    void *packet;
    u_long *ot;
    s32 zShift;
    s16 w, negW;
    s16 h, negH, qH;
    s32 c;

    pos = &this->position;
    packet = PRIM_BUFFER_FREE;
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setModelMatrix(&m.m);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    corners[3].vz = corners[2].vz = corners[1].vz = corners[0].vz = 0;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x60;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.clut = 0x3960;
    shape.tpage = 0x28;
    shape.flags = 9;
    w = (s16)this->halfWidth;
    h = (s16)this->height;
    negW = -w;
    negH = -h;
    qH = h >> 2;
    corners[0].vx = negW;
    corners[0].vy = negH;
    corners[1].vx = w;
    corners[1].vy = negH;
    corners[2].vx = negW;
    corners[2].vy = qH;
    corners[3].vx = w;
    corners[3].vy = qH;
    c = this->brightness;
    shape.color = c | (c << 8) | (c << 16);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* A Gouraud triangle that grows while it fades (St05Shard_init, virtual table ST05_SHARD_VTABLE): its top edge at
 * height above position, turned about z by angle. */
typedef struct St05Shard {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ u8 unk24[4];
    /* 0x28 */ s32 height;
    /* 0x2C */ s32 growth;     /* height's step, losing an eighth of itself each tick */
    /* 0x30 */ s32 angle;      /* about z */
    /* 0x34 */ s32 brightness; /* of the bottom corner: 0xFF, 8 less each tick; deleted at 0 */
} St05Shard;

extern const EntityVtableData ST05_SHARD_VTABLE;

/* Constructs an St05Shard at position, turned by angle, growing by growth; brightness 0xFF.
 * The match depends on reading the three words before storing any, as vecCopy does. */
St05Shard *St05Shard_init(St05Shard *this, Vec3 *position, s32 angle, s32 growth) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST05_SHARD_VTABLE.entries;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->height = 0;
    this->growth = growth;
    this->angle = angle;
    this->brightness = 0xFF;
    return this;
}

/* St05Shard's tick: height grows by growth, which loses an eighth of itself, and brightness falls by 8; the
 * entity deletes itself when brightness runs out. */
void St05Shard_tick(St05Shard *this) {
    this->height += this->growth;
    this->growth += -this->growth >> 3;
    this->brightness -= 8;
    if (this->brightness <= 0) {
        entityDelete(&this->entity);
    }
}

/* The two debris pictures on the texture page, padded to a word boundary. */
const struct {
    /* 0x0 */ struct {
        /* 0x0 */ u8 u;
        /* 0x1 */ u8 v;
        /* 0x2 */ u8 extent; /* side length less one */
    } pictures[2];
    /* 0x6 */ u8 pad[2];
} D_800D3B0C = {
    { { 0x80, 0x30, 0xF }, { 0x80, 0, 0x2F } },
    { 0, 0 },
};

/* St05Shard's draw: turned about z by angle at position, a triangle with its top edge (x -0x40..0x40) at height and
 * its bottom point a quarter of the way up, black at the top and grey by brightness at the bottom, additive, with the
 * picture (0xD0, 0)-(0xDF, 0x1F) of the 4-bit page at x 512 and the CLUT at (512, 254). */
void St05Shard_draw(St05Shard *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    u_long *ot = camera->ot.slots;
    s32 zShift = camera->zShift;
    MATRIX m;
    SVECTOR corners[3];
    PolyGT3Shape shape;
    Vec3 *position;
    s32 x, y, z;
    s16 height;
    s16 top;
    u32 shade;

    matrixInitRotationZ(&m, this->angle);
    position = &this->position;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    m.t[0] = x;
    m.t[1] = y;
    m.t[2] = z;
    setModelMatrix(&m);
    /* The match depends on height read into an s16 (the game's lh) and top kept in one (its sll/sra), and below on
     * the chained zero stores (colors[1] and uv1's v stored first). */
    height = this->height;
    top = -height;
    corners[0].vx = -0x40;
    corners[0].vy = top;
    corners[0].vz = 0;
    corners[1].vx = 0x40;
    corners[1].vy = top;
    corners[1].vz = 0;
    corners[2].vx = 0;
    corners[2].vy = -height >> 2;
    corners[2].vz = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.colors[0] = shape.colors[1] = 0;
    UV_BYTES(shape.uv0)[0] = 0xD0;
    UV_BYTES(shape.uv1)[0] = 0xDF;
    UV_BYTES(shape.uv2)[0] = 0xD7;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = 0x1F;
    shape.clut = getClut(512, 254);
    shape.tpage = getTPage(0, 1, 512, 0);
    shade = this->brightness;
    shape.colors[2] = shade | (shade << 8) | (shade << 16);
    shape.flags = SPRITE_SEMI_TRANS | 1;
    PRIM_BUFFER_FREE = buildPolyGT3(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

/* A piece the eruption throws (St05Debris_init, virtual table ST05_DEBRIS_VTABLE, 0x48 bytes; St05EruptionHit_tick):
 * a sprite of one of two kinds at random, falling, turned and scaled. */
typedef struct St05Debris {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ u8 unk24[4];
    /* 0x28 */ Vec3 velocity;
    /* 0x34 */ u8 unk34[4];
    /* 0x38 */ s32 kind; /* 0 or 1 at random, selecting a picture in D_800D3B0C */
    /* 0x3C */ s16 size; /* four times the picture's extent, at least 0x80 */
    /* 0x3E */ u8 pad3E[2];
    /* 0x40 */ s32 angle; /* random at first; matrixSetRotationZ's in the draw */
    /* 0x44 */ s32 unk44;
} St05Debris;

extern const EntityVtableData ST05_DEBRIS_VTABLE;

/* Constructs an St05Debris at position with velocity (each read whole before it is stored, as vecCopy does), a random
 * kind and its size, and a random angle. */
St05Debris *St05Debris_init(St05Debris *this, Vec3 *position, Vec3 *velocity) {
    s32 kind;
    s32 size;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST05_DEBRIS_VTABLE.entries;
    {
        s32 x = position->vx;
        s32 y = position->vy;
        s32 z = position->vz;

        this->position.vx = x;
        this->position.vy = y;
        this->position.vz = z;
    }
    {
        s32 x = velocity->vx;
        s32 y = velocity->vy;
        s32 z = velocity->vz;

        this->velocity.vx = x;
        this->velocity.vy = y;
        this->velocity.vz = z;
    }
    kind = mersenneTwisterGenerate(&RANDOM) & 1;
    size = D_800D3B0C.pictures[kind].extent * 4;
    this->kind = kind;
    if (size < 0x80) {
        size = 0x80;
    }
    this->size = size;
    this->angle = mersenneTwisterGenerate(&RANDOM);
    this->unk44 = 0;
    return this;
}

/* St05Debris's tick: adds gravity (2) to velocity.vy, moves position, spins angle by its x speed, and deletes itself
 * below y 0x100. */
void St05Debris_tick(St05Debris *this) {
    s32 x = this->position.vx;
    s32 y = this->position.vy;
    s32 z = this->position.vz;
    s32 dx = this->velocity.vx;
    s32 dy = this->velocity.vy + 2;
    s32 dz = this->velocity.vz;

    this->velocity.vy = dy;
    x += dx;
    y += dy;
    z += dz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->angle += dx << 2;
    if (y > 0x100) {
        entityDelete(&this->entity);
    }
}

/* The two debris CLUTs, padded to the first virtual table. */
const u16 D_800D3B14[4] = { 0x3CA0, 0x3C60, 0, 0 };

/* St05Debris's draw: SQUARE_CORNERS turned about z by angle and scaled by size at position, with the kind's picture of
 * the 4-bit page at x 512 and its CLUT. The match depends on both tables being const: the scheduler then moves their
 * loads past the shape's stores. */
void St05Debris_draw(St05Debris *this, Camera *camera) {
    MatrixWords m;
    MATRIX *model = &m.m;
    PolyFT4Shape shape;
    Vec3 *position;
    s32 x, y, z;
    u_long *ot;
    s32 zShift;
    s32 kind;
    s32 u, v, extent;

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
    zShift = camera->zShift;
    matrixSetRotationZ(model, this->angle);
    matrixScale(model, this->size, this->size, this->size);
    setModelMatrix(model);
    shape.flags = 0;
    shape.corners[0] = &SQUARE_CORNERS[0];
    shape.corners[1] = &SQUARE_CORNERS[1];
    shape.corners[2] = &SQUARE_CORNERS[2];
    shape.corners[3] = &SQUARE_CORNERS[3];
    shape.color = 0x8080FF;
    shape.tpage = getTPage(0, 1, 512, 0);
    kind = this->kind;
    u = D_800D3B0C.pictures[kind].u;
    v = D_800D3B0C.pictures[kind].v;
    extent = D_800D3B0C.pictures[kind].extent;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + extent;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + extent;
    shape.clut = D_800D3B14[kind];
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

/* The stage's riseBoost. */
s32 st05_getRiseBoost(StageVolcano *this) {
    return this->riseBoost;
}

/* The destructor of the class of virtual table ST05_HIT_VTABLE: CollisionOwner's, inlined. */
void St05Hit_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Constructs a St05Hit with its damage (virtual table ST05_HIT_VTABLE, derived from CollisionOwner). */
St05Hit *St05Hit_init(St05Hit *this, s32 damage) {
    this->vtable = ST05_HIT_VTABLE;
    this->damage = damage;
    return this;
}

/* Sets the hit's center, reading all three components before writing any (as vecCopy does). */
void St05Hit_setCenter(St05Hit *this, Vec3 *center) {
    s32 x, y, z;

    x = center->vx;
    y = center->vy;
    z = center->vz;
    this->center.vx = x;
    this->center.vy = y;
    this->center.vz = z;
}

/* St05Ember's destructor. */
void St05Ember_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St05EruptionHit's destructor: its member's and its base's inlined, then entityDestroy. */
void St05EruptionHit_destroy(St05EruptionHit *this, s32 flags) {
    ListNode *link;

    this->sphere.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->sphere.link) written out: the match depends on this
     * access order (soundControlDestroy's), as in St04PartHit_destroy */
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

/* St05Fade's destructor. */
void St05Fade_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St05Shard's destructor. */
void St05Shard_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St05Debris's destructor. */
void St05Debris_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* the virtual tables and the data after them, in the object's order */
const EntityVtableData ST05_DEBRIS_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St05Debris_tick),
        VTABLE_ENTRY(0, St05Debris_draw),
        VTABLE_ENTRY(0, St05Debris_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST05_SHARD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St05Shard_tick),
        VTABLE_ENTRY(0, St05Shard_draw),
        VTABLE_ENTRY(0, St05Shard_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST05_FADE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St05Fade_tick),
        VTABLE_ENTRY(0, St05Fade_draw),
        VTABLE_ENTRY(0, St05Fade_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST05_ERUPTION_HIT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St05EruptionHit_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St05EruptionHit_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST05_EMBER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St05Ember_tick),
        VTABLE_ENTRY(0, St05Ember_draw),
        VTABLE_ENTRY(0, St05Ember_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST05_LAVA_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St05Lava_tick),
        VTABLE_ENTRY(0, St05Lava_draw),
        VTABLE_ENTRY(0, St05Lava_destroy),
    },
    VTABLE_END,
};

const VtableEntry ST05_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, St05Hit_apply),
    VTABLE_ENTRY(0, St05Hit_destroy),
    VTABLE_END,
};

const VtableEntry STAGE_VOLCANO_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageVolcano_startRound),
    VTABLE_ENTRY(0, StageVolcano_tick),
    VTABLE_ENTRY(0, Fight_createController),
    VTABLE_ENTRY(0, StageVolcano_tickScenery),
    VTABLE_ENTRY(0, StageVolcano_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, Fight_prepareNextRound),
    VTABLE_ENTRY(0, StageVolcano_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, Fight_createNodeEntity),
    VTABLE_ENTRY(0, StageVolcano_isFallen),
    VTABLE_ENTRY(0, StageVolcano_updateCamera),
    VTABLE_ENTRY(0, StageVolcano_destroy),
    VTABLE_END,
};
const ItemSpawnPoint ST05_ITEM_SPAWN_POINTS[7] = {
    /* flags, kind, x, y, z */
    { 0, -2, -0xB40, -0xB00, 0 },
    { 0, -0xA, 0xC00, -0x980, 0 },
    { 0, -7, -0x540, -0x380, 0 },
    { 0, -3, 0x40, -0x280, 0 },
    { 0, -3, 0x800, -0x280, 0 },
    { 0, -8, 0x180, -0x980, 0 },
    { -1, 0, 0, 0, 0 },
};
