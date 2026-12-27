#include "common.h"
#include "battle/game.h"
#include "battle/game_classes.h"
#include "psyq.h"
#include "engine/game/game_state.h"
#include "engine/math/block_copy.h"
#include "engine/math/random.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"

/* The stage's computer player (StageEvolution_createController), derived from Controller: it presses the button
 * once every random period. */
typedef struct EvolutionController {
    /* 0x00 */ Controller base;
    /* 0x08 */ s32 periodStarted; /* 0 when a new period is to be drawn; one more once it is */
    /* 0x0C */ s32 frames;        /* of the period */
    /* 0x10 */ s32 period;        /* the period's length */
} EvolutionController;

/* Bonus game 1's stage (StageEvolution_init, virtual table STAGE_EVOLUTION_VTABLE), derived from BonusFight: a
 * button-mash race; the side whose meter reaches 0 first evolves (st08_checkWinner). */
typedef struct StageEvolution {
    /* 0x000 */ BonusFight base;
    /* 0xF70 */ RECT clutRect;     /* 16 by 1 pixels at (0x300, 0xFC): a CLUT */
    /* 0xF78 */ u16 clut[16];     /* that CLUT read back from VRAM (st08_readClut) */
    /* 0xF98 */ u16 clutCopy[16]; /* and a second copy */
    /* 0xFB8 */ u16 frames; /* the scenery's frames (StageEvolution_tickScenery) */
    /* 0xFBA */ s16 endFrames; /* the frames since the race ended, from -1 (StageEvolution_tick) */
    /* 0xFBC */ s16 winner; /* the side whose meter reached 0, -1 for none (st08_checkWinner) */
    /* 0xFBE */ s16 evolutions; /* the evolutions st08_checkWinner requested: 180 frames to wait each */
    /* 0xFC0 */ s32 nodeAngles[2]; /* by side: the turn of its ST08_TURN_NODES (st08_turnSideNodes) */
    /* 0xFC8 */ u16 pressFrames; /* frames of the current press count, up to 31 (st08_countPresses) */
    /* 0xFCA */ u16 bestPresses[2]; /* by side: the highest presses of a 31-frame window */
    /* 0xFCE */ u8 unkFCE[0xFD0 - 0xFCE];
    /* 0xFD0 */ u32 sounds[2]; /* by side: the sound st08_countPresses plays while holding the fighter */
    /* 0xFD8 */ MeshScene *meshScene; /* Fight_getMeshScene's, at the round's start */
    /* 0xFDC */ u16 presses[2]; /* by side: button 0x80 presses in the current 31 frames, shown in the gauge */
    /* 0xFE0 */ s16 meters[2]; /* by side: ST08_METER_START at the round's start, copied to BonusFight.counts */
    /* 0xFE4 */ VECTOR nodePositions[2]; /* by side: the world position of its node 3 or 4 (func_800D4390) */
} StageEvolution;

/* A side's meter at the round's start (st08_resetMeters), also BonusFight.countMax. */
#define ST08_METER_START 120

/* BonusFight.gaugeMax in this stage (st07 and st09: BONUS_CHARGE_FRAMES). */
#define ST08_GAUGE_MAX 15

extern const VtableEntry EVOLUTION_CONTROLLER_VTABLE[];
extern const VtableEntry STAGE_EVOLUTION_VTABLE[];

EvolutionController *EvolutionController_init(EvolutionController *this, BattleSide *side);

/* Constructs the stage's computer player for side (StageEvolution_createController). */
EvolutionController *EvolutionController_init(EvolutionController *this, BattleSide *side) {
    Controller_init(&this->base, side);
    this->base.vtable = EVOLUTION_CONTROLLER_VTABLE;
    this->periodStarted = 0;
    this->frames = 0;
    this->period = 0;
    return this;
}

