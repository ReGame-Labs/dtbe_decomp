/* MetalGarurumon (CHARACTER_METALGARURUMON): the fighter createFighter builds for it, its moves (a throw that carries
 * the opponent), and the entities they spawn: the air attacks' trails, the special move 1's effects, the special
 * move 2's projectile, and the special move 3's hitbox, projectiles and effects. */

#include "common.h"
#include <abs.h>
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/scene_graph.h"
#include "engine/math/block_copy.h"
#include "engine/math/grid_vertex.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/sound/sound_control.h"
#include "gte.h"

void MetalGarurumon_spawnAirAttackTrails(Fighter *this);

/* the parts of the draw that MetalGarurumonSpecial1Effect_draw calls in a row */
void MetalGarurumonSpecial1Effect_drawLayer1(Entity *this, s32 arg);
void MetalGarurumonSpecial1Effect_drawLayer2(Entity *this, s32 arg);
void MetalGarurumonSpecial1Effect_drawLayer3(Entity *this, s32 arg);
struct MetalGarurumonSpecial1Effect *MetalGarurumonSpecial1Effect_init(struct MetalGarurumonSpecial1Effect *this,
                                                                       Fighter *fighter, s32 vramY);
extern const EntityVtableData METALGARURUMON_SPECIAL3_EFFECT_VTABLE;
extern const VtableEntry METALGARURUMON_SPECIAL3_HITBOX_HIT_VTABLE[];
extern const EntityVtableData METALGARURUMON_SPECIAL3_HITBOX_VTABLE;
extern const FighterVtableData METALGARURUMON_VTABLE;

/* MetalGarurumon's class (CHARACTER_METALGARURUMON). */
typedef struct MetalGarurumon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 detached;
    /* 0x4A8 */ Fighter *heldOpponent;
    /* 0x4AC */ MatrixWords heldMatrix; /* the opponent's attach matrix (attachOpponent saves it here); the throw
                                         * sets the identity */
    /* 0x4CC */ u32 soundHandle; /* the special move 1's sound (stopSound) */
} MetalGarurumon;

/* constructs the special move 1's start effect for a character */
Entity *MetalGarurumonSpecial1StartEffect_init(void *this, Fighter *fighter, s32 arg2, s32 arg3);

/* transformGetWorld inlined: the parent's world times the local one, or the local one at the root. The match
 * depends on the parent being read through object and the rest through transform. */
static inline MATRIX *sceneObjectGetWorld(SceneObject *object) {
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


extern const EntityVtableData METALGARURUMON_SPECIAL1_START_EFFECT_VTABLE;

/* The special move 1's start effect (constructor MetalGarurumonSpecial1StartEffect_init, size 0x50). */
typedef struct MetalGarurumonSpecial1StartEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ MATRIX matrix; /* node 5's world matrix moved by D_80069D2C, tilted by -0x100 */
    /* 0x3C */ s32 length;    /* rises by 0x80 a tick */
    /* 0x40 */ s32 width;     /* rises by 0x10 a tick */
    /* 0x44 */ s32 brightness; /* falls by 16 a tick: the effect deletes itself at 0 */
    /* 0x48 */ s32 tilt;      /* falls by 0x40 a tick */
    /* 0x4C */ s32 roll;      /* rises by 0x80 a tick */
} MetalGarurumonSpecial1StartEffect;

/* The special move 3's effect, which MetalGarurumon_special3 makes for the fighter at frame 0. */
typedef struct MetalGarurumonSpecial3Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ s32 brightness; /* rises with ticks, falls by 16 at the end */
    /* 0x20 */ s32 ticks;
} MetalGarurumonSpecial3Effect;

/* Builds MetalGarurumon: a Fighter with its own vtable. */
MetalGarurumon *MetalGarurumon_init(MetalGarurumon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &METALGARURUMON_VTABLE.entries.entity;
    this->heldOpponent = 0;
    this->soundHandle = 0;
    return this;
}

/* Ends a move: stops the special move 1's sound. */
void MetalGarurumon_endMove(MetalGarurumon *this) {
    stopSound(this->soundHandle);
    this->soundHandle = 0;
}

/* Attack 2: locks the steering; the clip at frame 0, then the attack (Fighter_getParams's entry 1) from frame 5 on
 * (Fighter_runAttack). */
void MetalGarurumon_attack2(Fighter *this, s32 frame) {
    const Attack *record;

    Fighter_lockSteering(this);
    record = &Fighter_getParams(this)->attacks[1];
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_ATTACK2, 0, 0, -1);
        break;
    case 5:
        Fighter_runAttack(this, 0, record, 1);
        break;
    }
    if (frame > 5) {
        Fighter_runAttack(this, frame, record, 1);
    }
}

/* Dash attack: locks the steering; the clip at frame 0, then the attack (Fighter_getParams's entry 3) from frame 6 on
 * (Fighter_runAttack). */
void MetalGarurumon_dashAttack(Fighter *this, s32 frame) {
    const Attack *record;

    Fighter_lockSteering(this);
    record = &Fighter_getParams(this)->attacks[3];
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_DASH_ATTACK, 2, 0, -1);
        break;
    case 6:
        Fighter_runAttack(this, 0, record, 2);
        break;
    }
    if (frame > 6) {
        Fighter_runAttack(this, frame, record, 1);
    }
}

/* Side attack in the air: Fighter's, with the trails at frame 2; from frame 3 the attack parts get bits 0xD0000. */
void MetalGarurumon_airSideAttack(Fighter *this, s32 frame) {
    Fighter_airSideAttack(this, frame);
    if (frame == 2) {
        MetalGarurumon_spawnAirAttackTrails(this);
    }
    if (frame >= 3 && this->attackParts != 0) {
        this->attackParts |= 0xD0000;
    }
}

/* Attack in the air: Fighter's, with the trails at frame 2; from frame 3 the attack parts get bits 0xD0000. */
void MetalGarurumon_airAttack(Fighter *this, s32 frame) {
    Fighter_airAttack(this, frame);
    if (frame == 2) {
        MetalGarurumon_spawnAirAttackTrails(this);
    }
    if (frame >= 3 && this->attackParts != 0) {
        this->attackParts |= 0xD0000;
    }
}

/* three tables of 4 entries for MetalGarurumon_spawnAirAttackTrails's entities, then two words that no code reads
 * (the first equals the attack bits MetalGarurumon_airAttack adds) */
typedef struct MetalGarurumonAirTrails {
    TrailPoint tables[3][4];
    u32 unk120[2];
} MetalGarurumonAirTrails;

extern const MetalGarurumonAirTrails D_80069D3C;

/* Spawns the air attacks' three trails (Trail_init), one per table of D_80069D3C. */
void MetalGarurumon_spawnAirAttackTrails(Fighter *this) {
    const TrailPoint (*table)[4] = D_80069D3C.tables;
    const TrailPoint (*end)[4] = &D_80069D3C.tables[3];

    /* The match depends on a do/while walking a pointer to an end kept in a local (an index is counted
     * down, a for loop keeps its first test, and an end computed in the test gets another register) */
    do {
        Entity *child = allocEntityMemory(0x690);

        if (child != NULL) {
            Trail_init(entityOperatorNewAt(0x690, child), this, *table, 4, 2, 16);
        }
        Fighter_addEntity(this, child);
        table++;
    } while (table != end);
}

/* the offset from node 5 where MetalGarurumon_carryOpponent puts the opponent */
const VECTOR D_80069D2C = { 0, 5, 0x58, 0 };
/* the air attacks' trail points, by trail: a model node, its offset and its color */
const MetalGarurumonAirTrails D_80069D3C = {
    {
        {
            { 0x13, { 0, 0, -0xA, 0 }, { 0, 0, 0, 0 } },
            { 0x13, { -0x56, -0x4A, -3, 0 }, { 0xA8, 0xB0, 0x50, 0 } },
            { 0x13, { -0x97, -0x83, -3, 0 }, { 0xD4, 0xD8, 0xA8, 0 } },
            { 0x13, { -0xB3, -0x9B, -8, 0 }, { 0, 0, 0, 0 } },
        },
        {
            { 0x12, { 0, 0, -0xA, 0 }, { 0, 0, 0, 0 } },
            { 0x12, { 0x56, -0x4A, -3, 0 }, { 0xA8, 0xB0, 0x50, 0 } },
            { 0x12, { 0x97, -0x83, -3, 0 }, { 0xD4, 0xD8, 0xA8, 0 } },
            { 0x12, { 0xB3, -0x9B, -8, 0 }, { 0, 0, 0, 0 } },
        },
        {
            { 0x10, { 0, 0xB, 0, 0 }, { 0, 0, 0, 0 } },
            { 0x10, { 0, 6, -0x31, 0 }, { 0xA8, 0xB0, 0x50, 0 } },
            { 0x10, { 0, 0x18, -0xA4, 0 }, { 0xD4, 0xD8, 0xA8, 0 } },
            { 0x10, { 0, -4, -0xDD, 0 }, { 0, 0, 0, 0 } },
        },
    },
    { 0xD0000, 0 },
};

void MetalGarurumon_carryOpponent(Fighter *this);
void MetalGarurumon_detachOpponent(MetalGarurumon *this);
void MetalGarurumon_attachOpponent(MetalGarurumon *this, MATRIX *matrix);
void MetalGarurumon_reattachOpponent(MetalGarurumon *this);
void MetalGarurumon_throwHit(Fighter *this, u32 hit, Vec3 *velocity);

/* Throw: Fighter_throw and Fighter_accelerateTo(0), then by frame: 0 clears detached and heldOpponent, sets heldMatrix
 * to the identity and holds the opponent (Fighter_hold(2)), then, like 1, carries it at node 5; 2, 15 and 30 hit it (30
 * with a velocity in the way it faces, after dropping heldOpponent); frames 3 to 29 end with
 * MetalGarurumon_reattachOpponent. */
