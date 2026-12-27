#ifndef DTBE_BATTLE_GAME_CLASSES_H
#define DTBE_BATTLE_GAME_CLASSES_H

/* Classes of game.bin known only by their layout so far, named after their
 * constructors, and the functions several of its source files share. */

#include "common.h"
#include "vtable.h"
#include <libgpu.h>
#include "battle/game.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/gfx/scene_graph.h"
#include "engine/lib/list.h"
#include "engine/math/vector.h"
#include "engine/task/entity.h"
#include "engine/game/loading_screen.h"

EXTERN_C_BEGIN

/* A state of a fighter (FighterState_init, virtual table FIGHTER_STATE_VTABLE): the fighter keeps two, its body
 * state and its attack state (Fighter.bodyState / attackState), and switches one by running another state's
 * constructor on the same memory. Slots: 0x08 tick (the fighter's tick), 0x10 jump, 0x18 drop, 0x20 attack (its
 * handleInput), 0x28 hit (the hit applier, Fighter_takeHit). */
typedef struct FighterState {
    /* 0x0 */ s32 state;              /* FIGHTER_STATE_* */
    /* 0x4 */ s32 frame;              /* handed to the fighter's slot of the state, then counted up */
    /* 0x8 */ struct Fighter *fighter;
    /* 0xC */ const VtableEntry *vtable;
} FighterState;

/* A move of a face (FaceEntry.moves): a rectangle of the frame buffer and where Fighter_draw copies it. The
 * destination is a rectangle of the same size, of which only x and y are read. */
typedef struct FaceMove {
    /* 0x0 */ const RECT *position;
    /* 0x4 */ const RECT *rect;
} FaceMove;

/* A face of a fighter (Fighter_setFaceTable gives the table, Fighter_setFace picks one): the frame buffer
 * copies that draw it and their count. */
typedef struct FaceEntry {
    /* 0x0 */ const FaceMove *moves;
    /* 0x4 */ s32 count;
} FaceEntry;

/* An attack of a fighter's params, as Fighter_runAttack runs it. */
typedef struct Attack {
    /* 0x00 */ s32 parts;            /* the attack bits: the model parts that hit (Fighter_getPartMask) */
    /* 0x04 */ s16 firstActiveFrame; /* the frames the parts hit in */
    /* 0x06 */ s16 lastActiveFrame;
    /* 0x08 */ s32 lungeX;           /* the impulse at its first frame, by the facing */
    /* 0x0C */ s32 lungeY;
    /* 0x10 */ s32 drag;             /* vx * drag >> 12 each frame */
    /* 0x14 */ s32 cancelFrame;      /* the next attack may chain after it */
    /* 0x18 */ s32 knockbackX;
    /* 0x1C */ s32 knockbackY;
    /* 0x20 */ s32 hitDamage;        /* the damage (HIT_DAMAGE_MASK) and the hit's flags */
} Attack;

/* A character's params, its row of FIGHTER_PARAMS (0x180 bytes; the code uses up to attacks[8]). */
typedef struct FighterParams {
    /* 0x00 */ u16 flags;      /* FIGHTER_PARAM_* */
    /* 0x02 */ s16 height;     /* the point above the position; 3/4 of it is the radius */
    /* 0x04 */ s32 mass;       /* 16.16, copied to Fighter.mass */
    /* 0x08 */ s32 walkSpeed;
    /* 0x0C */ s32 dashSpeed;
    /* 0x10 */ s32 jumpSpeed;
    /* 0x14 */ u16 stunLimit;  /* the side's stun count it takes to be dizzy */
    /* 0x16 */ u16 defense;     /* the 1/256ths of a hit's damage it takes off (Fighter_takeHit) */
    /* 0x18 */ s32 airSideClip; /* the clip of Fighter_airSideAttack */
    /* 0x1C */ u16 gaugeGains[16]; /* by MOVE_*: the evolution gauge a move gives when it hits */
    /* 0x3C */ Attack attacks[9]; /* attack1-3, dash, up, crouch, air up, air side, air attack */
} FighterParams;

/* FighterParams.flags */
#define FIGHTER_PARAM_EVOLVED 0x1 /* does not evolve: clear for exactly the ten characters that do */
/* the side has one form (Fighter.flags.singleForm, Fighter_setUp): set for CHARACTER_IMPERIALDRAMON_PALADIN_MODE,
 * CHARACTER_OMEGAMON, CHARACTER_BOSS and CHARACTER_SECRET */
#define FIGHTER_PARAM_SINGLE_FORM 0x2
#define FIGHTER_PARAM_START_TURNED 0x4   /* starts at angle 0x800, half a turn (Fighter_setUp) */
#define FIGHTER_PARAM_START_UNTURNED 0x8 /* starts at angle 0 (Fighter_setUp) */
/* which way the pose of the round's end faces (Fighter_applyPose): its back or its front to the camera, else right
 * or left */
#define FIGHTER_PARAM_WIN_POSE_BACK 0x10
#define FIGHTER_PARAM_WIN_POSE_FRONT 0x20
#define FIGHTER_PARAM_END_POSE_BACK 0x40
#define FIGHTER_PARAM_END_POSE_FRONT 0x80
#define FIGHTER_PARAM_POSE_RIGHT 0x400
#define FIGHTER_PARAM_POSE_LEFT 0x800
/* bits 8 and 9 (0 to 3): the character's type, which applyTypeMatchup weighs against a hit's type */
#define FIGHTER_PARAM_TYPE(type) ((type) << 8)

/* the params of the characters, by CHARACTER_* */
extern const FighterParams FIGHTER_PARAMS[];
/* the model part of each attack bit (Attack.parts), by CHARACTER_* */
extern const s8 FIGHTER_PART_MAPS[][10];

/* One side of the fight (BattleSide_init, virtual table BATTLE_SIDE_VTABLE at 0x38; Fight.sides): its starting
 * fighter, that fighter's evolution (itself when it has none), the one fighting, and what both forms share: the
 * side's life, evolution gauge and stun (Fighter.battleSide). */
typedef struct BattleSide {
    /* 0x00 */ struct Fighter *fighter;   /* the starting form */
    /* 0x04 */ struct Fighter *evolution; /* its evolution (CHARACTER_EVOLUTIONS), or fighter itself */
    /* 0x08 */ struct Fighter *current;   /* the one fighting (BattleSide_swapCharacter) */
    /* 0x0C */ s32 holdFrames;            /* after the evolution's swap the fighter stands still (60 frames) */
    /* 0x10 */ s32 phaseFrames;           /* frames to the evolution's next phase; the side takes them */
    /* 0x14 */ s32 swapDelay;             /* frames until the forms swap; BattleSide_beginDevolution sets 16 */
    /* 0x18 */ s32 phase;                 /* the evolution scene's phase (BattleSide_tick), -1 after it */
    /* 0x1C */ s32 lifeMax;
    /* 0x20 */ s32 life;                  /* the fighter is knocked out at 0 */
    /* 0x24 */ s32 gauge;                 /* the evolution gauge, 0 to 0x10000 (full) */
    /* 0x28 */ s32 stun;                  /* hits add to it, it wears off; at FighterParams.stunLimit, dizzy */
    /* 0x2C */ s32 frozen;                /* set by BattleSide_freeze: life, gauge and stun stop changing */
    /* 0x30 */ s32 evolutionRequested;    /* BattleSide_requestEvolution; BattleSide_tick starts the scene */
    /* 0x34 */ s32 evolving;              /* from the scene's start to the hold's end; the other side waits */
    /* 0x38 */ const VtableEntry *vtable;
} BattleSide;

/* An effect a fighter runs for a time (two of them: the item effect at 0x464 and the one at 0x478):
 * updateItemEffect counts the timer down, clearing the whole when it reaches 0, and switches on the kind. */
typedef struct TimedEffect {
    /* 0x00 */ s32 kind;  /* 1 to 6 (the items' effects) */
    /* 0x04 */ s32 timer; /* frames */
    /* 0x08 */ s32 power; /* the 1/256 damage scale of kinds 1 and 2 */
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
} TimedEffect;

/* A collision line of the mesh scene (MeshSceneLink.lines, 0x10 each; initTerrainLine builds one): two
 * endpoints, then the line equation normalX * x + normalY * y + offset. */
typedef struct TerrainLine {
    /* 0x0 */ s16 x0;
    /* 0x2 */ s16 y0;
    /* 0x4 */ s16 x1;
    /* 0x6 */ s16 y1;
    /* 0x8 */ s16 normalX;
    /* 0xA */ s16 normalY;
    /* 0xC */ s32 offset;
} TerrainLine;

void addCollisionLink(MeshSceneLink *link, s32 *lines, s32 lineCount);
void initTerrainLine(TerrainLine *line, const DVECTOR *from, const DVECTOR *to);

/* Where a segment crosses the collision lines of the shown COLLISION_LINKS (TerrainProbe_cast); the fighter
 * keeps one for its floor (Fighter.floorProbe). */
typedef struct TerrainProbe {
    /* 0x00 */ TerrainLine line;  /* the line hit (castTerrainLink copies it) */
    /* 0x10 */ s32 startDistance; /* the line distances of the two ends (getCrossingPoint) */
    /* 0x14 */ s32 endDistance;
    /* 0x18 */ VECTOR localStart; /* the ends in the link's space (vz cleared) */
    /* 0x28 */ VECTOR localEnd;
    /* 0x38 */ VECTOR localHit;   /* the crossing point */
    /* 0x48 */ VECTOR start;      /* the segment, in world space */
    /* 0x58 */ VECTOR end;
    /* 0x68 */ VECTOR normal;     /* the hit line's, rotated by its link's matrix (Fighter_landOnFloor dots it) */
    /* 0x78 */ MeshSceneLink *link; /* the link of COLLISION_LINKS hit last */
} TerrainProbe;

/* the list of the mesh scene links that have collision lines (COLLISION_LINKS) */
ListNode *getCollisionLinks(void);

/* CollisionShape's flags: bit fields over one word (CollisionShape_setDisabled, collideShapes and the USA
 * Fighter_updateModel store them the way only a bit field compiles) */
typedef union CollisionShapeFlags {
    u32 word; /* the constructors clear it */
    struct {
        u32 disabled : 1; /* collideShapes skips it; the debug draw tints it */
        u32 touched : 1;  /* collideShapes ORs in whether it touched another */
    } bits;
} CollisionShapeFlags;

#define COLLISION_SHAPE_TOUCHED 0x2 /* flags.bits.touched in flags.word */

/* A collision sphere (virtual table COLLISION_SPHERE_VTABLE): its first 0x34 bytes are the CollisionShape it
 * derives from (the same fields), then a position and a radius; CollisionSphere_overlaps is its test. The hits
 * that touch it (Hit_apply, and st02's St02Hit_apply, st00's StageHit_apply) add into its hit fields; the fighter
 * keeps one as its collider (Fighter.collider, getHitFighter finds the entity of the hit). */
typedef struct CollisionSphere {
    /* 0x00 */ ListNode link;
    /* 0x08 */ void *owner;       /* its CollisionOwner: a Hit in game.bin, a StageHit in st00 */
    /* 0x0C */ CollisionShapeFlags flags;
    /* 0x10 */ s32 unk10;         /* the other's must be 0 for an overlap (a kind of shape?) */
    /* 0x14 */ Entity *entity;    /* the entity it belongs to (CollisionShape_setEntity) */
    /* 0x18 */ u32 hitDamage;     /* the damage of the hits added (HIT_DAMAGE_MASK, saturating) and their flags */
    /* 0x1C */ s32 hitKind;       /* the sum of their kinds */
    /* 0x20 */ Vec3 hitKnockback; /* the sum of their knockbacks */
    /* 0x2C */ s32 hitKnockbackPad;
    /* 0x30 */ const VtableEntry *vtable;
    /* 0x34 */ Vec3 position;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 radius;
} CollisionSphere;

