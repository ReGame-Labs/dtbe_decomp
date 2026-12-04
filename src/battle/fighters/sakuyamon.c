/* Sakuyamon (CHARACTER_SAKUYAMON): the fighter createFighter builds for it, its moves, and the entities they spawn:
 * the attacks' trails, the special move 1's controller and its four hitboxes, the special move 2's hitbox, the
 * special move 3's effect, and the intro's hitbox. */

#include "common.h"
#include <abs.h>
#include "battle/game_classes.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/sin_cos.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"

void Sakuyamon_spawnTrail(Fighter *this, s32 arg);
struct Unk800A6EB8;
void func_800A7290(struct Unk800A6EB8 *this, Camera *camera);
void func_800A7458(struct Unk800A6EB8 *this, Camera *camera);
void SakuyamonSpecial3Effect_drawDisc(Entity *this, s32 arg);
void func_800A8F80(Entity *this, s32 arg);
extern VtableEntry D_8006AF2C[];
extern EntityVtable D_8006AF4C;
extern VtableEntry D_8006AFC4[];
extern EntityVtable D_8006AFE4;
extern EntityVtable D_8006B00C;
extern EntityVtable D_8006B03C;
extern EntityVtable D_8006AF74;
extern EntityVtable D_8006AF9C;

/* Sakuyamon's class (CHARACTER_SAKUYAMON): special1 keeps the handles of its four hitboxes (func_800A5B98). */
typedef struct Sakuyamon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 unk4A4;
    /* 0x4A8 */ s32 childHandles[4]; /* entity handles from func_800A5B98 */
    /* 0x4B8 */ s32 unk4B8;
    /* 0x4BC */ s32 unk4BC;
} Sakuyamon;

/* The entity class of func_800A6220 (virtual table D_8006B03C), which func_800AA0B4's derives from. */
typedef struct Unk800A6220 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ InputHistory *input; /* the character's (Fighter_getInput) */
    /* 0x20 */ Vec3 position;      /* the character's, at construction */
    /* 0x2C */ u8 unk2C[0x30 - 0x2C];
    /* 0x30 */ VECTOR direction; /* 96 the way the character faces at first; eases to the getDirection one */
} Unk800A6220;

/* The virtual table of func_800A6220's class (D_8006B03C) and of its derived one (D_8006B00C). */
typedef struct Unk800A6220Vtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry getDirection; /* (Unk800A6220 *, VECTOR *out): the computer's is func_800A6550 */
} Unk800A6220Vtable;

Unk800A6220 *func_800A6220(Unk800A6220 *this, Fighter *fighter);

extern EntityVtable SAKUYAMON_VTABLE;

/* The classes of D_8006AF2C and D_8006AE8C (virtual tables of their base at
 * 0x18), whose methods func_800A7F88 and func_800A9944 are. */
typedef struct Unk800A7F88 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Hit unk18;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ CollisionSphere part;
    /* 0x80 */ s32 fighterHandle;
    /* 0x84 */ Vec3 start; /* func_800A7FEC puts the part at start + unk94 * unkB0 / 4 (its asm) */
    /* 0x90 */ s32 startPad;
    /* 0x94 */ Vec3 unk94; /* the part's centre at first */
    /* 0xA0 */ s32 unk94Pad;
    /* 0xA4 */ s32 unkA4;
    /* 0xA8 */ s32 unkA8;
    /* 0xAC */ s32 unkAC;
    /* 0xB0 */ s32 unkB0;
    /* 0xB4 */ s32 vramY; /* Fighter_getVramY of the fighter */
} Unk800A7F88;

void func_800A7FEC(Unk800A7F88 *this);
void func_800A8150(Unk800A7F88 *this, s32 arg);

extern VtableEntry D_8006AE8C[];
extern EntityVtable D_8006AEAC;

typedef struct SakuyamonSpecial3Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ VECTOR position; /* the character's node 19 (offset D_8006B198), while state is below 3 */
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38;   /* + 0x20 a frame */
    /* 0x3C */ s32 unk3C;   /* 0 to 5, a step a frame */
    /* 0x40 */ s32 state;   /* 0 to 3 (SakuyamonSpecial3Effect_tick) */
    /* 0x44 */ s32 frames;
    /* 0x48 */ s32 vramY; /* Fighter_getVramY of the character */
} SakuyamonSpecial3Effect;

extern EntityVtable SAKUYAMON_SPECIAL3_EFFECT_VTABLE;

typedef struct Unk800AA04C {
    /* 0x00 */ u8 unk0[0x20];
    /* 0x20 */ Vec3 unk20;
} Unk800AA04C;
extern TrailPoint D_8006B1AC[];

/* Builds Sakuyamon: a Fighter with its own vtable, its seven words 0. The game clears the handles last to first: the
 * match depends on the chained assignment. */
Sakuyamon *Sakuyamon_init(Sakuyamon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &SAKUYAMON_VTABLE;
    this->unk4B8 = 0;
    this->unk4A4 = 0;
    this->childHandles[0] = this->childHandles[1] = this->childHandles[2] = this->childHandles[3] = 0;
    this->unk4BC = 0;
    return this;
}

/* Ends a move: func_80079B0C(20) while 0x4A4 is set. */
void Sakuyamon_endMove(Sakuyamon *this) {
    if (this->unk4A4 != 0) {
        func_80079B0C(&this->base, 20);
    }
}

/* Attack 1: Fighter's, with a trail (10) at frame 0. */
void Sakuyamon_attack1(Fighter *this, s32 frame) {
    Fighter_attack1(this, frame);
    if (frame == 0) {
        Sakuyamon_spawnTrail(this, 10);
    }
}

/* Attack 2: Fighter's, with a trail (10) at frame 0. */
void Sakuyamon_attack2(Fighter *this, s32 frame) {
    Fighter_attack2(this, frame);
    if (frame == 0) {
        Sakuyamon_spawnTrail(this, 10);
    }
}

/* Attack 3: Fighter's, with a trail (20) at frame 0. */
void Sakuyamon_attack3(Fighter *this, s32 frame) {
    Fighter_attack3(this, frame);
    if (frame == 0) {
        Sakuyamon_spawnTrail(this, 20);
    }
}

/* Up attack: Fighter's, with a trail (10) at frame 0. */
void Sakuyamon_upAttack(Fighter *this, s32 frame) {
    Fighter_upAttack(this, frame);
    if (frame == 0) {
        Sakuyamon_spawnTrail(this, 10);
    }
}

/* Dash attack: Fighter's, with a trail (8) at frame 15. */
void Sakuyamon_dashAttack(Fighter *this, s32 frame) {
    Fighter_dashAttack(this, frame);
    if (frame == 15) {
        Sakuyamon_spawnTrail(this, 8);
    }
}

/* Up attack in the air: Fighter's, with a trail (17) at frame 0. */
void Sakuyamon_airUpAttack(Fighter *this, s32 frame) {
    Fighter_airUpAttack(this, frame);
    if (frame == 0) {
        Sakuyamon_spawnTrail(this, 17);
    }
}

/* Spawns the attacks' trail (Trail_init with D_8006B1AC, 3, 2) lasting length. */
void Sakuyamon_spawnTrail(Fighter *this, s32 length) {
    Entity *child = allocEntityMemory(0x690);

    if (child != NULL) {
        Trail_init(entityOperatorNewAt(0x690, child), this, D_8006B1AC, 3, 2, length);
    }
    Fighter_addEntity(this, child);
}

Fighter *func_800A58C8(Fighter *this);

/* Throw: Fighter's, with the fighter braking to a stop. Frame 0 holds the opponent; frame 1 stops it and hits it up;
 * at frame 18, if the fighter is on the ground and func_800A58C8 finds the opponent, it is stopped and hit
 * forward and down, else the clip stops. Each hit has a spark. */
void Sakuyamon_throw(Fighter *this, s32 frame) {
    Fighter *opponent;
    Vec3 vel;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    Fighter_accelerateTo(this, 0);
    switch (frame) {
    case 0:
        Fighter_hold(opponent, -1);
        break;
    case 1:
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        opponent->force.vx = 0;
        opponent->force.vy = 0;
        opponent->force.vz = 0;
        opponent->forcePad = 0;
        vel.vx = 0;
        vel.vy = -0x6388;
        vel.vz = 0;
        Fighter_takeHit(opponent, 0x408C1000, &vel, 0);
        Fighter_spawnHitSpark(this, 0x100);
        break;
    case 18:
        if (Fighter_isOnGround(this) && func_800A58C8(this) != NULL) {
            opponent->velocity.vx = 0;
            opponent->velocity.vy = 0;
            opponent->velocity.vz = 0;
            opponent->velocityPad = 0;
            opponent->force.vx = 0;
            opponent->force.vy = 0;
            opponent->force.vz = 0;
            opponent->forcePad = 0;
            vel.vx = Fighter_getFacing(this) * 0x6388;
            vel.vy = 0x8714;
            vel.vz = 0;
            Fighter_takeHit(opponent, 0x408C2000, &vel, 0);
            Fighter_spawnHitSpark(this, 0x100);
        } else {
            Fighter_stopActionClip(this);
        }
        break;
    }
}

extern VECTOR D_8006AB8C;

INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AB8C);

/* func_80079E50 with D_8006AB8C, 0x100000 (0x400 squared: Fighter_getOpponentInReach passes a squared distance) and
 * 0x2AA; Sakuyamon_throw tests it at frame 18. */
Fighter *func_800A58C8(Fighter *this) {
    return func_80079E50(this, &D_8006AB8C, 0x100000, 0x2AA);
}

/* Sakuyamon_special1's four corners (+-0x200, +-0x200), passed in pairs to func_800A5B98. One array: the game
 * derives the second address from the first (a1 + 0x10, a1 - 0x30). */
extern VECTOR D_8006AB9C[4];

INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AB9C);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006ABAC);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006ABBC);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006ABCC);

void func_800A5AD0(Sakuyamon *this);
s32 func_800A5B98(Sakuyamon *this, VECTOR *from, VECTOR *to);

/* Special move 1: frame 0 the voice and clip 22, frame 15 the controller (func_800A5AD0), frames 16, 21, 26 and 31 keep
 * the handle of a hitbox for a pair of corners (func_800A5B98); the force brakes half the horizontal velocity. From
 * frame 34 it clears the handles of dead hitboxes and ends with Fighter_stopActionClip, unless button 0x40 is up, the
 * fighter is on the ground, one hitbox lives, Fight_isRoundOver does not hold and either func_800777BC holds or the
 * gauge is positive. */
void Sakuyamon_special1(Sakuyamon *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xD8);
        Fighter_playActionClip(&this->base, FIGHTER_CLIP_SPECIAL1, 0, 0, 32);
        break;
    case 15:
        func_800A5AD0(this);
        break;
    case 16:
        this->childHandles[0] = func_800A5B98(this, &D_8006AB9C[0], &D_8006AB9C[1]);
        break;
    case 21:
        this->childHandles[1] = func_800A5B98(this, &D_8006AB9C[1], &D_8006AB9C[0]);
        break;
    case 26:
        this->childHandles[2] = func_800A5B98(this, &D_8006AB9C[2], &D_8006AB9C[1]);
        break;
    case 31:
        this->childHandles[3] = func_800A5B98(this, &D_8006AB9C[3], &D_8006AB9C[0]);
        break;
    }
    this->base.force.vx -= this->base.velocity.vx >> 1;
    if (frame >= 34) {
        if (!(InputHistory_getPressed(Fighter_getInput(&this->base)) & 0x40) && Fighter_isOnGround(&this->base)) {
            s32 alive = 0;
            s32 i;

            for (i = 0; i < 4; i++) {
                if (getEntityByHandle(this->childHandles[i]) != NULL) {
                    alive++;
                } else {
                    this->childHandles[i] = 0;
                }
            }
            if (alive != 0 && !Fight_isRoundOver(Fighter_getScene(&this->base))
                && (func_800777BC(&this->base) || func_8007758C(&this->base)->gauge > 0)) {
                return;
            }
        }
        Fighter_stopActionClip(&this->base);
    }
}

