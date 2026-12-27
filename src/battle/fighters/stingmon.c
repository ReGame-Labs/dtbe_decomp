/* Stingmon (CHARACTER_STINGMON): the fighter createFighter builds for it, its moves, and the entities they spawn: the
 * special move 1's projectile, the special move 2's hitboxes and effects, the special move 3's hitbox, effect and
 * sparks, and the attack 3's hitbox. */

#include "common.h"
#include "battle/game_classes.h"
#include "battle/stage_objects.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/math/block_copy.h"
#include "engine/gfx/scene_graph.h"

/* transformGetWorld of a scene object's transform, inline. The match depends on the parent being read through object
 * and the rest through transform. */
static inline MATRIX *getWorldMatrix(SceneObject *object) {
    Transform *transform = &object->transform;
    Transform *parent;

    if (object->transform.valid) {
        return &object->transform.world;
    }
    parent = object->transform.parent;
    if (parent == NULL || parent == transform) {
        return copyMatrix(&object->transform.world, &object->transform.local.m);
    }
    object->transform.valid = 1;
    return matrixMul(&object->transform.world, transformGetWorld(parent), &object->transform.local.m);
}

void Stingmon_spawnSpecial1Projectile(Fighter *this, s32 air);
extern const VtableEntry STINGMON_ATTACK3_HITBOX_HIT_VTABLE[];
extern const EntityVtableData STINGMON_ATTACK3_HITBOX_VTABLE;
extern const EntityVtableData STINGMON_SPECIAL3_EFFECT_VTABLE;
extern const EntityVtableData STINGMON_SPECIAL2_FLASH_VTABLE;
extern const EntityVtableData STINGMON_SPECIAL2_EFFECT_VTABLE;
extern const VtableEntry STINGMON_SPECIAL2_HITBOX_HIT_VTABLE[];
extern const EntityVtableData STINGMON_SPECIAL2_HITBOX_VTABLE;
extern const FighterVtableData STINGMON_VTABLE;

/* Stingmon's class (CHARACTER_STINGMON). */
typedef struct Stingmon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ u16 inSpecial3; /* set every frame of the special move 3, cleared by endMove */
} Stingmon;

/* The special move 3's hitbox: sixteen points around a centre; it can hold the opponent. */
typedef struct StingmonSpecial3Hitbox {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Hit hit;
    /* 0x034 */ u8 unk34[0x38 - 0x34];
    /* 0x038 */ CollisionSphere part;
    /* 0x080 */ Fighter *fighter;
    /* 0x084 */ Fight *fight;
    /* 0x088 */ u16 releaseTick;      /* 60 - ticks when it takes hold of the opponent */
    /* 0x08A */ u16 holdingOpponent; /* while set, the destructor releases the opponent (Fighter_hold(0)) */
    /* 0x08C */ u16 state;
    /* 0x08E */ u16 ticks;
    /* 0x090 */ u16 stateFrames;
    /* 0x092 */ u16 pointCount;
    /* 0x094 */ s16 vramY;
    /* 0x096 */ u8 pointShades[16];
    /* 0x0A6 */ u8 unkA6[2];
    /* 0x0A8 */ s32 scale;
    /* 0x0AC */ Vec3 center;
    /* 0x0B8 */ u8 unkB8[4];
    /* 0x0BC */ Vec3 position; /* StingmonSpecial3Hitbox_init's third argument */
    /* 0x0C8 */ u8 unkC8[4];
    /* 0x0CC */ VECTOR points[16];
    /* 0x1CC */ s32 pointSizes[16];
    /* 0x20C */ s16 pointAngles[16];
} StingmonSpecial3Hitbox;
void Stingmon_spawnAttack3Hitbox(Stingmon *this);

/* Builds Stingmon: a Fighter with its own vtable, inSpecial3 0. */
Stingmon *Stingmon_init(Stingmon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &STINGMON_VTABLE.entries.entity;
    this->inSpecial3 = 0;
    return this;
}

/* Stingmon's destructor. */
void Stingmon_destroy(Entity *this, s32 flags) {
    this->vtable = &STINGMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Ends a move: clears inSpecial3. */
void Stingmon_endMove(Stingmon *this) {
    this->inSpecial3 = 0;
}

/* Stingmon_dashAttack's local table of four entries, copied whole from its constant. */
typedef struct StingmonAttackTrailPoints {
    TrailPoint entries[4];
} StingmonAttackTrailPoints;

/* The points (Trail_init's table) of the dash attack's and the up attack's trails. */
const StingmonAttackTrailPoints STINGMON_ATTACK_TRAIL_POINTS = { {
    { 0xD, { 0, 0x40, 0, 0 }, { 0x00, 0x00, 0x00, 0x00 } },
    { 0xD, { 0, 0x56, 0, 0 }, { 0x80, 0xFF, 0x80, 0x00 } },
    { 0, { 0x14, 0x25, -0xB, 0 }, { 0x80, 0xFF, 0x80, 0x00 } },
    { 0, { 0x16, 0x3B, -0xB, 0 }, { 0x00, 0x00, 0x00, 0x00 } },
} };

/* Dash attack: Fighter's, with a trail (a copy of STINGMON_ATTACK_TRAIL_POINTS, 4, 5, 5) at frame 8. */
void Stingmon_dashAttack(Fighter *this, s32 frame) {
    StingmonAttackTrailPoints table;
    Entity *child;

    table = STINGMON_ATTACK_TRAIL_POINTS;
    Fighter_dashAttack(this, frame);
    if (frame == 8) {
        child = allocEntityMemory(0x690);
        if (child != NULL) {
            Trail_init(entityOperatorNewAt(0x690, child), this, table.entries, 4, 5, 5);
        }
        Fighter_addEntity(this, child);
    }
}

/* Attack 3: Fighter's, with the hitbox at frame 5. */
void Stingmon_attack3(Stingmon *this, s32 frame) {
    Fighter_attack3(&this->base, frame);
    if (frame == 5) {
        Stingmon_spawnAttack3Hitbox(this);
    }
}

/* Throw: Fighter's; at frame 0 the opponent is held (6) flinching and both fighters stop; at frame 6 the fighter
 * lets go unless it is on the ground, else hits the opponent forward and up; from frame 21 Fighter_setCancelable. */
void Stingmon_throw(Fighter *this, s32 frame) {
    Fighter *opponent;
    Vec3 vel;
    s16 side;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    if (frame == 0) {
        Fighter_hold(opponent, 6);
        Fighter_setClip(opponent, FIGHTER_CLIP_FLINCH, 0, 0);
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        this->velocity.vz = 0;
        this->velocityPad = 0;
    }
    if (frame == 6) {
        if (!Fighter_isOnGround(this)) {
            Fighter_stopActionClip(this);
            return;
        }
        side = Fighter_getFacing(this);
        vel.vx = side * 0xE38;
        vel.vy = -0x71C0;
        vel.vz = 0;
        Fighter_takeHit(opponent, 0x5B8C2700, &vel, 2);
    }
    if (frame >= 21) {
        Fighter_setCancelable(this);
    }
}

/* Special move 1: its clip and the voice at frame 0, the projectile at frame 10. */
void Stingmon_special1(Fighter *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL1, 0, 0, -1);
        Fighter_playVoice(this, 0xEF);
        break;
    case 10:
        Stingmon_spawnSpecial1Projectile(this, 0);
        break;
    }
}

void Stingmon_spawnSpecial2Hitbox(Fighter *this, s32 air);
void Stingmon_spawnSpecial2Effect(Fighter *this, s32 air);
struct StingmonSpecial2Flash *StingmonSpecial2Flash_init(struct StingmonSpecial2Flash *this, Fighter *fighter,
                                                         Vec3 *position);

/* Special move 2: frame 0 plays its clip and the voice, stops the horizontal velocity and spawns the hitbox; frame 4
 * the flash at the fighter's position; even frames 6-14 the effect; frames 5-17 accelerate by 0x71C0
 * forward; the horizontal force and velocity stop once Fighter_isActionClipDone holds. */
void Stingmon_special2(Fighter *this, s32 frame) {
    Vec3 position;

    Fighter_lockSteering(this);
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL2, 0, 0, -1);
        this->velocity.vx = 0;
        Fighter_playVoice(this, 0xF0);
        Stingmon_spawnSpecial2Hitbox(this, 0);
        break;
    case 4:
        Fighter_getPosition(this, &position);
        Fighter_addEntity(this, NEW_ENTITY(0x3C, StingmonSpecial2Flash_init, this, &position));
        break;
    }
    if (frame >= 6 && frame < 16) {
        /* The match depends on even being a value (do_store_flag's xori/andi), not a test in the if. */
        s32 even = (frame & 1) == 0;

        if (even) {
            Stingmon_spawnSpecial2Effect(this, 0);
        }
    }
    if (frame >= 5 && frame < 18) {
        Fighter_accelerateTo(this, Fighter_getFacing(this) * 0x71C0);
    }
    if (Fighter_isActionClipDone(this)) {
        this->force.vx = 0;
        this->velocity.vx = 0;
    }
}

Unk8008E9B4 *StingmonSpecial3Spark_init(Unk8008E9B4 *this, Fighter *owner, Fight *fight, Vec3 *pos, s32 size);
void Stingmon_spawnSpecial3Effect(Stingmon *this);
void Stingmon_spawnSpecial3Hitbox(Stingmon *this);

/* Special move 3 (no Fighter_special3): at frame 0 its clip, the gauge cost, sixteen sparks
 * (StingmonSpecial3Spark_init) of growing size at the fighter, the voice and 12 invulnerable frames; at frame 10 the
 * effect and the hitbox. Every frame sets inSpecial3. */
