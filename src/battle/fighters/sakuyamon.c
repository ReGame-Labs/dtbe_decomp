/* Sakuyamon (CHARACTER_SAKUYAMON): the fighter createFighter builds for it, its moves, and the entities they spawn:
 * the attacks' trails, the special move 1's controller and its four hitboxes, the special move 2's hitbox, the
 * special move 3's effect and the ball it leaves (a hitbox). */

#include "common.h"
#include <abs.h>
#include "battle/game_classes.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/sin_cos.h"
#include "engine/math/block_copy.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"

/* GCC 2.95's CSE keeps the addresses of the local matrices across the first copy; an empty asm with no operands is
 * the CSE break, as in copy32BytesFixedBarrier (the game recomputes both for the multiply and second copy). */
#define cseBarrier() __asm__ volatile("" : :)

void Sakuyamon_spawnTrail(Fighter *this, s32 arg);
struct SakuyamonSpecial1Trail;
void SakuyamonSpecial1Trail_drawHead(struct SakuyamonSpecial1Trail *this, Camera *camera);
void SakuyamonSpecial1Trail_drawTail(struct SakuyamonSpecial1Trail *this, Camera *camera);
void SakuyamonSpecial3Effect_drawDisc(Entity *this, s32 arg);
void SakuyamonSpecial3Effect_drawCylinders(Entity *this, s32 arg);
extern const VtableEntry SAKUYAMON_SPECIAL2_HITBOX_HIT_VTABLE[];
extern const EntityVtableData SAKUYAMON_SPECIAL2_HITBOX_VTABLE;
extern const VtableEntry SAKUYAMON_SPECIAL1_HITBOX_HIT_VTABLE[];
extern const EntityVtableData SAKUYAMON_SPECIAL1_HITBOX_VTABLE;
extern const EntityVtableData SAKUYAMON_SPECIAL1_EFFECT_VTABLE;
extern const EntityVtableData SAKUYAMON_SPECIAL1_TRAIL_VTABLE;

/* Sakuyamon's class (CHARACTER_SAKUYAMON): special1 keeps the handles of its controller and four hitboxes. */
typedef struct Sakuyamon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 controllerHandle;
    /* 0x4A8 */ s32 hitboxHandles[4]; /* entity handles from Sakuyamon_spawnSpecial1Hitbox */
    /* 0x4B8 */ s32 special2HitboxHandle;
    /* 0x4BC */ s32 special3EffectSpawned;
} Sakuyamon;

/* The special move 1's controller (SAKUYAMON_SPECIAL1_CONTROLLER_VTABLE), steered by the d-pad; the computer's
 * controller derives from it. */
typedef struct SakuyamonSpecial1Controller {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ InputHistory *input; /* the character's (Fighter_getInput) */
    /* 0x20 */ Vec3 position;      /* the character's, at construction */
    /* 0x2C */ u8 unk2C[0x30 - 0x2C];
    /* 0x30 */ VECTOR direction; /* 96 the way the character faces at first; eases to the getDirection one */
} SakuyamonSpecial1Controller;

/* The virtual table of the special move 1's controller and of the computer's. */
typedef struct SakuyamonSpecial1ControllerVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry getDirection; /* (SakuyamonSpecial1Controller *, VECTOR *out): the computer's is
                                          * SakuyamonSpecial1ComputerController_getDirection */
} SakuyamonSpecial1ControllerVtable;

/* a SakuyamonSpecial1Controller virtual table as defined in C, as EntityVtableData */
typedef struct SakuyamonSpecial1ControllerVtableData {
    /* 0x00 */ SakuyamonSpecial1ControllerVtable entries;
    /* 0x28 */ VtableEntry end;
} SakuyamonSpecial1ControllerVtableData;

extern const SakuyamonSpecial1ControllerVtableData SAKUYAMON_SPECIAL1_COMPUTER_CONTROLLER_VTABLE;
extern const SakuyamonSpecial1ControllerVtableData SAKUYAMON_SPECIAL1_CONTROLLER_VTABLE;

SakuyamonSpecial1Controller *SakuyamonSpecial1Controller_init(SakuyamonSpecial1Controller *this, Fighter *fighter);

extern const FighterVtableData SAKUYAMON_VTABLE;

/* The special move 2's hitbox (SakuyamonSpecial2Hitbox_init): a Hit at 0x18 and a sphere that grows at the hand, then
 * sweeps along the throw. */
typedef struct SakuyamonSpecial2Hitbox {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Hit hit;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ CollisionSphere part;
    /* 0x80 */ s32 fighterHandle;
    /* 0x84 */ Vec3 start; /* SakuyamonSpecial2Hitbox_sweep puts the part at start + unk94 * frames / 4 (its asm) */
    /* 0x90 */ s32 startPad;
    /* 0x94 */ Vec3 unk94; /* the part's centre at first */
    /* 0xA0 */ s32 unk94Pad;
    /* 0xA4 */ s32 animFrame;
    /* 0xA8 */ s32 size;
    /* 0xAC */ s32 state;
    /* 0xB0 */ s32 frames;
    /* 0xB4 */ s32 vramY; /* Fighter_getVramY of the fighter */
} SakuyamonSpecial2Hitbox;

void SakuyamonSpecial2Hitbox_sweep(SakuyamonSpecial2Hitbox *this);
void SakuyamonSpecial2Hitbox_spawnEffects(SakuyamonSpecial2Hitbox *this, s32 arg);

extern const VtableEntry SAKUYAMON_SPECIAL3_HITBOX_HIT_VTABLE[];
/* the virtual table of the special move 3's hitbox: an Entity's, and its sound */
typedef struct SakuyamonSpecial3HitboxVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry playSound; /* SakuyamonSpecial3Hitbox_playSound */
} SakuyamonSpecial3HitboxVtable;

/* a SakuyamonSpecial3Hitbox virtual table as defined in C, as EntityVtableData */
typedef struct SakuyamonSpecial3HitboxVtableData {
    /* 0x00 */ SakuyamonSpecial3HitboxVtable entries;
    /* 0x28 */ VtableEntry end;
} SakuyamonSpecial3HitboxVtableData;

extern const SakuyamonSpecial3HitboxVtableData SAKUYAMON_SPECIAL3_HITBOX_VTABLE;

typedef struct SakuyamonSpecial3Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ VECTOR position; /* the character's node 19 (offset SAKUYAMON_SPECIAL3_NODE), while state is
                                 * below 3 */
    /* 0x2C */ s32 radius;
    /* 0x30 */ s32 height;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 angle;   /* + 0x20 a frame */
    /* 0x3C */ s32 animFrame;   /* 0 to 5, a step a frame */
    /* 0x40 */ s32 state;   /* 0 to 3 (SakuyamonSpecial3Effect_tick) */
    /* 0x44 */ s32 frames;
    /* 0x48 */ s32 vramY; /* Fighter_getVramY of the character */
} SakuyamonSpecial3Effect;

extern const EntityVtableData SAKUYAMON_SPECIAL3_EFFECT_VTABLE;

typedef struct Unk800AA04C {
    /* 0x00 */ u8 unk0[0x20];
    /* 0x20 */ Vec3 unk20;
} Unk800AA04C;
extern const TrailPoint D_8006B1AC[];

/* Builds Sakuyamon: a Fighter with its own vtable, its seven words 0. The game clears the handles last to first: the
 * match depends on the chained assignment. */
Sakuyamon *Sakuyamon_init(Sakuyamon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &SAKUYAMON_VTABLE.entries.entity;
    this->special2HitboxHandle = 0;
    this->controllerHandle = 0;
    this->hitboxHandles[0] = this->hitboxHandles[1] = this->hitboxHandles[2] = this->hitboxHandles[3] = 0;
    this->special3EffectSpawned = 0;
    return this;
}