/* func_800AA0B4's body: the constructor of the class of vtable D_8006B00C, derived from func_800A6220's, which
 * g++ inlined into func_800A5AD0. */
static inline Unk800A6220 *constructUnk800AA0B4(Unk800A6220 *this, Fighter *fighter) {
    func_800A6220(this, fighter);
    this->entity.vtable = &D_8006B00C;
    return this;
}

/* Creates the entity of func_800A6220's class, or of its derived class (D_8006B00C) when Fighter_isComputer, hands it
 * to Fighter_addEntity and keeps its handle at 0x4A4, when it was allocated. */
void func_800A5AD0(Sakuyamon *this) {
    Entity *entity;

    if (Fighter_isComputer(&this->base) == 0) {
        entity = NEW_ENTITY(0x40, func_800A6220, &this->base);
    } else {
        entity = NEW_ENTITY(0x40, constructUnk800AA0B4, &this->base);
    }
    if (entity != NULL) {
        Fighter_addEntity(&this->base, entity);
        this->unk4A4 = entityGetHandle(entity);
    }
}

UnkPartsEntity38 *func_800A65F8(UnkPartsEntity38 *this, Fighter *fighter, s32 handle, VECTOR *from, VECTOR to);
/* The entity func_800A65F8 builds (0xD8 bytes, an UnkPartsEntity38 at its start). */
typedef struct Unk800A65F8 {
    /* 0x00 */ UnkPartsEntity38 base;
    /* 0x80 */ Fighter *fighter;
    /* 0x84 */ s32 handle;
    /* 0x88 */ VECTOR offset;   /* from: turned about axis around the Unk800A6220 (func_800A6AB0) */
    /* 0x98 */ VECTOR axis;     /* to, normalized */
    /* 0xA8 */ s32 angle;       /* 0 at first; +0x40 a frame */
    /* 0xAC */ s32 unkAC;       /* 12 at first */
    /* 0xB0 */ VECTOR position; /* func_8007A650 of the fighter at first; the sphere's centre */
    /* 0xC0 */ s32 unkC0; /* -4 to 4: one step a frame toward the side the sphere moves */
    /* 0xC4 */ s32 unkC4; /* half unkC0's size, or 2 to 7 by the frame count once that is 2 */
    /* 0xC8 */ s32 unkC8; /* 0 at first; func_800A6BE4 keeps it within the distance back to the fighter; the
                           * sphere's radius is twice it */
    /* 0xCC */ s32 unkCC; /* 4 less a frame once the Unk800A6220 is gone; deleted at 0 */
    /* 0xD0 */ s32 frames;
    /* 0xD4 */ s32 vramY;       /* Fighter_getVramY of the fighter */
} Unk800A65F8;

/* A point of an Unk800A6EB8. */
typedef struct Unk800A6EB8Point {
    /* 0x00 */ Vec3 position;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10; /* the point's index & 7 at first */
    /* 0x14 */ s32 unk14;
} Unk800A6EB8Point;

/* The entity of vtable D_8006AF9C (func_800A6EB8, 0xC8 bytes): six points, all at an Unk800A65F8's position at
 * first. */
typedef struct Unk800A6EB8 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 handle; /* the Unk800A65F8's */
    /* 0x1C */ s32 unk1C;  /* 0x80 at first; the Unk800A7694s copy it every tick */
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 vramY;  /* the Unk800A65F8's, 0 without one */
    /* 0x28 */ VECTOR unk28;
    /* 0x38 */ Unk800A6EB8Point points[6];
} Unk800A6EB8;

/* The entity of vtable D_8006AF74 (func_800A7694, 0x78 bytes), two per Unk800A6EB8: one on each side. */
typedef struct Unk800A7694 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 handle;        /* the Unk800A6EB8's: the tick deletes the entity once it is gone */
    /* 0x1C */ MatrixWords unk1C; /* the tick's rotation and scale */
    /* 0x3C */ MatrixWords unk3C; /* unk1C times a rotation moved 0x40 along y */
    /* 0x5C */ s32 side;          /* 0 or 1: the pair of the parent's points it follows, the rotations' signs */
    /* 0x60 */ s32 unk60;         /* the parent's unk1C, copied every tick */
    /* 0x64 */ s32 unk64;         /* frames & 3 */
    /* 0x68 */ s32 unk68;
    /* 0x6C */ s32 unk6C;
    /* 0x70 */ s32 frames;
    /* 0x74 */ s32 vramY;         /* the parent's, 0 without one */
} Unk800A7694;

Unk800A6EB8 *func_800A6EB8(Unk800A6EB8 *this, s32 handle);
Unk800A7694 *func_800A7694(Unk800A7694 *this, s32 handle, s32 side);

/* Builds the entities for a pair of corners while the entity at 0x4A4 is alive: func_800A65F8's (0xD8 bytes),
 * then func_800A6EB8's (0xC8) on its handle and func_800A7694's two (0x78, 0 and 1) on that one's handle, each
 * handed to Fighter_addEntity; plays sound 0xD1. Returns the first one's handle, or 0. */
s32 func_800A5B98(Sakuyamon *this, VECTOR *from, VECTOR *to) {
    Entity *parts;
    s32 handle;

    if (getEntityByHandle(this->unk4A4) == NULL) {
        return 0;
    }
    handle = this->unk4A4;
    parts = NEW_ENTITY(0xD8, func_800A65F8, &this->base, handle, from, *to);
    if (parts != NULL) {
        Entity *entity;

        Fighter_addEntity(&this->base, parts);
        entity = NEW_ENTITY(0xC8, func_800A6EB8, entityGetHandle(parts));
        if (entity != NULL) {
            Fighter_addEntity(&this->base, entity);
            Fighter_addEntity(&this->base, NEW_ENTITY(0x78, func_800A7694, entityGetHandle(entity), 0));
            Fighter_addEntity(&this->base, NEW_ENTITY(0x78, func_800A7694, entityGetHandle(entity), 1));
        }
        Fighter_playSound(&this->base, 0xD1);
        return entityGetHandle(parts);
    }
    return 0;
}

void func_800A5F94(Sakuyamon *this);
void func_800A605C(Sakuyamon *this, Vec3 *velocity);

/* Special move 2: Fighter's; leaving the ground before frame 16 stops the clip. The voice at frame 0, the hitbox at
 * frame 3 (func_800A5F94), thrown forward and up by 128 at frame 16 (func_800A605C); at frame 20 a stop, a hop of
 * 0x3FFC times the mass (16.16) and dust both ways. The force brakes to a quarter of the horizontal velocity. */
void Sakuyamon_special2(Sakuyamon *this, s32 frame) {
    Vec3 velocity;

    Fighter_special2(&this->base, frame);
    if (frame < 16 && !Fighter_isOnGround(&this->base)) {
        Fighter_stopActionClip(&this->base);
        return;
    }
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xD9);
        break;
    case 3:
        func_800A5F94(this);
        break;
    case 16:
        velocity.vx = Fighter_getFacing(&this->base) * 128;
        velocity.vy = -128;
        velocity.vz = 0;
        func_800A605C(this, &velocity);
        break;
    case 20:
        this->base.velocity.vx = 0;
        this->base.velocity.vy = 0;
        this->base.velocity.vz = 0;
        this->base.velocityPad = 0;
        this->base.force.vy = -(((s64)this->base.mass * 0x3FFC) >> 16);
        Fighter_spawnDust(&this->base, 1, 0x60, 2);
        Fighter_spawnDust(&this->base, -1, 0x60, 2);
        break;
    }
    this->base.force.vx = -this->base.velocity.vx >> 2;
}

/* Special move 2 in the air: Fighter's; the voice at frame 0, the hitbox at frame 4 (func_800A5F94), thrown forward and
 * down by 128 at frame 16 (func_800A605C). The force brakes to a quarter of the horizontal velocity, and stops a fall
 * with a lift of 0x71C times the mass (16.16). */
void Sakuyamon_airSpecial2(Sakuyamon *this, s32 frame) {
    Vec3 velocity;

    Fighter_airSpecial2(&this->base, frame);
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xD9);
        break;
    case 4:
        func_800A5F94(this);
        break;
    case 16:
        velocity.vx = Fighter_getFacing(&this->base) * 128;
        velocity.vy = 128;
        velocity.vz = 0;
        func_800A605C(this, &velocity);
        break;
    }
    this->base.force.vx = -this->base.velocity.vx >> 2;
    if (this->base.velocity.vy > 0) {
        /* The match depends on lift being a local of its own (computed inline, other registers) */
        s32 lift = ((s64)this->base.mass * 0x71C) >> 16;

        this->base.force.vy = -this->base.velocity.vy - lift;
    }
}

Unk800A7F88 *func_800A7C90(Unk800A7F88 *this, Fighter *fighter, VECTOR *point, Vec3 *position);

/* Creates func_800A7C90's entity (0xB8 bytes) at node 2 and at the character's position moved 384 the way it
 * faces, hands it to Fighter_addEntity and keeps its handle at 0x4B8, when it was allocated. */
void func_800A5F94(Sakuyamon *this) {
    VECTOR point;
    Vec3 position;
    Entity *entity;

    Fighter_getNodePosition(&this->base, &point, 2, &ZERO_VECTOR);
    Fighter_getPosition(&this->base, &position);
    position.vx += Fighter_getFacing(&this->base) * 384;
    entity = NEW_ENTITY(0xB8, func_800A7C90, &this->base, &point, &position);
    if (entity != NULL) {
        Fighter_addEntity(&this->base, entity);
        this->unk4B8 = entityGetHandle(entity);
    }
}

void func_800A80B4(Unk800A7F88 *this, VECTOR *vec, s32 unk8);

/* Throws the entity of handle 0x4B8, when it still exists (func_800A80B4 with velocity), and plays sound
 * 0xD2. */
void func_800A605C(Sakuyamon *this, Vec3 *velocity) {
    Entity *entity = getEntityByHandle(this->unk4B8);

    if (entity != NULL) {
        func_800A80B4((Unk800A7F88 *)entity, (VECTOR *)velocity, 0x47AC1400);
        Fighter_playSound(&this->base, 0xD2);
    }
}

void Sakuyamon_spawnSpecial3Effect(Fighter *this);

/* Special move 3: Fighter's; at frame 0 the voice, 10 invulnerable frames, a push up and Fighter_addGauge(-0x8000);
 * from frame 26 the first landing spawns the effect, after which leaving the ground stops the clip. */