void Stingmon_special3(Stingmon *this, s32 frame) {
    switch (frame) {
    case 0: {
        Fight *fight;
        Vec3 position;
        s32 i;

        Fighter_playActionClip(&this->base, FIGHTER_CLIP_SPECIAL3, 0, 0, -1);
        Fighter_addGauge(&this->base, -0x10000);
        fight = Fighter_getScene(&this->base);
        Fighter_getPosition(&this->base, &position);
        for (i = 0; i < 16; i++) {
            Entity *spark = allocEntityMemory(0x58);

            if (spark != NULL) {
                StingmonSpecial3Spark_init(entityOperatorNewAt(0x58, spark), &this->base, fight, &position,
                                           0x400 + i * 0x180);
            }
            Fighter_addEntity(&this->base, spark);
        }
        Fighter_playVoice(&this->base, 0xF1);
        this->base.invulnerableFrames = 12;
        break;
    }
    case 10:
        Stingmon_spawnSpecial3Effect(this);
        Stingmon_spawnSpecial3Hitbox(this);
        break;
    }
    this->inSpecial3 = 1;
}

/* Up attack in the air (no Fighter_airUpAttack run): parts 0x10 hit up from frame 0 with attack 2's damage, a lift at
 * frame 3, parts 0x20 hit forward from frame 13 until frame 20; a rise is braked every frame, and from frame 17
 * Fighter_setCancelable. */
void Stingmon_airUpAttack(Fighter *this, s32 frame) {
    const FighterParams *params = Fighter_getParams(this);

    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_UP_ATTACK, 2, 0, -1);
        this->velocity.vy = 0;
        Fighter_setAttackParts(this, 0x10);
        this->hitDamage = params->attacks[1].hitDamage;
        this->hitKnockback.vy = -0x7FF8;
        break;
    case 3:
        this->force.vy -= ((s64)this->mass * 0x6388) >> 16;
        break;
    case 13:
        this->attackParts = 0;
        Fighter_setAttackParts(this, 0x20);
        this->hitDamage = params->attacks[1].hitDamage;
        this->hitKnockback.vx = Fighter_getFacing(this) * 0x1554;
        this->hitKnockback.vy = -0xE38;
        break;
    case 20:
        this->attackParts = 0;
        break;
    }
    if (this->velocity.vy > 0) {
        this->force.vy -= this->velocity.vy;
    }
    if (frame >= 17) {
        Fighter_setCancelable(this);
    }
}

/* Special move 1 in the air: its clip and the voice at frame 0; at frame 9 the fighter stops, is pushed back and up
 * and fires the projectile; frames 10-21 brake a fall. */
void Stingmon_airSpecial1(Fighter *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL1, 2, 0, -1);
        Fighter_playVoice(this, 0xEF);
        break;
    case 9: {
        s32 push = ((s64)this->mass * 0x1554) >> 16;

        this->velocity.vx = this->velocity.vy = 0;
        this->force.vx += push * -Fighter_getFacing(this);
        this->force.vy -= ((s64)this->mass * 0x4718) >> 16;
        Stingmon_spawnSpecial1Projectile(this, 1);
        break;
    }
    }
    if (frame >= 10 && frame < 22) {
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

/* Special move 2 in the air: its clip, a stop and lift and the voice at frame 0; frames 1-7 brake a fall; at frame 8
 * the hitbox and a push forward and down; even frames 10-18 the effect; Fighter_setCancelable from frame 24. */
void Stingmon_airSpecial2(Fighter *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL2, 2, 0, -1);
        this->velocity.vy = 0;
        this->force.vy -= ((s64)this->mass * 0x38E0) >> 16;
        Fighter_playVoice(this, 0xF0);
        break;
    case 8: {
        s32 push;
        s32 drop;

        Stingmon_spawnSpecial2Hitbox(this, 1);
        push = ((s64)this->mass * 0x38E0) >> 16;
        this->force.vx += push * Fighter_getFacing(this);
        /* The match depends on the downward push in its own local, like the forward one. */
        drop = ((s64)this->mass * 0x1C70) >> 16;
        this->force.vy += drop;
        break;
    }
    }
    if (frame >= 9 && frame < 19) {
        /* The match depends on even being a value (do_store_flag's xori/andi), not a test in the if. */
        s32 even = (frame & 1) == 0;

        if (even) {
            Stingmon_spawnSpecial2Effect(this, 1);
        }
    }
    if (frame >= 1 && frame < 8) {
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
    if (frame >= 24) {
        Fighter_setCancelable(this);
    }
}

/* Up attack: frame 0 its clip, the velocity stopped; frame 4 a push forward of 0xE38 times the mass (16.16) and attack
 * parts 0x20 with hit 0x439012E6 and an upward knockback of 0x6388 times the opponent's mass; frame 10 a trail (a copy
 * of STINGMON_ATTACK_TRAIL_POINTS, 4, 6, 6); frame 12 the same parts with 0x4B9012E6 and a downward knockback; frame 19
 * clears the attack parts; from frame 17 the force brakes a quarter of the horizontal velocity. The match depends on
 * hitKnockback.vy being set before hitKind and the rest of hitKnockback: the game loads opponent->mass before those
 * stores, which a store through this (it may alias opponent) would keep it after. */
void Stingmon_upAttack(Fighter *this, s32 frame) {
    StingmonAttackTrailPoints table;
    Fighter *opponent;
    Entity *child;

    table = STINGMON_ATTACK_TRAIL_POINTS;
    opponent = Fighter_getOpponent(this);
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_UP_ATTACK, 0, 0, -1);
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        this->velocity.vz = 0;
        this->velocityPad = 0;
        break;
    case 4: {
        s64 speed;

        this->velocity.vx = 0;
        speed = ((s64)this->mass * 0xE38) >> 16;
        this->force.vx += (s32)speed * Fighter_getFacing(this);
        this->hitDamage = 0x439012E6;
        Fighter_setAttackParts(this, 0x20);
        this->hitKnockback.vy = -(s32)(((s64)opponent->mass * 0x6388) >> 16);
        this->hitKnockback.vx = 0;
        this->hitKnockback.vz = 0;
        this->hitKind = 1;
        break;
    }
    case 10:
        child = allocEntityMemory(0x690);
        if (child != NULL) {
            Trail_init(entityOperatorNewAt(0x690, child), this, table.entries, 4, 6, 6);
        }
        Fighter_addEntity(this, child);
        break;
    case 12:
        this->hitDamage = 0x4B9012E6;
        Fighter_setAttackParts(this, 0x20);
        this->hitKnockback.vy = ((s64)opponent->mass * 0x6388) >> 16;
        this->hitKnockback.vx = 0;
        this->hitKnockback.vz = 0;
        this->hitKind = 1;
        break;
    case 19:
        this->attackParts = 0;
        break;
    }
    if (frame >= 17) {
        this->force.vx += -this->velocity.vx >> 2;
    }
}

extern const EntityVtableData STINGMON_SPECIAL3_SPARK_VTABLE;

/* Constructs the special move 3's spark (Imperialdramon's special move 3 spark), aged 12 with a life of 24. */
Unk8008E9B4 *StingmonSpecial3Spark_init(Unk8008E9B4 *this, Fighter *owner, Fight *fight, Vec3 *pos, s32 size) {
    Flare_init(&this->base, pos, size, 0xFFC080);
    this->base.entity.vtable = &STINGMON_SPECIAL3_SPARK_VTABLE.entries;
    this->unk54 = owner;
    this->base.age = 12;
    this->base.life = 24;
    return this;
}

/* The special move 3's spark's tick: Flare_tick, then puts the world position of the
 * owner's point 3 (Fighter_getNodePosition) at its position. */
void StingmonSpecial3Spark_tick(Unk8008E9B4 *this, s32 arg) {
    VECTOR origin;

    Flare_tick(&this->base);
    /* The match depends on filling origin after the call, one field at a time. */
    origin.vx = 0;
    origin.vy = 0;
    origin.vz = 0;
    origin.pad = 0;
    Fighter_getNodePosition(this->unk54, &this->base.position, 3, &origin);
}

/* The special move 1's projectile's offset from the fighter's point 20. */
const VECTOR STINGMON_SPECIAL1_PROJECTILE_OFFSET = { 0, 0x64, 0, 0x1000 };

struct StingmonSpecial1Projectile *StingmonSpecial1Projectile_init(struct StingmonSpecial1Projectile *this,
                                                                   Fighter *fighter, Vec3 *position, Vec3 *velocity);

/* Spawns the special move 1's projectile at the fighter's point 20 (moved by STINGMON_SPECIAL1_PROJECTILE_OFFSET):
 * forward at 112 per frame, or in the air (1 from airSpecial1) forward and down at 90. */
void Stingmon_spawnSpecial1Projectile(Fighter *this, s32 air) {
    VECTOR offset = STINGMON_SPECIAL1_PROJECTILE_OFFSET;
    VECTOR position;
    Vec3 velocity;
    Entity *child;

    Fighter_getNodePosition(this, &position, 20, &offset);
    if (air == 0) {
        velocity.vx = Fighter_getFacing(this) * 112;
        velocity.vy = 0;
    } else {
        velocity.vx = Fighter_getFacing(this) * 90;
        velocity.vy = 90;
    }
    velocity.vz = 0;
    child = allocEntityMemory(0xE0);
    if (child != NULL) {
        StingmonSpecial1Projectile_init(entityOperatorNewAt(0xE0, child), this, (Vec3 *)&position, &velocity);
    }
    Fighter_addEntity(this, child);
}

struct StingmonSpecial2Hitbox *StingmonSpecial2Hitbox_init(struct StingmonSpecial2Hitbox *this, Fighter *fighter,
                                                           Vec3 *position, VECTOR *velocity, Fight *list);

/* Spawns the special move 2's hitbox at the fighter's position, flying forward at 0x4718 times the mass (16.16). Its
 * velocity's z carries air (1 from airSpecial2), which StingmonSpecial2Hitbox_init reads. */
void Stingmon_spawnSpecial2Hitbox(Fighter *this, s32 air) {
    Vec3 position;
    VECTOR velocity;
    Fight *list;
    s64 speed;
    Entity *child;

    list = Fighter_getScene(this);
    Fighter_getPosition(this, &position);
    speed = ((s64)this->mass * 0x4718) >> 16;
    velocity.vx = (s32)speed * Fighter_getFacing(this);
    velocity.vy = 0;
    velocity.vz = air;
    child = allocEntityMemory(0xC0);
    if (child != NULL) {
        StingmonSpecial2Hitbox_init(entityOperatorNewAt(0xC0, child), this, &position, &velocity, list);
    }
    Fighter_addEntity(this, child);
}

