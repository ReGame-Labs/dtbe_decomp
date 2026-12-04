/* MetalGarurumon (CHARACTER_METALGARURUMON): the fighter createFighter builds for it, its moves (a throw that carries
 * the opponent), and the entities they spawn: the air attacks' trails, the special move 1's effects, the special
 * move 2's projectile, and the special move 3's hitbox, projectiles and effects. */

#include "common.h"
#include <abs.h>
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/grid_vertex.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/sound/sound_control.h"

void MetalGarurumon_spawnAirAttackTrails(Fighter *this);

/* the parts of the draw that func_8009AF7C calls in a row */
void func_8009AFC4(Entity *this, s32 arg);
void func_8009B370(Entity *this, s32 arg);
void func_8009B664(Entity *this, s32 arg);
struct Unk8009AB40 *func_8009AB40(struct Unk8009AB40 *this, Fighter *fighter, s32 vramY);
extern EntityVtable D_8006A15C;
extern VtableEntry METALGARURUMON_SPECIAL3_HITBOX_HIT_VTABLE[];
extern EntityVtable METALGARURUMON_SPECIAL3_HITBOX_VTABLE;
extern EntityVtable METALGARURUMON_VTABLE;

/* MetalGarurumon's class (CHARACTER_METALGARURUMON). */
typedef struct MetalGarurumon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 unk4A4;
    /* 0x4A8 */ Fighter *unk4A8;
    /* 0x4AC */ MatrixWords unk4AC; /* MetalGarurumon_throw sets it to the identity */
    /* 0x4CC */ u32 soundHandle; /* the special move 1's sound (stopSound) */
} MetalGarurumon;

/* constructs the entity of virtual table D_8006A25C for a character */
Entity *func_8009B834(void *this, Fighter *fighter, s32 arg2, s32 arg3);

/* The entity class of virtual table D_8006A15C, which MetalGarurumon_special3 makes for its object. */
typedef struct Unk8009D20C {
    /* 0x00 */ Entity entity;
    /* 0x18 */ void *unk18;
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ s32 unk20;
} Unk8009D20C;

/* Builds MetalGarurumon: a Fighter with its own vtable. */
MetalGarurumon *MetalGarurumon_init(MetalGarurumon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &METALGARURUMON_VTABLE;
    this->unk4A8 = 0;
    this->soundHandle = 0;
    return this;
}

/* Ends a move: stops the special move 1's sound. */
void MetalGarurumon_endMove(MetalGarurumon *this) {
    stopSound(this->soundHandle);
    this->soundHandle = 0;
}

/* Attack 2: func_80079AE4; the clip at frame 0, then the attack (Fighter_getParams's entry 1) from frame 5 on
 * (Fighter_runAttack). */