void Sakuyamon_special3(Sakuyamon *this, s32 frame) {
    Fighter_special3(&this->base, frame);
    if (frame == 0) {
        s64 push;

        Fighter_playVoice(&this->base, 0xDA);
        push = ((s64)this->base.mass * 0x5550) >> 16;
        this->unk4BC = 0;
        this->base.invulnerableFrames = 10;
        this->base.force.vy = -(s32)push;
        Fighter_addGauge(&this->base, -0x8000);
    }
    if (this->unk4BC == 0) {
        if (frame >= 26 && Fighter_isOnGround(&this->base)) {
            Sakuyamon_spawnSpecial3Effect(&this->base);
            this->unk4BC++;
        }
    } else if (!Fighter_isOnGround(&this->base)) {
        Fighter_stopActionClip(&this->base);
    }
}

/* the offset from node 19 where Sakuyamon_spawnSpecial3Effect spawns the effect */
extern VECTOR D_8006B198;

SakuyamonSpecial3Effect *SakuyamonSpecial3Effect_init(SakuyamonSpecial3Effect *this, Fighter *fighter,
                                                      VECTOR *position);

/* Spawns the special move 3's effect at node 19 (offset D_8006B198), then Fighter_addGauge(-0x10000) and its sound. */
void Sakuyamon_spawnSpecial3Effect(Fighter *this) {
    VECTOR position;
    Entity *child;

    Fighter_getNodePosition(this, &position, 19, &D_8006B198);
    child = allocEntityMemory(0x4C);
    if (child != NULL) {
        SakuyamonSpecial3Effect_init(entityOperatorNewAt(0x4C, child), this, &position);
    }
    Fighter_addEntity(this, child);
    Fighter_addGauge(this, -0x10000);
    Fighter_playSound(this, 0xD3);
}

/* Constructs an entity that follows the character: its input, its position, and 96 the way it faces. */
Unk800A6220 *func_800A6220(Unk800A6220 *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006B03C;
    this->fighter = fighter;
    this->input = Fighter_getInput(fighter);
    func_8007A650(fighter, &this->position);
    this->direction.vx = Fighter_getFacing(fighter) * 96;
    this->direction.vy = 0;
    this->direction.vz = 0;
    return this;
}

/* Deletes itself once the character's attack is over; else eases direction a quarter of the way to getDirection's
 * (x and y, steps under 2 dropped) and moves position by it. */
void func_800A62A0(Unk800A6220 *this) {
    Unk800A6220Vtable *vtable;
    VECTOR target;
    VECTOR direction;
    s32 x, y, z;
    s32 dx, dy;

    if (Fighter_isAttackIdle(this->fighter)) {
        entityDelete(&this->entity);
        return;
    }
    direction = this->direction;
    vtable = (Unk800A6220Vtable *)this->entity.vtable;
    vtable->getDirection.func((u8 *)this + vtable->getDirection.delta, &target);
    dx = (target.vx - direction.vx) >> 2;
    if (ABS(dx) < 2) {
        dx = 0;
    }
    dy = (target.vy - direction.vy) >> 2;
    if (ABS(dy) < 2) {
        dy = 0;
    }
    direction.vx += dx;
    direction.vy += dy;
    /* The match depends on the vecAdd shape: read the position whole, add, then store. */
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x += direction.vx;
    y += direction.vy;
    z += direction.vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    /* stored after the position: earlier, direction.vz takes the first free register (allocation) */
    this->direction.vx = direction.vx;
    this->direction.vy = direction.vy;
    this->direction.vz = direction.vz;
}

/* Method 0x20 of the player's class (D_8006B03C): 96 the way the d-pad is held (the diagonals 96 times sin 45 on
 * each axis), or none. */
VECTOR *func_800A63D8(Unk800A6220 *this, VECTOR *out) {
    InputHistory *input = this->input;
    u32 held;
    s32 diagonal;

    InputHistory_setMirrored(input, 0);
    held = InputHistory_getHeld(input) & (PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT);
    if (held != 0) {
        diagonal = COS_SIN_TABLE[0x200].sin * 96 >> 12;
        switch (held) {
        case PAD_UP:
            out->vx = 0;
            out->vy = -96;
            out->vz = 0;
            return out;
        case PAD_UP | PAD_RIGHT:
            out->vx = diagonal;
            out->vy = -diagonal;
            out->vz = 0;
            return out;
        case PAD_RIGHT:
            out->vx = 96;
            out->vy = 0;
            out->vz = 0;
            return out;
        case PAD_RIGHT | PAD_DOWN:
            out->vx = diagonal;
            out->vy = diagonal;
            out->vz = 0;
            return out;
        case PAD_DOWN:
            out->vx = 0;
            out->vy = 96;
            out->vz = 0;
            return out;
        case PAD_DOWN | PAD_LEFT:
            out->vx = -diagonal;
            out->vy = diagonal;
            out->vz = 0;
            return out;
        case PAD_LEFT:
            out->vx = -96;
            out->vy = 0;
            out->vz = 0;
            return out;
        case PAD_LEFT | PAD_UP:
            out->vx = -diagonal;
            out->vy = -diagonal;
            out->vz = 0;
            return out;
        }
    }
    out->vx = 0;
    out->vy = 0;
    out->vz = 0;
    out->pad = 0;
    return out;
}

/* Method 0x20 of the computer's class (D_8006B00C): the flat way, 96 long, from position to the opponent's top. */
VECTOR *func_800A6550(Unk800A6220 *this, VECTOR *out) {
    s32 x, y, z;

    /* func_8007A6CC writes only vx, vy and vz */
    func_8007A6CC(this->fighter, (Vec3 *)out);
    /* The match depends on the vecSubInPlace shape: read out whole, subtract, then store. */
    x = out->vx;
    y = out->vy;
    z = out->vz;
    x -= this->position.vx;
    y -= this->position.vy;
    z -= this->position.vz;
    out->vx = x;
    out->vy = y;
    out->vz = z;
    vecNormalize(out, out);
    out->vz = 0;
    out->vx = (out->vx * 96) >> 12;
    out->vy = (out->vy * 96) >> 12;
    return out;
}

UnkPartsEntity38 *func_800A65F8(UnkPartsEntity38 *parts, Fighter *fighter, s32 handle, VECTOR *from, VECTOR to) {
    Unk800A65F8 *this = (Unk800A65F8 *)parts;
    struct Fight *scene;

    entityInit(&this->base.entity, 0x30000);
    Hit_init(&this->base.base, fighter, 0x4A80300, (Vec3 *)&ZERO_VECTOR, 0);
    this->base.base.vtable = D_8006AFC4;
    this->base.entity.vtable = &D_8006AFE4;
    CollisionSphere_init(&this->base.part, (Vec3 *)&this->position, 0, &this->base.base);
    this->fighter = fighter;
    this->handle = handle;
    {
        s32 x = from->vx;
        s32 y = from->vy;
        s32 z = from->vz;

        this->offset.vx = x;
        this->offset.vy = y;
        this->offset.vz = z;
    }
    vecNormalize(&this->axis, &to);
    this->angle = 0;
    this->unkAC = 12;
    func_8007A650(fighter, (Vec3 *)&this->position);
    this->unkC0 = Fighter_getFacing(fighter);
    this->unkC4 = 0;
    this->unkC8 = 0;
    this->unkCC = 0x80;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    scene = Fighter_getScene(fighter);
    this->base.part.entity = &this->base.entity;
    this->base.part.position = *(Vec3 *)&this->position;
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(scene, &this->base.part.link);
    } else {
        Fight_addSide1Shape(scene, &this->base.part.link);
    }
    return &this->base;
}

s32 func_800A6AB0(Unk800A65F8 *this, Entity *owner);
s32 func_800A6BE4(Unk800A65F8 *this);

/* listRemove(&parts->part.link), in the access order the game's compiler used (the match depends on it) */
static inline void removePart(UnkPartsEntity38 *parts) {
    ListNode *node = &parts->part.link;

    parts->part.link.next->prev = parts->part.link.prev;
    node->prev->next = parts->part.link.next;
    parts->part.link.next = node;
    parts->part.link.prev = node;
}

/* Unk800A65F8's tick: turns about the Unk800A6220 of its handle (func_800A6AB0) while it lives; else, out of the
 * hit list, it goes back toward its fighter (func_800A6BE4) and is deleted once unkCC runs out or unkC8 falls under
 * 0x11. Then unkC0 steps toward the side it moved (within -4..4), the sphere takes the position and twice unkC8, and
 * the frame count goes on. The match depends on the clamp as one conditional expression. */
void func_800A6778(Unk800A65F8 *this) {
    Entity *owner;
    s32 dx;
    s32 tilt;
    s32 size;
    s32 x, y, z;

    owner = getEntityByHandle(this->handle);
    if (owner != NULL) {
        dx = func_800A6AB0(this, owner);
    } else {
        removePart(&this->base);
        dx = func_800A6BE4(this);
        this->unkCC -= 4;
        if (this->unkCC <= 0 || this->unkC8 < 0x11) {
            entityDelete(&this->base.entity);
            return;
        }
    }
    tilt = this->unkC0;
    if (dx != 0) {
        if (dx < 0) {
            tilt--;
        } else {
            tilt++;
        }
    }
    tilt = tilt < -4 ? -4 : tilt > 4 ? 4 : tilt;
    size = abs(tilt) >> 1;
    if (size >= 2) {
        size = this->frames % 6 + 2;
    }
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    this->base.part.position.vx = x;
    this->base.part.position.vy = y;
    this->base.part.position.vz = z;
    this->unkC0 = tilt;
    this->unkC4 = size;
    this->base.part.radius = this->unkC8 << 1;
    this->frames++;
}

void func_800A68FC(Unk800A65F8 *this, CollisionSphere *sum) {
    Entity *entity = sum->entity;

    if (entity == NULL) {
        return;
    }
    switch (entityGetKind(entity)) {
    case ENTITY_KIND_FIGHTER:
        if ((this->frames & 3) != 0) {
            return;
        }
        Hit_apply(&this->base.base, sum);
        entityAddSibling(&this->base.entity,
                         NEW_ENTITY(sizeof(ParticleEmitter), ParticleBurst_init, 9, (Vec3 *)&this->position, 0x20, 8,
                                    2, 0x794CFF));
        if (Fighter_isGuarding((Fighter *)entity)) {
            soundControlPlaySound(&SOUND_CONTROL, 0xD, 0);
            this->unkAC--;
        } else {
            this->unkAC -= 2;
        }
        if (this->unkAC <= 0) {
            removePart(&this->base);
            this->handle = 0;
        }
        break;
    case ENTITY_KIND_FIGHTER_OBJECT:
        Hit_apply(&this->base.base, sum);
        removePart(&this->base);
        soundControlPlaySound(&SOUND_CONTROL, 0xD1, 0);
        this->handle = 0;
        break;
    default:
        Hit_apply(&this->base.base, sum);
        break;
    }
}

/* Advances Unk800A65F8 toward its rotated offset around owner's position and returns the x step. */
s32 func_800A6AB0(Unk800A65F8 *this, Entity *owner) {
    VECTOR pos;
    VECTOR step;
    VECTOR target;
    VECTOR rotated;
    MATRIX m;

    this->unkC8 += (100 - this->unkC8) >> 2;
    pos = this->position;
    *(Vec3 *)&target = ((Unk800A6220 *)owner)->position;
    this->angle += 0x40;
    matrixInitInverseRotationAxis(&m, &this->axis, this->angle);
    matrixTransformVec(&m, &rotated, &this->offset);
    {
        s32 tx = target.vx;
        s32 ty = target.vy;
        s32 tz = target.vz;

        tx += rotated.vx;
        ty += rotated.vy;
        tz += rotated.vz;
        target.vx = tx;
        target.vy = ty;
        target.vz = tz;
    }
    step.vx = (target.vx - pos.vx) >> 4;
    step.vy = (target.vy - pos.vy) >> 4;
    step.vz = (target.vz - pos.vz) >> 4;
    pos.vx += step.vx;
    pos.vy += step.vy;
    pos.vz += step.vz;
    this->position.vx = pos.vx;
    this->position.vy = pos.vy;
    this->position.vz = pos.vz;
    return step.vx;
}

