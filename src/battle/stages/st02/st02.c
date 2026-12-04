#include "common.h"
#include "battle/game_classes.h"
#include "battle/game.h"
#include "battle/stage_objects.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/math/random.h"
#include "engine/math/vector.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"
#include "stdio.h"

/* The entity class of virtual table D_800D4004. */
typedef struct Unk800D4FC8 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 unk18;
} Unk800D4FC8;

extern EntityVtable D_800D4004;

/* The text terminal on the stage's mesh 15 (St02Terminal_init, virtual table ST02_TERMINAL_VTABLE, 0x1F8 bytes).
 * Strings go into a ring of 0x100 characters (St02Terminal_print), which St02Terminal_putNextChar moves into a
 * grid of 12 rows of 16 characters at the cursor, scrolling the rows; St02Terminal_tick blinks the cursor. */
typedef struct St02Terminal {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Mesh *mesh;
    /* 0x01C */ s32 closed; /* while set, no text is added (st02_closeTerminal sets it) */
    /* 0x020 */ s32 frames; /* counts the ticks; bit 2 blinks the cursor */
    /* 0x024 */ s32 readIndex;
    /* 0x028 */ s32 writeIndex;
    /* 0x02C */ u8 queue[0x100];
    /* 0x12C */ s32 column; /* the cursor, 0 to 15 */
    /* 0x130 */ s32 row;    /* the cursor, 0 to 11, counted from topRow */
    /* 0x134 */ s32 topRow; /* the grid row shown first, which scrolling moves */
    /* 0x138 */ u8 grid[12][16];
} St02Terminal;

/* Arena 2's stage, "Turn" in STAGE_NAMES (StageTurn_init, virtual table STAGE_TURN_VTABLE): a Fight whose arena
 * turns about z with the fighters on it; its blocks go and come back, printing to a text terminal. */
typedef struct StageTurn {
    /* 0x000 */ Fight base;
    /* 0xD38 */ s32 phase; /* StageTurnPhase (StageTurn_tickScenery) */
    /* 0xD3C */ s32 angle; /* the arena's turn about z (st02_placeFighters, StageTurn_tick) */
    /* 0xD40 */ s32 turnLeft;    /* of the current turn, applied 0x20 a frame in TURN_PHASE_TURN */
    /* 0xD44 */ s32 boxPattern;  /* the row of D_800D394C the next falling boxes use, 0 to 2 */
    /* 0xD48 */ s32 phaseFrames; /* frames since the phase started */
    /* 0xD4C */ s32 roundOver;   /* Fight_isRoundOver, latched once set */
    /* 0xD50 */ u32 terminal; /* the St02Terminal's handle (StageTurn_startRound) */
    /* 0xD54 */ VECTOR fighterPoints[2]; /* a point per fighter, turned with the arena (st02_placeFighters) */
    /* 0xD74 */ s32 shakeFrames; /* frames of camera shake left (StageTurn_updateCamera) */
    /* 0xD78 */ s32 cameraWeight; /* the camera's easing weight, 0x1000 down to 0 (st02_startCameraSwing) */
} StageTurn;

/* StageTurn's scenery phases (StageTurn_tickScenery). */
typedef enum StageTurnPhase {
    TURN_PHASE_INTRO,     /* the terminal's first text */
    TURN_PHASE_COUNTDOWN, /* 90 frames counted down on the terminal */
    TURN_PHASE_WAIT,      /* a turn starts at random */
    TURN_PHASE_SWING,     /* the camera swings out, fighters frozen */
    TURN_PHASE_TURN,      /* the arena turns */
    TURN_PHASE_SETTLE,    /* 300 frames before the next wait */
} StageTurnPhase;

extern VtableEntry ST02_HIT_VTABLE[];
extern VtableEntry STAGE_TURN_VTABLE[];

/* the virtual tables the functions below install, and the data they read */
extern EntityVtable ST02_MESH_DRAWER_VTABLE;
extern EntityVtable ST02_MESH_MOVER_VTABLE;

/* A row of the table that StageTurn_startRound hands to createItemSpawner (ST02_POINTS, ended by unk0 = -1); x and y
 * receive the same row of D_800D40A4 transformed (st02_turnPoints). */
typedef struct Unk800D4114 {
    /* 0x0 */ s16 unk0;
    /* 0x2 */ s16 unk2;
    /* 0x4 */ s16 x;
    /* 0x6 */ s16 y;
    /* 0x8 */ s16 unk8;
} Unk800D4114;

extern VECTOR D_800D40A4[7];
extern Unk800D4114 ST02_POINTS[];

/* Transforms the seven points of D_800D40A4 by matrix and stores their x and y in ST02_POINTS's rows. */
void st02_turnPoints(MATRIX *matrix) {
    Unk800D4114 *row = ST02_POINTS;
    VECTOR *point = D_800D40A4;
    VECTOR out;
    s32 i;

    for (i = 6; i >= 0; i--) {
        matrixTransformVec(matrix, &out, point);
        point++;
        row->x = out.vx;
        row->y = out.vy;
        row++;
    }
}

/* Constructs the stage: Fight, with virtual table STAGE_TURN_VTABLE. */
StageTurn *StageTurn_init(StageTurn *this) {
    Fight_init(&this->base);
    this->base.vtable = STAGE_TURN_VTABLE;
    this->boxPattern = 0;
    return this;
}

INCLUDE_ASM("st02/nonmatchings/st02", StageTurn_startRound);

/* A block of the scenery (St02Block_init, virtual table ST02_BLOCK_VTABLE, 0x78 bytes), made for a node of the
 * stage's mesh scene (StageTurn_createNodeEntity): St02Block_tick hides the node and shows it again, telling the
 * St02Terminal. */
typedef struct St02Block {
    /* 0x00 */ Entity entity;
    /* 0x18 */ MeshScene *scene;
    /* 0x1C */ Mesh *mesh; /* the node's */
    /* 0x20 */ s32 node;
    /* 0x24 */ s32 unk24; /* bit 0 of an argument */
    /* 0x28 */ s32 state;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34; /* a count of frames */
    /* 0x38 */ char hideText[0x20]; /* "block -c%02d" with the node */
    /* 0x58 */ char showText[0x20]; /* "block -r%02d" with the node */
} St02Block;

/* The screen of node 15: its quads scroll at four angles (St02Screen_init, virtual table ST02_SCREEN_VTABLE,
 * 0xA0 bytes), made for a mesh of the stage (StageTurn_createNodeEntity). */
typedef struct St02Screen {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ s32 unk1C; /* 0x1000 down to -0x1200 by 0x10, again and again */
    /* 0x20 */ s32 unk20[32];
} St02Screen;

