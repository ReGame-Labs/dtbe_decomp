/* BlackWarGreymon (CHARACTER_BLACKWARGREYMON): the fighter createFighter builds for it, derived from WarGreymon (whose
 * methods it keeps but five), and the entities its own slots spawn: the slot 0x120 effect and the slot 0x128 hitbox. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/sound/sound_control.h"
#include <libgte.h>
#include "engine/game/game_state.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"

extern const EntityVtableData BLACKWARGREYMON_SPECIAL2_EFFECT_VTABLE;
extern const WarGreymonVtableData BLACKWARGREYMON_VTABLE;

/* BlackWarGreymon's class (CHARACTER_BLACKWARGREYMON), derived from WarGreymon's. */
typedef struct BlackWarGreymon {
    /* 0x000 */ WarGreymon base;
    /* 0x4C4 */ s32 throwBounce;
} BlackWarGreymon;


extern s32 WARGREYMON_THROW_HELD_CLIPS[];
void WarGreymon_holdOpponent(Fighter *this);
/* WarGreymon's methods this class keeps in its virtual tables */
void WarGreymon_endMove(WarGreymon *this);
void WarGreymon_attack2(Fighter *this, s32 frame);
void WarGreymon_attack3(Fighter *this, s32 frame);
void WarGreymon_upAttack(Fighter *this, s32 frame);
void WarGreymon_dashAttack(Fighter *this, s32 frame);
void WarGreymon_special1(WarGreymon *this, s32 frame);
void WarGreymon_special2(WarGreymon *this, s32 frame);
void WarGreymon_airUpAttack(Fighter *this, s32 frame);
void WarGreymon_airSideAttack(Fighter *this, s32 frame);
void WarGreymon_airSpecial2(WarGreymon *this, s32 frame);
void WarGreymon_airSpecial3(WarGreymon *this, s32 frame);
void WarGreymonSpecial2Effect_tick(void);
void WarGreymonSpecial3Hitbox_tick(WarGreymonSpecial3Hitbox *this);
void WarGreymonSpecial3Hitbox_hit(WarGreymonSpecial3Hitbox *this, CollisionSphere *sum);
s32 BlackWarGreymon_isOpponentInReach(Fighter *this);

typedef struct {
    s32 words[8];
} AlignedSV4;

extern const AlignedSV4 BLACKWARGREYMON_SPECIAL3_HITBOX_CORNERS;

static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

typedef struct WarGreymonSpecial2Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 unk18;
    /* 0x1C */ MATRIX matrix;          /* WarGreymonSpecial2Effect_draw's model matrix */
    /* 0x3C */ SVECTOR band[8][2];     /* the band's points, two per step */
    /* 0xBC */ u8 unkBC[0x114 - 0xBC];
    /* 0x114 */ s32 shade;             /* red, and a quarter of it green */
    /* 0x118 */ s32 unk118;
    /* 0x11C */ s32 vramY;             /* the VRAM half of the clut and tpage */
} WarGreymonSpecial2Effect;

WarGreymonSpecial3Hitbox *BlackWarGreymonSpecial3Hitbox_init(WarGreymonSpecial3Hitbox *this, Fighter *owner,
                                                             Vec3 *velocity, s32 chargeFrames, s32 chargeRadius);
extern const CVECTOR BLACKWARGREYMON_SPECIAL3_EXPLOSION_COLOR;
extern const VECTOR BLACKWARGREYMON_THROW_REACH_OFFSET;
void BlackWarGreymon_bounceThrownOpponent(BlackWarGreymon *this);

/* Builds BlackWarGreymon: a WarGreymon with its own vtable, 0x4C4 0. */
BlackWarGreymon *BlackWarGreymon_init(BlackWarGreymon *this) {
    WarGreymon_init(&this->base);
    this->base.base.entity.vtable = &BLACKWARGREYMON_VTABLE.entries.base.entity;
    this->throwBounce = 0;
    return this;
}

/* Input: Fighter's (Fighter_handleInput), then this class's own step (BlackWarGreymon_bounceThrownOpponent). */
void BlackWarGreymon_handleInput(void *this, void *arg) {
    Fighter_handleInput(this, arg);
    BlackWarGreymon_bounceThrownOpponent(this);
}

/* the intro hitbox's colour */
const CVECTOR BLACKWARGREYMON_INTRO_EXPLOSION_COLOR = { 0x9C, 0x1F, 0x3F, 0 };