struct StingmonSpecial2Effect *StingmonSpecial2Effect_init(struct StingmonSpecial2Effect *this, Fighter *fighter,
                                                           Vec3 *position, s32 air);

/* Spawns the special move 2's effect at the fighter's point 20, 128 ahead and 0x40 up (with air, 0x1B down), z 0. */
void Stingmon_spawnSpecial2Effect(Fighter *this, s32 air) {
    VECTOR position;
    VECTOR origin;
    Entity *child;
    s32 y;

    origin.vx = 0;
    origin.vy = 0;
    origin.vz = 0;
    origin.pad = 0;
    Fighter_getNodePosition(this, &position, 20, &origin);
    position.vx += Fighter_getFacing(this) * 128;
    y = position.vy;
    position.vz = 0;
    /* The match depends on storing the default height first and overwriting it with air */
    position.vy = y - 0x40;
    if (air != 0) {
        position.vy = y + 0x1B;
    }
    child = allocEntityMemory(0x3C);
    if (child != NULL) {
        StingmonSpecial2Effect_init(entityOperatorNewAt(0x3C, child), this, (Vec3 *)&position, air);
    }
    Fighter_addEntity(this, child);
}

/* Stingmon_spawnSpecial3Hitbox's local table: the points of its four trails, two each, copied whole from its
 * constant. */
typedef struct StingmonSpecial3Trails {
    TrailPoint trails[4][2];
} StingmonSpecial3Trails;

/* The points of the special move 3's four trails: trail i follows node 7 - i, from the node to an offset from it. */
const StingmonSpecial3Trails STINGMON_SPECIAL3_TRAILS = { {
    {
        { 7, { 0, 0, 0, 0 }, { 0xFF, 0x80, 0xFF, 0x00 } },
        { 7, { 0x61, 0x86, -0x89, 0 }, { 0x08, 0x08, 0x20, 0x00 } },
    },
    {
        { 6, { 0, 0, 0, 0 }, { 0xFF, 0x80, 0xFF, 0x00 } },
        { 6, { 0x40, 0x108, -0x25, 0 }, { 0x08, 0x08, 0x20, 0x00 } },
    },
    {
        { 5, { 0, 0, 0, 0 }, { 0xFF, 0x80, 0xFF, 0x00 } },
        { 5, { -0x61, 0x86, -0x89, 0 }, { 0x08, 0x08, 0x20, 0x00 } },
    },
    {
        { 4, { 0, 0, 0, 0 }, { 0xFF, 0x80, 0xFF, 0x00 } },
        { 4, { -0x40, 0x108, -0x25, 0 }, { 0x08, 0x08, 0x20, 0x00 } },
    },
} };

StingmonSpecial3Hitbox *StingmonSpecial3Hitbox_init(StingmonSpecial3Hitbox *this, Stingmon *fighter, Vec3 *position,
                                                    VECTOR *knockback, Fight *fight);

/* Spawns the special move 3's hitbox 640 in front of the fighter and 0xF0 up, with no knockback, then four trails
 * (two points each from STINGMON_SPECIAL3_TRAILS, 8 long, recorded 60 frames). */
void Stingmon_spawnSpecial3Hitbox(Stingmon *this) {
    StingmonSpecial3Trails table;
    Vec3 position;
    VECTOR knockback;
    Fight *fight;
    Entity *child;
    s32 i;

    table = STINGMON_SPECIAL3_TRAILS;
    fight = Fighter_getScene(&this->base);
    Fighter_getPosition(&this->base, &position);
    position.vx += Fighter_getFacing(&this->base) * 640;
    position.vy -= 0xF0;
    knockback.vx = 0;
    knockback.vy = 0;
    knockback.vz = 0;
    knockback.pad = 0;
    child = allocEntityMemory(0x22C);
    if (child != NULL) {
        StingmonSpecial3Hitbox_init(entityOperatorNewAt(0x22C, child), this, &position, &knockback, fight);
    }
    Fighter_addEntity(&this->base, child);
    for (i = 0; i < 4; i++) {
        child = allocEntityMemory(0x690);
        if (child != NULL) {
            Trail_init(entityOperatorNewAt(0x690, child), &this->base, table.trails[i], 2, 8, 60);
        }
        Fighter_addEntity(&this->base, child);
    }
}

struct StingmonSpecial3Effect *StingmonSpecial3Effect_init(struct StingmonSpecial3Effect *this, Stingmon *owner,
                                                           Vec3 *position);

/* Spawns the special move 3's effect 640 ahead of the fighter and 0xF0 up. */
void Stingmon_spawnSpecial3Effect(Stingmon *this) {
    Vec3 position;
    Entity *child;

    Fighter_getPosition(&this->base, &position);
    position.vx += Fighter_getFacing(&this->base) * 640;
    position.vy -= 0xF0;
    child = allocEntityMemory(0x1F4);
    if (child != NULL) {
        StingmonSpecial3Effect_init(entityOperatorNewAt(0x1F4, child), this, &position);
    }
    Fighter_addEntity(&this->base, child);
}

/* The attack 3's hitbox: a hit part of radius 0x80 drawn as a textured quad. */
typedef struct StingmonAttack3Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Fighter *owner;
    /* 0x84 */ u8 shade; /* the quad's gray level: up to 0x80, then down to 0 */
    /* 0x86 */ u16 state;
    /* 0x88 */ u16 frames;
    /* 0x8A */ s16 vramY; /* Fighter_getVramY of the owner */
    /* 0x8C */ Vec3 position;
    /* 0x98 */ s32 positionPad;
    /* 0x9C */ SVECTOR corners[4]; /* x -0x20, y 0x54 or 0x17C, z +-0x20 */
} StingmonAttack3Hitbox; /* size 0xBC */

StingmonAttack3Hitbox *StingmonAttack3Hitbox_init(StingmonAttack3Hitbox *this, Fighter *fighter, Vec3 *position,
                                                  VECTOR *velocity, Fight *list);

/* Spawns the attack 3's hitbox at the fighter's position, flying forward at 0x38E0 and up at 0x1C70 times the mass
 * (16.16). */
void Stingmon_spawnAttack3Hitbox(Stingmon *this) {
    Vec3 position;
    VECTOR velocity;
    Fight *list;
    s64 speed;
    Entity *child;

    list = Fighter_getScene(&this->base);
    Fighter_getPosition(&this->base, &position);
    speed = ((s64)this->base.mass * 0x38E0) >> 16;
    velocity.vx = (s32)speed * Fighter_getFacing(&this->base);
    velocity.vy = -(s32)(((s64)this->base.mass * 0x1C70) >> 16);
    velocity.vz = 0;
    child = allocEntityMemory(0xBC);
    if (child != NULL) {
        StingmonAttack3Hitbox_init(entityOperatorNewAt(0xBC, child), &this->base, &position, &velocity, list);
    }
    Fighter_addEntity(&this->base, child);
}

/* The special move 2's hitbox, an UnkPartsEntity38. */
typedef struct StingmonSpecial2Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Fighter *fighter;
    /* 0x84 */ u16 frame;
    /* 0x86 */ s16 facing; /* the character's (Fighter_getFacing) */
    /* 0x88 */ u8 holdFrames;   /* 10, or 3: the frames state 2 waits */
    /* 0x89 */ u8 brightness;   /* rises to 0x80 in state 1, falls to 0 in state 3 */
    /* 0x8A */ u16 state;
    /* 0x8C */ u16 stateFrames;  /* state 2's frame count */
    /* 0x8E */ s16 vramY;  /* the character's 0x440 (Fighter_getVramY) */
    /* 0x90 */ VECTOR position; /* the character's point 20 (Fighter_getNodePosition) */
    /* 0xA0 */ SVECTOR corners[4];
} StingmonSpecial2Hitbox;

/* Builds a special move 2 hitbox for fighter at position with velocity (its z selects state 0 with holdFrames 10 and
 * part flag 1, or state 1 with holdFrames 3) and adds its sphere to fighter's side of list. */
StingmonSpecial2Hitbox *StingmonSpecial2Hitbox_init(StingmonSpecial2Hitbox *this, Fighter *fighter, Vec3 *position,
                                                    VECTOR *velocity, Fight *list) {
    CollisionSphere *part;
    s32 x, y, z;

    entityInit(&this->parts.entity, 0x30000);
    Hit_init(&this->parts.base, fighter, 0x7AC1FD9, (Vec3 *)velocity, 1);
    this->parts.base.vtable = STINGMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &STINGMON_SPECIAL2_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, position, 0x80, &this->parts.base);
    this->vramY = Fighter_getVramY(fighter);
    this->facing = Fighter_getFacing(fighter);
    this->fighter = fighter;
    this->state = 0;
    this->stateFrames = 0;
    this->brightness = 0;
    this->frame = 0;
    if (velocity->vz == 0) {
        this->holdFrames = 10;
        this->state = 0;
    } else {
        this->holdFrames = 3;
        this->state = 1;
    }
    this->corners[0].vx = this->corners[1].vx = this->corners[2].vx = this->corners[3].vx = 0x20;
    this->corners[0].vy = this->corners[1].vy = 0x54;
    this->corners[2].vy = this->corners[3].vy = 0x17C;
    this->corners[0].vz = this->corners[2].vz = 0x20;
    this->corners[1].vz = this->corners[3].vz = -0x20;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    part = &this->parts.part;
    this->parts.part.entity = &this->parts.entity;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    if (Fighter_getSide(this->fighter) == 0) {
        Fight_addSide0Shape(list, &part->link);
    } else {
        Fight_addSide1Shape(list, &part->link);
    }
    Fighter_playSound(this->fighter, 0xEB);
    if (this->holdFrames == 10) {
        this->parts.part.flags.word |= 1;
    }
    return this;
}

