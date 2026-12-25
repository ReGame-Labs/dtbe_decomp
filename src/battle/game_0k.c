/* The bonus games' fight (BonusFight, arenas 7 to 9), derived from Fight: its rounds, the winner and draw ends, and
 * the HUD of each mode (gauges, marks, score boards, the timer) with the figures it prints (%06d, %03d, %02d). */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/game/game_state.h"
#include "engine/gfx/display.h"
#include "engine/gfx/prim/alloc_dr_mode.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_poly_f3.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/block_copy.h"
#include "engine/math/sin_cos.h"
#include "gte.h"
#include "engine/sound/sound_control.h"
#include "engine/text/font.h"
#include "stdio.h"

extern const EntityVtableData D_8006E014;
extern const EntityVtableData CONFETTI_VTABLE;
extern const EntityVtableData RACE_COUNT_BOARD_VTABLE;
extern const EntityVtableData BONUS_SCORE_BOARD_VTABLE;
extern const EntityVtableData BONUS_MARKS_VTABLE;
extern const EntityVtableData BONUS_TIMER_VTABLE;
extern const EntityVtableData RACE_GAUGES_VTABLE;
extern const EntityVtableData BONUS_GAUGES_VTABLE;
extern const VtableEntry BONUS_FIGHT_VTABLE[];
extern const char STR_FORMAT_6D[];
extern const char STR_FORMAT_3D[]; /* "%03d" */
extern const u32 D_8006DFE4[4];

/* A bonus HUD entity that draws from its fight: the gauges (BonusGauges, RaceGauges) and the timer (BonusTimer) that
 * BonusFight_spawnModeHud and BonusFight_spawnTimer make. */
typedef struct BonusHud {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *fight; /* a BonusFight */
} BonusHud;

/* Mode 0's (st07) marks board: a BonusHud with a frame count. */
typedef struct BonusMarks {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *fight; /* a BonusFight */
    /* 0x1C */ s16 frames;   /* counted by its tick; nothing reads it */
} BonusMarks;

/* The confetti at the winner's position (Confetti_init, virtual table CONFETTI_VTABLE, 0x12E0 bytes): 128 spinning
 * triangles of 4 colors that fall from 0x400 above the ground and start again from the top at the winner's x. */
typedef struct Confetti {
    /* 0x0000 */ Entity entity;
    /* 0x0018 */ Fight *scene;
    /* 0x001C */ Vec3 origin;          /* the winner's position */
    /* 0x0028 */ u8 unk28[0x30 - 0x28];
    /* 0x0030 */ s32 angles[128];      /* random, turned by 0x40 a frame */
    /* 0x0230 */ u8 colors[128];       /* 0-3, random */
    /* 0x02B0 */ VECTOR positions[128];
    /* 0x0AB0 */ VECTOR velocities[128];
    /* 0x12B0 */ SVECTOR shape[6];     /* the triangle's corners */
} Confetti; /* size 0x12E0 */

/* Constructs the bonus fight on Fight. */
BonusFight *BonusFight_init(BonusFight *this) {
    Fight_init(&this->base);
    this->base.vtable = BONUS_FIGHT_VTABLE;
    return this;
}

/* Destroys the bonus fight: clears the screen to black, stops the win jingle, then destroys the Fight part. */
void BonusFight_destroy(BonusFight *this, s32 flags) {
    this->base.vtable = BONUS_FIGHT_VTABLE;
    displaySetClearColor(CURRENT_DISPLAY, 0, 0, 0);
    stopSound(this->jingleHandle);
    Fight_destroy(&this->base, flags);
}

void BonusFight_spawnModeHud(BonusFight *this, s32 mode);
void BonusFight_spawnTimer(Fight *this);
void BonusFight_initNodes(BonusFight *this);

/* Starts a bonus game's round: the arena's bounds, the fighters' start positions, the mode's HUD and timer, the
 * clock (3000 frames, 900 in the target game), and a full gauge for the fighters that evolve. */
void BonusFight_startRound(BonusFight *this) {
    Fighter *fighters[2];
    s32 i;

    Fight_startRound(&this->base);
    this->holding[0] = 0;
    this->holding[1] = 0;
    this->holdPos[0].vx = 0;
    this->holdPos[0].vy = 0;
    this->holdPos[0].vz = 0;
    this->holdPos[0].pad = 0;
    this->holdPos[1].vx = 0;
    this->holdPos[1].vy = 0;
    this->holdPos[1].vz = 0;
    this->holdPos[1].pad = 0;
    Fight_setBounds(&this->base, -0xABE, 0xABE, -0xC80, 0x400, -0x200);
    this->meshScene = Fight_getMeshScene(&this->base);
    fighters[0] = Fight_getFighter(&this->base, 0);
    fighters[1] = Fight_getFighter(&this->base, 1);
    Fighter_getPosition(fighters[0], (Vec3 *)&this->startPos[0]);
    Fighter_getPosition(fighters[1], (Vec3 *)&this->startPos[1]);
    this->base.hasBackground = 0;
    this->hudHidden = 0;
    this->endWait = 0;
    this->gauges[1] = 0;
    this->gauges[0] = 0;
    this->counts[1] = 0;
    this->counts[0] = 0;
    this->base.modeFlags |= FIGHT_MODE_BONUS;
    BonusFight_initNodes(this);
    BonusFight_spawnTimer(&this->base);
    BonusFight_spawnModeHud(this, (u16)(this->base.arena - ARENA_BONUS)); /* the bonus game */
    this->result = BONUS_RESULT_PLAYING;
    this->resultFrames = 0;
    this->messageHandle = 0;
    switch (this->base.arena) {
    case ARENA_BONUS + BONUS_GAME_BASKETBALL:
    case ARENA_BONUS + BONUS_GAME_EVOLUTION_RACE:
        this->base.timeLeft = 3000;
        break;
    case ARENA_BONUS + BONUS_GAME_TARGET:
        this->base.timeLeft = 900;
        break;
    }
    for (i = 0; i < 2; i++) {
        if (FIGHTER_PARAMS[Fighter_getCharacter(fighters[i])].flags & FIGHTER_PARAM_EVOLVED) {
            Fighter_addGauge(fighters[i], 0x10000);
        }
    }
}

/* Sets the fighter's last position (from a VECTOR's first three words), each word read before the stores. */
static inline void Fighter_setLastPosition(Fighter *fighter, VECTOR *position) {
    s32 x = position->vx;
    s32 y = position->vy;
    s32 z = position->vz;

    fighter->lastPosition.vx = x;
    fighter->lastPosition.vy = y;
    fighter->lastPosition.vz = z;
}

/* Stops the fighter's velocity. */
static inline void Fighter_clearVelocity(Fighter *fighter) {
    fighter->velocity.vx = 0;
    fighter->velocity.vy = 0;
    fighter->velocity.vz = 0;
    fighter->velocityPad = 0;
}

/* Clears the force gathered for the fighter's next step. */
static inline void Fighter_clearForce(Fighter *fighter) {
    fighter->force.vx = 0;
    fighter->force.vy = 0;
    fighter->force.vz = 0;
    fighter->forcePad = 0;
}

/* The bonus fight's frame: the base's tick; a held fighter stays at its holdPos at rest until its clip ends
 * (Fighter_lockSteering each frame), then it is let go at rest; and both fighters regain life (0x10000 a frame), the
 * ones that evolve gauge too. The match depends on the three inlines taking the fighter (fighters[i] read once for each
 * of the copy, the velocity and the force). */