/* EvolutionController's getButtons: returns 0x80 once every period calls (counted in frames), and draws a new random
 * period at the start of each one, from the level's range (1-10, 2-7 or 3-6); returns 0 otherwise.
 * The match depends on the roll taking the random value before its own "%=" (an initializer with the
 * "%" keeps the remainder out of $v0), and on the count read into a local before the increment. */
s32 EvolutionController_getButtons(EvolutionController *this) {
    s32 count;

    if (this->periodStarted == 0) {
        switch (GAME_STATE.level) {
        case LEVEL_EASY: {
            s32 roll = mersenneTwisterGenerate(&RANDOM);

            roll %= 10;
            this->period = (roll < 0 ? -roll : roll) + 1;
            break;
        }
        case LEVEL_NORMAL: {
            s32 roll = mersenneTwisterGenerate(&RANDOM);

            roll %= 6;
            this->period = (roll < 0 ? -roll : roll) + 2;
            break;
        }
        case LEVEL_HARD:
            this->period = (mersenneTwisterGenerate(&RANDOM) & 3) + 3;
            break;
        }
        this->frames = 0;
        this->periodStarted++;
    }
    count = this->frames;
    this->frames = count + 1;
    if ((count + 2) % this->period != 0) {
        return 0;
    }
    this->periodStarted = 0;
    return 0x80;
}

/* Constructs the stage: BonusFight's, with virtual table STAGE_EVOLUTION_VTABLE and its eight mesh nodes, and
 * clears 0xFD0 and 0xFD4. */
StageEvolution *StageEvolution_init(StageEvolution *this) {
    BonusFight_init(&this->base);
    this->base.base.vtable = STAGE_EVOLUTION_VTABLE;
    this->base.nodes[0] = 9;
    this->base.nodes[1] = 10;
    this->base.nodes[2] = 14;
    this->base.nodes[3] = 11;
    this->base.nodes[4] = 12;
    this->base.nodes[5] = 8;
    this->base.nodes[6] = 15;
    this->base.nodes[7] = 16;
    this->sounds[0] = this->sounds[1] = 0;
    return this;
}

/* The stage's destructor: virtual table STAGE_EVOLUTION_VTABLE, then BonusFight's. */
void StageEvolution_destroy(StageEvolution *this, s32 flags) {
    this->base.base.vtable = STAGE_EVOLUTION_VTABLE;
    BonusFight_destroy(&this->base, flags);
}

/* what StageEvolution_startRound calls */
void st08_clearState(StageEvolution *this);
void st08_readClut(StageEvolution *this);
void st08_resetCounts(StageEvolution *this);
void func_800D4390(StageEvolution *this);
void st08_resetMeters(StageEvolution *this);

/* The stage's override of Fight_startRound: BonusFight's, then its own state and objects; the result waits 120
 * frames, endFrames and the winner start at -1 (as st07's StageBallShoot_startRound). */
void StageEvolution_startRound(StageEvolution *this) {
    BonusFight_startRound(&this->base);
    st08_clearState(this);
    Fight_setBounds(&this->base.base, -0x500, 0x500, -0xC80, 0x400, 0);
    this->meshScene = Fight_getMeshScene(&this->base.base);
    st08_resetCounts(this);
    func_800D4390(this);
    st08_resetMeters(this);
    st08_readClut(this);
    this->base.resultDelay = 120;
    this->endFrames = -1;
    this->winner = -1;
}

/* The stage's override of Fight_createController: an EvolutionController for the side. */
EvolutionController *StageEvolution_createController(void *this, s32 unk, BattleSide *battleSide) {
    return EvolutionController_init(operatorNew(0x14), battleSide);
}

/* where the stage's view looks at, and from (their fourth word is 0x1000, unused) */
const VECTOR ST08_VIEW_TARGET = { 0, -0x100, 0, 0x1000 };
const VECTOR ST08_VIEW_EYE = { 0, -0x200, -0x600, 0x1000 };

