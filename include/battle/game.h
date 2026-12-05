#ifndef DTBE_BATTLE_GAME_H
#define DTBE_BATTLE_GAME_H

/* What game.bin, the battle overlay, defines for itself and for the stage overlays (st00-st09) that run on it. */

#include "common.h"
#include "vtable.h"
#include "engine/game/character.h"
#include "engine/game/game_state.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/look_at.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/gfx/sprite.h"
#include "engine/lib/list.h"
#include "engine/math/lerp.h"
#include "engine/math/random.h"
#include "engine/system/thread.h"
#include "engine/task/entity.h"

EXTERN_C_BEGIN

/* One fight: the rounds, both sides, the camera, the map and the pause menu. It runs its rounds in a thread
 * of its own (Fight_run) and keeps itself in CURRENT_FIGHT. The stage overlays derive their classes from it
 * (their constructors call Fight_init and then install their own virtual table at 0xD34). Its size is not
 * known; 0xD38 is the end of what is known. */
typedef struct Fight {
    /* 0x000 */ Thread thread;
    /* 0x00C */ u8 unkC[0x10 - 0xC];
    /* 0x010 */ MeshScene *meshScene; /* the map, map/mapNN.dmm */
    /* 0x014 */ Chara *charas[4]; /* sides 0 and 1, then their evolved forms when EVOLUTION_LOADED */
    /* 0x024 */ struct InputHistory *inputs[2]; /* by side */
    /* 0x02C */ struct BattleSide *sides[2]; /* by side */
    /* 0x034 */ struct Controller *controllers[2]; /* the computer players (slot 0x18), NULL for a pad */
    /* 0x03C */ EntityGroup stageEntities; /* the map nodes' entities */
    /* 0x04C */ EntityGroup entities; /* the fighters, their effects and the battle messages */
    /* 0x05C */ EntityGroup evolutionEntities; /* the evolving fighter (and its cut-in): while it holds one, the
                                               * fight waits (Fighter_beginEvolutionScene) */
    /* 0x06C */ Group fighterGroup; /* the fighters' models */
    /* 0x0CC */ Group unkCC;
    /* 0x12C */ LookAt lookAt;
    /* 0x180 */ u8 unk180[0x1B0 - 0x180];
    /* 0x1B0 */ Camera camera;
    /* 0x1EC */ Camera camera2; /* cameraInitShared on camera: the same view, its own ordering table */
    /* 0x228 */ ListNode side1Shapes; /* the collision shapes of side 1's fighter */
    /* 0x230 */ ListNode side0Shapes;
    /* 0x238 */ ListNode stageShapes; /* the stage's and the items' */
    /* 0x240 */ s32 wins[2]; /* the rounds won, by side */
    /* 0x248 */ s32 gauges[2]; /* the sides' evolution gauges between rounds (Fight_destroySides keeps them,
                               * Fight_createSides gives them back) */
    /* 0x250 */ s32 winsNeeded;
    /* 0x254 */ s32 roundsLeft;
    /* 0x258 */ s32 mapAngle; /* the map's turn about z (Fight_setMapAngle; st02 turns it, the items read it) */
    /* 0x25C */ Transform mapTransform; /* the map's parent (meshSceneSetParent), turned by Fight_setMapAngle */
    /* 0x2A4 */ VECTOR up; /* (0, -0x1000, 0), given to setTerrainUp (Fight_setMapAngle) */
    /* 0x2B4 */ u8 unk2B4[0x2B8 - 0x2B4];
    /* 0x2B8 */ s32 wipe; /* the screen wipe: from 0x20 down to -6 (Fight_wipeIn), from 0 up to 0x26 (Fight_wipeOut) */
#if VERSION_JP
    /* 0x2BC */ s32 pauseCursor; /* 0 continue, 1 quit */
#else
    /* 0x2BC */ s16 pauseCursor; /* 0 continue, 1 quit; on pausePage 1, 0 no, 1 yes */
    /* 0x2BE */ s16 pausePage;   /* 1 while the menu asks again before quitting */
#endif
    /* 0x2C0 */ s32 pauseSide; /* the side that paused */
    /* 0x2C4 */ s32 pauseButtons; /* its pressed buttons */
    /* 0x2C8 */ u32 flags; /* FIGHT_FLAG_* */
    /* 0x2CC */ s32 continueFrames;   /* the continue screen's frames: its eye turns 24 a frame (Fight_updateCamera) */
    /* 0x2D0 */ Lerp continueDistance; /* the continue screen's eye distance from the fighter (Fight_showContinue) */
    /* 0x2E4 */ Lerp continueTilt;     /* the continue screen's eye tilt (its x rotation) */
    /* 0x2F8 */ s32 hasBackground; /* Fight_load sets it with the background; the bonus games and st01 clear it */
    /* 0x2FC */ Sprite background; /* drawn behind the world (Fight_drawWorld) */
    /* 0x314 */ s32 arena; /* GAME_STATE.arena */
    /* 0x318 */ u32 unk318; /* bit 0: until the round is over, the fighters and the entities draw in camera with the
                            * world, not in camera2 over it (st01 sets it, Fight_startRound clears it) */
    /* 0x31C */ Vec3 eye; /* Fight_updateCamera copies it into lookAt.eye */
    /* 0x328 */ u8 unk328[0x32C - 0x328];
    /* 0x32C */ Vec3 target; /* Fight_updateCamera eases it between the fighters and copies it into lookAt.target;
                              * st01 sways its x (st01_tickFallEvent) */
    /* 0x338 */ u8 unk338[0x33C - 0x338];
    /* 0x33C */ s32 boundLeft; /* the arena's bounds (Fight_setBounds), the stages' constants */
    /* 0x340 */ s32 boundTop;
    /* 0x344 */ u8 unk344[0x34C - 0x344];
    /* 0x34C */ s32 boundRight;
    /* 0x350 */ s32 boundBottom; /* the floor: a fighter more than 0x1000 below it has fallen (Fight_isFallen) */
    /* 0x354 */ s32 boundDepth;
    /* 0x358 */ u8 unk358[0x35C - 0x358];
    /* 0x35C */ s32 maxViewHalfWidth; /* half the smaller of the bounds' width and 4/3 of their height: the most
                                       * Fight_updateCamera frames on either side of the target */
    /* 0x360 */ MersenneTwister random;
    /* 0xD24 */ s32 steps; /* the round's frames, Fight_finishStep counts one per call */
    /* 0xD28 */ s32 timeLeft; /* the round's frames left: 3000 at its start, 1 with no time limit; 1 sends st08's
                               * stage to its end (st08_checkWinner) */
    /* 0xD2C */ u32 modeFlags; /* FIGHT_MODE_* */
    /* 0xD30 */ s32 cameraFocus; /* 0 both fighters, a side + 1 for its close-up (the evolution scene); st02 keeps
                                  * its camera's state in it (StageTurn_updateCamera) */
    /* 0xD34 */ const VtableEntry *vtable;
} Fight;