/* Ends a move: Fighter_setSpecial1Cooldown(20) while the special move 1's controller's handle is set. */
void Sakuyamon_endMove(Sakuyamon *this) {
    if (this->controllerHandle != 0) {
        Fighter_setSpecial1Cooldown(&this->base, 20);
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

Fighter *Sakuyamon_getOpponentInThrowReach(Fighter *this);

/* Throw: Fighter's, with the fighter braking to a stop. Frame 0 holds the opponent; frame 1 stops it and hits it up; at
 * frame 18, if the fighter is on the ground and Sakuyamon_getOpponentInThrowReach finds the opponent, it is stopped and
 * hit forward and down, else the clip stops. Each hit has a spark. */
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
        if (Fighter_isOnGround(this) && Sakuyamon_getOpponentInThrowReach(this) != NULL) {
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

extern const VECTOR D_8006AB8C;

const VECTOR D_8006AB8C = { 0, -0xE4F, 0x727, 0x1000 };

/* Fighter_findOpponentInCone with D_8006AB8C, 0x100000 (0x400 squared: Fighter_getOpponentInReach passes a squared
 * distance) and 0x2AA; Sakuyamon_throw tests it at frame 18. */
Fighter *Sakuyamon_getOpponentInThrowReach(Fighter *this) {
    return Fighter_findOpponentInCone(this, &D_8006AB8C, 0x100000, 0x2AA);
}

/* Sakuyamon_special1's four corners (+-0x200, +-0x200), passed in pairs to Sakuyamon_spawnSpecial1Hitbox. One array:
 * the game derives the second address from the first (a1 + 0x10, a1 - 0x30). */
extern const VECTOR SAKUYAMON_SPECIAL1_CORNERS[4];

const VECTOR SAKUYAMON_SPECIAL1_CORNERS[4] = {
    { -0x200, -0x200, 0, 0 },
    { 0x200, -0x200, 0, 0 },
    { 0x200, 0x200, 0, 0 },
    { -0x200, 0x200, 0, 0 },
};

void Sakuyamon_spawnSpecial1Controller(Sakuyamon *this);
s32 Sakuyamon_spawnSpecial1Hitbox(Sakuyamon *this, const VECTOR *from, const VECTOR *to);

/* Special move 1: frame 0 the voice and clip 22, frame 15 the controller (Sakuyamon_spawnSpecial1Controller), frames
 * 16, 21, 26 and 31 keep the handle of a hitbox for a pair of corners (Sakuyamon_spawnSpecial1Hitbox); the force brakes
 * half the horizontal velocity. From frame 34 it clears the handles of dead hitboxes and ends with
 * Fighter_stopActionClip, unless button 0x40 is up, the fighter is on the ground, one hitbox lives, Fight_isRoundOver
 * does not hold and either Fighter_isSingleForm holds or the gauge is positive. */
void Sakuyamon_special1(Sakuyamon *this, s32 frame) {
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xD8);
        Fighter_playActionClip(&this->base, FIGHTER_CLIP_SPECIAL1, 0, 0, 32);
        break;
    case 15:
        Sakuyamon_spawnSpecial1Controller(this);
        break;
    case 16:
        this->hitboxHandles[0] = Sakuyamon_spawnSpecial1Hitbox(this, &SAKUYAMON_SPECIAL1_CORNERS[0],
                                                               &SAKUYAMON_SPECIAL1_CORNERS[1]);
        break;
    case 21:
        this->hitboxHandles[1] = Sakuyamon_spawnSpecial1Hitbox(this, &SAKUYAMON_SPECIAL1_CORNERS[1],
                                                               &SAKUYAMON_SPECIAL1_CORNERS[0]);
        break;
    case 26:
        this->hitboxHandles[2] = Sakuyamon_spawnSpecial1Hitbox(this, &SAKUYAMON_SPECIAL1_CORNERS[2],
                                                               &SAKUYAMON_SPECIAL1_CORNERS[1]);
        break;
    case 31:
        this->hitboxHandles[3] = Sakuyamon_spawnSpecial1Hitbox(this, &SAKUYAMON_SPECIAL1_CORNERS[3],
                                                               &SAKUYAMON_SPECIAL1_CORNERS[0]);
        break;
    }
    this->base.force.vx -= this->base.velocity.vx >> 1;
    if (frame >= 34) {
        if (!(InputHistory_getPressed(Fighter_getInput(&this->base)) & 0x40) && Fighter_isOnGround(&this->base)) {
            s32 alive = 0;
            s32 i;

            for (i = 0; i < 4; i++) {
                if (getEntityByHandle(this->hitboxHandles[i]) != NULL) {
                    alive++;
                } else {
                    this->hitboxHandles[i] = 0;
                }
            }
            if (alive != 0 && !Fight_isRoundOver(Fighter_getScene(&this->base))
                && (Fighter_isSingleForm(&this->base) || Fighter_getBattleSide(&this->base)->gauge > 0)) {
                return;
            }
        }
        Fighter_stopActionClip(&this->base);
    }
}

/* The special move 1's computer controller's constructor, derived from the player's, which g++ inlined into
 * Sakuyamon_spawnSpecial1Controller. */
static inline SakuyamonSpecial1Controller *constructComputerController(SakuyamonSpecial1Controller *this,
                                                                       Fighter *fighter) {
    SakuyamonSpecial1Controller_init(this, fighter);
    this->entity.vtable = &SAKUYAMON_SPECIAL1_COMPUTER_CONTROLLER_VTABLE.entries.entity;
    return this;
}

/* Creates the special move 1's controller, the computer's when Fighter_isComputer, hands it to Fighter_addEntity and
 * keeps its handle in controllerHandle, when it was allocated. */
void Sakuyamon_spawnSpecial1Controller(Sakuyamon *this) {
    Entity *entity;

    if (Fighter_isComputer(&this->base) == 0) {
        entity = NEW_ENTITY(0x40, SakuyamonSpecial1Controller_init, &this->base);
    } else {
        entity = NEW_ENTITY(0x40, constructComputerController, &this->base);
    }
    if (entity != NULL) {
        Fighter_addEntity(&this->base, entity);
        this->controllerHandle = entityGetHandle(entity);
    }
}

UnkPartsEntity38 *SakuyamonSpecial1Hitbox_init(UnkPartsEntity38 *this, Fighter *fighter, s32 handle,
                                               const VECTOR *from, VECTOR to);
/* The entity SakuyamonSpecial1Hitbox_init builds (0xD8 bytes, an UnkPartsEntity38 at its start). */
typedef struct SakuyamonSpecial1Hitbox {
    /* 0x00 */ UnkPartsEntity38 base;
    /* 0x80 */ Fighter *fighter;
    /* 0x84 */ s32 handle;
    /* 0x88 */ VECTOR offset;   /* from: turned about axis around the SakuyamonSpecial1Controller
                                 * (SakuyamonSpecial1Hitbox_orbit) */
    /* 0x98 */ VECTOR axis;     /* to, normalized */
    /* 0xA8 */ s32 angle;       /* 0 at first; +0x40 a frame */
    /* 0xAC */ s32 hitsLeft;       /* 12 at first */
    /* 0xB0 */ VECTOR position; /* the fighter's top (Fighter_getTopPosition) at first; the sphere's centre */
    /* 0xC0 */ s32 tilt;        /* -4 to 4: one step a frame toward the side the sphere moves */
    /* 0xC4 */ s32 animFrame;   /* half tilt's size, or 2 to 7 by the frame count once that is 2 */
    /* 0xC8 */ s32 size;        /* 0 at first, eases to 100; the sphere's radius is twice it */
    /* 0xCC */ s32 brightness;  /* 0x80; 4 less a frame once the controller is gone; deleted at 0 */
    /* 0xD0 */ s32 frames;
    /* 0xD4 */ s32 vramY;       /* Fighter_getVramY of the fighter */
} SakuyamonSpecial1Hitbox;

/* A point of the special move 1's trail. */
typedef struct SakuyamonSpecial1TrailPoint {
    /* 0x00 */ Vec3 position;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 animFrame; /* the point's index & 7 at first */
    /* 0x14 */ s32 size;
} SakuyamonSpecial1TrailPoint;

/* The special move 1's trail (0xC8 bytes): six points, all at its hitbox's position at first. */
typedef struct SakuyamonSpecial1Trail {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 handle; /* the special move 1's hitbox's */
    /* 0x1C */ s32 brightness;  /* the hitbox's, copied every tick; its effects copy it */
    /* 0x20 */ s32 frames;
    /* 0x24 */ s32 vramY;  /* the hitbox's, 0 without one */
    /* 0x28 */ VECTOR unk28;
    /* 0x38 */ SakuyamonSpecial1TrailPoint points[6];
} SakuyamonSpecial1Trail;

/* The special move 1's effect (0x78 bytes), two per trail: one on each side. */
typedef struct SakuyamonSpecial1Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 handle;        /* the special move 1's trail's: the tick deletes the effect once it is gone */
    /* 0x1C */ MatrixWords unk1C; /* the tick's rotation and scale */
    /* 0x3C */ MatrixWords unk3C; /* unk1C times a rotation moved 0x40 along y */
    /* 0x5C */ s32 side;          /* 0 or 1: the pair of the parent's points it follows, the rotations' signs */
    /* 0x60 */ s32 brightness;         /* the trail's, copied every tick */
    /* 0x64 */ s32 animFrame;         /* frames & 3 */
    /* 0x68 */ s32 unk68;
    /* 0x6C */ s32 unk6C;
    /* 0x70 */ s32 frames;
    /* 0x74 */ s32 vramY;         /* the parent's, 0 without one */
} SakuyamonSpecial1Effect;

SakuyamonSpecial1Trail *SakuyamonSpecial1Trail_init(SakuyamonSpecial1Trail *this, s32 handle);
SakuyamonSpecial1Effect *SakuyamonSpecial1Effect_init(SakuyamonSpecial1Effect *this, s32 handle, s32 side);

/* Builds the entities for a pair of corners while the controller is alive: the special move 1's hitbox (0xD8 bytes),
 * its trail (0xC8) and the trail's two effects (0x78, sides 0 and 1), each handed to Fighter_addEntity; plays sound
 * 0xD1. Returns the hitbox's handle, or 0. */
