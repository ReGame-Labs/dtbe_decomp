/* Terriermon (CHARACTER_TERRIERMON): the fighter createFighter builds for it, its moves, and the entities they spawn:
 * the special move 1's projectile and effect, and the special move 2's hitboxes and effect. */

#include "common.h"
#include <abs.h>
#include "battle/game_classes.h"
#include "engine/math/sin_cos.h"
#include "engine/math/matrix.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/scene_graph.h"
#include "engine/math/block_copy.h"

/* transformGetWorld of a scene object's transform, inline. The match depends on the parent being read through object
 * and the rest through transform. */
static inline MATRIX *getWorldMatrix(SceneObject *object) {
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

void Terriermon_spawnSpecial2Effect(Fighter *this);
Model *Fighter_getModel(Fighter *this);
struct TerriermonSpecial2Hitbox *TerriermonSpecial2Hitbox_init(struct TerriermonSpecial2Hitbox *this,
                                                               Terriermon *owner, VECTOR *pos, Fight *list, u32 damage);
TerriermonSpecial1Effect *TerriermonSpecial1Effect_init(TerriermonSpecial1Effect *this, Fighter *arg);
Projectile *TerriermonSpecial1Projectile_init(Projectile *this, Fighter *fighter, Vec3 *position, Vec3 *velocity,
                                              Fight *fight);
Entity *TerriermonSpecial2Effect_init(Entity *this, Fighter *arg);
extern const FaceEntry TERRIERMON_FACES[];
extern const EntityVtableData TERRIERMON_SPECIAL2_EFFECT_VTABLE;
extern const EntityVtableData TERRIERMON_SPECIAL1_EFFECT_VTABLE;
extern const VtableEntry TERRIERMON_SPECIAL2_HITBOX_HIT_VTABLE[];
extern const EntityVtableData TERRIERMON_SPECIAL2_HITBOX_VTABLE;
extern const FighterVtableData TERRIERMON_VTABLE;
extern const EntityVtableData TERRIERMON_SPECIAL1_PROJECTILE_VTABLE;
extern const VtableEntry TERRIERMON_SPECIAL1_PROJECTILE_HIT_VTABLE[];
void Terriermon_spawnSpecial1Projectile(Fighter *this);
void Terriermon_spawnSpecial1Effect(Fighter *this);
/* offset's initializer in Terriermon_throw (GCC would keep it as an anonymous constant) */
extern const VECTOR D_8006C06C;

/* Builds Terriermon: a Fighter with its own vtable and faces, no hit cooldown or count. */
Terriermon *Terriermon_init(Terriermon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &TERRIERMON_VTABLE.entries.entity;
    Fighter_setFaceTable(&this->base, TERRIERMON_FACES);
    this->hitCooldown = this->hitCount = 0;
    return this;
}

/* Terriermon's destructor. */
void Terriermon_destroy(Entity *this, s32 flags) {
    this->vtable = &TERRIERMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Crouching attack, from Fighter_getParams's attack 5: frame 0 its clip, the attack's hit and knockback (forward), and
 * dust; until frame 17 an acceleration of (16 - frame) * 0x600 forward; the attack's parts from its first to its last
 * active frame, else none. */
void Terriermon_crouchAttack(Fighter *this, s32 frame) {
    const FighterParams *table;
    s32 vx;

    Fighter_lockSteering(this);
    table = Fighter_getParams(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_CROUCH_ATTACK, 0, 0, -1);
        this->hitDamage = table->attacks[5].hitDamage;
        /* The match depends on the product computed before the stores of 0x458 and 0x45C and stored last */
        vx = table->attacks[5].knockbackX * Fighter_getFacing(this);
        this->hitKnockback.vy = -table->attacks[5].knockbackY;
        this->hitKnockback.vz = 0;
        this->hitKnockback.vx = vx;
        Fighter_spawnDust(this, -1, 0x60, 3);
    }
    if (frame < 17) {
        Fighter_accelerateTo(this, Fighter_getFacing(this) * (16 - frame) * 0x600);
    }
    if (frame >= table->attacks[5].firstActiveFrame && table->attacks[5].lastActiveFrame >= frame) {
        Fighter_setAttackParts(this, table->attacks[5].parts);
    } else {
        this->attackParts = 0;
    }
}

/* Throw: Fighter's; until frame 10 the fighter stops (Fighter_accelerateTo(0)) and the opponent takes its velocity and
 * force; frame 0 holds the opponent in FIGHTER_CLIP_FLINCH; frame 10, when the opponent is within 0x180 by 0x80, throws
 * it (Fighter_takeHit) with a spark at node 12, else lets it go (Fighter_stopActionClip). */
void Terriermon_throw(Fighter *this, s32 frame) {
    Vec3 position;
    Vec3 opponentPosition;
    Vec3 velocity;
    Vec3 node;
    VECTOR offset;
    Fighter *opponent;
    Entity *child;
    s32 dx, dy;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    if (frame < 10) {
        s32 x, y, z;

        Fighter_accelerateTo(this, 0);
        /* The match depends on reading each vector's three words before storing any, as vecCopy does. */
        x = this->velocity.vx;
        y = this->velocity.vy;
        z = this->velocity.vz;
        opponent->velocity.vx = x;
        opponent->velocity.vy = y;
        opponent->velocity.vz = z;
        x = this->force.vx;
        y = this->force.vy;
        z = this->force.vz;
        opponent->force.vx = x;
        opponent->force.vy = y;
        opponent->force.vz = z;
    }
    switch (frame) {
    case 0:
        Fighter_hold(opponent, 10);
        Fighter_setClip(opponent, FIGHTER_CLIP_FLINCH, 0, 0);
        break;
    case 10:
        Fighter_getPosition(this, &position);
        Fighter_getOpponentPosition(this, &opponentPosition);
        dx = ABS(position.vx - opponentPosition.vx);
        dy = ABS(position.vy - opponentPosition.vy);
        if (dx < 0x180 && dy < 0x80) {
            velocity.vx = (s16)Fighter_getFacing(this) * 14560;
            velocity.vy = -0x2AA8;
            velocity.vz = 0;
            Fighter_takeHit(opponent, 0xC38C1B58, &velocity, 0);
            offset = D_8006C06C;
            Fighter_getNodePosition(this, (VECTOR *)&node, 12, &offset);
            child = allocEntityMemory(0x48);
            if (child != NULL) {
                HitSpark_init(entityOperatorNewAt(0x48, child), &node, &ZERO_VECTOR, 0xC0, 0x808080);
            }
            Fighter_addEntity(this, child);
        } else {
            Fighter_hold(opponent, 0);
            Fighter_stopActionClip(this);
        }
        break;
    }
}

/* Special move 1: Fighter's; the effect and the voice at frame 1, the projectile and sound 0xF7 at frame 13; until
 * frame 14 the force brakes a sixteenth of the horizontal velocity. */
void Terriermon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Terriermon_spawnSpecial1Effect(this);
        Fighter_playVoice(this, 0xFB);
    }
    if (frame == 13) {
        Terriermon_spawnSpecial1Projectile(this);
        Fighter_playSound(this, 0xF7);
    }
    if (frame < 14) {
        this->force.vx += -this->velocity.vx >> 4;
    }
}

