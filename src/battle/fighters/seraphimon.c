/* Seraphimon (CHARACTER_SERAPHIMON): the fighter createFighter builds for it, its moves, and the entities they spawn:
 * the special move 1's hitbox, the special move 2's hitboxes, effect and sparks, and the special move 3's effects. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/math/grid_vertex.h"
#include "engine/math/sin_cos.h"
#include "gte.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/sprite.h"

SeraphimonSpecial2Effect *SeraphimonSpecial2Effect_init(SeraphimonSpecial2Effect *this, Fighter *fighter);
SeraphimonSpecial3Bolt *SeraphimonSpecial3Bolt_init(SeraphimonSpecial3Bolt *this, Fighter *fighter, Fight *fight);
Unk800B01AC *func_800B01AC(Unk800B01AC *this, Fighter *fighter, Fight *fight);
SeraphimonSpecial3Flash *SeraphimonSpecial3Flash_init(SeraphimonSpecial3Flash *this, Fighter *fighter, Fight *fight);
extern const EntityVtableData SERAPHIMON_SPECIAL3_FLASH_VTABLE;
extern const EntityVtableData D_8006B624;
extern const EntityVtableData SERAPHIMON_SPECIAL3_BOLT_VTABLE;
extern const VtableEntry SERAPHIMON_SPECIAL1_HITBOX_HIT_VTABLE[];
extern const EntityVtableData SERAPHIMON_SPECIAL1_HITBOX_VTABLE;
extern const EntityVtableData SERAPHIMON_SPECIAL2_SPARK_VTABLE;
extern const EntityVtableData SERAPHIMON_SPECIAL2_EFFECT_VTABLE;
extern const VtableEntry SERAPHIMON_SPECIAL2_HITBOX_HIT_VTABLE[];
extern const EntityVtableData SERAPHIMON_SPECIAL2_HITBOX_VTABLE;
extern const FighterVtableData SERAPHIMON_VTABLE;

/* Seraphimon's class (CHARACTER_SERAPHIMON). */
typedef struct Seraphimon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 special3Connected;
    /* 0x4A8 */ s32 heldOpponent;
} Seraphimon;
void Seraphimon_spawnSpecial1Hitbox(Fighter *this);
void Seraphimon_spawnSpecial3Bolt(Fighter *this);
void func_800AE4A8(Fighter *this);
void Seraphimon_spawnSpecial3Flash(Fighter *this);

/* Builds Seraphimon: a Fighter with its own vtable, heldOpponent NULL. */
Seraphimon *Seraphimon_init(Seraphimon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &SERAPHIMON_VTABLE.entries.entity;
    this->heldOpponent = 0;
    return this;
}

/* Seraphimon's destructor. */
void Seraphimon_destroy(Entity *this, s32 flags) {
    this->vtable = &SERAPHIMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Ends a move: releases the opponent (Fighter_detach). */
void Seraphimon_endMove(Fighter *this) {
    Fighter_detach(Fighter_getOpponent(this));
}

extern s32 WARGREYMON_THROW_HELD_CLIPS[];

/* Throw: Fighter's; frame 0 attaches the opponent to part 19, holds it (25) and sets its clip; frame 4 accelerates
 * upward and backward; frame 25 detaches and launches the opponent with 0xC38C3400. */
void Seraphimon_throw(Seraphimon *this, s32 frame) {
    Fighter *opponent;

    Fighter_throw(&this->base, frame);
    opponent = Fighter_getOpponent(&this->base);
    switch (frame) {
    case 0: {
        Model *model;

        this->heldOpponent = (s32)opponent;
        Fighter_attachTo(opponent, &this->base, 19);
        model = opponent->model;
        model->group.object.transform.valid = 0;
        model->group.object.transform.local.m.t[1] = Fighter_getParams(opponent)->height;
        model->group.object.transform.local.m.t[0] = 0;
        model->group.object.transform.local.m.t[2] = 0;
        Fighter_hold(opponent, 25);
        Fighter_setClip(opponent, WARGREYMON_THROW_HELD_CLIPS[Fighter_getCharacter(opponent)], 0, 0);
        break;
    }
    case 4: {
        s32 push;

        Fighter_accelerateTo(&this->base, 0);
        push = ((s64)this->base.mass * 0x2AA8) >> 16;
        this->base.force.vx = -push * Fighter_getFacing(&this->base);
        this->base.force.vz = 0;
        this->base.velocity.vy = 0;
        this->base.force.vy = -(((s64)this->base.mass * 0x6AA4) >> 16);
        break;
    }
    case 25: {
        Fighter *held = (Fighter *)this->heldOpponent;
        s32 alone = held->entity.link.next == &held->entity.link
                    && &held->entity.link == held->entity.link.prev;

        if (!alone) {
            Vec3 vel;
            s16 side;

            Fighter_detach(opponent);
            side = Fighter_getFacing(&this->base);
            vel.vx = side * 14560;
            vel.vy = 0x6AA4;
            vel.vz = 0;
            Fighter_takeHit(opponent, 0xC38C3400, &vel, 0);
        }
        break;
    }
    }
}

void Seraphimon_spawnSpecial2Effect(Fighter *this);
void Seraphimon_spawnSpecial2Hitbox(Fighter *this, s32 angle, s32 index);

/* Special move 2: as in the air, but the hitboxes get -0x200, with no push back, and until frame 11 the force brakes
 * only a sixteenth of the horizontal velocity. */
void Seraphimon_special2(Fighter *this, s32 frame) {
    s32 i;

    Fighter_special2(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Seraphimon_spawnSpecial2Effect(this);
        Fighter_playVoice(this, 0xE8);
    }
    if (frame == 10) {
        for (i = 0; i < 7; i++) {
            Seraphimon_spawnSpecial2Hitbox(this, -0x200, i);
        }
        Fighter_playSound(this, 0xE2);
    }
    if (frame < 11) {
        /* The match depends on adding the negated velocity (negu, sra, addu), not subtracting it. */
        this->force.vx += -this->velocity.vx >> 4;
    }
}

/* Special move 2 in the air: Fighter's; the effect and the voice at frame 1, seven hitboxes (0x200, 0 to 6), a push
 * back by 0x3000 and sound 0xE2 at frame 10; until frame 11 the force brakes a sixteenth of the horizontal velocity and
 * twice a fall. */
void Seraphimon_airSpecial2(Fighter *this, s32 frame) {
    s32 i;

    Fighter_airSpecial2(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Seraphimon_spawnSpecial2Effect(this);
        Fighter_playVoice(this, 0xE8);
    }
    if (frame == 10) {
        for (i = 0; i < 7; i++) {
            Seraphimon_spawnSpecial2Hitbox(this, 0x200, i);
        }
        this->force.vx -= Fighter_getFacing(this) * 0x3000;
        Fighter_playSound(this, 0xE2);
    }
    if (frame < 11) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy * 2;
        }
    }
}