void BonusFight_tick(BonusFight *this) {
    Fighter *fighters[2];
    s32 i;

    Fight_tick(&this->base);
    fighters[0] = Fight_getFighter(&this->base, 0);
    fighters[1] = Fight_getFighter(&this->base, 1);
    for (i = 0; i < 2; i++) {
        if (this->holding[i]) {
            if (!Fighter_isActionClipDone(fighters[i])) {
                /* holdPos is a VECTOR; the position fills its first three words */
                Fighter_setPosition(fighters[i], (Vec3 *)&this->holdPos[i]);
                Fighter_setLastPosition(fighters[i], &this->holdPos[i]);
                Fighter_clearVelocity(fighters[i]);
                Fighter_clearForce(fighters[i]);
                Fighter_lockSteering(fighters[i]);
            } else {
                Fighter_clearVelocity(fighters[i]);
                Fighter_clearForce(fighters[i]);
                this->holding[i] = 0;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        if (FIGHTER_PARAMS[Fighter_getCharacter(fighters[i])].flags & FIGHTER_PARAM_EVOLVED) {
            Fighter_addGauge(fighters[i], 0x10000);
        }
        Fighter_addLife(fighters[i], 0x10000);
    }
}

void BonusFight_animateNodes(BonusFight *this);

/* The bonus fight's own part of a frame (FIGHT_VTABLE's tickScenery): a light grey backdrop, the base's step and
 * BonusFight_animateNodes; once there is a result the clock holds at 1 and, after resultDelay frames, the result
 * runs: a win stops the round when its message is gone (and then goes on as a draw), a draw goes to the ending when
 * its message is gone, the ending waits 60 frames, then the round stops. */
void BonusFight_tickScenery(BonusFight *this) {
    displaySetClearColor(CURRENT_DISPLAY, 0xF0, 0xF0, 0xF0);
    Fight_tickScenery(&this->base);
    BonusFight_animateNodes(this);
    if (this->result == BONUS_RESULT_PLAYING) {
        return;
    }
    this->base.timeLeft = 1;
    if (++this->resultFrames < this->resultDelay) {
        return;
    }
    switch (this->result) {
    case BONUS_RESULT_WON:
        if (getEntityByHandle(this->messageHandle) == NULL) {
            Fight_stopRound(&this->base);
            this->result = BONUS_RESULT_OVER;
        }
        /* fall through */
    case BONUS_RESULT_DRAW:
        if (getEntityByHandle(this->messageHandle) == NULL) {
            this->result = BONUS_RESULT_ENDING;
        }
        /* fall through */
    case BONUS_RESULT_ENDING:
        if (++this->endWait < 60) {
            break;
        }
        this->result = BONUS_RESULT_OVER;
        /* fall through */
    case BONUS_RESULT_OVER:
        Fight_stopRound(&this->base);
        break;
    }
}

/* Before the next round (slot 0x38): stops the win jingle. */
void BonusFight_prepareNextRound(BonusFight *this) {
    stopSound(this->jingleHandle);
}

Confetti *Confetti_init(Confetti *this, Fight *scene, Vec3 *origin);
Entity *bonusShowWinner(Fight *fight, s32 side);

/* Ends the bonus game with a winner: the winner's win pose (Fighter_requestEndPose on the loser), confetti at its
 * position, its win message (bonusShowWinner) whose handle it keeps, the fighters frozen and the clock held, the result
 * set, the arena's bonus game unlocked (USA: and the winner's bonus added to its score), the camera on the winner, and
 * the arena's win jingle. */
void BonusFight_endWithWinner(BonusFight *this, Fighter *winner, Fighter *loser) {
    Vec3 position;
    s32 side;

    Fighter_requestWinPose(winner);
    Fighter_requestEndPose(loser);
    side = Fighter_getSide(winner);
    Fight_addStageEntity(&this->base,
                         NEW_ENTITY(sizeof(Confetti), Confetti_init, &this->base, Fighter_getPosition(winner, &position)));
    this->messageHandle = entityGetHandle(bonusShowWinner(&this->base, side));
    Fight_freezeFighters(&this->base);
    Fight_holdClock(&this->base);
    this->result = BONUS_RESULT_WON;
    unlockBonusGame(this->base.arena);
#if !VERSION_JP
    Fight_addScore(&this->base, side, Fight_computeBonus(&this->base, side));
#endif
    if (Fighter_getSide(winner) == 0) {
        this->base.cameraFocus = 1;
    } else {
        this->base.cameraFocus = 2;
    }
    switch (this->base.arena) {
    case ARENA_BONUS:
        this->jingleHandle = soundControlPlaySound(&SOUND_CONTROL, 0x6D, 0);
        break;
    case ARENA_BONUS + 1:
        this->jingleHandle = soundControlPlaySound(&SOUND_CONTROL, 0x6F, 0);
        break;
    case ARENA_BONUS + 2:
        this->jingleHandle = soundControlPlaySound(&SOUND_CONTROL, 0x71, 0);
        break;
    }
}

/* Shows the bonus game's winner: YOU WIN to a human against the computer, YOU LOSE when the computer beat a human
 * (with sound 0x8009 instead of 0x8008), else P1/P2 WIN; a human winner also gets the score tally. Returns the
 * tally, or the message for a computer winner. */
Entity *bonusShowWinner(Fight *fight, s32 side) {
    s32 otherComputer = GAME_STATE.fighters[side ^ 1].computer;
    s32 computer = GAME_STATE.fighters[side].computer;
    s32 kind;
    Entity *entity;

    if (!computer && otherComputer) {
        kind = BATTLE_MESSAGE_YOU_WIN;
        soundControlPlaySound(&SOUND_CONTROL, 0x8008, 0);
    } else if (computer && !otherComputer) {
        kind = BATTLE_MESSAGE_YOU_LOSE;
        soundControlPlaySound(&SOUND_CONTROL, 0x8009, 0);
    } else {
        kind = BATTLE_MESSAGE_P1_WIN + side;
        soundControlPlaySound(&SOUND_CONTROL, 0x8008, 0);
    }
    entity = BattleMessage_init(entityOperatorNew(0x59C), kind, 0);
    Fight_addEntity(fight, entity);
    if (!computer) {
        entity = ScoreTally_init(entityOperatorNew(0x64), fight, side);
        Fight_addEntity(fight, entity);
    }
    return entity;
}

/* by character: the clip BonusFight_holdFighter plays (5 for every one) */
const s16 D_8006DF5C[] = {
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
};

/* Holds the side's fighter where it stands (BonusFight_tick keeps it at holdPos until the clip ends) and plays its
 * character's clip of D_8006DF5C once. */
void BonusFight_holdFighter(BonusFight *this, u16 side) {
    Fighter *fighters[2];
    s32 character;

    fighters[0] = Fight_getFighter(&this->base, 0);
    fighters[1] = Fight_getFighter(&this->base, 1);
    character = Fighter_getCharacter(fighters[side]);
    /* holdPos is a VECTOR; the position fills its first three words */
    Fighter_getPosition(fighters[side], (Vec3 *)&this->holdPos[side]);
    Fighter_playActionClip(fighters[side], D_8006DF5C[character], 0, 0, -1);
    this->holding[side] = 1;
}

/* Ends the bonus game in a draw, as Fight_playDraw without its wait: plays sounds 0x8009 and 0x42, runs
 * Fighter_requestEndPose on both sides' fighters, shows the DRAW GAME message and keeps its handle, freezes the
 * fighters, holds the clock and sets the result. */
void BonusFight_endInDraw(BonusFight *this) {
    Fighter *fighter0;
    Fighter *fighter1;

    soundControlPlaySound(&SOUND_CONTROL, 0x8009, 0);
    soundControlPlaySound(&SOUND_CONTROL, 0x42, 0);
    fighter0 = Fight_getFighter(&this->base, 0);
    fighter1 = Fight_getFighter(&this->base, 1);
    Fighter_requestEndPose(fighter0);
    Fighter_requestEndPose(fighter1);
    this->messageHandle = entityGetHandle(
        Fight_addEntity(&this->base, BattleMessage_init(entityOperatorNew(0x59C), BATTLE_MESSAGE_DRAW_GAME, 0)));
    Fight_freezeFighters(&this->base);
    Fight_holdClock(&this->base);
    this->result = BONUS_RESULT_DRAW;
}

/* Sets the side's next mark and counts it (st07). */
void BonusFight_addMark(BonusFight *this, s16 side) {
    this->marks[side][this->markCounts[side]] = 1;
    this->markCounts[side]++;
}

/* Adds points plus the fighter's side's bonus score to the fighter's score (Fighter_addScore); nothing calls it. */
void BonusFight_addFighterScore(BonusFight *this, Fighter *fighter, u16 points) {
    Fighter_addScore(fighter, this->scores[(u16)Fighter_getSide(fighter)] + points);
}

BonusHud *BonusGauges_init(BonusHud *this, Fight *fight);
BonusHud *RaceGauges_init(BonusHud *this, Fight *fight);
BonusMarks *BonusMarks_init(BonusMarks *this, Fight *fight);
BonusBoard *BonusScoreBoard_init(BonusBoard *this, Fight *owner);
BonusBoard *RaceCountBoard_init(BonusBoard *this, Fight *owner);

/* Clears both sides' gauges, marks and scores, then adds the HUD entities of the mode, the bonus game (the arena
 * less ARENA_BONUS): st07's BonusGauges and BonusMarks, st08's RaceGauges and RaceCountBoard, st09's BonusGauges and
 * BonusScoreBoard. */
void BonusFight_spawnModeHud(BonusFight *this, s32 mode) {
    Entity *entity;
    s32 side;
    s32 i;

    for (side = 0; side < 2; side++) {
        this->gauges[side] = 0;
        this->markCounts[side] = 0;
        this->scores[side] = 0;
    }
    for (side = 0; side < 2; side++) {
        for (i = 0; i < 10; i++) {
            this->marks[side][i] = 0;
        }
    }
    switch (mode) {
    case BONUS_GAME_BASKETBALL:
        entity = NEW_ENTITY(0x1C, BonusGauges_init, &this->base);
        if (entity != NULL) {
            Fight_addEntity(&this->base, entity);
        }
        entity = NEW_ENTITY(0x20, BonusMarks_init, &this->base);
        if (entity != NULL) {
            Fight_addEntity(&this->base, entity);
        }
        break;
    case BONUS_GAME_EVOLUTION_RACE:
        entity = NEW_ENTITY(0x1C, RaceGauges_init, &this->base);
        if (entity != NULL) {
            Fight_addEntity(&this->base, entity);
        }
        entity = NEW_ENTITY(0x70, RaceCountBoard_init, &this->base);
        if (entity != NULL) {
            Fight_addEntity(&this->base, entity);
        }
        break;
    case BONUS_GAME_TARGET:
        entity = NEW_ENTITY(0x1C, BonusGauges_init, &this->base);
        if (entity != NULL) {
            Fight_addEntity(&this->base, entity);
        }
        entity = NEW_ENTITY(0x70, BonusScoreBoard_init, &this->base);
        if (entity != NULL) {
            Fight_addEntity(&this->base, entity);
        }
        break;
    }
}

BonusHud *BonusTimer_init(BonusHud *this, Fight *fight);

/* Adds the bonus game's timer (BonusTimer) to the fight, when it was allocated. */
void BonusFight_spawnTimer(Fight *this) {
    Entity *entity = NEW_ENTITY(0x1C, BonusTimer_init, this);

    if (entity != NULL) {
        Fight_addEntity(this, entity);
    }
}

/* A node's turn: about x, then about z (BonusFight_animateNodes), by its kind (BonusFight_initNodes). */
typedef struct BonusFightNodeTurn {
    /* 0x0 */ s32 angleX;
    /* 0x4 */ s32 unk4;
    /* 0x8 */ s32 angleZ;
    /* 0xC */ s32 unkC;
} BonusFightNodeTurn;

/* The nodes' part of BonusFight.unkDAC: where each one is, where it starts and how it turns. */
typedef struct BonusFightNodes {
    /* 0x000 */ u8 unk000[0xD38];
    /* 0xD38 */ s32 nodes[8];
    /* 0xD58 */ u8 unkD58[0xDA8 - 0xD58];
    /* 0xDA8 */ MeshScene *meshScene;
    /* 0xDAC */ VECTOR places[8];
    /* 0xE2C */ VECTOR starts[8];
    /* 0xEAC */ BonusFightNodeTurn turns[8];
} BonusFightNodes;

/* Sets up the round's 8 nodes: keeps each one's place from its mesh scene matrix (meshSceneGetLocalMatrix), gives
 * some a random turn (Fight_random, by node), and adds the ring entity of D_8006E014 as a stage entity. */
/* copy32BytesLocal into a local, the destination's pointer declared before the source's: the declaration order
 * gives BonusFight_initNodes the game's destination in $t0 and the offset in $a3. */
#define copyMatrixLocal(dst, src) \
    ({ \
        long w0_, w1_, w2_, w3_; \
        long *dst_ = (long *)(dst); \
        long *src_ = (long *)(src); \
        __asm__ volatile("lw %0, 0(%4); lw %1, 4(%4); lw %2, 8(%4); lw %3, 12(%4)" \
                         : "=&r"(w0_), "=&r"(w1_), "=&r"(w2_), "=&r"(w3_) \
                         : "r"(src_)); \
        __asm__ volatile("sw %0, 0(%5); sw %1, 4(%5); sw %2, 8(%5); sw %3, 12(%5); " \
                         "lw %0, 16(%4); lw %1, 20(%4); lw %2, 24(%4); lw %3, 28(%4); " \
                         "sw %0, 16(%5); sw %1, 20(%5); sw %2, 24(%5); sw %3, 28(%5)" \
                         : \
                         : "r"(w0_), "r"(w1_), "r"(w2_), "r"(w3_), "r"(src_), "r"(dst_)); \
    })

static inline void clearTurn(BonusFightNodeTurn *turn) {
    turn->angleX = 0;
    turn->unk4 = 0;
    turn->angleZ = 0;
    turn->unkC = 0;
}

void BonusFight_initNodes(BonusFight *this) {
    BonusFightNodes *nodes = (BonusFightNodes *)this;
    Entity *entity;
    s32 i;

    for (i = 0; i < 8; i++) {
        MATRIX m;
        s32 x, y, z;
        s32 offset;

        copyMatrixLocal(&m, meshSceneGetLocalMatrix(this->meshScene, this->nodes[i]));
        offset = i * 16;
        x = m.t[0];
        y = m.t[1];
        z = m.t[2];
        nodes->places[i].vx = x;
        nodes->starts[i].vx = x;
        nodes->places[i].vy = y;
        nodes->starts[i].vy = y;
        nodes->places[i].vz = z;
        nodes->starts[i].vz = z;
        {
            clearTurn((BonusFightNodeTurn *)(offset + (u32)this + 0xEAC));

            switch (i) {
            case 0:
            case 1:
            case 7:
                nodes->turns[i].angleZ = Fight_random(this);
                break;
            case 3:
            case 4:
            case 5:
            case 6:
                nodes->turns[i].angleZ = Fight_random(this);
                nodes->turns[i].angleX = Fight_random(this);
                break;
            }
        }
    }
    entity = NEW_ENTITY(0xE0, func_800D2E98, this, 2);
    if (entity != NULL) {
        Fight_addStageEntity(this, entity);
    }
}

/* Turns the 8 nodes a step each frame, through their mesh scene matrices (meshSceneSetLocalMatrix).
 * The match depends on copy32BytesLocal for the copy of the node's matrix (the game's four loads then four stores,
 * which gcc 2.95.2 never emits from a struct assignment) and on each turn counted up in place before it is read
 * into the angle (the other way round gives the loaded value $v1 and the address $v0). */
void BonusFight_animateNodes(BonusFight *this) {
    BonusFightNodes *nodes = (BonusFightNodes *)this;
    s32 i;

    for (i = 0; i < 8; i++) {
        MatrixWords m;
        s32 angle;

        copy32BytesLocal(&m, meshSceneGetLocalMatrix(this->meshScene, this->nodes[i]));
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        switch (i) {
        case 0:
        case 1:
        case 7:
            nodes->turns[i].angleZ += 0x10;
            angle = nodes->turns[i].angleZ;
            matrixRotateZ(&m.m, angle);
            m.m.t[0] = nodes->starts[i].vx;
            m.m.t[1] = nodes->starts[i].vy;
            m.m.t[2] = nodes->starts[i].vz;
            break;
        case 2:
            nodes->turns[i].angleZ += 8;
            angle = nodes->turns[i].angleZ;
            matrixRotateZ(&m.m, angle);
            m.m.t[0] = nodes->starts[i].vx;
            m.m.t[1] = nodes->starts[i].vy;
            m.m.t[2] = nodes->starts[i].vz;
            break;
        case 3:
        case 4:
        case 5:
        case 6:
            nodes->turns[i].angleZ += 0x10;
            nodes->turns[i].angleX += 0x10;
            matrixRotateZ(&m.m, nodes->turns[i].angleZ);
            matrixRotateX(&m.m, nodes->turns[i].angleX);
            m.m.t[0] = nodes->starts[i].vx;
            m.m.t[1] = nodes->starts[i].vy;
            m.m.t[2] = nodes->starts[i].vz;
            break;
        }
        meshSceneSetLocalMatrix(this->meshScene, &m.m, this->nodes[i]);
    }
}

/* Constructs the gauges of modes 0 and 2 for the fight. */
BonusHud *BonusGauges_init(BonusHud *this, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &BONUS_GAUGES_VTABLE.entries;
    this->fight = fight;
    return this;
}

/* Destroys the gauges of modes 0 and 2. */
void BonusGauges_destroy(Entity *this, s32 flags) {
    this->vtable = &BONUS_GAUGES_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The fight a bonus HUD of BonusFight_spawnModeHud was made for. */
static inline BonusFight *modeHudOwner(BonusHud *this) {
    return (BonusFight *)this->fight;
}

/* Draws the gauges of modes 0 and 2 (st07, st09) unless hudHidden: each side's frame (side 0's mirrored), its bar
 * out to gauges[side] over gaugeMax (120 wide when full, semi-transparent, redder as it fills) and a
 * semi-transparent grey band behind both (draw mode 0x45). */
void BonusGauges_draw(BonusHud *this, Camera *camera) {
    BonusFight *fight = modeHudOwner(this);
    u_long *ot;
    POLY_FT4 *poly;
    TILE *tile;
    DR_MODE *mode;
    s16 bar0;
    s16 bar1;
    s32 red; /* one variable for both bars: the match depends on it (set twice, so global-allocated) */

    if (fight->hudHidden) {
        return;
    }
    ot = camera->ot.slots;
    bar0 = (fight->gauges[0] << 6) / fight->gaugeMax * 15 >> 3;
    bar1 = (fight->gauges[1] << 6) / fight->gaugeMax * 15 >> 3;
    poly = allocPolyFT4();
    setXYWH(poly, 0x10, 0xC3, 0x90, 0x21);
    setUV4(poly, 0x90, 0x80, 0, 0x80, 0x90, 0xA1, 0, 0xA1);
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->tpage = 0xA;
    poly->clut = 0x3EA8;
    AddPrim(ot, poly);
    poly = allocPolyFT4();
    setXYWH(poly, 0xA0, 0xC3, 0x90, 0x21);
    setUVWH(poly, 0, 0x80, 0x90, 0x21);
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->tpage = 0xA;
    poly->clut = 0x3EA8;
    AddPrim(ot, poly);
    poly = allocPolyFT4();
    setXY4(poly, 0x87, 0xC3, 0x87 - bar0, 0xC3, 0x87, 0xE4, 0x87 - bar0, 0xE4);
    setUV4(poly, 0x88, 0x80, 0x88 - bar0, 0x80, 0x88, 0xA1, 0x88 - bar0, 0xA1);
    red = (bar0 << 11) / 120 >> 4;
    setRGB0(poly, red, 0x40, 0x60);
    poly->tpage = 0x2A;
    poly->clut = 0x3EE8;
    setSemiTrans(poly, 1);
    AddPrim(ot, poly);
    poly = allocPolyFT4();
    setXY4(poly, 0xBA, 0xC3, 0xBA + bar1, 0xC3, 0xBA, 0xE4, 0xBA + bar1, 0xE4);
    setUV4(poly, 0x88, 0x80, 0x88 - bar1, 0x80, 0x88, 0xA1, 0x88 - bar1, 0xA1);
    red = (bar1 << 11) / 120 >> 4;
    setRGB0(poly, red, 0x40, 0x60);
    poly->tpage = 0x2A;
    poly->clut = 0x3EE8;
    setSemiTrans(poly, 1);
    AddPrim(ot, poly);
    mode = allocDrMode(0x45, NULL);
    tile = allocTile();
    setRGB0(tile, 0x60, 0x60, 0x60);
    setXY0(tile, 0x14, 0xCB);
    setWH(tile, 0x94, 0x11);
    setSemiTrans(tile, 1);
    AddPrim(ot, tile);
    tile = allocTile();
    setRGB0(tile, 0x60, 0x60, 0x60);
    setXY0(tile, 0x9F, 0xCB);
    setWH(tile, 0x8E, 0x11);
    setSemiTrans(tile, 1);
    AddPrim(ot, tile);
    AddPrim(ot, mode);
}

/* Constructs the evolution race's gauges for the fight. */
BonusHud *RaceGauges_init(BonusHud *this, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &RACE_GAUGES_VTABLE.entries;
    this->fight = fight;
    return this;
}

/* Destroys the evolution race's gauges. */
void RaceGauges_destroy(Entity *this, s32 flags) {
    this->vtable = &RACE_GAUGES_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Draws the evolution race's (mode 1, st08) gauges unless hudHidden: each side's frame (side 1's mirrored), a
 * cover over the part its count has not filled yet (0x74 wide at 0, none at countMax) and a semi-transparent grey
 * band behind both (draw mode 0x45). */
void RaceGauges_draw(BonusHud *this, Camera *camera) {
    BonusFight *fight = modeHudOwner(this);
    u_long *ot;
    POLY_FT4 *poly;
    TILE *tile;
    DR_MODE *mode;
    s16 empty0;
    s16 empty1;

    if (fight->hudHidden) {
        return;
    }
    ot = camera->ot.slots;
    empty0 = 0x74 - ((fight->counts[0] << 6) / fight->countMax * 29 >> 4);
    empty1 = 0x74 - ((fight->counts[1] << 6) / fight->countMax * 29 >> 4);
    poly = allocPolyFT4();
    setXYWH(poly, 0x12, 0xC3, 0x8E, 0x21);
    setUVWH(poly, 0, 0x40, 0x8F, 0x21);
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->tpage = 0xB;
    poly->clut = 0x3FAF;
    AddPrim(ot, poly);
    poly = allocPolyFT4();
    setXYWH(poly, 0x9F, 0xC3, 0x8E, 0x21);
    setUV4(poly, 0x8F, 0x40, 0, 0x40, 0x8F, 0x61, 0, 0x61);
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->tpage = 0xB;
    poly->clut = 0x3FAF;
    AddPrim(ot, poly);
    poly = allocPolyFT4();
    setXY4(poly, 0x8C, 0xC3, 0x8C - empty0, 0xC3, 0x8C, 0xE4, 0x8C - empty0, 0xE4);
    setUV4(poly, 0x7A, 0x40, 0x7A - empty0, 0x40, 0x7A, 0x61, 0x7A - empty0, 0x61);
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->tpage = 0xB;
    poly->clut = 0x3FEF;
    AddPrim(ot, poly);
    poly = allocPolyFT4();
    setXY4(poly, 0xB4, 0xC3, 0xB4 + empty1, 0xC3, 0xB4, 0xE4, 0xB4 + empty1, 0xE4);
    setUV4(poly, 0x79, 0x40, 0x79 - empty1, 0x40, 0x79, 0x61, 0x79 - empty1, 0x61);
    setRGB0(poly, 0x80, 0x80, 0x80);
    poly->tpage = 0xB;
    poly->clut = 0x3FEF;
    AddPrim(ot, poly);
    mode = allocDrMode(0x45, NULL);
    tile = allocTile();
    setRGB0(tile, 0x60, 0x60, 0x60);
    setXY0(tile, 0x16, 0xCB);
    setWH(tile, 0x8A, 0x11);
    setSemiTrans(tile, 1);
    AddPrim(ot, tile);
    tile = allocTile();
    setRGB0(tile, 0x60, 0x60, 0x60);
    setXY0(tile, 0xA0, 0xCB);
    setWH(tile, 0x8A, 0x11);
    setSemiTrans(tile, 1);
    AddPrim(ot, tile);
    AddPrim(ot, mode);
}

/* Constructs mode 0's marks board for the fight. */
BonusMarks *BonusMarks_init(BonusMarks *this, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &BONUS_MARKS_VTABLE.entries;
    this->fight = fight;
    this->frames = 0;
    return this;
}

/* Destroys the marks board. */
void BonusMarks_destroy(Entity *this, s32 flags) {
    this->vtable = &BONUS_MARKS_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The marks board's tick: counts its frames. */
void BonusMarks_tick(BonusMarks *this) {
    this->frames++;
}

/* The owner of the marks board, as the BonusFight it is (the constructor takes a Fight). */
static inline BonusFight *marksOwner(BonusMarks *this) {
    return (BonusFight *)this->fight;
}

/* Draws mode 0's (st07) marks board: for each of a side's ten marks still unset, a 16 x 16 frame (the picture at
 * (0, 0x40) of texture page 10, semi-transparent), in two rows of five under the side's gauge: side 0's from the
 * left, side 1's from the right and mirrored. The match depends on left, the picture's left u, held in a variable
 * (the game keeps 0 in a register) and on the frame written out in both branches (an inline draws it otherwise). */
void BonusMarks_draw(BonusMarks *this, Camera *camera) {
    u_long *ot = camera->ot.head;
    u8 left = 0;
    POLY_FT4 *poly;
    s16 x;
    s16 y;
    s32 i;

    for (i = 0; i < 10; i++) {
        if (marksOwner(this)->marks[0][i] == 0) {
            if (i < 5) {
                x = 0x1B + i * 16;
                y = 0xA8;
            } else {
                x = 0x2B + (i - 5) * 16;
                y = 0xBA;
            }
            poly = allocPolyFT4();
            setXY4(poly, x, y, x + 15, y, x, y + 15, x + 15, y + 15);
            setUV4(poly, left, 0x40, 0x1F, 0x40, left, 0x5F, 0x1F, 0x5F);
            setRGB0(poly, 0x80, 0x80, 0x80);
            poly->tpage = 0xA;
            poly->clut = 0x3F68;
            setSemiTrans(poly, 1);
            AddPrim(ot, poly);
        }
        if (marksOwner(this)->marks[1][i] == 0) {
            if (i < 5) {
                x = 0x11B - i * 16;
                y = 0xA8;
            } else {
                x = 0x10B - (i - 5) * 16;
                y = 0xBA;
            }
            poly = allocPolyFT4();
            setXY4(poly, x, y, x + 15, y, x, y + 15, x + 15, y + 15);
            setUV4(poly, 0x1F, 0x40, left, 0x40, 0x1F, 0x5F, left, 0x5F);
            setRGB0(poly, 0x80, 0x80, 0x80);
            poly->tpage = 0xA;
            poly->clut = 0x3F68;
            setSemiTrans(poly, 1);
            AddPrim(ot, poly);
        }
    }
}

/* Constructs mode 2's (st09) score board for owner: copies the 16-color palettes at x 640, y 245 and 244 of VRAM. */
BonusBoard *BonusScoreBoard_init(BonusBoard *this, Fight *owner) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &BONUS_SCORE_BOARD_VTABLE.entries;
    this->owner = owner;
    this->frame = 0;
    this->clutRects[0].x = 0x280;
    this->clutRects[0].y = 0xF5;
    this->clutRects[0].w = 0x10;
    this->clutRects[0].h = 1;
    StoreImage(&this->clutRects[0], (u_long *)this->cluts[0]);
    this->clutRects[1].x = 0x280;
    this->clutRects[1].y = 0xF4;
    this->clutRects[1].w = 0x10;
    this->clutRects[1].h = 1;
    StoreImage(&this->clutRects[1], (u_long *)this->cluts[1]);
    return this;
}

/* Destroys the score board. */
void BonusScoreBoard_destroy(Entity *this, s32 flags) {
    this->vtable = &BONUS_SCORE_BOARD_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The owner of a board, as the BonusFight it is (game_classes.h types it Fight). */
static inline BonusFight *paletteOwner(BonusBoard *this) {
    return (BonusFight *)this->owner;
}

/* A TextPrinter's func_80032900, inlined as the game has it (its virtual table read from the printer), like
 * TEXT_SET_COLOR. */
#define TEXT_SET_UNK18(printer, value) \
    (printer).printer.vtable->unk18.func((u8 *)&(printer) + (printer).printer.vtable->unk18.delta, value)

/* "%06d", the score board's format */
const char STR_FORMAT_6D[] = "%06d";

/* Draws mode 2's (st09) score board: unless the HUD is hidden, prints the two sides' scores (shadowed); once it is
 * hidden, pulses entries 7 and 8 of the leading side's palette; then draws two 120 by 24 sprites of the
 * palettes. */
void BonusScoreBoard_draw(BonusBoard *this, Camera *camera) {
    TextPrinter printer;
    u_long *ot;
    u32 level, green, blue; /* a grey pulsing with the counter at 0x68: red, green and blue */
    u32 color, brightColor;
    DR_TPAGE *tpage;
    SPRT *sprt;
    Printer *base; /* the printer for its destructor */

    if (paletteOwner(this)->hudHidden != 0) {
        return;
    }
    ot = camera->ot.slots;
    textPrinterInit(&printer, ot);
    TEXT_SET_COLOR(printer, 0x6060FF);
    TEXT_SET_UNK18(printer, 16);
    TEXT_SET_COLOR(printer, 0x606080);
    printer.printer.x = 77;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_6D, paletteOwner(this)->scores[0]);
    printer.printer.x = 236;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_6D, paletteOwner(this)->scores[1]);
    TEXT_SET_COLOR(printer, 0x80);
    printer.printer.x = 78;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_6D, paletteOwner(this)->scores[0]);
    printer.printer.x = 237;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_6D, paletteOwner(this)->scores[1]);

    level = (u8)((COS_SIN_TABLE[((u16)this->frame << 7) & 0xFFF].sin >> 9) + 23);
    green = level >> 1;
    blue = level >> 2;
    color = level | (green << 5) | (blue << 10);
    brightColor = level | ((green + 4) << 5) | ((blue + 4) << 10);
    if (paletteOwner(this)->hudHidden != 0) {
        /* The match depends on the operand order of both compares (scores[0] loads first, then scores[1]). */
        if (paletteOwner(this)->scores[0] > paletteOwner(this)->scores[1]) {
            this->cluts[0][7] = color;
            this->cluts[0][8] = brightColor;
            LoadImage(&this->clutRects[0], (u_long *)this->cluts[0]);
        }
        if (paletteOwner(this)->scores[1] > paletteOwner(this)->scores[0]) {
            this->cluts[1][7] = color;
            this->cluts[1][8] = brightColor;
            LoadImage(&this->clutRects[1], (u_long *)this->cluts[1]);
        }
    }

    tpage = allocDrTpage(10);
    sprt = allocSprt();
    sprt->r0 = 0x80;
    sprt->g0 = 0x80;
    sprt->b0 = 0x80;
    sprt->x0 = 20;
    sprt->y0 = 16;
    sprt->u0 = 0x50;
    sprt->v0 = 0;
    sprt->clut = 0x3D68;
    sprt->w = 120;
    sprt->h = 24;
    setSemiTrans(sprt, 1);
    AddPrim(ot, sprt);
    sprt = allocSprt();
    sprt->r0 = 0x80;
    sprt->g0 = 0x80;
    sprt->b0 = 0x80;
    sprt->x0 = 180;
    sprt->y0 = 16;
    sprt->u0 = 0x50;
    sprt->v0 = 0;
    sprt->clut = 0x3D28;
    sprt->w = 120;
    sprt->h = 24;
    setSemiTrans(sprt, 1);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    this->frame++;
    /* The match depends on the destructor taking the printer through a variable set here: gcse then reuses
     * the first &printer in a second register (fp), as g++ passes a local's address to its destructor. */
    base = &printer.printer;
    printerDestroy(base, DESTROY_BASES);
}

/* Constructs mode 1's (st08) count board for owner: copies the 16-color palettes at x 640, y 250 and 248 of VRAM. */
BonusBoard *RaceCountBoard_init(BonusBoard *this, Fight *owner) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &RACE_COUNT_BOARD_VTABLE.entries;
    this->owner = owner;
    this->frame = 0;
    this->clutRects[0].x = 0x280;
    this->clutRects[0].y = 0xFA;
    this->clutRects[0].w = 0x10;
    this->clutRects[0].h = 1;
    StoreImage(&this->clutRects[0], (u_long *)this->cluts[0]);
    this->clutRects[1].x = 0x280;
    this->clutRects[1].y = 0xF8;
    this->clutRects[1].w = 0x10;
    this->clutRects[1].h = 1;
    StoreImage(&this->clutRects[1], (u_long *)this->cluts[1]);
    return this;
}

/* Destroys the count board. */
void RaceCountBoard_destroy(Entity *this, s32 flags) {
    this->vtable = &RACE_COUNT_BOARD_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* "%03d", the count board's format */
const char STR_FORMAT_3D[] = "%03d";

/* Draws mode 1's (st08) count board: unless the HUD is hidden, prints the two sides' counts (shadowed), pulses
 * entries 7 and 8 of the palette of a side whose count is 0, and draws two 96 by 24 sprites of the palettes. */
void RaceCountBoard_draw(BonusBoard *this, Camera *camera) {
    TextPrinter printer;
    u_long *ot;
    u32 level, green, blue; /* a grey pulsing with the counter at 0x68: red, green and blue */
    u32 color, brightColor;
    DR_TPAGE *tpage;
    SPRT *sprt;
    Printer *base; /* the printer for its destructor */

    if (paletteOwner(this)->hudHidden != 0) {
        return;
    }
    ot = camera->ot.head;
    textPrinterInit(&printer, ot);
    TEXT_SET_COLOR(printer, 0x6060FF);
    TEXT_SET_UNK18(printer, 16);
    TEXT_SET_COLOR(printer, 0x606080);
    printer.printer.x = 90;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_3D, paletteOwner(this)->counts[0]);
    printer.printer.x = 250;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_3D, paletteOwner(this)->counts[1]);
    TEXT_SET_COLOR(printer, 0x80);
    printer.printer.x = 89;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_3D, paletteOwner(this)->counts[0]);
    printer.printer.x = 249;
    printer.printer.y = 20;
    printerPrint(&printer.printer, STR_FORMAT_3D, paletteOwner(this)->counts[1]);

    /* The match depends on green and blue in their own variables (the bright color adds 4 to each). */
    level = (u8)((COS_SIN_TABLE[((u16)this->frame << 7) & 0xFFF].sin >> 9) + 23);
    green = level >> 1;
    blue = level >> 2;
    color = level | (green << 5) | (blue << 10);
    brightColor = level | ((green + 4) << 5) | ((blue + 4) << 10);
    if (paletteOwner(this)->counts[0] == 0) {
        this->cluts[0][7] = color;
        this->cluts[0][8] = brightColor;
        LoadImage(&this->clutRects[0], (u_long *)this->cluts[0]);
    }
    if (paletteOwner(this)->counts[1] == 0) {
        this->cluts[1][7] = color;
        this->cluts[1][8] = brightColor;
        LoadImage(&this->clutRects[1], (u_long *)this->cluts[1]);
    }

    tpage = allocDrTpage(10);
    /* The match depends on this field order, which sets the sprite registers. */
    sprt = allocSprt();
    sprt->r0 = 0x80;
    sprt->g0 = 0x80;
    sprt->b0 = 0x80;
    sprt->x0 = 32;
    sprt->y0 = 16;
    sprt->u0 = 0x50;
    sprt->v0 = 0;
    sprt->clut = 0x3EA8;
    sprt->w = 96;
    sprt->h = 24;
    setSemiTrans(sprt, 1);
    AddPrim(ot, sprt);
    sprt = allocSprt();
    sprt->r0 = 0x80;
    sprt->g0 = 0x80;
    sprt->b0 = 0x80;
    sprt->x0 = 192;
    sprt->y0 = 16;
    sprt->u0 = 0x50;
    sprt->v0 = 0;
    sprt->clut = 0x3E28;
    sprt->w = 96;
    sprt->h = 24;
    setSemiTrans(sprt, 1);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    this->frame++;
    base = &printer.printer; /* as in BonusScoreBoard_draw */
    printerDestroy(base, DESTROY_BASES);
}

