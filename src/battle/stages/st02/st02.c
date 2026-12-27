#include "common.h"
#include "battle/game_classes.h"
#include "battle/game.h"
#include "battle/stage_objects.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim/build_line_f4.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim/build_line_g3.h"
#include "engine/gfx/prim/build_poly_f4.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/scene_graph.h"
#include "engine/math/block_copy.h"
#include "engine/math/random.h"
#include "engine/math/sin_cos.h"
#include "engine/math/vector.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"
#include "stdio.h"

/* A grid of lines that scrolls (St02Grid_init, virtual table ST02_GRID_VTABLE, 0x1C bytes), made by
 * StageTurn_startRound. */
typedef struct St02Grid {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 scroll; /* + 0x40 a tick */
} St02Grid;

extern const EntityVtableData ST02_GRID_VTABLE;

/* Sets a matrix's translation t to v (game_0g.c's). */
static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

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
    /* 0xD44 */ s32 boxPattern;  /* the row of ST02_BOX_PATTERNS the next St02Box use, 0 to 2 */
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

extern const VtableEntry ST02_HIT_VTABLE[];
extern const VtableEntry STAGE_TURN_VTABLE[];

/* the virtual tables the functions below install, and the data they read */
extern const EntityVtableData ST02_MESH_DRAWER_VTABLE;
extern const EntityVtableData ST02_MESH_MOVER_VTABLE;

extern const VECTOR ST02_ITEM_SPAWN_POSITIONS[7]; /* the spawn points' positions at angle 0 */
extern const ItemSpawnPoint ST02_ITEM_SPAWN_POINTS[];

/* Turns the seven ST02_ITEM_SPAWN_POSITIONS by matrix (the arena's turn) into the x and y of
 * ST02_ITEM_SPAWN_POINTS. */
