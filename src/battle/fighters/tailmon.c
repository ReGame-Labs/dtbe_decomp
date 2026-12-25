/* Tailmon (CHARACTER_TAILMON): the fighter createFighter builds for it, its moves, and the entities they spawn: the
 * special move 1's hitbox and effect, and the special move 2's effect. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"
#include "engine/sound/sound_control.h"

struct TailmonSpecial1Effect *TailmonSpecial1Effect_init(struct TailmonSpecial1Effect *this, Fighter *fighter,
                                                         Fight *fight, VECTOR *position);
Entity *TailmonSpecial1Hitbox_init(Entity *this, Fighter *fighter, Vec3 *position, Vec3 *velocity, Fight *fight);
extern const FaceEntry TAILMON_FACES[];
extern const EntityVtableData TAILMON_SPECIAL2_EFFECT_VTABLE;
extern const EntityVtableData TAILMON_SPECIAL1_EFFECT_VTABLE;
extern const FighterVtableData TAILMON_VTABLE;

/* The special move 1's hitbox: it flies forward with a sound, which its destructor stops. */
typedef struct TailmonSpecial1Hitbox {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Hit unk18;
    /* 0x034 */ u8 unk34[0x38 - 0x34];
    /* 0x038 */ CollisionSphere unk38;
    /* 0x080 */ Fighter *fighter;
    /* 0x084 */ Fight *fight;
    /* 0x088 */ u16 vramY;
    /* 0x08A */ u16 unk8A;
    /* 0x08C */ u16 trailCount;
    /* 0x08E */ u8 trailColors[5];
    /* 0x093 */ u8 pad93;
    /* 0x094 */ u16 trailKinds[5];
    /* 0x09E */ u8 pad9E[2];
    /* 0x0A0 */ s32 unkA0[5];
    /* 0x0B4 */ s32 trailScales[5];
    /* 0x0C8 */ VECTOR trails[5];
    /* 0x118 */ Vec3 position;
    /* 0x124 */ u8 unk124[0x128 - 0x124];
    /* 0x128 */ Vec3 velocity;
    /* 0x134 */ u8 unk134[0x138 - 0x134];
    /* 0x138 */ SVECTOR corners[4];
    /* 0x158 */ s32 speed; /* the length of velocity */
    /* 0x15C */ u32 soundHandle; /* Fighter_playSound's (sound 0xF2), which the destructor stops */
} TailmonSpecial1Hitbox;
extern const VtableEntry TAILMON_SPECIAL1_HITBOX_HIT_VTABLE[];
extern const EntityVtableData TAILMON_SPECIAL1_HITBOX_VTABLE;
VECTOR D_800D345C = { 0, -70, 40, 0x1000 };

/* Builds Tailmon: a Fighter with its own vtable and faces, 0x4A4 0. */
Tailmon *Tailmon_init(Tailmon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &TAILMON_VTABLE.entries.entity;
    Fighter_setFaceTable(&this->base, TAILMON_FACES);
    this->unk4A4 = 0;
    return this;
}

/* Tailmon's destructor. */
void Tailmon_destroy(Entity *this, s32 flags) {
    this->vtable = &TAILMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Ends a move: clears 0x4A4. */
void Tailmon_endMove(Tailmon *this) {
    this->unk4A4 = 0;
}

/* Dash attack: Fighter's, with dust (Fighter_spawnDust(1, 80, 8)) at frame 0. */
void Tailmon_dashAttack(Fighter *this, s32 frame) {
    Fighter_dashAttack(this, frame);
    if (frame == 0) {
        Fighter_spawnDust(this, 1, 80, 8);
    }
}

/* Throw: Fighter's; at frame 0 the opponent is held (14) flinching, both fighters stop and the opponent takes a hit;
 * parts are set to 12; at frame 14, if on the ground and Fighter_findOpponentInCone finds a target, hits the opponent
 * forward and down, else stops; every 4 frames spawns a hit spark and sound 0; when the clip is done, clears the attack
 * parts. */
void Tailmon_throw(Fighter *this, s32 frame) {
    Fighter *opponent;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    if (frame == 0) {
        Fighter_hold(opponent, 14);
        Fighter_setClip(opponent, 13, 0, 0);
        Fighter_takeHit(opponent, 1, (Vec3 *)&ZERO_VECTOR, 0);
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        this->velocity.vz = 0;
        this->velocityPad = 0;
    }
    Fighter_setAttackParts(this, 12);
    if (frame == 14) {
        Fighter *target;
        Vec3 velocity;

        target = Fighter_findOpponentInCone(this, &AXIS_Z, 0x40000, 0x2AA);
        if (Fighter_isOnGround(this) && target != NULL) {
            velocity.vx = (s16)Fighter_getFacing(this) * 10920;
            velocity.vy = -0x38E0;
            velocity.vz = 0;
            Fighter_takeHit(opponent, 0x5A8C1F40, &velocity, 2);
        } else {
            Fighter_stopActionClip(this);
            return;
        }
    }
    if ((frame & 3) == 0) {
        HitSpark *spark;
        Vec3 pos;

        Fighter_getTopPosition(opponent, &pos);
        pos.vz -= 0x80;
        spark = allocEntityMemory(sizeof(HitSpark));
        if (spark != NULL) {
            HitSpark_init(entityOperatorNewAt(sizeof(HitSpark), spark), &pos, (VECTOR *)&ZERO_VECTOR, 0x60, 0x808080);
        }
        Fighter_addEntity(this, (Entity *)spark);
        Fighter_playSound(this, 0);
    }
    if (Fighter_isActionClipDone(this)) {
        this->attackParts = 0;
    }
}

void Tailmon_spawnSpecial1Hitbox(Fighter *this);
void Tailmon_spawnSpecial1Effect(Fighter *this);
void Tailmon_spawnSpecial2Effect(Fighter *this);
s32 Fighter_isInvulnerable(Fighter *this);

/* Special move 1: frame 0 its clip, the effect and the voice; frame 5 the hitbox and
 * Fighter_setSpecial1Cooldown(0x19). */
void Tailmon_special1(Fighter *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL1, 0, 0, -1);
        Tailmon_spawnSpecial1Effect(this);
        Fighter_playVoice(this, 0xF5);
        break;
    case 5:
        Tailmon_spawnSpecial1Hitbox(this);
        Fighter_setSpecial1Cooldown(this, 0x19);
        break;
    }
}

