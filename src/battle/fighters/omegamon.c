/* Omegamon (CHARACTER_OMEGAMON): the fighter createFighter builds for it, its moves (a throw that carries the
 * opponent on a node), and the entities they spawn: the special move 1's projectile and flashes, the special move
 * 2's hitbox, and the special move 3's two hitbox chains. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/game/game_state.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/sin_cos.h"
#include "gte.h"

struct OmegamonSpecial1Projectile *OmegamonSpecial1Projectile_init(struct OmegamonSpecial1Projectile *this,
                                                                   Fighter *owner, Fight *fight, VECTOR *pos,
                                                                   VECTOR *vel);
Entity *OmegamonSpecial2Hitbox_init(Entity *this, Fighter *owner, Fight *fight, Vec3 *pos, s32 facing, s32 arg5);
struct OmegamonSpecial3FirstHitbox *OmegamonSpecial3FirstHitbox_init(struct OmegamonSpecial3FirstHitbox *this,
                                                                     Fighter *owner, Fight *fight, Vec3 *pos, Vec3 *vel,
                                                                     s32 index);
struct OmegamonSpecial3SecondHitbox *OmegamonSpecial3SecondHitbox_init(struct OmegamonSpecial3SecondHitbox *this,
                                                                       Fighter *owner, Fight *fight, Vec3 *pos,
                                                                       Vec3 *vel, s32 index);
OmegamonSpecial1Flash *OmegamonSpecial1Flash_init(OmegamonSpecial1Flash *this, Fighter *owner);
OmegamonSpecial1Flash *OmegamonSpecial1GrowingFlash_init(OmegamonSpecial1Flash *this, Fighter *owner);
extern const VECTOR OMEGAMON_SPECIAL1_PROJECTILE_OFFSET;
extern const VECTOR OMEGAMON_SPECIAL1_FLASH_MOTION[2];
extern const VECTOR OMEGAMON_SPECIAL1_GROWING_FLASH_MOTION[2];
extern const EntityVtableData OMEGAMON_SPECIAL3_SECOND_HITBOX_VTABLE;
extern const EntityVtableData OMEGAMON_SPECIAL3_FIRST_HITBOX_VTABLE;
extern const EntityVtableData OMEGAMON_SPECIAL2_HITBOX_VTABLE;
extern const EntityVtableData OMEGAMON_SPECIAL1_GROWING_FLASH_VTABLE;
extern const EntityVtableData OMEGAMON_SPECIAL1_FLASH_VTABLE;
extern const EntityVtableData OMEGAMON_SPECIAL1_TRAIL_PARTICLE_VTABLE;
extern const FighterVtableData OMEGAMON_VTABLE;
extern const SpriteAnimRow OMEGAMON_SPECIAL1_FLASH_SPRITE;
extern const SpriteAnimRow OMEGAMON_SPECIAL1_GROWING_FLASH_SPRITE;

/* Omegamon's class (CHARACTER_OMEGAMON). */
typedef struct Omegamon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ Fighter *heldOpponent; /* the opponent, carried by the throw from frame 7 */
    /* 0x4A8 */ s32 special3FirstHit;  /* a first-chain link was touched: every link's part stays disabled */
    /* 0x4AC */ s32 special3SecondHit; /* a second-chain link struck a fighter */
} Omegamon;

/* Builds Omegamon: a Fighter with its own vtable. */
Fighter *Omegamon_init(Fighter *this) {
    Fighter_init(this);
    this->entity.vtable = &OMEGAMON_VTABLE.entries.entity;
    return this;
}

/* Omegamon's destructor. */
void Omegamon_destroy(Entity *this, s32 flags) {
    this->vtable = &OMEGAMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Ends a move: detaches the opponent (Fighter_detach). */
void Omegamon_endMove(Fighter *this) {
    Fighter_detach(Fighter_getOpponent(this));
}

void Omegamon_attack2(Fighter *this, s32 frame) {
    const FighterParams *params = Fighter_getParams(this);
    const s32 *lunge = &params->attacks[1].lungeX;
    s64 lungeX;
    s32 drag;

    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_ATTACK2, 0, 0, -1);
        this->hitDamage = params->attacks[1].hitDamage;
    }
    if (frame == 4) {
        lungeX = (s64)params->attacks[1].lungeX * this->mass >> 16;
        this->force.vx += (s32)lungeX * Fighter_getFacing(this);
        this->force.vy -= (s64)lunge[1] * this->mass >> 16;
    }
    if (frame >= 5) {
        drag = (s64)this->velocity.vx * lunge[2] >> 12;
        this->force.vx += drag;
    }
    if (frame >= params->attacks[1].firstActiveFrame && frame <= params->attacks[1].lastActiveFrame) {
        Fighter_setAttackParts(this, params->attacks[1].parts);
    } else {
        this->attackParts = 0;
    }
    if (frame > lunge[3]) {
        Fighter_setCancelable(this);
    }
}

/* Two trail nodes used by Omegamon_attack3. */
const TrailPoint OMEGAMON_ATTACK3_TRAIL_POINTS[] = {
    { 5, { -0x60, 0x180, 0, 0 }, { 0x00, 0x00, 0x00, 0x00 } },
    { 5, { -0xA8, 0x2A0, 0, 0 }, { 0xFF, 0x40, 0x40, 0x00 } },
};

/* Third attack: lunges on frame 0, lands two hits on frames 3 and 14 (halving the base damage from attacks[1], with
 * knockback flag 0x40000000 on the second hit), and spawns a 2-node Trail on frame 10. */
void Omegamon_attack3(Fighter *this, s32 frame) {
    const FighterParams *params = Fighter_getParams(this);
    const s32 *lunge = &params->attacks[1].lungeX;
    s32 damageBase = params->attacks[1].hitDamage & 0x3FFFF;
    s32 damageFlags = params->attacks[1].hitDamage & 0xFFFC0000;
    s64 lungeX;
    Entity *trail;

    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_ATTACK3, 0, 0, -1);
        lungeX = (s64)params->attacks[1].lungeX * this->mass >> 16;
        this->force.vx += (s32)lungeX * Fighter_getFacing(this);
        this->force.vy -= (s64)lunge[1] * this->mass >> 16;
        this->attackParts = 0;
        break;
    case 3:
        Fighter_setAttackParts(this, 0x80);
        this->hitDamage = (damageBase >> 1) | damageFlags;
        this->hitKnockback.vx = Fighter_getFacing(this) * 0x31C4;
        break;
    case 6:
        this->attackParts = 0;
        break;
    case 14:
        Fighter_setAttackParts(this, 0x80);
        this->hitDamage = (damageBase >> 1) | damageFlags | 0x40000000;
        this->hitKnockback.vx = Fighter_getFacing(this) * 0x31C4;
        this->hitKnockback.vy = -0x31C4;
        break;
    }
    if (frame == 10) {
        trail = allocEntityMemory(0x690);
        if (trail != NULL) {
            Trail_init(entityOperatorNewAt(0x690, trail), this, OMEGAMON_ATTACK3_TRAIL_POINTS, 2, 12, 7);
        }
        Fighter_addEntity(this, trail);
    }
}