/* Intro: at frame 24 the intro's hitbox (WarGreymonSpecial3Explosion_init) at the fighter's top
 * (Fighter_getTopPosition) and sound 0x11C; at frame 80 it faces the opponent's half (right on side 0). */
void BlackWarGreymon_intro(BlackWarGreymon *this, s32 frame) {
    if (frame == 24) {
        CVECTOR color = BLACKWARGREYMON_INTRO_EXPLOSION_COLOR;
        Vec3 position;
        Entity *child;

        Fighter_getTopPosition(&this->base.base, &position);
        child = allocEntityMemory(0xE0);
        if (child != NULL) {
            /* arg1 is the fighter here; the hitbox methods that also spawn one pass their s32 arg */
            WarGreymonSpecial3Explosion_init(entityOperatorNewAt(0xE0, child), (s32)this, &position, 0, 0x300, &color);
        }
        Fighter_addEntity(&this->base.base, child);
        Fighter_playSound(&this->base.base, 0x11C);
    }
    if (frame == 80) {
        if (Fighter_getSide(&this->base.base) == 0) {
            Fighter_faceRight(&this->base.base, 0);
        } else {
            Fighter_faceLeft(&this->base.base, 0);
        }
    }
}

/* Throw: Fighter's (Fighter_throw); frames 0 to 6 accelerates to 0 and copies velocity and force to the opponent; at
 * frame 0 holds the opponent 7 frames; at frame 7 takes a 0-damage hit, holds 35 frames and sets character-dependent
 * clip; at frame 35 sets clip 0xE and adds 0x8E30 to y force; frames 7 to 34 holds opponent with
 * WarGreymon_holdOpponent; at frame 59 stops if out of reach; at frame 60 hits with forward push and sparks. */
void BlackWarGreymon_throw(BlackWarGreymon *this, s32 frame) {
    Fighter *opponent;
    s32 x, y, z;

    Fighter_throw(&this->base.base, frame);
    opponent = Fighter_getOpponent(&this->base.base);
    if (frame < 7) {
        Fighter_accelerateTo(&this->base.base, 0);
        x = this->base.base.velocity.vx;
        y = this->base.base.velocity.vy;
        z = this->base.base.velocity.vz;
        opponent->velocity.vx = x;
        opponent->velocity.vy = y;
        opponent->velocity.vz = z;
        x = this->base.base.force.vx;
        y = this->base.base.force.vy;
        z = this->base.base.force.vz;
        opponent->force.vx = x;
        opponent->force.vy = y;
        opponent->force.vz = z;
    }
    switch (frame) {
    case 0:
        this->throwBounce = 0;
        Fighter_hold(opponent, 7);
        break;
    case 7: {
        s32 clip;
        Fighter_takeHit(opponent, 0x800800, (Vec3 *)&ZERO_VECTOR, 0);
        Fighter_hold(opponent, 35);
        clip = WARGREYMON_THROW_HELD_CLIPS[Fighter_getCharacter(opponent)];
        Fighter_setClip(opponent, clip, 0, 0);
        break;
    }
    case 35: {
        Vec3 vec;
        vec.vx = 0;
        vec.vy = 0x8E30;
        vec.vz = 0;
        Fighter_setClip(opponent, 0xE, 0, 0);
        {
            s32 fx = opponent->force.vx;
            s32 fy = opponent->force.vy;
            s32 fz = opponent->force.vz;

            fx += vec.vx;
            fy += vec.vy;
            fz += vec.vz;
            opponent->force.vx = fx;
            opponent->force.vy = fy;
            opponent->force.vz = fz;
        }
        this->throwBounce = 1;
        break;
    }
    case 59:
        if (!BlackWarGreymon_isOpponentInReach(&this->base.base)) {
            Fighter_stopActionClip(&this->base.base);
            this->throwBounce = 0;
            return;
        }
        break;
    case 60: {
        Vec3 push;
        s32 facing = Fighter_getFacing(&this->base.base);
        push.vx = facing * 29120;
        push.vy = -0x5550;
        push.vz = 0;
        opponent->force.vx = 0;
        opponent->force.vy = 0;
        opponent->force.vz = 0;
        opponent->forcePad = 0;
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        Fighter_takeHit(opponent, 0x408C4000, &push, 0);
        Fighter_spawnHitSpark(&this->base.base, 0x100);
        this->throwBounce = 0;
        break;
    }
    }

    if ((u32)(frame - 7) < 28) {
        WarGreymon_holdOpponent(&this->base.base);
    }
}

