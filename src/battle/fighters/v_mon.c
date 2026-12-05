/* VMon (CHARACTER_V_MON): the fighter createFighter builds for it (a plain Fighter), its moves, and the entities they
 * spawn: the special move 1's effect and the special move 2's effect. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"
#include "gte.h"

struct VMonSpecial2Effect *VMonSpecial2Effect_init(struct VMonSpecial2Effect *this, Fighter *fighter, Vec3 *position,
                                                   Fight *fight);
struct VMonSpecial1Effect *VMonSpecial1Effect_init(struct VMonSpecial1Effect *this, Fighter *fighter, VECTOR *pos,
                                                   Fight *fight);
void VMon_spawnSpecial1Effect(Fighter *this, s32 arg);
void VMon_spawnSpecial2Effect(Fighter *this);
extern const FaceEntry V_MON_FACES[];
extern const EntityVtableData V_MON_SPECIAL2_EFFECT_VTABLE;
extern const EntityVtableData V_MON_SPECIAL1_EFFECT_VTABLE;
extern const FighterVtableData V_MON_VTABLE;
VECTOR D_800D348C = { 0, 0, 0, 0x1000 };

/* Builds VMon: a Fighter with its own vtable and faces. */
Fighter *VMon_init(Fighter *this) {
    Fighter_init(this);
    this->entity.vtable = &V_MON_VTABLE.entries.entity;
    Fighter_setFaceTable(this, V_MON_FACES);
    return this;
}