void MetalGarurumon_attack2(Fighter *this, s32 frame) {
    Attack *record;

    func_80079AE4(this);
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

/* Dash attack: func_80079AE4; the clip at frame 0, then the attack (Fighter_getParams's entry 3) from frame 6 on
 * (Fighter_runAttack). */
void MetalGarurumon_dashAttack(Fighter *this, s32 frame) {
    Attack *record;

    func_80079AE4(this);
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

/* three tables of 4 entries for MetalGarurumon_spawnAirAttackTrails's entities */
extern TrailPoint D_80069D3C[3][4];

/* Spawns the air attacks' three trails (Trail_init), one per table of D_80069D3C. */
void MetalGarurumon_spawnAirAttackTrails(Fighter *this) {
    TrailPoint (*table)[4] = D_80069D3C;
    TrailPoint (*end)[4] = &D_80069D3C[3];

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

INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_80069D2C);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_80069D3C);

void MetalGarurumon_carryOpponent(Fighter *this);
void func_8009A0EC(MetalGarurumon *this);
void func_80099FBC(MetalGarurumon *this, MATRIX *matrix);
void func_8009A128(MetalGarurumon *this);
void MetalGarurumon_throwHit(Fighter *this, u32 unk, Vec3 *velocity);

/* Throw: Fighter_throw and Fighter_accelerateTo(0), then by frame: 0 clears 0x4A4 and 0x4A8, sets the matrix at 0x4AC
 * to the identity and holds the opponent (Fighter_hold(2)), then, like 1, carries it at node 5; 2, 15 and 30 hit it (30
 * with a velocity in the way it faces, after dropping the fighter at 0x4A8); frames 3 to 29 end with func_8009A128. */
void MetalGarurumon_throw(MetalGarurumon *this, s32 frame) {
    Fighter *opponent;
    Vec3 velocity;

    Fighter_throw(&this->base, frame);
    opponent = Fighter_getOpponent(&this->base);
    Fighter_accelerateTo(&this->base, 0);
    switch (frame) {
    case 0:
        this->unk4A4 = 0;
        this->unk4A8 = NULL;
        this->unk4AC.words[0] = 0x1000;
        this->unk4AC.words[1] = 0;
        this->unk4AC.words[2] = 0x1000;
        this->unk4AC.words[3] = 0;
        this->unk4AC.words[4] = 0x1000;
        this->unk4AC.m.t[0] = 0;
        this->unk4AC.m.t[1] = 0;
        this->unk4AC.m.t[2] = 0;
        Fighter_hold(opponent, 2);
        /* fallthrough */
    case 1:
        MetalGarurumon_carryOpponent(&this->base);
        break;
    case 2:
        MetalGarurumon_throwHit(&this->base, 0x8C0C00, (Vec3 *)&ZERO_VECTOR);
        func_80099FBC(this, 0);
        break;
    case 15:
        MetalGarurumon_throwHit(&this->base, 0x8C1400, (Vec3 *)&ZERO_VECTOR);
        break;
    case 30:
        func_8009A0EC(this);
        velocity.vx = Fighter_getFacing(&this->base) * 0x38E0;
        velocity.vy = -0x38E0;
        velocity.vz = 0;
        MetalGarurumon_throwHit(&this->base, 0x408C2000, &velocity);
        break;
    }
    if ((u32)(frame - 3) < 27) {
        func_8009A128(this);
    }
}

/* the offset from node 5 where MetalGarurumon_carryOpponent puts the opponent */
extern VECTOR D_80069D2C;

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

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_80099FBC);

/* Calls Fighter_detach on the character at 0x4A8, if there is one, and clears it. */
void func_8009A0EC(MetalGarurumon *this) {
    if (this->unk4A8 != NULL) {
        Fighter_detach(this->unk4A8);
    }
    this->unk4A8 = NULL;
}

/* While 0x4A4 is 0, waits for the character at 0x4A8 to be out of every list, then drops it
 * (func_8009A0EC) and counts 0x4A4 up; otherwise calls func_80099FBC with the matrix at 0x4AC and clears
 * 0x4A4. */
void func_8009A128(MetalGarurumon *this) {
    if (this->unk4A4 == 0) {
        if (listIsAlone(&this->unk4A8->entity.link)) {
            func_8009A0EC(this);
            this->unk4A4++;
        }
    } else {
        func_80099FBC(this, &this->unk4AC.m);
        this->unk4A4 = 0;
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

void func_8009A4D8(Fighter *this);
void func_8009A44C(MetalGarurumon *this);

/* Special move 1: Fighter's and func_80079AE4; at frame 0 the voice and the effect of func_8009A4D8, at frame 13
 * func_8009A44C and a push back by 0x2AA8 times the mass (16.16). Always sets 0x4A0. */
void MetalGarurumon_special1(MetalGarurumon *this, s32 frame) {
    Fighter_special1(&this->base, frame);
    func_80079AE4(&this->base);
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xBB);
        func_8009A4D8(&this->base);
        break;
    case 13:
        func_8009A44C(this);
        this->base.force.vx -= ((s64)(Fighter_getFacing(&this->base) * 0x2AA8) * this->base.mass) >> 16;
        break;
    }
    this->base.unk4A0 = 1;
}

