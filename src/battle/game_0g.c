/* The battle's sprite effects: particles and their emitters, hit sparks, sparkles, the evolution's cut-in and
 * flash, and the fighters' motion trails (virtual tables PARTICLE_IMPLOSION_VTABLE to PARTICLE_VTABLE). */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/game/character.h"
#include "engine/gfx/sprite.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/gfx/prim/alloc_line_g2.h"
#include "engine/gfx/prim/alloc_poly_f3.h"
#include "engine/gfx/prim/alloc_poly_f4.h"
#include "engine/gfx/camera.h"
#include "engine/math/sin_cos.h"
#include "gte.h"

extern const EntityVtableData D_8006D54C;
extern const EntityVtableData PARTICLE_IMPLOSION_VTABLE;
extern const EntityVtableData PARTICLE_BURST_VTABLE;
extern const EntityVtableData PARTICLE_CLOUD_VTABLE;
extern const EntityVtableData D_8006D45C;
extern const EntityVtableData D_8006D484;
extern const EntityVtableData SPARKLE_VTABLE;

/* The cut-in of an evolving side (CutIn_init, virtual table CUTIN_VTABLE): the side's image, already in VRAM,
 * slides in with speed lines for 60 frames, then fades. */
typedef struct CutIn {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 side;
    /* 0x1C */ s32 slide; /* eases to 0xAD */
    /* 0x20 */ s32 alpha; /* 0xFF, then 0x20 less a frame */
    /* 0x24 */ s32 frame; /* 60 frames of speed lines */
    /* 0x28 */ Sprite sprite;
} CutIn;

/* A speed line of the cut-in (SpeedLine_init, virtual table SPEED_LINE_VTABLE): a horizontal line whose front
 * moves at speed and its back at half of it. */
typedef struct SpeedLine {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 frontX; /* backX + speed at first */
    /* 0x1C */ s32 backX;
    /* 0x20 */ s32 y;
    /* 0x24 */ s32 speed;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
} SpeedLine;

void spriteAnimFillShape(SpriteAnim *sprite, PolyFT4Shape *shape, const SVECTOR *corners);

void Trail_record(Trail *this);
void Trail_fadeColors(Trail *this);

Entity *func_800C38D8(Entity *this, Vec3 *arg1, Vec3 *arg2, s32 arg3, s32 arg4);

/* Creates a particle entity of a kind (0 to 11) at pos moving by vel, with size and color: 0 to 6 and 8 are
 * Particle_initById's sprites on that frame (0 to 5 grey, 8 still) with the inlined constructors of
 * SPIN_PARTICLE_VTABLE, D_8006D54C, D_8006D524 and GUARD_FLASH_VTABLE, 7 HitSpark_init's, 9 to 11 Sparkle_init's.
 * NULL for any other kind. pos and vel are VECTORs as Particle_initById takes them; the constructors that take a
 * Vec3 get them cast.
 * The match depends on a child per case (a new-expression each): the inlined-constructor cases keep it in s1 and the
 * others in s0, so they are not one variable. */
Entity *createParticle(s32 kind, VECTOR *pos, VECTOR *vel, s32 size, u32 color) {
    switch (kind) {
    case 0: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            SpinParticle_initGreyInline(entityOperatorNewAt(0x58, child), pos, vel, size, 0);
        }
        return child;
    }
    case 1: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            SpinParticle_initGreyInline(entityOperatorNewAt(0x58, child), pos, vel, size, 1);
        }
        return child;
    }
    case 2: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            SpinParticle_initGreyInline(entityOperatorNewAt(0x58, child), pos, vel, size, 2);
        }
        return child;
    }
    case 3: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            func_8006D54C_init(entityOperatorNewAt(0x58, child), pos, vel, size, 0);
        }
        return child;
    }
    case 4: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            func_8006D54C_init(entityOperatorNewAt(0x58, child), pos, vel, size, 1);
        }
        return child;
    }
    case 5: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            func_8006D54C_init(entityOperatorNewAt(0x58, child), pos, vel, size, 2);
        }
        return child;
    }
    case 6: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            func_8006D524_init(entityOperatorNewAt(0x58, child), pos, vel, size, color);
        }
        return child;
    }
    case 7: {
        Entity *child = allocEntityMemory(0x48);

        if (child != NULL) {
            HitSpark_init(entityOperatorNewAt(0x48, child), (Vec3 *)pos, vel, size, color);
        }
        return child;
    }
    case 8: {
        Entity *child = allocEntityMemory(0x58);

        if (child != NULL) {
            GuardFlash_initInline(entityOperatorNewAt(0x58, child), pos, size, color);
        }
        return child;
    }
    case 9: {
        Entity *child = allocEntityMemory(0x5C);

        if (child != NULL) {
            Sparkle_init(entityOperatorNewAt(0x5C, child), (Vec3 *)pos, (Vec3 *)vel, size, color, 9);
        }
        return child;
    }
    case 10: {
        Entity *child = allocEntityMemory(0x5C);

        if (child != NULL) {
            func_800C38D8(entityOperatorNewAt(0x5C, child), (Vec3 *)pos, (Vec3 *)vel, size, color);
        }
        return child;
    }
    case 11: {
        Entity *child = allocEntityMemory(0x5C);

        if (child != NULL) {
            func_800C391C(entityOperatorNewAt(0x5C, child), (Vec3 *)pos, (Vec3 *)vel, size, color);
        }
        return child;
    }
    }
    return NULL;
}

void spriteAnimRewind(SpriteAnim *this);

/* Constructs a sprite animation on its row of PARTICLE_ANIMS: keeps the 0x100 bit of flags as 0x10, then starts
 * at the first cell (spriteAnimRewind). */
SpriteAnim *spriteAnimInit(SpriteAnim *this, const SpriteAnimRow *anim, s32 flags) {
    this->anim = anim;
    this->flags = (flags & 0x100) >> 4;
    spriteAnimRewind(this);
    return this;
}

/* Goes back to the first cell: the anim's x and y, one cell wide and high. */
void spriteAnimRewind(SpriteAnim *this) {
    const SpriteAnimRow *anim = this->anim;

    this->left = anim->x;
    this->top = anim->y;
    this->right = anim->x + anim->cellWidth - 1;
    this->bottom = anim->y + anim->cellHeight - 1;
}

/* Moves to the next cell: one cell right along the strip, or back to the strip's x one cell lower at its end. The
 * match depends on the end of the strip tested first (the other order inverts the branch). */
void spriteAnimStep(SpriteAnim *this) {
    s16 left = this->left;
    s16 right = this->right;
    const SpriteAnimRow *anim = this->anim;
    s16 top = this->top;
    s16 bottom = this->bottom;
    s16 width = anim->cellWidth;
    s16 height = anim->cellHeight;

    right += width;
    if (right >= (s16)(anim->x + anim->stripWidth)) {
        left = anim->x;
        right = left + width - 1;
        top += height;
        bottom = top + height - 1;
    } else {
        left += width;
    }
    this->left = left;
    this->right = right;
    this->top = top;
    this->bottom = bottom;
}

/* Builds the sprite's shape for buildPolyFT4: a model matrix turned by its angle, scaled by its size and moved to
 * its position, then the square of SQUARE_CORNERS. The match depends on the matrix and the position taken by
 * pointer (the calls get model; the translation is stored into m itself). */
void spriteAnimBuildShape(SpriteAnim *this, PolyFT4Shape *shape) {
    MATRIX m;
    MATRIX *model = &m;
    VECTOR *position = &this->position;

    m.t[0] = position->vx;
    m.t[1] = position->vy;
    m.t[2] = position->vz;
    matrixSetRotationZ(model, this->angle);
    matrixScale(model, this->size, this->size, this->size);
    setModelMatrix(model);
    spriteAnimFillShape(this, shape, SQUARE_CORNERS);
}

/* Makes shape a PolyFT4Shape of the sprite: the four corners, its color, the uvs from its corners (their low
 * bytes) and the clut and tpage words of the anim (halfwords 8 and 9) with the flags of the sprite. The match
 * depends on the anim local (this->anim twice reloads it after the clut store) and on reading the corners
 * top, left, right, bottom first. */
void spriteAnimFillShape(SpriteAnim *this, PolyFT4Shape *shape, const SVECTOR *corners) {
    s32 top, left, right, bottom;
    const SpriteAnimRow *anim;

    shape->corners[0] = &corners[0];
    shape->corners[1] = &corners[1];
    shape->corners[2] = &corners[2];
    shape->corners[3] = &corners[3];
    shape->color = this->color;
    top = (u8)this->top;
    left = (u8)this->left;
    right = (u8)this->right;
    bottom = (u8)this->bottom;
    shape->uv0 = left | (top << 8);
    shape->uv1 = left | (bottom << 8);
    shape->uv2 = right | (top << 8);
    shape->uv3 = right | (bottom << 8);
    anim = this->anim;
    shape->clut = anim->clut + (this->flags << 10);
    shape->tpage = anim->tpage | this->flags;
}

/* Constructs a particle on an anim row, at pos moving by vel (Particle_setMotion), with size and color. */
Particle *Particle_init(Particle *this, const SpriteAnimRow *anim, VECTOR *pos, const VECTOR *vel, s32 size, u32 color,
                        s32 flags) {
    entityInit(&this->entity, 0);
    spriteAnimInit(&this->sprite, anim, flags);
    this->entity.vtable = &PARTICLE_VTABLE.entries;
    Particle_setMotion(this, pos, vel, size, color);
    return this;
}

/* the particles' anims */
extern const SpriteAnimRow PARTICLE_ANIMS[];

/* Constructs a particle like Particle_init, on row anim of PARTICLE_ANIMS. The match depends on the table taken
 * into a local first (its address is loaded before the index is scaled). */
Particle *Particle_initById(Particle *this, s32 anim, VECTOR *pos, const VECTOR *vel, s32 size, u32 color, s32 flags) {
    const SpriteAnimRow *anims;

    entityInit(&this->entity, 0);
    anims = PARTICLE_ANIMS;
    spriteAnimInit(&this->sprite, &anims[anim], flags);
    this->entity.vtable = &PARTICLE_VTABLE.entries;
    Particle_setMotion(this, pos, vel, size, color);
    return this;
}

/* Sets the sprite's motion: at pos with velocity vel, size and color, counters at 0. */
void Particle_setMotion(Particle *this, VECTOR *pos, const VECTOR *vel, s32 size, u32 color) {
    s32 x, y, z;
    s32 dx, dy, dz;

    this->cell = 0;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->sprite.position.vx = x;
    this->sprite.position.vy = y;
    this->sprite.position.vz = z;
    dx = vel->vx;
    dy = vel->vy;
    dz = vel->vz;
    this->sprite.size = size;
    this->sprite.angle = 0;
    this->age = 0;
    this->sprite.color = color;
    this->velocity.vx = dx;
    this->velocity.vy = dy;
    this->velocity.vz = dz;
}

void spriteAnimStep(SpriteAnim *this);