/* VMon's destructor. */
void VMon_destroy(Entity *this, s32 flags) {
    this->vtable = &V_MON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Ends a move: the z rotation and its target back to 0. */
void VMon_endMove(Fighter *this) {
    this->targetRotation.vz = 0;
    this->rotation.vz = 0;
}

/* Attack 1: Fighter's; frame 3 a push forward of 0x2AA8 times the mass (16.16); from frame 4 the force brakes a quarter
 * of the horizontal velocity. */
void VMon_attack1(Fighter *this, s32 frame) {
    Fighter_attack1(this, frame);
    if (frame == 3) {
        s32 push;

        push = ((s64)this->mass * 0x2AA8) >> 16;
        this->force.vx += push * Fighter_getFacing(this);
    }
    if (frame >= 4) {
        this->force.vx += -this->velocity.vx >> 2;
    }
}

/* Attack 2: Fighter's; frame 4 a push forward of 0x38E0 times the mass (16.16); from frame 5 the force brakes a quarter
 * of the horizontal velocity. */
void VMon_attack2(Fighter *this, s32 frame) {
    Fighter_attack2(this, frame);
    if (frame == 4) {
        s32 push;

        push = ((s64)this->mass * 0x38E0) >> 16;
        this->force.vx += push * Fighter_getFacing(this);
    }
    if (frame >= 5) {
        this->force.vx += -this->velocity.vx >> 2;
    }
}

/* Attack 3: at frame 0 its clip, knocked back forward (0x1554) and up (0x5550) by the opponent's mass, damage
 * 0x81881300; at frame 5 lunges forward and down by the attack's lunge times the mass; active frames set its parts. */
void VMon_attack3(Fighter *this, s32 frame) {
    Fighter *opponent = Fighter_getOpponent(this);
    const FighterParams *params;
    const Attack *attack;
    const s32 *lunge;

    Fighter_lockSteering(this);
    params = Fighter_getParams(this);
    attack = &params->attacks[2];
    lunge = &params->attacks[2].lungeX;
    switch (frame) {
    case 0: {
        s32 push;
        s32 drop;

        Fighter_playActionClip(this, FIGHTER_CLIP_ATTACK3, 0, 0, -1);
        push = ((s64)opponent->mass * 0x1554) >> 16;
        push *= Fighter_getFacing(this);
        drop = ((s64)opponent->mass * 0x5550) >> 16;
        this->hitKnockback.vz = 0;
        this->hitDamage = 0x81881300;
        this->hitKnockback.vx = push;
        this->hitKnockback.vy = -drop;
        break;
    }
    case 5: {
        s32 push;

        push = ((s64)params->attacks[2].lungeX * this->mass) >> 16;
        this->force.vx += push * Fighter_getFacing(this);
        this->force.vy -= ((s64)lunge[1] * this->mass) >> 16;
        break;
    }
    }
    if (frame >= attack->firstActiveFrame && frame <= attack->lastActiveFrame) {
        Fighter_setAttackParts(this, attack->parts);
    } else {
        this->attackParts = 0;
    }
}

/* Throw: Fighter's; at frame 0 the opponent is held (26) flinching and both fighters stop; at frame 26, if on the
 * ground and Fighter_findOpponentInCone finds a target, hits the opponent forward and down and spawns a hit spark, else
 * stops. */
void VMon_throw(Fighter *this, s32 frame) {
    Fighter *opponent;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    switch (frame) {
    case 0:
        this->velocity.vx = 0;
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        Fighter_takeHit(opponent, 1, (Vec3 *)&ZERO_VECTOR, 0);
        Fighter_hold(opponent, 26);
        Fighter_setClip(opponent, 13, 0, 0);
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        this->velocity.vz = 0;
        this->velocityPad = 0;
        break;
    case 26: {
        Fighter *target;
        Vec3 push;
        Vec3 pos;
        VECTOR zero;
        HitSpark *spark;

        target = Fighter_findOpponentInCone(this, &AXIS_Z, 0x40000, 0x2AA);
        if (Fighter_isOnGround(this) && target != NULL) {
            push.vx = Fighter_getFacing(this) * 10920;
            push.vy = -0x38E0;
            push.vz = 0;
            Fighter_takeHit(opponent, 0x598C1C80, &push, 2);
            zero.vx = 0;
            zero.vy = 0;
            zero.vz = 0;
            zero.pad = 0;
            Fighter_getPosition(opponent, &pos);
            pos.vy -= 0xC8;
            pos.vz -= 0x100;
            spark = allocEntityMemory(sizeof(HitSpark));
            if (spark != NULL) {
                HitSpark_init(entityOperatorNewAt(sizeof(HitSpark), spark), &pos, &zero, 0x60, 0x808080);
            }
            Fighter_addEntity(this, (Entity *)spark);
        } else {
            Fighter_stopActionClip(this);
        }
        break;
    }
    }
}

/* Special move 1: at frame 0 its clip, a forward push (0x5550) and jump (0x31C4), and the voice; part 2 hits from
 * frame 2 (0x5A81A00, knocking back 0x1C70), the effect at 4, no part from 14; after frame 0, downward velocity is
 * arrested and the horizontal force brakes 1/64 of the velocity. */
void VMon_special1(Fighter *this, s32 frame) {
    Fighter *opponent;

    Fighter_lockSteering(this);
    opponent = Fighter_getOpponent(this);
    switch (frame) {
    case 0: {
        s32 push;
        s32 drop;

        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL1, 0, 0, -1);
        this->velocity.vx = 0;
        push = ((s64)this->mass * 0x5550) >> 16;
        this->force.vx += push * Fighter_getFacing(this);
        drop = ((s64)this->mass * 0x31C4) >> 16;
        this->force.vy -= drop;
        Fighter_setSpecial1Cooldown(this, 28);
        Fighter_playVoice(this, 0xFF);
        break;
    }
    case 2: {
        s32 push;

        Fighter_setAttackParts(this, 2);
        this->hitDamage = 0x5A81A00;
        this->hitKind = 3;
        push = ((s64)opponent->mass * 0x1C70) >> 16;
        this->hitKnockback.vx = push * Fighter_getFacing(this);
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        break;
    }
    case 4:
        VMon_spawnSpecial1Effect(this, 0);
        break;
    case 14:
        this->attackParts = 0;
        break;
    }
    if (frame > 0) {
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
        this->force.vx -= this->velocity.vx >> 6;
    }
}

/* Special move 1 in the air: at frame 0 tilted 0x180 toward the facing, its clip, a push forward and down, hits of kind
 * 3 and the voice; part 2 hits from frame 2 (0x85A81A00), the effect at 4, no part from 17; the force brakes 1/64 of
 * the horizontal velocity after frame 0. */
