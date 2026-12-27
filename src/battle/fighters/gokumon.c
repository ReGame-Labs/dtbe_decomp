/* Gokumon (CHARACTER_GOKUMON): the fighter createFighter builds for it, its moves, and the entities they spawn: the
 * attacks' trails, the special move 1's hitbox, the special move 3's hitbox and burst, and the effect of the throw
 * and the special move 2. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/game/game_state.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/matrix.h"
#include "engine/sound/sound_control.h"

void Gokumon_spawnTrail(Fighter *this, s32 arg1, s32 arg2, s32 rgb, s32 alt);
void Gokumon_spawnTrails(Fighter *this, s32 arg1, s32 arg2, s32 rgb);
s32 Gokumon_getAttackTrailColor(Fighter *this);

/* whether the character's fighter (by Fighter_getSide) has the other colors (altColor) */
s32 Gokumon_hasAltColor(Fighter *this);
GokumonSpecial1Hitbox *GokumonSpecial1Hitbox_init(GokumonSpecial1Hitbox *this, Fighter *fighter);
GokumonSpecial3Hitbox *GokumonSpecial3Hitbox_init(GokumonSpecial3Hitbox *this, Fighter *owner, Vec3 *pos);
extern const EntityVtableData GOKUMON_SPECIAL3_HITBOX_VTABLE;
extern const EntityVtableData GOKUMON_SPECIAL1_HITBOX_VTABLE;
extern const FighterVtableData GOKUMON_VTABLE;
extern const s32 GOKUMON_ATTACK_TRAIL_COLORS[];
extern const s32 GOKUMON_SPECIAL_TRAIL_COLORS[];
void Gokumon_spawnSpecial3Hitbox(Fighter *this);
void func_800C00EC(Fighter *this);
void Gokumon_spawnSpecial3Burst(Fighter *this);
struct Unk800C0298;
struct Unk800C0298 *func_800C0298(struct Unk800C0298 *this, Fighter *owner);
extern const VECTOR D_8006CD0C;

/* Builds Gokumon: a plain Fighter with its own vtable. */
Fighter *Gokumon_init(Fighter *this) {
    Fighter_init(this);
    this->entity.vtable = &GOKUMON_VTABLE.entries.entity;
    return this;
}

const TrailPoint D_8006CC7C[3] = {
    { 0xA, { 6, 0x185, 0x14F, 0 }, { 0xC0, 0x80, 0x40, 0x00 } },
    { 0xA, { 4, 0x78, 0x11B, 0 }, { 0x60, 0x40, 0x20, 0x00 } },
    { 0xA, { 4, 0xA, 0x4D, 0 }, { 0x00, 0x00, 0x20, 0x00 } },
};
const TrailPoint D_8006CCC4[3] = {
    { 0xA, { 6, 0x185, 0x14F, 0 }, { 0xC0, 0x80, 0x40, 0x00 } },
    { 0xA, { 2, 0xAD, 0xC9, 0 }, { 0x60, 0x40, 0x20, 0x00 } },
    { 0xA, { 2, 0x84, 0x69, 0 }, { 0x00, 0x00, 0x20, 0x00 } },
};

/* Trail_init's tables for Gokumon_spawnTrail: three entries each, D_8006CCC4 when alt, else D_8006CC7C. */
extern const TrailPoint D_8006CC7C[3];
extern const TrailPoint D_8006CCC4[3];

void Trail_setColors(Trail *this, CVECTOR *colors, s32 count);

/* Spawns a trail: three entries of its table (D_8006CCC4 when alt, else D_8006CC7C), arg1 and arg2, colored rgb (an
 * 0xBBGGRR word, read as its three bytes) and half rgb. */
void Gokumon_spawnTrail(Fighter *this, s32 arg1, s32 arg2, s32 rgb, s32 alt) {
    const TrailPoint *entries = alt ? D_8006CCC4 : D_8006CC7C;
    CVECTOR *bytes = (CVECTOR *)&rgb;
    CVECTOR colors[2] = { { bytes->r, bytes->g, bytes->b }, { bytes->r >> 1, bytes->g >> 1, bytes->b >> 1 } };
    Entity *entity = NEW_ENTITY(0x690, Trail_init, this, entries, 3, arg1, arg2);

    if (entity != NULL) {
        Trail_setColors((Trail *)entity, colors, 2);
        Fighter_addEntity(this, entity);
    }
}

/* Trail_init's table for Gokumon_spawnTrails: three groups of three entries. */
TrailPoint D_800D35CC[9] = {
    { 5, { 6, 0xA3, 0xF, 0 }, { 0xC0, 0x80, 0x40, 0 } },
    { 5, { 0, 0x59, 0x24, 0 }, { 0x60, 0x40, 0x20, 0 } },
    { 5, { 2, 0x2C, 0x18, 0 }, { 0x00, 0x00, 0x20, 0 } },
    { 5, { 0x17, 0xDF, 9, 0 }, { 0xC0, 0x80, 0x40, 0 } },
    { 5, { -0x25, 0x88, 2, 0 }, { 0x60, 0x40, 0x20, 0 } },
    { 5, { -0x2B, 0x50, -1, 0 }, { 0x00, 0x00, 0x20, 0 } },
    { 5, { 0x22, 0xCD, -0x29, 0 }, { 0xC0, 0x80, 0x40, 0 } },
    { 5, { -0x1E, 0x86, -0x25, 0 }, { 0x60, 0x40, 0x20, 0 } },
    { 5, { -0x2B, 0x50, -0x1E, 0 }, { 0x00, 0x00, 0x20, 0 } },
};

/* Spawns three trails as Gokumon_spawnTrail (alt 0), one for each group of three entries of D_800D35CC. */
void Gokumon_spawnTrails(Fighter *this, s32 arg1, s32 arg2, s32 rgb) {
    TrailPoint *entries = D_800D35CC;
    CVECTOR *bytes = (CVECTOR *)&rgb;
    CVECTOR colors[2] = { { bytes->r, bytes->g, bytes->b }, { bytes->r >> 1, bytes->g >> 1, bytes->b >> 1 } };
    TrailPoint *end = entries + 9;

    do {
        Entity *entity = NEW_ENTITY(0x690, Trail_init, this, entries, 3, arg1, arg2);

        if (entity != NULL) {
            Trail_setColors((Trail *)entity, colors, 2);
            Fighter_addEntity(this, entity);
        }
        entries += 3;
    } while (entries != end);
}

/* Whether the fighter wears the other colors (both sides look alike). */
s32 Gokumon_hasAltColor(Fighter *this) {
    return GAME_STATE.fighters[Fighter_getSide(this)].altColor;
}

