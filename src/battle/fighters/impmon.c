/* Impmon (CHARACTER_IMPMON): the fighter createFighter builds for it, its moves, and the entities they spawn: the
 * throw's particle, the special move 1's projectile (and the particles it sheds), the intro's effect, and the
 * special move 2's effect and its hitbox. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "gte.h"

struct ImpmonIntroEffect *ImpmonIntroEffect_init(struct ImpmonIntroEffect *this, Fighter *fighter, Fight *fight);
struct ImpmonSpecial1Projectile *ImpmonSpecial1Projectile_init(struct ImpmonSpecial1Projectile *this, Fighter *fighter,
                                                               Fight *fight, Vec3 *position, Vec3 *velocity);
extern const EntityVtableData IMPMON_SPECIAL2_HITBOX_VTABLE;
extern const EntityVtableData IMPMON_SPECIAL2_EFFECT_VTABLE;
extern const EntityVtableData IMPMON_INTRO_EFFECT_VTABLE;
extern const EntityVtableData IMPMON_SPECIAL1_PARTICLE_VTABLE;
extern const FighterVtableData IMPMON_VTABLE;

/* The intro's effect (0x58 bytes): grows at the character's point 3, then flies toward the opponent and fades. */
typedef struct ImpmonIntroEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ VECTOR position; /* the character's point 3 moved by D_80069700 (Fighter_getNodePosition) */
    /* 0x2C */ VECTOR velocity;
    /* 0x3C */ s32 state;
    /* 0x40 */ s32 distance; /* the sum of |velocity.vx| */
    /* 0x44 */ s32 counter;  /* frames in the state */
    /* 0x48 */ s32 cell;     /* cycles 0-2, then 6-11, then counts from 3 to 6 */
    /* 0x4C */ s32 unk4C;    /* grows by 15 up to 60, then by 30 */
    /* 0x50 */ s32 ticks;    /* counts the ticks */
    /* 0x54 */ s16 vramY;    /* Fighter_getVramY of the character */
} ImpmonIntroEffect;
void Impmon_spawnSpecial1Projectile(Fighter *this);
void Impmon_spawnThrowParticle(Fighter *this);
/* the constructor of the throw's particle */
Entity *ImpmonThrowParticle_init(Entity *this, Fighter *fighter, Vec3 *position, Vec3 *velocity);

/* Impmon's class (CHARACTER_IMPMON). */
typedef struct Impmon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 throwCooldown; /* counts down each input step; while set, a throw stops at frame 0 */
    /* 0x4A8 */ s32 special2Stopped; /* cleared at special2's frame 0, set by Impmon_stopSpecial2 */
    /* 0x4AC */ s32 special2Frames; /* counts special2's frames until it stops; nothing reads it */
    /* 0x4B0 */ Vec3 special2Start;  /* the fighter's position at special2's frame 0 */
} Impmon;

extern const FaceEntry IMPMON_FACES[];

/* Builds Impmon: a Fighter with its own vtable and faces. */
Impmon *Impmon_init(Impmon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &IMPMON_VTABLE.entries.entity;
    this->throwCooldown = 0;
    Fighter_setFaceTable(&this->base, IMPMON_FACES);
    return this;
}

/* Impmon's destructor. */
void Impmon_destroy(Entity *this, s32 flags) {
    this->vtable = &IMPMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void Impmon_stopSpecial2(Impmon *this);

/* Fighter's input step, then throwCooldown counts down; it is set to 30 while the opponent's clip is 15, or while it
 * runs and this one's clip is attack 1 or 2. */
void Impmon_handleInput(Impmon *this, void *input) {
    s32 clip;

    Fighter_handleInput(this, input);
    if (this->throwCooldown != 0) {
        this->throwCooldown--;
    }
    if (Fighter_getClip(Fighter_getOpponent(&this->base)) == 15) {
        this->throwCooldown = 30;
    }
    if (this->throwCooldown != 0) {
        clip = Fighter_getClip(&this->base);
        /* The match depends on the two tests being nested ifs: && folds them into one range test. */
        if (clip < FIGHTER_CLIP_ATTACK3) {
            if (clip >= FIGHTER_CLIP_ATTACK1) {
                this->throwCooldown = 30;
            }
        }
    }
}

/* Ends a move: stops the special move 2. */
void Impmon_endMove(void *this) {
    Impmon_stopSpecial2(this);
}

/* Intro: spawns its effect at frame 15. */
void Impmon_intro(Fighter *this, s32 frame) {
    Fight *fight;
    Entity *child;

    if (frame == 15) {
        fight = Fighter_getScene(this);
        child = allocEntityMemory(0x58);
        if (child != NULL) {
            ImpmonIntroEffect_init(entityOperatorNewAt(0x58, child), this, fight);
        }
        Fighter_addEntity(this, child);
    }
}

/* Attack 3: Fighter's, and at frame 5 a push forward by the attack's lungeX (Fighter_getParams) times the mass. */
void Impmon_attack3(Fighter *this, s32 frame) {
    Fighter_attack3(this, frame);
    if (frame == 5) {
        s32 push = ((s64)Fighter_getParams(this)->attacks[2].lungeX * this->mass) >> 16;

        this->force.vx += push * Fighter_getFacing(this);
    }
}

/* Throw: Fighter's, and while throwCooldown runs frame 0 stops the clip. Otherwise the fighter brakes by half its
 * velocity, holds the opponent (frame 0, with a sound), sheds a particle every 8 frames up to frame 24, and at frame 20
 * hits the opponent if it is still in reach, which starts a 60-frame cooldown. */
void Impmon_throw(Impmon *this, s32 frame) {
    Fighter *opponent;

    Fighter_lockSteering(&this->base);
    Fighter_throw(&this->base, frame);
    if (frame == 0 && this->throwCooldown != 0) {
        Fighter_stopActionClip(&this->base);
        return;
    }
    opponent = Fighter_getOpponent(&this->base);
    this->base.force.vx = ((s64)this->base.velocity.vx * -0x800) >> 12;
    if (frame == 0) {
        Fighter_playSound(&this->base, 0xA9);
        Fighter_hold(opponent, 20);
    }
    if (frame < 25 && (frame & 7) == 0) {
        Impmon_spawnThrowParticle(&this->base);
    }
    if (frame == 20 && Fighter_getOpponentInReach(&this->base, 0) != NULL) {
        /* ZERO_VECTOR is a VECTOR; only its first three words are read here */
        Fighter_takeHit(opponent, 0x208C0000, (Vec3 *)&ZERO_VECTOR, 0);
        this->throwCooldown = 60;
    }
}

/* Spawns the throw's particle 0x84 above the fighter, 24 a frame forward. */
void Impmon_spawnThrowParticle(Fighter *this) {
    Vec3 position;
    Vec3 velocity;
    Entity *child;

    Fighter_getPosition(this, &position);
    position.vy -= 0x84;
    velocity.vx = Fighter_getFacing(this) * 24;
    velocity.vy = 0;
    velocity.vz = 0;
    child = allocEntityMemory(0x58);
    if (child != NULL) {
        ImpmonThrowParticle_init(entityOperatorNewAt(0x58, child), this, &position, &velocity);
    }
    Fighter_addEntity(this, child);
}

/* Special move 1: Fighter's, with the voice at frame 0 and the projectile at frame 10. */
void Impmon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0xAC);
    }
    if (frame == 10) {
        Impmon_spawnSpecial1Projectile(this);
    }
}