void VMon_airSpecial1(Fighter *this, s32 frame) {
    s32 push;
    s32 drop;

    Fighter_lockSteering(this);
    switch (frame) {
    case 0:
        if (Fighter_getFacing(this) > 0) {
            this->rotation.vz = this->targetRotation.vz = 0x180;
        } else {
            this->rotation.vz = this->targetRotation.vz = -0x180;
        }
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL1, 0, 0, -1);
        this->velocity.vx = 0;
        push = ((s64)this->mass * 0x4718) >> 16;
        this->force.vx += push * Fighter_getFacing(this);
        /* The match depends on the downward push in its own local, like the forward one. */
        drop = ((s64)this->mass * 0x1C70) >> 16;
        this->force.vy += drop;
        Fighter_setSpecial1Cooldown(this, 28);
        this->hitKind = 3;
        Fighter_playVoice(this, 0xFF);
        break;
    case 2:
        Fighter_setAttackParts(this, 2);
        this->hitDamage = 0x85A81A00;
        break;
    case 4:
        VMon_spawnSpecial1Effect(this, 1);
        break;
    case 17:
        this->attackParts = 0;
        break;
    }
    if (frame > 0) {
        this->force.vx -= this->velocity.vx >> 6;
    }
}

/* Special move 2: at frame 0 its clip, the effect, a forward push (0xE38), sound 7 and the voice; hits of kind 1 at
 * frame 11 (0x5AC0A66, knocking back 0x71C) and kind 2 at 22 (0x85AC0A66, knocking back 0x4718 and dropping 0xE38);
 * stops at 35; while under 35 accelerates forward by 7280; sets attack parts to 12 until the clip is done. */
void VMon_special2(Fighter *this, s32 frame) {
    Fighter *opponent;

    Fighter_lockSteering(this);
    opponent = Fighter_getOpponent(this);
    switch (frame) {
    case 0: {
        s32 push;

        this->velocity.vx = 0;
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL2, 0, 0, -1);
        VMon_spawnSpecial2Effect(this);
        this->hitDamage = 0x5AC0A66;
        push = ((s64)opponent->mass * 0xE38) >> 16;
        push *= Fighter_getFacing(this);
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        this->hitKind = 1;
        this->hitKnockback.vx = push;
        Fighter_playVoice(this, 0x100);
        Fighter_playSound(this, 7);
        break;
    }
    case 11: {
        s32 push;

        this->hitDamage = 0x5AC0A66;
        push = ((s64)opponent->mass * 0x71C) >> 16;
        push *= Fighter_getFacing(this);
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        this->velocity.vx = 0;
        this->hitKind = 1;
        this->hitKnockback.vx = push;
        Fighter_playSound(this, 0);
        break;
    }
    case 22: {
        s32 push;
        s32 drop;

        this->hitDamage = 0x85AC0A66;
        push = ((s64)opponent->mass * 0x4718) >> 16;
        push *= Fighter_getFacing(this);
        drop = ((s64)opponent->mass * 0xE38) >> 16;
        this->hitKnockback.vz = 0;
        this->velocity.vx = 0;
        this->hitKind = 2;
        this->hitKnockback.vx = push;
        this->hitKnockback.vy = -drop;
        Fighter_playSound(this, 0);
        break;
    }
    case 35:
        this->velocity.vx = 0;
        Fighter_stopActionClip(this);
        return;
    }
    if (frame < 35) {
        Fighter_accelerateTo(this, Fighter_getFacing(this) * 7280);
    }
    Fighter_setAttackParts(this, 12);
    if (Fighter_isActionClipDone(this)) {
        this->attackParts = 0;
        Fighter_setSpecial2Cooldown(this, 5);
    }
}

/* Spawns the special move 1's effect at the fighter's point 2 moved by D_800D348C, with arg in the position's pad. */
void VMon_spawnSpecial1Effect(Fighter *this, s32 arg) {
    Fight *fight = Fighter_getScene(this);
    VECTOR pos;
    Entity *child;

    Fighter_getNodePosition(this, &pos, 2, &D_800D348C);
    pos.pad = arg;
    child = allocEntityMemory(0x58);
    if (child != NULL) {
        VMonSpecial1Effect_init(entityOperatorNewAt(0x58, child), this, &pos, fight);
    }
    Fighter_addEntity(this, child);
}

/* Spawns the special move 2's effect at the fighter's position. */
void VMon_spawnSpecial2Effect(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    Vec3 position;
    Entity *child;

    Fighter_getPosition(this, &position);
    child = allocEntityMemory(0x60);
    if (child != NULL) {
        VMonSpecial2Effect_init(entityOperatorNewAt(0x60, child), this, &position, fight);
    }
    Fighter_addEntity(this, child);
}

/* The special move 1's effect: a square of side 0x100 facing the character's way, with the pad of its position
 * vector. */