/* The attacks' trail color: GOKUMON_ATTACK_TRAIL_COLORS's second word in the other colors, else its first. */
s32 Gokumon_getAttackTrailColor(Fighter *this) {
    return GOKUMON_ATTACK_TRAIL_COLORS[Gokumon_hasAltColor(this) != 0];
}

/* The special moves' trail color: GOKUMON_SPECIAL_TRAIL_COLORS's second word in the other colors, else its first. */
s32 Gokumon_getSpecialTrailColor(Fighter *this) {
    return GOKUMON_SPECIAL_TRAIL_COLORS[Gokumon_hasAltColor(this) != 0];
}

/* Attack 1: Fighter's, with the trails (2, 4, attack color) at frame 0. */
void Gokumon_attack1(Fighter *this, s32 frame) {
    Fighter_attack1(this, frame);
    if (frame == 0) {
        Gokumon_spawnTrails(this, 2, 4, Gokumon_getAttackTrailColor(this));
    }
}

/* Attack 2: Fighter's, with a trail (2, 9, attack color) at frame 0. */
void Gokumon_attack2(Fighter *this, s32 frame) {
    Fighter_attack2(this, frame);
    if (frame == 0) {
        Gokumon_spawnTrail(this, 2, 9, Gokumon_getAttackTrailColor(this), 0);
    }
}

/* Attack 3: Fighter's, with a trail (4, 0x12, attack color) at frame 2; frame 8 the hit takes the attack 3 damage of
 * its params with bit 31 set. */
void Gokumon_attack3(Fighter *this, s32 frame) {
    Fighter_attack3(this, frame);
    if (frame == 2) {
        Gokumon_spawnTrail(this, 4, 0x12, Gokumon_getAttackTrailColor(this), 0);
    }
    if (frame == 8) {
        this->hitDamage = Fighter_getParams(this)->attacks[2].hitDamage | 0x80000000;
    }
}

/* Up attack: Fighter's, with the trails (2, 10, attack color) at frame 0. */
void Gokumon_upAttack(Fighter *this, s32 frame) {
    Fighter_upAttack(this, frame);
    if (frame == 0) {
        Gokumon_spawnTrails(this, 2, 10, Gokumon_getAttackTrailColor(this));
    }
}

/* Dash attack: Fighter's, with a trail (2, 17, attack color) at frame 0. */
void Gokumon_dashAttack(Fighter *this, s32 frame) {
    Fighter_dashAttack(this, frame);
    if (frame == 0) {
        Gokumon_spawnTrail(this, 2, 17, Gokumon_getAttackTrailColor(this), 0);
    }
}

/* Up attack in the air: Fighter's, with a trail (2, 12, attack color, alt table) at frame 2. */
void Gokumon_airUpAttack(Fighter *this, s32 frame) {
    Fighter_airUpAttack(this, frame);
    if (frame == 2) {
        Gokumon_spawnTrail(this, 2, 12, Gokumon_getAttackTrailColor(this), 1);
    }
}

/* Side attack in the air: Fighter's, with a trail (2, 16, attack color) at frame 2. */
void Gokumon_airSideAttack(Fighter *this, s32 frame) {
    Fighter_airSideAttack(this, frame);
    if (frame == 2) {
        Gokumon_spawnTrail(this, 2, 16, Gokumon_getAttackTrailColor(this), 0);
    }
}

/* Attack in the air: Fighter's, with a trail (2, 8, attack color) at frame 2. */
void Gokumon_airAttack(Fighter *this, s32 frame) {
    Fighter_airAttack(this, frame);
    if (frame == 2) {
        Gokumon_spawnTrail(this, 2, 8, Gokumon_getAttackTrailColor(this), 0);
    }
}

const VECTOR D_8006CD0C = { 0, -0x40, 0, 0 };

/* Throw: Fighter's; until frame 16 the fighter stops (Fighter_accelerateTo(0)) and the opponent takes its velocity and
 * force; frame 0 holds the opponent; frame 16 spawns an effect (func_800C0298); frame 24 throws it (Fighter_takeHit);
 * from frame 16 to 23 sprays particles and dust; frames 6 to 24 the attack parts. */
void Gokumon_throw(Fighter *this, s32 frame) {
    Vec3 push;
    Fighter *opponent;
    Entity *child;

    Fighter_throw(this, frame);
    opponent = Fighter_getOpponent(this);
    if (frame < 16) {
        s32 x, y, z;

        Fighter_accelerateTo(this, 0);
        x = this->velocity.vx;
        y = this->velocity.vy;
        z = this->velocity.vz;
        opponent->velocity.vx = x;
        opponent->velocity.vy = y;
        opponent->velocity.vz = z;
        x = this->force.vx;
        y = this->force.vy;
        z = this->force.vz;
        opponent->force.vx = x;
        opponent->force.vy = y;
        opponent->force.vz = z;
    }
    switch (frame) {
    case 0:
        Fighter_hold(opponent, 16);
        this->hitDamage = 0x8C1000;
        break;
    case 16:
        Fighter_playSound(this, 0x113);
        child = allocEntityMemory(0xB4);
        if (child != NULL) {
            func_800C0298((void *)entityOperatorNewAt(0xB4, child), this);
        }
        Fighter_addEntity(this, child);
        break;
    case 24:
        push.vx = -(Fighter_getFacing(this) * 7280);
        push.vy = -0x2AA8;
        push.vz = 0;
        opponent->velocity.vx = 0;
        opponent->velocity.vy = 0;
        opponent->velocity.vz = 0;
        opponent->velocityPad = 0;
        Fighter_takeHit(opponent, 0xC08C2000, &push, 0);
        break;
    }
    if ((u32)(frame - 16) < 8) {
        Vec3 pos;
        VECTOR offset = D_8006CD0C;
        Entity *spray;

        Fighter_getOpponentTopPosition(this, &pos);
        spray = allocEntityMemory(0x48);
        if (spray != NULL) {
            ParticleSpray_init(entityOperatorNewAt(0x48, spray),
                               9,
                               &pos,
                               (Vec3 *)&offset,
                               0x40,
                               4,
                               Gokumon_getAttackTrailColor(this));
        }
        Fighter_addEntity(this, spray);
        Fighter_accelerateTo(this, Fighter_getFacing(this) * 21840);
        this->hitDamage = 0x8C0800;
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        this->hitKnockback.vx = this->force.vx * 2;
        Fighter_spawnDust(this, -1, 0x60, 2);
        if (frame & 1) {
            this->hitKind = 1;
        }
    }
    if ((u32)(frame - 6) < 19) {
        this->attackParts = 0x400;
    } else {
        this->attackParts = 0;
    }
}