/* Throw: Fighter's; at frame 0 the opponent is held (Fighter_hold(8)); at frame 7, unless no opponent is in reach (then
 * Fighter_stopActionClip), it is held (14), takes a clip by its character, is attached to node 13 and its model moved
 * by its height; at frame 20, unless it was let go, it is hit forward and detached. */
void Omegamon_throw(Omegamon *this, s32 frame) {
    Fighter *opponent;
    Model *model;
    s32 clip;
    s16 side;
    s32 alone;
    Vec3 vel;

    Fighter_throw(&this->base, frame);
    opponent = Fighter_getOpponent(&this->base);
    if (frame == 0) {
        Fighter_hold(opponent, 8);
    }
    if (frame == 7) {
        if (Fighter_getOpponentInReach(&this->base, 0) != NULL) {
            switch (Fighter_getCharacter(opponent)) {
            case CHARACTER_METALGARURUMON:
            case CHARACTER_TERRIERMON:
                clip = 3;
                break;
            case CHARACTER_WORMMON:
                clip = 32;
                break;
            case CHARACTER_STINGMON:
            case CHARACTER_GOKUMON:
                clip = 13;
                break;
            default:
                clip = 4;
                break;
            }
            Fighter_hold(opponent, 14);
            Fighter_setClip(opponent, clip, 2, 0);
            Fighter_attachTo(opponent, &this->base, 13);
            this->heldOpponent = opponent;
            model = opponent->model;
            model->group.object.transform.valid = 0;
            if (Fighter_getParams(opponent)->height < 0x80) {
                model->group.object.transform.local.m.t[0] = 0x20;
                model->group.object.transform.local.m.t[1] = 0xC0;
                model->group.object.transform.local.m.t[2] = -0x80;
            } else {
                model->group.object.transform.local.m.t[0] = 0x20;
                model->group.object.transform.local.m.t[1] = 0xC0;
                model->group.object.transform.local.m.t[2] = -0xE0;
            }
        } else {
            Fighter_stopActionClip(&this->base);
            return;
        }
    }
    if (frame == 20) {
        /* The match depends on listIsAlone(&this->heldOpponent->entity.link) computed as a value (xor, sltiu). */
        alone = this->heldOpponent->entity.link.next == &this->heldOpponent->entity.link
                && &this->heldOpponent->entity.link == this->heldOpponent->entity.link.prev;
        if (!alone) {
            /* side is a halfword: the game sign-extends the result (sll, sra) before the multiply */
            side = Fighter_getFacing(&this->base);
            vel.vx = side * 21840;
            vel.vy = -0x38E0;
            vel.vz = 0;
            Fighter_takeHit(opponent, 0x5A8C3500, &vel, 0);
            Fighter_detach(opponent);
        }
    }
}

void Omegamon_spawnSpecial1Projectile(Fighter *this);
void Omegamon_spawnSpecial1Flash(Fighter *this);
void Omegamon_spawnSpecial1GrowingFlash(Fighter *this);

/* Special move 1: Fighter's; the voice at frame 0, the flash at frame 8, the second flash and the projectile at frame
 * 9. */
void Omegamon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0xC3);
    }
    if (frame == 8) {
        Omegamon_spawnSpecial1Flash(this);
    }
    if (frame == 9) {
        Omegamon_spawnSpecial1GrowingFlash(this);
        Omegamon_spawnSpecial1Projectile(this);
    }
}

/* Special move 1 in the air: as on the ground; before frame 10 the force brakes a sixteenth of the horizontal velocity
 * and any fall. */
void Omegamon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0xC3);
    }
    if (frame == 8) {
        Omegamon_spawnSpecial1Flash(this);
    }
    if (frame == 9) {
        Omegamon_spawnSpecial1GrowingFlash(this);
        Omegamon_spawnSpecial1Projectile(this);
    }
    if (frame < 10) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

const VECTOR OMEGAMON_SPECIAL1_PROJECTILE_OFFSET = { 0, 0, 0, 0 };

/* Fires the special move 1's projectile from node 4 moved by OMEGAMON_SPECIAL1_PROJECTILE_OFFSET, 192 a frame forward,
 * with its sound. */
void Omegamon_spawnSpecial1Projectile(Fighter *this) {
    VECTOR pos;
    VECTOR vel;
    Fight *fight;
    Entity *child;

    Fighter_getNodePosition(this, &pos, 4, &OMEGAMON_SPECIAL1_PROJECTILE_OFFSET);
    vel.vx = Fighter_getFacing(this) * 192;
    vel.vy = 0;
    vel.vz = 0;
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0xE4);
    if (child != NULL) {
        OmegamonSpecial1Projectile_init(entityOperatorNewAt(0xE4, child), this, fight, &pos, &vel);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0xBE);
}

/* Creates the special move 1's flash (0x5C bytes) with g++'s new, and hands it to Fighter_addEntity. */
void Omegamon_spawnSpecial1Flash(Fighter *this) {
    Entity *child = allocEntityMemory(0x5C);

    if (child != NULL) {
        OmegamonSpecial1Flash_init(entityOperatorNewAt(0x5C, child), this);
    }
    Fighter_addEntity(this, child);
}

/* Creates the special move 1's growing flash (0x5C bytes) with g++'s new, and hands it to Fighter_addEntity. */
void Omegamon_spawnSpecial1GrowingFlash(Fighter *this) {
    Entity *child = allocEntityMemory(0x5C);

    if (child != NULL) {
        OmegamonSpecial1GrowingFlash_init(entityOperatorNewAt(0x5C, child), this);
    }
    Fighter_addEntity(this, child);
}

void Omegamon_spawnSpecial2Hitbox(Fighter *this, s32 arg);

/* Special move 2: Fighter_special2; frame 0 the voice and Fighter_setSpecial2Cooldown(0x2A), the hitboxes at frames 7
 * and 17, a push forward at frame 22, and from frame 23 a force of half the velocity against it. */
void Omegamon_special2(Omegamon *this, s32 frame) {
    s64 push;

    Fighter_special2(&this->base, frame);
    if (frame == 0) {
        Fighter_playVoice(&this->base, 0xC4);
        Fighter_setSpecial2Cooldown(&this->base, 0x2A);
    }
    if (frame == 7) {
        Omegamon_spawnSpecial2Hitbox(&this->base, 0);
    }
    if (frame == 17) {
        Omegamon_spawnSpecial2Hitbox(&this->base, 1);
    }
    if (frame == 22) {
        push = ((s64)this->base.mass * 0x4718) >> 16;
        this->base.force.vx += (s32)push * Fighter_getFacing(&this->base);
    }
    if (frame >= 23) {
        this->base.force.vx = ((s64)this->base.velocity.vx * -0x800) >> 12;
    }
}