typedef struct VMonSpecial1Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Fight *fight;
    /* 0x20 */ s16 unk20; /* the pad of the position (VMon_spawnSpecial1Effect's arg) */
    /* 0x22 */ u16 vramY; /* Fighter_getVramY of the character */
    /* 0x24 */ s16 unk24; /* minus the character's facing */
    /* 0x26 */ u16 frames;
    /* 0x28 */ SVECTOR corners[4];
    /* 0x48 */ VECTOR position; /* the character's point 2 (Fighter_getNodePosition) */
} VMonSpecial1Effect;

/* Builds the special move 1's effect for fighter: a square from (-0x80, -0x80) to (0x80, 0x80) at z -0x80. */
VMonSpecial1Effect *VMonSpecial1Effect_init(VMonSpecial1Effect *this, Fighter *fighter, VECTOR *pos, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &V_MON_SPECIAL1_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->fight = fight;
    this->frames = 0;
    this->vramY = Fighter_getVramY(this->fighter);
    this->unk24 = -Fighter_getFacing(this->fighter);
    this->unk20 = pos->pad;
    /* The match depends on these chained assignments, as in st07's BonusThrower_init. */
    this->corners[0].vx = this->corners[2].vx = -0x80;
    this->corners[1].vx = this->corners[3].vx = 0x80;
    this->corners[0].vy = this->corners[1].vy = -0x80;
    this->corners[2].vy = this->corners[3].vy = 0x80;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = -0x80;
    return this;
}

/* The special move 1 effect's destructor. */
void VMonSpecial1Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &V_MON_SPECIAL1_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

VECTOR D_800D349C = { 0, 0, 0, 0x1000 };

/* The tick of VMonSpecial1Effect_init's entity: puts it at the character's point 2 moved by D_800D349C, and deletes
 * it after 11 frames. The match depends on the unit's -fno-cse-follow-jumps (Makefile): the else block reloads 0x26. */
void VMonSpecial1Effect_tick(VMonSpecial1Effect *this) {
    Fighter_getNodePosition(this->fighter, &this->position, 2, &D_800D349C);
    if (this->frames > 10) {
        entityDelete(&this->entity);
    } else {
        this->frames++;
    }
}

/* Copies v into a matrix's translation, the three words read before any is stored. */
static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 1's effect: four copies of the 32 by 32 picture at (0x40 + (frames & 3) * 32, 0) of the
 * texture page at (0x1C0, vramY), mirrored by the facing, each 64 further along x than the last and 32 darker, turned
 * by unk24 * 512 when unk20 is set, semi-transparent, with buildPolyFT4.
 * The match depends on the view matrix in a local, with shape.flags and the GTE load in a do { } while (0) block
 * (without it, the scratchpad base and &corners[0] swap $a2/$a3), and on the matrix pointer assigned in the loop. */