void Tailmon_special2(Fighter *this, s32 frame) {
    Fighter *opponent;
    s16 facing;
    Vec3 knockback;
    Vec3 opponentPosition;
    Vec3 position;
    Vec3 difference;
    Vec3 force;
    Vec3 point;

    opponent = Fighter_getOpponent(this);
    Fighter_lockSteering(this);
    facing = Fighter_getFacing(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_DASH, 0, 0, -1);
        Fighter_playSound(this, 7);
        this->velocity.vx = 0;
        ((Tailmon *)this)->unk4A4 = 0;
        Fighter_setSpecial2Cooldown(this, 0x19);
    }

    {
        s32 state = ((Tailmon *)this)->unk4A4;

        if (state == 0) {
            Fighter_getPosition(this, &position);
            Fighter_getPosition(opponent, &opponentPosition);
            difference.vx = position.vx - opponentPosition.vx;
            difference.vy = position.vy - opponentPosition.vy;
            difference.vz = position.vz - opponentPosition.vz;
            Fighter_accelerateTo(this, Fighter_getFacing(this) * 0x38E0);
            if (Fighter_getOpponentInReach(this, 0) != NULL) {
                if (!Fighter_isGuarding(opponent) && !Fighter_isInvulnerable(opponent)) {
                    if ((facing > 0 && opponentPosition.vx > position.vx) ||
                        (facing < 0 && opponentPosition.vx < position.vx)) {
                        this->velocity.vx = 0;
                        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL2, 0, 0, -1);
                        Fighter_takeHit(opponent, 1, (Vec3 *)&ZERO_VECTOR, 0);
                        ((Tailmon *)this)->unk4A4 = 1;
                        Fighter_setSpecial2Cooldown(this, 0x2A);
                        Fighter_playVoice(this, 0xF6);
                        this->velocity.vx = 0;
                    }
                } else {
                    if (!Fighter_isInvulnerable(opponent)) {
                        {
                            s32 fx = Fighter_getFacing(this) * 0x71C;
                            s32 fy = -0x1C70;

                            force.vx = fx;
                            force.vy = fy;
                            force.vz = 0;
                            opponent->force.vx = fx;
                            opponent->force.vy = fy;
                            opponent->force.vz = 0;
                            Fighter_getTopPosition(opponent, &point);
                        }
                        force.vx = -(Fighter_getFacing(this) * 0xE38);
                        force.vy = -0x238C;
                        force.vz = 0;
                        this->force = force;
                        this->velocity.vx = 0;
                        this->velocity.vy = 0;
                        this->velocity.vz = 0;
                        this->velocityPad = 0;
                    }
                    entityAddSibling(&this->entity, createHitSpark((Entity *)opponent, &this->velocity, 0x60));
                    Fighter_setSpecial2Cooldown(this, 0x19);
                    Fighter_stopActionClip(this);
                    return;
                }
            }
        } else {
            switch (state) {
            case 2: {
                s64 speed = ((s64)this->mass * 0x1C70) >> 16;

                this->velocity.vx = 0;
                this->force.vx += (s32)speed * Fighter_getFacing(this);
                this->force.vy -= ((s64)this->mass * 0x2AA8) >> 16;
                knockback.vx = 0;
                knockback.vy = -0x2AA8;
                knockback.vz = 0;
                Fighter_takeHit(opponent, 1, &knockback, 0);
                this->hitDamage = 0x5AAC0800;
                Fighter_setAttackParts(this, 0xC);
                this->hitKind = 1;
                break;
            }
            case 6: {
                s64 speed = ((s64)this->mass * 0xE38) >> 16;

                this->velocity.vx = 0;
                this->force.vx += (s32)speed * Fighter_getFacing(this);
                this->force.vy -= ((s64)this->mass * 0x2AA8) >> 16;
                knockback.vx = 0;
                knockback.vy = -0x2AA8;
                knockback.vz = 0;
                Fighter_takeHit(opponent, 1, &knockback, 0);
                this->hitDamage = 0x5AAC0800;
                Fighter_setAttackParts(this, 0xC);
                this->hitKind = 1;
                break;
            }
            case 12: {
                s64 speed = ((s64)this->mass * 0x71C) >> 16;

                this->velocity.vx = 0;
                this->force.vx += (s32)speed * Fighter_getFacing(this);
                this->force.vy -= ((s64)this->mass * 0x2AA8) >> 16;
                knockback.vx = Fighter_getFacing(this) * 0xE38;
                knockback.vy = -0x4718;
                knockback.vz = 0;
                Fighter_takeHit(opponent, 1, &knockback, 0);
                this->hitDamage = 0x5AAC0800;
                Fighter_setAttackParts(this, 0xC);
                this->hitKind = 2;
                break;
            }
            case 19:
                this->velocity.vx = 0;
                this->attackParts = 0;
                ((Tailmon *)this)->unk4A4 = 0;
                break;
            }
            if (this->velocity.vx != 0) {
                this->force.vx -= this->velocity.vx >> 4;
            }
            ((Tailmon *)this)->unk4A4++;
        }
    }
    if ((frame & 3) == 0) {
        Tailmon_spawnSpecial2Effect(this);
        Fighter_spawnDust(this, -1, 0x50, 4);
    }
}