s32 Sakuyamon_spawnSpecial1Hitbox(Sakuyamon *this, const VECTOR *from, const VECTOR *to) {
    Entity *hitbox;
    s32 handle;

    if (getEntityByHandle(this->controllerHandle) == NULL) {
        return 0;
    }
    handle = this->controllerHandle;
    hitbox = NEW_ENTITY(0xD8, SakuyamonSpecial1Hitbox_init, &this->base, handle, from, *to);
    if (hitbox != NULL) {
        Entity *trail;

        Fighter_addEntity(&this->base, hitbox);
        trail = NEW_ENTITY(0xC8, SakuyamonSpecial1Trail_init, entityGetHandle(hitbox));
        if (trail != NULL) {
            Fighter_addEntity(&this->base, trail);
            Fighter_addEntity(&this->base, NEW_ENTITY(0x78, SakuyamonSpecial1Effect_init, entityGetHandle(trail), 0));
            Fighter_addEntity(&this->base, NEW_ENTITY(0x78, SakuyamonSpecial1Effect_init, entityGetHandle(trail), 1));
        }
        Fighter_playSound(&this->base, 0xD1);
        return entityGetHandle(hitbox);
    }
    return 0;
}

void Sakuyamon_spawnSpecial2Hitbox(Sakuyamon *this);
void Sakuyamon_throwSpecial2Hitbox(Sakuyamon *this, Vec3 *velocity);

/* Special move 2: Fighter's; leaving the ground before frame 16 stops the clip. The voice at frame 0, the hitbox at
 * frame 3 (Sakuyamon_spawnSpecial2Hitbox), thrown forward and up by 128 at frame 16 (Sakuyamon_throwSpecial2Hitbox); at
 * frame 20 a stop, a hop of 0x3FFC times the mass (16.16) and dust both ways. The force brakes to a quarter of the
 * horizontal velocity. */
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
        Sakuyamon_spawnSpecial2Hitbox(this);
        break;
    case 16:
        velocity.vx = Fighter_getFacing(&this->base) * 128;
        velocity.vy = -128;
        velocity.vz = 0;
        Sakuyamon_throwSpecial2Hitbox(this, &velocity);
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

/* Special move 2 in the air: Fighter's; the voice at frame 0, the hitbox at frame 4 (Sakuyamon_spawnSpecial2Hitbox),
 * thrown forward and down by 128 at frame 16 (Sakuyamon_throwSpecial2Hitbox). The force brakes to a quarter of the
 * horizontal velocity, and stops a fall with a lift of 0x71C times the mass (16.16). */
void Sakuyamon_airSpecial2(Sakuyamon *this, s32 frame) {
    Vec3 velocity;

    Fighter_airSpecial2(&this->base, frame);
    switch (frame) {
    case 0:
        Fighter_playVoice(&this->base, 0xD9);
        break;
    case 4:
        Sakuyamon_spawnSpecial2Hitbox(this);
        break;
    case 16:
        velocity.vx = Fighter_getFacing(&this->base) * 128;
        velocity.vy = 128;
        velocity.vz = 0;
        Sakuyamon_throwSpecial2Hitbox(this, &velocity);
        break;
    }
    this->base.force.vx = -this->base.velocity.vx >> 2;
    if (this->base.velocity.vy > 0) {
        /* The match depends on lift being a local of its own (computed inline, other registers) */
        s32 lift = ((s64)this->base.mass * 0x71C) >> 16;

        this->base.force.vy = -this->base.velocity.vy - lift;
    }
}

SakuyamonSpecial2Hitbox *SakuyamonSpecial2Hitbox_init(SakuyamonSpecial2Hitbox *this, Fighter *fighter, VECTOR *point,
                                                      Vec3 *position);

/* Creates the special move 2's hitbox (0xB8 bytes) at node 2 and at the character's position moved 384 the way it
 * faces, hands it to Fighter_addEntity and keeps its handle in special2HitboxHandle, when it was allocated. */
void Sakuyamon_spawnSpecial2Hitbox(Sakuyamon *this) {
    VECTOR point;
    Vec3 position;
    Entity *entity;

    Fighter_getNodePosition(&this->base, &point, 2, &ZERO_VECTOR);
    Fighter_getPosition(&this->base, &position);
    position.vx += Fighter_getFacing(&this->base) * 384;
    entity = NEW_ENTITY(0xB8, SakuyamonSpecial2Hitbox_init, &this->base, &point, &position);
    if (entity != NULL) {
        Fighter_addEntity(&this->base, entity);
        this->special2HitboxHandle = entityGetHandle(entity);
    }
}

void SakuyamonSpecial2Hitbox_throw(SakuyamonSpecial2Hitbox *this, VECTOR *velocity, s32 damage);

/* Throws the special move 2's hitbox, when it still exists (SakuyamonSpecial2Hitbox_throw with velocity), and plays
 * sound 0xD2. */
void Sakuyamon_throwSpecial2Hitbox(Sakuyamon *this, Vec3 *velocity) {
    Entity *entity = getEntityByHandle(this->special2HitboxHandle);

    if (entity != NULL) {
        SakuyamonSpecial2Hitbox_throw((SakuyamonSpecial2Hitbox *)entity, (VECTOR *)velocity, 0x47AC1400);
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
        this->special3EffectSpawned = 0;
        this->base.invulnerableFrames = 10;
        this->base.force.vy = -(s32)push;
        Fighter_addGauge(&this->base, -0x8000);
    }
    if (this->special3EffectSpawned == 0) {
        if (frame >= 26 && Fighter_isOnGround(&this->base)) {
            Sakuyamon_spawnSpecial3Effect(&this->base);
            this->special3EffectSpawned++;
        }
    } else if (!Fighter_isOnGround(&this->base)) {
        Fighter_stopActionClip(&this->base);
    }
}

/* the special move 3's point, where Sakuyamon_spawnSpecial3Effect spawns the effect: node 19 moved by an offset, and a color (only the offset is read) */
extern const TrailPoint SAKUYAMON_SPECIAL3_NODE;

SakuyamonSpecial3Effect *SakuyamonSpecial3Effect_init(SakuyamonSpecial3Effect *this, Fighter *fighter,
                                                      VECTOR *position);

/* Spawns the special move 3's effect at node 19 (offset SAKUYAMON_SPECIAL3_NODE), then
 * Fighter_addGauge(-0x10000) and its sound. */
void Sakuyamon_spawnSpecial3Effect(Fighter *this) {
    VECTOR position;
    Entity *child;

    Fighter_getNodePosition(this, &position, 19, &SAKUYAMON_SPECIAL3_NODE.offset);
    child = allocEntityMemory(0x4C);
    if (child != NULL) {
        SakuyamonSpecial3Effect_init(entityOperatorNewAt(0x4C, child), this, &position);
    }
    Fighter_addEntity(this, child);
    Fighter_addGauge(this, -0x10000);
    Fighter_playSound(this, 0xD3);
}

/* Constructs an entity that follows the character: its input, its position, and 96 the way it faces. */
SakuyamonSpecial1Controller *SakuyamonSpecial1Controller_init(SakuyamonSpecial1Controller *this, Fighter *fighter) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &SAKUYAMON_SPECIAL1_CONTROLLER_VTABLE.entries.entity;
    this->fighter = fighter;
    this->input = Fighter_getInput(fighter);
    Fighter_getTopPosition(fighter, &this->position);
    this->direction.vx = Fighter_getFacing(fighter) * 96;
    this->direction.vy = 0;
    this->direction.vz = 0;
    return this;
}

/* Deletes itself once the character's attack is over; else eases direction a quarter of the way to getDirection's
 * (x and y, steps under 2 dropped) and moves position by it. */