/* A box a fighter hits or is hit with (Fighter_updateBoxes keeps them): the least and greatest corner of the eight it
 * was fitted to, and the matrix they were placed with. */
typedef struct Box {
    /* 0x00 */ VECTOR min;
    /* 0x10 */ VECTOR max;
    /* 0x20 */ MATRIX *matrix; /* what matrixMul returned (Fighter_updateBoxes) */
} Box;

/* A move's pay when it hits (Fighter.rewards, by MOVE_*): score points to the side and evolution gauge. */
typedef struct MoveReward {
    /* 0x0 */ u16 score;
    /* 0x2 */ u16 gauge;
} MoveReward;
MoveReward *MoveReward_init(MoveReward *reward);

/* Fighter.flags: bit fields over one word (Fighter_updatePhysics stores them and reads dashing as only a bit field
 * compiles: lbu for the top bit of the first byte). The USA release has one more bit (unk4) under frozen, so the
 * bits from frozen on are one higher there. */
typedef union FighterFlags {
    u32 word;
    struct {
        u32 computer : 1;    /* GAME_STATE's side is the computer */
        u32 singleForm : 1;  /* the side has no other form: its gauge feeds special 3 (Fighter_isSingleForm) */
        u32 onGround : 1;    /* Fighter_checkGround's result, each physics step */
        u32 landed : 1;      /* Fighter_landOnFloor's result, each physics step (Fighter_isThrowable) */
#if !VERSION_JP
        u32 unk4 : 1;        /* runs the physics' floor steps off the ground too */
#endif
        u32 frozen : 1;      /* Fighter_freeze */
        u32 cancelable : 1;  /* the attack can be cancelled now (Fighter_setCancelable; cleared every tick) */
        u32 steeringLocked : 1; /* no air control for a frame (Fighter_lockSteering, Fighter_takeSteeringLock) */
        u32 dashing : 1;     /* set every frame of a dash; the physics step skips the friction and clears it */
    } bits;
} FighterFlags;

/* The fighter of a side: the base class of the 24 fighters (virtual table FIGHTER_VTABLE, 0x4A4 bytes; the
 * fighters put their own fields from 0x4A4 on). createFighter builds one by CHARACTER_*; a side that can evolve
 * has two, the selected form and its evolution, which share the side object. */
typedef struct Fighter {
    /* 0x000 */ Entity entity;
    /* 0x018 */ u8 bodyStateStorage[0x100];   /* the body state object, built in place (bodyState points here) */
    /* 0x118 */ u8 attackStateStorage[0x100]; /* the attack state object, the same way */
    /* 0x218 */ s32 character;                /* CHARACTER_*: its params, its tamer, its sounds */
    /* 0x21C */ s32 side;                     /* 0 or 1: its pad port, its sound group, its VRAM half */
    /* 0x220 */ const FighterParams *params;
    /* 0x224 */ const FaceEntry *faceTable;
    /* 0x228 */ Fight *fight;
    /* 0x22C */ FighterState *bodyState;
    /* 0x230 */ FighterState *attackState;
    /* 0x234 */ struct InputHistory *input;
    /* 0x238 */ BattleSide *battleSide;      /* the side object, shared by both forms of the side */
    /* 0x23C */ s32 unk23C;
    /* 0x240 */ Entity *holder;               /* the entity of holderHandle (Fighter_attachToPart) */
    /* 0x244 */ u32 holderHandle;             /* the fighter the model is attached to (held), or 0 */
    /* 0x248 */ u32 cutInHandle;              /* the evolution's CutIn (Fighter_spawnEvolutionCutIn) */
    /* 0x24C */ s32 clipBlendFrames;        /* the blend frames clip started with */
    /* 0x250 */ s32 clip;                     /* the movement clip (FIGHTER_CLIP_*), or negative */
    /* 0x254 */ s32 actionClip;               /* the one-shot clip played over it, or negative */
    /* 0x258 */ s32 pendingPose;              /* FIGHTER_STATE_END_POSE or FIGHTER_STATE_WIN_POSE */
    /* 0x25C */ s32 voiceHandle;              /* the sound Fighter_playVoice played */
    /* 0x260 */ TerrainProbe floorProbe;       /* the map below the fighter */
    /* 0x2DC */ CollisionSphere collider;         /* what the hits add into */
    /* 0x324 */ s32 bodyBoxes;                /* Box[], the parts' boxes (Fighter_updateBoxes) */
    /* 0x328 */ s32 bodyBoxCount;
    /* 0x32C */ s32 attackBoxes;              /* Box[], the boxes of the parts that hit */
    /* 0x330 */ s32 attackBoxCount;
    /* 0x334 */ s32 special1Cooldown;       /* frames until circle starts special 1 again (Fighter_handleInput) */
    /* 0x338 */ s32 special2Cooldown;       /* triangle, special 2 */
    /* 0x33C */ s32 special3Cooldown;       /* R1, special 3 or the evolution */
    /* 0x340 */ s32 comboHits;
    /* 0x344 */ u8 unk344[0x348 - 0x344];
    /* 0x348 */ MoveReward rewards[13];       /* by MOVE_*, Fighter_setMoveReward */
    /* 0x37C */ FighterFlags flags;
    /* 0x380 */ s32 airMovesUsed;             /* bits of the air moves made since the fighter left the ground */
    /* 0x384 */ Vec3 position;                /* in 1/256ths */
    /* 0x390 */ s32 positionPad;
    /* 0x394 */ Vec3 lastPosition;            /* before the last move (Fighter_move) */
    /* 0x3A0 */ u8 unk3A0[4];
    /* 0x3A4 */ Vec3 velocity;                /* added to the position every step */
    /* 0x3B0 */ s32 velocityPad;
    /* 0x3B4 */ Vec3 force;                   /* force / mass is added to the velocity every step, then cleared */
    /* 0x3C0 */ s32 forcePad;
    /* 0x3C4 */ s32 mass;                     /* 16.16, the params' */
    /* 0x3C8 */ VECTOR unk3C8;                /* Patamon_lerpXY interpolates it (Patamon) */
    /* 0x3D8 */ Vec3 rotation;                /* Fighter_updateRotation turns it toward targetRotation */
    /* 0x3E4 */ s32 rotationPad;
    /* 0x3E8 */ Vec3 targetRotation;          /* its vy is the facing (FIGHTER_YAW_*) */
    /* 0x3F4 */ s32 targetRotationPad;
    /* 0x3F8 */ Chara *chara;                 /* the model's files */
    /* 0x3FC */ Model *model;                 /* Fighter_setUp makes it with modelInit */
    /* 0x400 */ Lights lights;                /* the camera's (Fight_lightFighter) */
    /* 0x440 */ s32 vramY;                    /* 0x100 for side 1: the VRAM half of its textures */
    /* 0x444 */ s32 face;                     /* the FaceEntry to draw, ~it once drawn */
    /* 0x448 */ u32 attackParts;              /* the model parts that hit now (Fighter_updateBoxes) */
    /* 0x44C */ s32 hitDamage;                /* the hit the attack lands (Fighter_hitOpponent), the Attack's */
    /* 0x450 */ s32 hitKind;
    /* 0x454 */ Vec3 hitKnockback;
    /* 0x460 */ s32 hitKnockbackPad;
    /* 0x464 */ TimedEffect itemEffect;       /* updateItemEffect runs it */
    /* 0x478 */ TimedEffect typeEffect;       /* a typed hit's (Fighter_startTypeEffect); updateTypeEffect runs it */
    /* 0x48C */ s32 dropThroughFrames;     /* no landing while > 0 (Fighter_updatePhysics); 8 on a drop through */
    /* 0x490 */ s32 hitFlashFrames;         /* after a hit: the fighter is lit white on its odd frames */
    /* 0x494 */ s32 comboResetFrames;         /* out of the flinch: frames until comboHits resets */
    /* 0x498 */ s32 invulnerableFrames;       /* after getting up or a respawn (Fighter_isInvulnerable) */
    /* 0x49C */ s32 unk49C;
    /* 0x4A0 */ s32 unk4A0;                   /* MetalGarurumon_airSpecial1 sets it to 1 */
} Fighter;

/* Fighter.targetRotation.vy, the way the fighter faces */
#define FIGHTER_YAW_CAMERA 0      /* its front to the camera */
#define FIGHTER_YAW_RIGHT 0x401
#define FIGHTER_YAW_AWAY 0x800    /* its back to the camera */
#define FIGHTER_YAW_LEFT (-0x401)

/* the damage bits of a hit word; its flags are above them (bits 27 and 28: the guards that do not block it) */
#define HIT_DAMAGE_MASK 0x3FFFF
/* the fields of a hit word that Fighter_takeHit reads */
#define HIT_MOVE_SHIFT 18          /* bits 18 to 21: the MOVE_* whose reward the hit pays */
#define HIT_MOVE(move) ((move) << HIT_MOVE_SHIFT)
#define HIT_FLAG_COMBO 0x800000    /* pays the move's whole reward, scaled by the combo count */
#define HIT_TYPE_SHIFT 24          /* bits 24 and 25: its type (applyTypeMatchup, the type effect) */
#define HIT_TYPE(type) ((type) << HIT_TYPE_SHIFT)
#define HIT_FLAG_CHIP 0x4000000    /* blocked, it still takes the damage (a quarter of it from 5 up) */
/* the guards that do not stop it (Fighter_blocks, FighterState_hitUnlessGuarded) */
#define HIT_FLAG_OVERHEAD 0x8000000 /* a crouching guard */
#define HIT_FLAG_LOW 0x10000000     /* a standing guard */
/* the flags of a hit word that FighterStateFlinch_init reads */
#define HIT_FLAG_STUN 0x20000000       /* fills the side's stun count (BattleSide_fillStun) */
#define HIT_FLAG_LAUNCH 0x40000000     /* flinches in the air (FighterStateAirFlinch_init) */
#define HIT_FLAG_KNOCK_DOWN 0x80000000 /* knocks the fighter down (FighterStateDown_init) */


/* The states of a fighter: its body state and its attack state keep one each (Fighter_getBodyStateId,
 * Fighter_getAttackStateId); each sets it and calls its slot of FIGHTER_VTABLE every frame. */
enum FighterStateId {
    FIGHTER_STATE_INTRO = 0,
    FIGHTER_STATE_IDLE = 1,
    FIGHTER_STATE_CROUCH = 2,
    FIGHTER_STATE_JUMP = 3,
    FIGHTER_STATE_FALL = 4,
    FIGHTER_STATE_WALK_LEFT = 5,
    FIGHTER_STATE_WALK_RIGHT = 6,
    FIGHTER_STATE_DASH_LEFT = 7,
    FIGHTER_STATE_DASH_RIGHT = 8,
    FIGHTER_STATE_GUARD = 9,
    FIGHTER_STATE_CROUCH_GUARD = 0xA,
    FIGHTER_STATE_FLINCH = 0xB,
    FIGHTER_STATE_AIR_FLINCH = 0xC,
    FIGHTER_STATE_KNOCKED_DOWN = 0xD,
    FIGHTER_STATE_KNOCKED_OUT = 0xE,
    FIGHTER_STATE_GET_UP = 0xF,
    FIGHTER_STATE_DIZZY = 0x10,
    FIGHTER_STATE_END_POSE = 0x11,
    FIGHTER_STATE_WIN_POSE = 0x12,
    FIGHTER_STATE_HELD = 0x13,
    FIGHTER_STATE_ATTACK1 = 0x14,
    FIGHTER_STATE_ATTACK2 = 0x15,
    FIGHTER_STATE_ATTACK3 = 0x16,
    FIGHTER_STATE_UP_ATTACK = 0x17,
    FIGHTER_STATE_THROW = 0x18,
    FIGHTER_STATE_CROUCH_ATTACK = 0x19,
    FIGHTER_STATE_DASH_ATTACK = 0x1A,
    FIGHTER_STATE_AIR_UP_ATTACK = 0x1B,
    FIGHTER_STATE_AIR_ATTACK = 0x1C, /* neutral and side */
    FIGHTER_STATE_SPECIAL1 = 0x1D,
    FIGHTER_STATE_AIR_SPECIAL1 = 0x1E,
    FIGHTER_STATE_SPECIAL2 = 0x1F,
    FIGHTER_STATE_AIR_SPECIAL2 = 0x20,
    FIGHTER_STATE_SPECIAL3 = 0x21,
    FIGHTER_STATE_AIR_SPECIAL3 = 0x22
};