/* Special move 1 in the air: frame 0 its clip, the effect and the voice; frame 5 a push back by 0x3000, the hitbox and
 * Fighter_setSpecial1Cooldown(0x19); until frame 14 the force brakes a sixteenth of the horizontal velocity and all of
 * a fall. */
void Tailmon_airSpecial1(Fighter *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL1, 2, 0, -1);
        Tailmon_spawnSpecial1Effect(this);
        Fighter_playVoice(this, 0xF5);
        break;
    case 5:
        this->force.vx -= Fighter_getFacing(this) * 0x3000;
        Tailmon_spawnSpecial1Hitbox(this);
        Fighter_setSpecial1Cooldown(this, 0x19);
        break;
    }
    if (frame < 14) {
        this->force.vx -= this->velocity.vx >> 4;
        if (this->velocity.vy > 0) {
            this->force.vy -= this->velocity.vy;
        }
    }
}

struct TailmonSpecial2Effect *TailmonSpecial2Effect_init(struct TailmonSpecial2Effect *this, Fighter *fighter,
                                                         Vec3 *position);

/* Spawns the special move 2's effect 0xF5 behind the fighter. */
void Tailmon_spawnSpecial2Effect(Fighter *this) {
    Vec3 position;
    Entity *child;

    Fighter_getPosition(this, &position);
    if (Fighter_getFacing(this) > 0) {
        position.vx -= 0xF5;
    } else {
        position.vx += 0xF5;
    }
    child = allocEntityMemory(0x34);
    if (child != NULL) {
        TailmonSpecial2Effect_init(entityOperatorNewAt(0x34, child), this, &position);
    }
    Fighter_addEntity(this, child);
}

/* Spawns the special move 1's hitbox 0xB0 above the fighter, flying 48 a frame forward, then
 * Fighter_setSpecial1Cooldown(40). */
void Tailmon_spawnSpecial1Hitbox(Fighter *this) {
    Fight *fight;
    Vec3 position;
    Vec3 velocity;
    Entity *child;

    fight = Fighter_getScene(this);
    Fighter_getPosition(this, &position);
    position.vy -= 0xB0;
    velocity.vx = Fighter_getFacing(this) * 48;
    velocity.vy = 0;
    velocity.vz = 0;
    child = allocEntityMemory(0x160);
    if (child != NULL) {
        TailmonSpecial1Hitbox_init(entityOperatorNewAt(0x160, child), this, &position, &velocity, fight);
    }
    Fighter_addEntity(this, child);
    Fighter_setSpecial1Cooldown(this, 40);
}

/* Spawns the special move 1's effect at the fighter's point 9, moved by D_800D345C. */
void Tailmon_spawnSpecial1Effect(Fighter *this) {
    Fight *fight = Fighter_getScene(this);
    VECTOR position;
    Entity *child;

    Fighter_getNodePosition(this, &position, 9, &D_800D345C);
    child = allocEntityMemory(0x74);
    if (child != NULL) {
        TailmonSpecial1Effect_init(entityOperatorNewAt(0x74, child), this, fight, &position);
    }
    Fighter_addEntity(this, child);
}