/* Constructs the bonus game's timer, which prints the fight's seconds left. */
BonusHud *BonusTimer_init(BonusHud *this, Fight *fight) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &BONUS_TIMER_VTABLE.entries;
    this->fight = fight;
    return this;
}

/* Destroys the bonus game's timer. */
void BonusTimer_destroy(Entity *this, s32 flags) {
    this->vtable = &BONUS_TIMER_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Draws the bonus game's seconds left (timeLeft / 30, 0 to 99) printed "%02d" as two 12x16 digits of the HUD
 * texture's row at v 0x58, from (148, 203); nothing while the bonus HUD is hidden. */
void BonusTimer_draw(BonusHud *this, Camera *camera) {
    u8 text[8];
    BonusFight *fight = (BonusFight *)this->fight;
    u_long *ot;
    DR_TPAGE *mode;
    s32 seconds;
    s32 x;
    s32 i;

    if (fight->hudHidden) {
        return;
    }
    ot = camera->ot.slots;
    seconds = fight->base.timeLeft / 30;
    x = 148;
    if (seconds > 99) {
        seconds = 99;
    }
    if (seconds < 0) {
        seconds = 0;
    }
    sprintf((char *)text, "%02d", seconds);
    mode = allocDrTpage(15);
    for (i = 0; i < 2; i++) {
        s32 u = (text[i] - '0') * 12;
        SPRT *sprt = allocSprt();

        sprt->r0 = 0x80;
        sprt->g0 = 0x80;
        sprt->b0 = 0x80;
        sprt->x0 = x;
        sprt->y0 = 203;
        sprt->u0 = u;
        sprt->v0 = 0x58;
        sprt->clut = getClut(0x3C0, 0x7B);
        sprt->w = 12;
        sprt->h = 16;
        AddPrim(ot, sprt);
        x += 12;
    }
    AddPrim(ot, mode);
}

/* Puts a piece at (x, y) on the z = 0 plane. */
static inline void placePiece(VECTOR *position, s32 x, s32 y) {
    position->vx = x;
    position->vy = y;
    position->vz = 0;
}

/* Constructs the confetti for scene at origin: 128 pieces at the top (0x400 above the ground, at origin's x) with
 * a random angle, color (0-3) and fall (x and z 0-6, y 8-23 a frame); then the shape's corners. The match depends
 * on the origin read before its stores, on the start height in a local set with i (the game keeps it in a saved
 * register across the loop's calls; a literal is not hoisted), and on each triangle's z cleared in one chained
 * assignment (stored last to first). */
Confetti *Confetti_init(Confetti *this, Fight *scene, Vec3 *origin) {
    s32 x;
    s32 y;
    s32 z;
    s32 top; /* where the pieces start */
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &CONFETTI_VTABLE.entries;
    this->scene = scene;
    x = origin->vx;
    y = origin->vy;
    z = origin->vz;
    this->origin.vx = x;
    this->origin.vy = y;
    this->origin.vz = z;
    for (i = 0, top = -0x400; i < 128; i++) {
        this->angles[i] = Fight_random(this->scene);
        this->colors[i] = Fight_random(this->scene) & 3;
        placePiece(&this->positions[i], origin->vx, top);
        this->velocities[i].vx = (s32)Fight_random(this->scene) % 7;
        this->velocities[i].vy = (Fight_random(this->scene) & 0xF) + 8;
        this->velocities[i].vz = (s32)Fight_random(this->scene) % 7;
    }
    this->shape[0].vx = 0;
    this->shape[0].vy = -0x20;
    this->shape[1].vx = -0x20;
    this->shape[1].vy = 0x20;
    this->shape[2].vx = 0x20;
    this->shape[2].vy = 0x20;
    this->shape[0].vz = this->shape[1].vz = this->shape[2].vz = 0;
    this->shape[3].vx = 0;
    this->shape[3].vy = 0;
    this->shape[4].vx = -0x100;
    this->shape[4].vy = 0x400;
    this->shape[5].vx = 0x100;
    this->shape[5].vy = 0x400;
    this->shape[3].vz = this->shape[4].vz = this->shape[5].vz = 0;
    return this;
}

/* Destroys the confetti. */
void Confetti_destroy(Entity *this, s32 flags) {
    this->vtable = &CONFETTI_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The confetti's tick: every piece falls by its velocity and starts again at the top (0x400 above the ground, at
 * the winner's x) once it passes the ground, and turns by 0x40. */
void Confetti_tick(Confetti *this) {
    s32 i;

    for (i = 0; i < 128; i++) {
        VECTOR *position = &this->positions[i];
        /* The match depends on the position read into locals before the velocity is added (all loads first). */
        s32 x = position->vx;
        s32 y = position->vy;
        s32 z = position->vz;

        x += this->velocities[i].vx;
        y += this->velocities[i].vy;
        z += this->velocities[i].vz;

        position->vx = x;
        position->vy = y;
        position->vz = z;
        if (y > 0) {
            position->vx = this->origin.vx;
            position->vy = -0x400;
            position->vz = 0;
        }
        this->angles[i] += 0x40;
    }
}

/* the confetti's four colors */
const u32 D_8006DFE4[4] = { 0x00FF80FF, 0x0080FFFF, 0x008080FF, 0x00FFFF80 };

/* A flat triangle: its flags, the three corners it projects and its color. */
typedef struct PolyF3Shape {
    /* 0x00 */ u32 flags;
    /* 0x04 */ SVECTOR *corners[3];
    /* 0x10 */ u32 color;
} PolyF3Shape;

/* Sets a matrix's translation t to v. */
static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* The confetti's draw: each of the 128 pieces is a triangle turned about z then x by its angle (twice for x),
 * placed at its position and colored from the four-color palette; after them the ground triangle under the
 * winner. mat is set to &m.m again before the after-loop setModelMatrix: the extra move gives the four spilled
 * base addresses the slots the game uses. */
void Confetti_draw(Confetti *this, Camera *camera) {
    MatrixWords m;
    u32 palette[4] = { D_8006DFE4[0], D_8006DFE4[1], D_8006DFE4[2], D_8006DFE4[3] };
    PolyF3Shape shape;
    PolyG3Shape ground;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 i;
    MATRIX *mat;

    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    shape.flags = 0;
    shape.corners[0] = &this->shape[0];
    shape.corners[1] = &this->shape[1];
    shape.corners[2] = &this->shape[2];
    for (i = 0; i < 128; i++) {
        mat = &m.m;
        shape.color = palette[this->colors[i]];
        m.words[0] = 0x1000;
        m.words[1] = 0;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        m.words[5] = 0;
        m.words[6] = 0;
        m.words[7] = 0;
        matrixRotateZ(mat, this->angles[i]);
        matrixRotateX(mat, this->angles[i] * 2);
        setTranslation(m.m.t, (Vec3 *)&this->positions[i]);
        setModelMatrixAndLights(mat);
        packet = buildPolyF3(&shape, packet, ot, zShift);
    }
    ground.corners[0] = &this->shape[3];
    ground.corners[1] = &this->shape[4];
    ground.corners[2] = &this->shape[5];
    ground.colors[0] = 0x80FFFF;
    ground.colors[1] = 0x808080;
    ground.colors[2] = 0x808080;
    ground.flags = 0xB;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    setTranslation(m.m.t, &this->origin);
    mat = &m.m;
    setModelMatrix(mat);
    PRIM_BUFFER_FREE = buildPolyG3(&ground, packet, ot, zShift);
}

static inline s16 getSinInline(s32 angle) {
    return COS_SIN_TABLE[angle & 0xFFF].sin;
}

/* The entity class of virtual table D_8006E014 (func_800D2E98, 0xE0 bytes, made by BonusFight_initNodes): a ring of
 * 12 points around the origin that its draw (func_800D2FE8) turns into quads. */
typedef struct Unk800D2E98 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fight *scene;
    /* 0x1C */ VECTOR points[12]; /* radius 608 (19/128 of the unit), z -64 */
    /* 0xDC */ s16 unkDC;         /* BonusFight_initNodes passes 2 */
} Unk800D2E98;

/* Constructs the ring: its 12 points at every twelfth of a turn.
 * The match depends on the sine read through getSinInline and the cosine read in place: that makes the loop 46
 * insns long, so loop.c's first pass hoists only vx's base and reduces it to a pointer of its own, and its second
 * pass folds vy into vz's (the game's two pointers, this + 0x1C and this + 0x24). */
Unk800D2E98 *func_800D2E98(Unk800D2E98 *this, Fight *scene, s32 arg2) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_8006E014.entries;
    this->scene = scene;
    this->unkDC = arg2;
    for (i = 0; i < 12; i++) {
        this->points[i].vx = getSinInline((i << 12) / 12) * 19 >> 7;
        this->points[i].vy = COS_SIN_TABLE[((i << 12) / 12) & 0xFFF].cos * 19 >> 7;
        this->points[i].vz = -64;
    }
    return this;
}