/* the velocity BlackWarGreymon_bounceThrownOpponent throws the opponent with */
const VECTOR BLACKWARGREYMON_THROW_BOUNCE_VELOCITY = { 0, -0x4E34, 0, 0 };

/* This class's own step (BlackWarGreymon_handleInput): when the opponent (Fighter_getOpponent) is over 0x800 above its
 * last position, 0x4C4 goes back to 0; at 1, once the opponent is on the ground, stops its force and velocity, throws
 * it with BLACKWARGREYMON_THROW_BOUNCE_VELOCITY (Fighter_takeHit) and sets 0x4C4 to 2. */
void BlackWarGreymon_bounceThrownOpponent(BlackWarGreymon *this) {
    Fighter *opponent = Fighter_getOpponent(&this->base.base);
    VECTOR velocity;

    if ((opponent->position.vy >> 8) - (opponent->lastPosition.vy >> 8) < -0x800) {
        this->throwBounce = 0;
        return;
    }
    if (this->throwBounce == 1 && Fighter_isOnGround(opponent)) {
        velocity = BLACKWARGREYMON_THROW_BOUNCE_VELOCITY;
        opponent->force.vx = 0;
        opponent->force.vy = 0;
        opponent->force.vz = 0;
        opponent->forcePad = 0;
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        Fighter_takeHit(opponent, 0x408C1000, (Vec3 *)&velocity, 0);
        this->throwBounce = 2;
    }
}

/* where BlackWarGreymon_isOpponentInReach measures from: point 10 moved by it */
const VECTOR BLACKWARGREYMON_THROW_REACH_OFFSET = { 0, 3, 0x4D, 0 };

/* Whether point 10 moved by BLACKWARGREYMON_THROW_REACH_OFFSET is nearer the opponent's top
 * (Fighter_getOpponentTopPosition) than its height plus 512. */
s32 BlackWarGreymon_isOpponentInReach(Fighter *this) {
    s32 reach;
    VECTOR node;
    VECTOR way;
    s32 x, y, z;

    reach = Fighter_getParams(Fighter_getOpponent(this))->height + 512;
    Fighter_getNodePosition(this, &node, 10, &BLACKWARGREYMON_THROW_REACH_OFFSET);
    Fighter_getOpponentTopPosition(this, (Vec3 *)&way);
    /* The match depends on the vecSubInPlace shape: read way whole, subtract, then store. */
    x = way.vx;
    y = way.vy;
    z = way.vz;
    x -= node.vx;
    y -= node.vy;
    z -= node.vz;
    way.vx = x;
    way.vy = y;
    way.vz = z;
    return vecGetLength(&way) < reach;
}

/* Creates the special move 2's effect (0x120 bytes) with g++'s new, and hands it
 * to Fighter_addEntity. Its constructor BlackWarGreymonSpecial2Effect_init is inlined. */
void BlackWarGreymon_spawnSpecial2Effect(Fighter *this) {
    Entity *child = allocEntityMemory(0x120);

    if (child != NULL) {
        Entity *e = entityOperatorNewAt(0x120, child);

        WarGreymonSpecial2Effect_init(e, this);
        e->vtable = &BLACKWARGREYMON_SPECIAL2_EFFECT_VTABLE.entries;
    }
    Fighter_addEntity(this, child);
}

/* Special move 3: frame 0 the voice, action clip 0x1A and the slot 0x128 hitbox at (144 forward, 48) (arg 0x31);
 * forward pushes at frames 45 and 64, the velocity stopped at frame 50. */