void MetalGarurumon_throw(MetalGarurumon *this, s32 frame) {
    Fighter *opponent;
    Vec3 velocity;

    Fighter_throw(&this->base, frame);
    opponent = Fighter_getOpponent(&this->base);
    Fighter_accelerateTo(&this->base, 0);
    switch (frame) {
    case 0:
        this->detached = 0;
        this->heldOpponent = NULL;
        this->heldMatrix.words[0] = 0x1000;
        this->heldMatrix.words[1] = 0;
        this->heldMatrix.words[2] = 0x1000;
        this->heldMatrix.words[3] = 0;
        this->heldMatrix.words[4] = 0x1000;
        this->heldMatrix.m.t[0] = 0;
        this->heldMatrix.m.t[1] = 0;
        this->heldMatrix.m.t[2] = 0;
        Fighter_hold(opponent, 2);
        /* fallthrough */
    case 1:
        MetalGarurumon_carryOpponent(&this->base);
        break;
    case 2:
        MetalGarurumon_throwHit(&this->base, 0x8C0C00, (Vec3 *)&ZERO_VECTOR);
        MetalGarurumon_attachOpponent(this, 0);
        break;
    case 15:
        MetalGarurumon_throwHit(&this->base, 0x8C1400, (Vec3 *)&ZERO_VECTOR);
        break;
    case 30:
        MetalGarurumon_detachOpponent(this);
        velocity.vx = Fighter_getFacing(&this->base) * 0x38E0;
        velocity.vy = -0x38E0;
        velocity.vz = 0;
        MetalGarurumon_throwHit(&this->base, 0x408C2000, &velocity);
        break;
    }
    if ((u32)(frame - 3) < 27) {
        MetalGarurumon_reattachOpponent(this);
    }
}

/* Puts the opponent at node 5 (offset D_80069D2C), raised by its height (Fighter_getParams), and clears its force,
 * velocity and z rotation. */
void MetalGarurumon_carryOpponent(Fighter *this) {
    Fighter *opponent = Fighter_getOpponent(this);
    VECTOR position;

    Fighter_getNodePosition(this, &position, 5, &D_80069D2C);
    position.vy += Fighter_getParams(opponent)->height;
    Fighter_setPosition(opponent, (Vec3 *)&position);
    opponent->force.vx = 0;
    opponent->force.vy = 0;
    opponent->force.vz = 0;
    opponent->forcePad = 0;
    opponent->velocity.vx = 0;
    opponent->velocity.vy = 0;
    opponent->velocity.vz = 0;
    opponent->velocityPad = 0;
    opponent->rotation.vz = 0;
    opponent->targetRotation.vz = 0;
}

/* Attaches the opponent to node 5 (Fighter_attachTo), takes its transform's local matrix (the one given, when not
 * NULL), moves it by D_80069D2C less the opponent's height, and saves it in heldMatrix. The match depends on the
 * copies: copy32BytesFixedLow into the local, with its destination taken before the branch, and the copyMatrix
 * back taken from the expression again. */
void MetalGarurumon_attachOpponent(MetalGarurumon *this, MATRIX *matrix) {
    Fighter *opponent = Fighter_getOpponent(&this->base);
    Model *model;
    MATRIX *local;
    MATRIX *dest;
    s32 x;
    s32 y;
    s32 z;

    this->heldOpponent = opponent;
    Fighter_attachTo(opponent, &this->base, 5);
    model = opponent->model;
    local = &model->group.object.transform.local.m;
    dest = local;
    model->group.object.transform.valid = 0;
    if (matrix != NULL) {
        copy32BytesFixedLow(dest, matrix);
    }
    x = D_80069D2C.vx - Fighter_getParams(opponent)->height;
    y = D_80069D2C.vy;
    z = D_80069D2C.vz;
    model->group.object.transform.local.m.t[0] = x;
    model->group.object.transform.local.m.t[1] = y;
    model->group.object.transform.local.m.t[2] = z;
    copyMatrix(&this->heldMatrix.m, &model->group.object.transform.local.m);
}

/* Calls Fighter_detach on heldOpponent, if there is one, and clears it. */
void MetalGarurumon_detachOpponent(MetalGarurumon *this) {
    if (this->heldOpponent != NULL) {
        Fighter_detach(this->heldOpponent);
    }
    this->heldOpponent = NULL;
}

/* While not detached, waits for heldOpponent to be out of every list, then drops it (MetalGarurumon_detachOpponent)
 * and counts detached up; otherwise calls MetalGarurumon_attachOpponent with heldMatrix and clears detached. */
void MetalGarurumon_reattachOpponent(MetalGarurumon *this) {
    if (this->detached == 0) {
        if (listIsAlone(&this->heldOpponent->entity.link)) {
            MetalGarurumon_detachOpponent(this);
            this->detached++;
        }
    } else {
        MetalGarurumon_attachOpponent(this, &this->heldMatrix.m);
        this->detached = 0;
    }
}

/* Hits the opponent (Fighter_takeHit with hit and velocity), then sprays particles (ParticleSpray_init) at node 5,
 * drifting back and up. */
void MetalGarurumon_throwHit(Fighter *this, u32 hit, Vec3 *velocity) {
    VECTOR position;
    Vec3 drift;
    Entity *child;

    Fighter_takeHit(Fighter_getOpponent(this), hit, velocity, 1);
    Fighter_getNodePosition(this, &position, 5, &D_80069D2C);
    drift.vx = -(Fighter_getFacing(this) << 5);
    drift.vy = -16;
    drift.vz = 0;
    child = allocEntityMemory(0x48);
    if (child != NULL) {
        ParticleSpray_init(entityOperatorNewAt(0x48, child), 6, (Vec3 *)&position, &drift, 0x80, 8, 0xFFE0C0);
    }
    Fighter_addEntity(this, child);
}

void MetalGarurumon_spawnSpecial1StartEffect(Fighter *this);
void MetalGarurumon_spawnSpecial1Effect(MetalGarurumon *this);

/* Special move 1: Fighter_special1 and a locked steering; at frame 0 the voice and the effect of
 * MetalGarurumon_spawnSpecial1StartEffect, at frame 13 MetalGarurumon_spawnSpecial1Effect and a push back by 0x2AA8
 * times the mass (16.16). Always sets 0x4A0. */
void MetalGarurumon_special1(MetalGarurumon *this, s32 frame) {
    Fighter_special1(&this->base, frame);
    Fighter_lockSteering(&this->base);
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xBB);
        MetalGarurumon_spawnSpecial1StartEffect(&this->base);
        break;
    case 13:
        MetalGarurumon_spawnSpecial1Effect(this);
        this->base.force.vx -= ((s64)(Fighter_getFacing(&this->base) * 0x2AA8) * this->base.mass) >> 16;
        break;
    }
    this->base.unk4A0 = 1;
}

/* Special move 1 in the air: Fighter_airSpecial1 and a locked steering; at frame 0 the voice and the effect of
 * MetalGarurumon_spawnSpecial1StartEffect, at frame 13 MetalGarurumon_spawnSpecial1Effect and a push back by 0x1C70
 * times the mass (16.16); before frame 20 the force brakes half a fall. Always sets 0x4A0. */
void MetalGarurumon_airSpecial1(MetalGarurumon *this, s32 frame) {
    Fighter_airSpecial1(&this->base, frame);
    Fighter_lockSteering(&this->base);
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xBB);
        MetalGarurumon_spawnSpecial1StartEffect(&this->base);
        break;
    case 13:
        MetalGarurumon_spawnSpecial1Effect(this);
        this->base.force.vx -= ((s64)(Fighter_getFacing(&this->base) * 0x1C70) * this->base.mass) >> 16;
        break;
    }
    if (frame < 20 && this->base.velocity.vy > 0) {
        this->base.force.vy -= this->base.velocity.vy >> 1;
    }
    this->base.unk4A0 = 1;
}

/* Plays the special move 1's sound (its handle kept), spawns the special move 1's effect with the fighter's vramY and
 * calls Fighter_setSpecial1Cooldown(50). */
void MetalGarurumon_spawnSpecial1Effect(MetalGarurumon *this) {
    Entity *child;

    this->soundHandle = Fighter_playSound(&this->base, 0xB6);
    child = allocEntityMemory(0x4C);
    if (child != NULL) {
        MetalGarurumonSpecial1Effect_init(entityOperatorNewAt(0x4C, child), &this->base, Fighter_getVramY(&this->base));
    }
    Fighter_addEntity(&this->base, child);
    Fighter_setSpecial1Cooldown(&this->base, 50);
}

/* Spawns the special move 1's start effect for the character (Fighter_addEntity). */
void MetalGarurumon_spawnSpecial1StartEffect(Fighter *this) {
    Entity *child = allocEntityMemory(0x50);

    if (child != NULL) {
        MetalGarurumonSpecial1StartEffect_init(entityOperatorNewAt(0x50, child), this, 0x200, 0xFF8080);
    }
    Fighter_addEntity(this, child);
}

void MetalGarurumon_spawnSpecial2Projectile(Fighter *this);

/* Special move 2: Fighter_special2 and a locked steering; the voice at frame 0, the projectile and a push back by
 * 0x4718 times the mass (16.16) at frame 19, and at frame 40, on the ground, a stop and a push back by 0x2AA8. */
void MetalGarurumon_special2(Fighter *this, s32 frame) {
    Fighter_special2(this, frame);
    Fighter_lockSteering(this);
    switch (frame) {
    case 0:
        Fighter_playVoice(this, 0xBC);
        break;
    case 19:
        MetalGarurumon_spawnSpecial2Projectile(this);
        this->force.vx -= ((s64)(Fighter_getFacing(this) * 0x4718) * this->mass) >> 16;
        break;
    case 40:
        if (Fighter_isOnGround(this)) {
            this->velocity.vx = 0;
            this->force.vx -= ((s64)(Fighter_getFacing(this) * 0x2AA8) * this->mass) >> 16;
        }
        break;
    }
}

/* Special move 2 in the air: Fighter_airSpecial2 and a locked steering; the voice at frame 0; at frame 19 the
 * projectile, a push back and up by 0x2AA8 times the mass (16.16) plus the vertical velocity; before frame 19 the force
 * brakes half a fall. */
void MetalGarurumon_airSpecial2(Fighter *this, s32 frame) {
    s32 lift;

    Fighter_airSpecial2(this, frame);
    Fighter_lockSteering(this);
    switch (frame) {
    case 0:
        Fighter_playVoice(this, 0xBC);
        break;
    case 19:
        MetalGarurumon_spawnSpecial2Projectile(this);
        this->force.vx -= ((s64)(Fighter_getFacing(this) * 0x2AA8) * this->mass) >> 16;
        lift = ((s64)this->mass * 0x2AA8) >> 16;
        lift += this->velocity.vy;
        this->force.vy -= lift;
        break;
    }
    if (frame < 19 && this->velocity.vy > 0) {
        this->force.vy -= this->velocity.vy >> 1;
    }
}

