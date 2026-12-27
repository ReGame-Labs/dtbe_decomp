/* Beelzebumon (CHARACTER_BEELZEBUMON): the fighter createFighter builds for it, its moves, and the entities they
 * spawn: the throw's effect, the special move 1's projectile (with its sparks and flashes), the special move 2's
 * hitbox and particles, and the special move 3's hitboxes and effects. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/camera.h"
#include "engine/math/matrix.h"
#include "engine/math/random.h"
#include "engine/math/sin_cos.h"
#include "gte.h"

struct Unk800971E0 *func_800971E0(struct Unk800971E0 *this, Fighter *fighter, s32 duration, Fight *fight);
struct BeelzebumonSpecial2Hitbox *BeelzebumonSpecial2Hitbox_init(struct BeelzebumonSpecial2Hitbox *this,
                                                                 Fighter *fighter, Fight *fight, s32 facing);
struct BeelzebumonSpecial1Projectile *BeelzebumonSpecial1Projectile_init(struct BeelzebumonSpecial1Projectile *this,
                                                                         Fighter *owner, Fight *fight, VECTOR *pos,
                                                                         VECTOR *vel);
struct BeelzebumonSpecial1Flash *BeelzebumonSpecial1Flash_init(struct BeelzebumonSpecial1Flash *this, Fighter *fighter);
BeelzebumonSpecial3Hitbox *BeelzebumonSpecial3Hitbox_init(BeelzebumonSpecial3Hitbox *this, Fighter *fighter,
                                                          Fight *fight);
void func_800986C0(BeelzebumonSpecial3Hitbox *this);
struct Unk80098720 *func_80098720(struct Unk80098720 *this, Fighter *fighter, Vec3 *position);
struct BeelzebumonSpecial3Blast *BeelzebumonSpecial3Blast_init(struct BeelzebumonSpecial3Blast *this, Fighter *fighter,
                                                               Fight *fight, Vec3 *position, VECTOR *velocity);
extern const EntityVtableData BEELZEBUMON_SPECIAL3_EFFECT_VTABLE;
extern const EntityVtableData D_80069A04;
extern const EntityVtableData BEELZEBUMON_SPECIAL3_BLAST_VTABLE;
extern const EntityVtableData D_80069A54;
extern const EntityVtableData BEELZEBUMON_SPECIAL3_HITBOX_VTABLE;
extern const EntityVtableData BEELZEBUMON_SPECIAL2_HITBOX_VTABLE;
extern const EntityVtableData D_80069AF4;
extern const EntityVtableData BEELZEBUMON_SPECIAL1_HIT_FLASH_VTABLE;
extern const EntityVtableData BEELZEBUMON_THROW_EFFECT_VTABLE;
extern const FighterVtableData BEELZEBUMON_VTABLE;

/* Beelzebumon's class (CHARACTER_BEELZEBUMON). */
typedef struct Beelzebumon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 throwCooldown;
    /* 0x4A8 */ s32 throwTurned;
    /* 0x4AC */ s32 moveEnded; /* Beelzebumon_endMove sets it */
    /* 0x4B0 */ s32 airborneFrames; /* airborne frames before special 3 ends early */
} Beelzebumon;

/* Builds Beelzebumon: a Fighter with its own vtable. */
Beelzebumon *Beelzebumon_init(Beelzebumon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &BEELZEBUMON_VTABLE.entries.entity;
    this->throwCooldown = 0;
    return this;
}

/* Beelzebumon's destructor. */
void Beelzebumon_destroy(Entity *this, s32 flags) {
    this->vtable = &BEELZEBUMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Fighter's input step, then the throw cooldown counts down; while it runs and the clip is attack 1 or 2 it is set
 * back to 35. */
void Beelzebumon_handleInput(Beelzebumon *this, void *input) {
    s32 clip;

    Fighter_handleInput(this, input);
    if (this->throwCooldown != 0) {
        this->throwCooldown--;
        if (this->throwCooldown != 0) {
            clip = Fighter_getClip(&this->base);
            /* The match depends on the two tests being nested ifs: && folds them into one range test. */
            if (clip < FIGHTER_CLIP_ATTACK3) {
                if (clip >= FIGHTER_CLIP_ATTACK1) {
                    this->throwCooldown = 35;
                }
            }
        }
    }
}

/* Ends a move: sets moveEnded. */
void Beelzebumon_endMove(Beelzebumon *this) {
    this->moveEnded = 1;
}

/* Up attack: Fighter's, and at frame 4 a push forward by the attack's lungeX (Fighter_getParams) times the mass. */
void Beelzebumon_upAttack(Fighter *this, s32 frame) {
    Fighter_upAttack(this, frame);
    if (frame == 4) {
        s32 push = ((s64)Fighter_getParams(this)->attacks[4].lungeX * this->mass) >> 16;

        this->force.vx += push * Fighter_getFacing(this);
    }
}

static inline s32 mul16(s32 a, s32 b) {
    return ((s64)a * b) >> 16;
}

void Fighter_lockSteering(Fighter *this);
void Beelzebumon_spawnThrowEffect(Fighter *this, s32 angle);

/* Throw: Fighter's; until frame 2 stops while the throw cooldown runs; frame 0 holds the opponent (40), gives vertical
 * lift and horizontal push; later frames add gravity and brake horizontal velocity; until frame 15 spawns the throw
 * effect every tick; frame 20 sets the cooldown to 30. */
void Beelzebumon_throw(Beelzebumon *this, s32 frame) {
    Fighter *opponent;
    s32 facing;

    Fighter_lockSteering(&this->base);
    Fighter_throw(&this->base, frame);
    if (frame < 2 && this->throwCooldown != 0) {
        Fighter_stopActionClip(&this->base);
        return;
    }
    opponent = Fighter_getOpponent(&this->base);
    facing = Fighter_getFacing(&this->base);
    if (frame == 0) {
        this->base.invulnerableFrames = 15;
        Fighter_takeHit(opponent, 0x8C0000, (Vec3 *)&ZERO_VECTOR, 0);
        Fighter_hold(opponent, 40);
        this->throwTurned = 0;
        if (Fighter_getParams(opponent)->height < 0x80) {
            this->base.force.vx += mul16(this->base.mass, 0x2AA8) * facing;
        } else {
            this->base.force.vx += mul16(this->base.mass, 0x38E0) * facing;
        }
        this->base.force.vy -= ((s64)this->base.mass * 0x7FF8) >> 16;
    } else {
        this->base.force.vy += 0x1000;
        this->base.force.vx = ((s64)this->base.velocity.vx * -0x266) >> 12;
    }
    if (this->throwTurned == 0 && this->base.velocity.vy >= 0) {
        this->throwTurned = 1;
        if (facing > 0) {
            Fighter_faceLeft(&this->base, 0);
        } else {
            Fighter_faceRight(&this->base, 0);
        }
    }
    if (frame < 15) {
        Beelzebumon_spawnThrowEffect(&this->base, frame << 10);
    }
    if (frame == 20) {
        this->throwCooldown = 30;
    }
}

struct BeelzebumonThrowEffect *BeelzebumonThrowEffect_init(struct BeelzebumonThrowEffect *this, Fighter *fighter,
                                                           Vec3 *position, s32 facing, s32 angle);

/* Spawns the throw's effect 0x133 above the fighter, with its facing and angle. */
void Beelzebumon_spawnThrowEffect(Fighter *this, s32 angle) {
    Vec3 position;
    Entity *child;

    Fighter_getPosition(this, &position);
    position.vy -= 0x133;
    child = allocEntityMemory(0x40);
    if (child != NULL) {
        BeelzebumonThrowEffect_init(entityOperatorNewAt(0x40, child), this, &position, Fighter_getFacing(this), angle);
    }
    Fighter_addEntity(this, child);
}

void func_800955D4(Fighter *this, s32 duration);
void Beelzebumon_spawnSpecial1Projectile(Fighter *this);
void Beelzebumon_spawnSpecial1Particles(Fighter *this);
void Beelzebumon_spawnSpecial1Flash(Fighter *this);

/* Special move 1: Fighter's; the voice at frame 0, func_800955D4(16) at frame 4, Beelzebumon_spawnSpecial1Particles at
 * frame 7, the projectile and Beelzebumon_spawnSpecial1Flash at frame 12, a recoil back at frame 13 when there is floor
 * behind; from frame 14 the horizontal velocity is braked by a quarter, with dust until frame 16. */
void Beelzebumon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0xB3);
    }
    if (frame == 4) {
        func_800955D4(this, 16);
    }
    if (frame == 7) {
        Beelzebumon_spawnSpecial1Particles(this);
    }
    if (frame == 12) {
        Beelzebumon_spawnSpecial1Projectile(this);
        Beelzebumon_spawnSpecial1Flash(this);
    }
    if (frame == 13 && Fighter_hasFloorAhead(this, -0x100) == 1) {
        s32 push = ((s64)this->mass * 0x238C) >> 16;

        this->force.vx -= push * Fighter_getFacing(this);
    }
    if (frame >= 14) {
        this->force.vx = ((s64)this->velocity.vx * -0x400) >> 12;
        if (frame < 17) {
            Fighter_spawnDust(this, 1, 0x60, 2);
        }
    }
}

/* Special move 1 in the air: Fighter's; the voice at frame 0, func_800955D4(16) at frame 5,
 * Beelzebumon_spawnSpecial1Particles at frame 9, the projectile and Beelzebumon_spawnSpecial1Flash at frame 14; until
 * then the horizontal velocity loses a sixteenth a frame and a fall is braked; a recoil back at frame 15, then the
 * horizontal velocity is braked by a fifth. */
void Beelzebumon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0xB3);
    }
    if (frame == 5) {
        func_800955D4(this, 16);
    }
    if (frame == 9) {
        Beelzebumon_spawnSpecial1Particles(this);
    }
    if (frame == 14) {
        Beelzebumon_spawnSpecial1Projectile(this);
        Beelzebumon_spawnSpecial1Flash(this);
    }
    if (frame < 15) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
    if (frame == 15) {
        s32 push = ((s64)this->mass * 0x38E0) >> 16;

        this->force.vx -= push * Fighter_getFacing(this);
    }
    if (frame >= 16) {
        this->force.vx = ((s64)this->velocity.vx * -0x333) >> 12;
    }
}

/* Creates func_800971E0's entity (0x30 bytes) for the character with duration, and hands it to
 * Fighter_addEntity. */
void func_800955D4(Fighter *this, s32 duration) {
    Fight *fight = Fighter_getScene(this);
    Entity *child = allocEntityMemory(0x30);

    if (child != NULL) {
        func_800971E0(entityOperatorNewAt(0x30, child), this, duration, fight);
    }
    Fighter_addEntity(this, child);
}

/* where the special move 1's projectile starts from the fighter's point 6 (Beelzebumon_spawnSpecial1Projectile) */
const VECTOR BEELZEBUMON_SPECIAL1_PROJECTILE_OFFSET = { 0, 0x4C, 0, 0 };

/* Fires the special move 1's projectile from the fighter's point 6 moved by BEELZEBUMON_SPECIAL1_PROJECTILE_OFFSET, 192
 * a frame forward, with its sound. */