void SakuyamonSpecial1Controller_tick(SakuyamonSpecial1Controller *this) {
    SakuyamonSpecial1ControllerVtable *vtable;
    VECTOR target;
    VECTOR direction;
    s32 x, y, z;
    s32 dx, dy;

    if (Fighter_isAttackIdle(this->fighter)) {
        entityDelete(&this->entity);
        return;
    }
    direction = this->direction;
    vtable = (SakuyamonSpecial1ControllerVtable *)this->entity.vtable;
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

/* The player's controller's direction: 96 the way the d-pad is held (the diagonals 96 times sin 45 on
 * each axis), or none. */
VECTOR *SakuyamonSpecial1Controller_getDirection(SakuyamonSpecial1Controller *this, VECTOR *out) {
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

/* The computer's controller's direction: the flat way, 96 long, from position to the opponent's top. */
VECTOR *SakuyamonSpecial1ComputerController_getDirection(SakuyamonSpecial1Controller *this, VECTOR *out) {
    s32 x, y, z;

    /* Fighter_getOpponentTopPosition writes only vx, vy and vz */
    Fighter_getOpponentTopPosition(this->fighter, (Vec3 *)out);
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

UnkPartsEntity38 *SakuyamonSpecial1Hitbox_init(UnkPartsEntity38 *parts, Fighter *fighter, s32 handle,
                                               const VECTOR *from, VECTOR to) {
    SakuyamonSpecial1Hitbox *this = (SakuyamonSpecial1Hitbox *)parts;
    struct Fight *scene;

    entityInit(&this->base.entity, 0x30000);
    Hit_init(&this->base.base, fighter, 0x4A80300, (Vec3 *)&ZERO_VECTOR, 0);
    this->base.base.vtable = SAKUYAMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->base.entity.vtable = &SAKUYAMON_SPECIAL1_HITBOX_VTABLE.entries;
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
    this->hitsLeft = 12;
    Fighter_getTopPosition(fighter, (Vec3 *)&this->position);
    this->tilt = Fighter_getFacing(fighter);
    this->animFrame = 0;
    this->size = 0;
    this->brightness = 0x80;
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

s32 SakuyamonSpecial1Hitbox_orbit(SakuyamonSpecial1Hitbox *this, Entity *controller);
s32 SakuyamonSpecial1Hitbox_returnToFighter(SakuyamonSpecial1Hitbox *this);

/* listRemove(&parts->part.link), in the access order the game's compiler used (the match depends on it) */
static inline void removePart(UnkPartsEntity38 *parts) {
    ListNode *node = &parts->part.link;

    parts->part.link.next->prev = parts->part.link.prev;
    node->prev->next = parts->part.link.next;
    parts->part.link.next = node;
    parts->part.link.prev = node;
}

/* The special move 1's hitbox's tick: turns about its controller (SakuyamonSpecial1Hitbox_orbit) while it lives;
 * else, out of the hit list, it goes back toward its fighter (SakuyamonSpecial1Hitbox_returnToFighter) and is deleted
 * once brightness runs out or size falls under 0x11. Then tilt steps toward the side it moved (within -4..4), the
 * sphere takes the position and twice size, and
 * the frame count goes on. The match depends on the clamp as one conditional expression. */
void SakuyamonSpecial1Hitbox_tick(SakuyamonSpecial1Hitbox *this) {
    Entity *controller;
    s32 dx;
    s32 tilt;
    s32 size;
    s32 x, y, z;

    controller = getEntityByHandle(this->handle);
    if (controller != NULL) {
        dx = SakuyamonSpecial1Hitbox_orbit(this, controller);
    } else {
        removePart(&this->base);
        dx = SakuyamonSpecial1Hitbox_returnToFighter(this);
        this->brightness -= 4;
        if (this->brightness <= 0 || this->size < 0x11) {
            entityDelete(&this->base.entity);
            return;
        }
    }
    tilt = this->tilt;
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
    this->tilt = tilt;
    this->animFrame = size;
    this->base.part.radius = this->size << 1;
    this->frames++;
}

/* On a fighter every 4th frame: the hit, a burst and hitsLeft down by 1 if guarded, else 2, leaving the list at 0;
 * on a fighter object: the hit and leaving the list; else just the hit. */
void SakuyamonSpecial1Hitbox_hit(SakuyamonSpecial1Hitbox *this, CollisionSphere *sum) {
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
            this->hitsLeft--;
        } else {
            this->hitsLeft -= 2;
        }
        if (this->hitsLeft <= 0) {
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

/* Moves the hitbox toward its rotated offset around the controller's position and returns the x step. */
s32 SakuyamonSpecial1Hitbox_orbit(SakuyamonSpecial1Hitbox *this, Entity *controller) {
    VECTOR pos;
    VECTOR step;
    VECTOR target;
    VECTOR rotated;
    MATRIX m;

    this->size += (100 - this->size) >> 2;
    pos = this->position;
    *(Vec3 *)&target = ((SakuyamonSpecial1Controller *)controller)->position;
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

/* Moves the sphere an eighth of the way back to its fighter's top (Fighter_getTopPosition) and returns that step's x;
 * size drops by 2, by 4 while under the distance left, and never stays over it. */
s32 SakuyamonSpecial1Hitbox_returnToFighter(SakuyamonSpecial1Hitbox *this) {
    VECTOR position = this->position;
    VECTOR delta;
    Vec3 target;
    s32 x, y, z;

    Fighter_getTopPosition(this->fighter, &target);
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
    shrinkTo(&this->size, vecGetLength(&delta));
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

/* Draws the hitbox's sprite (the 32x32 cell animFrame, mirrored by tilt) twice: opaque and additive. */
void SakuyamonSpecial1Hitbox_draw(SakuyamonSpecial1Hitbox *this, Camera *camera) {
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
    scaleX = this->size;
    packet = PRIM_BUFFER_FREE;
    if (this->tilt < 0) {
        scaleX = -scaleX;
    }
    setTranslationSak(m.m.t, (Vec3 *)&this->position);
    m.words[0] = (u16)scaleX;
    m.words[1] = 0;
    m.words[3] = 0;
    scaleY = this->size;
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
    color = this->brightness;
    shape.flags = 9;
    u = ((u8)this->animFrame << 5) & 0xFF;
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

/* Builds the special move 1's trail on the hitbox of handle: its six points at the hitbox's position (at the origin
 * without one). The match depends on reading the position's three words before storing any (as vecCopy does) and on
 * the loop walking a point pointer next to its index. */
SakuyamonSpecial1Trail *SakuyamonSpecial1Trail_init(SakuyamonSpecial1Trail *this, s32 handle) {
    SakuyamonSpecial1Hitbox *hitbox;
    VECTOR position;
    SakuyamonSpecial1TrailPoint *point;
    s32 x, y, z;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &SAKUYAMON_SPECIAL1_TRAIL_VTABLE.entries;
    hitbox = (SakuyamonSpecial1Hitbox *)getEntityByHandle(handle);
    this->handle = handle;
    this->brightness = 0x80;
    this->vramY = 0;
    if (hitbox != NULL) {
        x = hitbox->position.vx;
        y = hitbox->position.vy;
        z = hitbox->position.vz;
        position.vx = x;
        position.vy = y;
        position.vz = z;
        this->vramY = hitbox->vramY;
    } else {
        position.vx = 0;
        position.vy = 0;
        position.vz = 0;
        position.pad = 0;
    }
    for (i = 0, point = this->points; i < 6; i++) {
        point->position = *(Vec3 *)&position; /* the three components, as a Vec3 */
        point->animFrame = i & 7;
        point->size = 0;
        point++;
    }
    return this;
}

/* Ticks the special move 1's trail: follows the hitbox of handle (deleting itself once gone), updates its six trailing
 * points and their radii, and spawns a particle burst at the tail every 8 frames. */
void SakuyamonSpecial1Trail_tick(Entity *arg) {
    SakuyamonSpecial1Trail *this = (SakuyamonSpecial1Trail *)arg;
    SakuyamonSpecial1Hitbox *hitbox;
    VECTOR prev;
    VECTOR diff;
    Vec3 *prevPos;
    SakuyamonSpecial1TrailPoint *point;
    s32 baseRadius;
    s32 prevRadius;
    s32 i;
    Entity *child;

    hitbox = (SakuyamonSpecial1Hitbox *)getEntityByHandle(this->handle);
    if (hitbox == NULL) {
        entityDelete(&this->entity);
        return;
    }
    prev = hitbox->position;
    baseRadius = hitbox->size;
    *(Vec3 *)&this->unk28 = *(Vec3 *)&prev;
    this->brightness = hitbox->brightness;
    prevRadius = baseRadius;
    prevPos = (Vec3 *)&prev;
    for (i = 0; i < 6; i++) {
        s32 step;
        s32 len;

        point = &this->points[i];
        point->size = ((12 - i) * baseRadius) / 12;
        if (i == 0) {
            point->size = (point->size * 3) >> 1;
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
        step = point->size;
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
        prevRadius = point->size;
        point->animFrame = (point->animFrame + 1) & 7;
    }
    if ((this->frames & 7) == 0) {
        child = NEW_ENTITY(0x3C, ParticleBurst_init, 9, &this->points[5].position, 0x20, 4, 1, 0xFF4C79);
        entityAddSibling(&this->entity, child);
    }
    this->frames++;
}

/* The special move 1's trail's draw: SakuyamonSpecial1Trail_drawHead, then SakuyamonSpecial1Trail_drawTail. */
void SakuyamonSpecial1Trail_draw(Entity *this, s32 arg) {
    SakuyamonSpecial1Trail_drawHead((SakuyamonSpecial1Trail *)this, (Camera *)arg);
    SakuyamonSpecial1Trail_drawTail((SakuyamonSpecial1Trail *)this, (Camera *)arg);
}

/* Draws point 0's 48x48 sprite, opaque and additive. */
void SakuyamonSpecial1Trail_drawHead(SakuyamonSpecial1Trail *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    Vec3 *pos = &this->points[0].position;
    s32 scale = this->points[0].size;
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

    color = this->brightness;
    shape.flags = 9;
    shape.color = color | (color << 8) | (color << 16);

    u = ((this->points[0].animFrame & 3) * 3) << 4;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv3)[0] = u + 0x2F;
    UV_BYTES(shape.uv1)[0] = u + 0x2F;

    v = (((this->points[0].animFrame & 4) * 3) << 2) + 0x40;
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

/* Draws points 1 to 5 the same way. */
void SakuyamonSpecial1Trail_drawTail(SakuyamonSpecial1Trail *this, Camera *camera) {
    PolyFT4Shape shape0;
    PolyFT4Shape shape1;
    MatrixWords matrix;
    SakuyamonSpecial1TrailPoint *point;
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
    color = this->brightness;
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
        s = point->size;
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
        unk10 = point->animFrame;
        u = (unk10 & 3) * 48;
        UV_BYTES(shape0.uv0)[0] = UV_BYTES(shape0.uv2)[0] = UV_BYTES(shape1.uv0)[0] = UV_BYTES(shape1.uv2)[0] = u;
        UV_BYTES(shape0.uv1)[0] = UV_BYTES(shape0.uv3)[0] = UV_BYTES(shape1.uv1)[0] = UV_BYTES(shape1.uv3)[0] =
            u + 0x2F;
        v = ((unk10 & 4) * 12) + 0x40;
        UV_BYTES(shape0.uv0)[1] = UV_BYTES(shape0.uv1)[1] = UV_BYTES(shape1.uv0)[1] = UV_BYTES(shape1.uv1)[1] = v;
        UV_BYTES(shape0.uv2)[1] = UV_BYTES(shape0.uv3)[1] = UV_BYTES(shape1.uv2)[1] = UV_BYTES(shape1.uv3)[1] =
            v + 0x2F;
        packet = buildPolyFT4(&shape0, packet, ot, zShift + 1);
        packet = buildPolyFT4(&shape1, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* Builds the special move 1's effect on side (0 or 1) of the trail of handle, with identity matrices. */
SakuyamonSpecial1Effect *SakuyamonSpecial1Effect_init(SakuyamonSpecial1Effect *this, s32 handle, s32 side) {
    SakuyamonSpecial1Trail *parent;

    entityInit(&this->entity, 0);
    this->entity.vtable = &SAKUYAMON_SPECIAL1_EFFECT_VTABLE.entries;
    parent = (SakuyamonSpecial1Trail *)getEntityByHandle(handle);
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
    this->brightness = 0x80;
    this->animFrame = 0;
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

void SakuyamonSpecial1Effect_tick(SakuyamonSpecial1Effect *this);

/* Ticks the special move 1's effect: deletes it once its trail is gone; else turns its matrix from its side's
 * points, scales it by the trail's size and multiplies the rotation moved 0x40 along y into unk3C, and copies the
 * trail's brightness. The match depends on the empty asm barrier between the copies: GCC 2.95's CSE would keep the
 * matrices' addresses across the first copy. */
void SakuyamonSpecial1Effect_tick(SakuyamonSpecial1Effect *this) {
    MatrixWords m;
    MatrixWords n;
    SakuyamonSpecial1Trail *parent;
    Vec3 *newPos;
    VECTOR *oldPos;
    s32 rotA;
    s32 rotB;
    s32 size;
    s32 scale;
    s32 angle;

    parent = (SakuyamonSpecial1Trail *)getEntityByHandle(this->handle);
    if (parent == NULL) {
        if (this != NULL) {
            this->entity.vtable->destroy.func((u8 *)&this->entity + this->entity.vtable->destroy.delta,
                                              DESTROY_DELETE);
        }
        return;
    }
    if (this->side == 0) {
        newPos = &parent->points[0].position;
        oldPos = &parent->unk28;
        rotA = -0x200;
        rotB = 0x100;
    } else {
        newPos = &parent->points[2].position;
        oldPos = (VECTOR *)&parent->points[1].position;
        rotA = 0x200;
        rotB = -0x200;
    }
    size = parent->points[0].size;
    scale = (size << 12) / 96;
    angle = ratan2(newPos->vz - oldPos->vz, oldPos->vx - newPos->vx);
    {
        s32 x = newPos->vx;
        s32 y = newPos->vy;
        s32 z = newPos->vz;

        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.m.t[0] = x;
        m.m.t[1] = y + size / 2;
        m.m.t[2] = z;
    }
    {
        MATRIX *mp;

        mp = &m.m;
        matrixSetRotationY(mp, angle);
        matrixRotateZ(mp, rotA);
        matrixScale(mp, scale, scale, scale);
        n.words[0] = 0x1000;
        n.words[1] = 0;
        n.words[2] = 0x1000;
        n.words[3] = 0;
        n.words[4] = 0x1000;
        n.m.t[0] = 0;
        n.m.t[1] = 0x40;
        n.m.t[2] = 0;
        matrixRotateZ(&n.m, rotB);
        copy32BytesFixedLow(&this->unk1C, mp);
    }
    cseBarrier();
    {
        MATRIX *mp2;

        mp2 = &m.m;
        matrixMul(mp2, mp2, &n.m);
        copy32BytesLocal(&this->unk3C, mp2);
    }
    this->animFrame = this->frames & 3;
    this->brightness = parent->brightness;
    this->frames++;
}

/* Draws two pairs of 32x96 quads, z +-0x30 (+-0x10 on side 1), with each of its matrices. */
void SakuyamonSpecial1Effect_draw(SakuyamonSpecial1Effect *this, Camera *camera) {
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

    u = ((this->side << 7) + (this->animFrame << 4)) & 0xFF;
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

/* Builds the entity Sakuyamon_spawnSpecial2Hitbox spawns: a hit part (damage word 0x800001, radius 0) at position on
 * the fighter's side, starting from point. */
SakuyamonSpecial2Hitbox *SakuyamonSpecial2Hitbox_init(SakuyamonSpecial2Hitbox *this, Fighter *fighter, VECTOR *point,
                                                      Vec3 *position) {
    s32 sx, sy, sz;
    s32 x, y, z;
    Fight *fight;

    entityInit(&this->entity, ENTITY_KIND_FIGHTER_OBJECT);
    /* ZERO_VECTOR is a VECTOR; only its first three words are read here */
    Hit_init(&this->hit, fighter, 0x800001, (Vec3 *)&ZERO_VECTOR, 0);
    this->hit.vtable = SAKUYAMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SAKUYAMON_SPECIAL2_HITBOX_VTABLE.entries;
    CollisionSphere_init(&this->part, position, 0, &this->hit);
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
    this->animFrame = 0;
    this->size = 0;
    this->state = 0;
    this->frames = 0;
    this->unk94.vx = x;
    this->unk94.vy = y;
    this->unk94.vz = z;
    this->vramY = Fighter_getVramY(fighter);
    fight = Fighter_getScene(fighter);
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(fight, &this->part.link);
    } else {
        Fight_addSide1Shape(fight, &this->part.link);
    }
    this->part.entity = &this->entity;
    return this;
}

/* State 0: eases to the hand while the move lasts, else fades (2); state 1: ring and sweep, deleted at frame
 * 17; state 2: shrinks, deleted at 0. */
void SakuyamonSpecial2Hitbox_tick(SakuyamonSpecial2Hitbox *this, s32 arg) {
    Fighter *fighter = (Fighter *)getEntityByHandle(this->fighterHandle);

    switch (this->state) {
    case 0:
        if (fighter != NULL && !Fighter_isAttackIdle(fighter)) {
            this->start.vx += (this->unk94.vx - this->start.vx) >> 2;
            this->start.vy += (this->unk94.vy - this->start.vy) >> 2;
            this->start.vz += (this->unk94.vz - this->start.vz) >> 2;
            this->size += (0x40 - this->size) >> 2;
            this->part.position.vx = this->start.vx;
            this->part.position.vy = this->start.vy;
            this->part.position.vz = this->start.vz;
            this->part.radius = this->size;
        } else {
            ListNode *link = &this->part.link;
            this->part.link.next->prev = this->part.link.prev;
            link->prev->next = this->part.link.next;
            this->part.link.next = link;
            this->part.link.prev = link;
            this->state = 2;
        }
        break;
    case 1:
        SakuyamonSpecial2Hitbox_spawnEffects(this, arg);
        SakuyamonSpecial2Hitbox_sweep(this);
        if (this->frames >= 17) {
            goto delete;
        }
        break;
    case 2:
        if ((this->size -= 2) <= 0) {
            goto delete;
        }
        break;
    }
    this->animFrame = this->frames & 7;
    this->frames++;
    return;

delete:
    entityDelete(&this->entity);
}

/* The hit's Hit_apply with arg, then disables the part when getHitFighter finds an entity in arg and state is 0. */
void SakuyamonSpecial2Hitbox_hit(SakuyamonSpecial2Hitbox *this, void *arg) {
    Hit_apply(&this->hit, arg);
    if (getHitFighter(arg) != NULL && this->state == 0) {
        this->part.flags.bits.disabled = 1;
    }
}

/* Moves the part to start + unk94 * frames / 4, scales its radius to |unk94| * frames / 4, and disables it when
 * frames is not a multiple of 4. */
void SakuyamonSpecial2Hitbox_sweep(SakuyamonSpecial2Hitbox *this) {
    Vec3 pos;
    s32 step;
    s32 r;

    r = vecGetLength((VECTOR *)&this->unk94) * 4;
    step = this->frames;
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

/* Keeps velocity at 0x94, clears 0xA8 and 0xB0, counts the call in 0xAC, and sets the second base's vector to
 * velocity's unit direction with x doubled, y quadrupled and z cleared, and its word at 0x8 to damage. */
void SakuyamonSpecial2Hitbox_throw(SakuyamonSpecial2Hitbox *this, VECTOR *velocity, s32 damage) {
    VECTOR dir;
    s32 x, y, z;

    x = velocity->vx;
    y = velocity->vy;
    z = velocity->vz;
    this->size = 0;
    this->frames = 0;
    this->unk94.vx = x;
    this->unk94.vy = y;
    this->unk94.vz = z;
    this->state++;
    vecNormalize(&dir, velocity);
    dir.vx <<= 1;
    dir.vy <<= 2;
    dir.vz = 0;
    Hit_setKnockback(&this->hit, &dir);
    Hit_set(&this->hit, damage, 0);
}

struct SakuyamonSpecial2Effect *SakuyamonSpecial2Effect_init(struct SakuyamonSpecial2Effect *this, Vec3 *position,
                                                             Vec3 *velocity, Vec3 *target, s32 steerFrames, s32 vramY);

/* Spawns a ring of 8 special move 2 effects around the axis of unk94, rotated by frames * 0x80 + i * 0x200. */
void SakuyamonSpecial2Hitbox_spawnEffects(SakuyamonSpecial2Hitbox *this, s32 arg) {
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
    angle = this->frames << 7;
    for (i = 0; i < 8; i++) {
        Entity *child;

        matrixInitInverseRotationAxis(&m, &axis, angle);
        matrixTransformVec(&m, &vel, &baseVel);
        child = NEW_ENTITY(0x60, SakuyamonSpecial2Effect_init, &this->start, (Vec3 *)&vel, (Vec3 *)dir,
                           17 - this->frames,
                           this->vramY);
        entityAddSibling(&this->entity, child);
        angle += 0x200;
    }
}

const SVECTOR SAKUYAMON_SPECIAL2_HITBOX_CORNERS[4] = {
    { -0x1000, -0x2000, 0, 0 },
    { 0x1000, -0x2000, 0, 0 },
    { -0x1000, 0, 0, 0 },
    { 0x1000, 0, 0, 0 },
};

extern const SVECTOR SAKUYAMON_SPECIAL2_HITBOX_CORNERS[4];

/* Draws the special move 2's hitbox's sprite quad at start scaled by size, the 48x48 cell of animFrame. */
void SakuyamonSpecial2Hitbox_draw(SakuyamonSpecial2Hitbox *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    void *packet;
    s32 unkA4;
    u8 u;
    u8 v;
    s32 vramY;
    s32 scale = this->size;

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
    shape.corners[0] = &SAKUYAMON_SPECIAL2_HITBOX_CORNERS[0];
    shape.corners[1] = &SAKUYAMON_SPECIAL2_HITBOX_CORNERS[1];
    shape.corners[2] = &SAKUYAMON_SPECIAL2_HITBOX_CORNERS[2];
    shape.corners[3] = &SAKUYAMON_SPECIAL2_HITBOX_CORNERS[3];
    shape.color = 0x808080;
    unkA4 = this->animFrame;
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

extern const EntityVtableData SAKUYAMON_SPECIAL2_EFFECT_VTABLE;

/* The special move 2's effect (0x60 bytes) that SakuyamonSpecial2Hitbox_spawnEffects spawns: it moves by its velocity,
 * steered toward its steer vector for steerFrames ticks (SakuyamonSpecial2Effect_tick), growing and fading. */
typedef struct SakuyamonSpecial2Effect {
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
    /* 0x5C */ s32 vramY;  /* the spawner's vramY */
} SakuyamonSpecial2Effect;

/* Builds the entity at position with velocity, steering toward target for steerFrames ticks (at least 1). The match
 * depends on each vector read whole into its own block's locals before it is stored (as vecCopy and vecSub do) and
 * on the clamp written as a conditional expression. */
SakuyamonSpecial2Effect *SakuyamonSpecial2Effect_init(SakuyamonSpecial2Effect *this, Vec3 *position, Vec3 *velocity,
                                                      Vec3 *target, s32 steerFrames, s32 vramY) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &SAKUYAMON_SPECIAL2_EFFECT_VTABLE.entries;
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
    this->vramY = vramY;
    return this;
}

/* Moves by velocity, steers toward steer for steerFrames (else damps velocity by 1/4), grows size by 4, advances
 * animFrame, fades brightness by 12, and deletes itself at 0. */
void SakuyamonSpecial2Effect_tick(SakuyamonSpecial2Effect *this) {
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

/* Draws its 48x48 cell turned by angle and scaled by size, tinted by brightness, semi-transparent under 0x40. */
void SakuyamonSpecial2Effect_draw(SakuyamonSpecial2Effect *this, Camera *camera) {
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
    vramY = this->vramY;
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
    this->entity.vtable = &SAKUYAMON_SPECIAL3_EFFECT_VTABLE.entries;
    this->fighter = fighter;
    this->position.vx = 0;
    this->position.vy = 0;
    this->position.vz = 0;
    this->position.pad = 0;
    this->radius = 0;
    this->height = 0;
    this->unk34 = 0;
    this->angle = 0;
    this->animFrame = 0;
    this->state = 0;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

s32 Fighter_isInvulnerable(Fighter *this);
SakuyamonSpecial3Hitbox *SakuyamonSpecial3Hitbox_init(SakuyamonSpecial3Hitbox *this, Fighter *fighter, Vec3 *position);

/* Ticks the special move 3 effect: tracks node 19 while state < 3 (jumping to state 3 if the fighter stops attacking,
 * leaves the ground, or enters body state 0x13), steps radius/height/unk34 through states 0..3, spawns the
 * hitbox and deletes itself once radius <= 0, holds a nearby vulnerable opponent, and advances animFrame, angle, and
 * frames. */
void SakuyamonSpecial3Effect_tick(SakuyamonSpecial3Effect *this) {
    s32 done = 0;
    Fighter *opponent;

    if (Fighter_isAttackIdle(this->fighter) || !Fighter_isOnGround(this->fighter) ||
        Fighter_getBodyStateId(this->fighter) == 0x13) {
        done = 1;
    }
    if (this->state < 3) {
        Fighter_getNodePosition(this->fighter, &this->position, 19, &SAKUYAMON_SPECIAL3_NODE.offset);
        if (done != 0) {
            this->state = 3;
        }
    }
    switch (this->state) {
    case 0:
        this->radius += (0x308 - this->radius) >> 3;
        if (this->radius >= 0x300) {
            this->state = 1;
        }
        break;
    case 1:
        this->height += (0x304 - this->height) >> 2;
        if (this->height > 0x200) {
            this->unk34 += (0x308 - this->unk34) >> 3;
        }
        if (this->frames >= 0x3D) {
            this->state++;
        }
        break;
    case 2:
        this->radius += 0x10;
        if (this->radius >= 0x380) {
            this->state = 3;
        }
        break;
    case 3:
        this->height -= this->height >> 2;
        this->radius = (this->radius - (this->height >> 2)) >> 1;
        if (this->radius <= 0) {
            Entity *child = allocEntityMemory(0xD8);
            if (child != NULL) {
                SakuyamonSpecial3Hitbox_init(entityOperatorNewAt(0xD8, child), this->fighter, (Vec3 *)&this->position);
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

        Fighter_getTopPosition(opponent, &diff);
        x = diff.vx;
        y = diff.vy;
        z = diff.vz;
        x -= this->position.vx;
        y -= this->position.vy;
        z -= this->position.vz;
        diff.vx = x;
        diff.vy = y;
        diff.vz = z;
        if (abs(diff.vx) < this->radius + reach && abs(diff.vy) < reach) {
            Fighter_hold(opponent, 4);
        }
    }
    this->animFrame++;
    if (this->animFrame >= 6) {
        this->animFrame = 0;
    }
    this->angle += 0x20;
    this->frames++;
}

/* The draw of the entities of SAKUYAMON_SPECIAL3_EFFECT_VTABLE: SakuyamonSpecial3Effect_drawDisc, then
 * SakuyamonSpecial3Effect_drawCylinders. */
void SakuyamonSpecial3Effect_draw(Entity *this, s32 arg) {
    SakuyamonSpecial3Effect_drawDisc(this, arg);
    SakuyamonSpecial3Effect_drawCylinders(this, arg);
}

const SVECTOR SAKUYAMON_SPECIAL3_DISC_GRID[3][3] = {
    {
        { -0x1000, 0, -0x1000, 0 },
        { -0x800, 0, -0x1000, 0 },
        { 0, 0, -0x1000, 0 },
    },
    {
        { -0x1000, 0, -0x800, 0 },
        { -0x800, 0, -0x800, 0 },
        { 0, 0, -0x800, 0 },
    },
    {
        { -0x1000, 0, 0, 0 },
        { -0x800, 0, 0, 0 },
        { 0, 0, 0, 0 },
    },
};

/* The 3 by 3 grid of points the four quads of SakuyamonSpecial3Effect_drawDisc span. */
extern const SVECTOR SAKUYAMON_SPECIAL3_DISC_GRID[3][3];

static inline void setMatrixTranslation(long *t, VECTOR *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the special move 3 effect's disc: a 2 by 2 grid of quads (one 64 by 64 picture) turned four times by a
 * quarter about y, scaled by radius and turned by angle, then again tinted and turned the other way. */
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

            shape->corners[0] = &SAKUYAMON_SPECIAL3_DISC_GRID[row][column];
            shape->corners[1] = &SAKUYAMON_SPECIAL3_DISC_GRID[row][column + 1];
            shape->corners[2] = &SAKUYAMON_SPECIAL3_DISC_GRID[row + 1][column];
            shape->corners[3] = &SAKUYAMON_SPECIAL3_DISC_GRID[row + 1][column + 1];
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
    scale = this->radius;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    setMatrixTranslation(m.m.t, &this->position);
    angle = this->angle;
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

const u8 SAKUYAMON_SPECIAL3_FRAME_U[] = { 0x80, 0xA0, 0x80, 0xA0, 0x80, 0xA0 };
const u8 SAKUYAMON_SPECIAL3_FRAME_V[] = { 0, 0, 0x20, 0x20, 0x20, 0 };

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

/* Draws 3 rings of 12 quads about y around the position, height tall, scaled from radius, turned by angle
 * each way. */
void SakuyamonSpecial3Effect_drawCylinders(Entity *arg, s32 cameraArg) {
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
    unk2C = this->radius;
    unk30 = this->height;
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

    unk3C = this->animFrame;
    vramY = this->vramY;
    u = SAKUYAMON_SPECIAL3_FRAME_U[unk3C];
    v = SAKUYAMON_SPECIAL3_FRAME_V[unk3C];
    shape.clut = getClut(0x1C0, vramY + 0xFD);
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0x1F;
    shape.tpage = (((vramY & 0x100) >> 4) | 0x27) | ((vramY & 0x200) << 2);
    shape.flags = 9;

    setIdentityAtSK(&matrix, &this->position, one);
    angles[0] = (-this->angle) >> 1;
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

const SVECTOR SAKUYAMON_SPECIAL3_HITBOX_GRID[9][5] = {
    {
        { 0, 0x1000, 0, 0 },
        { 0, 0x1000, 0, 0 },
        { 0, 0x1000, 0, 0 },
        { 0, 0x1000, 0, 0 },
        { 0, 0x1000, 0, 0 },
    },
    {
        { -0x621, 0xEC9, 0, 0 },
        { -0x456, 0xEC9, -0x456, 0 },
        { 0, 0xEC9, -0x621, 0 },
        { 0x456, 0xEC9, -0x456, 0 },
        { 0x621, 0xEC9, 0, 0 },
    },
    {
        { -0xB50, 0xB50, 0, 0 },
        { -0x800, 0xB50, -0x800, 0 },
        { 0, 0xB50, -0xB50, 0 },
        { 0x800, 0xB50, -0x800, 0 },
        { 0xB50, 0xB50, 0, 0 },
    },
    {
        { -0xEC9, 0x621, 0, 0 },
        { -0xA73, 0x621, -0xA73, 0 },
        { 0, 0x621, -0xEC9, 0 },
        { 0xA73, 0x621, -0xA73, 0 },
        { 0xEC9, 0x621, 0, 0 },
    },
    {
        { -0x1000, 0, 0, 0 },
        { -0xB45, 0, -0xB45, 0 },
        { 0, 0, -0x1000, 0 },
        { 0xB45, 0, -0xB45, 0 },
        { 0x1000, 0, 0, 0 },
    },
    {
        { -0xEC9, -0x621, 0, 0 },
        { -0xA73, -0x621, -0xA73, 0 },
        { 0, -0x621, -0xEC9, 0 },
        { 0xA73, -0x621, -0xA73, 0 },
        { 0xEC9, -0x621, 0, 0 },
    },
    {
        { -0xB50, -0xB50, 0, 0 },
        { -0x800, -0xB50, -0x800, 0 },
        { 0, -0xB50, -0xB50, 0 },
        { 0x800, -0xB50, -0x800, 0 },
        { 0xB50, -0xB50, 0, 0 },
    },
    {
        { -0x621, -0xEC9, 0, 0 },
        { -0x456, -0xEC9, -0x456, 0 },
        { 0, -0xEC9, -0x621, 0 },
        { 0x456, -0xEC9, -0x456, 0 },
        { 0x621, -0xEC9, 0, 0 },
    },
    {
        { 0, -0x1000, 0, 0 },
        { 0, -0x1000, 0, 0 },
        { 0, -0x1000, 0, 0 },
        { 0, -0x1000, 0, 0 },
        { 0, -0x1000, 0, 0 },
    },
};

void SakuyamonSpecial3Hitbox_playSound(SakuyamonSpecial3Hitbox *this);

static const CVECTOR D_8006AE3C = { 0x43, 0xE0, 0x98, 0 };
SakuyamonSpecial3Hitbox *SakuyamonSpecial3Hitbox_init(SakuyamonSpecial3Hitbox *this, Fighter *fighter, Vec3 *position) {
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
    this->unk18.vtable = SAKUYAMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SAKUYAMON_SPECIAL3_HITBOX_VTABLE.entries.entity;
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
    SakuyamonSpecial3Hitbox_playSound(this);
    return this;
}

/* The special move 3's hitbox's destructor: stops its sound, takes its member at 0x38 out of its list. */
void SakuyamonSpecial3Hitbox_destroy(SakuyamonSpecial3Hitbox *this, s32 flags) {
    ListNode *link;

    this->unk18.vtable = SAKUYAMON_SPECIAL3_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SAKUYAMON_SPECIAL3_HITBOX_VTABLE.entries.entity;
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

/* Plays sound 0xD4 and keeps its handle at 0xD4 (the special move 3's hitbox; the destructor stops it). */
void SakuyamonSpecial3Hitbox_playSound(SakuyamonSpecial3Hitbox *this) {
    this->unkD4 = soundControlPlaySound(&SOUND_CONTROL, 0xD4, 0);
}

/* The special move 3's spark, shed by its hitbox. */
typedef struct SakuyamonSpecial3Spark {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 angleX; /* three RANDOM values */
    /* 0x2C */ s32 angleY;
    /* 0x30 */ s32 angleZ;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 scale; /* eases towards 0x804 (SakuyamonSpecial3Spark_tick) */
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 vramY; /* Fighter_getVramY of the owner */
} SakuyamonSpecial3Spark;

SakuyamonSpecial3Spark *SakuyamonSpecial3Spark_init(SakuyamonSpecial3Spark *this, Fighter *fighter, Vec3 *position);

/* listRemove(&this->unk38.link), in the access order the game's compiler used */
static inline void unlinkSphere(SakuyamonSpecial3Hitbox *this) {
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

/* The special move 3's hitbox's tick, a ball: follows the character's node 19 until the move ends (then bursts, state
 * 2); it grows to 0x700 (state 0), sheds a spark every 4 frames (state 1), and fades out (state 2), deleted under shade
 * 8. Every frame it scrolls its texture, knocks toward the opponent, wobbles and updates its sphere. */
void SakuyamonSpecial3Hitbox_tick(SakuyamonSpecial3Hitbox *this) {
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
        Fighter_getNodePosition(this->fighter, (VECTOR *)&this->position, 19, &SAKUYAMON_SPECIAL3_NODE.offset);
        if (done != 0) {
            child = allocEntityMemory(0x3C);
            if (child != NULL) {
                ParticleCloud_init(entityOperatorNewAt(0x3C, child), 9, &this->position, this->radius, 0x20, -0x50,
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
                SakuyamonSpecial3Spark_init(entityOperatorNewAt(0x44, child), this->fighter, &this->position);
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
    Fighter_getOpponentTopPosition(this->fighter, (Vec3 *)&knockback);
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
void SakuyamonSpecial3Hitbox_hit(SakuyamonSpecial3Hitbox *this, void *arg) {
    Hit_apply(&this->unk18, arg);
    if (getHitFighter(arg) != NULL) {
        this->damage >>= 1;
    }
}

extern const SVECTOR SAKUYAMON_SPECIAL3_HITBOX_GRID[9][5];

static inline void setTranslationSK(long *dst, Vec3 *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;
    dst[0] = x;
    dst[1] = y;
    dst[2] = z;
}

/* Draws the special move 3's hitbox's ball: the 8 x 4 quads of the SAKUYAMON_SPECIAL3_HITBOX_GRID grid, scaled by
 * radius + radiusWobble (half of it in z) at the position, textured from columnU and rowV inside its window, at shade +
 * shadeWobble. */
void SakuyamonSpecial3Hitbox_draw(Entity *arg, s32 cameraArg) {
    SakuyamonSpecial3Hitbox *this = (SakuyamonSpecial3Hitbox *)arg;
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
            shape.corners[0] = &SAKUYAMON_SPECIAL3_HITBOX_GRID[i][j];
            shape.corners[1] = &SAKUYAMON_SPECIAL3_HITBOX_GRID[i][j + 1];
            shape.corners[2] = &SAKUYAMON_SPECIAL3_HITBOX_GRID[i + 1][j];
            shape.corners[3] = &SAKUYAMON_SPECIAL3_HITBOX_GRID[i + 1][j + 1];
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

extern const EntityVtableData SAKUYAMON_SPECIAL3_SPARK_VTABLE;

/* Constructs the special move 3's spark for fighter at position, with three random words. */
SakuyamonSpecial3Spark *SakuyamonSpecial3Spark_init(SakuyamonSpecial3Spark *this, Fighter *fighter, Vec3 *position) {
    s32 x, y, z;
    s32 random0, random1, random2;

    entityInit(&this->entity, 0);
    this->entity.vtable = &SAKUYAMON_SPECIAL3_SPARK_VTABLE.entries;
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
    this->angleX = random0;
    this->angleY = random1;
    this->angleZ = random2;
    this->scale = 0;
    this->unk3C = 0;
    this->vramY = Fighter_getVramY(fighter);
    return this;
}

/* The special move 3's spark's tick: scale eases a quarter of the way to 0x804 every frame, and the
 * entity deletes itself once it reaches 0x800. */
void SakuyamonSpecial3Spark_tick(SakuyamonSpecial3Spark *this) {
    this->scale += (0x804 - this->scale) >> 2;
    if (this->scale >= 0x800) {
        entityDelete(&this->entity);
    }
}

typedef struct {
    s32 words[8];
} AlignedSV4;

/* the spark's four corners, SVECTORs (-0x1000, -0x1000), (0, -0x1000), (-0x1000, 0) and (0, 0) kept as words: the
 * draw copies them a word at a time */
const AlignedSV4 SAKUYAMON_SPECIAL3_SPARK_CORNERS = { { 0xF000F000, 0, 0xF0000000, 0, 0xF000, 0, 0, 0 } };

/* Draws the special move 3's spark as a 4-quad cluster rotated by angleX/angleY/angleZ and scaled by scale. */
void SakuyamonSpecial3Spark_draw(SakuyamonSpecial3Spark *this, Camera *camera) {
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
    *(AlignedSV4 *)corners = SAKUYAMON_SPECIAL3_SPARK_CORNERS;
    UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv0)[0] = 0;
    UV_BYTES(shape.uv3)[0] = 0x3F;
    UV_BYTES(shape.uv1)[0] = 0x3F;
    UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv0)[1] = 0;
    UV_BYTES(shape.uv3)[1] = 0x3F;
    scale = this->scale;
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
    matrixRotateX(mp, this->angleX);
    matrixRotateY(mp, this->angleY);
    matrixRotateZ(mp, this->angleZ);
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

/* The special move 1's controller's destructor. */
void SakuyamonSpecial1Controller_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Copies the vector at 0x20 to out and returns out; nothing calls it.
 * The match depends on reading the three words before storing any, as vecCopy does. */
Vec3 *SakuyamonSpecial1Controller_getPosition(Unk800AA04C *this, Vec3 *out) {
    s32 x = this->unk20.vx;
    s32 y = this->unk20.vy;
    s32 z = this->unk20.vz;

    out->vx = x;
    out->vy = y;
    out->vz = z;
    return out;
}

/* The special move 1's computer controller's destructor, which Sakuyamon_spawnSpecial1Controller and
 * SakuyamonSpecial1ComputerController_init install. */
void SakuyamonSpecial1ComputerController_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs the special move 1's computer controller, which derives from the player's. */
SakuyamonSpecial1Controller *SakuyamonSpecial1ComputerController_init(SakuyamonSpecial1Controller *this,
                                                                      Fighter *fighter) {
    return constructComputerController(this, fighter);
}

/* The special move 1's hitbox's destructor. */
void SakuyamonSpecial1Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = SAKUYAMON_SPECIAL1_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SAKUYAMON_SPECIAL1_HITBOX_VTABLE.entries;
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

/* The special move 1's trail's destructor. */
void SakuyamonSpecial1Trail_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 1's effect's destructor. */
void SakuyamonSpecial1Effect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The special move 2's hitbox's destructor. */
void SakuyamonSpecial2Hitbox_destroy(UnkPartsEntity38 *this, s32 flags) {
    ListNode *node;

    this->base.vtable = SAKUYAMON_SPECIAL2_HITBOX_HIT_VTABLE;
    this->entity.vtable = &SAKUYAMON_SPECIAL2_HITBOX_VTABLE.entries;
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

/* The special move 2's effect's destructor. */
void SakuyamonSpecial2Effect_destroy(Entity *this, s32 flags) {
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

/* The special move 3's spark's destructor. */
void SakuyamonSpecial3Spark_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData SAKUYAMON_SPECIAL3_SPARK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SakuyamonSpecial3Spark_tick),
        VTABLE_ENTRY(0, SakuyamonSpecial3Spark_draw),
        VTABLE_ENTRY(0, SakuyamonSpecial3Spark_destroy),
    },
    VTABLE_END,
};

const VtableEntry SAKUYAMON_SPECIAL3_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, SakuyamonSpecial3Hitbox_hit),
    VTABLE_ENTRY(-0x18, SakuyamonSpecial3Hitbox_destroy),
    VTABLE_END,
};

const SakuyamonSpecial3HitboxVtableData SAKUYAMON_SPECIAL3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, SakuyamonSpecial3Hitbox_tick),
            VTABLE_ENTRY(0, SakuyamonSpecial3Hitbox_draw),
            VTABLE_ENTRY(0, SakuyamonSpecial3Hitbox_destroy),
        },
        VTABLE_ENTRY(0, SakuyamonSpecial3Hitbox_playSound),
    },
    VTABLE_END,
};

const EntityVtableData SAKUYAMON_SPECIAL3_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SakuyamonSpecial3Effect_tick),
        VTABLE_ENTRY(0, SakuyamonSpecial3Effect_draw),
        VTABLE_ENTRY(0, SakuyamonSpecial3Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData SAKUYAMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SakuyamonSpecial2Effect_tick),
        VTABLE_ENTRY(0, SakuyamonSpecial2Effect_draw),
        VTABLE_ENTRY(0, SakuyamonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const VtableEntry SAKUYAMON_SPECIAL2_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, SakuyamonSpecial2Hitbox_hit),
    VTABLE_ENTRY(-0x18, SakuyamonSpecial2Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData SAKUYAMON_SPECIAL2_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SakuyamonSpecial2Hitbox_tick),
        VTABLE_ENTRY(0, SakuyamonSpecial2Hitbox_draw),
        VTABLE_ENTRY(0, SakuyamonSpecial2Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData SAKUYAMON_SPECIAL1_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SakuyamonSpecial1Effect_tick),
        VTABLE_ENTRY(0, SakuyamonSpecial1Effect_draw),
        VTABLE_ENTRY(0, SakuyamonSpecial1Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData SAKUYAMON_SPECIAL1_TRAIL_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SakuyamonSpecial1Trail_tick),
        VTABLE_ENTRY(0, SakuyamonSpecial1Trail_draw),
        VTABLE_ENTRY(0, SakuyamonSpecial1Trail_destroy),
    },
    VTABLE_END,
};

const VtableEntry SAKUYAMON_SPECIAL1_HITBOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, SakuyamonSpecial1Hitbox_hit),
    VTABLE_ENTRY(-0x18, SakuyamonSpecial1Hitbox_destroy),
    VTABLE_END,
};

const EntityVtableData SAKUYAMON_SPECIAL1_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SakuyamonSpecial1Hitbox_tick),
        VTABLE_ENTRY(0, SakuyamonSpecial1Hitbox_draw),
        VTABLE_ENTRY(0, SakuyamonSpecial1Hitbox_destroy),
    },
    VTABLE_END,
};

const SakuyamonSpecial1ControllerVtableData SAKUYAMON_SPECIAL1_COMPUTER_CONTROLLER_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, SakuyamonSpecial1Controller_tick),
            VTABLE_ENTRY(0, entityDraw),
            VTABLE_ENTRY(0, SakuyamonSpecial1ComputerController_destroy),
        },
        VTABLE_ENTRY(0, SakuyamonSpecial1ComputerController_getDirection),
    },
    VTABLE_END,
};

const SakuyamonSpecial1ControllerVtableData SAKUYAMON_SPECIAL1_CONTROLLER_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, SakuyamonSpecial1Controller_tick),
            VTABLE_ENTRY(0, entityDraw),
            VTABLE_ENTRY(0, SakuyamonSpecial1Controller_destroy),
        },
        VTABLE_ENTRY(0, SakuyamonSpecial1Controller_getDirection),
    },
    VTABLE_END,
};

const FighterVtableData SAKUYAMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Sakuyamon_destroy),
        },
        VTABLE_ENTRY(0, Sakuyamon_endMove),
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
        VTABLE_ENTRY(0, Sakuyamon_attack1),
        VTABLE_ENTRY(0, Sakuyamon_attack2),
        VTABLE_ENTRY(0, Sakuyamon_attack3),
        VTABLE_ENTRY(0, Sakuyamon_upAttack),
        VTABLE_ENTRY(0, Sakuyamon_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Sakuyamon_throw),
        VTABLE_ENTRY(0, Sakuyamon_special1),
        VTABLE_ENTRY(0, Sakuyamon_special2),
        VTABLE_ENTRY(0, Sakuyamon_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Sakuyamon_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Fighter_airSpecial1),
        VTABLE_ENTRY(0, Sakuyamon_airSpecial2),
    },
    VTABLE_END,
};
const TrailPoint SAKUYAMON_SPECIAL3_NODE = { 19, { 0, 0, -0x123, 0 }, { 0xC0, 0xA8, 0x18, 0x00 } };
const TrailPoint D_8006B1AC[] = {
    { 0x13, { 0, 0, 0xA9, 0 }, { 0x00, 0x00, 0x00, 0x00 } },
    { 0x13, { 0, 0, 0x131, 0 }, { 0x80, 0x80, 0x80, 0x00 } },
    { 0x13, { 0, 0, 0x176, 0 }, { 0x80, 0x80, 0x80, 0x00 } },
};