MetalGarurumonSpecial2Projectile *MetalGarurumonSpecial2Projectile_init(MetalGarurumonSpecial2Projectile *this,
                                                                        Fighter *fighter, Vec3 *position,
                                                                        Vec3 *velocity);

/* the offset from node 0 where MetalGarurumon_spawnSpecial2Projectile fires the projectile */
const VECTOR METALGARURUMON_SPECIAL2_PROJECTILE_OFFSET = { 0, 0, 0x48, 0 };

/* Fires the special move 2's projectile from node 0 (offset METALGARURUMON_SPECIAL2_PROJECTILE_OFFSET), 24 a frame
 * forward, then calls Fighter_setSpecial2Cooldown(60) and plays its sound. */
void MetalGarurumon_spawnSpecial2Projectile(Fighter *this) {
    VECTOR position;
    Vec3 velocity;
    Entity *child;

    Fighter_getNodePosition(this, &position, 0, &METALGARURUMON_SPECIAL2_PROJECTILE_OFFSET);
    velocity.vx = Fighter_getFacing(this) * 24;
    velocity.vy = 0;
    velocity.vz = 0;
    child = allocEntityMemory(0xC8);
    if (child != NULL) {
        MetalGarurumonSpecial2Projectile_init(entityOperatorNewAt(0xC8, child), this, (Vec3 *)&position, &velocity);
    }
    Fighter_addEntity(this, child);
    Fighter_setSpecial2Cooldown(this, 60);
    Fighter_playSound(this, 0xB7);
}

MetalGarurumonSpecial3Effect *MetalGarurumonSpecial3Effect_init(MetalGarurumonSpecial3Effect *this, Fighter *fighter);
struct MetalGarurumonSpecial3Ring;
Entity *MetalGarurumonSpecial3Ring_init(struct MetalGarurumonSpecial3Ring *this, Fighter *fighter);
void MetalGarurumon_spawnSpecial3Hitboxes(Fighter *this);

/* Special move 3: Fighter's; at frame 0 the special move 3's effect, 12 invulnerable frames and
 * Fighter_addGauge(-0x8000); on the ground every 4th frame below 45 the special move 3's ring; the voice at frame 20
 * and MetalGarurumon_spawnSpecial3Hitboxes at 45. */
void MetalGarurumon_special3(Fighter *this, s32 frame) {
    Entity *child;

    Fighter_special3(this, frame);
    if (frame == 0) {
        child = allocEntityMemory(0x24);
        if (child != NULL) {
            MetalGarurumonSpecial3Effect_init(entityOperatorNewAt(0x24, child), this);
        }
        Fighter_addEntity(this, child);
        this->invulnerableFrames = 12;
        Fighter_addGauge(this, -0x8000);
    }
    if (Fighter_isOnGround(this) && frame < 45 && (frame & 3) == 0) {
        child = allocEntityMemory(0x14C);
        if (child != NULL) {
            MetalGarurumonSpecial3Ring_init(entityOperatorNewAt(0x14C, child), this);
        }
        Fighter_addEntity(this, child);
    }
    if (frame == 20) {
        Fighter_playVoice(this, 0xBD);
    }
    if (frame == 45) {
        MetalGarurumon_spawnSpecial3Hitboxes(this);
    }
}

typedef struct MetalGarurumonSpecial3Launch {
    /* 0x00 */ VECTOR offset;
    /* 0x10 */ s32 dir;
    /* 0x14 */ s32 rotY;
    /* 0x18 */ s32 rotZ;
    /* 0x1C */ s32 node;
} MetalGarurumonSpecial3Launch;

/* the special move 3's launches: the offset from node `node` it starts at, the turns of its velocity (rotZ, then rotY)
 * and the sign of its x speed against the facing (dir); 14 homing missiles, then the final projectile, which takes only
 * the position */
const MetalGarurumonSpecial3Launch METALGARURUMON_SPECIAL3_LAUNCHES[15] = {
    { { 0, 0x20, 0x20, 0 }, 1, 0, -0x2AA, 0xF },
    { { 0, 0x40, 0x20, 0 }, 1, 0, -0x1C7, 0xF },
    { { 0, 0x20, 0x20, 0 }, 1, 0, -0xE3, 0xE },
    { { 0, 0x40, 0x20, 0 }, 1, 0, 0, 0xE },
    { { 0, 0x30, -0x40, 0 }, -1, -0x200, -0x2AA, 0xD },
    { { 0, 0x60, -0x40, 0 }, -1, 0, -0xE3, 0xD },
    { { 0, 0x30, -0x40, 0 }, -1, 0x200, -0x1C7, 0xC },
    { { 0, 0x60, -0x40, 0 }, -1, 0, 0, 0xC },
    { { -0x40, 0, 0, 0 }, 1, -0x200, -0x71, 9 },
    { { -0x20, 0, 0, 0 }, 1, -0x155, 0, 9 },
    { { 0, 0, 0, 0 }, 1, -0xAA, 0x71, 9 },
    { { 0, 0, 0, 0 }, 1, 0xAA, 0x71, 8 },
    { { 0x20, 0, 0, 0 }, 1, 0x155, 0, 8 },
    { { 0x40, 0, 0, 0 }, 1, 0x2AA, -0x71, 8 },
    { { 0, -0x69, 0x76, 0 }, 1, 0, 0, 0 },
};
struct MetalGarurumonSpecial3Hitbox *MetalGarurumonSpecial3Hitbox_init(struct MetalGarurumonSpecial3Hitbox *this,
                                                                       Fighter *fighter, Vec3 *position, Vec3 *velocity,
                                                                       s32 arg4);
MetalGarurumonSpecial2Projectile *MetalGarurumonSpecial3Projectile_init(MetalGarurumonSpecial2Projectile *this,
                                                                        Fighter *fighter, Vec3 *position,
                                                                        Vec3 *velocity);

/* Spawns the special move 3's 14 homing missiles (hitboxes) and its final projectile. */
void MetalGarurumon_spawnSpecial3Hitboxes(Fighter *this) {
    VECTOR position;
    VECTOR velocity;
    MetalGarurumonSpecial3Launch entry;
    MatrixWords m;
    s32 facing;
    s32 i;
    const MetalGarurumonSpecial3Launch *launches;
    Entity *child;
    s32 rotY;
    VECTOR *vp;
    MATRIX *mp;

    facing = Fighter_getFacing(this);
    for (i = 0; i < 15; i++) {
        launches = METALGARURUMON_SPECIAL3_LAUNCHES;
        vp = &velocity;
        mp = &m.m;
        entry = launches[i];
        Fighter_getNodePosition(this, &position, entry.node, &entry.offset);
        velocity.vx = 0x60;
        velocity.vy = 0;
        velocity.vz = 0;
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        rotY = entry.rotY;
        matrixRotateZ(mp, entry.rotZ);
        matrixRotateY(mp, rotY);
        matrixTransformVec(mp, &velocity, &velocity);
        velocity.vx *= entry.dir * facing;
        if (i < 14) {
            child = NEW_ENTITY(0x1D4, MetalGarurumonSpecial3Hitbox_init, this, (Vec3 *)&position, (Vec3 *)vp, i < 8);
        } else {
            velocity.vx = facing << 5;
            velocity.vy = 0;
            velocity.vz = 0;
            child = NEW_ENTITY(0xC8, MetalGarurumonSpecial3Projectile_init, this, (Vec3 *)&position, (Vec3 *)vp);
        }
        Fighter_addEntity(this, child);
    }
    Fighter_addGauge(this, -0x10000);
    Fighter_playSound(this, 0xB7);
}

extern const EntityVtableData METALGARURUMON_SPECIAL1_EFFECT_VTABLE;

/* The special move 1's effect (constructor MetalGarurumonSpecial1Effect_init, size 0x4C). */
typedef struct MetalGarurumonSpecial1Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ VECTOR position; /* node 5 of the character, offset D_80069D2C */
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 facing; /* Fighter_getFacing: 1 or -1 */
    /* 0x34 */ s32 length;
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s32 size;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 cell;
    /* 0x48 */ s32 vramY; /* Fighter_getVramY of the character */
} MetalGarurumonSpecial1Effect;

/* Constructs the special move 1's effect for fighter, at its node 5 and facing its way. */
MetalGarurumonSpecial1Effect *MetalGarurumonSpecial1Effect_init(MetalGarurumonSpecial1Effect *this, Fighter *fighter,
                                                                s32 vramY) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &METALGARURUMON_SPECIAL1_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    Fighter_getNodePosition(fighter, &this->position, 5, &D_80069D2C);
    this->unk2C = 4;
    this->facing = Fighter_getFacing(fighter);
    this->vramY = vramY;
    this->unk38 = 0;
    this->length = 0x2000;
    this->size = 0x40;
    this->unk40 = 0;
    this->cell = 0;
    return this;
}

s32 Fighter_isInvulnerable(Fighter *this);

/* A tick of the special move 1's effect: for five frames (until Fighter_isAttackIdle holds) it follows node 5 in
 * state 0; then in state 1 it shrinks by 8 and deletes itself at 0. After that it measures the opponent's distance
 * (0x2000 unless it is in front of the facing and close enough), hits it and sprays particles while that length is
 * under 0x2000, and every 8 frames bursts particles along the length. */
