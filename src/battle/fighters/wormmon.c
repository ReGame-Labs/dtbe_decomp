/* Wormmon (CHARACTER_WORMMON): the fighter createFighter builds for it, its moves, and the entities they spawn: the
 * guard's effect, the special move 1's hitbox and its hit's effect, and the special move 2's trail. */

#include "common.h"
#include <abs.h>
#include "battle/game_classes.h"
#include "engine/math/vector.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/lights.h"

void Wormmon_spawnSpecial1Hitbox(Fighter *this, s32 arg);
extern const FaceEntry WORMMON_FACES[];
extern const VtableEntry WORMMON_SPECIAL1_HITBOX_HIT_VTABLE[];
extern const EntityVtableData WORMMON_SPECIAL1_HITBOX_VTABLE;
extern const FighterVtableData WORMMON_VTABLE;
struct WormmonSpecial1Hitbox *WormmonSpecial1Hitbox_init(struct WormmonSpecial1Hitbox *this, Fighter *fighter,
                                                         Vec3 *position, Vec3 *velocity, Fight *fight);
struct WormmonGuardEffect *WormmonGuardEffect_init(struct WormmonGuardEffect *this, Fighter *fighter,
                                                   s32 crouching);

/* Builds Wormmon: a Fighter with its own vtable and faces, no guard effect out. */
Wormmon *Wormmon_init(Wormmon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &WORMMON_VTABLE.entries.entity;
    Fighter_setFaceTable(&this->base, WORMMON_FACES);
    this->guardEffectActive = 0;
    return this;
}

/* Wormmon's destructor. */
void Wormmon_destroy(Entity *this, s32 flags) {
    this->vtable = &WORMMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Guard: Fighter's, with the guard effect (0) unless one is out. */
void Wormmon_guard(Wormmon *this, s32 frame) {
    Fighter_guard(&this->base, frame);
    if (this->guardEffectActive == 0) {
        Entity *child = allocEntityMemory(0x4C);

        if (child != NULL) {
            WormmonGuardEffect_init(entityOperatorNewAt(0x4C, child), &this->base, 0);
        }
        Fighter_addEntity(&this->base, child);
        this->guardEffectActive = 1;
    }
}

/* Crouching guard: Fighter's, with the guard effect (1) unless one is out. */
void Wormmon_crouchGuard(Wormmon *this, s32 frame) {
    Fighter_crouchGuard(&this->base, frame);
    if (this->guardEffectActive == 0) {
        Entity *child = allocEntityMemory(0x4C);

        if (child != NULL) {
            WormmonGuardEffect_init(entityOperatorNewAt(0x4C, child), &this->base, 1);
        }
        Fighter_addEntity(&this->base, child);
        this->guardEffectActive = 1;
    }
}

/* Throw: Fighter's; at frame 0 the opponent is held (8) flinching and both fighters stop; at frame 8, on the ground,
 * hits the opponent forward and up with a spark at its position + (0, -0x100, -0x100), else lets go
 * (Fighter_stopActionClip). */
void Wormmon_throw(Fighter *this, s32 frame) {
    Fighter *opponent;
    Vec3 velocity;
    Vec3 position;
    VECTOR direction;
    Entity *child;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    if (frame == 0) {
        Fighter_hold(opponent, 8);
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
    if (frame == 8) {
        if (Fighter_isOnGround(this)) {
            velocity.vx = (s16)Fighter_getFacing(this) * 9100;
            velocity.vy = -0x38E0;
            velocity.vz = 0;
            Fighter_takeHit(opponent, 0x5B8C1A00, &velocity, 2);
            direction.vx = 0;
            direction.vy = 0;
            direction.vz = 0;
            direction.pad = 0;
            Fighter_getPosition(opponent, &position);
            position.vy -= 0x100;
            position.vz -= 0x100;
            child = allocEntityMemory(0x48);
            if (child != NULL) {
                HitSpark_init(entityOperatorNewAt(0x48, child), &position, &direction, 0x60, 0x808080);
            }
            Fighter_addEntity(this, child);
        } else {
            Fighter_stopActionClip(this);
        }
    }
}

/* Special move 1: its clip and the voice at frame 0, the hitbox (spawnSpecial1Hitbox(0)) at frame 13. */
void Wormmon_special1(Fighter *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL1, 0, 0, -1);
        Fighter_playVoice(this, 0x105);
        break;
    case 13:
        Wormmon_spawnSpecial1Hitbox(this, 0);
        break;
    }
}