/* Special move 1 in the air: Fighter's and func_80079AE4; at frame 0 the voice and the effect of func_8009A4D8, at
 * frame 13 func_8009A44C and a push back by 0x1C70 times the mass (16.16); before frame 20 the force brakes half a
 * fall. Always sets 0x4A0. */
void MetalGarurumon_airSpecial1(MetalGarurumon *this, s32 frame) {
    Fighter_airSpecial1(&this->base, frame);
    func_80079AE4(&this->base);
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xBB);
        func_8009A4D8(&this->base);
        break;
    case 13:
        func_8009A44C(this);
        this->base.force.vx -= ((s64)(Fighter_getFacing(&this->base) * 0x1C70) * this->base.mass) >> 16;
        break;
    }
    if (frame < 20 && this->base.velocity.vy > 0) {
        this->base.force.vy -= this->base.velocity.vy >> 1;
    }
    this->base.unk4A0 = 1;
}

/* Plays the special move 1's sound (its handle kept), spawns func_8009AB40's effect with the fighter's vramY and calls
 * func_80079B0C(50). */
void func_8009A44C(MetalGarurumon *this) {
    Entity *child;

    this->soundHandle = Fighter_playSound(&this->base, 0xB6);
    child = allocEntityMemory(0x4C);
    if (child != NULL) {
        func_8009AB40(entityOperatorNewAt(0x4C, child), &this->base, Fighter_getVramY(&this->base));
    }
    Fighter_addEntity(&this->base, child);
    func_80079B0C(&this->base, 50);
}

/* Spawns the entity of func_8009B834 for the character (Fighter_addEntity). */
void func_8009A4D8(Fighter *this) {
    Entity *child = allocEntityMemory(0x50);

    if (child != NULL) {
        func_8009B834(entityOperatorNewAt(0x50, child), this, 0x200, 0xFF8080);
    }
    Fighter_addEntity(this, child);
}

void MetalGarurumon_spawnSpecial2Projectile(Fighter *this);

/* Special move 2: Fighter's and func_80079AE4; the voice at frame 0, the projectile and a push back by 0x4718 times the
 * mass (16.16) at frame 19, and at frame 40, on the ground, a stop and a push back by 0x2AA8. */
void MetalGarurumon_special2(Fighter *this, s32 frame) {
    Fighter_special2(this, frame);
    func_80079AE4(this);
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

/* Special move 2 in the air: Fighter's and func_80079AE4; the voice at frame 0; at frame 19 the projectile, a push back
 * and up by 0x2AA8 times the mass (16.16) plus the vertical velocity; before frame 19 the force brakes half a fall. */
void MetalGarurumon_airSpecial2(Fighter *this, s32 frame) {
    s32 lift;

    Fighter_airSpecial2(this, frame);
    func_80079AE4(this);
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

/* the offset from node 0 where MetalGarurumon_spawnSpecial2Projectile fires the projectile */
extern VECTOR D_80069EE0;

MetalGarurumonSpecial2Projectile *MetalGarurumonSpecial2Projectile_init(MetalGarurumonSpecial2Projectile *this,
                                                                        Fighter *fighter, Vec3 *position,
                                                                        Vec3 *velocity);

INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_80069EE0);

/* Fires the special move 2's projectile from node 0 (offset D_80069EE0), 24 a frame forward, then calls
 * func_80079B14(60) and plays its sound. */
void MetalGarurumon_spawnSpecial2Projectile(Fighter *this) {
    VECTOR position;
    Vec3 velocity;
    Entity *child;

    Fighter_getNodePosition(this, &position, 0, &D_80069EE0);
    velocity.vx = Fighter_getFacing(this) * 24;
    velocity.vy = 0;
    velocity.vz = 0;
    child = allocEntityMemory(0xC8);
    if (child != NULL) {
        MetalGarurumonSpecial2Projectile_init(entityOperatorNewAt(0xC8, child), this, (Vec3 *)&position, &velocity);
    }
    Fighter_addEntity(this, child);
    func_80079B14(this, 60);
    Fighter_playSound(this, 0xB7);
}

Unk8009D20C *func_8009D20C(Unk8009D20C *this, void *arg);
struct Unk8009D4EC;
Entity *func_8009D4EC(struct Unk8009D4EC *this, Fighter *fighter);
void func_8009A920(Fighter *this);

/* Special move 3: Fighter's; at frame 0 func_8009D20C's effect, 12 invulnerable frames and Fighter_addGauge(-0x8000);
 * on the ground every 4th frame below 45 func_8009D4EC's effect; the voice at frame 20 and func_8009A920 at 45. */
void MetalGarurumon_special3(Fighter *this, s32 frame) {
    Entity *child;

    Fighter_special3(this, frame);
    if (frame == 0) {
        child = allocEntityMemory(0x24);
        if (child != NULL) {
            func_8009D20C(entityOperatorNewAt(0x24, child), this);
        }
        Fighter_addEntity(this, child);
        this->invulnerableFrames = 12;
        Fighter_addGauge(this, -0x8000);
    }
    if (Fighter_isOnGround(this) && frame < 45 && (frame & 3) == 0) {
        child = allocEntityMemory(0x14C);
        if (child != NULL) {
            func_8009D4EC(entityOperatorNewAt(0x14C, child), this);
        }
        Fighter_addEntity(this, child);
    }
    if (frame == 20) {
        Fighter_playVoice(this, 0xBD);
    }
    if (frame == 45) {
        func_8009A920(this);
    }
}

INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_80069EF0);