void MetalGarurumonSpecial1Effect_tick(MetalGarurumonSpecial1Effect *this) {
    VECTOR position;
    Vec3 top;
    Fighter *opponent;
    s32 height;
    s32 facing;
    s32 length;
    s32 size;
    s32 i;

    switch (this->unk40) {
    case 0:
        Fighter_getNodePosition(this->fighter, &this->position, 5, &D_80069D2C);
        if (this->cell >= 5 || Fighter_isAttackIdle(this->fighter)) {
            this->unk40++;
        }
        break;
    case 1:
        this->size -= 8;
        if (this->size < 0) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    position = this->position;
    opponent = Fighter_getOpponent(this->fighter);
    Fighter_getTopPosition(opponent, &top);
    height = Fighter_getParams(opponent)->height;
    facing = this->facing;
    length = 0x2000;
    while (1) {
        if (Fighter_isInvulnerable(opponent)) {
            break;
        }
        if (facing > 0 && top.vx < position.vx) {
            break;
        }
        if (facing < 0 && position.vx < top.vx) {
            break;
        }
        if (abs(top.vy - position.vy) <= this->size + height) {
            length = abs(top.vx - position.vx);
        }
        break;
    }
    this->length = length;
    if (length < 0x2000) {
        VECTOR velocity = { facing * 0x80 };

        if ((this->cell & 3) == 0) {
            Fighter_takeHit(opponent, 0x6A81000, (Vec3 *)&velocity, this->unk2C);
            if (!Fighter_isGuarding(opponent)) {
                this->unk2C = 0;
            }
        }
        velocity.vx = -facing * 32;
        position.vx += facing * length;
        entityAddSibling(&this->entity, NEW_ENTITY(0x48, ParticleSpray_init, 4, (Vec3 *)&position, (Vec3 *)&velocity,
                                                   this->size, -4, 0x808080));
    }
    if ((this->cell & 7) == 0) {
        position.vx = this->position.vx + facing * ((this->cell & 8) << 5);
        position.vy = this->position.vy;
        position.vz = this->position.vz;
        size = this->size >> 3;
        for (i = 0; i < length; i += 0x200) {
            entityAddSibling(&this->entity, NEW_ENTITY(0x3C, ParticleBurst_init, 9, (Vec3 *)&position, 0x20, size, 0,
                                                       0xFF8000));
            position.vx += facing * 0x200;
        }
    }
    this->cell++;
}

/* The special move 1's effect's draw: MetalGarurumonSpecial1Effect_drawLayer1, MetalGarurumonSpecial1Effect_drawLayer2,
 * then MetalGarurumonSpecial1Effect_drawLayer3. */
void MetalGarurumonSpecial1Effect_draw(Entity *this, s32 arg) {
    MetalGarurumonSpecial1Effect_drawLayer1(this, arg);
    MetalGarurumonSpecial1Effect_drawLayer2(this, arg);
    MetalGarurumonSpecial1Effect_drawLayer3(this, arg);
}

/* Sets v's vx, vy and vz. */
static inline void setCorner(SVECTOR *v, s16 x, s16 y, s16 z) {
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

/* Draws the first layer of the special move 1's effect, two Gouraud beams of rates 1 and 2 (the second black to
 * white) along the facing in the world's space: from the position, a flare that widens from half the size on each side
 * to the size over a length of size, then, unless cameraClipLine finds it outside the view, the straight beam to
 * length, its ends clamped to an s16. The match depends on camera copied first (the game spills the copy to its own
 * slot), on the pointer to the position taken after the flare's corners, and in the straight beam on each end's x read
 * into a variable and its vz through a pointer. */
void MetalGarurumonSpecial1Effect_drawLayer1(Entity *base, s32 arg) {
    Camera *camera = (Camera *)arg;
    MetalGarurumonSpecial1Effect *this = (MetalGarurumonSpecial1Effect *)base;
    MatrixWords m;
    SVECTOR corners[6]; /* 2 and 3 are the beam's axis, 0 and 1 its upper edge, 4 and 5 its lower one */
    PolyG4Shape outer;
    PolyG4Shape inner;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 facing;
    s32 size;
    VECTOR *position;
    s32 startX;
    s32 endX;
    s32 clampedStart;
    s32 clampedEnd;

    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = 0;
    m.m.t[1] = 0;
    m.m.t[2] = 0;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setModelMatrix(&m.m);
    outer.colors[0] = outer.colors[1] = 0xFF0000;
    outer.colors[2] = outer.colors[3] = 0xFFE0C0;
    outer.flags = 9;
    inner.colors[0] = inner.colors[1] = 0;
    inner.colors[2] = inner.colors[3] = 0xFFFFFF;
    inner.flags = 10;
    outer.corners[0] = inner.corners[0] = &corners[0];
    outer.corners[1] = inner.corners[1] = &corners[1];
    outer.corners[2] = inner.corners[2] = &corners[2];
    outer.corners[3] = inner.corners[3] = &corners[3];
    facing = this->facing;
    size = facing * this->size;
    setCorner(&corners[0], this->position.vx, this->position.vy - (size >> 1), this->position.vz);
    setCorner(&corners[1], this->position.vx + size, this->position.vy - size, this->position.vz);
    setCorner(&corners[2], this->position.vx, this->position.vy, this->position.vz);
    setCorner(&corners[3], this->position.vx + size, this->position.vy, this->position.vz);
    setCorner(&corners[4], this->position.vx, this->position.vy + (size >> 1), this->position.vz);
    setCorner(&corners[5], this->position.vx + size, this->position.vy + size, this->position.vz);
    position = &this->position;
    packet = buildPolyG4(&outer, PRIM_BUFFER_FREE, ot, zShift);
    packet = buildPolyG4(&inner, packet, ot, zShift);
    outer.corners[0] = inner.corners[0] = &corners[4];
    outer.corners[1] = inner.corners[1] = &corners[5];
    packet = buildPolyG4(&outer, packet, ot, zShift);
    PRIM_BUFFER_FREE = buildPolyG4(&inner, packet, ot, zShift);
    startX = position->vx + size;
    endX = position->vx + facing * this->length;
    clampedStart = startX < -0x8000 ? -0x8000 : startX > 0x7FFF ? 0x7FFF : startX;
    clampedEnd = endX < -0x8000 ? -0x8000 : endX > 0x7FFF ? 0x7FFF : endX;
    setCorner(&corners[2], clampedStart, position->vy, position->vz);
    setCorner(&corners[3], clampedEnd, position->vy, position->vz);
    if (!cameraClipLine(camera, &corners[2], &corners[3])) {
        SVECTOR *start = &corners[2];
        SVECTOR *end = &corners[3];
        s16 x;

        x = corners[2].vx;
        corners[0].vx = x;
        corners[0].vy = corners[2].vy - size;
        corners[0].vz = start->vz;
        corners[4].vx = x;
        corners[4].vy = corners[2].vy + size;
        corners[4].vz = start->vz;
        x = corners[3].vx;
        corners[1].vx = x;
        corners[1].vy = corners[3].vy - size;
        corners[1].vz = end->vz;
        corners[5].vx = x;
        corners[5].vy = corners[3].vy + size;
        corners[5].vz = end->vz;
        packet = buildPolyG4(&outer, PRIM_BUFFER_FREE, ot, zShift);
        packet = buildPolyG4(&inner, packet, ot, zShift);
        outer.corners[0] = inner.corners[0] = &corners[0];
        outer.corners[1] = inner.corners[1] = &corners[1];
        packet = buildPolyG4(&outer, packet, ot, zShift);
        PRIM_BUFFER_FREE = buildPolyG4(&inner, packet, ot, zShift);
    }
}

/* Draws the second layer of the special move 1's effect: a band of two quads at +-0x20/+-0x30 wide, stepped along the
 * facing every 0x200 from the cell's offset until length - 3 * size. The match depends on the corner stores being
 * volatile in this order (the scheduler would move them otherwise), on the copy of size taken before the last four
 * and on the order of corners[5] and corners[6]'s x stores. */
void MetalGarurumonSpecial1Effect_drawLayer2(Entity *base, s32 arg) {
    MetalGarurumonSpecial1Effect *this = (MetalGarurumonSpecial1Effect *)base;
    Camera *camera = (Camera *)arg;
    SVECTOR corners[8];
    PolyFT4Shape shape;
    MatrixWords m;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 sizeLoad;
    s32 facing;
    s32 size;
    s32 w;
    s32 vramY;
    s32 offset;
    s32 end;
    s16 neg;
    s16 pos;
    s16 w1;
    s16 w2;
    s16 w3;

    packet = PRIM_BUFFER_FREE;
    facing = this->facing;
    ((volatile SVECTOR *)corners)[0].vx = 0;
    ((volatile SVECTOR *)corners)[0].vz = -0x20;
    ((volatile SVECTOR *)corners)[1].vz = -0x20;
    ((volatile SVECTOR *)corners)[2].vx = 0;
    ((volatile SVECTOR *)corners)[2].vz = -0x20;
    ((volatile SVECTOR *)corners)[3].vz = -0x20;
    sizeLoad = this->size;
    ((volatile SVECTOR *)corners)[4].vz = 0x20;
    ((volatile SVECTOR *)corners)[5].vz = 0x20;
    ((volatile SVECTOR *)corners)[6].vz = 0x20;
    ((volatile SVECTOR *)corners)[7].vz = 0x20;
    shape.color = 0x808080;
    size = sizeLoad;
    size += size >> 2;
    shape.flags = 9;
    w = facing * size;
    neg = -size;
    pos = size;
    w1 = w;
    w2 = w * 2;
    w3 = w * 3;
    corners[0].vy = -size - 0x40;
    corners[1].vy = neg;
    corners[2].vy = size + 0x40;
    corners[3].vy = pos;
    corners[4].vy = -size - 0x30;
    corners[5].vy = neg;
    corners[6].vy = size + 0x30;
    corners[7].vy = pos;
    corners[1].vx = w2;
    corners[3].vx = w2;
    corners[4].vx = w1;
    corners[5].vx = w3;
    corners[6].vx = w1;
    corners[7].vx = w3;
    vramY = this->vramY;
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    ot = camera->ot.slots;
    zShift = camera->zShift;
    {
        VECTOR *p = &this->position;
        s32 x = p->vx;
        s32 y = p->vy;
        s32 z = p->vz;

        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
    }
    offset = (this->cell << 7) & 0x1FF;
    end = this->length - size * 3;
    matrixTranslate(&m.m, facing * offset, 0, 0);
    facing *= 0x200;
    for (; offset < end; offset += 0x200) {
        setModelMatrix(&m.m);
        shape.corners[0] = &corners[0];
        shape.corners[1] = &corners[1];
        shape.corners[2] = &corners[2];
        shape.corners[3] = &corners[3];
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x80;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x8F;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
        shape.clut = getClut(0x1C0, vramY + 0xFD);
        packet = buildPolyFT4(&shape, packet, ot, zShift);
        shape.corners[0] = &corners[4];
        shape.corners[1] = &corners[5];
        shape.corners[2] = &corners[6];
        shape.corners[3] = &corners[7];
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x90;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x9F;
        shape.clut = getClut(0x1C0, vramY + 0xFE);
        packet = buildPolyFT4(&shape, packet, ot, zShift);
        matrixTranslate(&m.m, facing, 0, 0);
    }
    PRIM_BUFFER_FREE = packet;
}

/* Draws the third layer of the special move 1's effect: an identity-rotated PolyFT4 at position + (facing * length, 0,
 * 0) scaled asymmetrically by facing * size. */
void MetalGarurumonSpecial1Effect_drawLayer3(Entity *base, s32 arg) {
    MetalGarurumonSpecial1Effect *this = (MetalGarurumonSpecial1Effect *)base;
    Camera *camera = (Camera *)arg;
    VECTOR pos;
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 facing;
    s32 u;
    s32 vramY;
    s32 w;

    facing = this->facing;
    {
        s32 dx = facing * this->length;
        pos = this->position;
        pos.vx += dx;
    }
    packet = PRIM_BUFFER_FREE;
    {
        VECTOR *p = &pos;
        s32 x = p->vx;
        s32 y = p->vy;
        s32 z = p->vz;

        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
    }
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setModelMatrix(&m.m);
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = -0x20;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv0)[1] = 0;
    UV_BYTES(shape.uv3)[1] = 0x1F;
    UV_BYTES(shape.uv2)[1] = 0x1F;
    u = (((u8)this->cell & 3) << 5) | 0x80;
    shape.flags = 9;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv1)[0] = u + 0x1F;
    vramY = this->vramY;
    w = facing * this->size;
    shape.clut = getClut(0x1C0, vramY + 0x7C);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    corners[0].vx = corners[2].vx = (-w) << 2;
    corners[1].vx = corners[3].vx = w >> 1;
    corners[0].vy = corners[1].vy = -(w << 1);
    corners[2].vy = corners[3].vy = w << 1;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Constructs the special move 1's start effect for fighter: node 5's world matrix moved by D_80069D2C and tilted by
 * -0x100. The match depends on the matrix worked out through a pointer that is taken after the copy (GCC keeps it in
 * a callee-saved register, as the game does). */
Entity *MetalGarurumonSpecial1StartEffect_init(void *memory, Fighter *fighter, s32 arg2, s32 arg3) {
    MetalGarurumonSpecial1StartEffect *this = memory;
    MATRIX m;
    MATRIX *mp;

    entityInit(&this->entity, 0);
    this->entity.vtable = &METALGARURUMON_SPECIAL1_START_EFFECT_VTABLE.entries;
    m = *sceneObjectGetWorld(&fighter->model->parts[5]->mesh.object);
    mp = &m;
    matrixTranslate(mp, D_80069D2C.vx, D_80069D2C.vy, D_80069D2C.vz);
    matrixRotateX(mp, -0x100);
    this->fighter = fighter;
    copy32BytesFixedLow(&this->matrix, mp);
    this->length = 0;
    this->width = 0;
    this->brightness = 0xFF;
    this->tilt = 0x400;
    this->roll = 0;
    return &this->entity;
}

/* A tick of the special move 1's start effect: node 5's world matrix moved and tilted again, and the effect grown and
 * faded; at brightness 0 it deletes itself. */
void MetalGarurumonSpecial1StartEffect_tick(MetalGarurumonSpecial1StartEffect *this) {
    MATRIX m;
    MATRIX *mp;

    m = *sceneObjectGetWorld(&this->fighter->model->parts[5]->mesh.object);
    mp = &m;
    matrixTranslate(mp, D_80069D2C.vx, D_80069D2C.vy, D_80069D2C.vz);
    copy32BytesFixed(&this->matrix, matrixRotateX(mp, -0x100));
    this->length += 0x80;
    this->width += 0x10;
    this->tilt -= 0x40;
    this->roll += 0x80;
    this->brightness -= 0x10;
    if (this->brightness <= 0) {
        entityDelete(&this->entity);
    }
}

/* Draws the special move 1's start effect: a 6-step fan of the moving matrix, its width and height from the tilt
 * and length; brighter than 0x80 clamps at 0xFF. */
void MetalGarurumonSpecial1StartEffect_draw(Entity *base, s32 arg) {
    s16 sin;
    u_long *ot;
    SVECTOR corners[4];
    s16 z;
    s32 glow;
    void *packet;
    s32 w;
    s32 zShift;
    MetalGarurumonSpecial1StartEffect *this = (MetalGarurumonSpecial1StartEffect *)base;
    PolyG4Shape shape;
    s32 b;
    s32 i;
    s16 cos;
    s32 half;
    s16 y;
    Camera *camera = (Camera *)arg;
    MATRIX m;
    s32 len;
    SVECTOR *c0;

    w = this->width;
    packet = PRIM_BUFFER_FREE;
    len = this->length;
    corners[0].vy = 0x10;
    corners[0].vz = 0;
    corners[1].vy = 0x10;
    corners[1].vz = 0;
    sin = COS_SIN_TABLE[this->tilt & 0xFFF].sin;
    cos = COS_SIN_TABLE[this->tilt & 0xFFF].cos;
    half = w >> 4;
    glow = this->brightness * 2;
    y = ((len * sin) >> 12) + 0x10;
    z = (len * cos) >> 12;
    corners[2].vy = y;
    corners[2].vz = z;
    corners[3].vy = y;
    corners[3].vz = z;
    corners[0].vx = -half;
    corners[1].vx = half;
    corners[2].vx = -w;
    corners[3].vx = w;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    c0 = &corners[0];
    if (glow >= 0x100) {
        glow = 0xFF;
    }
    shape.corners[0] = c0;
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.colors[0] = shape.colors[1] = (this->brightness << 8) | (glow << 16);
    shape.colors[2] = shape.colors[3] = 0;
    m = this->matrix;
    shape.flags = 9;
    matrixRotateZ(&m, this->roll);
    for (i = 0; i < 6; i++) {
        matrixRotateZ(&m, 0x2AA);
        setModelMatrix(&m);
        packet = buildPolyG4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

extern const EntityVtableData METALGARURUMON_SPECIAL2_PROJECTILE_VTABLE;
extern const VtableEntry METALGARURUMON_SPECIAL2_PROJECTILE_HIT_VTABLE[];

/* Builds the special move 2's projectile: Projectile_init (size 0x80, 0x1000, 3), its vtables and Hit_set(0x84AC4000,
 * 7). */
MetalGarurumonSpecial2Projectile *MetalGarurumonSpecial2Projectile_init(MetalGarurumonSpecial2Projectile *this,
                                                                        Fighter *fighter, Vec3 *position,
                                                                        Vec3 *velocity) {
    Projectile_init(&this->base, fighter, position, velocity, 0x80, 0, 0x1000, 3);
    this->base.parts.base.vtable = METALGARURUMON_SPECIAL2_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &METALGARURUMON_SPECIAL2_PROJECTILE_VTABLE.entries;
    Hit_set(&this->base.parts.base, 0x84AC4000, 7);
    this->unkC0 = 0;
    this->unkC4 = 0;
    return this;
}

/* Speeds up along x by 1/16, eases 0xC0 toward 0x100, cycles 0xC4 from 0x70 to 0xA0 by 16, sheds a burst
 * (ParticleBurst_init) at its position as a sibling, then Projectile_tick. The special move 3's projectile shares it.
 */
void MetalGarurumonSpecial2Projectile_tick(MetalGarurumonSpecial2Projectile *this, s32 arg) {
    Entity *child;

    this->base.velocity.vx = (this->base.velocity.vx * 17) >> 4;
    this->base.speed = vecGetLength((VECTOR *)&this->base.velocity);
    this->unkC0 += (0x100 - this->unkC0) >> 2;
    this->unkC4 += 16;
    if (this->unkC4 > 0xA0) {
        this->unkC4 = 0x70;
    }
    child = allocEntityMemory(0x3C);
    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 6, &this->base.position, 0x30, 0xC0, 1, 0x808080);
    }
    entityAddSibling(&this->base.parts.entity, child);
    Projectile_tick(&this->base, arg);
}

/* Spawns the spray of the special move 2 projectile's hit at its position: of kind, size 0x80, 16 particles of color
 * 0x808080, moving by velocity. Returns the entity, NULL if allocEntityMemory fails. */
static inline Entity *MetalGarurumonSpecial2Projectile_newSpray(MetalGarurumonSpecial2Projectile *owner, s32 kind,
                                                                Vec3 *velocity) {
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        ParticleSpray_init(entityOperatorNewAt(0x48, child), kind, &owner->base.position, velocity, 0x80, 0x10,
                           0x808080);
    }
    return child;
}