void Gokumon_spawnSpecial1Hitbox(Fighter *this);

/* Special move 1: Fighter's, braking to a stop; frame 0 a hit of flag 0x800000 without knockback, 4 invulnerable frames
 * and voice 0x118; frame 4 the hitbox and Fighter_setSpecial1Cooldown(0x3C); frame 14 the trails (8, 0x10, special
 * color); the model parts 0x20 hit. */
void Gokumon_special1(Fighter *this, s32 frame) {
    Fighter_special1(this, frame);
    Fighter_accelerateTo(this, 0);
    if (frame == 0) {
        this->hitDamage = 0x800000;
        this->hitKnockback.vx = 0;
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        this->hitKnockbackPad = 0;
        this->hitKind = 1;
        this->invulnerableFrames = 4;
        Fighter_playVoice(this, 0x118);
    }
    if (frame == 4) {
        Gokumon_spawnSpecial1Hitbox(this);
        Fighter_setSpecial1Cooldown(this, 0x3C);
    }
    if (frame == 14) {
        Gokumon_spawnTrails(this, 8, 0x10, Gokumon_getSpecialTrailColor(this));
    }
    this->attackParts = 0x20;
}

/* Special move 1 in the air: Fighter's; frame 0 as on the ground; frame 4 the hitbox; from frame 4 the velocity and the
 * horizontal force stopped and a push up of 0x71C; frame 14 the trails (8, 0x13, special color); the model parts 0x20
 * hit. */
void Gokumon_airSpecial1(Fighter *this, s32 frame) {
    Fighter_airSpecial1(this, frame);
    if (frame == 0) {
        this->hitDamage = 0x800000;
        this->hitKnockback.vx = 0;
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        this->hitKnockbackPad = 0;
        this->hitKind = 1;
        this->invulnerableFrames = 4;
        Fighter_playVoice(this, 0x118);
    }
    if (frame == 4) {
        Gokumon_spawnSpecial1Hitbox(this);
    }
    if (frame >= 4) {
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        this->force.vx = 0;
        this->force.vy -= 0x71C;
    }
    if (frame == 14) {
        Gokumon_spawnTrails(this, 8, 0x13, Gokumon_getSpecialTrailColor(this));
    }
    this->attackParts = 0x20;
}

/* Spawns the special move 1's hitbox. */
void Gokumon_spawnSpecial1Hitbox(Fighter *this) {
    Entity *child = allocEntityMemory(0xB0);

    if (child != NULL) {
        GokumonSpecial1Hitbox_init(entityOperatorNewAt(0xB0, child), this);
    }
    Fighter_addEntity(this, child);
}

/* Special move 2: Fighter's; frames 0, 14, and 28 lunge forward and set hit properties (with voice/trail at 0);
 * frame 46 spawns func_800C0298; frames 40..59 accelerate forward with dust and periodic hit updates; parts 0x400
 * are active until frame 57. */
void Gokumon_special2(Fighter *this, s32 frame) {
    Fighter *opponent;
    Entity *child;

    Fighter_special2(this, frame);
    Fighter_lockSteering(this);
    opponent = Fighter_getOpponent(this);
    switch (frame) {
    case 0:
        Fighter_playVoice(this, 0x117);
        Fighter_playSound(this, 7);
        Gokumon_spawnTrail(this, 8, 60, Gokumon_getSpecialTrailColor(this), 0);
        {
            s64 impulse = ((s64)this->mass * 0x1C70) >> 16;
            this->force.vx += (s32)impulse * Fighter_getFacing(this);
        }
        this->hitDamage = 0x4AC1000;
        this->hitKind = 1;
        this->invulnerableFrames = 14;
        break;
    case 14:
        Fighter_playSound(this, 7);
        {
            s64 impulse = ((s64)this->mass * 0x238C) >> 16;
            this->force.vx += (s32)impulse * Fighter_getFacing(this);
        }
        this->hitDamage = 0x4AC0C00;
        this->hitKnockback.vx = Fighter_getFacing(this) * 5460;
        this->hitKnockback.vy = -0x5550;
        this->hitKnockback.vz = 0;
        this->hitKind = 1;
        break;
    case 28:
        Fighter_playSound(this, 7);
        {
            s64 impulse = ((s64)this->mass * 0x2AA8) >> 16;
            s32 facing;
            s32 vy;

            this->force.vx += (s32)impulse * Fighter_getFacing(this);
            this->hitDamage = 0x4AC0800;
            facing = Fighter_getFacing(this);
            vy = -(s32)(((s64)opponent->mass * 0x38E0) >> 16);
            this->hitKnockback.vx = facing * 1820;
            this->hitKnockback.vz = 0;
            this->hitKind = 1;
            this->hitKnockback.vy = vy;
        }
        break;
    case 46:
        Fighter_playSound(this, 0x113);
        child = allocEntityMemory(0xB4);
        if (child != NULL) {
            func_800C0298((void *)entityOperatorNewAt(0xB4, child), this);
        }
        Fighter_addEntity(this, child);
        break;
    }
    if ((u32)(frame - 40) < 20) {
        Fighter_accelerateTo(this, Fighter_getFacing(this) * 21840);
        if ((frame ^ 1) & 1) {
            this->hitDamage = 0xCAC0800;
            this->hitKnockback.vx = this->force.vx;
            this->hitKnockback.vy = 0;
            this->hitKnockback.vz = 0;
        }
        if ((frame & 3) == 0) {
            this->hitKind = 1;
        }
        Fighter_spawnDust(this, -1, 0x60, 2);
    }
    if (frame < 57) {
        this->attackParts = 0x400;
    } else {
        this->attackParts = 0;
    }
}

/* Special move 3: Fighter's; frame 0 voice 0x116, 10 invulnerable frames and a gauge unit spent; frame 4 the hitbox,
 * from frame 5 func_800C00EC; every frame the burst, and (JP only) the clip stopped when the round is over. */
void Gokumon_special3(Fighter *this, s32 frame) {
    Fighter_special3(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0x116);
        this->invulnerableFrames = 10;
        Fighter_addGauge(this, -0x10000);
    }
    if (frame == 4) {
        Gokumon_spawnSpecial3Hitbox(this);
    }
    if (frame >= 5) {
        func_800C00EC(this);
    }
    Gokumon_spawnSpecial3Burst(this);
#if VERSION_JP
    if (Fight_isRoundOver(Fighter_getScene(this))) {
        Fighter_stopActionClip(this);
    }
#endif
}