St02Block *St02Block_init(St02Block *this, MeshScene *scene, s32 node, s32 unk24);
StageMeshMover *St02MeshMover_init(StageMeshMover *this, Mesh *mesh, Vec3 *pos);
St02Screen *St02Screen_init(St02Screen *this, Mesh *mesh);
St02MeshDrawer *St02MeshDrawer_init(St02MeshDrawer *this, Mesh *mesh, Fight *owner);

/* The `new` of the St02MeshMover StageTurn_createNodeEntity makes for a mesh: entityOperatorNew's memory, constructed
 * for the mesh at pos. The match depends on pos passing through the inline's parameter, which puts its address in a
 * register before the allocation, as the game has it. */
static inline Entity *st02_newMeshMover(Mesh *mesh, Vec3 *pos) {
    return &St02MeshMover_init(entityOperatorNew(sizeof(StageMeshMover)), mesh, pos)->entity;
}

/* The stage's override of Fight_createNodeEntity: nodes 0 and 13 hide their mesh and get a block (St02Block, unk24 0),
 * 1 and 10-12 too (unk24 1); 4 and 7 get a St02MeshMover at the node's world translation; 2's mesh leaves the scene's
 * list and the node is hidden; 15 gets the St02Screen; 6, 8, 9 and 14 a St02MeshDrawer, added to the entities. Other
 * nodes get no entity. */
Entity *StageTurn_createNodeEntity(StageTurn *this, s32 node, MeshScene *meshScene) {
    Mesh *mesh;
    Vec3 pos;

    switch (node) {
        case 0:
        case 13:
            mesh = meshSceneGetMesh(meshScene, node);
            mesh->object.hidden = 1;
            return &St02Block_init(entityOperatorNew(sizeof(St02Block)), meshScene, node, 0)->entity;
        case 1:
        case 10:
        case 11:
        case 12:
            mesh = meshSceneGetMesh(meshScene, node);
            mesh->object.hidden = 1;
            return &St02Block_init(entityOperatorNew(sizeof(St02Block)), meshScene, node, 1)->entity;
        case 4:
        case 7: {
            MATRIX *matrix;
            s32 x, y, z;

            mesh = meshSceneGetMesh(meshScene, node);
            matrix = meshSceneGetWorldMatrix(meshScene, node);
            x = matrix->t[0];
            y = matrix->t[1];
            z = matrix->t[2];
            pos.vx = x;
            pos.vy = y;
            pos.vz = z;
            return st02_newMeshMover(mesh, &pos);
        }
        case 2: {
            Mesh *removed = meshScene->meshes[node];

            listRemove(&removed->object.link);
            meshSceneHideNode(meshScene, node);
            return NULL;
        }
        case 15:
            mesh = meshSceneGetMesh(meshScene, node);
            return &St02Screen_init(entityOperatorNew(sizeof(St02Screen)), mesh)->entity;
        case 6:
        case 8:
        case 9:
        case 14:
            mesh = meshSceneGetMesh(meshScene, node);
            Fight_addEntity(&this->base,
                            &St02MeshDrawer_init(entityOperatorNew(sizeof(St02MeshDrawer)), mesh, &this->base)->entity);
            break;
    }
    return NULL;
}

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3864);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D394C);
/* The terminal's texts (pointers into .rodata, after D_800D3864's four turn angles). */
extern u8 *D_800D84B8;    /* the intro */
extern u8 *D_800D84BC;    /* after the countdown */
extern u8 *D_800D84C0[4]; /* one per turn */
extern u8 *D_800D84D0;    /* after a turn's text */
extern u8 *D_800D84D4;    /* when the turn is done */
extern u8 *D_800D84D8;    /* when the round is over */

extern s32 D_800D3864[4];      /* the angle of each turn: -0x400, 0x400, -0x800, 0x800 */
extern VECTOR D_800D394C[3][4]; /* the positions of the four falling boxes, per pattern */

/* The sounds of the turns. */
enum {
    ST02_SOUND_TURN_START = 0x5C, /* with a short shake */
    ST02_SOUND_TURN_STOP = 0x5D,  /* with a long shake */
    ST02_SOUND_ALARM = 0x5E,      /* on the swing's first odd frames */
};

void st02_startCameraSwing(StageTurn *this);
void st02_printText(StageTurn *this, u8 *text);
void st02_printTextAt(StageTurn *this, u8 *text, s32 column, s32 row);
void st02_closeTerminal(StageTurn *this);
void func_800D4DE4(StageTurn *this);
void st02_placeFighters(StageTurn *this);
struct Unk800D554C *func_800D554C(struct Unk800D554C *this, MeshScene *scene, Vec3 *position);
struct Unk800D73E8 *func_800D73E8(struct Unk800D73E8 *this, Mesh *mesh, s32 flags);

/* The four box positions of a pattern. The match depends on the table passing through this parameter: its address is
 * then made before the index is read, which leaves the scheduler a free slot for the loop counter before the call. */
static inline VECTOR *st02_getBoxPattern(VECTOR (*patterns)[4], s32 pattern) {
    return patterns[pattern];
}

/* The stage's scenery tick: the terminal's intro and countdown, then every so often a random turn of the arena: its
 * text, the screen mesh's entity (Unk800D73E8), four falling boxes (Unk800D554C), the camera swing with fighters
 * frozen, the turn by 0x20 a frame, and a wait of 300 frames. The text when the round is over closes the terminal. */
