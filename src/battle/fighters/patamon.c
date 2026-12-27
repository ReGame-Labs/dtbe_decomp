/* Patamon (CHARACTER_PATAMON): the fighter createFighter builds for it, its moves (a throw that moves the opponent
 * along a line), and the entities they spawn: the special move 1's hitbox (and its children) and the special move
 * 2's effect. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/game/game_state.h"
#include "engine/gfx/display.h"
#include "engine/gfx/prim/alloc_dr_move.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/scene_graph.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "gte.h"

extern const FaceEntry PATAMON_FACES[];
extern const EntityVtableData PATAMON_SPECIAL2_EFFECT_VTABLE;
extern const EntityVtableData PATAMON_SPECIAL1_EFFECT_VTABLE;
extern const FighterVtableData PATAMON_VTABLE;

/* By the thrown character: where Patamon_throw holds it, an (x, y) offset when the two face opposite ways, then one
 * when they face the same way. */
s16 PATAMON_THROW_OFFSETS[CHARACTER_COUNT][4] = {
    { 0x4C, 0xC0, 0, 0xC0 },       /* AGUMON */
    { 0x66, 0x1D9, 0, 0x1D9 },     /* DUKEMON */
    { 0x33, 0xC0, 0, 0xC0 },       /* GABUMON */
    { 0xA6, 0xF3, -0x66, 0xF3 },   /* GUILMON */
    { 0xB3, 0x166, 0x19, 0x100 },  /* HOLYDRAMON */
    { 0x33, 0x18C, 0, 0x18C },     /* IMPERIALDRAMON */
    { 0x33, 0x18C, 0, 0x18C },     /* IMPERIALDRAMON_PALADIN_MODE */
    { 0xC, 0xCC, 0x33, 0xCC },     /* IMPMON */
    { 0x73, 0x1A6, -0x33, 0x1A6 }, /* BEELZEBUMON */
    { 0xC0, 0x1CC, 0x33, 0x119 },  /* METALGARURUMON */
    { 0x59, 0x1B3, -0x33, 0x1B3 }, /* OMEGAMON */
    { 0x26, 0x87, 0x26, 0x87 },    /* PATAMON */
    { 0x59, 0x14C, -0x2E, 0x14C }, /* RENAMON */
    { 0x26, 0x199, 0, 0x199 },     /* SAKUYAMON */
    { 0, 0x1A6, 0, 0x1A6 },        /* SAINTGARGOMON */
    { 0x66, 0x1A6, -0x19, 0x1A6 }, /* SERAPHIMON */
    { -0x33, 0x166, 0x66, 0x166 }, /* STINGMON */
    { 0xC, 0xCC, 0xC, 0xCC },      /* TAILMON */
    { 0x26, 0xB3, 0xC, 0xB3 },     /* TERRIERMON */
    { 0x4C, 0xB3, -0xC, 0xB3 },    /* V_MON */
    { 0x8C, 0x59, -0x40, 0x59 },   /* WORMMON */
    { 0xC, 0x199, 0x19, 0x199 },   /* WARGREYMON */
    { 0x99, 0x200, -0x66, 0x200 }, /* GOKUMON */
    { 0xC, 0x199, 0x19, 0x199 },   /* BLACKWARGREYMON */
};

Model *Fighter_getModel(Fighter *this);
extern const VECTOR D_8006A774;
void Patamon_moveAlongLine(Patamon *this, Fighter *fighter);
struct PatamonSpecial1Hitbox *PatamonSpecial1Hitbox_init(struct PatamonSpecial1Hitbox *this, Fighter *fighter,
                                                         Vec3 *position, VECTOR *velocity, Fight *fight);

/* Builds Patamon: a Fighter with its own vtable and faces. */
Patamon *Patamon_init(Patamon *this) {
    Fighter_init(&this->base);
    this->base.entity.vtable = &PATAMON_VTABLE.entries.entity;
    Fighter_setFaceTable(&this->base, PATAMON_FACES);
    this->special1Active = 0;
    return this;
}