void Beelzebumon_spawnSpecial1Projectile(Fighter *this) {
    VECTOR pos;
    VECTOR vel;
    Fight *fight;
    Entity *child;

    Fighter_getNodePosition(this, &pos, 6, &BEELZEBUMON_SPECIAL1_PROJECTILE_OFFSET);
    vel.vx = Fighter_getFacing(this) * 192;
    vel.vy = 0;
    vel.vz = 0;
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0x15C);
    if (child != NULL) {
        BeelzebumonSpecial1Projectile_init(entityOperatorNewAt(0x15C, child), this, fight, &pos, &vel);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0xAE);
}

Entity *BeelzebumonSpecial1Particle_init(void *this, Fighter *fighter, VECTOR *pos, s32 angle);

/* where the special move 1's particles start from the fighter's point 6 (Beelzebumon_spawnSpecial1Particles) */
const VECTOR BEELZEBUMON_SPECIAL1_PARTICLE_OFFSET = { 0, 0xE6, 0x80, 0 };

/* Spawns six special move 1 particles (0x58 bytes) at the owner's point 6 moved by
 * BEELZEBUMON_SPECIAL1_PARTICLE_OFFSET, with angles (4096ths: the particle masks it with 0xFFF) 0x100 apart from 0x100,
 * or from 0xA00 when the character faces left. */
void Beelzebumon_spawnSpecial1Particles(Fighter *this) {
    VECTOR pos;
    Entity *child;
    s32 angle;
    s32 i;

    Fighter_getNodePosition(this, &pos, 6, &BEELZEBUMON_SPECIAL1_PARTICLE_OFFSET);
    angle = Fighter_getFacing(this) > 0 ? 0x100 : 0xA00;
    for (i = 5; i >= 0; i--) {
        child = allocEntityMemory(0x58);
        if (child != NULL) {
            BeelzebumonSpecial1Particle_init(entityOperatorNewAt(0x58, child), this, &pos, angle);
        }
        Fighter_addEntity(this, child);
        angle += 0x100;
    }
}

/* Creates the special move 1's flash (0x5C bytes) with g++'s new, and hands it to Fighter_addEntity. */
void Beelzebumon_spawnSpecial1Flash(Fighter *this) {
    Entity *child = allocEntityMemory(0x5C);

    if (child != NULL) {
        BeelzebumonSpecial1Flash_init(entityOperatorNewAt(0x5C, child), this);
    }
    Fighter_addEntity(this, child);
}

void Beelzebumon_spawnSpecial2Hitbox(Fighter *this);
void Beelzebumon_spawnSpecial2Particle(Fighter *this);
struct BeelzebumonSpecial2Particle *BeelzebumonSpecial2Particle_init(struct BeelzebumonSpecial2Particle *this,
                                                                     Fighter *fighter, VECTOR *pos, VECTOR *vel,
                                                                     s32 angle);

/* Special move 2: Fighter's, with the voice at frame 0, the hitbox at frame 7 and 20 particles at frame 14. */
void Beelzebumon_special2(Fighter *this, s32 frame) {
    s32 i;

    Fighter_special2(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0xB4);
    }
    if (frame == 7) {
        Beelzebumon_spawnSpecial2Hitbox(this);
    }
    if (frame == 14) {
        for (i = 0; i < 20; i++) {
            Beelzebumon_spawnSpecial2Particle(this);
        }
    }
}

/* Spawns the special move 2's hitbox toward the fighter's facing, with its sound. */
void Beelzebumon_spawnSpecial2Hitbox(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    Entity *child = allocEntityMemory(0xA4);

    if (child != NULL) {
        BeelzebumonSpecial2Hitbox_init(entityOperatorNewAt(0xA4, child), this, fight, Fighter_getFacing(this));
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0xAF);
}

/* Spawns one of the special move 2's particles 0x180 to 0x27F from the fighter (0x140 lower, at z 0), at a random
 * angle within a quarter turn from 0x380 (from 0x880 when it faces left), moving outward at 1/256 of the unit. */
void Beelzebumon_spawnSpecial2Particle(Fighter *this) {
    VECTOR position;
    VECTOR velocity;
    Fight *fight;
    Entity *child;
    u32 spread;
    s32 angle;
    s32 distance;
    s16 sin;
    s16 cos;

    fight = Fighter_getScene(this);
    spread = mersenneTwisterGenerate(&fight->random);
    if (Fighter_getFacing(this) > 0) {
        angle = (spread & 0x3FF) + 0x380;
    } else {
        angle = ((spread & 0x3FF) + 0x880) & 0xFFF;
    }
    distance = (mersenneTwisterGenerate(&fight->random) & 0xFF) + 0x180;
    sin = COS_SIN_TABLE[angle].sin;
    cos = COS_SIN_TABLE[angle].cos;
    Fighter_getPosition(this, (Vec3 *)&position);
    position.vx += (distance * sin) >> 12;
    position.vy += ((distance * cos) >> 12) - 0x140;
    position.vz = 0;
    velocity.vx = sin >> 8;
    velocity.vy = cos >> 8;
    velocity.vz = 0;
    child = allocEntityMemory(0x5C);
    if (child != NULL) {
        BeelzebumonSpecial2Particle_init(entityOperatorNewAt(0x5C, child), this, &position, &velocity, angle);
    }
    Fighter_addEntity(this, child);
}

void Beelzebumon_spawnSpecial3Effect(Fighter *this);
void Beelzebumon_keepOpponentInRange(Fighter *this);
void Beelzebumon_spawnSpecial3Hitbox(Fighter *this);
void func_800955D4(Fighter *this, s32 arg1);
void Beelzebumon_spawnSpecial3Blast(Fighter *this);

/* Special move 3: Fighter's, consumes 0x10000 gauge and plays voice 0xB5 at frame 0, spawns 3 effects and calls
 * Beelzebumon_keepOpponentInRange while frame < 40, spawns Beelzebumon_spawnSpecial3Hitbox at frame 10 and
 * func_800955D4(16) at frame 40, cancels if airborne for 4 frames before frame 44, spawns
 * Beelzebumon_spawnSpecial3Blast at frame 44, recoils at frame 47, and brakes with dust from frame 48. */
void Beelzebumon_special3(Beelzebumon *this, s32 frame) {
    Fighter_special3(&this->base, frame);
    if (frame == 0) {
        this->base.invulnerableFrames = 10;
        this->moveEnded = 0;
        this->airborneFrames = 0;
        Fighter_addGauge(&this->base, -0x10000);
        Fighter_playVoice(&this->base, 0xB5);
    }
    if (frame < 0x28) {
        Beelzebumon_spawnSpecial3Effect(&this->base);
        Beelzebumon_spawnSpecial3Effect(&this->base);
        Beelzebumon_spawnSpecial3Effect(&this->base);
        Beelzebumon_keepOpponentInRange(&this->base);
    }
    if (frame == 10) {
        Beelzebumon_spawnSpecial3Hitbox(&this->base);
    }
    if (frame == 0x28) {
        func_800955D4(&this->base, 0x10);
    }
    if (frame < 0x2C) {
        if (Fighter_isOnGround(&this->base)) {
            this->airborneFrames = 0;
        } else {
            this->airborneFrames++;
        }
        if (this->airborneFrames >= 4) {
            this->moveEnded = 1;
            Fighter_stopActionClip(&this->base);
            return;
        }
    }
    if (frame == 0x2C) {
        Beelzebumon_spawnSpecial3Blast(&this->base);
    }
    if (frame == 0x2F) {
        s32 x = ((s64)this->base.mass * 0xB1BC) >> 16;

        this->base.force.vx -= x * Fighter_getFacing(&this->base);
    }
    if (frame >= 0x30) {
        this->base.force.vx = ((s64)this->base.velocity.vx * -0x800) >> 12;
        if (frame < 0x35) {
            Fighter_spawnDust(&this->base, 1, 0x80, 2);
        }
    }
}

/* Creates the special move 3's hitbox (0xB4 bytes) with g++'s new, for this one and its
 * Fighter_getScene object, and hands it to Fighter_addEntity. */
void Beelzebumon_spawnSpecial3Hitbox(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    Entity *child = allocEntityMemory(0xB4);

    if (child != NULL) {
        BeelzebumonSpecial3Hitbox_init(entityOperatorNewAt(0xB4, child), this, fight);
    }
    Fighter_addEntity(this, child);
}

/* Spawns the special move 3's blast 384 ahead of and 0x140 above the character, with velocity (192
 * forward, 0, 0), then plays sound 0xB0. */
void Beelzebumon_spawnSpecial3Blast(Fighter *this) {
    s32 facing = Fighter_getFacing(this);
    Fight *fight;
    Vec3 position;
    VECTOR velocity;
    Entity *child;

    Fighter_getPosition(this, &position);
    velocity.vx = facing * 192;
    velocity.vy = 0;
    velocity.vz = 0;
    position.vx += facing * 384;
    position.vy -= 0x140;
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0xC8);
    if (child != NULL) {
        BeelzebumonSpecial3Blast_init(entityOperatorNewAt(0xC8, child), this, fight, &position, &velocity);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0xB0);
}

struct BeelzebumonSpecial3Effect *BeelzebumonSpecial3Effect_init(struct BeelzebumonSpecial3Effect *this,
                                                                 Fighter *fighter, Fight *fight, Vec3 *position,
                                                                 Vec3 *velocity);

/* Spawns a special move 3 effect 0x800 to 0x9FF ahead of the character's top and up to 0x400 above or below it,
 * flying back at 192 a frame and a sixteenth of that height toward the top. */
void Beelzebumon_spawnSpecial3Effect(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    s32 facing = Fighter_getFacing(this);
    Vec3 position;
    Vec3 velocity;
    s32 offset;
    Entity *child;

    /* The match depends on one offset variable for both random draws */
    Fighter_getTopPosition(this, &position);
    offset = (mersenneTwisterGenerate(&fight->random) & 0x1FF) + 0x800;
    position.vx += offset * facing;
    offset = (mersenneTwisterGenerate(&fight->random) & 0x7FF) - 0x400;
    velocity.vx = -(facing * 192);
    velocity.vy = -offset >> 4;
    velocity.vz = 0;
    position.vy += offset;
    child = allocEntityMemory(0x58);
    if (child != NULL) {
        BeelzebumonSpecial3Effect_init(entityOperatorNewAt(0x58, child), this, fight, &position, &velocity);
    }
    Fighter_addEntity(this, child);
}

/* Pushes the character Fighter_findOpponentInCone finds (AXIS_Z, 0x640000, 0x238) along x by 0x1000 (0x400 when its
 * Fighter_getClip is not 0): toward this one when it is 0x221..0x9FF ahead, away from it when 1..0x1E0 ahead,
 * both within 0x57F up or down. */
void Beelzebumon_keepOpponentInRange(Fighter *this) {
    Fighter *target;
    Vec3 position;
    Vec3 targetPosition;
    s32 dx, dy;
    s32 ahead;
    s32 push;

    target = Fighter_findOpponentInCone(this, &AXIS_Z, 0x640000, 0x238);
    if (target != NULL) {
        Fighter_getPosition(this, &position);
        Fighter_getPosition(target, &targetPosition);
        dx = targetPosition.vx - position.vx;
        dy = targetPosition.vy - position.vy;
        ahead = dx * Fighter_getFacing(this);
        if (Fighter_getClip(target) == 0) {
            push = 0x1000;
        } else {
            push = 0x400;
        }
        if (dy >= -0x57F && dy <= 0x57F) {
            if (ahead >= 0x221 && ahead <= 0x9FF) {
                if (dx > 0) {
                    target->force.vx -= push;
                } else {
                    target->force.vx += push;
                }
            } else if (ahead >= 1 && ahead <= 0x1E0) {
                if (dx > 0) {
                    target->force.vx += push;
                } else {
                    target->force.vx -= push;
                }
            }
        }
    }
}