/* The destructor of the entity class of vtable D_8006E014, which func_800D2E98 installs. */
void func_800D2F8C(Entity *this, s32 flags) {
    this->vtable = &D_8006E014.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

void func_800D2FE0(void) {
}

/* the ring's four corners, as the two vectors copy32Bytes copies them */
const VECTOR D_8006DFF4[2] = {
    { -0x70040, 0, -0x7FFC0, 0 },
    { 0x78FFC0, 0, 0x780040, 0 },
};

/* Draws the ring's 12 quads: each point is turned by the node's angle, moved to the node's start and built as a
 * PolyFT4 with D_8006DFF4's corners. The match depends on reading the start's words through the node base (which
 * keeps the scene pointer live) and on the zero local used to index the matrix words. */
void func_800D2FE8(Unk800D2E98 *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    MatrixWords m;
    VECTOR position;
    VECTOR start;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 angle;
    s32 i;
    u16 index;
    int zero;
    BonusFightNodes *nodes;

    gte_loadRotTransKeepArgs(SCRATCH_VIEW_MATRIX);
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    *(VECTOR *)&corners[0] = D_8006DFF4[0];
    *(VECTOR *)&corners[2] = D_8006DFF4[1];
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = 0x40;
    UV_BYTES(shape.uv1)[0] = 0x4F;
    UV_BYTES(shape.uv2)[0] = 0x40;
    UV_BYTES(shape.uv2)[1] = 0xF;
    UV_BYTES(shape.uv3)[1] = 0xF;
    UV_BYTES(shape.uv3)[0] = 0x4F;
    shape.tpage = 0xA;
    UV_BYTES(shape.uv0)[1] = 0;
    UV_BYTES(shape.uv1)[1] = 0;
    shape.clut = 0x3F28;
    shape.flags = 8;
    nodes = (BonusFightNodes *)this->scene;
    index = (u16)this->unkDC;
    start.vx = *(s32 *)((u8 *)nodes + offsetof(BonusFightNodes, starts) + offsetof(VECTOR, vx) + index * 16);
    start.vy = *(s32 *)((u8 *)nodes + offsetof(BonusFightNodes, starts) + offsetof(VECTOR, vy) + index * 16);
    start.vz = *(s32 *)((u8 *)nodes + offsetof(BonusFightNodes, starts) + offsetof(VECTOR, vz) + index * 16);
    start.pad = *(s32 *)((u8 *)nodes + offsetof(BonusFightNodes, starts) + offsetof(VECTOR, pad) + index * 16);
    angle = nodes->turns[(u16)this->unkDC].angleZ;
    for (i = 0; i < 12; i++) {
        zero = 0;
        m.words[zero] = 0x1000;
        m.words[1] = zero;
        m.words[2] = 0x1000;
        m.words[3] = zero;
        m.words[4] = 0x1000;
        m.m.t[0] = zero;
        m.m.t[1] = 0;
        m.m.t[2] = zero;
        matrixRotateZ(&m.m, angle);
        matrixTransformVec(&m.m, &position, &this->points[i]);
        m.words[zero] = 0x1000;
        m.words[1] = zero;
        m.words[2] = 0x1000;
        m.words[3] = 0;
        m.words[4] = 0x1000;
        {
            s32 px = position.vx;
            s32 py = position.vy;
            s32 pz = position.vz;
            s32 sx = start.vx;
            s32 sy = start.vy;
            s32 sz = start.vz;

            px += sx;
            py += sy;
            pz += sz;
            position.vx = px;
            position.vy = py;
            position.vz = pz;
            m.m.t[zero] = px;
            m.m.t[1] = py;
            m.m.t[2] = pz;
        }
        setModelMatrix(&m.m);
        packet = buildPolyFT4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* Returns whether the side's fighter is held; no caller found. */
s16 BonusFight_isHolding(BonusFight *this, u16 side) {
    return this->holding[side];
}

/* Sets the side's gauge; no caller found (st09 inlines it). */
void BonusFight_setGauge(BonusFight *this, s32 side, s32 value) {
    this->gauges[side] = value;
}

/* Sets the side's count; no caller found. */
void BonusFight_setCount(BonusFight *this, s32 side, s32 value) {
    this->counts[side] = value;
}

/* Sets the gauges' maximum; nothing calls it. */
void BonusFight_setGaugeMax(BonusFight *this, s32 value) {
    this->gaugeMax = value;
}

/* Sets the counts' maximum; nothing calls it. */
void BonusFight_setCountMax(BonusFight *this, s32 value) {
    this->countMax = value;
}

const EntityVtableData D_8006E014 VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, func_800D2FE0),
        VTABLE_ENTRY(0, func_800D2FE8),
        VTABLE_ENTRY(0, func_800D2F8C),
    },
    VTABLE_END,
};