void BlackWarGreymon_special3(BlackWarGreymon *this, s32 frame) {
    Vec3 velocity;
    WarGreymonVtable *vtable;

    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base.base, 0x121);
        Fighter_playActionClip(&this->base.base, FIGHTER_CLIP_SPECIAL3, 4, 0, -1);
        velocity.vx = Fighter_getFacing(&this->base.base) * 144;
        velocity.vy = 48;
        velocity.vz = 0;
        vtable = GET_WARGREYMON_VTABLE(&this->base);
        vtable->unk128.func((u8 *)this + vtable->unk128.delta, &velocity, 0x31);
        break;
    case 45: {
        s64 push = ((s64)this->base.base.mass * 0x3FFC) >> 16;

        this->base.base.force.vx = (s32)push * Fighter_getFacing(&this->base.base);
        break;
    }
    case 50:
        this->base.base.velocity.vx = 0;
        break;
    case 64: {
        s64 push = ((s64)this->base.base.mass * 0xE38) >> 16;

        this->base.base.force.vx = (s32)push * Fighter_getFacing(&this->base.base);
        break;
    }
    }
}

/* Creates the special move 3's hitbox (0xD4 bytes) moving by velocity and hands it to Fighter_addEntity, then plays
 * sound 0x11B, makes the fighter invulnerable for 10 frames and spends a gauge level. */
void BlackWarGreymon_spawnSpecial3Hitbox(Fighter *this, Vec3 *velocity, s32 chargeFrames) {
    Entity *child = allocEntityMemory(0xD4);

    if (child != NULL) {
        BlackWarGreymonSpecial3Hitbox_init(entityOperatorNewAt(0xD4, child), this, velocity, chargeFrames, 0x200);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0x11B);
    this->invulnerableFrames = 10;
    Fighter_addGauge(this, -0x10000);
}

/* The special move 2's effect's draw: draws the entity's 8 band segments, each between its two
 * points and the second point of the step after, with the 32 by 32 picture at (0xE0, 0xC0), black at the start and
 * shade at the end, semi-transparent. In state 6 (loading / result screen) its colors and tpage change. */
void BlackWarGreymonSpecial2Effect_draw(WarGreymonSpecial2Effect *this, Camera *camera) {
    PolyGT4Shape shape;
    u_long *ot;
    s32 shift;
    u8 *packet;
    s32 i;
    s32 next;
    s32 after;
    s32 vramY;
    s32 shade;

    setModelMatrix(&this->matrix);
    ot = camera->ot.slots;
    shift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    shape.u0 = shape.u2 = 0xE0;
    shape.u1 = shape.u3 = 0xFF;
    shape.v0 = shape.v1 = 0xC0;
    shape.v2 = shape.v3 = 0xDF;
    shape.colors[0] = shape.colors[1] = 0;
    shape.flags = 0xA;
    shade = this->shade;
    vramY = this->vramY;
    shape.colors[2] = shape.colors[3] = shade | (shade << 8) | ((shade >> 1) << 16);
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.tpage = ((((vramY & 0x100) >> 4) | 0x47) | ((vramY & 0x200) << 2));
    if (GAME_STATE.arena == 6) {
        shape.colors[2] = shape.colors[3] = (shade >> 2) | ((shade >> 2) << 8) | (shade << 16);
        shape.tpage = ((((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2));
        shape.flags = 9;
    }
    for (i = 0; i < 8; i++) {
        next = i + 1;
        after = i + 2;
        if (next >= 8) {
            next -= 8;
        }
        if (after >= 8) {
            after -= 8;
        }
        shape.corners[0] = &this->band[i][0];
        shape.corners[1] = &this->band[next][0];
        shape.corners[2] = &this->band[next][1];
        shape.corners[3] = &this->band[after][1];
        packet = buildPolyGT4(&shape, packet, ot, shift);
    }
    PRIM_BUFFER_FREE = packet;
}

extern const VtableEntry BLACKWARGREYMON_SPECIAL3_HITBOX_HIT_VTABLE[];
extern const WarGreymonSpecial3HitboxVtableData BLACKWARGREYMON_SPECIAL3_HITBOX_VTABLE;

/* Constructs the special move 3's hitbox (and BLACKWARGREYMON_SPECIAL3_HITBOX_HIT_VTABLE for its base at 0x18) on
 * the special move 3's hitbox's, with 0x5B05333 and 0 in its base's 0x8 and 0xC. */
WarGreymonSpecial3Hitbox *BlackWarGreymonSpecial3Hitbox_init(WarGreymonSpecial3Hitbox *this, Fighter *owner,
                                                             Vec3 *velocity, s32 chargeFrames, s32 chargeRadius) {
    WarGreymonSpecial3Hitbox_init(this, owner, velocity, chargeFrames, chargeRadius);
    this->unk18.vtable = BLACKWARGREYMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &BLACKWARGREYMON_SPECIAL3_HITBOX_VTABLE.entries.entity;
    Hit_set(&this->unk18, 0x5B05333, 0);
    return this;
}

/* the special move 3's explosion's colour */
const CVECTOR BLACKWARGREYMON_SPECIAL3_EXPLOSION_COLOR = { 0x9C, 0x1F, 0x3F, 0 };

/* The special move 3's hitbox's explosion: adds the explosion and a ParticleBurst at 0xA4 as siblings, then plays
 * sound 0x11C. */
void BlackWarGreymonSpecial3Hitbox_explode(WarGreymonSpecial3Hitbox *this, s32 fighter) {
    Entity *child = allocEntityMemory(0xE0);

    if (child != NULL) {
        WarGreymonSpecial3Explosion_init(entityOperatorNewAt(0xE0, child), fighter, &this->unkA4, 0x5DB0A666, 0x500,
                                         &BLACKWARGREYMON_SPECIAL3_EXPLOSION_COLOR);
    }
    entityAddSibling(&this->entity, child);
    child = allocEntityMemory(0x3C);
    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 3, &this->unkA4, 0xC0, 0xC0, 0x30, 0x808080);
    }
    entityAddSibling(&this->entity, child);
    soundControlPlaySound(&SOUND_CONTROL, 0x11C, 0);
}