/* Steps the sprite to its next cell (spriteAnimStep) and returns the cells stepped, one more. */
s32 Particle_stepAnim(Particle *this) {
    spriteAnimStep(&this->sprite);
    return ++this->cell;
}

/* Has spriteAnimFillShape make shape of the sprite with these corners, then sets bit 3 of its flags. */
void Particle_buildShape(Particle *this, PolyFT4Shape *shape, SVECTOR *corners) {
    spriteAnimFillShape(&this->sprite, shape, corners);
    shape->flags |= 8;
}

/* The particle's frame: moves by its velocity, loses a sixteenth of it to drag, and after the first frame steps
 * its cell when age & stepMask is 0, deleting itself once it has stepped all the cells. The match depends on the
 * position sum reading everything before writing (as vecAddInPlace) and the velocity's added field by field. */
void Particle_tick(Particle *this, s32 arg) {
    Vec3 drag;
    s32 x, y, z;
    const SpriteAnimRow *anim;

    x = this->sprite.position.vx;
    y = this->sprite.position.vy;
    z = this->sprite.position.vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    this->sprite.position.vx = x;
    this->sprite.position.vy = y;
    this->sprite.position.vz = z;
    drag.vx = -this->velocity.vx >> 4;
    drag.vy = -this->velocity.vy >> 4;
    drag.vz = -this->velocity.vz >> 4;
    this->velocity.vx += drag.vx;
    this->velocity.vy += drag.vy;
    this->velocity.vz += drag.vz;
    if (++this->age != 1) {
        anim = this->sprite.anim;
        if (!(this->age & anim->stepMask) && Particle_stepAnim(this) >= anim->cellCount) {
            entityDelete(&this->entity);
        }
    }
}

void spriteAnimBuildShape(SpriteAnim *sprite, PolyFT4Shape *shape);

/* The draw method of the sprite entities (PARTICLE_VTABLE and the classes derived from it): spriteAnimBuildShape makes
 * the shape of the sprite, bit 3 set, and buildPolyFT4 puts it in the camera's ordering table. The match depends on the
 * shape's address kept in a pointer (it stays in a saved register across spriteAnimBuildShape). */