/* Special move 1 in the air: Fighter's, with the voice and a sound at frame 0 and the projectile at frame 14; until
 * frame 15 the force brakes a sixteenth of the horizontal velocity and any fall. */
void Impmon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0xAC);
        Fighter_playSound(this, 0xA6);
    }
    if (frame == 14) {
        Impmon_spawnSpecial1Projectile(this);
    }
    if (frame < 15) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

/* Fires the special move 1's projectile 0x84 above the fighter, 144 a frame forward, with its sound. */
void Impmon_spawnSpecial1Projectile(Fighter *this) {
    Vec3 position;
    Vec3 velocity;
    Fight *fight;
    Entity *child;

    Fighter_getPosition(this, &position);
    position.vy -= 0x84;
    velocity.vx = Fighter_getFacing(this) * 144;
    velocity.vy = 0;
    velocity.vz = 0;
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0xD4);
    if (child != NULL) {
        ImpmonSpecial1Projectile_init(entityOperatorNewAt(0xD4, child), this, fight, &position, &velocity);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0xA7);
}

s32 Impmon_getSpecial2Distance(Impmon *this);
void Impmon_spawnSpecial2Effect(Impmon *this);

/* Special move 2: Fighter's; at frame 0 it keeps the start position and spawns the effect with a voice. From frame 6
 * it stops, playing the air special 2 clip once, when the fighter is more than 256 away from the start, the button
 * 0x10 is let go, or after frame 150. */
void Impmon_special2(Impmon *this, s32 frame) {
    Fighter_special2(&this->base, frame);
    if (frame == 0) {
        this->special2Frames = 0;
        this->special2Stopped = 0;
        Fighter_getPosition(&this->base, &this->special2Start);
        Impmon_spawnSpecial2Effect(this);
        Fighter_playVoice(&this->base, 0xAD);
    }
    if (this->special2Stopped) {
        return;
    }
    if (frame >= 6) {
        if (Impmon_getSpecial2Distance(this) > 256) {
            Impmon_stopSpecial2(this);
            Fighter_playActionClip(&this->base, FIGHTER_CLIP_AIR_SPECIAL2, 2, 0, 1);
        } else if (!(InputHistory_getHeld(Fight_getInput(Fighter_getScene(&this->base),
                                                          Fighter_getSide(&this->base))) & 0x10) ||
                   frame > 150) {
            Impmon_stopSpecial2(this);
            Fighter_playActionClip(&this->base, FIGHTER_CLIP_AIR_SPECIAL2, 2, 0, 1);
        }
    }
    this->special2Frames++;
}

/* Stops the special move 2: its effect spawns no more hitboxes. */
void Impmon_stopSpecial2(Impmon *this) {
    this->special2Stopped = 1;
}

/* How far the fighter has moved since the special move 2 started. */
s32 Impmon_getSpecial2Distance(Impmon *this) {
    Vec3 position;
    VECTOR delta;
    s32 x, y, z;

    Fighter_getPosition(&this->base, &position);
    /* The match depends on the difference reading everything before writing (as vecSub). */
    x = position.vx;
    y = position.vy;
    z = position.vz;
    x -= this->special2Start.vx;
    y -= this->special2Start.vy;
    z -= this->special2Start.vz;
    delta.vx = x;
    delta.vy = y;
    delta.vz = z;
    return vecGetLength(&delta);
}

/* The special move 2's effect (0x54 bytes): a quad turning at a point in front of the fighter, which spawns the
 * move's hitboxes while the move lasts (ImpmonSpecial2Effect_tick). */
typedef struct ImpmonSpecial2Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Impmon *fighter;
    /* 0x1C */ Fight *fight;
    /* 0x20 */ Vec3 position;
    /* 0x2C */ u8 unk2C[0x30 - 0x2C];
    /* 0x30 */ s32 facing;
    /* 0x34 */ s32 halfWidth;   /* 30, then 50 wider a frame up to 180; 30 narrower a frame once stopping */
    /* 0x38 */ s32 height;      /* 120 */
    /* 0x3C */ s32 angle;       /* the quad's Y rotation, 48 more a frame */
    /* 0x40 */ s32 hitboxCount; /* the hitboxes spawned so far */
    /* 0x44 */ s32 stopping;
    /* 0x48 */ s32 hitboxDelay; /* frames until the next hitbox */
    /* 0x4C */ s32 ticks;
    /* 0x50 */ s16 vramY;
} ImpmonSpecial2Effect;