/* Wormmon's faces (Fighter_setFace): for each, the frame buffer rectangles it copies and where to. */
const RECT D_8006C4AC = { 0x150, 0, 16, 53 };
const RECT D_8006C4B4 = { 0x170, 0xF4, 16, 1 };
const RECT D_8006C4BC = { 0x150, 0x9C, 16, 53 };
const RECT D_8006C4C4 = { 0x160, 0xFF, 16, 1 };
const RECT D_8006C4CC = { 0x140, 0x9C, 16, 53 };
const RECT D_8006C4D4 = { 0x160, 0xFE, 16, 1 };
const FaceMove D_8006C4DC[] = { { &D_8006C4AC, &D_8006C4BC }, { &D_8006C4B4, &D_8006C4C4 } };
const FaceMove D_8006C4EC[] = { { &D_8006C4AC, &D_8006C4CC }, { &D_8006C4B4, &D_8006C4D4 } };
const FaceEntry WORMMON_FACES[] = { { D_8006C4DC, 2 }, { D_8006C4EC, 2 } };

void Wormmon_spawnSpecial2Trail(Fighter *this);

/* Special move 2: frame 0 its clip, attack parts 0x202 with hit 0x7AC1400 and a forward knockback of 0x4718 times the
 * opponent's mass (16.16), and the voice; frame 6 the trail; frame 7 a push up of 0x31C4 times the mass; frame 10 the
 * same parts with 0x87AC1400 and 0x2AA8; frame 29 clears the attack parts; frames 8 to 28 an acceleration forward; a
 * fall is braked whole. The match depends on a block-scoped speed in each case: one s64 for both cases is set in two
 * blocks, becomes a global pseudo and moves the product out of $s0/$s1. */
void Wormmon_special2(Fighter *this, s32 frame) {
    Fighter *opponent;

    Fighter_lockSteering(this);
    opponent = Fighter_getOpponent(this);
    switch (frame) {
    case 0: {
        s64 speed;

        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL2, 0, 0, -1);
        Fighter_setAttackParts(this, 0x202);
        this->hitDamage = 0x7AC1400;
        this->hitKind = 1;
        speed = ((s64)opponent->mass * 0x4718) >> 16;
        this->hitKnockback.vx = (s32)speed * Fighter_getFacing(this);
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        Fighter_playVoice(this, 0x106);
        break;
    }
    case 6:
        Wormmon_spawnSpecial2Trail(this);
        break;
    case 7:
        this->force.vy -= ((s64)this->mass * 0x31C4) >> 16;
        break;
    case 10: {
        s64 speed;

        Fighter_setAttackParts(this, 0x202);
        this->hitDamage = 0x87AC1400;
        this->hitKind = 1;
        speed = ((s64)opponent->mass * 0x2AA8) >> 16;
        this->hitKnockback.vx = (s32)speed * Fighter_getFacing(this);
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        break;
    }
    case 29:
        this->attackParts = 0;
        break;
    }
    if (frame >= 8 && frame <= 28) {
        Fighter_accelerateTo(this, Fighter_getFacing(this) * 10920);
    }
    if (this->velocity.vy > 0) {
        this->force.vy -= this->velocity.vy;
    }
}

/* Up attack in the air: Fighter's; frame 0 its clip and the vertical velocity stopped; frame 5 a push up of 0x4718
 * times the mass (16.16); a fall's velocity is braked whole. */
void Wormmon_airUpAttack(Fighter *this, s32 frame) {
    Fighter_airUpAttack(this, frame);
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_UP_ATTACK, 2, 0, -1);
        this->velocity.vy = 0;
        break;
    case 5:
        this->force.vy -= ((s64)this->mass * 0x4718) >> 16;
        break;
    }
    if (this->velocity.vy > 0) {
        this->force.vy -= this->velocity.vy;
    }
}

/* Up attack: Fighter's; frame 4 the horizontal velocity stopped and a push forward of 0x38E0 times the mass (16.16);
 * from frame 5 the force brakes a quarter of the horizontal velocity. */
void Wormmon_upAttack(Fighter *this, s32 frame) {
    Fighter_upAttack(this, frame);
    if (frame == 4) {
        s32 push;

        this->velocity.vx = 0;
        push = ((s64)this->mass * 0x38E0) >> 16;
        this->force.vx += push * Fighter_getFacing(this);
    }
    if (frame >= 5) {
        this->force.vx += -this->velocity.vx >> 2;
    }
}

/* Special move 1 in the air: at frame 0 its clip, a stop and the voice; at frame 5 a push back; the hitbox at frame
 * 11; from frame 6 a rise is braked and the horizontal velocity loses 1/128 a frame. */