void VMonSpecial1Effect_draw(VMonSpecial1Effect *this, Camera *camera) {
    MATRIX *view = SCRATCH_VIEW_MATRIX;
    MatrixWords m;
    MATRIX *mat;
    Vec3 pos;
    PolyFT4Shape shape;
    s32 frame;
    u8 u;
    u8 c;
    s32 i;

    do {
        shape.flags = 0;
        gte_loadRotTrans(view);
    } while (0);
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    frame = this->frames;
    u = ((frame & 3) << 5) + 0x40;
    if (this->unk24 < 0) {
        UV_BYTES(shape.uv0)[0] = u;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[0] = u + 0x1F;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = u;
        UV_BYTES(shape.uv2)[1] = 0x1F;
        UV_BYTES(shape.uv3)[0] = u + 0x1F;
        UV_BYTES(shape.uv3)[1] = 0x1F;
    } else {
        UV_BYTES(shape.uv0)[0] = u + 0x1F;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[0] = u;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = u + 0x1F;
        UV_BYTES(shape.uv2)[1] = 0x1F;
        UV_BYTES(shape.uv3)[0] = u;
        UV_BYTES(shape.uv3)[1] = 0x1F;
    }
    shape.tpage = getTPage(0, 3, 0x1C0, this->vramY);
    shape.clut = getClut(0x1C0, this->vramY + 0x7E);
    shape.flags |= SPRITE_SEMI_TRANS | 3;
    for (i = 0; i < 4; i++) {
        mat = &m.m;
        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.m.t[0] = 0;
        m.m.t[1] = 0;
        m.m.t[2] = 0;
        pos.vx = this->position.vx + (i << 6) * this->unk24;
        pos.vy = this->position.vy;
        pos.vz = this->position.vz;
        c = 0x80 - (i << 5);
        if (this->unk20 != 0) {
            matrixRotateZ(mat, -(this->unk24 << 9));
        }
        setTranslation(m.m.t, &pos);
        setModelMatrix(mat);
        shape.color = c | (c << 8) | (c << 16);
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* The special move 2's effect: a flat square of side 0x140 facing the character's way, at a position. */
typedef struct VMonSpecial2Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Fight *fight;
    /* 0x20 */ u16 vramY; /* Fighter_getVramY of the character */
    /* 0x22 */ s16 unk22; /* minus the character's facing */
    /* 0x24 */ u16 frames; /* counts the frames of VMonSpecial2Effect_tick */
    /* 0x26 */ u8 unk26[0x28 - 0x26];
    /* 0x28 */ SVECTOR corners[4];
    /* 0x48 */ u8 unk48; /* eases up to 0x80, then fades out (VMonSpecial2Effect_tick) */
    /* 0x4A */ u16 phase; /* VMonSpecial2Effect_tick's step: fade in, hold, fade out, delete */
    /* 0x4C */ u16 holdFrames; /* the frames of the hold step */
    /* 0x50 */ Vec3 position;
} VMonSpecial2Effect;

/* Builds the special move 2's effect for fighter: a square from (-0xA0, -0xA0) to (0xA0, 0xA0) at z 0, at position
 * raised by 0x80. */
VMonSpecial2Effect *VMonSpecial2Effect_init(VMonSpecial2Effect *this, Fighter *fighter, Vec3 *position, Fight *fight) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &V_MON_SPECIAL2_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->fight = fight;
    this->frames = 0;
    this->vramY = Fighter_getVramY(this->fighter);
    this->unk22 = -Fighter_getFacing(this->fighter);
    x = position->vx;
    y = position->vy - 0x80;
    z = position->vz;
    this->unk48 = 0;
    this->phase = 0;
    this->holdFrames = 0;
    /* The match depends on these chained assignments, as in st07's BonusThrower_init. */
    this->corners[0].vx = this->corners[2].vx = -0xA0;
    this->corners[1].vx = this->corners[3].vx = 0xA0;
    this->corners[0].vy = this->corners[1].vy = -0xA0;
    this->corners[2].vy = this->corners[3].vy = 0xA0;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = 0;
    /* The match depends on storing vy last. */
    this->position.vx = x;
    this->position.vz = z;
    this->position.vy = y;
    return this;
}

/* The special move 2 effect's destructor. */
void VMonSpecial2Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &V_MON_SPECIAL2_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The tick of VMonSpecial2Effect_init's entity: follows the character (Fighter_getPosition) 0x80 higher, fades in to
 * 0x80, holds 22 frames, fades out and deletes itself; it also goes when the character's state ends. */
void VMonSpecial2Effect_tick(VMonSpecial2Effect *this) {
    s32 state;

    Fighter_getPosition(this->fighter, &this->position);
    this->position.vy -= 0x80;
    switch (this->phase) {
    case 0:
        this->unk48 += (0x84 - this->unk48) >> 2;
        if (this->unk48 < 0x80) {
            break;
        }
        this->holdFrames = 0;
        this->phase++;
    case 1:
        if (++this->holdFrames < 22) {
            break;
        }
        this->phase++;
    case 2:
        this->unk48 -= this->unk48 >> 2;
        if (this->unk48 >= 5) {
            break;
        }
        this->phase++;
    case 3:
        entityDelete(&this->entity);
        return;
    }
    state = Fighter_getBodyState(this->fighter)->state;
    if (Fighter_isAttackIdle(this->fighter) || state == 0x13) {
        entityDelete(&this->entity);
        return;
    }
    this->frames++;
}

/* Draws the special move 2's effect: its square (side 0x140) at the effect's position, turned in its plane by 64 (a
 * sixty-fourth of a turn) a frame, the way opposite the character's facing, in a grey of the brightness,
 * semi-transparent, with the 64 by 64 picture mirrored every other frame. */
