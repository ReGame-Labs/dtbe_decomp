/* The computer player's input for a side without a pad. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/pad/pad.h"
#include <abs.h>

/* The flags at 0x4E of the computer player. */
#define COMPUTER_GROUND_HISTORY 0xF
#define COMPUTER_JUMPED 0x10
#define COMPUTER_AIR_JUMPED 0x20
#define COMPUTER_NO_JUMP 0x40

/* A goal picks the position to move towards. A move can take several frames of input. */
enum {
    GOAL_OPPONENT,
    GOAL_PLATFORM,
    GOAL_ITEM
};

enum {
    CPU_IDLE,
    CPU_DASH,
    CPU_FORWARD_ATTACK,
    CPU_DROP,
    CPU_CROUCH_ATTACK,
    CPU_JUMP,
    CPU_RIGHT,
    CPU_LEFT,
    CPU_APPROACH,
    CPU_JUMP_RIGHT,
    CPU_JUMP_LEFT,
    CPU_SPECIAL3,
    CPU_JUMP_ATTACK
};

/* The computer player of a side (0x6C bytes), made by Fight_createController. */
typedef struct ComputerController {
    /* 0x00 */ Controller base;
    /* 0x08 */ s16 goal; /* GOAL_* */
    /* 0x0A */ s16 move; /* CPU_* */
    /* 0x0C */ s32 targetX;
    /* 0x10 */ s32 targetY;
    /* 0x14 */ u8 unk14[0x1C - 0x14];
    /* 0x1C */ Vec3 shapePosition; /* position of the nearest opponent collision shape */
    /* 0x28 */ u8 unk28[0x2C - 0x28];
    /* 0x2C */ Vec3 shapeKnockback; /* that shape's hitKnockback */
    /* 0x38 */ u8 unk38[0x3C - 0x38];
    /* 0x3C */ s32 shapeRadius; /* that shape's radius in 1/256ths */
    /* 0x40 */ s32 hasShape; /* whether ComputerController_findNearestShape found one */
    /* 0x44 */ s32 jumpedToTarget;
    /* 0x48 */ s32 dizzyRight;
    /* 0x4C */ s16 unk4C;
    /* 0x4E */ u16 flags; /* ground history and jump flags */
    /* 0x50 */ s16 moveFrames;
    /* 0x52 */ s16 frames;
    /* 0x54 */ s16 unk54;
    /* 0x56 */ s16 attackFrames;
    /* 0x58 */ s16 guardFrames;
    /* 0x5A */ s16 itemSlot; /* -1 for none */
    /* 0x5C */ s16 itemFrames;
    /* 0x5E */ s16 fallingFrames;
    /* 0x60 */ s16 opponentSafeFrames;
    /* 0x62 */ s16 backAwayFrames;
    /* 0x64 */ s32 jumpHeight;
    /* 0x68 */ s32 jumpDirection;
} ComputerController;

extern const VtableEntry COMPUTER_CONTROLLER_VTABLE[];

/* Constructs the computer player of side (its side object): clears its fields, 0x5A to -1. */
ComputerController *ComputerController_init(ComputerController *this, BattleSide *side) {
    Controller_init(&this->base, side);
    this->base.vtable = COMPUTER_CONTROLLER_VTABLE;
    this->goal = GOAL_OPPONENT;
    this->move = CPU_IDLE;
    this->hasShape = 0;
    this->flags = 0;
    this->moveFrames = 0;
    this->frames = 0;
    this->unk54 = 0;
    this->backAwayFrames = 0;
    this->attackFrames = 0;
    this->guardFrames = 0;
    this->unk4C = 0;
    this->itemSlot = -1;
    this->itemFrames = 0;
    this->fallingFrames = 0;
    return this;
}

/* Nonzero for the item kinds ComputerController_getButtons pursues. */
const s16 D_80065434[16] = {
    1, 0, 1, 0, 1, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 0, 0,
};

s32 ComputerController_findNearestShape(ComputerController *this, Fighter *fighter);
s32 addTowardButton(s32 flags, s32 direction);

static inline void setVerticalRay(Vec3 *start, Vec3 *end, const Vec3 *at, s32 x, s32 depth) {
    *end = *at;
    end->vx += x;
    *start = *end;
    end->vy += depth;
    start->vy -= 0x80;
}

static inline void setRay(Vec3 *start, Vec3 *end, s32 x, s32 bottom, s32 top, s32 z) {
    end->vx = x;
    start->vx = x;
    end->vz = z;
    start->vz = z;
    end->vy = top;
    start->vy = bottom;
}

/* The spawner's item list (game_0i.c). The computer reads kind as a signed byte. */
typedef struct ItemSlot {
    /* 0x0 */ u8 flags;
    /* 0x1 */ u8 kind;
    /* 0x2 */ s16 x;
    /* 0x4 */ s16 y;
    /* 0x6 */ s16 z;
} ItemSlot;

typedef struct ItemSlots {
    /* 0x00 */ s32 count;
    /* 0x04 */ ItemSlot slots[16];
} ItemSlots;

#define ITEM_SLOT_HIDDEN 2

ItemSlots *getItemSlots(void);

typedef struct St01FallingView {
    /* 0x000 */ u8 unk0[0xF7C];
    /* 0xF7C */ s16 fallingCount;
} St01FallingView;

s32 Fighter_isInvulnerable(Fighter *this);

static inline s32 finishMove(ComputerController *this, s32 buttons) {
    this->move = CPU_IDLE;
    this->moveFrames = 0;
    return buttons;
}

static inline s32 startMove(ComputerController *this, s32 move, s32 frames, s32 buttons) {
    this->move = move;
    this->moveFrames = frames;
    return buttons;
}

#define cseBarrier() __asm__ volatile("" : :)

/* Chooses the buttons held this frame. Rank rises with the difficulty, the phase and lost life, up to 36.
 * Its shortfall from 36 slows reactions. Positions used for aiming are in 1/256ths of the ray coordinates. */
