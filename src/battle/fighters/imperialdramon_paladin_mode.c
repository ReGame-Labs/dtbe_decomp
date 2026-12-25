/* Imperialdramon Paladin Mode (CHARACTER_IMPERIALDRAMON_PALADIN_MODE): the fighter createFighter builds for it, a
 * derived class of Imperialdramon's (imperialdramon.c) that keeps most of its moves, and the entities of its own
 * moves: the intro's effect and the special move 3's hitbox and trail. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/scene_graph.h"
#include "engine/math/matrix.h"

/* The intro's effect: two textured quads on the fighter's model, a base and a narrower one that stretches out of its
 * far end, holds, then shrinks back until the effect deletes itself. */
typedef struct ImperialdramonPaladinModeIntroEffect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ u16 frames;  /* counts up to 88, then the stretch shrinks */
    /* 0x1E */ u16 vramY;   /* Fighter_getVramY of the character */
    /* 0x20 */ u16 state;   /* 0 while the stretch grows, then 1 */
    /* 0x22 */ s16 length;  /* the far end of quads[1]: 0x100 (the base's) to 0x200 */
    /* 0x24 */ Vec3 position;
    /* 0x30 */ s32 positionPad;
    /* 0x34 */ SVECTOR quads[2][4]; /* the base, then the stretch: corners in the model's x = 0 plane */
} ImperialdramonPaladinModeIntroEffect;

/* The special move 3's hitbox (0xF0 bytes): a sphere at the fighter's node 1 and two quads whose length grows. */
typedef struct ImperialdramonPaladinModeSpecial3Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Imperialdramon *fighter;
    /* 0x84 */ Fight *fight;
    /* 0x88 */ u16 frames;     /* counts the ticks; the sphere is enabled at 20, the hitbox deleted after 50 */
    /* 0x8A */ u16 vramY;      /* Fighter_getVramY of the fighter */
    /* 0x8C */ u16 unk8C;      /* while set, the length stays */
    /* 0x8E */ s16 length;     /* 0x140 at first, + 0x18 a tick up to 0x2C0 */
    /* 0x90 */ Vec3 position;  /* the fighter's node 1 (offset D_800694E4) */
    /* 0x9C */ s32 positionPad;
    /* 0xA0 */ Vec3 velocity;  /* the constructor's */
    /* 0xAC */ s32 velocityPad;
    /* 0xB0 */ SVECTOR quads[2][4];
} ImperialdramonPaladinModeSpecial3Hitbox;

ImperialdramonPaladinModeIntroEffect *ImperialdramonPaladinModeIntroEffect_init(
    ImperialdramonPaladinModeIntroEffect *this, Fighter *fighter, Vec3 *position);
extern const TrailPoint D_800694B4[];
extern const EntityVtableData IMPERIALDRAMON_PALADIN_MODE_INTRO_EFFECT_VTABLE;
extern const VtableEntry IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_HIT_VTABLE[];
extern const EntityVtableData IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_VTABLE;
extern const FighterVtableData IMPERIALDRAMON_PALADIN_MODE_VTABLE;
void ImperialdramonPaladinMode_spawnSpecial3Hitbox(Fighter *this);
void ImperialdramonPaladinMode_spawnSpecial3Trail(Fighter *this);
ImperialdramonPaladinModeSpecial3Hitbox *ImperialdramonPaladinModeSpecial3Hitbox_init(
    ImperialdramonPaladinModeSpecial3Hitbox *this, Fighter *fighter, Vec3 *position, Vec3 *velocity, Fight *fight);

/* Builds Imperialdramon Paladin Mode: an Imperialdramon with its own vtable. */
Imperialdramon *ImperialdramonPaladinMode_init(Imperialdramon *this) {
    Imperialdramon_init(this);
    this->base.entity.vtable = &IMPERIALDRAMON_PALADIN_MODE_VTABLE.entries.entity;
    return this;
}