/* The clips of a fighter's model, the same for every character (the slots play them). */
enum FighterClip {
    FIGHTER_CLIP_STAND = 0,
    FIGHTER_CLIP_WALK = 1,
    FIGHTER_CLIP_DASH = 2,
    FIGHTER_CLIP_JUMP = 3,
    FIGHTER_CLIP_FALL = 4,
    FIGHTER_CLIP_ATTACK1 = 5,
    FIGHTER_CLIP_ATTACK2 = 6,
    FIGHTER_CLIP_ATTACK3 = 7,
    FIGHTER_CLIP_DASH_ATTACK = 8,
    FIGHTER_CLIP_AIR_ATTACK = 9,
    FIGHTER_CLIP_AIR_UP_ATTACK = 0xA,
    FIGHTER_CLIP_THROW = 0xB,
    FIGHTER_CLIP_GUARD = 0xC,
    FIGHTER_CLIP_FLINCH = 0xD,
    FIGHTER_CLIP_AIR_FLINCH = 0xE,
    FIGHTER_CLIP_DIZZY = 0xF,
    FIGHTER_CLIP_KNOCKED_DOWN = 0x10,
    FIGHTER_CLIP_DOWN = 0x11,
    FIGHTER_CLIP_GET_UP = 0x12,
    FIGHTER_CLIP_CROUCH = 0x13,
    FIGHTER_CLIP_CROUCH_ATTACK = 0x14,
    FIGHTER_CLIP_CROUCH_GUARD = 0x15,
    FIGHTER_CLIP_SPECIAL1 = 0x16,
    FIGHTER_CLIP_AIR_SPECIAL1 = 0x17,
    FIGHTER_CLIP_SPECIAL2 = 0x18,
    FIGHTER_CLIP_AIR_SPECIAL2 = 0x19,
    FIGHTER_CLIP_SPECIAL3 = 0x1A,
    FIGHTER_CLIP_AIR_SPECIAL3 = 0x1B,
    FIGHTER_CLIP_WIN_POSE = 0x1C,
    FIGHTER_CLIP_END_POSE = 0x1D,
    FIGHTER_CLIP_INTRO = 0x1E,
    FIGHTER_CLIP_UP_ATTACK = 0x1F
};

/* The moves that pay (Fighter.rewards, FighterParams.gaugeGains); the score each pays is in parentheses. */
enum Move {
    MOVE_ATTACK1 = 0,   /* (100) */
    MOVE_ATTACK2 = 1,   /* (100) */
    MOVE_ATTACK3 = 2,   /* (200) */
    MOVE_THROW = 3,     /* (400) */
    MOVE_UP = 4,        /* (200) */
    MOVE_CROUCH = 5,    /* (100) */
    MOVE_DASH = 6,      /* (300) */
    MOVE_AIR_UP = 7,    /* (400) */
    MOVE_AIR = 8,       /* (400) */
    MOVE_AIR_SIDE = 9,  /* (400) */
    MOVE_SPECIAL1 = 10, /* (100) */
    MOVE_SPECIAL2 = 11, /* (1000) */
    MOVE_SPECIAL3 = 12, /* (3000) */
    MOVE_COUNT
};

/* adds amount to the side's 16.16 evolution gauge, kept between 0 and 1.0 */
void Fighter_addGauge(Fighter *fighter, s32 amount);
/* the fighter's CHARACTER_* */
s32 Fighter_getCharacter(Fighter *fighter);
/* sets the position (kept in 1/256ths) from whole units */
void Fighter_setPosition(Fighter *fighter, Vec3 *position);
/* the position in whole units */
Vec3 *Fighter_getPosition(Fighter *fighter, Vec3 *out);
/* the fighter's params */
const FighterParams *Fighter_getParams(Fighter *fighter);
s32 Fighter_getComboHits(Fighter *fighter);
/* whether the fighter stands on the stage part that moves with matrix */
s32 Fighter_isStandingOn(Fighter *fighter, MATRIX *matrix);
void Fighter_requestEvolution(Fighter *fighter);
Vec3 *Fighter_getTopPosition(Fighter *fighter, Vec3 *out);

/* Entity classes that keep the Fighter they were created for, named
 * after their constructors (the ones with the same layout share a struct). */
typedef struct SeraphimonSpecial3Bolt {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Fight *unk1C;
    /* 0x20 */ s32 unk20[4];
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 ticks; /* counts to 24 (SeraphimonSpecial3Bolt_tick), then the effect deletes itself */
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s16 strips[8]; /* each quad's texture strip, 0 to 2 at random every tick (SeraphimonSpecial3Bolt_tick) */
    /* 0x4C */ s16 bends[9];  /* x offsets of the column's 9 edges, random every tick, wider up the column */
    /* 0x5E */ s16 vramY; /* Fighter_getVramY of the character */
} SeraphimonSpecial3Bolt;

/* The entity func_800B01AC constructs (virtual table D_8006B624); SeraphimonSpecial3Flash_init
 * constructs another class (SERAPHIMON_SPECIAL3_FLASH_VTABLE) with the same fields. Their ticks move
 * 0x24 down by 0x120 for 24 (16) calls, then delete them. */
typedef struct Unk800B01AC {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Fight *unk1C;
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 ticks; /* ticks so far */
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s16 vramY; /* Fighter_getVramY of the character */
} Unk800B01AC;
typedef Unk800B01AC SeraphimonSpecial3Flash;

/* Terriermon's special move 1 effect; Seraphimon's special move 2 effect has the same layout. */
typedef struct TerriermonSpecial1Effect {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Fighter *fighter;
    /* 0x1C */ Vec3 position; /* the character's (Fighter_getPosition), followed every tick */
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 ticks; /* ticks so far */
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s16 vramY; /* Fighter_getVramY of the character */
} TerriermonSpecial1Effect;
typedef TerriermonSpecial1Effect SeraphimonSpecial2Effect;

/* A flare (Flare_init, virtual table FLARE_VTABLE, 0x54 bytes): two shaded quads turned about a random axis, their
 * length size times the sine of half a turn over its life, its color whitened in the middle (Flare_draw).
 * TransformFlash_spawnFlare spawns it; ItemEffectFlare_init's class derives from it with no fields of its own, and so
 * do st06's and Unk8008E9B4 (ImperialdramonSpecial3Spark_init, ImperialdramonSpecial3OpponentSpark_init,
 * StingmonSpecial3Spark_init), which keeps the Fighter it follows. */
typedef struct Flare {
    /* 0x00 */ Entity entity;
    /* 0x18 */ VECTOR axis; /* a random direction, normalized: the axis it turns about */
    /* 0x28 */ VECTOR position; /* the position it is constructed with */
    /* 0x38 */ s32 size;    /* the quads' length at the middle of its life */
    /* 0x3C */ s32 angle;   /* a random angle about the axis, turned by spin a frame (Flare_tick) */
    /* 0x40 */ s32 spin;    /* 0 to 47 at random */
    /* 0x44 */ s32 width;   /* size / 32 + 1 to twice that, at random: the quads' width at the middle of its life */
    /* 0x48 */ s32 color;
    /* 0x4C */ s32 age;     /* frames lived */
    /* 0x50 */ s32 life;    /* 16 to 47 frames at random */
} Flare;

Flare *Flare_init(Flare *flare, Vec3 *pos, s32 size, s32 color);
void Flare_tick(Flare *flare);
void Flare_draw(Flare *flare, Camera *camera);

typedef struct Unk8008E9B4 {
    /* 0x00 */ Flare base;
    /* 0x54 */ Fighter *unk54;
} Unk8008E9B4;

/* A text drawn glyph by glyph (the battle's messages): hudTextSetText copies the text (at most 0x40 characters,
 * with strlen and strncpy) and keeps its length; every character has an entry of its own, whose size it sets to
 * 0x20, its color to 0x80808080 and the rest to 0; the hudTextSet functions set one field of every character (or
 * of a range), and hudTextDraw draws them. */
typedef struct HudTextChar {
    /* 0x00 */ s16 dx; /* added to the character's place, scaled by the text's scale */
    /* 0x02 */ s16 dy;
    /* 0x04 */ s16 w; /* the glyph's size, 0x20 at first, scaled */
    /* 0x06 */ s16 h;
    /* 0x08 */ CVECTOR color; /* 0x80808080 at first; a cd of 0 draws nothing */
    /* 0x0C */ s32 palette;   /* clut row 0x1E9 + palette */
    /* 0x10 */ s32 unk10;     /* only func_800CD534 sets it */
} HudTextChar;

#define HUD_TEXT_MAX 0x40

typedef struct HudText {
    /* 0x000 */ HudTextChar chars[HUD_TEXT_MAX];
    /* 0x500 */ char text[HUD_TEXT_MAX];
    /* 0x540 */ s32 length;
    /* 0x544 */ s32 step;  /* between two characters (BattleMessage_drawCentered centres the text by it) */
    /* 0x548 */ s32 scale; /* 4.12 fixed point (0x1000 is 1): the offsets, sizes and step are multiplied by it */
} HudText;

/* A bonus board (BonusScoreBoard, RaceCountBoard): a figure a side printed over copies of two 16-color palettes of
 * VRAM, whose entries 7 and 8 pulse with frame. */
typedef struct BonusBoard {
    /* 0x00 */ Entity entity;
    /* 0x18 */ RECT clutRects[2];
    /* 0x28 */ u16 cluts[2][16];
    /* 0x68 */ s16 frame; /* counted by the draw: the pulse's phase */
    /* 0x6A */ s16 unk6A;
    /* 0x6C */ Fight *owner;
} BonusBoard; /* size 0x70 */

/* A particle emitter (ParticleCloud_init, ParticleBurst_init, ParticleImplosion_init): spawns count particles of
 * createParticle's kind around position, up to spread away (count > 0: one a frame; < 0: all at once). */
typedef struct ParticleEmitter {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 kind;   /* createParticle's */
    /* 0x1C */ VECTOR position;
    /* 0x2C */ s32 spread; /* the random speed (burst) or shell radius (implosion) */
    /* 0x30 */ s32 size;
    /* 0x34 */ s32 count;
    /* 0x38 */ s32 color;
} ParticleEmitter; /* size 0x3C */

/* the constructors of the emitters: count particles of kind around pos, up to spread away, with size and color */
ParticleEmitter *ParticleCloud_init(ParticleEmitter *emitter, s32 kind, Vec3 *pos, s32 spread, s32 size, s32 count,
                                    s32 color);
ParticleEmitter *ParticleBurst_init(ParticleEmitter *emitter, s32 kind, Vec3 *pos, s32 spread, s32 size, s32 count,
                                    s32 color);

/* A row of a sprite animation table (PARTICLE_ANIMS, ITEM_PROJECTILE_PIECE_ANIMS): a strip of cells in VRAM. */
typedef struct SpriteAnimRow {
    /* 0x00 */ u16 x, y;                  /* the first cell */
    /* 0x04 */ u16 cellWidth, cellHeight;
    /* 0x08 */ u16 stripWidth;            /* past x + stripWidth the next cell is one row lower */
    /* 0x0A */ s16 cellCount;             /* Particle_tick deletes the particle after this many cells */
    /* 0x0C */ u32 stepMask;              /* Particle_tick steps a cell on the frames where age & stepMask is 0 */
    /* 0x10 */ u16 clut, tpage;
} SpriteAnimRow; /* size 0x14 */

