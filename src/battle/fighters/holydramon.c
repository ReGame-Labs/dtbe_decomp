/* Holydramon (CHARACTER_HOLYDRAMON): the fighter createFighter builds for it, its moves, and the entities they
 * spawn: the special move 1's hitbox and effect, the special move 2's hitboxes, and the special move 3's effects. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/grid_vertex.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "gte.h"

struct HolydramonSpecial1Hitbox *HolydramonSpecial1Hitbox_init(struct HolydramonSpecial1Hitbox *this, Fighter *fighter,
                                                               Vec3 *position, VECTOR *velocity, Fight *fight);
struct HolydramonSpecial1Effect *HolydramonSpecial1Effect_init(struct HolydramonSpecial1Effect *this, Fighter *fighter);
extern const EntityVtableData HOLYDRAMON_SPECIAL3_START_EFFECT_VTABLE;
extern const EntityVtableData HOLYDRAMON_SPECIAL3_EFFECT_VTABLE;
extern const EntityVtableData HOLYDRAMON_SPECIAL2_SPARK_VTABLE;
extern const EntityVtableData HOLYDRAMON_SPECIAL2_HIT_EFFECT_VTABLE;
extern const VtableEntry HOLYDRAMON_SPECIAL2_HITBOX_HIT_VTABLE[];
extern const EntityVtableData HOLYDRAMON_SPECIAL2_HITBOX_VTABLE;
extern const EntityVtableData HOLYDRAMON_SPECIAL1_EFFECT_VTABLE;
extern const VtableEntry HOLYDRAMON_SPECIAL1_HITBOX_HIT_VTABLE[];
extern const EntityVtableData HOLYDRAMON_SPECIAL1_HITBOX_VTABLE;
extern const FighterVtableData HOLYDRAMON_VTABLE;

typedef struct Holydramon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s16 unk4A4;
    /* 0x4A6 */ s16 unk4A6;
    /* 0x4A8 */ s16 unk4A8;
} Holydramon;
void Holydramon_spawnSpecial1Hitbox(struct Holydramon *this);
void Holydramon_spawnSpecial1Effect(Fighter *this);

/* Builds Holydramon: a Fighter with its own vtable. */
Holydramon *Holydramon_init(Holydramon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &HOLYDRAMON_VTABLE.entries.entity;
    this->unk4A4 = 0;
    this->unk4A6 = 0;
    this->unk4A8 = 0;
    return this;
}

/* Holydramon's destructor. */
void Holydramon_destroy(Entity *this, s32 flags) {
    this->vtable = &HOLYDRAMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Throw: Fighter's; at frame 0 holds the opponent and hits with high launch; at frame 18 if the opponent is
 * within 0x180 horizontal and 0x140 vertical distance, hits with strong launch; spawns a hit spark when a hit lands. */
void Holydramon_throw(Fighter *this, s32 frame) {
    s16 facing;
    s32 hit;
    Fighter *opponent;
    Vec3 velocity;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    facing = Fighter_getFacing(this);
    hit = 0;
    switch (frame) {
    case 0:
        Fighter_hold(opponent, 30);
        velocity.vx = facing * 1820;
        velocity.vy = -0x4718;
        velocity.vz = 0;
        Fighter_takeHit(opponent, 0x428C1400, &velocity, 0);
        hit = 1;
        break;
    case 18: {
        Vec3 myPos;
        Vec3 oppPos;
        s32 dx;
        s32 dy;

        Fighter_getPosition(this, &myPos);
        Fighter_getOpponentPosition(this, &oppPos);
        dx = myPos.vx - oppPos.vx;
        if (dx < 0) {
            dx = oppPos.vx - myPos.vx;
        }
        dy = myPos.vy - oppPos.vy;
        if (dy < 0) {
            dy = oppPos.vy - myPos.vy;
        }
        if (dx < 0x180 && dy < 0x140) {
            velocity.vx = facing * 18200;
            velocity.vy = -0x38E0;
            velocity.vz = 0;
            Fighter_takeHit(opponent, 0xC28C2000, &velocity, 0);
            hit = 1;
        }
        break;
    }
    }
    if (hit) {
        HitSpark *spark;
        VECTOR pos;

        Fighter_getNodePosition(this, &pos, 12, &D_80010824);
        spark = allocEntityMemory(sizeof(HitSpark));
        if (spark != NULL) {
            HitSpark_init(entityOperatorNewAt(sizeof(HitSpark), spark), (Vec3 *)&pos, (VECTOR *)&ZERO_VECTOR, 0xC0,
                          0x808080);
        }
        Fighter_addEntity(this, (Entity *)spark);
    }
}

/* Special move 1: the voice and its effect at frame 1, the hitbox and the shot sound at frame 6; until frame 7 the
 * force brakes a sixteenth of the horizontal velocity. */
void Holydramon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Fighter_playVoice(this, 0x92);
        Holydramon_spawnSpecial1Effect(this);
    }
    if (frame == 6) {
        Holydramon_spawnSpecial1Hitbox((Holydramon *)this);
        Fighter_playSound(this, 0x8D);
    }
    if (frame < 7) {
        this->force.vx += -this->velocity.vx >> 4;
    }
}

/* Special move 1 in the air: as on the ground, with a push backward at frame 6, and until frame 7 braking a fall too.
 */
void Holydramon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    Fighter_lockSteering(this);
    if (frame == 1) {
        Fighter_playVoice(this, 0x92);
        Holydramon_spawnSpecial1Effect(this);
    }
    if (frame == 6) {
        Holydramon_spawnSpecial1Hitbox((Holydramon *)this);
        Fighter_playSound(this, 0x8D);
        this->force.vx -= Fighter_getFacing(this) * 0x3000;
    }
    if (frame < 7) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

/* Fires the special move 1's hitbox from the fighter's node 12, 96 a frame forward (the facing kept at 0x4A4), and
 * calls Fighter_setSpecial1Cooldown(30). */
void Holydramon_spawnSpecial1Hitbox(Holydramon *this) {
    Vec3 position;
    VECTOR velocity;
    Fight *obj;
    Entity *child;

    Fighter_getNodePosition(&this->base, (VECTOR *)&position, 12, &D_80010824);
    this->unk4A4 = Fighter_getFacing(&this->base);
    velocity.vx = this->unk4A4 * 96;
    velocity.vy = 0;
    velocity.vz = 0;
    obj = Fighter_getScene(&this->base);
    child = allocEntityMemory(0x2CC);
    if (child != NULL) {
        HolydramonSpecial1Hitbox_init(entityOperatorNewAt(0x2CC, child), &this->base, &position, &velocity, obj);
    }
    Fighter_addEntity(&this->base, child);
    Fighter_setSpecial1Cooldown(&this->base, 30);
}

/* Spawns the special move 1's effect. */
void Holydramon_spawnSpecial1Effect(Fighter *this) {
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        HolydramonSpecial1Effect_init(entityOperatorNewAt(0x48, child), this);
    }
    Fighter_addEntity(this, child);
}
void Holydramon_spawnSpecial2Hitbox(Holydramon *this, s32 angle);