ImpmonSpecial2Effect *ImpmonSpecial2Effect_init(ImpmonSpecial2Effect *this, Fighter *fighter, Vec3 *position,
                                                s32 facing,
                                                Fight *fight);

/* Spawns the special move 2's effect 384 in front of the fighter and 16 up, with its facing. */
void Impmon_spawnSpecial2Effect(Impmon *this) {
    Vec3 position;
    Fight *fight;
    Entity *child;

    Fighter_getPosition(&this->base, &position);
    position.vy -= 16;
    position.vx += Fighter_getFacing(&this->base) * 384;
    fight = Fighter_getScene(&this->base);
    child = allocEntityMemory(0x54);
    if (child != NULL) {
        ImpmonSpecial2Effect_init(entityOperatorNewAt(0x54, child), &this->base, &position,
                                  Fighter_getFacing(&this->base), fight);
    }
    Fighter_addEntity(&this->base, child);
}

extern const SpriteAnimRow D_800696EC;
extern const EntityVtableData IMPMON_THROW_PARTICLE_VTABLE;

/* Builds the throw's particle: Particle_init with the cell D_800696EC, size 0x33, grey, and the fighter's vramY. */
Entity *ImpmonThrowParticle_init(Entity *this, Fighter *fighter, Vec3 *position, Vec3 *velocity) {
    Particle_init((Particle *)this, &D_800696EC, (VECTOR *)position, (VECTOR *)velocity, 0x33, 0x646464,
                  Fighter_getVramY(fighter));
    this->vtable = &IMPMON_THROW_PARTICLE_VTABLE.entries;
    return this;
}

/* The grey fades by 8 a frame of age from 200 and the sprite grows by 10, then Particle_tick. */
void ImpmonThrowParticle_tick(Particle *this, s32 arg) {
    s32 gray = 200 - (this->age << 3);

    this->sprite.color = gray | (gray << 8) | (gray << 16);
    this->sprite.size += 10;
    Particle_tick(this, arg);
}

/* The throw's particle draw: the sprite in the camera as a rectangle of half width size / 2 and half height size
 * around its position, turned to the side it flies to, one OT slot further, with buildPolyFT4.
 * The match depends on taking the camera as the s32 the vtable passes and casting it in a local: the param's
 * REG_EQUIV would double its live length, and global-alloc would give ot $s1 before the camera. */
void ImpmonThrowParticle_draw(Particle *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;
    s32 side;
    s32 halfWidth;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    side = this->velocity.vx > 0 ? 1 : -1;
    shape.flags = 0;
    size = this->sprite.size;
    halfWidth = (size >> 1) * side;
    corners[0].vx = corners[2].vx = this->sprite.position.vx - halfWidth;
    corners[1].vx = corners[3].vx = this->sprite.position.vx + halfWidth;
    corners[0].vy = corners[1].vy = this->sprite.position.vy - size;
    corners[2].vy = corners[3].vy = this->sprite.position.vy + size;
    corners[0].vz = corners[2].vz = corners[1].vz = corners[3].vz = this->sprite.position.vz;
    Particle_buildShape(this, &shape, corners);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift + 1);
}

/* The special move 1's projectile (0xD4 bytes, a Projectile): every other frame it sheds ImpmonSpecial1Particle_init's
 * particles. */
typedef struct ImpmonSpecial1Projectile {
    /* 0x00 */ Projectile base;
    /* 0xC0 */ Fighter *fighter;
    /* 0xC4 */ Fight *fight;
    /* 0xC8 */ s32 unkC8; /* counts 0 to 5 in ImpmonSpecial1Projectile_tick */
    /* 0xCC */ u32 unkCC; /* a color, 0x707070 */
    /* 0xD0 */ u32 unkD0; /* a color, 0x303030 */
} ImpmonSpecial1Projectile;

extern const EntityVtableData IMPMON_SPECIAL1_PROJECTILE_VTABLE;
extern const VtableEntry IMPMON_SPECIAL1_PROJECTILE_HIT_VTABLE[];

/* Builds the special move 1's projectile: Projectile_init (size 0x60, 0x800, 3), its vtables, fighter, fight and two
 * colors; Hit_set with 0x5A81800 and 2. */
ImpmonSpecial1Projectile *ImpmonSpecial1Projectile_init(ImpmonSpecial1Projectile *this, Fighter *fighter, Fight *fight,
                                                        Vec3 *position, Vec3 *velocity) {
    Projectile_init(&this->base, fighter, position, velocity, 0x60, 0, 0x800, 3);
    this->base.parts.base.vtable = IMPMON_SPECIAL1_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &IMPMON_SPECIAL1_PROJECTILE_VTABLE.entries;
    this->fighter = fighter;
    this->fight = fight;
    this->unkC8 = 0;
    this->unkCC = 0x707070;
    this->unkD0 = 0x303030;
    Hit_set(&this->base.parts.base, 0x5A81800, 2);
    return this;
}
Entity *ImpmonSpecial1Particle_init(Entity *this, s32 arg1, VECTOR *pos, VECTOR *vel);

/* Every other frame sheds a particle (ImpmonSpecial1Particle_init) at its position, drifting back at a sixteenth of its
 * speed and up or down by -8..7 at random; unkC8 counts 0 to 5; then Projectile_tick. */
