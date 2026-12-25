/* The battle's items: the stage's item spawner, the pickup items and what they give a fighter, their HUD popup
 * and icon, and the item projectile (virtual tables ITEM_PROJECTILE_PIECE_VTABLE to ITEM_SPAWNER_VTABLE). */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "gte.h"
#include "inline_c.h"

struct ItemSpawner *ItemSpawner_init(struct ItemSpawner *this, Fight *scene, const ItemSpawnPoint *spawnPoints,
                                     s32 maxItems);
Flare *ItemEffectFlare_init(Flare *this, Vec3 *pos, s32 size, s32 color);
Entity *Item_init(Entity *entity, struct ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind, Vec3 *position,
                  s32 life);
struct ItemPopup *ItemPopup_init(struct ItemPopup *this, Fighter *fighter, s32 itemKind);
struct ItemEffectIcon *ItemEffectIcon_init(struct ItemEffectIcon *this, Fighter *fighter, s32 itemKind);
struct ItemEffectAura *ItemEffectAura_init(struct ItemEffectAura *this, Fighter *fighter, s32 shrinking, s32 red,
                                          s32 green, s32 blue);
extern const EntityVtableData ITEM_EFFECT_FLARE_VTABLE;
extern const EntityVtableData ITEM_EFFECT_AURA_VTABLE;
extern const EntityVtableData ITEM_EFFECT_ICON_VTABLE;
extern const EntityVtableData ITEM_POPUP_VTABLE;
extern const VtableEntry ITEM_HIT_LISTENER_VTABLE[];
extern const EntityVtableData ITEM_SPAWNER_VTABLE;

/* The item an ItemHitListener forwards to, seen as Item_callTouch sees it: its entity's virtual table (at 0x14),
 * the item classes' layout of ITEM_VTABLE with the touch slot at 0x20 (Item_touch). */
typedef struct ItemVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry touch;
} ItemVtable;

/* an item class's virtual table as defined in C: its entries, then the zero entry g++ ends a virtual table with */
typedef struct ItemVtableData {
    /* 0x00 */ ItemVtable entries;
    /* 0x28 */ VtableEntry end;
} ItemVtableData;

extern const ItemVtableData HEAL_ITEM_VTABLE;
extern const ItemVtableData HIDDEN_ITEM_VTABLE;
extern const ItemVtableData BOMB_ITEM_VTABLE;
extern const ItemVtableData D_8006DB20;
extern const ItemVtableData ITEM_VTABLE;

typedef struct ItemView {
    /* 0x00 */ u8 unk0[0x14];
    /* 0x14 */ ItemVtable *vtable;
} ItemView;

/* An item's hit listener (ItemHitListener_init, virtual table ITEM_HIT_LISTENER_VTABLE; Item_init builds it inline
 * at Item 0x60), a CollisionOwner: the owner of the item's hit part, it forwards a touch to the item's slot 0x20. */
typedef struct ItemHitListener {
    /* 0x0 */ CollisionOwner base;
    /* 0x4 */ ItemView *item;
} ItemHitListener;

/* A pickup item (Item_init, virtual table ITEM_VTABLE, entity kind 0x20000; the classes of HEAL_ITEM_VTABLE,
 * HIDDEN_ITEM_VTABLE and D_8006DB20 derive from it): a fighter that touches it gets its kind's effect (Item_giveTo). */
typedef struct Item {
    /* 0x00 */ Entity entity;
    /* 0x18 */ CollisionSphere part; /* the hit sphere, radius 0xA0 */
    /* 0x60 */ ItemHitListener listener;
    /* 0x68 */ s32 kind;     /* ITEM_KIND_POOLS resolved (resolveItemKind): its effect (Item_giveTo) */
    /* 0x6C */ Vec3 position;
    /* 0x78 */ u8 unk78[0x7C - 0x78];
    /* 0x7C */ Vec3 velocity; /* added to the position each frame (Item_move) */
    /* 0x88 */ s32 velocityPad;
    /* 0x8C */ s32 slot;     /* its slot of ITEM_SLOTS (ItemSpawner_removeItem) */
    /* 0x90 */ s32 turned; /* GAME_STATE.arena is 2, the arena turned by the fight's mapAngle (Item_init) */
    /* 0x94 */ VECTOR turnedPosition; /* the position in the turned arena: rotated back by its angle when turned,
                                       * else the position (Item_init) */
    /* 0xA4 */ void *spawner; /* the ItemSpawner it came from, or NULL (ItemSpawner_addItem) */
    /* 0xA8 */ Fight *fight;
    /* 0xAC */ s32 life;     /* frames; the item box's opening adds 150 */
    /* 0xB0 */ s32 partDelay; /* frames until its part is enabled again (Item_tick) */
    /* 0xB4 */ s32 expiring;  /* set once age passes life: it shrinks away (Item_tick) */
    /* 0xB8 */ s32 angle;     /* its turn about ITEM_CARD_AXIS (Item_drawCard); a hidden item's starts half round */
    /* 0xBC */ s32 scale;     /* the draw scale: grows to ONE, then shrinks to 0 while expiring (Item_tick) */
    /* 0xC0 */ s32 age;       /* frames */
} Item;

void Item_drawSprite(Item *this, s32 arg);
void Item_drawCard(Item *this, s32 arg);
s32 Item_hitsMap(Item *this);
void Item_clampToArena(Item *this);

/* the destructor of Item, the entity class others derive from */
void Item_destroy(Item *this, s32 flags);
void Item_callTouch(ItemView *object, s32 arg);
void Item_tick(Item *this, s32 arg);
void Item_move(Item *this);
void Item_syncSlot(Item *this);

/* ItemSlot.flags: the slot has an item; the item is hidden (HiddenItem). Bit 4 comes from the spawn point. */
#define ITEM_SLOT_USED 1
#define ITEM_SLOT_HIDDEN 2

/* A slot of ITEM_SLOTS: where an item of the spawner is. */
typedef struct ItemSlot {
    /* 0x0 */ u8 flags; /* ITEM_SLOT_*; cleared by ItemSpawner_init and ItemSpawner_removeItem */
    /* 0x1 */ u8 kind;  /* the item's (ItemSpawner_addItem) */
    /* 0x2 */ s16 x;    /* the position of the slot's object (Item_syncSlot) */
    /* 0x4 */ s16 y;
    /* 0x6 */ s16 z;
} ItemSlot;

/* ITEM_SLOTS: the items the spawner has out, and a slot for each of its spawn points. */
typedef struct ItemSlots {
    /* 0x00 */ s32 count;
    /* 0x04 */ ItemSlot slots[16];
} ItemSlots;

ItemSlots ITEM_SLOTS;

/* The stage's item spawner (ItemSpawner_init, virtual table ITEM_SPAWNER_VTABLE): its spawn points, one slot of
 * ITEM_SLOTS each, an item every 90 frames, and a cooldown on the healing items (kinds 11 to 13). */
typedef struct ItemSpawner {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *scene;
    /* 0x1C */ const ItemSpawnPoint *spawnPoints;
    /* 0x20 */ s32 maxItems;        /* how many items may be out at once (st04 passes 2) */
    /* 0x24 */ ItemSlots *slots;
    /* 0x28 */ s32 spawnPointCount; /* ItemSpawner_countSpawnPoints */
    /* 0x2C */ s32 nextPoint;       /* where ItemSpawner_tick looks for a free slot first */
    /* 0x30 */ s32 spawnTimer;      /* 90 from ItemSpawner_init and ItemSpawner_removeItem */
    /* 0x34 */ s32 healCooldown;    /* 300 at first, 600 after a healing item */
    /* 0x38 */ s32 frames;          /* counted up while the round goes on */
} ItemSpawner; /* size 0x3C */

/* Returns ITEM_SLOTS. */
ItemSlots *getItemSlots(void) {
    return &ITEM_SLOTS;
}

/* Creates the stage's item spawner (0x3C bytes) with its spawn points and adds it to the fight's stage entities
 * (the stages call it with a list of their .data). */
void createItemSpawner(Fight *this, const ItemSpawnPoint *spawnPoints, s32 maxItems) {
    Entity *child = allocEntityMemory(0x3C);

    if (child != NULL) {
        ItemSpawner_init(entityOperatorNewAt(0x3C, child), this, spawnPoints, maxItems);
    }
    Fight_addStageEntity(this, child);
}

/* the item kinds of each pool */
const s8 ITEM_POOL_ALL[15] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 };
const s8 ITEM_POOL_NO_HEAL_OR_BOMB[11] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
const s8 ITEM_POOL_HEAL_OR_BOMB[4] = { 11, 12, 13, 14 };
const s8 D_8006D7A8[4] = { 0, 1, 2, 3 };
const s8 D_8006D7AC[4] = { 4, 5, 6, 7 };
const s8 D_8006D7B0[3] = { 8, 9, 10 };
const s8 ITEM_POOL_HEAL[3] = { 11, 12, 13 };
const s8 D_8006D7B8[8] = { 0, 4, 8, 9, 10, 11, 12, 13 };
const s8 D_8006D7C0[5] = { 1, 5, 6, 7, 14 };

/* A pool of item kinds to draw one from at random (ITEM_KIND_POOLS, by kind -10 to -2). */
typedef struct ItemKindPool {
    /* 0x0 */ const s8 *kinds;
    /* 0x4 */ s32 count;
} ItemKindPool;

const ItemKindPool ITEM_KIND_POOLS[9] = {
    { ITEM_POOL_ALL, 15 },
    { ITEM_POOL_NO_HEAL_OR_BOMB, 11 },
    { ITEM_POOL_HEAL_OR_BOMB, 4 },
    { D_8006D7A8, 4 },
    { D_8006D7AC, 4 },
    { D_8006D7B0, 3 },
    { ITEM_POOL_HEAL, 3 },
    { D_8006D7B8, 8 },
    { D_8006D7C0, 5 },
};

/* Resolves a kind: -10 to -2 draw one at random from the pools of ITEM_KIND_POOLS, any other is returned as it is. */
s32 resolveItemKind(s32 kind) {
    s32 pool;
    const s8 *kinds;
    s32 count;

    switch (kind) {
    case -10:
        pool = 0;
        break;
    case -9:
        pool = 1;
        break;
    case -8:
        pool = 2;
        break;
    case -7:
        pool = 3;
        break;
    case -6:
        pool = 4;
        break;
    case -5:
        pool = 5;
        break;
    case -4:
        pool = 6;
        break;
    case -3:
        pool = 7;
        break;
    case -2:
        pool = 8;
        break;
    default:
        return kind;
    }
    kinds = ITEM_KIND_POOLS[pool].kinds;
    count = ITEM_KIND_POOLS[pool].count;
    /* the game scales the draw with a signed shift (sra): the u32 draw is taken as an s32 */
    return kinds[((s32)(mersenneTwisterGenerate(&RANDOM) & 0xFF) * count) >> 8];
}

Entity *func_800C9A88(Entity *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind, Vec3 *position,
                      s32 life);
struct HiddenItem *HiddenItem_init(struct HiddenItem *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind,
                                   Vec3 *position, s32 life);
Entity *HealItem_init(Entity *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind, Vec3 *position,
                      s32 life);
struct BombItem *BombItem_init(struct BombItem *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind,
                               Vec3 *position, s32 life);

/* Creates the entity of a kind (resolved by resolveItemKind) from this's list: kinds 0 to 10 one of two classes,
 * 11 to 13 HealItem_init's (with no list when this is NULL; with one, only while 0x34 is 0, which then holds it
 * for 600 frames, else as kind 14), 14 BombItem_init's. Returns NULL for any other kind. */