/* Clears the frames, hudHidden and evolutions (StageEvolution_startRound calls it after BonusFight_startRound). */
void st08_clearState(StageEvolution *this) {
    this->frames = 0;
    this->base.hudHidden = 0;
    this->evolutions = 0;
}

/* look_at.c's lookAtSetTarget and lookAtSetEye, which the game inlined here (the second dirty store is merged
 * into the first) */
static inline void setTarget(LookAt *this, const VECTOR *target) {
    s32 x, y, z;

    this->dirty = 1;
    x = target->vx;
    y = target->vy;
    z = target->vz;
    this->target.vx = x;
    this->target.vy = y;
    this->target.vz = z;
}

static inline void setEye(LookAt *this, const VECTOR *eye) {
    s32 x, y, z;

    this->dirty = 1;
    x = eye->vx;
    y = eye->vy;
    z = eye->vz;
    this->eye.vx = x;
    this->eye.vy = y;
    this->eye.vz = z;
}

/* The stage's override of Fight_tick: BonusFight's, both fighters kept at their start positions, and the fixed
 * view while the race runs. Once it has ended, the fighters are frozen and, 180 frames per evolution later, the
 * winner's result (or a draw) comes and the held sounds stop. */
void StageEvolution_tick(StageEvolution *this) {
    LookAt *lookAt;

    BonusFight_tick(&this->base);
    /* Fighter_setPosition reads the first three words of each VECTOR */
    Fighter_setPosition(Fight_getFighter(&this->base.base, 0), (Vec3 *)&this->base.startPos[0]);
    Fighter_setPosition(Fight_getFighter(&this->base.base, 1), (Vec3 *)&this->base.startPos[1]);
    if (this->base.hudHidden == 0) {
        lookAt = Fight_getLookAt(&this->base.base);
        setTarget(lookAt, &ST08_VIEW_TARGET);
        setEye(lookAt, &ST08_VIEW_EYE);
        Fight_applyView(&this->base.base);
    } else {
        Fight_freezeFighters(&this->base.base);
        if (++this->endFrames == this->evolutions * 180) {
            if (this->winner != -1) {
                if (this->winner == 0) {
                    BonusFight_endWithWinner(&this->base, Fight_getFighter(&this->base.base, 0),
                                             Fight_getFighter(&this->base.base, 1));
                } else {
                    BonusFight_endWithWinner(&this->base, Fight_getFighter(&this->base.base, 1),
                                             Fight_getFighter(&this->base.base, 0));
                }
            } else {
                BonusFight_endInDraw(&this->base);
            }
            stopSound(this->sounds[0]);
            stopSound(this->sounds[1]);
        }
    }
}

/* the stage's own steps */
void st08_checkWinner(StageEvolution *this);
void st08_cycleClut(StageEvolution *this);
void st08_countPresses(StageEvolution *this);
void st08_turnSideNodes(StageEvolution *this);
void st08_copyMeters(StageEvolution *this);

/* The stage's override of Fight_tickScenery: BonusFight's, then its own five steps, and counts the frame. */
void StageEvolution_tickScenery(StageEvolution *this) {
    BonusFight_tickScenery(&this->base);
    st08_countPresses(this);
    st08_turnSideNodes(this);
    st08_cycleClut(this);
    st08_copyMeters(this);
    st08_checkWinner(this);
    this->frames++;
}

/* The stage's last step, until hudHidden is set: a side whose meter reached 0 gets Fighter_requestEvolution
 * (when bit 0 of its record is clear, counted in evolutions) and Fighter_addGauge(0x10000), and winner names it;
 * with both, winner and endFrames go to -1. 0xD28 == 1 calls BonusFight_endInDraw and sets endFrames to 170.
 * The match depends on the bit tests written "(x ^ 1) & 1" (xori, andi; "!(x & 1)" branches on andi). */