typedef struct Unk80069EF0 {
    /* 0x00 */ VECTOR offset;
    /* 0x10 */ s32 dir;
    /* 0x14 */ s32 rotY;
    /* 0x18 */ s32 rotZ;
    /* 0x1C */ s32 node;
} Unk80069EF0;

extern Unk80069EF0 D_80069EF0[15];
struct MetalGarurumonSpecial3Hitbox *MetalGarurumonSpecial3Hitbox_init(struct MetalGarurumonSpecial3Hitbox *this,
                                                                       Fighter *fighter, Vec3 *position, Vec3 *velocity,
                                                                       s32 arg4);
MetalGarurumonSpecial2Projectile *func_8009CE8C(MetalGarurumonSpecial2Projectile *this, Fighter *fighter,
                                                Vec3 *position, Vec3 *velocity);

/* Spawns the 14 homing missiles (MetalGarurumonSpecial3Hitbox) and 1 final projectile (func_8009CE8C) for special 3. */
void func_8009A920(Fighter *this) {
    VECTOR pos;
    VECTOR vel;
    Unk80069EF0 entry;
    MatrixWords m;
    s32 facing;
    s32 i;
    Unk80069EF0 *p;
    Entity *child;
    s32 rotY;
    VECTOR *vp;
    MATRIX *mp;

    facing = Fighter_getFacing(this);
    for (i = 0; i < 15; i++) {
        p = D_80069EF0;
        vp = &vel;
        mp = &m.m;
        entry = p[i];
        Fighter_getNodePosition(this, &pos, entry.node, &entry.offset);
        vel.vx = 0x60;
        vel.vy = 0;
        vel.vz = 0;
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
        matrixTransformVec(mp, &vel, &vel);
        vel.vx *= entry.dir * facing;
        if (i < 14) {
            child = NEW_ENTITY(0x1D4, MetalGarurumonSpecial3Hitbox_init, this, (Vec3 *)&pos, (Vec3 *)vp, i < 8);
        } else {
            vel.vx = facing << 5;
            vel.vy = 0;
            vel.vz = 0;
            child = NEW_ENTITY(0xC8, func_8009CE8C, this, (Vec3 *)&pos, (Vec3 *)vp);
        }
        Fighter_addEntity(this, child);
    }
    Fighter_addGauge(this, -0x10000);
    Fighter_playSound(this, 0xB7);
}

extern EntityVtable D_8006A284;