Entity *createItem(ItemSpawner *this, s32 slot, Fight *fight, s32 kind, Vec3 *position, s32 life) {
    Entity *child;

    kind = resolveItemKind(kind);
    switch (kind) {
    case 0:
    case 1:
    case 3:
    case 8:
    case 9:
    case 10:
        child = allocEntityMemory(0xC4);
        if (child != NULL) {
            func_800C9A88(entityOperatorNewAt(0xC4, child), this, slot, fight, kind, position, life);
        }
        return child;
    case 2:
    case 4:
    case 5:
    case 6:
    case 7:
        child = allocEntityMemory(0xC8);
        if (child != NULL) {
            HiddenItem_init(entityOperatorNewAt(0xC8, child), this, slot, fight, kind, position, life);
        }
        return child;
    case 11:
    case 12:
    case 13:
        if (this == NULL) {
            child = allocEntityMemory(0xC4);
            if (child != NULL) {
                HealItem_init(entityOperatorNewAt(0xC4, child), NULL, slot, fight, kind, position, life);
            }
            return child;
        }
        if (this->healCooldown == 0) {
            this->healCooldown = 600;
            child = allocEntityMemory(0xC4);
            if (child != NULL) {
                HealItem_init(entityOperatorNewAt(0xC4, child), this, slot, fight, kind, position, life);
            }
            return child;
        }
        /* fallthrough */
    case 14:
        child = allocEntityMemory(0x158);
        if (child != NULL) {
            BombItem_init(entityOperatorNewAt(0x158, child), this, slot, fight, 14, position, life);
        }
        return child;
    }
    return NULL;
}

/* Creates an entity of ItemPopup_init's class (0x24 bytes) with g++'s new, and hands it to
 * Fighter_addEntity. */
void showItemPopup(Fighter *this, s32 arg) {
    Entity *child = allocEntityMemory(0x24);

    if (child != NULL) {
        ItemPopup_init(entityOperatorNewAt(0x24, child), this, arg);
    }
    Fighter_addEntity(this, child);
}

/* Creates an entity of ItemEffectIcon_init's class (0x30 bytes) with g++'s new, and hands it to
 * Fighter_addEntity. */
void showItemEffectIcon(Fighter *this, s32 arg) {
    Entity *child = allocEntityMemory(0x30);

    if (child != NULL) {
        ItemEffectIcon_init(entityOperatorNewAt(0x30, child), this, arg);
    }
    Fighter_addEntity(this, child);
}

/* Creates an item effect aura (0x48 bytes) round the fighter, growing or shrinking, in red, green and blue, and
 * hands it to Fighter_addEntity (updateItemEffect: effects 1 and 2). */
void spawnItemEffectAura(Fighter *this, s32 shrinking, s32 red, s32 green, s32 blue) {
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        ItemEffectAura_init(entityOperatorNewAt(0x48, child), this, shrinking, red, green, blue);
    }
    Fighter_addEntity(this, child);
}

/* Creates an item effect flare (0x54 bytes) at the fighter's point (Fighter_getTopPosition), size 0x100, in color
 * (effects 4 to 6: blue, red, green), and hands it to Fighter_addEntity. arg1 is not read. */
void spawnItemEffectFlare(Fighter *this, s32 arg1, s32 color) {
    Vec3 position;
    Entity *child;

    Fighter_getTopPosition(this, &position);
    child = allocEntityMemory(0x54);
    if (child != NULL) {
        ItemEffectFlare_init(entityOperatorNewAt(0x54, child), &position, 0x100, color);
    }
    Fighter_addEntity(this, child);
}

/* Throws count Sparkle_init entities (entry 9 of PARTICLE_ANIMS) from the character's position (Fighter_getPosition),
 * each 256 either side of it in x, at a random velocity (x -8 to 7, y -50 to -19) from the character's
 * generator (Fighter_getScene), with color. */
void throwSparkles(Fighter *this, s32 arg1, u32 count, u32 color) {
    Fight *random;
    Vec3 position;
    Vec3 velocity;
    s32 vx, vy;
    Entity *child;

    random = Fighter_getScene(this);
    while (count--) {
        Fighter_getPosition(this, &position);
        position.vx += (Fight_random(random) & 0x1FF) - 0x100;
        /* The match depends on drawing both random words first and centring them in the stores. */
        vx = Fight_random(random) & 0xF;
        vy = Fight_random(random) & 0x1F;
        velocity.vx = vx - 8;
        velocity.vy = vy - 0x32;
        velocity.vz = 0;
        child = allocEntityMemory(0x5C);
        if (child != NULL) {
            Sparkle_init(entityOperatorNewAt(0x5C, child), &position, &velocity, 0x1E, color, 9);
        }
        Fighter_addEntity(this, child);
    }
}

/* Throws count func_800C391C sparkles (entry 11 of PARTICLE_ANIMS) from the fighter's point (Fighter_getTopPosition),
 * each 16 either side of it in x, at a random velocity (x -8 to 7, y -20 to -13), with color (updateItemEffect: effect
 * 3). */
void throwItemEffectSparkles(Fighter *this, s32 arg1, u32 count, u32 color) {
    Vec3 position;
    Vec3 velocity;
    s32 vx, vy;
    Entity *child;

    while (count--) {
        Fighter_getTopPosition(this, &position);
        position.vx += (mersenneTwisterGenerate(&RANDOM) & 0x1F) - 0x10;
        /* The match depends on drawing both random words first and centring them in the stores. */
        vx = mersenneTwisterGenerate(&RANDOM) & 0xF;
        vy = mersenneTwisterGenerate(&RANDOM) & 7;
        velocity.vx = vx - 8;
        velocity.vy = vy - 0x14;
        velocity.vz = 0;
        child = allocEntityMemory(0x5C);
        if (child != NULL) {
            func_800C391C(entityOperatorNewAt(0x5C, child), &position, &velocity, 0x1E, color);
        }
        Fighter_addEntity(this, child);
    }
}

/* The direction (ratan2, in 0 to 0xFFF) from from to to, on x and y. The match depends on to's x and y read first. */
s32 getAngleTo(Vec3 *from, Vec3 *to) {
    s32 x = to->vx;
    s32 y = to->vy;

    return ratan2(y - from->vy, x - from->vx) & 0xFFF;
}

/* The class of virtual tables ITEM_PROJECTILE_VTABLE (and ITEM_PROJECTILE_HIT_VTABLE for the base at 0x18), derived
 * from Projectile: its index picks the word passed to Projectile_init (ITEM_PROJECTILE_ATTACKS) and the frame of the
 * pieces ItemProjectile_throwPiece throws. */
typedef struct ItemProjectile {
    /* 0x00 */ Projectile base;
    /* 0xC0 */ s32 index;
    /* 0xC4 */ s32 angle;
    /* 0xC8 */ s32 pieceFrame; /* the frame of the pieces it throws, 0 to 3 */
} ItemProjectile;

extern const u32 ITEM_PROJECTILE_ATTACKS[];
extern const VtableEntry ITEM_PROJECTILE_HIT_VTABLE[];
extern const EntityVtableData ITEM_PROJECTILE_VTABLE;

ItemProjectile *ItemProjectile_init(ItemProjectile *this, Fighter *fighter, Vec3 *position, Vec3 *velocity, s32 index,
                                    s32 angle);

/* getCos and getSin (engine/math/sin_cos.c), inlined. The match depends on these s16 inlines: a table read in the
 * expression is narrowed to lhu + sll + sra. */
static inline s16 getCosInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].cos;
}

static inline s16 getSinInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* Throws an ItemProjectile of the item index from position, toward angle at 0x80 a frame (the table's 4.12
 * cosine and sine >> 5), and hands it to the fighter's fight. */
void spawnItemProjectile(Fighter *fighter, Vec3 *position, s32 index, s32 angle) {
    Vec3 velocity;
    Entity *projectile;

    angle &= 0xFFF;
    velocity.vx = getCosInline(angle) >> 5;
    velocity.vy = getSinInline(angle) >> 5;
    velocity.vz = 0;
    projectile = NEW_ENTITY(0xCC, ItemProjectile_init, fighter, position, &velocity, index, angle);
    Fighter_addEntity(fighter, projectile);
}

/* Fires the item index's three shots (spawnItemProjectile) at the opponent from the character's point
 * (Fighter_getTopPosition), 0x40 apart, unless the body clip is 15 to 18 (the knocked-down clips); an opponent behind
 * the character is shot straight ahead instead. Then sound 7 and the item effect ends. US first needs the point within
 * 8 of z = 0. The match depends on the switch: `clip < 15 || clip > 18` folds into one unsigned test. */
void spawnItemProjectiles(Fighter *this, s32 index) {
    Vec3 from;
    Vec3 to;
    s32 angle;

#if VERSION_US
    Fighter_getTopPosition(this, &from);
    if ((from.vz >= 0 ? from.vz : -from.vz) >= 8) {
        return;
    }
#endif
    switch (Fighter_getClip(this)) {
    case 15:
    case FIGHTER_CLIP_KNOCKED_DOWN:
    case FIGHTER_CLIP_DOWN:
    case FIGHTER_CLIP_GET_UP:
        break;
    default:
#if VERSION_JP
        Fighter_getTopPosition(this, &from);
#endif
        Fighter_getTopPosition(Fighter_getOpponent(this), &to);
        angle = getAngleTo(&from, &to);
        if (Fighter_getFacing(this) > 0) {
            if (angle > 0x300 && angle < 0xD00) {
                angle = 0;
            }
        } else if (angle < 0x500 || angle > 0xB00) {
            angle = 0x800;
        }
        spawnItemProjectile(this, &from, index, angle);
        spawnItemProjectile(this, &from, index, angle - 0x40);
        spawnItemProjectile(this, &from, index, angle + 0x40);
        soundControlPlaySound(&SOUND_CONTROL, 7, 0);
        Fighter_clearItemEffect(this);
        break;
    }
}

/* Puffs a grey spin particle (0x80 big) from the fighter's top (Fighter_getTopPosition), moved by -32 to 31 in x and
 * y, at a random velocity (x and y -32 to 31): its frame is 0, 1 or 2 for the type effect's kind (the hit's type) 1, 2
 * or 3, none for any other kind. */
void emitTypeEffectPuff(Fighter *this) {
    VECTOR position;
    VECTOR velocity;
    Entity *entity;

    Fighter_getTopPosition(this, (Vec3 *)&position);
    position.vx += (mersenneTwisterGenerate(&RANDOM) & 0x3F) - 0x20;
    position.vy += (mersenneTwisterGenerate(&RANDOM) & 0x3F) - 0x20;
    velocity.vx = (mersenneTwisterGenerate(&RANDOM) & 0x3F) - 0x20;
    velocity.vy = (mersenneTwisterGenerate(&RANDOM) & 0x3F) - 0x20;
    velocity.vz = 0;
    switch (this->typeEffect.kind) {
    case 1:
        entity = NEW_ENTITY(0x58, SpinParticle_initGreyInline, &position, &velocity, 0x80, 0);
        break;
    case 2:
        entity = NEW_ENTITY(0x58, SpinParticle_initGreyInline, &position, &velocity, 0x80, 1);
        break;
    case 3:
        entity = NEW_ENTITY(0x58, SpinParticle_initGreyInline, &position, &velocity, 0x80, 2);
        break;
    default:
        return;
    }
    Fighter_addEntity(this, entity);
}

void ItemSpawner_countSpawnPoints(ItemSpawner *this);