/* A particle's sprite animation (Particle 0x18): spriteAnimInit keeps its row of PARTICLE_ANIMS and the 0x100 bit
 * of the flags, spriteAnimRewind sets the first cell, spriteAnimStep the next one along the strip, and
 * spriteAnimFillShape makes a PolyFT4Shape of it. */
typedef struct SpriteAnim {
    /* 0x00 */ const SpriteAnimRow *anim;
    /* 0x04 */ s16 flags;
    /* 0x06 */ s16 angle;
    /* 0x08 */ s32 size;   /* half the side of the square OmegamonSpecial1TrailParticle_draw draws */
    /* 0x0C */ u32 color;
    /* 0x10 */ VECTOR position;
    /* 0x20 */ s16 left, top, right, bottom;
} SpriteAnim; /* size 0x28 */

/* The shape buildPolyFT4 projects (engine/gfx/prim/build_line_g2.h takes it as void *): four corners, a color
 * and the uv, clut and tpage words of the POLY_FT4; spriteAnimFillShape fills it from a SpriteAnim */
typedef struct PolyFT4Shape {
    /* 0x00 */ u32 flags;
    /* 0x04 */ const SVECTOR *corners[4];
    /* 0x14 */ u32 color;
    /* 0x18 */ u16 uv0, clut;
    /* 0x1C */ u16 uv1, tpage;
    /* 0x20 */ u16 uv2, pad22;
    /* 0x24 */ u16 uv3, pad26;
} PolyFT4Shape; /* size 0x28 */

/* PolyFT4Shape's uv words as their u and v bytes: the type has them u16, and the game stores the bytes. */
#define UV_BYTES(uv) ((u8 *)&(uv))

/* A sprite particle (Particle_init, virtual table PARTICLE_VTABLE): steps its animation, drifts by its velocity
 * with 1/16 drag, and deletes itself after the animation's cells. */
typedef struct Particle {
    /* 0x00 */ Entity entity;
    /* 0x18 */ SpriteAnim sprite;
    /* 0x40 */ s16 cell; /* the cells stepped (Particle_stepAnim) */
    /* 0x42 */ s16 unk42;
    /* 0x44 */ Vec3 velocity;
    /* 0x50 */ s32 velocityPad;
    /* 0x54 */ s32 age;
} Particle; /* size 0x58 */

/* Omegamon's special move 1 flashes: a Particle that keeps its owner (the growing flash shares it) */
typedef struct OmegamonSpecial1Flash {
    /* 0x00 */ Particle base;
    /* 0x58 */ Fighter *owner;
} OmegamonSpecial1Flash; /* size 0x5C */

/* the fighters with fields of their own past Fighter's (src/battle/fighters/) */
typedef struct Gabumon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 special2Damage; /* the special move 2's next hit (Gabumon_special2) */
} Gabumon;

/* Patamon's class (CHARACTER_PATAMON). */
typedef struct Patamon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 special1Active; /* set while the special move 1's hitbox lives (its constructor, destructor) */
    /* 0x4A8 */ u8 unk4A8[4];
    /* 0x4AC */ s32 special2Active; /* the special move 2 has caught the opponent */
    /* 0x4B0 */ s32 special2Timer;  /* frames to its next hit */
    /* 0x4B4 */ s32 unk4B4;
    /* 0x4B8 */ s32 unk4B8; /* 0 to 0x1000: how far base.unk3C8 is from unk4CC to unk4DC */
    /* 0x4BC */ VECTOR unk4BC;
    /* 0x4CC */ VECTOR unk4CC;
    /* 0x4DC */ VECTOR unk4DC;
} Patamon;

/* Tailmon's class (CHARACTER_TAILMON). */
typedef struct Tailmon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s16 unk4A4;
} Tailmon;

/* Terriermon's class (CHARACTER_TERRIERMON). */
typedef struct Terriermon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 hitCooldown; /* frames before the special 2's next hitbox, 6 after a hit */
    /* 0x4A8 */ s32 hitCount;    /* the special 2's hits; its damage grows from the second */
} Terriermon;

/* Wormmon's class (CHARACTER_WORMMON). */
typedef struct Wormmon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s16 guardEffectActive; /* set by guard and crouchGuard with the effect, cleared by its destructor */
} Wormmon;

/* The parts that many entity classes share: a base class or member that
 * Hit starts, and a member CollisionSphere. */

/* The hit an attack part carries (virtual table HIT_VTABLE, Hit_init): its owner, its damage, the reaction it causes
 * and a knockback; when its part touches a target, Hit_apply (slot 0x08) adds it into the target's collider. It derives
 * from the class of COLLISION_OWNER_VTABLE (CollisionOwner, CollisionOwner_init), which has nothing but the virtual
 * table. Entities that derive from it keep it at 0x18: the virtual tables of that base move `this` back by 0x18 to
 * reach them. */
typedef struct Hit {
    /* 0x00 */ const VtableEntry *vtable;
    /* 0x04 */ struct Fighter *owner; /* the spawners pass the Fighter that owns them */
    /* 0x08 */ s32 damage;            /* HIT_DAMAGE_MASK, with flags above it */
    /* 0x0C */ s32 kind;              /* the reaction (0-7) */
    /* 0x10 */ Vec3 knockback;
} Hit;

/* the virtual table of Hit */
extern const VtableEntry HIT_VTABLE[];

/* A Hit that records what it struck (virtual table TRACKED_HIT_VTABLE, TrackedHit_init clears the flags):
 * flags bit 0 a fighter (ENTITY_KIND_FIGHTER), bit 1 a fighter's object (ENTITY_KIND_FIGHTER_OBJECT). */
typedef struct TrackedHit {
    /* 0x00 */ Hit base;
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ u32 flags;
} TrackedHit;

/* A shape of the fight's collision lists (virtual table COLLISION_SHAPE_VTABLE at 0x30, CollisionShape_init):
 * collideShapes calls slot 0x08 (overlaps) of each pair, shapeListDraw slot 0x18 (draw). Its one subclass,
 * CollisionSphere, spells the same fields out. */
typedef struct CollisionShape {
    /* 0x00 */ ListNode link;
    /* 0x08 */ void *owner;    /* its CollisionOwner: collideShapes calls its slot 0x08 with the other shape */
    /* 0x0C */ CollisionShapeFlags flags;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ void *entity;   /* the entity it belongs to (CollisionShape_setEntity) */
    /* 0x18 */ u8 unk18[0x30 - 0x18]; /* CollisionSphere's hit fields */
    /* 0x30 */ const VtableEntry *vtable;
} CollisionShape;

/* the virtual table of CollisionShape, which the destructors that inline its
 * destructor install last; the one of Hit's base is COLLISION_OWNER_VTABLE
 * (battle/game.h) */
extern const VtableEntry COLLISION_SHAPE_VTABLE[];
/* the virtual table of CollisionSphere (CollisionSphere_init, and Fighter_init's inlined constructor) */
extern const VtableEntry COLLISION_SPHERE_VTABLE[];

/* Constructs a sphere of owner (a CollisionOwner) at position with radius. */
CollisionSphere *CollisionSphere_init(CollisionSphere *sphere, Vec3 *position, s32 radius, void *owner);

/* An entity that derives from Hit too and holds a CollisionSphere. */
typedef struct UnkPartsEntity38 {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Hit base;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ CollisionSphere part;
} UnkPartsEntity38;

/* A projectile (Projectile_init, virtual tables PROJECTILE_VTABLE and PROJECTILE_HIT_VTABLE): an entity of kind
 * 0x30000 with an attack and a hit part (UnkPartsEntity38) that flies by its velocity until it has gone its range.
 * Nine fighter classes and the item projectile derive from it (AgumonSpecial1Projectile_init's adds 0xC0). */
typedef struct Projectile {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Vec3 position;      /* copied to the hit part every frame */
    /* 0x8C */ s32 positionPad;
    /* 0x90 */ Vec3 velocity;
    /* 0x9C */ s32 velocityPad;
    /* 0xA0 */ s32 hitLevel;  /* bits 24-25 of the attack word: the burst it spawns (Projectile_getBurstKind) */
    /* 0xA4 */ s32 radius;    /* copied to the hit part */
    /* 0xA8 */ s32 maxRadius;
    /* 0xAC */ s32 speed;     /* the velocity's length */
    /* 0xB0 */ s32 distance;  /* gone so far (+= speed) */
    /* 0xB4 */ s32 range;
    /* 0xB8 */ s32 age;
    /* 0xBC */ s32 vramY;     /* Fighter_getVramY of the owner */
} Projectile; /* size 0xC0 */

/* MetalGarurumon's special move 2 projectile (a Projectile); its special move 3's projectile derives from it. */
typedef struct MetalGarurumonSpecial2Projectile {
    /* 0x00 */ Projectile base;
    /* 0xC0 */ s32 unkC0;
    /* 0xC4 */ s32 unkC4;
} MetalGarurumonSpecial2Projectile;

/* An entity that holds a TrackedHit and a CollisionSphere. */
typedef struct UnkPartsEntity3C {
    /* 0x00 */ Entity entity;
    /* 0x18 */ TrackedHit unk18;
    /* 0x3C */ CollisionSphere part;
} UnkPartsEntity3C;

/* Beelzebumon's special move 3's hitbox (BEELZEBUMON_SPECIAL3_HITBOX_VTABLE, 0xB4 bytes): an UnkPartsEntity3C with a
 * Fighter and a position it hands to what it creates. */
typedef struct BeelzebumonSpecial3Hitbox {
    /* 0x00 */ UnkPartsEntity3C parts;
    /* 0x84 */ Fighter *fighter;
    /* 0x88 */ struct Fight *fight; /* the fighter's Fighter_getScene: its part goes into the side's list */
    /* 0x8C */ Vec3 position;       /* 0x200 in front of the fighter and 0x140 up */
    /* 0x98 */ s32 positionPad;
    /* 0x9C */ s32 unk9C;           /* 0x133 at first */
    /* 0xA0 */ s32 unkA0;
    /* 0xA4 */ s32 unkA4;
    /* 0xA8 */ s32 unkA8;           /* 1 at first */
    /* 0xAC */ s32 unkAC;
    /* 0xB0 */ s16 vramY;           /* Fighter_getVramY of the fighter */
} BeelzebumonSpecial3Hitbox;

/* SaintGargomon's special move 3 missile and barrage hitboxes (0xB0 bytes): parts that move from position by velocity
 * every frame and, after 12 frames, detonate into an explosion and a burst and delete themselves. */
typedef struct SaintGargomonSpecial3MissileHitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Fighter *owner;
    /* 0x84 */ Fight *unk84;
    /* 0x88 */ Vec3 position;
    /* 0x94 */ s32 unk94;
    /* 0x98 */ Vec3 velocity;
    /* 0xA4 */ s32 unkA4;
    /* 0xA8 */ s32 frames;
    /* 0xAC */ s16 vramY; /* Fighter_getVramY of the owner */
    /* 0xAE */ s16 unkAE;
} SaintGargomonSpecial3MissileHitbox;
typedef SaintGargomonSpecial3MissileHitbox SaintGargomonSpecial3BarrageHitbox;

/* SaintGargomon's special move 3 bomb hitbox (the _HIT_VTABLE for its base at 0x18), like the missile with more: the
 * owner's position when made and some counters. */
typedef struct SaintGargomonSpecial3BombHitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Fighter *owner;
    /* 0x84 */ Fight *list; /* the part goes into one of its two lists (Fighter_getSide picks which) */
    /* 0x88 */ Vec3 position;
    /* 0x94 */ s32 unk94;
    /* 0x98 */ Vec3 fighterPosition; /* the owner's when made (Fighter_getPosition) */
    /* 0xA4 */ s32 unkA4;
    /* 0xA8 */ Vec3 velocity;
    /* 0xB4 */ s32 unkB4;
    /* 0xB8 */ Vec3 acceleration; /* (0, 10, 0): it falls */
    /* 0xC4 */ s32 unkC4;
    /* 0xC8 */ s32 frames;
    /* 0xCC */ s16 vramY; /* Fighter_getVramY of the owner */
} SaintGargomonSpecial3BombHitbox;