/* Spawns the special move 2's hitbox 0x180 in front of the fighter and 0x133 up, toward its facing, with arg and its
 * sound. */
void Omegamon_spawnSpecial2Hitbox(Fighter *this, s32 arg) {
    s32 facing;
    Vec3 pos;
    Fight *fight;
    Entity *child;

    facing = Fighter_getFacing(this);
    Fighter_getPosition(this, &pos);
    pos.vx += facing * 0x180;
    pos.vy -= 0x133;
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0xC0);
    if (child != NULL) {
        OmegamonSpecial2Hitbox_init(entityOperatorNewAt(0xC0, child), this, fight, &pos, facing, arg);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0xBF);
}

void Omegamon_spawnSpecial3FirstHitbox(Omegamon *this);
void Omegamon_spawnSpecial3SecondHitbox(Omegamon *this);

/* Special move 3: Fighter's; at frame 0 12 invulnerable frames, Fighter_addGauge(-0x10000) and the voice; the first
 * hitbox at frame 18, the second at frame 38. */
void Omegamon_special3(Omegamon *this, s32 frame) {
    Fighter_special3(&this->base, frame);
    if (frame == 0) {
        this->base.invulnerableFrames = 12;
        Fighter_addGauge(&this->base, -0x10000);
        Fighter_playVoice(&this->base, 0xC5);
    }
    if (frame == 18) {
        Omegamon_spawnSpecial3FirstHitbox(this);
    }
    if (frame == 38) {
        Omegamon_spawnSpecial3SecondHitbox(this);
    }
}

/* Clears special3FirstHit and creates the special move 3's first hitbox (0xD8 bytes) 0x120 in front of the
 * character, moving 128 a frame toward Fighter_getFacing's facing; hands it to Fighter_addEntity and plays
 * sound 0xC0. */
void Omegamon_spawnSpecial3FirstHitbox(Omegamon *this) {
    s32 facing;
    Vec3 pos;
    Vec3 vel;
    Fight *fight;
    Entity *child;

    this->special3FirstHit = 0;
    facing = Fighter_getFacing(&this->base);
    Fighter_getPosition(&this->base, &pos);
    vel.vx = facing * 128;
    vel.vy = 0;
    vel.vz = 0;
    pos.vx += facing * 0x120;
    fight = Fighter_getScene(&this->base);
    child = allocEntityMemory(0xD8);
    if (child != NULL) {
        OmegamonSpecial3FirstHitbox_init(entityOperatorNewAt(0xD8, child), &this->base, fight, &pos, &vel, 0);
    }
    Fighter_addEntity(&this->base, child);
    Fighter_playSound(&this->base, 0xC0);
}

/* As Omegamon_spawnSpecial3FirstHitbox with special3SecondHit, the special move 3's second hitbox (0xD4 bytes), 0x180
 * in front and 0x180 up, moving 160 a frame. */
void Omegamon_spawnSpecial3SecondHitbox(Omegamon *this) {
    s32 facing;
    Vec3 pos;
    Vec3 vel;
    Fight *fight;
    Entity *child;

    this->special3SecondHit = 0;
    facing = Fighter_getFacing(&this->base);
    Fighter_getPosition(&this->base, &pos);
    vel.vx = facing * 160;
    vel.vy = 0;
    vel.vz = 0;
    pos.vx += facing * 0x180;
    pos.vy -= 0x180;
    fight = Fighter_getScene(&this->base);
    child = allocEntityMemory(0xD4);
    if (child != NULL) {
        OmegamonSpecial3SecondHitbox_init(entityOperatorNewAt(0xD4, child), &this->base, fight, &pos, &vel, 0);
    }
    Fighter_addEntity(&this->base, child);
    Fighter_playSound(&this->base, 0xC0);
}

extern const EntityVtableData OMEGAMON_SPECIAL1_PROJECTILE_VTABLE;
extern const VtableEntry OMEGAMON_SPECIAL1_PROJECTILE_HIT_VTABLE[];

/* The special move 1's projectile (0xE4 bytes, a Projectile): it keeps its owner, the fight and a tail, drawn as a
 * trail from the tail to its position. */
typedef struct OmegamonSpecial1Projectile {
    /* 0x00 */ Projectile base;
    /* 0xC0 */ Fighter *owner;
    /* 0xC4 */ Fight *fight;
    /* 0xC8 */ Vec3 tail; /* where it started; its x follows at an eighth of the speed */
    /* 0xD4 */ s32 tailPad;
    /* 0xD8 */ s32 animFrame; /* 0, 1, 2 over and over (the draw's texture column) */
    /* 0xDC */ s32 ending;    /* set by OmegamonSpecial1Projectile_hit or once past its range */
    /* 0xE0 */ s32 life;      /* 0x80, 20 less a frame once ending; deleted at 0 */
} OmegamonSpecial1Projectile;

/* Builds the special move 1's projectile for owner at pos, moving by vel: Projectile_init (size 0x80, hit 0x6A82400,
 * 0x1000, 3), its vtables, the owner, the fight and its tail where it starts. */
OmegamonSpecial1Projectile *OmegamonSpecial1Projectile_init(OmegamonSpecial1Projectile *this, Fighter *owner,
                                                            Fight *fight, VECTOR *pos, VECTOR *vel) {
    s32 x, y, z;

    Projectile_init(&this->base, owner, (Vec3 *)pos, (Vec3 *)vel, 0x80, 0x6A82400, 0x1000, 3);
    this->base.parts.base.vtable = OMEGAMON_SPECIAL1_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &OMEGAMON_SPECIAL1_PROJECTILE_VTABLE.entries;
    this->owner = owner;
    this->fight = fight;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->life = 0x80;
    this->animFrame = 0;
    this->ending = 0;
    this->tail.vx = x;
    this->tail.vy = y;
    this->tail.vz = z;
    return this;
}

void OmegamonSpecial1Projectile_spawnTrailParticle(OmegamonSpecial1Projectile *this);

/* The special move 1 projectile's frame: puffs a trail particle, moves by its velocity (the tail's x an eighth as
 * fast) and carries its hit part along, 0x80 wider than its radius; once it has gone its range or hit, it slows to
 * half speed, shrinks by an eighth of maxRadius and fades by 20 a frame, and deletes itself when either is gone. */
