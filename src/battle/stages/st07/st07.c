#include "common.h"
#include "engine/task/entity.h"
#include "battle/game.h"
#include "gte.h"
#include "battle/game_classes.h"
#include "battle/stage_objects.h"
#include "engine/game/game_state.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/sprite.h"
#include "engine/math/block_copy.h"
#include "engine/math/matrix.h"
#include "engine/math/random.h"
#include "engine/math/sin_cos.h"
#include "engine/math/vector.h"
#include "engine/system/memory.h"
#include "engine/sound/sound_control.h"

/* the constructor st07_createThrowers calls, and what that constructor calls last */
BonusThrower *BonusThrower_init(BonusThrower *this, Fight *owner, s32 side);
BonusLandingMark *BonusLandingMark_init(BonusLandingMark *this, Fight *owner, Vec3 *pos);
void BonusThrower_place(BonusThrower *this);
void BonusThrower_throw(BonusThrower *this);

/* the virtual tables the functions below install, and the data they read */
extern const EntityVtableData ST07_BOARD_VTABLE;
extern const EntityVtableData BONUS_LANDING_MARK_VTABLE;
extern const EntityVtableData BONUS_THROWER_VTABLE;
extern const EntityVtableData ST07_BALL_VTABLE;
extern const EntityVtableData ST07_GOAL_MARK_VTABLE;

/* The stage's computer player (StageBallShoot_createController), derived from Controller: it holds the button, or
 * lets it go, for random lengths. */
typedef struct BallShootController {
    /* 0x00 */ Controller base;
    /* 0x08 */ s32 unk8;     /* 0 when a new spell starts; one more at its start (BallShootController_getButtons) */
    /* 0x0C */ s32 frames;   /* of the spell */
    /* 0x10 */ s32 period;   /* the spell's length */
    /* 0x14 */ s32 released; /* the spell lets the button go (else it holds button 0x80) */
} BallShootController;

/* The goals that win the bonus game (st07_checkEnd); St07Ball_testGoal stops counting there. */
#define ST07_WINNING_HITS 10

/* Bonus game 0's stage (StageBallShoot_init, virtual table STAGE_BALL_SHOOT_VTABLE), derived from BonusFight: each
 * side holds its button to charge a throw at the goal; a hit counts, up to 10. */
typedef struct StageBallShoot {
    /* 0x000 */ BonusFight base;
    /* 0xF70 */ s16 frames; /* the scenery's frames (StageBallShoot_tickScenery) */
    /* 0xF72 */ u8 unkF72[0xF78 - 0xF72];
    /* 0xF78 */ MeshScene *meshScene; /* Fight_getMeshScene's, at the round's start */
    /* 0xF7C */ s16 hits[2]; /* by side: the goals St07Ball_testGoal counts, up to ST07_WINNING_HITS */
    /* 0xF80 */ s16 unkF80;
    /* 0xF82 */ s16 unkF82;
    /* 0xF84 */ u16 holdFrames[2]; /* by side: frames button 0x80 has been held, up to BONUS_CHARGE_FRAMES */
    /* 0xF88 */ u16 heldCharge[2]; /* by side: how long it was held, when let go (st07_updateCharge) */
    /* 0xF8C */ s16 goalFlash;       /* set by St07Ball_testGoal: the board pieces pulse in size (St07Board_draw) */
    /* 0xF8E */ u16 goalFlashFrames; /* counted up to 16 by st07_moveGoal, which then clears goalFlash */
    /* 0xF90 */ u16 unkF90;
    /* 0xF92 */ u16 unkF92;
    /* 0xF94 */ VECTOR goalPoints[3]; /* the goal's home, its target this frame (St07Ball_testGoal tests against it)
                                       * and where it is drawn, eased to the target (st07_moveGoal) */
} StageBallShoot;

extern const VtableEntry BALL_SHOOT_CONTROLLER_VTABLE[];
extern const VtableEntry STAGE_BALL_SHOOT_VTABLE[];

BallShootController *BallShootController_init(BallShootController *this, BattleSide *side);

/* Constructs the stage's computer player for side (StageBallShoot_createController). */
BallShootController *BallShootController_init(BallShootController *this, BattleSide *side) {
    Controller_init(&this->base, side);
    this->base.vtable = BALL_SHOOT_CONTROLLER_VTABLE;
    this->unk8 = 0;
    this->frames = 0;
    this->period = 0;
    this->released = 0;
    return this;
}

/* BallShootController's getButtons: in spells of random length, holds button 0x80 (15 to 30 frames) or lets it go
 * (15 to 46 frames on easy, 15 to 22 on normal; never on hard), each picked at random at the spell's start; the
 * spell's last frame returns 0. */
s32 BallShootController_getButtons(BallShootController *this) {
    s32 level = GAME_STATE.level;
    s32 buttons = 0;
    s32 frames;

    if (this->unk8 == 0) {
        if (level != LEVEL_HARD) {
            this->released = mersenneTwisterGenerate(&RANDOM) & 1;
        } else {
            this->released = 0;
        }
        switch (this->released) {
        case 0:
            this->period = (mersenneTwisterGenerate(&RANDOM) & 0xF) + 0xF;
            break;
        case 1:
            switch (level) {
            case LEVEL_EASY:
                this->period = (mersenneTwisterGenerate(&RANDOM) & 0x1F) + 0xF;
                break;
            case LEVEL_NORMAL:
                this->period = (mersenneTwisterGenerate(&RANDOM) & 7) + 0xF;
                break;
            }
            break;
        }
        this->frames = 0;
        this->unk8++;
    }
    frames = ++this->frames;
    if (this->released == 0) {
        buttons = 0x80;
    }
    if (frames >= this->period) {
        this->unk8 = 0;
        return 0;
    }
    return buttons;
}

/* Constructs the stage: BonusFight's, with virtual table STAGE_BALL_SHOOT_VTABLE and its eight mesh nodes. */
StageBallShoot *StageBallShoot_init(StageBallShoot *this) {
    BonusFight_init(&this->base);
    this->base.base.vtable = STAGE_BALL_SHOOT_VTABLE;
    this->base.nodes[0] = 9;
    this->base.nodes[1] = 10;
    this->base.nodes[2] = 11;
    this->base.nodes[3] = 13;
    this->base.nodes[4] = 14;
    this->base.nodes[5] = 15;
    this->base.nodes[6] = 16;
    this->base.nodes[7] = 12;
    return this;
}

/* The stage's destructor: virtual table STAGE_BALL_SHOOT_VTABLE, then BonusFight's. */
void StageBallShoot_destroy(StageBallShoot *this, s32 flags) {
    this->base.base.vtable = STAGE_BALL_SHOOT_VTABLE;
    BonusFight_destroy(&this->base, flags);
}