void Particle_draw(Particle *this, Camera *camera) {
    PolyFT4Shape buffer;
    PolyFT4Shape *shape = &buffer;

    shape->flags = 0;
    spriteAnimBuildShape(&this->sprite, shape);
    shape->flags |= 8;
    PRIM_BUFFER_FREE = buildPolyFT4(shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* The first method of D_8006D54C and SPIN_PARTICLE_VTABLE: turns the sprite by twice the low half of the velocity's x,
 * grows it by 8, then the base's (Particle_tick) with arg. The game reads that x with lhu: only its low half counts. */
void SpinParticle_tick(Particle *this, s32 arg) {
    this->sprite.angle += (u16)this->velocity.vx * 2;
    this->sprite.size += 8;
    Particle_tick(this, arg);
}

/* Constructs an HitSpark at position, turned the way of dir (its y and x, ratan2), with color. The match depends
 * on the frame table taken into a local first, as in Particle_initById. */
HitSpark *HitSpark_init(HitSpark *this, Vec3 *position, VECTOR *dir, s32 unk3, u32 color) {
    const SpriteAnimRow *frames;
    s32 x, y, z;

    entityInit(&this->entity, 0);
    frames = PARTICLE_ANIMS;
    spriteAnimInit(&this->sprite, &frames[7], 0);
    this->entity.vtable = &HIT_SPARK_VTABLE.entries;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->sprite.position.vx = x;
    this->sprite.position.vy = y;
    this->sprite.position.vz = z;
    this->sprite.angle = ratan2(dir->vy, dir->vx);
    this->targetSize = unk3;
    this->sprite.color = color;
    this->sprite.size = 0;
    this->age = 0;
    return this;
}

/* On its first frame bursts 4 kind 9 particles from the spark (spread 0x60, an eighth of its target size each);
 * every frame its size moves halfway to the target, and the spark is deleted at age 5. */
void HitSpark_tick(HitSpark *this) {
    Entity *burst;

    if (this->age == 0) {
        burst = allocEntityMemory(0x3C);
        if (burst != NULL) {
            ParticleBurst_init(entityOperatorNewAt(0x3C, burst), 9, (Vec3 *)&this->sprite.position, 0x60,
                               this->targetSize >> 3, 4, 0xA0FF);
        }
        entityAddSibling(&this->entity, burst);
    }
    this->sprite.size += (this->targetSize - this->sprite.size) >> 1;
    this->age++;
    if (this->age >= 5) {
        entityDelete(&this->entity);
    }
}

const SVECTOR HIT_SPARK_CORNERS[4] = {
    { -0x800, -0x1000, 0, 0 },
    { 0x1000, -0x1000, 0, 0 },
    { -0x800, 0x1000, 0, 0 },
    { 0x1000, 0x1000, 0, 0 },
};

/* The spark's corners: x from -0x800 to 0x1000, y from -0x1000 to 0x1000 (HitSpark_draw). */
extern const SVECTOR HIT_SPARK_CORNERS[4];

/* The draw method of HitSpark: a model matrix at the spark's position, turned by its angle and scaled by its size,
 * then the spark's quad twice: in its color (flags 9, one OT slot further while no evolution scene plays,
 * Fight_isEvolutionPlaying), and again with clut 0x7F20 and tpage 0x58 (flags 0xA). */
void HitSpark_draw(HitSpark *this, Camera *camera) {
    u_long *ot = camera->ot.slots;
    s32 shift = camera->zShift;
    u8 *prim = PRIM_BUFFER_FREE;
    /* The match depends on further being declared before sprite (their saved registers). */
    s32 further = Fight_isEvolutionPlaying(CURRENT_FIGHT) == 0;
    SpriteAnim *sprite = &this->sprite;
    MatrixWords m;
    PolyFT4Shape shape;
    MATRIX *matrix;
    VECTOR *pos;
    s32 x, y, z;

    pos = &this->sprite.position;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    matrix = &m.m;
    matrixSetRotationZ(matrix, this->sprite.angle);
    matrixScale(matrix, this->sprite.size, this->sprite.size, this->sprite.size);
    setModelMatrix(matrix);
    shape.flags = 0;
    spriteAnimFillShape(sprite, &shape, HIT_SPARK_CORNERS);
    shape.flags = (shape.flags & ~3) | 9;
    prim = buildPolyFT4(&shape, prim, ot, shift + further);
    shape.clut = 0x7F20;
    shape.tpage = 0x58;
    shape.flags = (shape.flags & ~3) | 0xA;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, prim, ot, shift);
}

/* The guard flash's draw: like Particle_draw, without bit 3, one OT slot further while Fight_isEvolutionPlaying of
 * CURRENT_FIGHT gives 0. */
void GuardFlash_draw(Particle *this, Camera *camera) {
    PolyFT4Shape buffer;
    PolyFT4Shape *shape;
    s32 further = Fight_isEvolutionPlaying(CURRENT_FIGHT) == 0;

    shape = &buffer;
    shape->flags = 0;
    spriteAnimBuildShape(&this->sprite, shape);
    PRIM_BUFFER_FREE = buildPolyFT4(shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + further);
}

/* A sparkle (Sparkle_init, virtual tables D_8006D45C, D_8006D484, SPARKLE_VTABLE): a 16-pixel glint that floats
 * up and grows, its color kept as hue, saturation and value, the value fading over its life of 16 frames. */
typedef struct Sparkle {
    /* 0x00 */ Entity entity;
    /* 0x18 */ SpriteAnim sprite;
    /* 0x40 */ Vec3 velocity;
    /* 0x4C */ u8 velocityPad[0x50 - 0x4C];
    /* 0x50 */ HsvColor hsv;
    /* 0x54 */ s32 startValue; /* the value is startValue * life >> 4 */
    /* 0x58 */ s32 life;       /* 16 frames, counted down */
} Sparkle; /* size 0x5C */

/* Constructs a sparkle of anim (9 to 11 of PARTICLE_ANIMS), virtual table SPARKLE_VTABLE, at pos moving by vel
 * with size, color (converted to HSV, startValue copied from hsv.value) and a 16-frame life.
 * The match depends on PARTICLE_ANIMS taken into a local first and fields copied via locals. */
Entity *Sparkle_init(Entity *entity, Vec3 *pos, Vec3 *vel, s32 size, u32 color, s32 anim) {
    Sparkle *this = (Sparkle *)entity;
    const SpriteAnimRow *anims;
    s32 x, y, z;
    s32 dx, dy, dz;

    entityInit(&this->entity, 0);
    anims = PARTICLE_ANIMS;
    spriteAnimInit(&this->sprite, &anims[anim], 0);
    this->entity.vtable = &SPARKLE_VTABLE.entries;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->sprite.position.vx = x;
    this->sprite.position.vy = y;
    this->sprite.position.vz = z;
    dx = vel->vx;
    dy = vel->vy;
    dz = vel->vz;
    this->velocity.vx = dx;
    this->velocity.vy = dy;
    this->velocity.vz = dz;
    this->sprite.size = size;
    this->life = 16;
    convertRgbToHsv(&this->hsv, color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF);
    this->startValue = this->hsv.value;
    return entity;
}

/* The tick of Sparkle_init's classes: the sprite grows, drifts by its velocity, slows down by 1/8 each frame and
 * rises at random, its brightness fades with its life and it is deleted when the 16 frames are over.
 * The match depends on the position sum read whole (as in vecAddInPlace) and the drag added field by field, the
 * same mixed shape as Particle_tick. */
void Sparkle_tick(Sparkle *this) {
    Vec3 drag;
    s32 x, y, z;

    this->sprite.size += 2;
    x = this->sprite.position.vx;
    y = this->sprite.position.vy;
    z = this->sprite.position.vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    this->sprite.position.vx = x;
    this->sprite.position.vy = y;
    this->sprite.position.vz = z;
    drag.vx = -this->velocity.vx >> 3;
    drag.vy = -this->velocity.vy >> 3;
    drag.vz = -this->velocity.vz >> 3;
    this->velocity.vx += drag.vx;
    this->velocity.vy += drag.vy;
    this->velocity.vz += drag.vz;
    this->velocity.vy -= mersenneTwisterGenerate(&RANDOM) & 1;
    this->hsv.value = this->startValue * this->life >> 4;
    this->life--;
    if (this->life <= 0) {
        entityDelete(&this->entity);
    }
}

/* The draw method of Sparkle_init's classes: the sprite's color from its hsv, then like Particle_draw with bits 0
 * and 3 set and bit 1 cleared. */
void Sparkle_draw(Sparkle *this, Camera *camera) {
    PolyFT4Shape buffer;
    PolyFT4Shape *shape = &buffer;

    shape->flags = 0;
    convertHsvToRgb((CVECTOR *)&this->sprite.color, this->hsv.hue, this->hsv.saturation, this->hsv.value);
    spriteAnimBuildShape(&this->sprite, shape);
    shape->flags = (shape->flags & ~3) | 9;
    PRIM_BUFFER_FREE = buildPolyFT4(shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
}

/* Constructs an entity of D_8006D484: Sparkle_init with entry 10 of PARTICLE_ANIMS. */
Entity *func_800C38D8(Entity *this, Vec3 *arg1, Vec3 *arg2, s32 arg3, s32 arg4) {
    Sparkle_init(this, arg1, arg2, arg3, arg4, 10);
    this->vtable = &D_8006D484.entries;
    return this;
}

/* Constructs an entity of D_8006D45C: Sparkle_init with entry 11 of PARTICLE_ANIMS. */
Entity *func_800C391C(Entity *this, Vec3 *arg1, Vec3 *arg2, s32 arg3, s32 arg4) {
    Sparkle_init(this, arg1, arg2, arg3, arg4, 11);
    this->vtable = &D_8006D45C.entries;
    return this;
}

extern const EntityVtableData DIZZY_RING_VTABLE;

/* The ring over a dizzy fighter's head (DizzyRing_init, virtual table DIZZY_RING_VTABLE, 0xE4 bytes), by the fighter's
 * handle: 12 points on a tilted circle of radius 0xC0 turning above its head, each drawn as the sprite of row 10 of
 * PARTICLE_ANIMS (DizzyRing_draw); deleted once the fighter's body state is no longer FIGHTER_STATE_DIZZY
 * (DizzyRing_tick). */
typedef struct DizzyRing {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u32 fighterHandle; /* the fighter's (entityGetHandle) */
    /* 0x1C */ VECTOR points[12]; /* the ring's, in world space */
    /* 0xDC */ s32 unkDC; /* whether its body clip (Fighter_getClip) was already FIGHTER_CLIP_DIZZY; nothing reads it */
    /* 0xE0 */ s32 angle; /* the ring's turn: the fighter's facing * 0x40 a tick */
} DizzyRing; /* size 0xE4 */

/* Constructs the dizzy ring over fighter (Fighter_dizzy), keeping its handle. */
DizzyRing *DizzyRing_init(DizzyRing *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &DIZZY_RING_VTABLE.entries;
    this->fighterHandle = entityGetHandle(&fighter->entity);
    this->angle = 0;
    this->unkDC = Fighter_getClip(fighter) == FIGHTER_CLIP_DIZZY;
    return this;
}

void DizzyRing_tick(DizzyRing *this) {
    DizzyRing *self = this;
    Fighter *fighter = (Fighter *)getEntityByHandle(self->fighterHandle);
    VECTOR position;
    MATRIX m;
    const FighterParams *params;
    VECTOR *point;
    MATRIX *matrix;
    s32 radius;
    s32 angle;
    s32 i;
    s32 x, y, z;

    if (fighter == NULL || Fighter_getBodyStateId(fighter) != FIGHTER_STATE_DIZZY) {
        entityDelete(&self->entity);
        return;
    }
    Fighter_getPosition(fighter, &position);
    params = Fighter_getParams(fighter);
    position.vy -= 0x80 + params->height * 2;
    radius = 0xC0;
    matrix = &m;
    angle = 0;
    point = self->points;
    for (i = 11; i >= 0; i--) {
        point->vx = radius;
        point->vy = 0;
        point->vz = 0;
        matrixInitRotationX(matrix, 0x80);
        matrixRotateY(matrix, self->angle + angle);
        matrixTransformVec(matrix, point, point);
        angle += 0x155;
        x = point->vx;
        y = point->vy;
        z = point->vz;
        x += position.vx;
        y += position.vy;
        z += position.vz;
        point->vx = x;
        point->vy = y;
        point->vz = z;
        point++;
    }
    self->angle += Fighter_getFacing(fighter) << 6;
}

/* the dizzy ring's four corners, read by DizzyRing_draw */
const SVECTOR DIZZY_RING_CORNERS[4] = {
    { -0x30, -0x30, 0, 0 },
    { 0x30, -0x30, 0, 0 },
    { -0x30, 0x30, 0, 0 },
    { 0x30, 0x30, 0, 0 },
};

/* Sets a matrix's translation t to v. */
static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

void DizzyRing_draw(DizzyRing *this, Camera *camera) {
    PolyFT4Shape shape;
    MatrixWords m;
    MATRIX *mat;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    u8 u;
    const SpriteAnimRow *anim;
    s32 i;

    ot = camera->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    anim = PARTICLE_ANIMS;
    shape.flags = 0;
    shape.corners[0] = &DIZZY_RING_CORNERS[0];
    shape.corners[1] = &DIZZY_RING_CORNERS[1];
    shape.corners[2] = &DIZZY_RING_CORNERS[2];
    shape.corners[3] = &DIZZY_RING_CORNERS[3];
    shape.color = 0x808080;
    u = anim[10].x;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = anim[10].y;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = anim[10].y + 0xF;
    shape.clut = anim[10].clut;
    shape.tpage = anim[10].tpage;
    for (i = 0; i < 12; i++) {
        s32 phase;

        mat = &m.m;
        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        setTranslation(m.m.t, (Vec3 *)&this->points[i]);
        mat = &m.m;
        matrixSetRotationZ(mat, -this->angle);
        phase = i & 3;
        if (phase != 0) {
            s32 scale = ONE - phase * 0x300;

            matrixScale(mat, scale, scale, scale);
            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u + 16;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 31;
        } else {
            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 15;
        }
        setModelMatrix(mat);
        packet = buildPolyFT4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

extern const EntityVtableData FLARE_VTABLE;

/* Constructs a flare at pos with size and color: a random axis, angle and spin, a random width from size / 32 + 1
 * to twice that and a random life of 16 to 47 frames. */
Flare *Flare_init(Flare *this, Vec3 *pos, s32 size, s32 color) {
    s32 span;
    s32 dx, dy, dz;
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &FLARE_VTABLE.entries;
    span = (size >> 5) + 1;
    dx = (s32)mersenneTwisterGenerate(&RANDOM) >> 1;
    dy = mersenneTwisterGenerate(&RANDOM);
    dz = mersenneTwisterGenerate(&RANDOM);
    this->axis.vx = dx;
    this->axis.vy = dy;
    this->axis.vz = dz;
    vecNormalize(&this->axis, &this->axis);
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->size = size;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->angle = mersenneTwisterGenerate(&RANDOM) & 0xFFF;
    this->spin = (s32)mersenneTwisterGenerate(&RANDOM) % 48;
    this->width = mersenneTwisterGenerate(&RANDOM) % span + span;
    this->color = color;
    this->age = 0;
    this->life = (mersenneTwisterGenerate(&RANDOM) & 0x1F) + 0x10;
    return this;
}

/* The flare's tick: turns it by its spin, and deletes it once it has lived longer than its life. */
void Flare_tick(Flare *this) {
    this->angle += this->spin;
    if (++this->age > this->life) {
        entityDelete(&this->entity);
    }
}

/* Sets w to the identity with the translation v. The diagonal's later words copied from words[0] keep their stores
 * relative to sp, as in the original (as wargreymon.c's setIdentityAt). */
static inline void setIdentityAt(MatrixWords *w, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    w->words[0] = 0x1000;
    w->words[1] = 0;
    w->words[2] = w->words[0];
    w->words[3] = 0;
    w->words[4] = w->words[0];
    w->m.t[0] = x;
    w->m.t[1] = y;
    w->m.t[2] = z;
}

/* The flare's draw: two crossing quads sized by the sine of its age over its life, colored its color and half its
 * color plus 0x7F, spun about its random axis by its angle three times (0x555 apart). */
void Flare_draw(Flare *this, Camera *camera) {
    SVECTOR corners[5];
    CVECTOR color;
    CVECTOR color0;
    CVECTOR color1;
    PolyG4Shape shapes[2];
    VECTOR axis;
    MatrixWords m;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 s;
    s32 size;
    s32 width;
    s32 angle;
    s32 i;
    s32 j;
    PolyG4Shape *shape;
    s16 vx;
    u32 color0Word;
    u32 color1Word;
    s32 div;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    div = (this->age << 11) / this->life;
    s = COS_SIN_TABLE[div & 0xFFF].sin;
    size = this->size * s;
    width = this->width * s;
    corners[0].vx = (u32)size >> 15;
    corners[0].vy = 0;
    corners[0].vz = 0;
    vx = size >> 12;
    corners[1].vx = vx;
    corners[1].vy = -(width >> 12);
    corners[1].vz = 0;
    corners[2].vx = vx;
    corners[2].vy = 0;
    corners[2].vz = 0;
    corners[3].vx = vx;
    corners[3].vy = width >> 12;
    corners[3].vz = 0;
    corners[4].vx = (size >> 12) + (size >> 14);
    corners[4].vy = 0;
    corners[4].vz = 0;
    color = *(CVECTOR *)&this->color;
    color0.r = (color.r * s) >> 12;
    color0.g = (color.g * s) >> 12;
    color0.b = (color.b * s) >> 12;
    color1.r = (((color.r + 0xFF) >> 1) * s) >> 12;
    color1.g = (((color.g + 0xFF) >> 1) * s) >> 12;
    color1.b = (((color.b + 0xFF) >> 1) * s) >> 12;
    color0Word = *(u32 *)&color0;
    color1Word = *(u32 *)&color1;
    for (shape = shapes, j = 1; j != -1; j--, shape++) {
        shape->flags = 0;
    }
    shapes[0].corners[0] = &corners[1];
    shapes[0].corners[1] = &corners[0];
    shapes[0].corners[2] = &corners[2];
    shapes[0].corners[3] = &corners[3];
    shapes[0].colors[0] = 0;
    shapes[0].colors[1] = color1Word;
    shapes[0].colors[2] = color0Word;
    shapes[0].colors[3] = 0;
    shapes[0].flags = (shapes[0].flags & ~3) | 9;
    shapes[1].corners[0] = &corners[1];
    shapes[1].corners[1] = &corners[4];
    shapes[1].corners[2] = &corners[2];
    shapes[1].corners[3] = &corners[3];
    shapes[1].colors[0] = 0;
    shapes[1].colors[1] = 0;
    shapes[1].colors[2] = color0Word;
    shapes[1].colors[3] = 0;
    shapes[1].flags = (shapes[1].flags & ~3) | 9;
    axis = this->axis;
    setIdentityAt(&m, (Vec3 *)&this->position);
    angle = this->angle;
    for (i = 0; i < 3; i++) {
        matrixSetRotationAxis(&m.m, &axis, angle);
        setModelMatrix(&m.m);
        packet = buildPolyG4(&shapes[0], packet, ot, zShift);
        packet = buildPolyG4(&shapes[1], packet, ot, zShift);
        angle += 0x555;
    }
    PRIM_BUFFER_FREE = packet;
}

/* where each side's cut-in keeps its palette and its image in VRAM */
const RECT CUTIN_CLUT_RECTS[] = { { 0x240, 0x178, 16, 2 }, { 0x260, 0x178, 16, 2 } };
const RECT CUTIN_IMAGE_RECTS[] = { { 0x240, 0x100, 24, 0x78 }, { 0x260, 0x100, 24, 0x78 } };

extern const EntityVtableData CUTIN_VTABLE;

/* Constructs an evolution cut-in for side (0 left, 1 right), virtual table CUTIN_VTABLE, setting up its TIM
 * rects, dithering and initial y (28 or 60 after setting 44).
 * The match depends on CUTIN_CLUT_RECTS taken into a local and y set via an if statement. */
CutIn *CutIn_init(CutIn *this, s32 side) {
    TIM_IMAGE tim;
    s32 y;
    const RECT *rects;

    entityInit(&this->entity, 0);
    this->entity.vtable = &CUTIN_VTABLE.entries;
    spriteInit(&this->sprite);
    this->alpha = 0xFF;
    this->side = side;
    this->slide = 0;
    this->frame = 0;
    tim.mode = 8;
    rects = CUTIN_CLUT_RECTS;
    tim.crect = (RECT *)&rects[side]; /* TIM_IMAGE takes its rects as non-const */
    tim.prect = (RECT *)&CUTIN_IMAGE_RECTS[side];
    spriteSetTim(&this->sprite, &tim, 0);
    this->sprite.y = 44;
    this->sprite.flags |= SPRITE_DITHER;
    y = 28;
    if (side != 0) {
        y = 60;
    }
    this->sprite.y = y;
    return this;
}

SpeedLine *SpeedLine_init(SpeedLine *this, s32 x, s32 y, s32 speed);

/* The cut-in's tick: the slide eases halfway to 0xAD; for the first 60 frames 4 speed lines a frame start from the
 * side's edge (x 0 or 0x17C, less the slide and half the row) on a random row below y 0x2C (16 further up or down by
 * side) at a random speed of 15 to 46 (negative for side 0); then it fades 0x20 a frame and deletes itself once clear.
 * The match depends on the generator's address taken before the frame test and on row reused as the line's y. */
void CutIn_tick(CutIn *this) {
    MersenneTwister *random = &RANDOM;
    s32 i;

    this->slide += (0xAD - this->slide) >> 1;
    if (this->frame < 60) {
        for (i = 0; i < 4; i++) {
            s32 side = this->side;
            s32 dir = side != 0 ? 1 : -1;
            s32 speed = dir * ((mersenneTwisterGenerate(random) & 0x1F) + 15);
            s32 row = mersenneTwisterGenerate(random) % 120;
            s32 x = side * 0x17C - dir * this->slide - (row >> 1);

            row += 0x2C;
            row += dir * 16;
            entityAddSibling(&this->entity, NEW_ENTITY(sizeof(SpeedLine), SpeedLine_init, x, row, speed));
        }
    } else {
        this->alpha -= 0x20;
        if (this->alpha <= 0) {
            entityDelete(&this->entity);
            return;
        }
    }
    this->frame++;
}

/* Draws the cut-in: the side's image twice, semi-transparent, from palette rows 0x178 and 0x179 (0x40 further in the
 * second time), then four speed streaks, a G4 and an F4 above and below the centre line y: the G4 pair fades towards
 * the side's other colour and the F4 pair is flat, all at 3/4 alpha. The streaks go from x0 (0xAC past the base) to
 * the base and from x1 (30 past) to x2 (60 past) for the upper band's top and lower band's bottom.
 * The match depends on the image's x computed into a local before the PRIM_BUFFER_FREE read (so the read is placed
 * with the image setup), on d as (dir * 15) << 2 (so the value gets a real variable's stack slot before y0's), and
 * on the local declarations' order (x0, x1, x2, d, y, y0, y2, sx). */
void CutIn_draw(CutIn *this, Camera *camera) {
    u_long *ot;
    u8 *packet;
    s32 alpha;
    s32 side;
    s32 dir;
    s32 base;
    s32 clutX;
    s32 red;
    s32 blue;
    u8 grey;
    s32 x0;
    s32 x1;
    s32 x2;
    s32 d;
    s32 y;
    s32 y0;
    s32 y2;
    s32 sx;
    DR_TPAGE *tp0;
    DR_TPAGE *tp1;
    POLY_G4 *g4a;
    POLY_G4 *g4b;
    POLY_F4 *f4a;
    POLY_F4 *f4b;

    alpha = this->alpha;
    ot = camera->ot.lastDrawn + 1;
    side = this->side;
    if (side != 0) {
        dir = 1;
        clutX = 0x260;
        red = alpha;
        blue = 0;
        base = 0x140 - this->slide;
    } else {
        dir = -1;
        clutX = 0x240;
        red = 0;
        base = this->slide;
        blue = alpha;
    }
    sx = base + dir * 0x9C - side * 0x60;
    grey = (alpha + 1) >> 1;
    packet = PRIM_BUFFER_FREE;
    this->sprite.x = sx;
    this->sprite.color = grey | (grey << 8) | (grey << 16);
    this->sprite.clut = getClut(clutX, 0x178);
    this->sprite.flags = (this->sprite.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    x0 = base + dir * 0xAC;
    d = (dir * 15) << 2;
    x2 = base + d;
    x1 = base + dir * 30;
    y = 0x68 + dir * 16;
    y0 = y + d;
    y2 = y - d;
    packet = spriteDraw(&this->sprite, packet, ot);
    this->sprite.clut = getClut(clutX, 0x179);
    this->sprite.flags = (this->sprite.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 2;
    packet = spriteDraw(&this->sprite, packet, ot);
    PRIM_BUFFER_FREE = packet;
    tp0 = allocDrTpage(0x29);
    tp1 = allocDrTpage(0x49);
    g4a = allocPolyG4();
    g4b = allocPolyG4();
    f4a = allocPolyF4();
    f4b = allocPolyF4();
    alpha -= alpha >> 2;
    g4a->r0 = red;
    g4a->g0 = 0;
    g4a->b0 = blue;
    g4a->r1 = red;
    g4a->g1 = 0;
    g4a->b1 = blue;
    g4a->r2 = red;
    g4a->g2 = alpha;
    g4a->b2 = blue;
    g4a->r3 = red;
    g4a->g3 = alpha;
    g4a->b3 = blue;
    g4a->x0 = x0;
    g4a->y0 = y0;
    g4a->x1 = base;
    g4a->y1 = y0;
    g4a->x2 = x0;
    g4a->y2 = y;
    g4a->x3 = x1;
    g4a->y3 = y;
    setSemiTrans(g4a, 1);
    g4b->r0 = red;
    g4b->g0 = alpha;
    g4b->b0 = blue;
    g4b->r1 = red;
    g4b->g1 = alpha;
    g4b->b1 = blue;
    g4b->r2 = red;
    g4b->g2 = 0;
    g4b->b2 = blue;
    g4b->r3 = red;
    g4b->g3 = 0;
    g4b->b3 = blue;
    g4b->x0 = x0;
    g4b->y0 = y;
    g4b->x1 = x1;
    g4b->y1 = y;
    g4b->x2 = x0;
    g4b->y2 = y2;
    g4b->x3 = x2;
    g4b->y3 = y2;
    setSemiTrans(g4b, 1);
    f4a->r0 = alpha;
    f4a->g0 = alpha;
    f4a->b0 = alpha;
    f4a->x0 = x0;
    f4a->y0 = y0;
    f4a->x1 = base;
    f4a->y1 = y0;
    f4a->x2 = x0;
    f4a->y2 = y;
    f4a->x3 = x1;
    f4a->y3 = y;
    setSemiTrans(f4a, 1);
    f4b->r0 = alpha;
    f4b->g0 = alpha;
    f4b->b0 = alpha;
    f4b->x0 = x0;
    f4b->y0 = y;
    f4b->x1 = x1;
    f4b->y1 = y;
    f4b->x2 = x0;
    f4b->y2 = y2;
    f4b->x3 = x2;
    f4b->y3 = y2;
    setSemiTrans(f4b, 1);
    ot += 2;
    AddPrim(ot, g4a);
    AddPrim(ot, g4b);
    AddPrim(ot, tp0);
    AddPrim(ot, f4a);
    AddPrim(ot, f4b);
    AddPrim(ot, tp1);
}

extern const EntityVtableData SPEED_LINE_VTABLE;

/* Constructs a speed line at (x, y) moving at speed, its front one step ahead of its back. */
SpeedLine *SpeedLine_init(SpeedLine *this, s32 x, s32 y, s32 speed) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &SPEED_LINE_VTABLE.entries;
    this->frontX = x + speed;
    this->backX = x;
    this->y = y;
    this->speed = speed;
    this->unk28 = 0;
    this->unk2C = 0;
    return this;
}

/* The speed line's tick: the front moves at speed and the back at half of it; deleted once the back leaves 0 to
 * 320. */
void SpeedLine_tick(SpeedLine *this) {
    s32 step = this->speed;

    this->frontX += step;
    this->backX += step >> 1;
    if ((u32)this->backX > 320) {
        entityDelete(&this->entity);
    }
}

/* The speed line's draw: a semi-transparent line from its front in grey 0xC0 to its back in black,
 * after a tpage 0x29, two slots after the camera's last drawn one. The match depends on y read once into a local
 * (a word load, where the x reads are narrowed to halfwords). */
void SpeedLine_draw(SpeedLine *this, Camera *camera) {
    u_long *ot = camera->ot.lastDrawn + 2;
    DR_TPAGE *tpage = allocDrTpage(0x29);
    LINE_G2 *line = allocLineG2();
    s32 y = this->y;

    line->x0 = this->frontX;
    line->y0 = y;
    line->x1 = this->backX;
    line->y1 = y;
    line->r0 = 0xC0;
    line->g0 = 0xC0;
    line->b0 = 0xC0;
    line->r1 = 0;
    line->g1 = 0;
    line->b1 = 0;
    setSemiTrans(line, 1);
    AddPrim(ot, line);
    AddPrim(ot, tpage);
}

extern const EntityVtableData TRANSFORM_FLASH_VTABLE;
/* each character's other form (its evolution, or the form it evolved from), by CHARACTER_* */
extern const s32 CHARA_OTHER_FORM[];

/* Sets *target to the height of fighter's other form, or to *ownHeight when Fighter_isSingleForm holds.
 * The match depends on the store through target: its address is taken before the call and kept in a register. */
static inline void TransformFlash_setFormHeight(s32 *target, Fighter *fighter, s32 *ownHeight) {
    *target = Fighter_isSingleForm(fighter) ? *ownHeight
                                     : FIGHTER_PARAMS[CHARA_OTHER_FORM[Fighter_getCharacter(fighter)]].height;
}

/* Constructs the flash of owner's evolution at its fighter's position: from the fighter's height to the other
 * form's (unless Fighter_isSingleForm holds: then the fighter's own), radius 0 out to twice that height, opaque. */
TransformFlash *TransformFlash_init(TransformFlash *this, BattleSide *owner) {
    Fighter *fighter;

    entityInit(&this->entity, 0);
    this->entity.vtable = &TRANSFORM_FLASH_VTABLE.entries;
    fighter = owner->current;
    this->side = owner;
    Fighter_getPosition(fighter, &this->position);
    this->height = Fighter_getParams(fighter)->height;
    TransformFlash_setFormHeight(&this->targetHeight, fighter, &this->height);
    this->radius = 0;
    this->maxRadius = this->targetHeight * 2;
    this->alpha = 0xFF;
    this->phase = 0;
    this->frame = 0;
    return this;
}

void TransformFlash_spawnFlare(TransformFlash *this);
void TransformFlash_spawnBurst(TransformFlash *this, s32 arg1, s32 count);

/* The flash's tick, at its side's fighter. Phase 0, 16 frames: at frame 8 adds the side's TransformSphere as a
 * sibling; the height eases a sixteenth of the frame towards the other form's, a flare is spawned each frame, and
 * the radius swells and shrinks back on a half sine of maxRadius. Phase 1: after 40 frames a burst, and maxRadius
 * doubles. Phase 2: the radius eases an eighth towards maxRadius while alpha falls by 0x18; deleted at 0. The flash
 * then follows the fighter, height above its position. */
void TransformFlash_tick(TransformFlash *this) {
    Fighter *fighter = this->side->current;
    Entity *child;

    switch (this->phase) {
    case 0:
        if (this->frame == 8) {
            child = allocEntityMemory(0x4A8);
            if (child != NULL) {
                TransformSphere_init(entityOperatorNewAt(0x4A8, child), this->side);
            }
            entityAddSibling(&this->entity, child);
        }
        this->height += (this->targetHeight - this->height) * this->frame / 16;
        TransformFlash_spawnFlare(this);
        this->radius = (this->maxRadius * COS_SIN_TABLE[(this->frame << 6) & 0xFFF].sin) >> 12;
        this->frame++;
        if (this->frame >= 16) {
            this->frame = 0;
            this->phase++;
        }
        break;
    case 1:
        this->frame++;
        if (this->frame > 40) {
            TransformFlash_spawnBurst(this, 9, -0x3C);
            this->maxRadius *= 2;
            this->phase++;
        }
        break;
    case 2:
        this->radius += (this->maxRadius - this->radius) >> 3;
        this->alpha -= 0x18;
        if (this->alpha <= 0) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    Fighter_getPosition(fighter, &this->position);
    this->position.vy -= this->height;
}

/* Spawns the entity of Flare_init at the position, as a sibling. */
void TransformFlash_spawnFlare(TransformFlash *this) {
    Entity *child = allocEntityMemory(0x54);

    if (child != NULL) {
        Flare_init(entityOperatorNewAt(0x54, child), &this->position, 0x280, 0x403020);
    }
    entityAddSibling(&this->entity, child);
}

/* Spawns the entity of ParticleBurst_init at the position (radius 0x60, colour 0x8090A0), as a sibling. */
void TransformFlash_spawnBurst(TransformFlash *this, s32 arg1, s32 count) {
    Entity *child = allocEntityMemory(0x3C);

    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), arg1, &this->position, 0x60, 0x20, count, 0x8090A0);
    }
    entityAddSibling(&this->entity, child);
}

const SVECTOR TRANSFORM_FLASH_DISC[18] = {
    { 0, 0, 0, 0x1000 },
    { 0, 0x1000, 0, 0x1000 },
    { 0x61F, 0xEC8, 0, 0x1000 },
    { 0xB50, 0xB50, 0, 0x1000 },
    { 0xEC8, 0x61F, 0, 0x1000 },
    { 0x1000, 0, 0, 0x1000 },
    { 0xEC8, -0x61F, 0, 0x1000 },
    { 0xB50, -0xB50, 0, 0x1000 },
    { 0x61F, -0xEC8, 0, 0x1000 },
    { 0, -0x1000, 0, 0x1000 },
    { -0x61F, -0xEC8, 0, 0x1000 },
    { -0xB50, -0xB50, 0, 0x1000 },
    { -0xEC8, -0x61F, 0, 0x1000 },
    { -0x1000, 0, 0, 0x1000 },
    { -0xEC8, 0x61F, 0, 0x1000 },
    { -0xB50, 0xB50, 0, 0x1000 },
    { -0x61F, 0xEC8, 0, 0x1000 },
    { 0, 0x1000, 0, 0x1000 },
};

/* the flash's disc: its center, then 17 points round a circle of radius 0x1000 in x and y (the last is the first) */
extern const SVECTOR TRANSFORM_FLASH_DISC[18];

/* Scales m (matrixScale) and makes it the GTE's model matrix (setModelMatrix). */
static inline void setScaledModelMatrix(MATRIX *m, s32 x, s32 y, s32 z) {
    matrixScale(m, x, y, z);
    setModelMatrix(m);
}

/* The flash's draw: a disc facing the camera at the position, radius wide and an eighth more high, as 8 POLY_G4
 * of two rim segments each, its center colored by alpha (red alpha / 2, green 3/4 alpha, blue alpha) and its rim
 * black. The match depends on the translation set by an inline taking m.t (the position read through its pointer
 * parameter, the stores sp-relative) and on the two matrix calls made by the setScaledModelMatrix inline (&m
 * kept in a saved register). */
void TransformFlash_draw(TransformFlash *this, Camera *camera) {
    MATRIX m;
    PolyG4Shape shape;
    u8 *packet = PRIM_BUFFER_FREE;
    u_long *ot;
    s32 zShift;
    u32 alpha;
    s32 i;

    m = camera->view->rotation;
    zShift = camera->zShift + 1;
    setTranslation(m.t, &this->position);
    ot = camera->ot.slots;
    setScaledModelMatrix(&m, this->radius, this->radius + (this->radius >> 3), this->radius);
    shape.corners[0] = &TRANSFORM_FLASH_DISC[1];
    shape.corners[1] = &TRANSFORM_FLASH_DISC[2];
    shape.corners[2] = &TRANSFORM_FLASH_DISC[0];
    shape.corners[3] = &TRANSFORM_FLASH_DISC[3];
    shape.colors[0] = shape.colors[1] = shape.colors[3] = 0;
    alpha = this->alpha;
    shape.flags = 9;
    shape.colors[2] = (alpha >> 1) | ((alpha - (alpha >> 2)) << 8) | (alpha << 16);
    for (i = 0; i < 8; i++) {
        packet = buildPolyG4(&shape, packet, ot, zShift);
        shape.corners[0] += 2;
        shape.corners[1] += 2;
        shape.corners[3] += 2;
    }
    PRIM_BUFFER_FREE = packet;
}

extern const EntityVtableData TRANSFORM_SPHERE_VTABLE;

/* Sets v to (x, y, z). */
static inline void setSVector(SVECTOR *v, s16 x, s16 y, s16 z) {
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

/* each character's clut row, added to 0x1F1 */
extern const s8 TRANSFORM_SPHERE_CLUT_ROWS[];

/* Constructs the sphere of owner's evolution around its fighter: 16 rings of 6 vertices from pole to pole (every
 * other ring turned half a step), joined by 84 four-cornered faces, each from a ring's vertex to the next but one
 * ring's; heights as TransformFlash_init, radius 1.5 times them, clut row by the character. */
TransformSphere *TransformSphere_init(TransformSphere *this, BattleSide *owner) {
    Fighter *fighter;
    s32 ring;
    s32 j;
    s32 face;
    s32 next;
    s32 previous;

    entityInit(&this->entity, 0);
    this->entity.vtable = &TRANSFORM_SPHERE_VTABLE.entries;
    fighter = owner->current;
    this->canEvolve = Fighter_canEvolve(fighter);
    this->owner = owner;
    Fighter_getPosition(fighter, &this->position);
    this->height = Fighter_getParams(fighter)->height;
    TransformFlash_setFormHeight(&this->otherHeight, fighter, &this->height);
    this->cell = 0;
    this->grey = 0x80;
    this->phase = 0;
    this->age = 0;
    this->faceCount = 0;
    this->width = this->height * 3 >> 1;
    this->targetWidth = this->otherHeight * 3 >> 1;
    this->clut = getClut(0x200, 0x1F1 + TRANSFORM_SPHERE_CLUT_ROWS[Fighter_getCharacter(fighter)]);
    for (ring = 0; ring < 16; ring++) {
        s32 latitude = (ring << 11) / 15;
        s32 sin = COS_SIN_TABLE[latitude & 0xFFF].sin;
        s32 cos = COS_SIN_TABLE[latitude & 0xFFF].cos;
        s32 offset = (ring & 1) * 0x155;

        for (j = 0; j < 6; j++) {
            s32 longitude = (j << 12) / 6 + offset;

            setSVector(&this->vertices[ring][j], sin * COS_SIN_TABLE[longitude & 0xFFF].sin >> 12, cos,
                       sin * COS_SIN_TABLE[longitude & 0xFFF].cos >> 12);
        }
    }
    face = 0;
    for (ring = 0; ring < 14; ring++) {
        for (j = 0; j < 6; j++) {
            if (ring & 1) {
                next = j + 1;
                previous = j;
                if (next >= 6) {
                    next -= 6;
                }
            } else {
                next = j;
                previous = j - 1;
                if (previous < 0) {
                    previous += 6;
                }
            }
            this->faces[face][0] = ring * 6 + j;
            this->faces[face][1] = (ring + 1) * 6 + next;
            this->faces[face][2] = (ring + 1) * 6 + previous;
            this->faces[face][3] = (ring + 2) * 6 + j;
            face++;
        }
    }
    return this;
}

/* The sphere's tick, at its side's fighter: phase 0 eases the height towards the other form's and widens it by 8 a
 * frame; phase 1 eases the width a quarter towards targetWidth, then (after 51 frames, when the fighter can evolve)
 * doubles targetWidth for phase 2, else (after 21) fades in phase 3; phase 2 eases an eighth and fades like phase 3,
 * the grey falling by 8 a frame until it is deleted at 0. Each frame steps the cell and draws 6 more faces. */
void TransformSphere_tick(TransformSphere *this) {
    BattleSide *side = this->owner;
    Fighter *fighter = side->current;

    switch (this->phase) {
    case 0:
        this->height += ((this->otherHeight - this->height) * this->age) / 16;
        this->width += 8;
        if (this->age >= 17) {
            this->phase = 1;
        }
        break;
    case 1:
        this->width += (this->targetWidth - this->width) >> 2;
        if (this->canEvolve != 0) {
            if (this->age >= 51) {
                this->targetWidth <<= 1;
                this->phase = 2;
            }
            goto update_pos;
        } else {
            if (this->age >= 21) {
                this->phase = 3;
            }
            goto update_pos;
        }
    case 2:
        this->width += (this->targetWidth - this->width) >> 3;
    case 3:
        this->grey -= 8;
        if (this->grey <= 0) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
update_pos:
    Fighter_getPosition(fighter, &this->position);
    this->position.vy -= this->height;
    this->cell = (this->cell + 1) & 7;
    this->faceCount += 6;
    this->age++;
}

/* Draws the evolution sphere at its position as textured quads: the first faceCount faces (all 84 at most), turned
 * by its age, width wide and an eighth more in height, in animation cell `cell` (16 x 16 pictures from
 * (0x80, 0xB0)), in its grey, semi-transparent once that is under 0x80. */
void TransformSphere_draw(TransformSphere *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    MATRIX *mat = &m.m;
    u8 *packet = PRIM_BUFFER_FREE;
    s32 width;
    s32 height;
    u_long *ot;
    s32 zShift;
    u8 (*face)[4];
    u8 (*end)[4];
    s32 count;
    s32 grey;
    u8 frame;
    u8 u;
    u8 v;

    width = this->width;
    setTranslation(m.m.t, &this->position);
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    height = width + (width >> 3);
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixRotateY(mat, this->age << 5);
    matrixScale(mat, width, height, width);
    setModelMatrix(mat);
    shape.flags = 0;
    grey = this->grey;
    shape.tpage = 0x18;
    frame = this->cell;
    shape.color = grey | (grey << 8) | (grey << 16);
    u = ((frame & 3) << 4) | 0x80;
    v = ((frame & ~3) << 2) + 0xB0;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv3)[0] = u + 15;
    UV_BYTES(shape.uv1)[0] = u + 15;
    UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv0)[1] = v;
    UV_BYTES(shape.uv3)[1] = v + 15;
    UV_BYTES(shape.uv2)[1] = v + 15;
    shape.clut = this->clut;
    if (grey < 0x80) {
        shape.flags = 8;
    }
    face = this->faces;
    count = this->faceCount;
    if (count >= 85) {
        count = 84;
    }
    end = face + count;
    do {
        shape.corners[0] = &this->vertices[0][(*face)[0]];
        shape.corners[1] = &this->vertices[0][(*face)[1]];
        shape.corners[2] = &this->vertices[0][(*face)[2]];
        shape.corners[3] = &this->vertices[0][(*face)[3]];
        packet = buildPolyFT4(&shape, packet, ot, zShift);
        face++;
    } while (face < end);
    PRIM_BUFFER_FREE = packet;
}

extern const TrailVtableData TRAIL_VTABLE;
void Trail_setPoints(Trail *this, const TrailPoint *entries, s32 count);

/* Constructs a Trail entity attached to fighter, clearing all 4x32 sample ring buffers. */
Entity *Trail_init(Entity *entity, Fighter *fighter, const TrailPoint *entries, s32 count, s32 length,
                   s32 recordFrames) {
    Trail *this = (Trail *)entity;
    s32 i;
    s32 next;
    u32 colBase;
    u32 posBase;

    entityInit(&this->entity, 0);
    this->entity.vtable = &TRAIL_VTABLE.entries.entity;
    this->fighter = fighter;
    this->head = -1;
    this->length = (length > 0x20) ? 0x20 : length;
    this->recordTimer = recordFrames;
    this->validCount = 0;
    Trail_setPoints(this, entries, count);
    i = 0;
    colBase = (u32)&this->samples[0][0].color;
    posBase = (u32)this->samples;
    for (; i < 4; i = next) {
        s32 j;
        next = i + 1;

        for (j = 0; j < 32; j++) {
            s32 off = i * sizeof(TrailSample[32]) + j * sizeof(TrailSample);
            TrailSample *s = (TrailSample *)(off + posBase);
            u32 *c = (u32 *)(off + colBase);
            s->x = 0;
            s->y = 0;
            s->z = 0;
            *c = 0;
        }
    }
    return &this->entity;
}

/* The trail's tick: records (Trail_record) while recordTimer runs, which ends at once when the fighter stops
 * attacking or is held; then shortens, and is deleted below 3 samples. Its colors fade every frame it lives. */
void Trail_tick(Trail *this, CollisionSphere *sum) {
    if (--this->recordTimer < 0) {
        if (--this->length < 3) {
            entityDelete(&this->entity);
            return;
        }
    } else {
        Trail_record(this);
        if (Fighter_isAttackIdle(this->fighter) || Fighter_getBodyStateId(this->fighter) == FIGHTER_STATE_HELD) {
            this->recordTimer = 0;
        }
    }
    Trail_fadeColors(this);
}

/* Records the trail's points: moves head on in the ring, samples every point's model position (its node and
 * offset, Fighter_getNodePosition) and color into it, then counts the sample in validCount, which starts again
 * when the first point jumped more than 0x300 from the last sample. The match depends on the position narrowed
 * through s16 locals (lh loads), the point count read into a local, and the last sample's address taken before the
 * head's. */
void Trail_record(Trail *this) {
    s32 previous = this->head;
    Fighter *fighter = this->fighter;
    TrailPoint *point;
    TrailSample *sample;
    TrailSample *last;
    VECTOR position;
    s32 count;
    s32 head;
    s32 i;

    if (previous < 0) {
        previous = 0;
    }
    point = this->points;
    head = (this->head + 1) & 0x1F;
    count = this->pointCount;
    this->head = head;
    for (i = 0; i < count; i++) {
        VECTOR offset = point->offset;
        s16 x, y, z;

        Fighter_getNodePosition(fighter, &position, point->node, &offset);
        sample = &this->samples[i][head];
        x = position.vx;
        y = position.vy;
        z = position.vz;
        sample->x = x;
        sample->y = y;
        sample->z = z;
        /* one word: a CVECTOR assignment copies with lwl/lwr, the game with lw/sw */
        sample->color = *(u32 *)&point->color;
        point++;
    }
    last = &this->samples[0][previous];
    sample = &this->samples[0][head];
    position.vx = sample->x - last->x;
    position.vy = sample->y - last->y;
    position.vz = sample->z - last->z;
    if ((u32)(position.vx * position.vx + position.vy * position.vy + position.vz * position.vz) > 0x90000) {
        this->validCount = 0;
    }
    this->validCount++;
}

/* Fades the samples behind the head: the j-th of each point's ring takes its color scaled by (n - j) / n, n the
 * samples drawn less 1 (fewer when fewer were recorded), so the tail goes black. The match depends on the point
 * read by pointer arithmetic (the game adds the index before the base) and on the sample color stored as a u32
 * field (its base register is then a known pointer, so loop.c hoists color.r/g/b out of the inner loop). */
void Trail_fadeColors(Trail *this) {
    CVECTOR color;
    CVECTOR faded;
    s32 n = this->length - 1;
    s32 recorded = this->validCount - 1;
    s32 head = this->head;
    s32 pointCount = this->pointCount;
    s32 i;
    s32 j;

    if (recorded < n) {
        n = recorded;
    }
    faded.cd = 0;
    for (i = 0; i < pointCount; i++) {
        TrailSample *samples = this->samples[i];

        color = (this->points + i)->color;
        for (j = 1; j <= n; j++) {
            faded.r = color.r * (n - j) / n;
            faded.g = color.g * (n - j) / n;
            faded.b = color.b * (n - j) / n;
            samples[(head - j) & 31].color = *(u32 *)&faded;
        }
    }
}

/* Copies up to 4 entries of the table, all but their word at 0x10, and keeps their count. The match depends on
 * the entries indexed and the table walked with a post-increment taken first (its pointer moves at the loop's top),
 * and on the vector read whole before it is stored. */
void Trail_setPoints(Trail *this, const TrailPoint *entries, s32 count) {
    s32 i;

    if (count > 4) {
        count = 4;
    }
    this->pointCount = count;
    for (i = 0; i < count; i++) {
        TrailPoint *entry = &this->points[i];
        const TrailPoint *src = entries++;
        s32 x, y, z;

        entry->node = src->node;
        x = src->offset.vx;
        y = src->offset.vy;
        z = src->offset.vz;
        entry->offset.vx = x;
        entry->offset.vy = y;
        entry->offset.vz = z;
        entry->color = src->color;
    }
}

/* Sets the colors of the entries in use, up to count of them. The match depends on colors walked with ++ while the
 * entries are indexed (the colors' pointer then moves first). */
void Trail_setColors(Trail *this, CVECTOR *colors, s32 count) {
    s32 n = this->pointCount;
    s32 i;

    if (count < n) {
        n = count;
    }
    for (i = 0; i < n; i++) {
        this->points[i].color = *colors++;
    }
}

/* The trail's draw: loads the camera's matrix from the scratchpad into the GTE, then draws the strips through
 * the drawStrips slot. */
void Trail_draw(Trail *this, Camera *camera) {
    TrailVtable *vtable;

    gte_loadRotTransKeepArgs(SCRATCH_VIEW_MATRIX);
    vtable = (TrailVtable *)this->entity.vtable;
    vtable->drawStrips.func((u8 *)this + vtable->drawStrips.delta, camera);
}

/* Draws the trail (TrailVtable.drawStrips): a POLY_G4 between each two neighbouring points for each two samples in
 * a row, from the newest back over length - 1 samples (at most the valid ones), gouraud between the samples' colors;
 * the newest end of the first strip is black when there are two strips or more. A sample starts with an SVECTOR's
 * layout, so the corners point at the samples; the colors are copied as words (CVECTOR to the shape's u32). The
 * match depends on the four samples taken by pointer (the game reads the colors through the corners' registers). */
void Trail_drawStrips(Trail *this, Camera *camera) {
    PolyG4Shape shape;
    u8 *packet = PRIM_BUFFER_FREE;
    u_long *ot;
    s32 zShift;
    s32 strips;
    s32 edges;
    s32 cur;
    s32 prev;
    s32 i;
    s32 j;

    strips = this->length - 1;
    shape.flags = 9;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    if (this->validCount - 1 < strips) {
        strips = this->validCount - 1;
    }
    cur = this->head;
    edges = this->pointCount - 1;
    for (i = 0; i < strips; i++) {
        prev = (cur - 1) & 0x1F;
        for (j = 0; j < edges; j++) {
            TrailSample *newer = &this->samples[j][cur];
            TrailSample *older = &this->samples[j][prev];
            TrailSample *nextNewer = &this->samples[j + 1][cur];
            TrailSample *nextOlder = &this->samples[j + 1][prev];

            shape.corners[0] = (SVECTOR *)newer;
            shape.corners[1] = (SVECTOR *)older;
            shape.corners[2] = (SVECTOR *)nextNewer;
            shape.corners[3] = (SVECTOR *)nextOlder;
            if (i == 0 && strips >= 2) {
                shape.colors[0] = shape.colors[2] = 0;
            } else {
                shape.colors[0] = newer->color;
                shape.colors[2] = nextNewer->color;
            }
            shape.colors[1] = older->color;
            shape.colors[3] = nextOlder->color;
            packet = buildPolyG4(&shape, packet, ot, zShift);
        }
        cur = prev;
    }
    PRIM_BUFFER_FREE = packet;
}

/* A particle spray (ParticleSpray_init, virtual table PARTICLE_SPRAY_VTABLE): emits particles of createParticle's
 * kind at pos with vel, both jittered by half of vel's length (count > 0: one a frame; < 0: all at once). */
typedef struct ParticleSpray {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 kind;
    /* 0x1C */ VECTOR position;
    /* 0x2C */ VECTOR velocity;
    /* 0x3C */ s32 size;
    /* 0x40 */ s32 count;
    /* 0x44 */ s32 color;
} ParticleSpray;

extern const EntityVtableData PARTICLE_SPRAY_VTABLE;

/* Constructs a particle spray of kind at pos moving by vel, with size, count and color. The match depends on
 * reading each vector's three words before storing any, as vecCopy does. */
ParticleSpray *ParticleSpray_init(ParticleSpray *this, s32 kind, Vec3 *pos, Vec3 *vel, s32 size, s32 count,
                                  s32 color) {
    s32 x, y, z;
    s32 x2, y2, z2;

    entityInit(&this->entity, 0);
    this->entity.vtable = &PARTICLE_SPRAY_VTABLE.entries;
    this->kind = kind;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    x2 = vel->vx;
    y2 = vel->vy;
    z2 = vel->vz;
    this->velocity.vx = x2;
    this->velocity.vy = y2;
    this->velocity.vz = z2;
    this->size = size;
    this->count = count;
    this->color = color;
    return this;
}

/* Adds a particle of the spray's kind and color at position moving by velocity, a sibling of the spray. */
static inline void emitSprayParticle(ParticleSpray *this, VECTOR *position, VECTOR *velocity, s32 size) {
    entityAddSibling(&this->entity, createParticle(this->kind, position, velocity, size, this->color));
}

/* Emits the spray's particles: each starts at pos and moves by vel, both shifted by the same random jitter below
 * half of vel's length plus 1 on each axis; one a frame while count is positive, all at once while it is negative;
 * deletes the spray at 0. The match depends on RANDOM's address taken into a local first, on the particle added
 * through emitSprayParticle (&position stays in a saved register), and on the jittered coordinates read into locals
 * before they are added to (sched1 does not sink a register set twice, so the game reads all six words first). */
void ParticleSpray_tick(ParticleSpray *this) {
    MersenneTwister *random = &RANDOM;
    VECTOR position;
    VECTOR velocity;
    VECTOR jitter;
    s32 range;
    s32 size;
    s32 count;
    s32 dx, dy, dz;
    s32 px, py, pz;
    s32 vx, vy, vz;

    do {
        position = this->position;
        velocity = this->velocity;
        size = this->size;
        range = (vecGetLength(&velocity) >> 1) + 1;
        dx = (s32)mersenneTwisterGenerate(random) % range;
        dy = (s32)mersenneTwisterGenerate(random) % range;
        dz = (s32)mersenneTwisterGenerate(random) % range;
        jitter.vx = dx;
        jitter.vy = dy;
        jitter.vz = dz;
        px = position.vx;
        py = position.vy;
        pz = position.vz;
        vx = velocity.vx;
        vy = velocity.vy;
        vz = velocity.vz;
        px += jitter.vx;
        py += jitter.vy;
        pz += jitter.vz;
        vx += jitter.vx;
        vy += jitter.vy;
        vz += jitter.vz;
        position.vx = px;
        position.vy = py;
        position.vz = pz;
        velocity.vx = vx;
        velocity.vy = vy;
        velocity.vz = vz;
        emitSprayParticle(this, &position, &velocity, size);
        if (this->count < 0) {
            count = this->count + 1;
        } else {
            count = this->count - 1;
        }
        this->count = count;
    } while (count < 0);
    if (count == 0) {
        entityDelete(&this->entity);
    }
}

/* Constructs a particle cloud (vtable PARTICLE_CLOUD_VTABLE): count particles of kind, size and color within spread
 * of pos. */
ParticleEmitter *ParticleCloud_init(ParticleEmitter *this, s32 kind, Vec3 *pos, s32 spread, s32 size, s32 count,
                                    s32 color) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &PARTICLE_CLOUD_VTABLE.entries;
    this->kind = kind;
    /* The match depends on reading pos into x, y and z first, and on storing spread before them. */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->spread = spread;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->size = size;
    this->count = count;
    this->color = color;
    return this;
}

/* Adds a particle of the emitter's kind and color at position moving by velocity, a sibling of the emitter. */
static inline void emitParticle(ParticleEmitter *this, VECTOR *position, VECTOR *velocity, s32 size) {
    entityAddSibling(&this->entity, createParticle(this->kind, position, velocity, size, this->color));
}

/* Emits the emitter's particles: each at a random offset below spread + 1 turned by random angles about z and y from
 * its position, moving outwards by 1/32 of that offset; one a frame while count is positive, all at once while it is
 * negative; deletes the emitter at 0. The match depends on RANDOM's address taken into a local first, on spread + 1
 * kept in one local, on the particle added through emitParticle (&position stays in a saved register), and on the
 * position read into locals before the offset is added to them (sched1 does not sink a register set twice, so the
 * game reads all six words before the sums). */
void ParticleCloud_tick(ParticleEmitter *this) {
    MersenneTwister *random = &RANDOM;
    VECTOR position;
    VECTOR offset;
    MATRIX m;
    s32 size;
    s32 range;
    s32 angleZ, angleY;
    s32 count;
    s32 x, y, z;

    do {
        range = this->spread + 1;
        position = this->position;
        size = this->size;
        offset.vx = (s32)mersenneTwisterGenerate(random) % range;
        offset.vy = 0;
        offset.vz = 0;
        angleZ = mersenneTwisterGenerate(random) & 0x7FF;
        angleY = mersenneTwisterGenerate(random) & 0x7FF;
        matrixInitRotationZ(&m, angleZ);
        matrixRotateY(&m, angleY);
        matrixTransformVec(&m, &offset, &offset);
        x = position.vx;
        y = position.vy;
        z = position.vz;
        x += offset.vx;
        y += offset.vy;
        z += offset.vz;
        position.vx = x;
        position.vy = y;
        position.vz = z;
        offset.vx >>= 5;
        offset.vy >>= 5;
        offset.vz >>= 5;
        emitParticle(this, &position, &offset, size);
        if (this->count < 0) {
            count = this->count + 1;
        } else {
            count = this->count - 1;
        }
        this->count = count;
    } while (count < 0);
    if (count == 0) {
        entityDelete(&this->entity);
    }
}

/* Constructs a ParticleEmitter (vtable PARTICLE_BURST_VTABLE): count particles around pos. */
ParticleEmitter *ParticleBurst_init(ParticleEmitter *this, s32 kind, Vec3 *pos, s32 spread, s32 size, s32 count,
                                    s32 color) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &PARTICLE_BURST_VTABLE.entries;
    this->kind = kind;
    /* The match depends on reading pos into x, y and z first, and on storing spread before them. */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->spread = spread;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->size = size;
    this->count = count;
    this->color = color;
    return this;
}

/* Sets m to the identity. The diagonal's later words copied from words[0] keep their stores relative to sp, as in
 * the original (as wargreymon.c's setIdentityAt). */
static inline void setIdentity(MatrixWords *m) {
    m->words[0] = ONE;
    m->words[1] = 0;
    m->words[2] = m->words[0];
    m->words[3] = 0;
    m->words[4] = m->words[0];
    m->m.t[0] = 0;
    m->m.t[1] = 0;
    m->m.t[2] = 0;
}

/* Spawns the burst's particles at its position, each at a random speed below spread turned by random angles about z
 * and y: one a frame while count is positive, all at once while it is negative; deletes the emitter at 0. The match
 * depends on RANDOM's address taken into a local first (the game sets it before the loop). */
void ParticleBurst_tick(ParticleEmitter *this) {
    MersenneTwister *random = &RANDOM;
    VECTOR position;
    VECTOR velocity;
    MatrixWords m;
    s32 spread;
    s32 size;
    s32 angleZ;
    s32 angleY;
    s32 count;

    do {
        spread = 1;
        if (this->spread != 0) {
            spread = this->spread;
        }
        position = this->position;
        size = this->size;
        velocity.vx = (s32)mersenneTwisterGenerate(random) % spread;
        velocity.vy = 0;
        velocity.vz = 0;
        angleZ = mersenneTwisterGenerate(random) & 0x7FF;
        angleY = mersenneTwisterGenerate(random) & 0x7FF;
        setIdentity(&m);
        matrixRotateZ(&m.m, angleZ);
        matrixRotateY(&m.m, angleY);
        matrixTransformVec(&m.m, &velocity, &velocity);
        entityAddSibling(&this->entity, createParticle(this->kind, &position, &velocity, size, this->color));
        if (this->count < 0) {
            count = this->count + 1;
        } else {
            count = this->count - 1;
        }
        this->count = count;
    } while (count < 0);
    if (count == 0) {
        entityDelete(&this->entity);
    }
}

/* Constructs a ParticleEmitter (vtable PARTICLE_IMPLOSION_VTABLE): count particles around pos. */
ParticleEmitter *ParticleImplosion_init(ParticleEmitter *this, s32 kind, Vec3 *pos, s32 spread, s32 size, s32 count,
                                        s32 color) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &PARTICLE_IMPLOSION_VTABLE.entries;
    this->kind = kind;
    /* The match depends on reading pos into x, y and z first, and on storing spread before them. */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->spread = spread;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->size = size;
    this->count = count;
    this->color = color;
    return this;
}