/* Gokumon's special move 1 hitbox (0xB0 bytes): it plays sound 0x111 and keeps the handle. */
typedef struct GokumonSpecial1Hitbox {
    /* 0x00 */ UnkPartsEntity38 parts;
    /* 0x80 */ Fighter *owner;
    /* 0x84 */ VECTOR position; /* Fighter_getNodePosition of the owner's point 5 */
    /* 0x94 */ s32 facing;      /* Fighter_getFacing of the owner */
    /* 0x98 */ s32 size;        /* 0x40, eases toward 0x400 after 8 frames; half of it is the sphere's radius */
    /* 0x9C */ s32 animFrame;   /* frames & 3 */
    /* 0xA0 */ s32 brightness;  /* 0xFF, 12 less a frame from frame 31; the hitbox is deleted at 0 */
    /* 0xA4 */ s32 frames;
    /* 0xA8 */ s32 vramY;       /* Fighter_getVramY of the owner */
    /* 0xAC */ u32 soundHandle;
} GokumonSpecial1Hitbox;

/* Gokumon's special move 3 hitbox (0x2AC bytes): it plays a sound and keeps the handle last. */
typedef struct GokumonSpecial3Hitbox {
    /* 0x000 */ UnkPartsEntity38 parts;
    /* 0x080 */ SVECTOR rings[8][8];
    /* 0x280 */ Fighter *owner;
    /* 0x284 */ Vec3 position; /* the owner's, while state is below 2 */
    /* 0x290 */ u8 unk290[0x294 - 0x290];
    /* 0x294 */ s32 unk294;
    /* 0x298 */ s32 unk298;
    /* 0x29C */ s32 state;
    /* 0x2A0 */ s32 pulses;    /* setPulse's so far: they cycle through GOKUMON_SPECIAL3_PULSES's three sizes */
    /* 0x2A4 */ s32 vramY;
    /* 0x2A8 */ u32 soundHandle;
} GokumonSpecial3Hitbox;

/* the destructor of an entity class that others derive from */
void Fighter_destroy(Entity *entity, s32 flags);

/* ends the item's effect */
void Fighter_clearItemEffect(Fighter *fighter);

/* the fight the fighter is in: the one whose entities Fighter_addEntity adds to */
Fight *Fighter_getScene(Fighter *fighter);

/* the VRAM row of the fighter's textures */
s32 Fighter_getVramY(Fighter *fighter);

/* gives a fighter its faces */
void Fighter_setFaceTable(Fighter *fighter, const FaceEntry *table);

/* virtual functions of Fighter, and functions of its that they call */
s32 Fighter_canEvolve(Fighter *fighter);
void Fighter_accelerateTo(Fighter *fighter, s32 speed);
void Fighter_faceLeft(Fighter *fighter, s32 now);
void Fighter_faceRight(Fighter *fighter, s32 now);
/* Plays a clip of the fighter's model over the movement clip (a negative clip stops the model):
 * plays < 0 takes the count from the character's .loop file (charaGetClipPlays). */
void Fighter_playActionClip(Fighter *fighter, s32 clip, s32 blendFrames, s32 frame, s32 plays);
/* Sets the movement clip (FIGHTER_CLIP_*), with the play count of the .loop file; it keeps clip and
 * blendFrames, and starts the clip only when Fighter_isActionClipDone allows it. */
void Fighter_setClip(Fighter *fighter, s32 clip, s32 blendFrames, s32 frame);
void Fighter_lockSteering(Fighter *fighter);
void Fighter_setCancelable(Fighter *fighter);
void Fighter_spawnDust(Fighter *fighter, s32 dir, s32 arg2, s32 count);
/* the base class's own slots that the fighters' virtual tables keep (FighterVtable) */
void Fighter_tick(Fighter *fighter, s32 arg);
void Fighter_draw(Fighter *fighter, Camera *camera);
void Fighter_endMove(void);
void Fighter_hitOpponent(Fighter *fighter, Fighter *other, MATRIX *contact);
void Fighter_intro(void);
void Fighter_getUp(Fighter *fighter, s32 frame);
void Fighter_walkLeft(Fighter *fighter, s32 frame);
void Fighter_walkRight(Fighter *fighter, s32 frame);
void Fighter_jump(Fighter *fighter);
void Fighter_crouch(Fighter *fighter);
void Fighter_dizzy(Fighter *fighter, s32 frame);
void Fighter_flinch(Fighter *fighter, s32 frame);
void Fighter_airFlinch(Fighter *fighter);
void Fighter_crouchAttack(Fighter *fighter, s32 frame);
void Fighter_dashLeft(Fighter *fighter, s32 frame);
void Fighter_dashRight(Fighter *fighter, s32 frame);
void Fighter_runAttack(Fighter *fighter, s32 frame, const Attack *attack, s32 kind);
void Fighter_attack1(Fighter *fighter, s32 frame);
void Fighter_attack2(Fighter *fighter, s32 frame);
void Fighter_attack3(Fighter *fighter, s32 frame);
void Fighter_upAttack(Fighter *fighter, s32 frame);
void Fighter_dashAttack(Fighter *fighter, s32 frame);
void Fighter_airUpAttack(Fighter *fighter, s32 frame);
void Fighter_airSideAttack(Fighter *fighter, s32 frame);
void Fighter_airAttack(Fighter *fighter, s32 frame);
s32 Fighter_getFacing(Fighter *fighter); /* the way the character faces: 1 or -1 */
void Fighter_throw(Fighter *fighter, s32 frame);
void Fighter_special2(Fighter *fighter, s32 frame);

/* the fighter's opponent (Fight_getOpponent) */
Fighter *Fighter_getOpponent(Fighter *fighter);

/* gives the world position (in out) of node `node` of the character's model, moved by offset: it hands
 * both to matrixTransformVec */
VECTOR *Fighter_getNodePosition(Fighter *fighter, VECTOR *out, s32 node, const VECTOR *offset);

/* play a sound of a fighter and return its handle (the first also keeps it as voiceHandle): they call
 * soundControlPlaySound and leave $v0 alone after the call, and Gokumon_special3 keeps its next constant out
 * of $v0 (a call_value) */
s32 Fighter_playVoice(Fighter *fighter, s32 sound);
s32 Fighter_playSound(Fighter *fighter, s32 sound);

/* the constructor of a particle's sprite animation, and the setup of its motion */
SpriteAnim *spriteAnimInit(SpriteAnim *spriteAnim, const SpriteAnimRow *anim, s32 flags);
void Particle_setMotion(Particle *particle, VECTOR *pos, const VECTOR *vel, s32 size, u32 color);
void Particle_buildShape(Particle *particle, PolyFT4Shape *shape, SVECTOR *corners);

/* the parts classes: their constructors, and the vector setter of Hit */
Hit *Hit_init(Hit *hit, Fighter *owner, s32 damage, Vec3 *knockback, s32 kind);
void Hit_setKnockback(Hit *hit, VECTOR *vec);

/* the fighter's side: Gokumon_hasAltColor picks GAME_STATE's side setup with it */
s32 Fighter_getSide(Fighter *fighter);
void SakuyamonSpecial3Hitbox_draw(Entity *entity, s32 arg);

/* the constructors the functions below call */
Fighter *Fighter_init(Fighter *fighter);
void Fighter_setUp(Fighter *fighter, s32 character, s32 side, Chara *chara, s32 computer, s32 singleForm);
FighterState *FighterStateGround_init(FighterState *state, s32 arg);
/* The entity class of ThrowLaunch_init (0x34 bytes, virtual table THROW_LAUNCH_VTABLE): it launches the thrower's
 * opponent, and ThrowLaunch_tick hits it again with hit when it lands. */
typedef struct ThrowLaunch {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 targetHandle; /* entityGetHandle of the target */
    /* 0x1C */ Fighter *target;  /* the thrower's opponent (Fighter_getOpponent) */
    /* 0x20 */ Fighter *fighter; /* the thrower */
    /* 0x24 */ s32 side;         /* over 0 the target faces left, else right */
    /* 0x28 */ u32 hit;          /* the hit (Fighter_takeHit) when the target lands */
    /* 0x2C */ s32 lastY;        /* the target's height */
    /* 0x30 */ s32 delay;        /* ticks before ThrowLaunch_tick starts: 1 */
} ThrowLaunch;
ThrowLaunch *ThrowLaunch_init(ThrowLaunch *launch, Fighter *fighter, Vec3 *vel, u32 hit, s32 side);
void Projectile_hit(Projectile *projectile, CollisionSphere *sum);
struct Imperialdramon *Imperialdramon_init(struct Imperialdramon *imperialdramon);
Entity *WarGreymonSpecial2Effect_init(Entity *entity, Fighter *arg);
struct WarGreymonSpecial3Hitbox *WarGreymonSpecial3Hitbox_init(struct WarGreymonSpecial3Hitbox *object, Fighter *owner,
                                                                Vec3 *pos, s32 arg3, s32 arg4);
Particle *Particle_initById(Particle *particle, s32 anim, VECTOR *pos, const VECTOR *vel, s32 size, u32 color,
                            s32 flags);
Entity *Sparkle_init(Entity *entity, Vec3 *position, Vec3 *velocity, s32 size, u32 color, s32 anim);
/* A point of the model a trail follows (Trail_init's table; Trail_setPoints copies up to 4, all but the pad): a
 * model node and an offset from it (Fighter_getNodePosition), and its color. */
typedef struct TrailPoint {
    /* 0x00 */ s32 node;
    /* 0x04 */ VECTOR offset; /* copied whole by Trail_record; Trail_setPoints leaves its pad */
    /* 0x14 */ CVECTOR color;
} TrailPoint;

Entity *Trail_init(Entity *entity, Fighter *fighter, const TrailPoint *entries, s32 count, s32 length,
                   s32 recordFrames);
extern const VtableEntry WARGREYMON_SPECIAL3_HITBOX_HIT_VTABLE[];
extern const struct WarGreymonSpecial3HitboxVtableData WARGREYMON_SPECIAL3_HITBOX_VTABLE;
extern const EntityVtableData HIT_SPARK_VTABLE;
extern const EntityVtableData PARTICLE_VTABLE;
extern const VtableEntry PROJECTILE_HIT_VTABLE[];
extern const EntityVtableData PROJECTILE_VTABLE;
extern LoadingScreenVtable FIGHT_LOADING_SCREEN_VTABLE;


void BattleSide_requestEvolution(BattleSide *side);

/* The virtual table of Fighter (FIGHTER_VTABLE): Entity's four entries, then the class's own methods, which the
 * fighters override. From handleInput on, each slot is what its FIGHTER_STATE_* runs (and the clip it plays).
 * The table ends with a zero entry at 0x120; only the classes of fighters 21 and 23 put methods of their own
 * there (0x120 and 0x128), so their vtable types declare them. */