/* Takes 2 from value, 4 while it is under limit, and caps it at limit. The match depends on this being an expanded
 * MIN(*value -= 2, limit), side effect evaluated twice: value is stored twice, the last time through the pointer. */
static inline void shrinkTo(s32 *value, s32 limit) {
    *value = (*value -= 2) < limit ? (*value -= 2) : limit;
}

/* Moves the sphere an eighth of the way back to its fighter's func_8007A650 point and returns that step's x; unkC8
 * drops by 2, by 4 while under the distance left, and never stays over it. */
s32 func_800A6BE4(Unk800A65F8 *this) {
    VECTOR position = this->position;
    VECTOR delta;
    Vec3 target;
    s32 x, y, z;

    func_8007A650(this->fighter, &target);
    /* The match depends on the vecSub shape: read both vectors whole, subtract, then store. */
    x = target.vx;
    y = target.vy;
    z = target.vz;
    x -= position.vx;
    y -= position.vy;
    z -= position.vz;
    delta.vx = x;
    delta.vy = y;
    delta.vz = z;
    shrinkTo(&this->unkC8, vecGetLength(&delta));
    delta.vx = (target.vx - position.vx) >> 3;
    delta.vy = (target.vy - position.vy) >> 3;
    delta.vz = (target.vz - position.vz) >> 3;
    position.vx += delta.vx;
    position.vy += delta.vy;
    position.vz += delta.vz;
    this->position.vx = position.vx;
    this->position.vy = position.vy;
    this->position.vz = position.vz;
    return delta.vx;
}

static inline void setTranslationSak(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

void func_800A6CF4(Unk800A65F8 *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 scaleX;
    s32 scaleY;
    s32 color;
    s32 u;
    s32 vramY;

    ot = camera->ot.slots;
    zShift = camera->zShift;
    scaleX = this->unkC8;
    packet = PRIM_BUFFER_FREE;
    if (this->unkC0 < 0) {
        scaleX = -scaleX;
    }
    setTranslationSak(m.m.t, (Vec3 *)&this->position);
    m.words[0] = (u16)scaleX;
    m.words[1] = 0;
    m.words[3] = 0;
    scaleY = this->unkC8;
    m.words[4] = 0x1000;
    m.words[2] = (u16)scaleY;
    setModelMatrix(&m.m);
    shape.corners[0] = &SQUARE_CORNERS[0];
    shape.corners[1] = &SQUARE_CORNERS[1];
    shape.corners[2] = &SQUARE_CORNERS[2];
    shape.corners[3] = &SQUARE_CORNERS[3];
    UV_BYTES(shape.uv1)[1] = 0xC0;
    UV_BYTES(shape.uv0)[1] = 0xC0;
    UV_BYTES(shape.uv3)[1] = 0xDF;
    UV_BYTES(shape.uv2)[1] = 0xDF;
    color = this->unkCC;
    shape.flags = 9;
    u = ((u8)this->unkC4 << 5) & 0xFF;
    shape.color = color | (color << 8) | (color << 16);
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    vramY = this->vramY;
    UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv1)[0] = u + 0x1F;
    shape.clut = getClut(0x1C0, vramY + 0xF8);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    packet = buildPolyFT4(&shape, packet, ot, zShift + 1);
    shape.clut = getClut(0x1C0, vramY + 0xF9);
    shape.tpage = getTPage(0, 2, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 0xA;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Builds an Unk800A6EB8 on the Unk800A65F8 of handle: its six points at that entity's position (at the origin
 * without one). The match depends on reading the position's three words before storing any (as vecCopy does) and on
 * the loop walking a point pointer next to its index. */
Unk800A6EB8 *func_800A6EB8(Unk800A6EB8 *this, s32 handle) {
    Unk800A65F8 *parts;
    VECTOR position;
    Unk800A6EB8Point *point;
    s32 x, y, z;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006AF9C;
    parts = (Unk800A65F8 *)getEntityByHandle(handle);
    this->handle = handle;
    this->unk1C = 0x80;
    this->vramY = 0;
    if (parts != NULL) {
        x = parts->position.vx;
        y = parts->position.vy;
        z = parts->position.vz;
        position.vx = x;
        position.vy = y;
        position.vz = z;
        this->vramY = parts->vramY;
    } else {
        position.vx = 0;
        position.vy = 0;
        position.vz = 0;
        position.pad = 0;
    }
    for (i = 0, point = this->points; i < 6; i++) {
        point->position = *(Vec3 *)&position; /* the three components, as a Vec3 */
        point->unk10 = i & 7;
        point->unk14 = 0;
        point++;
    }
    return this;
}

/* Ticks an Unk800A6EB8: follows the Unk800A65F8 of handle (deleting itself once gone), updates its six trailing
 * points and their radii, and spawns a particle burst at the tail every 8 frames. */
void func_800A6F8C(Entity *arg) {
    Unk800A6EB8 *this = (Unk800A6EB8 *)arg;
    Unk800A65F8 *parts;
    VECTOR prev;
    VECTOR diff;
    Vec3 *prevPos;
    Unk800A6EB8Point *point;
    s32 baseRadius;
    s32 prevRadius;
    s32 i;
    Entity *child;

    parts = (Unk800A65F8 *)getEntityByHandle(this->handle);
    if (parts == NULL) {
        entityDelete(&this->entity);
        return;
    }
    prev = parts->position;
    baseRadius = parts->unkC8;
    *(Vec3 *)&this->unk28 = *(Vec3 *)&prev;
    this->unk1C = parts->unkCC;
    prevRadius = baseRadius;
    prevPos = (Vec3 *)&prev;
    for (i = 0; i < 6; i++) {
        s32 step;
        s32 len;

        point = &this->points[i];
        point->unk14 = ((12 - i) * baseRadius) / 12;
        if (i == 0) {
            point->unk14 = (point->unk14 * 3) >> 1;
        }
        {
            s32 x = point->position.vx;
            s32 y = point->position.vy;
            s32 z = point->position.vz;
            x -= prevPos->vx;
            y -= prevPos->vy;
            z -= prevPos->vz;
            diff.vx = x;
            diff.vy = y;
            diff.vz = z;
        }
        step = point->unk14;
        if (step < prevRadius) {
            step = prevRadius;
        }
        len = vecGetLength(&diff) + 1;
        diff.vx = (diff.vx * step) / len;
        diff.vy = (diff.vy * step) / len;
        diff.vz = (diff.vz * step) / len;
        {
            s32 x = prevPos->vx;
            s32 y = prevPos->vy;
            s32 z = prevPos->vz;
            x += diff.vx;
            y += diff.vy;
            z += diff.vz;
            point->position.vx = x;
            point->position.vy = y;
            point->position.vz = z;
        }
        prevPos = &point->position;
        prevRadius = point->unk14;
        point->unk10 = (point->unk10 + 1) & 7;
    }
    if ((this->unk20 & 7) == 0) {
        child = NEW_ENTITY(0x3C, ParticleBurst_init, 9, &this->points[5].position, 0x20, 4, 1, 0xFF4C79);
        entityAddSibling(&this->entity, child);
    }
    this->unk20++;
}

/* The draw of the entities of D_8006AF9C: func_800A7290, then func_800A7458. */
void func_800A7254(Entity *this, s32 arg) {
    func_800A7290((Unk800A6EB8 *)this, (Camera *)arg);
    func_800A7458((Unk800A6EB8 *)this, (Camera *)arg);
}

void func_800A7290(Unk800A6EB8 *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    Vec3 *pos = &this->points[0].position;
    s32 scale = this->points[0].unk14;
    u_long *ot;
    s32 zShift;
    void *packet;
    s32 color;
    u8 u;
    u8 v;
    s32 vramY;

    m.words[1] = 0;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.m.t[0] = pos->vx;
    m.m.t[1] = pos->vy;
    m.m.t[2] = pos->vz;
    m.words[0] = (u16)scale;
    m.words[2] = (u16)scale;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;

    setModelMatrix(&m.m);

    shape.corners[0] = &SQUARE_CORNERS[0];
    shape.corners[1] = &SQUARE_CORNERS[1];
    shape.corners[2] = &SQUARE_CORNERS[2];
    shape.corners[3] = &SQUARE_CORNERS[3];

    color = this->unk1C;
    shape.flags = 9;
    shape.color = color | (color << 8) | (color << 16);

    u = ((this->points[0].unk10 & 3) * 3) << 4;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv3)[0] = u + 0x2F;
    UV_BYTES(shape.uv1)[0] = u + 0x2F;

    v = (((this->points[0].unk10 & 4) * 3) << 2) + 0x40;
    UV_BYTES(shape.uv1)[1] = v;
    vramY = this->vramY;
    UV_BYTES(shape.uv0)[1] = v;
    UV_BYTES(shape.uv3)[1] = v + 0x2F;
    UV_BYTES(shape.uv2)[1] = v + 0x2F;

    shape.clut = getClut(0x1C0, vramY + 0xF8);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);

    packet = buildPolyFT4(&shape, packet, ot, zShift + 1);

    shape.clut = getClut(0x1C0, vramY + 0xF9);
    shape.tpage = getTPage(0, 2, 0x1C0, vramY);
    shape.flags = (shape.flags & ~3) | 0xA;

    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