void OmegamonSpecial1Projectile_tick(OmegamonSpecial1Projectile *this) {
    s32 x, y, z;

    OmegamonSpecial1Projectile_spawnTrailParticle(this);
    if (++this->animFrame >= 3) {
        this->animFrame = 0;
    }
    /* The match depends on the vector sum reading everything before writing (as vecAddInPlace). */
    x = this->base.position.vx;
    y = this->base.position.vy;
    z = this->base.position.vz;
    x += this->base.velocity.vx;
    y += this->base.velocity.vy;
    z += this->base.velocity.vz;
    this->base.position.vx = x;
    this->base.position.vy = y;
    this->base.position.vz = z;
    /* The match depends on the tail moving before the hit part takes the position */
    this->tail.vx += this->base.velocity.vx >> 3;
    this->base.parts.part.position = this->base.position;
    this->base.parts.part.radius = this->base.radius + 0x80;
    this->base.distance += this->base.speed;
    if (this->base.distance > this->base.range) {
        this->ending = 1;
    }
    if (this->ending == 0) {
        this->base.radius += (this->base.maxRadius - this->base.radius) >> 2;
    } else {
        this->base.velocity.vx >>= 1;
        this->base.radius -= this->base.maxRadius >> 3;
        this->life -= 20;
        if (this->base.radius <= 0 || this->life <= 0) {
            entityDelete(&this->base.parts.entity);
            return;
        }
    }
    this->base.age++;
}

/* On a hit: Hit_apply, then starts ending, disables its sphere and spawns its burst (4). */
void OmegamonSpecial1Projectile_hit(OmegamonSpecial1Projectile *this, CollisionSphere *sum) {
    Hit_apply(&this->base.parts.base, sum);
    this->ending = 1;
    this->base.parts.part.flags.bits.disabled = 1;
    Projectile_spawnBurst(&this->base, 4);
}

/* OmegamonSpecial1Projectile_draw's tables, both read at the index of its inner loop, 0 to 7 (the last two entries
 * of the first are never read). */
s16 D_800D3368[10] = { 4, 7, 6, 5, 4, 3, 2, 1, 0, 0 };
s16 D_800D337C[8] = { 0x30, 0x60, 0x70, 0x80, 0x90, 0xA0, 0xB0, 0xC0 };

void OmegamonSpecial1Projectile_draw(OmegamonSpecial1Projectile *this, Camera *camera);
INCLUDE_ASM("game/nonmatchings/fighters/omegamon", OmegamonSpecial1Projectile_draw);

Entity *OmegamonSpecial1TrailParticle_init(Entity *this, s32 owner, VECTOR *pos, VECTOR *vel);

/* Spawns the special move 1's trail particle (0x58 bytes) at the projectile's position as a sibling, moving back at a
 * 16th of its x speed and up by 13 to 20 (a random of the owner's Fight). */
void OmegamonSpecial1Projectile_spawnTrailParticle(OmegamonSpecial1Projectile *this) {
    VECTOR velocity;
    Entity *child;

    /* the game copies all four words (0x9C too) before it overwrites three of them */
    velocity.vx = this->base.velocity.vx;
    velocity.vy = this->base.velocity.vy;
    velocity.vz = this->base.velocity.vz;
    velocity.pad = this->base.velocityPad;
    velocity.vy = (mersenneTwisterGenerate(&this->fight->random) & 7) - 20;
    velocity.vz = 0;
    velocity.vx = -this->base.velocity.vx >> 4;
    child = allocEntityMemory(0x58);
    if (child != NULL) {
        OmegamonSpecial1TrailParticle_init(entityOperatorNewAt(0x58, child), (s32)this->owner,
                                           (VECTOR *)&this->base.position, &velocity);
    }
    entityAddSibling(&this->base.parts.entity, child);
}

/* Constructs the special move 1's trail particle: Particle_initById with entry 9 of PARTICLE_ANIMS, 0x19 and 0x802020.
 */
Entity *OmegamonSpecial1TrailParticle_init(Entity *this, s32 owner, VECTOR *pos, VECTOR *vel) {
    Particle_initById((Particle *)this, 9, pos, vel, 0x19, 0x802020, 0);
    this->vtable = &OMEGAMON_SPECIAL1_TRAIL_PARTICLE_VTABLE.entries;
    return this;
}

/* The special move 1's trail particle's tick: eleven times moves it by its velocity and fades its blue (200 - 16 a
 * step, red and green a quarter of it), then deletes it. The match depends on the unit's -fno-cse-follow-jumps
 * (Makefile): the else block reloads unk54. */
void OmegamonSpecial1TrailParticle_tick(Particle *this, s32 arg) {
    if (this->age >= 11) {
        entityDelete(&this->entity);
    } else {
        /* The match depends on reading the three words before storing any, as vecAddInPlace does, and on counting
         * the step last. */
        s32 x = this->sprite.position.vx;
        s32 y = this->sprite.position.vy;
        s32 z = this->sprite.position.vz;
        s32 blue;

        x += this->velocity.vx;
        y += this->velocity.vy;
        z += this->velocity.vz;
        this->sprite.position.vx = x;
        this->sprite.position.vy = y;
        this->sprite.position.vz = z;
        blue = 200 - this->age * 16;
        this->sprite.color = (blue >> 2) | ((blue >> 2) << 8) | (blue << 16);
        this->age++;
    }
}

/* Draws the trail particle: the sprite in the camera as a square of side 2 * size around its position,
 * with buildPolyFT4.
 * The match depends on the view matrix in a local and on the whole body in a do { } while (0) block opened before
 * the GTE load (without either, this and the scratchpad base swap $a2/$a3, or ot is read before the load). */
void OmegamonSpecial1TrailParticle_draw(Particle *this, s32 arg) {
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

const VECTOR OMEGAMON_SPECIAL1_FLASH_MOTION[2] = {
    { 0, 0, 0, 0 },
    { 0, 0x66, 0, 0 },
};

/* Constructs the special move 1's flash of owner with the sprite frame OMEGAMON_SPECIAL1_FLASH_SPRITE, at the owner's
 * point 4 moved by OMEGAMON_SPECIAL1_FLASH_MOTION[1] and moving by OMEGAMON_SPECIAL1_FLASH_MOTION[0]. */
OmegamonSpecial1Flash *OmegamonSpecial1Flash_init(OmegamonSpecial1Flash *this, Fighter *owner) {
    s32 flags = Fighter_getVramY(owner);
    /* The match depends on frame, read into a local before entityInit. */
    const SpriteAnimRow *frame = &OMEGAMON_SPECIAL1_FLASH_SPRITE;
    VECTOR pos;

    entityInit(&this->base.entity, 0);
    spriteAnimInit(&this->base.sprite, frame, flags);
    this->base.entity.vtable = &OMEGAMON_SPECIAL1_FLASH_VTABLE.entries;
    this->owner = owner;
    Fighter_getNodePosition(owner, &pos, 4, &OMEGAMON_SPECIAL1_FLASH_MOTION[1]);
    Particle_setMotion(&this->base, &pos, &OMEGAMON_SPECIAL1_FLASH_MOTION[0], 0x133, 0x808080);
    this->base.sprite.size = 0x133;
    return this;
}

/* The special move 1's flash's tick: five times fades its grey by 32 from 150, then deletes it.
 * The match depends on the unit's -fno-cse-follow-jumps (Makefile): the else block reloads unk54. */
void OmegamonSpecial1Flash_tick(OmegamonSpecial1Flash *this, s32 arg) {
    if (this->base.age >= 5) {
        entityDelete(&this->base.entity);
    } else {
        s32 grey = 150 - this->base.age * 32;

        this->base.sprite.color = grey | (grey << 8) | (grey << 16);
        this->base.age++;
    }
}

/* Draws the flash: the sprite in the camera as a square of side 2 * size around pos, mirrored by
 * the owner's side (Fighter_getFacing), one OT slot further, with buildPolyFT4. */
void OmegamonSpecial1Flash_draw(OmegamonSpecial1Flash *this, Camera *camera) {
    VECTOR pos;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;
    s32 side;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    side = Fighter_getFacing(this->owner);
    /* The match depends on size read before the pos copy. */
    size = this->base.sprite.size;
    pos = this->base.sprite.position;
    corners[0].vx = corners[1].vx = pos.vx - size * side;
    corners[2].vx = corners[3].vx = pos.vx + size * side;
    corners[0].vy = corners[2].vy = pos.vy - size;
    corners[1].vy = corners[3].vy = pos.vy + size;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = pos.vz;
    shape.flags = 0;
    Particle_buildShape(&this->base, &shape, corners);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift + 1);
}