s32 ComputerController_getButtons(ComputerController *this, Fighter *fighter) {
    Vec3 top;
    Vec3 opponentTop;
    Vec3 position;
    Vec3 rayEnd;
    Vec3 rayStart;
    Fighter *opponent = Fighter_getOpponent(fighter);
    s32 character = Fighter_getCharacter(fighter);
    s32 facing = Fighter_getFacing(fighter);
    s32 opponentFacing = Fighter_getFacing(opponent);
    s32 onGround = Fighter_isOnGround(fighter) != 0;
    s32 opponentOnGround = Fighter_isOnGround(opponent) != 0;
    s32 facingOpponent;
    s32 bodyState = Fighter_getBodyState(fighter)->state;
    s32 opponentAttackState = Fighter_getAttackState(opponent)->state;
    s32 opponentBodyState = Fighter_getBodyState(opponent)->state;
    BattleSide *side = Fighter_getBattleSide(fighter);
    Fight *fight = CURRENT_FIGHT;
    MersenneTwister *mt;
    s32 arena;
    s32 level;
    s32 rank;
    s32 handicap;
    s32 dx;
    s32 dy;
    s32 targetDx;
    s32 targetDy;
    s32 absDx;
    s32 absDy;
    s32 angle;
    s32 topDistance;
    s32 hadShape;
    s32 shapeNear;
    s32 jumpFlag;
    s32 floorHere;
    s32 floorOpponent;
    s32 floorBehind;
    s32 floorAhead;
    s32 wallAhead;
    s32 floorBelow;
    s32 buttons;
    ItemSlots *items;
    s32 random;
    s32 flag; /* reused for threats, special attacks and guarding */

    /* The match depends on separating the rank calculation from the arena and random generator setup. */
    rank = GAME_STATE.level * 12 + GAME_STATE.phase * 2;
    cseBarrier();
    mt = &RANDOM;
    arena = fight->arena;
    buttons = 0;
    if (side->life < 0x2000) {
        rank += 5;
    }
    {
        s32 adjustedRank = rank;

        if (side->life < 0x5000) {
            adjustedRank += 3;
        }
        level = adjustedRank;
        if (level > 0x24) {
            level = 0x24;
        }
    }
    this->frames++;
    fighter->unk4A0 = 0;
    handicap = 0x24 - level;
    ComputerController_findNearestShape(this, fighter);
    this->shapePosition.vx <<= 8;
    this->shapePosition.vy <<= 8;
    dx = opponent->position.vx - fighter->position.vx;
    dy = opponent->position.vy - fighter->position.vy;
    targetDx = dx;
    Fighter_getTopPosition(fighter, &top);
    Fighter_getOpponentTopPosition(fighter, &opponentTop);
    targetDy = dy;
    angle = ratan2((opponentTop.vy - top.vy) >> 4, (opponentTop.vx - top.vx) >> 4);
    absDx = abs(dx);
    absDy = abs(dy);
    angle &= 0xFFF;
    topDistance = ABS(opponentTop.vy - top.vy) << 8;
    top.vx <<= 8;
    top.vy <<= 8;
    top.vz <<= 8;
    shapeNear = 0;
    {
        s32 deltaX = this->shapePosition.vx - top.vx;
        s32 deltaY = this->shapePosition.vy - top.vy;
        s32 shapeDx = abs(deltaX);
        s32 shapeDy = abs(deltaY);
        s32 reach = (Fighter_getParams(fighter)->height << 8) + this->shapeRadius + 0x8000;

        hadShape = this->hasShape;
        this->moveFrames++;
        jumpFlag = 0;
        this->hasShape = 0;
        if (shapeDx < reach && shapeDy < reach) {
            shapeNear = hadShape != 0;
        }
    }

    if (bodyState == FIGHTER_STATE_DIZZY) {
        this->move = CPU_IDLE;
        if (this->moveFrames >= handicap >> 2) {
            this->moveFrames = 0;
            this->dizzyRight = this->dizzyRight != 1;
            if (this->dizzyRight) {
                return PAD_LEFT;
            }
            return PAD_RIGHT;
        }
        return 0;
    }

    /* Probe the floor here, behind, ahead and under the opponent, and the wall in front. */
    Fighter_getPosition(fighter, &position);
    setVerticalRay(&rayStart, &rayEnd, &position, 0, 0x1E00);
    floorHere = testMapRay(&rayStart, &rayEnd);
    setVerticalRay(&rayStart, &rayEnd, &position, -(facing << 8), 0xF00);
    floorBehind = testMapRay(&rayStart, &rayEnd);
    setVerticalRay(&rayStart, &rayEnd, &position, facing << 9, 0xF00);
    floorAhead = testMapRay(&rayStart, &rayEnd);
    rayEnd = position;
    rayEnd.vy -= 0x60;
    rayStart = rayEnd;
    rayEnd.vx += facing * 0x120;
    wallAhead = testMapRay(&rayStart, &rayEnd);
    Fighter_getOpponentPosition(fighter, &rayEnd);
    setRay(&rayStart, &rayEnd, rayEnd.vx, rayEnd.vy - 0x80, rayEnd.vy + 0x1E00, rayEnd.vz);
    floorOpponent = testMapRay(&rayStart, &rayEnd);
    floorBelow = Fighter_probeFloorBelow(fighter);
    facingOpponent = facing > 0 ? dx > 0 : dx < 0;

    this->flags = (this->flags & ~COMPUTER_GROUND_HISTORY) | ((this->flags & 7) << 1) | onGround;
    if (onGround) {
        if (bodyState != FIGHTER_STATE_JUMP && bodyState != FIGHTER_STATE_FALL) {
            this->jumpHeight = fighter->position.vy + 0x4000;
            this->flags &= ~0xF0;
            this->jumpedToTarget = 0;
        }
    } else {
        this->move = CPU_IDLE;
        this->moveFrames = 0;
    }

    /* Play the next frame of a queued move before choosing a new one. */
    switch (this->move) {
    case CPU_DASH:
        switch (this->moveFrames) {
        case 1:
            return 0;
        case 3:
            return 0;
        case 2:
        case 4:
            return addTowardButton(0, dx);
        }
        this->move = CPU_IDLE;
        this->moveFrames = 0;
        break;
    case CPU_FORWARD_ATTACK:
        if (Fighter_getOpponentInReach(fighter, 0)) {
            return finishMove(this, addTowardButton(PADRleft, dx));
        }
        this->move = CPU_IDLE;
        this->moveFrames = 0;
        break;
    case CPU_DROP:
        if (!floorBelow) {
            if (this->moveFrames < 31) {
                if (facing > 0) {
                    buttons = PAD_RIGHT;
                } else {
                    buttons = PAD_LEFT;
                }
                return buttons;
            }
            this->move = CPU_IDLE;
            this->moveFrames = 0;
        } else {
            this->move = CPU_IDLE;
            this->moveFrames = 0;
            if (onGround) {
                this->flags = (this->flags & ~COMPUTER_GROUND_HISTORY) | COMPUTER_NO_JUMP;
                return PAD_DOWN | PADRdown;
            }
        }
        break;
    case CPU_CROUCH_ATTACK:
        if (this->moveFrames == 1) {
            return PAD_DOWN;
        }
        if (this->moveFrames >= 2) {
            return finishMove(this, PAD_DOWN | PADRleft);
        }
        break;
    case CPU_JUMP:
        switch (this->moveFrames) {
        case 1:
            return 0;
        case 2:
            return finishMove(this, PADRdown);
        }
        break;
    case CPU_RIGHT:
        return finishMove(this, PAD_RIGHT);
    case CPU_LEFT:
        return finishMove(this, PAD_LEFT);
    case CPU_APPROACH:
        if (absDx > 0x18000) {
            buttons = addTowardButton(0, dx);
        } else {
            this->move = CPU_IDLE;
            this->moveFrames = 0;
        }
        break;
    case CPU_JUMP_RIGHT:
        switch (this->moveFrames) {
        case 1:
            return PAD_RIGHT;
        case 2:
            return finishMove(this, PAD_RIGHT | PADRdown);
        }
        break;
    case CPU_JUMP_LEFT:
        switch (this->moveFrames) {
        case 1:
            return PAD_LEFT;
        case 2:
            return finishMove(this, PAD_LEFT | PADRdown);
        }
        break;
    case CPU_SPECIAL3:
        return finishMove(this, PADR1);
    case CPU_JUMP_ATTACK:
        if (this->moveFrames == 1) {
            return PADRdown;
        }
        if (this->moveFrames == 2) {
            return finishMove(this, PAD_UP | PADRleft);
        }
        break;
    }

    if (this->goal == GOAL_PLATFORM && onGround) {
        this->goal = GOAL_OPPONENT;
    }

    /* Recover from a fall or head for another platform, according to the stage. */
    switch (arena) {
    case 0:
        if (fighter->position.vy > 0x11000 || !floorHere) {
            this->goal = GOAL_PLATFORM;
            if (fighter->position.vx > 0) {
                if (fighter->position.vx < 0x60000) {
                    this->targetX = 0x52A00;
                    this->targetY = 0x10000;
                } else {
                    this->targetX = 0x83000;
                    this->targetY = -0xFD00;
                }
            } else if (fighter->position.vx > -0x60000) {
                this->targetX = -0x52A00;
                this->targetY = 0x10000;
            } else {
                this->targetX = -0x83000;
                this->targetY = -0xFD00;
            }
        }
        break;
    case 1:
        if (((St01FallingView *)fight)->fallingCount != 0) {
            this->fallingFrames++;
            if (fighter->position.vx > -0xA0000 && fighter->position.vx < 0xA0000 && this->fallingFrames >= 0x4C) {
                this->goal = GOAL_PLATFORM;
                if (fighter->position.vx > 0) {
                    this->targetX = 0xD0000;
                } else {
                    this->targetX = -0xD0000;
                }
                this->targetY = -0x4C000;
            }
        } else {
            this->fallingFrames = 0;
        }
        break;
    case 3:
        if ((fighter->position.vx < -0x88000 || fighter->position.vx > 0x88000) && fighter->position.vy > -0x60000
            && !this->jumpedToTarget) {
            if (fighter->position.vx > 0) {
                this->targetX = 0x50000;
            } else {
                this->targetX = -0x50000;
            }
            this->targetY = -0x60000;
            this->goal = GOAL_PLATFORM;
            this->jumpedToTarget = 1;
        }
        if (fighter->position.vy > -0x30000 && !this->jumpedToTarget) {
            if (fighter->position.vx > 0) {
                this->targetX = 0x11000;
            } else {
                this->targetX = -0x11000;
            }
            this->targetY = -0x40000;
            this->goal = GOAL_PLATFORM;
            this->jumpedToTarget = 1;
        }
        break;
    case 4:
        if (!floorHere) {
            this->goal = GOAL_PLATFORM;
            if (fighter->position.vx > 0) {
                this->targetX = 0x50000;
                this->targetY = -0xB8D00;
            } else {
                this->targetX = -0x50000;
                this->targetY = -0xB8F00;
            }
            this->goal = GOAL_PLATFORM;
        }
        break;
    case 5:
        if (this->goal == GOAL_OPPONENT) {
            if (fighter->position.vy > -0x26000 && opponent->position.vy < -0x61600 && !this->jumpedToTarget) {
                if (fighter->position.vx < 0) {
                    this->targetX = -0x88000;
                    this->targetY = -0x61600;
                } else {
                    this->targetX = 0x89800;
                    this->targetY = -0x55000;
                }
                this->goal = GOAL_PLATFORM;
                this->jumpedToTarget = 1;
            } else if (fighter->position.vy > -0x62000 && opponent->position.vy < -0x87000 && !this->jumpedToTarget) {
                this->targetX = 0;
                this->targetY = -0x87300;
                this->goal = GOAL_PLATFORM;
                this->jumpedToTarget = 1;
            }
        }
        break;
    }

    /* Drop an expired or interrupted pursuit, then look for a nearby item the computer will use. */
    items = getItemSlots();
    if (this->goal == GOAL_ITEM && this->itemSlot >= 0) {
        if (items->slots[this->itemSlot].flags == 0 || ++this->itemFrames >= 0x97
            || bodyState == FIGHTER_STATE_FLINCH || bodyState == FIGHTER_STATE_AIR_FLINCH
            || bodyState == FIGHTER_STATE_KNOCKED_DOWN || bodyState == FIGHTER_STATE_DIZZY) {
            this->goal = GOAL_OPPONENT;
            this->itemSlot = -1;
        }
    }
    if (this->goal == GOAL_OPPONENT) {
        s32 nearest = -1;
        s32 nearestDistance = 0x1271000;
        s32 x = top.vx >> 8;
        s32 y = top.vy >> 8;
        s32 i;

        for (i = 0; i < 16; i++) {
            if (items->slots[i].flags != 0 && (s8)items->slots[i].kind < 15
                && D_80065434[(s8)items->slots[i].kind]) {
                s32 itemDx = ABS(x - items->slots[i].x);
                s32 itemDy = ABS(y - items->slots[i].y);

                if (itemDx < 0x1000 && itemDy < 0x1000) {
                    s32 distance = itemDx * itemDx + itemDy * itemDy;

                    if (distance < nearestDistance) {
                        nearest = i;
                        nearestDistance = distance;
                    }
                }
            }
        }
        random = mersenneTwisterGenerate(mt) & 0x1FF;
        if (nearestDistance <= 0x7FFFF || (nearest >= 0 && random == 0)) {
            this->goal = GOAL_ITEM;
            this->itemSlot = nearest;
            this->moveFrames = 0;
        }
    }
    if (this->goal == GOAL_ITEM) {
        s32 slot = this->itemSlot;

        {
            s32 x = items->slots[slot].x;
            s32 y;

            rayEnd.vx = x;
            y = items->slots[slot].y;
            rayEnd.vz = 0;
            rayStart.vx = x;
            rayStart.vz = 0;
            rayEnd.vy = y + 0x500;
            rayStart.vy = y - 0x80;
        }
        if (!testMapRay(&rayStart, &rayEnd)) {
            this->goal = GOAL_OPPONENT;
        } else {
            this->targetX = items->slots[slot].x << 8;
            this->targetY = items->slots[slot].y << 8;
            if ((items->slots[slot].flags & ITEM_SLOT_HIDDEN) && ABS(top.vx - this->targetX) < 0x10000
                && ABS(top.vy - this->targetY) < 0x10000 && (this->frames & 1)) {
                return PADRleft;
            }
        }
    }
    if (this->goal != GOAL_OPPONENT) {
        switch (arena) {
        case 0:
            if (fighter->position.vy > -0x40000) {
                if (fighter->position.vx > 0) {
                    targetDx = (fighter->position.vx > 0x2FFFF ? 0x60000 : 0x30000) - fighter->position.vx;
                } else {
                    targetDx = (fighter->position.vx > -0x30000 ? -0x30000 : -0x60000) - fighter->position.vx;
                }
            }
            targetDy = this->targetY - fighter->position.vy;
            break;
        case 1:
            if (this->targetY < -0x4D000 && fighter->position.vy > -0x4C000) {
                this->targetY = -0x4C000;
                if (this->targetX > 0) {
                    this->targetX = 0xD0000;
                } else {
                    this->targetX = -0xD0000;
                }
            }
            /* The match depends on a separate exit here. Falling through makes the default jump
             * reload the goal even when it is already in a register. */
            targetDx = this->targetX - fighter->position.vx;
            targetDy = this->targetY - fighter->position.vy;
            break;
        default:
            targetDx = this->targetX - fighter->position.vx;
            targetDy = this->targetY - fighter->position.vy;
            break;
        }
    }
    if (this->goal == GOAL_ITEM) {
        if (targetDx < -0x6000) {
            buttons |= PAD_LEFT;
        } else if (targetDx > 0x6000) {
            buttons |= PAD_RIGHT;
        }
    }

    if (bodyState != FIGHTER_STATE_JUMP && bodyState != FIGHTER_STATE_FALL && onGround && this->guardFrames == 0
        && (arena == 6 || (opponentOnGround && this->goal == GOAL_OPPONENT) || this->goal != GOAL_OPPONENT)) {
        if (targetDy > 0x20000 && (arena != 1 || fighter->position.vy <= -0x70000) && arena != 6
            && ((this->goal == GOAL_OPPONENT && targetDx < 0x20000 && targetDx > -0x20000)
                || (this->goal != GOAL_OPPONENT && targetDx < 0x3800 && targetDx > -0x3800))) {
            return startMove(this, CPU_DROP, 0, 0);
        }
        if (this->goal == GOAL_OPPONENT || this->goal == GOAL_ITEM) {
            if (targetDx < -0x6000) {
                buttons |= PAD_LEFT;
            }
            if (targetDx > 0x6000) {
                buttons |= PAD_RIGHT;
            }
        }
        if (wallAhead
            || (targetDy < -0xF800 && arena != 6
                && ((absDx <= 0x3FFFF && (this->goal == GOAL_OPPONENT || this->goal == GOAL_ITEM))
                    || this->goal == GOAL_PLATFORM))) {
            if (targetDx < -0x20000) {
                return startMove(this, CPU_JUMP_LEFT, 1, PAD_LEFT);
            }
            if (targetDx > 0x20000) {
                return startMove(this, CPU_JUMP_RIGHT, 1, PAD_RIGHT);
            }
            return startMove(this, CPU_JUMP, 1, 0);
        }
    } else if (!opponentOnGround && this->goal == GOAL_OPPONENT) {
        if (targetDx < -0x6000) {
            buttons |= PAD_LEFT;
        }
        if (targetDx > 0x6000) {
            buttons |= PAD_RIGHT;
        }
    }

    if (BattleSide_canEvolve(side) && onGround && this->guardFrames == 0) {
        this->move = CPU_IDLE;
        return buttons | PADR1;
    }
    if ((bodyState == FIGHTER_STATE_DASH_LEFT || bodyState == FIGHTER_STATE_DASH_RIGHT) && shapeNear) {
        return PADRdown;
    }
    if (absDx < 0x28000 && facingOpponent
        && (bodyState == FIGHTER_STATE_DASH_LEFT || bodyState == FIGHTER_STATE_DASH_RIGHT)) {
        return PADRleft;
    }
    if (this->goal == GOAL_OPPONENT && onGround && bodyState != FIGHTER_STATE_DASH_LEFT
        && bodyState != FIGHTER_STATE_DASH_RIGHT) {
        random = mersenneTwisterGenerate(mt) & 0xF;

        if (facing >= 0) {
            if (!facingOpponent) {
                if (random == 0) {
                    return PAD_LEFT | PADRdown;
                }
                return PAD_LEFT;
            }
        } else if (!facingOpponent) {
            if (random == 0) {
                return PAD_RIGHT | PADRdown;
            }
            return PAD_RIGHT;
        }
    }

    /* The last two ground samples are 10 when the fighter has just left the ground. */
    if ((this->flags & 3) == 2 && !(this->flags & COMPUTER_NO_JUMP)) {
        this->flags |= COMPUTER_JUMPED;
        if (floorOpponent) {
            if (targetDx < 0) {
                buttons = PAD_LEFT | PADRdown;
                this->jumpDirection = -1;
            } else {
                buttons = PAD_RIGHT | PADRdown;
                this->jumpDirection = 1;
            }
        } else {
            if (fighter->position.vx > 0) {
                buttons = PAD_LEFT | PADRdown;
                this->jumpDirection = -1;
            } else {
                buttons = PAD_RIGHT | PADRdown;
                this->jumpDirection = 1;
            }
        }
        return buttons;
    }

    switch (this->goal) {
    case GOAL_OPPONENT:
        if (opponent->position.vy < fighter->position.vy) {
            jumpFlag = 1;
        }
        break;
    case GOAL_PLATFORM:
        if (targetDx < -0x20000 || targetDx > 0x20000 || (targetDy < 0x20000 && !onGround)) {
            jumpFlag = 1;
        }
        /* fall through */
    case GOAL_ITEM:
        if ((targetDy < 0 && onGround) || (targetDy < 0x8000 && !onGround)) {
            jumpFlag = 1;
        }
        break;
    }

    if (bodyState == FIGHTER_STATE_JUMP) {
        if ((this->flags & 3) == 2 && !(this->flags & COMPUTER_NO_JUMP)) {
            if (this->flags & COMPUTER_JUMPED) {
                if (this->jumpDirection < 0) {
                    buttons |= PAD_LEFT;
                } else {
                    buttons |= PAD_RIGHT;
                }
                buttons |= PADRdown;
            }
        } else if (jumpFlag) {
            if (this->goal == GOAL_OPPONENT) {
                if (targetDx < -0x12000) {
                    buttons |= PAD_LEFT;
                }
                if (targetDx > 0x12000) {
                    buttons |= PAD_RIGHT;
                }
            } else {
                if (targetDx < -0x6000) {
                    buttons |= PAD_LEFT;
                }
                if (targetDx > 0x6000) {
                    buttons |= PAD_RIGHT;
                }
            }
            buttons |= PADRdown;
        }
        this->flags &= ~COMPUTER_AIR_JUMPED;
    }
    if (bodyState == FIGHTER_STATE_FALL) {
        if (!(this->flags & COMPUTER_NO_JUMP)) {
            s32 jump = 0;

            if (this->flags & COMPUTER_JUMPED) {
                if (this->jumpDirection < 0) {
                    buttons |= PAD_LEFT;
                } else {
                    buttons |= PAD_RIGHT;
                }
            } else {
                if (targetDx < -0x12000) {
                    buttons |= PAD_LEFT;
                }
                if (targetDx > 0x12000) {
                    buttons |= PAD_RIGHT;
                }
            }
            if (this->jumpHeight < fighter->position.vy) {
                jump = 1;
            }
            if (jumpFlag) {
                jump = 1;
            }
            if (!Fighter_isAttackIdle(fighter)) {
                return buttons;
            }
            if (jump) {
                if (this->flags & COMPUTER_AIR_JUMPED) {
                    return buttons | PADRdown;
                }
                this->flags |= COMPUTER_AIR_JUMPED;
                if (floorOpponent) {
                    if (targetDx < 0) {
                        buttons |= PAD_LEFT;
                        this->jumpDirection = -1;
                    } else {
                        buttons |= PAD_RIGHT;
                        this->jumpDirection = 1;
                    }
                } else {
                    if (fighter->position.vx > 0) {
                        buttons |= PAD_LEFT;
                        this->jumpDirection = -1;
                    } else {
                        buttons |= PAD_RIGHT;
                        this->jumpDirection = 1;
                    }
                }
                return buttons;
            }
        }
    }
    if (bodyState == FIGHTER_STATE_FALL && !floorHere) {
        if (floorAhead) {
            if (facing > 0) {
                buttons |= PAD_RIGHT;
            } else {
                buttons |= PAD_LEFT;
            }
        } else if (floorBehind) {
            if (facing < 0) {
                buttons |= PAD_RIGHT;
            } else {
                buttons |= PAD_LEFT;
            }
        }
    }

    if (this->guardFrames > 0) {
        if (!onGround) {
            this->guardFrames = 0;
        }
        if (Fighter_isInvulnerable(fighter)) {
            this->guardFrames = 0;
        }
        if (opponentBodyState == FIGHTER_STATE_GUARD || opponentBodyState == FIGHTER_STATE_CROUCH_GUARD
            || (facingOpponent && facing == opponentFacing)) {
            this->guardFrames = 0;
        }
        if (this->guardFrames > 0) {
            this->guardFrames--;
            if (Fighter_getOpponentInReach(fighter, 0) && level >= 0x14 && opponent->attackParts == 0) {
                this->move = CPU_FORWARD_ATTACK;
                this->moveFrames = 0;
                return addTowardButton(0, dx);
            }
            if (opponentBodyState == FIGHTER_STATE_CROUCH) {
                return PAD_DOWN | PADL1;
            }
            return PADL1;
        }
    }
    if (((opponentBodyState == FIGHTER_STATE_FALL && dy > 0) || !floorOpponent) && onGround) {
        return PADL1;
    }

    /* While committed to an attack or down, keep the movement input already chosen. */
    this->attackFrames++;
    if (!fighter->flags.bits.cancelable && !Fighter_isAttackIdle(fighter)) {
        return buttons;
    }
    switch (bodyState) {
    case FIGHTER_STATE_KNOCKED_DOWN:
        return buttons;
    case FIGHTER_STATE_KNOCKED_OUT:
        return buttons;
    }
    {
        flag = 0;

        if (!Fighter_getOpponentInReach(fighter, 2)) {
            if (opponentAttackState == FIGHTER_STATE_SPECIAL3 || opponentAttackState == FIGHTER_STATE_AIR_SPECIAL3) {
                flag = 1;
            }
        }
        if (absDy < 0x10000 && !Fighter_getOpponentInReach(fighter, 2)
            && ((facingOpponent && facing != opponentFacing) || (!facingOpponent && facing == opponentFacing))) {
            switch (character) {
            case CHARACTER_IMPERIALDRAMON:
            case CHARACTER_IMPERIALDRAMON_PALADIN_MODE:
            case CHARACTER_METALGARURUMON:
                if ((absDy < 0x10000 && opponentAttackState == FIGHTER_STATE_SPECIAL1)
                    || opponentAttackState == FIGHTER_STATE_AIR_SPECIAL1) {
                    flag = 1;
                }
                break;
            case CHARACTER_V_MON:
                if ((absDy < 0x20000 && absDx < 0x30000 && opponentAttackState == FIGHTER_STATE_SPECIAL1)
                    || opponentAttackState == FIGHTER_STATE_AIR_SPECIAL1) {
                    flag = 1;
                }
                break;
            }
        }
        if (character == CHARACTER_GOKUMON && arena == 6 && facingOpponent && !flag
            && (random = mersenneTwisterGenerate(mt) & 0x3F, random < level)
            && (shapeNear || (opponent->attackParts != 0 && absDx < 0x28000 && absDy < 0x10000))) {
            this->backAwayFrames = 0;
            return PADRup;
        }
        if (onGround) {
            if (!Fighter_isInvulnerable(fighter)
                && ((absDx < 0x25000 && absDy < 0x25000
                     && ((facingOpponent && facing != opponentFacing)
                         || (!facingOpponent && facing == opponentFacing) || absDx < 0x18000)
                     && !Fighter_isAttackIdle(opponent))
                    || shapeNear || flag)) {
                if (floorBehind) {
                    s32 choice;

                    random = mersenneTwisterGenerate(mt) & 0xF;
                    choice = mersenneTwisterGenerate(mt) & 0x3F;
                    if (choice == 1) {
                        return PADRdown;
                    }
                    if (choice == 2 && arena != 1 && arena != 6 && floorBelow) {
                        return startMove(this, CPU_DROP, 0, 0);
                    }
                    if (random < level - 8 && choice >= 3) {
                        if (Fighter_getOpponentInReach(fighter, 0) && facingOpponent
                            && (opponentBodyState == FIGHTER_STATE_GUARD
                                || opponentBodyState == FIGHTER_STATE_CROUCH_GUARD)) {
                            if (facing > 0) {
                                buttons = PAD_RIGHT | PADRleft;
                            } else {
                                buttons = PAD_LEFT | PADRleft;
                            }
                            return buttons;
                        }
                        if (character == CHARACTER_WARGREYMON || character == CHARACTER_BLACKWARGREYMON) {
                            this->guardFrames = 0x20;
                        } else {
                            this->guardFrames = (handicap >> 2) + 8;
                        }
                        return PADL1;
                    }
                } else {
                    random = mersenneTwisterGenerate(mt) & 3;

                    if (random == 0) {
                        return PADRdown;
                    }
                    if (random == 1 && facingOpponent) {
                        return addTowardButton(PADRdown, dx) | PADRdown;
                    }
                }
            }
        }
        if (onGround && this->backAwayFrames != 0 && !Fighter_getOpponentInReach(fighter, 2)
            && opponentBodyState != FIGHTER_STATE_DIZZY) {
            this->backAwayFrames--;
            buttons = 0;
            if (!facingOpponent) {
                buttons = addTowardButton(0, dx);
            }
            return buttons;
        }
        this->backAwayFrames = 0;
        if (!facingOpponent) {
            return buttons;
        }
        if (Fighter_isInvulnerable(opponent)) {
            if (++this->opponentSafeFrames < 0x28) {
                if (onGround) {
                    buttons = 0;
                }
                return buttons;
            }
        } else {
            this->opponentSafeFrames = 0;
        }
        if (fighter->itemEffect.kind >= 4 && fighter->itemEffect.kind <= 6 && absDy < 0x30000 && absDx < 0x50000
            && (angle < 0x200 || angle > 0xE00 || (angle > 0x600 && angle < 0xA00)) && (this->attackFrames & 1)) {
            return buttons | PADRright;
        }

        /* Consider the third special first. Its range and ground requirements vary by character. */
        if (BattleSide_canUseSpecial3(side) && (onGround || character == CHARACTER_GOKUMON)) {
            flag = 0;
            if (opponentBodyState == FIGHTER_STATE_DIZZY) {
                flag = 1;
            } else if (Fighter_isSingleForm(fighter)) {
                random = mersenneTwisterGenerate(mt) & 0x1FF;

                if (opponentBodyState == FIGHTER_STATE_FLINCH || opponentBodyState == FIGHTER_STATE_AIR_FLINCH) {
                    random >>= 3;
                }
                if (random < level + 1) {
                    flag = 1;
                }
            } else {
                s32 gauge;

                random = mersenneTwisterGenerate(mt) & 0x1FFF;

                if (opponentBodyState == FIGHTER_STATE_FLINCH || opponentBodyState == FIGHTER_STATE_AIR_FLINCH) {
                    random >>= 3;
                }
                gauge = side->gauge;
                if (random < level * 16 + ((0x10000 - gauge) >> 9)) {
                    flag = 1;
                }
            }
            if (flag) {
                switch (character) {
                case CHARACTER_DUKEMON:
                case CHARACTER_BEELZEBUMON:
                case CHARACTER_OMEGAMON:
                    if (absDy < 0x8000 && opponentOnGround) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                case CHARACTER_IMPERIALDRAMON:
                case CHARACTER_IMPERIALDRAMON_PALADIN_MODE:
                    if (absDx < 0x20000 && absDy < 0x8000 && opponentOnGround) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                case CHARACTER_SERAPHIMON:
                    if (Fighter_getOpponentInReach(fighter, 0) && opponentOnGround) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                case CHARACTER_SAKUYAMON:
                    if (absDx < 0x30000 && absDy < 0x30000) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                case CHARACTER_HOLYDRAMON:
                    if (absDx < 0x30000 && absDy < 0x10000 && opponentOnGround) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                case CHARACTER_GOKUMON:
                    if (absDx < 0x28000 && absDy < 0xC000) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                case CHARACTER_METALGARURUMON:
                case CHARACTER_WARGREYMON:
                    if (absDx > 0x38000 && absDx < 0x60000 && absDy < 0x20000) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                case CHARACTER_SAINTGARGOMON:
                case CHARACTER_STINGMON:
                case CHARACTER_BLACKWARGREYMON:
                    if (absDx > 0x20000 && absDx < 0x38000 && absDy < 0x10000) {
                        this->move = CPU_SPECIAL3;
                        return 0;
                    }
                    break;
                }
            }
        }
        {
            s32 attackReady = 0;

            if (this->attackFrames & 1) {
                if (this->attackFrames > ((handicap + 2) >> 1)) {
                    attackReady = 1;
                }
            }
            if (attackReady) {
                if (absDx > 0x30000 && absDy > 0x30000 && onGround
                    && ((angle > 0x900 && angle < 0xB00) || (angle > 0xD00 && angle < 0xF00))) {
                    switch (character) {
                    case CHARACTER_RENAMON:
                        this->attackFrames = 0;
                        return PAD_UP | PADRright;
                    case CHARACTER_SERAPHIMON:
                        this->attackFrames = 0;
                        return PADRup;
                    }
                }
                if ((angle > 0x100 && angle < 0x300) || (angle > 0x500 && angle < 0x700)) {
                    switch (character) {
                    case CHARACTER_RENAMON:
                        if (absDx > 0x30000 && absDy > 0x30000) {
                            this->attackFrames = 0;
                            return PADRright;
                        }
                        break;
                    case CHARACTER_SERAPHIMON:
                        if (absDx > 0x30000 && absDy > 0x30000 && !onGround) {
                            this->attackFrames = 0;
                            return PADRup;
                        }
                        break;
                    case CHARACTER_STINGMON:
                        if (absDx < 0x30000 && absDy < 0x30000 && !onGround) {
                            this->attackFrames = 0;
                            return PADRup;
                        }
                        return PADRright;
                    case CHARACTER_SAKUYAMON:
                        if (absDx < 0x30000 && absDy < 0x30000 && absDx < 0x60000 && absDy < 0x60000 && !onGround) {
                            this->attackFrames = 0;
                            return PADRup;
                        }
                        break;
                    }
                }
            }
            if (attackReady && onGround && absDx < 0x20000 && dy < -0xF000) {
                if (dy > -0x30000 && !opponentOnGround) {
                    switch (character) {
                    case CHARACTER_AGUMON:
                    case CHARACTER_IMPMON:
                    case CHARACTER_METALGARURUMON:
                    case CHARACTER_OMEGAMON:
                    case CHARACTER_RENAMON:
                    case CHARACTER_SAKUYAMON:
                    case CHARACTER_SAINTGARGOMON:
                    case CHARACTER_STINGMON:
                    case CHARACTER_TERRIERMON:
                    case CHARACTER_WORMMON:
                    case CHARACTER_GOKUMON:
                        return startMove(this, CPU_JUMP_ATTACK, 0, 0);
                    case CHARACTER_DUKEMON:
                    case CHARACTER_GABUMON:
                    case CHARACTER_GUILMON:
                    case CHARACTER_HOLYDRAMON:
                    case CHARACTER_BEELZEBUMON:
                    case CHARACTER_SERAPHIMON:
                        this->attackFrames = 0;
                        return PADRup;
                    case CHARACTER_WARGREYMON:
                    case CHARACTER_BLACKWARGREYMON:
                        this->attackFrames = 0;
                        return PAD_UP | PADRup;
                    default:
                        this->attackFrames = 0;
                        return PAD_UP | PADRleft;
                    }
                }
            }
        }

        /* At the end of the attack delay, choose a response to the guard, range and height difference. */
        if (this->attackFrames > handicap + 2) {
            this->attackFrames = 0;
            if (Fighter_getOpponentInReach(fighter, 0)) {
                if (onGround) {
                    flag = 0;
                    if (opponentBodyState == FIGHTER_STATE_GUARD) {
                        if ((random = mersenneTwisterGenerate(mt) & 1)) {
                            return startMove(this, CPU_CROUCH_ATTACK, 1, PAD_DOWN);
                        }
                        flag = 1;
                        if (character == CHARACTER_SAINTGARGOMON && (random = mersenneTwisterGenerate(mt) & 1)) {
                            return PADRup;
                        }
                    }
                    if (opponentBodyState == FIGHTER_STATE_CROUCH_GUARD) {
                        flag = 1;
                        if (character == CHARACTER_SAINTGARGOMON && (random = mersenneTwisterGenerate(mt) & 1)) {
                            return PADRup;
                        }
                        if (!(random = mersenneTwisterGenerate(mt) & 3)) {
                            return PAD_UP | PADRleft;
                        }
                    }
                    if (flag) {
                        if (facing > 0) {
                            buttons = PAD_RIGHT | PADRleft;
                        } else {
                            buttons = PAD_LEFT | PADRleft;
                        }
                        return buttons;
                    }
                }
            }
            if (absDx < 0x26000 && absDy <= 0x10000 && onGround) {
                random = mersenneTwisterGenerate(mt) & 0xF;
                switch (random) {
                case 0:
                    buttons = addTowardButton(PADRdown, dx);
                    break;
                case 1:
                case 2:
                    buttons = PAD_UP | PADRleft;
                    break;
                case 3:
                    if (character == CHARACTER_SAINTGARGOMON && Fighter_getOpponentInReach(fighter, 1)) {
                        buttons = PADRup;
                    } else {
                        buttons = PADRright;
                    }
                    break;
                case 4:
                    if (character != CHARACTER_SERAPHIMON) {
                        buttons = PADRup;
                        break;
                    }
                    /* fall through */
                case 5:
                    if (!Fighter_getOpponentInReach(fighter, 0) && opponentOnGround && floorAhead) {
                        buttons = 0;
                        this->move = CPU_DASH;
                        this->moveFrames = 1;
                        break;
                    }
                    if (Fighter_getOpponentInReach(fighter, 0) && opponentOnGround) {
                        if (facing > 0) {
                            buttons = PAD_RIGHT | PADRleft;
                        } else {
                            buttons = PAD_LEFT | PADRleft;
                        }
                        break;
                    }
                    /* fall through */
                case 6:
                case 7:
                    if (dy >= -0x7FFF) {
                        return startMove(this, CPU_CROUCH_ATTACK, 0, PAD_DOWN);
                    }
                    break;
                default:
                    if (dy < -0x8000) {
                        if (!(random & 1)) {
                            if (character == CHARACTER_DUKEMON) {
                                buttons = PADRup;
                            } else if (character == CHARACTER_GOKUMON) {
                                buttons = PADRup;
                                if ((random = mersenneTwisterGenerate(mt) & 1)) {
                                    buttons = PADRright;
                                }
                            } else {
                                buttons = PAD_UP | PADRleft;
                            }
                        } else {
                            buttons = PADRleft;
                        }
                    } else {
                        if (character == CHARACTER_GOKUMON) {
                            buttons = PADRup;
                            if ((random = mersenneTwisterGenerate(mt) & 3)) {
                                buttons = PADRright;
                            }
                        } else {
                            buttons = PADRleft;
                        }
                    }
                    break;
                }
            } else {
                if (onGround && dy < 0x8000 && !(random = mersenneTwisterGenerate(mt) & 7)) {
                    this->backAwayFrames = ((mersenneTwisterGenerate(mt) & 7) + 1) * 8;
                }
                if (dy > -0x20000 && dy < 0x8000 && absDx > 0x25000 && absDx < 0x40000 && onGround) {
                    random = mersenneTwisterGenerate(mt) & 0xF;
                    switch (random) {
                    case 0:
                        return addTowardButton(PADRdown, dx);
                    case 1:
                        return PADRdown;
                    case 2:
                    case 3:
                        if (floorAhead && opponentOnGround && !hadShape) {
                            this->move = CPU_DASH;
                            this->moveFrames = 0;
                        }
                        break;
                    default:
                        switch (character) {
                        case CHARACTER_HOLYDRAMON:
                            buttons = PADRup;
                            if (random & 1) {
                                buttons = PADRright;
                            }
                            return buttons;
                        case CHARACTER_BEELZEBUMON:
                        case CHARACTER_OMEGAMON:
                        case CHARACTER_SAKUYAMON:
                        case CHARACTER_GOKUMON:
                            return PADRup;
                        case CHARACTER_METALGARURUMON:
                        case CHARACTER_WARGREYMON:
                        case CHARACTER_BLACKWARGREYMON:
                            return PADRright;
                        }
                    }
                }
                if (absDy < 0xC000 && absDx > 0x25000 && onGround) {
                    random = mersenneTwisterGenerate(mt) & 0xF;
                    switch (random) {
                    case 0:
                        buttons = addTowardButton(PADRdown, dx);
                        break;
                    case 1:
                        buttons |= PADRdown;
                        break;
                    case 2:
                    case 3:
                        if (floorAhead && opponentOnGround && !hadShape) {
                            this->move = CPU_DASH;
                            this->moveFrames = 0;
                            break;
                        }
                        /* fall through */
                    case 4:
                        this->move = CPU_APPROACH;
                        break;
                    default:
                        switch (character) {
                        case CHARACTER_METALGARURUMON:
                            if ((random & 1) || !floorBehind) {
                                buttons = PADRright;
                            } else {
                                buttons = PADRup;
                            }
                            break;
                        case CHARACTER_GUILMON:
                        case CHARACTER_IMPERIALDRAMON:
                        case CHARACTER_IMPERIALDRAMON_PALADIN_MODE:
                        case CHARACTER_PATAMON:
                        case CHARACTER_STINGMON:
                        case CHARACTER_TAILMON:
                        case CHARACTER_TERRIERMON:
                        case CHARACTER_V_MON:
                        case CHARACTER_WORMMON:
                            if ((random & 1) || !floorOpponent || hadShape == 1) {
                                buttons = PADRright;
                            } else if (floorAhead) {
                                buttons = PADRup;
                            }
                            break;
                        case CHARACTER_GOKUMON:
                            if (floorAhead && floorOpponent && !hadShape) {
                                buttons = 0;
                                this->move = CPU_IDLE;
                                this->moveFrames = 1;
                            }
                            break;
                        case CHARACTER_DUKEMON:
                            if (floorAhead && floorOpponent && !hadShape) {
                                buttons = PADRright;
                            }
                            break;
                        default:
                            buttons = PADRright;
                            break;
                        }
                        /* The match depends on returning here. A break makes the switch share an earlier
                         * copy of the same special attack input. */
                        return buttons;
                    }
                } else if (!onGround && this->goal == GOAL_OPPONENT) {
                    if ((absDx < 0x18000 && dy < -0x10000 && dy > -0x30000 && !opponentOnGround)
                        || (absDx < 0x10000 && dy < -0x8000 && dy > -0x10000 && opponentOnGround)) {
                        if (character == CHARACTER_DUKEMON || character == CHARACTER_GUILMON) {
                            return PADRup;
                        }
                        if (character == CHARACTER_WARGREYMON || character == CHARACTER_BLACKWARGREYMON) {
                            return PAD_UP | PADRup;
                        }
                        return PAD_UP | PADRleft;
                    }
                    if (facingOpponent && absDx < 0x20000 && dy > 0x10000 && dy < 0x30000) {
                        return PAD_DOWN | PADRleft;
                    }
                    if (facingOpponent
                        && ((opponentOnGround && topDistance < 0x6000)
                            || (!opponentOnGround && topDistance < 0x10000))) {
                        if (absDx < 0x20000 && character == CHARACTER_GOKUMON) {
                            return PADRright;
                        }
                        random = mersenneTwisterGenerate(mt) & 1;
                        if (absDx < 0x18000 && random) {
                            return buttons | PADRleft;
                        }
                        switch (character) {
                        case CHARACTER_AGUMON:
                        case CHARACTER_GABUMON:
                        case CHARACTER_GUILMON:
                        case CHARACTER_IMPERIALDRAMON:
                        case CHARACTER_IMPERIALDRAMON_PALADIN_MODE:
                        case CHARACTER_IMPMON:
                        case CHARACTER_BEELZEBUMON:
                        case CHARACTER_OMEGAMON:
                        case CHARACTER_PATAMON:
                        case CHARACTER_SAINTGARGOMON:
                        case CHARACTER_SERAPHIMON:
                        case CHARACTER_TAILMON:
                            return PADRright;
                        case CHARACTER_V_MON:
                            if (floorOpponent) {
                                return PADRright;
                            }
                            break;
                        case CHARACTER_WARGREYMON:
                        case CHARACTER_BLACKWARGREYMON:
                            if (floorOpponent) {
                                return addTowardButton(PADRup, dx);
                            }
                            break;
                        case CHARACTER_HOLYDRAMON:
                        case CHARACTER_METALGARURUMON:
                            buttons = PADRup;
                            if ((random = mersenneTwisterGenerate(mt) & 1)) {
                                buttons = PADRright;
                            }
                            break;
                        case CHARACTER_TERRIERMON:
                        case CHARACTER_WORMMON:
                            if ((random = mersenneTwisterGenerate(mt) & 1)) {
                                buttons = PADRright;
                            } else if (floorOpponent) {
                                buttons = PADRup;
                            }
                            return buttons;
                        case CHARACTER_RENAMON:
                            return addTowardButton(PADRright, dx);
                        case CHARACTER_DUKEMON:
                        case CHARACTER_SAKUYAMON:
                        case CHARACTER_STINGMON:
                        case CHARACTER_GOKUMON:
                            if (!floorOpponent) {
                                buttons = PADRleft;
                            } else {
                                buttons = addTowardButton(PADRleft, dx);
                            }
                            break;
                        }
                        return buttons;
                    }
                }
            }
        }
    }
    return buttons;
}