/* Constructs the item spawner of scene with its spawn points: empties ITEM_SLOTS, then counts the points. The
 * match depends on the table read into a local after the count is cleared and on the slots cleared from the
 * last. */
ItemSpawner *ItemSpawner_init(ItemSpawner *this, Fight *scene, const ItemSpawnPoint *spawnPoints, s32 maxItems) {
    ItemSlots *table;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ITEM_SPAWNER_VTABLE.entries;
    this->slots = &ITEM_SLOTS;
    this->scene = scene;
    this->spawnPoints = spawnPoints;
    this->maxItems = maxItems;
    this->nextPoint = 0;
    this->spawnTimer = 90;
    this->healCooldown = 300;
    this->frames = 0;
    ITEM_SLOTS.count = 0;
    table = this->slots;
    for (i = 15; i >= 0; i--) {
        table->slots[i].flags = 0;
    }
    ItemSpawner_countSpawnPoints(this);
    return this;
}

/* The destructor of the entity class of vtable ITEM_SPAWNER_VTABLE, which ItemSpawner_init installs. */
void ItemSpawner_destroy(Entity *this, s32 flags) {
    this->vtable = &ITEM_SPAWNER_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void ItemSpawner_spawnItem(ItemSpawner *this, s32 index);

/* Each frame of the round: the healing cooldown runs down; when the spawn timer is out and fewer than maxItems
 * items are out, spawns one at the next spawn point with a free slot (from nextPoint, back to 0 past the last);
 * else the timer runs down. */
void ItemSpawner_tick(ItemSpawner *this) {
    if (Fight_isRoundOver(this->scene)) {
        return;
    }
    if (this->healCooldown != 0) {
        this->healCooldown--;
    }
    if (this->spawnTimer == 0) {
        if (this->slots->count < this->maxItems) {
            while (this->nextPoint < this->spawnPointCount) {
                if (this->slots->slots[this->nextPoint].flags == 0) {
                    ItemSpawner_spawnItem(this, this->nextPoint++);
                    break;
                }
                this->nextPoint++;
            }
            if (this->nextPoint >= this->spawnPointCount) {
                this->nextPoint = 0;
            }
        }
    } else {
        this->spawnTimer--;
    }
    this->frames++;
}

/* Counts the spawn points, up to the one whose first halfword is -1. */
void ItemSpawner_countSpawnPoints(ItemSpawner *this) {
    const ItemSpawnPoint *list = this->spawnPoints;

    this->spawnPointCount = 0;
    if (list != NULL) {
        while (list[this->spawnPointCount].flags != -1) {
            this->spawnPointCount++;
        }
    }
}

/* The two stage fields the spawn points wait on (the whole stages are in st00.c and st01.cpp). */
typedef struct St00SignalView {
    /* 0x0000 */ u8 unk0[0x1050];
    /* 0x1050 */ s32 signalRed; /* while set, St00SignalQuads turn red */
} St00SignalView;

typedef struct St01FallingView {
    /* 0x000 */ u8 unk0[0xF7C];
    /* 0xF7C */ s16 fallingCount; /* the St01FallingObjects alive */
} St01FallingView;

/* Whether the spawn point index may spawn an item: its slot must be free; in arena 0 a point with flag 8 waits
 * for the red signal, in arena 1 a point with flag 0x10 for two falling objects. The match depends on the point
 * taken in a local (the offset added into the table's register). */
s32 ItemSpawner_canSpawn(ItemSpawner *this, s32 index) {
    s32 flags;
    Fight *scene;
    const ItemSpawnPoint *point;

    if (this->slots->slots[index].flags != 0) {
        return 0;
    }
    point = &this->spawnPoints[index];
    scene = this->scene;
    flags = point->flags;
    switch (scene->arena) {
    case 0:
        if ((flags & 8) && ((St00SignalView *)scene)->signalRed == 0) {
            return 0;
        }
        break;
    case 1:
        if ((flags & 0x10) && ((St01FallingView *)scene)->fallingCount < 2) {
            return 0;
        }
        break;
    }
    return 1;
}

/* Spawns an item at the spawn point index when ItemSpawner_canSpawn allows it: an item of the point's kind at its
 * position, a sibling of the spawner. */
void ItemSpawner_spawnItem(ItemSpawner *this, s32 index) {
    const ItemSpawnPoint *point;
    Vec3 position;

    if (ItemSpawner_canSpawn(this, index)) {
        point = &this->spawnPoints[index];
        position.vx = point->x;
        position.vy = point->y;
        position.vz = point->z;
        entityAddSibling(&this->entity, createItem(this, index, this->scene, point->kind, &position, 0x1C2));
    }
}

/* Takes item into the spawner's slots (Item_init, for an item with a spawner): restarts the spawn timer, counts
 * it, marks its slot used (1) with bit 4 of its spawn point's flags, keeps its kind there and syncs the slot. */
void ItemSpawner_addItem(ItemSpawner *this, Item *item) {
    s32 index;
    ItemSlot *slot;
    s32 pointFlags;

    this->spawnTimer = 90;
    this->slots->count++;
    index = item->slot;
    slot = &this->slots->slots[index];
    /* The match depends on the spawn point's flags read before the slot's are set (lh, before the stores). */
    pointFlags = this->spawnPoints[index].flags;
    slot->flags |= ITEM_SLOT_USED;
    if (pointFlags & 4) {
        slot->flags |= 4;
    }
    slot->kind = item->kind;
    Item_syncSlot(item);
}

/* Takes an item off the spawner: one fewer in ITEM_SLOTS, its slot's flags cleared, and the spawn timer back
 * to 90. */
void ItemSpawner_removeItem(ItemSpawner *this, Item *object) {
    this->spawnTimer = 90;
    this->slots->count--;
    this->slots->slots[object->slot].flags = 0;
}

/* RTPT of the triangle of the three SVECTORs at v, then NCLIP: its normal clip value, whose sign tells which way
 * the triangle faces on screen. */
s32 rotNclip3(SVECTOR *v) {
    s32 clip;

    gte_ldv3c(v);
    gte_rotTransPers3();
    gte_normalClip();
    gte_getMac0(clip);
    return clip;
}

/* An item's listener's hit (slot 0x08): the item is touched (Item_callTouch). */
void ItemHitListener_onHit(ItemHitListener *this, s32 arg) {
    Item_callTouch(this->item, arg);
}

/* Inverts the rigid m in place and returns it. */
static inline MATRIX *invertRigid(MATRIX *m) {
    matrixInvertRigid(m, m);
    return m;
}

/* Constructs an item of kind at position for life frames, from slot of spawner (or none): its hit sphere (radius
 * 0xA0) owned by its listener, still and unscaled, its position in the turned arena (arena 2, turned by the
 * fight's mapAngle) or the position itself, then puts the sphere among the fight's stage shapes, tells the spawner,
 * and plays sound 0x4F. The match depends on each position copy reading the three words first (the else arm's in
 * locals of its own) and on the inverse taken through invertRigid (the game keeps &m in a saved register). */
Entity *Item_init(Entity *entity, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind, Vec3 *position,
                  s32 life) {
    Item *this = (Item *)entity;
    s32 x, y, z;

    entityInit(&this->entity, ENTITY_KIND_ITEM);
    this->entity.vtable = &ITEM_VTABLE.entries.entity;
    CollisionSphere_init(&this->part, position, 0xA0, &this->listener);
    this->listener.base.vtable = ITEM_HIT_LISTENER_VTABLE;
    this->listener.item = (ItemView *)this;
    this->part.entity = &this->entity;
    this->spawner = spawner;
    this->slot = slot;
    this->fight = fight;
    this->kind = kind;
    this->part.flags.bits.disabled = 1;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->life = life;
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->velocityPad = 0;
    this->partDelay = 30;
    this->expiring = 0;
    this->angle = 0;
    this->scale = 0;
    this->age = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->turned = GAME_STATE.arena == 2;
    if (this->turned) {
        MATRIX m;

        matrixInitRotationZ(&m, fight->mapAngle);
        matrixTransformVec(invertRigid(&m), &this->turnedPosition, (VECTOR *)position);
    } else {
        s32 turnedX = position->vx;
        s32 turnedY = position->vy;
        s32 turnedZ = position->vz;

        this->turnedPosition.vx = turnedX;
        this->turnedPosition.vy = turnedY;
        this->turnedPosition.vz = turnedZ;
    }
    Fight_addStageShape(fight, &this->part.link);
    if (this->spawner != NULL) {
        ItemSpawner_addItem(this->spawner, this);
    }
    soundControlPlaySound(&SOUND_CONTROL, 0x4F, 0);
    return &this->entity;
}


/* The destructor of the entity class of vtable ITEM_VTABLE, which Item_init installs. */
void Item_destroy(Item *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &ITEM_VTABLE.entries.entity;
    /* the members' destructors, inlined in reverse order: the one at 0x60 first */
    this->listener.base.vtable = COLLISION_OWNER_VTABLE;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node), in the access order the game's compiler used */
    node = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The tick of an item: its part is enabled again once partDelay runs out; it moves, its part follows it, and its
 * velocity in x and y halves (-1 stops at 0). Past its life it starts expiring: its scale grows to ONE until then
 * and shrinks by 0x200 after, and at 0 the item leaves its spawner and is deleted; otherwise its slot follows it
 * and it ages. */
void Item_tick(Item *this, s32 arg) {
    if (this->partDelay != 0 && --this->partDelay == 0) {
        this->part.flags.bits.disabled = 0;
    }
    Item_move(this);
    this->part.position.vx = this->position.vx;
    this->part.position.vy = this->position.vy;
    this->part.position.vz = this->position.vz;
    this->velocity.vx >>= 1;
    if (this->velocity.vx == -1) {
        this->velocity.vx = 0;
    }
    this->velocity.vy >>= 1;
    if (this->velocity.vy == -1) {
        this->velocity.vy = 0;
    }
    if (this->age > this->life) {
        this->expiring = 1;
    }
    if (!this->expiring) {
        this->scale += 0x100;
        if (this->scale > ONE) {
            this->scale = ONE;
        }
    } else {
        this->scale -= 0x200;
        if (this->scale <= 0) {
            if (this->spawner != NULL) {
                ItemSpawner_removeItem(this->spawner, this);
            }
            entityDelete(&this->entity);
            return;
        }
    }
    Item_syncSlot(this);
    this->age++;
}

/* Moves the item by its velocity. In the turned arena it moves from turnedPosition (turned into the position, moved,
 * turned back) and is kept inside only while the angle is a multiple of 0x400; elsewhere it moves unless the step
 * hits the map (Item_hitsMap), and is kept inside (Item_clampToArena). Its position is a VECTOR here (the word after
 * it is its pad). */
void Item_move(Item *this) {
    if (!this->turned) {
        if (!Item_hitsMap(this)) {
            s32 x, y, z;

            x = this->position.vx;
            y = this->position.vy;
            z = this->position.vz;
            x += this->velocity.vx;
            y += this->velocity.vy;
            z += this->velocity.vz;
            this->position.vx = x;
            this->position.vy = y;
            this->position.vz = z;
            Item_clampToArena(this);
        }
    } else {
        MATRIX rotation;
        MATRIX inverse;
        s32 angle = this->fight->mapAngle;

        matrixInitRotationZ(&rotation, angle);
        matrixInvertRigid(&inverse, &rotation);
        matrixTransformVec(&rotation, (VECTOR *)&this->position, &this->turnedPosition);
        {
            s32 x, y, z;

            x = this->position.vx;
            y = this->position.vy;
            z = this->position.vz;
            x += this->velocity.vx;
            y += this->velocity.vy;
            z += this->velocity.vz;
            this->position.vx = x;
            this->position.vy = y;
            this->position.vz = z;
        }
        matrixTransformVec(&inverse, &this->turnedPosition, (VECTOR *)&this->position);
        if ((angle & 0x3FF) == 0) {
            Item_clampToArena(this);
        }
    }
}

/* Whether the item's next step hits the map: a ray from its position to the position plus its velocity, reaching
 * 0xB3 further ahead in x; 0 when it does not move in x or y. The match depends on the position's y and z read
 * into locals before the velocity's (loaded first). */
s32 Item_hitsMap(Item *this) {
    Vec3 to;
    s32 reach;
    s32 y;
    s32 z;

    if (this->velocity.vx == 0 && this->velocity.vy == 0) {
        return 0;
    }
    reach = this->velocity.vx >= 0 ? 0xB3 : -0xB3;
    to.vx = reach + this->position.vx + this->velocity.vx;
    y = this->position.vy;
    z = this->position.vz;
    to.vy = y + this->velocity.vy;
    to.vz = z + this->velocity.vz;
    return castMapRay(&to, &this->position);
}

/* Keeps the item inside its arena's walls: arena 1 has a wall on the left, arena 2 (turned) a square of 0x84C on
 * each side of its centre, arena 5 a ledge on the left (between heights -0x998 and -0x881) and a wall on the right
 * below -0x300. The match depends on the ledge's two height tests in nested ifs: in one && chain, fold merges them
 * into one unsigned range test. */
void Item_clampToArena(Item *this) {
    switch (this->fight->arena) {
    case 1:
        if (this->position.vx < -0xD80) {
            this->position.vx = -0xD80;
        }
        break;
    case 2:
        if (this->turnedPosition.vx < -0x84C) {
            this->turnedPosition.vx = -0x84C;
        }
        if (this->turnedPosition.vx > 0x84C) {
            this->turnedPosition.vx = 0x84C;
        }
        if (this->turnedPosition.vy < -0x84C) {
            this->turnedPosition.vy = -0x84C;
        }
        if (this->turnedPosition.vy > 0x84C) {
            this->turnedPosition.vy = 0x84C;
        }
        break;
    case 5:
        if (this->position.vy >= -0x998) {
            if (this->position.vy < -0x880 && this->position.vx < -0x933) {
                this->position.vx = -0x933;
            }
        }
        if (this->position.vy >= -0x2FF && this->position.vx > 0x880) {
            this->position.vx = 0x880;
        }
        break;
    }
}

/* Runs the item's touch slot (0x20, Item_touch) with arg. */
void Item_callTouch(ItemView *object, s32 arg) {
    object->vtable->touch.func((u8 *)object + object->vtable->touch.delta, arg);
}

s32 getToucherKind(void *this, CollisionSphere *arg);
void Item_applyKnockback(Item *this);
s32 Item_isAttackedBy(Item *this, Entity *target);
void Item_knockAway(Item *this, Fighter *fighter);
void Item_giveTo(Item *this, Fighter *fighter);

/* The item's touch slot: another item's touch does nothing; a fighter's knocks it away when Item_isAttackedBy says so,
 * else gives the fighter the item, takes it off its spawner and deletes it; anything else stops it
 * (Item_applyKnockback).
 * The match depends on a third case above ENTITY_KIND_ITEM that shares the default: the game's switch tree splits
 * at ITEM (three nodes split at the middle; two split at the first, testing FIGHTER first).
 * The kinds above ITEM are ENTITY_KIND_FIGHTER_OBJECT and ENTITY_KIND_STAGE_OBJECT (both own collision spheres),
 * and either compiles the same; the case names the first, whose touch stops the item like the default. */
void Item_touch(Item *this, CollisionSphere *sphere) {
    Fighter *fighter;

    switch (getToucherKind(this, sphere)) {
    case ENTITY_KIND_ITEM:
        break;
    case ENTITY_KIND_FIGHTER:
        fighter = (Fighter *)getHitFighter(sphere);
        if (Item_isAttackedBy(this, &fighter->entity)) {
            Item_knockAway(this, fighter);
        } else {
            Item_giveTo(this, fighter);
            if (this->spawner != NULL) {
                ItemSpawner_removeItem(this->spawner, this);
            }
            entityDelete(&this->entity);
        }
        break;
    case ENTITY_KIND_FIGHTER_OBJECT:
    default:
        Item_applyKnockback(this);
        break;
    }
}

/* entityGetKind of the entity at 0x14 of arg, or 0 when there is none. */
s32 getToucherKind(void *this, CollisionSphere *arg) {
    s32 result = 0;

    if (arg->entity) {
        result = entityGetKind(arg->entity);
    }
    return result;
}

/* Pushes the item by the knockback its part took: the velocity cleared, then its x set to +-0x133 by the sign of
 * the knockback's x, which is cleared with the rest. */
void Item_applyKnockback(Item *this) {
    s32 speed = this->part.hitKnockback.vx;

    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->velocityPad = 0;
    if (speed > 0) {
        this->velocity.vx = 0x133;
    }
    if (this->part.hitKnockback.vx < 0) {
        this->velocity.vx = -0x133;
    }
    this->part.hitKnockback.vx = 0;
    this->part.hitKnockback.vy = 0;
    this->part.hitKnockback.vz = 0;
    this->part.hitKnockbackPad = 0;
}

/* Whether the touching fighter is attacking (not Fighter_isAttackIdle): its touch is a hit, not a pickup. */
s32 Item_isAttackedBy(Item *this, Entity *target) {
    return Fighter_isAttackIdle((Fighter *)target) ^ 1;
}

/* Knocks the item away from fighter: along the fighter's knockback when its body clip is 5 to 10 or 31 (and that
 * knockback moves in x), else away from the fighter's top; the x velocity becomes +-0x133. */
void Item_knockAway(Item *this, Fighter *fighter) {
    s32 direction = 0;
    s32 clip;
    Vec3 top;

    clip = Fighter_getClip(fighter);
    if (clip >= 5 && (clip < 11 || clip == 31)) {
        direction = fighter->hitKnockback.vx;
    }
    if (direction == 0) {
        Fighter_getTopPosition(fighter, &top);
        direction = this->position.vx - top.vx;
    }
    this->velocity.vx = direction > 0 ? 0x133 : -0x133;
}

/* Copies the item's position into its slot of ITEM_SLOTS, when it came from a spawner. */
void Item_syncSlot(Item *this) {
    if (this->spawner) {
        ItemSlot *slot = &ITEM_SLOTS.slots[this->slot];

        slot->x = this->position.vx;
        slot->y = this->position.vy;
        slot->z = this->position.vz;
    }
}

/* Sets bits in the flags of the item's slot of ITEM_SLOTS, when it came from a spawner. */
void Item_setSlotFlags(Item *this, u8 bits) {
    if (this->spawner) {
        ITEM_SLOTS.slots[this->slot].flags |= bits;
    }
}

/* Clears bits in the flags of the item's slot of ITEM_SLOTS, when it came from a spawner. */
void Item_clearSlotFlags(Item *this, u8 bits) {
    if (this->spawner) {
        ITEM_SLOTS.slots[this->slot].flags &= ~bits;
    }
}

/* The items' draw: a card (Item_drawCard) for kinds under 11, a sprite (Item_drawSprite) after. */
void Item_draw(Item *this, s32 arg) {
    if (this->kind < 11) {
        Item_drawCard(this, arg);
    } else {
        Item_drawSprite(this, arg);
    }
}

const SVECTOR ITEM_SPRITE_CORNERS[4] = {
    { -0x80, -0x80, -0x1E, 0 },
    { 0x80, -0x80, -0x1E, 0 },
    { -0x80, 0x80, -0x1E, 0 },
    { 0x80, 0x80, -0x1E, 0 },
};

/* Sets a matrix's translation t to v. */
static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws a healing item: one square sprite (ITEM_SPRITE_CORNERS, 0x100 wide) at its position, scaled. */
void Item_drawSprite(Item *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    MatrixWords m;
    MATRIX *mat;
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    s32 clutY;
    u8 u;

    setTranslation(m.m.t, &this->position);
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    mat = &m.m;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixScale(mat, this->scale, this->scale, this->scale);
    setModelMatrix(mat);
    u = (this->kind - 11) * 32 + 0x40;
    clutY = 0x83;
    if (this->kind == 14) {
        clutY = 0x84;
    }
    shape.flags = 0;
    shape.corners[0] = &ITEM_SPRITE_CORNERS[0];
    shape.corners[1] = &ITEM_SPRITE_CORNERS[1];
    shape.corners[2] = &ITEM_SPRITE_CORNERS[2];
    shape.corners[3] = &ITEM_SPRITE_CORNERS[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x78;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x97;
    shape.clut = getClut(0x3F0, clutY);
    shape.tpage = 0xF;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

const VECTOR ITEM_CARD_AXIS = { 0x8E0, 0xD50, 0, 0 };
const SVECTOR ITEM_CARD_CORNERS[4] = {
    { -0x80, -0xC0, 0, 0 },
    { 0x80, -0xC0, 0, 0 },
    { -0x80, 0xC0, 0, 0 },
    { 0x80, 0xC0, 0, 0 },
};
const SVECTOR ITEM_CARD_PICTURE_CORNERS[4] = {
    { -0x60, -0x78, 0, 0 },
    { 0x60, -0x78, 0, 0 },
    { -0x60, 0x48, 0, 0 },
    { 0x60, 0x48, 0, 0 },
};

/* Draws a card item: a 0x100 x 0x180 quad (ITEM_CARD_CORNERS) turned by its angle about ITEM_CARD_AXIS and scaled,
 * with its picture (ITEM_CARD_PICTURE_CORNERS) on the front only when the front faces the camera (rotNclip3). */
void Item_drawCard(Item *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    MatrixWords m;
    MATRIX *mat;
    PolyFT4Shape shape;
    Vec3 *pos;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 clutY;
    u8 u;
    u8 v;

    packet = PRIM_BUFFER_FREE;
    pos = &this->position;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = pos->vx;
    m.m.t[1] = pos->vy;
    m.m.t[2] = pos->vz;
    mat = &m.m;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixSetRotationAxis(mat, (VECTOR *)&ITEM_CARD_AXIS, this->angle);
    matrixScale(mat, this->scale, this->scale, this->scale);
    setModelMatrix(mat);
    shape.flags = 0;
    shape.color = 0x808080;
    shape.tpage = 0xF;
    if (rotNclip3((SVECTOR *)ITEM_CARD_CORNERS) > 0) {
        clutY = this->kind + 0x78;
        u = (this->kind & 3) * 24 - 0x60;
        v = (this->kind / 4) * 24;
        shape.corners[0] = &ITEM_CARD_PICTURE_CORNERS[0];
        shape.corners[1] = &ITEM_CARD_PICTURE_CORNERS[1];
        shape.corners[2] = &ITEM_CARD_PICTURE_CORNERS[2];
        shape.corners[3] = &ITEM_CARD_PICTURE_CORNERS[3];
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x17;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0x17;
        shape.clut = getClut(0x3F0, clutY);
        packet = buildPolyFT4(&shape, packet, ot, zShift);
        u = 0xA0;
        clutY = 0x85;
    } else {
        u = 0xC0;
        clutY = 0x86;
    }
    shape.corners[0] = &ITEM_CARD_CORNERS[0];
    shape.corners[1] = &ITEM_CARD_CORNERS[1];
    shape.corners[2] = &ITEM_CARD_CORNERS[2];
    shape.corners[3] = &ITEM_CARD_CORNERS[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x48;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x77;
    shape.clut = getClut(0x3F0, clutY);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot + 1, zShift);
}

/* Gives the fighter what the item's kind holds, unless the round is over: 500 score, then by kind 0 to 13 a
 * change to its side's gauge or life, or an item effect (Fighter.itemEffect, with its HUD icon), with a sound;
 * kinds 0 to 10 then show their popup. */
void Item_giveTo(Item *this, Fighter *fighter) {
    if (Fight_isRoundOver(Fighter_getScene(fighter)) != 0) {
        return;
    }
    Fighter_addScore(fighter, 500);
    switch (this->kind) {
    case 0:
        Fighter_addGauge(fighter, 0x2000);
        throwSparkles(fighter, 0, 10, 0xC8C8C8);
        soundControlPlaySound(&SOUND_CONTROL, 0x49, 0);
        break;
    case 1:
        Fighter_addGauge(fighter, -0x2000);
        throwSparkles(fighter, 0, 15, 0xC82020);
        soundControlPlaySound(&SOUND_CONTROL, 0x4A, 0);
        break;
    case 2:
        Fighter_addGauge(fighter, 0x10000);
        throwSparkles(fighter, 0, 15, 0xFFFFFF);
        soundControlPlaySound(&SOUND_CONTROL, 0x49, 0);
        break;
    case 3:
        soundControlPlaySound(&SOUND_CONTROL, 0x49, 0);
        Fighter_evolveIfReady(fighter);
        break;
    case 4:
        Fighter_startItemEffect(fighter, 1, 300, 0x200);
        showItemEffectIcon(fighter, 4);
        soundControlPlaySound(&SOUND_CONTROL, 0x49, 0);
        break;
    case 5:
        Fighter_startItemEffect(fighter, 2, 300, 0x80);
        showItemEffectIcon(fighter, 5);
        soundControlPlaySound(&SOUND_CONTROL, 0x49, 0);
        break;
    case 6:
        Fighter_startItemEffect(fighter, 3, 150, 0);
        showItemEffectIcon(fighter, 6);
        soundControlPlaySound(&SOUND_CONTROL, 0x4B, 0);
        break;
    case 7:
        Fighter_startItemEffect(fighter, 3, 240, 0);
        showItemEffectIcon(fighter, 7);
        soundControlPlaySound(&SOUND_CONTROL, 0x4B, 0);
        break;
    case 8:
        Fighter_startItemEffect(fighter, 4, 300, 0);
        showItemEffectIcon(fighter, 8);
        soundControlPlaySound(&SOUND_CONTROL, 0x4E, 0);
        break;
    case 9:
        Fighter_startItemEffect(fighter, 5, 300, 0);
        showItemEffectIcon(fighter, 9);
        soundControlPlaySound(&SOUND_CONTROL, 0x4E, 0);
        break;
    case 10:
        Fighter_startItemEffect(fighter, 6, 300, 0);
        showItemEffectIcon(fighter, 10);
        soundControlPlaySound(&SOUND_CONTROL, 0x4E, 0);
        break;
    case 11:
    case 12:
    case 13:
        Fighter_addLife(fighter, 0x2000);
        throwSparkles(fighter, 0, 10, 0x20C820);
        soundControlPlaySound(&SOUND_CONTROL, 0x4C, 0);
        return;
    case 14:
    default:
        return;
    }
    showItemPopup(fighter, this->kind);
}

/* Runs the fighter's item effect (Fighter.itemEffect): counts it down and clears it at 0; otherwise, unless the
 * round is over, emits the effect of its kind (1 to 6) every 16, 4 or 2 frames. */
void updateItemEffect(Fighter *this) {
    s32 timer = this->itemEffect.timer;

    if (timer != 0) {
        timer--;
        this->itemEffect.timer = timer;
        if (timer == 0) {
            Fighter_clearItemEffect(this);
        } else if (Fight_isRoundOver(Fighter_getScene(this)) == 0) {
            switch (this->itemEffect.kind) {
            case 1:
                if ((this->itemEffect.timer & 0xF) == 0) {
                    spawnItemEffectAura(this, 0, 0x80, 0x80, 0x80);
                }
                break;
            case 2:
                if ((this->itemEffect.timer & 0xF) == 0) {
                    spawnItemEffectAura(this, 1, 0x20, 0x20, 0x80);
                }
                break;
            case 3:
                if ((this->itemEffect.timer & 0x3) == 0) {
                    throwItemEffectSparkles(this, 0, 1, 0x808080);
                }
                break;
            case 4:
                if ((this->itemEffect.timer & 0x1) == 0) {
                    spawnItemEffectFlare(this, 0, 0x2020FF);
                }
                break;
            case 5:
                if ((this->itemEffect.timer & 0x1) == 0) {
                    spawnItemEffectFlare(this, 0, 0xFF2020);
                }
                break;
            case 6:
                if ((this->itemEffect.timer & 0x1) == 0) {
                    spawnItemEffectFlare(this, 0, 0x20FF20);
                }
                break;
            }
        }
    }
}

/* Item effect 3 on the fighter's buttons while the round goes on: every other 4 frames they are replaced by left or
 * right, alternating every 2 frames (battle_scene's input). */
u32 applyItemEffectToButtons(Fighter *this, u32 buttons) {
    if (this->itemEffect.kind != 3) {
        return buttons;
    } else if (Fight_isRoundOver(Fighter_getScene(this))) {
        return buttons;
    }
    if (this->itemEffect.timer & 4) {
        if (this->itemEffect.timer & 2) {
            return PAD_LEFT;
        }
        return PAD_RIGHT;
    }
    return buttons;
}

void emitTypeEffectPuff(Fighter *this);

/* Runs the fighter's type effect (started by Fighter_takeHit with the hit's type for 60 frames): counts it down
 * and clears it at 0, or as soon as its body clip (Fighter_getClip) is not FIGHTER_CLIP_FLINCH, _AIR_FLINCH,
 * _KNOCKED_DOWN or _DOWN; else on even frames, while its kind is 1 to 3, puffs a particle (emitTypeEffectPuff). */
void updateTypeEffect(Fighter *this) {
    s32 timer = this->typeEffect.timer;

    if (timer != 0) {
        timer--;
        this->typeEffect.timer = timer;
        if (timer == 0) {
            Fighter_clearTypeEffect(this);
            return;
        }
        if (Fight_isRoundOver(Fighter_getScene(this))) {
            return;
        }
        switch (Fighter_getClip(this)) {
        default:
            Fighter_clearTypeEffect(this);
            break;
        case FIGHTER_CLIP_FLINCH:
        case FIGHTER_CLIP_AIR_FLINCH:
        case FIGHTER_CLIP_KNOCKED_DOWN:
        case FIGHTER_CLIP_DOWN:
            /* The match depends on the nested tests: one && condition is folded into an unsigned range test. */
            if (this->typeEffect.kind < 4) {
                if (this->typeEffect.kind > 0 && !(this->typeEffect.timer & 1)) {
                    emitTypeEffectPuff(this);
                }
            }
            break;
        }
    }
}

/* Constructs an entity of D_8006DB20: Item_init with the same arguments. */
Entity *func_800C9A88(Entity *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind, Vec3 *position,
                      s32 life) {
    Item_init(this, spawner, slot, fight, kind, position, life);
    this->vtable = &D_8006DB20.entries.entity;
    return this;
}

/* The first method of the class of virtual table D_8006DB20: Item_tick. */
void func_800C9AD4(void *this, s32 arg) {
    Item_tick(this, arg);
}

/* A hidden item (HiddenItem_init, virtual table HIDDEN_ITEM_VTABLE; kinds 2 and 4 to 7), derived from Item: made half
 * a turn round, its back shown, until a hit reveals it; it turns back face up and only then can be taken. */
typedef struct HiddenItem {
    /* 0x00 */ Item base;
    /* 0xC4 */ s32 revealed; /* HiddenItem_reveal */
} HiddenItem;

/* Constructs a hidden item: Item_init with the same arguments, turned half round (angle + 0x800), its slot's
 * ITEM_SLOT_HIDDEN bit set. */
HiddenItem *HiddenItem_init(HiddenItem *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind,
                            Vec3 *position, s32 life) {
    Item_init(&this->base.entity, spawner, slot, fight, kind, position, life);
    this->base.entity.vtable = &HIDDEN_ITEM_VTABLE.entries.entity;
    this->revealed = 0;
    this->base.angle += 0x800;
    Item_setSlotFlags(&this->base, ITEM_SLOT_HIDDEN);
    return this;
}

/* The hidden item's tick: once revealed, turns it by 0x200 (of 0x1000) a frame until it is face up, then Item_tick. */
void HiddenItem_tick(HiddenItem *this, s32 arg) {
    if (this->revealed && this->base.angle) {
        this->base.angle = (this->base.angle + 0x200) & 0xFFF;
    }
    Item_tick(&this->base, arg);
}

void Item_touch(Item *this, CollisionSphere *arg);
void HiddenItem_reveal(HiddenItem *this);

/* The hidden item's touch (slot 0x20 of HIDDEN_ITEM_VTABLE): while hidden (and not expiring), a touch that is not an
 * item's, nor that of a fighter who is not attacking (Item_isAttackedBy), reveals it (HiddenItem_reveal); once
 * revealed, Item_touch when it is face up (angle 0). */
void HiddenItem_touch(HiddenItem *this, CollisionSphere *arg) {
    if (this->revealed == 0 && this->base.expiring == 0) {
        /* The match depends on a switch over the entity kinds with three cases: the game's compare tree has
         * 0x20000 at its root (tests ==, then > to the default arm, then 0x10000), which gcc builds only from a
         * third case above 0x20000 that shares the default arm. The kinds above it are ENTITY_KIND_FIGHTER_OBJECT
         * (0x30000) and ENTITY_KIND_STAGE_OBJECT (0x40000), both with collision spheres, and either compiles the
         * same; the case names the first, whose touch reveals the item like the default. Item_touch has the same
         * tree. */
        switch (getToucherKind(this, arg)) {
        case ENTITY_KIND_ITEM:
            break;
        case ENTITY_KIND_FIGHTER:
            if (!Item_isAttackedBy(&this->base, getHitFighter(arg))) {
                break;
            }
            /* fallthrough */
        case ENTITY_KIND_FIGHTER_OBJECT:
        default:
            HiddenItem_reveal(this);
            break;
        }
    } else if (this->base.angle == 0) {
        Item_touch(&this->base, arg);
    }
}

/* Reveals the hidden item: its part disabled for 30 frames, 150 more frames of life, its slot's ITEM_SLOT_HIDDEN
 * bit cleared. */
void HiddenItem_reveal(HiddenItem *this) {
    this->revealed = 1;
    this->base.partDelay = 30;
    this->base.part.flags.bits.disabled = 1;
    this->base.life += 150;
    Item_clearSlotFlags(&this->base, ITEM_SLOT_HIDDEN);
}

/* Constructs a healing item (kinds 11 to 13, virtual table HEAL_ITEM_VTABLE): Item_init with the same arguments. */
Entity *HealItem_init(Entity *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind, Vec3 *position,
                      s32 life) {
    Item_init(this, spawner, slot, fight, kind, position, life);
    this->vtable = &HEAL_ITEM_VTABLE.entries.entity;
    return this;
}

/* The healing item's tick: Item_tick. */
void HealItem_tick(void *this, s32 arg) {
    Item_tick(this, arg);
}

/* A bomb item (BombItem_init, virtual table BOMB_ITEM_VTABLE; kind 14), derived from Item: four particles rise from a
 * point up and to the right of it while it is 60 to 150 frames old; set off by a fighter's touch or at 150 frames, it
 * bursts (ParticleBurst, sound 0x4D, its sphere's radius 0x100) and for 3 frames knocks down the fighters it touches
 * (BombItem_tick, BombItem_touch). */
typedef struct BombItemParticle {
    /* 0x00 */ s16 active;
    /* 0x02 */ s16 frame; /* 0-3, the row of its 16x16 cell; it ends at 4 */
    /* 0x04 */ VECTOR position;
    /* 0x14 */ VECTOR velocity;
} BombItemParticle; /* size 0x24 */

typedef struct BombItem {
    /* 0x00 */ Item base;
    /* 0xC4 */ s32 blastFrames; /* 3 once set off (BombItem_touch, or BombItem_tick at 150 frames), then down to 0 */
    /* 0xC8 */ BombItemParticle particles[4];
} BombItem;

/* Constructs a bomb item: Item_init with the same arguments, not set off, its four particles inactive. */
BombItem *BombItem_init(BombItem *this, ItemSpawner *spawner, s32 slot, Fight *fight, s32 kind, Vec3 *position,
                        s32 life) {
    s32 i;

    Item_init(&this->base.entity, spawner, slot, fight, kind, position, life);
    this->base.entity.vtable = &BOMB_ITEM_VTABLE.entries.entity;
    this->blastFrames = 0;
    /* The match depends on the loop running from the last record (the game clears 0x134 first). */
    for (i = 3; i >= 0; i--) {
        this->particles[i].active = 0;
    }
    return this;
}

void BombItem_tick(BombItem *this, s32 arg);
void BombItem_tick(BombItem *this, s32 arg) {
    s32 i;

    for (i = 0; i < 4; i++) {
        BombItem *item = (BombItem *)((u8 *)this + i * sizeof(BombItemParticle));

        if (item->particles[0].active) {
            item->particles[0].frame++;
            if (item->particles[0].frame >= 4) {
                item->particles[0].active = 0;
            } else {
                s32 x = item->particles[0].position.vx;
                s32 y = item->particles[0].position.vy;
                s32 z = item->particles[0].position.vz;

                x += item->particles[0].velocity.vx;
                y += item->particles[0].velocity.vy;
                z += item->particles[0].velocity.vz;
                item->particles[0].position.vx = x;
                item->particles[0].position.vy = y;
                item->particles[0].position.vz = z;
            }
        }
    }
    if (this->blastFrames == 0) {
        if (this->base.age >= 60) {
            for (i = 0; i < 4; i++) {
                BombItem *item = (BombItem *)((u8 *)this + i * sizeof(BombItemParticle));

                if (item->particles[0].active == 0) {
                    /* Both branches are identical: this control flow is needed for the match. */
                    if (arg || i >= 0) {
                        item->particles[0].active = 1;
                        item->particles[0].frame = 0;
                        this->particles[i].position.vx =
                            this->base.position.vx + 0x60 + (mersenneTwisterGenerate(&this->base.fight->random) & 7);
                        this->particles[i].position.vy =
                            this->base.position.vy - 0x68 + (mersenneTwisterGenerate(&this->base.fight->random) & 7);
                        this->particles[i].position.vz = 0;
                        this->particles[i].velocity.vx =
                            (mersenneTwisterGenerate(&this->base.fight->random) & 0xF) + 0x10;
                        this->particles[i].velocity.vy =
                            (mersenneTwisterGenerate(&this->base.fight->random) & 0x1F) - 0x30;
                        this->particles[i].velocity.vz = 0;
                        break;
                    } else {
                        item->particles[0].active = 1;
                        item->particles[0].frame = 0;
                        this->particles[i].position.vx =
                            this->base.position.vx + 0x60 + (mersenneTwisterGenerate(&this->base.fight->random) & 7);
                        this->particles[i].position.vy =
                            this->base.position.vy - 0x68 + (mersenneTwisterGenerate(&this->base.fight->random) & 7);
                        this->particles[i].position.vz = 0;
                        this->particles[i].velocity.vx =
                            (mersenneTwisterGenerate(&this->base.fight->random) & 0xF) + 0x10;
                        this->particles[i].velocity.vy =
                            (mersenneTwisterGenerate(&this->base.fight->random) & 0x1F) - 0x30;
                        this->particles[i].velocity.vz = 0;
                        break;
                    }
                }
            }
        }
        if (this->base.age >= 0x96) {
            this->blastFrames = 3;
        }
    }
    if (this->blastFrames != 0) {
        if (this->blastFrames == 3) {
            Entity *burst = NEW_ENTITY(0x3C, ParticleBurst_init, 3, &this->base.position, 0x40, 0xC0, 5, 0x808080);

            Fight_addStageEntity(this->base.fight, burst);
            this->base.part.radius = 0x100;
            soundControlPlaySound(&SOUND_CONTROL, 0x4D, 0);
        }
        if (--this->blastFrames == 0) {
            if (this->base.spawner != NULL) {
                ItemSpawner_removeItem(this->base.spawner, &this->base);
            }
            entityDelete(&this->base.entity);
            return;
        }
    }
    Item_tick(&this->base, arg);
}

/* The bomb item's touch (slot 0x20 of BOMB_ITEM_VTABLE). Before it goes off: another item's touch does nothing, an
 * attacking fighter's knocks it away (Item_isAttackedBy) and any other fighter's sets it off, anything else pushes it
 * (Item_applyKnockback). Once set off, a fighter's touch knocks that fighter down away from its facing (a hit of level
 * 1, damage 0x1800, pushed by its mass), and every touch disables the item's part. The switches have Item_touch's
 * three-case tree. The match depends on the backward push kept as an s64 across Fighter_getFacing and on both push
 * components computed into locals before the stores. */
void BombItem_touch(BombItem *this, CollisionSphere *sphere) {
    if (this->blastFrames == 0) {
        switch (getToucherKind(this, sphere)) {
        case ENTITY_KIND_ITEM:
            break;
        case ENTITY_KIND_FIGHTER: {
            Fighter *fighter = (Fighter *)getHitFighter(sphere);

            if (Item_isAttackedBy(&this->base, &fighter->entity)) {
                Item_knockAway(&this->base, fighter);
            } else {
                this->blastFrames = 3;
            }
            break;
        }
        case ENTITY_KIND_FIGHTER_OBJECT:
        default:
            Item_applyKnockback(&this->base);
            break;
        }
        return;
    }
    switch (getToucherKind(this, sphere)) {
    case ENTITY_KIND_ITEM:
        break;
    case ENTITY_KIND_FIGHTER: {
        Fighter *fighter = (Fighter *)getHitFighter(sphere);
        s64 back = ((s64)fighter->mass * -0x1C70) >> 16;
        s32 x = (s32)back * Fighter_getFacing(fighter);
        s32 y = -(s32)(((s64)fighter->mass * 0x4718) >> 16);
        Vec3 push;

        push.vx = x;
        push.vy = y;
        push.vz = 0;
        Fighter_takeHit(fighter, HIT_FLAG_KNOCK_DOWN | 0x1001800, &push, 0);
        this->blastFrames = 3;
        break;
    }
    case ENTITY_KIND_FIGHTER_OBJECT:
    default:
        break;
    }
    this->base.part.flags.bits.disabled = 1;
}

/* Draws the bomb item: each of its four particles as a 16-pixel cell of the explosion sheet while active, then the
 * item itself as its sprite-cell quad, scaled. The match depends on the self alias (the particle position pointer is
 * taken from it) and on the frame offsets held across the second shape setup. */
void BombItem_draw(BombItem *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    Vec3 position;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u8 *packet;
    BombItem *self;
    u_long *ot;
    s32 zShift;
    s32 size;
    s32 i;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    shape.flags = 0;
    self = this;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808080;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = this->base.position.vz - 0x1E;
    for (i = 0; i < 4; i++) {
        if (this->particles[i].active) {
            position = *(Vec3 *)&self->particles[i].position;
            corners[0].vx = corners[2].vx = position.vx - 0x40;
            corners[1].vx = corners[3].vx = position.vx + 0x40;
            corners[0].vy = corners[1].vy = position.vy - 0x40;
            corners[2].vy = corners[3].vy = position.vy + 0x40;
            ((u8 *)&(shape.uv0))[0] = ((u8 *)&(shape.uv2))[0] = 0xF0;
            size = this->particles[i].frame * 16 + 0x100;
            ((u8 *)&(shape.uv1))[0] = ((u8 *)&(shape.uv3))[0] = 0xFF;
            {
                s32 v = size;
                s32 w = this->particles[i].frame * 16 + 0x10F;

                ((u8 *)&(shape.uv0))[1] = ((u8 *)&(shape.uv1))[1] = v;
                ((u8 *)&(shape.uv2))[1] = ((u8 *)&(shape.uv3))[1] = w;
            }
            shape.clut = (0x1F9 << 6) | ((0x210 >> 4) & 0x3F);
            shape.tpage = 0x18;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
    }
    ((u8 *)&(shape.uv0))[0] = ((u8 *)&(shape.uv2))[0] = 0xA0;
    ((u8 *)&(shape.uv1))[0] = ((u8 *)&(shape.uv3))[0] = 0xBF;
    ((u8 *)&(shape.uv0))[1] = ((u8 *)&(shape.uv1))[1] = 0x78;
    ((u8 *)&(shape.uv2))[1] = ((u8 *)&(shape.uv3))[1] = 0x97;
    shape.clut = (0x84 << 6) | ((0x3F0 >> 4) & 0x3F);
    shape.tpage = 0xF;
    size = this->base.scale >> 5;
    position = this->base.position;
    corners[0].vx = corners[2].vx = position.vx - size;
    corners[1].vx = corners[3].vx = position.vx + size;
    corners[0].vy = corners[1].vy = position.vy - size;
    corners[2].vy = corners[3].vy = position.vy + size;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* The HUD popup of an item taken (ItemPopup_init, virtual table ITEM_POPUP_VTABLE): it rises by the fighter's side
 * from (0x30 or 0x110, 0x130) to 0x78, waits 12 frames, and flies off. */
typedef struct ItemPopup {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 itemKind;
    /* 0x1C */ s16 x;
    /* 0x1E */ s16 y;
    /* 0x20 */ s32 frame;
} ItemPopup;

/* Constructs the popup of itemKind for fighter, by its side: x 0x30 for side 0, else 0x110, and y 0x130. */
ItemPopup *ItemPopup_init(ItemPopup *this, Fighter *fighter, s32 itemKind) {
    s16 x;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ITEM_POPUP_VTABLE.entries;
    this->itemKind = itemKind;
    if (Fighter_getSide(fighter) == 0) {
        x = 0x30;
    } else {
        x = 0x110;
    }
    this->x = x;
    this->y = 0x130;
    this->frame = 0;
    return this;
}

/* The destructor of the entity class of vtable ITEM_POPUP_VTABLE, which ItemPopup_init installs. */
void ItemPopup_destroy(Entity *this, s32 flags) {
    this->vtable = &ITEM_POPUP_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The popup's tick: rises by 0x30 while it is below 0x79, and every frame after the 12th; deleted once it is
 * above -0x30. */
void ItemPopup_tick(ItemPopup *this) {
    if (this->y > 0x78) {
        this->y -= 0x30;
    }
    if (this->frame > 12) {
        this->y -= 0x30;
    }
    if (this->y < -0x30) {
        entityDelete(&this->entity);
    } else {
        this->frame++;
    }
}

/* The popup's draw, three slots into the camera's last drawn ones: the item's 24x24 icon (clut row 0x78 + kind)
 * drawn 48x48 around (x, y - 6), then its 64x96 frame (clut row 0x85) around (x, y). */
void ItemPopup_draw(ItemPopup *this, Camera *camera) {
    s32 kind = this->itemKind;
    u_long *ot = camera->ot.lastDrawn + 3;
    s32 clutY = kind + 0x78;
    u8 u = (kind & 3) * 24 + 0xA0;
    u8 v = (kind / 4) * 24;
    s32 x = this->x;
    s32 y = this->y;
    POLY_FT4 *poly = allocPolyFT4();

    setRGB0(poly, 0x80, 0x80, 0x80);
    setXYWH(poly, x - 0x18, y - 0x1E, 0x30, 0x30);
    setUVWH(poly, u, v, 23, 23);
    poly->tpage = 0xF;
    poly->clut = getClut(0x3F0, clutY);
    AddPrim(ot, poly);

    poly = allocPolyFT4();
    setRGB0(poly, 0x80, 0x80, 0x80);
    setXYWH(poly, x - 0x20, y - 0x30, 0x40, 0x60);
    setUVWH(poly, 0xA0, 0x48, 0x1F, 0x2F);
    poly->tpage = 0xF;
    poly->clut = getClut(0x3F0, 0x85);
    AddPrim(ot, poly);
}

/* The HUD icon of a fighter's item effect (ItemEffectIcon_init, virtual table ITEM_EFFECT_ICON_VTABLE): at
 * (0x2C or 0x114, 0xAC) by the side of the fighter it keeps the handle of, while that fighter lives. */
typedef struct ItemEffectIcon {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u32 fighterHandle;
    /* 0x1C */ s32 itemKind;
    /* 0x20 */ s16 x;
    /* 0x22 */ s16 y;
    /* 0x24 */ s32 halfSize;   /* the icon is twice it wide and high (ItemEffectIcon_draw) */
    /* 0x28 */ s32 effectKind; /* the fighter's itemEffect.kind */
    /* 0x2C */ s32 frame;
} ItemEffectIcon;

/* Constructs the effect icon of itemKind for fighter, by its side: x 0x2C for side 0, else 0x114, and y 0xAC. */
ItemEffectIcon *ItemEffectIcon_init(ItemEffectIcon *this, Fighter *fighter, s32 itemKind) {
    s16 x;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ITEM_EFFECT_ICON_VTABLE.entries;
    this->fighterHandle = entityGetHandle(&fighter->entity);
    this->itemKind = itemKind;
    if (Fighter_getSide(fighter) == 0) {
        x = 0x2C;
    } else {
        x = 0x114;
    }
    this->x = x;
    this->y = 0xAC;
    this->halfSize = 0;
    this->effectKind = fighter->itemEffect.kind;
    this->frame = 0;
    return this;
}

/* The destructor of the entity class of vtable ITEM_EFFECT_ICON_VTABLE, which ItemEffectIcon_init installs. */
void ItemEffectIcon_destroy(Entity *this, s32 flags) {
    this->vtable = &ITEM_EFFECT_ICON_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Deletes itself when its fighter is gone, the round is over or the fighter's item effect is not the icon's
 * effectKind; else halfSize follows the sine of the frame ((COS_SIN_TABLE[(frame << 8) & 0xF00].sin + 0x80 >> 11)
 * + 10) and the frame steps. The match depends on forms for the codegen alone: the self alias, which puts this in
 * $s0 and the fighter in $s1 (a plain this puts them the other way round), the index and the sine in locals, the
 * delete wrapped in two nested do-whiles, and a redundant self->frame = frame before the sum. */
void ItemEffectIcon_tick(ItemEffectIcon *this, s32 arg) {
    ItemEffectIcon *self = this;
    Fighter *fighter = (Fighter *)getEntityByHandle(self->fighterHandle);

    if (fighter == NULL || Fight_isRoundOver(Fighter_getScene(fighter)) || fighter->itemEffect.kind == 0 ||
        fighter->itemEffect.kind != self->effectKind) {
        do {
            do {
                entityDelete(&self->entity);
            } while (0);
        } while (0);
    } else {
        s32 frame;
        s32 index;
        s16 sine;

        frame = self->frame;
        index = (frame << 8) & 0xF00;
        sine = COS_SIN_TABLE[index].sin;
        self->frame = frame;
        self->halfSize = ((sine + 0x80) >> 11) + 10;
        self->frame = frame + 1;
    }
}

/* Draws the icon while its fighter lives: a square of twice halfSize around (x, y), the item kind's 24x24 cell of
 * the icon sheet (4 a row from u 0xA0) with the clut of row 0x78 + kind, in the camera's last drawn slot. */
void ItemEffectIcon_draw(ItemEffectIcon *this, Camera *camera) {
    POLY_FT4 *poly;
    u_long *ot;
    s32 kind;
    s32 size;
    s32 clutY;
    u8 u;
    u8 v;

    if (getEntityByHandle(this->fighterHandle) == NULL) {
        return;
    }
    kind = this->itemKind;
    size = this->halfSize * 2;
    ot = camera->ot.lastDrawn;
    clutY = kind + 0x78;
    u = (kind & 3) * 24 + 0xA0;
    v = (kind / 4) * 24;
    poly = allocPolyFT4();
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->x0 = this->x - this->halfSize;
    poly->y0 = this->y - this->halfSize;
    poly->x1 = this->x - this->halfSize + size;
    poly->y1 = this->y - this->halfSize;
    poly->x2 = this->x - this->halfSize;
    poly->y2 = this->y - this->halfSize + size;
    poly->x3 = this->x - this->halfSize + size;
    poly->y3 = this->y - this->halfSize + size;
    poly->u0 = u;
    poly->v0 = v;
    poly->u1 = u + 23;
    poly->v1 = v;
    poly->u2 = u;
    poly->v2 = v + 23;
    poly->u3 = u + 23;
    poly->v3 = v + 23;
    poly->tpage = 0xF;
    poly->clut = getClut(0x3F0, clutY);
    AddPrim(ot, poly);
}

/* The aura of item effects 1 and 2 (ItemEffectAura_init, virtual table ITEM_EFFECT_AURA_VTABLE): for 8 frames, four
 * quads round the point (Fighter_getTopPosition) of the fighter it keeps the handle of, size away from it, in its color
 * times brightness (ItemEffectAura_draw): growing as it fades, or shrinking as it brightens. */
typedef struct ItemEffectAura {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u32 fighterHandle;
    /* 0x1C */ s32 shrinking;
    /* 0x20 */ s32 red;
    /* 0x24 */ s32 green;
    /* 0x28 */ s32 blue;
    /* 0x2C */ Vec3 position;
    /* 0x38 */ u8 unk38[0x3C - 0x38];
    /* 0x3C */ s32 size;
    /* 0x40 */ s32 brightness; /* 0x80 is the color itself */
    /* 0x44 */ s32 frame;
} ItemEffectAura;

/* Constructs an item effect aura round fighter: growing from size 0 at full brightness, or shrinking from 0x140 out of
 * the dark. */
ItemEffectAura *ItemEffectAura_init(ItemEffectAura *this, Fighter *fighter, s32 shrinking, s32 red, s32 green,
                                    s32 blue) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ITEM_EFFECT_AURA_VTABLE.entries;
    this->fighterHandle = entityGetHandle(&fighter->entity);
    this->shrinking = shrinking;
    this->red = red;
    this->green = green;
    this->blue = blue;
    Fighter_getTopPosition(fighter, &this->position);
    this->frame = 0;
    if (this->shrinking == 0) {
        this->size = 0;
        this->brightness = 0x80;
    } else {
        this->size = 0x140;
        this->brightness = 0;
    }
    return this;
}

/* The destructor of the entity class of vtable ITEM_EFFECT_AURA_VTABLE, which ItemEffectAura_init installs. */
void ItemEffectAura_destroy(Entity *this, s32 flags) {
    this->vtable = &ITEM_EFFECT_AURA_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The aura's tick: deletes it once its fighter is gone or after 8 frames, else grows it by 0x28 as it darkens by 0x10
 * (or the other way round when shrinking) and takes the fighter's point again. */
void ItemEffectAura_tick(ItemEffectAura *this) {
    Fighter *fighter = (Fighter *)getEntityByHandle(this->fighterHandle);

    if (fighter == NULL || this->frame >= 8) {
        entityDelete(&this->entity);
    } else {
        if (this->shrinking == 0) {
            this->size += 0x28;
            this->brightness -= 0x10;
        } else {
            this->size -= 0x28;
            this->brightness += 0x10;
        }
        Fighter_getTopPosition(fighter, &this->position);
        this->frame++;
    }
}

void ItemEffectAura_draw(ItemEffectAura *this, s32 arg) {
    Camera *camera;
    VECTOR position;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;
    u32 r;
    u32 g;
    u32 b;
    void *packet;

    if (getEntityByHandle(this->fighterHandle) == NULL) {
        return;
    }
    camera = (Camera *)arg;
    arg = 0;
    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    packet = PRIM_BUFFER_FREE;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xC0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xDF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x9F;
    position = *(VECTOR *)&this->position;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    r = this->red;
    g = this->green;
    b = this->blue;
    r = (u32)(r * this->brightness) >> 7;
    g = (u32)(g * this->brightness) >> 7;
    b = (u32)(b * this->brightness) >> 7;
    shape.color = r | (g << 8) | (b << 16);
    size = this->size;
    shape.clut = getClut(0x210, 0x1FD);
    shape.tpage = 0x38;
    shape.flags = 9;
    corners[0].vx = corners[2].vx = position.vx - size;
    corners[0].vy = corners[1].vy = position.vy - size;
    corners[1].vx = corners[3].vx = position.vx;
    corners[2].vy = corners[3].vy = position.vy;
    packet = buildPolyFT4(&shape, packet, ot, camera->zShift);
    corners[0].vx = corners[2].vx = position.vx + size;
    packet = buildPolyFT4(&shape, packet, ot, camera->zShift);
    corners[0].vy = corners[1].vy = position.vy + size;
    packet = buildPolyFT4(&shape, packet, ot, camera->zShift);
    corners[0].vx = corners[2].vx = position.vx - size;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, camera->zShift);
}

/* Constructs the flare of item effects 4 to 6 (virtual table ITEM_EFFECT_FLARE_VTABLE): a Flare at pos with a life of
 * 8 frames. */
Flare *ItemEffectFlare_init(Flare *this, Vec3 *pos, s32 size, s32 color) {
    Flare_init(this, pos, size, color);
    this->entity.vtable = &ITEM_EFFECT_FLARE_VTABLE.entries;
    this->life = 8;
    return this;
}

/* Constructs Projectile_init's entity with 0xC0, entry index of ITEM_PROJECTILE_ATTACKS, 0xA00 and 2, then the
 * virtual tables ITEM_PROJECTILE_VTABLE (and ITEM_PROJECTILE_HIT_VTABLE for the base at 0x18). */
ItemProjectile *ItemProjectile_init(ItemProjectile *this, Fighter *fighter, Vec3 *position, Vec3 *velocity, s32 index,
                                    s32 angle) {
    Projectile_init(&this->base, fighter, position, velocity, 0xC0, ITEM_PROJECTILE_ATTACKS[index], 0xA00, 2);
    this->base.parts.base.vtable = ITEM_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &ITEM_PROJECTILE_VTABLE.entries;
    this->index = index;
    this->angle = angle & 0xFFF;
    this->pieceFrame = 0;
    return this;
}
void ItemProjectile_throwPiece(ItemProjectile *this);

/* The tick of ItemProjectile: throws a piece (ItemProjectile_throwPiece), steps 0xC8 through 0 to 3, then the
 * base's tick. */
void ItemProjectile_tick(ItemProjectile *this, s32 arg) {
    ItemProjectile_throwPiece(this);
    this->pieceFrame = (this->pieceFrame + 1) & 3;
    Projectile_tick(&this->base, arg);
}

/* Projectile_hit for a derived class of Projectile: only when getHitFighter finds an entity in sum, which also
 * gets Fighter_addScore with 50 on its character (Fighter_getOpponent). */
void ItemProjectile_hit(Projectile *this, CollisionSphere *sum) {
    Entity *target;

    Hit_apply(&this->parts.base, sum);
    Projectile_spawnBurst(this, Projectile_getBurstKind(this));
    target = getHitFighter(sum);
    if (target != NULL) {
        Fighter_addScore(Fighter_getOpponent((Fighter *)target), 50);
        Projectile_spawnHitSpark(this, target);
    }
    entityDelete(&this->parts.entity);
}

extern const MATRIX D_800108B4;

/* Draws the projectile: a square of half side radius around the origin, moved to its position and turned by its
 * angle, with the texture cell of its piece frame. The match depends on the copy of the position to a local it
 * never reads. */
void ItemProjectile_draw(ItemProjectile *this, Camera *camera) {
    MATRIX m;
    VECTOR position;
    SVECTOR corners[4];
    PolyGT4Shape shape;
    u_long *ot;
    s32 size;
    s32 frame;

    m = D_800108B4;
    ot = camera->ot.slots;
    matrixTranslate(&m, this->base.position.vx, this->base.position.vy, this->base.position.vz);
    matrixRotateZ(&m, this->angle);
    setModelMatrix(&m);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.u0 = shape.u2 = 0xE0;
    shape.u1 = shape.u3 = 0xFF;
    position = *(VECTOR *)&this->base.position;
    size = this->base.radius;
    frame = this->pieceFrame;
    corners[0].vx = corners[2].vx = -size;
    corners[1].vx = corners[3].vx = size;
    corners[0].vy = corners[1].vy = -size;
    corners[2].vy = corners[3].vy = size;
    shape.v0 = shape.v1 = frame * 32 + 0x40;
    shape.v2 = shape.v3 = frame * 32 + 0x5F;
    shape.colors[0] = 0x808080;
    shape.tpage = 0x38;
    shape.clut = getClut(0x210, this->index + 0x1FA);
    shape.flags = 9;
    PRIM_BUFFER_FREE = buildPolyGT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
}

struct ItemProjectilePiece *ItemProjectilePiece_init(struct ItemProjectilePiece *this, VECTOR *position,
                                                     VECTOR *velocity, s32 index, s32 angle);

/* Throws a piece (ItemProjectilePiece_init, 0x60 bytes) from the position, a quarter of the velocity backwards in x
 * and y with up to 8 either way at random, as a sibling. */
void ItemProjectile_throwPiece(ItemProjectile *this) {
    VECTOR velocity;
    Entity *child;
    s32 vx;

    /* The match depends on velocity.vx read into a local before the other words are copied (the game loads it
     * first). */
    vx = this->base.velocity.vx;
    velocity.vz = this->base.velocity.vz;
    velocity.pad = this->base.velocityPad;
    velocity.vx = -vx >> 2;
    velocity.vy = -this->base.velocity.vy >> 2;
    velocity.vx += (mersenneTwisterGenerate(&RANDOM) & 0xF) - 8;
    velocity.vy += (mersenneTwisterGenerate(&RANDOM) & 0xF) - 8;
    child = allocEntityMemory(0x60);
    if (child != NULL) {
        ItemProjectilePiece_init(entityOperatorNewAt(0x60, child), (VECTOR *)&this->base.position, &velocity,
                                 this->index, this->angle);
    }
    entityAddSibling(&this->base.parts.entity, child);
}

/* A piece the item projectile throws behind it (ItemProjectilePiece_init, virtual table ITEM_PROJECTILE_PIECE_VTABLE):
 * a Particle on its projectile's row of ITEM_PROJECTILE_PIECE_ANIMS, drawn turned by its angle. */
typedef struct ItemProjectilePiece {
    /* 0x00 */ Particle base;
    /* 0x58 */ s32 index;
    /* 0x5C */ s32 angle;
} ItemProjectilePiece;

extern const EntityVtableData ITEM_PROJECTILE_PIECE_VTABLE;

const SpriteAnimRow ITEM_PROJECTILE_PIECE_ANIMS[3] = {
    { 0xE0, 0x40, 0x20, 0x20, 0x20, 4, 1, 0x7EA1, 0x38 },
    { 0xE0, 0x40, 0x20, 0x20, 0x20, 4, 1, 0x7EE1, 0x38 },
    { 0xE0, 0x40, 0x20, 0x20, 0x20, 4, 1, 0x7F21, 0x38 },
};

/* Constructs a projectile piece: Particle_init on row index of ITEM_PROJECTILE_PIECE_ANIMS, size 0x80 and color
 * 0x404040. */
ItemProjectilePiece *ItemProjectilePiece_init(ItemProjectilePiece *this, VECTOR *position, VECTOR *velocity, s32 index,
                                              s32 angle) {
    /* The match depends on the table's address taken into a local first (the game computes it before index * 20). */
    const SpriteAnimRow *frames = ITEM_PROJECTILE_PIECE_ANIMS;

    Particle_init(&this->base, &frames[index], position, velocity, 0x80, 0x404040, 0);
    this->base.entity.vtable = &ITEM_PROJECTILE_PIECE_VTABLE.entries;
    this->index = index;
    this->angle = angle;
    return this;
}

/* The piece's draw: its sprite turned by its angle about z (Particle_buildShape). The match depends on the copy of
 * the position to a local it never reads and on the order of the chained z stores. */
void ItemProjectilePiece_draw(ItemProjectilePiece *this, Camera *camera) {
    MATRIX m;
    VECTOR position;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;

    m = D_800108B4;
    ot = camera->ot.slots;
    matrixTranslate(&m, this->base.sprite.position.vx, this->base.sprite.position.vy,
                    this->base.sprite.position.vz);
    matrixRotateZ(&m, this->angle);
    setModelMatrix(&m);
    size = this->base.sprite.size;
    position = *(VECTOR *)&this->base.sprite.position;
    corners[0].vz = corners[2].vz = corners[1].vz = corners[3].vz = 0;
    shape.flags = 0;
    corners[0].vx = corners[1].vx = -size;
    corners[2].vx = corners[3].vx = size;
    corners[0].vy = corners[2].vy = -size;
    corners[1].vy = corners[3].vy = size;
    Particle_buildShape(&this->base, &shape, corners);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
}

/* The destructor of the class of virtual table ITEM_HIT_LISTENER_VTABLE: CollisionOwner's, inlined. */
void ItemHitListener_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Constructs an item's hit listener for item (Item_init builds the same inline). */
ItemHitListener *ItemHitListener_init(ItemHitListener *this, ItemView *item) {
    this->base.vtable = ITEM_HIT_LISTENER_VTABLE;
    this->item = item;
    return this;
}

/* The destructor of the entity class of vtable D_8006DB20, which func_800C9A88 installs. */
void func_800CB554(Item *this, s32 flags) {
    Item_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable HIDDEN_ITEM_VTABLE, which HiddenItem_init installs. */
void HiddenItem_destroy(Item *this, s32 flags) {
    Item_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable HEAL_ITEM_VTABLE, which HealItem_init installs. */
void HealItem_destroy(Item *this, s32 flags) {
    Item_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable BOMB_ITEM_VTABLE, which BombItem_init installs. */
void BombItem_destroy(Item *this, s32 flags) {
    Item_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable ITEM_EFFECT_FLARE_VTABLE, which ItemEffectFlare_init installs. */
void ItemEffectFlare_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the UnkPartsEntity38 class of vtables PROJECTILE_VTABLE and PROJECTILE_HIT_VTABLE,
 * which Projectile_init installs: game has 11 identical ones. */
void ItemProjectile_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = PROJECTILE_HIT_VTABLE;
    this->entity.vtable = &PROJECTILE_VTABLE.entries;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node), in the access order the game's compiler used */
    node = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
    this->base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void ItemProjectilePiece_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData ITEM_PROJECTILE_PIECE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Particle_tick),
        VTABLE_ENTRY(0, ItemProjectilePiece_draw),
        VTABLE_ENTRY(0, ItemProjectilePiece_destroy),
    },
    VTABLE_END,
};

const VtableEntry ITEM_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, ItemProjectile_hit),
    VTABLE_ENTRY(-0x18, ItemProjectile_destroy),
    VTABLE_END,
};

const EntityVtableData ITEM_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ItemProjectile_tick),
        VTABLE_ENTRY(0, ItemProjectile_draw),
        VTABLE_ENTRY(0, ItemProjectile_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ITEM_EFFECT_FLARE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Flare_tick),
        VTABLE_ENTRY(0, Flare_draw),
        VTABLE_ENTRY(0, ItemEffectFlare_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ITEM_EFFECT_AURA_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ItemEffectAura_tick),
        VTABLE_ENTRY(0, ItemEffectAura_draw),
        VTABLE_ENTRY(0, ItemEffectAura_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ITEM_EFFECT_ICON_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ItemEffectIcon_tick),
        VTABLE_ENTRY(0, ItemEffectIcon_draw),
        VTABLE_ENTRY(0, ItemEffectIcon_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ITEM_POPUP_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ItemPopup_tick),
        VTABLE_ENTRY(0, ItemPopup_draw),
        VTABLE_ENTRY(0, ItemPopup_destroy),
    },
    VTABLE_END,
};
const ItemVtableData BOMB_ITEM_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, BombItem_tick),
            VTABLE_ENTRY(0, BombItem_draw),
            VTABLE_ENTRY(0, BombItem_destroy),
        },
        VTABLE_ENTRY(0, BombItem_touch),
    },
    VTABLE_END,
};