/* what the stage's startRound and tickScenery call */
void st07_clearState(StageBallShoot *this);
void st07_resetCharge(StageBallShoot *this);
void st07_createThrowers(Fight *this);
void st07_createBoard(StageBallShoot *this);
void st07_checkEnd(StageBallShoot *this);
void st07_updateCharge(StageBallShoot *this);
void st07_moveGoal(StageBallShoot *this);

/* The stage's override of Fight_startRound: BonusFight's, then its own state and objects; the result waits 90
 * frames. */
void StageBallShoot_startRound(StageBallShoot *this) {
    BonusFight_startRound(&this->base);
    st07_clearState(this);
    this->meshScene = Fight_getMeshScene(&this->base.base);
    st07_resetCharge(this);
    st07_createThrowers(&this->base.base);
    st07_createBoard(this);
    this->base.resultDelay = 90;
}

/* The stage's override of Fight_createController: a BallShootController for the side. */
BallShootController *StageBallShoot_createController(void *this, s32 unk, BattleSide *battleSide) {
    return BallShootController_init(operatorNew(0x18), battleSide);
}

/* where the stage's view looks at, and from (their fourth word is 0x1000, unused) */
const VECTOR ST07_VIEW_TARGET = { 0, -0x100, 0, 0x1000 };
const VECTOR ST07_VIEW_EYE = { 0, -0x300, -0xA00, 0x1000 };