/* The entity class of virtual table D_8006A284 (constructor func_8009AB40, size 0x4C). */
typedef struct Unk8009AB40 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ VECTOR position; /* node 5 of the character, offset D_80069D2C */
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 facing; /* Fighter_getFacing: 1 or -1 */
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44;
    /* 0x48 */ s32 vramY; /* Fighter_getVramY of the character */
} Unk8009AB40;

/* Constructs the entity of virtual table D_8006A284 for fighter, at its node 5 and facing its way. */
Unk8009AB40 *func_8009AB40(Unk8009AB40 *this, Fighter *fighter, s32 vramY) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006A284;
    this->fighter = fighter;
    Fighter_getNodePosition(fighter, &this->position, 5, &D_80069D2C);
    this->unk2C = 4;
    this->facing = Fighter_getFacing(fighter);
    this->vramY = vramY;
    this->unk38 = 0;
    this->unk34 = 0x2000;
    this->unk3C = 0x40;
    this->unk40 = 0;
    this->unk44 = 0;
    return this;
}

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009ABE0);

/* The draw of the entities of D_8006A284: func_8009AFC4, func_8009B370, then func_8009B664. */
void func_8009AF7C(Entity *this, s32 arg) {
    func_8009AFC4(this, arg);
    func_8009B370(this, arg);
    func_8009B664(this, arg);
}

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009AFC4);

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009B370);

/* Draws the third layer of an Unk8009AB40: an identity-rotated PolyFT4 at position + (facing * unk34, 0, 0)
 * scaled asymmetrically by facing * unk3C. */
void func_8009B664(Entity *base, s32 arg) {
    Unk8009AB40 *this = (Unk8009AB40 *)base;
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
        s32 dx = facing * this->unk34;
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
    u = (((u8)this->unk44 & 3) << 5) | 0x80;
    shape.flags = 9;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv1)[0] = u + 0x1F;
    vramY = this->vramY;
    w = facing * this->unk3C;
    shape.clut = getClut(0x1C0, vramY + 0x7C);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    corners[0].vx = corners[2].vx = (-w) << 2;
    corners[1].vx = corners[3].vx = w >> 1;
    corners[0].vy = corners[1].vy = -(w << 1);
    corners[2].vy = corners[3].vy = w << 1;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009B834);

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009BA18);

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009BC24);

extern EntityVtable METALGARURUMON_SPECIAL2_PROJECTILE_VTABLE;
extern VtableEntry METALGARURUMON_SPECIAL2_PROJECTILE_HIT_VTABLE[];

/* Builds the special move 2's projectile: Projectile_init (size 0x80, 0x1000, 3), its vtables and Hit_set(0x84AC4000,
 * 7). */
MetalGarurumonSpecial2Projectile *MetalGarurumonSpecial2Projectile_init(MetalGarurumonSpecial2Projectile *this,
                                                                        Fighter *fighter, Vec3 *position,
                                                                        Vec3 *velocity) {
    Projectile_init(&this->base, fighter, position, velocity, 0x80, 0, 0x1000, 3);
    this->base.parts.base.vtable = METALGARURUMON_SPECIAL2_PROJECTILE_HIT_VTABLE;
    this->base.parts.entity.vtable = &METALGARURUMON_SPECIAL2_PROJECTILE_VTABLE;
    Hit_set(&this->base.parts.base, 0x84AC4000, 7);
    this->unkC0 = 0;
    this->unkC4 = 0;
    return this;
}