/* Special move 3 in the air: as on the ground, with a push up of 0x71C every frame. */
void Gokumon_airSpecial3(Fighter *this, s32 frame) {
    Fighter_airSpecial3(this, frame);
    if (frame == 0) {
        Fighter_playVoice(this, 0x116);
        this->invulnerableFrames = 10;
        Fighter_addGauge(this, -0x10000);
    }
    if (frame == 4) {
        Gokumon_spawnSpecial3Hitbox(this);
    }
    if (frame >= 5) {
        func_800C00EC(this);
    }
    this->force.vy -= 0x71C;
    Gokumon_spawnSpecial3Burst(this);
#if VERSION_JP
    if (Fight_isRoundOver(Fighter_getScene(this))) {
        Fighter_stopActionClip(this);
    }
#endif
}

/* Spawns the special move 3's hitbox at the fighter. */
void Gokumon_spawnSpecial3Hitbox(Fighter *this) {
    Vec3 position;
    Entity *child;

    Fighter_getPosition(this, &position);
    child = allocEntityMemory(0x2AC);
    if (child != NULL) {
        GokumonSpecial3Hitbox_init(entityOperatorNewAt(0x2AC, child), this, &position);
    }
    Fighter_addEntity(this, child);
}

/* The special move 3's reach, unless the opponent is getting up, dizzy or held (US: or the round is over): an
 * opponent more than 0x200 away across and not 0x300 above is pushed 0xE38 farther along x; else, when it guards and
 * is within both fighters' Fighter_getRadius plus 0x200, the fighter gets 2 invulnerable frames. The match depends on
 * one if per state (an || chain folds 0xF and 0x10 into a range test) and on the push picked into a local. */
void func_800C00EC(Fighter *this) {
    Fighter *opponent;
    s32 state;
    VECTOR delta;
    Vec3 point;
    s32 x, y, z;
    s32 push;
#if VERSION_US
    Fight *fight = Fighter_getScene(this);
#endif

    opponent = Fighter_getOpponent(this);
    state = Fighter_getBodyStateId(opponent);
    if (state == FIGHTER_STATE_GET_UP) {
        return;
    }
    if (state == FIGHTER_STATE_DIZZY) {
        return;
    }
    if (state == FIGHTER_STATE_HELD) {
        return;
    }
#if VERSION_US
    if (Fight_isRoundOver(fight)) {
        return;
    }
#endif
    Fighter_getTopPosition(this, (Vec3 *)&delta);
    Fighter_getOpponentTopPosition(this, &point);
    /* The match depends on the vecSubInPlace shape: read delta whole, subtract, then store. */
    x = delta.vx;
    y = delta.vy;
    z = delta.vz;
    x -= point.vx;
    y -= point.vy;
    z -= point.vz;
    delta.vx = x;
    delta.vy = y;
    delta.vz = z;
    if (abs(x) > 0x200 && y >= -0x2FF) {
        push = x < 0 ? -0xE38 : 0xE38;
        opponent->force.vx += push;
        return;
    }
    if (Fighter_isGuarding(opponent)) {
        delta.vz = 0;
        if (Fighter_getRadius(this) + Fighter_getRadius(opponent) + 0x200 >= vecGetLength(&delta)) {
            this->invulnerableFrames = 2;
        }
    }
}

/* Spawns the special move 3's burst (ParticleBurst_init) at the fighter. */
void Gokumon_spawnSpecial3Burst(Fighter *this) {
    Vec3 position;
    Entity *child;

    Fighter_getPosition(this, &position);
    child = allocEntityMemory(0x3C);
    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 3, &position, 0x50, 0x60, 1, 0x808080);
    }
    Fighter_addEntity(this, child);
}

/* A point of Unk800C0298's trail. */
typedef struct Unk800C0298Point {
    /* 0x0 */ Vec3 position;
    /* 0xC */ s32 unkC;
} Unk800C0298Point;

/* The entity func_800C0298 constructs for a character (virtual table D_8006CE24): the character's last eight
 * positions, kept in a ring while it records and dropped one by one after. */
typedef struct Unk800C0298 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *owner;
    /* 0x1C */ Unk800C0298Point trail[8];
    /* 0x9C */ s32 fading; /* 0 while it records */
    /* 0xA0 */ s32 newest; /* the trail's newest point */
    /* 0xA4 */ s32 count;  /* the points in use, up to 8 */
    /* 0xA8 */ s32 unkA8;  /* whether the character faced left (Fighter_getFacing) */
    /* 0xAC */ s32 frames; /* frames recorded */
    /* 0xB0 */ s32 vramY;  /* Fighter_getVramY of the character */
} Unk800C0298; /* size 0xB4 */

extern const EntityVtableData D_8006CE24;

/* Constructs an Unk800C0298 for owner: the whole trail at the owner's position. The match depends on the pointer
 * walk over the trail (an indexed this->trail[i] folds 0x1C into the stores). */
Unk800C0298 *func_800C0298(Unk800C0298 *this, Fighter *owner) {
    Vec3 position;
    Unk800C0298Point *point;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006CE24.entries;
    this->owner = owner;
    this->fading = 0;
    this->newest = 0;
    this->count = 0;
    this->unkA8 = Fighter_getFacing(owner) < 1;
    this->frames = 0;
    this->vramY = Fighter_getVramY(owner);
    Fighter_getPosition(owner, &position);
    point = this->trail;
    for (i = 0; i < 8; i++) {
        point->position = position;
        point++;
    }
    return this;
}

/* The first method of Unk800C0298 (virtual table D_8006CE24): for 9 frames writes the owner's position to the next
 * point of the ring, growing the count to 8; then drops a point a frame and deletes itself at none. */
void func_800C0344(Unk800C0298 *this) {
    if (this->fading == 0) {
        if (++this->newest >= 8) {
            this->newest = 0;
        }
        if (++this->count >= 8) {
            this->count = 8;
        }
        Fighter_getPosition(this->owner, &this->trail[this->newest].position);
        if (++this->frames >= 9) {
            this->fading++;
        }
    } else if (--this->count <= 0) {
        entityDelete(&this->entity);
    }
}

const SVECTOR D_8006CD1C[2][4] = {
    {
        { -0x140, -0x200, 0, 0 },
        { 0x1C0, -0x200, 0, 0 },
        { -0x140, 0, 0, 0 },
        { 0x1C0, 0, 0, 0 },
    },
    {
        { -0x220, -0x200, 0, 0 },
        { 0x160, -0x200, 0, 0 },
        { -0x220, 0, 0, 0 },
        { 0x160, 0, 0, 0 },
    },
};

const u8 D_8006CD5C[4] = { 0, 0x60, 0xD0, 0 };