/* Special move 1 in the air: Fighter's; the effect and the voice at frame 1, the projectile, sound 0xF7 and a push back
 * by 0x3000 at frame 13; until frame 14 the force brakes a sixteenth of the horizontal velocity and all of a fall. */
void Terriermon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Terriermon_spawnSpecial1Effect(this);
        Fighter_playVoice(this, 0xFB);
    }
    if (frame == 13) {
        Terriermon_spawnSpecial1Projectile(this);
        Fighter_playSound(this, 0xF7);
        this->force.vx -= Fighter_getFacing(this) * 0x3000;
    }
    if (frame < 14) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

/* Spawns the special move 1's projectile 0x80 above the fighter, flying 128 a frame forward. */
void Terriermon_spawnSpecial1Projectile(Fighter *this) {
    Vec3 position;
    Vec3 velocity;
    Fight *fight;
    Entity *child;

    Fighter_getPosition(this, &position);
    position.vy -= 0x80;
    velocity.vx = Fighter_getFacing(this) * 128;
    velocity.vy = 0;
    velocity.vz = 0;
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0xC0);
    if (child != NULL) {
        TerriermonSpecial1Projectile_init(entityOperatorNewAt(0xC0, child), this, &position, &velocity, fight);
    }
    Fighter_addEntity(this, child);
}