/* Speeds up along x by 1/16, eases 0xC0 toward 0x100, cycles 0xC4 from 0x70 to 0xA0 by 16, sheds a burst
 * (ParticleBurst_init) at its position as a sibling, then Projectile_tick. func_8009CE8C's class shares it. */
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
        ParticleSpray_init(entityOperatorNewAt(0x48, child), kind, &owner->base.position, velocity, 0x80, 0x10, 0x808080);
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
    vramY = this->base.unkBC;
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
    /* 0xA4 */ Vec3 targetPoint; /* the opponent's point (func_8007A650) */
    /* 0xB0 */ u8 unkB0[4];
    /* 0xB4 */ s32 unkB4; /* set by the hit: from then on only the trail is drawn, and it fades */
    /* 0xB8 */ s32 unkB8;
    /* 0xBC */ s32 unkBC; /* the constructor's last argument */
    /* 0xC0 */ s32 ticks; /* ticks so far */
    /* 0xC4 */ s32 unkC4;
    /* 0xC8 */ s32 vramY; /* the fighter's (Fighter_getVramY) */
    /* 0xCC */ s32 trailIndex; /* the newest point of trail */
    /* 0xD0 */ s32 unkD0;
    /* 0xD4 */ MetalGarurumonSpecial3HitboxTrail trail[16];
} MetalGarurumonSpecial3Hitbox;

void MetalGarurumonSpecial3Hitbox_drawHead(MetalGarurumonSpecial3Hitbox *this, Camera *camera);
void func_8009CB58(MetalGarurumonSpecial3Hitbox *this, Camera *camera);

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
    this->parts.entity.vtable = &METALGARURUMON_SPECIAL3_HITBOX_VTABLE;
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
    func_8007A650(opponent, &this->targetPoint);
    this->unkB4 = 0;
    this->unkB8 = 0;
    this->unkBC = arg4;
    this->ticks = 0;
    this->unkC4 = 0;
    this->vramY = Fighter_getVramY(fighter);
    this->trailIndex = -1;
    this->unkD0 = 4;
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

void func_8009C678(MetalGarurumonSpecial3Hitbox *this);
void func_8009C898(MetalGarurumonSpecial3Hitbox *this);

/* While 0xB4 is set, counts 0xD0 down and deletes itself at 0; otherwise runs func_8009C678 and counts 0xD0 up to 16.
 * Then adds a trail point. */
void MetalGarurumonSpecial3Hitbox_tick(MetalGarurumonSpecial3Hitbox *this) {
    if (this->unkB4 != 0) {
        if (--this->unkD0 <= 0) {
            entityDelete(&this->parts.entity);
            return;
        }
    } else {
        func_8009C678(this);
        if (++this->unkD0 > 16) {
            this->unkD0 = 16;
        }
    }
    func_8009C898(this);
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
 * half the velocity, plays sound 0xB8, sets 0xB4 and leaves its side's list. */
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
    this->unkB4 = 1;
    /* listRemove(&this->parts.part.link), in the access order the game's compiler used */
    node = &this->parts.part.link;
    this->parts.part.link.next->prev = this->parts.part.link.prev;
    node->prev->next = this->parts.part.link.next;
    this->parts.part.link.next = node;
    this->parts.part.link.prev = node;
}

/* Draws the hitbox (MetalGarurumonSpecial3Hitbox_drawHead) until 0xB4 is set, then its trail (func_8009CB58). */
void MetalGarurumonSpecial3Hitbox_draw(MetalGarurumonSpecial3Hitbox *this, Camera *camera) {
    if (this->unkB4 == 0) {
        MetalGarurumonSpecial3Hitbox_drawHead(this, camera);
    }
    func_8009CB58(this, camera);
}