void func_800A7458(Unk800A6EB8 *this, Camera *camera) {
    PolyFT4Shape shape0;
    PolyFT4Shape shape1;
    MatrixWords matrix;
    Unk800A6EB8Point *point;
    void *packet;
    s32 zShift;
    u_long *ot;
    s32 i;
    s32 color;
    s32 vramY;
    s32 s;
    u8 u, v;
    s32 unk10;
    s32 one;

    ot = camera->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    shape0.corners[0] = shape1.corners[0] = &SQUARE_CORNERS[0];
    shape0.corners[1] = shape1.corners[1] = &SQUARE_CORNERS[1];
    shape0.corners[2] = shape1.corners[2] = &SQUARE_CORNERS[2];
    shape0.corners[3] = shape1.corners[3] = &SQUARE_CORNERS[3];
    shape0.flags = 9;
    shape1.flags = 10;
    matrix.words[0] = 0x1000;
    matrix.words[1] = 0;
    matrix.words[2] = 0x1000;
    matrix.words[3] = 0;
    matrix.words[4] = 0x1000;
    matrix.m.t[0] = 0;
    matrix.m.t[1] = 0;
    matrix.m.t[2] = 0;
    color = this->unk1C;
    shape0.color = shape1.color = color | (color << 8) | (color << 16);
    vramY = this->vramY;
    shape0.clut = getClut(0x1C0, vramY + 0xF8);
    shape0.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape1.clut = getClut(0x1C0, vramY + 0xF9);
    shape1.tpage = getTPage(0, 2, 0x1C0, vramY);

    for (i = 1; i < 6; i++) {
        s32 x, y, z;

        point = &this->points[i];
        one = 0x1000;
        s = point->unk14;
        x = point->position.vx;
        y = point->position.vy;
        z = point->position.vz;
        matrix.words[1] = 0;
        matrix.words[3] = 0;
        matrix.words[4] = one;
        matrix.m.t[0] = x;
        matrix.m.t[1] = y;
        matrix.m.t[2] = z;
        matrix.words[0] = s & 0xFFFF;
        matrix.words[2] = s & 0xFFFF;
        setModelMatrix(&matrix.m);
        unk10 = point->unk10;
        u = (unk10 & 3) * 48;
        UV_BYTES(shape0.uv0)[0] = UV_BYTES(shape0.uv2)[0] = UV_BYTES(shape1.uv0)[0] = UV_BYTES(shape1.uv2)[0] = u;
        UV_BYTES(shape0.uv1)[0] = UV_BYTES(shape0.uv3)[0] = UV_BYTES(shape1.uv1)[0] = UV_BYTES(shape1.uv3)[0] = u + 0x2F;
        v = ((unk10 & 4) * 12) + 0x40;
        UV_BYTES(shape0.uv0)[1] = UV_BYTES(shape0.uv1)[1] = UV_BYTES(shape1.uv0)[1] = UV_BYTES(shape1.uv1)[1] = v;
        UV_BYTES(shape0.uv2)[1] = UV_BYTES(shape0.uv3)[1] = UV_BYTES(shape1.uv2)[1] = UV_BYTES(shape1.uv3)[1] = v + 0x2F;
        packet = buildPolyFT4(&shape0, packet, ot, zShift + 1);
        packet = buildPolyFT4(&shape1, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* Builds an Unk800A7694 on side (0 or 1) of the Unk800A6EB8 of handle, with identity matrices. */
Unk800A7694 *func_800A7694(Unk800A7694 *this, s32 handle, s32 side) {
    Unk800A6EB8 *parent;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006AF74;
    parent = (Unk800A6EB8 *)getEntityByHandle(handle);
    this->handle = handle;
    this->unk1C.words[0] = 0x1000;
    this->unk1C.words[1] = 0;
    this->unk1C.words[2] = 0x1000;
    this->unk1C.words[3] = 0;
    this->unk1C.words[4] = 0x1000;
    this->unk1C.words[5] = 0;
    this->unk1C.words[6] = 0;
    this->unk1C.words[7] = 0;
    this->unk3C.words[0] = 0x1000;
    this->unk3C.words[1] = 0;
    this->unk3C.words[2] = 0x1000;
    this->unk3C.words[3] = 0;
    this->unk3C.words[4] = 0x1000;
    this->unk3C.words[5] = 0;
    this->unk3C.words[6] = 0;
    this->unk3C.words[7] = 0;
    this->side = side & 1;
    this->unk60 = 0x80;
    this->unk64 = 0;
    this->unk68 = 0;
    this->unk6C = 0;
    this->frames = 0;
    if (parent != NULL) {
        this->vramY = parent->vramY;
    } else {
        this->vramY = 0;
    }
    return this;
}

INCLUDE_ASM("game/nonmatchings/fighters/sakuyamon", func_800A7768);

void func_800A79D0(Unk800A7694 *this, Camera *camera) {
    SVECTOR corners0[4];
    SVECTOR corners1[4];
    PolyFT4Shape shape0;
    PolyFT4Shape shape1;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 z;
    s32 u;
    s32 i;
    s32 vramY;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    z = 0x30;
    if (this->side != 0) {
        z = 0x10;
    }

    corners0[0].vx = -0x20;
    corners0[0].vy = -0x20;
    corners0[0].vz = -z;
    corners0[1].vx = 0x20;
    corners0[1].vy = -0x20;
    corners0[1].vz = -z;
    corners0[2].vx = -0x20;
    corners0[2].vy = 0x40;
    corners0[2].vz = -z;
    corners0[3].vx = 0x20;
    corners0[3].vy = 0x40;
    corners0[3].vz = -z;

    corners1[0].vx = -0x20;
    corners1[0].vy = -0x20;
    corners1[0].vz = z;
    corners1[1].vx = 0x20;
    corners1[1].vy = -0x20;
    corners1[1].vz = z;
    corners1[2].vx = -0x20;
    corners1[2].vy = 0x40;
    corners1[2].vz = z;
    corners1[3].vx = 0x20;
    corners1[3].vy = 0x40;
    corners1[3].vz = z;

    shape0.flags = 0;
    shape1.flags = 0;
    shape0.corners[0] = &corners0[0];
    shape0.corners[1] = &corners0[1];
    shape0.corners[2] = &corners0[2];
    shape0.corners[3] = &corners0[3];
    shape0.color = 0x808080;

    u = ((this->side << 7) + (this->unk64 << 4)) & 0xFF;
    vramY = this->vramY;
    UV_BYTES(shape0.uv0)[0] = UV_BYTES(shape0.uv2)[0] = u;
    UV_BYTES(shape0.uv1)[0] = UV_BYTES(shape0.uv3)[0] = u + 0xF;
    UV_BYTES(shape0.uv0)[1] = UV_BYTES(shape0.uv1)[1] = 0xE0;
    UV_BYTES(shape0.uv2)[1] = UV_BYTES(shape0.uv3)[1] = 0xF7;
    shape0.clut = getClut(0x1C0, vramY + 0xF8);
    shape0.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);

    shape1 = shape0;
    shape1.corners[0] = &corners1[0];
    shape1.corners[1] = &corners1[1];
    shape1.corners[2] = &corners1[2];
    shape1.corners[3] = &corners1[3];

    setModelMatrix(&this->unk1C.m);
    for (i = 0; i < 2; i++) {
        packet = buildPolyFT4(&shape0, packet, ot, zShift);
        packet = buildPolyFT4(&shape1, packet, ot, zShift);
    }

    u = (u + 0x40) & 0xFF;
    UV_BYTES(shape0.uv0)[0] = UV_BYTES(shape0.uv2)[0] = UV_BYTES(shape1.uv0)[0] = UV_BYTES(shape1.uv2)[0] = u;
    UV_BYTES(shape0.uv1)[0] = UV_BYTES(shape0.uv3)[0] = UV_BYTES(shape1.uv1)[0] = UV_BYTES(shape1.uv3)[0] = u + 0xF;
    setModelMatrix(&this->unk3C.m);
    for (i = 0; i < 2; i++) {
        packet = buildPolyFT4(&shape0, packet, ot, zShift);
        packet = buildPolyFT4(&shape1, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* Builds the entity func_800A5F94 spawns: a hit part (damage word 0x800001, radius 0) at position on the fighter's
 * side, starting from point. */
Unk800A7F88 *func_800A7C90(Unk800A7F88 *this, Fighter *fighter, VECTOR *point, Vec3 *position) {
    s32 sx, sy, sz;
    s32 x, y, z;
    Fight *list;

    entityInit(&this->entity, ENTITY_KIND_FIGHTER_OBJECT);
    /* ZERO_VECTOR is a VECTOR; only its first three words are read here */
    Hit_init(&this->unk18, fighter, 0x800001, (Vec3 *)&ZERO_VECTOR, 0);
    this->unk18.vtable = D_8006AF2C;
    this->entity.vtable = &D_8006AF4C;
    CollisionSphere_init(&this->part, position, 0, &this->unk18);
    this->fighterHandle = entityGetHandle(&fighter->entity);
    sx = point->vx;
    sy = point->vy;
    sz = point->vz;
    this->start.vx = sx;
    this->start.vy = sy;
    this->start.vz = sz;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->unkA4 = 0;
    this->unkA8 = 0;
    this->unkAC = 0;
    this->unkB0 = 0;
    this->unk94.vx = x;
    this->unk94.vy = y;
    this->unk94.vz = z;
    this->vramY = Fighter_getVramY(fighter);
    list = Fighter_getScene(fighter);
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(list, &this->part.link);
    } else {
        Fight_addSide1Shape(list, &this->part.link);
    }
    this->part.entity = &this->entity;
    return this;
}

void func_800A7DD4(Unk800A7F88 *this, s32 arg) {
    Fighter *fighter = (Fighter *)getEntityByHandle(this->fighterHandle);

    switch (this->unkAC) {
    case 0:
        if (fighter != NULL && !Fighter_isAttackIdle(fighter)) {
            this->start.vx += (this->unk94.vx - this->start.vx) >> 2;
            this->start.vy += (this->unk94.vy - this->start.vy) >> 2;
            this->start.vz += (this->unk94.vz - this->start.vz) >> 2;
            this->unkA8 += (0x40 - this->unkA8) >> 2;
            this->part.position.vx = this->start.vx;
            this->part.position.vy = this->start.vy;
            this->part.position.vz = this->start.vz;
            this->part.radius = this->unkA8;
        } else {
            ListNode *link = &this->part.link;
            this->part.link.next->prev = this->part.link.prev;
            link->prev->next = this->part.link.next;
            this->part.link.next = link;
            this->part.link.prev = link;
            this->unkAC = 2;
        }
        break;
    case 1:
        func_800A8150(this, arg);
        func_800A7FEC(this);
        if (this->unkB0 >= 17) {
            goto delete;
        }
        break;
    case 2:
        if ((this->unkA8 -= 2) <= 0) {
            goto delete;
        }
        break;
    }
    this->unkA4 = this->unkB0 & 7;
    this->unkB0++;
    return;

delete:
    entityDelete(&this->entity);
}

/* The second base's Hit_apply with arg, then disables the part when getHitFighter finds an entity in arg and 0xAC is
 * 0. */
void func_800A7F88(Unk800A7F88 *this, void *arg) {
    Hit_apply(&this->unk18, arg);
    if (getHitFighter(arg) != NULL && this->unkAC == 0) {
        this->part.flags.bits.disabled = 1;
    }
}

/* Moves the part to start + unk94 * unkB0 / 4, scales its radius to |unk94| * unkB0 / 4, and disables it when unkB0
 * is not a multiple of 4. */
void func_800A7FEC(Unk800A7F88 *this) {
    Vec3 pos;
    s32 step;
    s32 r;

    r = vecGetLength((VECTOR *)&this->unk94) * 4;
    step = this->unkB0;
    r = (r * step) / 16;
    pos.vx = this->start.vx + (this->unk94.vx * step) / 4;
    pos.vy = this->start.vy + (this->unk94.vy * step) / 4;
    pos.vz = 0;
    this->part.position.vx = pos.vx;
    this->part.position.vz = 0;
    this->part.radius = r;
    this->part.position.vy = pos.vy;
    this->part.flags.bits.disabled = (step & 3) != 0;
}

/* Keeps vec at 0x94, clears 0xA8 and 0xB0, counts the call in 0xAC, and sets the second base's vector to
 * vec's unit direction with x doubled, y quadrupled and z cleared, and its word at 0x8 to unk8. */
void func_800A80B4(Unk800A7F88 *this, VECTOR *vec, s32 unk8) {
    VECTOR dir;
    s32 x, y, z;

    x = vec->vx;
    y = vec->vy;
    z = vec->vz;
    this->unkA8 = 0;
    this->unkB0 = 0;
    this->unk94.vx = x;
    this->unk94.vy = y;
    this->unk94.vz = z;
    this->unkAC++;
    vecNormalize(&dir, vec);
    dir.vx <<= 1;
    dir.vy <<= 2;
    dir.vz = 0;
    Hit_setKnockback(&this->unk18, &dir);
    Hit_set(&this->unk18, unk8, 0);
}

struct Unk800A83E0 *func_800A83E0(struct Unk800A83E0 *this, Vec3 *position, Vec3 *velocity, Vec3 *target,
                                  s32 steerFrames, s32 vramY);

/* Spawns a ring of 8 Unk800A83E0 projectiles around the axis of unk94, rotated by unkB0 * 0x80 + i * 0x200. */
void func_800A8150(Unk800A7F88 *this, s32 arg) {
    VECTOR baseVel;
    VECTOR axis;
    MATRIX m;
    VECTOR vel;
    VECTOR *dir = (VECTOR *)&this->unk94;
    s32 angle;
    s32 i;

    vecNormalize(&axis, dir);
    matrixInitRotationZ(&m, 0x280);
    matrixTransformVec(&m, &baseVel, dir);
    angle = this->unkB0 << 7;
    for (i = 0; i < 8; i++) {
        Entity *child;

        matrixInitInverseRotationAxis(&m, &axis, angle);
        matrixTransformVec(&m, &vel, &baseVel);
        child = NEW_ENTITY(0x60, func_800A83E0, &this->start, (Vec3 *)&vel, (Vec3 *)dir, 17 - this->unkB0,
                           this->vramY);
        entityAddSibling(&this->entity, child);
        angle += 0x200;
    }
}

INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AC5C);

extern SVECTOR D_8006AC5C[4];

/* Draws Unk800A7F88's sprite quad at start scaled by unkA8, selecting the 48x48 frame from unkA4. */
void func_800A8274(Unk800A7F88 *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    void *packet;
    s32 unkA4;
    u8 u;
    u8 v;
    s32 vramY;
    s32 scale = this->unkA8;

    if (scale <= 0) {
        return;
    }
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setTranslationSak(m.m.t, &this->start);
    m.words[0] = (u16)scale;
    m.words[1] = 0;
    m.words[2] = (u16)scale;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    setModelMatrix(&m.m);
    shape.flags = 0;
    shape.corners[0] = &D_8006AC5C[0];
    shape.corners[1] = &D_8006AC5C[1];
    shape.corners[2] = &D_8006AC5C[2];
    shape.corners[3] = &D_8006AC5C[3];
    shape.color = 0x808080;
    unkA4 = this->unkA4;
    u = (unkA4 & 3) * 48;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv3)[0] = u + 0x2F;
    UV_BYTES(shape.uv1)[0] = u + 0x2F;
    v = (unkA4 & 4) * 12 + 0x40;
    UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv0)[1] = v;
    UV_BYTES(shape.uv3)[1] = v + 0x2F;
    UV_BYTES(shape.uv2)[1] = v + 0x2F;
    vramY = this->vramY;
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.tpage = getTPage(0, 0, 0x1C0, vramY);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

extern EntityVtable D_8006AF04;

/* The entity class of vtable D_8006AF04 (0x60 bytes) that func_800A8150 spawns: it moves by its velocity, steered
 * toward its steer vector for steerFrames ticks (func_800A84E4), growing and fading. */
typedef struct Unk800A83E0 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ s32 positionPad;
    /* 0x28 */ Vec3 velocity;
    /* 0x34 */ s32 velocityPad;
    /* 0x38 */ Vec3 steer;       /* target less velocity at first; the velocity takes a tenth of the gap a tick */
    /* 0x44 */ s32 steerPad;
    /* 0x48 */ s32 size;         /* 0x60 at first, + 4 a tick */
    /* 0x4C */ s32 animFrame;    /* 0 to 7 */
    /* 0x50 */ s32 angle;        /* the velocity's (ratan2) */
    /* 0x54 */ s32 brightness;   /* 0xFF at first, - 12 a tick; the entity deletes itself at 0 */
    /* 0x58 */ s32 steerFrames;  /* at least 1 */
    /* 0x5C */ s32 unk5C;  /* the spawner's vramY */
} Unk800A83E0;

/* Builds the entity at position with velocity, steering toward target for steerFrames ticks (at least 1). The match
 * depends on each vector read whole into its own block's locals before it is stored (as vecCopy and vecSub do) and
 * on the clamp written as a conditional expression. */
Unk800A83E0 *func_800A83E0(Unk800A83E0 *this, Vec3 *position, Vec3 *velocity, Vec3 *target, s32 steerFrames,
                           s32 arg5) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006AF04;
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
    {
        s32 x = target->vx;
        s32 y = target->vy;
        s32 z = target->vz;

        x -= velocity->vx;
        y -= velocity->vy;
        z -= velocity->vz;
        this->steer.vx = x;
        this->steer.vy = y;
        this->steer.vz = z;
    }
    this->size = 0x60;
    this->animFrame = 0;
    this->angle = ratan2(velocity->vy, velocity->vx);
    this->brightness = 0xFF;
    this->steerFrames = steerFrames > 0 ? steerFrames : 1;
    this->unk5C = arg5;
    return this;
}