void st08_checkWinner(StageEvolution *this) {
    s16 done = 0;
    u16 first;
    u16 second;

    if (this->base.hudHidden != 0) {
        return;
    }
    first = FIGHTER_PARAMS[Fighter_getCharacter(Fight_getFighter(&this->base.base, 0))].flags;
    second = FIGHTER_PARAMS[Fighter_getCharacter(Fight_getFighter(&this->base.base, 1))].flags;
    if (this->meters[0] == 0) {
        this->winner = 0;
        if ((first ^ 1) & 1) {
            Fighter_requestEvolution(Fight_getFighter(&this->base.base, 0));
            this->evolutions++;
        }
        Fighter_addGauge(Fight_getFighter(&this->base.base, 0), 0x10000);
        this->base.hudHidden = 1;
        done = 1;
    }
    if (this->meters[1] == 0) {
        this->winner = 1;
        if ((second ^ 1) & 1) {
            Fighter_requestEvolution(Fight_getFighter(&this->base.base, 1));
            this->evolutions++;
        }
        Fighter_addGauge(Fight_getFighter(&this->base.base, 1), 0x10000);
        this->base.hudHidden = 1;
        done++;
    }
    if (done == 2) {
        this->base.hudHidden = 1;
        this->winner = -1;
        this->endFrames = -1;
    }
    if (this->base.base.timeLeft == 1) {
        BonusFight_endInDraw(&this->base);
        this->base.hudHidden = 1;
        this->winner = -1;
        this->endFrames = 170;
    }
}

/* Reads the 16-colour CLUT at (0x300, 0xFC) back from VRAM twice, into clut and clutCopy. */
void st08_readClut(StageEvolution *this) {
    this->clutRect.x = 0x300;
    this->clutRect.y = 0xFC;
    this->clutRect.w = 16;
    this->clutRect.h = 1;
    StoreImage(&this->clutRect, (u_long *)this->clut);
    StoreImage(&this->clutRect, (u_long *)this->clutCopy);
}

/* Every other 4 frames, cycles entries 0 to 5 of the CLUT through the first five of the copy, one step a frame,
 * and loads it back to VRAM. */
void st08_cycleClut(StageEvolution *this) {
    s32 i;

    if (((this->frames >> 2) & 1) == 0) {
        for (i = 0; i < 6; i++) {
            this->clut[i] = this->clutCopy[(i + this->frames) % 5];
        }
        LoadImage(&this->clutRect, (u_long *)this->clut);
    }
}

/* Clears the press counts, their window's frames and the best counts, and sets the gauge's maximum (as
 * st07_resetCharge). */
void st08_resetCounts(StageEvolution *this) {
    this->presses[0] = 0;
    this->presses[1] = 0;
    this->pressFrames = 0;
    this->bestPresses[1] = 0;
    this->bestPresses[0] = 0;
    this->base.gaugeMax = ST08_GAUGE_MAX;
}

/* the node of each side the sparks of st08_countPresses rise from */
const s32 ST08_SPARK_NODES[2] = { 0, 1 };

/* Unless hudHidden, counts pressFrames and, for each side whose input has button 0x80 pressed, one more press and
 * one less on its meter (down to 0); unless the side is holding, holds its fighter (BonusFight_holdFighter), plays
 * sound 1 and 0x70 (kept in sounds) and adds a HitSpark 0x40 above its node (ST08_SPARK_NODES). Once pressFrames
 * reaches 31, each side's presses go to bestPresses when higher and start again.
 * The match depends on the local copies of the tables, on holding indexed by the u16 side, on copyMatrix for the
 * node's matrix, and on the gauge read through an s16. */