/* On a hit: Hit_apply, a spray of the projectile's position moving by half its velocity, then deletes itself.
 * The match depends on the spray as an inline taking the address of the velocity (it stays in a saved register
 * across the allocation) and on the delete as a statement macro's do-while. */
void MetalGarurumonSpecial2Projectile_hit(MetalGarurumonSpecial2Projectile *this, CollisionSphere *sum) {
    Vec3 velocity;
    Entity *child;

    Hit_apply(&this->base.parts.base, sum);
    velocity.vx = this->base.velocity.vx >> 1;
    velocity.vy = this->base.velocity.vy >> 1;
    velocity.vz = this->base.velocity.vz >> 1;
    child = MetalGarurumonSpecial2Projectile_newSpray(this, 3, &velocity);
    entityAddSibling(&this->base.parts.entity, child);
    do {
        entityDelete(&this->base.parts.entity);
    } while (0);
}

/* Draws the special move 2's projectile: two buildPolyFT4 quads at its position (main beam scaled by unkC0 and tip
 * flare scaled by unkC4), mirrored by the sign of velocity.vx. */
void MetalGarurumonSpecial2Projectile_draw(MetalGarurumonSpecial2Projectile *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 side;
    s32 len;
    s32 vramY;

    {
        Vec3 *p = &this->base.position;
        s32 x = p->vx;
        s32 y = p->vy;
        s32 z = p->vz;

        /* Writing word 0 through (u32 *)&m keeps PRIM_BUFFER_FREE from hoisting above the matrix setup. */
        ((u32 *)&m)[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
    }
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setModelMatrix(&m.m);
    side = this->base.velocity.vx < 0 ? -1 : 1;
    corners[0].vy = corners[1].vy = -0x50;
    corners[2].vy = corners[3].vy = 0x50;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    vramY = this->base.vramY;
    shape.clut = getClut(0x1C0, vramY + 0xFC);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    len = this->unkC0;
    corners[0].vx = corners[2].vx = -(side * (len >> 2));
    corners[1].vx = corners[3].vx = side * len;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xC0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xD7;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    shape.clut = getClut(0x1C0, vramY + 0xFB);
    len = this->unkC4;
    corners[0].vy = corners[1].vy = -len;
    corners[2].vy = corners[3].vy = len;
    corners[0].vx = corners[2].vx = -(side * (len << 1));
    corners[1].vx = corners[3].vx = side * (len >> 2);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* A point of MetalGarurumonSpecial3Hitbox's trail: where it was, and an age that grows by 3 a tick. */
typedef struct MetalGarurumonSpecial3HitboxTrail {
    /* 0x0 */ Vec3 position;
    /* 0xC */ s32 age;
} MetalGarurumonSpecial3HitboxTrail;

/* The special move 3's hitbox, with a trail of its last 16 positions. */
typedef struct MetalGarurumonSpecial3Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ u32 targetHandle; /* the opponent's (entityGetHandle) */
    /* 0x84 */ Vec3 position;
    /* 0x90 */ s32 positionPad;
    /* 0x94 */ Vec3 velocity;
    /* 0xA0 */ u8 unkA0[4];
    /* 0xA4 */ Vec3 targetPoint; /* the opponent's top (Fighter_getTopPosition) */
    /* 0xB0 */ u8 unkB0[4];
    /* 0xB4 */ s32 spent; /* set by the hit: from then on only the trail is drawn, and it fades */
    /* 0xB8 */ s32 distance;
    /* 0xBC */ s32 row; /* the constructor's last argument */
    /* 0xC0 */ s32 ticks; /* ticks so far */
    /* 0xC4 */ s32 phase;
    /* 0xC8 */ s32 vramY; /* the fighter's (Fighter_getVramY) */
    /* 0xCC */ s32 trailIndex; /* the newest point of trail */
    /* 0xD0 */ s32 trailLength;
    /* 0xD4 */ MetalGarurumonSpecial3HitboxTrail trail[16];
} MetalGarurumonSpecial3Hitbox;

void MetalGarurumonSpecial3Hitbox_drawHead(MetalGarurumonSpecial3Hitbox *this, Camera *camera);
void MetalGarurumonSpecial3Hitbox_drawTrail(MetalGarurumonSpecial3Hitbox *this, s32 arg);

/* Copies src to dst as vecCopy does: the three words read before any is stored. */
static inline void copyVec3(Vec3 *dst, Vec3 *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;

    dst->vx = x;
    dst->vy = y;
    dst->vz = z;
}

/* Builds a special move 3 hitbox of fighter at position moving by velocity: a hit of 0x4B00C00, a sphere of 0x80, aimed
 * at the opponent's point, its whole trail at position, then its sphere in the fighter's side's list. */
MetalGarurumonSpecial3Hitbox *MetalGarurumonSpecial3Hitbox_init(MetalGarurumonSpecial3Hitbox *this, Fighter *fighter,
                                                                Vec3 *position, Vec3 *velocity, s32 arg4) {
    Fighter *opponent;
    Fight *fight;
    s32 i;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->parts.base, fighter, 0x4B00C00, (Vec3 *)&ZERO_VECTOR, 1);
    this->parts.base.vtable = METALGARURUMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &METALGARURUMON_SPECIAL3_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, position, 0x80, &this->parts.base);
    opponent = Fighter_getOpponent(fighter);
    this->targetHandle = entityGetHandle(&opponent->entity);
    /* The match depends on each copy reading its three words before any store (as vecCopy), in its own scope. */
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
    Fighter_getTopPosition(opponent, &this->targetPoint);
    this->spent = 0;
    this->distance = 0;
    this->row = arg4;
    this->ticks = 0;
    this->phase = 0;
    this->vramY = Fighter_getVramY(fighter);
    this->trailIndex = -1;
    this->trailLength = 4;
    for (i = 0; i < 16; i++) {
        copyVec3(&this->trail[i].position, position);
        this->trail[i].age = 16;
    }
    fight = Fighter_getScene(fighter);
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    this->parts.part.entity = &this->parts.entity;
    return this;
}