void Wormmon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL1, 0, 0, -1);
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        Fighter_playVoice(this, 0x105);
        break;
    case 5: {
        s32 push = ((s64)this->mass * 0x1C70) >> 16;

        this->force.vx += push * -Fighter_getFacing(this);
        break;
    }
    case 11:
        Wormmon_spawnSpecial1Hitbox(this, 1);
        break;
    }
    if (frame >= 6) {
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
        this->force.vx -= this->velocity.vx >> 7;
    }
}

/* Special move 2 in the air: as Wormmon_special2, with its own clip (the vertical velocity stopped first) and
 * 0x47AC1400 at frame 10. The match depends on the same block-scoped speeds. */
void Wormmon_airSpecial2(Fighter *this, s32 frame) {
    Fighter *opponent;

    Fighter_lockSteering(this);
    opponent = Fighter_getOpponent(this);
    switch (frame) {
    case 0: {
        s64 speed;

        this->velocity.vy = 0;
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL2, 0, 0, -1);
        Fighter_setAttackParts(this, 0x202);
        this->hitDamage = 0x7AC1400;
        this->hitKind = 1;
        speed = ((s64)opponent->mass * 0x4718) >> 16;
        this->hitKnockback.vx = (s32)speed * Fighter_getFacing(this);
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        Fighter_playVoice(this, 0x106);
        break;
    }
    case 6:
        Wormmon_spawnSpecial2Trail(this);
        break;
    case 7:
        this->force.vy -= ((s64)this->mass * 0x31C4) >> 16;
        break;
    case 10: {
        s64 speed;

        Fighter_setAttackParts(this, 0x202);
        this->hitDamage = 0x47AC1400;
        this->hitKind = 1;
        speed = ((s64)opponent->mass * 0x2AA8) >> 16;
        this->hitKnockback.vx = (s32)speed * Fighter_getFacing(this);
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        break;
    }
    case 29:
        this->attackParts = 0;
        break;
    }
    if (frame >= 8 && frame <= 28) {
        Fighter_accelerateTo(this, Fighter_getFacing(this) * 10920);
    }
    if (this->velocity.vy > 0) {
        this->force.vy -= this->velocity.vy;
    }
}

/* Wormmon_spawnSpecial2Trail's local table of three entries, copied whole from its constant. */
typedef struct WormmonTrailPoints {
    TrailPoint entries[3];
} WormmonTrailPoints;

/* the special move 2's trail: from point 18 0xA0 down, point 0 0x28 down, and point 3 */
const WormmonTrailPoints WORMMON_SPECIAL2_TRAIL_POINTS = { {
    { 0x12, { 0, -0xA0, 0, 0 }, { 0x80, 0x40, 0xFF, 0 } },
    { 0, { 0, -0x28, 0, 0 }, { 0xFF, 0x80, 0xFF, 0 } },
    { 3, { 0, 0, 0, 0 }, { 0x08, 0x08, 0x20, 0 } },
} };

/* Spawns the special move 2's trail (a copy of WORMMON_SPECIAL2_TRAIL_POINTS, 3, 8, 23) and plays sound 0x102. */
void Wormmon_spawnSpecial2Trail(Fighter *this) {
    WormmonTrailPoints table;
    Entity *child;

    table = WORMMON_SPECIAL2_TRAIL_POINTS;
    child = allocEntityMemory(0x690);
    if (child != NULL) {
        Trail_init(entityOperatorNewAt(0x690, child), this, table.entries, 3, 8, 23);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0x102);
}

/* Spawns the special move 1's hitbox 0x60 above the fighter (0x70 with arg), flying 48 a frame forward. */
void Wormmon_spawnSpecial1Hitbox(Fighter *this, s32 arg) {
    Fight *fight = Fighter_getScene(this);
    Vec3 position;
    Vec3 velocity;
    Entity *child;

    Fighter_getPosition(this, &position);
    if (arg == 0) {
        position.vy -= 0x60;
    } else {
        position.vy -= 0x70;
    }
    velocity.vx = Fighter_getFacing(this) * 48;
    velocity.vy = 0;
    velocity.vz = 0;
    child = allocEntityMemory(0x184);
    if (child != NULL) {
        WormmonSpecial1Hitbox_init(entityOperatorNewAt(0x184, child), this, &position, &velocity, fight);
    }
    Fighter_addEntity(this, child);
}