void st08_countPresses(StageEvolution *this) {
    s32 nodes[2];
    MATRIX matrix;
    VECTOR position;
    struct InputHistory *pads[2];
    u32 buttons[2];
    VECTOR dir;
    s32 i;

    nodes[0] = ST08_SPARK_NODES[0];
    nodes[1] = ST08_SPARK_NODES[1];
    if (this->base.hudHidden != 0) {
        return;
    }
    this->pressFrames++;
    for (i = 0; i < 2; i++) {
        pads[i] = Fight_getInput(&this->base.base, i);
        buttons[i] = InputHistory_getPressed(pads[i]);
        if (buttons[i] & 0x80) {
            Entity *spark;

            this->presses[i]++;
            if (--this->meters[i] < 0) {
                this->meters[i] = 0;
            }
            if (this->base.holding[(u16)i] == 0) {
                BonusFight_holdFighter(&this->base, i);
                this->sounds[i] = soundControlPlaySound(&SOUND_CONTROL, 1, 0);
                soundControlPlaySound(&SOUND_CONTROL, 0x70, 0);
                copyMatrix(&matrix, meshSceneGetWorldMatrix(this->meshScene, nodes[i]));
                position.vx = matrix.t[0];
                position.vy = matrix.t[1] - 0x40;
                position.vz = matrix.t[2];
                dir.vx = 0;
                dir.vy = 0;
                dir.vz = 0;
                dir.pad = 0;
                spark = NEW_ENTITY(sizeof(HitSpark), HitSpark_init, (Vec3 *)&position, &dir, 0x60, 0x808080);
                if (spark != NULL) {
                    Fight_addEntity(&this->base.base, spark);
                }
            }
        }
    }
    if (this->pressFrames >= 0x1F) {
        for (i = 0; i < 2; i++) {
            if (this->presses[i] >= this->bestPresses[i]) {
                this->bestPresses[i] = this->presses[i];
            }
            this->presses[i] = 0;
        }
        this->pressFrames = 0;
    }
    for (i = 0; i < 2; i++) {
        s16 gauge = this->presses[i];

        this->base.gauges[i] = gauge;
    }
}

/* by side, read by func_800D4390 */
const s32 D_800D384C[2] = { 6, 7 };
const s32 D_800D3854[2] = { 3, 4 };
const s32 D_800D385C[2] = { -0x100, 0x100 };

#define cseBarrier() __asm__ volatile("" : :)
/* an empty asm that reads and writes m: gcc keeps the store to m before it and the next instruction after it */
#define st08_keepMem(m) __asm__("" : "+m"(m))

/* Clears nodeAngles; for each side, moves its node 6 or 7 to x -0x100 or 0x100 and keeps the world position of its
 * node 3 or 4 in nodePositions.
 * The match depends on the local copies of the tables, on the do-while around the first copy, on cseBarrier and on
 * st08_keepMem. */
void func_800D4390(StageEvolution *this) {
    s32 nodes[2];
    s32 worldNodes[2];
    s32 offsets[2];
    MATRIX matrix;
    s32 i;

    nodes[0] = D_800D384C[0];
    nodes[1] = D_800D384C[1];
    worldNodes[0] = D_800D3854[0];
    worldNodes[1] = D_800D3854[1];
    offsets[0] = D_800D385C[0];
    offsets[1] = D_800D385C[1];
    for (i = 0; i < 2; i++) {
        this->nodeAngles[i] = 0;
    }
    for (i = 0; i < 2; i++) {
        cseBarrier();
        do {
            copyMatrix(&matrix, meshSceneGetLocalMatrix(this->meshScene, nodes[i]));
        } while (0);
        cseBarrier();
        matrix.t[0] = offsets[i];
        st08_keepMem(matrix.t[0]);
        meshSceneSetLocalMatrix(this->meshScene, &matrix, nodes[i]);
        copyMatrix(&matrix, meshSceneGetWorldMatrix(this->meshScene, worldNodes[i]));
        this->nodePositions[i].vx = matrix.t[0];
        this->nodePositions[i].vy = matrix.t[1];
        this->nodePositions[i].vz = matrix.t[2];
    }
}

/* the two nodes of each side st08_turnSideNodes turns */
const s32 ST08_TURN_NODES[2][2] = { { 2, 3 }, { 5, 4 } };