/* Emits the implosion's particles: each at a random offset below spread + 1 turned by random angles about z and y
 * from its position, moving back towards it by 1/16 of that offset; one a frame while count is positive, all at once
 * while it is negative; deletes the emitter at 0. The match depends on the same forms as ParticleCloud_tick (RANDOM's
 * address in a local, emitParticle, the position read into locals before the sums). */
void ParticleImplosion_tick(ParticleEmitter *this) {
    MersenneTwister *random = &RANDOM;
    VECTOR position;
    VECTOR offset;
    MatrixWords m;
    s32 size;
    s32 range;
    s32 angleZ, angleY;
    s32 count;
    s32 x, y, z;

    do {
        range = this->spread + 1;
        position = this->position;
        size = this->size;
        offset.vx = (s32)mersenneTwisterGenerate(random) % range;
        offset.vy = 0;
        offset.vz = 0;
        angleZ = mersenneTwisterGenerate(random) & 0x7FF;
        angleY = mersenneTwisterGenerate(random) & 0x7FF;
        setIdentity(&m);
        matrixRotateZ(&m.m, angleZ);
        matrixRotateY(&m.m, angleY);
        matrixTransformVec(&m.m, &offset, &offset);
        x = position.vx;
        y = position.vy;
        z = position.vz;
        x += offset.vx;
        y += offset.vy;
        z += offset.vz;
        position.vx = x;
        position.vy = y;
        position.vz = z;
        offset.vx = -offset.vx >> 4;
        offset.vy = -offset.vy >> 4;
        offset.vz = -offset.vz >> 4;
        emitParticle(this, &position, &offset, size);
        if (this->count < 0) {
            count = this->count + 1;
        } else {
            count = this->count - 1;
        }
        this->count = count;
    } while (count < 0);
    if (count == 0) {
        entityDelete(&this->entity);
    }
}