typedef struct FighterVtable {
    /* 0x000 */ EntityVtable entity; /* tick, draw, destroy */
    /* 0x020 */ VtableEntry endMove;
    /* 0x028 */ VtableEntry hitOpponent;
    /* 0x030 */ VtableEntry handleInput;
    /* 0x038 */ VtableEntry intro;
    /* 0x040 */ VtableEntry getUp;
    /* 0x048 */ VtableEntry walkLeft;
    /* 0x050 */ VtableEntry walkRight;
    /* 0x058 */ VtableEntry dashLeft;
    /* 0x060 */ VtableEntry dashRight;
    /* 0x068 */ VtableEntry jump;
    /* 0x070 */ VtableEntry crouch;
    /* 0x078 */ VtableEntry guard;
    /* 0x080 */ VtableEntry crouchGuard;
    /* 0x088 */ VtableEntry dizzy;
    /* 0x090 */ VtableEntry flinch;
    /* 0x098 */ VtableEntry airFlinch;
    /* 0x0A0 */ VtableEntry attack1;
    /* 0x0A8 */ VtableEntry attack2;
    /* 0x0B0 */ VtableEntry attack3;
    /* 0x0B8 */ VtableEntry upAttack;
    /* 0x0C0 */ VtableEntry dashAttack;
    /* 0x0C8 */ VtableEntry crouchAttack;
    /* 0x0D0 */ VtableEntry throwAttack; /* "throw" is a C++ keyword */
    /* 0x0D8 */ VtableEntry special1;
    /* 0x0E0 */ VtableEntry special2;
    /* 0x0E8 */ VtableEntry special3;
    /* 0x0F0 */ VtableEntry airSpecial3;
    /* 0x0F8 */ VtableEntry airAttack;
    /* 0x100 */ VtableEntry airUpAttack;
    /* 0x108 */ VtableEntry airSideAttack;
    /* 0x110 */ VtableEntry airSpecial1;
    /* 0x118 */ VtableEntry airSpecial2;
} FighterVtable;

/* a Fighter virtual table as defined in C: the entries its objects point at, then the zero entry g++ ends a
 * virtual table with */
typedef struct FighterVtableData {
    /* 0x000 */ FighterVtable entries;
    /* 0x120 */ VtableEntry end;
} FighterVtableData;

/* A fighter's virtual table as the base class sees it. */
extern const FighterVtableData FIGHTER_VTABLE;

#define GET_FIGHTER_VTABLE(object) ((FighterVtable *)(object)->entity.vtable)

/* WarGreymon's class (CHARACTER_WARGREYMON), also the base of BlackWarGreymon's. */
typedef struct WarGreymon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ s32 unk4A4;
    /* 0x4A8 */ s32 unk4A8;
    /* 0x4AC */ s32 unk4AC;
    /* 0x4B0 */ s32 unk4B0;
    /* 0x4B4 */ s32 unk4B4;
    /* 0x4B8 */ s32 unk4B8;
    /* 0x4BC */ s32 unk4BC;
    /* 0x4C0 */ s32 unk4C0;
} WarGreymon;

WarGreymon *WarGreymon_init(WarGreymon *warGreymon);

/* WarGreymon's virtual table: the fighter's and two slots of its own, which BlackWarGreymon's overrides. */
typedef struct WarGreymonVtable {
    /* 0x000 */ FighterVtable base;
    /* 0x120 */ VtableEntry unk120; /* spawns an effect (WarGreymon_spawnSpecial2Effect) */
    /* 0x128 */ VtableEntry unk128; /* (Vec3 *offset, s32 arg): spawns a hitbox (WarGreymon_spawnSpecial3Hitbox) */
} WarGreymonVtable;

/* a WarGreymon virtual table as defined in C, as FighterVtableData */
typedef struct WarGreymonVtableData {
    /* 0x000 */ WarGreymonVtable entries;
    /* 0x130 */ VtableEntry end;
} WarGreymonVtableData;

#define GET_WARGREYMON_VTABLE(object) ((WarGreymonVtable *)(object)->base.entity.vtable)

/* The flash of an evolution (TransformFlash_init, virtual table TRANSFORM_FLASH_VTABLE), for a side
 * (BattleSide_spawnTransformFlash) at its fighter's position: in three phases its height eases from the fighter's to
 * its other form's (CHARA_OTHER_FORM), a burst follows, then it widens and fades. */
typedef struct TransformFlash {
    /* 0x00 */ Entity entity;
    /* 0x18 */ BattleSide *side;
    /* 0x1C */ Vec3 position; /* the fighter's (Fighter_getPosition) */
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 height;       /* eases to targetHeight */
    /* 0x30 */ s32 targetHeight; /* the other form's */
    /* 0x34 */ s32 radius;
    /* 0x38 */ s32 maxRadius;
    /* 0x3C */ s32 alpha;
    /* 0x40 */ s32 phase;        /* 0 to 2 */
    /* 0x44 */ s32 frame;
} TransformFlash; /* size 0x48 */

/* The view SaintGargomon's explosion and GuilmonSpecial2Hitbox_init's class share (the _HIT_VTABLEs for their base at
 * 0x18); StingmonSpecial2Hitbox_hit and StingmonAttack3Hitbox_hit see the same part. */
typedef struct Unk800AD5BC {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Hit unk18;
    /* 0x34 */ u8 unk34[0x44 - 0x34];
    /* 0x44 */ u32 unk44;
} Unk800AD5BC;

/* Sakuyamon's special move 3's hitbox (SAKUYAMON_SPECIAL3_HITBOX_VTABLE, and the _HIT_VTABLE for its Hit at 0x18) for
 * a fighter at a position; WarGreymon's special move 3's explosion derives from it. */
typedef struct SakuyamonSpecial3Hitbox {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Hit unk18;
    /* 0x34 */ u8 unk34[0x38 - 0x34];
    /* 0x38 */ CollisionSphere unk38;
    /* 0x80 */ struct Fighter *fighter;
    /* 0x84 */ Vec3 position;
    /* 0x90 */ u8 unk90[0x94 - 0x90];
    /* 0x94 */ CVECTOR color;
    /* 0x98 */ RECT window;   /* the texture window of its quads (buildPolyFT4Windowed) */
    /* 0xA0 */ u16 clut;   /* in VRAM row vramY + 0xFD (0xFE in the special move 3's explosion), x 0x1C0 */
    /* 0xA2 */ s16 facing; /* Fighter_getFacing of the fighter */
    /* 0xA4 */ u8 columnU[5]; /* the u of each column of the drawn grid, scrolled by the tick */
    /* 0xA9 */ u8 rowV[9];    /* the v of each row of the drawn grid */
    /* 0xB2 */ s16 unkB2;
    /* 0xB4 */ s32 damage;       /* Hit_set's damage: each hit on a fighter halves it */
    /* 0xB8 */ s32 radius;       /* the sphere's radius and the draw's scale */
    /* 0xBC */ s32 shade;        /* the draw's brightness (0x80 full) */
    /* 0xC0 */ s32 radiusWobble; /* added to radius by the draw: a sine of the frame */
    /* 0xC4 */ s32 shadeWobble;  /* added to shade by the draw: a sine of the frame */
    /* 0xC8 */ s32 state;        /* 0 grows, 1 sparks, 2 fades out (the tick) */
    /* 0xCC */ s32 frame;
    /* 0xD0 */ s32 vramY;  /* Fighter_getVramY of the fighter */
    /* 0xD4 */ u32 unkD4;  /* a sound's handle (stopSound) */
} SakuyamonSpecial3Hitbox;

/* Projectile_init constructs an entity for fighter at position, moving by
 * velocity: its hit deals damage of kind, its radius grows to maxRadius and it
 * dies after travelling range. */
Projectile *Projectile_init(Projectile *projectile, Fighter *fighter, Vec3 *position, Vec3 *velocity, s32 maxRadius,
                            u32 damage, s32 range, s32 kind);

/* Returns the entity at 0x14 of arg when entityGetKind gives 0x10000 for it, else NULL. */
Entity *getHitFighter(CollisionSphere *sum);

/* WarGreymon's special move 3's hitbox (WARGREYMON_SPECIAL3_HITBOX_VTABLE; BlackWarGreymon's derives from it): Hit at
 * 0x18, a member of CollisionSphere_init's class at 0x38. */
typedef struct WarGreymonSpecial3Hitbox {
    /* 0x00 */ Entity entity;
    /* 0x18 */ Hit unk18;
    /* 0x34 */ u8 unk34[0x38 - 0x34];
    /* 0x38 */ CollisionSphere unk38;
    /* 0x80 */ s32 unk80; /* the character's entityGetHandle */
    /* 0x84 */ s32 unk84;
    /* 0x88 */ s32 unk88;
    /* 0x8C */ s32 unk8C;
    /* 0x90 */ s32 unk90;
    /* 0x94 */ Vec3 unk94; /* WarGreymonSpecial3Hitbox_init's third argument */
    /* 0xA0 */ u8 unkA0[0xA4 - 0xA0];
    /* 0xA4 */ Vec3 unkA4; /* 0 from WarGreymonSpecial3Hitbox_init */
    /* 0xB0 */ s32 unkB0;
    /* 0xB4 */ s32 unkB4;
    /* 0xB8 */ s32 unkB8; /* WarGreymonSpecial3Hitbox_init's fifth argument */
    /* 0xBC */ s32 unkBC;
    /* 0xC0 */ s32 unkC0;
    /* 0xC4 */ s32 unkC4;
    /* 0xC8 */ s32 unkC8; /* WarGreymonSpecial3Hitbox_init's fourth argument */
    /* 0xCC */ s32 unkCC;
    /* 0xD0 */ s32 vramY; /* Fighter_getVramY of the character */
} WarGreymonSpecial3Hitbox;

/* The special move 3's hitbox's virtual table: Entity's methods, then explode. */
typedef struct WarGreymonSpecial3HitboxVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry explode; /* (this, fighter): WarGreymonSpecial3Hitbox_explode */
} WarGreymonSpecial3HitboxVtable;

/* a WarGreymonSpecial3Hitbox virtual table as defined in C, as EntityVtableData */
typedef struct WarGreymonSpecial3HitboxVtableData {
    /* 0x00 */ WarGreymonSpecial3HitboxVtable entries;
    /* 0x28 */ VtableEntry end;
} WarGreymonSpecial3HitboxVtableData;

/* WarGreymon's special move 3's explosion (WARGREYMON_SPECIAL3_EXPLOSION_VTABLE, and the _HIT_VTABLE for its base at
 * 0x18), derived from Sakuyamon's special move 3's hitbox. */
typedef struct WarGreymonSpecial3Explosion {
    /* 0x00 */ SakuyamonSpecial3Hitbox base;
    /* 0xD8 */ s32 unkD8; /* WarGreymonSpecial3Explosion_init's fifth argument */
    /* 0xDC */ s32 unkDC;
} WarGreymonSpecial3Explosion;

WarGreymonSpecial3Explosion *WarGreymonSpecial3Explosion_init(WarGreymonSpecial3Explosion *object, s32 fighter,
                                                              Vec3 *position, u32 damage, s32 arg4,
                                                              const CVECTOR *color);

TerrainProbe *TerrainProbe_init(TerrainProbe *probe);
s32 TerrainProbe_cast(TerrainProbe *probe, Vec3 *start, Vec3 *end);

/* A side's pad input, one per side (Fight.inputs): the buttons of the last 256 frames, kept by
 * InputHistory_record every frame, and the back searches the fighter states read commands with. */
typedef struct InputHistory {
    /* 0x000 */ u16 history[256]; /* the buttons held, frame by frame */
    /* 0x200 */ u16 held;
    /* 0x202 */ u16 pressed;  /* held now and not the frame before */
    /* 0x204 */ u16 released; /* held the frame before and not now */
    /* 0x206 */ u8 unk206[2];
    /* 0x208 */ s32 count;    /* the next entry of history, 0 to 255 */
    /* 0x20C */ s32 searchIndex;  /* the entry the next search starts at (InputHistory_startSearch) */
    /* 0x210 */ s32 searchFrames; /* the frames it may still look back */
    /* 0x214 */ u32 mirrorButtons; /* PAD_LEFT | PAD_RIGHT or 0: the buttons InputHistory_mirror swaps */
} InputHistory;