/* Spawns the special move 1's effect on the fighter. */
void Terriermon_spawnSpecial1Effect(Fighter *this) {
    Entity *child = allocEntityMemory(0x44);

    if (child != NULL) {
        TerriermonSpecial1Effect_init(entityOperatorNewAt(0x44, child), this);
    }
    Fighter_addEntity(this, child);
}

/* Special move 2: Fighter's; frame 0 the voice and sound 0xF8, the hit cooldown and count cleared; the cooldown
 * counts down to 0; the effect on odd frames before 16; on frames 4 to 29 while the cooldown is 0, a hitbox at point
 * 5 (odd frames) or 12, its damage 0xC7AC1000 instead of 0x7AC0800 once the hit count reaches 2; before frame 31 an
 * acceleration forward and an upward velocity of frame * 256, else a stop; dust before frame 3. */
void Terriermon_special2(Terriermon *this, s32 frame) {
    Fight *fight;
    /* The match depends on pos declared before offset: their stack slots. */
    VECTOR pos;
    VECTOR offset;
    u32 damage;
    s32 odd;

    Fighter_special2(&this->base, frame);
    Fighter_lockSteering(&this->base);
    if (frame == 0) {
        Fighter_playVoice(&this->base, 0xFC);
        Fighter_playSound(&this->base, 0xF8);
        this->hitCooldown = 0;
        this->hitCount = 0;
    }
    this->hitCooldown--;
    if (this->hitCooldown < 0) {
        this->hitCooldown = 0;
    }
    odd = frame & 1;
    if (odd && frame < 16) {
        Terriermon_spawnSpecial2Effect(&this->base);
    }
    if (frame < 30 && this->hitCooldown == 0 && frame >= 4) {
        fight = Fighter_getScene(&this->base);
        memset(&offset, 0, sizeof(offset));
        damage = 0x7AC0800;
        if (this->hitCount >= 2) {
            damage = 0xC7AC1000;
        }
        /* The match depends on a child per branch: one shared variable takes $s0 before damage. */
        if (odd) {
            Entity *child;

            Fighter_getNodePosition(&this->base, &pos, 5, &offset);
            child = allocEntityMemory(0x94);
            if (child != NULL) {
                TerriermonSpecial2Hitbox_init(entityOperatorNewAt(0x94, child), this, &pos, fight, damage);
            }
            Fighter_addEntity(&this->base, child);
        } else {
            Entity *child;

            Fighter_getNodePosition(&this->base, &pos, 12, &offset);
            child = allocEntityMemory(0x94);
            if (child != NULL) {
                TerriermonSpecial2Hitbox_init(entityOperatorNewAt(0x94, child), this, &pos, fight, damage);
            }
            Fighter_addEntity(&this->base, child);
        }
    }
    if (frame < 31) {
        Fighter_accelerateTo(&this->base, Fighter_getFacing(&this->base) << 14);
        this->base.velocity.vy = -(frame << 8);
    } else {
        Fighter_accelerateTo(&this->base, 0);
    }
    if (frame < 3) {
        Fighter_spawnDust(&this->base, -1, 0x60, 5);
    }
}

/* Special move 2 in the air: as Terriermon_special2 from frame 0 and without the dust. */
void Terriermon_airSpecial2(Terriermon *this, s32 frame) {
    Fight *fight;
    /* The match depends on pos declared before offset: their stack slots. */
    VECTOR pos;
    VECTOR offset;
    u32 damage;
    s32 odd;

    Fighter_special2(&this->base, frame);
    Fighter_lockSteering(&this->base);
    if (frame == 0) {
        Fighter_playVoice(&this->base, 0xFC);
        Fighter_playSound(&this->base, 0xF8);
        this->hitCooldown = 0;
        this->hitCount = 0;
    }
    this->hitCooldown--;
    if (this->hitCooldown < 0) {
        this->hitCooldown = 0;
    }
    odd = frame & 1;
    if (odd && frame < 16) {
        Terriermon_spawnSpecial2Effect(&this->base);
    }
    if (frame < 30 && this->hitCooldown == 0) {
        fight = Fighter_getScene(&this->base);
        memset(&offset, 0, sizeof(offset));
        damage = 0x7AC0800;
        if (this->hitCount >= 2) {
            damage = 0xC7AC1000;
        }
        /* The match depends on a child per branch: one shared variable takes $s0 before damage. */
        if (odd) {
            Entity *child;

            Fighter_getNodePosition(&this->base, &pos, 5, &offset);
            child = allocEntityMemory(0x94);
            if (child != NULL) {
                TerriermonSpecial2Hitbox_init(entityOperatorNewAt(0x94, child), this, &pos, fight, damage);
            }
            Fighter_addEntity(&this->base, child);
        } else {
            Entity *child;

            Fighter_getNodePosition(&this->base, &pos, 12, &offset);
            child = allocEntityMemory(0x94);
            if (child != NULL) {
                TerriermonSpecial2Hitbox_init(entityOperatorNewAt(0x94, child), this, &pos, fight, damage);
            }
            Fighter_addEntity(&this->base, child);
        }
    }
    if (frame < 31) {
        Fighter_accelerateTo(&this->base, Fighter_getFacing(&this->base) << 14);
        this->base.velocity.vy = -(frame << 8);
    } else {
        Fighter_accelerateTo(&this->base, 0);
    }
}