void st02_turnPoints(MATRIX *matrix) {
    /* the table is const data that the game turns in place */
    ItemSpawnPoint *row = (ItemSpawnPoint *)ST02_ITEM_SPAWN_POINTS;
    const VECTOR *point = ST02_ITEM_SPAWN_POSITIONS;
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

St02Grid *St02Grid_init(St02Grid *this);
St02Terminal *St02Terminal_init(St02Terminal *this, Mesh *mesh);
struct St02SpinningSprite *St02SpinningSprite_init(struct St02SpinningSprite *this, Vec3 *position, s32 angle,
                                                   s32 look);

/* A round's start: Fight_startRound, the node entities, the bounds, the St02Terminal on mesh 15 (its handle in
 * terminal), its own fields cleared (angle 0, Fight_setMapAngle), six St02SpinningSprite in a ring, the St02Grid and
 * the item spawner. */
void StageTurn_startRound(StageTurn *this) {
    Mesh *screen;
    St02Terminal *terminal;
    VECTOR position;
    Vec3 *pos;
    s32 angle;
    s32 look;
    s32 z;

    Fight_startRound(&this->base);
    Fight_createNodeEntities(&this->base);
    this->base.hasBackground = 0;
    Fight_setBounds(&this->base, -0x1000, 0x1000, -0x1000, 0x1000, 0);
    screen = meshSceneGetMesh(Fight_getMeshScene(&this->base), 0xF);
    terminal = St02Terminal_init(entityOperatorNew(sizeof(St02Terminal)), screen);
    Fight_addStageEntity(&this->base, &terminal->entity);
    this->terminal = entityGetHandle(&terminal->entity);
    this->phase = 0;
    this->angle = 0;
    this->turnLeft = 0;
    this->phaseFrames = 0;
    this->roundOver = 0;
    this->fighterPoints[0].vx = 0;
    this->fighterPoints[0].vy = 0;
    this->fighterPoints[0].vz = 0;
    this->fighterPoints[0].pad = 0;
    this->fighterPoints[1].vx = 0;
    this->fighterPoints[1].vy = 0;
    this->fighterPoints[1].vz = 0;
    this->fighterPoints[1].pad = 0;
    Fight_setMapAngle(&this->base, 0);
    this->shakeFrames = 0;
    this->cameraWeight = 0;
    look = 0;
    angle = 0;
    pos = (Vec3 *)&position;
    for (; angle < 0x1000; angle += 0x2AB) {
        /* 0x34: the size of a St02SpinningSprite */
        struct St02SpinningSprite *sprite = entityOperatorNew(0x34);

        position.vx = COS_SIN_TABLE[angle & 0xFFF].sin;
        z = 0x400;
        position.vy = COS_SIN_TABLE[angle & 0xFFF].cos;
        position.vz = z;
        Fight_addStageEntity(&this->base,
                             (Entity *)St02SpinningSprite_init(sprite, pos, Fight_random(&this->base) & 0xFFF,
                                                               look ^= 1));
    }
    Fight_addStageEntity(&this->base, &St02Grid_init(entityOperatorNew(sizeof(St02Grid)))->entity);
    createItemSpawner(&this->base, ST02_ITEM_SPAWN_POINTS, 3);
}

/* A block of the scenery (St02Block_init, virtual table ST02_BLOCK_VTABLE, 0x78 bytes), made for a node of the
 * stage's mesh scene (StageTurn_createNodeEntity): St02Block_tick hides the node and shows it again, telling the
 * St02Terminal. */
typedef struct St02Block {
    /* 0x00 */ Entity entity;
    /* 0x18 */ MeshScene *scene;
    /* 0x1C */ Mesh *mesh; /* the node's */
    /* 0x20 */ s32 node;
    /* 0x24 */ s32 shape; /* 0 or 1: which outline St02Block_draw draws (StageTurn_createNodeEntity) */
    /* 0x28 */ s32 state; /* St02BlockState */
    /* 0x2C */ s32 brightness; /* of the outline, 0x80 while shown */
    /* 0x30 */ s32 scale; /* of the outline, 0x1000 = 1 (matrixScale) */
    /* 0x34 */ s32 frames; /* stood on while shown, then counted down while gone */
    /* 0x38 */ char hideText[0x20]; /* "block -c%02d" with the node */
    /* 0x58 */ char showText[0x20]; /* "block -r%02d" with the node */
} St02Block;

/* St02Block's states (St02Block_tick). */
typedef enum St02BlockState {
    BLOCK_SHOWN,     /* its node shown, counting the frames it is stood on */
    BLOCK_GONE,      /* its node hidden */
    BLOCK_RETURNING, /* its outline brightening before the node is shown */
} St02BlockState;

/* The screen of node 15: its quads scroll at four angles (St02Screen_init, virtual table ST02_SCREEN_VTABLE,
 * 0xA0 bytes), made for a mesh of the stage (StageTurn_createNodeEntity). */
typedef struct St02Screen {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ s32 scroll; /* 0x1000 down to -0x1200 by 0x10, again and again (St02Screen_drawScroll) */
    /* 0x20 */ s32 unk20[32];
} St02Screen;

St02Block *St02Block_init(St02Block *this, MeshScene *scene, s32 node, s32 shape);
StageMeshMover *St02MeshMover_init(StageMeshMover *this, Mesh *mesh, Vec3 *pos);
St02Screen *St02Screen_init(St02Screen *this, Mesh *mesh);
St02MeshDrawer *St02MeshDrawer_init(St02MeshDrawer *this, Mesh *mesh, Fight *owner);

/* The `new` of the St02MeshMover StageTurn_createNodeEntity makes for a mesh: entityOperatorNew's memory, constructed
 * for the mesh at pos. The match depends on pos passing through the inline's parameter, which puts its address in a
 * register before the allocation, as the game has it. */
static inline Entity *st02_newMeshMover(Mesh *mesh, Vec3 *pos) {
    return &St02MeshMover_init(entityOperatorNew(sizeof(StageMeshMover)), mesh, pos)->entity;
}

/* The stage's override of Fight_createNodeEntity: nodes 0 and 13 hide their mesh and get a block (St02Block, shape 0),
 * 1 and 10-12 too (shape 1); 4 and 7 get a St02MeshMover at the node's world translation; 2's mesh leaves the scene's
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

const s32 ST02_TURN_ANGLES[4] = { -0x400, 0x400, -0x800, 0x800 };
/* The terminal's texts, in .rodata after ST02_TURN_ANGLES (St02Terminal prints them). */
const u8 ST02_TEXT_BOOT[] = "kernel ver2.22b\n"
                            "\n"
                            "$ su -l root\n"
                            "password:\n"
                            "# cd ~/st3\n"
                            "# ./start -v\n"
                            "Battle Evolution" /* the terminal wraps at 16 columns */
                            "Fighting Program"
                            "wait for 00\n"
                            "\n";
const u8 ST02_TEXT_READY[] = "Ready Fight!\n";
const u8 ST02_TEXT_ROTATE_LEFT_QUARTER[] = "rotate -lq";
const u8 ST02_TEXT_ROTATE_RIGHT_QUARTER[] = "rotate -rq";
const u8 ST02_TEXT_ROTATE_LEFT_HALF[] = "rotate -lh";
const u8 ST02_TEXT_ROTATE_RIGHT_HALF[] = "rotate -rh";
const u8 ST02_TEXT_CREATE_BOX[] = "create box";
const u8 ST02_TEXT_RELEASE_BOX[] = "release box";
const u8 ST02_TEXT_EXIT[] = "exit battle.\n#";

/* Which text the stage prints when (.data). Named arrays rather than literals: cc1 emits the literals of a table's
 * initializer last first. */
const u8 *ST02_STR_BOOT = ST02_TEXT_BOOT;               /* the intro */
const u8 *ST02_STR_READY = ST02_TEXT_READY;             /* after the countdown */
const u8 *ST02_STR_ROTATE[4] = {                        /* one per turn */
    ST02_TEXT_ROTATE_LEFT_QUARTER,
    ST02_TEXT_ROTATE_RIGHT_QUARTER,
    ST02_TEXT_ROTATE_LEFT_HALF,
    ST02_TEXT_ROTATE_RIGHT_HALF,
};

const u8 *ST02_STR_CREATE_BOX = ST02_TEXT_CREATE_BOX;   /* after a turn's text */
const u8 *ST02_STR_RELEASE_BOX = ST02_TEXT_RELEASE_BOX; /* when the turn is done */
const u8 *ST02_STR_EXIT = ST02_TEXT_EXIT;               /* when the round is over */

/* the positions of the four St02Box, per pattern */
const VECTOR ST02_BOX_PATTERNS[3][4] = {
    { { -0x400, 0x440, 0, 0 }, { 0x300, 0x380, 0, 0 }, { 0x400, -0x2C0, 0, 0 }, { -0x2C0, -0x300, 0, 0 } },
    { { 0x100, -0x580, 0, 0 }, { 0x580, 0x100, 0, 0 }, { -0x100, 0x580, 0, 0 }, { -0x580, 0x100, 0, 0 } },
    { { -0x800, -0x800, 0, 0 }, { 0x800, -0x800, 0, 0 }, { -0x800, 0x800, 0, 0 }, { 0x800, 0x800, 0, 0 } },
};

/* the angle of each turn: left and right quarter turns, left and right half turns (ST02_STR_ROTATE) */

/* The sounds of the turns. */
enum {
    ST02_SOUND_TURN_START = 0x5C, /* with a short shake */
    ST02_SOUND_TURN_STOP = 0x5D,  /* with a long shake */
    ST02_SOUND_ALARM = 0x5E,      /* on the swing's first odd frames */
};

void st02_startCameraSwing(StageTurn *this);
void st02_printText(StageTurn *this, const u8 *text);
void st02_printTextAt(StageTurn *this, const u8 *text, s32 column, s32 row);
void st02_closeTerminal(StageTurn *this);
void st02_saveFighterPoints(StageTurn *this);
void st02_placeFighters(StageTurn *this);
struct St02Box *St02Box_init(struct St02Box *this, MeshScene *scene, Vec3 *position);
struct St02TurnSign *St02TurnSign_init(struct St02TurnSign *this, Mesh *mesh, s32 turn);

/* The four box positions of a pattern. The match depends on the table passing through this parameter: its address is
 * then made before the index is read, which leaves the scheduler a free slot for the loop counter before the call. */
static inline const VECTOR *st02_getBoxPattern(const VECTOR (*patterns)[4], s32 pattern) {
    return patterns[pattern];
}

/* The stage's scenery tick: the terminal's intro and countdown, then every so often a random turn of the arena: its
 * text, its St02TurnSign on the screen mesh, four St02Box ("create box"), the camera swing with fighters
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
            st02_printText(this, ST02_STR_EXIT);
            st02_closeTerminal(this);
        }
    }
    switch (this->phase) {
        case TURN_PHASE_INTRO:
            if (this->phaseFrames == 0) {
                st02_printText(this, ST02_STR_BOOT);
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
                st02_printText(this, ST02_STR_READY);
            }
            if (this->phaseFrames > 120) {
                this->phase = TURN_PHASE_WAIT;
            }
            break;
        case TURN_PHASE_WAIT: {
            Mesh *screen;
            const VECTOR *position;

            if (Fight_isPlayHeld(&this->base) != 0) {
                break;
            }
            if (Fight_random(&this->base) & 0x1FF) {
                break;
            }
            turn = Fight_random(&this->base) & 3;
            st02_printText(this, ST02_STR_ROTATE[turn]);
            this->turnLeft = ST02_TURN_ANGLES[turn];
            meshScene = Fight_getMeshScene(&this->base);
            screen = meshSceneGetMesh(meshScene, 15);
            /* 0x34 and 0xC0: the sizes of St02TurnSign and St02Box */
            Fight_addStageEntity(&this->base, NEW_ENTITY(0x34, St02TurnSign_init, screen, turn));
            st02_printText(this, ST02_STR_CREATE_BOX);
            position = st02_getBoxPattern(ST02_BOX_PATTERNS, this->boxPattern);
            for (i = 0; i < 4; i++) {
                Fight_addStageEntity(&this->base, NEW_ENTITY(0xC0, St02Box_init, meshScene, (Vec3 *)position));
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
            if (Fight_isPlayHeld(&this->base) != 0) {
                return;
            }
            st02_startCameraSwing(this);
            if ((this->phaseFrames & 1) && this->phaseFrames < 8) {
                soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_ALARM, 0);
            }
            if (this->phaseFrames > 60) {
                st02_saveFighterPoints(this);
                this->shakeFrames = 0x18;
                this->phase = TURN_PHASE_TURN;
                soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_TURN_START, 0);
            }
            break;
        case TURN_PHASE_TURN:
            if (Fight_isEvolutionPlaying(&this->base) != 0) {
                return;
            }
            if (!Fight_isRoundOver(&this->base)) {
                st02_startCameraSwing(this);
            }
            if (this->turnLeft != 0) {
                s32 step = this->turnLeft < 0 ? -0x20 : 0x20;

                this->turnLeft -= step;
                this->angle += step;
                Fight_setMapAngle(&this->base, this->angle);
                st02_placeFighters(this);
            } else {
                st02_printText(this, ST02_STR_RELEASE_BOX);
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

/* Fight_tick, then the arena turned by its angle (matrixInitRotationZ, st02_turnPoints) and, unless phase is
 * TURN_PHASE_TURN, each fighter raised to at least twice its height (Fighter_getParams) minus 0x900
 * (Fighter_getPosition, Fighter_setPosition when y is lower). The match depends on 0x900 held in a 16-bit bitfield
 * local before the loop: the game loads it into $s4 there and subtracts it with subu instead of folding it into addiu. */
void StageTurn_tick(StageTurn *this) {
    MATRIX rotation;
    VECTOR position;
    s32 side;

    Fight_tick(&this->base);
    matrixInitRotationZ(&rotation, this->angle);
    st02_turnPoints(&rotation);
    if (this->phase != TURN_PHASE_TURN) {
        struct {
            u32 y : 16;
        } offset = { 0x900 };

        for (side = 0; side < 2; side++) {
            Fighter *fighter = Fight_getFighter(&this->base, side);
            s32 minY;

            Fighter_getPosition(fighter, (Vec3 *)&position);
            minY = (Fighter_getParams(fighter)->height * 2) - offset.y;
            if (position.vy < minY) {
                position.vy = minY;
                Fighter_setPosition(fighter, (Vec3 *)&position);
            }
        }
    }
}

/* The stage's override of Fight_isFallen: whether a
 * character's position (Fight_catchFalls passes it) has a y greater than 0x1200. */
s32 StageTurn_isFallen(StageTurn *this, Vec3 *position) {
    return position->vy > 0x1200;
}

/* The eye position the camera swings toward. */
const VECTOR D_800D3A2C = { 0, 0x240, -0x202B, 0 };

/* The look-at target the camera swings toward. */
const VECTOR D_800D3A3C = { 0, 0x240, 0, 0 };

/* The stage's override of Fight_updateCamera: unless the continue screen is shown, in the camera's state 0 eases the
 * eye back towards the camera's own (0x16 a frame), in its state 3 the swing's (0x44 a frame) toward D_800D3A2C and
 * D_800D3A3C, in the others the camera's; then shakes the target by up to twice shakeFrames and hands the eye and
 * the target to the look-at. */
void StageTurn_updateCamera(StageTurn *this) {
    VECTOR saved;
    LookAt *lookAt;
    VECTOR *savedPtr;
    VECTOR *eye;

    if (Fight_isContinueShown(&this->base) != 0) {
        Fight_updateCamera(&this->base);
        return;
    }
    switch (this->base.cameraFocus) {
    case 0:
        this->cameraWeight -= 0x16;
        if (this->cameraWeight < 0) {
            this->cameraWeight = 0;
        }
        savedPtr = &saved;
        eye = (VECTOR *)&this->base.eye;
        saved.vx = this->base.eye.vx;
        saved.vy = this->base.eye.vy;
        saved.vz = this->base.eye.vz;
        Fight_updateCamera(&this->base);
        vecLerp(eye, eye, savedPtr, this->cameraWeight);
        break;
    case 1:
    case 2:
    default:
        Fight_updateCamera(&this->base);
        break;
    case 3:
        this->cameraWeight -= 0x44;
        if (this->cameraWeight < 0) {
            this->cameraWeight = 0;
        }
        vecLerp((VECTOR *)&this->base.target, (VECTOR *)&D_800D3A3C, (VECTOR *)&this->base.target,
                this->cameraWeight);
        vecLerp((VECTOR *)&this->base.eye, (VECTOR *)&D_800D3A2C, (VECTOR *)&this->base.eye, this->cameraWeight);
        break;
    }
    if (this->shakeFrames > 0) {
        Vec3 offset;
        s32 range = this->shakeFrames << 1;
        s32 dx = (s32)Fight_random(&this->base) % range;
        s32 dy = (s32)Fight_random(&this->base) % range;
        s32 x = this->base.target.vx;
        s32 y = this->base.target.vy;
        s32 z = this->base.target.vz;

        offset.vx = dx;
        offset.vy = dy;
        offset.vz = 0;
        x += offset.vx;
        y += offset.vy;
        z += offset.vz;
        this->base.target.vx = x;
        this->base.target.vy = y;
        this->base.target.vz = z;
        this->shakeFrames--;
    }
    lookAt = Fight_getLookAt(&this->base);
    lookAt->dirty = 1;
    {
        s32 x, y, z;

        x = this->base.target.vx;
        y = this->base.target.vy;
        z = this->base.target.vz;
        lookAt->target.vx = x;
        lookAt->target.vy = y;
        lookAt->target.vz = z;
    }
    lookAt->dirty = 1;
    {
        s32 x, y, z;

        x = this->base.eye.vx;
        y = this->base.eye.vy;
        z = this->base.eye.vz;
        lookAt->eye.vx = x;
        lookAt->eye.vy = y;
        lookAt->eye.vz = z;
    }
}

/* Starts the camera's state 3 (StageTurn_updateCamera) with its weight at 0x1000, unless it is in it already. */
void st02_startCameraSwing(StageTurn *this) {
    if (this->base.cameraFocus != 3) {
        this->base.cameraFocus = 3;
        this->cameraWeight = 0x1000;
    }
}

void St02Terminal_print(St02Terminal *this, const u8 *text);
void St02Terminal_printAt(St02Terminal *this, const u8 *text, s32 startColumn, s32 row);

/* Adds text to the St02Terminal entity's queue (St02Terminal_print), or forgets its handle once it is gone. */
void st02_printText(StageTurn *this, const u8 *text) {
    St02Terminal *terminal = (St02Terminal *)getEntityByHandle(this->terminal);

    if (terminal != NULL) {
        St02Terminal_print(terminal, text);
    } else {
        this->terminal = 0;
    }
}

/* Writes text into the St02Terminal entity's grid at column, row (St02Terminal_printAt), or forgets its handle once
 * it is gone. */
void st02_printTextAt(StageTurn *this, const u8 *text, s32 column, s32 row) {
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

/* Saves each fighter's point on the arena (st02_placeFighters' inverse): its position turned back by the arena's
 * angle, x and y held within 0x8C0 less its height of the center, z 0. */
void st02_saveFighterPoints(StageTurn *this) {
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
        Fighter_getTopPosition(fighter, (Vec3 *)&position);
        point = &this->fighterPoints[side];
        matrixTransformVec(&rotation, point, &position);
        clampToLimit(&point->vx, limit);
        clampToLimit(&point->vy, limit);
        point->vz = 0;
    }
}

/* Puts each fighter at its point turned by the arena's angle, raised by its height (Fighter_getParams), and
 * stops it (velocity cleared). */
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

/* Constructs a St02Grid, not scrolled. */
St02Grid *St02Grid_init(St02Grid *this) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_GRID_VTABLE.entries;
    this->scroll = 0;
    return this;
}