const EntityVtableData CONFETTI_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, Confetti_tick),
        VTABLE_ENTRY(0, Confetti_draw),
        VTABLE_ENTRY(0, Confetti_destroy),
    },
    VTABLE_END,
};

const EntityVtableData RACE_COUNT_BOARD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, entityTick),
        VTABLE_ENTRY(0, RaceCountBoard_draw),
        VTABLE_ENTRY(0, RaceCountBoard_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BONUS_SCORE_BOARD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, entityTick),
        VTABLE_ENTRY(0, BonusScoreBoard_draw),
        VTABLE_ENTRY(0, BonusScoreBoard_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BONUS_MARKS_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BonusMarks_tick),
        VTABLE_ENTRY(0, BonusMarks_draw),
        VTABLE_ENTRY(0, BonusMarks_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BONUS_TIMER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, entityTick),
        VTABLE_ENTRY(0, BonusTimer_draw),
        VTABLE_ENTRY(0, BonusTimer_destroy),
    },
    VTABLE_END,
};

const EntityVtableData RACE_GAUGES_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, entityTick),
        VTABLE_ENTRY(0, RaceGauges_draw),
        VTABLE_ENTRY(0, RaceGauges_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BONUS_GAUGES_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, entityTick),
        VTABLE_ENTRY(0, BonusGauges_draw),
        VTABLE_ENTRY(0, BonusGauges_destroy),
    },
    VTABLE_END,
};

const VtableEntry BONUS_FIGHT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, BonusFight_startRound),
    VTABLE_ENTRY(0, BonusFight_tick),
    VTABLE_ENTRY(0, Fight_createController),
    VTABLE_ENTRY(0, BonusFight_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, BonusFight_prepareNextRound),
    VTABLE_ENTRY(0, Fight_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, Fight_createNodeEntity),
    VTABLE_ENTRY(0, Fight_isFallen),
    VTABLE_ENTRY(0, Fight_updateCamera),
    VTABLE_ENTRY(0, BonusFight_destroy),
    VTABLE_END,
};