const VECTOR OMEGAMON_SPECIAL1_GROWING_FLASH_MOTION[2] = {
    { 0, 0, 0, 0 },
    { 0, 0x40, 0, 0 },
};

/* Constructs the special move 1's growing flash (an OmegamonSpecial1Flash) of owner with the sprite frame
 * OMEGAMON_SPECIAL1_GROWING_FLASH_SPRITE, at the owner's point 4 moved by OMEGAMON_SPECIAL1_GROWING_FLASH_MOTION[1] and
 * moving by OMEGAMON_SPECIAL1_GROWING_FLASH_MOTION[0]. */
OmegamonSpecial1Flash *OmegamonSpecial1GrowingFlash_init(OmegamonSpecial1Flash *this, Fighter *owner) {
    s32 flags = Fighter_getVramY(owner);
    /* The match depends on frame, read into a local before entityInit. */
    const SpriteAnimRow *frame = &OMEGAMON_SPECIAL1_GROWING_FLASH_SPRITE;
    VECTOR pos;

    entityInit(&this->base.entity, 0);
    spriteAnimInit(&this->base.sprite, frame, flags);
    this->base.entity.vtable = &OMEGAMON_SPECIAL1_GROWING_FLASH_VTABLE.entries;
    this->owner = owner;
    Fighter_getNodePosition(owner, &pos, 4, &OMEGAMON_SPECIAL1_GROWING_FLASH_MOTION[1]);
    Particle_setMotion(&this->base, &pos, &OMEGAMON_SPECIAL1_GROWING_FLASH_MOTION[0], 0x80, 0x808080);
    this->base.sprite.size = 0x33;
    return this;
}

/* The special move 1's growing flash's tick: five times fades its grey by 32 from 180 and grows it by 25, then deletes
 * it.
 * The match depends on the unit's -fno-cse-follow-jumps (Makefile): the else block reloads unk54.
 * It also depends on growing the size before counting the step. */
void OmegamonSpecial1GrowingFlash_tick(OmegamonSpecial1Flash *this, s32 arg) {
    if (this->base.age >= 5) {
        entityDelete(&this->base.entity);
    } else {
        s32 grey = 180 - this->base.age * 32;

        this->base.sprite.color = grey | (grey << 8) | (grey << 16);
        this->base.sprite.size += 25;
        this->base.age++;
    }
}

/* Draws the growing flash: the sprite in the camera as a square of side 2 * size around pos, mirrored by
 * the owner's side (Fighter_getFacing), one OT slot further, with buildPolyFT4. */
void OmegamonSpecial1GrowingFlash_draw(OmegamonSpecial1Flash *this, Camera *camera) {
    VECTOR pos;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 size;
    s32 side;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    side = Fighter_getFacing(this->owner);
    /* The match depends on size read before the pos copy. */
    size = this->base.sprite.size;
    pos = this->base.sprite.position;
    corners[0].vx = corners[1].vx = pos.vx - size * side;
    corners[2].vx = corners[3].vx = pos.vx + size * side;
    corners[0].vy = corners[2].vy = pos.vy - size;
    corners[1].vy = corners[3].vy = pos.vy + size;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = pos.vz;
    shape.flags = 0;
    Particle_buildShape(&this->base, &shape, corners);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift + 1);
}

INCLUDE_ASM("game/nonmatchings/fighters/omegamon", OmegamonSpecial2Hitbox_init);