/* Moves by velocity, steers toward steer for steerFrames (else damps velocity by 1/4), grows size by 4, advances
 * animFrame, fades brightness by 12, and deletes itself at 0. */
void func_800A84E4(Unk800A83E0 *this) {
    s32 x = this->position.vx, y = this->position.vy, z = this->position.vz;
    s32 vx = this->velocity.vx, vy = this->velocity.vy, vz = this->velocity.vz;

    x += vx;
    y += vy;
    z += vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    if (--this->steerFrames >= 0) {
        s32 sx = this->steer.vx;
        s32 sy = this->steer.vy;
        s32 sz = this->steer.vz;
        s32 nvx = vx + (sx - vx) / 10;
        s32 nvy = vy + (sy - vy) / 10;
        s32 nvz = vz + (sz - vz) / 10;

        this->velocity.vx = nvx;
        this->velocity.vy = nvy;
        this->velocity.vz = nvz;
        this->steer.vx = sx - sx / 20;
        this->steer.vy = sy - sy / 20;
        this->steer.vz = sz - sz / 20;
        this->angle = ratan2(nvy, nvx) + 0x500;
    } else {
        this->velocity.vx = vx - (vx >> 2);
        this->velocity.vy = vy - (vy >> 2);
        this->velocity.vz = vz - (vz >> 2);
    }
    this->size += 4;
    this->animFrame = (this->animFrame + 1) & 7;
    this->brightness -= 12;
    if (this->brightness <= 0 && this != NULL) {
        this->entity.vtable->destroy.func(
            (u8 *)&this->entity + this->entity.vtable->destroy.delta, DESTROY_DELETE);
    }
}

void func_800A86A8(Unk800A83E0 *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    MATRIX *mp;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 animFrame;
    s32 u;
    u8 v;
    s32 brightness;
    s32 vramY;

    mp = &m.m;
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setTranslationSak(m.m.t, &this->position);
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    matrixSetRotationZ(mp, this->angle);
    matrixScale(mp, this->size, this->size, 0x1000);
    setModelMatrix(mp);
    shape.flags = 0;
    shape.corners[0] = &SQUARE_CORNERS[0];
    shape.corners[1] = &SQUARE_CORNERS[1];
    shape.corners[2] = &SQUARE_CORNERS[2];
    shape.corners[3] = &SQUARE_CORNERS[3];
    animFrame = this->animFrame;
    u = (animFrame & 3) * 48;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv3)[0] = u + 0x2F;
    UV_BYTES(shape.uv1)[0] = u + 0x2F;
    v = (animFrame & 4) * 12 + 0x40;
    UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv0)[1] = v;
    UV_BYTES(shape.uv3)[1] = v + 0x2F;
    UV_BYTES(shape.uv2)[1] = v + 0x2F;
    brightness = this->brightness;
    vramY = this->unk5C;
    shape.color = brightness | (brightness << 8) | ((brightness - (brightness >> 2) + 0x3F) << 16);
    shape.clut = getClut(0x1C0, vramY + 0xFA);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    if (brightness < 0x40) {
        shape.flags = 9;
    }
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Builds the special move 3's effect for fighter, its fields 0; its one caller (Sakuyamon_spawnSpecial3Effect) also
 * passes a position, which it does not read. */
SakuyamonSpecial3Effect *SakuyamonSpecial3Effect_init(SakuyamonSpecial3Effect *this, Fighter *fighter,
                                                      VECTOR *position) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &SAKUYAMON_SPECIAL3_EFFECT_VTABLE;
    this->fighter = fighter;
    this->position.vx = 0;
    this->position.vy = 0;
    this->position.vz = 0;
    this->position.pad = 0;
    this->unk2C = 0;
    this->unk30 = 0;
    this->unk34 = 0;
    this->unk38 = 0;
    this->unk3C = 0;
    this->state = 0;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

s32 Fighter_isInvulnerable(Fighter *this);
Unk800A9944 *func_800A926C(Unk800A9944 *this, Fighter *fighter, Vec3 *position);

/* Ticks the special move 3 effect: tracks node 19 while state < 3 (jumping to state 3 if the fighter stops attacking,
 * leaves the ground, or enters body state 0x13), steps unk2C/unk30/unk34 through states 0..3, spawns func_800A926C
 * and deletes itself once unk2C <= 0, holds a nearby vulnerable opponent, and advances unk3C, unk38, and frames. */
void SakuyamonSpecial3Effect_tick(SakuyamonSpecial3Effect *this) {
    s32 done = 0;
    Fighter *opponent;

    if (Fighter_isAttackIdle(this->fighter) || !Fighter_isOnGround(this->fighter) ||
        Fighter_getBodyStateId(this->fighter) == 0x13) {
        done = 1;
    }
    if (this->state < 3) {
        Fighter_getNodePosition(this->fighter, &this->position, 19, &D_8006B198);
        if (done != 0) {
            this->state = 3;
        }
    }
    switch (this->state) {
    case 0:
        this->unk2C += (0x308 - this->unk2C) >> 3;
        if (this->unk2C >= 0x300) {
            this->state = 1;
        }
        break;
    case 1:
        this->unk30 += (0x304 - this->unk30) >> 2;
        if (this->unk30 > 0x200) {
            this->unk34 += (0x308 - this->unk34) >> 3;
        }
        if (this->frames >= 0x3D) {
            this->state++;
        }
        break;
    case 2:
        this->unk2C += 0x10;
        if (this->unk2C >= 0x380) {
            this->state = 3;
        }
        break;
    case 3:
        this->unk30 -= this->unk30 >> 2;
        this->unk2C = (this->unk2C - (this->unk30 >> 2)) >> 1;
        if (this->unk2C <= 0) {
            Entity *child = allocEntityMemory(0xD8);
            if (child != NULL) {
                func_800A926C(entityOperatorNewAt(0xD8, child), this->fighter, (Vec3 *)&this->position);
            }
            entityAddSibling(&this->entity, child);
            if (this != NULL) {
                this->entity.vtable->destroy.func(
                    (u8 *)&this->entity + this->entity.vtable->destroy.delta, DESTROY_DELETE);
            }
            return;
        }
        break;
    }
    opponent = Fighter_getOpponent(this->fighter);
    if (!Fighter_isInvulnerable(opponent)) {
        s32 reach = Fighter_getParams(opponent)->height + 0x40;
        Vec3 diff;
        s32 x, y, z;

        func_8007A650(opponent, &diff);
        x = diff.vx;
        y = diff.vy;
        z = diff.vz;
        x -= this->position.vx;
        y -= this->position.vy;
        z -= this->position.vz;
        diff.vx = x;
        diff.vy = y;
        diff.vz = z;
        if (abs(diff.vx) < this->unk2C + reach && abs(diff.vy) < reach) {
            Fighter_hold(opponent, 4);
        }
    }
    this->unk3C++;
    if (this->unk3C >= 6) {
        this->unk3C = 0;
    }
    this->unk38 += 0x20;
    this->frames++;
}