/* Fight.flags */
#define FIGHT_FLAG_OVER 0x1         /* Fight_end: the main loop stops */
#define FIGHT_FLAG_SLOW 0x2         /* slow motion after a knock-out: odd frames are skipped */
#define FIGHT_FLAG_ROUND_ENDING 0x4 /* Fight_setRoundEnding: from the round's result to the next round's start */
#define FIGHT_FLAG_STOP_ROUND 0x8   /* Fight_stopRound: the round ends with ROUND_STOPPED */
#define FIGHT_FLAG_ROUND_OVER 0x10  /* set after the round's messages */
#define FIGHT_FLAG_FREEZE 0x20      /* the sides are not updated */
#define FIGHT_FLAG_HOLD_CLOCK 0x40  /* the round's clock does not run */
#define FIGHT_FLAG_LAST_ROUND 0x80  /* a side has the wins, or no round is left */
#define FIGHT_FLAG_CONTINUE 0x100   /* Fight_showContinue */
#define FIGHT_FLAG_QUIT 0x200       /* the pause menu's quit */

/* Fight.modeFlags */
#define FIGHT_MODE_BONUS 0x1 /* a bonus game's fight: BONUS_FLAT and BONUS_GAME_TIME, the clock always runs */

/* Fight_getBonus's kinds, on a 0-10000 scale */
#define BONUS_PERFECT 0   /* 10000 with full life */
#define BONUS_LIFE 1      /* the life left */
#define BONUS_TIME 2      /* the seconds left * 100 */
#define BONUS_FLAT 3      /* 5000 */
#define BONUS_GAME_TIME 4 /* BONUS_TIME's value, the bonus games' pair with BONUS_FLAT */

/* whether the fight loaded the evolved forms (Fight_load: not in the basketball and target bonus games) */
extern s32 EVOLUTION_LOADED;
/* the fight Fight_init constructed last */
extern Fight *CURRENT_FIGHT;