/* Spawns the special move 2's effect on the fighter. */
void Terriermon_spawnSpecial2Effect(Fighter *this) {
    Entity *child = allocEntityMemory(0x120);

    if (child != NULL) {
        TerriermonSpecial2Effect_init(entityOperatorNewAt(0x120, child), this);
    }
    Fighter_addEntity(this, child);
}

/* A hitbox of the special move 2: it lives one tick. */
typedef struct TerriermonSpecial2Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Terriermon *owner;
    /* 0x84 */ Vec3 position;
    /* 0x90 */ s32 unk90;
} TerriermonSpecial2Hitbox;

/* Builds a special move 2 hitbox for owner at pos with damage, its knockback 0x2AA8 toward the opponent
 * (Fighter_getOpponentPosition), and adds its sphere to the owner's side of list (Fighter_getSide). */
TerriermonSpecial2Hitbox *TerriermonSpecial2Hitbox_init(TerriermonSpecial2Hitbox *this, Terriermon *owner,
                                                        VECTOR *pos, Fight *list, u32 damage) {
    Vec3 ownerPosition;
    Vec3 opponentPosition;
    VECTOR v;
    s32 push;
    s32 x, y, z;
    ListNode *node;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->parts.base, &owner->base, damage, (Vec3 *)&ZERO_VECTOR, 1);
    this->parts.base.vtable = TERRIERMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &TERRIERMON_SPECIAL2_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, (Vec3 *)pos, 0x80, &this->parts.base);
    Fighter_getPosition(&owner->base, &ownerPosition);
    Fighter_getOpponentPosition(&owner->base, &opponentPosition);
    /* The match depends on one variable for the difference and the push */
    push = opponentPosition.vx - ownerPosition.vx;
    if (push > 0) {
        push = 0x2AA8;
    } else {
        push = -0x2AA8;
    }
    v.vx = push;
    v.vy = 0;
    v.vz = 0;
    Hit_setKnockback(&this->parts.base, &v);
    this->owner = owner;
    /* The match depends on reading the three words before storing any, as vecCopy does. */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    /* The match depends on the node's address taken here, kept in a saved register for the list calls */
    node = &this->parts.part.link;
    this->parts.part.entity = &this->parts.entity;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    if (Fighter_getSide(&owner->base) == 0) {
        Fight_addSide0Shape(list, node);
    } else {
        Fight_addSide1Shape(list, node);
    }
    return this;
}

/* The special move 2 hitbox's destructor. */
void TerriermonSpecial2Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = TERRIERMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->entity.vtable = &TERRIERMON_SPECIAL2_HITBOX_VTABLE.entries;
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

/* The hit flash at the hitbox: a guard flash. */
static inline Entity *TerriermonSpecial2Hitbox_newFlash(TerriermonSpecial2Hitbox *this) {
    Entity *child = allocEntityMemory(0x58);

    if (child != NULL) {
        GuardFlash_initInline(entityOperatorNewAt(0x58, child), (VECTOR *)&this->position, 0x40, 0xA0A0A0);
    }
    return child;
}

/* The hit spark at the hitbox. */
static inline Entity *TerriermonSpecial2Hitbox_newSpark(TerriermonSpecial2Hitbox *this) {
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        HitSpark_init(entityOperatorNewAt(0x48, child), &this->position, &ZERO_VECTOR, 0x80, 0x808080);
    }
    return child;
}