/* The special move 1's hitbox (Wormmon_spawnSpecial1Hitbox). */
typedef struct WormmonSpecial1Hitbox {
    /* 0x000 */ UnkPartsEntity38 parts;
    /* 0x080 */ Fighter *fighter;
    /* 0x084 */ Fight *fight;
    /* 0x088 */ s16 direction;   /* 1, or -1 when it flies right */
    /* 0x08A */ u16 age;         /* ticks so far */
    /* 0x08C */ u16 vramY;       /* Fighter_getVramY of the character */
    /* 0x08E */ u16 count;       /* trail pieces in use: one more every other tick, up to 7 */
    /* 0x090 */ SVECTOR corners[4]; /* a square of side 0x200 around the origin */
    /* 0x0B0 */ s32 speed;       /* the velocity's length */
    /* 0x0B4 */ Vec3 velocity;
    /* 0x0C0 */ s32 velocityPad;
    /* 0x0C4 */ VECTOR trail[7]; /* the pieces' positions: all from the position it was made at, each moves on by
                                  * velocity */
    /* 0x134 */ u8 shade[7];     /* brightness: 0x80 less 0x12 a piece, halved a tick once the piece has gone its
                                  * distance */
    /* 0x13B */ u8 shadePad;
    /* 0x13C */ u16 state[7];    /* 0 flying, 1 fading, 2 gone */
    /* 0x14A */ u16 statePad;
    /* 0x14C */ s32 distance[7]; /* gone so far: the speed a tick, to 0x300 */
    /* 0x168 */ s32 growth[7];   /* 0x100 a tick; a thirty-second of the first is the sphere's radius */
} WormmonSpecial1Hitbox;

/* Builds the special move 1's hitbox for fighter, from position at velocity: a sphere of radius 0, the knockback along
 * the character's facing, in the fight's list for its side; seven trail pieces start at the position, each darker by
 * 0x12 than the one before, and sound 0x101. */
WormmonSpecial1Hitbox *WormmonSpecial1Hitbox_init(WormmonSpecial1Hitbox *this, Fighter *fighter, Vec3 *position,
                                                  Vec3 *velocity, Fight *fight) {
    VECTOR knockback;
    s32 i;
    ListNode *node;
    s32 vx, vy, vz;
    s32 x, y, z;
    Vec3 *dst;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->parts.base, fighter, 0x7A80F00, velocity, 2);
    this->parts.base.vtable = WORMMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &WORMMON_SPECIAL1_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, position, 0, &this->parts.base);
    this->speed = vecGetLength((VECTOR *)velocity);
    this->count = 0;
    this->age = 0;
    vx = velocity->vx;
    vy = velocity->vy;
    vz = velocity->vz;
    this->velocity.vx = vx;
    this->velocity.vy = vy;
    this->velocity.vz = vz;
    this->vramY = Fighter_getVramY(fighter);
    this->fighter = fighter;
    this->fight = fight;
    if (velocity->vx > 0) {
        this->direction = -1;
    } else {
        this->direction = 1;
    }
    knockback.vx = Fighter_getFacing(this->fighter);
    knockback.vy = 0;
    knockback.vz = 0;
    Hit_setKnockback(&this->parts.base, &knockback);
    node = &this->parts.part.link;
    this->corners[0].vy = this->corners[1].vy = -0x100;
    this->corners[2].vy = this->corners[3].vy = 0x100;
    this->corners[0].vx = this->corners[2].vx = -0x100;
    this->corners[1].vx = this->corners[3].vx = 0x100;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = 0;
    this->parts.part.entity = &this->parts.entity;
    if (Fighter_getSide(this->fighter) == 0) {
        Fight_addSide0Shape(fight, node);
    } else {
        Fight_addSide1Shape(fight, node);
    }
    for (i = 0; i < 7; i++) {
        x = position->vx;
        y = position->vy;
        z = position->vz;
        dst = (Vec3 *)&this->trail[i];
        dst->vx = x;
        dst->vy = y;
        dst->vz = z;
        this->distance[i] = 0;
        this->growth[i] = 0;
        this->shade[i] = -0x80 - i * 0x12;
        this->state[i] = 0;
    }
    Fighter_playSound(this->fighter, 0x101);
    return this;
}

/* The special move 1 hitbox's destructor. */
void WormmonSpecial1Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = WORMMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &WORMMON_SPECIAL1_HITBOX_VTABLE.entries;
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

/* The special move 1 hitbox's frame: every other one it takes another trail piece into use (up to 7); a piece in state
 * 0 flies on by the velocity, growing, for as far as 0x300, then fades (state 1) to nothing (state 2). Once the first
 * piece has left state 0 the sphere is disabled; its position and radius follow the first piece. The hitbox deletes
 * itself when every piece is gone. */