void func_8009C678(MetalGarurumonSpecial3Hitbox *this) {
    Entity *target;
    s32 length;
    s32 x, y, z, vx, vy, vz, dist, step;
    s32 d[3];

    target = getEntityByHandle(this->targetHandle);
    if (target != NULL) {
        func_8007A650((Fighter *)target, &this->targetPoint);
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
    this->unkB8 += length;
    dist = this->unkB8;
    step = this->unkC4;
    switch (step) {
    case 0:
        if (dist > 0x600) {
            this->unkC4 = 1;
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
            this->unkC4 = 2;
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
    if (this->unkB8 > 0x2000 || this->ticks > 0x96) {
        this->unkB4 = 1;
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
void func_8009C898(MetalGarurumonSpecial3Hitbox *this) {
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

INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", METALGARURUMON_SPECIAL3_HITBOX_QUAD);

/* The four corners of a quad, as MetalGarurumonSpecial3Hitbox_drawHead copies them whole. */
typedef struct QuadCorners {
    GridVertex corners[4];
} QuadCorners;

/* MetalGarurumonSpecial3Hitbox_drawHead's quad in model space (read-only data): 0x80 long ahead of the position and
 * 0x40 high. The match depends on the const: an unchanging read is free of the shape's stores in sched1, so the
 * copy's first load goes before them. */
extern const QuadCorners METALGARURUMON_SPECIAL3_HITBOX_QUAD;

static inline void setTranslationMG(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 3 hitbox: two textured quads of the texture page at (0x1C0, vramY) turned to the
 * velocity's angle in the xy plane at the position: the head (row unkBC of 16-high cells) and then a smaller one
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
    v = (this->unkBC << 4) + 0xA0;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0xF;
    vramY = this->vramY;
    /* The match depends on this s32 local: written into the u16 clut directly, unkBC would be read with lhu. */
    clutRow = this->unkBC + 0xF8;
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

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009CB58);

extern EntityVtable D_8006A184;
extern VtableEntry D_8006A1AC[];

/* Constructs the class of virtual table D_8006A184 (and D_8006A1AC for its base at 0x18) on
 * MetalGarurumonSpecial2Projectile_init's for fighter at position, moving by velocity, with 0x6B08000 and 7 in its
 * base's 0x8 and 0xC. */
MetalGarurumonSpecial2Projectile *func_8009CE8C(MetalGarurumonSpecial2Projectile *this, Fighter *fighter,
                                                Vec3 *position, Vec3 *velocity) {
    MetalGarurumonSpecial2Projectile_init(this, fighter, position, velocity);
    this->base.parts.base.vtable = D_8006A1AC;
    this->base.parts.entity.vtable = &D_8006A184;
    Hit_set(&this->base.parts.base, 0x6B08000, 7);
    return this;
}

/* The hit of the class func_8009CE8C constructs (virtual table D_8006A1AC): the special move 2 projectile's, with the
 * spray of kind 4. */
void func_8009CEE0(MetalGarurumonSpecial2Projectile *this, CollisionSphere *sum) {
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

/* The draw of func_8009CE8C's class (virtual table D_8006A184): same two quads as
 * MetalGarurumonSpecial2Projectile_draw, with the main beam's UV at 0x40..0x7F and clut at vramY + 0xFA. */
void func_8009CFBC(MetalGarurumonSpecial2Projectile *this, Camera *camera) {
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
    vramY = this->base.unkBC;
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

/* Constructs an entity of the class of virtual table D_8006A15C for arg. */
Unk8009D20C *func_8009D20C(Unk8009D20C *this, void *arg) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006A15C;
    this->unk18 = arg;
    this->unk1C = 0;
    this->unk20 = 0;
    return this;
}

/* The tick of func_8009D20C's entity: 0x1C rises with 0x20 (by 8) for 16 ticks, holds, and from 45 on
 * (at once when Fighter_isAttackIdle holds for the character) falls by 16 until the entity deletes itself. */
void func_8009D25C(Unk8009D20C *this) {
    s32 time;

    if (Fighter_isAttackIdle(this->unk18)) {
        this->unk20 = 45;
    }
    time = this->unk20;
    if (time <= 16) {
        this->unk1C = time * 8;
    } else if (time >= 45) {
        this->unk1C -= 16;
        if (this->unk1C <= 0) {
            entityDelete(&this->entity);
            return;
        }
    }
    this->unk20++;
}

INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_8006A0F0);

INCLUDE_ASM("game/nonmatchings/fighters/metalgarurumon", func_8009D308);

extern EntityVtable D_8006A134;

/* One of the 17 points of func_8009D4EC's ring: on a circle of 0x1000 at height 0, and 1.25 times as far out at
 * height -0x400. */
typedef struct Unk8009D4ECPoint {
    /* 0x0 */ SVECTOR outer;
    /* 0x8 */ SVECTOR inner;
} Unk8009D4ECPoint;

/* The entity class of virtual table D_8006A134 (constructor func_8009D4EC, size 0x14C). */
typedef struct Unk8009D4EC {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Fighter *fighter;
    /* 0x01C */ Unk8009D4ECPoint points[17]; /* a 16th of a turn apart, the last one again at angle 0 */
    /* 0x12C */ Vec3 position; /* the character's (Fighter_getPosition) */
    /* 0x138 */ u8 unk138[0x13C - 0x138];
    /* 0x13C */ s32 unk13C; /* 0x100 at construction */
    /* 0x140 */ s32 unk140;
    /* 0x144 */ s32 unk144;
    /* 0x148 */ s32 vramY;  /* Fighter_getVramY of the character */
} Unk8009D4EC;

/* Builds the entity at the fighter's position (Fighter_getPosition) with its ring of points. The match depends on a
 * pointer to each point's outer and inner vector (the loop then walks the inner one's address). */
Entity *func_8009D4EC(Unk8009D4EC *this, Fighter *fighter) {
    s32 i;
    SVECTOR *outer;
    SVECTOR *inner;
    s16 sin;
    s16 cos;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006A134;
    this->fighter = fighter;
    Fighter_getPosition(fighter, &this->position);
    this->unk13C = 0x100;
    this->unk140 = 0;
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

/* The tick of func_8009D4EC's entity: follows the character's position until Fighter_isAttackIdle holds or bit 2
 * of its flags (Fighter_isOnGround) clears, and deletes itself once 0x13C, growing by 0x15, reaches 0x200. */
void func_8009D5D4(Unk8009D4EC *this) {
    if (this->unk140 == 0) {
        if (Fighter_isAttackIdle(this->fighter) || !Fighter_isOnGround(this->fighter)) {
            this->unk140++;
        } else {
            Fighter_getPosition(this->fighter, &this->position);
        }
    }
    this->unk13C += 0x15;
    if (this->unk13C >= 0x200) {
        entityDelete(&this->entity);
    }
}

/* The draw of func_8009D4EC's ring entity: spins by unk13C * 2, scales by (unk13C, 0x300 - unk13C, unk13C), and draws
 * its 16 semi-transparent quads fading with 0x200 - unk13C. */
void func_8009D68C(Unk8009D4EC *this, Camera *camera) {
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
    matrixSetRotationY(mp, this->unk13C * 2);
    matrixScale(mp, this->unk13C, 0x300 - this->unk13C, this->unk13C);
    setModelMatrix(mp);
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x9F;
    shape.flags = 9;
    c = 0x200 - this->unk13C;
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

/* The destructor of the entity class of vtable D_8006A284, which func_8009AB40 installs. */
void func_8009D8BC(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_8006A25C, which func_8009B834 installs. */
void func_8009D904(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void MetalGarurumonSpecial2Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = PROJECTILE_HIT_VTABLE;
    this->entity.vtable = &PROJECTILE_VTABLE;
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
    this->entity.vtable = &METALGARURUMON_SPECIAL3_HITBOX_VTABLE;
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
void func_8009DA8C(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = PROJECTILE_HIT_VTABLE;
    this->entity.vtable = &PROJECTILE_VTABLE;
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

/* The destructor of the entity class of vtable D_8006A15C, which func_8009D20C installs. */
void func_8009DB2C(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_8006A134, which func_8009D4EC installs. */
void func_8009DB74(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_8006A134);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_8006A15C);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_8006A184);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_8006A1AC);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", METALGARURUMON_SPECIAL3_HITBOX_HIT_VTABLE);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", METALGARURUMON_SPECIAL3_HITBOX_VTABLE);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", METALGARURUMON_SPECIAL2_PROJECTILE_HIT_VTABLE);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", METALGARURUMON_SPECIAL2_PROJECTILE_VTABLE);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_8006A25C);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", D_8006A284);
INCLUDE_RODATA("game/nonmatchings/fighters/metalgarurumon", METALGARURUMON_VTABLE);