/* The draw of the entities of SAKUYAMON_SPECIAL3_EFFECT_VTABLE: SakuyamonSpecial3Effect_drawDisc, then
 * func_800A8F80. */
void SakuyamonSpecial3Effect_draw(Entity *this, s32 arg) {
    SakuyamonSpecial3Effect_drawDisc(this, arg);
    func_800A8F80(this, arg);
}

INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AC7C);

/* The 3 by 3 grid of points the four quads of SakuyamonSpecial3Effect_drawDisc span. */
extern SVECTOR D_8006AC7C[3][3];

static inline void setMatrixTranslation(long *t, VECTOR *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 3 effect's disc: a 2 by 2 grid of quads (one 64 by 64 picture) turned four times by a
 * quarter about y, scaled by unk2C and turned by unk38, then again tinted and turned the other way. */
void SakuyamonSpecial3Effect_drawDisc(Entity *arg, s32 cameraArg) {
    SakuyamonSpecial3Effect *this = (SakuyamonSpecial3Effect *)arg;
    Camera *camera = (Camera *)cameraArg;
    PolyFT4Shape shapes[4];
    MatrixWords m;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 vramY;
    u16 clut;
    u16 tintClut;
    u16 tpage;
    s32 scale;
    s32 angle;
    PolyFT4Shape *cell;
    PolyFT4Shape *shape;
    s32 left;
    s32 i;
    s32 row;
    s32 column;

    ot = camera->ot.slots;
    zShift = camera->zShift;
    vramY = this->vramY;
    packet = PRIM_BUFFER_FREE;
    clut = getClut(0x1C0, vramY + 0xFB);
    tintClut = getClut(0x1C0, vramY + 0xFC);
    tpage = getTPage(0, 1, 0x1C0, vramY);
    /* The shapes' constructor, inlined: its own cursor (the game's a2; the fill below walks a1). */
    for (cell = shapes, left = 3; left != -1; left--, cell++) {
        cell->flags = 0;
    }
    /* The match depends on the row loop's shape: the game computes row + 1 at the top of a row, after the column
     * reset, and copies it back at the end (the row is not a biv, so row * 24 is recomputed per row). */
    shape = shapes;
    row = 0;
    while (row < 2) {
        s32 nextRow;
        u8 v;

        column = 0;
        nextRow = row + 1;
        v = row * 32;
        while (column < 2) {
            u8 u = column * 32;

            shape->corners[0] = &D_8006AC7C[row][column];
            shape->corners[1] = &D_8006AC7C[row][column + 1];
            shape->corners[2] = &D_8006AC7C[row + 1][column];
            shape->corners[3] = &D_8006AC7C[row + 1][column + 1];
            UV_BYTES(shape->uv0)[0] = UV_BYTES(shape->uv2)[0] = u;
            UV_BYTES(shape->uv1)[0] = UV_BYTES(shape->uv3)[0] = u | 0x1F; /* the game ors the 31 in */
            shape->color = 0x4080FF;
            UV_BYTES(shape->uv0)[1] = UV_BYTES(shape->uv1)[1] = v;
            UV_BYTES(shape->uv2)[1] = UV_BYTES(shape->uv3)[1] = v | 0x1F;
            shape->clut = clut;
            shape->tpage = tpage;
            shape->flags = (shape->flags & ~3) | 9;
            column++;
            shape++;
        }
        row = nextRow;
    }
    scale = this->unk2C;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    setMatrixTranslation(m.m.t, &this->position);
    angle = this->unk38;
    matrixScale(&m.m, scale, scale, scale);
    matrixRotateY(&m.m, angle);
    for (i = 0; i < 4; i++) {
        setModelMatrix(&m.m);
        packet = buildPolyFT4(&shapes[0], packet, ot, zShift);
        packet = buildPolyFT4(&shapes[1], packet, ot, zShift);
        packet = buildPolyFT4(&shapes[2], packet, ot, zShift);
        packet = buildPolyFT4(&shapes[3], packet, ot, zShift);
        matrixRotateY(&m.m, 0x400);
    }
    for (i = 0; i < 4; i++) {
        shapes[i].color = 0xFF8040;
        shapes[i].clut = tintClut;
    }
    matrixRotateY(&m.m, -angle * 2);
    for (i = 0; i < 4; i++) {
        setModelMatrix(&m.m);
        packet = buildPolyFT4(&shapes[0], packet, ot, zShift);
        packet = buildPolyFT4(&shapes[1], packet, ot, zShift);
        packet = buildPolyFT4(&shapes[2], packet, ot, zShift);
        packet = buildPolyFT4(&shapes[3], packet, ot, zShift);
        matrixRotateY(&m.m, 0x400);
    }
    PRIM_BUFFER_FREE = packet;
}


INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006ACC4);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006ACCC);

extern const u8 D_8006ACC4[];
extern const u8 D_8006ACCC[];

static inline void setIdentityAtSK(MatrixWords *m, VECTOR *pos, s32 one) {
    s32 x = pos->vx;
    s32 y = pos->vy;
    s32 z = pos->vz;
    m->words[0] = one;
    m->words[1] = 0;
    m->words[2] = one;
    m->words[3] = 0;
    m->words[4] = one;
    m->m.t[0] = x;
    m->m.t[1] = y;
    m->m.t[2] = z;
}