/* On a hit: Hit_apply, the owner's special 2 waits 6 frames before its next hitbox and counts the hit; a guard flash
 * when it struck a guarding fighter, else a hit spark. */
void TerriermonSpecial2Hitbox_hit(TerriermonSpecial2Hitbox *this, CollisionSphere *sum) {
    Entity *target;

    Hit_apply(&this->parts.base, sum);
    target = sum->entity;
    this->owner->hitCooldown = 6;
    this->owner->hitCount++;
    if (target != NULL && entityGetKind(target) == ENTITY_KIND_FIGHTER) {
        entityAddSibling(&this->parts.entity, Fighter_isGuarding((Fighter *)target)
                                                  ? TerriermonSpecial2Hitbox_newFlash(this)
                                                  : TerriermonSpecial2Hitbox_newSpark(this));
    } else {
        entityAddSibling(&this->parts.entity, TerriermonSpecial2Hitbox_newSpark(this));
    }
}

/* Deletes the hitbox at its first tick. */
void TerriermonSpecial2Hitbox_tick(TerriermonSpecial2Hitbox *this, s32 arg) {
    entityDelete(&this->parts.entity);
}

/* Builds the special move 1's projectile: Projectile_init with 0x80, 0x7A81800, 0x2000 and 3, then its vtables. */
Projectile *TerriermonSpecial1Projectile_init(Projectile *this, Fighter *fighter, Vec3 *position, Vec3 *velocity,
                                              Fight *fight) {
    Projectile_init(this, fighter, position, velocity, 0x80, 0x7A81800, 0x2000, 3);
    this->parts.base.vtable = TERRIERMON_SPECIAL1_PROJECTILE_HIT_VTABLE;
    this->parts.entity.vtable = &TERRIERMON_SPECIAL1_PROJECTILE_VTABLE.entries;
    return this;
}