/* Special move 2: at frame 0 clears 0x4A8, Fighter_setSpecial2Cooldown(60), the voice and the sound; on frames 3 to 25
 * a hitbox a frame toward the facing, braking a sixteenth of the horizontal velocity. */
void Holydramon_special2(Holydramon *this, s32 frame) {
    Fighter_special2(&this->base, frame);
    Fighter_lockSteering(&this->base);
    if (frame == 0) {
        this->unk4A8 = 0;
        Fighter_setSpecial2Cooldown(&this->base, 60);
        Fighter_playVoice(&this->base, 0x93);
        Fighter_playSound(&this->base, 0x8E);
    }
    if (frame >= 3 && frame < 26) {
        if (Fighter_getFacing(&this->base) > 0) {
            Holydramon_spawnSpecial2Hitbox(this, 0);
        } else {
            Holydramon_spawnSpecial2Hitbox(this, 0x800);
        }
        this->base.force.vx += -this->base.velocity.vx >> 4;
    }
}

/* Special move 2 in the air: as on the ground, on frames 0 to 25, braking a fall too. */
void Holydramon_airSpecial2(Holydramon *this, s32 frame) {
    Fighter_airSpecial2(&this->base, frame);
    Fighter_lockSteering(&this->base);
    if (frame == 0) {
        this->unk4A8 = 0;
        Fighter_setSpecial2Cooldown(&this->base, 60);
        Fighter_playVoice(&this->base, 0x93);
        Fighter_playSound(&this->base, 0x8E);
    }
    if (frame < 26) {
        if (Fighter_getFacing(&this->base) > 0) {
            Holydramon_spawnSpecial2Hitbox(this, 0);
        } else {
            Holydramon_spawnSpecial2Hitbox(this, 0x800);
        }
        this->base.force.vx -= this->base.velocity.vx >> 4;
        if (this->base.velocity.vy > 0) {
            this->base.force.vy -= this->base.velocity.vy;
        }
    }
}

extern const VECTOR HOLYDRAMON_SPECIAL2_HITBOX_OFFSET;

const VECTOR HOLYDRAMON_SPECIAL2_HITBOX_OFFSET = { 0, 0x20, 0x80, 0 };

struct HolydramonSpecial2Hitbox *HolydramonSpecial2Hitbox_init(struct HolydramonSpecial2Hitbox *this,
                                                               Holydramon *fighter, Vec3 *position, VECTOR *velocity,
                                                               Fight *fight);

/* Spawns a special move 2 hitbox at the character's point 12 (moved by HOLYDRAMON_SPECIAL2_HITBOX_OFFSET), flying
 * toward angle (0 right, 0x800 left) at a 180th of the circle table's unit. */
void Holydramon_spawnSpecial2Hitbox(Holydramon *this, s32 angle) {
    Vec3 position;
    VECTOR velocity;
    Fight *fight;
    Entity *child;
    s32 cos, sin;

    Fighter_getNodePosition(&this->base, (VECTOR *)&position, 12, &HOLYDRAMON_SPECIAL2_HITBOX_OFFSET);
    /* The match depends on reading the table into s32 locals: an s16 divided in place is shortened to a HImode
     * division (an extra sll/sra 16 after each quotient) */
    cos = COS_SIN_TABLE[angle & 0xFFF].cos;
    sin = COS_SIN_TABLE[angle & 0xFFF].sin;
    velocity.vx = cos / 180;
    velocity.vy = sin / 180;
    velocity.vz = 0;
    fight = Fighter_getScene(&this->base);
    child = allocEntityMemory(0xBC);
    if (child != NULL) {
        HolydramonSpecial2Hitbox_init(entityOperatorNewAt(0xBC, child), this, &position, &velocity, fight);
    }
    Fighter_addEntity(&this->base, child);
}

struct HolydramonSpecial3StartEffect *HolydramonSpecial3StartEffect_init(struct HolydramonSpecial3StartEffect *this,
                                                                         Fighter *fighter);
void Holydramon_spawnSpecial3Effect(Holydramon *this);

/* Special move 3: calls Fighter_lockSteering, consumes 0x10000 gauge and plays clip 2 and voice 0x94 at frame 0, spawns
 * HolydramonSpecial3StartEffect_init at frames 0, 2 and 4; at frame 16 if within (0x400, 0x100) of the opponent
 * switches to clip 0x1A and sets unk4A6, then spawns Holydramon_spawnSpecial3Effect with sound 0x8F every 4 frames
 * until the clip ends. */
void Holydramon_special3(Holydramon *this, s32 frame) {
    Fighter *opponent = Fighter_getOpponent(&this->base);

    Fighter_lockSteering(&this->base);
    if (frame == 0) {
        Fighter_addGauge(&this->base, -0x10000);
        this->unk4A4 = Fighter_getFacing(&this->base);
        Fighter_playActionClip(&this->base, 2, 0, 0, -1);
        Fighter_playVoice(&this->base, 0x94);
        this->base.invulnerableFrames = 10;
        goto spawn;
    }
    if (frame == 2 || frame == 4) {
        Entity *child;
    spawn:
        child = allocEntityMemory(0x34);
        if (child != NULL) {
            HolydramonSpecial3StartEffect_init(entityOperatorNewAt(0x34, child), &this->base);
        }
        Fighter_addEntity(&this->base, child);
    }
    if (this->unk4A6 == 0) {
        if (frame == 0x10) {
            Vec3 pos1;
            Vec3 pos2;

            Fighter_getPosition(&this->base, &pos2);
            Fighter_getPosition(opponent, &pos1);
            {
                s32 x = pos2.vx, y = pos2.vy, z = pos2.vz;
                x -= pos1.vx;
                y -= pos1.vy;
                z -= pos1.vz;
                pos2.vx = x;
                pos2.vy = y;
                pos2.vz = z;
            }
            if ((pos2.vx >= 0 ? pos2.vx : -pos2.vx) < 0x400 && (pos2.vy >= 0 ? pos2.vy : -pos2.vy) < 0x100) {
                Fighter_accelerateTo(&this->base, 0);
                Fighter_playActionClip(&this->base, 0x1A, 0, 0, -1);
                this->unk4A6 = 1;
            }
        }
    } else {
        Fighter_accelerateTo(&this->base, 0);
        if ((this->unk4A6 & 3) == 0) {
            Fighter_playSound(&this->base, 0x8F);
            Holydramon_spawnSpecial3Effect(this);
        }
        this->unk4A6++;
        if (Fighter_isActionClipDone(&this->base)) {
            this->unk4A6 = 0;
        }
    }
}

struct HolydramonSpecial3Effect *HolydramonSpecial3Effect_init(struct HolydramonSpecial3Effect *this, Fighter *fighter,
                                                               Vec3 *position);

/* Spawns the special move 3 effect at the opponent, up to 0x120 to either side at random. */
void Holydramon_spawnSpecial3Effect(Holydramon *this) {
    Fight *fight = Fighter_getScene(&this->base);
    Vec3 position;
    Entity *child;

    Fighter_getPosition(Fighter_getOpponent(&this->base), &position);
    position.vx += ((s32)(mersenneTwisterGenerate(&fight->random) & 0x3F) - 0x20) * 9;
    child = allocEntityMemory(0x38);
    if (child != NULL) {
        HolydramonSpecial3Effect_init(entityOperatorNewAt(0x38, child), &this->base, &position);
    }
    Fighter_addEntity(&this->base, child);
}