Entity *TailmonSpecial1Hitbox_init(Entity *this_, Fighter *fighter, Vec3 *position, Vec3 *velocity, Fight *fight) {
    TailmonSpecial1Hitbox *this = (TailmonSpecial1Hitbox *)this_;
    Hit *hit;
    CollisionSphere *sphere;
    VECTOR knockback;
    s32 vx;
    s32 i;
    s32 *pA0, *pS;
    VECTOR *pT;
    u16 *pK;
    u8 *pC;
    s32 color;

    entityInit(&this->entity, 0x30000);
    hit = &this->unk18;
    Hit_init(hit, fighter, 0x6A81800, velocity, 3);
    this->unk18.vtable = TAILMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &TAILMON_SPECIAL1_HITBOX_VTABLE.entries;
    sphere = &this->unk38;
    CollisionSphere_init(sphere, position, 0, hit);

    vx = velocity->vx << 6;
    knockback.pad = ((VECTOR *)velocity)->pad;
    knockback.vz = 0;
    knockback.vx = vx;
    knockback.vy = -(vx < 0 ? -vx : vx);
    Hit_setKnockback(hit, &knockback);

    this->vramY = Fighter_getVramY(fighter);
    this->corners[0].vx = this->corners[2].vx = -0x40;
    this->corners[1].vx = this->corners[3].vx = 0x40;
    this->fighter = fighter;
    this->fight = fight;
    this->corners[0].vy = this->corners[1].vy = -0x80;
    this->corners[2].vy = this->corners[3].vy = 0x80;
    this->corners[3].vz = 0;
    this->corners[1].vz = 0;
    this->corners[2].vz = 0;
    this->corners[0].vz = 0;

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
    this->speed = vecGetLength((VECTOR *)velocity);
    this->unk8A = 0;
    this->trailCount = 0;
    this->unk38.entity = &this->entity;
    if (Fighter_getSide(this->fighter) == 0) {
        Fight_addSide0Shape(fight, (ListNode *)sphere);
    } else {
        Fight_addSide1Shape(fight, (ListNode *)sphere);
    }

    i = 0;
    pC = this->trailColors;
    pS = this->trailScales;
    pK = this->trailKinds;
    color = 0x40;
    pT = this->trails;
    pA0 = this->unkA0;
    do {
        s32 x, y, z;
        u8 *c;
        *pA0 = 0;
        pA0++;
        c = pC + i;
        x = this->position.vx;
        y = this->position.vy;
        z = this->position.vz;
        i++;
        pT->vx = x;
        pT->vy = y;
        pT->vz = z;
        *c = color;
        *pK = 0;
        *pS = 0;
        pS++;
        pK++;
        color -= 12;
        pT++;
    } while (i < 5);
    this->soundHandle = Fighter_playSound(this->fighter, 0xF2);
    return &this->entity;
}

/* The special move 1 hitbox's destructor: first stops its sound if it plays. */
void TailmonSpecial1Hitbox_destroy(TailmonSpecial1Hitbox *this, s32 flags) {
    ListNode *link;

    this->unk18.vtable = TAILMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &TAILMON_SPECIAL1_HITBOX_VTABLE.entries;
    if (this->soundHandle != 0) {
        stopSound(this->soundHandle);
    }
    this->unk38.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->unk38.node) written out, as in st03's func_800D8D24 */
    link = &this->unk38.link;
    this->unk38.link.next->prev = this->unk38.link.prev;
    link->prev->next = this->unk38.link.next;
    this->unk38.link.next = link;
    this->unk38.link.prev = link;
    this->unk18.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void TailmonSpecial1Hitbox_tick(TailmonSpecial1Hitbox *this) {
    s32 active;
    s32 i;
    u16 *kind;
    VECTOR *trail;
    s32 len;
    s32 v;
    u32 c;
    s32 x, y, z;
    s32 state;
    s32 moving;

    active = 0;
    if ((this->unk8A & 3) == 0) {
        if (++this->trailCount < 6) {
        } else {
            this->trailCount = 5;
        }
    }

    i = 0;
    if (this->trailCount != 0) {
        moving = 1;
        kind = this->trailKinds;
        trail = this->trails;
        do {
            state = *kind;
            if (state == moving) {
                goto move;
            }
            if (state < 2) {
                if (state == 0) {
                    goto first;
                }
                goto next;
            }
            if (state == 2) {
                goto fade;
            }
            goto next;
        first:
            active = 1;
            *kind = active;
        move:
            this->trailScales[i] += 0x100;
            x = trail->vx;
            y = trail->vy;
            z = trail->vz;
            x += this->velocity.vx;
            y += this->velocity.vy;
            z += this->velocity.vz;
            trail->vx = x;
            trail->vy = y;
            trail->vz = z;
            len = this->speed;
            v = this->unkA0[i] + (len < 0 ? -len : len);
            this->unkA0[i] = v;
            active = 1;
            if (v > 0x600) {
                (*kind)++;
            } else {
                goto next;
            }
        fade:
            c = this->trailColors[i];
            c -= c >> 1;
            this->trailColors[i] = c;
            if ((u8)c < 3) {
                this->trailColors[i] = 0;
                (*kind)++;
            }
        next:
            kind++;
            trail++;
        } while (++i < this->trailCount);
    }

    if (this->trailKinds[0] >= 2) {
        this->unk38.flags.word |= 1;
    }
    if (active == 0) {
        entityDelete(&this->entity);
        return;
    }
    this->unk38.position = *(Vec3 *)&this->trails[0];
    this->unk38.radius = this->trailScales[0] >> 5;
    this->unk8A++;
}