struct SeraphimonSpecial2Hitbox *SeraphimonSpecial2Hitbox_init(struct SeraphimonSpecial2Hitbox *this, Fighter *fighter,
                                                               Vec3 *position, VECTOR *velocity, Fight *list, s32 arg5);

/* Spawns one of the special move 2's hitboxes at the fighter's node 18, moving at angle (mirrored when the fighter
 * faces left) at 1/32 of the unit. */
void Seraphimon_spawnSpecial2Hitbox(Fighter *this, s32 angle, s32 index) {
    VECTOR position;
    VECTOR velocity;
    VECTOR offset;
    Fight *fight;
    Entity *child;

    memset(&offset, 0, sizeof(offset));
    Fighter_getNodePosition(this, &position, 18, &offset);
    if (Fighter_getFacing(this) > 0) {
        velocity.vx = COS_SIN_TABLE[angle & 0xFFF].cos >> 5;
        velocity.vy = COS_SIN_TABLE[angle & 0xFFF].sin >> 5;
        velocity.vz = 0;
    } else {
        /* The match depends on this local: written in the index, the subtraction is scheduled after the table's
         * address. */
        s32 mirrored = 0x800 - angle;

        velocity.vx = COS_SIN_TABLE[mirrored & 0xFFF].cos >> 5;
        velocity.vy = COS_SIN_TABLE[mirrored & 0xFFF].sin >> 5;
        velocity.vz = 0;
    }
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0xD0);
    if (child != NULL) {
        /* the hitbox reads only the position's first three words */
        SeraphimonSpecial2Hitbox_init(entityOperatorNewAt(0xD0, child), this, (Vec3 *)&position, &velocity, fight,
                                      index);
    }
    Fighter_addEntity(this, child);
}

/* Spawns the special move 2's effect for this fighter. */
void Seraphimon_spawnSpecial2Effect(Fighter *this) {
    Entity *child = allocEntityMemory(0x44);

    if (child != NULL) {
        SeraphimonSpecial2Effect_init(entityOperatorNewAt(0x44, child), this);
    }
    Fighter_addEntity(this, child);
}

/* Special move 1: Fighter's; the hitbox and the voice at frame 1, sound 0xE3 at frame 20; until frame 21 the force
 * brakes a sixteenth of the horizontal velocity. */
void Seraphimon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Seraphimon_spawnSpecial1Hitbox(this);
        Fighter_playVoice(this, 0xE7);
    }
    if (frame == 20) {
        Fighter_playSound(this, 0xE3);
    }
    if (frame < 21) {
        this->force.vx += -this->velocity.vx >> 4;
    }
}

/* Special move 1 in the air: Fighter's; the hitbox and the voice at frame 1, sound 0xE3 at frame 20; until frame 21 the
 * force brakes a sixteenth of the horizontal velocity and all of a fall. */
void Seraphimon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Seraphimon_spawnSpecial1Hitbox(this);
        Fighter_playVoice(this, 0xE7);
    }
    if (frame == 20) {
        Fighter_playSound(this, 0xE3);
    }
    if (frame < 21) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

/* The special move 1's hitbox (Seraphimon_spawnSpecial1Hitbox); its sphere starts disabled. */
typedef struct SeraphimonSpecial1Hitbox {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Hit unk18;
    /* 0x034 */ u8 unk34[0x38 - 0x34];
    /* 0x038 */ CollisionSphere unk38;
    /* 0x080 */ Fighter *fighter;
    /* 0x084 */ Fight *list;
    /* 0x088 */ VECTOR position; /* the draw copies its four words */
    /* 0x098 */ VECTOR velocity;
    /* 0x0A8 */ GridVertex armPoints[16]; /* four per arm (arm i from [i * 4]), before the arm's turn: x out from the
                                           * center (0, then 0x40, 0x90 and 0x100 plus up to 0x3F), y jittered */
    /* 0x128 */ s16 armRows[4];  /* the texture row (0 to 2) of each arm's strip */
    /* 0x130 */ s16 armTurns[4]; /* each arm's angle on top of its quarter turn (0 to 0x3FF) */
    /* 0x138 */ s32 unk138;
    /* 0x13C */ s32 unk13C;
    /* 0x140 */ s32 facing; /* the character's (Fighter_getFacing) */
    /* 0x144 */ s32 speed; /* the velocity's length */
    /* 0x148 */ s32 distance; /* how far it has flown: the tick deletes it past 0x2000 */
    /* 0x14C */ s32 frame;    /* frames since it was spawned */
    /* 0x150 */ s16 vramY; /* the character's 0x440 (Fighter_getVramY) */
    /* 0x152 */ u8 unk152[0x154 - 0x152];
    /* 0x154 */ s32 hasHit; /* set when it hits a fighter: the tick no longer enables the sphere */
} SeraphimonSpecial1Hitbox;

SeraphimonSpecial1Hitbox *SeraphimonSpecial1Hitbox_init(SeraphimonSpecial1Hitbox *this, Fighter *fighter,
                                                        Vec3 *position, VECTOR *velocity, Fight *list);
extern const VECTOR SERAPHIMON_SPECIAL1_HITBOX_OFFSET;

const VECTOR SERAPHIMON_SPECIAL1_HITBOX_OFFSET = { 0, -0x100, -0x100, 0 };

/* Spawns the special move 1's hitbox at the character's point 9 (moved by SERAPHIMON_SPECIAL1_HITBOX_OFFSET), flying
 * forward at 128 per frame. */
void Seraphimon_spawnSpecial1Hitbox(Fighter *this) {
    Vec3 position;
    VECTOR velocity;
    VECTOR offset = SERAPHIMON_SPECIAL1_HITBOX_OFFSET;
    Fight *list;
    Entity *child;

    Fighter_getNodePosition(this, (VECTOR *)&position, 9, &offset);
    velocity.vx = Fighter_getFacing(this) * 128;
    velocity.vy = 0;
    velocity.vz = 0;
    list = Fighter_getScene(this);
    child = allocEntityMemory(sizeof(SeraphimonSpecial1Hitbox));
    if (child != NULL) {
        SeraphimonSpecial1Hitbox_init(entityOperatorNewAt(sizeof(SeraphimonSpecial1Hitbox), child), this, &position,
                                      &velocity, list);
    }
    Fighter_addEntity(this, child);
    Fighter_setSpecial1Cooldown(this, 20);
}