/* the hitbox's square, -0x1000 to 0x1000 in x and y: four SVECTORs, each two words (x | y << 16, then 0), copied a
 * word at a time */
const AlignedSV4 BLACKWARGREYMON_SPECIAL3_HITBOX_CORNERS = {
    { 0xF000F000, 0, 0xF0001000, 0, 0x1000F000, 0, 0x10001000, 0 },
};

void BlackWarGreymonSpecial3Hitbox_draw(WarGreymonSpecial3Hitbox *this, Camera *camera) {
    MATRIX matrix;
    MATRIX *m = &matrix;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    PolyFT4Shape *s;
    s32 new_var;
    u8 *packet;
    u_long *ot;
    s32 shift;
    s32 vramY;
    s32 fade;

    packet = PRIM_BUFFER_FREE;
    matrix = camera->view->rotation;
    setTranslation(matrix.t, (Vec3 *)&this->unk84);
    ot = camera->ot.slots;
    new_var = ~3;
    shift = camera->zShift;
    matrixRotateZ(m, this->unkBC);
    matrixScale(m, this->unkB4, this->unkB4, this->unkB4);
    setModelMatrix(m);

    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    *(AlignedSV4 *)corners = BLACKWARGREYMON_SPECIAL3_HITBOX_CORNERS;

    vramY = this->vramY;
    shape.flags = 9;
    shape.tpage = ((((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2));
    s = &shape;

    if (this->unkC0 < 0x80) {
        fade = 0x80 - this->unkC0;
        shape.color = fade | (fade << 8) | (fade << 16);
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xC0;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xDF;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xC0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xDF;
        shape.clut = getClut(0x1C0, vramY + 0xFB);
        packet = buildPolyFT4(s, packet, ot, shift);
    }

    fade = this->unkC0;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xBF;
    shape.clut = getClut(0x1C0, vramY + 0xFC);
    corners[2].vy = corners[3].vy = 0;
    corners[1].vx = corners[3].vx = 0;
    shape.color = fade | (fade << 8) | (fade << 16);
    packet = buildPolyFT4(s, packet, ot, shift);

    corners[0].vx = corners[2].vx = 0x1000;
    packet = buildPolyFT4(s, packet, ot, shift);

    corners[0].vy = corners[1].vy = 0x1000;
    packet = buildPolyFT4(s, packet, ot, shift);

    corners[0].vx = corners[2].vx = -0x1000;
    packet = buildPolyFT4(s, packet, ot, shift);

    shape.clut = getClut(0x1C0, vramY + 0xFD);
    shape.tpage = ((((vramY & 0x100) >> 4) | 0x47) | ((vramY & 0x200) << 2));
    shape.flags = (shape.flags & new_var) | 0xA;

    packet = buildPolyFT4(s, packet, ot, shift);

    corners[0].vy = corners[1].vy = -0x1000;
    packet = buildPolyFT4(s, packet, ot, shift);

    corners[0].vx = corners[2].vx = 0x1000;
    packet = buildPolyFT4(s, packet, ot, shift);

    corners[0].vy = corners[1].vy = 0x1000;
    packet = buildPolyFT4(s, packet, ot, shift);

    PRIM_BUFFER_FREE = packet;
}

/* BlackWarGreymon's destructor. */
void BlackWarGreymon_destroy(Entity *this, s32 flags) {
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2's effect's destructor, which BlackWarGreymon_spawnSpecial2Effect and
 * BlackWarGreymonSpecial2Effect_init install. */
void BlackWarGreymonSpecial2Effect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs the special move 2's effect, which derives from WarGreymon's. */
Entity *BlackWarGreymonSpecial2Effect_init(Entity *this, Fighter *arg) {
    WarGreymonSpecial2Effect_init(this, arg);
    this->vtable = &BLACKWARGREYMON_SPECIAL2_EFFECT_VTABLE.entries;
    return this;
}

/* A copy of the destructor of the UnkPartsEntity38 class of vtables WARGREYMON_SPECIAL3_HITBOX_VTABLE and
 * WARGREYMON_SPECIAL3_HITBOX_HIT_VTABLE, which WarGreymonSpecial3Hitbox_init installs: game has 2 identical ones. */
void BlackWarGreymonSpecial3Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = WARGREYMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &WARGREYMON_SPECIAL3_HITBOX_VTABLE;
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

const VtableEntry BLACKWARGREYMON_SPECIAL3_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, WarGreymonSpecial3Hitbox_hit),
    VTABLE_ENTRY(-0x18, BlackWarGreymonSpecial3Hitbox_destroy),
    VTABLE_END,
};

const WarGreymonSpecial3HitboxVtableData BLACKWARGREYMON_SPECIAL3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, WarGreymonSpecial3Hitbox_tick),
            VTABLE_ENTRY(0, BlackWarGreymonSpecial3Hitbox_draw),
            VTABLE_ENTRY(0, BlackWarGreymonSpecial3Hitbox_destroy),
        },
        VTABLE_ENTRY(0, BlackWarGreymonSpecial3Hitbox_explode),
    },
    VTABLE_END,
};