/* Fighter_isGuarding of a target, after taking its position (Fighter_getPosition), which is not used. */
static inline s32 func_800B55EC_targetTest(Fighter *target) {
    Vec3 position;

    Fighter_getPosition(target, &position);
    return Fighter_isGuarding(target);
}

/* On a hit: Hit_apply with sum; a hit spark on the fighter it hit when that one guards (Fighter_isGuarding), else a
 * burst of 6 (ParticleBurst_init) at 0xC8; then the hitbox deletes itself. */
void TailmonSpecial1Hitbox_hit(TailmonSpecial1Hitbox *this, CollisionSphere *sum) {
    Entity *target;
    Entity *child;

    Hit_apply(&this->unk18, sum);
    target = getHitFighter(sum);
    /* The match depends on the target test as an inline beside the null test (an if/else, one delete). */
    if (target != NULL && func_800B55EC_targetTest((Fighter *)target)) {
        entityAddSibling(&this->entity, createHitSpark(target, &this->velocity, 0x60));
    } else {
        child = allocEntityMemory(0x3C);
        if (child != NULL) {
            ParticleBurst_init(entityOperatorNewAt(0x3C, child), 3, (Vec3 *)&this->trails[0], this->speed >> 1, 0x60, 6,
                               0x808080);
        }
        entityAddSibling(&this->entity, child);
    }
    entityDelete(&this->entity);
}

/* Copies src to dst as vecCopy does: the three words read before any is stored. */
static inline void copyVec3(Vec3 *dst, Vec3 *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;

    dst->vx = x;
    dst->vy = y;
    dst->vz = z;
}

void TailmonSpecial1Hitbox_draw(TailmonSpecial1Hitbox *this, Camera *camera) {
    MatrixWords m;
    Vec3 pos;
    PolyFT4Shape shape;
    PolyFT4Shape *shp;
    MATRIX *mat;
    s32 i;
    s32 j;
    Camera *cam = camera;

    shape.flags = 0;
    for (i = 0; i < this->trailCount; i++) {
        if (this->trailKinds[i] == 3) {
            continue;
        }
        copyVec3(&pos, (Vec3 *)&this->trails[i]);
        for (j = 0; j < 2; j++) {
            u8 c;
            u16 vramY;
            s32 col;
            s32 color;
            s32 tpage;
            u16 clt;
            s32 vy;
            s32 u0;
            s32 scale;

            mat = &m.m;
            scale = this->trailScales[i] & 0xFFFF;
            pos.vz = (j << 8) - 0x80;
            m.words[1] = 0;
            m.words[3] = 0;
            m.words[0] = scale;
            m.words[2] = scale;
            m.words[4] = scale;
            m.words[5] = pos.vx;
            m.words[6] = pos.vy;
            m.words[7] = pos.vz;
            setModelMatrix(mat);
            shape.corners[0] = &this->corners[0];
            shape.corners[1] = &this->corners[1];
            shape.corners[2] = &this->corners[2];
            shape.corners[3] = &this->corners[3];
            col = this->trailColors[i];
            c = col;
            color = c;
            color |= c << 8;
            color |= c << 16;
            shape.color = color;
            UV_BYTES(shape.uv0)[0] = 0;
            UV_BYTES(shape.uv0)[1] = 0;
            u0 = 0x2F;
            UV_BYTES(shape.uv1)[0] = u0;
            UV_BYTES(shape.uv1)[1] = 0;
            UV_BYTES(shape.uv2)[0] = 0;
            UV_BYTES(shape.uv2)[1] = 0x3F;
            UV_BYTES(shape.uv3)[0] = 0x2F;
            UV_BYTES(shape.uv3)[1] = 0x3F;
            vy = this->vramY;
            vramY = vy;
            tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
            shape.tpage = tpage;
            clt = ((vramY + 0x7F) << 6) | 0x1C;
            shape.clut = clt;
            shape.flags = (shape.flags & ~3) | 9;
            shp = &shape;
            PRIM_BUFFER_FREE = buildPolyFT4(shp, PRIM_BUFFER_FREE, cam->ot.slots, cam->zShift);
        }
    }
}

