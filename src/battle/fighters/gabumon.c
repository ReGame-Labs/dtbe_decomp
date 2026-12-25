/* Gabumon (CHARACTER_GABUMON): the fighter createFighter builds for it, its moves, the special move 1's projectile
 * and the special move 2's effect. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/scene_graph.h"
#include "engine/math/block_copy.h"
#include "engine/math/matrix.h"

extern const FaceEntry GABUMON_FACES[];
extern const FighterVtableData GABUMON_VTABLE;

/* The special move 2's effect, on the fighter: its tick spawns the sparks of vtable D_8006895C. */
typedef struct GabumonSpecial2Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44;
    /* 0x48 */ s32 unk48;
    /* 0x4C */ s32 unk4C;
    /* 0x50 */ s32 vramY; /* Fighter_getVramY of the character */
} GabumonSpecial2Effect;

GabumonSpecial2Effect *GabumonSpecial2Effect_init(GabumonSpecial2Effect *this, Fighter *fighter);

extern const EntityVtableData GABUMON_SPECIAL2_EFFECT_VTABLE;
extern const EntityVtableData GABUMON_SPECIAL1_PROJECTILE_VTABLE;
extern const VtableEntry GABUMON_SPECIAL1_PROJECTILE_HIT_VTABLE[];
void Gabumon_spawnSpecial1Projectile(Fighter *this);
Projectile *GabumonSpecial1Projectile_init(Projectile *this, Fighter *fighter, Vec3 *position, Vec3 *velocity);

/* Builds Gabumon: a Fighter with its own vtable and faces. */
Gabumon *Gabumon_init(Gabumon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &GABUMON_VTABLE.entries.entity;
    Fighter_setFaceTable(&this->base, GABUMON_FACES);
    this->special2Damage = 0;
    return this;
}

/* Ends a move: back to face 0. */
void Gabumon_endMove(Fighter *this) {
    Fighter_setFace(this, 0);
}

/* The throw: holds the opponent (frame 0) and carries it along with its own velocity and force until frame 16, when it
 * launches it up and backward (newLaunch). */
void Gabumon_throw(Fighter *this, s32 frame) {
    Fighter *other;
    Vec3 vel;
    s32 side;
    s32 x, y, z;

    Fighter_throw(this, frame);
    other = Fighter_getOpponent(this);
    if (frame < 16) {
        Fighter_accelerateTo(this, 0);
        /* The match depends on each vector read into x, y and z before it is stored. */
        x = this->velocity.vx;
        y = this->velocity.vy;
        z = this->velocity.vz;
        other->velocity.vx = x;
        other->velocity.vy = y;
        other->velocity.vz = z;
        x = this->force.vx;
        y = this->force.vy;
        z = this->force.vz;
        other->force.vx = x;
        other->force.vy = y;
        other->force.vz = z;
    }
    switch (frame) {
    case 0:
        Fighter_hold(other, 16);
        Fighter_setClip(other, FIGHTER_CLIP_STAND, 0, 0);
        break;
    case 16:
        side = -Fighter_getFacing(this);
        vel.vx = side * 10920;
        vel.vy = -18200;
        vel.vz = 0;
        newLaunch(this, &vel, side);
        break;
    }
}

/* Special move 1: voice and face 1 at frame 0; at frame 14 the shot sound, face 0 and the projectile. */
void Gabumon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    Fighter_lockSteering(this);
    switch (frame) {
    case 0:
        Fighter_playVoice(this, 0x85);
        Fighter_setFace(this, 1);
        break;
    case 14:
        Fighter_playSound(this, 0x82);
        Fighter_setFace(this, 0);
        Gabumon_spawnSpecial1Projectile(this);
        break;
    }
}

/* Special move 1 in the air: as on the ground; until frame 15 the force brakes a sixteenth of the horizontal velocity
 * and all of a fall. */
void Gabumon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    Fighter_lockSteering(this);
    switch (frame) {
    case 0:
        Fighter_playVoice(this, 0x85);
        Fighter_setFace(this, 1);
        break;
    case 14:
        Fighter_playSound(this, 0x82);
        Fighter_setFace(this, 0);
        Gabumon_spawnSpecial1Projectile(this);
        break;
    }
    if (frame < 15) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

/* Fires the special move 1's projectile, 0xC0 above the fighter, 96 a frame forward. */
void Gabumon_spawnSpecial1Projectile(Fighter *this) {
    Vec3 position;
    Vec3 velocity;
    Entity *child;

    Fighter_getPosition(this, &position);
    position.vy -= 0xC0;
    velocity.vx = Fighter_getFacing(this) * 96;
    velocity.vy = 0;
    velocity.vz = 0;
    child = allocEntityMemory(0xC0);
    if (child != NULL) {
        GabumonSpecial1Projectile_init(entityOperatorNewAt(0xC0, child), this, &position, &velocity);
    }
    Fighter_addEntity(this, child);
}