/* Imperialdramon Paladin Mode's destructor. */
void ImperialdramonPaladinMode_destroy(Entity *this, s32 flags) {
    this->vtable = &IMPERIALDRAMON_PALADIN_MODE_VTABLE.entries.entity;
    Imperialdramon_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Intro: spawns its effect at the fighter at frame 1. */
void ImperialdramonPaladinMode_intro(Fighter *this, s32 frame) {
    Vec3 position;
    Entity *child;

    if (frame == 1) {
        Fighter_getPosition(this, &position);
        child = allocEntityMemory(0x74);
        if (child != NULL) {
            ImperialdramonPaladinModeIntroEffect_init(entityOperatorNewAt(0x74, child), this, &position);
        }
        Fighter_addEntity(this, child);
    }
}

void Imperialdramon_special3Hold(Imperialdramon *this, s32 frame);

void ImperialdramonPaladinMode_special3(Imperialdramon *this, s32 frame) {
    Fighter *opponent = Fighter_getOpponent(&this->base);
    Vec3 vec;
    s64 push;

    Fighter_lockSteering(&this->base);
    Imperialdramon_special3Hold(this, frame);
    switch (frame) {
    case 0x3A:
        if (this->holding != 0) {
            vec.vx = 0;
            vec.vy = -0xC710;
            vec.vz = 0;
            Fighter_takeHit(opponent, 0x45B01500, (Vec3 *)&ZERO_VECTOR, 0);
            this->carryVelocity.vy = 0;
            this->hitPending = 1;
            this->carryForce = vec;
        }
        break;

    case 0x3F:
        push = ((s64)this->base.mass * 0xE38) >> 16;
        this->base.force.vx += (s32)-push * Fighter_getFacing(&this->base);
        this->base.force.vy -= ((s64)this->base.mass * 0x8E30) >> 16;
        break;

    case 0x54:
        ImperialdramonPaladinMode_spawnSpecial3Hitbox(&this->base);
        Fighter_playVoice(&this->base, 0xA5);
        break;

    case 0x69:
        ImperialdramonPaladinMode_spawnSpecial3Trail(&this->base);
        Fighter_playSound(&this->base, 0xA0);
        break;
    }

    if ((u32)(frame - 0x40) < 0x42) {
        if (this->base.velocity.vy > 0) {
            this->base.force.vy -= this->base.velocity.vy;
        }
    }
    if ((u32)(frame - 0x40) < 0x1F) {
#if VERSION_JP
        if (this->holding != 0 && this->carryVelocity.vy > 0) {
#else
        if (this->carryVelocity.vy > 0) {
#endif
            this->carryForce.vy -= this->carryVelocity.vy;
        }
    }
}

/* Spawns the special move 3's hitbox at the fighter, 64 a frame forward. */
void ImperialdramonPaladinMode_spawnSpecial3Hitbox(Fighter *this) {
    Fight *unk228 = Fighter_getScene(this);
    Vec3 position;
    Vec3 velocity;
    Entity *child;

    Fighter_getPosition(this, &position);
    velocity.vx = Fighter_getFacing(this) * 64;
    velocity.vy = 0;
    velocity.vz = 0;
    child = allocEntityMemory(0xF0);
    if (child != NULL) {
        ImperialdramonPaladinModeSpecial3Hitbox_init(entityOperatorNewAt(0xF0, child), this, &position, &velocity,
                                                     unk228);
    }
    Fighter_addEntity(this, child);
}

const TrailPoint D_800694B4[] = {
    { 1, { 0, 0, 0, 0 }, { 0x80, 0x80, 0xFF, 0x00 } },
    { 1, { 0, 0x300, 0, 0 }, { 0x64, 0x64, 0x80, 0x00 } },
};

/* Spawns the special move 3's trail (Trail_init with the table D_800694B4). */
void ImperialdramonPaladinMode_spawnSpecial3Trail(Fighter *this) {
    Entity *child = allocEntityMemory(0x690);

    if (child != NULL) {
        Trail_init(entityOperatorNewAt(0x690, child), this, D_800694B4, 2, 8, 15);
    }
    Fighter_addEntity(this, child);
}

/* Builds the special move 3's hitbox at position with velocity. */
ImperialdramonPaladinModeSpecial3Hitbox *ImperialdramonPaladinModeSpecial3Hitbox_init(
    ImperialdramonPaladinModeSpecial3Hitbox *this, Fighter *fighter, Vec3 *position, Vec3 *velocity,
    Fight *fight) {
    entityInit(&this->parts.entity, 0x30000);
    Hit_init(&this->parts.base, fighter, 0x45B03D00, velocity, 1);
    this->parts.base.vtable = IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_HIT_VTABLE;
    this->parts.entity.vtable = &IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->parts.part, position, 0xFF, &this->parts.base);
    {
        s32 y, x, z;

        x = velocity->vx;
        y = velocity->vy;
        z = velocity->vz;
        this->velocity.vx = x;
        this->velocity.vy = y;
        this->velocity.vz = z;
    }
    this->vramY = Fighter_getVramY(fighter);
    this->fighter = (Imperialdramon *)fighter;
    this->quads[0][0].vy = this->quads[0][1].vy = 0x40;
    this->quads[0][0].vx = this->quads[0][1].vx = this->quads[0][2].vx = this->quads[0][3].vx = 0;
    this->quads[0][2].vy = this->quads[0][3].vy = 0x140;
    this->quads[0][0].vz = this->quads[0][2].vz = -0x40;
    this->quads[0][1].vz = this->quads[0][3].vz = 0x40;
    this->quads[1][0].vx = this->quads[1][1].vx = this->quads[1][2].vx = this->quads[1][3].vx = 0;
    this->quads[1][0].vy = this->quads[1][1].vy = 0x140;
    this->quads[1][2].vy = this->quads[1][3].vy = 0x140;
    this->quads[1][0].vz = this->quads[1][2].vz = -0x20;
    this->quads[1][1].vz = this->quads[1][3].vz = 0x20;
    {
        s32 x, y, z;

        x = position->vx;
        y = position->vy;
        z = position->vz;
        this->length = 0x140;
        this->position.vx = x;
        this->position.vy = y;
        this->position.vz = z;
    }
    this->unk8C = 0;
    this->frames = 0;
    this->parts.part.entity = &this->parts.entity;
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    this->fight = fight;
    this->parts.part.flags.bits.disabled = 1;
    return this;
}

/* The special move 3 hitbox's destructor. */
void ImperialdramonPaladinModeSpecial3Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_VTABLE.entries;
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

/* the offset from node 1 where the special move 3's hitbox sits */
const VECTOR D_800694E4 = { 0x2E, 0x180, 1, 0x1000 };

/* Grows the length (unless 0x8C is set) into the second quad's last two corners, follows the fighter's node 1 with
 * the sphere, enables the sphere at frame 20 and deletes the hitbox after frame 50. US also clears the fighter's
 * hold flag from frame 26. */
void ImperialdramonPaladinModeSpecial3Hitbox_tick(ImperialdramonPaladinModeSpecial3Hitbox *this) {
    if (this->unk8C == 0) {
        this->length += 0x18;
        if (this->length > 0x2C0) {
            this->length = 0x2C0;
        }
    }
    this->quads[1][2].vy = this->quads[1][3].vy = this->length;
    Fighter_getNodePosition(&this->fighter->base, (VECTOR *)&this->position, 1, &D_800694E4);
    this->parts.part.position = this->position;
    if (this->frames == 20) {
        this->parts.part.flags.bits.disabled = 0;
    }
#if VERSION_US
    if (this->frames >= 26) {
        this->fighter->holding = 0;
    }
#endif
    if (this->frames > 50) {
        entityDelete(&this->parts.entity);
    } else {
        this->frames++;
    }
}

/* On a hit: Hit_apply, then for a fighter hit the part is disabled. The first time (the owner's 0x4A4 clear) the
 * fighter is also pushed (force (facing * 0x38E0, 0x2AA8, 0), velocity 0), 0x4A4 is set, a burst of 16
 * (ParticleBurst_init) is spawned at the fighter and the part's touched bit is cleared. US also clears the owner's
 * hold flag then. */
void ImperialdramonPaladinModeSpecial3Hitbox_hit(ImperialdramonPaladinModeSpecial3Hitbox *this, CollisionSphere *sum) {
    Fighter *target;
    Vec3 position;
    Vec3 force;
    s16 facing;
    s32 spread;
    Entity *child;

    Hit_apply(&this->parts.base, sum);
    target = (Fighter *)getHitFighter(sum);
    if (target == NULL) {
        return;
    }
    if (this->fighter->unk4A4 == 0) {
        Fighter_getPosition(target, &position);
        this->parts.part.flags.bits.disabled = 1;
        facing = Fighter_getFacing(&this->fighter->base);
        force.vx = facing * 0x38E0;
        force.vy = 0x2AA8;
        force.vz = 0;
        {
            s32 x = force.vx;
            s32 y = force.vy;
            s32 z = force.vz;

            target->force.vx = x;
            target->force.vy = y;
            target->force.vz = z;
        }
        target->velocity.vx = 0;
        target->velocity.vy = 0;
        target->velocity.vz = 0;
        target->velocityPad = 0;
        this->fighter->unk4A4 = 1;
#if VERSION_US
        this->fighter->holding = 0;
#endif
        spread = this->velocity.vx >> 1;
        child = allocEntityMemory(0x3C);
        if (child != NULL) {
            ParticleBurst_init(entityOperatorNewAt(0x3C, child), 4, &position, spread, 0x120, 0x10, 0x808080);
        }
        entityAddSibling(&this->parts.entity, child);
        this->parts.part.flags.bits.touched = 0;
    } else {
        this->parts.part.flags.bits.disabled = 1;
    }
}

/* copy32BytesFixedLow with dst and src given the other way round: GCC then puts the world in $a3 and the local in
 * $a2, the registers these draws' copy uses. */
#define copyWorldBlock(dst, src) \
    ({ \
        __asm__ volatile( \
            "lw $a1, 0(%1); lw $a0, 4(%1); lw $v1, 8(%1); lw $v0, 12(%1); " \
            "sw $a1, 0(%0); sw $a0, 4(%0); sw $v1, 8(%0); sw $v0, 12(%0); " \
            "lw $a1, 16(%1); lw $a0, 20(%1); lw $v1, 24(%1); lw $v0, 28(%1); " \
            "sw $a1, 16(%0); sw $a0, 20(%0); sw $v1, 24(%0); sw $v0, 28(%0)" \
            : \
            : "r"(dst), "r"(src) \
            : "$2", "$3", "$4", "$5", "memory"); \
    })

/* The world matrix of a scene object, transformGetWorld's body as the game inlines it: the parent's world times the
 * local one, or the local one at the root. The object is read through its own pointer so the transform's address is
 * worked out early, which keeps the game's block layout. */
static inline MATRIX *sceneObjectGetWorld(SceneObject *object) {
    MATRIX *world;
    Transform *parent;
    Transform *transform;

    transform = &object->transform;
    if (object->transform.valid) {
        world = &object->transform.world;
    } else {
        parent = object->transform.parent;
        if (parent == NULL || parent == transform) {
            copyWorldBlock(&object->transform.world, &object->transform.local);
            world = &object->transform.world;
        } else {
            object->transform.valid = 1;
            world = matrixMul(&object->transform.world, transformGetWorld(parent), &object->transform.local.m);
        }
    }
    return world;
}

/* Draws the special move 3's hitbox: the fighter's node 1's two quads, the base at (0x7F, 0x40) and the stretch at
 * (0xDF, 0xC0), semi-transparent. */
void ImperialdramonPaladinModeSpecial3Hitbox_draw(ImperialdramonPaladinModeSpecial3Hitbox *this, Camera *camera) {
    MeshPart *part;
    MATRIX *world;
    MATRIX m;
    PolyFT4Shape shape;
    SVECTOR *c0;
    SVECTOR *c1;
    SVECTOR *c2;
    SVECTOR *c3;
    PolyFT4Shape *shapePtr;
    s32 i;

    part = this->fighter->base.model->parts[1];
    world = sceneObjectGetWorld(&part->mesh.object);
    m = *world;
    setModelMatrix(&m);

    shapePtr = &shape;
    shape.flags = 0;
    c3 = &this->quads[0][3];
    c2 = &this->quads[0][2];
    c1 = &this->quads[0][1];
    c0 = &this->quads[0][0];
    for (i = 0; i < 2; i++) {
        shape.corners[0] = c0;
        shape.corners[1] = c1;
        shape.corners[2] = c2;
        shape.corners[3] = c3;
        shape.color = 0x808080;
        if (i == 0) {
            UV_BYTES(shape.uv0)[0] = 0x7F;
            UV_BYTES(shape.uv0)[1] = 0xFF;
            UV_BYTES(shape.uv1)[0] = 0x40;
            UV_BYTES(shape.uv1)[1] = 0xFF;
            UV_BYTES(shape.uv2)[0] = 0x7F;
            UV_BYTES(shape.uv2)[1] = 0xC0;
            UV_BYTES(shape.uv3)[0] = 0x40;
            UV_BYTES(shape.uv3)[1] = 0xC0;
            shape.tpage = getTPage(0, 0, 0x1C0, this->vramY);
            shape.clut = getClut(0x1C0, this->vramY + 0xF5);
        } else {
            UV_BYTES(shape.uv0)[0] = 0xDF;
            UV_BYTES(shape.uv0)[1] = 0xFF;
            UV_BYTES(shape.uv1)[0] = 0xC0;
            UV_BYTES(shape.uv1)[1] = 0xFF;
            UV_BYTES(shape.uv2)[0] = 0xDF;
            UV_BYTES(shape.uv2)[1] = 0x80;
            UV_BYTES(shape.uv3)[0] = 0xC0;
            UV_BYTES(shape.uv3)[1] = 0x80;
            shape.tpage = getTPage(0, 0, 0x1C0, this->vramY);
            shape.clut = getClut(0x1C0, this->vramY + 0xF6);
        }
        PRIM_BUFFER_FREE = buildPolyFT4(shapePtr, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        c3 += 4;
        c2 += 4;
        c1 += 4;
        c0 += 4;
    }
}

/* Builds the intro's effect on the fighter: the base quad, and the second quad still flat at the base's far end. The
 * match depends on the chained corner assignments (their store order) and on reading position's three words before
 * storing any, as vecCopy does. */
ImperialdramonPaladinModeIntroEffect *ImperialdramonPaladinModeIntroEffect_init(
    ImperialdramonPaladinModeIntroEffect *this, Fighter *fighter, Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &IMPERIALDRAMON_PALADIN_MODE_INTRO_EFFECT_VTABLE.entries;
    this->vramY = Fighter_getVramY(fighter);
    this->fighter = fighter;
    this->quads[0][0].vx = this->quads[0][1].vx = this->quads[0][2].vx = this->quads[0][3].vx = 0;
    this->quads[0][0].vy = this->quads[0][1].vy = 0x40;
    this->quads[0][2].vy = this->quads[0][3].vy = 0xC0;
    this->quads[0][0].vz = this->quads[0][2].vz = 0;
    this->quads[0][1].vz = this->quads[0][3].vz = 0x100;
    this->quads[1][0].vx = this->quads[1][1].vx = this->quads[1][2].vx = this->quads[1][3].vx = 0;
    this->quads[1][0].vy = this->quads[1][1].vy = 0x60;
    this->quads[1][2].vy = this->quads[1][3].vy = 0xA0;
    this->quads[1][0].vz = this->quads[1][2].vz = 0x100;
    this->quads[1][1].vz = this->quads[1][3].vz = 0x100;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->length = 0x100;
    this->state = 0;
    this->frames = 0;
    return this;
}

/* The intro effect's destructor. */
void ImperialdramonPaladinModeIntroEffect_destroy(Entity *this, s32 flags) {
    this->vtable = &IMPERIALDRAMON_PALADIN_MODE_INTRO_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Stretches the second quad by 0x20 a frame up to 0x200; from frame 88 shrinks it by 0x20 a frame and deletes the
 * effect once it is back at the base. The match depends on the switch: its case label starts a new CSE block, so the
 * state is loaded again for the increment. */
void ImperialdramonPaladinModeIntroEffect_tick(ImperialdramonPaladinModeIntroEffect *this) {
    switch (this->state) {
    case 0:
        this->length += 0x20;
        if (this->length >= 0x200) {
            this->length = 0x200;
            this->state++;
        }
        break;
    }
    this->quads[1][1].vz = this->quads[1][3].vz = this->length;
    if (this->frames >= 88) {
        this->length -= 0x20;
        if (this->length <= 0x100) {
            entityDelete(&this->entity);
        }
    } else {
        this->frames++;
    }
}

/* Draws the intro's effect: the fighter's model's node 1's two quads, the base at (0x40, 0x7F) and the stretch at
 * (0xC0, 0xDF), semi-transparent. */
void ImperialdramonPaladinModeIntroEffect_draw(ImperialdramonPaladinModeIntroEffect *this, Camera *camera) {
    MeshPart *part;
    MATRIX *world;
    MATRIX m;
    PolyFT4Shape shape;
    SVECTOR *c0;
    SVECTOR *c1;
    SVECTOR *c2;
    SVECTOR *c3;
    PolyFT4Shape *shapePtr;
    s32 i;

    part = this->fighter->model->parts[1];
    world = sceneObjectGetWorld(&part->mesh.object);
    m = *world;
    setModelMatrix(&m);

    shapePtr = &shape;
    shape.flags = 0;
    c3 = &this->quads[0][3];
    c2 = &this->quads[0][2];
    c1 = &this->quads[0][1];
    c0 = &this->quads[0][0];
    for (i = 0; i < 2; i++) {
        shape.corners[0] = c0;
        shape.corners[1] = c1;
        shape.corners[2] = c2;
        shape.corners[3] = c3;
        shape.color = 0x808080;
        if (i == 0) {
            UV_BYTES(shape.uv0)[0] = 0x40;
            UV_BYTES(shape.uv0)[1] = 0xFF;
            UV_BYTES(shape.uv1)[0] = 0x40;
            UV_BYTES(shape.uv1)[1] = 0xC0;
            UV_BYTES(shape.uv2)[0] = 0x7F;
            UV_BYTES(shape.uv2)[1] = 0xFF;
            UV_BYTES(shape.uv3)[0] = 0x7F;
            UV_BYTES(shape.uv3)[1] = 0xC0;
            shape.tpage = getTPage(0, 0, 0x1C0, this->vramY);
            shape.clut = getClut(0x1C0, this->vramY + 0xF5);
        } else {
            UV_BYTES(shape.uv0)[0] = 0xC0;
            UV_BYTES(shape.uv0)[1] = 0xFF;
            UV_BYTES(shape.uv1)[0] = 0xC0;
            UV_BYTES(shape.uv1)[1] = 0x80;
            UV_BYTES(shape.uv2)[0] = 0xDF;
            UV_BYTES(shape.uv2)[1] = 0xFF;
            UV_BYTES(shape.uv3)[0] = 0xDF;
            UV_BYTES(shape.uv3)[1] = 0x80;
            shape.tpage = getTPage(0, 0, 0x1C0, this->vramY);
            shape.clut = getClut(0x1C0, this->vramY + 0xF6);
        }
        PRIM_BUFFER_FREE = buildPolyFT4(shapePtr, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        c3 += 4;
        c2 += 4;
        c1 += 4;
        c0 += 4;
    }
}

const EntityVtableData IMPERIALDRAMON_PALADIN_MODE_INTRO_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImperialdramonPaladinModeIntroEffect_tick),
        VTABLE_ENTRY(0, ImperialdramonPaladinModeIntroEffect_draw),
        VTABLE_ENTRY(0, ImperialdramonPaladinModeIntroEffect_destroy),
    },
    VTABLE_END,
};

const VtableEntry IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, ImperialdramonPaladinModeSpecial3Hitbox_hit),
    VTABLE_ENTRY(-0x18, ImperialdramonPaladinModeSpecial3Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData IMPERIALDRAMON_PALADIN_MODE_SPECIAL3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ImperialdramonPaladinModeSpecial3Hitbox_tick),
        VTABLE_ENTRY(0, ImperialdramonPaladinModeSpecial3Hitbox_draw),
        VTABLE_ENTRY(0, ImperialdramonPaladinModeSpecial3Hitbox_destroy),
    },
    VTABLE_END,
};
/* the methods of other classes these virtual tables keep */
void Imperialdramon_airSpecial1(Fighter *this, s32 frame);
void Imperialdramon_airUpAttack(Fighter *this, s32 frame);
void Imperialdramon_attack1(Fighter *this, s32 frame);
void Imperialdramon_attack2(Fighter *this, s32 frame);
void Imperialdramon_attack3(Fighter *this, s32 frame);
void Imperialdramon_dashAttack(Fighter *this, s32 frame);
void Imperialdramon_endMove(Imperialdramon *this);
void Imperialdramon_special1(Fighter *this, s32 frame);
void Imperialdramon_special2(Fighter *this, s32 frame);
void Imperialdramon_throw(Fighter *this, s32 frame);
void Imperialdramon_upAttack(Fighter *this, s32 frame);

const FighterVtableData IMPERIALDRAMON_PALADIN_MODE_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, ImperialdramonPaladinMode_destroy),
        },
        VTABLE_ENTRY(0, Imperialdramon_endMove),
        VTABLE_ENTRY(0, Fighter_hitOpponent),
        VTABLE_ENTRY(0, Fighter_handleInput),
        VTABLE_ENTRY(0, ImperialdramonPaladinMode_intro),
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
        VTABLE_ENTRY(0, Imperialdramon_attack1),
        VTABLE_ENTRY(0, Imperialdramon_attack2),
        VTABLE_ENTRY(0, Imperialdramon_attack3),
        VTABLE_ENTRY(0, Imperialdramon_upAttack),
        VTABLE_ENTRY(0, Imperialdramon_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Imperialdramon_throw),
        VTABLE_ENTRY(0, Imperialdramon_special1),
        VTABLE_ENTRY(0, Imperialdramon_special2),
        VTABLE_ENTRY(0, ImperialdramonPaladinMode_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Imperialdramon_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Imperialdramon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