void InputHistory_setMirrored(InputHistory *history, s32 swap);
/* the input history of a side */
InputHistory *Fight_getInput(Fight *fight, s32 side);
/* the last entry of history, through InputHistory_mirror */
u32 InputHistory_getHeld(InputHistory *history);
/* the buttons pressed, through InputHistory_mirror */
u32 InputHistory_getPressed(InputHistory *history);
void Hit_apply(Hit *hit, CollisionSphere *sum);
struct ComputerController *ComputerController_init(struct ComputerController *controller, struct BattleSide *side);
void Fighter_handleInput(void *object, void *input);
void Fight_addScore(Fight *object, s32 index, s32 add);
void Fighter_setFace(Fighter *fighter, s32 face);
void Fighter_setSpecial1Cooldown(Fighter *fighter, s32 frames);
void Fighter_stopActionClip(Fighter *fighter);
void Fighter_attachTo(Fighter *fighter, Fighter *holder, s32 index);
void Fighter_detach(Fighter *fighter);
void Fighter_spawnHitSpark(Fighter *fighter, s32 size);
s32 BattleSide_canEvolve(BattleSide *side);
void BattleSide_freeze(BattleSide *side);
void BattleSide_takeDamage(BattleSide *side, s32 amount);
void BattleSide_startRound(BattleSide *side);
BattleSide *Fighter_getBattleSide(Fighter *fighter);
void BattleSide_clearStun(BattleSide *side);
FighterState *FighterAttackIdle_init(FighterState *state);
void updateItemEffect(Fighter *fighter);
s32 Fighter_lacksClip(Fighter *fighter, s32 clip);
s32 Fighter_tryUseAirMove(Fighter *fighter, s32 move);
void Fighter_setMoveReward(Fighter *fighter, s32 move, s32 score);
void Fighter_mirrorInput(Fighter *fighter, void *input);
Fighter *Fighter_getOpponentInReach(Fighter *fighter, s32 index);
void updateTypeEffect(Fighter *fighter);
/* the body state (the attack state: Fighter_getAttackState, in fighter.c) */
FighterState *Fighter_getBodyState(Fighter *fighter);
FighterState *Fighter_getAttackState(Fighter *fighter);
InputHistory *Fighter_getInput(Fighter *fighter);
void Fighter_guard(Fighter *fighter, s32 frame);
void Fighter_crouchGuard(Fighter *fighter, s32 frame);
void BattleSide_addLife(BattleSide *side, s32 amount);
void BattleSide_addGauge(BattleSide *side, s32 amount);
void BattleSide_unlinkCharacters(BattleSide *side);
s32 FighterState_getClip(FighterState *state);
void *FighterStateHeld_init(FighterState *state, s32 arg);
ListNode *listAppend(ListNode *head, ListNode *node);

void *InputHistory_init(void *object);
void InputHistory_record(InputHistory *history, u32 buttons);
void BattleSide_swapCharacter(BattleSide *side);
s32 Fighter_beginEvolutionScene(Fighter *fighter);
void Fighter_endEvolutionScene(Fighter *fighter);
s32 BattleSide_tick(BattleSide *side); /* nonzero when the side takes the frame (its fighter skips it) */
void BattleSide_tickGauges(BattleSide *side);

void pushFightersApart(Fighter *fighter, Fighter *other);

void Fighter_requestEndPose(Fighter *fighter);
void Fighter_requestWinPose(Fighter *fighter);
void Fighter_addModelTo(Fighter *fighter, Group *group);
void Fighter_removeModel(Fighter *fighter);
void Fighter_freeze(Fighter *fighter);
/* The battle's messages (BattleMessage_init's kind): each indexes BATTLE_MESSAGE_LAYOUTS, _TICKS and _DRAWS. */
enum BattleMessageKind {
    BATTLE_MESSAGE_READY_FIGHT,    /* the round's call, READY? then FIGHT! */
    BATTLE_MESSAGE_NEW_CHALLENGER, /* a second player joins */
    BATTLE_MESSAGE_EVOLUTION,
    BATTLE_MESSAGE_KO,
    BATTLE_MESSAGE_YOU_WIN,
    BATTLE_MESSAGE_YOU_LOSE,
    BATTLE_MESSAGE_P1_WIN, /* P1_WIN + side: keep P2_WIN next to it */
    BATTLE_MESSAGE_P2_WIN,
    BATTLE_MESSAGE_TIME_UP,
    BATTLE_MESSAGE_DRAW_GAME,
    BATTLE_MESSAGE_DOUBLE_KO,
    BATTLE_MESSAGE_GAME_OVER,
    BATTLE_MESSAGE_DEMONSTRATION
};

/* Constructs a battle message (a 0x59C-byte BattleMessage, hud.c) of a BATTLE_MESSAGE_* kind; character picks
 * the EVOLUTION message's palette. */
struct BattleMessage;
Entity *BattleMessage_init(struct BattleMessage *message, s32 kind, s32 character);
/* The continue screen (ContinuePrompt_init, 0x2C bytes), which Fight_showContinue makes for the player's side:
 * "CONTINUE?" and a countdown; START continues, at 0 it shows GAME OVER. */
typedef struct ContinuePrompt {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 side;           /* gameStateGetPlayerSide; also the pad port */
    /* 0x1C */ s32 gameOverHandle; /* the GAME OVER message's handle, made when the countdown ends */
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 framesLeft;     /* counts down a frame at a time; drawn in seconds (/ 30) */
    /* 0x28 */ s32 unk28;
} ContinuePrompt;

/* Constructs the continue screen for side (hud.c). */
ContinuePrompt *ContinuePrompt_init(ContinuePrompt *prompt, s32 side);

/* Constructs the score tally (a 0x64-byte ScoreTally, hud.c) of side's won round. */
struct ScoreTally;
Entity *ScoreTally_init(struct ScoreTally *tally, Fight *fight, s32 side);

VECTOR *TerrainProbe_getNormal(TerrainProbe *probe);
Vec3 *TerrainProbe_getHitPoint(TerrainProbe *probe, Vec3 *out);

void Fight_freezeFighters(Fight *fight);

void Fight_unfreezeFighters(Fight *fight);

void Fight_holdClock(Fight *fight);

MATRIX *TerrainProbe_getMatrix(TerrainProbe *probe);

void Fighter_addScore(Fighter *fighter, s32 points);

void Fighter_addLife(Fighter *fighter, s32 amount);

void Fighter_evolveIfReady(Fighter *fighter);

void Fighter_startItemEffect(Fighter *fighter, s32 kind, s32 timer, s32 power);

void Fighter_clearTypeEffect(Fighter *fighter);

s32 Fighter_isComputer(Fighter *fighter);

s32 Fighter_isSingleForm(Fighter *fighter);


s32 Fighter_isOnGround(Fighter *fighter);
s32 Fighter_isModelStopped(Fighter *fighter);
/* returns the flag bit Fighter_lockSteering sets, and clears it */
s32 Fighter_takeSteeringLock(Fighter *fighter);
s32 Fighter_hasFloorAhead(Fighter *fighter, s32 distance);

s32 Fighter_isAttackIdle(Fighter *fighter);

s32 Fighter_isGuarding(Fighter *fighter);
void Fighter_spawnContactEffect(Fighter *fighter);

void Fighter_hold(Fighter *fighter, s32 arg);

s32 Fighter_getBodyStateId(Fighter *fighter);

s32 Fighter_getAttackStateId(Fighter *fighter);

s32 Fighter_isActionClipDone(Fighter *fighter);

s32 Fighter_isClipDone(Fighter *fighter);

Fighter *Fight_getOpponent(Fight *fight, Fighter *fighter);
s32 Fighter_isThrowable(Fighter *fighter);
s32 Fighter_getRadius(Fighter *fighter);
Fighter *Fighter_findOpponentInCone(Fighter *fighter, const VECTOR *arg1, s32 arg2, s32 arg3);

s32 Fighter_getClip(Fighter *fighter);

void Fighter_setAttackParts(Fighter *fighter, s32 parts);

void Fighter_startDropThrough(Fighter *fighter);

Vec3 *Fighter_getOpponentPosition(Fighter *fighter, Vec3 *out);

Vec3 *Fighter_getOpponentTopPosition(Fighter *fighter, Vec3 *out);

void Fighter_addEntity(Fighter *fighter, Entity *entity);
struct ParticleSpray;
struct ParticleSpray *ParticleSpray_init(struct ParticleSpray *spray, s32 kind, Vec3 *pos, Vec3 *vel, s32 size,
                                         s32 count, s32 color);
struct HitSpark *HitSpark_init(struct HitSpark *spark, Vec3 *position, VECTOR *dir, s32 unk3, u32 color);

extern const EntityVtableData GUARD_FLASH_VTABLE;

void Fighter_special1(Fighter *fighter, s32 arg);

void Fighter_special3(Fighter *fighter, s32 arg);

void Fighter_airSpecial3(Fighter *fighter, s32 arg);

void Fighter_airSpecial1(Fighter *fighter, s32 arg);

void Fighter_airSpecial2(Fighter *fighter, s32 arg);

void Fighter_takeHit(Fighter *fighter, u32 unk, Vec3 *velocity, s32 unk3);
s32 Fighter_countComboHit(Fighter *fighter);
void BattleSide_addStun(BattleSide *side, s32 amount);
s32 BattleSide_canUseSpecial3(BattleSide *side);
void spawnItemProjectiles(Fighter *fighter, s32 index);
MoveReward *MoveReward_scale(MoveReward *reward, s32 scale);
void MoveReward_give(MoveReward *reward, Fighter *fighter);
void MoveReward_giveGauge(MoveReward *reward, Fighter *fighter);

void Hit_set(Hit *hit, s32 damage, s32 kind);

TrackedHit *TrackedHit_init(TrackedHit *hit, Fighter *owner, s32 damage, Vec3 *knockback, s32 kind);
s32 TrackedHit_hitFighter(TrackedHit *hit);

CollisionSphere *shapeListFindNearest(ListNode *list, Vec3 *point, Vec3 *nearest);

TransformFlash *TransformFlash_init(TransformFlash *flash, BattleSide *owner);

/* The sphere of a side's evolution (TransformSphere_init, virtual table TRANSFORM_SPHERE_VTABLE, 0x4A8 bytes): 16 rings
 * of 6 vertices from pole to pole joined by 84 textured faces round its fighter, swelling from its height towards the
 * other form's. TransformFlash adds one at its frame 8, BattleSide_beginDevolution when an evolved form's gauge runs
 * out, and Wormmon's WormmonSpecial1HitEffect derives from it. */
typedef struct TransformSphere {
    /* 0x000 */ Entity entity;
    /* 0x018 */ s32 canEvolve; /* Fighter_canEvolve of the fighter it was made for */
    /* 0x01C */ BattleSide *owner;
    /* 0x020 */ Vec3 position; /* the fighter's top (Fighter_getTopPosition; WormmonSpecial1HitEffect_tick) */
    /* 0x02C */ u8 unk2C[4];
    /* 0x030 */ SVECTOR vertices[16][6]; /* 16 rings of 6, pole to pole, radius 0x1000; faces number them ring*6+n */
    /* 0x330 */ u8 faces[84][4];          /* the vertex numbers (ring * 6 + n) of each face's corners */
    /* 0x480 */ s32 height;               /* the fighter's, easing towards otherHeight */
    /* 0x484 */ s32 otherHeight;          /* the other form's height (TransformFlash_setFormHeight) */
    /* 0x488 */ s32 width;                /* 1.5 times height to start */
    /* 0x48C */ s32 targetWidth;          /* 1.5 times otherHeight to start; width eases towards it */
    /* 0x490 */ s32 cell;   /* the animation cell, 0 to 7 (TransformSphere_draw's pictures) */
    /* 0x494 */ s32 grey;   /* 0x80 to start, down by 8 a tick when fading: the grey it is drawn in */
    /* 0x498 */ s32 phase;  /* 0 to 3 (TransformSphere_tick; 0 to 2 in WormmonSpecial1HitEffect_tick) */
    /* 0x49C */ s32 age;    /* + 1 a tick; times the phases and turns the sphere */
    /* 0x4A0 */ s32 faceCount; /* the number of faces drawn, 6 more a tick */
    /* 0x4A4 */ u16 clut;   /* row 0x1F1 + TRANSFORM_SPHERE_CLUT_ROWS[character], x 0x200 */
    /* 0x4A6 */ u8 unk4A6[2];
} TransformSphere;