void MetalGarurumonSpecial3Hitbox_move(MetalGarurumonSpecial3Hitbox *this);
void MetalGarurumonSpecial3Hitbox_addTrailPoint(MetalGarurumonSpecial3Hitbox *this);

/* While spent, counts trailLength down and deletes itself at 0; otherwise runs MetalGarurumonSpecial3Hitbox_move and
 * counts trailLength up to 16.
 * Then adds a trail point. */
void MetalGarurumonSpecial3Hitbox_tick(MetalGarurumonSpecial3Hitbox *this) {
    if (this->spent != 0) {
        if (--this->trailLength <= 0) {
            entityDelete(&this->parts.entity);
            return;
        }
    } else {
        MetalGarurumonSpecial3Hitbox_move(this);
        if (++this->trailLength > 16) {
            this->trailLength = 16;
        }
    }
    MetalGarurumonSpecial3Hitbox_addTrailPoint(this);
    this->ticks++;
}

/* Sprays 6 gray particles from the position at velocity. The match depends on velocity being this inline's parameter:
 * the game keeps the pointer in a saved register across allocEntityMemory. */
static inline void MetalGarurumonSpecial3Hitbox_spray(MetalGarurumonSpecial3Hitbox *this, Vec3 *velocity) {
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        ParticleSpray_init(entityOperatorNewAt(0x48, child), 4, &this->position, velocity, 0x40, 6, 0x808080);
    }
    entityAddSibling(&this->parts.entity, child);
}

/* On a hit: Hit_apply, pushes the struck sum on by the velocity (x * 4, up by |y| * 16), sprays particles back at
 * half the velocity, plays sound 0xB8, sets spent and leaves its side's list. */
void MetalGarurumonSpecial3Hitbox_hit(MetalGarurumonSpecial3Hitbox *this, CollisionSphere *sum) {
    Vec3 spray;
    ListNode *node;

    Hit_apply(&this->parts.base, sum);
    sum->hitKnockback.vx += this->velocity.vx << 2;
    sum->hitKnockback.vy -= ABS(this->velocity.vy) << 4;
    spray.vx = -this->velocity.vx >> 1;
    spray.vy = -this->velocity.vy >> 1;
    spray.vz = -this->velocity.vz >> 1;
    MetalGarurumonSpecial3Hitbox_spray(this, &spray);
    soundControlPlaySound(&SOUND_CONTROL, 0xB8, 0);
    this->spent = 1;
    /* listRemove(&this->parts.part.link), in the access order the game's compiler used */
    node = &this->parts.part.link;
    this->parts.part.link.next->prev = this->parts.part.link.prev;
    node->prev->next = this->parts.part.link.next;
    this->parts.part.link.next = node;
    this->parts.part.link.prev = node;
}

/* Draws the hitbox (MetalGarurumonSpecial3Hitbox_drawHead) until it is spent, then its trail
 * (MetalGarurumonSpecial3Hitbox_drawTrail). */
void MetalGarurumonSpecial3Hitbox_draw(MetalGarurumonSpecial3Hitbox *this, Camera *camera) {
    if (this->spent == 0) {
        MetalGarurumonSpecial3Hitbox_drawHead(this, camera);
    }
    MetalGarurumonSpecial3Hitbox_drawTrail(this, (s32)camera);
}

void MetalGarurumonSpecial3Hitbox_move(MetalGarurumonSpecial3Hitbox *this) {
    Entity *target;
    s32 length;
    s32 x, y, z, vx, vy, vz, dist, step;
    s32 d[3];

    target = getEntityByHandle(this->targetHandle);
    if (target != NULL) {
        Fighter_getTopPosition((Fighter *)target, &this->targetPoint);
    }
    length = vecGetLength((VECTOR *)&this->velocity);
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    vx = this->velocity.vx;
    vy = this->velocity.vy;
    vz = this->velocity.vz;
    x += vx;
    y += vy;
    z += vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->distance += length;
    dist = this->distance;
    step = this->phase;
    switch (step) {
    case 0:
        if (dist > 0x600) {
            this->phase = 1;
        }
        break;
    case 1:
        d[0] = (((this->targetPoint.vx - x) >> 3) - vx) >> 4;
        d[1] = (((this->targetPoint.vy - y) >> 3) - vy) >> 4;
        d[2] = (((this->targetPoint.vz - z) >> 3) - vz) >> 4;
        this->velocity.vx = vx + d[0];
        this->velocity.vy = vy + d[1];
        this->velocity.vz = vz + d[2];
        if (length < 0x20) {
            this->phase = 2;
        }
        break;
    case 2:
        d[0] = vx >> 3;
        d[1] = vy >> 3;
        d[2] = vz >> 3;
        if (d[0] == 0) {
            d[0] = 1;
        }
        if (d[1] == 0) {
            d[1] = 1;
        }
        if (d[2] == 0) {
            d[2] = 1;
        }
        {
            s32 vx2 = this->velocity.vx;
            s32 vy2 = this->velocity.vy;
            s32 vz2 = this->velocity.vz;
            vx2 += d[0];
            vy2 += d[1];
            this->velocity.vx = vx2;
            this->velocity.vy = vy2;
            vz2 += d[2];
            this->velocity.vz = vz2;
        }
        break;
    }
    if (this->distance > 0x2000 || this->ticks > 0x96) {
        this->spent = 1;
        {
            ListNode *node = &this->parts.part.link;
            this->parts.part.link.next->prev = this->parts.part.link.prev;
            node->prev->next = this->parts.part.link.next;
            this->parts.part.link.next = node;
            this->parts.part.link.prev = node;
        }
    }
    {
        s32 px = this->position.vx;
        s32 py = this->position.vy;
        s32 pz = this->position.vz;
        this->parts.part.position.vx = px;
        this->parts.part.position.vy = py;
        this->parts.part.position.vz = pz;
    }
}

/* Adds the position as the newest point of the trail (age 16) and ages every point by 3. */
void MetalGarurumonSpecial3Hitbox_addTrailPoint(MetalGarurumonSpecial3Hitbox *this) {
    MetalGarurumonSpecial3HitboxTrail *point;
    s32 i;

    if (++this->trailIndex >= 16) {
        this->trailIndex = 0;
    }
    /* The match depends on reading the position before the point's address is taken */
    {
        s32 x = this->position.vx;
        s32 y = this->position.vy;
        s32 z = this->position.vz;

        point = &this->trail[this->trailIndex];
        point->position.vx = x;
        point->position.vy = y;
        point->position.vz = z;
        point->age = 16;
    }
    for (i = 0; i < 16; i++) {
        this->trail[i].age += 3;
    }
}

