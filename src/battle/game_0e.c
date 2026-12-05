/* One side of the fight (BattleSide): its two forms, the one fighting, and the side's life, evolution gauge and
 * stun, which both forms share. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/game/game_state.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"

extern const VtableEntry BATTLE_SIDE_VTABLE[];

/* Constructs the side with its two forms, fighter fighting first; its life starts full, (versusGauge + 1) * 0x2000
 * from the side's setup. */
BattleSide *BattleSide_init(BattleSide *this, Fighter *fighter, Fighter *evolution) {
    s32 lifeMax;

    this->vtable = BATTLE_SIDE_VTABLE;
    this->holdFrames = 0;
    this->phaseFrames = 0;
    this->swapDelay = 0;
    this->fighter = fighter;
    this->evolution = evolution;
    this->current = fighter;
    lifeMax = (GAME_STATE.fighters[Fighter_getSide(fighter)].versusGauge + 1) << 13;
    this->gauge = 0;
    this->stun = 0;
    this->phase = 0;
    this->frozen = 0;
    this->evolutionRequested = 0;
    this->evolving = 0;
    this->lifeMax = lifeMax;
    this->life = lifeMax;
    return this;
}

/* Takes the side's fighter out of its entity list, and its evolution when it has one. */
void BattleSide_unlinkCharacters(BattleSide *this) {
    listRemove(&this->fighter->entity.link);
    if (this->fighter != this->evolution) {
        listRemove(&this->evolution->entity.link);
    }
}