#undef cseBarrier

/* Looks for the opponent's collision shape nearest to fighter's Fighter_getTopPosition point: keeps its position, its
 * hitKnockback and its radius (in 1/256ths), and returns whether there was one. */
s32 ComputerController_findNearestShape(ComputerController *this, Fighter *fighter) {
    Fight *fight = CURRENT_FIGHT;
    Vec3 point;
    CollisionSphere *shape;

    Fighter_getTopPosition(fighter, &point);
    this->hasShape = 0;
    /* The match depends on testing == 0: the game puts side 0's list in the branch's delay slot. */
    shape = shapeListFindNearest(Fighter_getSide(fighter) == 0 ? &fight->side1Shapes : &fight->side0Shapes, &point,
                                 &this->shapePosition);
    if (shape != NULL) {
        s32 x, y, z;

        this->hasShape = 1;
        /* The match depends on reading the three words before storing any, as vecCopy does. */
        x = shape->hitKnockback.vx;
        y = shape->hitKnockback.vy;
        z = shape->hitKnockback.vz;
        this->shapeKnockback.vx = x;
        this->shapeKnockback.vy = y;
        this->shapeKnockback.vz = z;
        this->shapeRadius = shape->radius << 8;
    }
    return this->hasShape;
}

/* Returns flags with PAD_RIGHT set when direction is not negative, else with PAD_LEFT. */
s32 addTowardButton(s32 flags, s32 direction) {
    /* The match depends on the early return for a negative direction (an if/else gives one exit). */
    if (direction < 0) {
        return flags | PAD_LEFT;
    }
    return flags | PAD_RIGHT;
}

/* The computer player's destructor: Controller's. */
void ComputerController_destroy(Controller *this, s32 flags) {
    Controller_destroy(this, flags);
}

const VtableEntry COMPUTER_CONTROLLER_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, ComputerController_getButtons),
    VTABLE_ENTRY(0, ComputerController_destroy),
    VTABLE_END,
};