/* For each side: nodeAngles grows by its presses (32 each) and eases back by a quarter, 0 while the HUD is hidden;
 * its two ST08_TURN_NODES turn about z by half of it and by all of it, the other way for side 1.
 * The match depends on the local copy of ST08_TURN_NODES and on copy32BytesFixed. */
void st08_turnSideNodes(StageEvolution *this) {
    s32 nodes[2][2];
    MATRIX matrix;
    s32 i;

    nodes[0][0] = ST08_TURN_NODES[0][0];
    nodes[0][1] = ST08_TURN_NODES[0][1];
    nodes[1][0] = ST08_TURN_NODES[1][0];
    nodes[1][1] = ST08_TURN_NODES[1][1];
    for (i = 0; i < 2; i++) {
        s32 angle;

        angle = this->nodeAngles[i] + (this->presses[i] << 5);
        angle += (0 - angle) >> 2;
        this->nodeAngles[i] = angle;
        if (this->base.hudHidden != 0 || (this->frames & 1) != 0) {
            this->nodeAngles[i] = 0;
        }
        copy32BytesFixed(&matrix, meshSceneGetLocalMatrix(this->meshScene, nodes[i][0]));
        if (i == 0) {
            matrixSetRotationZ(&matrix, this->nodeAngles[0] >> 1);
        } else {
            matrixSetRotationZ(&matrix, -this->nodeAngles[i] >> 1);
        }
        meshSceneSetLocalMatrix(this->meshScene, &matrix, nodes[i][0]);
        copy32BytesFixed(&matrix, meshSceneGetLocalMatrix(this->meshScene, nodes[i][1]));
        if (i == 0) {
            matrixSetRotationZ(&matrix, this->nodeAngles[0]);
        } else {
            matrixSetRotationZ(&matrix, -this->nodeAngles[i]);
        }
        meshSceneSetLocalMatrix(this->meshScene, &matrix, nodes[i][1]);
    }
}

/* Sets both sides' meters and BonusFight.countMax to ST08_METER_START (StageEvolution_startRound calls it).
 * The match depends on the sides' value in a local set before the loop (its 120 is loaded first). */
void st08_resetMeters(StageEvolution *this) {
    s16 start = ST08_METER_START;
    s32 side;

    for (side = 1; side >= 0; side--) {
        this->meters[side] = start;
    }
    this->base.countMax = ST08_METER_START;
}

/* Copies both sides' meters into BonusFight.counts (the last of the stage's steps before st08_checkWinner).
 * The match depends on the value going through an int (lh, not lhu); gcc turns the loop into a countdown. */
void st08_copyMeters(StageEvolution *this) {
    s32 side;
    s32 value;

    for (side = 0; side < 2; side++) {
        value = this->meters[side];
        this->base.counts[side] = value;
    }
}

/* EvolutionController's destructor: Controller's. */
void EvolutionController_destroy(EvolutionController *this, s32 flags) {
    Controller_destroy(&this->base, flags);
}

/* the virtual tables and the data after them, in the object's order */
const VtableEntry EVOLUTION_CONTROLLER_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, EvolutionController_getButtons),
    VTABLE_ENTRY(0, EvolutionController_destroy),
    VTABLE_END,
};

const VtableEntry STAGE_EVOLUTION_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageEvolution_startRound),
    VTABLE_ENTRY(0, StageEvolution_tick),
    VTABLE_ENTRY(0, StageEvolution_createController),
    VTABLE_ENTRY(0, StageEvolution_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, BonusFight_prepareNextRound),
    VTABLE_ENTRY(0, Fight_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, Fight_createNodeEntity),
    VTABLE_ENTRY(0, Fight_isFallen),
    VTABLE_ENTRY(0, Fight_updateCamera),
    VTABLE_ENTRY(0, StageEvolution_destroy),
    VTABLE_END,
};