void StageTurn_tickScenery(StageTurn *this) {
    char text[8];
    MeshScene *meshScene;
    s32 turn;
    s32 i;

    Fight_tickScenery(&this->base);
    if (this->roundOver == 0) {
        this->roundOver = Fight_isRoundOver(&this->base);
        if (this->roundOver != 0) {
            st02_printText(this, D_800D84D8);
            st02_closeTerminal(this);
        }
    }
    switch (this->phase) {
        case TURN_PHASE_INTRO:
            if (this->phaseFrames == 0) {
                st02_printText(this, D_800D84B8);
            }
            if (this->phaseFrames > 50) {
                this->phase = TURN_PHASE_COUNTDOWN;
            }
            break;
        case TURN_PHASE_COUNTDOWN:
            if (this->phaseFrames <= 90) {
                sprintf(text, "%02d", 90 - this->phaseFrames);
                st02_printTextAt(this, text, 9, 8);
            }
            if (this->phaseFrames == 90) {
                st02_printText(this, D_800D84BC);
            }
            if (this->phaseFrames > 120) {
                this->phase = TURN_PHASE_WAIT;
            }
            break;
        case TURN_PHASE_WAIT: {
            Mesh *screen;
            VECTOR *position;

            if (func_8006F144(&this->base) != 0) {
                break;
            }
            if (Fight_random(&this->base) & 0x1FF) {
                break;
            }
            turn = Fight_random(&this->base) & 3;
            st02_printText(this, D_800D84C0[turn]);
            this->turnLeft = D_800D3864[turn];
            meshScene = Fight_getMeshScene(&this->base);
            screen = meshSceneGetMesh(meshScene, 15);
            /* 0x34 and 0xC0: the sizes of Unk800D73E8 and Unk800D554C */
            Fight_addStageEntity(&this->base, NEW_ENTITY(0x34, func_800D73E8, screen, turn));
            st02_printText(this, D_800D84D0);
            position = st02_getBoxPattern(D_800D394C, this->boxPattern);
            for (i = 0; i < 4; i++) {
                Fight_addStageEntity(&this->base, NEW_ENTITY(0xC0, func_800D554C, meshScene, (Vec3 *)position));
                position++;
            }
            this->boxPattern++;
            if (this->boxPattern >= 3) {
                this->boxPattern = 0;
            }
            Fight_freezeFighters(&this->base);
            st02_startCameraSwing(this);
            this->phaseFrames = 0;
            this->phase = TURN_PHASE_SWING;
            break;
        }
        case TURN_PHASE_SWING:
            if (func_8006F144(&this->base) != 0) {
                return;
            }
            st02_startCameraSwing(this);
            if ((this->phaseFrames & 1) && this->phaseFrames < 8) {
                soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_ALARM, 0);
            }
            if (this->phaseFrames > 60) {
                func_800D4DE4(this);
                this->shakeFrames = 0x18;
                this->phase = TURN_PHASE_TURN;
                soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_TURN_START, 0);
            }
            break;
        case TURN_PHASE_TURN:
            if (func_8006F104(&this->base) != 0) {
                return;
            }
            if (!Fight_isRoundOver(&this->base)) {
                st02_startCameraSwing(this);
            }
            if (this->turnLeft != 0) {
                s32 step = this->turnLeft < 0 ? -0x20 : 0x20;

                this->turnLeft -= step;
                this->angle += step;
                func_8006F1C4(&this->base, this->angle);
                st02_placeFighters(this);
            } else {
                st02_printText(this, D_800D84D4);
                this->phaseFrames = 0;
#if VERSION_US
                /* the fighters stay frozen once the round is over */
                if (!Fight_isRoundOver(&this->base)) {
                    Fight_unfreezeFighters(&this->base);
                }
#else
                Fight_unfreezeFighters(&this->base);
#endif
                /* The match depends on cameraFocus cleared before the other two stores: the 0x1000's register then
                 * keeps this tail and TURN_PHASE_SWING's from cross-jumping into one. */
                this->base.cameraFocus = 0;
                this->shakeFrames = 0x30;
                this->cameraWeight = 0x1000;
                this->phase = TURN_PHASE_SETTLE;
                soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_TURN_STOP, 0);
            }
            break;
        case TURN_PHASE_SETTLE:
            if (this->phaseFrames > 300) {
                this->phase = TURN_PHASE_WAIT;
            }
            break;
    }
    this->phaseFrames++;
}

/* Not matched yet. Fight_tick, then the arena turned by its angle (matrixInitRotationZ, st02_turnPoints) and, unless
 * phase is TURN_PHASE_TURN, each fighter raised to at least twice the halfword at 0x2 of its Fighter_getParams table minus 0x900
 * (Fighter_getPosition, Fighter_setPosition when y is lower). A draft written so is 11 differences off: the game
 * keeps 0x900 in a register ($s4) set before the loop, where GCC subtracts it as an addiu. A constant in a local
 * (before the loop or in it) and the expression twice with one Fighter_getParams call did not change that. */
INCLUDE_ASM("st02/nonmatchings/st02", StageTurn_tick);

/* The stage's override of Fight_isFallen: whether a
 * character's position (Fight_catchFalls passes it) has a y greater than 0x1200. */
s32 StageTurn_isFallen(StageTurn *this, Vec3 *position) {
    return position->vy > 0x1200;
}

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3A2C);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3A3C);
INCLUDE_ASM("st02/nonmatchings/st02", StageTurn_updateCamera);

/* Starts the camera's state 3 (StageTurn_updateCamera) with its weight at 0x1000, unless it is in it already. */
void st02_startCameraSwing(StageTurn *this) {
    if (this->base.cameraFocus != 3) {
        this->base.cameraFocus = 3;
        this->cameraWeight = 0x1000;
    }
}

void St02Terminal_print(St02Terminal *this, u8 *text);
void St02Terminal_printAt(St02Terminal *this, u8 *text, s32 startColumn, s32 row);

/* Adds text to the St02Terminal entity's queue (St02Terminal_print), or forgets its handle once it is gone. */
void st02_printText(StageTurn *this, u8 *text) {
    St02Terminal *terminal = (St02Terminal *)getEntityByHandle(this->terminal);

    if (terminal != NULL) {
        St02Terminal_print(terminal, text);
    } else {
        this->terminal = 0;
    }
}

/* Writes text into the St02Terminal entity's grid at column, row (St02Terminal_printAt), or forgets its handle once
 * it is gone. */
void st02_printTextAt(StageTurn *this, u8 *text, s32 column, s32 row) {
    St02Terminal *terminal = (St02Terminal *)getEntityByHandle(this->terminal);

    if (terminal != NULL) {
        St02Terminal_printAt(terminal, text, column, row);
    } else {
        this->terminal = 0;
    }
}

/* Sets the St02Terminal entity closed (no more text), or forgets its handle once it is gone. */
void st02_closeTerminal(StageTurn *this) {
    St02Terminal *terminal = (St02Terminal *)getEntityByHandle(this->terminal);

    if (terminal != NULL) {
        terminal->closed = 1;
    } else {
        this->terminal = 0;
    }
}

/* Holds *value within -limit..limit.
 * The match depends on the ternary reading *value in place: the read and the store then sit in different blocks
 * and keep the two address registers of the game (vy is read through the point, stored through this pointer). */
static inline void clampToLimit(long *value, s32 limit) {
    *value = *value < -limit ? -limit : *value > limit ? limit : *value;
}

/* Keeps each fighter's point on the arena (st02_placeFighters' inverse): its position turned back by the arena's
 * angle, x and y held within 0x8C0 less its height of the center, z 0. */
void func_800D4DE4(StageTurn *this) {
    MATRIX rotation;
    VECTOR position;
    VECTOR *point;
    s32 side;
    s32 limit;

    matrixInitRotationZ(&rotation, this->angle);
    matrixInvertRigid(&rotation, &rotation);
    for (side = 0; side < 2; side++) {
        Fighter *fighter = Fight_getFighter(&this->base, side);

        limit = 0x8C0 - Fighter_getParams(fighter)->height;
        func_8007A650(fighter, (Vec3 *)&position);
        point = &this->fighterPoints[side];
        matrixTransformVec(&rotation, point, &position);
        clampToLimit(&point->vx, limit);
        clampToLimit(&point->vy, limit);
        point->vz = 0;
    }
}