void Gabumon_spawnSpecial2Effect(Fighter *this);

/* Special move 2, a rising attack: voice 0x86 at frame 0; at frame 6 a push forward and up, hits of kind 3 from damage
 * 0x1D00 and its effect. From frame 6 a rise brakes along x; until frame 17, every 4 frames, part 0x80 hits with the
 * force as knockback, its damage a quarter less when the last hit has no damage left. */
void Gabumon_special2(Gabumon *this, s32 frame) {
    s32 push;

    Fighter_special2(&this->base, frame);
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0x86);
        this->special2Damage = 0;
        break;
    case 6:
        push = ((s64)this->base.mass * 0x238C) >> 16;
        this->base.force.vx += push * Fighter_getFacing(&this->base);
        this->special2Damage = 0x1D00;
        this->base.hitKind = 3;
        this->base.force.vy -= ((s64)this->base.mass * 0x7FF8) >> 16;
        Gabumon_spawnSpecial2Effect(&this->base);
        break;
    }
    if (frame >= 6) {
        if (this->base.velocity.vy > 0) {
            this->base.force.vx -= this->base.velocity.vx >> 3;
        }
        if (frame < 18) {
            if (((frame - 6) & 3) == 0) {
                if ((this->base.hitDamage & HIT_DAMAGE_MASK) == 0) {
                    this->special2Damage -= this->special2Damage >> 2;
                }
                this->base.attackParts = 0x80;
                this->base.hitDamage = this->special2Damage | 0x46AC0000;
                this->base.hitKnockback = this->base.force;
            }
        } else {
            this->base.attackParts = 0;
        }
    }
}

/* Spawns the special move 2's effect. */
void Gabumon_spawnSpecial2Effect(Fighter *this) {
    Entity *child = allocEntityMemory(0x54);

    if (child != NULL) {
        GabumonSpecial2Effect_init(entityOperatorNewAt(0x54, child), this);
    }
    Fighter_addEntity(this, child);
}

/* Builds the special move 1's projectile, a Projectile of radius 0x60 and speed 0x900. */
Projectile *GabumonSpecial1Projectile_init(Projectile *this, Fighter *fighter, Vec3 *position, Vec3 *velocity) {
    Projectile_init(this, fighter, position, velocity, 0x60, 0x6A81E00, 0x900, 3);
    this->parts.base.vtable = GABUMON_SPECIAL1_PROJECTILE_HIT_VTABLE;
    this->parts.entity.vtable = &GABUMON_SPECIAL1_PROJECTILE_VTABLE.entries;
    return this;
}

void GabumonSpecial1Projectile_draw(Projectile *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    Vec3 *pos;
    u_long *ot;
    s32 zShift;
    s32 dir;
    s32 radius;
    s32 doubleRadius;
    s32 prod1;
    s32 prod2;
    s32 vramY;
    s32 u;
    s32 x, y, z;

    pos = &this->position;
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
    zShift = camera->zShift;
    setModelMatrix(&m.m);

    dir = 1;
    if (this->velocity.vx < 0) {
        dir = -1;
    }

    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x1F;
    shape.color = 0x808080;

    radius = this->radius;
    doubleRadius = radius * 2;
    corners[0].vy = corners[1].vy = -radius;
    corners[2].vy = corners[3].vy = radius;
    prod1 = dir * doubleRadius;

    u = (this->age << 4) & 0x60;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    vramY = this->vramY;
    shape.clut = ((vramY + 0x7F) << 6) | 0x1C;
    prod2 = dir * radius;
    shape.tpage = (((vramY & 0x100) >> 4) | 7) | ((vramY & 0x200) << 2);
    corners[0].vx = corners[2].vx = -prod1;
    corners[1].vx = corners[3].vx = prod2;

    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, zShift);
}

/* Builds the special move 2's effect for fighter: three 0x1000 scales (0x1C, 0x24, 0x2C) and 0x80 at 0x44. */
GabumonSpecial2Effect *GabumonSpecial2Effect_init(GabumonSpecial2Effect *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &GABUMON_SPECIAL2_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->unk1C = 0x1000;
    this->unk20 = 0;
    this->unk24 = 0x1000;
    this->unk28 = 0;
    this->unk2C = 0x1000;
    this->unk30 = 0;
    this->unk34 = 0;
    this->unk38 = 0;
    this->unk3C = 0;
    this->unk40 = 0;
    this->unk44 = 0x80;
    this->unk48 = 0;
    this->unk4C = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The entity class of virtual table D_8006895C (func_80087E14): a matrix copied in, a value easing to
 * 0x280 at 0x38 and a life at 0x3C. */
typedef struct Unk80087E14 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ MATRIX matrix;
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44; /* the VRAM half of the clut and tpage */
} Unk80087E14;