void ImpmonSpecial1Projectile_tick(ImpmonSpecial1Projectile *this, s32 arg) {
    VECTOR velocity;
    Entity *child;

    if (this->base.age & 1) {
        velocity.vy = (mersenneTwisterGenerate(&this->fight->random) & 0xF) - 8;
        velocity.vz = 0;
        velocity.vx = -this->base.velocity.vx >> 4;
        child = allocEntityMemory(0x58);
        if (child != NULL) {
            ImpmonSpecial1Particle_init(entityOperatorNewAt(0x58, child), (s32)this->fighter,
                                        (VECTOR *)&this->base.position,
                          &velocity);
        }
        entityAddSibling(&this->base.parts.entity, child);
    }
    this->unkC8++;
    if (this->unkC8 >= 6) {
        this->unkC8 = 0;
    }
    Projectile_tick(&this->base, arg);
}

/* On a hit: Hit_apply, the projectile's burst, then deletes itself. */
void ImpmonSpecial1Projectile_hit(ImpmonSpecial1Projectile *this, CollisionSphere *sum) {
    Hit_apply(&this->base.parts.base, sum);
    Projectile_spawnBurst(&this->base, 0);
    entityDelete(&this->base.parts.entity);
}

/* Draws the projectile: two quads of its two colors (unkCC, then unkD0), twice as wide behind it as in front and as
 * high as its radius, on the picture cell unkC8 selects, at its position, with buildPolyFT4. The match depends on
 * the width as a local (radius << 1) and on gte_loadRotTrans clobbering memory. */