/* Draws Unk800C0298 (method at 0x14 of virtual table D_8006CE24): walks count points backwards from newest, fading
 * brightness from 16 * count by i / count, and draws two buildPolyFT4 passes (translucency 1 and 2) at each point's
 * position using corners D_8006CD1C[unkA8] and u range D_8006CD5C[unkA8 .. unkA8 + 1]. */
void func_800C0434(Unk800C0298 *this, Camera *camera) {
    PolyFT4Shape shape;
    MatrixWords m;
    u16 clut0;
    u16 clut1;
    u16 tpage0;
    u16 tpage1;
    s32 count;
    s32 total;
    s32 maxColor;
    s32 newest;
    s32 idx;
    s32 vramY;
    PolyFT4Shape *sp;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 i;

    count = this->count;
    if (count <= 0) {
        return;
    }
    shape.flags = 0;
    {
        const SVECTOR (*tbl)[4] = D_8006CD1C;

        packet = PRIM_BUFFER_FREE;
        newest = this->newest;
        i = 0;
        UV_BYTES(shape.uv1)[1] = 0x80;
        UV_BYTES(shape.uv0)[1] = 0x80;
        UV_BYTES(shape.uv3)[1] = 0xBF;
        UV_BYTES(shape.uv2)[1] = 0xBF;
        idx = this->unkA8;
        {
            const SVECTOR *corners = tbl[idx];

            shape.corners[0] = &corners[0];
            shape.corners[1] = &corners[1];
            shape.corners[2] = &corners[2];
            shape.corners[3] = &corners[3];
        }
    }
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = D_8006CD5C[idx];
    {
        u8 u1 = D_8006CD5C[idx + 1] - 1;

        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u1;
    }
    vramY = this->vramY;
    {
        s32 off = idx - 0xFE;

        clut0 = getClut(0x180, vramY - off);
    }
    clut1 = getClut(0x180, vramY + 0xFF);
    tpage0 = getTPage(0, 1, 0x180, vramY);
    tpage1 = getTPage(0, 2, 0x180, vramY);
    maxColor = count << 4;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    total = count;
    for (; i < count; i++) {
        Unk800C0298Point *point = &this->trail[newest];
        s32 x = point->position.vx;
        s32 y = point->position.vy;
        s32 z = point->position.vz;
        s32 c;

        sp = &shape;
        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
        setModelMatrix(&m.m);
        c = (maxColor * (count - i)) / total;
        shape.color = c | (c << 8) | (c << 16);
        shape.clut = clut0;
        shape.tpage = tpage0;
        shape.flags = (shape.flags & ~3) | 9;
        packet = buildPolyFT4(sp, packet, ot, zShift + 1);
        shape.clut = clut1;
        shape.tpage = tpage1;
        shape.flags = (shape.flags & ~3) | 10;
        packet = buildPolyFT4(sp, packet, ot, zShift);
        if (--newest < 0) {
            newest += 8;
        }
    }
    PRIM_BUFFER_FREE = packet;
}

const VECTOR D_8006CD60 = { 0x17, 0xDF, 9, 0 };

/* the offset from the owner's node 5 where the special move 1 hitbox sits */
extern const VECTOR D_8006CD60;

/* Builds the special move 1's hitbox for fighter: a sphere at its node 5 (damage word 0x45A81500, kind 1, no
 * knockback yet) that grows from 0x40, and plays sound 0x111. */
GokumonSpecial1Hitbox *GokumonSpecial1Hitbox_init(GokumonSpecial1Hitbox *this, Fighter *fighter) {
    Fight *list;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &GOKUMON_SPECIAL1_HITBOX_VTABLE.entries;
    Hit_init(&this->parts.base, fighter, 0x45A81500, (Vec3 *)&ZERO_VECTOR, 1);
    CollisionSphere_init(&this->parts.part, (Vec3 *)&this->position, 0, &this->parts.base);
    Fighter_getNodePosition(fighter, &this->position, 5, &D_8006CD60);
    this->owner = fighter;
    this->facing = Fighter_getFacing(fighter);
    this->size = 0x40;
    this->animFrame = 0;
    this->brightness = 0xFF;
    this->frames = 0;
    this->vramY = Fighter_getVramY(fighter);
    list = Fighter_getScene(fighter);
    {
        s32 x = this->position.vx;
        s32 y = this->position.vy;
        s32 z = this->position.vz;

        /* The match depends on this store sitting between the position's reads and its stores */
        this->parts.part.entity = &this->parts.entity;
        this->parts.part.position.vx = x;
        this->parts.part.position.vy = y;
        this->parts.part.position.vz = z;
    }
    if (Fighter_getSide(fighter) == 0) {
        Fight_addSide0Shape(list, &this->parts.part.link);
    } else {
        Fight_addSide1Shape(list, &this->parts.part.link);
    }
    this->parts.part.flags.bits.disabled = 1;
    this->soundHandle = soundControlPlaySound(&SOUND_CONTROL, 0x111, 0);
    return this;
}

/* The special move 1 hitbox's destructor: stops its sound, takes the part out of its list, then destroys the entity. */
void GokumonSpecial1Hitbox_destroy(GokumonSpecial1Hitbox *this, s32 flags) {
    ListNode *node;

    this->parts.entity.vtable = &GOKUMON_SPECIAL1_HITBOX_VTABLE.entries;
    stopSound(this->soundHandle);
    this->parts.part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->parts.part.node), in the access order the game's compiler used */
    node = &this->parts.part.link;
    this->parts.part.link.next->prev = this->parts.part.link.prev;
    node->prev->next = this->parts.part.link.next;
    this->parts.part.link.next = node;
    this->parts.part.link.prev = node;
    this->parts.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->parts.entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void GokumonSpecial1Hitbox_tick(GokumonSpecial1Hitbox *this) {
    VECTOR vec;
    s32 speed;
    ListNode *node;

    if (this->frames < 8) {
        Fighter_getNodePosition(this->owner, &this->position, 5, &D_8006CD60);
    } else {
        this->size += (0x400 - this->size) >> 3;
    }
    speed = this->size << 3;
    vec.vx = speed * Fighter_getFacing(this->owner);
    vec.vy = (-speed) << 1;
    vec.vz = 0;
    Hit_setKnockback(&this->parts.base, &vec);
    {
        s32 x = this->position.vx;
        s32 y = this->position.vy;
        s32 r = this->size >> 1;

        vec.vx = x;
        vec.vy = y - r;
        vec.vz = 0;
        this->parts.part.position.vx = x;
        this->parts.part.position.vy = vec.vy;
        this->parts.part.position.vz = 0;
        this->parts.part.radius = r;
    }
    node = &this->parts.part.link;
    if (this->frames >= 8) {
        this->parts.part.flags.bits.disabled = (this->frames & 3) != 0;
    }
    this->animFrame = this->frames & 3;
    if (this->frames == 40) {
        this->parts.part.link.next->prev = this->parts.part.link.prev;
        node->prev->next = this->parts.part.link.next;
        this->parts.part.link.next = node;
        this->parts.part.link.prev = node;
    }
    this->frames++;
    if (this->frames >= 31) {
        this->brightness -= 12;
        if (this->brightness <= 0) {
            if (this != NULL) {
                this->parts.entity.vtable->destroy.func(
                    (u8 *)&this->parts.entity + this->parts.entity.vtable->destroy.delta, DESTROY_DELETE);
            }
        }
    }
}