/* The special move 2 hitbox's destructor. */
void StingmonSpecial2Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = STINGMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->entity.vtable = &STINGMON_SPECIAL2_HITBOX_VTABLE.entries;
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

VECTOR STINGMON_SPECIAL2_HITBOX_OFFSET = { 0x20, 0x94, 0, 0x1000 };

/* The special move 2 hitbox's tick: states 0-3 fade brightness in, hold it holdFrames frames and fade it out, then
 * it deletes itself; with holdFrames 10, frame 7 launches it (Hit_set and a velocity from the character's unk3C4
 * and side). Its part follows the character's point 20; flag 1 of the part is set from frame 16 (23 with 10).
 * The match depends on: the two flag clears as two statements (the game ands with -3 and -2, one store); vx and
 * vy computed before the stores (the game reads the character again before storing vx); the flag 1 test as one
 * branch per threshold (cross-jumping shares their tail; one ternary condition lays the branches out otherwise). */
void StingmonSpecial2Hitbox_tick(StingmonSpecial2Hitbox *this) {
    switch (this->state) {
    case 0:
        if (this->holdFrames == 10 && this->frame < 3) {
            break;
        }
        this->parts.part.flags.bits.touched = 0;
        this->parts.part.flags.bits.disabled = 0;
        this->state++;
    case 1:
        this->brightness += (0x84 - this->brightness) >> 2;
        if ((s8)this->brightness >= 0) {
            break;
        }
        this->brightness = 0x80;
        this->stateFrames = 0;
        this->state++;
    case 2:
        if (++this->stateFrames < this->holdFrames) {
            break;
        }
        this->state++;
    case 3:
        this->brightness -= (this->brightness + 4) >> 2;
        if (this->brightness != 0) {
            break;
        }
        this->state++;
    case 4:
        entityDelete(&this->parts.entity);
        return;
    }
    if (this->frame == 7 && this->holdFrames == 10) {
        VECTOR velocity;
        s64 speed;
        s32 vx, vy;

        this->parts.part.flags.bits.touched = 0;
        Hit_set(&this->parts.base, 0x47AC1FD9, 2);
        speed = ((s64)this->fighter->mass * 0x1554) >> 16;
        vx = (s32)speed * Fighter_getFacing(this->fighter);
        vy = -(s32)(((s64)this->fighter->mass * 0x4718) >> 16);
        velocity.vx = vx;
        velocity.vy = vy;
        velocity.vz = 0;
        Hit_setKnockback(&this->parts.base, &velocity);
        this->parts.part.flags.bits.disabled = 0;
    }
    if (this->holdFrames == 10) {
        if (this->frame >= 23) {
            this->parts.part.flags.bits.disabled = 1;
        }
    } else if (this->frame >= 16) {
        this->parts.part.flags.bits.disabled = 1;
    }
    Fighter_getNodePosition(this->fighter, &this->position, 20, &STINGMON_SPECIAL2_HITBOX_OFFSET);
    this->parts.part.position.vx = this->position.vx;
    this->parts.part.position.vy = this->position.vy;
    this->parts.part.position.vz = this->position.vz;
    this->frame++;
}

/* On a hit: Hit_apply with arg, then sets bit 0 of 0x44 when getHitFighter finds a fighter in arg. */
void StingmonSpecial2Hitbox_hit(Unk800AD5BC *this, void *arg) {
    Hit_apply(&this->unk18, arg);
    if (getHitFighter(arg) != NULL) {
        this->unk44 |= 1;
    }
}

/* Draws the special move 2's hitbox: its fighter's part 20 world matrix and a 0x60 by 0x60 quad around its corners,
 * shaded by its brightness. */
void StingmonSpecial2Hitbox_draw(StingmonSpecial2Hitbox *this, Camera *camera) {
    MATRIX m;
    PolyFT4Shape shape;
    u8 brightness;
    u16 vramY;

    if (this->state == 0) {
        return;
    }
    m = *getWorldMatrix(&this->fighter->model->parts[20]->mesh.object);
    setModelMatrix(&m);
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    UV_BYTES(shape.uv0)[0] = 0x60;
    UV_BYTES(shape.uv0)[1] = 0x9F;
    UV_BYTES(shape.uv1)[0] = 0x60;
    UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[0] = 0x9F;
    UV_BYTES(shape.uv2)[1] = 0x9F;
    UV_BYTES(shape.uv3)[0] = 0x9F;
    UV_BYTES(shape.uv3)[1] = 0x80;
    brightness = this->brightness;
    shape.flags = 9;
    vramY = this->vramY;
    shape.color = brightness | (brightness << 8) | (brightness << 16);
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.clut = ((vramY + 0xFD) << 6) | 0x1C;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* The special move 2's effect (0x3C bytes), made for a character at a position. */
typedef struct StingmonSpecial2Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ s16 air;
    /* 0x1E */ u16 frames; /* counts the frames of StingmonSpecial2Effect_tick */
    /* 0x20 */ s16 facing; /* Fighter_getFacing of the character: 1 or -1 */
    /* 0x22 */ u8 brightness;
    /* 0x23 */ u8 unk23;
    /* 0x24 */ u16 phase; /* StingmonSpecial2Effect_tick's */
    /* 0x26 */ s16 vramY; /* Fighter_getVramY of the character */
    /* 0x28 */ s32 scale;
    /* 0x2C */ Vec3 position;
    /* 0x38 */ u8 unk38[4];
} StingmonSpecial2Effect;

/* Builds the special move 2's effect for fighter at position, tilted in the air (air from airSpecial2). */
StingmonSpecial2Effect *StingmonSpecial2Effect_init(StingmonSpecial2Effect *this, Fighter *fighter, Vec3 *position,
                                                    s32 air) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &STINGMON_SPECIAL2_EFFECT_VTABLE.entries;
    this->vramY = Fighter_getVramY(fighter);
    this->facing = Fighter_getFacing(fighter);
    this->fighter = fighter;
    this->phase = 0;
    this->brightness = 0x80;
    this->frames = 0;
    this->scale = 0x1000;
    this->air = air;
    /* The match depends on reading the three words before storing any, as vecCopy does. */
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    return this;
}

/* The special move 2 effect's destructor. */
void StingmonSpecial2Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &STINGMON_SPECIAL2_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2 effect's tick: in phase 0, 0x28 grows by frames * 128 up to 0x2000 while 0x22 fades
 * by an eighth; once 0x22 is down to 8 the entity deletes itself. */
void StingmonSpecial2Effect_tick(StingmonSpecial2Effect *this) {
    switch (this->phase) {
    case 0:
        this->scale += this->frames << 7;
        if (this->scale > 0x2000) {
            this->scale = 0x2000;
        }
        this->brightness += -this->brightness >> 3;
        if (this->brightness > 8) {
            break;
        }
        this->phase++;
        /* fallthrough */
    case 1:
        entityDelete(&this->entity);
        return;
    }
    this->frames++;
}

/* The corners of the quad StingmonSpecial2Effect_draw draws. */
const SVECTOR STINGMON_SPECIAL2_EFFECT_CORNERS[4] = {
    { -0xC0, -0x100, 0, 0x1000 },
    { 0xC0, -0x100, 0, 0x1000 },
    { -0xC0, 0x100, 0, 0x1000 },
    { 0xC0, 0x100, 0, 0x1000 },
};

#define UV_BYTES(uv) ((u8 *)&(uv))

void StingmonSpecial2Effect_draw(StingmonSpecial2Effect *this, Camera *camera) {
    MatrixWords m;
    MATRIX *matrix;
    PolyFT4Shape shape;
    Vec3 *position;
    s32 x, y, z;

    shape.flags = 0;
    m.m.t[0] = 0;
    m.m.t[1] = 0;
    m.m.t[2] = 0;
    m.words[1] = 0;
    m.words[3] = 0;
    m.words[4] = m.words[2] = m.words[0] = (u16)this->scale;
    matrix = &m.m;
    if ((u16)this->air != 0) {
        if (this->facing > 0) {
            matrixRotateZ(matrix, 0x200);
        } else {
            matrixRotateZ(matrix, -0x200);
        }
    }
    position = &this->position;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    setModelMatrix(matrix);
    shape.corners[0] = &STINGMON_SPECIAL2_EFFECT_CORNERS[0];
    shape.corners[1] = &STINGMON_SPECIAL2_EFFECT_CORNERS[1];
    shape.corners[2] = &STINGMON_SPECIAL2_EFFECT_CORNERS[2];
    shape.corners[3] = &STINGMON_SPECIAL2_EFFECT_CORNERS[3];
    shape.color = this->brightness | (this->brightness << 8) | (this->brightness << 16);
    if (this->facing > 0) {
        UV_BYTES(shape.uv0)[0] = 0x50;
        UV_BYTES(shape.uv0)[1] = 0x40;
        UV_BYTES(shape.uv1)[0] = 0x7F;
        UV_BYTES(shape.uv1)[1] = 0x40;
        UV_BYTES(shape.uv2)[0] = 0x50;
        UV_BYTES(shape.uv2)[1] = 0x7F;
        UV_BYTES(shape.uv3)[0] = 0x7F;
        UV_BYTES(shape.uv3)[1] = 0x7F;
    } else {
        UV_BYTES(shape.uv0)[0] = 0x7F;
        UV_BYTES(shape.uv0)[1] = 0x40;
        UV_BYTES(shape.uv1)[0] = 0x50;
        UV_BYTES(shape.uv1)[1] = 0x40;
        UV_BYTES(shape.uv2)[0] = 0x7F;
        UV_BYTES(shape.uv2)[1] = 0x7F;
        UV_BYTES(shape.uv3)[0] = 0x50;
        UV_BYTES(shape.uv3)[1] = 0x7F;
    }
    {
        u16 vramY = this->vramY;

        shape.tpage = getTPage(0, 1, 0x1C0, vramY);
        shape.clut = getClut(0x1C0, vramY + 0xF7);
    }
    shape.flags &= ~3;
    shape.flags |= 9;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
}