/* the join state of the pause (game_main's): Start on a side pauses, and the pause's side leaves it */
extern JoinState PAUSE_JOIN;

/* where each side's fighter stands, by arena and side: at the start of a round (Fight_startRound) and when it is
 * put back (Fight_respawnFighter) */
extern const DVECTOR ARENA_START_POSITIONS[10][2];
extern const DVECTOR ARENA_RESPAWN_POSITIONS[10][2];

/* What makes the pad word of a side without a pad: its slot 0x08 gives the buttons for the side's fighter
 * (Controller_getButtons). The computer player derives from it, and the bonus stages derive their own. */
typedef struct Controller {
    /* 0x0 */ struct BattleSide *side; /* the side it plays */
    /* 0x4 */ const VtableEntry *vtable;
} Controller;

/* The owner of a collision shape, told of each touch: only a virtual table, COLLISION_OWNER_VTABLE, whose slot
 * 0x08 (pure: an empty method of the executable's) collideShapes calls with the other shape, and the destructor
 * CollisionOwner_destroy. Hit and many classes of the stages derive from it. */
typedef struct CollisionOwner {
    /* 0x0 */ const VtableEntry *vtable;
} CollisionOwner;

/* the virtual tables of CollisionOwner and Controller */
extern const VtableEntry COLLISION_OWNER_VTABLE[];
extern const VtableEntry CONTROLLER_VTABLE[];

/* BonusFight's result (BonusFight.result). */
enum BonusResult {
    BONUS_RESULT_PLAYING,      /* the game goes on */
    BONUS_RESULT_WON,          /* BonusFight_endWithWinner */
    BONUS_RESULT_DRAW,         /* BonusFight_endInDraw */
    BONUS_RESULT_ENDING = 0xFE, /* the message is gone: endWait frames to go */
    BONUS_RESULT_OVER = 0xFF
};

/* The bonus games' fight (BonusFight_init, virtual table BONUS_FIGHT_VTABLE): arenas 7 to 9, whose stage classes
 * (st07, st08, st09) derive from it. The mode is the arena - 7; the stages fill nodes and the gauges' maxima, and
 * end the game with BonusFight_endWithWinner or BonusFight_endInDraw. */
typedef struct BonusFight {
    /* 0x000 */ Fight base;
    /* 0xD38 */ s32 nodes[8]; /* mesh scene nodes the stage's constructor picks (BonusFight_startRound's effects) */
    /* 0xD58 */ VECTOR startPos[2]; /* by side: where the round starts */
    /* 0xD78 */ VECTOR holdPos[2];  /* by side: where BonusFight_holdFighter keeps the fighter */
    /* 0xD98 */ s16 holding[2]; /* by side: held until its clip ends (BonusFight_tick); stops st09's
                                 * BonusThrower_throw */
    /* 0xD9C */ u16 result;        /* BONUS_RESULT_* */
    /* 0xD9E */ u16 resultFrames;  /* counted up to resultDelay before the result runs */
    /* 0xDA0 */ u32 messageHandle; /* the handle of the result's battle message */
    /* 0xDA4 */ u32 jingleHandle;  /* the win jingle (sound 0x6D, 0x6F or 0x71 by arena), stopped by slot 0x38 */
    /* 0xDA8 */ MeshScene *meshScene; /* Fight_getMeshScene at the round's start; nodes are looked up in it */
    /* 0xDAC */ u8 unkDAC[0xF2C - 0xDAC];
    /* 0xF2C */ s16 gauges[2];  /* by side: the bars of modes 0 and 2, over gaugeMax (st07: frames a button is held) */
    /* 0xF30 */ s16 counts[2];  /* by side: mode 1's (st08) count, printed "%03d" and drawn over countMax */
    /* 0xF34 */ s16 gaugeMax;   /* 30 in st07 and st09, 15 in st08 */
    /* 0xF36 */ s16 countMax;   /* 120 in st08 */
    /* 0xF38 */ s16 markCounts[2]; /* by side: how many marks are set (BonusFight_addMark) */
    /* 0xF3C */ s16 marks[2][10];  /* by side: mode 0's (st07) ten marks */
    /* 0xF64 */ u16 scores[2]; /* by side: mode 2's (st09) score, printed "%06d"; the leader's palette pulses */
    /* 0xF68 */ u16 resultDelay; /* frames before the result runs: 90 in st07, 120 in st08 */
    /* 0xF6A */ u16 hudHidden;   /* the bonus HUD draws nothing while set */
    /* 0xF6C */ u16 endWait;     /* 60 frames in BONUS_RESULT_ENDING */
    /* 0xF6E */ u8 unkF6E[0xF70 - 0xF6E];
} BonusFight;