extern const EntityVtableData D_8006895C;
Unk80087E14 *func_80087E14(Unk80087E14 *this, MATRIX *matrix, s32 life, s32 vramY);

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

/* Ticks the special move 2's effect: until its 8th tick takes the world matrix of the model's part 7, turned by 0x280
 * about x. From the 3rd tick it spawns eight sparks a tick (func_80087E14), an eighth of a turn apart, and 0x44 fades
 * by 8 a tick, by 0x10 more once the fighter's attack is over; at 0 it deletes itself. */
void GabumonSpecial2Effect_tick(GabumonSpecial2Effect *this) {
    MATRIX m;
    s32 i;
    s32 life;
    s32 vramY;

    this->unk3C = this->unk4C & 3;
    this->unk40 += (0x300 - this->unk40) >> 3;
    if (this->unk48 == 0) {
        m = *getWorldMatrix(&this->fighter->model->parts[7]->mesh.object);
        copyMatrix((MATRIX *)&this->unk1C, matrixRotateX(&m, 0x280));
        if (this->unk4C >= 8) {
            this->unk48++;
        }
    }
    if (Fighter_isAttackIdle(this->fighter)) {
        this->unk44 -= 0x10;
        if (this->unk44 <= 0) {
            entityDelete(&this->entity);
            return;
        }
    }
    if (this->unk4C >= 3) {
        life = this->unk44 * 3 / 2;
        vramY = this->vramY;
        m = *(MATRIX *)&this->unk1C;
        for (i = 7; i >= 0; i--) {
            matrixRotateZ(&m, 0x200);
            entityAddSibling(&this->entity, NEW_ENTITY(sizeof(Unk80087E14), func_80087E14, &m, life, vramY));
        }
    }
    this->unk4C++;
    this->unk44 -= 8;
    if (this->unk44 <= 0) {
        entityDelete(&this->entity);
    }
}