/* The special move 2 hitbox's destructor. */
void OmegamonSpecial2Hitbox_destroy(UnkPartsEntity3C *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &OMEGAMON_SPECIAL2_HITBOX_VTABLE.entries;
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

/* The special move 2 hitbox (vtable OMEGAMON_SPECIAL2_HITBOX_VTABLE, 0xC0 bytes). */
typedef struct OmegamonSpecial2Hitbox {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Fighter *owner;
    /* 0x88 */ Fight *fight;
    /* 0x8C */ VECTOR position;
    /* 0x9C */ s32 facing;
    /* 0xA0 */ s32 unkA0;
    /* 0xA4 */ s32 duration;
    /* 0xA8 */ s32 unkA8;
    /* 0xAC */ s32 unkAC;
    /* 0xB0 */ s32 unkB0;
    /* 0xB4 */ s32 unkB4;
    /* 0xB8 */ s32 ticks;
    /* 0xBC */ s32 unkBC;
} OmegamonSpecial2Hitbox;

/* Ticks the special move 2 hitbox: sweeps its collision sphere along an arc over frames 1..5, applies knockback on a
 * non-guarded hit, and deletes itself once ticks reaches duration. */
void OmegamonSpecial2Hitbox_tick(OmegamonSpecial2Hitbox *this) {
    VECTOR pos;
    s32 t;

    if (this->ticks >= this->duration) {
        entityDelete(&this->parts.entity);
        return;
    }
    t = this->ticks - 1;
    if (this->unkA0 == 0 && t == -1) {
        this->parts.part.flags.bits.disabled = 0;
        pos = this->position;
        this->parts.part.position = *(Vec3 *)&pos;
    }
    if ((u32)t < 5) {
        s32 startAngle;
        s32 stepAngle;
        s32 c;
        s32 s;
        s32 radius;

        if (t == 0) {
            this->parts.part.flags.bits.disabled = 0;
        }
        if (t == 4) {
            this->parts.part.flags.bits.disabled = 1;
        }
        pos = this->position;
        if (this->facing > 0) {
            if (this->unkA0 == 0) {
                startAngle = 0x800;
                stepAngle = -0x180;
            } else {
                startAngle = 0;
                stepAngle = 0x180;
            }
        } else {
            if (this->unkA0 == 0) {
                startAngle = 0x800;
                stepAngle = 0x180;
            } else {
                startAngle = 0;
                stepAngle = -0x180;
            }
        }
        radius = startAngle + stepAngle * t;
        startAngle = radius & 0xFFF;
        c = COS_SIN_TABLE[startAngle].cos;
        s = COS_SIN_TABLE[startAngle].sin;
        if (this->unkA0 == 1) {
            c >>= 2;
        }
        radius = (this->unkB0 + this->unkB4) >> 1;
        pos.vx += (radius * s) >> 12;
        pos.vy += (radius * c) >> 12;
        this->parts.part.position = *(Vec3 *)&pos;
    }
    if (this->parts.part.flags.bits.touched) {
        this->parts.part.flags.bits.touched = 0;
        if (TrackedHit_hitFighter(&this->parts.unk18)) {
            Fighter *opponent;
            this->parts.part.flags.bits.disabled = 1;
            opponent = Fighter_getOpponent(this->owner);
            if (!Fighter_isGuarding(opponent)) {
                if (this->unkA0 == 0) {
                    pos.vx = this->facing * 0xE38;
                    pos.vy = 0;
                    pos.vz = 0;
                } else {
                    pos.vx = this->facing * 0x238C;
                    pos.vy = -0x38E0;
                    pos.vz = 0;
                }
                {
                    s32 x = pos.vx;
                    s32 y = pos.vy;
                    s32 z = pos.vz;
                    opponent->force.vx = x;
                    opponent->force.vy = y;
                    opponent->force.vz = z;
                }
            }
        }
    }
    this->unkAC -= 0x1E;
    this->unkB0 += 0xCC;
    this->unkB4 += 0x66;
    this->ticks++;
}

void OmegamonSpecial2Hitbox_draw(OmegamonSpecial2Hitbox *this, Camera *camera);
INCLUDE_ASM("game/nonmatchings/fighters/omegamon", OmegamonSpecial2Hitbox_draw);

/* A link of the special move 3's first chain (0xD8 bytes): parts for an owner at pos,
 * moving at vel, with two random words. */
typedef struct OmegamonSpecial3FirstHitbox {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Fighter *owner;
    /* 0x88 */ Fight *fight; /* the part goes into one of its two lists (Fighter_getSide picks which) */
    /* 0x8C */ Vec3 position;
    /* 0x98 */ s32 unk98;
    /* 0x9C */ VECTOR start; /* the next link copies its four words */
    /* 0xAC */ Vec3 velocity;
    /* 0xB8 */ s32 unkB8;
    /* 0xBC */ s32 index; /* its place in the chain (OmegamonSpecial3FirstHitbox_spawnNext spawns the next one below
                           * 15) */
    /* 0xC0 */ s32 unkC0; /* random, 0 to 3 */
    /* 0xC4 */ s32 unkC4; /* random, 0 to 0x7F */
    /* 0xC8 */ s32 riseSpeed;
    /* 0xCC */ s32 rise; /* how far the tick has moved position.vy up */
    /* 0xD0 */ s32 frames;
    /* 0xD4 */ s16 vramY; /* the owner's 0x440 (Fighter_getVramY) */
} OmegamonSpecial3FirstHitbox;

/* Constructs link index of the first chain for owner at pos, moving at vel, and adds its part to one of fight's
 * two lists (Fighter_getSide picks which). */
OmegamonSpecial3FirstHitbox *OmegamonSpecial3FirstHitbox_init(OmegamonSpecial3FirstHitbox *this, Fighter *owner,
                                                              Fight *fight, Vec3 *pos, Vec3 *vel, s32 index) {
    VECTOR v;
    s32 x, y, z;
    s32 sx, sy, sz;
    s32 vx, vy, vz;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &OMEGAMON_SPECIAL3_FIRST_HITBOX_VTABLE.entries;
    TrackedHit_init(&this->parts.unk18, owner, 0x6B07000, vel, 3);
    CollisionSphere_init(&this->parts.part, pos, 0x40, &this->parts.unk18);
    v.vx = Fighter_getFacing(owner) * 1820;
    v.vy = 0;
    v.vz = 0;
    Hit_setKnockback(&this->parts.unk18.base, &v);
    this->parts.part.entity = &this->parts.entity;
    this->owner = owner;
    this->fight = fight;
    this->parts.part.flags.bits.disabled = 1;
    /* The match depends on reading each vector's three words before storing any, as vecCopy does, with
     * locals of its own for each copy */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    sx = pos->vx;
    sy = pos->vy;
    sz = pos->vz;
    this->start.vx = sx;
    this->start.vy = sy;
    this->start.vz = sz;
    vx = vel->vx;
    vy = vel->vy;
    vz = vel->vz;
    this->velocity.vx = vx;
    this->velocity.vy = vy;
    this->velocity.vz = vz;
    this->index = index;
    this->unkC0 = mersenneTwisterGenerate(&fight->random) & 3;
    this->unkC4 = mersenneTwisterGenerate(&fight->random) & 0x7F;
    this->riseSpeed = 300;
    this->rise = 0;
    this->frames = 0;
    this->vramY = Fighter_getVramY(owner);
    if (Fighter_getSide(owner) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    return this;
}

/* The special move 3's first hitbox's destructor. */
void OmegamonSpecial3FirstHitbox_destroy(UnkPartsEntity3C *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &OMEGAMON_SPECIAL3_FIRST_HITBOX_VTABLE.entries;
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

void OmegamonSpecial3FirstHitbox_spawnNext(OmegamonSpecial3FirstHitbox *this);
void OmegamonSpecial3FirstHitbox_spawnParticle(OmegamonSpecial3FirstHitbox *this);

/* Hands parent a new SpinParticle (0x58 bytes, frame 0, size 0x80) at pos, moving at vel. The match depends on this
 * being an inline: its copies of both pointers stay in saved registers across allocEntityMemory. */
static inline void spawnSpinParticle(Entity *parent, VECTOR *pos, VECTOR *vel) {
    Entity *child = allocEntityMemory(0x58);

    if (child != NULL) {
        SpinParticle_initGreyInline(entityOperatorNewAt(0x58, child), pos, vel, 0x80, 0);
    }
    entityAddSibling(parent, child);
}

/* The special move 3's first hitbox's tick: on frame 0 sprays a particle and (below index 15) spawns the next link;
 * rises and falls under gravity (-100 a frame) once riseSpeed != 0 or from frame 23, deleting itself when rise reaches
 * 0. When touched it sets the owner's special3FirstHit and spawns a spinning particle; while it is set the part stays
 * disabled. */
void OmegamonSpecial3FirstHitbox_tick(OmegamonSpecial3FirstHitbox *this) {
    VECTOR vel;
    VECTOR *pos;
    s32 touched;

    if (this->frames == 0) {
        OmegamonSpecial3FirstHitbox_spawnParticle(this);
    }
    if (this->frames == 0 && this->index < 15) {
        OmegamonSpecial3FirstHitbox_spawnNext(this);
    }
    if (this->riseSpeed != 0 || this->frames >= 23) {
        s32 step = this->riseSpeed;

        this->riseSpeed = step - 100;
        this->rise += step;
        this->position.vy -= step;
    }
    if (this->rise <= 0) {
        entityDelete(&this->parts.entity);
        return;
    }
    pos = (VECTOR *)&this->position;
    touched = this->parts.part.flags.bits.touched;
    this->parts.part.position = this->position;
    if (touched) {
        this->parts.part.flags.bits.touched = 0;
        ((Omegamon *)this->owner)->special3FirstHit = 1;
        vel.vx = this->velocity.vx >> 4;
        vel.vy = this->velocity.vy >> 4;
        vel.vz = this->velocity.vz >> 4;
        spawnSpinParticle(&this->parts.entity, pos, &vel);
    }
    if (((Omegamon *)this->owner)->special3FirstHit != 0) {
        this->parts.part.flags.bits.disabled = 1;
    } else {
        this->parts.part.flags.bits.disabled = 0;
    }
    this->frames++;
}

void OmegamonSpecial3FirstHitbox_draw(OmegamonSpecial3FirstHitbox *this, Camera *camera);
INCLUDE_ASM("game/nonmatchings/fighters/omegamon", OmegamonSpecial3FirstHitbox_draw);

/* Hands parent the next link of its chain (OmegamonSpecial3FirstHitbox_init) at position, moved up to 31 forward at
 * random, moving by velocity. The match depends on the random step being in the inline: the copies of both pointers are
 * then made before its calls (spawnNextLink's shape). */
static inline void spawnNextParticleLink(OmegamonSpecial3FirstHitbox *parent, VECTOR *position, Vec3 *velocity) {
    s32 facing = Fighter_getFacing(parent->owner);
    Entity *child;

    position->vx += (mersenneTwisterGenerate(&parent->fight->random) & 0x1F) * facing;
    child = allocEntityMemory(0xD8);
    if (child != NULL) {
        OmegamonSpecial3FirstHitbox_init(entityOperatorNewAt(0xD8, child), parent->owner, parent->fight,
                                         (Vec3 *)position, velocity,
                      parent->index + 1);
    }
    entityAddSibling(&parent->parts.entity, child);
}

/* Spawns the next link of the chain one velocity step ahead of start. */
void OmegamonSpecial3FirstHitbox_spawnNext(OmegamonSpecial3FirstHitbox *this) {
    VECTOR position;

    position = this->start;
    position.vx += this->velocity.vx;
    position.vy += this->velocity.vy;
    position.vz += this->velocity.vz;
    spawnNextParticleLink(this, &position, &this->velocity);
}

/* Hands parent a new ParticleSpray (0x48 bytes) of one pink particle (kind 6, size 0x60) at position, moving by
 * velocity. The match depends on this being an inline: its copy of position (the frame's first local) stays in a
 * saved register across the allocation. */
static inline void spawnOneParticle(Entity *parent, Vec3 *position, Vec3 *velocity) {
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        ParticleSpray_init(entityOperatorNewAt(0x48, child), 6, position, velocity, 0x60, 1, 0xFFE0E0);
    }
    entityAddSibling(parent, child);
}

/* Sprays one particle where it started rising (position.vy + rise), drifting up by 20. */
void OmegamonSpecial3FirstHitbox_spawnParticle(OmegamonSpecial3FirstHitbox *this) {
    Vec3 position;
    Vec3 velocity;

    velocity.vx = 0;
    velocity.vy = -20;
    velocity.vz = 0;
    position = this->position;
    position.vy += this->rise;
    spawnOneParticle(&this->parts.entity, &position, &velocity);
}

/* A link of the special move 3's second chain (0xD4 bytes): parts for an owner at pos,
 * moving at vel, with the owner's facing. */
typedef struct OmegamonSpecial3SecondHitbox {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Fighter *owner;
    /* 0x88 */ Fight *fight; /* the part goes into one of its two lists (Fighter_getSide picks which) */
    /* 0x8C */ VECTOR position; /* the next link copies its four words */
    /* 0x9C */ Vec3 start;
    /* 0xA8 */ s32 unkA8;
    /* 0xAC */ Vec3 velocity;
    /* 0xB8 */ s32 unkB8;
    /* 0xBC */ s32 index; /* its place in the chain (OmegamonSpecial3SecondHitbox_spawnNext); only link 0 can hit */
    /* 0xC0 */ s32 facing; /* the owner's (Fighter_getFacing) */
    /* 0xC4 */ s32 unkC4;
    /* 0xC8 */ s32 unkC8;
    /* 0xCC */ s32 frames;
    /* 0xD0 */ s16 vramY; /* the owner's 0x440 (Fighter_getVramY) */
} OmegamonSpecial3SecondHitbox;

/* Constructs link index of the second chain for owner at pos, moving at vel (links past 0 disable the part), and
 * adds its part to one of fight's two lists (Fighter_getSide picks which). */
OmegamonSpecial3SecondHitbox *OmegamonSpecial3SecondHitbox_init(OmegamonSpecial3SecondHitbox *this, Fighter *owner,
                                                                Fight *fight, Vec3 *pos, Vec3 *vel, s32 index) {
    VECTOR v;
    s32 x, y, z;
    s32 sx, sy, sz;
    s32 vx, vy, vz;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &OMEGAMON_SPECIAL3_SECOND_HITBOX_VTABLE.entries;
    TrackedHit_init(&this->parts.unk18, owner, 0x45B07000, (Vec3 *)&ZERO_VECTOR, 3);
    CollisionSphere_init(&this->parts.part, pos, 0x200, &this->parts.unk18);
    v.vx = Fighter_getFacing(owner) * 0x5550;
    v.vy = -0x5550;
    v.vz = 0;
    Hit_setKnockback(&this->parts.unk18.base, &v);
    this->parts.part.entity = &this->parts.entity;
    if (index != 0) {
        this->parts.part.flags.bits.disabled = 1;
    }
    this->owner = owner;
    this->fight = fight;
    /* The match depends on reading each vector's three words before storing any, as vecCopy does, with
     * locals of its own for each copy */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    sx = pos->vx;
    sy = pos->vy;
    sz = pos->vz;
    this->start.vx = sx;
    this->start.vy = sy;
    this->start.vz = sz;
    vx = vel->vx;
    vy = vel->vy;
    vz = vel->vz;
    this->velocity.vx = vx;
    this->velocity.vy = vy;
    this->velocity.vz = vz;
    this->index = index;
    this->facing = Fighter_getFacing(owner);
    this->vramY = Fighter_getVramY(owner);
    this->unkC4 = 0;
    this->unkC8 = 0x280;
    this->frames = 0;
    if (Fighter_getSide(owner) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    return this;
}

/* The special move 3's second hitbox's destructor. */
void OmegamonSpecial3SecondHitbox_destroy(UnkPartsEntity3C *this, s32 flags) {
    ListNode *node;

    this->entity.vtable = &OMEGAMON_SPECIAL3_SECOND_HITBOX_VTABLE.entries;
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

void OmegamonSpecial3SecondHitbox_spawnNext(OmegamonSpecial3SecondHitbox *this);

/* A chain link's tick: on frame 1 the links below 10 spawn the next one; links past 0 last 10 ticks, link 0 27 while
 * its start (and part) moves a third of the velocity a tick. Once its part touched, it sets the owner's
 * special3SecondHit and disables the part when TrackedHit_hitFighter finds a fighter struck. */
void OmegamonSpecial3SecondHitbox_tick(OmegamonSpecial3SecondHitbox *this) {
    if (this->frames != 0) {
        if (this->frames == 1 && this->index < 10) {
            OmegamonSpecial3SecondHitbox_spawnNext(this);
        }
        this->unkC4++;
        if (this->index != 0) {
            if (this->unkC4 >= 10) {
                entityDelete(&this->parts.entity);
                return;
            }
        } else {
            if (this->unkC4 >= 27) {
                entityDelete(&this->parts.entity);
                return;
            }
            this->start.vx += this->velocity.vx / 3;
            this->parts.part.position.vx = this->start.vx;
            this->parts.part.position.vy = this->start.vy;
            this->parts.part.position.vz = this->start.vz;
        }
    }
    /* CollisionShape_isTouched, inline */
    if (this->parts.part.flags.bits.touched) {
        this->parts.part.flags.bits.touched = 0;
        if (TrackedHit_hitFighter(&this->parts.unk18)) {
            this->parts.part.flags.bits.disabled = 1;
            ((Omegamon *)this->owner)->special3SecondHit = 1;
        }
    }
    this->frames++;
}

void OmegamonSpecial3SecondHitbox_draw(OmegamonSpecial3SecondHitbox *this, Camera *camera);
INCLUDE_ASM("game/nonmatchings/fighters/omegamon", OmegamonSpecial3SecondHitbox_draw);

/* Hands parent the next link of its chain (OmegamonSpecial3SecondHitbox_init) at position, moving by velocity. The
 * match depends on this being an inline: its copies of both pointers stay in saved registers across the allocation
 * (spawnOneParticle). */
static inline void spawnNextLink(OmegamonSpecial3SecondHitbox *parent, VECTOR *position, Vec3 *velocity) {
    Entity *child = allocEntityMemory(0xD4);

    if (child != NULL) {
        OmegamonSpecial3SecondHitbox_init(entityOperatorNewAt(0xD4, child), parent->owner, parent->fight,
                                          (Vec3 *)position, velocity,
                      parent->index + 1);
    }
    entityAddSibling(&parent->parts.entity, child);
}

/* Spawns the next link of the chain one velocity step ahead (OmegamonSpecial3SecondHitbox_tick calls it for links below
 * 10). */
void OmegamonSpecial3SecondHitbox_spawnNext(OmegamonSpecial3SecondHitbox *this) {
    VECTOR position;

    position = this->position;
    position.vx += this->velocity.vx;
    position.vy += this->velocity.vy;
    position.vz += this->velocity.vz;
    spawnNextLink(this, &position, &this->velocity);
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void OmegamonSpecial1Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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
void OmegamonSpecial1TrailParticle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void OmegamonSpecial1Flash_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void OmegamonSpecial1GrowingFlash_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData OMEGAMON_SPECIAL3_SECOND_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, OmegamonSpecial3SecondHitbox_tick),
        VTABLE_ENTRY(0, OmegamonSpecial3SecondHitbox_draw),
        VTABLE_ENTRY(0, OmegamonSpecial3SecondHitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData OMEGAMON_SPECIAL3_FIRST_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, OmegamonSpecial3FirstHitbox_tick),
        VTABLE_ENTRY(0, OmegamonSpecial3FirstHitbox_draw),
        VTABLE_ENTRY(0, OmegamonSpecial3FirstHitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData OMEGAMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, OmegamonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, OmegamonSpecial2Hitbox_draw),
        VTABLE_ENTRY(0, OmegamonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData OMEGAMON_SPECIAL1_GROWING_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, OmegamonSpecial1GrowingFlash_tick),
        VTABLE_ENTRY(0, OmegamonSpecial1GrowingFlash_draw),
        VTABLE_ENTRY(0, OmegamonSpecial1GrowingFlash_destroy),
    },
    VTABLE_END,
};

const EntityVtableData OMEGAMON_SPECIAL1_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, OmegamonSpecial1Flash_tick),
        VTABLE_ENTRY(0, OmegamonSpecial1Flash_draw),
        VTABLE_ENTRY(0, OmegamonSpecial1Flash_destroy),
    },
    VTABLE_END,
};