/* Returns the first word of what it is given. Nothing in game.bin calls it. */
s32 func_800C67C0(s32 *words) {
    return words[0];
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void Particle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs a sprite entity of PARTICLE_VTABLE on frame with flags, without the motion of Particle_setMotion. */
Particle *Particle_initStill(Particle *this, const SpriteAnimRow *frame, s32 flags) {
    entityInit(&this->entity, 0);
    spriteAnimInit(&this->sprite, frame, flags);
    this->entity.vtable = &PARTICLE_VTABLE.entries;
    return this;
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void SpinParticle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs an entity of SPIN_PARTICLE_VTABLE: Particle_initById with the arguments and 0. */
Entity *SpinParticle_init(Entity *this, s32 frame, VECTOR *pos, VECTOR *vel, s32 size, u32 color) {
    Particle_initById((Particle *)this, frame, pos, vel, size, color, 0);
    this->vtable = &SPIN_PARTICLE_VTABLE.entries;
    return this;
}

/* Constructs an entity of SPIN_PARTICLE_VTABLE: Particle_initById with frame, color 0x808080 and no flags. */
Entity *SpinParticle_initGrey(Entity *this, VECTOR *pos, VECTOR *vel, s32 size, s32 frame) {
    Particle_initById((Particle *)this, frame, pos, vel, size, 0x808080, 0);
    this->vtable = &SPIN_PARTICLE_VTABLE.entries;
    return this;
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void func_800C6970(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs an entity of D_8006D54C: Particle_initById with frame + 3, color 0x808080 and no flags. */
Entity *func_800C69C4(Entity *this, VECTOR *pos, VECTOR *vel, s32 size, s32 frame) {
    Particle_initById((Particle *)this, frame + 3, pos, vel, size, 0x808080, 0);
    this->vtable = &D_8006D54C.entries;
    return this;
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void func_800C6A20(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs an entity of D_8006D524: Particle_initById with frame 6 and no flags. */
Particle *func_800C6A74(Particle *this, VECTOR *pos, VECTOR *vel, s32 size, u32 color) {
    Particle_initById(this, 6, pos, vel, size, color, 0);
    this->entity.vtable = &D_8006D524.entries;
    return this;
}

/* A copy of the destructor of the entity class of vtable HIT_SPARK_VTABLE, which HitSpark_init
 * installs: game has 2 identical ones. */
void HitSpark_destroy(Entity *this, s32 flags) {
    this->vtable = &HIT_SPARK_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void GuardFlash_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs a guard flash at pos with size and color: Particle_initById with frame 8, the velocity ZERO_VECTOR and no
 * flags (createHitSpark and Fighter_spawnGuardFlash build the same inline). */
Particle *GuardFlash_init(Particle *this, VECTOR *pos, s32 size, u32 color) {
    Particle_initById(this, 8, pos, &ZERO_VECTOR, size, color, 0);
    this->entity.vtable = &GUARD_FLASH_VTABLE.entries;
    return this;
}

/* A copy of the destructor of the entity class of vtable SPARKLE_VTABLE, which Sparkle_init
 * installs: game has 3 identical ones. */
void Sparkle_destroy(Entity *this, s32 flags) {
    this->vtable = &SPARKLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable SPARKLE_VTABLE, which Sparkle_init
 * installs: game has 3 identical ones. */
void func_800C6C14(Entity *this, s32 flags) {
    this->vtable = &SPARKLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable SPARKLE_VTABLE, which Sparkle_init
 * installs: game has 3 identical ones. */
void func_800C6C68(Entity *this, s32 flags) {
    this->vtable = &SPARKLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable DIZZY_RING_VTABLE, which DizzyRing_init installs. */
void DizzyRing_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable FLARE_VTABLE, which Flare_init installs. */
void Flare_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable CUTIN_VTABLE, which CutIn_init installs:
 * its sprite, then the entity. */
void CutIn_destroy(CutIn *this, s32 flags) {
    spriteDestroy(&this->sprite, DESTROY_BASES);
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable SPEED_LINE_VTABLE, which SpeedLine_init installs. */
void SpeedLine_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable TRANSFORM_FLASH_VTABLE, which TransformFlash_init installs. */
void TransformFlash_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable TRANSFORM_SPHERE_VTABLE, which TransformSphere_init installs. */
void TransformSphere_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable TRAIL_VTABLE, which Trail_init installs. */
void Trail_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* While recordTimer runs, records and fades the trail (no caller found). */
void func_800C6EC4(Trail *this) {
    if (this->recordTimer > 0) {
        Trail_record(this);
        Trail_fadeColors(this);
    }
}

/* The destructor of the entity class of vtable PARTICLE_SPRAY_VTABLE, which ParticleSpray_init installs. */
void ParticleSpray_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable PARTICLE_CLOUD_VTABLE, which ParticleCloud_init installs. */
void ParticleCloud_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable PARTICLE_BURST_VTABLE, which ParticleBurst_init installs. */
void ParticleBurst_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable PARTICLE_IMPLOSION_VTABLE, which ParticleImplosion_init installs. */
void ParticleImplosion_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData PARTICLE_IMPLOSION_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ParticleImplosion_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, ParticleImplosion_destroy),
    },
    VTABLE_END,
};

const EntityVtableData PARTICLE_BURST_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ParticleBurst_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, ParticleBurst_destroy),
    },
    VTABLE_END,
};

const EntityVtableData PARTICLE_CLOUD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ParticleCloud_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, ParticleCloud_destroy),
    },
    VTABLE_END,
};

const EntityVtableData PARTICLE_SPRAY_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ParticleSpray_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, ParticleSpray_destroy),
    },
    VTABLE_END,
};
const TrailVtableData TRAIL_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Trail_tick),
            VTABLE_ENTRY(0, Trail_draw),
            VTABLE_ENTRY(0, Trail_destroy),
        },
        VTABLE_ENTRY(0, Trail_drawStrips),
    },
    VTABLE_END,
};