/* The throw's effect (0x40 bytes) at a position: 0x34 drops by 15 at each of its three ticks. */
typedef struct BeelzebumonThrowEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Vec3 position;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 facing; /* Fighter_getFacing of the character */
    /* 0x30 */ s32 angle;
    /* 0x34 */ s32 shade; /* 60, less 15 at each tick */
    /* 0x38 */ s32 ticks;  /* ticks so far */
    /* 0x3C */ s16 vramY;  /* Fighter_getVramY of the character */
} BeelzebumonThrowEffect;

/* Builds the throw's effect for fighter at position, with its facing and angle. */
BeelzebumonThrowEffect *BeelzebumonThrowEffect_init(BeelzebumonThrowEffect *this, Fighter *fighter, Vec3 *position,
                                                    s32 facing, s32 angle) {
    s32 vx, vy, vz;

    entityInit(&this->entity, 0);
    this->entity.vtable = &BEELZEBUMON_THROW_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    vx = position->vx;
    vy = position->vy;
    vz = position->vz;
    this->facing = facing;
    this->shade = 60;
    this->ticks = 0;
    this->position.vx = vx;
    this->position.vy = vy;
    this->position.vz = vz;
    this->angle = angle;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The throw effect's destructor. */
void BeelzebumonThrowEffect_destroy(Entity *this, s32 flags) {
    this->vtable = &BEELZEBUMON_THROW_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Takes 15 off 0x34 at each of its 3 ticks, then deletes itself. The match depends on the unit's
 * -fno-cse-follow-jumps (Makefile): the else block reloads 0x38. */
void BeelzebumonThrowEffect_tick(BeelzebumonThrowEffect *this, s32 arg) {
    if (this->ticks >= 3) {
        entityDelete(&this->entity);
    } else {
        this->shade -= 15;
        this->ticks++;
    }
}

extern const MATRIX D_800108B4;

void BeelzebumonThrowEffect_draw(BeelzebumonThrowEffect *this, Camera *camera) {
    MATRIX mat;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    s32 color;
    u16 vramY;
    s32 neg;
    s32 pos;

    ot = camera->ot.slots;
    zShift = camera->zShift;

    mat = D_800108B4;
    matrixTranslate(&mat, this->position.vx, this->position.vy, this->position.vz);
    matrixRotateZ(&mat, this->angle);
    setModelMatrix(&mat);

    neg = -0x199;
    pos = 0x199;

    corners[0].vy = corners[1].vy = neg;
    corners[2].vy = corners[3].vy = pos;
    corners[2].vz = 0;
    corners[0].vz = 0;
    corners[3].vz = 0;
    corners[1].vz = 0;

    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];

    ((u8 *)&shape.uv0)[0] = ((u8 *)&shape.uv2)[0] = 0xA0;
    ((u8 *)&shape.uv1)[0] = ((u8 *)&shape.uv3)[0] = 0xDF;
    ((u8 *)&shape.uv0)[1] = ((u8 *)&shape.uv1)[1] = 0x20;
    ((u8 *)&shape.uv2)[1] = ((u8 *)&shape.uv3)[1] = 0x5F;

    corners[0].vx = (corners[2].vx = this->facing * neg);

    shape.flags = 0xB;

    color = this->shade;
    shape.color = color | (color << 8) | (color << 16);

    vramY = this->vramY;
    shape.clut = ((vramY + 0x79) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);

    corners[1].vx = (corners[3].vx = this->facing * pos);

    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

/* One of the four slots at 0xCC of BeelzebumonSpecial1Projectile (BeelzebumonSpecial1Projectile_tick moves them,
 * BeelzebumonSpecial1Projectile_draw draws them). */
typedef struct BeelzebumonSpecial1ProjectileSlot {
    /* 0x00 */ s16 inUse;
    /* 0x02 */ u16 age;    /* frames; the slot is freed at 4 and draws texture cell age */
    /* 0x04 */ Vec3 offset; /* from the projectile's position */
    /* 0x10 */ s32 unk10;
    /* 0x14 */ Vec3 velocity; /* added to the offset every frame */
    /* 0x20 */ s32 unk20;
} BeelzebumonSpecial1ProjectileSlot;

/* The special move 1's projectile (0x15C bytes, a Projectile) with its owner, the fight and four slots. */
typedef struct BeelzebumonSpecial1Projectile {
    /* 0x00 */ Projectile base;
    /* 0xC0 */ Fighter *owner;
    /* 0xC4 */ Fight *fight;
    /* 0xC8 */ s32 frame; /* 0..2, the texture cell of the projectile */
    /* 0xCC */ BeelzebumonSpecial1ProjectileSlot slots[4];
} BeelzebumonSpecial1Projectile;

extern const EntityVtableData BEELZEBUMON_SPECIAL1_PROJECTILE_VTABLE;
extern const VtableEntry BEELZEBUMON_SPECIAL1_PROJECTILE_HIT_VTABLE[];

/* Builds the special move 1's projectile: Projectile_init (size 0x80, hit 0x4A82800, 0x1000, 3), its vtables, the owner
 * and the fight, and frees the four slots. */
BeelzebumonSpecial1Projectile *BeelzebumonSpecial1Projectile_init(BeelzebumonSpecial1Projectile *this, Fighter *owner,
                                                                  Fight *fight, VECTOR *pos, VECTOR *vel) {
    s32 i;

    Projectile_init(&this->base, owner, (Vec3 *)pos, (Vec3 *)vel, 0x80, 0x4A82800, 0x1000, 3);
    this->base.parts.base.vtable = BEELZEBUMON_SPECIAL1_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &BEELZEBUMON_SPECIAL1_PROJECTILE_VTABLE.entries;
    this->owner = owner;
    this->fight = fight;
    this->frame = 0;
    for (i = 3; i >= 0; i--) {
        this->slots[i].inUse = 0;
    }
    return this;
}

/* Moves the special move 1's projectile: its slots advance by velocity; on odd frames while alive,
 * spawns a slot with random velocity offset by direction; advances the frame and calls Projectile_tick. */
void BeelzebumonSpecial1Projectile_tick(BeelzebumonSpecial1Projectile *this, s32 arg) {
    BeelzebumonSpecial1Projectile *p;
    s32 i;
    s32 dir;
    s32 x, y, z;

    p = this;
    for (i = 3; i >= 0; i--, p = (BeelzebumonSpecial1Projectile *)((u8 *)p + 0x24)) {
        if (p->slots[0].inUse != 0) {
            p->slots[0].age++;
            if ((s16)p->slots[0].age >= 4) {
                p->slots[0].inUse = 0;
            } else {
                x = p->slots[0].offset.vx;
                y = p->slots[0].offset.vy;
                x += p->slots[0].velocity.vx;
                z = p->slots[0].offset.vz;
                y += p->slots[0].velocity.vy;
                p->slots[0].offset.vx = x;
                p->slots[0].offset.vy = y;
                z += p->slots[0].velocity.vz;
                p->slots[0].offset.vz = z;
            }
        }
    }
    if (this->base.age > 0 && (this->base.age & 1)) {
        if (this->base.velocity.vx > 0) {
            dir = 1;
        } else {
            dir = -1;
        }
        for (i = 0; i < 4; i++) {
            if (this->slots[i].inUse == 0) {
                this->slots[i].inUse = 1;
                this->slots[i].age = 0;
                this->slots[i].offset.vx = ((mersenneTwisterGenerate(&this->fight->random) & 0x1F) - 0x60) + dir;
                this->slots[i].offset.vy = (mersenneTwisterGenerate(&this->fight->random) & 0x1F) - 0x10;
                this->slots[i].offset.vz = 0;
                this->slots[i].velocity.vx = ((mersenneTwisterGenerate(&this->fight->random) & 0x1F) - 0x60) * dir;
                this->slots[i].velocity.vy = (mersenneTwisterGenerate(&this->fight->random) & 0x1F) - 0x10;
                this->slots[i].velocity.vz = 0;
                break;
            }
        }
    }
    this->frame++;
    if (this->frame >= 3) {
        this->frame = 0;
    }
    Projectile_tick(&this->base, arg);
}
void BeelzebumonSpecial1Projectile_spawnHitFlash(BeelzebumonSpecial1Projectile *this);

/* On a hit: Hit_apply; when it struck a fighter, BeelzebumonSpecial1Projectile_spawnHitFlash's flash unless the fighter
 * guards, and the projectile's hit spark; else its burst (4); then deletes itself. */
void BeelzebumonSpecial1Projectile_hit(BeelzebumonSpecial1Projectile *this, CollisionSphere *sum) {
    Entity *target;

    Hit_apply(&this->base.parts.base, sum);
    target = getHitFighter(sum);
    if (target != NULL) {
        if (Fighter_isGuarding((Fighter *)target) == 0) {
            BeelzebumonSpecial1Projectile_spawnHitFlash(this);
        }
        Projectile_spawnHitSpark(&this->base, target);
    } else {
        Projectile_spawnBurst(&this->base, 4);
    }
    entityDelete(&this->base.parts.entity);
}

/* Draws the special move 1's projectile: a square of half side 1.5 * radius around its position (texture cell by
 * frame, 0x20 texels apart), the same square at the radius with the cell at (0x50, 0x80), then each slot in use as
 * a square of half side 0x80 at its offset from the position (cell by its age), without blending. */
void BeelzebumonSpecial1Projectile_draw(BeelzebumonSpecial1Projectile *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR position;
    VECTOR slotPosition;
    PolyFT4Shape shape;
    SVECTOR corners[4];
    u_long *ot;
    s32 zShift;
    u8 *packet;
    s32 size;
    s32 u;
    u16 vramY;
    BeelzebumonSpecial1Projectile *p;
    s32 i;
    s32 x, y, z;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];

    size = this->base.radius + (this->base.radius >> 1);
    u = (((u8)this->frame << 5) + 0x40) & 0xFF;
    position = *(VECTOR *)&this->base.position;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    corners[0].vx = corners[2].vx = position.vx - size;
    corners[1].vx = corners[3].vx = position.vx + size;
    corners[0].vy = corners[1].vy = position.vy - size;
    corners[2].vy = corners[3].vy = position.vy + size;
    vramY = this->base.vramY;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xE0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xFF;
    shape.color = 0x808080;
    shape.clut = getClut(0x1C0, vramY + 0xEE);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = 9;
    packet = buildPolyFT4(&shape, packet, ot, zShift);

    size = this->base.radius;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x50;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x6F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.color = 0x808080;
    shape.clut = getClut(0x1C0, vramY + 0xFD);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    corners[0].vx = corners[2].vx = position.vx - size;
    corners[1].vx = corners[3].vx = position.vx + size;
    corners[0].vy = corners[1].vy = position.vy - size;
    corners[2].vy = corners[3].vy = position.vy + size;
    shape.flags = (shape.flags & ~3) | 9;
    packet = buildPolyFT4(&shape, packet, ot, zShift);

    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.color = 0x808080;
    shape.clut = getClut(0x1C0, vramY + 0xFC);
    shape.tpage = getTPage(0, 0, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 8;
    /* The match depends on walking `this` itself one slot at a time, as BeelzebumonSpecial1Projectile_tick does. */
    for (i = 0, p = this; i < 4; i++, p = (BeelzebumonSpecial1Projectile *)((u8 *)p + 0x24)) {
        if (p->slots[0].inUse != 0) {
            u = (((u8)p->slots[0].age << 5) + 0x70) & 0xFF;
            /* The match depends on reading the position whole before adding the offset. */
            x = position.vx;
            y = position.vy;
            z = position.vz;
            slotPosition.vx = x + p->slots[0].offset.vx;
            slotPosition.vy = y + p->slots[0].offset.vy;
            slotPosition.vz = z + p->slots[0].offset.vz;
            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
            corners[0].vx = corners[2].vx = slotPosition.vx - 0x80;
            corners[1].vx = corners[3].vx = slotPosition.vx + 0x80;
            corners[0].vy = corners[1].vy = slotPosition.vy - 0x80;
            corners[2].vy = corners[3].vy = slotPosition.vy + 0x80;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

struct BeelzebumonSpecial1HitFlash *BeelzebumonSpecial1HitFlash_init(struct BeelzebumonSpecial1HitFlash *this,
                                                                     Fighter *fighter);

/* Spawns the hit flash for the owner, as a sibling. */
void BeelzebumonSpecial1Projectile_spawnHitFlash(BeelzebumonSpecial1Projectile *this) {
    Entity *child = allocEntityMemory(0x40);

    if (child != NULL) {
        BeelzebumonSpecial1HitFlash_init(entityOperatorNewAt(0x40, child), this->owner);
    }
    entityAddSibling(&this->base.parts.entity, child);
}

/* The special move 1's hit flash (0x40 bytes, BeelzebumonSpecial1Projectile_spawnHitFlash spawns it): it follows the
 * opponent's top (Fighter_getTopPosition of Fighter_getOpponent) for 11 frames, cycling its cell through 0..2. */
typedef struct BeelzebumonSpecial1HitFlash {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Vec3 position; /* the opponent's top (Fighter_getTopPosition of Fighter_getOpponent) */
    /* 0x28 */ s32 unk28;
    /* 0x2C */ u32 color;     /* 0xC0C0C0 */
    /* 0x30 */ s32 size;     /* 0xB3 */
    /* 0x34 */ s32 angle;
    /* 0x38 */ u16 cell;     /* cycles 0, 1, 2 */
    /* 0x3A */ s16 vramY;     /* Fighter_getVramY of the character */
    /* 0x3C */ s32 frames;
} BeelzebumonSpecial1HitFlash;

/* Constructs the special move 1's hit flash for a character. */
BeelzebumonSpecial1HitFlash *BeelzebumonSpecial1HitFlash_init(BeelzebumonSpecial1HitFlash *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &BEELZEBUMON_SPECIAL1_HIT_FLASH_VTABLE.entries;
    this->fighter = fighter;
    this->color = 0xC0C0C0;
    this->size = 0xB3;
    this->angle = 0;
    this->cell = 0;
    this->vramY = Fighter_getVramY(fighter);
    this->frames = 0;
    return this;
}

/* The special move 1's hit flash's destructor. */
void BeelzebumonSpecial1HitFlash_destroy(Entity *this, s32 flags) {
    this->vtable = &BEELZEBUMON_SPECIAL1_HIT_FLASH_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 1's hit flash's tick: follows the opponent's top (Fighter_getTopPosition of Fighter_getOpponent);
 * after 11 frames it deletes itself, before that the cell cycles 0..2. */
void BeelzebumonSpecial1HitFlash_tick(BeelzebumonSpecial1HitFlash *this) {
    Fighter_getTopPosition(Fighter_getOpponent(this->fighter), &this->position);
    if (this->frames > 10) {
        entityDelete(&this->entity);
    } else {
        if (++this->cell >= 3) {
            this->cell = 0;
        }
        this->frames++;
    }
}

extern const MATRIX D_800108B4;

void BeelzebumonSpecial1HitFlash_draw(BeelzebumonSpecial1HitFlash *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    MATRIX m;
    u_long *ot;
    s32 size;
    s32 u;
    u16 vramY;
    s32 color;

    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv1)[1] = 0xE0;
    UV_BYTES(shape.uv0)[1] = 0xE0;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    UV_BYTES(shape.uv3)[1] = 0xFF;
    UV_BYTES(shape.uv2)[1] = 0xFF;
    shape.flags = 9;
    size = this->size;
    u = (((u8)this->cell << 5) + 0x40) & 0xFF;
    corners[0].vx = corners[2].vx = -size;
    corners[1].vx = corners[3].vx = size;
    corners[0].vy = corners[1].vy = -size;
    corners[2].vy = corners[3].vy = size;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    vramY = this->vramY;
    color = this->color;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    shape.color = color;
    shape.clut = getClut(0x1C0, vramY + 0xEE);
    ot = camera->ot.slots;
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    m = D_800108B4;
    matrixTranslate(&m, this->position.vx, this->position.vy, this->position.vz);
    matrixRotateZ(&m, this->angle);
    setModelMatrix(&m);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift + 1);
}

extern const EntityVtableData BEELZEBUMON_SPECIAL1_PARTICLE_VTABLE;

static inline s16 getCosInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].cos;
}

static inline s16 getSinInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* Constructs the special move 1's particle (0x58 bytes): a Particle with frame 9, size 25,
 * moving according to the given angle at speed 0x280. */
Entity *BeelzebumonSpecial1Particle_init(void *this, Fighter *fighter, VECTOR *pos, s32 angle) {
    Particle *p = (Particle *)this;
    s32 speed = 0x280;
    s16 sin, cos;

    Particle_initById(p, 9, pos, &ZERO_VECTOR, 25, 0, 0);
    p->entity.vtable = &BEELZEBUMON_SPECIAL1_PARTICLE_VTABLE.entries;

    angle &= 0xFFF;
    sin = getSinInline(angle);
    cos = getCosInline(angle);

    p->sprite.position.vx += (sin * speed) >> 12;
    p->sprite.position.vy += (cos * speed) >> 12;

    p->velocity.vx = -(sin >> 5);
    p->velocity.vy = -(cos >> 5);

    return &p->entity;
}

/* The special move 1's particle's tick: moves by the vector at 0x44 in color 0xA02828 for 5 frames,
 * then deletes itself (Particle).
 * The match depends on the unit's -fno-cse-follow-jumps (Makefile): the else block reloads 0x54,
 * and on the position read before any of it is stored. */
void BeelzebumonSpecial1Particle_tick(Particle *this) {
    if (this->age > 4) {
        entityDelete(&this->entity);
    } else {
        s32 x = this->sprite.position.vx;
        s32 y = this->sprite.position.vy;
        s32 z = this->sprite.position.vz;

        this->sprite.color = 0xA02828;
        x += this->velocity.vx;
        y += this->velocity.vy;
        z += this->velocity.vz;
        this->sprite.position.vx = x;
        this->sprite.position.vy = y;
        this->sprite.position.vz = z;
        this->age++;
    }
}

/* The special move 1's particle's draw: the sprite in the camera as a square of side 2 * size around its position, with
 * buildPolyFT4. The match depends on taking the camera as the s32 the vtable passes and casting it in a local
 * (BeelzebumonSpecial1Flash_draw). */
void BeelzebumonSpecial1Particle_draw(Particle *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    shape.flags = 0;
    size = this->sprite.size;
    corners[0].vx = corners[2].vx = this->sprite.position.vx - size;
    corners[1].vx = corners[3].vx = this->sprite.position.vx + size;
    corners[0].vy = corners[1].vy = this->sprite.position.vy - size;
    corners[2].vy = corners[3].vy = this->sprite.position.vy + size;
    corners[0].vz = corners[2].vz = corners[1].vz = corners[3].vz = this->sprite.position.vz;
    Particle_buildShape(this, &shape, corners);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
}

/* The special move 1's muzzle flash (0x5C bytes, Beelzebumon_spawnSpecial1Flash spawns it): a Particle at the
 * character's point 6 moved by BEELZEBUMON_SPECIAL1_FLASH_OFFSET, with the character's facing. */
typedef struct BeelzebumonSpecial1Flash {
    /* 0x00 */ Particle base;
    /* 0x58 */ s32 facing; /* Fighter_getFacing of the character */
} BeelzebumonSpecial1Flash;

extern const EntityVtableData BEELZEBUMON_SPECIAL1_FLASH_VTABLE;

/* the flash's sprite strip: one 32 by 32 cell at (0x80, 0x20) */
const SpriteAnimRow BEELZEBUMON_SPECIAL1_FLASH_ANIM = { 0x80, 0x20, 32, 32, 32, 1, 0xF, 0x1E9C, 0x27 };
/* where the flash appears from the fighter's point 6 */
const VECTOR BEELZEBUMON_SPECIAL1_FLASH_OFFSET = { 0, 0x100, 0x19, 0 };

/* Constructs the flash for a character: Particle_init with frame BEELZEBUMON_SPECIAL1_FLASH_ANIM, no motion, size
 * 0x33, color 0x646464 and the character's 0x440 (Fighter_getVramY) as flags. */
BeelzebumonSpecial1Flash *BeelzebumonSpecial1Flash_init(BeelzebumonSpecial1Flash *this, Fighter *fighter) {
    Particle_init(&this->base, &BEELZEBUMON_SPECIAL1_FLASH_ANIM, &ZERO_VECTOR, &ZERO_VECTOR, 0x33, 0x646464,
                  Fighter_getVramY(fighter));
    this->base.entity.vtable = &BEELZEBUMON_SPECIAL1_FLASH_VTABLE.entries;
    Fighter_getNodePosition(fighter, &this->base.sprite.position, 6, &BEELZEBUMON_SPECIAL1_FLASH_OFFSET);
    this->facing = Fighter_getFacing(fighter);
    return this;
}

/* The special move 1's flash's tick (over Particle_tick): after 5 steps it deletes itself, before that its color
 * darkens with unk54 and the sprite grows by 0x33, then the base tick. The match depends on the unit's
 * -fno-cse-follow-jumps (Makefile): the else block reloads 0x54. */
void BeelzebumonSpecial1Flash_tick(BeelzebumonSpecial1Flash *this, s32 arg) {
    s32 level;
    s32 low;

    if (this->base.age >= 5) {
        entityDelete(&this->base.entity);
    } else {
        level = 100 - this->base.age * 20;
        low = level >> 2;
        this->base.sprite.color = low | (low << 8) | (level << 16);
        this->base.sprite.size += 0x33;
        Particle_tick(&this->base, arg);
    }
}

/* The special move 1's flash's draw: the sprite in the camera as a rectangle of half width size / 2 and half height
 * size around its position, mirrored by the character's facing, with buildPolyFT4. The match depends on taking the
 * camera as the s32 the vtable passes and casting it in a local: with a Camera * param, the ot load sinks to the call
 * and the camera and ot registers swap. */
void BeelzebumonSpecial1Flash_draw(BeelzebumonSpecial1Flash *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR pos;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;
    s32 halfWidth;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    pos = this->base.sprite.position;
    size = this->base.sprite.size;
    halfWidth = (size >> 1) * this->facing;
    corners[0].vx = corners[2].vx = pos.vx - halfWidth;
    corners[1].vx = corners[3].vx = pos.vx + halfWidth;
    corners[0].vy = corners[1].vy = pos.vy - size;
    corners[2].vy = corners[3].vy = pos.vy + size;
    corners[0].vz = corners[2].vz = corners[1].vz = corners[3].vz = pos.vz;
    shape.flags = 0;
    Particle_buildShape(&this->base, &shape, corners);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
}

/* The entity class of virtual table D_80069AF4 (constructor func_800971E0). */
typedef struct Unk800971E0 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ s32 cell;  /* the strip cell drawn, 0..2 */
    /* 0x20 */ s32 angle; /* where the quads start between the node points, 0x1000 = the whole way */
    /* 0x24 */ s32 duration;
    /* 0x28 */ s32 frames;
    /* 0x2C */ s16 vramY; /* Fighter_getVramY of the character */
} Unk800971E0;

/* Constructs the entity of virtual table D_80069AF4 for fighter with duration (fight, which its spawner passes, is
 * not read). */
Unk800971E0 *func_800971E0(Unk800971E0 *this, Fighter *fighter, s32 duration, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_80069AF4.entries;
    this->fighter = fighter;
    this->cell = 0;
    this->angle = 0;
    /* The match depends on storing duration after frames (it fills the call's delay slot). */
    this->frames = 0;
    this->duration = duration;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The destructor of the entity class of vtable D_80069AF4, which func_800971E0 installs. */
void func_80097250(Entity *this, s32 flags) {
    this->vtable = &D_80069AF4.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Unk800971E0's tick: once frames counts past duration it deletes itself; before that the cell cycles 0..2, the
 * angle falls by 0x180 and frames counts up. */
void func_800972A4(Unk800971E0 *this) {
    if (this->frames > this->duration) {
        entityDelete(&this->entity);
    } else {
        if (++this->cell >= 3) {
            this->cell = 0;
        }
        this->angle -= 0x180;
        this->frames++;
    }
}

/* func_8009733C's node point offsets, then a sprite animation row that no code reads */
typedef struct Unk800971E0Data {
    VECTOR offsets[2];
    SpriteAnimRow unk20;
} Unk800971E0Data;

/* The offsets of func_8009733C's node points: none, and 0x80 along y. */
const Unk800971E0Data D_800699A8 = {
    { { 0, 0, 0, 0 }, { 0, 0x80, 0, 0 } },
    { 0xC0, 0xC0, 32, 16, 32, 1, 0, 0x3BDC, 0x27 },
};

void func_800975D0(Unk800971E0 *this, SVECTOR *out, VECTOR *from, VECTOR *to, s32 t);

/* Unk800971E0's draw: up to three textured quads between the fighter's nodes 4 and 5, each node's point and the
 * point 0x80 along y from it, spanning t = angle to angle + 0x500 of the way between them; the angle steps by 0x500
 * (wrapping at 0x1000) and skips a quad past 0xD00, and the cell of the 16-wide strip at (0x1C0, vramY) rows 0x80 to
 * 0x9F steps 0..2.
 * The match depends on gte_loadRotTransSplitFirst (its CSE break and the base dying right before the color), the
 * color stored before the clut, and the up-counting quad loop with i unused: loop.c reverses it into the game's
 * spilled down-counter, whose init it emits after the setup. */
void func_8009733C(Unk800971E0 *this, Camera *camera) {
    VECTOR node4;
    VECTOR node4Up;
    VECTOR node5;
    VECTOR node5Up;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    u8 *packet;
    s32 angle;
    s32 cell;
    u16 vramY;
    s32 i;
    u8 u;

    packet = PRIM_BUFFER_FREE;
    angle = this->angle;
    cell = this->cell;
    shape.flags = 0;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    vramY = this->vramY;
    Fighter_getNodePosition(this->fighter, &node4, 4, &D_800699A8.offsets[0]);
    Fighter_getNodePosition(this->fighter, &node4Up, 4, &D_800699A8.offsets[1]);
    Fighter_getNodePosition(this->fighter, &node5, 5, &D_800699A8.offsets[0]);
    Fighter_getNodePosition(this->fighter, &node5Up, 5, &D_800699A8.offsets[1]);
    gte_loadRotTransSplitFirst(SCRATCH_VIEW_MATRIX);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.color = 0x808080;
    shape.clut = ((vramY + 0xFE) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    for (i = 0; i < 3; i++) {
        if (++cell >= 3) {
            cell = 0;
        }
        angle = (angle + 0x500) & 0xFFF;
        if (angle > 0xD00) {
            angle += 0x500;
        } else {
            func_800975D0(this, &corners[0], &node4, &node4Up, angle);
            func_800975D0(this, &corners[2], &node5, &node5Up, angle);
            func_800975D0(this, &corners[1], &node4, &node4Up, angle + 0x500);
            func_800975D0(this, &corners[3], &node5, &node5Up, angle + 0x500);
            u = (cell << 4) + 0x20;
            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0xF;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

/* A helper of Unk800971E0's draw (func_8009733C), this not read: out is the point t/4096 of the way from
 * from to to. */
void func_800975D0(Unk800971E0 *this, SVECTOR *out, VECTOR *from, VECTOR *to, s32 t) {
    out->vx = from->vx + (((to->vx - from->vx) * t) >> 12);
    out->vy = from->vy + (((to->vy - from->vy) * t) >> 12);
    out->vz = from->vz + (((to->vz - from->vz) * t) >> 12);
}

/* The special move 2's hitbox (Beelzebumon_spawnSpecial2Hitbox). */
typedef struct BeelzebumonSpecial2Hitbox {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Fighter *fighter;
    /* 0x88 */ Fight *fight;
    /* 0x8C */ s32 facing; /* Fighter_getFacing of the fighter when spawned */
    /* 0x90 */ s32 unk90;
    /* 0x94 */ s32 unk94;
    /* 0x98 */ s32 unk98;
    /* 0x9C */ s32 ticks;
    /* 0xA0 */ s16 vramY;  /* Fighter_getVramY of the fighter */
} BeelzebumonSpecial2Hitbox; /* size 0xA4 */

/* Builds the special move 2's hitbox for fighter: a disabled 0x140 sphere (damage 0x44AC2800, knockback facing * 2
 * and up by 1) on fighter's side of fight. */
BeelzebumonSpecial2Hitbox *BeelzebumonSpecial2Hitbox_init(BeelzebumonSpecial2Hitbox *this, Fighter *fighter,
                                                          Fight *fight, s32 facing) {
    VECTOR knockback;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &BEELZEBUMON_SPECIAL2_HITBOX_VTABLE.entries;
    /* ZERO_VECTOR is a VECTOR; only its first three words are read here */
    TrackedHit_init(&this->parts.unk18, fighter, 0x44AC2800, (Vec3 *)&ZERO_VECTOR, 2);
    CollisionSphere_init(&this->parts.part, (Vec3 *)&ZERO_VECTOR, 0x140, &this->parts.unk18);
    knockback.vx = facing * 2;
    knockback.vy = -1;
    knockback.vz = 0;
    Hit_setKnockback(&this->parts.unk18.base, &knockback);
    this->parts.part.flags.bits.disabled = 1;
    this->parts.part.entity = &this->parts.entity;
    this->fighter = fighter;
    this->fight = fight;
    this->facing = facing;
    this->unk90 = 0xFA;
    this->unk94 = 0x533;
    this->unk98 = 0x100;
    this->ticks = 0;
    this->vramY = Fighter_getVramY(fighter);
    if (Fighter_getSide(this->fighter) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    return this;
}

/* The special move 2 hitbox's destructor. */
void BeelzebumonSpecial2Hitbox_destroy(UnkPartsEntity3C *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &BEELZEBUMON_SPECIAL2_HITBOX_VTABLE.entries;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node), in the access order the game's compiler used */
    node = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
    this->unk18.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Advances the special move 2 hitbox: deletes at tick 13, enables at tick 2, disables at tick 7, sweeps a
 * 512-unit arc around the fighter (centered 0x140 above), and on contact knocks an unguarded opponent upward and
 * forward by facing * 0x1554. */
void BeelzebumonSpecial2Hitbox_tick(BeelzebumonSpecial2Hitbox *this, void *arg) {
    Vec3 position;
    s32 step;
    s32 angle;

    if (this->ticks >= 0xD) {
        entityDelete(&this->parts.entity);
        return;
    }
    if (this->ticks == 2) {
        this->parts.part.flags.bits.disabled = 0;
    }
    if (this->ticks == 7) {
        this->parts.part.flags.bits.disabled = 1;
    }
    Fighter_getPosition(this->fighter, &position);
    step = this->ticks;
    if (step >= 7) {
        step = 6;
    }
    step *= 0x140;
    if (Fighter_getFacing(this->fighter) > 0) {
        angle = step + 0x100;
    } else {
        angle = 0xF00 - step;
    }
    angle &= 0xFFF;
    {
        u32 touched = this->parts.part.flags.bits.touched;

        position.vx += (COS_SIN_TABLE[angle].sin * 512) >> 12;
        position.vy += ((COS_SIN_TABLE[angle].cos * 512) >> 12) - 0x140;
        this->parts.part.position = position;
        if (touched) {
            this->parts.part.flags.bits.touched = 0;
            if (TrackedHit_hitFighter(&this->parts.unk18)) {
                Fighter *opponent;

                this->parts.part.flags.bits.disabled = 1;
                opponent = Fighter_getOpponent(this->fighter);
                if (!Fighter_isGuarding(opponent)) {
                    Vec3 force;
                    s32 y = -0x7FF8;

                    force.vy = y;
                    force.vz = 0;
                    force.vx = this->facing * 0x1554;
                    opponent->force.vx = force.vx;
                    opponent->force.vy = y;
                    opponent->force.vz = 0;
                }
                Fighter_spawnContactEffect(this->fighter);
            }
        }
    }
    this->unk90 -= 0x12;
    this->unk94 += 0x14;
    this->unk98 += 8;
    this->ticks++;
}

/* Draws the special move 2: the arc it sweeps around the point 0x140 above the fighter, one edge every sixteenth of a
 * turn (4 on tick 1, 7 on tick 2, then 10) and a quad with the 32 by 32 picture at (0, 0x80) between each two. From edge
 * to edge its outer and inner radius shrink and its shade grows; the last edge is black. The match depends on setting
 * the shape's flags after its tpage and on computing step before gray. */
void BeelzebumonSpecial2Hitbox_draw(BeelzebumonSpecial2Hitbox *this, Camera *camera) {
    Vec3 position;
    SVECTOR corners[4];
    PolyGT4Shape shape;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 angle;
    s32 angleStep;
    s32 layers;
    s32 outer;
    s32 inner;
    s32 shade;
    s32 step;
    s32 gray;
    s32 i;
    u16 vramY;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    vramY = this->vramY;
    Fighter_getPosition(this->fighter, &position);
    outer = this->unk94;
    inner = this->unk98;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.u2 = shape.u3 = 0;
    shape.u0 = shape.u1 = 0x1F;
    shape.v0 = shape.v2 = 0x80;
    shape.v1 = shape.v3 = 0x9F;
    shape.clut = getClut(0x1C0, vramY + 0xFF);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = 8;
    position.vy -= 0x140;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    shade = this->unk90;
    if (this->facing > 0) {
        angle = 0x600;
        angleStep = -0x100;
    } else {
        angle = 0xA00;
        angleStep = 0x100;
    }
    switch (this->ticks) {
    case 1:
        layers = 4;
        break;
    case 2:
        layers = 7;
        break;
    default:
        layers = 10;
        break;
    }
    for (i = 0; i < layers; i++) {
        s32 sin = COS_SIN_TABLE[angle].sin;
        s32 cos = COS_SIN_TABLE[angle].cos;

        angle = (angle + angleStep) & 0xFFF;
        corners[0].vx = corners[1].vx;
        corners[0].vy = corners[1].vy;
        corners[2].vx = corners[3].vx;
        corners[2].vy = corners[3].vy;
        shape.colors[0] = shape.colors[1];
        shape.colors[2] = shape.colors[3];
        corners[1].vx = position.vx + ((outer * sin) >> 12);
        corners[1].vy = position.vy - ((outer * cos) >> 12);
        corners[3].vx = position.vx + ((inner * sin) >> 12);
        corners[3].vy = position.vy - ((inner * cos) >> 12);
        step = shade * 20;
        gray = (i * step) >> 7;
        if (i == layers - 1) {
            gray = 0;
        }
        shape.colors[1] = gray | (gray << 8) | (gray << 16);
        gray >>= 1;
        shape.colors[3] = gray | (gray << 8) | (gray << 16);
        outer -= outer >> 3;
        inner -= inner >> 5;
        if (i != 0) {
            packet = buildPolyGT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

/* The special move 2's particle (Beelzebumon_spawnSpecial2Particle spawns 20): a Particle with an angle. */
typedef struct BeelzebumonSpecial2Particle {
    /* 0x00 */ Particle base;
    /* 0x58 */ s32 angle; /* in 4096ths (masked with 0xFFF) */
} BeelzebumonSpecial2Particle;

extern const EntityVtableData BEELZEBUMON_SPECIAL2_PARTICLE_VTABLE;

/* Builds a special move 2 particle: Particle_initById with cell 9 at pos moving by vel, size 2, then the angle (the
 * fighter is not read). */
BeelzebumonSpecial2Particle *BeelzebumonSpecial2Particle_init(BeelzebumonSpecial2Particle *this, Fighter *fighter,
                                                              VECTOR *pos, VECTOR *vel, s32 angle) {
    Particle_initById(&this->base, 9, pos, vel, 2, 0, 0);
    this->base.entity.vtable = &BEELZEBUMON_SPECIAL2_PARTICLE_VTABLE.entries;
    this->angle = angle & 0xFFF;
    return this;
}

/* Deletes itself after 11 frames; before that the sprite grows by 7 up to 25, moves by its velocity and its red darkens
 * with its age. */
void BeelzebumonSpecial2Particle_tick(BeelzebumonSpecial2Particle *this) {
    s32 x, y, z;
    s32 level;
    s32 low;

    if (this->base.age > 10) {
        entityDelete(&this->base.entity);
    } else {
        this->base.sprite.size += 7;
        if (this->base.sprite.size > 25) {
            this->base.sprite.size = 25;
        }
        x = this->base.sprite.position.vx;
        y = this->base.sprite.position.vy;
        z = this->base.sprite.position.vz;
        x += this->base.velocity.vx;
        y += this->base.velocity.vy;
        z += this->base.velocity.vz;
        this->base.sprite.position.vx = x;
        this->base.sprite.position.vy = y;
        this->base.sprite.position.vz = z;
        level = 120 - this->base.age * 10;
        low = level >> 2;
        this->base.sprite.color = low | (low << 8) | (level << 16);
        this->base.age++;
    }
}

extern const MATRIX D_800108B4;

/* Draws the particle: a square of side 2 * size around the origin, placed at the sprite's position by a copy of the
 * matrix D_800108B4 translated there, with buildPolyFT4. */
void BeelzebumonSpecial2Particle_draw(BeelzebumonSpecial2Particle *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    MATRIX m;
    u_long *ot;
    s32 size;

    size = this->base.sprite.size;
    corners[0].vx = corners[2].vx = -size;
    corners[1].vx = corners[3].vx = size;
    corners[0].vy = corners[1].vy = -size;
    corners[2].vy = corners[3].vy = size;
    corners[0].vz = corners[2].vz = corners[1].vz = corners[3].vz = 0;
    shape.flags = 0;
    ot = camera->ot.slots;
    Particle_buildShape(&this->base, &shape, corners);
    m = D_800108B4;
    matrixTranslate(&m, this->base.sprite.position.vx, this->base.sprite.position.vy, this->base.sprite.position.vz);
    setModelMatrix(&m);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
}

/* Constructs the special move 3's hitbox for fighter: a 0x180 sphere (0x8008A0, knocking back 0x1000 the fighter's way,
 * starting disabled) in its side's list of fight, at 0x200 in front of the fighter and 0x140 up. The match depends
 * on the knockback as an initialized local in its own block: gcc fills a zeroed temporary and copies it whole. */
BeelzebumonSpecial3Hitbox *BeelzebumonSpecial3Hitbox_init(BeelzebumonSpecial3Hitbox *this, Fighter *fighter,
                                                          Fight *fight) {
    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &BEELZEBUMON_SPECIAL3_HITBOX_VTABLE.entries;
    /* ZERO_VECTOR is a VECTOR; only its first three words are read here */
    TrackedHit_init(&this->parts.unk18, fighter, 0x8008A0, (Vec3 *)&ZERO_VECTOR, 0);
    CollisionSphere_init(&this->parts.part, (Vec3 *)&ZERO_VECTOR, 0x180, &this->parts.unk18);
    {
        VECTOR knockback = {Fighter_getFacing(fighter) << 12};

        Hit_setKnockback(&this->parts.unk18.base, &knockback);
    }
    this->parts.part.entity = &this->parts.entity;
    this->parts.part.flags.bits.disabled = 1;
    Fighter_getPosition(fighter, &this->position);
    this->position.vx += Fighter_getFacing(fighter) << 9;
    this->position.vy -= 0x140;
    this->fighter = fighter;
    this->fight = fight;
    this->unk9C = 0x133;
    this->unkA0 = 0;
    this->unkA4 = 0;
    this->unkA8 = 1;
    this->unkAC = 0;
    this->vramY = Fighter_getVramY(fighter);
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    return this;
}

/* The special move 3's hitbox's destructor. */
void BeelzebumonSpecial3Hitbox_destroy(UnkPartsEntity3C *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &BEELZEBUMON_SPECIAL3_HITBOX_VTABLE.entries;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node), in the access order the game's compiler used */
    node = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
    this->unk18.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 3's hitbox's tick: deletes itself once the fighter ends the move or after 50 ticks, updates
 * unkA4, spawns a child effect every 2 ticks for the first 18 ticks, sweeps its hitbox in front of the fighter,
 * and on contact pushes an unguarded opponent away from its x (force 0x1554). */
void BeelzebumonSpecial3Hitbox_tick(BeelzebumonSpecial3Hitbox *this, void *arg) {
    VECTOR position;

    if (((Beelzebumon *)this->fighter)->moveEnded != 0 || this->unkAC >= 0x32) {
        entityDelete(&this->parts.entity);
        return;
    }
    if (this->unkAC < 0x1E) {
        this->unkA4 = this->unkAC * 4;
    }
    if (this->unkAC >= 0x2E) {
        this->unkA4 = 0x80 - (this->unkAC - 0x2D) * 0x20;
    }
    if (this->unkAC < 0x12 && (this->unkAC & 1) == 0) {
        func_800986C0(this);
    }
    position = *(VECTOR *)&this->position;
    position.vx -= Fighter_getFacing(this->fighter) << 7;
    position.vy -= 0x120;
    position.vy += (this->unkAC & 3) * 0xC0;
    this->parts.part.position = *(Vec3 *)&position;
    if (this->unkA8 != 0 && --this->unkA8 == 0) {
        this->parts.part.flags.bits.disabled = 0;
    }
    if (this->parts.part.flags.bits.touched) {
        this->parts.part.flags.bits.touched = 0;
        if (TrackedHit_hitFighter(&this->parts.unk18)) {
            Fighter *opponent;

            this->unkA8 = 7;
            this->parts.part.flags.bits.disabled = 1;
            opponent = Fighter_getOpponent(this->fighter);
            if (!Fighter_isGuarding(opponent)) {
                Vec3 pos;
                s32 dir;

                Fighter_getTopPosition(opponent, &pos);
                dir = (this->position.vx < pos.vx) ? 1 : -1;
                pos.vx = dir * 0x1554;
                pos.vy = 0;
                pos.vz = 0;
                opponent->force.vx = pos.vx;
                opponent->force.vy = 0;
                opponent->force.vz = 0;
            }
        }
    }
    this->unkA0 += 0x30;
    this->unkAC++;
}

void BeelzebumonSpecial3Hitbox_draw(BeelzebumonSpecial3Hitbox *this, Camera *camera) {
    SVECTOR corners[4];
    MATRIX m0;
    MATRIX m1;
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    u8 *packet;
    s32 size;
    s32 color;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;

    size = this->unk9C;
    m0 = D_800108B4;
    matrixTranslate(&m0, this->position.vx, this->position.vy, this->position.vz);
    matrixRotateY(&m0, 0x71);
    matrixRotateX(&m0, this->unkA0);

    m1 = D_800108B4;
    matrixTranslate(&m1, this->position.vx, this->position.vy, this->position.vz);
    matrixRotateY(&m1, 0x71);
    matrixRotateX(&m1, -this->unkA0);

    corners[0].vx = corners[2].vx = 0;
    corners[1].vx = corners[3].vx = 0;
    corners[0].vy = corners[1].vy = -size;
    corners[2].vy = corners[3].vy = size;
    corners[0].vz = corners[2].vz = size;
    corners[1].vz = corners[3].vz = -size;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xDF;
    shape.flags = 9;
    color = this->unkA4;
    shape.color = color | (color << 8) | (color << 16);
    shape.clut = getClut(0x1C0, (u16)this->vramY + 0xFB);
    shape.tpage = getTPage(0, 1, 0x1C0, (u16)this->vramY);

    setModelMatrix(&m0);
    packet = buildPolyFT4(&shape, packet, ot, zShift);

    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x40;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x7F;
    shape.clut = getClut(0x1C0, (u16)this->vramY + 0xFA);
    setModelMatrix(&m1);
    packet = buildPolyFT4(&shape, packet, ot, zShift);

    PRIM_BUFFER_FREE = packet;
}

/* Creates an entity of func_80098720's class (0x44 bytes) with g++'s new, and hands it to entityAddSibling. */
void func_800986C0(BeelzebumonSpecial3Hitbox *this) {
    Entity *child = allocEntityMemory(0x44);

    if (child != NULL) {
        func_80098720(entityOperatorNewAt(0x44, child), this->fighter, &this->position);
    }
    entityAddSibling(&this->parts.entity, child);
}

/* The entity class of vtable D_80069A54 (0x44 bytes, func_800986C0 spawns it): a character's effect at a
 * position. */
typedef struct Unk80098720 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Vec3 position;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 size; /* 0x320 */
    /* 0x30 */ s32 angle;
    /* 0x34 */ s32 unk34; /* 0x5A00 */
    /* 0x38 */ s32 shade; /* 20 */
    /* 0x3C */ s32 frames;
    /* 0x40 */ s16 vramY; /* Fighter_getVramY of the character */
} Unk80098720;

/* Constructs the entity of vtable D_80069A54 for a character at a position. */
Unk80098720 *func_80098720(Unk80098720 *this, Fighter *fighter, Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_80069A54.entries;
    this->fighter = fighter;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->size = 0x320;
    this->angle = 0;
    this->unk34 = 0x5A00;
    this->shade = 20;
    this->frames = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The destructor of the entity class of vtable D_80069A54, which func_80098720 installs. */
void func_800987B8(Entity *this, s32 flags) {
    this->vtable = &D_80069A54.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The tick of the entity of vtable D_80069A54: for 11 frames size falls by 45, angle grows by 48, unk34 falls by
 * 1500 and shade grows by 5; then it deletes itself. */
void func_8009880C(Unk80098720 *this) {
    if (this->frames > 10) {
        entityDelete(&this->entity);
    } else {
        this->size -= 45;
        this->shade += 5;
        this->unk34 -= 1500;
        this->angle += 48;
        this->frames++;
    }
}

void func_800988A4(Unk80098720 *this, Camera *camera) {
    SVECTOR corners[4];
    MATRIX m;
    PolyFT4Shape shape;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 pos;
    s32 neg;
    s32 color;
    u16 vramY;
    SVECTOR *c;

    m = D_800108B4;
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    pos = this->size;

    matrixTranslate(&m, this->position.vx, this->position.vy, this->position.vz);
    matrixRotateY(&m, 0x71);
    matrixRotateX(&m, this->angle);

    neg = -pos;
    c = corners;
    corners[1].vy = neg;
    corners[0].vy = neg;
    corners[0].vx = corners[2].vx = 0;
    corners[3].vz = neg;
    corners[1].vz = neg;

    shape.corners[0] = c;
    shape.corners[1] = c + 1;
    shape.corners[2] = c + 2;
    shape.corners[3] = c + 3;

    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xA0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xBF;
    corners[1].vx = corners[3].vx = 0;
    corners[2].vy = corners[3].vy = pos;
    corners[0].vz = corners[2].vz = pos;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xE0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xFF;

    color = this->shade;
    shape.flags = 8;
    vramY = this->vramY;

    shape.color = color | (color << 8) | (color << 16);
    shape.clut = ((vramY + 0xEA) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);

    setModelMatrix(&m);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* The special move 3's blast (0xC8 bytes, an UnkPartsEntity3C). */
typedef struct BeelzebumonSpecial3Blast {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Fighter *fighter;
    /* 0x88 */ Fight *fight;
    /* 0x8C */ Vec3 position;
    /* 0x98 */ s32 unk98;
    /* 0x9C */ Vec3 velocity;
    /* 0xA8 */ s32 unkA8;
    /* 0xAC */ s32 distance;
    /* 0xB0 */ s32 direction; /* 1, or -1 when velocity.vx is negative */
    /* 0xB4 */ s16 vramY;     /* Fighter_getVramY of the character */
    /* 0xB6 */ s16 unkB6;
    /* 0xB8 */ s32 unkB8;
    /* 0xBC */ s32 size;
    /* 0xC0 */ s32 shade;
    /* 0xC4 */ s32 ticks;
} BeelzebumonSpecial3Blast;

/* Builds the blast for fighter at position, moving by velocity: a 0x180 sphere in its side's list of
 * fight, hitting 0x84B09C00 with a knockback of 32 times velocity's x and as much up; direction is velocity's
 * side. The match depends on direction set to 1 and flipped by an if with no else: CSE then carries &parts.part
 * across the calls in a saved register, as the game does (a ternary breaks the block). */
BeelzebumonSpecial3Blast *BeelzebumonSpecial3Blast_init(BeelzebumonSpecial3Blast *this, Fighter *fighter,
                                                        Fight *fight, Vec3 *position, VECTOR *velocity) {
    VECTOR knockback;
    s32 x, y, z;
    s32 vx, vy, vz;
    s32 direction;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &BEELZEBUMON_SPECIAL3_BLAST_VTABLE.entries;
    TrackedHit_init(&this->parts.unk18, fighter, 0x84B09C00, (Vec3 *)velocity, 3);
    CollisionSphere_init(&this->parts.part, position, 0x180, &this->parts.unk18);
    knockback = *velocity;
    knockback.vx <<= 5;
    knockback.vy = -abs(knockback.vx);
    knockback.vz = 0;
    Hit_setKnockback(&this->parts.unk18.base, &knockback);
    this->parts.part.entity = &this->parts.entity;
    this->fighter = fighter;
    this->fight = fight;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    vx = velocity->vx;
    vy = velocity->vy;
    vz = velocity->vz;
    this->distance = 0;
    this->velocity.vx = vx;
    this->velocity.vy = vy;
    this->velocity.vz = vz;
    direction = 1;
    if (vx < 0) {
        direction = -1;
    }
    this->direction = direction;
    this->vramY = Fighter_getVramY(fighter);
    this->unkB6 = 0;
    this->unkB8 = 0;
    this->size = 0x40;
    this->shade = 0x20;
    this->ticks = 0;
    if (Fighter_getSide(this->fighter) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    return this;
}

/* The special move 3's blast's destructor. */
void BeelzebumonSpecial3Blast_destroy(UnkPartsEntity3C *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &BEELZEBUMON_SPECIAL3_BLAST_VTABLE.entries;
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node), in the access order the game's compiler used */
    node = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    node->prev->next = this->part.link.next;
    this->part.link.next = node;
    this->part.link.prev = node;
    this->unk18.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void func_8009918C(BeelzebumonSpecial3Blast *this);

/* The blast's tick: moves by velocity, grows radius by 0x18 (doubled), spawns an effect every
 * 10 ticks while total x distance < 0x1000, fades out once past 0x1000, and on hit disables itself and spawns a
 * grey spin particle at 1/16 velocity. */
void BeelzebumonSpecial3Blast_tick(BeelzebumonSpecial3Blast *this, void *arg) {
    s32 x = this->position.vx;
    s32 y = this->position.vy;
    s32 z = this->position.vz;
    s32 vx = this->velocity.vx;
    s32 vy = this->velocity.vy;
    s32 vz = this->velocity.vz;
    s32 r;

    x += vx;
    y += vy;
    z += vz;
    this->size += 0x18;
    r = this->size << 1;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->parts.part.position.vx = x;
    this->parts.part.position.vy = y;
    this->parts.part.position.vz = z;
    this->parts.part.radius = r;
    this->distance += abs(vx);
    if (this->distance < 0x1000) {
        if (this->shade < 0x80) {
            this->shade += 0x20;
        }
        if ((this->ticks + 6) % 10 == 0) {
            func_8009918C(this);
        }
    } else {
        this->shade -= 0x14;
    }
    if (this->shade <= 0) {
        entityDelete(&this->parts.entity);
        return;
    }
    if (this->parts.part.flags.bits.touched) {
        this->parts.part.flags.bits.touched = 0;
        if (TrackedHit_hitFighter(&this->parts.unk18)) {
            VECTOR vel;
            VECTOR *v;
            Entity *child;

            v = &vel;
            this->parts.part.flags.bits.disabled = 1;
            vel.vx = this->velocity.vx >> 4;
            vel.vy = this->velocity.vy >> 4;
            vel.vz = this->velocity.vz >> 4;
            child = allocEntityMemory(0x58);
            if (child != NULL) {
                Entity *e = entityOperatorNewAt(0x58, child);

                Particle_initById((Particle *)e, 0, (VECTOR *)&this->position, v, 0x80, 0x808080, 0);
                e->vtable = &SPIN_PARTICLE_VTABLE.entries;
            }
            entityAddSibling(&this->parts.entity, child);
        }
    }
    this->unkB6 ^= 1;
    this->ticks++;
}

void BeelzebumonSpecial3Blast_draw(BeelzebumonSpecial3Blast *this, Camera *camera) {
    VECTOR position;
    u16 *new_var2;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 size;
    s32 big;
    s32 direction;
    s32 shade;
    s32 bx;
    s32 y;
    u16 vramY;
    int new_var3;
    s16 unkB6;
    Camera **new_var;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    new_var = &camera;
    ot = (*new_var)->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.flags = 8;
    size = this->size;
    direction = this->direction;
    vramY = this->vramY;
    unkB6 = this->unkB6;
    shade = this->shade;
    new_var3 = unkB6 ^ 1;
    position = *(VECTOR *)&this->position;
    big = size + (size >> 1);
    bx = direction * big * 2;
    new_var2 = &shape.uv1;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    corners[0].vx = corners[2].vx = position.vx - bx;
    corners[1].vx = corners[3].vx = position.vx + bx;
    corners[0].vy = corners[1].vy = position.vy - big;
    corners[2].vy = corners[3].vy = position.vy + big;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x80;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xBF;
    {
        s32 uv0 = (unkB6 << 5) + 0xA0;
        s32 uv1 = (unkB6 << 5) + 0xBF;

        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = uv0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = uv1;
    }
    shape.color = (shade >> 1) | ((shade >> 1) << 8) | ((shade >> 1) << 16);
    y = (s16)vramY + 0xF7;
    shape.clut = ((new_var3 + y) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xC0;
    UV_BYTES(*new_var2)[0] = UV_BYTES(shape.uv3)[0] = 0xFF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xA0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    shape.color = shade | (shade << 8) | (shade << 16);
    shape.clut = ((vramY + 0xF9) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    bx = direction * size * 2;
    corners[0].vy = corners[1].vy = position.vy - size;
    corners[2].vy = corners[3].vy = position.vy + size;
    corners[0].vx = corners[2].vx = position.vx - bx;
    corners[1].vx = corners[3].vx = position.vx + bx;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    PRIM_BUFFER_FREE = packet;
}

/* The entity class of vtable D_80069A04 (0x54 bytes, func_8009918C spawns it, constructor func_8009921C). */
typedef struct Unk8009921C {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Fight *fight;
    /* 0x20 */ Vec3 position;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 direction;
    /* 0x34 */ Vec3 velocity; /* vx: 12 along direction */
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s16 vramY; /* Fighter_getVramY of the character */
    /* 0x46 */ u16 cell; /* toggled every tick */
    /* 0x48 */ s32 size;
    /* 0x4C */ s32 brightness; /* 0x20 */
    /* 0x50 */ s32 ticks; /* ticks so far */
} Unk8009921C;

Unk8009921C *func_8009921C(Unk8009921C *this, Fighter *fighter, Fight *fight, Vec3 *position,
                           s32 direction, s32 size);

/* Spawns func_8009921C's entity (0x54 bytes) at position as a sibling, with the direction and the blast's size (at
 * least 300). */
void func_8009918C(BeelzebumonSpecial3Blast *this) {
    s32 size = this->size;
    Entity *child;

    if (size < 300) {
        size = 300;
    }
    child = allocEntityMemory(0x54);
    if (child != NULL) {
        func_8009921C(entityOperatorNewAt(0x54, child), this->fighter, this->fight, &this->position, this->direction,
                      size);
    }
    entityAddSibling(&this->parts.entity, child);
}

/* Constructs the entity of vtable D_80069A04 for a character at a position, its step 12 along direction. */
Unk8009921C *func_8009921C(Unk8009921C *this, Fighter *fighter, Fight *fight, Vec3 *position,
                           s32 direction, s32 size) {
    s32 x, y, z;
    s32 step;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_80069A04.entries;
    this->fighter = fighter;
    this->fight = fight;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    step = -12;
    /* The game clears the velocity with the next word and sets vx again below. */
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->unk40 = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->direction = direction;
    this->size = size;
    if (direction > 0) {
        step = 12;
    }
    this->velocity.vx = step;
    this->vramY = Fighter_getVramY(fighter);
    this->cell = 0;
    this->brightness = 0x20;
    this->ticks = 0;
    return this;
}

/* The destructor of the entity class of vtable D_80069A04, which func_8009921C installs. */
void func_800992F4(Entity *this, s32 flags) {
    this->vtable = &D_80069A04.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The gather of D_80069A04's entity: moves by its velocity, grows 0x4C by 16 for its first 5 gathers and then
 * shrinks it by 6, and deletes itself once 0x4C is no longer positive. */
void func_80099348(Unk8009921C *this) {
    /* The match depends on reading position and velocity before adding (as vecAddInPlace) */
    s32 x = this->position.vx;
    s32 y = this->position.vy;
    s32 z = this->position.vz;
    s32 dx = this->velocity.vx;
    s32 dy = this->velocity.vy;
    s32 dz = this->velocity.vz;

    x += dx;
    y += dy;
    z += dz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    if (this->ticks < 5) {
        this->brightness += 16;
    } else {
        this->brightness -= 6;
    }
    if (this->brightness <= 0) {
        entityDelete(&this->entity);
    } else {
        this->cell ^= 1;
        this->ticks++;
    }
}

/* Draws func_8009921C's entity: a square sprite (half side size, mirrored by direction) at the position, gray of
 * brightness, with frame cell of the character's effect texture (u 0xE0-0xFF, v 0xC0 + 32 * cell).
 * The match depends on taking the camera as the s32 the vtable passes, on writing each uv byte on its own (uv2
 * before uv0, uv3 before uv1), and on a do { } while (0) opened before the last uv bytes with the clut stored in it:
 * the loop note keeps the clut store in the call's delay slot and the &shape argument before the last uv bytes. */
void func_80099410(Unk8009921C *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR p;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    s32 h;
    s32 c;
    u16 vramY;
    s32 w;
    s32 v;
    s32 y;
    s32 v0, v1;
    s32 clut;
    void *packet;

    gte_loadRotTransKeepArgs(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    zShift = camera->zShift;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.flags = 8;
    p = *(VECTOR *)&this->position;
    c = this->brightness;
    shape.color = c | (c << 8) | (c << 16);
    vramY = this->vramY;
    h = this->direction * this->size;
    w = this->size;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = p.vz;
    packet = PRIM_BUFFER_FREE;
    y = (s16)vramY + 0xF0;
    shape.tpage = ((vramY & 0x100) >> 4) | 0x27 | ((vramY & 0x200) << 2);
    corners[0].vx = corners[2].vx = p.vx - h;
    corners[1].vx = corners[3].vx = p.vx + h;
    v = (s16)this->cell;
    v0 = (v << 5) + 0xC0;
    v1 = (v << 5) + 0xDF;
    corners[0].vy = corners[1].vy = p.vy - w;
    corners[2].vy = corners[3].vy = p.vy + w;
    UV_BYTES(shape.uv2)[0] = 0xE0;
    UV_BYTES(shape.uv0)[0] = 0xE0;
    UV_BYTES(shape.uv3)[0] = 0xFF;
    clut = ((v + y) << 6) | 0x1C;
    do {
        UV_BYTES(shape.uv1)[0] = 0xFF;
        UV_BYTES(shape.uv1)[1] = v0;
        UV_BYTES(shape.uv0)[1] = v0;
        UV_BYTES(shape.uv3)[1] = v1;
        UV_BYTES(shape.uv2)[1] = v1;
        shape.clut = clut;
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
    } while (0);
}

/* The special move 3's effect (size 0x58): a line (buildLineG2) whose two ends start at one position and move by the
 * velocity and by half of it. */
typedef struct BeelzebumonSpecial3Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Fight *fight;
    /* 0x20 */ Vec3 position;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ Vec3 tail; /* the other end, moving at half the velocity */
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ Vec3 velocity;
    /* 0x4C */ s32 unk4C;
    /* 0x50 */ s32 brightness; /* the near end's gray level (the draw's color) */
    /* 0x54 */ s32 ticks; /* ticks so far */
} BeelzebumonSpecial3Effect;

/* Constructs the special move 3's effect for fighter, with both ends at
 * position. */
BeelzebumonSpecial3Effect *BeelzebumonSpecial3Effect_init(BeelzebumonSpecial3Effect *this, Fighter *fighter,
                                                          Fight *fight, Vec3 *position, Vec3 *velocity) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &BEELZEBUMON_SPECIAL3_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->fight = fight;
    /* The match depends on each copy having locals of its own (three words read before any is stored) */
    {
        s32 x = position->vx;
        s32 y = position->vy;
        s32 z = position->vz;

        this->position.vx = x;
        this->position.vy = y;
        this->position.vz = z;
    }
    {
        s32 x = position->vx;
        s32 y = position->vy;
        s32 z = position->vz;

        this->tail.vx = x;
        this->tail.vy = y;
        this->tail.vz = z;
    }
    {
        s32 x = velocity->vx;
        s32 y = velocity->vy;
        s32 z = velocity->vz;

        this->brightness = 200;
        this->ticks = 0;
        this->velocity.vx = x;
        this->velocity.vy = y;
        this->velocity.vz = z;
    }
    return this;
}

/* The special move 3 effect's destructor. */
void BeelzebumonSpecial3Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &BEELZEBUMON_SPECIAL3_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 3 effect's tick: for 8 ticks brightens by 0x20 up to 0x80, then dims by 0x30 and deletes itself
 * once dark; its near end moves by the velocity, its far end by half of it. */
void BeelzebumonSpecial3Effect_tick(BeelzebumonSpecial3Effect *this) {
    s32 x, y, z;

    if (this->ticks >= 8) {
        this->brightness -= 0x30;
        if (this->brightness <= 0) {
            entityDelete(&this->entity);
            return;
        }
    } else {
        this->brightness += 0x20;
        if (this->brightness >= 0x80) {
            this->brightness = 0x80;
        }
    }
    /* The match depends on reading the position whole before adding (as vecAddInPlace) */
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->tail.vx += this->velocity.vx >> 1;
    this->tail.vy += this->velocity.vy >> 1;
    this->tail.vz += this->velocity.vz >> 1;
    this->ticks++;
}

/* Draws the special move 3 effect: a semi-transparent line from the position (gray of brightness) to tail
 * (black), in the view matrix.
 * The match depends on copying each end through a whole Vec3 local (stored to the stack, read back with lhu). */
void BeelzebumonSpecial3Effect_draw(BeelzebumonSpecial3Effect *this, Camera *camera) {
    Vec3 v;
    SVECTOR ends[2];
    LineG2Shape shape;
    s32 c;

    gte_loadRotTransKeepArgs(SCRATCH_VIEW_MATRIX);
    shape.ends[0] = &ends[0];
    v = this->position;
    ends[0].vx = v.vx;
    ends[0].vy = v.vy;
    ends[0].vz = v.vz;
    shape.ends[1] = &ends[1];
    shape.flags = 9;
    v = this->tail;
    ends[1].vx = v.vx;
    ends[1].vy = v.vy;
    ends[1].vz = v.vz;
    c = this->brightness;
    shape.colors[0] = c | (c << 8) | (c << 16);
    shape.colors[1] = 0;
    PRIM_BUFFER_FREE = buildLineG2(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void BeelzebumonSpecial1Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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
void BeelzebumonSpecial1Particle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void BeelzebumonSpecial1Flash_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2 particle's destructor, a copy of Particle's (game has 15 identical ones). */
void BeelzebumonSpecial2Particle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData BEELZEBUMON_SPECIAL3_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Effect_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Effect_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Effect_destroy),
    },
    VTABLE_END,
};

/* the virtual table of the entity func_8009921C constructs */
const EntityVtableData D_80069A04 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_80099348),
        VTABLE_ENTRY(0, func_80099410),
        VTABLE_ENTRY(0, func_800992F4),
    },
    VTABLE_END,
};
const EntityVtableData BEELZEBUMON_SPECIAL3_BLAST_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Blast_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Blast_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Blast_destroy),
    },
    VTABLE_END,
};

/* the virtual table of the entity func_80098720 constructs */
const EntityVtableData D_80069A54 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_8009880C),
        VTABLE_ENTRY(0, func_800988A4),
        VTABLE_ENTRY(0, func_800987B8),
    },
    VTABLE_END,
};
const EntityVtableData BEELZEBUMON_SPECIAL3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Hitbox_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Hitbox_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial3Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BEELZEBUMON_SPECIAL2_PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial2Particle_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial2Particle_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial2Particle_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BEELZEBUMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial2Hitbox_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

/* the virtual table of the entity func_800971E0 constructs */
const EntityVtableData D_80069AF4 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800972A4),
        VTABLE_ENTRY(0, func_8009733C),
        VTABLE_ENTRY(0, func_80097250),
    },
    VTABLE_END,
};
const EntityVtableData BEELZEBUMON_SPECIAL1_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Flash_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Flash_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Flash_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BEELZEBUMON_SPECIAL1_PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Particle_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Particle_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Particle_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BEELZEBUMON_SPECIAL1_HIT_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial1HitFlash_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial1HitFlash_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial1HitFlash_destroy),
    },
    VTABLE_END,
};