/* The special move 1's effect, made for a character at a position. */
typedef struct TailmonSpecial1Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Fight *fight;
    /* 0x20 */ u8 unk20;
    /* 0x21 */ u8 unk21;
    /* 0x22 */ s16 vramY;  /* the character's 0x440 (Fighter_getVramY) */
    /* 0x24 */ u16 unk24;
    /* 0x26 */ s16 facing; /* Fighter_getFacing of the character: 1 or -1 */
    /* 0x28 */ u16 unk28;
    /* 0x2A */ u16 unk2A;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ VECTOR position;
    /* 0x44 */ VECTOR start; /* the position it was made at */
    /* 0x54 */ SVECTOR corners[4];
} TailmonSpecial1Effect;

/* Builds the special move 1's effect for fighter and fight at position, with the corners of a 180 by 180 square 16 in
 * front. */
TailmonSpecial1Effect *TailmonSpecial1Effect_init(TailmonSpecial1Effect *this, Fighter *fighter, Fight *fight,
                                                  VECTOR *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &TAILMON_SPECIAL1_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->fight = fight;
    this->facing = Fighter_getFacing(fighter);
    this->unk24 = 0;
    this->unk28 = 0;
    this->unk2A = 0;
    this->unk30 = 0;
    this->unk2C = 0;
    this->unk20 = 0x80;
    this->unk21 = 0x80;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->start.vx = x;
    this->start.vy = y;
    this->start.vz = z;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->vramY = Fighter_getVramY(fighter);
    /* The match depends on these chains: they store from right to left */
    this->corners[0].vy = this->corners[1].vy = this->corners[0].vx = this->corners[2].vx = -90;
    this->corners[2].vy = this->corners[3].vy = this->corners[1].vx = this->corners[3].vx = 90;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = -16;
    return this;
}

/* The special move 1 effect's destructor. */
void TailmonSpecial1Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &TAILMON_SPECIAL1_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

VECTOR D_800D346C[2] = { { 0x80, -70, 40, 0x1000 }, { -0x80, -70, 40, 0x1000 } };

/* Ticks the special move 1's effect. */
void TailmonSpecial1Effect_tick(TailmonSpecial1Effect *this) {
    s32 flag = 0;
    VECTOR *offsets = D_800D346C;
    VECTOR *pos = &this->position;
    s32 i;

    for (i = 1; i >= 0; i--) {
        Fighter_getNodePosition(this->fighter, pos, 9, offsets);
        offsets++;
        pos++;
    }

    switch (this->unk28) {
    case 0:
        this->unk2C += this->unk24 << 8;
        if (this->unk2C < 0x1800) {
            flag = 1;
            break;
        }
        this->unk2C = 0x1800;
        this->unk28++;
    case 1:
        this->unk2C += (0x2016 - this->unk2C) >> 4;
        if (this->unk2C < 0x1C80) {
            flag = 1;
            break;
        }
        this->unk2C = 0x2000;
        this->unk28++;
        flag = 1;
        break;
    case 2:
        break;
    }

    switch (this->unk2A) {
    case 0:
        this->unk30 += this->unk24 << 7;
        if (this->unk30 < 0x1800) {
            flag = 1;
            break;
        }
        this->unk30 = 0x1800;
        this->unk2A++;
    case 1:
        this->unk30 += (0x2004 - this->unk30) >> 2;
        if (this->unk30 < 0x2000) {
            flag = 1;
            break;
        }
        this->unk30 = 0x2000;
        this->unk2A++;
        flag = 1;
        break;
    case 2:
        break;
    }

    if (this->unk2C > 0x1000) {
        this->unk20 = -0x80 - ((this->unk2C - 0x1000) >> 5);
    }
    if (this->unk30 > 0x1000) {
        this->unk21 = -0x80 - ((this->unk30 - 0x1000) >> 5);
    }

    if (!flag) {
        entityDelete(&this->entity);
    } else {
        this->unk24++;
    }
}