void WormmonSpecial1Hitbox_tick(WormmonSpecial1Hitbox *this) {
    s32 alive = 0;
    s32 i;
    s32 x, y, z;
    VECTOR *trail;

    if ((this->age ^ 1) & 1) {
        this->count++;
        if (this->count >= 8) {
            this->count = 7;
        }
    }
    for (i = 0; i < this->count; i++) {
        switch (this->state[i]) {
        case 0:
            trail = &this->trail[i];
            x = trail->vx;
            y = trail->vy;
            z = trail->vz;
            x += this->velocity.vx;
            y += this->velocity.vy;
            z += this->velocity.vz;
            trail->vx = x;
            trail->vy = y;
            trail->vz = z;
            this->distance[i] += ABS(this->speed);
            this->growth[i] += 0x100;
            alive = 1;
            if (this->distance[i] <= 0x300) {
                break;
            }
            this->state[i]++;
        case 1:
            this->shade[i] -= this->shade[i] >> 1;
            alive = 1;
            if (this->shade[i] < 3) {
                this->shade[i] = 0;
                this->state[i]++;
            }
            break;
        case 2:
            break;
        }
    }
    if (this->state[0] != 0) {
        this->parts.part.flags.bits.disabled = 1;
    }
    if (!alive) {
        entityDelete(&this->parts.entity);
    } else {
        this->parts.part.position.vx = this->trail[0].vx;
        this->parts.part.position.vy = this->trail[0].vy;
        this->parts.part.position.vz = this->trail[0].vz;
        this->parts.part.radius = this->growth[0] >> 5;
        this->age++;
    }
}

struct WormmonSpecial1HitEffect *WormmonSpecial1HitEffect_init(struct WormmonSpecial1HitEffect *this,
                                                               Fighter *fighter, BattleSide *owner);

/* On a hit: Hit_apply with sum; the fighter it hit, unless it guards, is held (Fighter_hold(25)) and gets
 * WormmonSpecial1HitEffect_init's entity for its side; a guarding one gets a hit spark. Then the hitbox deletes itself.
 */
void WormmonSpecial1Hitbox_hit(WormmonSpecial1Hitbox *this, CollisionSphere *sum) {
    Fighter *target;
    Vec3 position;
    BattleSide *side;
    Entity *child;

    Hit_apply(&this->parts.base, sum);
    target = (Fighter *)getHitFighter(sum);
    if (target != NULL) {
        /* the position is never read */
        Fighter_getPosition(target, &position);
        if (!Fighter_isGuarding(target)) {
            Fighter_hold(target, 25);
            side = Fighter_getBattleSide(target);
            child = allocEntityMemory(0x4AC);
            if (child != NULL) {
                WormmonSpecial1HitEffect_init(entityOperatorNewAt(0x4AC, child), this->fighter, side);
            }
            entityAddSibling(&this->parts.entity, child);
        } else {
            entityAddSibling(&this->parts.entity, createHitSpark(&target->entity, &this->velocity, 0x60));
        }
    }
    entityDelete(&this->parts.entity);
}