/* Draws Gokumon's special move 1 hitbox: builds an elongated rotated quad from size/facing/animFrame and
 * renders 3 stepped Z-rotations with two translucent buildPolyFT4 passes per step. */
void GokumonSpecial1Hitbox_draw(GokumonSpecial1Hitbox *this, Camera *camera) {
    SVECTOR corners[4];
    PolyFT4Shape shape;
    MatrixWords m;
    MATRIX *mp;
    void *packet;
    u_long *ot;
    s32 zShift;
    s32 facing;
    s32 size;
    s32 c;
    s32 vramY;
    s32 tpage0;
    s32 tpage1;
    s32 step;
    PolyFT4Shape *sp;
    s32 i;
    s32 width;
    u8 u;

    mp = &m.m;
    packet = PRIM_BUFFER_FREE;
    corners[0].vz = 0;
    corners[1].vz = 0;
    corners[2].vy = 0;
    corners[2].vz = 0;
    corners[3].vy = 0;
    corners[3].vz = 0;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x3F;
    facing = this->facing;
    size = this->size;
    width = size * facing;
    {
        s16 neg = -size;
        corners[1].vy = corners[0].vy = neg;
    }
    u = ((u8)this->animFrame << 5) + 0x40;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x1F;
    corners[2].vx = -(width >> 2);
    corners[3].vx = width >> 2;
    c = this->brightness;
    corners[0].vx = -(width / 3);
    corners[1].vx = width / 3;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    vramY = this->vramY;
    shape.color = c | (c << 8) | (c << 16);
    shape.clut = ((vramY + 0xFC) << 6) | 0x1C;
    {
        VECTOR *pos = &this->position;
        s32 x = pos->vx;
        s32 y = pos->vy;
        s32 z = pos->vz;

        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = z;
    }
    matrixRotateZ(mp, -(facing << 6));
    step = facing * 3;
    {
        s32 low = (vramY & 0x100) >> 4;
        s32 base0 = low | 0x27;
        s32 base1 = low | 0x47;
        tpage0 = base0 | ((vramY & 0x200) << 2);
        tpage1 = base1 | ((vramY & 0x200) << 2);
    }
    sp = &shape;
    for (i = 0; i < 3; i++) {
        setModelMatrix(&m.m);
        matrixRotateZ(&m.m, step << 6);
        shape.tpage = tpage0;
        shape.flags = (shape.flags & ~3) | 9;
        packet = buildPolyFT4(sp, packet, ot, zShift + 1);
        shape.tpage = tpage1;
        shape.flags = (shape.flags & ~3) | 10;
        packet = buildPolyFT4(sp, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

static inline void copySVectorWords(SVECTOR *dst, SVECTOR *src) {
    s32 w0 = ((s32 *)src)[0];
    s32 w1 = ((s32 *)src)[1];
    ((s32 *)dst)[0] = w0;
    ((s32 *)dst)[1] = w1;
}

/* Constructs Gokumon's special move 3 hitbox: initializes its entity/hit/sphere, builds the 8 stacked 8-vertex
 * cyclone rings with random horizontal jitter, and starts sound 0x112. */
GokumonSpecial3Hitbox *GokumonSpecial3Hitbox_init(GokumonSpecial3Hitbox *this, Fighter *owner, Vec3 *pos) {
    MATRIX m;
    VECTOR inVec;
    VECTOR outVec;
    s32 radius;
    s32 height;
    s32 offX;
    s32 offZ;
    s32 i, j;
    s32 x, y, z;
    MersenneTwister *rng = &RANDOM;

    entityInit(&this->parts.entity, ENTITY_KIND_FIGHTER_OBJECT);
    this->parts.entity.vtable = &GOKUMON_SPECIAL3_HITBOX_VTABLE.entries;
    Hit_init(&this->parts.base, owner, 0, (Vec3 *)&ZERO_VECTOR, 0);
    CollisionSphere_init(&this->parts.part, pos, 0x100, &this->parts.base);
    this->parts.part.entity = &this->parts.entity;
    this->owner = owner;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->unk294 = 0;
    this->unk298 = 0;
    this->state = 0;
    this->pulses = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->vramY = Fighter_getVramY(owner);
    radius = 0x100;
    offX = 0;
    offZ = 0;
    height = 0;

    for (i = 0; i < 8; i++) {
        matrixInitRotationY(&m, i << 10);
        memset(&inVec, 0, sizeof(inVec));
        inVec.vx = radius;
        inVec.vy = height;
        for (j = 0; j < 7; j++) {
            s16 vx, vy, vz;
            SVECTOR *v = &this->rings[i][j];

            matrixRotateY(&m, 0x249);
            matrixTransformVec(&m, &outVec, &inVec);
            vx = outVec.vx + offX;
            vy = outVec.vy;
            vz = outVec.vz + offZ;
            v->vx = vx;
            v->vy = vy;
            v->vz = vz;
        }
        radius += 0x80;
        height -= 0x180;
        copySVectorWords(&this->rings[i][7], &this->rings[i][0]);
        offX = (s32)mersenneTwisterGenerate(rng) % 128;
        offZ = (s32)mersenneTwisterGenerate(rng) % 128;
    }

    this->soundHandle = soundControlPlaySound(&SOUND_CONTROL, 0x112, 0);
    return this;
}

/* The special move 3 hitbox's destructor: the same as the special move 1 hitbox's. */
void GokumonSpecial3Hitbox_destroy(GokumonSpecial3Hitbox *this, s32 flags) {
    ListNode *node;

    this->parts.entity.vtable = &GOKUMON_SPECIAL3_HITBOX_VTABLE.entries;
    stopSound(this->soundHandle);
    this->parts.part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->parts.part.node), in the access order the game's compiler used */
    node = &this->parts.part.link;
    this->parts.part.link.next->prev = this->parts.part.link.prev;
    node->prev->next = this->parts.part.link.next;
    this->parts.part.link.next = node;
    this->parts.part.link.prev = node;
    this->parts.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->parts.entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void GokumonSpecial3Hitbox_spawnParticles();
void GokumonSpecial3Hitbox_setPulse();

/* Updates Gokumon's special move 3 hitbox: detaches its collision shape once the owner's attack ends or hits body state
 * 0x13, grows unk298 to > 0x80 before attaching the shape and advancing state, ticks
 * GokumonSpecial3Hitbox_spawnParticles in state 1, shrinks unk298 in state 2 until destroyed, and calls
 * GokumonSpecial3Hitbox_setPulse while advancing unk294 and pulses. */
void GokumonSpecial3Hitbox_tick(GokumonSpecial3Hitbox *this, void *arg) {
    s32 idle = 0;

    if (Fighter_isAttackIdle(this->owner) || Fighter_getBodyStateId(this->owner) == 0x13) {
        idle = 1;
    }
    if (idle) {
        ListNode *node = &this->parts.part.link;
        this->parts.part.link.next->prev = this->parts.part.link.prev;
        node->prev->next = this->parts.part.link.next;
        this->parts.part.link.next = node;
        this->parts.part.link.prev = node;
        this->state = 2;
    }
    if (this->state < 2) {
        Fighter_getPosition(this->owner, &this->position);
    }
    switch (this->state) {
        case 0:
            this->unk298 += 8;
            if (this->unk298 > 0x80) {
                Fight *scene = Fighter_getScene(this->owner);
                if (Fighter_getSide(this->owner) == 0) {
                    Fight_addSide0Shape(scene, &this->parts.part.link);
                } else {
                    Fight_addSide1Shape(scene, &this->parts.part.link);
                }
                this->state++;
            }
            break;
        case 1:
            GokumonSpecial3Hitbox_spawnParticles(this, arg);
            break;
        case 2:
            this->unk298 -= 8;
            if (this->unk298 <= 0) {
                if (this != NULL) {
                    this->parts.entity.vtable->destroy.func(
                        (u8 *)&this->parts.entity + this->parts.entity.vtable->destroy.delta, DESTROY_DELETE);
                }
                return;
            }
            break;
    }
    GokumonSpecial3Hitbox_setPulse(this, arg);
    this->unk294 += 0x100;
    this->pulses++;
}


typedef struct GokumonSpecial3Pulse {
    /* 0x0 */ s32 radius;
    /* 0x4 */ s32 yOffset;
    /* 0x8 */ u32 hitFlags;
} GokumonSpecial3Pulse;

/* the special move 3's three pulses, growing and rising, each half the damage of the one before */
const GokumonSpecial3Pulse GOKUMON_SPECIAL3_PULSES[3] = {
    { 0x200, -0x100, 0x1000 | HIT_MOVE(MOVE_SPECIAL3) | HIT_FLAG_COMBO | HIT_TYPE(1) },
    { 0x300, -0x300, 0x800 | HIT_MOVE(MOVE_SPECIAL3) | HIT_FLAG_COMBO | HIT_TYPE(1) },
    { 0x400, -0x700, 0x400 | HIT_MOVE(MOVE_SPECIAL3) | HIT_FLAG_COMBO | HIT_TYPE(1) },
};


/* Updates GokumonSpecial3Hitbox's collision sphere and hit properties for the current pulse, and aims knockback away
 * from its owner's position toward the opponent. */
void GokumonSpecial3Hitbox_setPulse(GokumonSpecial3Hitbox *this) {
    Vec3 pos;
    VECTOR kb;
    Hit *hit;
    s32 pulses = this->pulses;
    const GokumonSpecial3Pulse *table = GOKUMON_SPECIAL3_PULSES;
    u8 isSixth;
    const GokumonSpecial3Pulse *entry = &table[pulses % 3];
    u32 flags;

    this->parts.part.radius = entry->radius;
    isSixth = (pulses % 6) == 0;
    pos = this->position;
    pos.vy += entry->yOffset;
    this->parts.part.position = pos;
    hit = &this->parts.base;
    flags = entry->hitFlags;
    Hit_set(hit, flags | ((u32)isSixth << 26), 1);
    Fighter_getOpponentPosition(this->owner, (Vec3 *)&kb);
    kb.vy = -0x1C70;
    kb.vz = 0;
    kb.vx = (this->position.vx - kb.vx) << 6;
    Hit_setKnockback(hit, &kb);
}

Particle *GokumonSpecial3Particle_init(Particle *this, VECTOR *pos, VECTOR *vel, s32 flags);

static inline void setRingVector(VECTOR *out, s32 x, s32 y, s32 z) {
    out->vx = x;
    out->vy = y;
    out->vz = z;
}

/* The point one ring up and one vertex on from rings[row][col], wrapping both. */
static inline SVECTOR *nextRingPoint(GokumonSpecial3Hitbox *this, s32 row, s32 col) {
    return &this->rings[(row + 1) % 8][(col + 1) % 8];
}

/* Spawns two particles from a random ring point: one at the point, moving toward the next ring's next point, and one
 * at its mirror (x and z) around the hitbox, moving back. The match depends on the two helpers, on the point's x and y
 * read into locals before the sums, and on the position reached through a pointer. */
void GokumonSpecial3Hitbox_spawnParticles(GokumonSpecial3Hitbox *this) {
    s32 col = mersenneTwisterGenerate(&RANDOM) % 7;
    s32 row = mersenneTwisterGenerate(&RANDOM) % 7;
    SVECTOR *point = &this->rings[row][col];
    SVECTOR *next;
    VECTOR position;
    VECTOR velocity;
    VECTOR *pos;
    Entity *child;
    Entity *child2;
    s32 x;
    s32 y;

    next = nextRingPoint(this, row, col);
    pos = &position;
    x = point->vx;
    y = point->vy;
    position.vx = this->position.vx + x;
    position.vy = this->position.vy + y;
    position.vz = this->position.vz + point->vz;
    setRingVector(&velocity, (next->vx - point->vx) >> 3, (next->vy - point->vy) >> 2, (next->vz - point->vz) >> 3);
    child = allocEntityMemory(0x58);
    if (child != NULL) {
        GokumonSpecial3Particle_init(entityOperatorNewAt(0x58, child), pos, &velocity, this->vramY);
    }
    entityAddSibling(&this->parts.entity, child);
    position.vx = this->position.vx - point->vx;
    position.vz = this->position.vz - point->vz;
    velocity.vx = -velocity.vx >> 2;
    velocity.vz = -velocity.vz >> 2;
    child2 = allocEntityMemory(0x58);
    if (child2 != NULL) {
        func_8006D54C_init(entityOperatorNewAt(0x58, child2), pos, &velocity, 0x40, 0);
    }
    entityAddSibling(&this->parts.entity, child2);
}

#define UV_BYTES(uv) ((u8 *)&(uv))

/* Draws Gokumon's special move 3 cyclone as up to 7 stacked rings of 7 PolyFT4 quads around the Y axis. */
void GokumonSpecial3Hitbox_draw(GokumonSpecial3Hitbox *this, Camera *camera) {
    MatrixWords m;
    MATRIX *mp;
    PolyFT4Shape shape;
    void *packet;
    void *ot;
    s32 zShift;
    Vec3 *pos;
    s32 x, y, z;
    s32 count;
    s32 vramY;
    s32 i, j, next;

    mp = &m.m;
    packet = PRIM_BUFFER_FREE;
    pos = &this->position;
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
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrixSetRotationY(mp, this->unk294);
    setModelMatrix(mp);
    do {
        count = this->pulses;
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x3F;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x3F;
        vramY = this->vramY;
        shape.flags = 9;
        shape.clut = getClut(0x1C0, vramY + 0xFE);
        shape.tpage = getTPage(0, 1, 0x1C0, vramY);
    } while (0);
    if (count >= 8) {
        count = 7;
    }
    for (i = 0; i < count; i = next) {
        s32 c, off;
        SVECTOR *c0, *c1, *c2, *c3;

        c = this->unk298 * (count - i);
        c /= count;
        next = i + 1;
        off = i << 6;
        c3 = (SVECTOR *)((u8 *)this + (off + 0xC8));
        c2 = (SVECTOR *)((u8 *)this + (off + 0xC0));
        c1 = (SVECTOR *)((u8 *)this + (off + 0x88));
        c0 = (SVECTOR *)((u8 *)this + (off + 0x80));
        shape.color = c | (c << 8) | (c << 16);
        for (j = 6; j >= 0; j--) {
            shape.corners[0] = c0;
            shape.corners[1] = c1;
            shape.corners[2] = c2;
            shape.corners[3] = c3;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
            c3++;
            c2++;
            c1++;
            c0++;
        }
    }
    PRIM_BUFFER_FREE = packet;
}

/* the special move 3 particle's sprite frame */
extern const SpriteAnimRow D_8006CD94;

extern const EntityVtableData GOKUMON_SPECIAL3_PARTICLE_VTABLE;

const SpriteAnimRow D_8006CD94 = { 0xC0, 0, 16, 16, 64, 4, 1, 0x3EDC, 7 };

/* Constructs the special move 3's particle: Particle_init with the frame D_8006CD94, size 0x40
 * and grey. */
Particle *GokumonSpecial3Particle_init(Particle *this, VECTOR *pos, VECTOR *vel, s32 flags) {
    Particle_init(this, &D_8006CD94, pos, vel, 0x40, 0x808080, flags);
    this->entity.vtable = &GOKUMON_SPECIAL3_PARTICLE_VTABLE.entries;
    return this;
}

/* The special move 3's particle's draw: a square of side 2 * size around the origin, placed at the sprite's position by
 * a translation matrix, with buildPolyFT4. The match depends on the matrix built as matrixInitTranslationVec does,
 * reading the position through a pointer. */
void GokumonSpecial3Particle_draw(Particle *this, Camera *camera) {
    MatrixWords m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u_long *ot;
    s32 shift;
    VECTOR *pos;
    s32 x, y, z;
    s32 size;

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
    ot = camera->ot.slots;
    shift = camera->zShift;
    setModelMatrix(&m.m);
    size = this->sprite.size;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.flags = 0;
    corners[0].vx = corners[2].vx = -size;
    corners[1].vx = corners[3].vx = size;
    corners[0].vy = corners[1].vy = -size;
    corners[2].vy = corners[3].vy = size;
    Particle_buildShape(this, &shape, corners);
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, ot, shift);
}

/* Gokumon's destructor. */
void Gokumon_destroy(Entity *this, s32 flags) {
    Fighter_destroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_8006CE24, which func_800C0298 installs. */
void func_800C1888(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* A copy of the destructor of the entity class of vtable PARTICLE_VTABLE, which Particle_init,
 * Particle_initById and Particle_initStill install: game has 15 identical ones. */
void GokumonSpecial3Particle_destroy(Entity *this, s32 flags) {
    this->vtable = &PARTICLE_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData GOKUMON_SPECIAL3_PARTICLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Particle_tick),
        VTABLE_ENTRY(0, GokumonSpecial3Particle_draw),
        VTABLE_ENTRY(0, GokumonSpecial3Particle_destroy),
    },
    VTABLE_END,
};

const EntityVtableData GOKUMON_SPECIAL3_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, GokumonSpecial3Hitbox_tick),
        VTABLE_ENTRY(0, GokumonSpecial3Hitbox_draw),
        VTABLE_ENTRY(0, GokumonSpecial3Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData GOKUMON_SPECIAL1_HITBOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, GokumonSpecial1Hitbox_tick),
        VTABLE_ENTRY(0, GokumonSpecial1Hitbox_draw),
        VTABLE_ENTRY(0, GokumonSpecial1Hitbox_destroy),
    },
    VTABLE_END,
};