/* Puts each fighter at its point turned by the arena's angle, raised by the halfword at 0x2 of
 * its Fighter_getParams table, and clears its 0x3A4 and 0x3B0. */
void st02_placeFighters(StageTurn *this) {
    MATRIX rotation;
    VECTOR position;
    s32 side;

    matrixInitRotationZ(&rotation, this->angle);
    for (side = 0; side < 2; side++) {
        Fighter *fighter = Fight_getFighter(&this->base, side);

        matrixTransformVec(&rotation, &position, &this->fighterPoints[side]);
        position.vy += Fighter_getParams(fighter)->height;
        Fighter_setPosition(fighter, (Vec3 *)&position);
        fighter->velocity.vx = 0;
        fighter->velocity.vy = 0;
        fighter->velocity.vz = 0;
        fighter->velocityPad = 0;
    }
}

/* Constructs an entity of the class of virtual table D_800D4004. */
Unk800D4FC8 *func_800D4FC8(Unk800D4FC8 *this) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D4004;
    this->unk18 = 0;
    return this;
}

/* Unk800D4FC8's tick: adds 0x40 to 0x18. */
void func_800D5004(Unk800D4FC8 *this) {
    this->unk18 += 0x40;
}

/* Not matched yet (BLOCKED.md): Unk800D4FC8's draw, a green floor grid of lines that scrolls with 0x18 (LINE_G3s
 * across in steps of z, clipped LINE_G2s along it), each point the greener the nearer it is to x 0 and z 0. */
INCLUDE_ASM("st02/nonmatchings/st02", func_800D5018);

/* A hit of the stage (St02Hit_init): game.bin's Hit without its owner, derived from CollisionOwner. */
typedef struct St02Hit {
    /* 0x00 */ CollisionOwner base;
    /* 0x04 */ s32 damage; /* HIT_DAMAGE_MASK, with flags above it */
    /* 0x08 */ s32 kind;
    /* 0x0C */ Vec3 knockback;
} St02Hit;

/* St02Hit's slot 0x08 (game's Hit_apply one field earlier): adds its damage (saturating at HIT_DAMAGE_MASK), its
 * kind and its knockback into sum, whose flags it merges with its own. */
void St02Hit_apply(St02Hit *this, CollisionSphere *sum) {
    u32 flags = (this->damage | sum->hitDamage) & ~HIT_DAMAGE_MASK;
    s32 count = (this->damage & HIT_DAMAGE_MASK) + (sum->hitDamage & HIT_DAMAGE_MASK);
    s32 x, y, z;

    if (count > HIT_DAMAGE_MASK) {
        count = HIT_DAMAGE_MASK;
    }
    sum->hitDamage = flags | count;
    sum->hitKind += this->kind;
    /* The match depends on vecAddInPlace's shape: the three words read before any is written */
    x = sum->hitKnockback.vx;
    y = sum->hitKnockback.vy;
    z = sum->hitKnockback.vz;
    x += this->knockback.vx;
    y += this->knockback.vy;
    z += this->knockback.vz;
    sum->hitKnockback.vx = x;
    sum->hitKnockback.vy = y;
    sum->hitKnockback.vz = z;
}

/* The entity class func_800D554C constructs for a stage object (mesh scene, position): a St02Hit part
 * at 0x18, a mesh of node 2 of the scene at 0x80 and the mesh's world position at 0x84 (func_800D5C24). */
typedef struct Unk800D554C {
    /* 0x00 */ Entity entity;
    /* 0x18 */ St02Hit unk18;
    /* 0x30 */ u8 unk30[0x34 - 0x30];
    /* 0x34 */ CollisionSphere part; /* of radius 0x80 at the position, for unk18; disabled at construction */
    /* 0x7C */ MeshScene *scene; /* meshSceneRelocateNodeTmd, meshSceneGetMesh */
    /* 0x80 */ Mesh *mesh;
    /* 0x84 */ Vec3 unk84;  /* its y falls by func_800D5964's steps */
    /* 0x90 */ u8 unk90[0x94 - 0x90];
    /* 0x94 */ Vec3 position;
    /* 0xA0 */ u8 unkA0[0xA4 - 0xA0];
    /* 0xA4 */ s32 fallSpeed; /* func_80079C1C's velocity.vy (func_800D5964) */
    /* 0xA8 */ s32 state;      /* func_800D57A0: 0 blinks on the arena, 1 falls, 2 has landed */
    /* 0xAC */ s32 burst;      /* set when it lands or is hit (func_800D5A1C); the next tick deletes it */
    /* 0xB0 */ s32 frames;     /* in the state */
    /* 0xB4 */ s32 lit;        /* blinkPhase went past 0x100 this frame (func_800D5AF8) */
    /* 0xB8 */ s32 blinkPhase; /* random at construction, + blinkRate a frame, kept below 0x100 */
    /* 0xBC */ s32 blinkRate;  /* + 5 a frame while it waits, up to 0x100 */
} Unk800D554C;

extern VtableEntry D_800D3F9C[];
extern EntityVtable D_800D3FBC;

void func_800D5B30(Unk800D554C *this);
void func_800D5BC4(Unk800D554C *this);
void func_800D5C24(Unk800D554C *this);

/* Constructs an Unk800D554C at position for a mesh scene: its St02Hit (damage 0x40004000, kind 4, no knockback;
 * the derived class's table D_800D3F9C), a disabled CollisionSphere for it, the mesh of node 2 added to the scene's
 * group, a random blinkPhase, then func_800D5C24, func_800D5B30 and func_800D5BC4. */