void WormmonSpecial1Hitbox_draw(WormmonSpecial1Hitbox *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    VECTOR *trail;
    s32 i;
    s32 a, b;
    u16 vramY;

    shape.flags = 0;
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    if (this->direction > 0) {
        UV_BYTES(shape.uv0)[0] = 0x7F;
        UV_BYTES(shape.uv1)[0] = 0x40;
        UV_BYTES(shape.uv2)[0] = 0x7F;
        UV_BYTES(shape.uv3)[0] = 0x40;
    } else {
        UV_BYTES(shape.uv0)[0] = 0x40;
        UV_BYTES(shape.uv1)[0] = 0x7F;
        UV_BYTES(shape.uv2)[0] = 0x40;
        UV_BYTES(shape.uv3)[0] = 0x7F;
    }
    UV_BYTES(shape.uv0)[1] = 0;
    UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = 0x3F;
    UV_BYTES(shape.uv3)[1] = 0x3F;
    vramY = this->vramY;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.clut = ((vramY + 0x7E) << 6) | 0x1C;
    shape.flags = (shape.flags & ~3) | 9;
    for (i = 0; i < this->count; i++) {
        s32 g = (u16)this->growth[i];
        u16 sz = 0x1000;
        VECTOR *p = &this->trail[i];
        s32 x = p->vx;
        s32 y = p->vy;
        s32 z = p->vz;
        s32 c;
        m.words[1] = 0;
        m.words[3] = 0;
        m.words[4] = sz;
        m.words[0] = g;
        m.words[2] = g;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
        setModelMatrix(&m.m);
        c = this->shade[i] >> 1;
        shape.color = c | (c << 8) | (c << 16);
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* The special move 1's hit effect: a TransformSphere five sixths as wide. */
typedef struct WormmonSpecial1HitEffect {
    /* 0x000 */ TransformSphere base;
    /* 0x4A8 */ s16 vramY; /* Fighter_getVramY of the character */
} WormmonSpecial1HitEffect;
extern const EntityVtableData WORMMON_SPECIAL1_HIT_EFFECT_VTABLE;

/* Constructs the special move 1's hit effect for fighter and owner: TransformSphere_init's entity, its width cut to
 * 5/6. */
WormmonSpecial1HitEffect *WormmonSpecial1HitEffect_init(WormmonSpecial1HitEffect *this, Fighter *fighter,
                                                        BattleSide *owner) {
    TransformSphere_init(&this->base, owner);
    this->base.entity.vtable = &WORMMON_SPECIAL1_HIT_EFFECT_VTABLE.entries;
    this->vramY = Fighter_getVramY(fighter);
    this->base.width = this->base.width * 5 / 6;
    return this;
}

/* The special move 1's hit effect's tick: follows the top of the side's current fighter (Fighter_getTopPosition); phase
 * 0 widens it by 8 until age 5, phase 1 waits until age 9, phase 2 takes 8 off the grey a tick and deletes the entity
 * at 0. Each tick draws 10 more faces. */
void WormmonSpecial1HitEffect_tick(WormmonSpecial1HitEffect *this) {
    Fighter_getTopPosition(this->base.owner->current, &this->base.position);
    switch (this->base.phase) {
    case 0:
        this->base.width += 8;
        if (this->base.age >= 5) {
            this->base.phase = 1;
        }
        break;
    case 1:
        if (this->base.age >= 9) {
            this->base.phase = 2;
        }
        break;
    case 2:
        this->base.grey -= 8;
        if (this->base.grey <= 0) {
            entityDelete(&this->base.entity);
            return;
        }
        break;
    }
    this->base.faceCount += 10;
    this->base.age++;
}

static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 1's hit effect as TransformSphere_draw does, but an eighth wider than tall, turned twice as
 * fast and with one 16 x 16 picture at (0x40, 0x50) of the character's texture page (vramY), in its grey. */
void WormmonSpecial1HitEffect_draw(WormmonSpecial1HitEffect *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    MATRIX *mat = &m.m;
    u8 *packet = PRIM_BUFFER_FREE;
    s32 sy, sxz;
    void *ot;
    s32 zShift;
    u8 (*face)[4];
    u8 (*end)[4];
    s32 count;
    s32 c;
    u16 vramY;

    sy = this->base.width;
    setTranslation(m.m.t, &this->base.position);
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    sxz = sy + (sy >> 3);
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixRotateY(mat, this->base.age << 6);
    matrixScale(mat, sxz, sy, sxz);
    setModelMatrix(mat);
    face = this->base.faces;
    count = this->base.faceCount;
    UV_BYTES(shape.uv2)[0] = 0x40;
    UV_BYTES(shape.uv0)[0] = 0x40;
    UV_BYTES(shape.uv3)[0] = 0x4F;
    UV_BYTES(shape.uv1)[0] = 0x4F;
    UV_BYTES(shape.uv1)[1] = 0x50;
    UV_BYTES(shape.uv0)[1] = 0x50;
    UV_BYTES(shape.uv3)[1] = 0x5F;
    UV_BYTES(shape.uv2)[1] = 0x5F;
    c = this->base.grey;
    shape.flags = 9;
    vramY = this->vramY;
    shape.color = (c | (c << 8)) | (c << 16);
    shape.clut = ((vramY + 0xF6) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    if (count >= 85) {
        count = 84;
    }
    end = face + count;
    do {
        shape.corners[0] = &this->base.vertices[0][(*face)[0]];
        shape.corners[1] = &this->base.vertices[0][(*face)[1]];
        shape.corners[2] = &this->base.vertices[0][(*face)[2]];
        shape.corners[3] = &this->base.vertices[0][(*face)[3]];
        packet = buildPolyFT4(&shape, packet, ot, zShift);
        face++;
    } while (face < end);
    PRIM_BUFFER_FREE = packet;
}

/* The guard's effect, one at a time for a Wormmon (guardEffectActive). */
typedef struct WormmonGuardEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Wormmon *fighter;
    /* 0x1C */ u32 handle; /* the character's (entityGetHandle) */
    /* 0x20 */ s16 unk20;
    /* 0x22 */ s16 facing; /* Fighter_getFacing */
    /* 0x24 */ u16 vramY;  /* Fighter_getVramY */
    /* 0x26 */ u16 unk26;
    /* 0x28 */ VECTOR fighterPosition; /* the fighter's when made (Fighter_getPosition) */
    /* 0x38 */ VECTOR position; /* where the draw puts the rectangle */
    /* 0x48 */ s32 scale;       /* of the rectangle, in 4096ths; 0 draws nothing */
} WormmonGuardEffect;

extern const EntityVtableData WORMMON_GUARD_EFFECT_VTABLE;

/* Builds the guard effect for fighter: it keeps its handle and facing, and sits 200 in front of it and 0x84 up when
 * standing (crouching 0), 0xE8 in front and 0x60 up when crouching (1), 0x80 toward the camera. */
WormmonGuardEffect *WormmonGuardEffect_init(WormmonGuardEffect *this, Fighter *fighter, s32 crouching) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &WORMMON_GUARD_EFFECT_VTABLE.entries;
    this->handle = entityGetHandle(&fighter->entity);
    this->facing = Fighter_getFacing(fighter);
    {
        VECTOR offsets[2] = { { this->facing * 200, -0x84 }, { this->facing * 0xE8, -0x60 } };

        Fighter_getPosition(fighter, (Vec3 *)&this->fighterPosition);
        this->position.vz = -0x80;
        /* The match depends on the offset being the first operand */
        this->position.vx = offsets[crouching].vx + this->fighterPosition.vx;
        this->position.vy = offsets[crouching].vy + this->fighterPosition.vy;
    }
    this->vramY = Fighter_getVramY(fighter);
    this->fighter = (Wormmon *)fighter;
    this->unk26 = 0;
    this->scale = 0;
    this->unk20 = 0;
    return this;
}

/* The guard effect's destructor: clears the character's guardEffectActive, so that it can make another. */
void WormmonGuardEffect_destroy(WormmonGuardEffect *this, s32 flags) {
    this->entity.vtable = &WORMMON_GUARD_EFFECT_VTABLE.entries;
    this->fighter->guardEffectActive = 0;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The guard effect's frame: grows (scale up by 0x200 a tick more each, to 0xFFF) while the character guards (body state
 * 9 or 0xA) unless the opponent is throwing; otherwise shrinks by 0x400 to 0. Its position eases halfway a tick to
 * the character's, offset forward and up (the crouching guard's differs); it deletes itself with the character's
 * entity (getEntityByHandle). */