/* BattleSide's destructor: deletes the side's fighter, and its evolution when it has one. */
void BattleSide_destroy(BattleSide *this, s32 flags) {
    this->vtable = BATTLE_SIDE_VTABLE;
    entityDelete(&this->fighter->entity);
    /* The match depends on this operand order (0 loads first). */
    if (this->fighter != this->evolution) {
        entityDelete(&this->evolution->entity);
    }
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Unless frozen: takes amount off the life (down to 0) and, when the fighter can evolve (Fighter_canEvolve or
 * Fighter_isSingleForm), adds half of it to the gauge. */
void BattleSide_takeDamage(BattleSide *this, s32 amount) {
    if (this->frozen == 0) {
        if (Fighter_canEvolve(this->current) || Fighter_isSingleForm(this->current)) {
            BattleSide_addGauge(this, amount / 2);
        }
        /* The match depends on amount taking the result (a new variable swaps the saved registers). */
        amount = this->life - amount;
        if (amount < 0) {
            amount = 0;
        }
        this->life = amount;
    }
}

/* Adds amount to the life, kept between 0 and lifeMax. */
void BattleSide_addLife(BattleSide *this, s32 amount) {
    amount += this->life;
    if (amount > this->lifeMax) {
        amount = this->lifeMax;
    }
    if (amount < 0) {
        amount = 0;
    }
    this->life = amount;
}

/* Unless frozen, adds amount << 12 to the stun count; when that wraps around, it takes the params' stunLimit
 * instead (the value BattleSide_isStunFull compares it with). */
void BattleSide_addStun(BattleSide *this, s32 amount) {
    s32 value;

    if (this->frozen == 0) {
        value = this->stun + (amount << 12);
        if (value < this->stun) {
            value = Fighter_getParams(this->current)->stunLimit;
        }
        this->stun = value;
    }
}

/* Fills the stun count up to the params' stunLimit. */
void BattleSide_fillStun(BattleSide *this) {
    this->stun = Fighter_getParams(this->current)->stunLimit;
}

/* Clears the stun count. */
void BattleSide_clearStun(BattleSide *this) {
    this->stun = 0;
}

/* Whether the stun count has reached the params' stunLimit. */
s32 BattleSide_isStunFull(BattleSide *this) {
    return this->stun >= Fighter_getParams(this->current)->stunLimit;
}

/* Adds amount to the evolution gauge, kept between 0 and 0x10000 (full). */
void BattleSide_addGauge(BattleSide *this, s32 amount) {
    amount += this->gauge;
    if (amount > 0x10000) {
        amount = 0x10000;
    }
    if (amount < 0) {
        amount = 0;
    }
    this->gauge = amount;
}

void BattleSide_beginDevolution(BattleSide *this);
void BattleSide_spawnTransformFlash(BattleSide *this);

/* Each frame, unless frozen: the stun count wears off by 0x44 while it is under the params' stunLimit; when the
 * fighter's params have FIGHTER_PARAM_EVOLVED and Fighter_isSingleForm does not hold, the gauge drains by 0x49, and
 * once it is empty and the fighter is not attacking, calls BattleSide_beginDevolution. */
void BattleSide_tickGauges(BattleSide *this) {
    Fighter *fighter;
    u16 bits;

    if (this->frozen == 0) {
        fighter = this->current;
        bits = Fighter_getParams(fighter)->flags;
        if (!BattleSide_isStunFull(this)) {
            this->stun -= 0x44;
            if (this->stun < 0) {
                this->stun = 0;
            }
        }
        if ((bits & FIGHTER_PARAM_EVOLVED) && !Fighter_isSingleForm(fighter)) {
            this->gauge -= 0x49;
            if (this->gauge < 0) {
                this->gauge = 0;
            }
            if (this->gauge <= 0 && Fighter_isAttackIdle(fighter)) {
                BattleSide_beginDevolution(this);
            }
        }
    }
}

/* Counts timer down while above 0; whether it has just reached 0. The match depends on the result kept in a local
 * set to 0 first (returning from both branches takes other registers). */
static inline s32 countDown(s32 *timer) {
    s32 done = 0;

    if (*timer > 0) {
        done = --*timer == 0;
    }
    return done;
}

/* The side's frame, before its fighter's (Fighter_tick); nonzero when the side takes the frame and the fighter skips
 * it. Unless frozen: when swapDelay runs out, swaps the forms. When an evolution was asked for and the opponent's
 * side is not evolving and still has life, starts the scene (phaseFrames is 60, or 1 when
 * Fighter_beginEvolutionScene says so), lowers the music and pauses it, and clears the stun. Each time phaseFrames
 * runs out the next phase runs: the evolution message (40 frames), the transform flash (30 frames), then the forms
 * swap and the fighter holds still for 60 frames (holdFrames). While phaseFrames runs the side takes the frame
 * (ending the scene if its life is gone); when holdFrames runs out it ends the scene and brings the music back, and
 * while it runs the fighter's velocity and force stay cleared. */
s32 BattleSide_tick(BattleSide *this) {
    Fighter *fighter = this->current;

    if (this->frozen) {
        return 0;
    }
    if (countDown(&this->swapDelay)) {
        BattleSide_swapCharacter(this);
        return 1;
    }
    if (this->evolutionRequested) {
        BattleSide *other = Fighter_getBattleSide(Fighter_getOpponent(fighter));

        if (other->evolving) {
            return 0;
        }
        if (other->life <= 0) {
            return 0;
        }
        this->evolving = 1;
        this->evolutionRequested = 0;
        this->phaseFrames = Fighter_beginEvolutionScene(fighter) ? 60 : 1;
        soundControlFadeTo(&SOUND_CONTROL, 0x20, 15);
        soundControlCountPause(&SOUND_CONTROL, 1);
        this->phase = 0;
        BattleSide_clearStun(this);
    }
    if (countDown(&this->phaseFrames)) {
        switch (this->phase) {
        case 0:
            entityAddSibling(&this->current->entity,
                             BattleMessage_init(entityOperatorNew(0x59C), BATTLE_MESSAGE_EVOLUTION,
                                                Fighter_getCharacter(this->current)));
            this->phaseFrames = 40;
            this->phase++;
            break;
        case 1:
            BattleSide_spawnTransformFlash(this);
            this->phaseFrames = 30;
            this->phase++;
            break;
        case 2:
            BattleSide_swapCharacter(this);
        case 3:
            this->holdFrames = 60;
            this->phase = -1;
            return 1;
        }
    }
    if (this->phaseFrames > 0) {
        if (this->life <= 0) {
            Fighter_endEvolutionScene(fighter);
        }
        return 1;
    }
    if (countDown(&this->holdFrames)) {
        Fighter_endEvolutionScene(fighter);
        soundControlFadeIn(&SOUND_CONTROL, 30);
        soundControlCountPause(&SOUND_CONTROL, 0);
        this->evolving = 0;
    }
    if (this->holdFrames > 0) {
        fighter->velocity.vx = 0;
        fighter->velocity.vy = 0;
        fighter->velocity.vz = 0;
        fighter->velocityPad = 0;
        fighter->force.vx = 0;
        fighter->force.vy = 0;
        fighter->force.vz = 0;
        fighter->forcePad = 0;
    }
    return 0;
}

/* Freezes the side: its life, gauge and stun count stop changing. */
void BattleSide_freeze(BattleSide *this) {
    this->frozen = 1;
}

/* Whether the side may evolve now: the gauge is full, the character's params lack FIGHTER_PARAM_EVOLVED, the
 * fighter is not attacking, and it is not flinching, knocked down or out, getting up, dizzy or held. */
s32 BattleSide_canEvolve(BattleSide *this) {
    const FighterParams *tables = FIGHTER_PARAMS;
    s32 state;

    if (tables[Fighter_getCharacter(this->current)].flags & FIGHTER_PARAM_EVOLVED) {
        return 0;
    }
    if (!Fighter_isAttackIdle(this->current)) {
        return 0;
    }
    state = Fighter_getBodyStateId(this->current);
    /* The match depends on one if per state: an || chain is folded into a range test (11 to 16). */
    if (state == FIGHTER_STATE_FLINCH) {
        return 0;
    }
    if (state == FIGHTER_STATE_AIR_FLINCH) {
        return 0;
    }
    if (state == FIGHTER_STATE_KNOCKED_DOWN) {
        return 0;
    }
    if (state == FIGHTER_STATE_KNOCKED_OUT) {
        return 0;
    }
    if (state == FIGHTER_STATE_GET_UP) {
        return 0;
    }
    if (state == FIGHTER_STATE_DIZZY) {
        return 0;
    }
    if (state == FIGHTER_STATE_HELD) {
        return 0;
    }
    return this->gauge > 0xFFFF;
}

/* Whether R1 may start special 3 (attack 3) when the side cannot evolve: when Fighter_isSingleForm holds for the
 * fighter, the gauge is full; else the character's params have FIGHTER_PARAM_EVOLVED and the gauge is not empty. */
s32 BattleSide_canUseSpecial3(BattleSide *this) {
    const FighterParams *tables = FIGHTER_PARAMS;
    u16 bits = tables[Fighter_getCharacter(this->current)].flags;
    s32 result;

    if (Fighter_isSingleForm(this->current)) {
        return this->gauge > 0xFFFF;
    }
    /* The match depends on result starting at 0 (an if/else returns straight from $v0). */
    result = 0;
    if (bits & FIGHTER_PARAM_EVOLVED) {
        result = this->gauge != 0;
    }
    return result;
}

/* Asks for the evolution (Fighter_requestEvolution): gives the fighter a new handle (entityRenewHandle);
 * BattleSide_tick starts the scene. */
void BattleSide_requestEvolution(BattleSide *this) {
    entityRenewHandle(&this->current->entity);
    this->evolutionRequested = 1;
}

/* At the round's start (Fight_startRound, both sides): when Fighter_isSingleForm holds for the fighter and bit 1 of its
 * params' flags is clear, the transform flash, then 30 frames to the scene's last phase (the fighter holds still). */
void BattleSide_startRound(BattleSide *this) {
    Fighter *fighter = this->current;

    if (Fighter_isSingleForm(fighter) && !(Fighter_getParams(fighter)->flags & 2)) {
        BattleSide_spawnTransformFlash(this);
        this->phaseFrames = 30;
        this->phase = 3;
    }
}

/* Plays sound 0x800E and adds TransformFlash_init's entity (0x48 bytes) for this side as a sibling of the fighter. */
void BattleSide_spawnTransformFlash(BattleSide *this) {
    soundControlPlaySound(&SOUND_CONTROL, 0x800E, 0);
    entityAddSibling(&this->current->entity, &TransformFlash_init(entityOperatorNew(0x48), this)->entity);
}

/* An evolved form's gauge ran out: unless swapDelay is still running, the forms swap back in 16 frames; plays sound
 * 0x800F, adds a TransformSphere (0x4A8 bytes) for this side as a sibling of the fighter, renews the fighter's
 * handle, sets its three special cooldowns (Fighter_setSpecial1Cooldown, ...2..., ...3...) to 30 and clears the stun
 * count. */
void BattleSide_beginDevolution(BattleSide *this) {
    Fighter *fighter;

    if (this->swapDelay <= 0) {
        fighter = this->current;
        this->swapDelay = 16;
        soundControlPlaySound(&SOUND_CONTROL, 0x800F, 0);
        entityAddSibling(&fighter->entity, &TransformSphere_init(entityOperatorNew(0x4A8), this)->entity);
        entityRenewHandle(&fighter->entity);
        Fighter_setSpecial1Cooldown(fighter, 30);
        Fighter_setSpecial2Cooldown(fighter, 30);
        Fighter_setSpecial3Cooldown(fighter, 30);
        BattleSide_clearStun(this);
    }
}

/* Swaps the fighting form for the other one (back to the first when it was the evolution); the new one takes over
 * from the old one (Fighter_takeOverFrom), and the old one gets a new handle. */
void BattleSide_swapCharacter(BattleSide *this) {
    Fighter *previous = this->current;
    Fighter *next = this->evolution;

    if (previous == next) {
        next = this->fighter;
    }
    this->current = next;
    Fighter_takeOverFrom(next, previous);
    entityRenewHandle(&previous->entity);
}

/* Returns the fighting form; no caller found. */
Fighter *BattleSide_getCharacter(BattleSide *this) {
    return this->current;
}

/* Returns the life; no caller found. */
s32 BattleSide_getLife(BattleSide *this) {
    return this->life;
}

/* Returns the most life the side can have; no caller found. */
s32 BattleSide_getLifeMax(BattleSide *this) {
    return this->lifeMax;
}

/* Returns the evolution gauge; no caller found. */
s32 BattleSide_getGauge(BattleSide *this) {
    return this->gauge;
}

/* Returns the stun count; no caller found. */
s32 BattleSide_getStun(BattleSide *this) {
    return this->stun;
}

const VtableEntry BATTLE_SIDE_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, BattleSide_destroy),
    VTABLE_END,
};