void ImpmonSpecial1Projectile_draw(ImpmonSpecial1Projectile *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR p;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    s32 side;
    s32 r;
    s32 w;
    u8 u;
    u16 vramY;
    void *packet;

    if (this->unkCC | this->unkD0) {
        gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
        packet = PRIM_BUFFER_FREE;
        ot = camera->ot.slots;
        zShift = camera->zShift;
        side = this->base.velocity.vx < 0 ? -1 : 1;
        shape.flags = 0;
        shape.corners[0] = &corners[0];
        shape.corners[1] = &corners[1];
        shape.corners[2] = &corners[2];
        shape.corners[3] = &corners[3];
        r = this->base.radius;
        w = r << 1;
        p = *(VECTOR *)&this->base.position;
        u = (this->unkC8 << 5) + 0x40;
        corners[0].vx = corners[2].vx = (s16)p.vx - side * w;
        corners[0].vy = corners[1].vy = (s16)p.vy - r;
        corners[1].vx = corners[3].vx = (s16)p.vx + side * r;
        corners[2].vy = corners[3].vy = (s16)p.vy + r;
        corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = (s16)p.vz;
        vramY = this->base.vramY;
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x1F;
        if (this->unkCC != 0) {
            shape.color = this->unkCC;
            shape.clut = ((vramY + 0x7E) << 6) | 0x1C;
            shape.tpage = ((vramY & 0x100) >> 4) | 0x27 | ((vramY & 0x200) << 2);
            shape.flags = 9;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
        if (this->unkD0 != 0) {
            shape.color = this->unkD0;
            shape.clut = ((vramY + 0x7F) << 6) | 0x1C;
            shape.tpage = ((vramY & 0x100) >> 4) | 0x47 | ((vramY & 0x200) << 2);
            shape.flags = (shape.flags & ~3) | 0xA;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
        PRIM_BUFFER_FREE = packet;
    }
}

/* Constructs the special move 1's particle: Particle_initById with entry 9 of PARTICLE_ANIMS, 0x19 and 0x202080. */
Entity *ImpmonSpecial1Particle_init(Entity *this, s32 arg1, VECTOR *pos, VECTOR *vel) {
    Particle_initById((Particle *)this, 9, pos, vel, 0x19, 0x202080, 0);
    this->vtable = &IMPMON_SPECIAL1_PARTICLE_VTABLE.entries;
    return this;
}

/* The special move 1's particle's tick: nine times moves it by its velocity and fades its red (128 - 16 a step, green
 * and blue a quarter of it), then deletes it.
 * The match depends on the unit's -fno-cse-follow-jumps (Makefile): the else block reloads unk54. */
void ImpmonSpecial1Particle_tick(Particle *this, s32 arg) {
    if (this->age >= 9) {
        entityDelete(&this->entity);
    } else {
        /* The match depends on reading the three words before storing any, as vecAddInPlace does, and on counting
         * the step last. */
        s32 x = this->sprite.position.vx;
        s32 y = this->sprite.position.vy;
        s32 z = this->sprite.position.vz;
        s32 red;

        x += this->velocity.vx;
        y += this->velocity.vy;
        z += this->velocity.vz;
        this->sprite.position.vx = x;
        this->sprite.position.vy = y;
        this->sprite.position.vz = z;
        red = 0x80 - this->age * 16;
        this->sprite.color = red | ((red >> 2) << 8) | ((red >> 2) << 16);
        this->age++;
    }
}

/* Entry 0x14 of a Particle vtable: draws the sprite in the camera as a square of side 2 * size around its position,
 * with buildPolyFT4.
 * The match depends on the view matrix in a local and on the whole body in a do { } while (0) block opened before
 * the GTE load (without either, this and the scratchpad base swap $a2/$a3, or ot is read before the load). */
void ImpmonSpecial1Particle_draw(Particle *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    MATRIX *view = SCRATCH_VIEW_MATRIX;
    VECTOR p;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;

    do {
        gte_loadRotTrans(view);
        ot = camera->ot.slots;
        p.vx = this->sprite.position.vx;
        size = this->sprite.size;
        p.vy = this->sprite.position.vy;
        p.vz = this->sprite.position.vz;
        p.pad = this->sprite.position.pad;
        shape.flags = 0;
        corners[0].vx = corners[2].vx = (s16)p.vx - size;
        corners[1].vx = corners[3].vx = (s16)p.vx + size;
        corners[0].vy = corners[1].vy = (s16)p.vy - size;
        corners[2].vy = corners[3].vy = (s16)p.vy + size;
        corners[0].vz = corners[2].vz = corners[1].vz = corners[3].vz = p.vz;
        Particle_buildShape(this, &shape, corners);
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
    } while (0);
}

/* Builds the intro's effect for fighter, its fields 0. fight is not read (Impmon_intro passes it). */
ImpmonIntroEffect *ImpmonIntroEffect_init(ImpmonIntroEffect *this, Fighter *fighter, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &IMPMON_INTRO_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->position.vx = 0;
    this->position.vy = 0;
    this->position.vz = 0;
    this->position.pad = 0;
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->velocity.pad = 0;
    this->state = 0;
    /* the game clears 0x40 after 0x48 and 0x4C */
    this->cell = 0;
    this->unk4C = 0;
    this->distance = 0;
    this->ticks = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The intro effect's destructor. */
void ImpmonIntroEffect_destroy(Entity *this, s32 flags) {
    this->vtable = &IMPMON_INTRO_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Impmon's faces (Fighter_setFace): for each, the frame buffer rectangles it copies and where to. */
const RECT D_8006968C = { 0x170, 0x80, 16, 64 };
const RECT D_80069694 = { 0x140, 0xF2, 16, 1 };
const RECT D_8006969C = { 0x170, 0xC0, 16, 64 };
const RECT D_800696A4 = { 0x140, 0xEF, 16, 1 };
const RECT D_800696AC = { 0x160, 0xC0, 16, 64 };
const RECT D_800696B4 = { 0x140, 0xEE, 16, 1 };
const FaceMove D_800696BC[] = { { &D_8006968C, &D_8006969C }, { &D_80069694, &D_800696A4 } };
const FaceMove D_800696CC[] = { { &D_8006968C, &D_800696AC }, { &D_80069694, &D_800696B4 } };
const FaceEntry IMPMON_FACES[] = { { D_800696BC, 2 }, { D_800696CC, 2 } };
/* the throw's particle's animation: one 32 by 32 cell at (0x80, 0x20), stepped every 16 frames */
const SpriteAnimRow D_800696EC = { 0x80, 0x20, 32, 32, 32, 1, 0xF, 0x1E9C, 0x27 };
extern const VECTOR D_80069700;

const VECTOR D_80069700 = { 0, 0xC, 5, 0 };

/* Grows at the character's point 3 for 19 frames, flies forward at 48 until it has gone three quarters of the way to
 * the opponent (Fighter_getOpponentPosition), slows down for 3 frames, then fades and deletes itself; every frame but
 * the last moves it by its velocity. */
void ImpmonIntroEffect_tick(ImpmonIntroEffect *this) {
    Vec3 opponent;
    s32 dx;
    s32 x, y, z;

    switch (this->state) {
    case 0:
        this->counter = 0;
        this->state++;
        /* fallthrough */
    case 1:
        this->cell++;
        if (this->cell >= 3) {
            this->cell = 0;
        }
        if (this->unk4C < 60) {
            this->unk4C += 15;
        }
        Fighter_getNodePosition(this->fighter, &this->position, 3, &D_80069700);
        this->position.vy -= 0x33;
        this->counter++;
        if (this->counter < 19) {
            break;
        }
        this->velocity.vx = Fighter_getFacing(this->fighter) * 48;
        this->cell = 6;
        this->state++;
        /* fallthrough */
    case 2:
        this->cell++;
        if (this->cell >= 12) {
            this->cell = 6;
        }
        Fighter_getOpponentPosition(this->fighter, &opponent);
        dx = opponent.vx - this->position.vx;
        /* The match depends on the absolute value as a conditional expression (an if negates it in a copy). */
        dx = dx < 0 ? -dx : dx;
        if (this->distance < dx - (dx >> 2)) {
            break;
        }
        this->counter = 0;
        this->state++;
        /* fallthrough */
    case 3:
        this->cell++;
        if (this->cell >= 12) {
            this->cell = 6;
        }
        this->velocity.vx >>= 2;
        this->counter++;
        if (this->counter < 3) {
            break;
        }
        this->counter = 0;
        this->cell = 3;
        this->state++;
        break;
    case 4:
        this->velocity.vx >>= 2;
        this->unk4C += 30;
        this->cell++;
        if (this->cell < 6) {
            break;
        }
        entityDelete(&this->entity);
        return;
    }
    /* The match depends on the three words read before any store and on adding to distance before storing them. */
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    this->distance += this->velocity.vx < 0 ? -this->velocity.vx : this->velocity.vx;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->ticks++;
}

/*
 * The intro effect's draw: one FT4 of 2 * unk4C at position, mirrored with the velocity's sign.
 * The match depends on shape.color stored after the v + 0x1F bytes, and on the do { } while (0)
 * opened before uv0's u byte (without it &shape's addiu moves after the first v store).
 */
void ImpmonIntroEffect_draw(ImpmonIntroEffect *this, Camera *camera) {
    VECTOR p;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    s32 side;
    u_long *ot;
    s32 unk4C;
    u16 vramY;
    u8 u;
    s32 v;
    s32 tpage;
    void *packet;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    side = this->velocity.vx < 0 ? -1 : 1;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    unk4C = this->unk4C;
    p = *(VECTOR *)&this->position;
    corners[0].vy = corners[1].vy = (s16)p.vy - unk4C;
    corners[2].vy = corners[3].vy = (s16)p.vy + unk4C;
    corners[0].vx = corners[2].vx = (s16)p.vx - unk4C * side;
    corners[1].vx = corners[3].vx = (s16)p.vx + unk4C * side;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = (s16)p.vz;
    vramY = this->vramY;
    if (this->cell < 6) {
        v = 0x60;
        u = ((u8)this->cell << 5) + 0x40;
        shape.clut = ((vramY + (this->cell < 3 ? 0xEC : 0xEB)) << 6) | 0x1C;
    } else {
        v = 0;
        shape.clut = ((vramY + 0x7E) << 6) | 0x1C;
        u = ((u8)this->cell << 5) - 0x80;
    }
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0x1F;
    shape.color = 0x808080;
    tpage = ((vramY & 0x100) >> 4) | 0x27 | ((vramY & 0x200) << 2);
    packet = PRIM_BUFFER_FREE;
    do {
        UV_BYTES(shape.uv0)[0] = u;
        UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv0)[1] = v;
        shape.tpage = tpage;
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, camera->zShift);
    } while (0);
}

/* Builds the special move 2's effect for fighter at position, facing as given: 30 wide, 120 high, turned 0, with no
 * hitbox yet (the first comes the next tick). */
ImpmonSpecial2Effect *ImpmonSpecial2Effect_init(ImpmonSpecial2Effect *this, Fighter *fighter, Vec3 *position,
                                                s32 facing,
                                                Fight *fight) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &IMPMON_SPECIAL2_EFFECT_VTABLE.entries;
    this->fighter = (Impmon *)fighter;
    this->fight = fight;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->facing = facing;
    this->halfWidth = 30;
    this->height = 120;
    this->angle = 0;
    this->hitboxCount = 0;
    this->stopping = 0;
    this->hitboxDelay = 1;
    this->ticks = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 2 effect's destructor. */
void ImpmonSpecial2Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &IMPMON_SPECIAL2_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void ImpmonSpecial2Effect_spawnHitbox(ImpmonSpecial2Effect *this);
/* The special move 2's hitbox (0xD4 bytes): a sphere in the fight's list for its side that drops down and then runs
 * away along the facing, shedding no more than 0x800 of distance before it shrinks. */
typedef struct ImpmonSpecial2Hitbox {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Impmon *fighter;
    /* 0x88 */ VECTOR position;
    /* 0x98 */ VECTOR velocity;
    /* 0xA8 */ s32 facing;
    /* 0xAC */ s32 variant; /* picture row, 0-3 */
    /* 0xB0 */ s32 width;
    /* 0xB4 */ s32 width2;
    /* 0xB8 */ s32 shade;
    /* 0xBC */ s32 delay;
    /* 0xC0 */ s32 unkC0;
    /* 0xC4 */ s32 speed;
    /* 0xC8 */ s32 distance;
    /* 0xCC */ s32 ticks;
    /* 0xD0 */ u16 vramY;
} ImpmonSpecial2Hitbox;

ImpmonSpecial2Hitbox *ImpmonSpecial2Hitbox_init(ImpmonSpecial2Hitbox *this, Fighter *fighter, Vec3 *position,
                                                s32 facing,
                                                s32 index, Fight *fight);

/* Spawns a hitbox every hitboxDelay frames (half the count so far, plus 1) until the move stops or 150 frames
 * pass; the effect then widens no more, plays sound 0xA8 if it made any hitbox, and shrinks away. */
void ImpmonSpecial2Effect_tick(ImpmonSpecial2Effect *this) {
    Impmon *fighter;
    s32 stopped;

    fighter = this->fighter;
    stopped = fighter->special2Stopped;
    if (this->ticks > 150) {
        stopped = 1;
    }
    if (!stopped) {
        if (--this->hitboxDelay == 0) {
            ImpmonSpecial2Effect_spawnHitbox(this);
            this->hitboxDelay = (this->hitboxCount >> 1) + 1;
        }
    } else {
        if (!this->stopping && this->hitboxCount != 0) {
            Fighter_playSound(&fighter->base, 0xA8);
        }
        this->stopping = 1;
    }
    if (this->stopping) {
        this->halfWidth -= 30;
        if (this->halfWidth <= 0) {
            entityDelete(&this->entity);
            return;
        }
    } else if (this->halfWidth < 180) {
        this->halfWidth += 50;
    }
    this->angle += 48;
    this->ticks++;
}

/* Spawns the next hitbox at the effect's position, with its facing and the count of hitboxes before it. */
void ImpmonSpecial2Effect_spawnHitbox(ImpmonSpecial2Effect *this) {
    Entity *hitbox;

    hitbox = allocEntityMemory(0xD4);
    if (hitbox != NULL) {
        ImpmonSpecial2Hitbox_init(entityOperatorNewAt(0xD4, hitbox), &this->fighter->base, &this->position,
                                  this->facing,
                                  this->hitboxCount++, this->fight);
    }
    entityAddSibling(&this->entity, hitbox);
}

/* Draws the effect: a square of the half width in the flat (x z plane), turned by the angle around Y, then a ring of
 * 16 flat quads (a band of the half width and a half more, as high as height) in a picture of 32 by 32 pixels. */
extern MATRIX D_800108B4;

void ImpmonSpecial2Effect_draw(ImpmonSpecial2Effect *this, Camera *camera) {
    SVECTOR corners[4];
    MATRIX m;
    MATRIX *matrix;
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    s32 halfWidth;
    s32 height;
    s32 angle;
    s32 index;
    s32 sine, cosine;
    s32 outer;
    u16 vramY;
    void *packet;

    matrix = &m;
    packet = PRIM_BUFFER_FREE;
    m = D_800108B4;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    halfWidth = this->halfWidth;
    height = this->height;
    matrixTranslate(matrix, this->position.vx, this->position.vy, this->position.vz);
    matrixRotateY(matrix, this->angle);
    setModelMatrix(matrix);
    corners[0].vx = corners[2].vx = -halfWidth;
    corners[1].vx = corners[3].vx = halfWidth;
    corners[0].vy = corners[1].vy = 0;
    corners[2].vy = corners[3].vy = 0;
    corners[0].vz = corners[1].vz = halfWidth;
    corners[2].vz = corners[3].vz = -halfWidth;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x3F;
    vramY = this->vramY;
    shape.color = 0x808080;
    shape.clut = ((vramY + 0x7D) << 6) | 0x1C;
    shape.tpage = ((vramY & 0x100) >> 4) | 0x27 | ((vramY & 0x200) << 2);
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[0].vy = corners[1].vy = -height;
    corners[2].vy = corners[3].vy = 0;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x60;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x7F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x20;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x3F;
    vramY = this->vramY;
    shape.color = 0x404040;
    shape.clut = ((vramY + 0x7C) << 6) | 0x1C;
    shape.tpage = ((vramY & 0x100) >> 4) | 0x27 | ((vramY & 0x200) << 2);
    shape.flags |= 0xB;
    for (angle = 0; angle <= 0x1000; angle += 0x100) {
        index = angle & 0xFFF;
        sine = COS_SIN_TABLE[index].sin;
        cosine = COS_SIN_TABLE[index].cos;
        corners[0].vx = corners[1].vx;
        corners[2].vx = corners[3].vx;
        corners[0].vz = corners[1].vz;
        corners[2].vz = corners[3].vz;
        corners[1].vx = ((halfWidth + (halfWidth >> 1)) * sine) >> 12;
        corners[3].vx = (halfWidth * sine) >> 12;
        corners[1].vz = ((halfWidth + (halfWidth >> 1)) * cosine) >> 12;
        corners[3].vz = (halfWidth * cosine) >> 12;
        if (angle != 0) {
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

/* Builds the special move 2 hitbox of fighter at position, with the facing and the index of the effect's count: a
 * sphere of radius 0x60 in the fight's list for its side, disabled at first, knocking back 3276 along the facing. It
 * starts going up and a little forward at random (x -16..15, y -80..-49, picture row 0-3), waits index ticks once the
 * move has stopped; an even index raises its hit's kind to 1 (unkC0 is 1). */
ImpmonSpecial2Hitbox *ImpmonSpecial2Hitbox_init(ImpmonSpecial2Hitbox *this, Fighter *fighter, Vec3 *position,
                                                s32 facing, s32 index,
                                                Fight *fight) {
    VECTOR knockback;
    s32 x, y, z;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &IMPMON_SPECIAL2_HITBOX_VTABLE.entries;
    TrackedHit_init(&this->parts.unk18, fighter, 0x6AC0500, position, 0);
    CollisionSphere_init(&this->parts.part, position, 0x60, &this->parts.unk18);
    knockback.vx = facing * 3276;
    knockback.vy = 0;
    knockback.vz = 0;
    Hit_setKnockback(&this->parts.unk18.base, &knockback);
    this->parts.part.entity = &this->parts.entity;
    this->fighter = (Impmon *)fighter;
    this->parts.part.flags.bits.disabled = 1;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->velocity.vx = (mersenneTwisterGenerate(&fight->random) & 0x1F) - 0x10;
    this->velocity.vy = (mersenneTwisterGenerate(&fight->random) & 0x1F) - 0x50;
    this->velocity.vz = this->velocity.pad = 0;
    this->facing = facing;
    this->delay = index;
    this->unkC0 = 0;
    this->variant = mersenneTwisterGenerate(&fight->random) & 3;
    this->width = 8;
    this->width2 = 0;
    this->shade = 0;
    this->speed = 0;
    this->distance = 0;
    this->ticks = 0;
    this->vramY = Fighter_getVramY(fighter);
    if (!(this->delay & 1)) {
        this->unkC0 = 1;
        Hit_set(&this->parts.unk18.base, 0x6AC0500, 1);
    }
    if (Fighter_getSide(&this->fighter->base) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    return this;
}

/* The destructor of the UnkPartsEntity3C class of vtable IMPMON_SPECIAL2_HITBOX_VTABLE, which ImpmonSpecial2Hitbox_init
 * installs. */
void ImpmonSpecial2Hitbox_destroy(UnkPartsEntity3C *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &IMPMON_SPECIAL2_HITBOX_VTABLE.entries;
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

/* The hitbox's frame: moves by the velocity, the sphere with it. While the move runs the velocity's y eases by 8 to 0
 * and then the x stops; once it has stopped the x halves while delay (2 less a tick) lasts and then grows by 8 along
 * the facing, y 0. distance adds up |x|: under 0x800 the width grows by 4 up to 0x20, then it shrinks by 12 and the
 * hitbox deletes itself at 0; from 0x20 the sphere is enabled. When it touches something it sheds a spark (a sixteenth
 * of its velocity) and deletes itself; otherwise width2 follows (twice the width) and shade grows by 2 up to 0xC0. */
void ImpmonSpecial2Hitbox_tick(ImpmonSpecial2Hitbox *this) {
    VECTOR velocity;
    VECTOR *vel;
    Entity *child;
    s32 speed;
    s32 x, y, z;
    s32 vx, vy, vz;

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
    this->parts.part.position.vx = x;
    this->parts.part.position.vy = y;
    this->parts.part.position.vz = z;
    if (this->fighter->special2Stopped == 0) {
        if (vy != 0) {
            this->velocity.vy = vy + 8;
            if (this->velocity.vy >= 0) {
                this->velocity.vy = 0;
                this->velocity.vx = 0;
            }
        }
    } else {
        if (this->delay > 0) {
            this->delay -= 2;
            this->velocity.vx = vx >> 1;
            if (this->velocity.vx == -1) {
                this->velocity.vx = 0;
            }
        } else {
            this->velocity.vx = vx + (this->facing << 3);
        }
        this->velocity.vy = 0;
    }
    speed = this->velocity.vx < 0 ? -this->velocity.vx : this->velocity.vx;
    this->speed = speed;
    this->distance += speed;
    if (this->distance >= 0x800) {
        this->width -= 12;
        if (this->width <= 0) {
            entityDelete(&this->parts.entity);
            return;
        }
    } else if (this->width < 0x20) {
        this->width += 4;
    }
    if (this->width >= 0x20) {
        if (this->parts.part.flags.bits.disabled) {
            this->parts.part.flags.bits.disabled = 0;
        }
    }
    if (this->parts.part.flags.bits.touched) {
        vel = &velocity;
        velocity.vx = this->velocity.vx >> 4;
        velocity.vy = this->velocity.vy >> 4;
        velocity.vz = this->velocity.vz >> 4;
        child = allocEntityMemory(0x58);
        if (child != NULL) {
            func_8006D54C_init(entityOperatorNewAt(0x58, child), &this->position, vel, 0x80, 1);
        }
        entityAddSibling(&this->parts.entity, child);
        entityDelete(&this->parts.entity);
    } else {
        this->width2 = this->width << 1;
        this->shade += 2;
        if (this->shade > 0xC0) {
            this->shade = 0xC0;
        }
        this->ticks++;
    }
}

/* Draws the special move 2's hitbox: the picture of its variant, facing its way (4 widths by 2), and a second quad of
 * half size width2, shaded by shade. The match depends on the camera argument being cast from s32 (GCC then takes the
 * ot and zShift reads to conflict with the shape's stores, which keeps them first), on the doubling being a shift, and
 * on the variant and vramY being read before the last corner is set. */
void ImpmonSpecial2Hitbox_draw(ImpmonSpecial2Hitbox *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR position;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    s32 width;
    s32 halfWidth;
    s32 shade;
    u8 v;
    u16 vramY;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    zShift = camera->zShift;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    position = this->position;
    width = this->width;
    halfWidth = this->facing * (width << 1);
    corners[0].vx = corners[2].vx = position.vx - halfWidth;
    corners[1].vx = corners[3].vx = position.vx + halfWidth;
    corners[0].vy = corners[1].vy = position.vy - width;
    corners[2].vy = corners[3].vy = position.vy + width;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    v = (this->variant << 4) + 0x20;
    vramY = this->vramY;
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x40;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x5F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0xF;
    shape.color = 0x808080;
    shape.clut = getClut(0x1C0, vramY + 0x7B);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);

    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    width = this->width2;
    corners[0].vx = corners[2].vx = position.vx - width;
    corners[1].vx = corners[3].vx = position.vx + width;
    corners[0].vy = corners[1].vy = position.vy - width;
    corners[2].vy = corners[3].vy = position.vy + width;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz - 0x20;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x0F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xD0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xDF;
    shape.clut = getClut(0x200, 0x1FF);
    shape.tpage = getTPage(0, 1, 0x200, 0x100);
    shade = this->shade;
    shape.color = (shade >> 2) | ((shade >> 2) << 8) | (shade << 16);
    shape.flags = (shape.flags & ~3) | 9;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

/* The throw particle's destructor, a copy of Particle's (game has 15 identical ones). */
void ImpmonThrowParticle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void ImpmonSpecial1Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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
void ImpmonSpecial1Particle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData IMPMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImpmonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, ImpmonSpecial2Hitbox_draw),
        VTABLE_ENTRY(0, ImpmonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData IMPMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImpmonSpecial2Effect_tick),
        VTABLE_ENTRY(0, ImpmonSpecial2Effect_draw),
        VTABLE_ENTRY(0, ImpmonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData IMPMON_INTRO_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImpmonIntroEffect_tick),
        VTABLE_ENTRY(0, ImpmonIntroEffect_draw),
        VTABLE_ENTRY(0, ImpmonIntroEffect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData IMPMON_SPECIAL1_PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImpmonSpecial1Particle_tick),
        VTABLE_ENTRY(0, ImpmonSpecial1Particle_draw),
        VTABLE_ENTRY(0, ImpmonSpecial1Particle_destroy),
    },
    VTABLE_END,
};

const VtableEntry IMPMON_SPECIAL1_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, ImpmonSpecial1Projectile_hit),
    VTABLE_ENTRY(-0x18, ImpmonSpecial1Projectile_destroy),
    VTABLE_END,
};

const EntityVtableData IMPMON_SPECIAL1_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImpmonSpecial1Projectile_tick),
        VTABLE_ENTRY(0, ImpmonSpecial1Projectile_draw),
        VTABLE_ENTRY(0, ImpmonSpecial1Projectile_destroy),
    },
    VTABLE_END,
};

const EntityVtableData IMPMON_THROW_PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImpmonThrowParticle_tick),
        VTABLE_ENTRY(0, ImpmonThrowParticle_draw),
        VTABLE_ENTRY(0, ImpmonThrowParticle_destroy),
    },
    VTABLE_END,
};

const FighterVtableData IMPMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Impmon_destroy),
        },
        VTABLE_ENTRY(0, Impmon_endMove),
        VTABLE_ENTRY(0, Fighter_hitOpponent),
        VTABLE_ENTRY(0, Impmon_handleInput),
        VTABLE_ENTRY(0, Impmon_intro),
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
        VTABLE_ENTRY(0, Impmon_attack3),
        VTABLE_ENTRY(0, Fighter_upAttack),
        VTABLE_ENTRY(0, Fighter_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Impmon_throw),
        VTABLE_ENTRY(0, Impmon_special1),
        VTABLE_ENTRY(0, Impmon_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Impmon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