/* Patamon's destructor. */
void Patamon_destroy(Entity *this, s32 flags) {
    this->vtable = &PATAMON_VTABLE.entries.entity;
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Ends a move: nothing to do. */
void Patamon_endMove(void) {
}

void Patamon_setIntroOffset(Patamon *this);

/* getSin (engine/math/sin_cos.c), inline. */
static inline s16 getSinInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* The intro: for 48 frames 0x3C8 eases along a sine from 0x1400 behind and 0xA00 up to (0, 0) (Patamon_setIntroOffset),
 * then is cleared. */
void Patamon_intro(Patamon *this, s32 frame) {
    if (frame == 0) {
        this->unk4B8 = 0;
        this->unk4CC.vx = 0;
        this->unk4CC.vy = 0;
        this->unk4CC.vz = 0;
        this->unk4CC.pad = 0;
        this->unk4DC.vx = 0;
        this->unk4DC.vy = 0;
        this->unk4DC.vz = 0;
        this->unk4DC.pad = 0;
        this->unk4CC.vx = -(Fighter_getFacing(&this->base) * 0x1400);
        this->unk4CC.vy = -0xA00;
    }
    if (frame < 48) {
        /* The match depends on getSin's inline (the table read in place computes its address first). */
        this->unk4B8 = getSinInline(frame * 21);
        Patamon_setIntroOffset(this);
    } else {
        this->base.unk3C8.vx = 0;
        this->base.unk3C8.vy = 0;
        this->base.unk3C8.vz = 0;
        this->base.unk3C8.pad = 0;
    }
}

/* Sets out's x and y to the point at t (4.12) of the way from from to to. */
void Patamon_lerpXY(Patamon *this, VECTOR *from, VECTOR *to, s32 t, VECTOR *out) {
    out->vx = from->vx + (((to->vx - from->vx) * t) >> 12);
    out->vy = from->vy + (((to->vy - from->vy) * t) >> 12);
}

/* Clamps 0x4B8 to 0..0x1000 and puts the character's 0x3C8 that far from 0x4CC to 0x4DC (Patamon_lerpXY). */
void Patamon_setIntroOffset(Patamon *this) {
    if (this->unk4B8 < 0) {
        this->unk4B8 = 0;
    }
    if (this->unk4B8 > 0x1000) {
        this->unk4B8 = 0x1000;
    }
    Patamon_lerpXY(this, &this->unk4CC, &this->unk4DC, this->unk4B8, &this->base.unk3C8);
}

/* Patamon's throw (move 11): grabs the opponent and moves them along a line from 0x4CC to 0x4DC,
 * swinging them around. */
void Patamon_throw(Patamon *this, s32 frame) {
    VECTOR position;
    s16 (*offsetsTable)[4];
    s32 facing;
    s32 diff;
    s16 *offsets;
    s32 offsetX;
    s32 offsetY;
    Fighter *opponent;
    s32 clip;
    int var1;
    int var2;

    Fighter_lockSteering(&this->base);
    var2 = 1;
    Fighter_throw(&this->base, frame);
    opponent = Fighter_getOpponent(&this->base);
    if (frame == 0) {
        this->unk4B4 = Fighter_getFacing(&this->base);
    }
    facing = Fighter_getFacing(opponent);
    offsetY = Fighter_getCharacter(opponent);
    offsetsTable = PATAMON_THROW_OFFSETS;
    offsets = offsetsTable[offsetY];
    diff = this->unk4B4 + facing;
    diff = (diff >= 0) ? diff : -diff;
    offsets += diff;
    offsetX = offsets[0];
    offsetY = offsets[1];

    if (frame == 0) {
        Fighter_hold(opponent, 90);
        Fighter_playSound(&this->base, 8);
        Fighter_playActionClip(&this->base, 3, 0, 0, -1);
        this->unk4B8 = 0;
        Fighter_getPosition(&this->base, (Vec3 *)&this->unk4CC);
        *(Vec3 *)&this->unk4BC = *(Vec3 *)&this->unk4CC;
    }

    if (frame < 70 && (frame & 0xF) == 0) {
        Fighter_playSound(&this->base, 14);
    }
    var1 = 1;

    if (frame < 10) {
        Fighter_getPosition(opponent, (Vec3 *)&this->unk4DC);
        this->unk4DC.vy -= 0x80 + offsetY;
        this->unk4B8 += 0x1A0;
        this->unk4DC.vx -= offsetX * this->unk4B4;
        Patamon_moveAlongLine(this, &this->base);
        return;
    }

    if (frame == 10) {
        s32 vx;
        s32 vy;
        s32 vz;

        Fighter_playActionClip(&this->base, 11, 0, 0, -1);
        this->unk4B8 = 0;
        Fighter_getPosition(opponent, (Vec3 *)&this->unk4CC);
        vx = this->unk4CC.vx;
        vy = this->unk4CC.vy - 0x280;
        vz = this->unk4CC.vz;
        this->unk4DC.vx = vx;
        this->unk4DC.vz = vz;
        this->unk4DC.vy = vy;
        switch (Fighter_getCharacter(opponent)) {
        case CHARACTER_STINGMON:
            clip = 13;
            break;
        case CHARACTER_METALGARURUMON:
        case CHARACTER_TERRIERMON:
            clip = 3;
            break;
        default:
            clip = 4;
            break;
        }
        Fighter_setClip(opponent, clip, 2, 0);
    }

    if (frame < 65) {
        Fighter_getPosition(opponent, (Vec3 *)&position);
        position.vy -= offsetY;
        position.vx -= offsetX * this->unk4B4;
        Fighter_setPosition(&this->base, (Vec3 *)&position);
        this->base.velocity.vx = 0;
        this->base.velocity.vy = 0;
        this->base.velocity.vz = 0;
        this->base.velocityPad = 0;
        this->unk4B8 += 0x4A;
        Patamon_moveAlongLine(this, opponent);
        return;
    }

    if (frame == 65) {
        s32 vx;
        s32 vy;
        s32 vz;

        Fighter_playActionClip(&this->base, 3, 0, 0, -1);
        this->unk4B8 = 0;
        Fighter_getPosition(&this->base, (Vec3 *)&this->unk4CC);
        vx = this->unk4CC.vx;
        vy = this->unk4CC.vy - 0x133;
        vz = this->unk4CC.vz;
        this->unk4DC.vx = vx;
        this->unk4DC.vz = vz;
        this->unk4DC.vy = vy;
    }

    if (frame < 74) {
        this->base.dropThroughFrames = var1;
        this->unk4B8 += 0x200;
        Patamon_moveAlongLine(this, &this->base);
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        return;
    }

    if (frame == 75) {
        this->base.dropThroughFrames = 1;
        Fighter_playActionClip(&this->base, 4, 0, 0, -1);
        if (this->unk4B4 > 0) {
            Fighter_faceLeft(&this->base, 0);
        } else {
            Fighter_faceRight(&this->base, 0);
        }
        this->unk4B8 = 0;
        Fighter_getPosition(&this->base, (Vec3 *)&this->unk4CC);
    }

    if (frame < 79) {
        this->base.dropThroughFrames = var2;
        this->unk4B8 += 0x400;
        Fighter_getPosition(opponent, (Vec3 *)&this->unk4DC);
        this->unk4DC.vy -= offsetY;
        this->unk4DC.vx -= offsetX * this->unk4B4;
        Patamon_moveAlongLine(this, &this->base);
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        return;
    }

    if (frame == 79) {
        s32 dx;
        s32 dy;

        Fighter_getPosition(&this->base, (Vec3 *)&this->unk4CC);
        Fighter_getPosition(opponent, (Vec3 *)&this->unk4DC);
        dx = this->unk4DC.vx - (this->unk4CC.vx + offsetX * this->unk4B4);
        dy = this->unk4DC.vy - (this->unk4CC.vy + offsetY);
        if (SquareRoot0(dx * dx + dy * dy) < 102) {
            do { position = D_8006A774; Fighter_takeHit(opponent, 0xC08C1C00, (Vec3 *)&position, 0); } while (0);
            Fighter_spawnHitSpark(&this->base, 0x100);
        }
        this->unk4B8 = 0;
        *(Vec3 *)&this->unk4DC = *(Vec3 *)&this->unk4BC;
    }

    if (frame < 96) {
        if (Fighter_isOnGround(&this->base)) {
            Fighter_stopActionClip(&this->base);
            return;
        }
        this->unk4B8 += 0x100;
        Patamon_moveAlongLine(this, &this->base);
    }

    if (frame == 95) {
        Fighter_stopActionClip(&this->base);
    }
}

/* Clamps 0x4B8 to 0..0x1000 and sets fighter moving (0x3B4, in 1/256ths) from its position to the point
 * that far from 0x4CC to 0x4DC (Patamon_lerpXY), clearing 0x3A4..0x3B0 and 0x3BC. */
void Patamon_moveAlongLine(Patamon *this, Fighter *fighter) {
    Vec3 position;
    VECTOR target;

    if (this->unk4B8 < 0) {
        this->unk4B8 = 0;
    }
    if (this->unk4B8 > 0x1000) {
        this->unk4B8 = 0x1000;
    }
    Fighter_getPosition(fighter, &position);
    Patamon_lerpXY(this, &this->unk4CC, &this->unk4DC, this->unk4B8, &target);
    fighter->force.vz = 0;
    fighter->velocity.vx = 0;
    fighter->velocity.vy = 0;
    fighter->velocity.vz = 0;
    fighter->velocityPad = 0;
    fighter->force.vx = (target.vx - position.vx) << 8;
    fighter->force.vy = (target.vy - position.vy) << 8;
}

void Patamon_spawnSpecial1Hitbox(Fighter *this);

/* Special move 1: at frame 0 stops when the hitbox is still out, else the voice and the clip; the hitbox at frame
 * 20. */
void Patamon_special1(Patamon *this, s32 frame) {
    if (frame == 0) {
        if (this->special1Active != 0) {
            Fighter_stopActionClip(&this->base);
            return;
        }
        Fighter_playVoice(&this->base, 0xC9);
        Fighter_playActionClip(&this->base, FIGHTER_CLIP_SPECIAL1, 0, 0, -1);
    }
    if (frame == 20) {
        Patamon_spawnSpecial1Hitbox(&this->base);
    }
}

/* Special move 1 in the air: at frame 0 stops when the hitbox is still out (special1Active), else the voice and the
 * clip; the hitbox at frame 3; before frame 17 the force brakes a sixteenth of the horizontal velocity and any fall. */
void Patamon_airSpecial1(Patamon *this, s32 frame) {
    if (frame == 0) {
        if (this->special1Active != 0) {
            Fighter_stopActionClip(&this->base);
            return;
        }
        Fighter_playVoice(&this->base, 0xC9);
        Fighter_playActionClip(&this->base, FIGHTER_CLIP_AIR_SPECIAL1, 2, 0, -1);
    }
    if (frame == 3) {
        Patamon_spawnSpecial1Hitbox(&this->base);
    }
    if (frame < 17) {
        this->base.force.vx -= this->base.velocity.vx >> 4;
        if (this->base.velocity.vy > 0) {
            this->base.force.vy -= this->base.velocity.vy;
        }
    }
}

/* Spawns the special move 1's hitbox 64 in front of the fighter and 0x60 up, 96 a frame forward, then its sound and
 * Fighter_setSpecial1Cooldown(40). */
void Patamon_spawnSpecial1Hitbox(Fighter *this) {
    s32 facing = Fighter_getFacing(this);
    Fight *fight;
    Vec3 position;
    VECTOR velocity;
    Entity *child;

    Fighter_getPosition(this, &position);
    velocity.vx = facing * 96;
    velocity.vy = 0;
    velocity.vz = 0;
    position.vx += facing * 64;
    position.vy -= 0x60;
    fight = Fighter_getScene(this);
    child = allocEntityMemory(0xC8);
    if (child != NULL) {
        PatamonSpecial1Hitbox_init(entityOperatorNewAt(0xC8, child), this, &position, &velocity, fight);
    }
    Fighter_addEntity(this, child);
    Fighter_playSound(this, 0xC6);
    Fighter_setSpecial1Cooldown(this, 40);
}

Fighter *Patamon_findOpponentInReach(Fighter *this);
s32 Patamon_getSpecial2Lift(Fighter *this);
void Patamon_spawnSpecial2Effect(Fighter *this);

/* Special move 2: a lunge at the opponent. At frame 0 a push forward and up; until frame 15 (when the opponent is in
 * reach, Patamon_findOpponentInReach) it is pulled along, with the hit at frame 4; at frame 15 it catches the opponent
 * if one is in reach (else the move is cut short), braking both and launching the opponent up unless it guards; then
 * every 6 frames a hit until frame 31 and a copy of the effect every other frame until frame 22. */
void Patamon_special2(Patamon *this, s32 frame) {
    Fighter *opponent;
    s32 push;

    Fighter_lockSteering(&this->base);
    Fighter_special2(&this->base, frame);
    opponent = Fighter_getOpponent(&this->base);
    if (frame == 0) {
        Fighter_playSound(&this->base, 8);
        push = ((s64)this->base.mass * 0x38E0) >> 16;
        this->special2Active = 0;
        this->base.force.vx += push * Fighter_getFacing(&this->base);
        this->base.force.vy -= ((s64)this->base.mass * 0x2AA8) >> 16;
    }
    if (frame < 15) {
        if (frame == 4) {
            Fighter_setAttackParts(&this->base, 2);
            this->base.hitDamage = 0xAC0800;
        }
        if (Patamon_findOpponentInReach(&this->base)) {
            s32 brake = ((s64)this->base.velocity.vx * -0x666) >> 12;
            this->base.force.vy += 0x333;
            this->base.force.vx += brake;
        }
    }
    if (frame == 15) {
        if (Patamon_findOpponentInReach(&this->base) == NULL) {
            Fighter_stopActionClip(&this->base);
            return;
        }
        Fighter_playVoice(&this->base, 0xCA);
        Fighter_playSound(&this->base, 8);
        this->special2Active = 1;
        this->special2Timer = 1;
        this->base.force.vx = -this->base.velocity.vx;
        this->base.force.vy = -(((s64)this->base.mass * 0x6388) >> 16);
        if (!Fighter_isGuarding(opponent)) {
            opponent->force.vx = -opponent->velocity.vx;
            opponent->force.vy = -Patamon_getSpecial2Lift(&this->base);
        }
        this->base.hitKnockback.vx = 0;
    }
    if (this->special2Active) {
        if (frame < 0x1F) {
            if (--this->special2Timer == 0) {
                this->special2Timer = 6;
                Fighter_setAttackParts(&this->base, 0xCC);
                this->base.hitDamage = 0x44AC0900;
            }
        } else {
            this->base.attackParts = 0;
        }
        if (Fighter_isGuarding(opponent)) {
            this->base.hitKnockback.vy = 0;
        } else {
            this->base.hitKnockback.vy = -0xE38;
        }
        if (frame < 0x16 && (frame & 1) == 0) {
            Patamon_spawnSpecial2Effect(&this->base);
        }
    }
}

/* an axis next to AXIS_Y and AXIS_Z in the executable's data */
extern VECTOR D_80010874;

/* Whether the character Fighter_getOpponent gives is in reach: when Fighter_isThrowable holds for it, what
 * Fighter_findOpponentInCone finds within both Fighter_getRadius sizes plus 0xA0 (squared) around AXIS_Z, else around
 * D_80010874; NULL otherwise. */
Fighter *Patamon_findOpponentInReach(Fighter *this) {
    Fighter *opponent = Fighter_getOpponent(this);
    s32 reach;
    s32 range;

    if (!Fighter_isThrowable(opponent)) {
        return NULL;
    }
    reach = Fighter_getRadius(this) + Fighter_getRadius(opponent) + 0xA0;
    range = reach * reach;
    /* The match depends on reusing opponent for the character found (a local of its own stays in $v0) */
    opponent = Fighter_findOpponentInCone(this, &AXIS_Z, range, 0x200);
    if (opponent != NULL) {
        return opponent;
    }
    return Fighter_findOpponentInCone(this, &D_80010874, range, 0x200);
}

/* A value by the opponent's character: 0x3FFC for Patamon, 0x4718 for Renamon, Seraphimon and Wormmon, 0x4E34 for any
 * other. */
s32 Patamon_getSpecial2Lift(Fighter *this) {
    s32 value;

    switch (Fighter_getCharacter(Fighter_getOpponent(this))) {
    case CHARACTER_PATAMON:
        value = 0x3FFC;
        break;
    case CHARACTER_RENAMON:
    case CHARACTER_SERAPHIMON:
    case CHARACTER_WORMMON:
        value = 0x4718;
        break;
    default:
        value = 0x4E34;
        break;
    }
    return value;
}

/* Creates the special move 2's effect (0x120 bytes) with g++'s new, and hands it
 * to Fighter_addEntity. Its constructor PatamonSpecial2Effect_init is inlined. */
void Patamon_spawnSpecial2Effect(Fighter *this) {
    Entity *child = allocEntityMemory(0x120);

    if (child != NULL) {
        Entity *e = entityOperatorNewAt(0x120, child);

        WarGreymonSpecial2Effect_init(e, this);
        e->vtable = &PATAMON_SPECIAL2_EFFECT_VTABLE.entries;
    }
    Fighter_addEntity(this, child);
}

/* The special move 1's hitbox (0xC8 bytes): while it lives its fighter's special1Active is set. */
typedef struct PatamonSpecial1Hitbox {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Patamon *fighter;
    /* 0x88 */ VECTOR position;
    /* 0x98 */ Vec3 velocity;
    /* 0xA4 */ s32 velocityPad;
    /* 0xA8 */ s32 ticks;
    /* 0xAC */ s32 unkAC;  /* bit 0 once it stops hitting (tick 36, off screen or a touch); bit 1 after a touch */
    /* 0xB0 */ s32 scale[2]; /* x and y of the drawn ring and glow, 0x100 = 1 (0x100 and 0xC0) */
    /* 0xB8 */ s32 radius; /* the sphere's: grows by 0x33 to 0xC0 while it hits, then shrinks to its end */
    /* 0xBC */ s32 grabDepth; /* RotTransPers's depth at the last grab: the ring draws only when nonzero */
    /* 0xC0 */ s16 grabNow;   /* set by every tick: the next draw grabs the framebuffer square around it */
    /* 0xC2 */ s16 grabbed;   /* 1 grabbed, 0 too close to the screen's edge, -1 off screen */
    /* 0xC4 */ u16 vramY; /* Fighter_getVramY of the fighter */
} PatamonSpecial1Hitbox;

extern const EntityVtableData PATAMON_SPECIAL1_HITBOX_VTABLE;

/* Builds the special move 1 hitbox of fighter at position, moving by velocity: a sphere in its side's list of fight,
 * hitting 0x7A81AA0 with a knockback of 64 times velocity's x and as much up; it sets the fighter's
 * special1Active. */
PatamonSpecial1Hitbox *PatamonSpecial1Hitbox_init(PatamonSpecial1Hitbox *this, Fighter *fighter, Vec3 *position,
                                                  VECTOR *velocity, Fight *fight) {
    VECTOR knockback;
    s32 x, y, z;
    s32 vx, vy, vz;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &PATAMON_SPECIAL1_HITBOX_VTABLE.entries;
    TrackedHit_init(&this->parts.unk18, fighter, 0x7A81AA0, (Vec3 *)velocity, 0);
    CollisionSphere_init(&this->parts.part, position, 0, &this->parts.unk18);
    knockback = *velocity;
    knockback.vx <<= 6;
    knockback.vy = -abs(knockback.vx);
    knockback.vz = 0;
    Hit_setKnockback(&this->parts.unk18.base, &knockback);
    this->parts.part.entity = &this->parts.entity;
    this->fighter = (Patamon *)fighter;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    vx = velocity->vx;
    vy = velocity->vy;
    vz = velocity->vz;
    this->ticks = 0;
    this->unkAC = 0;
    this->scale[0] = 0x100;
    this->scale[1] = 0xC0;
    this->radius = 0;
    this->grabNow = 0;
    this->grabbed = 0;
    this->velocity.vx = vx;
    this->velocity.vy = vy;
    this->velocity.vz = vz;
    this->vramY = Fighter_getVramY(fighter);
    if (Fighter_getSide(&this->fighter->base) == 0) {
        Fight_addSide0Shape(fight, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(fight, &this->parts.part.link);
    }
    this->fighter->special1Active = 1;
    return this;
}

/* The special move 1 hitbox's destructor: clears the fighter's special1Active and calls its
 * Fighter_setSpecial1Cooldown(1). */
void PatamonSpecial1Hitbox_destroy(PatamonSpecial1Hitbox *this, s32 flags) {
    ListNode *node;

    this->parts.entity.vtable = &PATAMON_SPECIAL1_HITBOX_VTABLE.entries;
    this->fighter->special1Active = 0;
    Fighter_setSpecial1Cooldown(&this->fighter->base, 1);
    this->parts.part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.node), in the access order the game's compiler used */
    node = &this->parts.part.link;
    this->parts.part.link.next->prev = this->parts.part.link.prev;
    node->prev->next = this->parts.part.link.next;
    this->parts.part.link.next = node;
    this->parts.part.link.prev = node;
    this->parts.unk18.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->parts.entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

struct PatamonSpecial1Effect *PatamonSpecial1Effect_init(struct PatamonSpecial1Effect *this, Vec3 *position);

/* Moves by the velocity (braking x for its first 3 ticks). While it hits, its sphere follows it and grows; a touch,
 * tick 36 or going off screen disables the sphere. Then it shrinks with an effect a tick and deletes itself once its
 * radius is gone. */
void PatamonSpecial1Hitbox_tick(PatamonSpecial1Hitbox *this) {
    s32 x, y, z;
    Entity *child;

    /* The match depends on vecAddInPlace's shape: the position read whole, then added to, then stored. */
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    if (this->ticks < 3) {
        this->velocity.vx -= this->velocity.vx >> 3;
    }
    if (this->ticks >= 36 || this->grabbed == -1) {
        this->unkAC |= 1;
        this->parts.part.flags.bits.disabled = 1;
    }
    if (this->unkAC == 0) {
        this->parts.part.radius = this->radius;
        this->radius += 0x33;
        /* The match depends on this copy reading its three words before any store, in its own scope. */
        {
            s32 px = this->position.vx;
            s32 py = this->position.vy;
            s32 pz = this->position.vz;

            this->parts.part.position.vx = px;
            this->parts.part.position.vy = py;
            this->parts.part.position.vz = pz;
        }
        if (this->radius > 0xC0) {
            this->radius = 0xC0;
        }
        if (this->parts.part.flags.bits.touched) {
            this->parts.part.flags.bits.disabled = 1;
            this->unkAC |= 3;
        }
    } else {
        this->radius -= 0x33;
        if (this->radius <= 0) {
            entityDelete(&this->parts.entity);
            return;
        }
        child = allocEntityMemory(0x4C);
        if (child != NULL) {
            PatamonSpecial1Effect_init(entityOperatorNewAt(0x4C, child), (Vec3 *)&this->position);
        }
        entityAddSibling(&this->parts.entity, child);
    }
    this->grabNow = 1;
    this->ticks++;
}

/* The shape buildPolyFT3 projects (engine/gfx/prim/build_line_f3.h takes it as void *): a PolyFT4Shape of
 * three corners. */
typedef struct PolyFT3Shape {
    /* 0x00 */ u32 flags;
    /* 0x04 */ const SVECTOR *corners[3];
    /* 0x10 */ u32 color;
    /* 0x14 */ u16 uv0, clut;
    /* 0x18 */ u16 uv1, tpage;
    /* 0x1C */ u16 uv2, pad1E;
} PolyFT3Shape; /* size 0x20 */

static inline void setCorner(SVECTOR *corner, s16 x, s16 y, s16 z) {
    corner->vx = x;
    corner->vy = y;
    corner->vz = z;
}

/* Draws the special move 1's hitbox. When the last draw grabbed the framebuffer around it, a disc of 16 triangles of
 * that picture (a 15-bit page at x 0x1C0, 0x80 below vramY), its radius of 31 texels stretched to the hitbox's, which
 * magnifies what is behind it; then a glow quad a quarter wider. Once per tick it then projects its position and grabs
 * the 64 by 64 framebuffer square around it for the next draw, or notes in grabbed that the point is too close to the
 * edge (0) or off screen (-1).
 * The match depends on taking the camera as the s32 the vtable passes and casting it in a local (as in
 * SeraphimonSpecial1Hitbox_draw), on the disc's color and texels in locals, on size serving the disc and the glow, and
 * on the disc's shape and the grab's rect sharing a stack slot. */
void PatamonSpecial1Hitbox_draw(PatamonSpecial1Hitbox *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    VECTOR position;
    SVECTOR corners[4];
    union {
        PolyFT3Shape shape;
        RECT rect;
    } disc; /* the disc's triangles, then the square to grab */
    u_long *ot;
    void *packet;
    s32 zShift;
    s32 radius;
    s32 size;
    s16 grab;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    position = this->position;
    radius = this->radius;
    if (this->grabbed > 0 && this->grabDepth != 0) {
        u32 color = 0x808080;
        s32 texels;
        s32 i;

        size = radius;
        texels = 31;
        disc.shape.flags = 0;
        disc.shape.corners[0] = &corners[0];
        disc.shape.corners[1] = &corners[1];
        disc.shape.corners[2] = &corners[2];
        UV_BYTES(disc.shape.uv0)[0] = 0x20;
        UV_BYTES(disc.shape.uv0)[1] = 0xA0;
        disc.shape.color = color;
        corners[0].vx = position.vx;
        corners[0].vy = position.vy;
        corners[0].vz = corners[1].vz = corners[2].vz = position.vz;
        disc.shape.tpage = ((this->vramY & 0x100) >> 4) | 0x107 | ((this->vramY & 0x200) << 2);
        for (i = 0; i <= 0x1000; i += 0x100) {
            s32 angle = i & 0xFFF;
            s32 sin = COS_SIN_TABLE[angle].sin;
            s32 cos = COS_SIN_TABLE[angle].cos;
            s32 dx = (size * sin * this->scale[0]) >> 20;
            s32 dy = (size * cos * this->scale[1]) >> 20;

            corners[1].vx = corners[2].vx;
            corners[1].vy = corners[2].vy;
            corners[2].vx = position.vx + dx;
            corners[2].vy = position.vy - dy;
            UV_BYTES(disc.shape.uv1)[0] = UV_BYTES(disc.shape.uv2)[0];
            UV_BYTES(disc.shape.uv1)[1] = UV_BYTES(disc.shape.uv2)[1];
            UV_BYTES(disc.shape.uv2)[0] = ((texels * sin * this->scale[0]) >> 20) + 0x20;
            UV_BYTES(disc.shape.uv2)[1] = -0x60 - ((texels * cos * this->scale[1]) >> 20);
            if (i != 0) {
                packet = buildPolyFT3(&disc.shape, packet, ot, zShift);
            }
        }
    }
    {
        PolyFT4Shape shape;
        s32 half = radius + (radius >> 2);

        size = (half * this->scale[0]) >> 8;
        corners[0].vx = corners[2].vx = position.vx - size;
        corners[1].vx = corners[3].vx = position.vx + size;
        size = (half * this->scale[1]) >> 8;
        corners[0].vy = corners[1].vy = position.vy - size;
        corners[2].vy = corners[3].vy = position.vy + size;
        corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
        shape.corners[0] = &corners[0];
        shape.corners[1] = &corners[1];
        shape.corners[2] = &corners[2];
        shape.corners[3] = &corners[3];
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0xFF;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0xFF;
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0xC0;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0xC0;
        shape.color = 0x101010;
        shape.clut = ((this->vramY + 0xFF) << 6) | 0x1D;
        shape.tpage = ((this->vramY & 0x100) >> 4) | 0x27 | ((this->vramY & 0x200) << 2);
        shape.flags = 9;
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
    }
    grab = this->grabNow;
    if (grab == 1) {
        long screen;
        long depth;
        long flag;
        RECT *shown;
        s32 x;
        s32 y;

        this->grabNow = 0;
        shown = getShownBufferRect();
        setCorner(&corners[0], position.vx, position.vy, position.vz);
        this->grabDepth = RotTransPers(&corners[0], &screen, &depth, &flag);
        x = ((DVECTOR *)&screen)->vx;
        y = ((DVECTOR *)&screen)->vy;
        /* The match depends on the (s16) in this range test and none in the next. */
        if ((s16)x < -0x20 || (s16)x > 0x160 || y < -0x20 || y > 0x110) {
            this->grabbed = -1;
        } else if (x < 0x20 || x > 0x120 || y < 0x20 || y > 0xD0) {
            this->grabbed = 0;
        } else {
            disc.rect.x = x - 0x20 + shown->x;
            disc.rect.y = y - 0x20 + shown->y;
            disc.rect.w = 0x40;
            disc.rect.h = 0x40;
            AddPrim(ot, allocDrMove(&disc.rect, 0x1C0, this->vramY + 0x80));
            this->grabbed = grab;
        }
    }
}

/* The special move 1's effect (0x4C bytes), which the hitbox leaves every frame while it shrinks: a ring of 16
 * quads around a point that widens for 8 frames. */
typedef struct PatamonSpecial1Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ VECTOR position;
    /* 0x28 */ s32 radius[2]; /* the ring's two edges: 0x80 and 0x4C, 46 and 51 more a frame */
    /* 0x30 */ s32 scale[2];  /* of the cosine and sine parts, 0x100 = 1 */
    /* 0x38 */ u32 color;
    /* 0x3C */ s32 angle;     /* of the first quad */
    /* 0x40 */ s32 angleStep; /* between the quads */
    /* 0x44 */ s16 quads;
    /* 0x46 */ s16 ticked;    /* set by the tick, cleared by the draw, which draws only when it is set */
    /* 0x48 */ s32 frames;
} PatamonSpecial1Effect;

/* Builds the special move 1's effect at the position: a grey ring of 16 quads. */
PatamonSpecial1Effect *PatamonSpecial1Effect_init(PatamonSpecial1Effect *this, Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &PATAMON_SPECIAL1_EFFECT_VTABLE.entries;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->radius[0] = 0x80;
    this->radius[1] = 0x4C;
    this->scale[0] = 0x100;
    this->scale[1] = 0x100;
    this->color = 0x808080;
    this->angle = 0;
    this->angleStep = 0x100;
    this->quads = 16;
    this->frames = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    return this;
}

/* The special move 1 effect's destructor. */
void PatamonSpecial1Effect_destroy(Entity *this, s32 flags) {
    this->vtable = &PATAMON_SPECIAL1_EFFECT_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Widens the ring for 8 frames, then deletes it. */
void PatamonSpecial1Effect_tick(PatamonSpecial1Effect *this) {
    if (this->frames >= 8) {
        entityDelete(&this->entity);
    } else {
        this->ticked = 1;
        this->radius[0] += 46;
        this->radius[1] += 51;
        this->frames++;
    }
}

/* Draws the special move 1 effect once per tick: a ring of quads between radius[0] and radius[1] around its
 * position, each textured with the framebuffer under it (a 15-bit page at the quad's leftmost screen x, 8 lines up),
 * which makes the air ripple. */
void PatamonSpecial1Effect_draw(PatamonSpecial1Effect *this, Camera *camera) {
    VECTOR position;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    long screen;
    long depth;
    long flag;
    u_long *ot;
    s32 zShift;
    void *packet;
    s16 vramY;
    s32 outer;
    s32 inner;
    s32 angleStep;
    s32 quads;
    s32 i;
    s32 outerV;
    s32 innerV;
    s32 angle;
    s32 outerX, innerX;
    s32 outerPrevX, innerPrevX;
    s32 outerPrevV, innerPrevV;
    s32 cos, sin;
    s32 left;

    if (this->ticked == 0) {
        return;
    }
    this->ticked = 0;
    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    vramY = (getShownBufferRect()->y + 0xFF) & ~0xFF;
    outerV = 0;
    innerV = 0;
    angle = this->angle;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    position = this->position;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = position.vz;
    shape.color = this->color;
    quads = (u16)this->quads;
    outer = this->radius[0];
    inner = this->radius[1];
    angleStep = this->angleStep;
    outerX = 0;
    innerX = 0;
    for (i = 0; i <= quads; i++) {
        angle &= 0xFFF;
        sin = COS_SIN_TABLE[angle].sin;
        cos = COS_SIN_TABLE[angle].cos;
        corners[0].vx = corners[1].vx;
        corners[0].vy = corners[1].vy;
        corners[2].vx = corners[3].vx;
        corners[2].vy = corners[3].vy;
        corners[1].vx = position.vx + ((outer * sin * this->scale[0]) >> 20);
        corners[1].vy = position.vy - ((outer * cos * this->scale[1]) >> 20);
        corners[3].vx = position.vx + ((inner * sin * this->scale[0]) >> 20);
        corners[3].vy = position.vy - ((inner * cos * this->scale[1]) >> 20);
        angle += angleStep;
        RotTransPers(&corners[1], &screen, &depth, &flag);
        outerPrevX = outerX;
        outerX = ((DVECTOR *)&screen)->vx;
        outerPrevV = outerV;
        outerV = (s16)(((DVECTOR *)&screen)->vy - 8);
        /* the inner copies are taken before the second projection (they cross the call in the game) */
        innerPrevX = innerX;
        innerPrevV = innerV;
        RotTransPers(&corners[3], &screen, &depth, &flag);
        innerX = ((DVECTOR *)&screen)->vx;
        innerV = (s16)(((DVECTOR *)&screen)->vy - 8);
        if (i != 0) {
            left = outerPrevX;
            if (outerX < left) {
                left = outerX;
            }
            if (innerPrevX < left) {
                left = innerPrevX;
            }
            if (innerX < left) {
                left = innerX;
            }
            /* the page x is the s16 value again: (s16) gives the game's srl/ori order, as u32 or u16 do not */
            left = (s16)(left & ~0x3F);
            UV_BYTES(shape.uv0)[0] = outerPrevX - left;
            UV_BYTES(shape.uv0)[1] = outerPrevV;
            UV_BYTES(shape.uv1)[0] = outerX - left;
            UV_BYTES(shape.uv1)[1] = outerV;
            UV_BYTES(shape.uv2)[0] = innerPrevX - left;
            UV_BYTES(shape.uv2)[1] = innerPrevV;
            UV_BYTES(shape.uv3)[0] = innerX - left;
            UV_BYTES(shape.uv3)[1] = innerV;
            shape.tpage = getTPage(2, 0, (s16)left, vramY);
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

/* The special move 2's effect (0x120 bytes), which derives from WarGreymon's special move 2's effect: a band of eight
 * points, the model matrix and the shade and VRAM row of its quads. */
typedef struct PatamonSpecial2Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ MATRIX matrix;
    /* 0x3C */ SVECTOR band[8][2]; /* the band's points, two per step */
    /* 0xBC */ VECTOR unkBC;
    /* 0xCC */ VECTOR unkCC[4];
    /* 0x10C */ s32 unk10C;
    /* 0x110 */ s32 unk110; /* the turn about y */
    /* 0x114 */ s32 shade;
    /* 0x118 */ s32 unk118;
    /* 0x11C */ s32 vramY;
} PatamonSpecial2Effect;

/* copy32BytesFixedLow with dst and src given the other way round: GCC then puts the world in $a3 and the local in
 * $a2, the registers this function's copy uses. */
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

/* Draws the special move 2's effect: 8 quads around the band, each from a step's first point to the next step's two
 * points and the second point of the step after, with the 32 by 32 picture at (0xA0, 0xC0) and a shade fading from
 * black, semi-transparent. */
void PatamonSpecial2Effect_draw(PatamonSpecial2Effect *this, Camera *camera) {
    Model *model;
    MATRIX *world;
    MATRIX m;
    PolyGT4Shape shape;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 vramY;
    s32 shade;
    s32 half;
    s32 i;
    s32 next;
    s32 after;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    model = Fighter_getModel(this->fighter);
    world = sceneObjectGetWorld(&model->group.object);
    m = *world;
    matrixRotateY(&m, this->unk110);
    matrixScale(&m, 0xCCC, 0x666, 0x999);
    setModelMatrix(&m);

    shape.u0 = shape.u2 = 0xA0;
    shape.u1 = shape.u3 = 0xBF;
    shape.v0 = shape.v1 = 0xC0;
    shape.v2 = shape.v3 = 0xDF;
    shape.colors[0] = shape.colors[1] = 0;
    shape.flags = 9;
    shade = this->shade;
    half = shade >> 1;
    shape.colors[2] = shape.colors[3] = half | (shade << 8) | (half << 16);
    vramY = this->vramY;
    shape.clut = getClut(0x1D0, vramY + 0xFE);
    shape.tpage = getTPage(0, 1, 0x1C0, vramY);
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
        packet = buildPolyGT4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* The special move 2's effect's destructor, which Patamon_spawnSpecial2Effect and PatamonSpecial2Effect_init install.
 */
void PatamonSpecial2Effect_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Constructs the special move 2's effect, which derives from WarGreymon's special move 2's
 * effect. */
Entity *PatamonSpecial2Effect_init(Entity *this, Fighter *fighter) {
    WarGreymonSpecial2Effect_init(this, fighter);
    this->vtable = &PATAMON_SPECIAL2_EFFECT_VTABLE.entries;
    return this;
}

/* Patamon's faces (Fighter_setFace): for each, the frame buffer rectangles it copies and where to. */
const RECT D_8006A714 = { 0x140, 0, 12, 40 };
const RECT D_8006A71C = { 0x140, 0xFA, 16, 1 };
const RECT D_8006A724 = { 0x14C, 0x28, 12, 40 };
const RECT D_8006A72C = { 0x140, 0xE8, 16, 1 };
const RECT D_8006A734 = { 0x140, 0x28, 12, 40 };
const RECT D_8006A73C = { 0x140, 0xE7, 16, 1 };
const FaceMove D_8006A744[] = { { &D_8006A714, &D_8006A724 }, { &D_8006A71C, &D_8006A72C } };
const FaceMove D_8006A754[] = { { &D_8006A714, &D_8006A734 }, { &D_8006A71C, &D_8006A73C } };
const FaceEntry PATAMON_FACES[] = { { D_8006A744, 2 }, { D_8006A754, 2 } };
/* the knockback of the throw's hit (Fighter_takeHit) */
const VECTOR D_8006A774 = { 0, 0x100, 0, 0 };
/* the methods of other classes these virtual tables keep */
void WarGreymonSpecial2Effect_tick(Entity *this);

const EntityVtableData PATAMON_SPECIAL2_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, WarGreymonSpecial2Effect_tick),
        VTABLE_ENTRY(0, PatamonSpecial2Effect_draw),
        VTABLE_ENTRY(0, PatamonSpecial2Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData PATAMON_SPECIAL1_EFFECT_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, PatamonSpecial1Effect_tick),
        VTABLE_ENTRY(0, PatamonSpecial1Effect_draw),
        VTABLE_ENTRY(0, PatamonSpecial1Effect_destroy),
    },
    VTABLE_END,
};

const EntityVtableData PATAMON_SPECIAL1_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, PatamonSpecial1Hitbox_tick),
        VTABLE_ENTRY(0, PatamonSpecial1Hitbox_draw),
        VTABLE_ENTRY(0, PatamonSpecial1Hitbox_destroy),
    },
    VTABLE_END,
};

const FighterVtableData PATAMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Patamon_destroy),
        },
        VTABLE_ENTRY(0, Patamon_endMove),
        VTABLE_ENTRY(0, Fighter_hitOpponent),
        VTABLE_ENTRY(0, Fighter_handleInput),
        VTABLE_ENTRY(0, Patamon_intro),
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
        VTABLE_ENTRY(0, Patamon_throw),
        VTABLE_ENTRY(0, Patamon_special1),
        VTABLE_ENTRY(0, Patamon_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Patamon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