static inline void setTranslation(long *t, VECTOR *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 1's effect: two two-layer quads (at position and start) rotated in opposite Z directions. */
void TailmonSpecial1Effect_draw(TailmonSpecial1Effect *this, Camera *camera) {
    MatrixWords m;
    MATRIX *mat = &m.m;
    PolyFT4Shape shape;
    PolyFT4Shape *shp;
    VECTOR *pos;
    s32 i;
    u8 c;
    s32 angle;
    u16 vramY;

    shape.color = 0x202080;
    shape.flags = 9;
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    for (i = 0; i < 2; i++) {
        angle = this->unk2C;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        m.words[1] = 0;
        m.words[3] = 0;
        m.words[0] = (u16)angle;
        m.words[2] = (u16)angle;
        m.words[4] = (u16)angle;
        if (i == 0) {
            matrixRotateZ(mat, angle);
        } else {
            matrixRotateZ(mat, -angle);
        }
        pos = &(&this->position)[i];
        setTranslation(m.m.t, pos);
        setModelMatrix(&m.m);
        vramY = this->vramY;
        UV_BYTES(shape.uv0)[0] = 0xE0;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[0] = 0xFF;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = 0xE0;
        UV_BYTES(shape.uv2)[1] = 0x1F;
        UV_BYTES(shape.uv3)[0] = 0xFF;
        UV_BYTES(shape.uv3)[1] = 0x1F;
        shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
        shape.clut = ((vramY + 0x7D) << 6) | 0x1C;
        c = this->unk20;
        shape.color = (c | ((c >> 1) << 8)) | (c << 16);
        shp = &shape;
        PRIM_BUFFER_FREE = buildPolyFT4(shp, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
        {
            s32 scale = (u16)this->unk30;
            MATRIX *m2 = &m.m;

            m.words[1] = 0;
            m.words[3] = 0;
            m.words[0] = scale;
            m.words[2] = scale;
            m.words[4] = scale;
            setTranslation(m.m.t, pos);
            setModelMatrix(m2);
        }
        vramY = this->vramY;
        UV_BYTES(shape.uv0)[0] = 0xC0;
        UV_BYTES(shape.uv0)[1] = 0;
        UV_BYTES(shape.uv1)[0] = 0xDF;
        UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[0] = 0xC0;
        UV_BYTES(shape.uv2)[1] = 0x1F;
        UV_BYTES(shape.uv3)[0] = 0xDF;
        UV_BYTES(shape.uv3)[1] = 0x1F;
        shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
        shape.clut = ((vramY + 0x7E) << 6) | 0x1C;
        c = this->unk21;
        shape.color = (c | ((c >> 1) << 8)) | (c << 16);
        PRIM_BUFFER_FREE = buildPolyFT4(shp, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);
    }
}

/* The special move 2's effect, made for a character at a position. */
typedef struct TailmonSpecial2Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ u16 age;    /* + 2 a frame; the tick deletes the effect past 0x20 */
    /* 0x1A */ s16 vramY;  /* the character's 0x440 (Fighter_getVramY) */
    /* 0x1C */ s16 facing; /* Fighter_getFacing of the character: 1 or -1 */
    /* 0x1E */ u8 r;       /* the draw's color, 0x80 each at first */
    /* 0x1F */ u8 g;
    /* 0x20 */ u8 b;
    /* 0x21 */ u8 unk21[3];
    /* 0x24 */ Vec3 position;
    /* 0x30 */ s32 unk30;
} TailmonSpecial2Effect;

/* Builds the special move 2's effect for fighter at position. */
TailmonSpecial2Effect *TailmonSpecial2Effect_init(TailmonSpecial2Effect *this, Fighter *fighter, Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &TAILMON_SPECIAL2_EFFECT_VTABLE.entries;
    this->vramY = Fighter_getVramY(fighter);
    this->facing = Fighter_getFacing(fighter);
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->age = 0;
    /* The match depends on this chain: it stores from right to left */
    this->r = this->g = this->b = 0x80;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    return this;
}

/* The special move 2 effect's destructor. */
void TailmonSpecial2Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &TAILMON_SPECIAL2_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Darkens the effect's color as it ages by 2 a frame, then deletes it once its age passes 0x20. */
void TailmonSpecial2Effect_tick(TailmonSpecial2Effect *this) {
    s32 level;
    s32 fade;
    s32 r, g, b;

    level = this->age + 8;
    this->r = 0x80 - level * 2;
    this->g = 0x80 - level * 4;
    this->b = 0x80 - level * 8;
    fade = 0x80 - this->age * 4;
    r = (this->r * fade) >> 7;
    g = (this->g * fade) >> 7;
    b = (this->b * fade) >> 7;
    /* The match depends on the clamps testing >= 0 first (the game branches to the 0 arm placed last) */
    if (r >= 0) {
        if (r > 0xFF) {
            r = 0xFF;
        }
    } else {
        r = 0;
    }
    if (g >= 0) {
        if (g > 0xFF) {
            g = 0xFF;
        }
    } else {
        g = 0;
    }
    if (b >= 0) {
        if (b > 0xFF) {
            b = 0xFF;
        }
    } else {
        b = 0;
    }
    this->r = r;
    this->g = g;
    this->b = b;
    if (this->age > 0x20) {
        entityDelete(&this->entity);
        return;
    }
    this->age += 2;
}

extern const SVECTOR D_8006BE2C[4];

/* Draws the special move 2's effect: the square D_8006BE2C at position, with the texture at vramY + 0x80, mirrored
 * when facing right, in two layers (tpage 0x25 clut 0x14 flags 9, tpage 0x45 clut 0x14 flags 10). */
void TailmonSpecial2Effect_draw(TailmonSpecial2Effect *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    Vec3 *pos;
    s32 x, y, z;
    u16 v;
    u16 vramY;
    void *packet;

    shape.flags = 0;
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
    setModelMatrix(&m.m);

    shape.corners[0] = &D_8006BE2C[0];
    shape.corners[1] = &D_8006BE2C[1];
    shape.corners[2] = &D_8006BE2C[2];
    shape.corners[3] = &D_8006BE2C[3];
    shape.color = this->r | (this->g << 8) | (this->b << 16);

    v = (u16)(this->vramY + 0x80);
    if (this->facing > 0) {
        UV_BYTES(shape.uv0)[0] = 0;
        UV_BYTES(shape.uv0)[1] = v;
        UV_BYTES(shape.uv1)[0] = 0x5F;
        UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv2)[1] = v + 0x3F;
        UV_BYTES(shape.uv3)[0] = 0x5F;
        UV_BYTES(shape.uv3)[1] = v + 0x3F;
    } else {
        UV_BYTES(shape.uv0)[0] = 0x5F;
        UV_BYTES(shape.uv0)[1] = v;
        UV_BYTES(shape.uv1)[0] = 0;
        UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv2)[0] = 0x5F;
        UV_BYTES(shape.uv2)[1] = v + 0x3F;
        UV_BYTES(shape.uv3)[0] = 0;
        UV_BYTES(shape.uv3)[1] = v + 0x3F;
    }

    vramY = this->vramY;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x25) | ((vramY & 0x200) << 2);
    shape.clut = ((vramY + 0xF6) << 6) | 0x14;
    shape.flags = (shape.flags & ~3) | 9;
    packet = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift);

    vramY = this->vramY;
    PRIM_BUFFER_FREE = packet;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x45) | ((vramY & 0x200) << 2);
    shape.clut = ((vramY + 0xF7) << 6) | 0x14;
    shape.flags = (shape.flags & ~3) | 10;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, camera->ot.slots, camera->zShift);
}