TransformSphere *TransformSphere_init(TransformSphere *object, BattleSide *owner);
void Fighter_setSpecial2Cooldown(Fighter *fighter, s32 frames);
void Fighter_setSpecial3Cooldown(Fighter *fighter, s32 frames);

void Fighter_takeOverFrom(Fighter *fighter, Fighter *previous);

void InputHistory_startSearch(InputHistory *history, s32 frames);
s32 InputHistory_findHeld(InputHistory *history, u32 buttons, s32 any);
s32 InputHistory_findPresses(InputHistory *history, u32 buttons, s32 count, s32 any);
void Fighter_poseAtClipStart(Fighter *fighter, s32 clip);
void BattleSide_fillStun(BattleSide *side);
s32 BattleSide_isStunFull(BattleSide *side);

s32 Fighter_probeFloorBelow(Fighter *fighter);
void Fighter_startComboReset(Fighter *fighter, s32 arg);
s32 Fighter_isFlinching(Fighter *fighter);
void Fighter_updateBoxes(Fighter *fighter);
void Fighter_updateFace(Fighter *fighter);
void Fighter_keepOutOfWalls(Fighter *fighter);
s32 Fighter_checkGround(Fighter *fighter);
s32 Fighter_landOnFloor(Fighter *fighter);
Vec3 *Fighter_getFriction(Fighter *fighter, Vec3 *out);
FighterState *FighterStatePose_initEndPose(FighterState *state);
void Fighter_faceAway(Fighter *fighter);
void Fighter_faceCamera(Fighter *fighter);
FighterState *FighterStatePose_initWinPose(FighterState *state);

/* Creates an entity of ThrowLaunch_init's class (0x34 bytes) with g++'s new, and hands it to Fighter_addEntity: it
 * launches the Fighter of Fighter_getOpponent with vel. The match depends on this helper: its vel parameter keeps
 * &vel in a saved register across allocEntityMemory. */
static inline void newLaunch(Fighter *fighter, Vec3 *vel, s32 side) {
    Entity *child = (Entity *)allocEntityMemory(0x34);

    if (child != NULL) {
        ThrowLaunch_init((ThrowLaunch *)entityOperatorNewAt(0x34, child), fighter, vel, 0x808C2000, side);
    }
    Fighter_addEntity(fighter, child);
}

void Projectile_tick(Projectile *projectile, s32 arg);

Entity *createHitSpark(Entity *target, Vec3 *direction, s32 size);

/* A spawn point of a stage's item spawner (createItemSpawner, ItemSpawner_init): the list ends at one whose flags
 * are -1; then the kind (negative for a pool of ITEM_KIND_POOLS) and the position, x, y and z. */
typedef struct ItemSpawnPoint {
    /* 0x0 */ s16 flags; /* -1 ends the list; bit 4 goes to the slot's flags (ItemSpawner_addItem) */
    /* 0x2 */ s16 kind;  /* negative: a pool of ITEM_KIND_POOLS (resolveItemKind) */
    /* 0x4 */ s16 x;
    /* 0x6 */ s16 y;
    /* 0x8 */ s16 z;
} ItemSpawnPoint;

void createItemSpawner(Fight *fight, const ItemSpawnPoint *spawnPoints, s32 maxItems);

/* ItemSlot.flags: the slot has an item; the item is hidden (HiddenItem). Bit 4 comes from the spawn point. */
#define ITEM_SLOT_USED 1
#define ITEM_SLOT_HIDDEN 2

/* A slot of ITEM_SLOTS: where an item of the spawner is. */
typedef struct ItemSlot {
    /* 0x0 */ u8 flags; /* ITEM_SLOT_*; cleared by ItemSpawner_init and ItemSpawner_removeItem */
    /* 0x1 */ u8 kind;  /* the item's (ItemSpawner_addItem) */
    /* 0x2 */ s16 x;    /* the position of the slot's object (Item_syncSlot) */
    /* 0x4 */ s16 y;
    /* 0x6 */ s16 z;
} ItemSlot;

/* ITEM_SLOTS: the items the spawner has out, and a slot for each of its spawn points. */
typedef struct ItemSlots {
    /* 0x00 */ s32 count;
    /* 0x04 */ ItemSlot slots[16];
} ItemSlots;

ItemSlots *getItemSlots(void);

extern const EntityVtableData SPIN_PARTICLE_VTABLE;

/* The grey spin particle's constructor as the game inlines it (createParticle, emitTypeEffectPuff; out-of-line copy
 * SpinParticle_initGrey): Particle_initById on frame, color 0x808080 and no flags. */
static inline void SpinParticle_initGreyInline(Entity *entity, VECTOR *pos, VECTOR *vel, s32 size, s32 frame) {
    Particle_initById((Particle *)entity, frame, pos, vel, size, 0x808080, 0);
    entity->vtable = &SPIN_PARTICLE_VTABLE.entries;
}

/* The guard flash's constructor as the game inlines it with its default size and color (the fighters' guard flashes):
 * Particle_initById with frame 8, no velocity (ZERO_VECTOR), size 0x40, color 0xA0A0A0 and no flags. */
static inline void GuardFlash_initDefaultInline(Entity *entity, VECTOR *pos) {
    Particle_initById((Particle *)entity, 8, pos, &ZERO_VECTOR, 0x40, 0xA0A0A0, 0);
    entity->vtable = &GUARD_FLASH_VTABLE.entries;
}

/* The same with size and color (createParticle, createHitSpark; out-of-line copy GuardFlash_init). */
static inline void GuardFlash_initInline(Entity *entity, VECTOR *pos, s32 size, u32 color) {
    Particle_initById((Particle *)entity, 8, pos, &ZERO_VECTOR, size, color, 0);
    entity->vtable = &GUARD_FLASH_VTABLE.entries;
}

extern const EntityVtableData D_8006D524;

/* The constructor of the particle class of vtable D_8006D524, which the game inlines (createParticle, St03DropBlock's
 * landing burst; out-of-line copy func_800C6A74): Particle_initById on frame 6 and no flags. */
static inline void func_8006D524_init(Entity *entity, VECTOR *pos, VECTOR *vel, s32 size, u32 color) {
    Particle_initById((Particle *)entity, 6, pos, vel, size, color, 0);
    entity->vtable = &D_8006D524.entries;
}

extern const EntityVtableData D_8006D54C;

/* The constructor of the particle class of vtable D_8006D54C, which the game inlines (createParticle, Impmon's special
 * move 2 hitbox; out-of-line copy func_800C69C4): Particle_initById on frame + 3, color 0x808080 and no flags. */
static inline void func_8006D54C_init(Entity *entity, VECTOR *pos, VECTOR *vel, s32 size, s32 frame) {
    Particle_initById((Particle *)entity, frame + 3, pos, vel, size, 0x808080, 0);
    entity->vtable = &D_8006D54C.entries;
}

/* Imperialdramon's class (CHARACTER_IMPERIALDRAMON); ImperialdramonPaladinMode's is the same class with its own
 * vtable. The fields from 0x4A6 are the special move 3's hold (Imperialdramon_special3Hold). */
typedef struct Imperialdramon {
    /* 0x000 */ Fighter base;
    /* 0x4A4 */ u16 unk4A4;          /* frame 0 of the hold clears it; while set the hold does not carry; set when a
                                     * special 3 hitbox hits an unguarded fighter (ImperialdramonSpecial3Hitbox_hit,
                                     * ImperialdramonPaladinModeSpecial3Hitbox_hit, which then pushes only once) */
    /* 0x4A6 */ u16 special3Parts;   /* the attack parts of the hold's current hit (Fighter_setAttackParts) */
    /* 0x4A8 */ u16 holding;         /* set when the hold grabs the opponent (Fighter_hold) */
    /* 0x4AA */ u16 hitPending;      /* set by the hold's hits, cleared once their sparks are spawned */
    /* 0x4AC */ u16 special3Active;  /* set every frame of the hold; endMove lets the opponent go while it is set */
    /* 0x4AE */ s16 unk4AE;
    /* 0x4B0 */ VECTOR carryPosition;     /* where the hold carries the opponent (stepCarry returns it) */
    /* 0x4C0 */ VECTOR carryLastPosition; /* carryPosition of the frame before */
    /* 0x4D0 */ Vec3 carryForce;     /* Imperialdramon_stepCarry hands it to integrateForce as the force */
    /* 0x4DC */ s32 unk4DC;
    /* 0x4E0 */ Vec3 carryVelocity;  /* and this as the velocity */
    /* 0x4EC */ s32 unk4EC;
    /* 0x4F0 */ s32 opponentStartX;  /* the opponent's x at the hold's frame 0 */
} Imperialdramon;

void Imperialdramon_destroy(Entity *entity, s32 flags);
Particle *Particle_init(Particle *particle, const SpriteAnimRow *anim, VECTOR *pos, const VECTOR *vel, s32 size,
                        u32 color, s32 flags);

void Particle_tick(Particle *particle, s32 arg);

void Projectile_spawnBurst(Projectile *projectile, s32 arg);

extern VECTOR AXIS_Z;

void Projectile_spawnHitSpark(Projectile *projectile, Entity *target);

void SakuyamonSpecial3Hitbox_destroy(SakuyamonSpecial3Hitbox *object, s32 flags);

/* A sample of a trail: where one of its points was, and its color then. */
typedef struct TrailSample {
    /* 0x0 */ s16 x, y, z, pad;
    /* 0x8 */ u32 color; /* a CVECTOR, always copied as one word */
} TrailSample; /* size 0xC */

/* A fighter's motion trail (Trail_init, virtual table TRAIL_VTABLE, 0x690 bytes): while recordTimer runs it
 * records up to 4 model points a frame into rings of 32 samples, their colors fading along it; then it shrinks
 * and dies. */
typedef struct Trail {
    /* 0x000 */ Entity entity;
    /* 0x018 */ Fighter *fighter;
    /* 0x01C */ s32 head;        /* the ring index last recorded; -1 from Trail_init */
    /* 0x020 */ s32 length;      /* the samples drawn, at most 32; counted down once recordTimer runs out */
    /* 0x024 */ s32 recordTimer; /* counted down every frame (Trail_tick) */
    /* 0x028 */ s32 validCount;  /* the samples recorded since the last jump (Trail_record) */
    /* 0x02C */ s32 pointCount;  /* the points in use */
    /* 0x030 */ TrailPoint points[4];
    /* 0x090 */ TrailSample samples[4][32];
} Trail; /* size 0x690 */

/* The virtual table of Trail (TRAIL_VTABLE): Entity's four entries, then the strips' draw. */
typedef struct TrailVtable {
    /* 0x00 */ EntityVtable entity;
    /* 0x20 */ VtableEntry drawStrips; /* (Trail *, Camera *): the POLY_G4 strips */
} TrailVtable;

/* a Trail virtual table as defined in C, as EntityVtableData */
typedef struct TrailVtableData {
    /* 0x00 */ TrailVtable entries;
    /* 0x28 */ VtableEntry end;
} TrailVtableData;
void Trail_tick(Trail *trail, CollisionSphere *sum);

/* The entity HitSpark_init constructs (virtual table HIT_SPARK_VTABLE): a sprite with frame 7 of PARTICLE_ANIMS, turned
 * the way of its direction. */
typedef struct HitSpark {
    /* 0x00 */ Entity entity;
    /* 0x18 */ SpriteAnim sprite;
    /* 0x40 */ s32 targetSize; /* the size eases to it */
    /* 0x44 */ s32 age;        /* deleted at 5 */
} HitSpark; /* size 0x48 */

Entity *func_800C391C(Entity *entity, Vec3 *arg1, Vec3 *arg2, s32 arg3, s32 arg4);

s32 Projectile_getBurstKind(Projectile *projectile);

EXTERN_C_END

#endif /* DTBE_BATTLE_GAME_CLASSES_H */