void GabumonSpecial2Effect_draw(GabumonSpecial2Effect *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u8 *packet;
    void *ot;
    s32 zShift;
    s32 c;
    u8 u;
    s32 vramY;
    s16 z = 0x100;

    setModelMatrix((MATRIX *)&this->unk1C);
    packet = PRIM_BUFFER_FREE;
    corners[0].vy = corners[1].vy = -0xC0;
    corners[2].vy = corners[3].vy = 0xC0;
    corners[0].vx = corners[1].vx = corners[2].vx = corners[3].vx = 0;
    corners[1].vz = corners[3].vz = z;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x1F;
    ot = camera->ot.slots;
    zShift = camera->zShift + 1;
    corners[0].vz = corners[2].vz = z - this->unk40;
    c = this->unk44;
    shape.color = (c | (c << 8)) | (c << 16);
    u = (this->unk3C << 5) - 0x80;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    vramY = this->vramY;
    shape.clut = ((vramY + 0x7C) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.flags = 9;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    shape.clut = ((vramY + 0x7D) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x47) | ((vramY & 0x200) << 2);
    shape.flags = (shape.flags & ~3) | 0xA;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Constructs D_8006895C's entity, a spark of the special move 2's effect, with a copy of matrix and a life. */
Unk80087E14 *func_80087E14(Unk80087E14 *this, MATRIX *matrix, s32 life, s32 vramY) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006895C.entries;
    copyMatrix(&this->matrix, matrix);
    this->unk38 = 0;
    this->unk3C = life;
    this->unk40 = 0;
    this->unk44 = vramY;
    return this;
}

/* The tick of D_8006895C's entity: turns its matrix by 0xB0 about z, eases 0x38 an eighth of the way to
 * 0x280, and deletes itself once 0x3C, down 0x10 a frame, runs out. */
void func_80087EC4(Unk80087E14 *this) {
    matrixRotateZ(&this->matrix, 0xB0);
    this->unk38 += (0x280 - this->unk38) >> 3;
    this->unk3C -= 0x10;
    if (this->unk3C <= 0) {
        entityDelete(&this->entity);
    }
}

void func_80087F3C(Unk80087E14 *this, Camera *camera) {
    SVECTOR corners[4];
    PolyGT4Shape shape;
    s32 x;
    s32 c;
    void *ot;
    s32 zShift;
    u8 *packet;
    s32 vramY;

    setModelMatrix(&this->matrix);
    corners[0].vy = corners[1].vy = -0x40;
    corners[2].vy = corners[3].vy = 0x40;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.colors[1] = shape.colors[3] = 0;
    shape.u0 = shape.u2 = 0;
    shape.u1 = shape.u3 = 0x1F;
    shape.v0 = shape.v1 = 0x20;
    x = this->unk38;
    corners[0].vx = corners[2].vx = x;
    corners[1].vx = corners[3].vx = x - (x >> 2);
    corners[0].vz = corners[2].vz = 0x120 - x;
    corners[1].vz = corners[3].vz = 0x120 - (x >> 3);
    c = this->unk3C;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    vramY = this->unk44;
    shape.colors[0] = shape.colors[2] = (c | (c << 8)) | (c << 16);
    shape.v2 = shape.v3 = 0x37;
    shape.clut = ((vramY + 0x7E) << 6) | 0x1C;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.flags = 9;
    PRIM_BUFFER_FREE = buildPolyGT4(&shape, packet, ot, zShift + 1);
}

/* Gabumon's destructor. */
void Gabumon_destroy(Entity *this, s32 flags) {
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The projectile's destructor, a copy of Projectile's (game has 11 identical ones). */
void GabumonSpecial1Projectile_destroy(UnkPartsEntity38 *this, s32 flags) {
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

/* The special move 2 effect's destructor. */
void GabumonSpecial2Effect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the special move 2's sparks (vtable D_8006895C). */
void func_800881C4(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Gabumon's faces (Fighter_setFace): for each, the frame buffer rectangles it copies and where to. */
const RECT D_800688AC = { 0x168, 0, 8, 24 };
const RECT D_800688B4 = { 0x140, 0xFA, 16, 1 };
const RECT D_800688BC = { 0x140, 0x20, 8, 40 };
const RECT D_800688C4 = { 0x140, 0xF7, 16, 1 };
const RECT D_800688CC = { 0x148, 0x50, 8, 24 };
const RECT D_800688D4 = { 0x140, 0xCB, 16, 1 };
const RECT D_800688DC = { 0x15E, 0x48, 8, 40 };
const RECT D_800688E4 = { 0x140, 0xC9, 16, 1 };
const RECT D_800688EC = { 0x150, 0x50, 8, 24 };
const RECT D_800688F4 = { 0x140, 0xCA, 16, 1 };
const RECT D_800688FC = { 0x166, 0x48, 8, 40 };
const RECT D_80068904 = { 0x140, 0xC8, 16, 1 };
const FaceMove D_8006890C[] = {
    { &D_800688AC, &D_800688CC },
    { &D_800688B4, &D_800688D4 },
    { &D_800688BC, &D_800688DC },
    { &D_800688C4, &D_800688E4 },
};
const FaceMove D_8006892C[] = {
    { &D_800688AC, &D_800688EC },
    { &D_800688B4, &D_800688F4 },
    { &D_800688BC, &D_800688FC },
    { &D_800688C4, &D_80068904 },
};
const FaceEntry GABUMON_FACES[] = { { D_8006890C, 4 }, { D_8006892C, 4 } };
/* the virtual table of the special move 2's sparks (func_80087E14 builds them) */
const EntityVtableData D_8006895C VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_80087EC4),
        VTABLE_ENTRY(0, func_80087F3C),
        VTABLE_ENTRY(0, func_800881C4),
    },
    VTABLE_END,
};

const EntityVtableData GABUMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, GabumonSpecial2Effect_tick),
        VTABLE_ENTRY(0, GabumonSpecial2Effect_draw),
        VTABLE_ENTRY(0, GabumonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry GABUMON_SPECIAL1_PROJECTILE_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, Projectile_hit),
    VTABLE_ENTRY(-0x18, GabumonSpecial1Projectile_destroy),
    VTABLE_END,
};

const EntityVtableData GABUMON_SPECIAL1_PROJECTILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Projectile_tick),
        VTABLE_ENTRY(0, GabumonSpecial1Projectile_draw),
        VTABLE_ENTRY(0, GabumonSpecial1Projectile_destroy),
    },
    VTABLE_END,
};

const FighterVtableData GABUMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Gabumon_destroy),
        },
        VTABLE_ENTRY(0, Gabumon_endMove),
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
        VTABLE_ENTRY(0, Gabumon_throw),
        VTABLE_ENTRY(0, Gabumon_special1),
        VTABLE_ENTRY(0, Gabumon_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Gabumon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