void func_800A8F80(Entity *arg, s32 cameraArg) {
    SakuyamonSpecial3Effect *this = (SakuyamonSpecial3Effect *)arg;
    Camera *camera = (Camera *)cameraArg;
    s32 scales[5];
    SVECTOR corners[4];
    PolyFT4Shape shape;
    MatrixWords matrix;
    s32 angles[2];
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    u32 r;
    s32 unk3C;
    s32 vramY;
    s16 y;
    u8 u, v;
    s32 i, j;
    s32 one = 0x1000;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    unk2C = this->unk2C;
    unk30 = this->unk30;
    unk34 = this->unk34;
    memset(scales, 0, sizeof(scales));

    scales[0] = (unk2C * 63) >> 6;
    scales[1] = (unk2C * 44) >> 6;
    scales[2] = (unk2C * 18) >> 6;
    y = -unk30;
    r = unk34 + 0x1000;
    corners[0].vx = 0;
    corners[0].vy = y;
    corners[1].vx = r >> 1;
    corners[1].vy = y;
    corners[1].vz = (r * 0xDDB) >> 12;
    corners[0].vz = r;
    corners[2].vx = 0;
    corners[2].vy = 0;
    corners[2].vz = one;
    corners[3].vx = 0x800;
    corners[3].vy = 0;
    corners[3].vz = 0xDDB;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x4C102C;

    unk3C = this->unk3C;
    vramY = this->vramY;
    u = D_8006ACC4[unk3C];
    v = D_8006ACCC[unk3C];
    shape.clut = getClut(0x1C0, vramY + 0xFD);
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0x1F;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.flags = 9;

    setIdentityAtSK(&matrix, &this->position, one);
    angles[0] = (-this->unk38) >> 1;
    angles[1] = -angles[0];

    for (i = 0; i < 5; i++) {
        u16 s = scales[i];
        matrix.words[1] = 0;
        matrix.words[3] = 0;
        matrix.words[0] = s;
        matrix.words[2] = s;
        matrix.words[4] = s;
        matrixRotateY(&matrix.m, angles[i & 1]);
        for (j = 0; j < 12; j++) {
            matrixRotateY(&matrix.m, 0x155);
            setModelMatrix(&matrix.m);
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006ACD4);

void func_800A94D0(Unk800A9944 *this);

static const CVECTOR D_8006AE3C = { 0x43, 0xE0, 0x98, 0 };
Unk800A9944 *func_800A926C(Unk800A9944 *this, Fighter *fighter, Vec3 *position) {
    Hit *hit;
    s32 x, y, z;
    CVECTOR color;
    s32 i;
    u8 *p;
    ListNode *link;
    Fight *scene;

    entityInit(&this->entity, ENTITY_KIND_FIGHTER_OBJECT);
    hit = &this->unk18;
    Hit_init(hit, fighter, 0, (Vec3 *)&ZERO_VECTOR, 0);
    this->unk18.vtable = D_8006AE8C;
    this->entity.vtable = &D_8006AEAC;
    CollisionSphere_init(&this->unk38, position, 0, hit);
    this->fighter = fighter;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    color = D_8006AE3C;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->color = color;
    this->window.x = 0x40;
    this->window.y = 0;
    this->window.w = 0x40;
    this->window.h = 0x40;
    this->facing = Fighter_getFacing(fighter);
    this->damage = 0x6000;
    this->radius = 0;
    this->shade = 0x80;
    this->radiusWobble = 0;
    this->shadeWobble = 0;
    this->state = 0;
    this->frame = 0;
    this->vramY = Fighter_getVramY(fighter);
    i = 4;
    this->clut = getClut(0x1C0, (u16)this->vramY + 0xFD);
    p = &this->columnU[4];
    for (; i >= 0; i--) {
        *p-- = 0;
    }
    link = &this->unk38.link;
    {
        u8 *p2;

        i = 8;
        p2 = &this->rowV[8];
        for (; i >= 0; i--) {
            *p2-- = 0;
        }
    }
    scene = Fighter_getScene(fighter);
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(scene, link);
    } else {
        Fight_addSide1Shape(scene, link);
    }
    this->unk38.entity = &this->entity;
    func_800A94D0(this);
    return this;
}

/* The destructor of func_800A926C's class: stops its sound, takes its member at 0x38 out of its list. */
void func_800A9428(Unk800A9944 *this, s32 flags) {
    ListNode *link;

    this->unk18.vtable = D_8006AE8C;
    this->entity.vtable = &D_8006AEAC;
    stopSound(this->unkD4);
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

/* Plays sound 0xD4 and keeps its handle at 0xD4 (func_800A926C's class; the destructor stops it). */
void func_800A94D0(Unk800A9944 *this) {
    this->unkD4 = soundControlPlaySound(&SOUND_CONTROL, 0xD4, 0);
}

/* The class func_800A9C4C constructs (virtual table D_8006AE64). */
typedef struct Unk800A9C4C {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 unk28; /* three RANDOM values */
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38; /* eases towards 0x804 (func_800A9D0C) */
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 vramY; /* Fighter_getVramY of the owner */
} Unk800A9C4C;

Unk800A9C4C *func_800A9C4C(Unk800A9C4C *this, Fighter *fighter, Vec3 *position);

/* listRemove(&this->unk38.link), in the access order the game's compiler used */
static inline void unlinkSphere(Unk800A9944 *this) {
    ListNode *node = &this->unk38.link;

    this->unk38.link.next->prev = this->unk38.link.prev;
    node->prev->next = this->unk38.link.next;
    this->unk38.link.next = node;
    this->unk38.link.prev = node;
}

/* Normalizes v in place (vecNormalize). The match depends on it: its pointer parameter is the pseudo gcse hoists
 * into s1 for both calls that take the knockback's address. */
static inline void vecNormalizeSelf(VECTOR *v) {
    vecNormalize(v, v);
}

/* The tick of func_800A926C's ball: follows the character's node 19 until the move ends (then bursts, state 2); it
 * grows to 0x700 (state 0), sheds a func_800A9C4C spark every 4 frames (state 1), and fades out (state 2), deleted
 * under shade 8. Every frame it scrolls its texture, knocks toward the opponent, wobbles and updates its sphere. */
void func_800A9508(Unk800A9944 *this) {
    s32 done = 0;
    Entity *child;
    s32 target;
    s32 diff;
    s32 fade;
    s32 shade;
    s32 u;
    s32 i;
    VECTOR knockback;
    s32 x, y, z;

    if (Fighter_isAttackIdle(this->fighter) || !Fighter_isOnGround(this->fighter) ||
        Fighter_getBodyStateId(this->fighter) == FIGHTER_STATE_HELD) {
        done = 1;
    }
    if (this->state < 2) {
        Fighter_getNodePosition(this->fighter, (VECTOR *)&this->position, 19, &D_8006B198);
        if (done != 0) {
            child = allocEntityMemory(0x3C);
            if (child != NULL) {
                func_800C6088(entityOperatorNewAt(0x3C, child), 9, &this->position, this->radius, 0x20, -0x50,
                              *(s32 *)&this->color);
            }
            entityAddSibling(&this->entity, child);
            if (this->state > 0) {
                unlinkSphere(this);
            }
            this->state = 2;
        }
    }
    switch (this->state) {
    case 0:
        this->radius += (0x704 - this->radius) >> 2;
        if (this->radius >= 0x700) {
            this->state = 1;
        }
        break;
    case 1:
        if ((this->frame & 3) == 0) {
            child = allocEntityMemory(0x44);
            if (child != NULL) {
                func_800A9C4C(entityOperatorNewAt(0x44, child), this->fighter, &this->position);
            }
            entityAddSibling(&this->entity, child);
        }
        break;
    case 2:
        if (this->radius >= 0x700) {
            target = 0x900;
        } else {
            target = 0x400;
        }
        diff = target - this->radius;
        this->radius += diff >> 3;
        fade = abs(diff) >> 2;
        if (fade < 0x80) {
            shade = fade;
        } else {
            shade = 0x80;
        }
        this->shade = shade;
        if (shade < 0x40) {
            unlinkSphere(this);
        }
        if (this->shade < 8) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    /* scrolls the texture: columns 0x10 apart, rows 8 apart, mirrored when facing left */
    u = (u8)this->frame & 0x3F;
    if (this->facing < 0) {
        u = (0x3F - u) & 0xFF;
    }
    for (i = 0; i < 5; i++) {
        this->columnU[i] = u + i * 0x10;
    }
    for (i = 0; i < 9; i++) {
        this->rowV[i] = u + i * 8;
    }
    func_8007A6CC(this->fighter, (Vec3 *)&knockback);
    x = knockback.vx;
    y = knockback.vy;
    z = knockback.vz;
    x -= this->position.vx;
    y -= this->position.vy;
    z -= this->position.vz;
    knockback.vx = x;
    knockback.vy = y;
    knockback.vz = z;
    vecNormalizeSelf(&knockback);
    knockback.vz = 0;
    knockback.vx <<= 2;
    knockback.vy <<= 2;
    Hit_setKnockback(&this->unk18, &knockback);
    Hit_set(&this->unk18, this->damage | 0x47B00000, 1);
    this->unk38.flags.bits.disabled = (this->frame & 3) != 0;
    this->unk38.position = this->position;
    this->unk38.radius = this->radius;
    this->radiusWobble = COS_SIN_TABLE[(this->frame << 10) & 0xFFF].sin >> 9;
    this->shadeWobble = ((this->shade >> 2) * COS_SIN_TABLE[(this->frame << 7) & 0xFFF].sin) >> 12;
    this->frame++;
}

/* The second base's Hit_apply with arg, then halves its damage when getHitFighter finds an entity in arg. */
void func_800A9944(Unk800A9944 *this, void *arg) {
    Hit_apply(&this->unk18, arg);
    if (getHitFighter(arg) != NULL) {
        this->damage >>= 1;
    }
}

extern SVECTOR D_8006ACD4[9][5];

static inline void setTranslationSK(long *dst, Vec3 *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;
    dst[0] = x;
    dst[1] = y;
    dst[2] = z;
}

/* Draws func_800A926C's ball: the 8 x 4 quads of the D_8006ACD4 grid, scaled by radius + radiusWobble (half of it
 * in z) at the position, textured from columnU and rowV inside its window, at shade + shadeWobble. */
void func_800A9998(Entity *arg, s32 cameraArg) {
    Unk800A9944 *this = (Unk800A9944 *)arg;
    Camera *camera = (Camera *)cameraArg;
    MATRIX m;
    MATRIX *mp = &m;
    PolyFT4Shape shape;
    u8 *packet;
    u_long *ot;
    s32 shift;
    s32 scale;
    s32 shade;
    s32 r, g, b;
    s32 i, j;

    packet = PRIM_BUFFER_FREE;
    scale = this->radius + this->radiusWobble;
    m = camera->view->rotation;
    shade = this->shade + this->shadeWobble;
    setTranslationSK(m.t, &this->position);
    ot = camera->ot.slots;
    shift = camera->zShift;
    matrixScale(mp, scale, scale, scale >> 1);
    setModelMatrix(mp);

    r = (this->color.r * shade) >> 8;
    g = (this->color.g * shade) >> 8;
    b = (this->color.b * shade) >> 8;
    shape.flags = 9;
    shape.clut = this->clut;
    shape.tpage = (((this->vramY & 0x100) >> 4) | 0x27) | (((u16)this->vramY & 0x200) << 2);
    shape.color = r | (g << 8) | (b << 16);

    for (i = 0; i < 8; i++) {
        for (j = 0; j < 4; j++) {
            u8 u0, u1, v0, v1;
            shape.corners[0] = &D_8006ACD4[i][j];
            shape.corners[1] = &D_8006ACD4[i][j + 1];
            shape.corners[2] = &D_8006ACD4[i + 1][j];
            shape.corners[3] = &D_8006ACD4[i + 1][j + 1];
            u0 = this->columnU[j];
            v0 = this->rowV[i];
            u1 = this->columnU[j + 1];
            v1 = this->rowV[i + 1];
            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u0;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u1;
            UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v0;
            UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v1;
            packet = buildPolyFT4Windowed(&shape, packet, ot, shift, &this->window);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

extern EntityVtable D_8006AE64;

/* Constructs the entity of virtual table D_8006AE64 for fighter at position, with three random words. */
Unk800A9C4C *func_800A9C4C(Unk800A9C4C *this, Fighter *fighter, Vec3 *position) {
    s32 x, y, z;
    s32 random0, random1, random2;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006AE64;
    /* The match depends on reading position whole (a struct copy: 26 diffs) and on drawing the three random
     * words before storing any. */
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    random0 = mersenneTwisterGenerate(&RANDOM);
    random1 = mersenneTwisterGenerate(&RANDOM);
    random2 = mersenneTwisterGenerate(&RANDOM);
    this->unk28 = random0;
    this->unk2C = random1;
    this->unk30 = random2;
    this->unk38 = 0;
    this->unk3C = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The tick of func_800A9C4C's entity: 0x38 eases a quarter of the way to 0x804 every frame, and the
 * entity deletes itself once it reaches 0x800. */
void func_800A9D0C(Unk800A9C4C *this) {
    this->unk38 += (0x804 - this->unk38) >> 2;
    if (this->unk38 >= 0x800) {
        entityDelete(&this->entity);
    }
}

INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AE40);

typedef struct {
    s32 words[8];
} AlignedSV4;
extern const AlignedSV4 D_8006AE40;

/* Draws func_800A9C4C's effect as a 4-quad cluster rotated by unk28/unk2C/unk30 and scaled by unk38. */
void func_800A9D70(Unk800A9C4C *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    MatrixWords m;
    MATRIX *mp = &m.m;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 scale;
    s32 intensity;
    s32 vramY;
    s32 one;
    s32 negOne;

    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    *(AlignedSV4 *)corners = D_8006AE40;
    UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv0)[0] = 0;
    UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv1)[0] = 0x3F;
    UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv0)[1] = 0;
    UV_BYTES(shape.uv3)[1] = 0x3F;
    scale = this->unk38;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    vramY = this->vramY;
    intensity = 255 - ((scale * 255) >> 11);
    shape.color = (intensity >> 2) | (intensity << 8) | ((intensity >> 1) << 16);
    UV_BYTES(shape.uv2)[1] = 0x3F;
    shape.clut = getClut(0x1C0, vramY + 0xFB);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    shape.flags = 9;
    setTranslationSak(m.m.t, &this->position);
    one = 0x1000;
    m.words[0] = one;
    m.words[1] = 0;
    m.words[2] = one;
    m.words[3] = 0;
    m.words[4] = one;
    matrixRotateX(mp, this->unk28);
    matrixRotateY(mp, this->unk2C);
    matrixRotateZ(mp, this->unk30);
    matrixScale(mp, scale, scale, scale);
    setModelMatrix(mp);
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[2].vx = one;
    corners[0].vx = one;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    corners[1].vy = one;
    corners[0].vy = one;
    packet = buildPolyFT4(&shape, packet, ot, zShift);
    negOne = -0x1000;
    corners[2].vx = negOne;
    corners[0].vx = negOne;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Sakuyamon's destructor. */
void Sakuyamon_destroy(Entity *this, s32 flags) {
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_8006B03C, which func_800A6220 installs. */
void func_800AA004(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Copies the vector at 0x20 to out and returns out; nothing calls it.
 * The match depends on reading the three words before storing any, as vecCopy does. */
Vec3 *func_800AA04C(Unk800AA04C *this, Vec3 *out) {
    s32 x = this->unk20.vx;
    s32 y = this->unk20.vy;
    s32 z = this->unk20.vz;

    out->vx = x;
    out->vy = y;
    out->vz = z;
    return out;
}

/* The destructor of the entity class of vtable D_8006B00C, which func_800A5AD0 and func_800AA0B4 install. */
void func_800AA06C(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs an object of the entity class of vtable D_8006B00C, which derives from func_800A6220's. */
Unk800A6220 *func_800AA0B4(Unk800A6220 *this, Fighter *fighter) {
    return constructUnk800AA0B4(this, fighter);
}

/* The destructor of the UnkPartsEntity38 class of vtables D_8006AFE4 and D_8006AFC4, which
 * func_800A65F8 installs. */
void func_800AA0E8(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = D_8006AFC4;
    this->entity.vtable = &D_8006AFE4;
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

/* The destructor of the entity class of vtable D_8006AF9C, which func_800A6EB8 installs. */
void func_800AA188(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_8006AF74, which func_800A7694 installs. */
void func_800AA1D0(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the UnkPartsEntity38 class of vtables D_8006AF4C and D_8006AF2C, which
 * func_800A7C90 installs. */
void func_800AA218(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = D_8006AF2C;
    this->entity.vtable = &D_8006AF4C;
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

/* The destructor of the entity class of vtable D_8006AF04, which func_800A83E0 installs. */
void func_800AA2B8(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 3 effect's destructor. */
void SakuyamonSpecial3Effect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_8006AE64, which func_800A9C4C installs. */
void func_800AA348(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AE64);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AE8C);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AEAC);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", SAKUYAMON_SPECIAL3_EFFECT_VTABLE);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AF04);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AF2C);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AF4C);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AF74);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AF9C);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AFC4);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006AFE4);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006B00C);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006B03C);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", SAKUYAMON_VTABLE);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006B198);
INCLUDE_RODATA("game/nonmatchings/fighters/sakuyamon", D_8006B1AC);