Unk800D554C *func_800D554C(Unk800D554C *this, MeshScene *scene, Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0x40000);
    /* St02Hit_init(&this->unk18, 0x40004000, &ZERO_VECTOR, 4), inline (the vector read before any store). The match
     * depends on its own vx, vy, vz in this block, apart from the position's x, y, z below. */
    {
        s32 vx, vy, vz;

        this->unk18.base.vtable = ST02_HIT_VTABLE;
        this->unk18.damage = 0x40004000;
        this->unk18.kind = 4;
        vx = ZERO_VECTOR.vx;
        vy = ZERO_VECTOR.vy;
        vz = ZERO_VECTOR.vz;
        this->unk18.knockback.vx = vx;
        this->unk18.knockback.vy = vy;
        this->unk18.knockback.vz = vz;
    }
    this->unk18.base.vtable = D_800D3F9C;
    this->entity.vtable = &D_800D3FBC;
    CollisionSphere_init(&this->part, position, 0x80, &this->unk18);
    this->part.flags.bits.disabled = 1;
    this->part.entity = &this->entity;
    this->scene = scene;
    this->mesh = meshInit(operatorNew(sizeof(Mesh)), meshSceneRelocateNodeTmd(scene, 2), 0);
    groupAddChild(&scene->group, &this->mesh->object);
    this->lit = 0;
    this->blinkPhase = mersenneTwisterGenerate(&RANDOM) & 0xFF;
    this->blinkRate = 0;
    /* The match depends on the position read before the four zero stores. */
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->fallSpeed = 0;
    this->state = 0;
    this->burst = 0;
    this->frames = 0;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    func_800D5C24(this);
    func_800D5B30(this);
    func_800D5BC4(this);
    return this;
}

/* Deletes a scene object through its virtual destructor (engine scene_graph.c's inline). */
static inline void sceneObjectDelete(SceneObject *object) {
    if (object != NULL) {
        object->vtable->destroy.func((u8 *)object + object->vtable->destroy.delta, DESTROY_DELETE);
    }
}

/* Unk800D554C's destructor: takes its mesh out of the scene and deletes it, then its member's and its base's
 * destructors, inlined, and entityDestroy. */
void func_800D56AC(Unk800D554C *this, s32 flags) {
    ListNode *link;

    this->unk18.base.vtable = D_800D3F9C;
    this->entity.vtable = &D_800D3FBC;
    listRemove(&this->mesh->object.link);
    sceneObjectDelete(&this->mesh->object);
    this->part.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->part.link) written out: the match depends on this access order, as in st04's
     * func_800D8618 */
    link = &this->part.link;
    this->part.link.next->prev = this->part.link.prev;
    link->prev->next = this->part.link.next;
    this->part.link.next = link;
    this->part.link.prev = link;
    this->unk18.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

s32 func_800D5964(Unk800D554C *this, StageTurn *stage);
void func_800D5AF8(Unk800D554C *this);
void func_800D5C00(Unk800D554C *this);
void func_800D5A64(Unk800D554C *this);

/* Unk800D554C's tick: deleted once burst. While it waits, its blink speeds up by 5 a frame (to 0x100) and, when the
 * stage's phase is TURN_PHASE_SETTLE, it leaves the arena's transform, gets its world position, joins the stage's
 * shapes and shows its mesh. While it falls: from frame 8 its sphere is live, knocking up and towards the centre; each
 * step of its fall moves the sphere with it, and landing bursts it into particles. The match depends on the knockback built in a
 * local and assigned whole. */
void func_800D57A0(Unk800D554C *this, StageTurn *stage) {
    Vec3 knockback;

    if (this->burst != 0) {
        entityDelete(&this->entity);
        return;
    }
    switch (this->state) {
    case 0:
        this->blinkRate += 5;
        if (this->blinkRate >= 0x100) {
            this->blinkRate = 0x100;
        }
        if (stage->phase == TURN_PHASE_SETTLE) {
            func_800D5C00(this);
            func_800D5C24(this);
            Fight_addStageShape(&stage->base, &this->part.link);
            this->mesh->object.hidden = 0;
            this->frames = 0;
            this->state++;
        }
        func_800D5AF8(this);
        break;
    case 1:
        if (this->frames == 8) {
            this->part.flags.bits.disabled = 0;
            knockback.vx = this->unk84.vx < 0 ? 0x2000 : -0x2000;
            knockback.vy = -0x4000;
            knockback.vz = 0;
            this->unk18.knockback = knockback;
        }
        if (func_800D5964(this, stage)) {
            func_800D5A64(this);
            this->burst = 1;
            this->part.flags.bits.disabled = 0;
            this->state++;
        }
        this->part.position = this->unk84;
        func_800D5B30(this);
        break;
    }
    this->frames++;
}

/* One step of its fall: gravity 0x71C on a mass of 0x18000 (func_80079C1C) moves unk84's y by the step in 1/256ths
 * and keeps the speed in fallSpeed; returns castMapRay's result for the ray from the old point 0x80 below unk84 to the
 * new one (the vector of the step then holds the ray's end). The tick passes the stage too, unused. */
s32 func_800D5964(Unk800D554C *this, StageTurn *stage) {
    Vec3 from;
    Vec3 move;
    Vec3 velocity;
    Vec3 force;

    from.vx = this->unk84.vx;
    from.vy = this->unk84.vy + 0x80;
    from.vz = 0;
    velocity.vx = 0;
    velocity.vy = this->fallSpeed;
    velocity.vz = 0;
    force.vx = 0;
    force.vy = 0x71C;
    force.vz = 0;
    func_80079C1C(&move, &velocity, &force, 0x18000);
    this->fallSpeed = velocity.vy;
    this->unk84.vy += move.vy >> 8;
    move.vx = this->unk84.vx;
    move.vy = this->unk84.vy + 0x80;
    move.vz = 0;
    return castMapRay(&move, &from);
}

void func_800D5A64(Unk800D554C *this);

/* The override of its St02Hit part's first method: adds that part into sum, and the first time
 * also spawns func_800D5A64's particles. */
void func_800D5A1C(Unk800D554C *this, CollisionSphere *sum) {
    St02Hit_apply(&this->unk18, sum);
    if (this->burst == 0) {
        func_800D5A64(this);
    }
    this->burst = 1;
}

/* Spawns the entity of ParticleBurst_init at 0x84 (radius 0x30, colour 0x808080), as a sibling, and plays
 * sound 0x4D. */
void func_800D5A64(Unk800D554C *this) {
    Entity *child = allocEntityMemory(0x3C);

    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 3, &this->unk84, 0x30, 0x80, -0x18, 0x808080);
    }
    entityAddSibling(&this->entity, child);
    soundControlPlaySound(&SOUND_CONTROL, 0x4D, 0);
}

/* Adds blinkRate to blinkPhase; lit says whether it went past 0x100 (which it then takes off). */
void func_800D5AF8(Unk800D554C *this) {
    this->blinkPhase += this->blinkRate;
    if (this->blinkPhase >= 0x100) {
        this->blinkPhase -= 0x100;
        this->lit = 1;
    } else {
        this->lit = 0;
    }
}

/* Not matched yet. Puts the mesh's matrix at no rotation at unk84 (the shape of st03's meshSetPosition), then
 * invalidates it again and copies its local MatrixWords (32 bytes) onto itself as two block moves of four loads then
 * four stores, which GCC 2.95.2 does not emit (see scene_graph.c): assigning the MatrixWords or its MATRIX gives
 * word-by-word copies, 58 differences. */