const EntityVtableData D_8006CE24 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800C0344),
        VTABLE_ENTRY(0, func_800C0434),
        VTABLE_ENTRY(0, func_800C1888),
    },
    VTABLE_END,
};

const FighterVtableData GOKUMON_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Gokumon_destroy),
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
        VTABLE_ENTRY(0, Gokumon_attack1),
        VTABLE_ENTRY(0, Gokumon_attack2),
        VTABLE_ENTRY(0, Gokumon_attack3),
        VTABLE_ENTRY(0, Gokumon_upAttack),
        VTABLE_ENTRY(0, Gokumon_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Gokumon_throw),
        VTABLE_ENTRY(0, Gokumon_special1),
        VTABLE_ENTRY(0, Gokumon_special2),
        VTABLE_ENTRY(0, Gokumon_special3),
        VTABLE_ENTRY(0, Gokumon_airSpecial3),
        VTABLE_ENTRY(0, Gokumon_airAttack),
        VTABLE_ENTRY(0, Gokumon_airUpAttack),
        VTABLE_ENTRY(0, Gokumon_airSideAttack),
        VTABLE_ENTRY(0, Gokumon_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
const s32 GOKUMON_ATTACK_TRAIL_COLORS[] = { 0x4080C0, 0x4040C0 };
const s32 GOKUMON_SPECIAL_TRAIL_COLORS[] = { 0x2000FF, 0xFF2040 };