const ItemVtableData HEAL_ITEM_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, HealItem_tick),
            VTABLE_ENTRY(0, Item_draw),
            VTABLE_ENTRY(0, HealItem_destroy),
        },
        VTABLE_ENTRY(0, Item_touch),
    },
    VTABLE_END,
};

const ItemVtableData HIDDEN_ITEM_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, HiddenItem_tick),
            VTABLE_ENTRY(0, Item_draw),
            VTABLE_ENTRY(0, HiddenItem_destroy),
        },
        VTABLE_ENTRY(0, HiddenItem_touch),
    },
    VTABLE_END,
};

const ItemVtableData D_8006DB20 VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, func_800C9AD4),
            VTABLE_ENTRY(0, Item_draw),
            VTABLE_ENTRY(0, func_800CB554),
        },
        VTABLE_ENTRY(0, Item_touch),
    },
    VTABLE_END,
};

const ItemVtableData ITEM_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Item_tick),
            VTABLE_ENTRY(0, Item_draw),
            VTABLE_ENTRY(0, Item_destroy),
        },
        VTABLE_ENTRY(0, Item_touch),
    },
    VTABLE_END,
};

const VtableEntry ITEM_HIT_LISTENER_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, ItemHitListener_onHit),
    VTABLE_ENTRY(0, ItemHitListener_destroy),
    VTABLE_END,
};

const EntityVtableData ITEM_SPAWNER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ItemSpawner_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, ItemSpawner_destroy),
    },
    VTABLE_END,
};
const u32 ITEM_PROJECTILE_ATTACKS[3] = { 0x81001000, 0x82001000, 0x83001000 };