/* Runs Seraphimon's special move 3. If the opponent is out of reach on frame 0, cancels into
 * action clip 5 after draining 0x2000 gauge; otherwise holds the opponent and spawns effects and hits. */
void Seraphimon_special3(Seraphimon *this, s32 frame) {
    Fighter *opponent = Fighter_getOpponent(&this->base);

    if (frame == 0) {
        this->special3Connected = 0;
        if (!Fighter_getOpponentInReach(&this->base, 2)) {
            Fighter_addGauge(&this->base, -0x2000);
            Fighter_playActionClip(&this->base, 5, 0, 0, -1);
            return;
        }
        Fighter_addGauge(&this->base, -0x10000);
        this->special3Connected = 1;
        Fighter_playVoice(&this->base, 0xE9);
        Fighter_hold(opponent, 0x28);
    }
    Fighter_special3(&this->base, frame);
    Fighter_lockSteering(&this->base);
    if (frame == 0) {
        s32 push = ((s64)this->base.mass * 0x2AA8) >> 16;
        this->base.force.vx -= push * Fighter_getFacing(&this->base);
        this->base.velocity.vy = 0;
        this->base.force.vy -= ((s64)this->base.mass * 0x4718) >> 16;
    } else if (this->base.velocity.vy > 0) {
        this->base.velocity.vy = 0;
        this->base.force.vx = -this->base.velocity.vx >> 1;
    }
    if (this->special3Connected != 0) {
        if (frame >= 9 && frame < 30 && (frame & 3) == 0) {
            func_800AE4A8(&this->base);
        }
        if (frame >= 40) {
            if ((frame & 3) == 0) {
                Seraphimon_spawnSpecial3Bolt(&this->base);
                Seraphimon_spawnSpecial3Flash(&this->base);
                Fighter_takeHit(opponent, 0x1FB00D00, (Vec3 *)&ZERO_VECTOR, 0);
            }
            if ((frame & 7) == 0) {
                Fighter_playSound(&this->base, 0xE4);
            }
        }
    }
}

/* Spawns a special move 3 bolt for this fighter and its fight. */
void Seraphimon_spawnSpecial3Bolt(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    Entity *child = allocEntityMemory(0x60);

    if (child != NULL) {
        SeraphimonSpecial3Bolt_init(entityOperatorNewAt(0x60, child), this, fight);
    }
    Fighter_addEntity(this, child);
}

/* Spawns a special move 3 effect (func_800B01AC) for this fighter and its fight. */
void func_800AE4A8(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    Entity *child = allocEntityMemory(0x40);

    if (child != NULL) {
        func_800B01AC(entityOperatorNewAt(0x40, child), this, fight);
    }
    Fighter_addEntity(this, child);
}

/* Spawns a special move 3 flash for this fighter and its fight. */
void Seraphimon_spawnSpecial3Flash(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    Entity *child = allocEntityMemory(0x40);

    if (child != NULL) {
        SeraphimonSpecial3Flash_init(entityOperatorNewAt(0x40, child), this, fight);
    }
    Fighter_addEntity(this, child);
}

/* A hitbox of the special move 2 (seven at a time): like SaintGargomon's special move 3 bomb, but it keeps its start
 * position and the velocity's length. */
typedef struct SeraphimonSpecial2Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Fighter *owner;
    /* 0x84 */ Fight *list; /* the part goes into one of its two lists (Fighter_getSide picks which) */
    /* 0x88 */ Vec3 position;
    /* 0x94 */ s32 unk94;
    /* 0x98 */ Vec3 start;
    /* 0xA4 */ s32 unkA4;
    /* 0xA8 */ Vec3 velocity;
    /* 0xB4 */ s32 unkB4;
    /* 0xB8 */ s32 unkB8;
    /* 0xBC */ s32 unkBC;
    /* 0xC0 */ s32 speed; /* vecGetLength of velocity */
    /* 0xC4 */ s32 unkC4;
    /* 0xC8 */ s32 unkC8;
    /* 0xCC */ s16 vramY; /* Fighter_getVramY of the owner */
    /* 0xCE */ u16 unkCE;
} SeraphimonSpecial2Hitbox;

/* Builds a special move 2 hitbox for fighter at position, moving by velocity (its knockback: velocity's x and z times
 * 8, y less 0xC00), and adds its sphere to fighter's side of list (Fighter_getSide). */
SeraphimonSpecial2Hitbox *SeraphimonSpecial2Hitbox_init(SeraphimonSpecial2Hitbox *this, Fighter *fighter,
                                                        Vec3 *position, VECTOR *velocity, Fight *list, s32 arg5) {
    VECTOR v;
    s32 x, y, z;
    s32 sx, sy, sz;
    s32 vx, vy, vz;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->parts.base, fighter, 0x7AC0800, (Vec3 *)velocity, 1);
    this->parts.base.vtable = SERAPHIMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &SERAPHIMON_SPECIAL2_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, position, 0x80, &this->parts.base);
    v = *velocity;
    v.vx <<= 3;
    v.vy -= 0xC00;
    v.vz <<= 3;
    Hit_setKnockback(&this->parts.base, &v);
    this->owner = fighter;
    this->list = list;
    /* The match depends on reading each vector's three words before storing any, as vecCopy does, with
     * locals of its own for each vector */
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    sx = position->vx;
    sy = position->vy;
    sz = position->vz;
    this->start.vx = sx;
    this->start.vy = sy;
    this->start.vz = sz;
    vx = velocity->vx;
    vy = velocity->vy;
    vz = velocity->vz;
    this->velocity.vx = vx;
    this->velocity.vy = vy;
    this->velocity.vz = vz;
    this->unkB8 = 0;
    this->unkBC = 0;
    this->speed = vecGetLength(velocity);
    this->unkC4 = 0;
    this->unkC8 = 0;
    this->unkCE = arg5;
    this->vramY = Fighter_getVramY(fighter);
    this->parts.part.entity = &this->parts.entity;
    if (Fighter_getSide(this->owner) == 0) {
        Fight_addSide0Shape(list, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(list, &this->parts.part.link);
    }
    return this;
}

/* The special move 2 hitbox's destructor. */
void SeraphimonSpecial2Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = SERAPHIMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SERAPHIMON_SPECIAL2_HITBOX_VTABLE.entries;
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

/* On a hit: Hit_apply, a burst (kind 3, size 0x60, 6 particles of color 0x808080) of the hitbox's position with a
 * radius of a quarter of its velocity's x, then deletes itself. The match depends on the delete as a statement
 * macro's do-while. */