/* Clears six of the stage's halfwords; StageBallShoot_startRound calls it first. */
void st07_clearState(StageBallShoot *this) {
    this->frames = 0;
    this->base.hudHidden = 0;
    this->hits[1] = 0;
    this->hits[0] = 0;
    this->unkF82 = 0;
    this->unkF80 = 0;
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

/* The stage's override of Fight_tick: BonusFight's, then, while the HUD is shown, both fighters kept at their
 * start positions and the fixed view from ST07_VIEW_EYE at ST07_VIEW_TARGET. */
void StageBallShoot_tick(StageBallShoot *this) {
    LookAt *lookAt;

    BonusFight_tick(&this->base);
    if (this->base.hudHidden == 0) {
        /* Fighter_setPosition reads the first three words of each VECTOR */
        Fighter_setPosition(Fight_getFighter(&this->base.base, 0), (Vec3 *)&this->base.startPos[0]);
        Fighter_setPosition(Fight_getFighter(&this->base.base, 1), (Vec3 *)&this->base.startPos[1]);
        lookAt = Fight_getLookAt(&this->base.base);
        setTarget(lookAt, &ST07_VIEW_TARGET);
        setEye(lookAt, &ST07_VIEW_EYE);
        Fight_applyView(&this->base.base);
    }
}

/* The stage's override of Fight_tickScenery: BonusFight's, then its own three steps, and counts the frame. */
void StageBallShoot_tickScenery(StageBallShoot *this) {
    BonusFight_tickScenery(&this->base);
    st07_updateCharge(this);
    st07_moveGoal(this);
    st07_checkEnd(this);
    this->frames++;
}

/* Once per fight: a side with ST07_WINNING_HITS goals wins; at the end of the time (timeLeft 1) the side with more
 * goals wins, equal goals end in a draw. Then the bonus HUD is hidden. */
void st07_checkEnd(StageBallShoot *this) {
    if (this->base.hudHidden == 0) {
        if (this->hits[0] == ST07_WINNING_HITS) {
            BonusFight_endWithWinner(&this->base, Fight_getFighter(&this->base.base, 0),
                                     Fight_getFighter(&this->base.base, 1));
            this->base.hudHidden = 1;
        }
        if (this->hits[1] == ST07_WINNING_HITS) {
            BonusFight_endWithWinner(&this->base, Fight_getFighter(&this->base.base, 1),
                                     Fight_getFighter(&this->base.base, 0));
            this->base.hudHidden = 1;
        }
        if (this->base.base.timeLeft == 1) {
            /* The match depends on the store in each arm: there cse stores timeLeft's register, known to be 1. */
            if (this->hits[0] == this->hits[1]) {
                BonusFight_endInDraw(&this->base);
                this->base.hudHidden = 1;
            } else if (this->hits[0] > this->hits[1]) {
                BonusFight_endWithWinner(&this->base, Fight_getFighter(&this->base.base, 0),
                                         Fight_getFighter(&this->base.base, 1));
                this->base.hudHidden = 1;
            } else {
                BonusFight_endWithWinner(&this->base, Fight_getFighter(&this->base.base, 1),
                                         Fight_getFighter(&this->base.base, 0));
                this->base.hudHidden = 1;
            }
        }
    }
}

/* Clears the hold counts and sets the gauge's maximum to BONUS_CHARGE_FRAMES; called by StageBallShoot_startRound. */
void st07_resetCharge(StageBallShoot *this) {
    this->holdFrames[0] = 0;
    this->holdFrames[1] = 0;
    this->heldCharge[1] = 0;
    this->heldCharge[0] = 0;
    this->base.gaugeMax = BONUS_CHARGE_FRAMES;
}

/* g++'s `new` of a BonusThrower: NULL when the allocation fails. The match depends
 * on this helper: written out in the loop, the second NULL check folds into the first. */
static inline Entity *newThrower(Fight *owner, s32 side) {
    Entity *child = allocEntityMemory(sizeof(BonusThrower));

    if (child != NULL) {
        BonusThrower_init(entityOperatorNewAt(sizeof(BonusThrower), child), owner, side);
    }
    return child;
}

/* Creates the stage's two BonusThrowers (side 0 and 1), each put into the entity group of this. */
void st07_createThrowers(Fight *this) {
    s32 i;

    for (i = 0; i < 2; i++) {
        Entity *child = newThrower(this, i);

        if (child != NULL) {
            Fight_addEntity(this, child);
        }
    }
}

/* The board st07_createBoard puts on the stage's mesh: sixteen pieces, two more every 8 frames, each falling (its
 * offset's vy grows by speed / 4) and fading until it is 0x100 down, then starting again (St07Board_tick). */
typedef struct St07Board {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageBallShoot *owner;
    /* 0x1C */ MeshScene *meshScene; /* the stage's, the board drawn on its node 3 */
    /* 0x20 */ u16 frames;
    /* 0x22 */ u16 count;           /* the pieces in play: + 2 every 8 frames, up to 16 */
    /* 0x24 */ s16 speeds[16];      /* + 1 a frame while falling */
    /* 0x44 */ u8 shades[16];       /* -0x80 - vy / 2: the piece's grey */
    /* 0x54 */ u16 unk54[16];       /* while set, the piece does not fall */
    /* 0x74 */ VECTOR offsets[16];
} St07Board; /* size 0x174 */

St07Board *St07Board_init(St07Board *this, StageBallShoot *owner, MeshScene *meshScene);

/* Allocates the stage's board and constructs it of owner on the stage's mesh. */
static inline Entity *newBoard(StageBallShoot *this) {
    Entity *child = allocEntityMemory(sizeof(St07Board));

    if (child != NULL) {
        St07Board_init(entityOperatorNewAt(sizeof(St07Board), child), this, this->meshScene);
    }
    return child;
}

/* Creates the stage's board: resets the goal's three points, moves mesh node 0 to the middle point, clears the
 * goal's flash and counters, and makes an St07Board on the stage. The match depends on this order of the goal
 * points' stores, on copy32BytesLocal and on the matrix read through a pointer. */
void st07_createBoard(StageBallShoot *this) {
    MatrixWords matrix;
    Entity *board;

    copy32BytesLocal(&matrix.m, meshSceneGetLocalMatrix(this->meshScene, 0));
    this->goalPoints[2].vy = -0x300;
    this->goalPoints[0].vy = -0x300;
    this->goalPoints[1].vy = -0x300;
    this->goalPoints[2].vx = 0;
    this->goalPoints[0].vx = 0;
    this->goalPoints[1].vx = 0;
    this->goalPoints[2].vz = 0;
    this->goalPoints[0].vz = 0;
    this->goalPoints[1].vz = 0;
    {
        VECTOR *point = &this->goalPoints[1];

        matrix.m.t[0] = point->vx;
        matrix.m.t[1] = point->vy;
        matrix.m.t[2] = point->vz;
    }
    meshSceneSetLocalMatrix(this->meshScene, &matrix.m, 0);
    this->goalFlash = 0;
    this->goalFlashFrames = 0;
    this->unkF92 = 0;
    this->unkF90 = 0;
    board = newBoard(this);
    if (board != NULL) {
        Fight_addStageEntity(&this->base.base, board);
    }
}


/* Sets a side's gauge: BonusFight's setter, out of line in game.bin as BonusFight_setGauge. The match
 * depends on its s16 value parameter: promoted to int, it loads the u16 count with lh before the store. */
static inline void setGauge(StageBallShoot *this, s32 index, s16 value) {
    this->base.gauges[index] = value;
}

/* Each frame, for both sides: counts the frames their button 0x80 is held (up to BONUS_CHARGE_FRAMES), keeps the
 * count in heldCharge when it is let go, and copies the count to the side's gauge. */
void st07_updateCharge(StageBallShoot *this) {
    struct InputHistory *pads[2];
    u32 buttons[2];
    s32 i;

    for (i = 0; i < 2; i++) {
        pads[i] = Fight_getInput(&this->base.base, i);
        buttons[i] = InputHistory_getHeld(pads[i]);
        if (buttons[i] & 0x80) {
            if (++this->holdFrames[i] > BONUS_CHARGE_FRAMES) {
                this->holdFrames[i] = BONUS_CHARGE_FRAMES;
            }
            this->heldCharge[i] = 0;
        } else {
            this->heldCharge[i] = this->holdFrames[i];
            this->holdFrames[i] = 0;
        }
        setGauge(this, i, this->holdFrames[i]);
    }
}

/* Moves the goal: counts goalFlashFrames while goalFlash is set (clearing it at 16), swings goalPoints[1] about
 * goalPoints[0] on sines (a bounce under 5 hits, sines on both axes under 11, a circle beyond), eases
 * goalPoints[2] an eighth of the way to it and puts it on mesh node 0's local matrix, and turns nodes 5 and 6
 * about y with the frames. The match depends on the nested ifs, the order of the added terms, the u16 cast of
 * the frames, and the matrix read through a pointer only where it is kept in a saved register. */
void st07_moveGoal(StageBallShoot *this) {
    MatrixWords m;
    MATRIX *matrix;
    s16 total;
    s32 x;
    s32 y;

    if (this->goalFlash != 0) {
        if (this->goalFlash == 1) {
            this->goalFlashFrames++;
            if (this->goalFlashFrames >= 0x10) {
                this->goalFlashFrames = 0;
                this->goalFlash = 0;
            }
        }
    }
    total = this->hits[0] + this->hits[1];
    if (total < 5) {
        x = this->goalPoints[0].vx;
        y = (COS_SIN_TABLE[(this->unkF92 << 3) & 0xFF8].sin >> 5) + this->goalPoints[0].vy;
    } else {
        if (total >= 11) {
            x = (COS_SIN_TABLE[(this->unkF90 << 5) & 0xFE0].sin >> 4) + this->goalPoints[0].vx;
            y = (COS_SIN_TABLE[(this->unkF90 << 5) & 0xFE0].cos >> 4) + this->goalPoints[0].vy;
        } else {
            x = (COS_SIN_TABLE[(this->unkF90 << 5) & 0xFE0].sin >> 4) + this->goalPoints[0].vx;
            y = (COS_SIN_TABLE[(this->unkF92 << 4) & 0xFF0].sin >> 4) + this->goalPoints[0].vy;
        }
        this->unkF90++;
    }
    this->goalPoints[1].vx = x;
    this->goalPoints[1].vy = y;
    this->goalPoints[2].vx += (this->goalPoints[1].vx - this->goalPoints[2].vx) >> 3;
    this->goalPoints[2].vy += (this->goalPoints[1].vy - this->goalPoints[2].vy) >> 3;
    this->unkF92++;
    copy32BytesLocal(&m.m, meshSceneGetLocalMatrix(this->meshScene, 0));
    matrix = &m.m;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.words[5] = this->goalPoints[2].vx;
    m.words[6] = this->goalPoints[2].vy;
    m.words[7] = this->goalPoints[2].vz;
    meshSceneSetLocalMatrix(this->meshScene, matrix, 0);
    copy32BytesLocal(matrix, meshSceneGetLocalMatrix(this->meshScene, 5));
    matrixSetRotationY(&m.m, COS_SIN_TABLE[((u16)this->frames << 6) & 0xFC0].sin >> 5);
    meshSceneSetLocalMatrix(this->meshScene, &m.m, 5);
    copy32BytesLocal(&m.m, meshSceneGetLocalMatrix(this->meshScene, 6));
    matrixSetRotationY(&m.m, -COS_SIN_TABLE[((u16)this->frames << 6) & 0xFC0].sin >> 5);
    meshSceneSetLocalMatrix(this->meshScene, &m.m, 6);
}

/* The sound of a goal mark reaching the side's hit counter (St07GoalMark_tick). */
#define ST07_SOUND_MARK 0x6E

/* St07GoalMark's states (St07GoalMark_tick). */
enum {
    GOAL_MARK_FLYING, /* to the target */
    GOAL_MARK_GROWING, /* at the target, after its mark is added */
    GOAL_MARK_DONE
};

/* A goal mark (St07GoalMark_init, virtual table ST07_GOAL_MARK_VTABLE, 0x58 bytes; st07_spawnGoalMark makes one at
 * a goal): a sprite that flies on the screen from the goal to the side's hit counter, which then gets a mark. */
typedef struct St07GoalMark {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageBallShoot *stage;
    /* 0x1C */ s16 side;
    /* 0x1E */ u16 frames;
    /* 0x20 */ u16 stateFrames;
    /* 0x22 */ u8 unk22[0x24 - 0x22];
    /* 0x24 */ VECTOR position; /* on the screen, in 16ths */
    /* 0x34 */ VECTOR step;     /* a sixteenth of the way to the target (x and y) */
    /* 0x44 */ VECTOR target;   /* in 16ths */
    /* 0x54 */ u16 state;       /* GOAL_MARK_FLYING, _GROWING, then _DONE */
    /* 0x56 */ s16 size;
} St07GoalMark;

/* St07GoalMark's constructor: from a screen point to another (x, y and z of each, in pixels) for a side. */
St07GoalMark *St07GoalMark_init(St07GoalMark *this, StageBallShoot *stage, SVECTOR *from, SVECTOR *to, s16 side) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST07_GOAL_MARK_VTABLE.entries;
    this->stage = stage;
    /* The match depends on reading each point's three halves before storing any, each copy in its own block. */
    {
        s32 x = from->vx;
        s32 y = from->vy;
        s32 z = from->vz;

        this->position.vx = x << 4;
        this->position.vy = y << 4;
        this->position.vz = z << 4;
    }
    {
        s32 x = to->vx;
        s32 y = to->vy;
        s32 z = to->vz;

        this->target.vx = x << 4;
        this->target.vy = y << 4;
        this->target.vz = z << 4;
    }
    this->size = 0;
    this->step.vx = (this->target.vx - this->position.vx) / 16;
    this->step.vy = (this->target.vy - this->position.vy) / 16;
    this->side = side;
    this->frames = 0;
    this->state = 0;
    this->stateFrames = 0;
    return this;
}