INCLUDE_ASM("st02/nonmatchings/st02", func_800D5B30);

/* Attaches its mesh's transform to the scene's mesh 15 (the one StageTurn_startRound gives the St02Terminal). */
void func_800D5BC4(Unk800D554C *this) {
    Mesh *parent = meshSceneGetMesh(this->scene, 0xF);

    transformAttach(&this->mesh->object.transform, &parent->object.transform);
}

/* Detaches its mesh's transform (transformDetach). */
void func_800D5C00(Unk800D554C *this) {
    transformDetach(&this->mesh->object.transform);
}

INCLUDE_ASM("st02/nonmatchings/st02", func_800D5C24);

INCLUDE_ASM("st02/nonmatchings/st02", func_800D5D04);

void func_800D5E58(Unk800D554C *this);

/* While it waits (state 0): calls func_800D5E58 and hides its mesh while lit is clear. */
void func_800D5DF0(Unk800D554C *this) {
    if (this->state > 0) {
        return;
    }
    if (this->lit == 0) {
        func_800D5E58(this);
    }
    this->mesh->object.hidden = (this->lit == 0);
}

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3A4C);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3B4C);
INCLUDE_ASM("st02/nonmatchings/st02", func_800D5E58);

extern EntityVtable ST02_BLOCK_VTABLE;

/* Constructs an St02Block for node of scene, with bit 0 of unk24, and writes its two texts. */
St02Block *St02Block_init(St02Block *this, MeshScene *scene, s32 node, s32 unk24) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_BLOCK_VTABLE;
    this->scene = scene;
    this->mesh = meshSceneGetMesh(scene, node);
    this->node = node;
    this->unk24 = unk24 & 1;
    this->state = 0;
    this->unk2C = 0x80;
    this->unk30 = 0x1000;
    this->unk34 = 0;
    sprintf(this->hideText, "block -c%02d", node);
    sprintf(this->showText, "block -r%02d", node);
    return this;
}

/* The sounds of a block. */
enum {
    ST02_SOUND_BLOCK_SHOW = 0x5F, /* it comes back */
    ST02_SOUND_BLOCK_HIDE = 0x60, /* it goes */
};

s32 func_800D6298(St02Block *this, StageTurn *stage);

/* St02Block's tick: once func_800D6298 has held for 61 frames it hides the node (ST02_SOUND_BLOCK_HIDE), then
 * eases unk30 to 0x2000 and unk2C to 0 until the count runs out (ST02_SOUND_BLOCK_SHOW), then raises unk2C back to 0x80
 * and shows the node; each step sends its text to the St02Terminal entity. */
void St02Block_tick(St02Block *this, StageTurn *stage) {
    switch (this->state) {
    case 0:
        if (func_800D6298(this, stage)) {
            this->unk34++;
            if (this->unk34 >= 0x3D) {
                meshSceneHideNode(this->scene, this->node);
                this->unk2C = 0x400;
                st02_printText(stage, this->hideText);
                soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_BLOCK_HIDE, 0);
                this->state++;
            }
        } else {
            this->unk34--;
            if (this->unk34 < 0) {
                this->unk34 = 0;
            }
        }
        break;
    case 1:
        this->unk30 += (0x2000 - this->unk30) >> 2;
        this->unk2C += -this->unk2C >> 2;
        this->unk34--;
        if (this->unk34 <= 0) {
            this->unk30 = 0x1000;
            this->unk2C = 0;
            st02_printText(stage, this->showText);
            soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_BLOCK_SHOW, 0);
            this->state++;
        }
        break;
    case 2:
        this->unk2C += 4;
        if (this->unk2C > 0x80) {
            meshSceneShowNode(this->scene, this->node);
            this->unk2C = 0x80;
            this->state = 0;
        }
        break;
    }
}

INCLUDE_ASM("st02/nonmatchings/st02", func_800D6298);

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3C8C);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3CCC);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3D2C);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3D7C);
INCLUDE_ASM("st02/nonmatchings/st02", St02Block_draw);

/* Constructs a St02MeshMover for a mesh of the stage and where it is (StageTurn_createNodeEntity). */
StageMeshMover *St02MeshMover_init(StageMeshMover *this, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_MESH_MOVER_VTABLE;
    this->mesh = mesh;
    /* The match depends on reading the whole position before writing it (as vecCopy). */
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->motion = 0;
    this->frame = 0;
    return this;
}

/* St02MeshMover's destructor. */
void St02MeshMover_destroy(Entity *this, s32 flags) {
    this->vtable = &ST02_MESH_MOVER_VTABLE;
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St02MeshMover's tick: turns its mesh about z by motion, which grows by 0xC0, and counts its frames. */
void St02MeshMover_tick(StageMeshMover *this) {
    Mesh *mesh = this->mesh;

    mesh->object.transform.valid = 0;
    matrixSetRotationZ(&mesh->object.transform.local.m, this->motion);
    this->motion += 0xC0;
    this->frame++;
}

/* The entity class func_800D6924 constructs (virtual table D_800D3F24). */
typedef struct Unk800D6924 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ u8 unk24[4];
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30; /* bit 0 of an argument */
} Unk800D6924;

extern EntityVtable D_800D3F24;

/* Constructs an Unk800D6924 at position, with unk2C and bit 0 of unk30.
 * The match depends on reading the three words before storing any, as vecCopy does. */
Unk800D6924 *func_800D6924(Unk800D6924 *this, Vec3 *position, s32 unk2C, s32 unk30) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3F24;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->unk28 = 0;
    this->unk2C = unk2C;
    this->unk30 = unk30 & 1;
    return this;
}

/* Unk800D6924's tick: steps unk28 through 0 to 3 and adds 0x10 to unk2C. */
void func_800D69A8(Unk800D6924 *this) {
    this->unk28 = (this->unk28 + 1) & 3;
    this->unk2C += 0x10;
}

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3DFC);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3E1C);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3E20);
INCLUDE_ASM("st02/nonmatchings/st02", func_800D69C8);

extern EntityVtable ST02_TERMINAL_VTABLE;

void St02Terminal_clearQueue(St02Terminal *this);
void St02Terminal_clearGrid(St02Terminal *this);

/* Constructs the terminal for mesh, then clears its queue and its grid. */
St02Terminal *St02Terminal_init(St02Terminal *this, Mesh *mesh) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_TERMINAL_VTABLE;
    this->mesh = mesh;
    this->closed = 0;
    this->frames = 0;
    St02Terminal_clearQueue(this);
    St02Terminal_clearGrid(this);
    return this;
}

void St02Terminal_putNextChar(St02Terminal *this);