/* The special move 2's flash (0x3C bytes), made for a character at a position. */
typedef struct StingmonSpecial2Flash {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ u16 frames; /* counts the frames of StingmonSpecial2Flash_tick */
    /* 0x1E */ s16 facing; /* Fighter_getFacing of the character: 1 or -1 */
    /* 0x20 */ u8 brightness;
    /* 0x21 */ u8 unk21;
    /* 0x22 */ s16 unk22;
    /* 0x24 */ s16 vramY; /* Fighter_getVramY of the character */
    /* 0x26 */ u8 unk26[2];
    /* 0x28 */ s32 scale;
    /* 0x2C */ Vec3 position;
    /* 0x38 */ u8 unk38[4];
} StingmonSpecial2Flash;

/* Constructs the special move 2's flash for a character at a position. */
StingmonSpecial2Flash *StingmonSpecial2Flash_init(StingmonSpecial2Flash *this, Fighter *fighter, Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &STINGMON_SPECIAL2_FLASH_VTABLE.entries;
    this->vramY = Fighter_getVramY(fighter);
    this->facing = Fighter_getFacing(fighter);
    this->fighter = fighter;
    this->unk22 = 0;
    this->brightness = 0x80;
    this->frames = 0;
    this->scale = 0;
    /* The match depends on reading the three words before storing any, as vecCopy does. */
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    return this;
}

/* The special move 2's flash's destructor. */
void StingmonSpecial2Flash_destroy(Entity *this, s32 flags) {
    this->vtable = &STINGMON_SPECIAL2_FLASH_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2's flash's tick: scale eases halfway to 0x1020 (at most 0x1000) every frame while brightness
 * fades by an eighth; once it is down to 8 the entity deletes itself. */
void StingmonSpecial2Flash_tick(StingmonSpecial2Flash *this) {
    this->scale += (0x1020 - this->scale) >> 1;
    if (this->scale > 0x1000) {
        this->scale = 0x1000;
    }
    if (this->brightness < 9) {
        entityDelete(&this->entity);
    } else {
        this->brightness += -this->brightness >> 3;
        this->frames++;
    }
}

/* The corners of the flash's quads: from 0xC0 above its position down to it, 0xC0 to either side. */
const SVECTOR STINGMON_SPECIAL2_FLASH_CORNERS[4] = {
    { -0xC0, -0xC0, 0, 0x1000 },
    { 0xC0, -0xC0, 0, 0x1000 },
    { -0xC0, 0, 0, 0x1000 },
    { 0xC0, 0, 0, 0x1000 },
};

static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 2's flash as two layered additive textured quads from STINGMON_SPECIAL2_FLASH_CORNERS scaled
 * by scale (the second half as tall) at position, shaded by brightness. */
void StingmonSpecial2Flash_draw(StingmonSpecial2Flash *this, Camera *camera) {
    MatrixWords m;
    MATRIX *mat = &m.m;
    PolyFT4Shape shape;
    u16 vramY;
    s32 scale;
    s32 s;

    shape.flags = 0;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    m.words[1] = 0;
    m.words[3] = 0;
    s = (u16)this->scale;
    m.words[0] = s;
    m.words[2] = s;
    m.words[4] = s;
    setTranslation(m.m.t, &this->position);
    setModelMatrix(mat);

    shape.corners[0] = &STINGMON_SPECIAL2_FLASH_CORNERS[0];
    shape.corners[1] = &STINGMON_SPECIAL2_FLASH_CORNERS[1];
    shape.corners[2] = &STINGMON_SPECIAL2_FLASH_CORNERS[2];
    shape.corners[3] = &STINGMON_SPECIAL2_FLASH_CORNERS[3];
    UV_BYTES(shape.uv0)[0] = 0xA0;
    UV_BYTES(shape.uv0)[1] = 0x80;
    UV_BYTES(shape.uv1)[0] = 0xBF;
    UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[0] = 0xA0;
    UV_BYTES(shape.uv2)[1] = 0x9F;
    UV_BYTES(shape.uv3)[0] = 0xBF;
    UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.color = this->brightness | (this->brightness << 8) | (this->brightness << 16);
    vramY = this->vramY;
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.clut = getClut(0x1C0, vramY + 0xF8);
    shape.flags &= ~3;
    shape.flags |= 9;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);

    scale = this->scale;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    m.words[1] = 0;
    m.words[3] = 0;
    m.words[0] = scale & 0xFFFF;
    m.words[2] = (scale >> 1) & 0xFFFF;
    m.words[4] = scale & 0xFFFF;
    setTranslation(m.m.t, &this->position);
    setModelMatrix(mat);

    UV_BYTES(shape.uv0)[0] = 0x40;
    UV_BYTES(shape.uv0)[1] = 0xD0;
    UV_BYTES(shape.uv1)[0] = 0x5F;
    UV_BYTES(shape.uv1)[1] = 0xD0;
    UV_BYTES(shape.uv2)[0] = 0x40;
    UV_BYTES(shape.uv2)[1] = 0xDF;
    UV_BYTES(shape.uv3)[0] = 0x5F;
    UV_BYTES(shape.uv3)[1] = 0xDF;
    shape.color = this->brightness | (this->brightness << 8) | (this->brightness << 16);
    vramY = this->vramY;
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.clut = getClut(0x1C0, vramY + 0xF9);
    shape.flags &= ~3;
    shape.flags |= 9;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
}

extern const VtableEntry STINGMON_SPECIAL1_PROJECTILE_HIT_VTABLE[];
extern const EntityVtableData STINGMON_SPECIAL1_PROJECTILE_VTABLE;

/* The special move 1's projectile (a Projectile, 0xE0 bytes). */
typedef struct StingmonSpecial1Projectile {
    /* 0x00 */ Projectile base;
    /* 0xC0 */ s32 cell;   /* the tick counts it up to 6, then loops 4 to 6 */
    /* 0xC4 */ s32 angle;  /* ratan2 of the velocity */
    /* 0xC8 */ Vec3 start; /* the position it was fired from */
    /* 0xD4 */ s32 unkD4;
    /* 0xD8 */ s32 fade;   /* 0x80, down by 16 a tick to 0 */
    /* 0xDC */ s32 length; /* 0, up by 0x30 a tick */
} StingmonSpecial1Projectile;

/* Builds the special move 1's projectile, a Projectile of radius 0x90 and speed 0xD00, aimed by its velocity. */
StingmonSpecial1Projectile *StingmonSpecial1Projectile_init(StingmonSpecial1Projectile *this, Fighter *fighter,
                                                            Vec3 *position, Vec3 *velocity) {
    s32 x, y, z;

    Projectile_init(&this->base, fighter, position, velocity, 0x90, 0x7A82100, 0xD00, 3);
    this->base.parts.base.vtable = STINGMON_SPECIAL1_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &STINGMON_SPECIAL1_PROJECTILE_VTABLE.entries;
    this->cell = 0;
    this->angle = ratan2(velocity->vy, velocity->vx);
    /* The match depends on reading the position whole before storing it (a struct copy: 13 diffs). */
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->start.vx = x;
    this->start.vy = y;
    this->start.vz = z;
    this->fade = 0x80;
    this->length = 0;
    return this;
}

/* Loops the cell, fades and lengthens; once faded out with its sphere in no list it deletes itself, else it flies
 * as a Projectile. */
void StingmonSpecial1Projectile_tick(StingmonSpecial1Projectile *this, s32 arg) {
    s32 alone;

    if (++this->cell >= 7) {
        this->cell = 4;
    }
    if ((this->fade -= 16) <= 0) {
        this->fade = 0;
    }
    this->length += 0x30;
    if (this->fade <= 0) {
        /* listIsAlone(&this->base.parts.part.link), as in the draw */
        alone = this->base.parts.part.link.next == &this->base.parts.part.link
                && &this->base.parts.part.link == this->base.parts.part.link.prev;
        if (alone) {
            entityDelete(&this->base.parts.entity);
            return;
        }
    }
    Projectile_tick(&this->base, arg);
}

void StingmonSpecial1Projectile_drawHead(StingmonSpecial1Projectile *this, Camera *camera);
void StingmonSpecial1Projectile_drawStart(StingmonSpecial1Projectile *this, Camera *camera);

/* Draws the projectile: its head while its sphere is in a list, then its start. */
void StingmonSpecial1Projectile_draw(Projectile *this, s32 arg) {
    s32 alone;

    /* listIsAlone(&this->parts.part.node), reading at offsets from this (as entity.c's tick) */
    alone = this->parts.part.link.next == &this->parts.part.link
            && &this->parts.part.link == this->parts.part.link.prev;
    if (!alone) {
        StingmonSpecial1Projectile_drawHead((StingmonSpecial1Projectile *)this, (Camera *)arg);
    }
    StingmonSpecial1Projectile_drawStart((StingmonSpecial1Projectile *)this, (Camera *)arg);
}

/* PolyFT4Shape's uv words as their u and v bytes (as in saintgargomon.c): game_classes.h types them u16, and the game
 * stores the bytes. */

/* The corners of the rectangle StingmonSpecial1Projectile_drawHead draws. */
const SVECTOR STINGMON_SPECIAL1_PROJECTILE_HEAD_CORNERS[4] = {
    { -0x1200, -0x1200, 0, 0x1000 },
    { 0x1200, -0x1200, 0, 0x1000 },
    { -0x1200, 0x1200, 0, 0x1000 },
    { 0x1200, 0x1200, 0, 0x1000 },
};

/* Draws the projectile's head: the rectangle STINGMON_SPECIAL1_PROJECTILE_HEAD_CORNERS turned by its angle, scaled
 * by its radius and placed at its position, with the 48 by 48 picture of cell (cell >> 1) & 3 in grey,
 * semi-transparent, with buildPolyFT4.
 * The match depends on the matrix built as matrixInitTranslationVec does, reading the position through a pointer,
 * and on a pointer to it for the three calls (the game keeps it in $s1). */