Fight *Fight_init(Fight *fight);
void Fight_destroy(Fight *fight, s32 flags);

/* the fight's camera and its look-at */
Camera *Fight_getCamera(Fight *fight);
LookAt *Fight_getLookAt(Fight *fight);
/* sets the camera's view from the look-at (the stages call it after moving the look-at) */
void Fight_applyView(Fight *fight);

/* a random number from the fight's own generator */
u32 Fight_random(Fight *fight);

/* add a collision shape of side 1's fighter, of side 0's, of the stage (or an item) */
void Fight_addSide1Shape(Fight *fight, ListNode *node);
void Fight_addSide0Shape(Fight *fight, ListNode *node);
void Fight_addStageShape(Fight *fight, ListNode *node);

/* add an entity (when not NULL) to the stage entities, or to the entities; return it */
Entity *Fight_addStageEntity(Fight *fight, Entity *entity);
Entity *Fight_addEntity(Fight *fight, Entity *entity);

EntityGroup *Fight_addEvolutionEntity(Fight *fight, Entity *entity);
s32 Fight_isEvolutionPlaying(Fight *fight);
s32 Fight_isPlayHeld(Fight *fight);
s32 Fight_isRoundOver(Fight *fight);
void Fight_setMapAngle(Fight *fight, s32 angle);
void Fight_respawnFighter(Fight *fight, s32 side);
s32 Fight_getScore(Fight *fight, s32 side);
s32 Fight_getBonus(Fight *fight, s32 side, s32 kind);
void unlockBonusGame(s16 arena);
s32 Fight_computeBonus(Fight *fight, s32 side);
s32 Fight_getWins(Fight *fight, s32 side);
void Fight_updatePauseMenu(Fight *fight);
void Fight_draw(Fight *fight);
s32 Fight_isContinueShown(Fight *fight);
MeshScene *Fight_getMeshScene(Fight *fight);

/* the fighter of a side (0 or 1) */
struct Fighter *Fight_getFighter(Fight *fight, s32 side);
void Fight_setBounds(Fight *fight, s32 left, s32 right, s32 top, s32 bottom, s32 depth);

/* the virtual methods the stages override and call from theirs */
void Fight_startRound(Fight *fight);
void Fight_createNodeEntities(Fight *fight);
void Fight_tick(Fight *fight);
void Fight_tickScenery(Fight *fight);
void Fight_stopRound(Fight *fight);
void Fight_updateCamera(Fight *fight);
void Fight_drawWorld(void *object);
/* the Fight methods the stages' virtual tables keep */
void Fight_lightFighter(Fight *fight, struct Fighter *fighter);
void Fight_endRound(void);
void Fight_prepareNextRound(void);
void *Fight_createController(void *fight, s32 side, struct BattleSide *battleSide);
void Fight_drawPauseMenu(Fight *fight);
s32 Fight_createNodeEntity(void);
s32 Fight_isFallen(Fight *fight, Vec3 *position);

/* whether the segment from from to to hits the map, moving to to the hit */
s32 castMapRay(Vec3 *to, Vec3 *from);
s32 testMapRay(Vec3 *start, Vec3 *end);

/* integrates velocity by force over mass (divide16), setting move to the mean of the old and new velocity */
void integrateForce(Vec3 *move, Vec3 *velocity, Vec3 *force, s32 mass);

BonusFight *BonusFight_init(BonusFight *fight);
void BonusFight_destroy(BonusFight *fight, s32 flags);
/* its virtual slots, which the stages call from theirs */
void BonusFight_startRound(BonusFight *fight);
void BonusFight_tick(BonusFight *fight);
void BonusFight_tickScenery(BonusFight *fight);
void BonusFight_prepareNextRound(BonusFight *fight);
/* the ends of a bonus game, and holding a side's fighter in place while its clip plays */
void BonusFight_endWithWinner(BonusFight *fight, struct Fighter *winner, struct Fighter *loser);
void BonusFight_endInDraw(BonusFight *fight);
void BonusFight_holdFighter(BonusFight *fight, u16 side);
void BonusFight_addMark(BonusFight *fight, s16 side);
Controller *Controller_init(Controller *controller, struct BattleSide *side);
void Controller_destroy(Controller *controller, s32 flags);

EXTERN_C_END

#endif /* DTBE_BATTLE_GAME_H */