void SeraphimonSpecial2Hitbox_hit(SeraphimonSpecial2Hitbox *this, CollisionSphere *sum) {
    s32 radius;
    Entity *child;

    Hit_apply(&this->parts.base, sum);
    radius = this->velocity.vx >> 2;
    child = allocEntityMemory(0x3C);
    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 3, &this->position, radius, 0x60, 6, 0x808080);
    }
    entityAddSibling(&this->parts.entity, child);
    do {
        entityDelete(&this->parts.entity);
    } while (0);
}

struct SeraphimonSpecial2Spark *SeraphimonSpecial2Spark_init(struct SeraphimonSpecial2Spark *this, s32 fighter,
                                                             Vec3 *position, Vec3 *velocity);

/* Ticks the special move 2 hitbox: for up to 30 ticks it moves by its velocity, sets start to the position or, with
 * unkCE, the point on a circle of radius left at its angle, spawns a spark, moves the part and speeds up. */
void SeraphimonSpecial2Hitbox_tick(SeraphimonSpecial2Hitbox *this) {
    Vec3 velocity;
    s32 left = 30 - this->unkC8;
    s32 x, y, z;

    if (left < 0) {
        do {
            entityDelete(&this->parts.entity);
            return;
        } while (0);
    }
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    if (this->unkCE == 0) {
        this->start.vx = x;
        this->start.vy = y;
        this->start.vz = z;
    } else {
        s32 c8 = this->unkC8 << 8;
        s32 angle;
        angle = ((this->unkCE * 682) + c8) - 682;
        this->start.vx = x + COS_SIN_TABLE[angle & 0xFFF].cos * left / 360;
        angle = ((this->unkCE * 682) + c8) - 682;
        this->start.vy = y + COS_SIN_TABLE[angle & 0xFFF].sin * left / 360;
    }
    velocity.vx = -(this->velocity.vx >> 1) + ((mersenneTwisterGenerate(&this->list->random) & 0x1F) - 16);
    velocity.vy = -(this->velocity.vy >> 1) + ((mersenneTwisterGenerate(&this->list->random) & 0x1F) - 16);
    velocity.vz = this->velocity.vz;
    entityAddSibling(&this->parts.entity,
                     NEW_ENTITY(0x40, SeraphimonSpecial2Spark_init, (s32)this->owner, &this->start, &velocity));
    this->parts.part.position = this->start;
    this->unkC4 += this->speed;
    this->unkC8++;
}