void StingmonSpecial1Projectile_drawHead(StingmonSpecial1Projectile *this, Camera *camera) {
    MatrixWords m;
    MATRIX *matrix;
    PolyFT4Shape shape;
    Vec3 *position;
    s32 x, y, z;
    u8 u;

    position = &this->base.position;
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
    matrix = &m.m;
    matrixSetRotationZ(matrix, this->angle);
    matrixScale(matrix, this->base.radius, this->base.radius, this->base.radius);
    setModelMatrix(matrix);
    shape.corners[0] = &STINGMON_SPECIAL1_PROJECTILE_HEAD_CORNERS[0];
    shape.corners[1] = &STINGMON_SPECIAL1_PROJECTILE_HEAD_CORNERS[1];
    shape.corners[2] = &STINGMON_SPECIAL1_PROJECTILE_HEAD_CORNERS[2];
    shape.corners[3] = &STINGMON_SPECIAL1_PROJECTILE_HEAD_CORNERS[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xCF;
    shape.flags = 9;
    u = ((this->cell >> 1) & 3) * 48 + 0x40;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x2F;
    shape.tpage = getTPage(0, 1, 0x1C0, this->base.vramY);
    shape.clut = getClut(0x1C0, this->base.vramY + 0xFA);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* The corners of the square StingmonSpecial1Projectile_drawStart draws. */
const SVECTOR STINGMON_SPECIAL1_PROJECTILE_START_CORNERS[4] = {
    { -0x400, -0x1000, 0, 0x1000 },
    { 0x400, -0x1000, 0, 0x1000 },
    { -0x400, 0x1000, 0, 0x1000 },
    { 0x400, 0x1000, 0, 0x1000 },
};

/* Draws the projectile's start: the square STINGMON_SPECIAL1_PROJECTILE_START_CORNERS turned by its angle, scaled by
 * its length and placed where it was fired from, with a 64 by 32 picture in its fade's grey (red at half),
 * semi-transparent, with buildPolyFT4.
 * The match depends on the matrix built as matrixInitTranslationVec does, reading the start through a pointer, and on
 * a pointer to it for the three calls (the game keeps it in $s1). */
void StingmonSpecial1Projectile_drawStart(StingmonSpecial1Projectile *this, Camera *camera) {
    MatrixWords m;
    MATRIX *matrix;
    PolyFT4Shape shape;
    Vec3 *start;
    s32 x, y, z;

    start = &this->start;
    x = start->vx;
    y = start->vy;
    z = start->vz;
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    matrix = &m.m;
    matrixSetRotationZ(matrix, this->angle);
    matrixScale(matrix, this->length, this->length, this->length);
    setModelMatrix(matrix);
    shape.corners[0] = &STINGMON_SPECIAL1_PROJECTILE_START_CORNERS[0];
    shape.corners[1] = &STINGMON_SPECIAL1_PROJECTILE_START_CORNERS[1];
    shape.corners[2] = &STINGMON_SPECIAL1_PROJECTILE_START_CORNERS[2];
    shape.corners[3] = &STINGMON_SPECIAL1_PROJECTILE_START_CORNERS[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv1)[0] = 0xBF;
    UV_BYTES(shape.uv2)[0] = UV_BYTES(shape.uv3)[0] = 0x80;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv2)[1] = 0;
    UV_BYTES(shape.uv1)[1] = UV_BYTES(shape.uv3)[1] = 0x1F;
    shape.flags = 9;
    shape.color = (this->fade >> 1) | (this->fade << 8) | (this->fade << 16);
    shape.tpage = getTPage(0, 1, 0x1C0, this->base.vramY);
    shape.clut = getClut(0x1C0, this->base.vramY + 0x7C);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

extern const VtableEntry STINGMON_SPECIAL3_HITBOX_HIT_VTABLE[];
extern const EntityVtableData STINGMON_SPECIAL3_HITBOX_VTABLE;

/* Builds the special move 3's hitbox: 16 points around position, sphere at radius 0x180, zero damage until
 * StingmonSpecial3Hitbox_tick sets it. */
StingmonSpecial3Hitbox *StingmonSpecial3Hitbox_init(StingmonSpecial3Hitbox *this, Stingmon *fighter, Vec3 *position,
                                                    VECTOR *knockback, Fight *fight) {
    VECTOR offset;
    VECTOR *offsetPtr;
    VECTOR *posNode;
    s32 i;
    s32 x, y, z;
    VECTOR *vec;
    s16 *angles;
    s32 *sizes;
    u8 *shades;

    entityInit(&this->entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->hit, &fighter->base, 0, (Vec3 *)knockback, 1);
    this->hit.vtable = STINGMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &STINGMON_SPECIAL3_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->part, position, 0x180, &this->hit);

    this->vramY = Fighter_getVramY(&fighter->base);
    this->fighter = &fighter->base;
    this->state = 0;
    this->stateFrames = 0;
    this->ticks = 0;
    this->scale = 0;
    this->pointCount = 0;
    this->fight = fight;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->holdingOpponent = 0;
    this->releaseTick = 0;
    this->part.entity = (Entity *)this;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;

    if (Fighter_getSide(&fighter->base) == 0) {
        Fight_addSide0Shape(fight, &this->part.link);
    } else {
        Fight_addSide1Shape(fight, &this->part.link);
    }

    i = 0;
    shades = this->pointShades;
    offsetPtr = &offset;
    posNode = (VECTOR *)&this->center;
    angles = this->pointAngles;
    sizes = this->pointSizes;
    vec = this->points;
    do {
        s32 vx = this->position.vx;
        s32 vy = this->position.vy;
        s32 vz = this->position.vz;

        vec->vx = vx;
        vec->vy = vy;
        vec->vz = vz;
        shades[i] = 0x80;
        *sizes = 0x1000;
        *angles = Fight_random(fight) & 0xFFF;
        angles++;
        sizes++;
        vec++;
        i++;
    } while (i < 16);

    offset.vx = 0;
    offset.vy = 0;
    offset.vz = 0;
    offset.pad = 0;
    Fighter_getNodePosition(this->fighter, posNode, 10, offsetPtr);
    Fighter_playSound(this->fighter, 0xEC);

    return this;
}

/* The special move 3 hitbox's destructor: first releases the opponent while it holds it. */
void StingmonSpecial3Hitbox_destroy(StingmonSpecial3Hitbox *this, s32 flags) {
    ListNode *node;

    this->hit.vtable = STINGMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &STINGMON_SPECIAL3_HITBOX_VTABLE.entries;
    if (this->holdingOpponent != 0) {
        Fighter_hold(Fighter_getOpponent(this->fighter), 0);
    }
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node), in the access order the game's compiler used */
    node = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
    this->hit.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void StingmonSpecial3Hitbox_movePoints(StingmonSpecial3Hitbox *this);

void StingmonSpecial3Hitbox_tick(StingmonSpecial3Hitbox *this) {
    Fighter *opponent = Fighter_getOpponent(this->fighter);
    BattleSide *side;

    if (!((Stingmon *)this->fighter)->inSpecial3) {
        entityDelete(&this->entity);
    } else {
        Fighter_getPosition(this->fighter, &this->position);
        this->position.vx += Fighter_getFacing(this->fighter) * 640;
        this->position.vy -= 0xF0;

        switch (this->state) {
            case 0:
                this->scale += (0x1000 - this->scale) >> 2;
                if (this->scale < 0xFF0) {
                    break;
                }
                this->scale = 0xFFF;
                this->stateFrames = 0;
                this->state++;
            case 1:
                this->stateFrames++;
                if (this->stateFrames < 40) {
                    break;
                }
                this->state++;
            case 2:
                this->scale += (0 - this->scale) >> 2;
                if (this->scale != 0) {
                    break;
                }
                this->scale = 0;
                this->state++;
            case 3:
                entityDelete(&this->entity);
                return;
        }

        if (this->ticks == 60) {
            ListNode *node = &this->part.link;

            this->part.flags.bits.disabled = 1;
            this->part.link.next->prev = this->part.link.prev;
            node->prev->next = this->part.link.next;
            this->part.link.next = node;
            this->part.link.prev = node;
        }

        side = Fighter_getBattleSide(opponent);
        if (this->holdingOpponent != 0) {
            Fighter_hold(opponent, 1);
            if (this->holdingOpponent == this->releaseTick) {
                VECTOR kb;

                if (side->life > 0) {
                    kb.vx = Fighter_getFacing(this->fighter) * 0x31C4;
                    kb.vy = -0x6AA4;
                    kb.vz = 0;
                    Fighter_takeHit(opponent, 0x47B09000, (Vec3 *)&kb, 2);
                } else {
                    kb.vx = 0;
                    kb.vy = 0;
                    kb.vz = 0;
                    kb.pad = 0;
                    Fighter_takeHit(opponent, 0x7B09000, (Vec3 *)&kb, 2);
                }
            }
            this->holdingOpponent++;
        }

        StingmonSpecial3Hitbox_movePoints(this);
        this->part.position = this->position;
        this->ticks++;
    }
}

/* On a hit: Hit_apply; then a fighter hit that is not guarding is taken hold of, once: the sphere is disabled, the
 * owner gains 0x3000 of life, the fighter takes hit 0x7B00001 (kind 1) and stops, and the sphere leaves its list. */
void StingmonSpecial3Hitbox_hit(StingmonSpecial3Hitbox *this, CollisionSphere *sum) {
    Fighter *opponent;
    ListNode *node;

    Hit_apply(&this->hit, sum);
    opponent = (Fighter *)getHitFighter(sum);
    if (opponent != NULL && !this->holdingOpponent && !Fighter_isGuarding(opponent)) {
        /* The match depends on taking the node here, before the calls (it lives in a saved register). */
        node = &this->part.link;
        this->part.flags.bits.disabled = 1;
        Fighter_addLife(this->fighter, 0x3000);
        this->releaseTick = 60 - this->ticks;
        Fighter_takeHit(opponent, 0x7B00001, (Vec3 *)&ZERO_VECTOR, 1);
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        /* listRemove(&this->part.link), in the access order the game's compiler used */
        this->part.link.next->prev = this->part.link.prev;
        node->prev->next = this->part.link.next;
        this->part.link.next = node;
        this->part.link.prev = node;
        this->holdingOpponent = 1;
    }
}

s16 StingmonSpecial3Hitbox_getPointAngle(StingmonSpecial3Hitbox *this, s32 index);
s32 turnAngleToward(s32 target, s32 from, s32 step);

void StingmonSpecial3Hitbox_movePoints(StingmonSpecial3Hitbox *this) {
    VECTOR diff;
    s32 i;

    this->pointCount++;
    if (this->pointCount >= 17) {
        this->pointCount = 16;
    }
    for (i = 0; i < this->pointCount; i++) {
        s32 *size = &this->pointSizes[i];
        s16 *angle = &this->pointAngles[i];
        VECTOR *v = &this->points[i];
        s32 dx, dy;
        s16 idx;

        this->pointShades[i] -= 4;
        *size -= 16;
        *size = (*size * this->scale) >> 12;
        this->pointAngles[i] = turnAngleToward(StingmonSpecial3Hitbox_getPointAngle(this, i), *angle, 0x40);
        idx = *angle;
        dx = -COS_SIN_TABLE[idx & 0xFFF].sin >> 7;
        dy = -COS_SIN_TABLE[idx & 0xFFF].cos >> 7;
        this->points[i].vx += dx;
        this->points[i].vy += dy;
        {
            s32 vy, vz;
            diff.vx = v->vx - this->center.vx;
            vy = v->vy;
            vz = v->vz;
            diff.vy = vy - this->center.vy;
            diff.vz = vz - this->center.vz;
        }
        if (vecGetLength(&diff) < 0x80) {
            s32 x = this->position.vx;
            s32 y = this->position.vy;
            s32 z = this->position.vz;

            v->vx = x;
            v->vy = y;
            v->vz = z;
            *size = 0x1000;
            *angle = Fight_random(this->fight) & 0xFFF;
        }
    }
}

/* The direction (ratan2) from the centre at 0xAC to point index, on x and y. */
s16 StingmonSpecial3Hitbox_getPointAngle(StingmonSpecial3Hitbox *this, s32 index) {
    return ratan2(this->points[index].vx - this->center.vx, this->points[index].vy - this->center.vy);
}

/* The corners of the square StingmonSpecial3Hitbox_draw draws at the hitbox's position. */
const SVECTOR D_8006BA90[4] = {
    { -0x80, -0x80, 0, 0x1000 },
    { 0x80, -0x80, 0, 0x1000 },
    { -0x80, 0x80, 0, 0x1000 },
    { 0x80, 0x80, 0, 0x1000 },
};

/* The corners of the square it draws at each of the hitbox's points. */
const SVECTOR D_8006BAB0[4] = {
    { -0x20, -0x20, 0, 0x1000 },
    { 0x20, -0x20, 0, 0x1000 },
    { -0x20, 0x20, 0, 0x1000 },
    { 0x20, 0x20, 0, 0x1000 },
};

void StingmonSpecial3Hitbox_draw(StingmonSpecial3Hitbox *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    s32 i;
    s32 scale;
    u16 vramY;

    i = 0;
    scale = (u16)this->scale;
    m.m.t[0] = 0;
    m.m.t[1] = 0;
    m.m.t[2] = 0;
    m.words[1] = 0;
    m.words[3] = 0;
    m.words[0] = scale;
    m.words[2] = scale;
    m.words[4] = scale;
    setTranslation(m.m.t, &this->position);
    {
        MATRIX *mat = &m.m;
        setModelMatrix(mat);
    }

    shape.corners[0] = &D_8006BA90[0];
    shape.corners[1] = &D_8006BA90[1];
    shape.corners[2] = &D_8006BA90[2];
    shape.corners[3] = &D_8006BA90[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv1)[1] = UV_BYTES(shape.uv0)[1] = 0x80;
    UV_BYTES(shape.uv0)[0] = 0;
    UV_BYTES(shape.uv1)[0] = 0x1F;
    UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv2)[1] = 0x9F;
    UV_BYTES(shape.uv3)[0] = 0x1F;
    UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.flags = 8;
    vramY = this->vramY;
    shape.tpage = getTPage(0, 0, 0x1C0, vramY);
    shape.clut = getClut(0x1C0, vramY + 0xFE);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);

    shape.corners[0] = &D_8006BAB0[0];
    shape.corners[1] = &D_8006BAB0[1];
    shape.corners[2] = &D_8006BAB0[2];
    shape.corners[3] = &D_8006BAB0[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xD0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xDF;
    shape.tpage = getTPage(0, 1, 0x200, 0x100);
    shape.clut = getClut(0x200, 0x1FF);
    m.words[0] = 0x1000;
    m.words[2] = 0x1000;
    m.words[4] = 0x1000;
    m.words[1] = 0;
    m.words[3] = 0;
    m.m.t[0] = 0;
    m.m.t[1] = 0;
    m.m.t[2] = 0;
    shape.flags = (shape.flags & ~3) | 9;

    for (; i < this->pointCount; i++) {
        u32 s = (u16)this->pointSizes[i];
        m.words[1] = 0;
        m.words[3] = 0;
        m.words[0] = s;
        m.words[2] = s;
        m.words[4] = s;
        setTranslation(m.m.t, (Vec3 *)&this->points[i]);
        {
            MATRIX *mat = &m.m;
            setModelMatrix(mat);
        }
        shape.color = 0x402000 | this->pointShades[i];
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* The special move 3's effect: six rings of nine points, each ring twice the size of the previous one and 64 further
 * back, with shades from 0x80 down by 21. */
typedef struct StingmonSpecial3Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Stingmon *owner;
    /* 0x1C */ u16 state;  /* the tick's: grow, hold 20 frames, fade, delete */
    /* 0x1E */ u16 frames; /* in the state */
    /* 0x20 */ u16 ticks;
    /* 0x22 */ s16 vramY;  /* Fighter_getVramY of the owner */
    /* 0x24 */ s32 scale;  /* eases from 0 toward 0x1000, stops at 0xFFF */
    /* 0x28 */ s32 angle;  /* ticks * 32, a 4096th of a turn */
    /* 0x2C */ Vec3 position;
    /* 0x38 */ s32 positionPad;
    /* 0x3C */ u8 shades[6];
    /* 0x42 */ s16 unk42;
    /* 0x44 */ GridVertex rings[6][9];
} StingmonSpecial3Effect; /* size 0x1F4 */

/* Builds the special move 3's effect for owner at position. */
StingmonSpecial3Effect *StingmonSpecial3Effect_init(StingmonSpecial3Effect *this, Stingmon *owner, Vec3 *position) {
    s32 x, y, z;
    s32 i, j;

    entityInit(&this->entity, 0);
    this->entity.vtable = &STINGMON_SPECIAL3_EFFECT_VTABLE.entries;
    this->vramY = Fighter_getVramY(&owner->base);
    this->owner = owner;
    this->state = 0;
    this->ticks = 0;
    this->scale = 0;
    this->angle = 0;
    this->frames = 0;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    for (i = 0; i < 6; i++) {
        this->shades[i] = 0x80 - i * 21;
        for (j = 0; j < 9; j++) {
            this->rings[i][j].vx = COS_SIN_TABLE[(j << 9) & 0xFFF].sin >> (7 - i);
            this->rings[i][j].vy = COS_SIN_TABLE[(j << 9) & 0xFFF].cos >> (7 - i);
            this->rings[i][j].vz = -(i * 64);
        }
    }
    return this;
}

/* The special move 3 effect's destructor. */
void StingmonSpecial3Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &STINGMON_SPECIAL3_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Follows the owner through its special move 3, holds 20 frames, then fades its shades out and deletes itself. */
void StingmonSpecial3Effect_tick(StingmonSpecial3Effect *this) {
    s32 i;

    if (this->owner->inSpecial3 == 0) {
        entityDelete(&this->entity);
        return;
    }
    Fighter_getPosition(&this->owner->base, &this->position);
    this->position.vx += Fighter_getFacing(&this->owner->base) * 640;
    this->position.vy -= 0xF0;
    switch (this->state) {
    case 0:
        this->scale += (0x1000 - this->scale) >> 3;
        if (this->scale < 0xFF0) {
            break;
        }
        this->scale = 0xFFF;
        this->frames = 0;
        this->state++;
        /* fall through */
    case 1:
        if (++this->frames < 20) {
            break;
        }
        this->state++;
        /* fall through */
    case 2:
        for (i = 0; i < 6; i++) {
            this->shades[i] += -this->shades[i] >> 2;
        }
        if (this->shades[0] >= 5) {
            break;
        }
        this->state++;
        /* fall through */
    case 3:
        entityDelete(&this->entity);
        return;
    }
    this->angle = (this->ticks << 5) & 0xFFF;
    this->ticks++;
}

/* Draws the special move 3's effect: the quads between each two of its rings, with the 64 by 64 picture at v 0xA0 of
 * the owner's texture page, semi-transparent; each twice at the position, scaled by scale: turned by angle in red, and
 * turned the other way in blue, shaded by the nearer ring's shade.
 * The match depends on the camera's copy (its extra use ranks it above the kept j + 1 for a saved register) and on the
 * steps of the flags and of the scale's mask (their count of insns orders the spilled registers' stack slots). */
void StingmonSpecial3Effect_draw(StingmonSpecial3Effect *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    Camera *cam = camera;
    s32 i;
    s32 j;
    s32 k;

    shape.flags = 0;
    UV_BYTES(shape.uv0)[1] = 0xA0;
    UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv0)[0] = 0;
    UV_BYTES(shape.uv1)[0] = 0x3F;
    UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv2)[1] = 0xDF;
    UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv3)[1] = 0xDF;
    shape.flags &= ~3;
    shape.flags |= 9;
    shape.tpage = getTPage(0, 1, 0x1C0, (u16)this->vramY);
    shape.clut = getClut(0x1C0, (u16)this->vramY + 0xFB);
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 8; j++) {
            shape.corners[0] = (SVECTOR *)&this->rings[i][j];
            shape.corners[1] = (SVECTOR *)&this->rings[i][j + 1];
            shape.corners[2] = (SVECTOR *)&this->rings[i + 1][j];
            shape.corners[3] = (SVECTOR *)&this->rings[i + 1][j + 1];
            for (k = 0; k < 2; k++) {
                if (k == 0) {
                    MATRIX *mat = &m.m;
                    s32 scale;

                    m.words[1] = 0;
                    m.words[3] = 0;
                    setTranslation(m.m.t, &this->position);
                    scale = this->scale & 0xFFFF;
                    m.words[0] = scale;
                    m.words[2] = scale;
                    m.words[4] = scale;
                    matrixRotateZ(mat, this->angle);
                    setModelMatrix(mat);
                    shape.color = this->shades[i] | ((this->shades[i] >> 2) << 8) | ((this->shades[i] >> 3) << 16);
                } else {
                    MATRIX *mat = &m.m;
                    s32 scale;

                    m.words[1] = 0;
                    m.words[3] = 0;
                    setTranslation(m.m.t, &this->position);
                    scale = this->scale & 0xFFFF;
                    m.words[0] = scale;
                    m.words[2] = scale;
                    m.words[4] = scale;
                    matrixRotateZ(mat, -this->angle);
                    setModelMatrix(mat);
                    shape.color = (this->shades[i] >> 3) | ((this->shades[i] >> 2) << 8) | (this->shades[i] << 16);
                }
                PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, cam->ot.slots, cam->zShift);
            }
        }
    }
}