void WormmonGuardEffect_tick(WormmonGuardEffect *this) {
    Fighter *opponent;
    s32 crouching;
    s32 body;
    s32 attack;

    opponent = Fighter_getOpponent(&this->fighter->base);
    this->facing = Fighter_getFacing(&this->fighter->base);
    {
        VECTOR offsets[2] = { { this->facing * 200, -0x84 }, { this->facing * 0xE8, -0x60 } };

        body = Fighter_getBodyState(&this->fighter->base)->state;
        attack = Fighter_getAttackState(opponent)->state;
        if (body != FIGHTER_STATE_GUARD && body != FIGHTER_STATE_CROUCH_GUARD) {
            this->unk20 = 1;
        } else {
            this->unk20 = 0;
        }
        if (attack == FIGHTER_STATE_THROW) {
            this->unk20 = 1;
        }
        crouching = body == FIGHTER_STATE_CROUCH_GUARD;
        if (this->unk20 == 0) {
            this->scale += this->unk26 << 9;
            if (this->scale >= 0x1000) {
                this->scale = 0xFFF;
            }
            this->unk26++;
        } else {
            this->scale -= 0x400;
            if (this->scale < 0) {
                this->scale = 0;
                this->unk26 = 0;
            }
        }
        Fighter_getPosition(&this->fighter->base, (Vec3 *)&this->fighterPosition);
        this->position.vz = -0x80;
        this->position.vx += (offsets[crouching].vx + this->fighterPosition.vx - this->position.vx) >> 1;
        this->position.vy += (offsets[crouching].vy + this->fighterPosition.vy - this->position.vy) >> 1;
    }
    if (getEntityByHandle(this->handle) == NULL) {
        entityDelete(&this->entity);
    }
}

/* the guard effect's rectangle facing right: 400 behind the position, 150 up and down */
const SVECTOR WORMMON_GUARD_EFFECT_CORNERS_RIGHT[4] = {
    { -0x190, -0x96, 0, 0 },
    { 0, -0x96, 0, 0 },
    { -0x190, 0x96, 0, 0 },
    { 0, 0x96, 0, 0 },
};
/* the same facing left */
const SVECTOR WORMMON_GUARD_EFFECT_CORNERS_LEFT[4] = {
    { 0x190, -0x96, 0, 0 },
    { 0, -0x96, 0, 0 },
    { 0x190, 0x96, 0, 0 },
    { 0, 0x96, 0, 0 },
};