const EntityVtableData OMEGAMON_SPECIAL1_TRAIL_PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, OmegamonSpecial1TrailParticle_tick),
        VTABLE_ENTRY(0, OmegamonSpecial1TrailParticle_draw),
        VTABLE_ENTRY(0, OmegamonSpecial1TrailParticle_destroy),
    },
    VTABLE_END,
};

const VtableEntry OMEGAMON_SPECIAL1_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, OmegamonSpecial1Projectile_hit),
    VTABLE_ENTRY(-0x18, OmegamonSpecial1Projectile_destroy),
    VTABLE_END,
};

const EntityVtableData OMEGAMON_SPECIAL1_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, OmegamonSpecial1Projectile_tick),
        VTABLE_ENTRY(0, OmegamonSpecial1Projectile_draw),
        VTABLE_ENTRY(0, OmegamonSpecial1Projectile_destroy),
    },
    VTABLE_END,
};

const FighterVtableData OMEGAMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Omegamon_destroy),
        },
        VTABLE_ENTRY(0, Omegamon_endMove),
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
        VTABLE_ENTRY(0, Omegamon_attack2),
        VTABLE_ENTRY(0, Omegamon_attack3),
        VTABLE_ENTRY(0, Fighter_upAttack),
        VTABLE_ENTRY(0, Fighter_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Omegamon_throw),
        VTABLE_ENTRY(0, Omegamon_special1),
        VTABLE_ENTRY(0, Omegamon_special2),
        VTABLE_ENTRY(0, Omegamon_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Omegamon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
const SpriteAnimRow OMEGAMON_SPECIAL1_FLASH_SPRITE = { 0xC0, 0, 32, 32, 32, 1, 0x3F, 0x3E1C, 0x27 };
const SpriteAnimRow OMEGAMON_SPECIAL1_GROWING_FLASH_SPRITE = { 0xA0, 0x40, 32, 32, 32, 1, 0x3F, 0x3CDC, 0x27 };