/* Builds the attack 3's hitbox at position, knocking back by velocity, on the owner's side. */
StingmonAttack3Hitbox *StingmonAttack3Hitbox_init(StingmonAttack3Hitbox *this, Fighter *fighter, Vec3 *position,
                                                  VECTOR *velocity, Fight *list) {
    s32 x, y, z;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    /* only the first three words of the velocity are read */
    Hit_init(&this->parts.base, fighter, 0x43882D00, (Vec3 *)velocity, 1);
    this->parts.base.vtable = STINGMON_ATTACK3_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &STINGMON_ATTACK3_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, position, 0x80, &this->parts.base);
    this->vramY = Fighter_getVramY(fighter);
    this->owner = fighter;
    this->state = 0;
    this->frames = 0;
    this->shade = 0;
    this->corners[0].vx = this->corners[1].vx = this->corners[2].vx = this->corners[3].vx = -0x20;
    this->corners[0].vy = this->corners[1].vy = 0x54;
    this->corners[2].vy = this->corners[3].vy = 0x17C;
    this->corners[0].vz = this->corners[2].vz = 0x20;
    this->corners[1].vz = this->corners[3].vz = -0x20;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(list, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(list, &this->parts.part.link);
    }
    return this;
}

/* The attack 3 hitbox's destructor. */
void StingmonAttack3Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = STINGMON_ATTACK3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &STINGMON_ATTACK3_HITBOX_VTABLE.entries;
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