/* St02Grid's tick: scrolls it by 0x40. */
void St02Grid_tick(St02Grid *this) {
    this->scroll += 0x40;
}

/* The shape buildLineG3 projects: flags (as LineG2Shape's), three points and a color for each. */
typedef struct LineG3Shape {
    /* 0x00 */ u32 flags;
    /* 0x04 */ SVECTOR *corners[3];
    /* 0x10 */ u32 colors[3];
} LineG3Shape; /* size 0x1C */

/* The green of the grid at x, z: 0xFF at x 0 and z 0, down to 0 at x +-0x2000 and at z 0x4000. The match depends on
 * level taking both products. */
static inline u32 st02_gridColor(s16 x, s16 z) {
    s16 distance = x < 0 ? -x : x;
    s32 level;

    level = (0x4000 - z) * 0xFF / 0x4000;
    level = (0x2000 - distance) * level / 0x2000;
    return level << 8;
}

static inline void st02_setPoint(SVECTOR *point, s16 x, s16 y, s16 z) {
    point->vx = x;
    point->vy = y;
    point->vz = z;
}

/* St02Grid's draw, a green grid of lines on the floor and the ceiling that scrolls with scroll: LINE_G3s across in
 * steps of z, then clipped LINE_G2s along it, each point the greener the nearer it is to x 0 and z 0. The match
 * depends on view, a copy of camera, in the second loop (the game keeps it in a register of its own). */