static inline void setSVector(SVECTOR *v, s16 x, s16 y, s16 z) {
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

/* Draws the special move 2's hitbox as a rotating textured quad at its start position. */
void SeraphimonSpecial2Hitbox_draw(SeraphimonSpecial2Hitbox *this, Camera *arg) {
    Camera *camera = arg;
    MatrixWords m;
    SVECTOR corners[4];
    PolyGT4Shape shape;
    s32 xs[4];
    s32 ys[4];
    Vec3 *pos;
    s32 x, y, z;
    u_long *ot;
    void *packet;
    s32 angle;
    s32 i;
    u16 vramY;
    s32 rx;
    s32 ry;

    pos = &this->start;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    ot = camera->ot.slots;
    setModelMatrix(&m.m);

    vramY = this->vramY;
    shape.flags = 0;
    rx = 0x50;
    ry = 0x50;
    angle = this->unkC8 << 6;
    for (i = 0; i < 4; i++) {
        xs[i] = (COS_SIN_TABLE[angle & 0xFFF].cos * rx) >> 11;
        ys[i] = (COS_SIN_TABLE[angle & 0xFFF].sin * ry) >> 11;
        angle += 0x400;
    }
    setSVector(&corners[0], xs[0], ys[0], 0);
    setSVector(&corners[1], xs[1], ys[1], 0);
    setSVector(&corners[3], xs[2], ys[2], 0);
    setSVector(&corners[2], xs[3], ys[3], 0);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.u0 = shape.u2 = 0xC0;
    shape.u1 = shape.u3 = 0xFF;
    shape.v0 = shape.v1 = 0;
    shape.v2 = shape.v3 = 0x3F;
    shape.colors[3] = 0x808080;
    shape.colors[1] = 0x808080;
    shape.colors[2] = 0x808080;
    shape.colors[0] = 0x808080;
    shape.clut = getClut(0x1C0, vramY + 0xFB);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 9;
    packet = PRIM_BUFFER_FREE;
    PRIM_BUFFER_FREE = buildPolyGT4(&shape, packet, ot, camera->zShift);
}

/* Builds the special move 2's effect for fighter at its position (Fighter_getPosition). */
SeraphimonSpecial2Effect *SeraphimonSpecial2Effect_init(SeraphimonSpecial2Effect *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &SERAPHIMON_SPECIAL2_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    Fighter_getPosition(fighter, &this->position);
    this->unk2C = -0x180;
    this->unk30 = 0x80;
    this->unk34 = 0;
    this->ticks = 0;
    this->unk3C = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 2 effect's destructor. */
void SeraphimonSpecial2Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &SERAPHIMON_SPECIAL2_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Follows the character's position for 16 ticks, then deletes itself. */
void SeraphimonSpecial2Effect_tick(SeraphimonSpecial2Effect *this, s32 arg) {
    if (this->ticks >= 16) {
        entityDelete(&this->entity);
    } else {
        this->ticks++;
        Fighter_getPosition(this->fighter, &this->position);
    }
}

/* Draws the special move 2 effect: four buildPolyFT4 squares of side ticks * 32 around the position (moved by facing
 * * 0x80 and unk2C), fading with 16 - ticks.
 * The match depends on ticks being read twice (for the color and for the size) and on ot, the prim buffer and
 * zShift being read in that order. */
void SeraphimonSpecial2Effect_draw(SeraphimonSpecial2Effect *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    void *packet;
    s16 cx;
    s32 t;
    s32 c;
    u16 vramY;
    s16 top;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    packet = PRIM_BUFFER_FREE;
    zShift = camera->zShift + 1;
    cx = Fighter_getFacing(this->fighter) * 0x80;
    ((u8 *)&shape.uv0)[0] = (((u8 *)&shape.uv2)[0] = 0);
    ((u8 *)&shape.uv1)[0] = (((u8 *)&shape.uv3)[0] = 0x3F);
    ((u8 *)&shape.uv0)[1] = (((u8 *)&shape.uv1)[1] = 0x40);
    ((u8 *)&shape.uv2)[1] = (((u8 *)&shape.uv3)[1] = 0x7F);
    shape.flags = 9;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    c = 16 - this->ticks;
    shape.color = (c << 4) | (c << 12) | (c << 20);
    vramY = this->vramY;
    shape.clut = ((vramY + 0xFC) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    t = this->ticks << 5;
    corners[0].vx = corners[2].vx = cx + (this->position.vx - t);
    corners[1].vx = corners[3].vx = cx + this->position.vx;
    top = this->unk2C;
    corners[0].vy = corners[1].vy = top + (this->position.vy - t);
    corners[2].vy = corners[3].vy = top + this->position.vy;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = this->position.vz;
    shape.corners[3] = &corners[3];
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vx = corners[2].vx = cx + (this->position.vx + t);
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vy = corners[1].vy = top + (this->position.vy + t);
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vx = corners[2].vx = cx + (this->position.vx - t);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* The sparks of a special move 2 hitbox (SeraphimonSpecial2Hitbox_tick spawns them). */
typedef struct SeraphimonSpecial2Spark {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 fighter;
    /* 0x1C */ Vec3 position;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ Vec3 velocity;
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s32 ticks;
} SeraphimonSpecial2Spark;

/* Constructs the special move 2's spark for fighter at position, moving by velocity. The match
 * depends on reading each vector's three words before storing any, as vecCopy does. */
SeraphimonSpecial2Spark *SeraphimonSpecial2Spark_init(SeraphimonSpecial2Spark *this, s32 fighter, Vec3 *position,
                                                      Vec3 *velocity) {
    s32 x, y, z;
    s32 x2, y2, z2;

    entityInit(&this->entity, 0);
    this->entity.vtable = &SERAPHIMON_SPECIAL2_SPARK_VTABLE.entries;
    this->fighter = fighter;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    x2 = velocity->vx;
    y2 = velocity->vy;
    z2 = velocity->vz;
    this->velocity.vx = x2;
    this->velocity.vy = y2;
    this->velocity.vz = z2;
    this->ticks = 0;
    return this;
}

/* The special move 2's spark's destructor. */
void SeraphimonSpecial2Spark_destroy(Entity *this, s32 flags) {
    this->vtable = &SERAPHIMON_SPECIAL2_SPARK_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2's spark's tick: for 8 frames the position moves by the velocity, then the
 * entity deletes itself. */
void SeraphimonSpecial2Spark_tick(SeraphimonSpecial2Spark *this) {
    s32 x, y, z;

    if (this->ticks < 8) {
        this->ticks++;
        /* The match depends on the vector sum reading everything before writing (as vecAddInPlace). */
        x = this->position.vx;
        y = this->position.vy;
        z = this->position.vz;
        x += this->velocity.vx;
        y += this->velocity.vy;
        z += this->velocity.vz;
        this->position.vx = x;
        this->position.vy = y;
        this->position.vz = z;
    } else {
        entityDelete(&this->entity);
    }
}

/* Draws the special move 2's spark: a textured quad of the magic texture (uv 0-0xF by 0xD0-0xDF, clut 511 of
 * texture page 0x200), half side size = 8 - ticks, colored from the size. */
void SeraphimonSpecial2Spark_draw(SeraphimonSpecial2Spark *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    s32 size;
    void *packet;

    gte_loadRotTransKeepArgsT0(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    zShift = camera->zShift + 1;
    packet = PRIM_BUFFER_FREE;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xD0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xDF;
    shape.clut = getClut(0x200, 511);
    shape.tpage = getTPage(0, 1, 0x200, 256);
    shape.flags = 9;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    size = 8 - this->ticks;
    shape.color = ((size << 3) << 9) | (size << 20);
    size <<= 3;
    corners[0].vx = corners[2].vx = this->position.vx - size;
    corners[1].vx = corners[3].vx = this->position.vx + size;
    corners[0].vy = corners[1].vy = this->position.vy - size;
    corners[2].vy = corners[3].vy = this->position.vy + size;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = this->position.vz;
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Builds the special move 1's hitbox for fighter at position, flying at velocity, and adds its sphere, disabled, to
 * fighter's side of list (Fighter_getSide). */
SeraphimonSpecial1Hitbox *SeraphimonSpecial1Hitbox_init(SeraphimonSpecial1Hitbox *this, Fighter *fighter,
                                                        Vec3 *position, VECTOR *velocity, Fight *list) {
    VECTOR v;
    s32 x, y, z;
    s32 vx, vy, vz;

    entityInit(&this->entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->unk18, fighter, 0x7A83000, (Vec3 *)velocity, 3);
    this->unk18.vtable = SERAPHIMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SERAPHIMON_SPECIAL1_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->unk38, position, 0x100, &this->unk18);
    v = *velocity;
    v.vx <<= 5;
    v.vy -= 0x3000;
    v.vz <<= 5;
    Hit_setKnockback(&this->unk18, &v);
    this->fighter = fighter;
    this->list = list;
    /* The match depends on reading each vector's three words before storing any, as vecCopy does, with
     * locals of its own for each vector */
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    vx = velocity->vx;
    vy = velocity->vy;
    vz = velocity->vz;
    this->velocity.vx = vx;
    this->velocity.vy = vy;
    this->velocity.vz = vz;
    this->facing = Fighter_getFacing(fighter);
    this->unk138 = 0;
    this->unk13C = 0;
    this->speed = vecGetLength(velocity);
    this->distance = 0;
    this->frame = 0;
    this->vramY = Fighter_getVramY(fighter);
    this->hasHit = 0;
    this->unk38.entity = &this->entity;
    if (Fighter_getSide(this->fighter) == 0) {
        Fight_addSide0Shape(list, &this->unk38.link);
    } else {
        Fight_addSide1Shape(list, &this->unk38.link);
    }
    this->unk38.flags.bits.disabled = 1;
    return this;
}

/* The special move 1 hitbox's destructor. */
void SeraphimonSpecial1Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = SERAPHIMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SERAPHIMON_SPECIAL1_HITBOX_VTABLE.entries;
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

/* g++'s new of the guard flash (vtable GUARD_FLASH_VTABLE, 0x58 bytes) at owner's position: NULL when the allocation
 * fails. */
static inline Entity *newHitFlash(SeraphimonSpecial1Hitbox *owner) {
    Entity *child = allocEntityMemory(0x58);

    if (child != NULL) {
        GuardFlash_initDefaultInline(entityOperatorNewAt(0x58, child), &owner->position);
    }
    return child;
}

/* g++'s new of ParticleBurst_init's burst (0x3C bytes, kind 4, eight particles) at owner's position: NULL when the
 * allocation fails. */
static inline Entity *newHitBurst(SeraphimonSpecial1Hitbox *owner, s32 radius) {
    Entity *child = allocEntityMemory(0x3C);

    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 4, (Vec3 *)&owner->position, radius, 0xA0, 8, 0x808080);
    }
    return child;
}

/* On a hit: Hit_apply with sum; when sum belongs to an entity of kind 0x10000 (entityGetKind), sets hasHit, disables
 * the sphere and adds a flash at the position if the opponent guards (Fighter_isGuarding), else a burst of 8 of
 * radius velocity.vx / 4. */
void SeraphimonSpecial1Hitbox_hit(SeraphimonSpecial1Hitbox *this, CollisionSphere *sum) {
    Hit_apply(&this->unk18, sum);
    if (sum->entity != NULL && entityGetKind(sum->entity) == ENTITY_KIND_FIGHTER) {
        this->hasHit = 1;
        this->unk38.flags.bits.disabled = 1;
        /* The match depends on the two news as inlines taking the owner (a ternary of their results). */
        entityAddSibling(&this->entity, Fighter_isGuarding(Fighter_getOpponent(this->fighter))
                                            ? newHitFlash(this)
                                            : newHitBurst(this, this->velocity.vx >> 2));
    }
}

/* Ticks the special move 1's hitbox: for its first 20 frames it follows the fighter's position, nudges it forward and
 * disables its sphere (deleting itself if the fighter is gone or idle); past frame 20 it moves by its velocity and
 * enables its sphere again unless it has hit. It then re-randomizes the arm points, rows and turns, deletes itself
 * once it has flown past 0x2000 and counts the frame.
 * The match depends on the do { } while (0) blocks around the frame<20 body and around the delete in its first check:
 * each stops CSE from sharing the position and fighter loads across their branches. */
void SeraphimonSpecial1Hitbox_tick(SeraphimonSpecial1Hitbox *this) {
    Vec3 *pos = (Vec3 *)&this->position;
    s32 value;
    s32 i;

    this->unk38.position.vx = this->position.vx;
    this->unk38.position.vy = this->position.vy;
    this->unk38.position.vz = this->position.vz;
    if (this->frame < 20) {
        do {
            Fighter_getPosition(this->fighter, pos);
            this->position.vx += this->facing * 0xE0;
            this->position.vy -= 0x160;
            this->unk38.flags.bits.disabled = 1;
            if (this->fighter == NULL) {
                do {
                    entityDelete(&this->entity);
                    return;
                } while (0);
            }
            if (Fighter_isAttackIdle(this->fighter)) {
                entityDelete(&this->entity);
                return;
            }
        } while (0);
    } else {
        s32 x = this->position.vx;
        s32 y = this->position.vy;
        s32 z = this->position.vz;

        x += this->velocity.vx;
        y += this->velocity.vy;
        z += this->velocity.vz;
        this->position.vx = x;
        this->position.vy = y;
        this->position.vz = z;
        this->distance += this->speed;
        if (this->hasHit == 0) {
            this->unk38.flags.bits.disabled = 0;
        }
    }
    for (i = 0; i < 4; i++) {
        this->armPoints[i * 4].vx = 0;
        this->armPoints[i * 4].vy = 0;
        this->armPoints[i * 4 + 1].vx = (mersenneTwisterGenerate(&this->list->random) & 0x3F) + 0x40;
        this->armPoints[i * 4 + 1].vy = (mersenneTwisterGenerate(&this->list->random) & 0x7F) - 0x40;
        this->armPoints[i * 4 + 2].vx = (mersenneTwisterGenerate(&this->list->random) & 0x3F) + 0x90;
        this->armPoints[i * 4 + 2].vy = (mersenneTwisterGenerate(&this->list->random) & 0x7F) - 0x40;
        this->armPoints[i * 4 + 3].vx = (mersenneTwisterGenerate(&this->list->random) & 0x3F) + 0x100;
        this->armPoints[i * 4 + 3].vy = (mersenneTwisterGenerate(&this->list->random) & 0x7F) - 0x40;
    }
    for (i = 0; i < 4; i++) {
        value = mersenneTwisterGenerate(&this->list->random) & 3;
        if (value == 3) {
            value = 0;
        }
        this->armRows[i] = value;
        this->armTurns[i] = mersenneTwisterGenerate(&this->list->random) & 0x3FF;
    }
    if (this->distance > 0x2000) {
        entityDelete(&this->entity);
        return;
    }
    this->frame++;
}

/* Draws the special move 1's hitbox: a glow of four mirrored quarter squares of side frame * 16 (up to 0x100) around
 * its position, then its four arms, each a strip of three quads along its points, turned by a quarter turn per arm
 * plus the arm's own turn.
 * The match depends on taking the camera as the s32 the vtable passes and casting it in a local, on the tpage store
 * before the color in the arms' setup, and on armPoints being one array indexed i * 4 + j (with a [4][4] array,
 * `j + 1` becomes an expression GCSE shares with the increment and the loop keeps j). */
void SeraphimonSpecial1Hitbox_draw(SeraphimonSpecial1Hitbox *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    VECTOR position;
    MatrixWords m;
    u_long *ot;
    void *packet;
    s32 zShift;
    u16 vramY;
    s32 tpage;
    s16 side;
    s32 i;
    s32 j;
    s32 rowTop;
    s32 rowBottom;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift + 1;
    side = this->frame;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x80;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xBF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x3F;
    shape.color = 0x404040;
    vramY = this->vramY;
    shape.flags = 10;
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.tpage = tpage;
    position = this->position;
    if (side > 16) {
        side = 16;
    }
    side <<= 4;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    corners[0].vx = corners[2].vx = position.vx - side;
    corners[1].vx = corners[3].vx = position.vx;
    corners[0].vy = corners[1].vy = position.vy - side;
    corners[2].vy = corners[3].vy = position.vy;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vx = corners[2].vx = side + position.vx;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vy = corners[1].vy = side + position.vy;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vx = corners[2].vx = position.vx - side;
    packet = buildPolyFT4(&shape, packet, ot, zShift);

    shape.tpage = tpage;
    shape.color = 0xC08000;
    shape.clut = getClut(0x1C0, vramY + 0xF9);
    shape.flags = (shape.flags & ~3) | 9;
    for (i = 0; i < 4; i++) {
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = 0;
        m.m.t[1] = 0;
        m.m.t[2] = 0;
        matrixSetRotationZ(&m.m, (i << 10) + this->armTurns[i]);
        m.m.t[0] = position.vx;
        m.m.t[1] = position.vy;
        m.m.t[2] = position.vz;
        setModelMatrix(&m.m);
        rowTop = this->armRows[i] << 5;
        rowBottom = rowTop + 0x1F;
        for (j = 0; j < 3; j++) {
            corners[0].vx = corners[2].vx = this->armPoints[i * 4 + j].vx;
            corners[1].vx = corners[3].vx = this->armPoints[i * 4 + j + 1].vx;
            corners[0].vy = this->armPoints[i * 4 + j].vy - 0x20;
            corners[2].vy = this->armPoints[i * 4 + j].vy + 0x20;
            corners[1].vy = this->armPoints[i * 4 + j + 1].vy - 0x20;
            corners[3].vy = this->armPoints[i * 4 + j + 1].vy + 0x20;
            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = j * 0x15 + 0x40;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = j * 0x15 + 0x55;
            UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = rowTop;
            UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = rowBottom;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

/* Builds the special move 3's bolt for fighter and its fight. */
SeraphimonSpecial3Bolt *SeraphimonSpecial3Bolt_init(SeraphimonSpecial3Bolt *this, Fighter *fighter, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &SERAPHIMON_SPECIAL3_BOLT_VTABLE.entries;
    this->fighter = fighter;
    this->unk1C = fight;
    this->unk30 = 0;
    this->ticks = 0;
    this->unk38 = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 3's bolt's destructor. */
void SeraphimonSpecial3Bolt_destroy(Entity *this, s32 flags) {
    this->vtable = &SERAPHIMON_SPECIAL3_BOLT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 3's bolt's tick: for 24 ticks it rerolls its nine offsets (-0x400..0x3FF, times 1 to 9, an
 * eighth of it) and its eight strips (0, 1 or 2, a 3 counting as 2) from the fight's random numbers, then deletes
 * itself. */
void SeraphimonSpecial3Bolt_tick(SeraphimonSpecial3Bolt *this) {
    s32 i;
    s32 value;

    if (this->ticks < 24) {
        for (i = 0; i < 9; i++) {
            this->bends[i] = ((s32)((mersenneTwisterGenerate(&this->unk1C->random) & 0x7FF) - 0x400) * (i + 1)) >> 3;
        }
        for (i = 0; i < 8; i++) {
            value = mersenneTwisterGenerate(&this->unk1C->random) & 3;
            if (value == 3) {
                value = 2;
            }
            this->strips[i] = value;
        }
        this->ticks++;
    } else {
        entityDelete(&this->entity);
    }
}

/* Draws the special move 3's bolt: a column of 8 quads above the opponent's position, each 0x100
 * high and ticks * 32 wide, bent by the random x offsets in bends and textured with the 0x20-wide strip of the texture
 * page at (0x1C0, vramY) that strips picks (rows 0x40 to 0x7F), fading with (24 - ticks) * 8. The camera comes as an
 * s32, as in SeraphimonSpecial1Hitbox_draw (a Camera * parameter schedules its ot and zShift loads late). */
void SeraphimonSpecial3Bolt_draw(SeraphimonSpecial3Bolt *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    Vec3 pos;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 shade;
    s32 halfWidth;
    s32 i;
    u16 vramY;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    packet = PRIM_BUFFER_FREE;
    zShift = camera->zShift + 1;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x40;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x7F;
    shape.flags = SPRITE_SEMI_TRANS | 1;
    shade = (24 - this->ticks) * 8;
    shape.color = (shade >> 1) | (shade << 8) | (shade << 16);
    vramY = this->vramY;
    shape.clut = getClut(0x1C0, vramY + 0xFF);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    Fighter_getOpponentPosition(this->fighter, &pos);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x40;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x7F;
    halfWidth = this->ticks << 4;
    for (i = 1; i < 9; i++) {
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = (this->strips[i - 1] << 5) + 0x80;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = (this->strips[i - 1] << 5) + 0x9F;
        corners[0].vx = this->bends[i] + (pos.vx - halfWidth);
        corners[1].vx = this->bends[i] + (pos.vx + halfWidth);
        corners[2].vx = this->bends[i - 1] + (pos.vx - halfWidth);
        corners[3].vx = this->bends[i - 1] + (pos.vx + halfWidth);
        corners[0].vy = corners[1].vy = pos.vy - (i << 8);
        corners[2].vy = corners[3].vy = pos.vy - ((i - 1) << 8);
        corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = pos.vz;
        packet = buildPolyFT4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* Builds a special move 3 effect (virtual table D_8006B624) for fighter and its fight. */
Unk800B01AC *func_800B01AC(Unk800B01AC *this, Fighter *fighter, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006B624.entries;
    this->fighter = fighter;
    this->unk1C = fight;
    this->unk30 = 0;
    this->ticks = 0;
    this->unk38 = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The destructor of the entity class of vtable D_8006B624, which func_800B01AC installs. */
void func_800B021C(Entity *this, s32 flags) {
    this->vtable = &D_8006B624.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Moves 0x24 down by 0x120 for 24 ticks, then deletes itself. */
void func_800B0270(Unk800B01AC *this, s32 arg) {
    if (this->ticks >= 24) {
        entityDelete(&this->entity);
    } else {
        this->ticks++;
        this->unk24 -= 0x120;
    }
}

/* Draws D_8006B624's effect: a quarter picture of side ticks * 32 mirrored into the four quarters around the point
 * 0x150 above the fighter, fading out over the 24 ticks. The match depends on taking the camera as the s32 the vtable
 * passes and casting it in a local. */
void func_800B02E0(Unk800B01AC *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    VECTOR pos;
    u_long *ot;
    u8 *packet;
    s32 zShift;
    s32 shade;
    s32 size;
    u16 vramY;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    zShift = camera->zShift + 1;
    packet = PRIM_BUFFER_FREE;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x3F;
    shape.flags = SPRITE_SEMI_TRANS | 1;
    shade = 24 - this->ticks;
    shape.color = (shade << 3) | (shade << 11) | (shade << 19);
    vramY = this->vramY;
    shape.clut = getClut(0x1C0, vramY + 0xF8);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    Fighter_getPosition(this->fighter, (Vec3 *)&pos);
    pos.vy -= 0x150;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    size = this->ticks << 5;
    corners[0].vx = corners[2].vx = pos.vx - size;
    corners[1].vx = corners[3].vx = pos.vx;
    corners[0].vy = corners[1].vy = pos.vy - size;
    corners[2].vy = corners[3].vy = pos.vy;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = pos.vz;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vx = corners[2].vx = pos.vx + size;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vy = corners[1].vy = pos.vy + size;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vx = corners[2].vx = pos.vx - size;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Builds the special move 3's flash for fighter and its fight; the same fields as func_800B01AC's. */
SeraphimonSpecial3Flash *SeraphimonSpecial3Flash_init(SeraphimonSpecial3Flash *this, Fighter *fighter, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &SERAPHIMON_SPECIAL3_FLASH_VTABLE.entries;
    this->fighter = fighter;
    this->unk1C = fight;
    this->unk30 = 0;
    this->ticks = 0;
    this->unk38 = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 3's flash's destructor. */
void SeraphimonSpecial3Flash_destroy(Entity *this, s32 flags) {
    this->vtable = &SERAPHIMON_SPECIAL3_FLASH_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Moves 0x24 down by 0x120 for 16 ticks, then deletes itself. */
void SeraphimonSpecial3Flash_tick(Unk800B01AC *this, s32 arg) {
    if (this->ticks >= 16) {
        entityDelete(&this->entity);
    } else {
        this->ticks++;
        this->unk24 -= 0x120;
    }
}

/* Puts point at radius from center, at angle (of 4096 a turn) in the xy plane. */
static inline void setOnCircle(SVECTOR *point, Vec3 *center, s32 angle, s32 radius) {
    point->vx = center->vx + ((COS_SIN_TABLE[angle & 0xFFF].cos * radius) >> 12);
    point->vy = center->vy + ((COS_SIN_TABLE[angle & 0xFFF].sin * radius) >> 12);
    point->vz = center->vz;
}
/* Puts point i of a circle of 16 around center (a 16th of a turn apart) at radius. */
static inline void setCirclePoint(SVECTOR *points, s32 i, Vec3 *center, s32 radius) {
    setOnCircle(&points[i], center, i << 8, radius);
}
/* Projects shape as a semi-transparent triangle (rate 1) into packet. */
static inline void *buildSemiTransPolyG3(PolyG3Shape *shape, void *packet, u_long *ot, s32 zShift) {
    shape->flags = (shape->flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    return buildPolyG3(shape, packet, ot, zShift);
}
/* Draws the special move 3's flash: a fan of 16 semi-transparent triangles, a disc of radius
 * (ticks + 10) * 32 around the opponent's position 0x80 up, (16 - ticks) * 15 bright at the centre (half that in red
 * and green) and black at the rim. */
void SeraphimonSpecial3Flash_draw(SeraphimonSpecial3Flash *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    PolyG3Shape shape;
    SVECTOR rim[17];
    SVECTOR center;
    Vec3 pos;
    u8 *packet;
    s32 zShift;
    u_long *ot;
    s32 shade;
    s32 radius;
    s32 i;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift + 1;
    shape.flags = 0;
    shade = (16 - this->ticks) * 15;
    radius = (this->ticks + 10) << 5;
    Fighter_getOpponentPosition(this->fighter, &pos);
    pos.vy -= 0x80;
    center.vx = pos.vx;
    center.vy = pos.vy;
    center.vz = pos.vz;
    for (i = 0; i <= 16; i++) {
        setCirclePoint(rim, i, &pos, radius);
    }
    for (i = 0; i < 16; i++) {
        shape.corners[0] = &center;
        shape.corners[1] = &rim[i];
        shape.corners[2] = &rim[i + 1];
        /* The match depends on the color being computed here: gcse hoists its two shifts of shade before loop.c
         * moves the rest out, the game's order. */
        shape.colors[0] = (shade >> 1) | ((shade >> 1) << 8) | (shade << 16);
        shape.colors[1] = 0;
        shape.colors[2] = 0;
        packet = buildSemiTransPolyG3(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

const EntityVtableData SERAPHIMON_SPECIAL3_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SeraphimonSpecial3Flash_tick),
        VTABLE_ENTRY(0, SeraphimonSpecial3Flash_draw),
        VTABLE_ENTRY(0, SeraphimonSpecial3Flash_destroy),
    },
    VTABLE_END,
};

const EntityVtableData D_8006B624 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800B0270),
        VTABLE_ENTRY(0, func_800B02E0),
        VTABLE_ENTRY(0, func_800B021C),
    },
    VTABLE_END,
};

const EntityVtableData SERAPHIMON_SPECIAL3_BOLT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SeraphimonSpecial3Bolt_tick),
        VTABLE_ENTRY(0, SeraphimonSpecial3Bolt_draw),
        VTABLE_ENTRY(0, SeraphimonSpecial3Bolt_destroy),
    },
    VTABLE_END,
};

const VtableEntry SERAPHIMON_SPECIAL1_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, SeraphimonSpecial1Hitbox_hit),
    VTABLE_ENTRY(-0x18, SeraphimonSpecial1Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData SERAPHIMON_SPECIAL1_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SeraphimonSpecial1Hitbox_tick),
        VTABLE_ENTRY(0, SeraphimonSpecial1Hitbox_draw),
        VTABLE_ENTRY(0, SeraphimonSpecial1Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData SERAPHIMON_SPECIAL2_SPARK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SeraphimonSpecial2Spark_tick),
        VTABLE_ENTRY(0, SeraphimonSpecial2Spark_draw),
        VTABLE_ENTRY(0, SeraphimonSpecial2Spark_destroy),
    },
    VTABLE_END,
};

const EntityVtableData SERAPHIMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SeraphimonSpecial2Effect_tick),
        VTABLE_ENTRY(0, SeraphimonSpecial2Effect_draw),
        VTABLE_ENTRY(0, SeraphimonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry SERAPHIMON_SPECIAL2_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, SeraphimonSpecial2Hitbox_hit),
    VTABLE_ENTRY(-0x18, SeraphimonSpecial2Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData SERAPHIMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SeraphimonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, SeraphimonSpecial2Hitbox_draw),
        VTABLE_ENTRY(0, SeraphimonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

const FighterVtableData SERAPHIMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Seraphimon_destroy),
        },
        VTABLE_ENTRY(0, Seraphimon_endMove),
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
        VTABLE_ENTRY(0, Fighter_attack3),
        VTABLE_ENTRY(0, Fighter_upAttack),
        VTABLE_ENTRY(0, Fighter_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Seraphimon_throw),
        VTABLE_ENTRY(0, Seraphimon_special1),
        VTABLE_ENTRY(0, Seraphimon_special2),
        VTABLE_ENTRY(0, Seraphimon_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Seraphimon_airSpecial1),
        VTABLE_ENTRY(0, Seraphimon_airSpecial2),
    },
    VTABLE_END,
};