const EntityVtableData TRANSFORM_SPHERE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TransformSphere_tick),
        VTABLE_ENTRY(0, TransformSphere_draw),
        VTABLE_ENTRY(0, TransformSphere_destroy),
    },
    VTABLE_END,
};

const EntityVtableData TRANSFORM_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TransformFlash_tick),
        VTABLE_ENTRY(0, TransformFlash_draw),
        VTABLE_ENTRY(0, TransformFlash_destroy),
    },
    VTABLE_END,
};

const EntityVtableData SPEED_LINE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SpeedLine_tick),
        VTABLE_ENTRY(0, SpeedLine_draw),
        VTABLE_ENTRY(0, SpeedLine_destroy),
    },
    VTABLE_END,
};

const EntityVtableData CUTIN_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, CutIn_tick),
        VTABLE_ENTRY(0, CutIn_draw),
        VTABLE_ENTRY(0, CutIn_destroy),
    },
    VTABLE_END,
};

const EntityVtableData FLARE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Flare_tick),
        VTABLE_ENTRY(0, Flare_draw),
        VTABLE_ENTRY(0, Flare_destroy),
    },
    VTABLE_END,
};

const EntityVtableData DIZZY_RING_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, DizzyRing_tick),
        VTABLE_ENTRY(0, DizzyRing_draw),
        VTABLE_ENTRY(0, DizzyRing_destroy),
    },
    VTABLE_END,
};