/* Draws the special move 1 projectile. */
void TerriermonSpecial1Projectile_draw(Projectile *this, Camera *arg) {
    Camera *camera = arg; /* The match depends on copying the camera to a local (it goes to $s1, ot to $s2). */
    MatrixWords m;
    SVECTOR corners[4];
    PolyGT4Shape shape;
    Vec3 *pos = &this->position;
    s32 x = pos->vx;
    s32 y = pos->vy;
    s32 z = pos->vz;
    s32 dir;
    s16 vx;
    u32 u;
    u16 vramY;
    u_long *ot;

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

    dir = 1;
    corners[0].vy = -0x68;
    corners[0].vz = 0;
    corners[1].vy = -0x68;
    corners[1].vz = 0;
    corners[2].vy = 0x68;
    corners[2].vz = 0;
    corners[3].vy = 0x68;
    corners[3].vz = 0;
    /* The match depends on the negated half-width in its own s16 local. */
    {
        s16 n;
        vx = (this->age << 3) + 0x68;
        n = -vx;
        corners[0].vx = n;
        corners[1].vx = vx;
        corners[2].vx = n;
        corners[3].vx = vx;
    }
    if (this->velocity.vx < 0) {
        dir = -1;
    }
    u = 0x20;
    shape.flags = 0;
    vramY = this->vramY;
    if (dir > 0) {
        shape.corners[0] = &corners[0];
        shape.corners[1] = &corners[1];
        shape.corners[2] = &corners[2];
        shape.corners[3] = &corners[3];
        shape.colors[0] = (shape.colors[2] = 0x8000);
        shape.colors[1] = (shape.colors[3] = 0xA0C0A0);
    } else {
        shape.corners[0] = &corners[2];
        shape.corners[1] = &corners[3];
        shape.corners[2] = &corners[0];
        shape.corners[3] = &corners[1];
        shape.colors[1] = (shape.colors[3] = 0x8000);
        shape.colors[0] = (shape.colors[2] = 0xA0C0A0);
    }

    shape.u1 = (shape.u3 = 0x3F);
    shape.v2 = (shape.v3 = 0x1F);
    shape.clut = ((vramY + 0xFD) << 6) | 0x1C;
    shape.tpage = ((((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2));
    shape.u0 = (shape.u2 = u);
    shape.v0 = (shape.v1 = 0);
    shape.flags = (shape.flags & ~3) | 9;

    PRIM_BUFFER_FREE = buildPolyGT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
}

/* Builds the special move 1's effect for fighter at its position (Fighter_getPosition). */
TerriermonSpecial1Effect *TerriermonSpecial1Effect_init(TerriermonSpecial1Effect *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &TERRIERMON_SPECIAL1_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    Fighter_getPosition(fighter, &this->position);
    this->unk2C = 0x40;
    this->unk30 = 0x80;
    this->unk34 = 0;
    this->ticks = 0;
    this->unk3C = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 1 effect's destructor. */
void TerriermonSpecial1Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &TERRIERMON_SPECIAL1_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Follows the character's position, 0x60 above it, for 13 ticks, then deletes itself. */
void TerriermonSpecial1Effect_tick(TerriermonSpecial1Effect *this, s32 arg) {
    if (this->ticks >= 13) {
        entityDelete(&this->entity);
    } else {
        this->ticks++;
        Fighter_getPosition(this->fighter, &this->position);
        this->position.vy -= 0x60;
    }
}

/* Draws the effect around the character: a fading glow growing with ticks, then a smaller core of 0xA0C080. */
void TerriermonSpecial1Effect_draw(TerriermonSpecial1Effect *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyGT4Shape shape;
    Vec3 *pos = &this->position;
    s32 x = pos->vx;
    s32 y = pos->vy;
    s32 z = pos->vz;
    u_long *ot;
    s32 zShift;
    void *packet;
    s16 cx;
    s32 facing;
    s16 w;
    s16 h;
    s32 fade;
    u16 vramY;
    s32 tpage;

    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    ot = camera->ot.slots;
    packet = PRIM_BUFFER_FREE;
    zShift = camera->zShift + 1;
    setModelMatrix(&m.m);

    facing = Fighter_getFacing(this->fighter);
    corners[3].vz = 0;
    corners[2].vz = 0;
    corners[1].vz = 0;
    corners[0].vz = 0;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.u0 = (shape.u2 = 0x20);
    shape.u1 = (shape.u3 = 0x3F);
    shape.v0 = (shape.v1 = 0x20);
    shape.v2 = (shape.v3 = 0x3F);
    h = this->ticks << 5;
    fade = 13 - this->ticks;
    cx = facing * 0x60;
    w = this->ticks << 4;
    corners[0].vx = corners[2].vx = cx - w;
    corners[1].vx = corners[3].vx = w + cx;
    {
        s32 top = -(u16)this->unk2C; /* The match depends on this own block (and the lhu). */
        corners[0].vy = corners[1].vy = top - h;
        corners[2].vy = corners[3].vy = top + h;
    }
    vramY = this->vramY;
    if (fade < 0) {
        fade = 0;
    }
    fade <<= 4;
    shape.colors[0] = shape.colors[1] = shape.colors[2] = shape.colors[3] = (fade << 8) | (fade << 16);
    shape.clut = ((vramY + 0xFE) << 6) | 0x1C;
    tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.tpage = tpage;
    shape.flags = (shape.flags & ~3) | 9;
    packet = buildPolyGT4(&shape, packet, ot, zShift);

    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.u0 = (shape.u2 = 0x20);
    shape.u1 = (shape.u3 = 0x3F);
    shape.v0 = (shape.v1 = 0);
    shape.v2 = (shape.v3 = 0x1F);
    /* The match depends on the colors being set after the v coordinates. */
    shape.colors[0] = shape.colors[1] = shape.colors[2] = shape.colors[3] = 0xA0C080;
    shape.clut = ((vramY + 0xFD) << 6) | 0x1C;
    shape.tpage = tpage;
    h = this->ticks << 3;
    corners[0].vx = corners[2].vx = cx - h;
    corners[1].vx = corners[3].vx = h + cx;
    {
        s32 top = -(u16)this->unk2C;
        corners[0].vy = corners[1].vy = top - h;
        corners[2].vy = corners[3].vy = top + h;
    }
    shape.flags = (shape.flags & ~3) | 9;
    PRIM_BUFFER_FREE = buildPolyGT4(&shape, packet, ot, zShift);
}

/* The special move 2's effect (TerriermonSpecial2Effect_init): a band of 8 quads between the newest and the oldest
 * of four rings left by a growing, rising position, turned by angle. */
typedef struct TerriermonSpecial2Effect {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Fighter *fighter;
    /* 0x01C */ SVECTOR band[8][2]; /* the newest ring's point and the oldest's, per step */
    /* 0x09C */ Vec3 position;      /* vx is the ring's radius, vy its height */
    /* 0x0A8 */ s32 unkA8;
    /* 0x0AC */ VECTOR rings[4];    /* the last four positions, by frames & 3 */
    /* 0x0EC */ MATRIX matrix;      /* the fighter's model matrix when made */
    /* 0x10C */ s32 velocityY;      /* added to position.vy, falls by 4 a tick */
    /* 0x110 */ s32 angle;          /* the band's turn (matrixRotateY) */
    /* 0x114 */ s32 shade;
    /* 0x118 */ s32 frames;         /* deleted at 16 */
    /* 0x11C */ u16 vramY;
} TerriermonSpecial2Effect;

/* Sets one of the effect's rings (the match depends on the stores going through the ring's address). */
static inline void setRing(VECTOR *ring, s32 x, s32 y, s32 z) {
    ring->vx = x;
    ring->vy = y;
    ring->vz = z;
}

/* Sets a point of the band. The match depends on the s16 parameters: the narrowed products shift with srl. */
static inline void setBandPoint(SVECTOR *point, s16 x, s16 y, s16 z) {
    point->vx = x;
    point->vy = y;
    point->vz = z;
}

/* Builds the special move 2's effect for fighter: its model's world matrix, its fields and its rings and band
 * cleared. */
Entity *TerriermonSpecial2Effect_init(Entity *entity, Fighter *fighter) {
    TerriermonSpecial2Effect *this = (TerriermonSpecial2Effect *)entity;
    Model *model;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &TERRIERMON_SPECIAL2_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    model = Fighter_getModel(fighter);
    copyMatrix(&this->matrix, getWorldMatrix(&model->group.object));
    this->velocityY = 0;
    this->angle = 0;
    this->shade = 0xFF;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    this->position.vx = 0;
    this->position.vy = 0;
    this->position.vz = 0;
    for (i = 0; i < 4; i++) {
        setRing(&this->rings[i], 0, 0, 0);
    }
    for (i = 0; i < 8; i++) {
        setBandPoint(&this->band[i][0], 0, 0, 0);
        setBandPoint(&this->band[i][1], 0, 0, 0);
    }
    return entity;
}

/* The special move 2 effect's destructor. */
void TerriermonSpecial2Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &TERRIERMON_SPECIAL2_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2 effect's tick: the ring grows by 0x20 and rises, the newest ring is stored and the band rebuilt
 * between it and the ring of three ticks before, at 8 angles; turns and fades by 0x10, deleted at frame 16. The match
 * depends on the parameter copied into this and on one index for the ring slot and the angle step. */
void TerriermonSpecial2Effect_tick(Entity *entity) {
    TerriermonSpecial2Effect *this = (TerriermonSpecial2Effect *)entity;
    s32 oldest;
    s32 i;
    s32 newRadius, oldRadius;
    s16 newY, oldY;
    s32 sin;
    s32 cos;

    i = this->frames & 3;
    oldest = (i - 3) & 3;
    this->position.vx += 0x20;
    this->position.vy += this->velocityY;
    this->velocityY -= 4;
    setRing(&this->rings[i], this->position.vx, this->position.vy, this->position.vz);
    newRadius = this->rings[i].vx;
    oldRadius = this->rings[oldest].vx;
    newY = this->rings[i].vy;
    oldY = this->rings[oldest].vy;
    for (i = 0; i < 8; i++) {
        sin = COS_SIN_TABLE[(i << 9) & 0xFFF].sin;
        cos = COS_SIN_TABLE[(i << 9) & 0xFFF].cos;
        setBandPoint(&this->band[i][0], (newRadius * sin) >> 12, newY, (newRadius * cos) >> 12);
        setBandPoint(&this->band[i][1], (oldRadius * sin) >> 12, oldY, (oldRadius * cos) >> 12);
    }
    this->angle -= 0x10;
    this->shade -= 0x10;
    this->frames++;
    if (this->frames >= 16) {
        entityDelete(&this->entity);
    }
}

/* Draws the special move 2's effect: 8 quads around the band, each from a step's first point to the next step's two
 * points and the second point of the step after, black at the start and the shade at the end. */
void TerriermonSpecial2Effect_draw(TerriermonSpecial2Effect *this, Camera *camera) {
    MATRIX m;
    PolyGT4Shape shape;
    u_long *ot;
    s32 shift;
    u8 *packet;
    s32 i;
    s32 next;
    s32 after;
    s32 vramY;
    s32 shade;
    s32 half;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    shift = camera->zShift;
    m = *getWorldMatrix(&Fighter_getModel(this->fighter)->group.object);
    matrixRotateY(&m, this->angle);
    setModelMatrix(&m);
    shape.u1 = shape.u3 = 0x1F;
    shape.u0 = shape.u2 = 0;
    shape.v0 = shape.v1 = 0;
    shape.v2 = shape.v3 = 0x3F;
    shape.colors[0] = shape.colors[1] = 0;
    shape.flags = 9;
    shade = this->shade;
    vramY = this->vramY;
    /* The match depends on the color being built in these steps: the chain sets the end colors in the
     * order the game's compiler stores them. */
    half = shade >> 1;
    shape.colors[2] = shape.colors[3] = (shade << 8);
    shape.colors[2] |= half << 16;
    shape.colors[2] = shape.colors[3] = shape.colors[2];
    shape.clut = getClut(0x1C0, vramY + 0xFF);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    for (i = 0; i < 8; i++) {
        next = i + 1;
        after = i + 2;
        if (next >= 8) {
            next -= 8;
        }
        if (after >= 8) {
            after -= 8;
        }
        shape.corners[0] = &this->band[i][0];
        shape.corners[1] = &this->band[next][0];
        shape.corners[2] = &this->band[next][1];
        shape.corners[3] = &this->band[after][1];
        packet = buildPolyGT4(&shape, packet, ot, shift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void TerriermonSpecial1Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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

/* Terriermon's faces (Fighter_setFace): for each, the frame buffer rectangles it copies and where to. */
const RECT D_8006C00C = { 0x150, 0, 16, 64 };
const RECT D_8006C014 = { 0x170, 0xF9, 16, 1 };
const RECT D_8006C01C = { 0x160, 0x40, 16, 64 };
const RECT D_8006C024 = { 0x170, 0xF8, 16, 1 };
const RECT D_8006C02C = { 0x150, 0x40, 16, 64 };
const RECT D_8006C034 = { 0x170, 0xFF, 16, 1 };
const FaceMove D_8006C03C[] = { { &D_8006C00C, &D_8006C01C }, { &D_8006C014, &D_8006C024 } };
const FaceMove D_8006C04C[] = { { &D_8006C00C, &D_8006C02C }, { &D_8006C014, &D_8006C034 } };
const FaceEntry TERRIERMON_FACES[] = { { D_8006C03C, 2 }, { D_8006C04C, 2 } };
const VECTOR D_8006C06C = { 0, -0x40, 0, 0 };
const EntityVtableData TERRIERMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TerriermonSpecial2Effect_tick),
        VTABLE_ENTRY(0, TerriermonSpecial2Effect_draw),
        VTABLE_ENTRY(0, TerriermonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData TERRIERMON_SPECIAL1_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TerriermonSpecial1Effect_tick),
        VTABLE_ENTRY(0, TerriermonSpecial1Effect_draw),
        VTABLE_ENTRY(0, TerriermonSpecial1Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry TERRIERMON_SPECIAL1_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, Projectile_hit),
    VTABLE_ENTRY(-0x18, TerriermonSpecial1Projectile_destroy),
    VTABLE_END,
};

const EntityVtableData TERRIERMON_SPECIAL1_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Projectile_tick),
        VTABLE_ENTRY(0, TerriermonSpecial1Projectile_draw),
        VTABLE_ENTRY(0, TerriermonSpecial1Projectile_destroy),
    },
    VTABLE_END,
};

const VtableEntry TERRIERMON_SPECIAL2_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, TerriermonSpecial2Hitbox_hit),
    VTABLE_ENTRY(-0x18, TerriermonSpecial2Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData TERRIERMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TerriermonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, TerriermonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

const FighterVtableData TERRIERMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Terriermon_destroy),
        },
        VTABLE_ENTRY(0, Fighter_endMove),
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
        VTABLE_ENTRY(0, Terriermon_crouchAttack),
        VTABLE_ENTRY(0, Terriermon_throw),
        VTABLE_ENTRY(0, Terriermon_special1),
        VTABLE_ENTRY(0, Terriermon_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Terriermon_airSpecial1),
        VTABLE_ENTRY(0, Terriermon_airSpecial2),
    },
    VTABLE_END,
};