/* The attack 3 hitbox's offset from the owner's node 19. */
const VECTOR STINGMON_ATTACK3_HITBOX_OFFSET = { 0x20, 0x94, 0, 0x1000 };

/* Fades the quad in to 0x80, holds 10 frames, fades it out and deletes itself; follows the owner's node 19 meanwhile.
 */
void StingmonAttack3Hitbox_tick(StingmonAttack3Hitbox *this) {
    switch (this->state) {
    case 0:
        this->shade += (0x82 - this->shade) >> 1;
        if (this->shade < 0x80) {
            break;
        }
        this->frames = 0;
        this->state++;
        /* fall through */
    case 1:
        if (++this->frames < 10) {
            break;
        }
        this->state++;
        /* fall through */
    case 2:
        this->shade -= (this->shade + 2) >> 1;
        if (this->shade != 0) {
            break;
        }
        this->state++;
        /* fall through */
    case 3:
        entityDelete(&this->parts.entity);
        return;
    }
    Fighter_getNodePosition(this->owner, (VECTOR *)&this->position, 19, &STINGMON_ATTACK3_HITBOX_OFFSET);
    this->parts.part.position = this->position;
}

/* On a hit: Hit_apply with arg, then sets bit 0 of 0x44 when getHitFighter finds a fighter in arg. */
void StingmonAttack3Hitbox_hit(Unk800AD5BC *this, void *arg) {
    Hit_apply(&this->unk18, arg);
    if (getHitFighter(arg) != NULL) {
        this->unk44 |= 1;
    }
}

/* Draws the attack 3's hitbox: its owner's part 19 world matrix and a 0x60 by 0x60 quad around its corners, shaded
 * by its shade. */
void StingmonAttack3Hitbox_draw(StingmonAttack3Hitbox *this, Camera *camera) {
    MATRIX m;
    PolyFT4Shape shape;
    u8 brightness;
    u16 vramY;

    m = *getWorldMatrix(&this->owner->model->parts[19]->mesh.object);
    setModelMatrix(&m);
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    UV_BYTES(shape.uv0)[0] = 0x60;
    UV_BYTES(shape.uv0)[1] = 0x9F;
    UV_BYTES(shape.uv1)[0] = 0x60;
    UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[0] = 0x9F;
    UV_BYTES(shape.uv2)[1] = 0x9F;
    UV_BYTES(shape.uv3)[0] = 0x9F;
    UV_BYTES(shape.uv3)[1] = 0x80;
    brightness = this->shade;
    shape.flags = 9;
    vramY = this->vramY;
    shape.color = brightness | (brightness << 8) | (brightness << 16);
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.clut = ((vramY + 0xFD) << 6) | 0x1C;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* The special move 3's spark's destructor. */
void StingmonSpecial3Spark_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void StingmonSpecial1Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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

const VtableEntry STINGMON_ATTACK3_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, StingmonAttack3Hitbox_hit),
    VTABLE_ENTRY(-0x18, StingmonAttack3Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData STINGMON_ATTACK3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonAttack3Hitbox_tick),
        VTABLE_ENTRY(0, StingmonAttack3Hitbox_draw),
        VTABLE_ENTRY(0, StingmonAttack3Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData STINGMON_SPECIAL3_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonSpecial3Effect_tick),
        VTABLE_ENTRY(0, StingmonSpecial3Effect_draw),
        VTABLE_ENTRY(0, StingmonSpecial3Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry STINGMON_SPECIAL3_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, StingmonSpecial3Hitbox_hit),
    VTABLE_ENTRY(-0x18, StingmonSpecial3Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData STINGMON_SPECIAL3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonSpecial3Hitbox_tick),
        VTABLE_ENTRY(0, StingmonSpecial3Hitbox_draw),
        VTABLE_ENTRY(0, StingmonSpecial3Hitbox_destroy),
    },
    VTABLE_END,
};

const VtableEntry STINGMON_SPECIAL1_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, Projectile_hit),
    VTABLE_ENTRY(-0x18, StingmonSpecial1Projectile_destroy),
    VTABLE_END,
};

const EntityVtableData STINGMON_SPECIAL1_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonSpecial1Projectile_tick),
        VTABLE_ENTRY(0, StingmonSpecial1Projectile_draw),
        VTABLE_ENTRY(0, StingmonSpecial1Projectile_destroy),
    },
    VTABLE_END,
};

const EntityVtableData STINGMON_SPECIAL2_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonSpecial2Flash_tick),
        VTABLE_ENTRY(0, StingmonSpecial2Flash_draw),
        VTABLE_ENTRY(0, StingmonSpecial2Flash_destroy),
    },
    VTABLE_END,
};

const EntityVtableData STINGMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonSpecial2Effect_tick),
        VTABLE_ENTRY(0, StingmonSpecial2Effect_draw),
        VTABLE_ENTRY(0, StingmonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry STINGMON_SPECIAL2_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, StingmonSpecial2Hitbox_hit),
    VTABLE_ENTRY(-0x18, StingmonSpecial2Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData STINGMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, StingmonSpecial2Hitbox_draw),
        VTABLE_ENTRY(0, StingmonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData STINGMON_SPECIAL3_SPARK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, StingmonSpecial3Spark_tick),
        VTABLE_ENTRY(0, Flare_draw),
        VTABLE_ENTRY(0, StingmonSpecial3Spark_destroy),
    },
    VTABLE_END,
};

const FighterVtableData STINGMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Stingmon_destroy),
        },
        VTABLE_ENTRY(0, Stingmon_endMove),
        VTABLE_ENTRY(0, Fighter_hitOpponent),
        VTABLE_ENTRY(0, Fighter_handleInput),
        VTABLE_ENTRY(0, Fighter_intro),
        VTABLE_ENTRY(0, Fighter_getUp),
        VTABLE_ENTRY(0, Fighter_walkLeft),
        VTABLE_ENTRY(0, Fighter_walkRight),
        VTABLE_ENTRY(0, Fighter_dashLeft),
        VTABLE_ENTRY(0, Fighter_dashRight),
        VTABLE_ENTRY(0, Fighter_jump),
        VTABLE_ENTRY(0, Fighter_crouch),
        VTABLE_ENTRY(0, Fighter_guard),
        VTABLE_ENTRY(0, Fighter_crouchGuard),
        VTABLE_ENTRY(0, Fighter_dizzy),
        VTABLE_ENTRY(0, Fighter_flinch),
        VTABLE_ENTRY(0, Fighter_airFlinch),
        VTABLE_ENTRY(0, Fighter_attack1),
        VTABLE_ENTRY(0, Fighter_attack2),
        VTABLE_ENTRY(0, Stingmon_attack3),
        VTABLE_ENTRY(0, Stingmon_upAttack),
        VTABLE_ENTRY(0, Stingmon_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Stingmon_throw),
        VTABLE_ENTRY(0, Stingmon_special1),
        VTABLE_ENTRY(0, Stingmon_special2),
        VTABLE_ENTRY(0, Stingmon_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Stingmon_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Stingmon_airSpecial1),
        VTABLE_ENTRY(0, Stingmon_airSpecial2),
    },
    VTABLE_END,
};