void VMonSpecial2Effect_draw(VMonSpecial2Effect *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    Vec3 *position;
    MATRIX *matrix;
    s32 brightness;
    u8 *packet;

    shape.flags = 0;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    matrix = &m.m;
    if (this->unk22 < 0) {
        matrixSetRotationZ(matrix, this->frames << 6);
    } else {
        matrixSetRotationZ(matrix, -(this->frames << 6));
    }
    position = &this->position;
    m.m.t[0] = position->vx;
    m.m.t[1] = position->vy;
    m.m.t[2] = position->vz;
    setModelMatrix(matrix);
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    if ((this->frames ^ 1) & 1) {
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv0)[0] = 0;
        UV_BYTES(shape.uv1)[0] = 0x3F;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv2)[1] = 0x3F;
        UV_BYTES(shape.uv3)[1] = UV_BYTES(shape.uv3)[0] = 0x3F;
    } else {
        UV_BYTES(shape.uv0)[0] = 0x3F;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[1] = UV_BYTES(shape.uv1)[0] = 0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv2)[0] = 0x3F;
        UV_BYTES(shape.uv3)[0] = 0;
        UV_BYTES(shape.uv3)[1] = 0x3F;
    }
    packet = PRIM_BUFFER_FREE;
    shape.tpage = getTPage(0, 3, 0x1C0, (u32)this->vramY);
    shape.clut = getClut(0x1C0, (u32)this->vramY + 0x7F);
    shape.flags |= 0xB;
    brightness = this->unk48;
    shape.color = brightness | (brightness << 8) | (brightness << 16);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, camera->ot.slots, camera->zShift);
}

/* V-mon's faces (Fighter_setFace): for each, the frame buffer rectangles it copies and where to. */
const RECT D_8006C284 = { 0x140, 0x84, 12, 40 };
const RECT D_8006C28C = { 0x170, 0xEB, 16, 1 };
const RECT D_8006C294 = { 0x146, 0xAC, 6, 40 };
const RECT D_8006C29C = { 0x170, 0xF0, 16, 1 };
const RECT D_8006C2A4 = { 0x15F, 0x20, 12, 40 };
const RECT D_8006C2AC = { 0x170, 0xD4, 16, 1 };
const RECT D_8006C2B4 = { 0x159, 0x48, 6, 40 };
const RECT D_8006C2BC = { 0x170, 0xD3, 16, 1 };
const RECT D_8006C2C4 = { 0x153, 0x20, 12, 40 };
const RECT D_8006C2CC = { 0x170, 0xD6, 16, 1 };
const RECT D_8006C2D4 = { 0x153, 0x48, 6, 40 };
const RECT D_8006C2DC = { 0x170, 0xD5, 16, 1 };
const FaceMove D_8006C2E4[] = {
    { &D_8006C284, &D_8006C2A4 },
    { &D_8006C28C, &D_8006C2AC },
    { &D_8006C294, &D_8006C2B4 },
    { &D_8006C29C, &D_8006C2BC },
};
const FaceMove D_8006C304[] = {
    { &D_8006C284, &D_8006C2C4 },
    { &D_8006C28C, &D_8006C2CC },
    { &D_8006C294, &D_8006C2D4 },
    { &D_8006C29C, &D_8006C2DC },
};
const FaceEntry V_MON_FACES[] = { { D_8006C2E4, 4 }, { D_8006C304, 4 } };
const EntityVtableData V_MON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, VMonSpecial2Effect_tick),
        VTABLE_ENTRY(0, VMonSpecial2Effect_draw),
        VTABLE_ENTRY(0, VMonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData V_MON_SPECIAL1_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, VMonSpecial1Effect_tick),
        VTABLE_ENTRY(0, VMonSpecial1Effect_draw),
        VTABLE_ENTRY(0, VMonSpecial1Effect_destroy),
    },
    VTABLE_END,
};

const FighterVtableData V_MON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, VMon_destroy),
        },
        VTABLE_ENTRY(0, VMon_endMove),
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
        VTABLE_ENTRY(0, VMon_attack1),
        VTABLE_ENTRY(0, VMon_attack2),
        VTABLE_ENTRY(0, VMon_attack3),
        VTABLE_ENTRY(0, Fighter_upAttack),
        VTABLE_ENTRY(0, Fighter_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, VMon_throw),
        VTABLE_ENTRY(0, VMon_special1),
        VTABLE_ENTRY(0, VMon_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, VMon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