/* Moves two characters of the queue into the grid, then draws the cursor, '_' or ' ' by turns. */
void St02Terminal_tick(St02Terminal *this) {
    s32 i;
    s32 row;

    for (i = 1; i >= 0; i--) {
        St02Terminal_putNextChar(this);
    }
    row = (this->topRow + this->row) % 12;
    this->grid[row][this->column] = (this->frames & 4) ? ' ' : '_';
    this->frames++;
}

void St02Terminal_clearRow(St02Terminal *this, s32 row);

/* Ends the cursor's line: a 0 at the cursor, then column 0 of the next row. */
static inline void endLine(St02Terminal *this, s32 gridRow) {
    this->grid[gridRow][this->column] = 0;
    this->column = 0;
    this->row++;
}

/* Moves the next character of the queue into the grid at the cursor: '\n' ends the line, as a 0 does after some
 * text unless the terminal is closed; past column 15 the cursor wraps, and past row 11 the grid scrolls up a row
 * (the top one cleared). The match depends on the switch with its default case first (the game lays the bodies out
 * default, '\n', '\0', the two endLine copies cross-jumped into one tail). */
void St02Terminal_putNextChar(St02Terminal *this) {
    s32 gridRow;
    u8 c;

    if (this->readIndex == this->writeIndex) {
        return;
    }
    c = this->queue[this->readIndex++];
    gridRow = (this->topRow + this->row) % 12;
    if (this->readIndex >= 0x100) {
        this->readIndex = 0;
    }
    switch (c) {
    default:
        this->grid[gridRow][this->column++] = c;
        if (this->column >= 16) {
            this->column = 0;
            this->row++;
        }
        break;
    case '\n':
        endLine(this, gridRow);
        break;
    case '\0':
        if (this->column != 0 && !this->closed) {
            endLine(this, gridRow);
        }
        break;
    }
    if (this->row >= 12) {
        this->row = 11;
        St02Terminal_clearRow(this, this->topRow);
        this->topRow++;
        if (this->topRow >= 12) {
            this->topRow = 0;
        }
    }
}

/* Empties the queue. */
void St02Terminal_clearQueue(St02Terminal *this) {
    s32 i = 0xFF;
    u8 *p = &this->queue[0xFF];

    /* The match depends on setting the count before the pointer. */
    for (; i >= 0; i--) {
        *p-- = 0;
    }
    this->readIndex = 0;
    this->writeIndex = 0;
}

/* Empties the grid and puts the cursor and the first shown row back at the top. */
void St02Terminal_clearGrid(St02Terminal *this) {
    s32 row;
    s32 next;
    s32 i;

    /* The match depends on working the next row out before the row's loop: the game keeps it in $a2 and moves it
     * into row ($a1) after. */
    for (row = 0; row < 12; row = next) {
        next = row + 1;
        for (i = 15; i >= 0; i--) {
            this->grid[row][i] = 0;
        }
    }
    this->column = 0;
    this->row = 0;
    this->topRow = 0;
}

/* Clears a row of the grid. */
void St02Terminal_clearRow(St02Terminal *this, s32 row) {
    s32 i;

    for (i = 15; i >= 0; i--) {
        this->grid[row][i] = 0;
    }
}

/* Clamps a field to 0..count - 1 through a pointer to it: the match depends on the stores going through that
 * pointer (its address is computed before the clamp). */
#define CLAMP_INDEX(field, count)                                                       \
    {                                                                                   \
        s32 *value = &(field);                                                          \
        *value = (*value < 0) ? 0 : ((*value >= (count)) ? (count) - 1 : *value);       \
    }

/* Erases the cursor and moves it to column, row (clamped to the grid). */
void St02Terminal_moveCursor(St02Terminal *this, s32 column, s32 row) {
    s32 gridRow = (this->topRow + this->row) % 12;

    this->grid[gridRow][this->column] = 0;
    this->column = column;
    this->row = row;
    CLAMP_INDEX(this->column, 16);
    CLAMP_INDEX(this->row, 12);
}

/* Adds text, with its terminating 0, to the queue (unless the terminal is closed). */
void St02Terminal_print(St02Terminal *this, u8 *text) {
    if (this->closed == 0) {
        s32 i = this->writeIndex;

        do {
            this->queue[i] = *text;
            i++;
            if (i >= 0x100) {
                i = 0;
            }
        } while (*text++ != 0);
        this->writeIndex = i;
    }
}

/* Writes text into the grid from column, row (counted from topRow) on, wrapping at the end of a line, until the text
 * ends or the last row is full; nothing while the terminal is closed. The first character is written before any
 * test. The match depends on the character read into c (one more insn in the loop when stmt.c's expand_end_loop
 * looks for the exit test: it stops 30 insns in and moves the row test to the top, the game's layout) and on the
 * column cursor copied inside the if (the game copies the param after the topRow load). */
void St02Terminal_printAt(St02Terminal *this, u8 *text, s32 startColumn, s32 row) {
    if (this->closed == 0) {
        s32 topRow = this->topRow;
        s32 column = startColumn;
        s32 gridRow;
        u8 c;

        do {
            c = *text++;
            gridRow = (topRow + row) % 12;
            this->grid[gridRow][column] = c;
            column++;
            if (column >= 16) {
                column = 0;
                row++;
            }
        } while (*text != '\0' && row < 12);
    }
}

INCLUDE_ASM("st02/nonmatchings/st02", St02Terminal_draw);

/* The entity class of virtual table D_800D3ED4 (0x34 bytes), made for the stage mesh 15 (StageTurn_tickScenery). */
typedef struct Unk800D73E8 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ s32 unk1C; /* bits 0 and 1 of an argument */
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 state;
    /* 0x30 */ s32 unk30; /* frames left in state 1 */
} Unk800D73E8;

extern EntityVtable D_800D3ED4;

/* Constructs an Unk800D73E8 for mesh; bit 1 of flags makes it wait 0x7C frames instead of 0x5C. */
Unk800D73E8 *func_800D73E8(Unk800D73E8 *this, Mesh *mesh, s32 flags) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &D_800D3ED4;
    this->mesh = mesh;
    this->unk1C = flags & 3;
    this->unk20 = 0x990;
    this->unk24 = 0x990;
    this->unk28 = 0;
    this->state = 0;
    this->unk30 = (flags & 2) ? 0x7C : 0x5C;
    return this;
}

/* Unk800D73E8's tick: eases 0x20 and 0x24 to 0x264, raises 0x28 by 8 up to 0x80, waits,
 * then grows 0x20 and 0x24 and lowers 0x28 by 8 until it deletes itself. */