const EntityVtableData D_8006D45C VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Sparkle_tick),
        VTABLE_ENTRY(0, Sparkle_draw),
        VTABLE_ENTRY(0, func_800C6C68),
    },
    VTABLE_END,
};

const EntityVtableData D_8006D484 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Sparkle_tick),
        VTABLE_ENTRY(0, Sparkle_draw),
        VTABLE_ENTRY(0, func_800C6C14),
    },
    VTABLE_END,
};

const EntityVtableData SPARKLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Sparkle_tick),
        VTABLE_ENTRY(0, Sparkle_draw),
        VTABLE_ENTRY(0, Sparkle_destroy),
    },
    VTABLE_END,
};

const EntityVtableData GUARD_FLASH_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Particle_tick),
        VTABLE_ENTRY(0, GuardFlash_draw),
        VTABLE_ENTRY(0, GuardFlash_destroy),
    },
    VTABLE_END,
};

const EntityVtableData HIT_SPARK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, HitSpark_tick),
        VTABLE_ENTRY(0, HitSpark_draw),
        VTABLE_ENTRY(0, HitSpark_destroy),
    },
    VTABLE_END,
};

const EntityVtableData D_8006D524 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Particle_tick),
        VTABLE_ENTRY(0, Particle_draw),
        VTABLE_ENTRY(0, func_800C6A20),
    },
    VTABLE_END,
};