/* The four corners of a quad, as MetalGarurumonSpecial3Hitbox_drawHead copies them whole. */
typedef struct QuadCorners {
    GridVertex corners[4];
} QuadCorners;

/* MetalGarurumonSpecial3Hitbox_drawHead's quad in model space (read-only data): 0x80 long ahead of the position and
 * 0x40 high. The match depends on the const: an unchanging read is free of the shape's stores in sched1, so the
 * copy's first load goes before them. */
const QuadCorners METALGARURUMON_SPECIAL3_HITBOX_QUAD = {
    { { 0, -0x20, 0, 0 }, { 0x80, -0x20, 0, 0 }, { 0, 0x20, 0, 0 }, { 0x80, 0x20, 0, 0 } },
};

static inline void setTranslationMG(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 3 hitbox: two textured quads of the texture page at (0x1C0, vramY) turned to the
 * velocity's angle in the xy plane at the position: the head (texture row `row`, 16-high cells) and then a smaller one
 * behind it. */
void MetalGarurumonSpecial3Hitbox_drawHead(MetalGarurumonSpecial3Hitbox *this, Camera *camera) {
    VECTOR pos;
    MATRIX m;
    QuadCorners quad;
    PolyFT4Shape shape;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 vramY;
    s32 clutRow;
    u8 v;

    pos = *(VECTOR *)&this->position;
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixInitRotationZ(&m, ratan2(this->velocity.vy, this->velocity.vx));
    setTranslationMG(m.t, (Vec3 *)&pos);
    setModelMatrix(&m);
    shape.flags = 0;
    quad = METALGARURUMON_SPECIAL3_HITBOX_QUAD;
    shape.corners[0] = (SVECTOR *)&quad.corners[0];
    shape.corners[1] = (SVECTOR *)&quad.corners[1];
    shape.corners[2] = (SVECTOR *)&quad.corners[2];
    shape.corners[3] = (SVECTOR *)&quad.corners[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xA0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xBF;
    v = (this->row << 4) + 0xA0;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0xF;
    vramY = this->vramY;
    /* The match depends on this s32 local: written into the u16 clut directly, row would be read with lhu. */
    clutRow = this->row + 0xF8;
    shape.clut = getClut(0x1C0, clutRow + vramY);
    shape.tpage = getTPage(0, 0, 0x1C0, vramY);
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    quad.corners[1].vx = quad.corners[3].vx = -0x40;
    quad.corners[0].vy = quad.corners[1].vy = -0x30;
    quad.corners[2].vy = quad.corners[3].vy = 0x30;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xD7;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xC0;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    shape.clut = getClut(0x1C0, vramY + 0xFB);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Draws the hitbox's trail: a textured quad between each two points four apart, from the newest back, as wide on each
 * side as the points' ages, across the way it goes; each next quad takes the 0x2A texels before in the texture's row.
 * The match depends on gte_loadRotTransTempA2, on the newest point's address worked out in two steps in an integer
 * (sched1's alias check then loses its base and keeps the copy's loads and stores in turn) and on each z read into a
 * variable before its two stores. */
void MetalGarurumonSpecial3Hitbox_drawTrail(MetalGarurumonSpecial3Hitbox *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    Vec3 current;
    MetalGarurumonSpecial3HitboxTrail previous;
    VECTOR delta;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 index;
    s32 length;
    s32 vramY;
    s32 address;
    s16 previousAge;
    s16 currentAge;
    u8 u0;
    u8 u1;

    gte_loadRotTransTempA2(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    index = this->trailIndex;
    length = this->trailLength;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xC0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xCF;
    shape.flags = 8;
    previousAge = this->trail[index].age;
    vramY = this->vramY;
    shape.clut = getClut(0x1C0, vramY + 0xF7);
    shape.tpage = getTPage(0, 0, 0x1C0, vramY);
    address = index * sizeof(previous);
    address += (s32)this;
    previous = ((MetalGarurumonSpecial3Hitbox *)address)->trail[0];
    u1 = 0x56;
    u0 = 0x7F;
    while (length > 4) {
        index = (index - 4) & 15;
        copyVec3(&current, &this->trail[index].position);
        delta.vx = current.vx - previous.position.vx;
        delta.vy = current.vy - previous.position.vy;
        delta.vz = current.vz - previous.position.vz;
        currentAge = this->trail[index].age;
        if (vecGetLength(&delta) != 0) {
            s32 angle = ratan2(delta.vy, delta.vx) & 0xFFF;
            s16 sin = COS_SIN_TABLE[angle].sin;
            s16 cos = COS_SIN_TABLE[angle].cos;
            s16 previousX = (previousAge * sin) >> 12;
            s16 previousY = (previousAge * cos) >> 12;
            s16 currentX = (currentAge * sin) >> 12;
            s16 currentY = (currentAge * cos) >> 12;
            s16 z;

            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u0;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u1;
            z = previous.position.vz;
            corners[0].vz = z;
            corners[2].vz = z;
            z = current.vz;
            corners[1].vz = z;
            corners[3].vz = z;
            corners[0].vx = previous.position.vx - previousX;
            corners[0].vy = previous.position.vy + previousY;
            corners[1].vx = current.vx - currentX;
            corners[1].vy = current.vy + currentY;
            corners[2].vx = previous.position.vx + previousX;
            corners[2].vy = previous.position.vy - previousY;
            corners[3].vx = current.vx + currentX;
            corners[3].vy = current.vy - currentY;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
        previousAge = currentAge;
        u0 -= 0x2A;
        u1 -= 0x2A;
        copyVec3(&previous.position, &current);
        length -= 4;
    }
    PRIM_BUFFER_FREE = packet;
}

extern const EntityVtableData METALGARURUMON_SPECIAL3_PROJECTILE_VTABLE;
extern const VtableEntry METALGARURUMON_SPECIAL3_PROJECTILE_HIT_VTABLE[];

/* Constructs the special move 3's projectile (and its _HIT_VTABLE for its base at 0x18) on the special move 2
 * projectile's for fighter at position, moving by velocity, with 0x6B08000 and 7 in its
 * base's 0x8 and 0xC. */
MetalGarurumonSpecial2Projectile *MetalGarurumonSpecial3Projectile_init(MetalGarurumonSpecial2Projectile *this,
                                                                        Fighter *fighter, Vec3 *position,
                                                                        Vec3 *velocity) {
    MetalGarurumonSpecial2Projectile_init(this, fighter, position, velocity);
    this->base.parts.base.vtable = METALGARURUMON_SPECIAL3_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &METALGARURUMON_SPECIAL3_PROJECTILE_VTABLE.entries;
    Hit_set(&this->base.parts.base, 0x6B08000, 7);
    return this;
}

/* The special move 3's projectile's hit: the special move 2 projectile's, with the spray of kind 4. */
void MetalGarurumonSpecial3Projectile_hit(MetalGarurumonSpecial2Projectile *this, CollisionSphere *sum) {
    Vec3 velocity;
    Entity *child;

    Hit_apply(&this->base.parts.base, sum);
    velocity.vx = this->base.velocity.vx >> 1;
    velocity.vy = this->base.velocity.vy >> 1;
    velocity.vz = this->base.velocity.vz >> 1;
    child = MetalGarurumonSpecial2Projectile_newSpray(this, 4, &velocity);
    entityAddSibling(&this->base.parts.entity, child);
    do {
        entityDelete(&this->base.parts.entity);
    } while (0);
}

/* The special move 3's projectile's draw: same two quads as
 * MetalGarurumonSpecial2Projectile_draw, with the main beam's UV at 0x40..0x7F and clut at vramY + 0xFA. */
void MetalGarurumonSpecial3Projectile_draw(MetalGarurumonSpecial2Projectile *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 side;
    s32 len;
    s32 vramY;

    {
        Vec3 *p = &this->base.position;
        s32 x = p->vx;
        s32 y = p->vy;
        s32 z = p->vz;

        ((u32 *)&m)[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
    }
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setModelMatrix(&m.m);
    side = this->base.velocity.vx < 0 ? -1 : 1;
    corners[0].vy = corners[1].vy = -0x50;
    corners[2].vy = corners[3].vy = 0x50;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x40;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x7F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    vramY = this->base.vramY;
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    len = this->unkC0;
    corners[0].vx = corners[2].vx = -(side * (len >> 2));
    corners[1].vx = corners[3].vx = side * len;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xC0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xD7;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    shape.clut = getClut(0x1C0, vramY + 0xFB);
    len = this->unkC4;
    corners[0].vy = corners[1].vy = -len;
    corners[2].vy = corners[3].vy = len;
    corners[0].vx = corners[2].vx = -(side * (len << 1));
    corners[1].vx = corners[3].vx = side * (len >> 2);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Constructs the special move 3's effect for fighter. */
MetalGarurumonSpecial3Effect *MetalGarurumonSpecial3Effect_init(MetalGarurumonSpecial3Effect *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &METALGARURUMON_SPECIAL3_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->brightness = 0;
    this->ticks = 0;
    return this;
}

/* The special move 3's effect's tick: brightness rises with ticks (by 8) for 16 ticks, holds, and from 45 on
 * (at once when Fighter_isAttackIdle holds for the character) falls by 16 until the entity deletes itself. */
void MetalGarurumonSpecial3Effect_tick(MetalGarurumonSpecial3Effect *this) {
    s32 time;

    if (Fighter_isAttackIdle(this->fighter)) {
        this->ticks = 45;
    }
    time = this->ticks;
    if (time <= 16) {
        this->brightness = time * 8;
    } else if (time >= 45) {
        this->brightness -= 16;
        if (this->brightness <= 0) {
            entityDelete(&this->entity);
            return;
        }
    }
    this->ticks++;
}

/* the corners of the special move 3's effect's two quads, one on each side of model part 5 */
const SVECTOR D_8006A0F0[2][4] = {
    {
        { 0x20, -0x1B, 0x17, 0 },
        { 0x20, -0x10, 0x5B, 0 },
        { 0x20, -0x3A, 0x1D, 0 },
        { 0x20, -0x2F, 0x61, 0 },
    },
    {
        { -0x20, -0x1B, 0x17, 0 },
        { -0x20, -0x10, 0x5B, 0 },
        { -0x20, -0x3A, 0x1D, 0 },
        { -0x20, -0x2F, 0x61, 0 },
    },
};

/* Draws the special move 3's effect: two 32-wide, 16-high cells of the texture page at (0x200, 0x100), at model
 * part 5, colored (brightness, brightness / 2, 0). */
void MetalGarurumonSpecial3Effect_draw(MetalGarurumonSpecial3Effect *this, Camera *camera) {
    PolyFT4Shape shape;
    void *packet = PRIM_BUFFER_FREE;
    u_long *ot = camera->ot.slots;
    s32 zShift = camera->zShift;
    s16 brightness;
    s32 i;

    setModelMatrix(sceneObjectGetWorld(&this->fighter->model->parts[5]->mesh.object));
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xD0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xDF;
    shape.clut = getClut(0x200, 0x1FF);
    shape.tpage = getTPage(0, 1, 0x200, 0x100);
    shape.flags = 9;
    brightness = this->brightness;
    shape.color = (brightness << 8) | ((brightness >> 1) << 16);
    for (i = 0; i < 2; i++) {
        shape.corners[0] = &D_8006A0F0[i][0];
        shape.corners[1] = &D_8006A0F0[i][1];
        shape.corners[2] = &D_8006A0F0[i][2];
        shape.corners[3] = &D_8006A0F0[i][3];
        packet = buildPolyFT4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

extern const EntityVtableData METALGARURUMON_SPECIAL3_RING_VTABLE;

/* One of the 17 points of the special move 3's ring: on a circle of 0x1000 at height 0, and 1.25 times as far out at
 * height -0x400. */
typedef struct MetalGarurumonSpecial3RingPoint {
    /* 0x0 */ SVECTOR outer;
    /* 0x8 */ SVECTOR inner;
} MetalGarurumonSpecial3RingPoint;

/* The special move 3's ring (constructor MetalGarurumonSpecial3Ring_init, size 0x14C). */
typedef struct MetalGarurumonSpecial3Ring {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Fighter *fighter;
    /* 0x01C */ MetalGarurumonSpecial3RingPoint points[17]; /* a 16th of a turn apart, the last one again at angle 0 */
    /* 0x12C */ Vec3 position; /* the character's (Fighter_getPosition) */
    /* 0x138 */ u8 unk138[0x13C - 0x138];
    /* 0x13C */ s32 size; /* 0x100 at construction */
    /* 0x140 */ s32 stopped;
    /* 0x144 */ s32 unk144;
    /* 0x148 */ s32 vramY;  /* Fighter_getVramY of the character */
} MetalGarurumonSpecial3Ring;

/* Builds the entity at the fighter's position (Fighter_getPosition) with its ring of points. The match depends on a
 * pointer to each point's outer and inner vector (the loop then walks the inner one's address). */
Entity *MetalGarurumonSpecial3Ring_init(MetalGarurumonSpecial3Ring *this, Fighter *fighter) {
    s32 i;
    SVECTOR *outer;
    SVECTOR *inner;
    s16 sin;
    s16 cos;

    entityInit(&this->entity, 0);
    this->entity.vtable = &METALGARURUMON_SPECIAL3_RING_VTABLE.entries;
    this->fighter = fighter;
    Fighter_getPosition(fighter, &this->position);
    this->size = 0x100;
    this->stopped = 0;
    this->unk144 = 0;
    this->vramY = Fighter_getVramY(fighter);
    for (i = 0; i < 17; i++) {
        sin = COS_SIN_TABLE[(i * 0x100) & 0xFFF].sin;
        cos = COS_SIN_TABLE[(i * 0x100) & 0xFFF].cos;
        outer = &this->points[i].outer;
        inner = &this->points[i].inner;
        outer->vx = sin + (sin >> 2);
        outer->vy = -0x400;
        outer->vz = cos + (cos >> 2);
        inner->vx = sin;
        inner->vy = 0;
        inner->vz = cos;
    }
    return &this->entity;
}

/* The special move 3's ring's tick: follows the character's position until Fighter_isAttackIdle holds or bit 2
 * of its flags (Fighter_isOnGround) clears, and deletes itself once 0x13C, growing by 0x15, reaches 0x200. */
void MetalGarurumonSpecial3Ring_tick(MetalGarurumonSpecial3Ring *this) {
    if (this->stopped == 0) {
        if (Fighter_isAttackIdle(this->fighter) || !Fighter_isOnGround(this->fighter)) {
            this->stopped++;
        } else {
            Fighter_getPosition(this->fighter, &this->position);
        }
    }
    this->size += 0x15;
    if (this->size >= 0x200) {
        entityDelete(&this->entity);
    }
}

/* The special move 3's ring's draw: spins by size * 2, scales by (size, 0x300 - size, size), and draws its 16
 * semi-transparent quads fading with 0x200 - size. */
void MetalGarurumonSpecial3Ring_draw(MetalGarurumonSpecial3Ring *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    MATRIX *mp = &m.m;
    u_long *ot;
    void *packet;
    s32 zShift;
    s32 i;
    s32 c;
    s32 vramY;

    packet = PRIM_BUFFER_FREE;
    setTranslationMG(m.m.t, &this->position);
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixSetRotationY(mp, this->size * 2);
    matrixScale(mp, this->size, 0x300 - this->size, this->size);
    setModelMatrix(mp);
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.flags = 9;
    c = 0x200 - this->size;
    shape.color = c | (c << 8) | (c << 16);
    vramY = this->vramY;
    shape.clut = getClut(0x1C0, vramY + 0xFF);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    for (i = 0; i < 16; i++) {
        shape.corners[0] = &this->points[i].outer;
        shape.corners[1] = &this->points[i + 1].outer;
        shape.corners[2] = &this->points[i].inner;
        shape.corners[3] = &this->points[i + 1].inner;
        packet = buildPolyFT4(&shape, packet, ot, zShift);
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] += 0x10;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] += 0x10;
    }
    PRIM_BUFFER_FREE = packet;
}

/* MetalGarurumon's destructor. */
void MetalGarurumon_destroy(Entity *this, s32 flags) {
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 1's effect's destructor. */
void MetalGarurumonSpecial1Effect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 1's start effect's destructor. */
void MetalGarurumonSpecial1StartEffect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void MetalGarurumonSpecial2Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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

/* The special move 3 hitbox's destructor. */
void MetalGarurumonSpecial3Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = METALGARURUMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &METALGARURUMON_SPECIAL3_HITBOX_VTABLE.entries;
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

/* A copy of the destructor of the UnkPartsEntity38 class of vtables PROJECTILE_VTABLE and PROJECTILE_HIT_VTABLE,
 * which Projectile_init installs: game has 11 identical ones. */
void MetalGarurumonSpecial3Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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

/* The special move 3's effect's destructor. */
void MetalGarurumonSpecial3Effect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 3's ring's destructor. */
void MetalGarurumonSpecial3Ring_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData METALGARURUMON_SPECIAL3_RING_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Ring_tick),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Ring_draw),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Ring_destroy),
    },
    VTABLE_END,
};

const EntityVtableData METALGARURUMON_SPECIAL3_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Effect_tick),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Effect_draw),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData METALGARURUMON_SPECIAL3_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, MetalGarurumonSpecial2Projectile_tick),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Projectile_draw),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Projectile_destroy),
    },
    VTABLE_END,
};