void St02Grid_draw(St02Grid *this, Camera *camera) {
    MatrixWords m;
    SVECTOR points[3];
    LineG3Shape across;
    LineG2Shape along;
    Camera *view = camera;
    u8 *packet;
    u_long *ot;
    s32 z;
    s32 x;
    s32 scroll;
    s32 end;

    packet = PRIM_BUFFER_FREE;
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    m.m.t[0] = 0;
    m.m.t[1] = 0;
    m.m.t[2] = 0;
    ot = camera->ot.firstDrawn;
    setModelMatrix(&m.m);
    points[0].vx = -0x2000;
    points[1].vx = 0;
    points[2].vx = 0x2000;
    across.flags = 0;
    across.corners[0] = &points[0];
    across.corners[1] = &points[1];
    across.corners[2] = &points[2];
    for (z = 0; z < 0x4000; z += 0x800) {
        points[0].vy = points[1].vy = points[2].vy = (0x4000 - z) >> 2;
        points[0].vz = points[1].vz = points[2].vz = z;
        across.colors[0] = st02_gridColor(points[0].vx, z);
        across.colors[1] = st02_gridColor(points[1].vx, z);
        across.colors[2] = st02_gridColor(points[2].vx, z);
        packet = buildLineG3(&across, packet, ot, 0x10);
        points[0].vy = points[1].vy = points[2].vy = -((0x4000 - z) >> 2);
        packet = buildLineG3(&across, packet, ot, 0x10);
    }
    scroll = this->scroll & 0x3FF;
    along.flags = 0;
    along.ends[0] = &points[0];
    along.ends[1] = &points[1];
    end = 0x2000 - scroll;
    for (x = -0x1C00 - scroll; x < end; x += 0x400) {
        st02_setPoint(&points[0], x, 0x1000, 0);
        st02_setPoint(&points[1], x, 0, 0x4000);
        if (cameraClipLine(view, &points[0], &points[1]) == 0) {
            along.colors[0] = st02_gridColor(points[0].vx, points[0].vz);
            along.colors[1] = st02_gridColor(points[1].vx, points[1].vz);
            packet = buildLineG2(&along, packet, ot, 0x10);
        }
        st02_setPoint(&points[0], -x, -0x1000, 0);
        st02_setPoint(&points[1], -x, 0, 0x4000);
        if (cameraClipLine(view, &points[0], &points[1]) == 0) {
            along.colors[0] = st02_gridColor(points[0].vx, points[0].vz);
            along.colors[1] = st02_gridColor(points[1].vx, points[1].vz);
            packet = buildLineG2(&along, packet, ot, 0x10);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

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

/* A box of the turns (St02Box_init, virtual tables ST02_BOX_VTABLE and ST02_BOX_HIT_VTABLE for its St02Hit, 0xC0
 * bytes): four are made with each turn's "create box" at a row of ST02_BOX_PATTERNS, on the screen mesh 15. Each is a
 * copy of the scene's node 2 that blinks there until "release box" (TURN_PHASE_SETTLE), then falls with its hit
 * sphere live and bursts when it lands or hits. */
typedef struct St02Box {
    /* 0x00 */ Entity entity;
    /* 0x18 */ St02Hit hit;
    /* 0x30 */ u8 unk30[0x34 - 0x30];
    /* 0x34 */ CollisionSphere part; /* of radius 0x80 at the position, for hit; disabled at construction */
    /* 0x7C */ MeshScene *scene; /* meshSceneRelocateNodeTmd, meshSceneGetMesh */
    /* 0x80 */ Mesh *mesh;
    /* 0x84 */ Vec3 worldPosition; /* localPosition through mesh 15 (St02Box_updateWorldPosition); falls */
    /* 0x90 */ u8 unk90[0x94 - 0x90];
    /* 0x94 */ Vec3 localPosition; /* on mesh 15, the row of ST02_BOX_PATTERNS it was made at */
    /* 0xA0 */ u8 unkA0[0xA4 - 0xA0];
    /* 0xA4 */ s32 fallSpeed; /* integrateForce's velocity.vy (St02Box_fall) */
    /* 0xA8 */ s32 state;      /* St02BoxState */
    /* 0xAC */ s32 burst;      /* set when it lands or is hit (St02Box_hit); the next tick deletes it */
    /* 0xB0 */ s32 frames;     /* in the state */
    /* 0xB4 */ s32 lit;        /* blinkPhase went past 0x100 this frame (St02Box_blink) */
    /* 0xB8 */ s32 blinkPhase; /* random at construction, + blinkRate a frame, kept below 0x100 */
    /* 0xBC */ s32 blinkRate;  /* + 5 a frame while it waits, up to 0x100 */
} St02Box;

/* St02Box's states (St02Box_tick). */
typedef enum St02BoxState {
    BOX_WAITING, /* blinks on the screen mesh */
    BOX_FALLING,
    BOX_LANDED,
} St02BoxState;

extern const VtableEntry ST02_BOX_HIT_VTABLE[];
extern const EntityVtableData ST02_BOX_VTABLE;

void St02Box_placeMesh(St02Box *this);
void St02Box_attachMesh(St02Box *this);
void St02Box_updateWorldPosition(St02Box *this);

/* Constructs a St02Box at position on mesh 15 of a mesh scene: its St02Hit (damage 0x40004000, kind 4, no
 * knockback; then ST02_BOX_HIT_VTABLE), a disabled CollisionSphere for it, the mesh of node 2 added to the scene's
 * group, a random blinkPhase, then St02Box_updateWorldPosition, St02Box_placeMesh and St02Box_attachMesh. */
St02Box *St02Box_init(St02Box *this, MeshScene *scene, Vec3 *position) {
    s32 x, y, z;

    entityInit(&this->entity, 0x40000);
    /* St02Hit_init(&this->hit, 0x40004000, &ZERO_VECTOR, 4), inline (the vector read before any store). The match
     * depends on its own vx, vy, vz in this block, apart from the position's x, y, z below. */
    {
        s32 vx, vy, vz;

        this->hit.base.vtable = ST02_HIT_VTABLE;
        this->hit.damage = 0x40004000;
        this->hit.kind = 4;
        vx = ZERO_VECTOR.vx;
        vy = ZERO_VECTOR.vy;
        vz = ZERO_VECTOR.vz;
        this->hit.knockback.vx = vx;
        this->hit.knockback.vy = vy;
        this->hit.knockback.vz = vz;
    }
    this->hit.base.vtable = ST02_BOX_HIT_VTABLE;
    this->entity.vtable = &ST02_BOX_VTABLE.entries;
    CollisionSphere_init(&this->part, position, 0x80, &this->hit);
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
    this->state = BOX_WAITING;
    this->burst = 0;
    this->frames = 0;
    this->localPosition.vx = x;
    this->localPosition.vy = y;
    this->localPosition.vz = z;
    St02Box_updateWorldPosition(this);
    St02Box_placeMesh(this);
    St02Box_attachMesh(this);
    return this;
}

/* Deletes a scene object through its virtual destructor (engine scene_graph.c's inline). */
static inline void sceneObjectDelete(SceneObject *object) {
    if (object != NULL) {
        object->vtable->destroy.func((u8 *)object + object->vtable->destroy.delta, DESTROY_DELETE);
    }
}

/* St02Box's destructor: takes its mesh out of the scene and deletes it, then its member's and its base's
 * destructors, inlined, and entityDestroy. */
void St02Box_destroy(St02Box *this, s32 flags) {
    ListNode *link;

    this->hit.base.vtable = ST02_BOX_HIT_VTABLE;
    this->entity.vtable = &ST02_BOX_VTABLE.entries;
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
    this->hit.base.vtable = COLLISION_OWNER_VTABLE;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

s32 St02Box_fall(St02Box *this, StageTurn *stage);
void St02Box_blink(St02Box *this);
void St02Box_detachMesh(St02Box *this);
void St02Box_burst(St02Box *this);

/* St02Box's tick: deleted once burst. While it waits, its blink speeds up by 5 a frame (to 0x100) and, when the
 * stage's phase is TURN_PHASE_SETTLE ("release box"), it leaves mesh 15's transform, gets its world position, joins
 * the stage's shapes and shows its mesh. While it falls: from frame 8 its sphere is live, knocking up and towards the
 * centre; each step of its fall moves the sphere with it, and landing bursts it into particles. The match depends on
 * the knockback built in a local and assigned whole. */
void St02Box_tick(St02Box *this, StageTurn *stage) {
    Vec3 knockback;

    if (this->burst != 0) {
        entityDelete(&this->entity);
        return;
    }
    switch (this->state) {
    case BOX_WAITING:
        this->blinkRate += 5;
        if (this->blinkRate >= 0x100) {
            this->blinkRate = 0x100;
        }
        if (stage->phase == TURN_PHASE_SETTLE) {
            St02Box_detachMesh(this);
            St02Box_updateWorldPosition(this);
            Fight_addStageShape(&stage->base, &this->part.link);
            this->mesh->object.hidden = 0;
            this->frames = 0;
            this->state++;
        }
        St02Box_blink(this);
        break;
    case BOX_FALLING:
        if (this->frames == 8) {
            this->part.flags.bits.disabled = 0;
            knockback.vx = this->worldPosition.vx < 0 ? 0x2000 : -0x2000;
            knockback.vy = -0x4000;
            knockback.vz = 0;
            this->hit.knockback = knockback;
        }
        if (St02Box_fall(this, stage)) {
            St02Box_burst(this);
            this->burst = 1;
            this->part.flags.bits.disabled = 0;
            this->state++;
        }
        this->part.position = this->worldPosition;
        St02Box_placeMesh(this);
        break;
    }
    this->frames++;
}

/* One step of its fall: gravity 0x71C on a mass of 0x18000 (integrateForce) moves worldPosition's y by the step in
 * 1/256ths and keeps the speed in fallSpeed; returns castMapRay's result (it landed) for the ray from the old point
 * 0x80 below worldPosition to the new one (the vector of the step then holds the ray's end). The tick passes the
 * stage too, unused. */
s32 St02Box_fall(St02Box *this, StageTurn *stage) {
    Vec3 from;
    Vec3 move;
    Vec3 velocity;
    Vec3 force;

    from.vx = this->worldPosition.vx;
    from.vy = this->worldPosition.vy + 0x80;
    from.vz = 0;
    velocity.vx = 0;
    velocity.vy = this->fallSpeed;
    velocity.vz = 0;
    force.vx = 0;
    force.vy = 0x71C;
    force.vz = 0;
    integrateForce(&move, &velocity, &force, 0x18000);
    this->fallSpeed = velocity.vy;
    this->worldPosition.vy += move.vy >> 8;
    move.vx = this->worldPosition.vx;
    move.vy = this->worldPosition.vy + 0x80;
    move.vz = 0;
    return castMapRay(&move, &from);
}

void St02Box_burst(St02Box *this);

/* St02Box's override of its St02Hit's slot 0x08 (ST02_BOX_HIT_VTABLE): adds the hit into sum and bursts the box,
 * the first time with St02Box_burst's particles. */
void St02Box_hit(St02Box *this, CollisionSphere *sum) {
    St02Hit_apply(&this->hit, sum);
    if (this->burst == 0) {
        St02Box_burst(this);
    }
    this->burst = 1;
}

/* Bursts the box: a ParticleBurst at its worldPosition (radius 0x30, colour 0x808080), as a sibling, and
 * SOUND_BURST. */
void St02Box_burst(St02Box *this) {
    Entity *child = allocEntityMemory(0x3C);

    if (child != NULL) {
        ParticleBurst_init(entityOperatorNewAt(0x3C, child), 3, &this->worldPosition, 0x30, 0x80, -0x18, 0x808080);
    }
    entityAddSibling(&this->entity, child);
    soundControlPlaySound(&SOUND_CONTROL, SOUND_BURST, 0);
}

/* One step of its blink: adds blinkRate to blinkPhase; lit says whether it went past 0x100 (which it then takes
 * off). */
void St02Box_blink(St02Box *this) {
    this->blinkPhase += this->blinkRate;
    if (this->blinkPhase >= 0x100) {
        this->blinkPhase -= 0x100;
        this->lit = 1;
    } else {
        this->lit = 0;
    }
}

/* transformGetWorld of a scene object's transform, inline. The match depends on the parent being read through object
 * and the rest through transform. */
static inline MATRIX *st02_getWorldMatrix(SceneObject *object) {
    Transform *transform = &object->transform;

    if (transform->valid) {
        return &transform->world;
    }
    if (object->transform.parent == NULL || object->transform.parent == transform) {
        return copyMatrix(&transform->world, &transform->local.m);
    }
    transform->valid = 1;
    return matrixMul(&transform->world, transformGetWorld(object->transform.parent), &transform->local.m);
}

/* Sets the mesh's matrix to no rotation at pos, out of date (st03's meshSetPosition). The match depends on reading
 * pos before writing the matrix. */
static inline void st02_meshSetPosition(Mesh *mesh, VECTOR *pos) {
    s32 x, y, z;

    mesh->object.transform.valid = 0;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    mesh->object.transform.local.words[0] = ONE;
    mesh->object.transform.local.words[1] = 0;
    mesh->object.transform.local.words[2] = ONE;
    mesh->object.transform.local.words[3] = 0;
    mesh->object.transform.local.words[4] = ONE;
    mesh->object.transform.local.m.t[0] = x;
    mesh->object.transform.local.m.t[1] = y;
    mesh->object.transform.local.m.t[2] = z;
}

/* Puts the mesh's matrix at no rotation at worldPosition, out of date, then commits the local matrix. The match
 * depends on copy32BytesFixed for the 32-byte copy onto itself. */
void St02Box_placeMesh(St02Box *this) {
    Mesh *mesh;
    VECTOR *pos;
    Transform *transform;

    mesh = this->mesh;
    pos = (VECTOR *)&this->worldPosition;
    st02_meshSetPosition(mesh, pos);
    transform = &this->mesh->object.transform;
    transform->valid = 0;
    copy32BytesFixed(&transform->local, &mesh->object.transform.local.m);
}

/* Attaches its mesh's transform to the scene's mesh 15 (the one StageTurn_startRound gives the St02Terminal). */
void St02Box_attachMesh(St02Box *this) {
    Mesh *parent = meshSceneGetMesh(this->scene, 0xF);

    transformAttach(&this->mesh->object.transform, &parent->object.transform);
}

/* Detaches its mesh's transform (transformDetach). */
void St02Box_detachMesh(St02Box *this) {
    transformDetach(&this->mesh->object.transform);
}

/* worldPosition = localPosition through mesh 15's world matrix (transformGetWorld, matrixTransformVec). */
void St02Box_updateWorldPosition(St02Box *this) {
    Mesh *mesh = meshSceneGetMesh(this->scene, 0xF);

    matrixTransformVec(st02_getWorldMatrix(&mesh->object), (VECTOR *)&this->worldPosition,
                       (VECTOR *)&this->localPosition);
}

/* St02Box_updateWorldPosition's inverse: localPosition = worldPosition through the inverse of mesh 15's world matrix
 * (matrixInvertRigid). No caller or table names it. */
void St02Box_updateLocalPosition(St02Box *this) {
    MATRIX inverse;
    Mesh *mesh = meshSceneGetMesh(this->scene, 0xF);

    matrixInvertRigid(&inverse, st02_getWorldMatrix(&mesh->object));
    matrixTransformVec(&inverse, (VECTOR *)&this->localPosition, (VECTOR *)&this->worldPosition);
}

void St02Box_drawOutline(St02Box *this, Camera *camera);

/* While it waits (BOX_WAITING): calls St02Box_drawOutline and hides its mesh while lit is clear. */
void St02Box_draw(St02Box *this, Camera *camera) {
    if (this->state > BOX_WAITING) {
        return;
    }
    if (this->lit == 0) {
        St02Box_drawOutline(this, camera);
    }
    this->mesh->object.hidden = (this->lit == 0);
}

/* The points of the waiting box's beveled outline. */
const SVECTOR ST02_BOX_OUTLINE_POINTS[32] = {
    { -0x80, -0x66, -0x66, 0 }, { -0x80, -0x66, 0x66, 0 },
    { -0x66, -0x80, -0x66, 0 }, { -0x66, -0x80, 0x66, 0 },
    { 0x66, -0x80, -0x66, 0 }, { 0x66, -0x80, 0x66, 0 },
    { 0x80, -0x66, -0x66, 0 }, { 0x80, -0x66, 0x66, 0 },
    { 0x80, 0x66, -0x66, 0 }, { 0x80, 0x66, 0x66, 0 },
    { 0x66, 0x80, -0x66, 0 }, { 0x66, 0x80, 0x66, 0 },
    { -0x66, 0x80, -0x66, 0 }, { -0x66, 0x80, 0x66, 0 },
    { -0x80, 0x66, -0x66, 0 }, { -0x80, 0x66, 0x66, 0 },
    { -0x66, -0x66, -0x80, 0 }, { -0x66, -0x66, 0x80, 0 },
    { 0x66, -0x66, -0x80, 0 }, { 0x66, -0x66, 0x80, 0 },
    { 0x66, 0x66, -0x80, 0 }, { 0x66, 0x66, 0x80, 0 },
    { -0x66, 0x66, -0x80, 0 }, { -0x66, 0x66, 0x80, 0 },
    { 0, -0x80, -0x66, 0 }, { 0, -0x66, -0x80, 0 },
    { 0, 0x66, -0x80, 0 }, { 0, 0x80, -0x66, 0 },
    { -0x80, 0, -0x66, 0 }, { -0x66, 0, -0x80, 0 },
    { 0x66, 0, -0x80, 0 }, { 0x80, 0, -0x66, 0 },
};

/* Four indices into ST02_BOX_OUTLINE_POINTS for each LINE_F4. */
const s32 ST02_BOX_OUTLINE_EDGES[18][4] = {
    { 0, 2, 3, 1 },
    { 2, 4, 5, 3 },
    { 4, 6, 7, 5 },
    { 6, 8, 9, 7 },
    { 8, 10, 11, 9 },
    { 10, 12, 13, 11 },
    { 12, 14, 15, 13 },
    { 14, 0, 1, 15 },
    { 0, 16, 18, 6 },
    { 1, 17, 19, 7 },
    { 14, 22, 20, 8 },
    { 15, 23, 21, 9 },
    { 2, 16, 22, 12 },
    { 3, 17, 23, 13 },
    { 4, 18, 20, 10 },
    { 5, 19, 21, 11 },
    { 24, 25, 26, 27 },
    { 28, 29, 30, 31 },
};

/* The shape buildLineF4 and buildPolyF4 project: flags (the low two bits the semi-transparency rate), four corners
 * and a color. */
typedef struct FlatShape {
    /* 0x00 */ u32 flags;
    /* 0x04 */ const SVECTOR *corners[4];
    /* 0x14 */ u32 color;
} FlatShape; /* size 0x18 */

/* Draws the box's outline where it waits, when visible (cameraIsSphereVisible): 18 LINE_F4s (buildLineF4), each four
 * indices of ST02_BOX_OUTLINE_EDGES into ST02_BOX_OUTLINE_POINTS, red at blinkRate. */
void St02Box_drawOutline(St02Box *this, Camera *camera) {
    FlatShape shape;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 level;
    s32 red;
    s32 green;
    const s32 *edge;
    const s32 *end;
    const SVECTOR *points;

    if (!cameraIsSphereVisible(camera, (VECTOR *)&this->worldPosition, 0x80)) {
        return;
    }
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    setModelMatrix(st02_getWorldMatrix(&this->mesh->object));
    level = this->blinkRate >> 1;
    red = (level * 0xFF) >> 7;
    if (red >= 0x100) {
        red = 0xFF;
    }
    green = (level * 0x80) >> 7;
    if (green >= 0x100) {
        green = 0xFF;
    }
    shape.color = red | (green << 8);
    shape.flags = 9;
    points = ST02_BOX_OUTLINE_POINTS;
    edge = (const s32 *)ST02_BOX_OUTLINE_EDGES;
    end = (const s32 *)ST02_BOX_OUTLINE_EDGES + 18 * 4;
    for (; edge != end; edge += 4) {
        shape.corners[0] = &points[edge[0]];
        shape.corners[1] = &points[edge[1]];
        shape.corners[2] = &points[edge[2]];
        shape.corners[3] = &points[edge[3]];
        packet = buildLineF4(&shape, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

extern const EntityVtableData ST02_BLOCK_VTABLE;

/* Terminal command for hiding a block by node number. */
const char D_800D3C6C[16] = "block -c%02d";

/* Terminal command for restoring a block by node number. */
const char D_800D3C7C[16] = "block -r%02d";

/* Constructs a St02Block for node of scene, with bit 0 of shape, and writes its two texts. */
St02Block *St02Block_init(St02Block *this, MeshScene *scene, s32 node, s32 shape) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_BLOCK_VTABLE.entries;
    this->scene = scene;
    this->mesh = meshSceneGetMesh(scene, node);
    this->node = node;
    this->shape = shape & 1;
    this->state = BLOCK_SHOWN;
    this->brightness = 0x80;
    this->scale = 0x1000;
    this->frames = 0;
    sprintf(this->hideText, D_800D3C6C, node);
    sprintf(this->showText, D_800D3C7C, node);
    return this;
}

/* The sounds of a block. */
enum {
    ST02_SOUND_BLOCK_SHOW = 0x5F, /* it comes back */
    ST02_SOUND_BLOCK_HIDE = 0x60, /* it goes */
};

s32 St02Block_isStoodOn(St02Block *this, StageTurn *stage);

/* St02Block's tick: once a fighter has stood on it for 61 frames (St02Block_isStoodOn) it hides the node
 * (ST02_SOUND_BLOCK_HIDE), its outline flashing and growing to twice its size and fading while the frames count back
 * down (ST02_SOUND_BLOCK_SHOW), then brightens the outline back to 0x80 and shows the node; each step sends its text
 * to the St02Terminal entity. */
void St02Block_tick(St02Block *this, StageTurn *stage) {
    switch (this->state) {
    case BLOCK_SHOWN:
        if (St02Block_isStoodOn(this, stage)) {
            this->frames++;
            if (this->frames >= 0x3D) {
                meshSceneHideNode(this->scene, this->node);
                this->brightness = 0x400;
                st02_printText(stage, this->hideText);
                soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_BLOCK_HIDE, 0);
                this->state++;
            }
        } else {
            this->frames--;
            if (this->frames < 0) {
                this->frames = 0;
            }
        }
        break;
    case BLOCK_GONE:
        this->scale += (0x2000 - this->scale) >> 2;
        this->brightness += -this->brightness >> 2;
        this->frames--;
        if (this->frames <= 0) {
            this->scale = 0x1000;
            this->brightness = 0;
            st02_printText(stage, this->showText);
            soundControlPlaySound(&SOUND_CONTROL, ST02_SOUND_BLOCK_SHOW, 0);
            this->state++;
        }
        break;
    case BLOCK_RETURNING:
        this->brightness += 4;
        if (this->brightness > 0x80) {
            meshSceneShowNode(this->scene, this->node);
            this->brightness = 0x80;
            this->state = BLOCK_SHOWN;
        }
        break;
    }
}

/* Whether either fighter stands on the block's mesh (Fighter_isStandingOn with the mesh's world matrix). */
s32 St02Block_isStoodOn(St02Block *this, StageTurn *stage) {
    MATRIX *matrix = st02_getWorldMatrix(&this->mesh->object);
    s32 side;

    for (side = 0; side < 2; side++) {
        if (Fighter_isStandingOn(Fight_getFighter(&stage->base, side), matrix)) {
            return 1;
        }
    }
    return 0;
}

/* The corners of St02Block's rectangular shape. */
const SVECTOR D_800D3C8C[8] = {
    { -0x140, 0, -0x100, 0 }, { -0x140, 0, 0x180, 0 },
    { 0x140, 0, -0x100, 0 }, { 0x140, 0, 0x180, 0 },
    { 0x140, 0x80, -0x100, 0 }, { 0x140, 0x80, 0x180, 0 },
    { -0x140, 0x80, -0x100, 0 }, { -0x140, 0x80, 0x180, 0 },
};

/* The corners of St02Block's L shape. */
const SVECTOR D_800D3CCC[12] = {
    { -0x100, 0, -0x100, 0 }, { -0x100, 0, 0x180, 0 },
    { 0, 0, -0x100, 0 }, { 0, 0, 0x180, 0 },
    { 0, -0x100, -0x100, 0 }, { 0, -0x100, 0x180, 0 },
    { 0x80, -0x100, -0x100, 0 }, { 0x80, -0x100, 0x180, 0 },
    { 0x80, 0x80, -0x100, 0 }, { 0x80, 0x80, 0x180, 0 },
    { -0x100, 0x80, -0x100, 0 }, { -0x100, 0x80, 0x180, 0 },
};

/* The rectangular block's four sides and front face, indexed into D_800D3C8C. */
const s32 D_800D3D2C[5][4] = {
    { 0, 2, 3, 1 },
    { 2, 4, 5, 3 },
    { 4, 6, 7, 5 },
    { 6, 0, 1, 7 },
    { 0, 2, 6, 4 },
};

/* The L-shaped block's six sides and two front quads, indexed into D_800D3CCC. */
const s32 D_800D3D7C[8][4] = {
    { 0, 2, 3, 1 },
    { 2, 4, 5, 3 },
    { 4, 6, 7, 5 },
    { 6, 8, 9, 7 },
    { 8, 10, 11, 9 },
    { 10, 0, 1, 11 },
    { 0, 2, 10, 8 },
    { 4, 2, 6, 8 },
};

/* out = level at brightness (0x80 = 1), at most 0xFF */
#define SCALE_LEVEL(out, level, brightness)  \
    out = ((brightness) * (level)) >> 7;     \
    if (out >= 0x100) {                      \
        out = 0xFF;                          \
    }

/* Draws the block's box at scale and brightness, when visible: each face of its edge table (four indices into the
 * points) as a POLY_F4 added (red 0x80, green 0x10, blue 0x30) and one subtracted (a grey that dims again past 0x80),
 * the first faces with an orange LINE_F4 around them too. The match depends on scale in a local. */
void St02Block_draw(St02Block *this, Camera *camera) {
    MATRIX m;
    FlatShape face;
    FlatShape line;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 brightness;
    s32 kind;
    s32 scale;
    s32 lineRed;
    s32 lineGreen;
    s32 red;
    s32 green;
    s32 blue;
    s32 grey;
    u32 lit;
    u32 dark;
    const SVECTOR *points;
    const s32 *edge;
    const s32 *mid;
    const s32 *end;

    if (!cameraIsSphereVisible(camera, (VECTOR *)meshSceneGetWorldMatrix(this->scene, this->node)->t, 0x180)) {
        return;
    }
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    m = *st02_getWorldMatrix(&this->mesh->object);
    scale = this->scale;
    matrixScale(&m, scale, scale, scale);
    setModelMatrix(&m);
    brightness = this->brightness;
    kind = this->shape;
    SCALE_LEVEL(lineRed, 0xFF, brightness);
    SCALE_LEVEL(lineGreen, 0x80, brightness);
    SCALE_LEVEL(red, 0x80, brightness);
    SCALE_LEVEL(green, 0x10, brightness);
    SCALE_LEVEL(blue, 0x30, brightness);
    grey = (brightness * 0x50) >> 7;
    if (grey > 0xA0) {
        grey = 0xA0;
    }
    if (grey > 0x80) {
        grey = 0xFF - grey;
    }
    line.color = lineRed | (lineGreen << 8);
    line.flags = 9;
    lit = red | (green << 8) | (blue << 16);
    dark = grey | (grey << 8) | (grey << 16);
    face.flags = 0;
    if (kind == 0) {
        points = D_800D3C8C;
        edge = D_800D3D2C[0];
        mid = edge + 4 * 4;
        end = edge + 5 * 4;
    } else {
        points = D_800D3CCC;
        edge = D_800D3D7C[0];
        mid = edge + 6 * 4;
        end = edge + 8 * 4;
    }
    for (; edge != mid; edge += 4) {
        line.corners[0] = face.corners[0] = &points[edge[0]];
        line.corners[1] = face.corners[1] = &points[edge[1]];
        line.corners[2] = face.corners[3] = &points[edge[2]];
        line.corners[3] = face.corners[2] = &points[edge[3]];
        packet = buildLineF4(&line, packet, ot, zShift);
        face.color = lit;
        face.flags = (face.flags & ~3) | 9;
        packet = buildPolyF4(&face, packet, ot, zShift);
        face.color = dark;
        face.flags = (face.flags & ~3) | 0xA;
        packet = buildPolyF4(&face, packet, ot, zShift);
    }
    for (; edge != end; edge += 4) {
        face.corners[0] = &points[edge[0]];
        face.corners[1] = &points[edge[1]];
        face.corners[2] = &points[edge[2]];
        face.corners[3] = &points[edge[3]];
        face.color = lit;
        face.flags = (face.flags & ~3) | 9;
        packet = buildPolyF4(&face, packet, ot, zShift);
        face.color = dark;
        face.flags = (face.flags & ~3) | 0xA;
        packet = buildPolyF4(&face, packet, ot, zShift);
    }
    PRIM_BUFFER_FREE = packet;
}

/* Constructs a St02MeshMover for a mesh of the stage and where it is (StageTurn_createNodeEntity). */
StageMeshMover *St02MeshMover_init(StageMeshMover *this, Mesh *mesh, Vec3 *pos) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_MESH_MOVER_VTABLE.entries;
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
    this->vtable = &ST02_MESH_MOVER_VTABLE.entries;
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

/* A sprite turning about z (St02SpinningSprite_init, virtual table ST02_SPINNING_SPRITE_VTABLE): StageTurn_startRound
 * makes six in a ring, of the two looks in turn; St02SpinningSprite_draw draws a textured quad of 0x600 at its
 * position. */
typedef struct St02SpinningSprite {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Vec3 position;
    /* 0x24 */ u8 unk24[4];
    /* 0x28 */ s32 frame; /* of the texture, 0 to 3 (u = frame * 64) */
    /* 0x2C */ s32 angle; /* about z, random at the start */
    /* 0x30 */ s32 look;  /* 0 or 1: the texture's v and CLUT */
} St02SpinningSprite;

extern const EntityVtableData ST02_SPINNING_SPRITE_VTABLE;

/* Constructs a St02SpinningSprite at position, turned by angle, with bit 0 of look.
 * The match depends on reading the three words before storing any, as vecCopy does. */
St02SpinningSprite *St02SpinningSprite_init(St02SpinningSprite *this, Vec3 *position, s32 angle, s32 look) {
    s32 x, y, z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_SPINNING_SPRITE_VTABLE.entries;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->frame = 0;
    this->angle = angle;
    this->look = look & 1;
    return this;
}

/* St02SpinningSprite's tick: the next of its four frames, and a turn of 0x10. */
void St02SpinningSprite_tick(St02SpinningSprite *this) {
    this->frame = (this->frame + 1) & 3;
    this->angle += 0x10;
}

/* the sprite's texture: the v of its two looks, and their clut */
typedef struct {
    u8 a, b;
} St02SpriteV;
typedef struct {
    u16 a, b;
} St02SpriteClut;

/* The spinning sprite's quad before rotation. */
const SVECTOR D_800D3DFC[4] = {
    { -0x300, -0x300, 0, 0 },
    { 0x300, -0x300, 0, 0 },
    { -0x300, 0x300, 0, 0 },
    { 0x300, 0x300, 0, 0 },
};

/* Texture v for the sprite's two looks, followed by two padding bytes. */
const u8 D_800D3E1C[4] = { 0x70, 0xB0 };

/* The CLUT for each look. */
const u16 D_800D3E20[2] = { 0x3EF4, 0x3EB4 };

/* Draws the sprite in view: a 0x600 quad (D_800D3DFC) turned by angle at its position, the texture cell of frame and
 * look (buildPolyFT4). */
void St02SpinningSprite_draw(St02SpinningSprite *this, Camera *camera) {
    MATRIX m;
    MATRIX *matrix;
    u8 *packet;
    u_long *ot;
    s32 zShift;

    m = camera->view->rotation;
    setTranslation(m.t, (Vec3 *)&this->position);
    ot = camera->ot.slots;
    zShift = camera->zShift;
    matrix = &m;
    matrixRotateZ(matrix, this->angle);
    setModelMatrix(matrix);
    {
        u8 vs[2];
        u16 cluts[2];
        PolyFT4Shape shape;
        u8 u;
        u8 v;
        s32 look;
        u16 clut;

        *(St02SpriteV *)vs = *(const St02SpriteV *)D_800D3E1C;
        *(St02SpriteClut *)cluts = *(const St02SpriteClut *)D_800D3E20;
        look = this->look;
        v = vs[look];
        clut = cluts[look];
        u = this->frame << 6;
        shape.corners[0] = &D_800D3DFC[0];
        shape.corners[1] = &D_800D3DFC[1];
        shape.corners[2] = &D_800D3DFC[2];
        shape.corners[3] = &D_800D3DFC[3];
        UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
        UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 0x3F;
        shape.color = 0xC0C0C0;
        UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
        UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 0x3F;
        shape.flags = 9;
        shape.tpage = 0x2D;
        shape.clut = clut;
        packet = PRIM_BUFFER_FREE;
        PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
    }
}

extern const EntityVtableData ST02_TERMINAL_VTABLE;

void St02Terminal_clearQueue(St02Terminal *this);
void St02Terminal_clearGrid(St02Terminal *this);

/* Constructs the terminal for mesh, then clears its queue and its grid. */
St02Terminal *St02Terminal_init(St02Terminal *this, Mesh *mesh) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_TERMINAL_VTABLE.entries;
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
void St02Terminal_print(St02Terminal *this, const u8 *text) {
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
void St02Terminal_printAt(St02Terminal *this, const u8 *text, s32 startColumn, s32 row) {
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

/* Draws the terminal's text on its mesh (z 0x288), when visible: a quad of the font for each character of the grid
 * from topRow on that is not 0 or a space (buildPolyFT4), then a blue square behind them (buildPolyF4). The match
 * depends on the grid's row in a local of its own, inside the loop of the columns. */
void St02Terminal_draw(St02Terminal *this, Camera *camera) {
    MATRIX m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    FlatShape frame;
    u8 *packet;
    u_long *ot;
    s32 row;
    s32 column;
    s32 topRow;

    if (!cameraIsSphereVisible(camera, (VECTOR *)&ZERO_VECTOR, 0x400)) {
        return;
    }
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.firstDrawn - 1;
    m = *st02_getWorldMatrix(&this->mesh->object);
    setModelMatrix(&m);
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0x288;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808000;
    shape.clut = 0x3FF4;
    shape.tpage = 0xD;
    shape.flags = 8;
    topRow = this->topRow;
    for (row = 0; row < 12; row++) {
        for (column = 0; column < 16; column++) {
            s32 gridRow = (topRow + row) % 12;
            s32 c = this->grid[gridRow][column];

            if (c != 0 && c != ' ') {
                u8 u;
                u8 v;

                c -= 0x20;
                corners[0].vx = corners[2].vx = column * 76 - 0x264;
                corners[1].vx = corners[3].vx = (column + 1) * 76 - 0x264;
                corners[0].vy = corners[1].vy = row * 102 - 0x264;
                corners[2].vy = corners[3].vy = (row + 1) * 102 - 0x264;
                u = (c & 0xF) << 3;
                UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u;
                UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u + 7;
                v = (c & 0xF0) >> 1;
                UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = v;
                UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = v + 7;
                packet = buildPolyFT4(&shape, packet, ot, 0x10);
            }
        }
    }
    corners[0].vx = corners[2].vx = -0x264;
    corners[1].vx = corners[3].vx = 0x264;
    corners[0].vy = corners[1].vy = -0x264;
    corners[2].vy = corners[3].vy = 0x264;
    frame.corners[0] = &corners[0];
    frame.corners[1] = &corners[1];
    frame.corners[2] = &corners[2];
    frame.corners[3] = &corners[3];
    frame.color = 0xFF0000;
    frame.flags = 8;
    PRIM_BUFFER_FREE = buildPolyF4(&frame, packet, ot, 0x10);
}

/* The sign of a turn (St02TurnSign_init, virtual table ST02_TURN_SIGN_VTABLE, 0x34 bytes), made on the screen mesh
 * 15 with each turn's text (StageTurn_tickScenery): a quad whose texture is the turn's row of ST02_TURN_SIGN_UVS. */
typedef struct St02TurnSign {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Mesh *mesh;
    /* 0x1C */ s32 turn; /* the index of ST02_TURN_ANGLES and ST02_STR_ROTATE */
    /* 0x20 */ s32 halfWidth;
    /* 0x24 */ s32 halfHeight;
    /* 0x28 */ s32 brightness;
    /* 0x2C */ s32 state; /* St02TurnSignState */
    /* 0x30 */ s32 waitFrames; /* left in SIGN_SHOWN */
} St02TurnSign;

/* St02TurnSign's states (St02TurnSign_tick). */
typedef enum St02TurnSignState {
    SIGN_COMING, /* brightens */
    SIGN_SHOWN,
    SIGN_GOING, /* grows and fades, then deletes itself */
} St02TurnSignState;

extern const EntityVtableData ST02_TURN_SIGN_VTABLE;

/* Constructs a St02TurnSign of a turn for mesh; a half turn's (bit 1) waits 0x7C frames instead of 0x5C. */
St02TurnSign *St02TurnSign_init(St02TurnSign *this, Mesh *mesh, s32 turn) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_TURN_SIGN_VTABLE.entries;
    this->mesh = mesh;
    this->turn = turn & 3;
    this->halfWidth = 0x990;
    this->halfHeight = 0x990;
    this->brightness = 0;
    this->state = SIGN_COMING;
    this->waitFrames = (turn & 2) ? 0x7C : 0x5C;
    return this;
}

/* St02TurnSign's tick: eases its size to 0x264 square, brightens by 8 up to 0x80, waits, then grows and fades by 8
 * until it deletes itself. */
void St02TurnSign_tick(St02TurnSign *this) {
    this->halfWidth += (0x264 - this->halfWidth) >> 2;
    this->halfHeight += (0x264 - this->halfHeight) >> 2;
    switch (this->state) {
    case SIGN_COMING:
        this->brightness += 8;
        if (this->brightness >= 0x80) {
            this->state = SIGN_SHOWN;
        }
        break;
    case SIGN_SHOWN:
        this->waitFrames--;
        if (this->waitFrames < 0) {
            this->state = SIGN_GOING;
        }
        break;
    case SIGN_GOING:
        this->halfWidth += 0x40;
        this->halfHeight += 0x20;
        this->brightness -= 8;
        if (this->brightness <= 0) {
            entityDelete(&this->entity);
        }
        break;
    }
}

/* The turn sign and scrolling screen UV tables follow their readers so GCC keeps the unaligned copies. */
extern const u8 ST02_TURN_SIGN_UVS[4][3];

/* Draws the sign on its mesh (z 0x100): a quad of halfWidth by halfHeight, grey at brightness, the texture's u left,
 * u right and v from the turn's row of ST02_TURN_SIGN_UVS (left and right turns mirrored, quarter turns at v 0 and
 * half turns at v 0x40). The match depends on the table read through a local copy, as the game's inline makes it. */
void St02TurnSign_draw(St02TurnSign *this, Camera *camera) {
    MATRIX m;
    Mesh *mesh;
    SVECTOR corners[4];
    u8 uvs[4][3];
    PolyFT4Shape shape;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    u16 halfWidth;
    u16 halfHeight;
    u8 u0;
    u8 u1;
    u8 u2;
    s32 brightness;

    mesh = this->mesh;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    m = *st02_getWorldMatrix(&mesh->object);
    setModelMatrix(&m);
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0x100;
    halfWidth = this->halfWidth;
    halfHeight = this->halfHeight;
    corners[0].vx = corners[2].vx = -halfWidth;
    corners[1].vx = corners[3].vx = halfWidth;
    corners[0].vy = corners[1].vy = -halfHeight;
    corners[2].vy = corners[3].vy = halfHeight;
    memcpy(uvs, ST02_TURN_SIGN_UVS, sizeof(uvs));
    u0 = uvs[this->turn][0];
    u1 = uvs[this->turn][1];
    u2 = uvs[this->turn][2];
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    brightness = this->brightness;
    shape.color = brightness | (brightness << 8) | (brightness << 16);
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = u2;
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = u0;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = u1;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = u2 + 0x3F;
    shape.clut = 0x3F34;
    shape.tpage = 0x2C;
    shape.flags = 9;
    PRIM_BUFFER_FREE = buildPolyFT4(&shape, packet, ot, zShift);
}

/* Left u, right u and top v for each sign, in ST02_TURN_ANGLES order. */
const u8 ST02_TURN_SIGN_UVS[4][3] = {
    { 0xC0, 0xFF, 0 },
    { 0xFF, 0xC0, 0 },
    { 0xC0, 0xFF, 0x40 },
    { 0xFF, 0xC0, 0x40 },
};

extern const EntityVtableData ST02_SCREEN_VTABLE;

/* Constructs an St02Screen for mesh: unk20[i] = i up to 8, the rest of unk20 -1. */
St02Screen *St02Screen_init(St02Screen *this, Mesh *mesh) {
    s32 *table;
    s32 i;

    entityInit(&this->entity, 0);
    this->entity.vtable = &ST02_SCREEN_VTABLE.entries;
    this->mesh = mesh;
    this->scroll = 0x1000;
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

/* St02Screen's tick: scrolls by 0x10, back to 0x1000 once below -0x1200. */
void St02Screen_tick(St02Screen *this) {
    this->scroll -= 0x10;
    if (this->scroll < -0x1200) {
        this->scroll = 0x1000;
    }
}

void func_800D7918(St02Screen *this, Camera *camera, s32 angle);
void St02Screen_drawScroll(St02Screen *this, Camera *camera, s32 angle);

/* St02Screen's draw: St02Screen_drawScroll then func_800D7918 at the angles 0, 0x400, 0x800 and 0xC00. */
void St02Screen_draw(St02Screen *this, Camera *camera) {
    s32 angle;

    for (angle = 0; angle < 0x1000; angle += 0x400) {
        St02Screen_drawScroll(this, camera, angle);
        func_800D7918(this, camera, angle);
    }
}

/* The screen's offset from its rotated mesh for both the fixed and scrolling quads. */
const VECTOR D_800D3E30 = { -0x800, 0x980, -0x180, 0 };

/* Draws the screen's fixed row of eight textured quads (buildPolyFT4), from x i to i + 0x200 and y -8 to 0x210, at the
 * mesh's world matrix turned by angle and moved by D_800D3E30, into the camera's slot 12. */
void func_800D7918(St02Screen *this, Camera *camera, s32 angle) {
    VECTOR offset;
    MATRIX m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 i;
    s32 pos;
    s32 prev;

    packet = PRIM_BUFFER_FREE;
    offset = D_800D3E30;
    ot = camera->ot.slots + 0xC;
    zShift = camera->zShift;
    m = *st02_getWorldMatrix(&this->mesh->object);
    matrixRotateZ(&m, angle);
    matrixTranslate(&m, offset.vx, offset.vy, offset.vz);
    setModelMatrix(&m);
    corners[0].vy = corners[1].vy = -8;
    corners[2].vy = corners[3].vy = 0x210;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = 0x80;
    UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = 0x9F;
    UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = 0x30;
    UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = 0x4F;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.flags = 0;
    shape.color = 0x808080;
    shape.clut = 0x3F74;
    shape.tpage = 0xD;
    i = 0;
    pos = 0x200 << 16;
    do {
        corners[0].vx = corners[2].vx = i;
        corners[1].vx = corners[3].vx = i + 0x200;
        packet = buildPolyFT4(&shape, packet, ot, zShift);
        prev = pos;
        pos += 0x200 << 16;
        i = prev >> 16;
    } while (i < 0x1000);
    PRIM_BUFFER_FREE = packet;
}

extern const u8 D_800D3E40[10][2];
s32 st02_clipQuad(SVECTOR *corners, u8 *left, u8 *right);

/* Draws the quads of unk20 that scroll with scroll, at angle about z, each clipped to x 0..0x1000 (st02_clipQuad).
 * The match depends on the pointer walk (the first check shares the loop's pointer, which keeps `this` to four uses
 * and the game's saved registers) and the order of the stores: the two left edges, then the two right edges. */
void St02Screen_drawScroll(St02Screen *this, Camera *camera, s32 angle) {
    u8 uvs[9][2];
    VECTOR offset;
    MATRIX m;
    SVECTOR corners[4];
    PolyFT4Shape shape;
    u8 uv[2];
    u8 side0;
    u8 side1;
    Mesh *mesh;
    u8 *packet;
    u_long *ot;
    s32 zShift;
    s32 scroll;
    s32 a;
    s16 x;
    s32 *ptr;

    a = angle;
    packet = PRIM_BUFFER_FREE;
    memcpy(uvs, D_800D3E40, sizeof(uvs));
    offset = D_800D3E30;
    ot = camera->ot.slots + 6;
    zShift = camera->zShift;
    mesh = this->mesh;
    m = *st02_getWorldMatrix(&mesh->object);
    matrixRotateZ(&m, a);
    matrixTranslate(&m, offset.vx, offset.vy, offset.vz);
    setModelMatrix(&m);
    corners[0].vy = corners[1].vy = -8;
    corners[2].vy = corners[3].vy = 0x210;
    corners[0].vz = corners[1].vz = corners[2].vz = corners[3].vz = 0;
    shape.flags = 0;
    shape.corners[0] = &corners[0];
    shape.corners[1] = &corners[1];
    shape.corners[2] = &corners[2];
    shape.corners[3] = &corners[3];
    shape.color = 0x808080;
    shape.clut = 0x3F74;
    shape.tpage = 0xD;
    scroll = this->scroll;
    x = scroll & ~0x3F;
    corners[0].vx = corners[2].vx = x;
    corners[1].vx = corners[3].vx = x + 0x200;
    ptr = this->unk20;
    while (*ptr >= 0) {
        memcpy(uv, uvs[*ptr], sizeof(uv));
        side0 = uv[0];
        side1 = side0 + 0x1F;
        if (st02_clipQuad(&corners[0], &side0, &side1) == 0) {
            UV_BYTES(shape.uv0)[0] = UV_BYTES(shape.uv2)[0] = side0;
            UV_BYTES(shape.uv1)[0] = UV_BYTES(shape.uv3)[0] = side1;
            UV_BYTES(shape.uv0)[1] = UV_BYTES(shape.uv1)[1] = uv[1];
            UV_BYTES(shape.uv2)[1] = UV_BYTES(shape.uv3)[1] = uv[1] + 0x1F;
            packet = buildPolyFT4(&shape, packet, ot, zShift);
        }
        x += 0x200;
        corners[0].vx = corners[2].vx = x;
        corners[1].vx = corners[3].vx = x + 0x200;
        ptr++;
    }
    PRIM_BUFFER_FREE = packet;
}

/* Texture origins for the screen's nine scrolling tiles, with a final pair of padding bytes. */
const u8 D_800D3E40[10][2] = {
    { 0, 0x30 }, { 0x20, 0x30 }, { 0x40, 0x30 }, { 0x60, 0x30 },
    { 0, 0x50 }, { 0x20, 0x50 }, { 0x40, 0x50 }, { 0x60, 0x50 }, { 0x80, 0x50 },
};

/* Clips a quad of St02Screen_drawScroll (corners 0 and 2 on the left, 1 and 3 on the right) to x 0..0x1000,
 * moving the texture's left or right u to match; -1 when it is wholly outside. */
s32 st02_clipQuad(SVECTOR *corners, u8 *left, u8 *right) {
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
    this->entity.vtable = &ST02_MESH_DRAWER_VTABLE.entries;
    this->mesh = mesh;
    this->owner = owner;
    return this;
}

/* the mesh drawer's strip: six points, the two quads of 0x406060 grey */
const SVECTOR D_800D3E54[6] = {
    { -0x300, 0x80, -0x100, 0 },
    { -0x100, 0x80, -0x100, 0 },
    { 0x100, 0x80, -0x100, 0 },
    { -0x300, 0x300, -0x100, 0 },
    { -0x100, 0x300, -0x100, 0 },
    { 0x100, 0x300, -0x100, 0 },
};

/* Draws the mesh's two quads (buildPolyG4) unless the continue screen is shown: the strip of D_800D3E54 from the
 * mesh's world matrix, grey 0x406060 on its first row. The match depends on flags set after the corners and the
 * colors (its store then goes into the call's delay slot). */
void St02MeshDrawer_draw(St02MeshDrawer *this, Camera *camera) {
    MATRIX m;
    PolyG4Shape shape;
    Mesh *mesh;
    u8 *packet;
    u_long *ot;
    s32 zShift;

    if (Fight_isContinueShown(CURRENT_FIGHT)) {
        return;
    }
    mesh = this->mesh;
    ot = camera->ot.slots;
    zShift = camera->zShift;
    packet = PRIM_BUFFER_FREE;
    m = *st02_getWorldMatrix(&mesh->object);
    setModelMatrix(&m);
    shape.corners[0] = &D_800D3E54[0];
    shape.corners[1] = &D_800D3E54[1];
    shape.corners[2] = &D_800D3E54[3];
    shape.corners[3] = &D_800D3E54[4];
    shape.colors[0] = 0;
    shape.colors[1] = 0x406060;
    shape.colors[2] = 0;
    shape.colors[3] = 0;
    shape.flags = 0xA;
    packet = buildPolyG4(&shape, packet, ot, zShift);
    shape.corners[0] += 2;
    shape.corners[2] += 2;
    packet = buildPolyG4(&shape, packet, ot, zShift);
    PRIM_BUFFER_FREE = packet;
}

/* The stage's destructor: Fight's. */
void StageTurn_destroy(StageTurn *this, s32 flags) {
    Fight_destroy(&this->base, flags);
}

/* St02Grid's destructor. */
void St02Grid_destroy(Entity *this, s32 flags) {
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

/* St02SpinningSprite's destructor. */
void St02SpinningSprite_destroy(Entity *this, s32 flags) {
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

/* Closes the terminal, as st02_closeTerminal does inline (no caller or table names it; g++ emits it after
 * St02Terminal's destructor, as it emits St02Hit's inline methods after St02Hit's). */
void St02Terminal_close(St02Terminal *this) {
    this->closed = 1;
}

/* St02TurnSign's destructor. */
void St02TurnSign_destroy(Entity *this, s32 flags) {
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

/* The overlay is one object. Its .rodata follows the functions in order, including strings and jump tables,
 * then the virtual tables and the tables read through them. */
const EntityVtableData ST02_MESH_DRAWER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, entityTick),
        VTABLE_ENTRY(0, St02MeshDrawer_draw),
        VTABLE_ENTRY(0, St02MeshDrawer_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST02_SCREEN_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02Screen_tick),
        VTABLE_ENTRY(0, St02Screen_draw),
        VTABLE_ENTRY(0, St02Screen_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST02_TURN_SIGN_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02TurnSign_tick),
        VTABLE_ENTRY(0, St02TurnSign_draw),
        VTABLE_ENTRY(0, St02TurnSign_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST02_TERMINAL_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02Terminal_tick),
        VTABLE_ENTRY(0, St02Terminal_draw),
        VTABLE_ENTRY(0, St02Terminal_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST02_SPINNING_SPRITE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02SpinningSprite_tick),
        VTABLE_ENTRY(0, St02SpinningSprite_draw),
        VTABLE_ENTRY(0, St02SpinningSprite_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST02_MESH_MOVER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02MeshMover_tick),
        VTABLE_ENTRY(0, entityDraw),
        VTABLE_ENTRY(0, St02MeshMover_destroy),
    },
    VTABLE_END,
};

const EntityVtableData ST02_BLOCK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02Block_tick),
        VTABLE_ENTRY(0, St02Block_draw),
        VTABLE_ENTRY(0, St02Block_destroy),
    },
    VTABLE_END,
};

const VtableEntry ST02_BOX_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(-0x18),
    VTABLE_ENTRY(-0x18, St02Box_hit),
    VTABLE_ENTRY(-0x18, St02Box_destroy),
    VTABLE_END,
};

const EntityVtableData ST02_BOX_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02Box_tick),
        VTABLE_ENTRY(0, St02Box_draw),
        VTABLE_ENTRY(0, St02Box_destroy),
    },
    VTABLE_END,
};