const EntityVtableData BLACKWARGREYMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, WarGreymonSpecial2Effect_tick),
        VTABLE_ENTRY(0, BlackWarGreymonSpecial2Effect_draw),
        VTABLE_ENTRY(0, BlackWarGreymonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const WarGreymonVtableData BLACKWARGREYMON_VTABLE VTABLE_ALIGN = {
    {
        {
            {
                VTABLE_START(0),
                VTABLE_ENTRY(0, Fighter_tick),
                VTABLE_ENTRY(0, Fighter_draw),
                VTABLE_ENTRY(0, BlackWarGreymon_destroy),
            },
            VTABLE_ENTRY(0, WarGreymon_endMove),
            VTABLE_ENTRY(0, Fighter_hitOpponent),
            VTABLE_ENTRY(0, BlackWarGreymon_handleInput),
            VTABLE_ENTRY(0, BlackWarGreymon_intro),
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
            VTABLE_ENTRY(0, WarGreymon_attack2),
            VTABLE_ENTRY(0, WarGreymon_attack3),
            VTABLE_ENTRY(0, WarGreymon_upAttack),
            VTABLE_ENTRY(0, WarGreymon_dashAttack),
            VTABLE_ENTRY(0, Fighter_crouchAttack),
            VTABLE_ENTRY(0, BlackWarGreymon_throw),
            VTABLE_ENTRY(0, WarGreymon_special1),
            VTABLE_ENTRY(0, WarGreymon_special2),
            VTABLE_ENTRY(0, BlackWarGreymon_special3),
            VTABLE_ENTRY(0, WarGreymon_airSpecial3),
            VTABLE_ENTRY(0, Fighter_airAttack),
            VTABLE_ENTRY(0, WarGreymon_airUpAttack),
            VTABLE_ENTRY(0, WarGreymon_airSideAttack),
            VTABLE_ENTRY(0, Fighter_airSpecial1),
            VTABLE_ENTRY(0, WarGreymon_airSpecial2),
        },
        VTABLE_ENTRY(0, BlackWarGreymon_spawnSpecial2Effect),
        VTABLE_ENTRY(0, BlackWarGreymon_spawnSpecial3Hitbox),
    },
    VTABLE_END,
};