/* The special move 1's hitbox: it flies straight for 65 frames. */
typedef struct HolydramonSpecial1Hitbox {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Hit hit;
    /* 0x034 */ u8 unk34[0x38 - 0x34];
    /* 0x038 */ CollisionSphere sphere;
    /* 0x080 */ Fighter *fighter;
    /* 0x084 */ Vec3 position;
    /* 0x090 */ u8 unk90[0x2A4 - 0x90];
    /* 0x2A4 */ Vec3 velocity;
    /* 0x2B0 */ u8 unk2B0[0x2B4 - 0x2B0];
    /* 0x2B4 */ s32 unk2B4;
    /* 0x2B8 */ s32 unk2B8;
    /* 0x2BC */ s32 speed; /* the velocity's length */
    /* 0x2C0 */ s32 facing; /* the character's (Fighter_getFacing) */
    /* 0x2C4 */ s32 age;
    /* 0x2C8 */ s16 vramY; /* Fighter_getVramY of the character */
} HolydramonSpecial1Hitbox;

/* Builds the special move 1's hitbox for fighter at position, flying at velocity, its sphere in its side's list of
 * fight. */
HolydramonSpecial1Hitbox *HolydramonSpecial1Hitbox_init(HolydramonSpecial1Hitbox *this, Fighter *fighter,
                                                        Vec3 *position, VECTOR *velocity, Fight *fight) {
    VECTOR v;
    s32 x, y, z;
    s32 vx, vy, vz;

    entityInit(&this->entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->hit, fighter, 0x6A81800, (Vec3 *)velocity, 2);
    this->hit.vtable = HOLYDRAMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &HOLYDRAMON_SPECIAL1_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->sphere, position, 0xC0, &this->hit);
    v = *velocity;
    v.vx <<= 5;
    v.vy -= 0x3000;
    v.vz <<= 5;
    Hit_setKnockback(&this->hit, &v);
    this->fighter = fighter;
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
    this->unk2B4 = 0;
    this->unk2B8 = 0;
    this->speed = vecGetLength(velocity);
    this->facing = Fighter_getFacing(this->fighter);
    this->age = 0;
    this->vramY = Fighter_getVramY(fighter);
    this->sphere.entity = &this->entity;
    if (Fighter_getSide(this->fighter) == 0) {
        Fight_addSide0Shape(fight, &this->sphere.link);
    } else {
        Fight_addSide1Shape(fight, &this->sphere.link);
    }
    return this;
}

/* The special move 1 hitbox's destructor. */
void HolydramonSpecial1Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = HOLYDRAMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &HOLYDRAMON_SPECIAL1_HITBOX_VTABLE.entries;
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
static inline Entity *HolydramonSpecial1Hitbox_newFlash(HolydramonSpecial1Hitbox *owner) {
    Entity *child = allocEntityMemory(0x58);

    if (child != NULL) {
        GuardFlash_initDefaultInline(entityOperatorNewAt(0x58, child), (VECTOR *)&owner->position);
    }
    return child;
}

/* g++'s new of ParticleBurst_init's burst (0x3C bytes, kind 4, five particles) at owner's position: NULL when the
 * allocation fails. */
static inline Entity *HolydramonSpecial1Hitbox_newBurst(HolydramonSpecial1Hitbox *owner) {
    Entity *child = allocEntityMemory(0x3C);

    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 4, &owner->position, 0x20, 0x100, 5, 0x808080);
    }
    return child;
}

/* On a hit: Hit_apply; when it struck a fighter it disables its sphere and adds a flash when the fighter guards, or a
 * burst of 5 particles. */
void HolydramonSpecial1Hitbox_hit(HolydramonSpecial1Hitbox *this, CollisionSphere *sum) {
    Entity *target;

    Hit_apply(&this->hit, sum);
    target = sum->entity;
    if (target != NULL && entityGetKind(target) == ENTITY_KIND_FIGHTER) {
        this->sphere.flags.bits.disabled = 1;
        /* The match depends on the two news as inlines taking the owner (a ternary of their results). */
        entityAddSibling(&this->entity, Fighter_isGuarding((Fighter *)target) ? HolydramonSpecial1Hitbox_newFlash(this)
                                                                             : HolydramonSpecial1Hitbox_newBurst(this));
    }
}

/* Flies by its velocity, the sphere with it, for 65 frames, then deletes itself. The match depends on the unit's
 * -fno-cse-follow-jumps (Makefile): the else block reloads 0x2C4. */
void HolydramonSpecial1Hitbox_tick(HolydramonSpecial1Hitbox *this) {
    if (this->age > 64) {
        entityDelete(&this->entity);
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
        this->sphere.position.vx = x;
        this->sphere.position.vy = y;
        this->sphere.position.vz = z;
        this->age++;
    }
}

/* Draws a tapering spiral along the hitbox's path. Taking the address of the next radius
 * separately keeps the initial loop test as a signed halfword load from the stack. */
void HolydramonSpecial1Hitbox_draw(HolydramonSpecial1Hitbox *this, Camera *camera) {
    VECTOR position;
    VECTOR velocity;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    GridVertex points[64];
    u_long *ot;
    u16 vramY;
    s32 age;
    s32 shade;
    s32 i;
    s16 *nextRadius;
    s32 j;
    s32 radius;

    gte_loadRotTransScratch(SCRATCH_VIEW_MATRIX);
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    position = *(VECTOR *)&this->position;
    /* The original code also copies the velocity, though only the position feeds the spiral. */
    velocity = *(VECTOR *)&this->velocity;
    ot = camera->ot.slots;
    vramY = this->vramY;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv1)[0] = 0x3F;
    UV_BYTES(shape.uv2)[0] = UV_BYTES(shape.uv3)[0] = 0;
    if (this->facing > 0) {
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv2)[1] = 0xC0;
        UV_BYTES(shape.uv1)[1] = UV_BYTES(shape.uv3)[1] = 0xEF;
    } else {
        UV_BYTES(shape.uv1)[1] = UV_BYTES(shape.uv3)[1] = 0xC0;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv2)[1] = 0xEF;
    }

    shade = 64 - this->age;
    if (shade > 16) {
        shade = 16;
    }
    if (shade < 0) {
        shade = 0;
    }
    shape.color = ((shade * 40) >> 4) | ((shade * 5) << 8) | (shade << 19);
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 9;

    radius = this->age + 20;
    age = this->age;
    for (i = 0; i < 64; i++) {
        s32 angle = (age << 9) - (i << 8);

        points[i].vy = position.vy + ((COS_SIN_TABLE[angle & 0xFFF].cos * radius) >> 9);
        points[i].vz = position.vz + ((COS_SIN_TABLE[angle & 0xFFF].sin * radius) >> 9);
        points[i].vx = position.vx - ((i * age * this->facing * 3) >> 2);
        points[i].pad = radius;
        radius--;
    }

    /* Each strip runs from one point on the spiral to the next. The pad holds its radius. */
    radius = this->age * 10;
    for (i = 0; i < 63; i++) {
        j = i + 1;
        nextRadius = &points[j].pad;
        if (*nextRadius <= 0) {
            break;
        }

        corners[0].vx = points[i].vx;
        corners[0].vy = corners[1].vy = points[i].vy;
        corners[0].vz = corners[1].vz = points[i].vz;
        corners[1].vx = points[i].vx + radius;
        corners[2].vx = points[i + 1].vx;
        corners[2].vy = corners[3].vy = points[i + 1].vy;
        corners[2].vz = corners[3].vz = points[i + 1].vz;
        corners[3].vx = points[i + 1].vx + radius;
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, camera->zShift);
    }
}