const EntityVtableData D_8006D54C VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SpinParticle_tick),
        VTABLE_ENTRY(0, Particle_draw),
        VTABLE_ENTRY(0, func_800C6970),
    },
    VTABLE_END,
};

const EntityVtableData SPIN_PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SpinParticle_tick),
        VTABLE_ENTRY(0, Particle_draw),
        VTABLE_ENTRY(0, SpinParticle_destroy),
    },
    VTABLE_END,
};

const EntityVtableData PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Particle_tick),
        VTABLE_ENTRY(0, Particle_draw),
        VTABLE_ENTRY(0, Particle_destroy),
    },
    VTABLE_END,
};
const SpriteAnimRow PARTICLE_ANIMS[] = {
    { 0, 0, 0x18, 0x18, 0x78, 0xA, 0, 0x7D60, 0x38 },
    { 0, 0, 0x18, 0x18, 0x78, 0xA, 0, 0x7DA0, 0x38 },
    { 0, 0, 0x18, 0x18, 0x78, 0xA, 0, 0x7DE0, 0x38 },
    { 0, 0x30, 0x28, 0x28, 0xA0, 8, 1, 0x7E20, 0x38 },
    { 0, 0x30, 0x28, 0x28, 0xA0, 8, 1, 0x7E60, 0x38 },
    { 0, 0x30, 0x28, 0x28, 0xA0, 8, 1, 0x7EA0, 0x38 },
    { 0, 0x90, 0x20, 0x20, 0xC0, 6, 1, 0x7FA0, 0x18 },
    { 0xC0, 0, 0x30, 0x40, 0x30, 1, 0, 0x7EE0, 0x38 },
    { 0, 0xB0, 0x20, 0x20, 0x80, 4, 0, 0x7F60, 0x18 },
    { 0, 0xD0, 0x10, 0x10, 0x10, 1, 0, 0x7FE0, 0x38 },
    { 0xC0, 0xB0, 0x10, 0x10, 0x10, 1, 0, 0x7FE1, 0x38 },
    { 0xD0, 0xB0, 0x10, 0x10, 0x10, 1, 0, 0x7FE1, 0x38 },
    { 0xA0, 0, 0x20, 0x20, 0x20, 3, 0, 0x7E21, 0x38 },
};
const s32 CHARA_OTHER_FORM[] = { 0x15, 3, 9, 1, 0x11, 0x13, 6, 8, 7, 2, 0xA, 0xF, 0xD, 0xC, 0x12, 0xB, 0x14, 4, 0xE, 5, 0x10, 0, 0x16, 0x17 };
const s8 TRANSFORM_SPHERE_CLUT_ROWS[] = {
    0, 0, 2, 0, 2, 2, 0, 2, 2, 2, 0, 1,
    2, 2, 1, 1, 1, 2, 1, 2, 1, 0, 0, 0,
};