const VtableEntry BEELZEBUMON_SPECIAL1_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, BeelzebumonSpecial1Projectile_hit),
    VTABLE_ENTRY(-0x18, BeelzebumonSpecial1Projectile_destroy),
    VTABLE_END,
};

const EntityVtableData BEELZEBUMON_SPECIAL1_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Projectile_tick),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Projectile_draw),
        VTABLE_ENTRY(0, BeelzebumonSpecial1Projectile_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BEELZEBUMON_THROW_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BeelzebumonThrowEffect_tick),
        VTABLE_ENTRY(0, BeelzebumonThrowEffect_draw),
        VTABLE_ENTRY(0, BeelzebumonThrowEffect_destroy),
    },
    VTABLE_END,
};

const FighterVtableData BEELZEBUMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Beelzebumon_destroy),
        },
        VTABLE_ENTRY(0, Beelzebumon_endMove),
        VTABLE_ENTRY(0, Fighter_hitOpponent),
        VTABLE_ENTRY(0, Beelzebumon_handleInput),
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
        VTABLE_ENTRY(0, Beelzebumon_upAttack),
        VTABLE_ENTRY(0, Fighter_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Beelzebumon_throw),
        VTABLE_ENTRY(0, Beelzebumon_special1),
        VTABLE_ENTRY(0, Beelzebumon_special2),
        VTABLE_ENTRY(0, Beelzebumon_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Beelzebumon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