/* Draws the guard's effect when scale is non-zero: the 64 by 48 picture at (0, 0) of the texture page at
 * (0x1C0, vramY) with CLUT (0x1C0, vramY + 0x7F), shaded 0x606060 and semi-transparent, on the rectangle extending
 * 400 behind the position (WORMMON_GUARD_EFFECT_CORNERS_RIGHT facing right, WORMMON_GUARD_EFFECT_CORNERS_LEFT facing
 * left) and 150 up and down, scaled by scale. */
void WormmonGuardEffect_draw(WormmonGuardEffect *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    u16 vramY;
    s32 scale;

    if (this->scale != 0) {
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        scale = this->scale & 0xFFFF;
        m.words[0] = scale;
        m.words[1] = 0;
        m.words[2] = scale;
        m.words[3] = 0;
        m.words[4] = scale;
        setTranslation(m.m.t, (Vec3 *)&this->position);
        setModelMatrix(&m.m);
        shape.flags = 0;
        if (this->facing > 0) {
            shape.corners[0] = WORMMON_GUARD_EFFECT_CORNERS_RIGHT;
            shape.corners[1] = &WORMMON_GUARD_EFFECT_CORNERS_RIGHT[1];
            shape.corners[2] = &WORMMON_GUARD_EFFECT_CORNERS_RIGHT[2];
            shape.corners[3] = &WORMMON_GUARD_EFFECT_CORNERS_RIGHT[3];
        } else {
            shape.corners[0] = WORMMON_GUARD_EFFECT_CORNERS_LEFT;
            shape.corners[1] = &WORMMON_GUARD_EFFECT_CORNERS_LEFT[1];
            shape.corners[2] = &WORMMON_GUARD_EFFECT_CORNERS_LEFT[2];
            shape.corners[3] = &WORMMON_GUARD_EFFECT_CORNERS_LEFT[3];
        }
        shape.color = 0x606060;
        UV_BYTES(shape.uv0)[0] = 0;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[0] = 0x3F;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv2)[1] = 0x2F;
        UV_BYTES(shape.uv3)[0] = 0x3F;
        UV_BYTES(shape.uv3)[1] = 0x2F;
        vramY = this->vramY;
        shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
        shape.clut = ((vramY + 0x7F) << 6) | 0x1C;
        shape.flags = (shape.flags & ~3) | 9;
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* The special move 1's hit effect's destructor. */
void WormmonSpecial1HitEffect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData WORMMON_GUARD_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, WormmonGuardEffect_tick),
        VTABLE_ENTRY(0, WormmonGuardEffect_draw),
        VTABLE_ENTRY(0, WormmonGuardEffect_destroy),
    },
    VTABLE_END,
};

const VtableEntry WORMMON_SPECIAL1_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, WormmonSpecial1Hitbox_hit),
    VTABLE_ENTRY(-0x18, WormmonSpecial1Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData WORMMON_SPECIAL1_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, WormmonSpecial1Hitbox_tick),
        VTABLE_ENTRY(0, WormmonSpecial1Hitbox_draw),
        VTABLE_ENTRY(0, WormmonSpecial1Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData WORMMON_SPECIAL1_HIT_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, WormmonSpecial1HitEffect_tick),
        VTABLE_ENTRY(0, WormmonSpecial1HitEffect_draw),
        VTABLE_ENTRY(0, WormmonSpecial1HitEffect_destroy),
    },
    VTABLE_END,
};

const FighterVtableData WORMMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Wormmon_destroy),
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
        VTABLE_ENTRY(0, Wormmon_guard),
        VTABLE_ENTRY(0, Wormmon_crouchGuard),
        VTABLE_ENTRY(0, Fighter_dizzy),
        VTABLE_ENTRY(0, Fighter_flinch),
        VTABLE_ENTRY(0, Fighter_airFlinch),
        VTABLE_ENTRY(0, Fighter_attack1),
        VTABLE_ENTRY(0, Fighter_attack2),
        VTABLE_ENTRY(0, Fighter_attack3),
        VTABLE_ENTRY(0, Wormmon_upAttack),
        VTABLE_ENTRY(0, Fighter_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Wormmon_throw),
        VTABLE_ENTRY(0, Wormmon_special1),
        VTABLE_ENTRY(0, Wormmon_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Wormmon_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Wormmon_airSpecial1),
        VTABLE_ENTRY(0, Wormmon_airSpecial2),
    },
    VTABLE_END,
};