/* The special move 1's effect, at the fighter for 11 frames. */
typedef struct HolydramonSpecial1Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Vec3 position; /* the character's (Fighter_getPosition) */
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s32 age;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s16 vramY; /* Fighter_getVramY of the character */
} HolydramonSpecial1Effect;

/* Builds the special move 1's effect for fighter, at its position. */
HolydramonSpecial1Effect *HolydramonSpecial1Effect_init(HolydramonSpecial1Effect *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &HOLYDRAMON_SPECIAL1_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    Fighter_getPosition(fighter, &this->position);
    this->unk2C = 0x40;
    this->unk30 = 0x40;
    this->unk34 = 0x80;
    this->unk38 = 0;
    this->age = 0;
    this->unk40 = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 1 effect's destructor. */
void HolydramonSpecial1Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &HOLYDRAMON_SPECIAL1_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Deletes itself after 10 frames. The match depends on taking the Entity the virtual call passes and its class in a
 * local: a pointer param's REG_EQUIV doubles its live length (-dl: 20 insns, 10 for the local), so global-alloc would
 * give the count $v1 before `this`. */
void HolydramonSpecial1Effect_tick(Entity *entity) {
    HolydramonSpecial1Effect *this = (HolydramonSpecial1Effect *)entity;

    if (this->age < 10) {
        this->age++;
    } else {
        entityDelete(&this->entity);
    }
}

/* The offset from the character's point 12 at which the special move 1 effect is drawn. */
extern const VECTOR HOLYDRAMON_SPECIAL1_EFFECT_OFFSET;

const VECTOR HOLYDRAMON_SPECIAL1_EFFECT_OFFSET = { 0, 0x20, 0x80, 0 };

/* Draws the special move 1's effect: the cell (0x80, 0x80) as a square at the character's point 12, turned
 * -0x100 per frame, whose half sides (sine / 16 across, cosine / 8 up) and shade shrink to nothing over 10 frames.
 * The match depends on gte_loadRotTransSplit: its operand-less moves end CSE's reuse of %hi(PRIM_BUFFER_FREE), so
 * the packet read keeps its own short-lived high and camera->zShift takes $v1. */
void HolydramonSpecial1Effect_draw(HolydramonSpecial1Effect *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 angle;
    s32 left;
    s32 shade;
    u16 vramY;

    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x80;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xBF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    shape.flags = 9;
    shade = (10 - this->age) * 16;
    shape.color = shade | (shade << 8) | (shade << 16);
    vramY = this->vramY;
    shape.clut = getClut(0x1C0, vramY + 0xFE);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    packet = PRIM_BUFFER_FREE;
    zShift = camera->zShift + 1;
    ot = camera->ot.slots;
    Fighter_getNodePosition(this->fighter, (VECTOR *)&this->position, 12, &HOLYDRAMON_SPECIAL1_EFFECT_OFFSET);
    angle = -this->age << 8;
    left = 10 - this->age;
    corners[0].vy = this->position.vy + ((COS_SIN_TABLE[angle & 0xFFF].cos >> 3) * left) / 10;
    corners[0].vx = this->position.vx + ((COS_SIN_TABLE[angle & 0xFFF].sin >> 4) * left) / 10;
    corners[1].vy = this->position.vy + ((COS_SIN_TABLE[(angle + 0x400) & 0xFFF].cos >> 3) * left) / 10;
    corners[1].vx = this->position.vx + ((COS_SIN_TABLE[(angle + 0x400) & 0xFFF].sin >> 4) * left) / 10;
    corners[2].vy = this->position.vy + ((COS_SIN_TABLE[(angle + 0xC00) & 0xFFF].cos >> 3) * left) / 10;
    corners[2].vx = this->position.vx + ((COS_SIN_TABLE[(angle + 0xC00) & 0xFFF].sin >> 4) * left) / 10;
    corners[3].vy = this->position.vy + ((COS_SIN_TABLE[(angle + 0x800) & 0xFFF].cos >> 3) * left) / 10;
    corners[3].vx = this->position.vx + ((COS_SIN_TABLE[(angle + 0x800) & 0xFFF].sin >> 4) * left) / 10;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = this->position.vz;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    gte_loadRotTransSplit(SCRATCH_VIEW_MATRIX);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* The special move 3 effect (Holydramon_spawnSpecial3Effect makes it at the opponent): it hits the opponent at frame 8.
 */
typedef struct HolydramonSpecial3Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Vec3 position;
    /* 0x28 */ u8 unk28[0x30 - 0x28];
    /* 0x30 */ s32 frames;
    /* 0x34 */ s16 vramY; /* Fighter_getVramY of the character */
} HolydramonSpecial3Effect;

/* Constructs the special move 3 effect for fighter at position. The match depends on reading
 * the three words before storing any, as vecCopy does, and on storing fighter between the reads and the
 * writes. */
HolydramonSpecial3Effect *HolydramonSpecial3Effect_init(HolydramonSpecial3Effect *this, Fighter *fighter,
                                                        Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &HOLYDRAMON_SPECIAL3_EFFECT_VTABLE.entries;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->fighter = fighter;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 3 effect's destructor. */
void HolydramonSpecial3Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &HOLYDRAMON_SPECIAL3_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Hits fighter's opponent with damage word 0x1EB01900, knocked up by 0x1554 and sideways by 0x238C: to the left when it
 * stands right of `from`. */
static inline void hitOpponentFrom(Fighter *fighter, Vec3 *from) {
    Vec3 position;
    Vec3 knockback;
    Fighter *opponent;
    s32 direction;

    opponent = Fighter_getOpponent(fighter);
    Fighter_getPosition(opponent, &position);
    direction = 1;
    /* The match depends on the opponent's x being the first operand */
    if (position.vx > from->vx) {
        direction = -1;
    }
    knockback.vx = direction * 0x238C;
    knockback.vy = -0x1554;
    knockback.vz = 0;
    Fighter_takeHit(opponent, 0x1EB01900, &knockback, 0);
}

/* The special move 3 effect's frame: at frame 8 it hits the owner's opponent and bursts 3 sparks at its position; it
 * deletes itself at frame 24. The match depends on the hit being an inline taking &this->position (the game computes
 * that address before the calls and keeps it for the burst). */
void HolydramonSpecial3Effect_tick(HolydramonSpecial3Effect *this) {
    Entity *child;

    if (this->frames >= 24) {
        entityDelete(&this->entity);
        return;
    }
    if (this->frames == 8) {
        hitOpponentFrom(this->fighter, &this->position);
        child = allocEntityMemory(0x3C);
        if (child != NULL) {
            ParticleBurst_init(entityOperatorNewAt(0x3C, child), 4, &this->position, 0x30, 0x100, 3, 0x808080);
        }
        entityAddSibling(&this->entity, child);
    }
    this->frames++;
}

/* Draws the special move 3 effect: a beam of six quads rising from below the position (wider as the effect starts),
 * then between frames 9 and 24 a fan of eight gouraud quads around it and a ring of 16 textured quads.
 * The match depends on the empty do-while (it keeps sched1 from moving the camera loads), the two pad variables
 * (vramY's pseudo-register number picks the reload stack slots) and the braces in the fan block. */
void HolydramonSpecial3Effect_draw(HolydramonSpecial3Effect *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    VECTOR position;
    u_long *ot;
    u8 *packet;
    s32 zShift;
    s32 pad0;
    s32 pad1;
    u16 vramY;
    s32 k;
    s32 rise;
    s32 shade;
    s32 width;
    s32 i;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    do {
    } while (0);
    zShift = camera->zShift + 1;
    shape.flags = 0;
    vramY = this->vramY;
    k = 24 - this->frames;
    if (k > 16) {
        k = 16;
    }
    shade = k * 12;
    width = k * 6;
    rise = this->frames;
    if (rise > 8) {
        rise = 8;
    }
    rise = (8 - rise) << 8;
    shape.color = (shade >> 1) | (shade << 8) | (shade << 16);
    shape.clut = getClut(0x1C0, vramY + 0xF9);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 9;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xC0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xEF;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    position.vx = this->position.vx;
    position.vy = this->position.vy - rise;
    position.vz = this->position.vz;
    corners[0].vx = corners[2].vx = position.vx - width;
    corners[1].vx = corners[3].vx = position.vx + width;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    corners[0].vy = corners[1].vy = position.vy - 0x100;
    corners[2].vy = corners[3].vy = position.vy;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x88;
    for (i = 1; i < 6; i++) {
        corners[0].vy = corners[1].vy = position.vy - (i + 1) * 0x200 + 0x100;
        corners[2].vy = corners[3].vy = position.vy - i * 0x200 + 0x100;
        packet = buildPolyFT4(&shape, packet, ot, zShift);
    }
    if (this->frames >= 9 && this->frames < 24) {
        PolyG4Shape fan;
        GridVertex ring[17];
        SVECTOR center;
        s32 i;
        s32 shade = (24 - this->frames) * 24;

        fan.flags = 0;
        center.vx = this->position.vx;
        center.vy = this->position.vy;
        center.vz = this->position.vz;
        for (i = 0; i < 17; i++) {
            ring[i].vx = this->position.vx + (COS_SIN_TABLE[(i << 8) & 0xF00].cos >> 3);
            ring[i].vy = this->position.vy + (COS_SIN_TABLE[(i << 8) & 0xF00].sin >> 3);
            ring[i].vz = this->position.vz;
        }
        /* The braces keep the ring's stack slot free for the glow block: a statement at this level after the ring's
         * address is taken would keep the slot in use. */
        {
            fan.colors[1] = (shade >> 2) | ((shade >> 1) << 8) | (shade << 16);
            fan.colors[0] = fan.colors[2] = fan.colors[3] = 0;
            fan.flags = (fan.flags & ~3) | 9;
            for (i = 0; i < 8; i++) {
                fan.corners[0] = (SVECTOR *)&ring[i * 2];
                fan.corners[1] = &center;
                fan.corners[2] = (SVECTOR *)&ring[i * 2 + 1];
                fan.corners[3] = (SVECTOR *)&ring[i * 2 + 2];
                packet = buildPolyG4(&fan, packet, ot, zShift);
            }
        }
    }
    if (this->frames >= 9 && this->frames < 24) {
        PolyGT4Shape glow;
        GridVertex band[17];
        GridVertex band2[17];
        s32 radius = this->frames - 8;
        s32 shade = (24 - this->frames) * 12;

        glow.flags = 0;
        for (i = 0; i < 17; i++) {
            s32 cos = COS_SIN_TABLE[(i << 8) & 0xF00].cos * radius;
            s32 sin = COS_SIN_TABLE[(i << 8) & 0xF00].sin * radius;

            band[i].vx = this->position.vx + (cos >> 6);
            band[i].vz = this->position.vz + (sin >> 6);
            band2[i].vx = this->position.vx + (cos >> 7);
            band2[i].vz = this->position.vz + (sin >> 7);
            band[i].vy = this->position.vy;
            band2[i].vy = this->position.vy;
        }
        glow.u1 = glow.u3 = 0x3F;
        glow.v0 = glow.v1 = 0xEF;
        glow.v2 = glow.v3 = 0xC0;
        glow.colors[0] = glow.colors[1] = (shade >> 2) | ((shade >> 1) << 8) | (shade << 16);
        glow.u0 = glow.u2 = 0;
        glow.clut = getClut(0x1C0, vramY + 0xFA);
        glow.tpage = getTPage(0, 1, 0x1C0, vramY);
        glow.colors[2] = glow.colors[3] = 0;
        glow.flags = (glow.flags & ~3) | 9;
        for (i = 0; i < 16; i++) {
            glow.corners[0] = (SVECTOR *)&band[i];
            glow.corners[1] = (SVECTOR *)&band[i + 1];
            glow.corners[2] = (SVECTOR *)&band2[i];
            glow.corners[3] = (SVECTOR *)&band2[i + 1];
            packet = buildPolyGT4(&glow, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

/* The special move 3's start effect (0x34 bytes): special move 3 makes one at frames 0, 2 and 4, at the character. */
typedef struct HolydramonSpecial3StartEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Vec3 position; /* the character's (Fighter_getPosition) */
    /* 0x28 */ u8 unk28[0x2C - 0x28];
    /* 0x2C */ s32 frames;
    /* 0x30 */ s16 vramY; /* the character's 0x440 (Fighter_getVramY) */
} HolydramonSpecial3StartEffect; /* size 0x34 */

/* Constructs the special move 3's start effect for fighter. */
HolydramonSpecial3StartEffect *HolydramonSpecial3StartEffect_init(HolydramonSpecial3StartEffect *this,
                                                                  Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &HOLYDRAMON_SPECIAL3_START_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 3's start effect's destructor. */
void HolydramonSpecial3StartEffect_destroy(Entity *this, s32 flags) {
    this->vtable = &HOLYDRAMON_SPECIAL3_START_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 3's start effect's tick: follows the character's position, and deletes itself after 24
 * frames.
 * The match depends on the unit's -fno-cse-follow-jumps (Makefile): the else block reloads frames. */
void HolydramonSpecial3StartEffect_tick(HolydramonSpecial3StartEffect *this) {
    Fighter_getPosition(this->fighter, &this->position);
    if (this->frames >= 24) {
        entityDelete(&this->entity);
    } else {
        this->frames++;
    }
}

/* Draws the special move 3's start effect: 32 quads between a ring of radius min(frames, 16) at the character's
 * position and a second ring above it, fading over the 24 frames.
 * The match depends on the empty do-while (it keeps sched1 from moving the camera loads past the frames load) and
 * on the pad variables (the PRE pass hashes vramY's pseudo-register number, which picks the reload stack slots). */
void HolydramonSpecial3StartEffect_draw(HolydramonSpecial3StartEffect *this, Camera *camera) {
    PolyGT4Shape shape;
    GridVertex band[33];
    GridVertex band2[33];
    u_long *ot;
    s32 zShift;
    u8 *packet;
    s32 radius;
    s32 shade;
    s32 pad0;
    s32 pad1;
    s32 pad2;
    s32 pad3;
    s32 pad4;
    s32 pad5;
    s32 pad6;
    s32 pad7;
    s32 pad8;
    u16 vramY;
    s32 i;
    GridVertex *inner;
    GridVertex *outer;

    gte_loadRotTransTempA2(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    do {
    } while (0);
    zShift = camera->zShift;
    shape.flags = 0;
    vramY = this->vramY;
    shade = (24 - this->frames) * 8;
    radius = this->frames;
    if (radius > 16) {
        radius = 16;
    }
    inner = band;
    outer = band2;
    for (i = 0; i < 33; i++) {
        u16 py = this->position.vy;
        s16 angle = (i << 7) & 0xF80;
        s16 x = ((COS_SIN_TABLE[angle].cos >> 2) * radius) >> 4;
        s16 z = ((COS_SIN_TABLE[angle].sin >> 2) * radius) >> 4;
        s32 height = (COS_SIN_TABLE[((i << 9) + (this->frames << 8)) & 0xFFF].sin >> 4) + 0x300;

        inner[i].vx = outer[i].vx = x + this->position.vx;
        inner[i].vz = outer[i].vz = z + this->position.vz;
        inner[i].vy = py;
        outer[i].vy = py - height * this->frames / 24;
    }
    shape.u1 = shape.u3 = 0x3F;
    shape.u0 = shape.u2 = 0;
    shape.colors[2] = shape.colors[3] = 0;
    shape.colors[0] = shape.colors[1] = (shade >> 2) | ((shade >> 1) << 8) | (shade << 16);
    shape.v0 = shape.v1 = 0xEF;
    shape.v2 = shape.v3 = 0xC0;
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.flags = (shape.flags & ~3) | 9;
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    for (i = 0; i < 32; i++) {
        shape.corners[0] = (SVECTOR *)&band[i];
        shape.corners[1] = (SVECTOR *)&band[i + 1];
        shape.corners[2] = (SVECTOR *)&band2[i];
        shape.corners[3] = (SVECTOR *)&band2[i + 1];
        packet = buildPolyGT4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* A hitbox of the special move 2 (one a frame): like SaintGargomon's special move 3 missile, with a flag at 0xBA. */
typedef struct HolydramonSpecial2Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Holydramon *owner;
    /* 0x84 */ Fight *fight; /* the part goes into its side's list of it */
    /* 0x88 */ Vec3 position;
    /* 0x94 */ s32 unk94;
    /* 0x98 */ Vec3 velocity;
    /* 0xA4 */ u8 unkA4[0xB4 - 0xA4];
    /* 0xB4 */ s32 age;
    /* 0xB8 */ s16 vramY;   /* Fighter_getVramY of the owner */
    /* 0xBA */ u16 stopped; /* set with the part's flags.bits.disabled: while the owner's 0x4A8 is set, and after
                             * 32 frames; it then slows by a quarter a frame */
} HolydramonSpecial2Hitbox;

/* Builds a hitbox of the special move 2 for fighter at position, moving by velocity (its knockback 4 times that), its
 * part in its side's list of fight; stopped if fighter's 0x4A8 is set. */
HolydramonSpecial2Hitbox *HolydramonSpecial2Hitbox_init(HolydramonSpecial2Hitbox *this, Holydramon *fighter,
                                                        Vec3 *position, VECTOR *velocity, Fight *fight) {
    VECTOR v;
    s32 x, y, z;
    s32 vx, vy, vz;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    Hit_init(&this->parts.base, &fighter->base, 0x2AC0D00, (Vec3 *)velocity, 0);
    this->parts.base.vtable = HOLYDRAMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &HOLYDRAMON_SPECIAL2_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, position, 0x80, &this->parts.base);
    v = *velocity;
    v.vx <<= 2;
    v.vy <<= 2;
    v.vz <<= 2;
    Hit_setKnockback(&this->parts.base, &v);
    this->owner = fighter;
    this->fight = fight;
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
    this->age = 0;
    this->stopped = 0;
    this->vramY = Fighter_getVramY(&fighter->base);
    this->parts.part.entity = &this->parts.entity;
    if (Fighter_getSide(&this->owner->base) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    if (this->owner->unk4A8 != 0) {
        this->stopped = 1;
        this->parts.part.flags.bits.disabled = 1;
    }
    return this;
}

/* The special move 2 hitbox's destructor. */
void HolydramonSpecial2Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = HOLYDRAMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->entity.vtable = &HOLYDRAMON_SPECIAL2_HITBOX_VTABLE.entries;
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

struct HolydramonSpecial2HitEffect *HolydramonSpecial2HitEffect_init(struct HolydramonSpecial2HitEffect *this,
                                                                     Fighter *fighter);
struct HolydramonSpecial2Spark *HolydramonSpecial2Spark_init(struct HolydramonSpecial2Spark *this, Fighter *fighter,
                                                             Fight *fight);

void HolydramonSpecial2Hitbox_hit(HolydramonSpecial2Hitbox *this, CollisionSphere *shape) {
    Entity *target;
    Entity *child;
    s32 i;

    if (this->owner->unk4A8 != 0) {
        return;
    }
    Hit_apply(&this->parts.base, shape);
    target = shape->entity;
    this->stopped = 1;
    this->parts.part.flags.bits.disabled = 1;
    if (target == NULL || entityGetKind(target) != ENTITY_KIND_FIGHTER) {
        return;
    }
    this->owner->unk4A8 = 1;
    if (Fighter_isGuarding((Fighter *)target)) {
        Entity *flash = allocEntityMemory(0x58);
        if (flash != NULL) {
            GuardFlash_initDefaultInline(entityOperatorNewAt(0x58, flash), (VECTOR *)&this->position);
        }
        entityAddSibling(&this->parts.entity, flash);
    } else {
        child = allocEntityMemory(0x48);
        if (child != NULL) {
            HitSpark_init(entityOperatorNewAt(0x48, child), &this->position, (VECTOR *)&ZERO_VECTOR, 0x80, 0x808080);
        }
        entityAddSibling(&this->parts.entity, child);
        child = allocEntityMemory(0x30);
        if (child != NULL) {
            HolydramonSpecial2HitEffect_init(entityOperatorNewAt(0x30, child), &this->owner->base);
        }
        entityAddSibling(&this->parts.entity, child);
        Fighter_hold((Fighter *)target, 25);
        for (i = 4; i >= 0; i--) {
            child = allocEntityMemory(0x40);
            if (child != NULL) {
                HolydramonSpecial2Spark_init(entityOperatorNewAt(0x40, child), &this->owner->base, this->fight);
            }
            entityAddSibling(&this->parts.entity, child);
        }
    }
}

/* Moves by its velocity with the part following; stopped while the owner's 0x4A8 is set and after 32 frames, then slows
 * by a quarter a frame; deletes itself after 40. The match depends on the unit's -fno-cse-follow-jumps (Makefile): the
 * else block reloads 0xB4. */
void HolydramonSpecial2Hitbox_tick(HolydramonSpecial2Hitbox *this) {
    s32 x, y, z;

    if (this->owner->unk4A8 != 0) {
        this->stopped = 1;
        this->parts.part.flags.bits.disabled = 1;
    }
    if (this->stopped) {
        this->velocity.vx -= this->velocity.vx >> 2;
        this->velocity.vy -= this->velocity.vy >> 2;
        this->velocity.vz -= this->velocity.vz >> 2;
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
    this->parts.part.position.vx = x;
    this->parts.part.position.vy = y;
    this->parts.part.position.vz = z;
    if (++this->age > 40) {
        entityDelete(&this->parts.entity);
    } else if (this->age > 32) {
        this->stopped = 1;
        this->parts.part.flags.bits.disabled = 1;
    }
}

/* Draws the growing hitbox, stepping through the texture cells every eight frames.
 * The match depends on the integer draw argument and the GTE load temporaries. */
void HolydramonSpecial2Hitbox_draw(HolydramonSpecial2Hitbox *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    VECTOR position;
    u8 *packet;
    u_long *ot;
    u16 vramY;
    s32 cell;
    s32 shade;
    s16 size;
    s32 zShift;

    gte_loadRotTransScratch(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift + 1;
    shape.flags = 0;
    vramY = this->vramY;
    cell = this->age >> 3;
    if (cell < 3) {
        cell *= 0x30;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x2F;
    } else {
        cell = (cell - 3) * 0x30;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x30;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x5F;
    }
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = cell + 0x30;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = cell + 0x5F;
    shape.clut = getClut(0x1C0, vramY + 0xFC);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shade = 40 - this->age;
    shape.color = (shade << 1) | (shade << 9) | (shade << 17);
    shape.flags = (shape.flags & ~3) | 9;
    position = *(VECTOR *)&this->position;
    size = (s16)this->age * 8;
    corners[0].vx = corners[2].vx = position.vx - size;
    corners[1].vx = corners[3].vx = position.vx + size;
    corners[0].vy = corners[1].vy = position.vy - size;
    corners[2].vy = corners[3].vy = position.vy + size;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* The special move 2's hit effect (made by HolydramonSpecial2Hitbox_hit, one a hit): it stays 24 frames where the
 * character was struck. */
typedef struct HolydramonSpecial2HitEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position; /* the opponent's top (Fighter_getOpponentTopPosition) */
    /* 0x24 */ u8 unk24[0x28 - 0x24];
    /* 0x28 */ s32 frames;
    /* 0x2C */ s16 vramY; /* the character's 0x440 (Fighter_getVramY) */
} HolydramonSpecial2HitEffect;

/* Constructs the special move 2's hit effect for fighter, at the opponent's top (Fighter_getOpponentTopPosition). */
HolydramonSpecial2HitEffect *HolydramonSpecial2HitEffect_init(HolydramonSpecial2HitEffect *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &HOLYDRAMON_SPECIAL2_HIT_EFFECT_VTABLE.entries;
    Fighter_getOpponentTopPosition(fighter, &this->position);
    this->vramY = Fighter_getVramY(fighter);
    this->frames = 0;
    return this;
}

/* The special move 2's hit effect's destructor. */
void HolydramonSpecial2HitEffect_destroy(Entity *this, s32 flags) {
    this->vtable = &HOLYDRAMON_SPECIAL2_HIT_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2's hit effect's tick: deletes itself after 24 frames.
 * The match depends on the unit's -fno-cse-follow-jumps (Makefile): the else block reloads frames. */
void HolydramonSpecial2HitEffect_tick(HolydramonSpecial2HitEffect *this) {
    if (this->frames >= 24) {
        entityDelete(&this->entity);
    } else {
        this->frames++;
    }
}

/* Copies v into a matrix's translation, the three words read before any is stored. */
static inline void setTranslationHE(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 2's hit effect: two fans of 16 quads between a band of radius frame * 8 and a half-width
 * one, turned 0x200 and back. The pad variables set the pseudo-register numbers the PRE pass hashes the six
 * loop-invariant copies with (its buckets pick the reload stack slots); the sum-of-eight form is the same shift as
 * the multiply by 8 once combine runs, but counts four more instructions in PRE's table size. */
void HolydramonSpecial2HitEffect_draw(HolydramonSpecial2HitEffect *this, Camera *camera) {
    PolyGT4Shape shape;
    GridVertex band[17];
    GridVertex band2[17];
    MatrixWords m;
    MATRIX *mp;
    u_long *ot;
    s32 zShift;
    u8 *packet;
    s32 shade;
    s32 pad0;
    s32 pad1;
    s32 pad2;
    s32 pad3;
    s32 pad4;
    s32 pad5;
    s32 pad6;
    s32 pad7;
    u16 vramY;
    s32 i;
    s32 t;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    shape.flags = 0;
    packet = PRIM_BUFFER_FREE;
    t = 24 - this->frames;
    shade = (t + t) + (t + t) + (t + t) + (t + t) + t - t;
    vramY = this->vramY;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    for (i = 0; i < 17; i++) {
        s32 angle = (i << 8) & 0xF00;
        s16 x = ((COS_SIN_TABLE[angle].cos >> 2) * this->frames) >> 5;
        s16 z = ((COS_SIN_TABLE[angle].sin >> 2) * this->frames) >> 5;

        band[i].vx = x;
        band[i].vz = z;
        band2[i].vx = x >> 1;
        band2[i].vz = z >> 1;
        band[i].vy = 0;
        band2[i].vy = 0;
    }
    shape.u1 = 0x3F;
    shape.v0 = 0xEF;
    shape.v1 = 0xEF;
    shape.u3 = 0x3F;
    shape.u0 = 0;
    shape.u2 = 0;
    shape.v2 = 0xC0;
    shape.v3 = 0xC0;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    mp = &m.m;
    matrixSetRotationZ(mp, 0x200);
    setTranslationHE(m.m.t, &this->position);
    setModelMatrix(mp);
    shape.colors[0] = shape.colors[1] = shade | (shade << 8) | (shade << 16);
    shape.colors[2] = shape.colors[3] = 0;
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 9;
    for (i = 0; i < 16; i++) {
        shape.corners[0] = (SVECTOR *)&band[i];
        shape.corners[1] = (SVECTOR *)&band[i + 1];
        shape.corners[2] = (SVECTOR *)&band2[i];
        shape.corners[3] = (SVECTOR *)&band2[i + 1];
        packet = buildPolyGT4(&shape, packet, ot, zShift);
    }
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    matrixSetRotationZ(mp, -0x200);
    setTranslationHE(m.m.t, &this->position);
    setModelMatrix(mp);
    shape.colors[0] = shape.colors[1] = shade | (shade << 8) | (shade << 16);
    shape.colors[2] = shape.colors[3] = 0;
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 9;
    for (i = 0; i < 16; i++) {
        shape.corners[0] = (SVECTOR *)&band[i];
        shape.corners[1] = (SVECTOR *)&band[i + 1];
        shape.corners[2] = (SVECTOR *)&band2[i];
        shape.corners[3] = (SVECTOR *)&band2[i + 1];
        packet = buildPolyGT4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* The special move 2's spark (0x40 bytes, five a hit, made by HolydramonSpecial2Hitbox_hit). */
typedef struct HolydramonSpecial2Spark {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position; /* the opponent's top (Fighter_getOpponentTopPosition) */
    /* 0x24 */ u8 unk24[0x28 - 0x24];
    /* 0x28 */ Vec3 velocity; /* x and y random, z 0; loses a quarter every tick */
    /* 0x34 */ u8 unk34[0x38 - 0x34];
    /* 0x38 */ s32 frames;
    /* 0x3C */ s16 vramY; /* the character's 0x440 (Fighter_getVramY) */
} HolydramonSpecial2Spark;

/* Constructs the special move 2's spark for fighter, at the opponent's top (Fighter_getOpponentTopPosition), with a
 * velocity of x and y random in -0x40 to 0x3E (fight's generator). It reads the character's 0x440 twice. */
HolydramonSpecial2Spark *HolydramonSpecial2Spark_init(HolydramonSpecial2Spark *this, Fighter *fighter, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &HOLYDRAMON_SPECIAL2_SPARK_VTABLE.entries;
    Fighter_getOpponentTopPosition(fighter, &this->position);
    this->vramY = Fighter_getVramY(fighter);
    this->velocity.vx = ((s32)(mersenneTwisterGenerate(&fight->random) & 0x3F) - 0x20) * 2;
    this->velocity.vy = ((s32)(mersenneTwisterGenerate(&fight->random) & 0x3F) - 0x20) * 2;
    this->velocity.vz = 0;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 2's spark's destructor. */
void HolydramonSpecial2Spark_destroy(Entity *this, s32 flags) {
    this->vtable = &HOLYDRAMON_SPECIAL2_SPARK_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2's spark's tick: for 24 frames it drifts by its velocity, which loses a quarter every frame; then
 * it deletes itself. */
void HolydramonSpecial2Spark_tick(HolydramonSpecial2Spark *this) {
    s32 x, y, z;

    if (this->frames >= 24) {
        entityDelete(&this->entity);
    } else {
        /* The match depends on counting the frame first, and on the velocity slowing in place before the
         * position is read whole (HolydramonSpecial2Hitbox_tick's shape). */
        this->frames++;
        this->velocity.vx -= this->velocity.vx >> 2;
        this->velocity.vy -= this->velocity.vy >> 2;
        this->velocity.vz -= this->velocity.vz >> 2;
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
}

/* Draws a fading, fixed-size spark using the first three cells of the hitbox texture.
 * The match depends on the same camera cast and GTE load as HolydramonSpecial2Hitbox_draw. */
void HolydramonSpecial2Spark_draw(HolydramonSpecial2Spark *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    VECTOR position;
    u8 *packet;
    u_long *ot;
    u16 vramY;
    s32 cell;
    s32 shade;
    s32 zShift;

    gte_loadRotTransScratch(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift + 1;
    shape.flags = 0;
    vramY = this->vramY;
    cell = this->frames >> 3;
    if (cell < 3) {
        cell *= 0x30;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x2F;
    } else {
        cell = (cell - 3) * 0x30;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x30;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x5F;
    }
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = cell + 0x30;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = cell + 0x5F;
    shape.clut = getClut(0x1C0, vramY + 0xFC);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shade = 24 - this->frames;
    shape.color = (shade << 3) | (shade << 11) | (shade << 19);
    shape.flags = (shape.flags & ~3) | 9;
    position = *(VECTOR *)&this->position;
    corners[0].vx = corners[2].vx = position.vx - 0x80;
    corners[1].vx = corners[3].vx = position.vx + 0x80;
    corners[0].vy = corners[1].vy = position.vy - 0x80;
    corners[2].vy = corners[3].vy = position.vy + 0x80;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

const EntityVtableData HOLYDRAMON_SPECIAL3_START_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HolydramonSpecial3StartEffect_tick),
        VTABLE_ENTRY(0, HolydramonSpecial3StartEffect_draw),
        VTABLE_ENTRY(0, HolydramonSpecial3StartEffect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData HOLYDRAMON_SPECIAL3_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HolydramonSpecial3Effect_tick),
        VTABLE_ENTRY(0, HolydramonSpecial3Effect_draw),
        VTABLE_ENTRY(0, HolydramonSpecial3Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData HOLYDRAMON_SPECIAL2_SPARK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HolydramonSpecial2Spark_tick),
        VTABLE_ENTRY(0, HolydramonSpecial2Spark_draw),
        VTABLE_ENTRY(0, HolydramonSpecial2Spark_destroy),
    },
    VTABLE_END,
};

const EntityVtableData HOLYDRAMON_SPECIAL2_HIT_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HolydramonSpecial2HitEffect_tick),
        VTABLE_ENTRY(0, HolydramonSpecial2HitEffect_draw),
        VTABLE_ENTRY(0, HolydramonSpecial2HitEffect_destroy),
    },
    VTABLE_END,
};

const VtableEntry HOLYDRAMON_SPECIAL2_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, HolydramonSpecial2Hitbox_hit),
    VTABLE_ENTRY(-0x18, HolydramonSpecial2Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData HOLYDRAMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HolydramonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, HolydramonSpecial2Hitbox_draw),
        VTABLE_ENTRY(0, HolydramonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData HOLYDRAMON_SPECIAL1_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HolydramonSpecial1Effect_tick),
        VTABLE_ENTRY(0, HolydramonSpecial1Effect_draw),
        VTABLE_ENTRY(0, HolydramonSpecial1Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry HOLYDRAMON_SPECIAL1_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, HolydramonSpecial1Hitbox_hit),
    VTABLE_ENTRY(-0x18, HolydramonSpecial1Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData HOLYDRAMON_SPECIAL1_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HolydramonSpecial1Hitbox_tick),
        VTABLE_ENTRY(0, HolydramonSpecial1Hitbox_draw),
        VTABLE_ENTRY(0, HolydramonSpecial1Hitbox_destroy),
    },
    VTABLE_END,
};

const FighterVtableData HOLYDRAMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Holydramon_destroy),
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
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Holydramon_throw),
        VTABLE_ENTRY(0, Holydramon_special1),
        VTABLE_ENTRY(0, Holydramon_special2),
        VTABLE_ENTRY(0, Holydramon_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Holydramon_airSpecial1),
        VTABLE_ENTRY(0, Holydramon_airSpecial2),
    },
    VTABLE_END,
};