/* Tailmon's faces (Fighter_setFace): for each, the frame buffer rectangles it copies and where to. */
const RECT D_8006BDCC = { 0x140, 0x40, 16, 64 };
const RECT D_8006BDD4 = { 0x140, 0xFB, 16, 1 };
const RECT D_8006BDDC = { 0x168, 0x40, 16, 64 };
const RECT D_8006BDE4 = { 0x140, 0xF9, 16, 1 };
const RECT D_8006BDEC = { 0x158, 0x40, 16, 64 };
const RECT D_8006BDF4 = { 0x140, 0xF8, 16, 1 };
const FaceMove D_8006BDFC[] = { { &D_8006BDCC, &D_8006BDDC }, { &D_8006BDD4, &D_8006BDE4 } };
const FaceMove D_8006BE0C[] = { { &D_8006BDCC, &D_8006BDEC }, { &D_8006BDD4, &D_8006BDF4 } };
const FaceEntry TAILMON_FACES[] = { { D_8006BDFC, 2 }, { D_8006BE0C, 2 } };
/* the special move 2's effect's square: 0x1EA wide, 0x19A tall, standing on the origin */
const SVECTOR D_8006BE2C[4] = {
    { -0xF5, -0x19A, 0, 0x1000 },
    { 0xF5, -0x19A, 0, 0x1000 },
    { -0xF5, 0, 0, 0x1000 },
    { 0xF5, 0, 0, 0x1000 },
};
const EntityVtableData TAILMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TailmonSpecial2Effect_tick),
        VTABLE_ENTRY(0, TailmonSpecial2Effect_draw),
        VTABLE_ENTRY(0, TailmonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData TAILMON_SPECIAL1_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TailmonSpecial1Effect_tick),
        VTABLE_ENTRY(0, TailmonSpecial1Effect_draw),
        VTABLE_ENTRY(0, TailmonSpecial1Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry TAILMON_SPECIAL1_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, TailmonSpecial1Hitbox_hit),
    VTABLE_ENTRY(-0x18, TailmonSpecial1Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData TAILMON_SPECIAL1_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TailmonSpecial1Hitbox_tick),
        VTABLE_ENTRY(0, TailmonSpecial1Hitbox_draw),
        VTABLE_ENTRY(0, TailmonSpecial1Hitbox_destroy),
    },
    VTABLE_END,
};

const FighterVtableData TAILMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Tailmon_destroy),
        },
        VTABLE_ENTRY(0, Tailmon_endMove),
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
        VTABLE_ENTRY(0, Tailmon_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Tailmon_throw),
        VTABLE_ENTRY(0, Tailmon_special1),
        VTABLE_ENTRY(0, Tailmon_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Tailmon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