/* St07GoalMark's destructor. */
void St07GoalMark_destroy(Entity *this, s32 flags) {
    this->vtable = &ST07_GOAL_MARK_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St07GoalMark's tick: flies a sixteenth of the way a frame, growing up to size 8; within 3 pixels of the target
 * it gives its side a mark and grows faster for 10 frames, then plays ST07_SOUND_MARK and is done. */
void St07GoalMark_tick(St07GoalMark *this) {
    VECTOR offset;
    s32 x, y;

    switch (this->state) {
    case GOAL_MARK_FLYING:
        this->position.vx += this->step.vx;
        this->position.vy += this->step.vy;
        if (++this->size > 8) {
            this->size = 8;
        }
        x = this->position.vx;
        y = this->position.vy;
        offset.vx = x - this->target.vx;
        offset.vy = y - this->target.vy;
        offset.vz = 0;
        if ((vecGetLength(&offset) >> 4) >= 3) {
            break;
        }
        BonusFight_addMark(&this->stage->base, this->side);
        this->stateFrames = 0;
        this->state++;
        /* fall through */
    case GOAL_MARK_GROWING:
        this->size += this->stateFrames;
        if (++this->stateFrames >= 10) {
            soundControlPlaySound(&SOUND_CONTROL, ST07_SOUND_MARK, 0);
            this->state++;
        }
        break;
    case GOAL_MARK_DONE: /* a case of its own in the game's switch (its compare tree tests above 1) */
        break;
    }
    this->frames++;
}

/* St07GoalMark's draw: a semi-transparent sprite of its size at its position while it flies, else an opaque 16 by
 * 16 square at its target. */
void St07GoalMark_draw(St07GoalMark *this, Camera *camera) {
    POLY_FT4 *poly;
    u_long *ot;
    SVECTOR position;

    gte_loadRotTransA3A2A0V1(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.slots;
    if (this->state < 2) {
        poly = allocPolyFT4();
        {
            s16 x = this->position.vx >> 4;
            s16 y = this->position.vy >> 4;
            s16 z = this->position.vz >> 4;

            position.vx = x;
            position.vy = y;
            position.vz = z;
        }
        setXY4(poly, position.vx - this->size, position.vy - this->size,
               position.vx + this->size, position.vy - this->size,
               position.vx - this->size, position.vy + this->size,
               position.vx + this->size, position.vy + this->size);
        setUVWH(poly, 0x50, 0x80, 0x1F, 0x1F);
        setRGB0(poly, 0x20, 0x20, 0x80);
        poly->tpage = 0x2B;
        poly->clut = 0x3EAC;
        setSemiTrans(poly, 1);
        AddPrim(ot, poly);
    } else {
        poly = allocPolyFT4();
        {
            s16 x = this->target.vx >> 4;
            s16 y = this->target.vy >> 4;
            s16 z = this->target.vz >> 4;

            position.vx = x;
            position.vy = y;
            position.vz = z;
        }
        setXYWH(poly, position.vx - 8, position.vy - 8, 16, 16);
        setUVWH(poly, 0x28, 0, 0x3F, 0x3F);
        setRGB0(poly, 0x80, 0x80, 0x80);
        poly->tpage = 0x8A;
        poly->clut = 0x7800;
        AddPrim(ot, poly);
    }
}

/* The ball a BonusThrower throws (St07Ball_init, virtual table ST07_BALL_VTABLE, 0x80 bytes). */
typedef struct St07Ball {
    /* 0x00 */ Entity entity;
    /* 0x18 */ StageBallShoot *stage;
    /* 0x1C */ u16 side; /* indexes the stage's tables by side (lhu) */
    /* 0x1E */ s16 unk1E;
    /* 0x20 */ u16 unk20; /* counts the ticks spent above the ground (St07Ball_tick) */
    /* 0x22 */ u8 unk22[0x24 - 0x22];
    /* 0x24 */ SVECTOR corners[4]; /* a 128 by 128 square */
    /* 0x44 */ Vec3 force;         /* integrateForce's force, cleared after each tick */
    /* 0x50 */ s32 unk50;
    /* 0x54 */ Vec3 velocity;
    /* 0x60 */ s32 unk60;
    /* 0x64 */ Vec3 position;
    /* 0x70 */ u8 unk70[0x78 - 0x70];
    /* 0x78 */ s32 angle; /* the draw's rotation about z */
    /* 0x7C */ s32 spin;  /* added to the angle each tick */
} St07Ball;

/* Constructs a ball of side thrown from position with force (its x and y; unk1E gets -1 for a throw toward +x, else
 * 1), a 128 by 128 square spinning by force.vx / 32 a tick.
 * The match depends on each copy reading its words into its own block's locals first, and on the if/else for unk1E
 * (a ternary keeps force.vx in a register for the spin; the game reads it again). */
St07Ball *St07Ball_init(St07Ball *this, StageBallShoot *stage, Vec3 *position, VECTOR *force, s32 side) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST07_BALL_VTABLE.entries;
    this->stage = stage;
    {
        s32 x = position->vx;
        s32 y = position->vy;
        s32 z = position->vz;

        this->position.vx = x;
        this->position.vy = y;
        this->position.vz = z;
    }
    {
        s32 x = force->vx;
        s32 y = force->vy;

        this->force.vx = x;
        this->force.vy = y;
    }
    this->force.vz = 0;
    this->unk50 = 0x10000;
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->unk60 = 0;
    if (this->force.vx > 0) {
        this->unk1E = -1;
    } else {
        this->unk1E = 1;
    }
    this->side = side;
    this->corners[0].vx = this->corners[2].vx = -0x40;
    this->corners[1].vx = this->corners[3].vx = 0x40;
    this->corners[0].vy = this->corners[1].vy = -0x40;
    this->corners[2].vy = this->corners[3].vy = 0x40;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = 0;
    this->unk20 = 0;
    this->angle = 0;
    this->spin = this->force.vx >> 5;
    return this;
}

/* St07Ball's destructor. */
void St07Ball_destroy(Entity *this, s32 flags) {
    this->vtable = &ST07_BALL_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

s32 St07Ball_testGoal(St07Ball *this, s32 arg);
void st07_spawnGoalMark(St07Ball *this, s32 side, s32 arg);

/* St07Ball's tick: falls (0x71C added to the force) and moves by integrateForce's step (in 1/256ths); it deletes
 * itself once St07Ball_testGoal says so, or once it is below the ground (y > 0), leaving a BonusLandingMark at
 * its position in the latter case. */
void St07Ball_tick(St07Ball *this, s32 arg) {
    Vec3 *pos;
    Vec3 move;

    this->angle += this->spin;
    this->force.vy += 0x71C;
    integrateForce(&move, &this->velocity, &this->force, 0x10000);
    /* The match depends on taking &this->position here, after the step: the game keeps it in a saved register from
     * this point for the constructor, while the updates below still address the fields from this. */
    pos = &this->position;
    this->force.vx = 0;
    this->force.vy = 0;
    this->force.vz = 0;
    this->unk50 = 0;
    this->position.vx += move.vx >> 8;
    this->position.vy += move.vy >> 8;
    this->position.vz += move.vz >> 8;
    if (St07Ball_testGoal(this, arg)) {
        entityDelete(&this->entity);
    } else if (this->position.vy > 0) {
        entityAddSibling(&this->entity,
                         NEW_ENTITY(sizeof(BonusLandingMark), BonusLandingMark_init, &this->stage->base.base, pos));
        entityDelete(&this->entity);
    } else {
        this->force.vx = 0;
        this->force.vy = 0;
        this->force.vz = 0;
        this->unk50 = 0;
        this->unk20++;
    }
}

/* St07Ball_testGoal's results. */
enum {
    BALL_GOAL_MISS = 0, /* nowhere near the goal: the ball goes on */
    BALL_GOAL_OUT = 1,  /* at the goal but below it: it leaves a BonusLandingMark */
    BALL_GOAL_HIT = 2   /* in the goal: the side's hits go up */
};

/* The sound of a goal. */
#define ST07_SOUND_GOAL 0x6C

/* The ball's test against the stage's goal point goalPoints[1]: BALL_GOAL_MISS when the side has 10 hits or
 * more, when the ball goes up (velocity.vy < 0) or when it is 0x80 or more away from the point in x or in y (0x180
 * off in y); otherwise BALL_GOAL_HIT when position.vy is less than the point's + 0x180 (the hits go up,
 * st07_spawnGoalMark and ST07_SOUND_GOAL), or BALL_GOAL_OUT when it is not, with a BonusLandingMark left at its
 * position. */
s32 St07Ball_testGoal(St07Ball *this, s32 arg) {
    s32 y;

    if (this->stage->hits[this->side] >= ST07_WINNING_HITS) {
        return BALL_GOAL_MISS;
    }
    if (this->velocity.vy < 0) {
        return BALL_GOAL_MISS;
    }
    /* The match depends on the nested ifs (with early returns the two arms' tests cross-jump into one), on each
     * distance written out in both arms (with a local d, fold swaps the arms) and on the last test's form
     * (written position.vy - 0x180 - point, it computes point + 0x180 first). */
    if ((this->position.vx - this->stage->goalPoints[1].vx >= 0
             ? this->position.vx - this->stage->goalPoints[1].vx
             : this->stage->goalPoints[1].vx - this->position.vx) < 0x80) {
        y = this->position.vy - 0x180;
        if ((y - this->stage->goalPoints[1].vy >= 0 ? y - this->stage->goalPoints[1].vy
                                                 : this->stage->goalPoints[1].vy - y) < 0x80) {
            if (this->position.vy - (this->stage->goalPoints[1].vy + 0x180) < 0) {
                this->stage->hits[this->side]++;
                this->stage->goalFlash = 1;
                st07_spawnGoalMark(this, this->side, arg);
                soundControlPlaySound(&SOUND_CONTROL, ST07_SOUND_GOAL, 0);
                return BALL_GOAL_HIT;
            }
            entityAddSibling(&this->entity, NEW_ENTITY(sizeof(BonusLandingMark), BonusLandingMark_init,
                                                       &this->stage->base.base, &this->position));
            return BALL_GOAL_OUT;
        }
    }
    return BALL_GOAL_MISS;
}

/* The goals in a row of a side's hit counter. */
#define ST07_HITS_PER_ROW 5

/* A goal of side (its hits already counted): the flying mark St07GoalMark from the goal point's projection on the
 * screen to the new hit's place in the side's counter, two rows (y 0xB0, then 0xC2) filled from the left for side 0
 * and from the right for side 1. */
void st07_spawnGoalMark(St07Ball *this, s32 side, s32 arg) {
    SVECTOR counter;
    SVECTOR screen; /* RotTransPers writes its x and y */
    SVECTOR goal;
    long depth;
    long flag;

    gte_loadRotTrans(SCRATCH_VIEW_MATRIX);
    if (this->stage->hits[side] <= ST07_HITS_PER_ROW) {
        if (side == 0) {
            counter.vx = this->stage->hits[side] * 16 + 0x13;
        } else {
            counter.vx = 0x133 - this->stage->hits[side] * 16;
        }
        counter.vy = 0xB0;
    } else {
        if (side == 0) {
            counter.vx = this->stage->hits[side] * 16 - 0x2D;
        } else {
            counter.vx = 0x123 - (this->stage->hits[side] - ST07_HITS_PER_ROW) * 16;
        }
        counter.vy = 0xC2;
    }
    /* The match depends on the s16 locals: the game reads x and z with lh (s32 locals or direct stores give lhu). */
    {
        s16 x = this->stage->goalPoints[1].vx;
        s16 y = this->stage->goalPoints[1].vy + 0x180;
        s16 z = this->stage->goalPoints[1].vz;

        goal.vx = x;
        goal.vy = y;
        goal.vz = z;
    }
    RotTransPers(&goal, (long *)&screen, &depth, &flag);
    entityAddSibling(&this->entity, NEW_ENTITY(sizeof(St07GoalMark), St07GoalMark_init, this->stage, &screen, &counter,
                                               side));
}

/* St07Ball's draw: the square turned about z by its angle at its position, with the 64 by 64 picture at
 * (0x28, 0) of the 8-bit texture page at x 640 and the CLUT at (0, 480), opaque. The match depends on the matrix
 * passed to both calls through one pointer (the game keeps it in a saved register) and on this order of the shape's
 * fields. */
void St07Ball_draw(St07Ball *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    MatrixWords m;
    MATRIX *matrix;
    PolyFT4Shape shape;
    Vec3 *position;
    s32 x, y, z;

    matrix = &m.m;
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    matrixRotateZ(matrix, this->angle);
    position = &this->position;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    m.m.t[0] = x;
    m.m.t[1] = y;
    m.m.t[2] = z;
    setModelMatrix(matrix);
    shape.flags = 0;
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = 0x28;
    UV_BYTES(shape.uv0)[1] = 0;
    UV_BYTES(shape.uv1)[0] = 0x67;
    UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[0] = 0x28;
    UV_BYTES(shape.uv2)[1] = 0x3F;
    UV_BYTES(shape.uv3)[0] = 0x67;
    UV_BYTES(shape.uv3)[1] = 0x3F;
    shape.tpage = getTPage(1, 0, 640, 0);
    shape.clut = getClut(0, 480);
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
}

/* Constructs the BonusThrower of side for owner: the corners of a 128 by 128 square, then BonusThrower_place. */
BonusThrower *BonusThrower_init(BonusThrower *this, Fight *owner, s32 side) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &BONUS_THROWER_VTABLE.entries;
    this->owner = owner;
    this->side = side;
    /* The match depends on these chained assignments: the left and right sides, the top and bottom. */
    this->corners[0].vx = this->corners[2].vx = -0x40;
    this->corners[1].vx = this->corners[3].vx = 0x40;
    this->corners[0].vy = this->corners[1].vy = -0x40;
    this->corners[2].vy = this->corners[3].vy = 0x40;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = 0;
    this->frame = 0;
    this->scale = 0;
    BonusThrower_place(this);
    return this;
}

/* BonusThrower's destructor. */
void BonusThrower_destroy(Entity *this, s32 flags) {
    this->vtable = &BONUS_THROWER_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The stage that owns a thrower. */
static inline StageBallShoot *throwerStage(BonusThrower *thrower) {
    return (StageBallShoot *)thrower->owner;
}

/* A side's hold count, as an s16. The match depends on the s16 result: BonusThrower_tick loads the u16 count with
 * lh (as setGauge's s16 parameter does). */
static inline s16 getHoldFrames(StageBallShoot *stage, s32 side) {
    return stage->holdFrames[side];
}

/* BonusThrower's tick: while its side holds the button, the scale eases a quarter of the way to 0x1000 each frame
 * (else it drops to 0); then BonusThrower_place, BonusThrower_throw, and counts its frames. */
void BonusThrower_tick(BonusThrower *this, s32 arg) {
    if (getHoldFrames(throwerStage(this), this->side) != 0) {
        this->scale += (0x1000 - this->scale) >> 2;
    } else {
        this->scale = 0;
    }
    BonusThrower_place(this);
    BonusThrower_throw(this);
    this->frame++;
}

/* Each frame for its side: when the button is let go after a hold (heldCharge) and the stage allows it, throws an
 * St07Ball from position, harder the longer the hold (the launch's pad gets the charge times 0xCC, which St07Ball_init
 * does not read), and holds the side's fighter (BonusFight_holdFighter). As st09's, without its slots and sound. */
void BonusThrower_throw(BonusThrower *this) {
    VECTOR vec;
    Entity *entity;
    s32 power;
    s32 x;
    s32 y;

    if (throwerStage(this)->base.holding[this->side] == 0 && throwerStage(this)->base.hudHidden == 0
        && throwerStage(this)->heldCharge[this->side] != 0) {
        /* The match depends on vec's address taken here: the game keeps it in a saved register from the start
         * of the block. */
        VECTOR *launch = &vec;

        vec.vx = 0;
        vec.vy = 0;
        vec.vz = 0;
        vec.pad = 0;
        power = ((throwerStage(this)->heldCharge[this->side] + 8) >> 1) * 0x71C;
        x = ((s64)power * 0x4000) >> 16;
        vec.vx += x * Fighter_getFacing(Fight_getFighter(&throwerStage(this)->base.base, this->side));
        y = ((s64)power * 0x10000) >> 16;
        vec.vy -= y;
        vec.pad = throwerStage(this)->heldCharge[this->side] * 0xCC;
        /* The match depends on the owner cast here: throwerStage's inline result takes another register. */
        entity = NEW_ENTITY(sizeof(St07Ball), St07Ball_init, (StageBallShoot *)this->owner, &this->position, launch,
                            this->side);
        entityAddSibling(&this->entity, entity);
        BonusFight_holdFighter(&throwerStage(this)->base, this->side);
    }
}

/* read by BonusThrower_place (fourth word 0x1000) */
const VECTOR D_800D3844 = { 0, -0x40, 0xC8, 0x1000 };

/* The game's world <- local copy with the destination in a3 and the source in a2: copy32BytesFixedLow with its
 * two addresses the other way round, which is what this function's allocation needs. */
#define copyWorldFromLocal(dst, src) \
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

/* transformGetWorld, inlined: the world matrix, from the parent's world and the local matrix when the transform
 * changed; the local matrix at the root. The match depends on the parent read through the model pointer and on
 * copyWorldFromLocal. */
static inline MATRIX *modelGetWorld(Model *model) {
    Transform *transform = &model->group.object.transform;
    Transform *parent;

    if (transform->valid != 0) {
        return &transform->world;
    }
    parent = model->group.object.transform.parent;
    if (parent == NULL || parent == transform) {
        copyWorldFromLocal(&transform->world, &transform->local);
        return &transform->world;
    }
    transform->valid = 1;
    return matrixMul(&transform->world, transformGetWorld(parent), &transform->local.m);
}

/* Puts the thrower where its side's fighter is: the fighter's model's world matrix, transformed onto
 * D_800D3844. */
void BonusThrower_place(BonusThrower *this) {
    MATRIX m = *modelGetWorld(Fight_getFighter(this->owner, this->side)->model);

    matrixTransformVec(&m, (VECTOR *)&this->position, &D_800D3844);
}

/* copy32BytesLocal into a local, the destination's pointer declared before the source's: the declaration order
 * gives BonusThrower_draw the game's saved registers. */
#define drawCopyLocal(dst, src) \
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

/* Copies a position into a matrix's translation t, the three words read before any is stored. */
static inline void setTranslation(long *t, Vec3 *position) {
    s32 x = position->vx;
    s32 y = position->vy;
    s32 z = position->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* BonusThrower's draw: its square scaled by its scale, turned and placed by the camera's view, with the 64 by 64
 * picture at (0x28, 0) of the texture page 0x8A and the CLUT 0x7800. */
void BonusThrower_draw(BonusThrower *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;

    drawCopyLocal(&m.m, &camera->view->rotation);
    matrixScale(&m.m, this->scale, this->scale, this->scale);
    setTranslation(m.m.t, &this->position);
    setModelMatrix(&m.m);
    shape.flags = 0;
    shape.color = 0x808080;
    UV_BYTES(shape.uv0)[0] = 0x28;
    UV_BYTES(shape.uv0)[1] = 0;
    UV_BYTES(shape.uv1)[0] = 0x67;
    UV_BYTES(shape.uv1)[1] = 0;
    UV_BYTES(shape.uv2)[0] = 0x28;
    UV_BYTES(shape.uv2)[1] = 0x3F;
    UV_BYTES(shape.uv3)[0] = 0x67;
    UV_BYTES(shape.uv3)[1] = 0x3F;
    shape.tpage = 0x8A;
    shape.clut = 0x7800;
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
}

/* Constructs a BonusLandingMark of owner at pos: a 512 by 512 square. */
BonusLandingMark *BonusLandingMark_init(BonusLandingMark *this, Fight *owner, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &BONUS_LANDING_MARK_VTABLE.entries;
    this->owner = owner;
    /* The match depends on reading pos into x, y and z here and storing them last. */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    /* The match depends on these chained assignments: the left and right sides, the top and bottom. */
    this->corners[0].vx = this->corners[2].vx = -0x100;
    this->corners[1].vx = this->corners[3].vx = 0x100;
    this->corners[0].vy = this->corners[1].vy = -0x100;
    this->corners[2].vy = this->corners[3].vy = 0x100;
    this->corners[0].vz = this->corners[1].vz = this->corners[2].vz = this->corners[3].vz = 0;
    this->frame = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    return this;
}

/* BonusLandingMark's destructor. */
void BonusLandingMark_destroy(Entity *this, s32 flags) {
    this->vtable = &BONUS_LANDING_MARK_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* BonusLandingMark's tick: counts its frames, and deletes it after BONUS_LANDING_MARK_FRAMES. */
void BonusLandingMark_tick(BonusLandingMark *this, s32 arg) {
    if (++this->frame > BONUS_LANDING_MARK_FRAMES) {
        entityDelete(&this->entity);
    }
}

/* BonusLandingMark's draw: its 512 by 512 square, flat in the world, its texture cell chosen by its frame, in two
 * semi-transparent passes. */
void BonusLandingMark_draw(BonusLandingMark *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    u16 frame;
    u8 u;
    u8 v;

    shape.flags = 0;
    shape.corners[0] = &this->corners[0];
    shape.corners[1] = &this->corners[1];
    shape.corners[2] = &this->corners[2];
    shape.corners[3] = &this->corners[3];
    frame = this->frame;
    m.words[0] = 0x1000;
    m.words[1] = 0;
    m.words[2] = 0x1000;
    m.words[3] = 0;
    m.words[4] = 0x1000;
    m.words[5] = 0;
    m.words[6] = 0;
    m.words[7] = 0;
    u = (frame & 3) << 6;
    v = ((frame >> 2) & 3) << 6;
    UV_BYTES(shape.uv0)[0] = u;
    UV_BYTES(shape.uv0)[1] = v;
    UV_BYTES(shape.uv1)[0] = u + 0x3F;
    UV_BYTES(shape.uv1)[1] = v;
    UV_BYTES(shape.uv2)[0] = u;
    UV_BYTES(shape.uv2)[1] = v + 0x3F;
    UV_BYTES(shape.uv3)[0] = u + 0x3F;
    UV_BYTES(shape.uv3)[1] = v + 0x3F;
    setTranslation(m.m.t, &this->position);
    setModelMatrix(&m.m);
    shape.clut = 0x3FA8;
    shape.tpage = 0x29;
    shape.color = 0x808080;
    shape.flags = (shape.flags & ~3) | 9;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
    shape.clut = 0x3FE8;
    shape.tpage = 0x49;
    shape.color = 0x404040;
    shape.flags = (shape.flags & ~3) | 0xA;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, PRIM_BUFFER_FREE, camera->ot.slots, camera->zShift + 1);
}

/* vector_ops.c's vecClear, inlined: the match depends on clearing through a pointer. */
static inline VECTOR *clearVector(VECTOR *v) {
    v->vx = 0;
    v->vy = 0;
    v->vz = 0;
    v->pad = 0;
    return v;
}

/* Constructs the board of owner on meshScene, every piece at rest. */
St07Board *St07Board_init(St07Board *this, StageBallShoot *owner, MeshScene *meshScene) {
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST07_BOARD_VTABLE.entries;
    this->owner = owner;
    this->meshScene = meshScene;
    for (i = 0; i < 16; i++) {
        clearVector(&this->offsets[i]);
        this->shades[i] = 0;
        this->speeds[i] = 0;
        this->unk54[i] = 0;
    }
    this->frames = 0;
    this->count = 0;
    return this;
}

/* St07Board's destructor. */
void St07Board_destroy(Entity *this, s32 flags) {
    this->vtable = &ST07_BOARD_VTABLE.entries;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The board's tick: every 8 frames two more pieces come into play (up to 16); each piece not held by unk54 falls
 * faster and fades, and starts again at rest once it is 0x100 down. */
void St07Board_tick(St07Board *this, s32 arg) {
    s32 i;

    if ((this->frames & 7) == 0) {
        this->count += 2;
        if (this->count > 16) {
            this->count = 16;
        }
    }
    for (i = 0; i < this->count; i++) {
        if (this->unk54[i] == 0) {
            this->offsets[i].vy += ++this->speeds[i] >> 2;
            this->shades[i] = -0x80 - (this->offsets[i].vy >> 1);
            if (this->offsets[i].vy > 0x100) {
                clearVector(&this->offsets[i]);
                this->shades[i] = 0;
                this->speeds[i] = 0;
            }
        }
    }
    this->frames++;
}

/* The octagons each piece of the board is drawn between (St07Board_draw): eight points around the piece, at y 0xF
 * and 0x2E (pad 0x1000). */
SVECTOR ST07_BOARD_TOP_POINTS[8] = {
    { 0x3D, 0xF, 0x2, 0x1000 },
    { 0x93, 0xF, -0x54, 0x1000 },
    { 0x93, 0xF, -0xCC, 0x1000 },
    { 0x3D, 0xF, -0x122, 0x1000 },
    { -0x3D, 0xF, -0x122, 0x1000 },
    { -0x93, 0xF, -0xCC, 0x1000 },
    { -0x93, 0xF, -0x54, 0x1000 },
    { -0x3D, 0xF, 0x2, 0x1000 },
};
SVECTOR ST07_BOARD_BOTTOM_POINTS[8] = {
    { 0x3D, 0x2E, 0x2, 0x1000 },
    { 0x93, 0x2E, -0x54, 0x1000 },
    { 0x93, 0x2E, -0xCC, 0x1000 },
    { 0x3D, 0x2E, -0x122, 0x1000 },
    { -0x3D, 0x2E, -0x122, 0x1000 },
    { -0x93, 0x2E, -0xCC, 0x1000 },
    { -0x93, 0x2E, -0x54, 0x1000 },
    { -0x3D, 0x2E, 0x2, 0x1000 },
};

/* Keep value live with an address without emitting an instruction. This separates the first shade address
 * from the one used by the side loop and keeps the top points ready when that loop starts. The last use
 * of the piece's offset is dead, but makes GCC copy the index in bytes from $a0 to $s2 for the translation. */
#define st07_keepWith(value, addr) __asm__("" : "+rm"(value) : "r"(addr))

/* matrixTranslateVec, inlined. */
static inline void st07_translate(MATRIX *m, VECTOR *v) {
    matrixTranslate(m, v->vx, v->vy, v->vz);
}

/* Draws the eight sides of each falling piece on node 3, each side twice with different palettes and blend
 * modes. The piece shrinks in x and z as it falls. A goal sends a wave of scale changes across the pieces.
 * The match depends on declaring shades, matrix and next in this order, taking the matrix address first and
 * working out next before the shade pointer. This gives the three spills in the original's order. */
void St07Board_draw(St07Board *this, Camera *camera) {
    MatrixWords m;
    PolyFT4Shape shape;
    u_long *ot;
    s32 zShift;
    u8 *packet;
    s32 i;
    s32 j;
    u8 *shade;
    s32 scale;
    PolyFT4Shape *poly;
    SVECTOR *top;
    u8 *shades;
    MATRIX *matrix;
    s32 next;

    packet = PRIM_BUFFER_FREE;
    shape.flags = 0;
    UV_BYTES(shape.uv0)[0] = 0;
    UV_BYTES(shape.uv0)[1] = 0x80;
    UV_BYTES(shape.uv1)[0] = 0x0F;
    UV_BYTES(shape.uv1)[1] = 0x80;
    UV_BYTES(shape.uv2)[0] = 0;
    UV_BYTES(shape.uv2)[1] = 0x8F;
    UV_BYTES(shape.uv3)[0] = 0x0F;
    UV_BYTES(shape.uv3)[1] = 0x8F;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    for (i = 0; i < this->count; i = next) {
        matrix = &m.m;
        shades = this->shades;
        scale = ONE - this->offsets[i].vy * 8;
        if (this->owner->goalFlash != 0) {
            scale += COS_SIN_TABLE[((u32)(i - this->owner->goalFlashFrames) << 7) & 0xF80].sin >> 2;
        }
        /* The game sets this colour even though the first side replaces it before drawing. */
        {
            u8 *initialShade = &shades[i];

            st07_keepWith(initialShade, shades);
            shape.color = (*initialShade >> 1) | (*initialShade << 8) | (*initialShade << 16);
        }
        copy32BytesFixed(matrix, meshSceneGetWorldMatrix(this->meshScene, 3));
        st07_translate(matrix, &this->offsets[i]);
        next = i + 1;
        shade = &shades[i];
        m.words[0] = scale & 0xFFFF;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = scale & 0xFFFF;
        setModelMatrix(matrix);

        j = 0;
        poly = &shape;
        top = ST07_BOARD_TOP_POINTS;
        st07_keepWith(shape.flags, top);
        for (; j < 8; j++) {
            s32 k = (j + 1) & 7;

            shape.corners[0] = &top[j];
            /* &top[k], with the byte offset added to the base in this order. */
            shape.corners[1] = (SVECTOR *)(k * sizeof(SVECTOR) + (u32)top);
            shape.corners[2] = &ST07_BOARD_BOTTOM_POINTS[j];
            shape.corners[3] = &ST07_BOARD_BOTTOM_POINTS[k];
            shape.tpage = getTPage(0, 2, 704, 0);
            shape.clut = getClut(704, 252);
            shape.color = (*shade >> 1) | ((*shade >> 1) << 8) | ((*shade >> 1) << 16);
            shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 2;
            packet = buildPolyFT4(poly, packet, ot, zShift);
            shape.tpage = getTPage(0, 1, 704, 0);
            shape.clut = getClut(704, 251);
            shape.color = *shade | (*shade << 8) | (*shade << 16);
            shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
            packet = buildPolyFT4(poly, packet, ot, zShift);
        }
        st07_keepWith(scale, &this->offsets[i]);
    }
    PRIM_BUFFER_FREE = packet;
}

/* BallShootController's destructor: Controller's. */
void BallShootController_destroy(BallShootController *this, s32 flags) {
    Controller_destroy(&this->base, flags);
}

/* the virtual tables and the data after them, in the object's order */
const VtableEntry BALL_SHOOT_CONTROLLER_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, BallShootController_getButtons),
    VTABLE_ENTRY(0, BallShootController_destroy),
    VTABLE_END,
};

const EntityVtableData ST07_BOARD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St07Board_tick),
        VTABLE_ENTRY(0, St07Board_draw),
        VTABLE_ENTRY(0, St07Board_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BONUS_LANDING_MARK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BonusLandingMark_tick),
        VTABLE_ENTRY(0, BonusLandingMark_draw),
        VTABLE_ENTRY(0, BonusLandingMark_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BONUS_THROWER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BonusThrower_tick),
        VTABLE_ENTRY(0, BonusThrower_draw),
        VTABLE_ENTRY(0, BonusThrower_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST07_BALL_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St07Ball_tick),
        VTABLE_ENTRY(0, St07Ball_draw),
        VTABLE_ENTRY(0, St07Ball_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST07_GOAL_MARK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St07GoalMark_tick),
        VTABLE_ENTRY(0, St07GoalMark_draw),
        VTABLE_ENTRY(0, St07GoalMark_destroy),
    },
    VTABLE_END,
};

const VtableEntry STAGE_BALL_SHOOT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageBallShoot_startRound),
    VTABLE_ENTRY(0, StageBallShoot_tick),
    VTABLE_ENTRY(0, StageBallShoot_createController),
    VTABLE_ENTRY(0, StageBallShoot_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, BonusFight_prepareNextRound),
    VTABLE_ENTRY(0, Fight_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, Fight_createNodeEntity),
    VTABLE_ENTRY(0, Fight_isFallen),
    VTABLE_ENTRY(0, Fight_updateCamera),
    VTABLE_ENTRY(0, StageBallShoot_destroy),
    VTABLE_END,
};