void func_800D746C(Unk800D73E8 *this) {
    this->unk20 += (0x264 - this->unk20) >> 2;
    this->unk24 += (0x264 - this->unk24) >> 2;
    switch (this->state) {
    case 0:
        this->unk28 += 8;
        if (this->unk28 >= 0x80) {
            this->state = 1;
        }
        break;
    case 1:
        this->unk30--;
        if (this->unk30 < 0) {
            this->state = 2;
        }
        break;
    case 2:
        this->unk20 += 0x40;
        this->unk24 += 0x20;
        this->unk28 -= 8;
        if (this->unk28 <= 0) {
            entityDelete(&this->entity);
        }
        break;
    }
}

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3E24);
INCLUDE_ASM("st02/nonmatchings/st02", func_800D7574);

extern EntityVtable ST02_SCREEN_VTABLE;

/* Constructs an St02Screen for mesh: unk20[i] = i up to 8, the rest of unk20 -1. */
St02Screen *St02Screen_init(St02Screen *this, Mesh *mesh) {
    s32 *table;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_SCREEN_VTABLE;
    this->mesh = mesh;
    this->unk1C = 0x1000;
    /* The match depends on taking the table's address before the two loops. */
    table = this->unk20;
    for (i = 8; i >= 0; i--) {
        table[i] = i;
    }
    for (i = 9; i < 32; i++) {
        table[i] = -1;
    }
    return this;
}

/* St02Screen's tick: lowers unk1C by 0x10, back to 0x1000 once below -0x1200. */
void St02Screen_tick(St02Screen *this) {
    this->unk1C -= 0x10;
    if (this->unk1C < -0x1200) {
        this->unk1C = 0x1000;
    }
}

void func_800D7918(St02Screen *this, s32 arg, s32 angle);
void func_800D7BAC(St02Screen *this, s32 arg, s32 angle);

/* St02Screen's draw: func_800D7BAC then func_800D7918 at the angles 0, 0x400, 0x800 and 0xC00. */
void St02Screen_draw(St02Screen *this, s32 arg) {
    s32 angle;

    for (angle = 0; angle < 0x1000; angle += 0x400) {
        func_800D7BAC(this, arg, angle);
        func_800D7918(this, arg, angle);
    }
}

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3E30);
INCLUDE_ASM("st02/nonmatchings/st02", func_800D7918);

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3E40);
INCLUDE_ASM("st02/nonmatchings/st02", func_800D7BAC);

/* Clips a quad (corners 0 and 2 on the left, 1 and 3 on the right) to x 0..0x1000, moving the texture's left
 * or right u to match; -1 when it is wholly outside. */
s32 func_800D7F38(SVECTOR *corners, u8 *left, u8 *right) {
    s32 x1 = corners[1].vx;
    s32 x0;

    if (x1 <= 0) {
        return -1;
    }
    x0 = corners[0].vx;
    if (x0 >= 0x1000) {
        return -1;
    }
    if (x0 < 0) {
        corners[2].vx = 0;
        corners[0].vx = 0;
        *left = *right - (x1 >> 4);
    } else if (x1 > 0x1000) {
        corners[3].vx = 0x1000;
        corners[1].vx = 0x1000;
        *right = *left + ((0x1000 - x0) >> 4);
    }
    return 0;
}

/* Constructs a St02MeshDrawer for a mesh and the Fight whose entity group will hold it (StageTurn_createNodeEntity). */
St02MeshDrawer *St02MeshDrawer_init(St02MeshDrawer *this, Mesh *mesh, Fight *owner) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_MESH_DRAWER_VTABLE;
    this->mesh = mesh;
    this->owner = owner;
    return this;
}

INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3E54);
INCLUDE_ASM("st02/nonmatchings/st02", St02MeshDrawer_draw);

/* The stage's destructor: Fight's. */
void StageTurn_destroy(StageTurn *this, s32 flags) {
    Fight_destroy(&this->base, flags);
}

/* The destructor of the entity class of vtable D_800D4004, which func_800D4FC8 installs. */
void func_800D8230(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St02Hit's destructor: CollisionOwner's, inlined. */
void St02Hit_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Constructs a St02Hit with its damage, knockback and kind (game's Hit_init). */
St02Hit *St02Hit_init(St02Hit *this, s32 damage, Vec3 *knockback, s32 kind) {
    s32 x, y, z;

    this->base.vtable = ST02_HIT_VTABLE;
    this->damage = damage;
    this->kind = kind;
    x = knockback->vx;
    y = knockback->vy;
    z = knockback->vz;
    this->knockback.vx = x;
    this->knockback.vy = y;
    this->knockback.vz = z;
    return this;
}

/* Sets the hit's knockback. The match depends on reading the three words before storing any, as vecCopy does. */
void St02Hit_setKnockback(St02Hit *this, Vec3 *knockback) {
    s32 x = knockback->vx;
    s32 y = knockback->vy;
    s32 z = knockback->vz;

    this->knockback.vx = x;
    this->knockback.vy = y;
    this->knockback.vz = z;
}

/* St02Block's destructor. */
void St02Block_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The destructor of the entity class of vtable D_800D3F24, which func_800D6924 installs. */
void func_800D8344(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St02Terminal's destructor. */
void St02Terminal_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Closes the terminal, as st02_closeTerminal does (no caller or table names it; the type is
 * assumed from that). */
void func_800D83D4(St02Terminal *this) {
    this->closed = 1;
}

/* The destructor of the entity class of vtable D_800D3ED4, which func_800D73E8 installs. */
void func_800D83E0(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St02Screen's destructor. */
void St02Screen_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* St02MeshDrawer's destructor. */
void St02MeshDrawer_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* The overlay is one object: its .rodata is the functions' data in their order (included above each function that
 * reads it, the C's strings and jump tables among it), then the virtual tables and the tables read through them */
INCLUDE_RODATA("st02/nonmatchings/st02", ST02_MESH_DRAWER_VTABLE);
INCLUDE_RODATA("st02/nonmatchings/st02", ST02_SCREEN_VTABLE);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3ED4);
INCLUDE_RODATA("st02/nonmatchings/st02", ST02_TERMINAL_VTABLE);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3F24);
INCLUDE_RODATA("st02/nonmatchings/st02", ST02_MESH_MOVER_VTABLE);
INCLUDE_RODATA("st02/nonmatchings/st02", ST02_BLOCK_VTABLE);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3F9C);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D3FBC);
INCLUDE_RODATA("st02/nonmatchings/st02", ST02_HIT_VTABLE);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D4004);
INCLUDE_RODATA("st02/nonmatchings/st02", STAGE_TURN_VTABLE);
INCLUDE_RODATA("st02/nonmatchings/st02", D_800D40A4);
INCLUDE_RODATA("st02/nonmatchings/st02", ST02_POINTS);