const VtableEntry ST02_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, St02Hit_apply),
    VTABLE_ENTRY(0, St02Hit_destroy),
    VTABLE_END,
};

const EntityVtableData ST02_GRID_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, St02Grid_tick),
        VTABLE_ENTRY(0, St02Grid_draw),
        VTABLE_ENTRY(0, St02Grid_destroy),
    },
    VTABLE_END,
};

const VtableEntry STAGE_TURN_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, StageTurn_startRound),
    VTABLE_ENTRY(0, StageTurn_tick),
    VTABLE_ENTRY(0, Fight_createController),
    VTABLE_ENTRY(0, StageTurn_tickScenery),
    VTABLE_ENTRY(0, Fight_lightFighter),
    VTABLE_ENTRY(0, Fight_endRound),
    VTABLE_ENTRY(0, Fight_prepareNextRound),
    VTABLE_ENTRY(0, Fight_drawWorld),
    VTABLE_ENTRY(0, Fight_drawPauseMenu),
    VTABLE_ENTRY(0, StageTurn_createNodeEntity),
    VTABLE_ENTRY(0, StageTurn_isFallen),
    VTABLE_ENTRY(0, StageTurn_updateCamera),
    VTABLE_ENTRY(0, StageTurn_destroy),
    VTABLE_END,
};
const VECTOR ST02_ITEM_SPAWN_POSITIONS[7] = {
    { 0, 0, 0, 0 },
    { -0x540, -0x3C0, 0, 0 },
    { 0x540, 0x500, 0, 0 },
    { 0x100, -0x480, 0, 0 },
    { -0x100, 0x480, 0, 0 },
    { 0x480, 0x100, 0, 0 },
    { -0x480, 0x100, 0, 0 },
};
const ItemSpawnPoint ST02_ITEM_SPAWN_POINTS[8] = {
    /* flags, kind, x, y, z */
    { 0, -7, 0, 0, 0 },
    { 0, -0xA, -0x540, -0x3C0, 0 },
    { 0, -0xA, 0x540, 0x500, 0 },
    { 0, -4, 0x100, -0x480, 0 },
    { 0, -4, -0x100, 0x480, 0 },
    { 0, -5, 0x480, 0x100, 0 },
    { 0, -5, -0x480, 0x100, 0 },
    { -1, 0, 0, 0, 0 },
};