const VtableEntry METALGARURUMON_SPECIAL3_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, MetalGarurumonSpecial3Projectile_hit),
    VTABLE_ENTRY(-0x18, MetalGarurumonSpecial3Projectile_destroy),
    VTABLE_END,
};

const VtableEntry METALGARURUMON_SPECIAL3_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, MetalGarurumonSpecial3Hitbox_hit),
    VTABLE_ENTRY(-0x18, MetalGarurumonSpecial3Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData METALGARURUMON_SPECIAL3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Hitbox_tick),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Hitbox_draw),
        VTABLE_ENTRY(0, MetalGarurumonSpecial3Hitbox_destroy),
    },
    VTABLE_END,
};

const VtableEntry METALGARURUMON_SPECIAL2_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, MetalGarurumonSpecial2Projectile_hit),
    VTABLE_ENTRY(-0x18, MetalGarurumonSpecial2Projectile_destroy),
    VTABLE_END,
};

const EntityVtableData METALGARURUMON_SPECIAL2_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, MetalGarurumonSpecial2Projectile_tick),
        VTABLE_ENTRY(0, MetalGarurumonSpecial2Projectile_draw),
        VTABLE_ENTRY(0, MetalGarurumonSpecial2Projectile_destroy),
    },
    VTABLE_END,
};

/* the virtual table of the special move 1's start effect */
const EntityVtableData METALGARURUMON_SPECIAL1_START_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, MetalGarurumonSpecial1StartEffect_tick),
        VTABLE_ENTRY(0, MetalGarurumonSpecial1StartEffect_draw),
        VTABLE_ENTRY(0, MetalGarurumonSpecial1StartEffect_destroy),
    },
    VTABLE_END,
};
const EntityVtableData METALGARURUMON_SPECIAL1_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, MetalGarurumonSpecial1Effect_tick),
        VTABLE_ENTRY(0, MetalGarurumonSpecial1Effect_draw),
        VTABLE_ENTRY(0, MetalGarurumonSpecial1Effect_destroy),
    },
    VTABLE_END,
};

const FighterVtableData METALGARURUMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, MetalGarurumon_destroy),
        },
        VTABLE_ENTRY(0, MetalGarurumon_endMove),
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
        VTABLE_ENTRY(0, MetalGarurumon_attack2),
        VTABLE_ENTRY(0, Fighter_attack3),
        VTABLE_ENTRY(0, Fighter_upAttack),
        VTABLE_ENTRY(0, MetalGarurumon_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, MetalGarurumon_throw),
        VTABLE_ENTRY(0, MetalGarurumon_special1),
        VTABLE_ENTRY(0, MetalGarurumon_special2),
        VTABLE_ENTRY(0, MetalGarurumon_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, MetalGarurumon_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, MetalGarurumon_airSideAttack),
        VTABLE_ENTRY(0, MetalGarurumon_airSpecial1),
        VTABLE_ENTRY(0, MetalGarurumon_airSpecial2),
    },
    VTABLE_END,
};
