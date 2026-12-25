/* The fighter factory, createFighter, which calls one constructor per fighter, and the base class of the
 * 24 fighters (virtual table FIGHTER_VTABLE). */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/game/game_state.h"
#include "engine/game/character.h"
#include "engine/gfx/prim/alloc_dr_move.h"
#include "engine/math/block_copy.h"
#include "engine/math/divide.h"
#include "engine/math/random.h"
#include "engine/math/vector.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "gte.h"

extern const VtableEntry TRACKED_HIT_VTABLE[];
s32 Fighter_getPartMask(Fighter *this, s32 parts);
FighterState *Fighter_getAttackState(Fighter *this);
FighterState *FighterStateIntro_init(FighterState *this);

/* copy32BytesLocal into a local, the destination's pointer declared before the source's: the declaration order
 * gives Fighter_prepare the game's two pointer increments in order. */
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

/* the constructors of the 24 fighters (src/battle/fighters/fighter_NN.c) */
Fighter *Agumon_init(Fighter *this);
struct Dukemon *Dukemon_init(struct Dukemon *this);
Gabumon *Gabumon_init(Gabumon *this);
Fighter *Guilmon_init(Fighter *this);
struct Holydramon *Holydramon_init(struct Holydramon *this);
Imperialdramon *ImperialdramonPaladinMode_init(Imperialdramon *this);
struct Impmon *Impmon_init(struct Impmon *this);
struct Beelzebumon *Beelzebumon_init(struct Beelzebumon *this);
struct MetalGarurumon *MetalGarurumon_init(struct MetalGarurumon *this);
Fighter *Omegamon_init(Fighter *this);
Patamon *Patamon_init(Patamon *this);
struct Renamon *Renamon_init(struct Renamon *this);
struct Sakuyamon *Sakuyamon_init(struct Sakuyamon *this);
struct SaintGargomon *SaintGargomon_init(struct SaintGargomon *this);
struct Seraphimon *Seraphimon_init(struct Seraphimon *this);
struct Stingmon *Stingmon_init(struct Stingmon *this);
Tailmon *Tailmon_init(Tailmon *this);
Terriermon *Terriermon_init(Terriermon *this);
Fighter *VMon_init(Fighter *this);
Wormmon *Wormmon_init(Wormmon *this);
Fighter *Gokumon_init(Fighter *this);
struct BlackWarGreymon *BlackWarGreymon_init(struct BlackWarGreymon *this);

/* The fighter factory: constructs the fighter of character (CHARACTER_*, 0 to 23) with g++'s new and its
 * constructor; NULL for any other character. */
Fighter *createFighter(s32 character) {
    void *fighter = NULL; /* each constructor returns its own fighter type, all of them on Fighter */

    switch (character) {
    case 0:
        fighter = Agumon_init(entityOperatorNew(0x4A4));
        break;
    case 1:
        fighter = Dukemon_init(entityOperatorNew(0x4A8));
        break;
    case 2:
        fighter = Gabumon_init(entityOperatorNew(0x4A8));
        break;
    case 3:
        fighter = Guilmon_init(entityOperatorNew(0x4A4));
        break;
    case 4:
        fighter = Holydramon_init(entityOperatorNew(0x4AC));
        break;
    case 5:
        fighter = Imperialdramon_init(entityOperatorNew(0x4F4));
        break;
    case 6:
        fighter = ImperialdramonPaladinMode_init(entityOperatorNew(0x4F4));
        break;
    case 7:
        fighter = Impmon_init(entityOperatorNew(0x4C0));
        break;
    case 8:
        fighter = Beelzebumon_init(entityOperatorNew(0x4B4));
        break;
    case 9:
        fighter = MetalGarurumon_init(entityOperatorNew(0x4D0));
        break;
    case 10:
        fighter = Omegamon_init(entityOperatorNew(0x4B0));
        break;
    case 11:
        fighter = Patamon_init(entityOperatorNew(0x4EC));
        break;
    case 12:
        fighter = Renamon_init(entityOperatorNew(0x4D4));
        break;
    case 13:
        fighter = Sakuyamon_init(entityOperatorNew(0x4C0));
        break;
    case 14:
        fighter = SaintGargomon_init(entityOperatorNew(0x4AC));
        break;
    case 15:
        fighter = Seraphimon_init(entityOperatorNew(0x4AC));
        break;
    case 16:
        fighter = Stingmon_init(entityOperatorNew(0x4A8));
        break;
    case 17:
        fighter = Tailmon_init(entityOperatorNew(0x4A8));
        break;
    case 18:
        fighter = Terriermon_init(entityOperatorNew(0x4AC));
        break;
    case 19:
        fighter = VMon_init(entityOperatorNew(0x4A4));
        break;
    case 20:
        fighter = Wormmon_init(entityOperatorNew(0x4A8));
        break;
    case 21:
        fighter = WarGreymon_init(entityOperatorNew(0x4C4));
        break;
    case 22:
        fighter = Gokumon_init(entityOperatorNew(0x4A4));
        break;
    case 23:
        fighter = BlackWarGreymon_init(entityOperatorNew(0x4C8));
        break;
    }
    return fighter;
}

/* Fighter's constructor: the entity (0x10000), the floor probe, the collider (CollisionSphere_initDisabled's body
 * with no owner, inlined), the move rewards (MoveReward_init on each), everything else that moves cleared, the
 * body and attack boxes (one 0x900-byte array, half each) and no face table. The match depends on the collider's
 * unk10 cleared before its owner (the other way round from CollisionSphere_initDisabled), and on each box count
 * cleared before its array is set. */
Fighter *Fighter_init(Fighter *this) {
    MoveReward *reward;
    s32 left;

    entityInit(&this->entity, 0x10000);
    this->entity.vtable = &FIGHTER_VTABLE.entries.entity;
    TerrainProbe_init(&this->floorProbe);
    this->collider.link.next = &this->collider.link;
    this->collider.link.prev = &this->collider.link;
    this->collider.unk10 = 0;
    this->collider.owner = NULL;
    this->collider.entity = NULL;
    this->collider.hitDamage = 0;
    this->collider.hitKind = 0;
    this->collider.hitKnockback.vx = 0;
    this->collider.hitKnockback.vy = 0;
    this->collider.hitKnockback.vz = 0;
    this->collider.hitKnockbackPad = 0;
    this->collider.flags.bits.disabled = 0;
    this->collider.flags.bits.touched = 0;
    this->collider.vtable = COLLISION_SPHERE_VTABLE;
    this->collider.flags.bits.disabled = 0;
    this->collider.flags.bits.disabled = 1;
    this->special1Cooldown = 0;
    this->special2Cooldown = 0;
    this->special3Cooldown = 0;
    for (reward = this->rewards, left = MOVE_COUNT - 1; left != -1; left--, reward++) {
        MoveReward_init(reward);
    }
    this->dropThroughFrames = 0;
    this->hitFlashFrames = 0;
    this->comboResetFrames = 0;
    this->invulnerableFrames = 0;
    this->unk49C = 0;
    this->position.vx = 0;
    this->position.vy = 0;
    this->position.vz = 0;
    this->positionPad = 0;
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->velocityPad = 0;
    this->force.vx = 0;
    this->force.vy = 0;
    this->force.vz = 0;
    this->forcePad = 0;
    this->rotation.vx = 0;
    this->rotation.vy = 0;
    this->rotation.vz = 0;
    this->rotationPad = 0;
    this->targetRotation.vx = 0;
    this->targetRotation.vy = 0;
    this->targetRotation.vz = 0;
    this->targetRotationPad = 0;
    this->bodyBoxCount = 0;
    this->bodyBoxes = (s32)operatorVecNew(0x900);
    this->attackBoxCount = 0;
    this->attackBoxes = this->bodyBoxes + 0x480;
    Fighter_setFaceTable(this, NULL);
    this->face = -1;
    this->unk23C = 0;
    return this;
}

/* Sets the fighter up as character on side with chara's model files: its params (FIGHTER_PARAMS' row), its collider's
 * radius and entity, its mass and flags (flags.singleForm by singleForm, which Fight_createSides passes when the side's
 * starting character does not evolve, or by FIGHTER_PARAM_SINGLE_FORM), its starting facing, its model (modelInit,
 * hidden until shown) and its VRAM row (0x100 for side 1). The match depends on the table taken into a local first (the
 * game computes its address before the index) and the radius stored first. */
void Fighter_setUp(Fighter *this, s32 character, s32 side, Chara *chara, s32 computer, s32 singleForm) {
    const FighterParams *params;
    const FighterParams *table = FIGHTER_PARAMS;
    TmdHeader *tmd;
    Model *model;
    AnimData *anim;
    s32 angle;

    this->character = character;
    this->side = side;
    this->chara = chara;
    params = &table[character];
    this->params = params;
    this->collider.radius = params->height;
    this->collider.entity = &this->entity;
    this->mass = params->mass;
    this->flags.bits.computer = computer;
    this->flags.bits.singleForm = singleForm || (params->flags & FIGHTER_PARAM_SINGLE_FORM);
    if (params->flags & FIGHTER_PARAM_START_TURNED) {
        angle = FIGHTER_YAW_AWAY;
    } else if (params->flags & FIGHTER_PARAM_START_UNTURNED) {
        angle = FIGHTER_YAW_CAMERA;
    } else if (side == 0) {
        angle = FIGHTER_YAW_RIGHT;
    } else {
        angle = FIGHTER_YAW_LEFT;
    }
    this->rotation.vy = angle;
    this->targetRotation.vy = angle;
    model = operatorNew(0x98);
    tmd = charaGetTmd(chara);
    anim = charaGetAnimData(chara);
    this->model = modelInit(model, tmd, anim);
    this->model->group.object.hidden = 1;
    if (side != 0) {
        this->vramY = 0x100;
    } else {
        this->vramY = 0;
    }
}

/* By arena (the fights', then the bonus games'): its friction and grip (16.16), which Fighter_prepare copies into
 * ARENA_FRICTION and ARENA_GRIP. */
s32 ARENA_FRICTIONS[10] = { 0x4000, 0x3851, 0x2666, 0x428F, 0x666, 0x3851, 0x170A, 0x8000, 0x8000, 0x8000 };
s32 ARENA_GRIPS[10] = { 0x10000, 0x10000, 0x10000, 0x10000, 0x1999, 0x10000, 0xE666, 0x10000, 0x10000, 0x10000 };
/* the round's arena's friction and grip */
s32 ARENA_FRICTION;
s32 ARENA_GRIP;

/* Readies the fighter for a round: the arena's friction and grip, its intro body state and idle attack state, its
 * clips, hits and flags cleared, and the camera's lights copied to it for its model. It copies the 0x40 bytes of
 * the lights as a block move (four loads then four stores, twice), which GCC 2.95.2 does not emit (see "Block
 * moves" in TODO.md). */
void Fighter_prepare(Fighter *this) {
    FighterState *body = (FighterState *)this->bodyStateStorage;
    FighterState *attack = (FighterState *)this->attackStateStorage;
    MATRIX *dst;
    MATRIX *src;

    ARENA_FRICTION = ARENA_FRICTIONS[GAME_STATE.arena];
    ARENA_GRIP = ARENA_GRIPS[GAME_STATE.arena];
    this->bodyState = body;
    this->attackState = attack;
    ((FighterState *)this->bodyStateStorage)->fighter = this;
    ((FighterState *)this->attackStateStorage)->fighter = this;
    FighterStateIntro_init(body);
    FighterAttackIdle_init(this->attackState);
    this->special1Cooldown = 0;
    this->special2Cooldown = 0;
    this->special3Cooldown = 0;
    this->comboHits = 0;
    *(s32 *)this->unk344 = 0;
    this->holder = NULL;
    this->holderHandle = 0;
    this->cutInHandle = 0;
    this->clip = -1;
    this->actionClip = -1;
    this->pendingPose = -1;
    this->voiceHandle = 0;
    Fighter_clearItemEffect(this);
    Fighter_clearTypeEffect(this);
    this->unk3C8.vx = 0;
    this->unk3C8.vy = 0;
    this->unk3C8.vz = 0;
    this->unk3C8.pad = 0;
    src = (MATRIX *)cameraGetLights(&this->fight->camera);
    dst = (MATRIX *)&this->lights;
    copyMatrixLocal(dst, src);
    copyMatrixLocal(dst + 1, src + 1);
    modelSetLights(this->model, &this->lights);
    Fighter_poseAtClipStart(this, FIGHTER_CLIP_INTRO);
    this->attackParts = 0;
    this->hitDamage = 0;
    this->hitKind = 0;
    this->hitKnockback.vx = 0;
    this->hitKnockback.vy = 0;
    this->hitKnockback.vz = 0;
    this->hitKnockbackPad = 0;
    this->airMovesUsed = 0;
    this->face = 0;
    this->flags.bits.onGround = 0;
    this->flags.bits.landed = 0;
    this->flags.bits.frozen = 0;
    this->flags.bits.cancelable = 0;
    this->flags.bits.steeringLocked = 0;
    this->flags.bits.dashing = 0;
}

/* Adds points to the fighter's side's score (Fight_addScore). */
void Fighter_addScore(Fighter *this, s32 points) {
    Fight_addScore(this->fight, this->side, points);
}

/* Adds amount to the side's life (BattleSide_addLife on the side object). */
void Fighter_addLife(Fighter *this, s32 amount) {
    BattleSide_addLife(this->battleSide, amount);
}

/* Adds amount to the side's evolution gauge (BattleSide_addGauge on the side object). */
void Fighter_addGauge(Fighter *this, s32 amount) {
    BattleSide_addGauge(this->battleSide, amount);
}

/* Asks to evolve (Fighter_requestEvolution) once the side object says the gauge is full (BattleSide_canEvolve). */
void Fighter_evolveIfReady(Fighter *this) {
    if (BattleSide_canEvolve(this->battleSide)) {
        Fighter_requestEvolution(this);
    }
}

/* Ends the item's effect. */
void Fighter_clearItemEffect(Fighter *this) {
    this->itemEffect.kind = 0;
    this->itemEffect.timer = 0;
    this->itemEffect.power = 0;
    this->itemEffect.unkC = 0;
    this->itemEffect.unk10 = 0;
}

/* Starts an item's effect: its kind, for `timer` frames, with its power. */
void Fighter_startItemEffect(Fighter *this, s32 kind, s32 timer, s32 power) {
    this->itemEffect.kind = kind;
    this->itemEffect.timer = timer;
    this->itemEffect.power = power;
    this->itemEffect.unkC = 0;
    this->itemEffect.unk10 = 0;
}

/* Runs the item's effect (updateItemEffect) while there is one. */
void Fighter_tickItemEffect(Fighter *this) {
    if (this->itemEffect.kind != 0) {
        updateItemEffect(this);
    }
}

/* Ends the type effect (the second timed effect, at 0x478). */
void Fighter_clearTypeEffect(Fighter *this) {
    this->typeEffect.kind = 0;
    this->typeEffect.timer = 0;
    this->typeEffect.power = 0;
    this->typeEffect.unkC = 0;
    this->typeEffect.unk10 = 0;
}

/* Starts the type effect (the second timed effect, at 0x478; Fighter_takeHit gives a typed hit's type as kind): its
 * kind, for `timer` frames, with its power. */
void Fighter_startTypeEffect(Fighter *this, s32 kind, s32 timer, s32 power) {
    this->typeEffect.kind = kind;
    this->typeEffect.timer = timer;
    this->typeEffect.power = power;
    this->typeEffect.unkC = 0;
    this->typeEffect.unk10 = 0;
}

/* Runs the type effect (updateTypeEffect: its particles while the fighter is down or flinches) while there is one. */
void Fighter_tickTypeEffect(Fighter *this) {
    if (this->typeEffect.kind != 0) {
        updateTypeEffect(this);
    }
}

/* The fighter's character (CHARACTER_*). */
s32 Fighter_getCharacter(Fighter *this) {
    return this->character;
}

/* The fighter's side, 0 or 1. */
s32 Fighter_getSide(Fighter *this) {
    return this->side;
}

/* The fight the fighter is in. */
Fight *Fighter_getScene(Fighter *this) {
    return this->fight;
}

/* The fighter's side object, which both forms of the side share. */
BattleSide *Fighter_getBattleSide(Fighter *this) {
    return this->battleSide;
}

/* Whether the computer plays the fighter. */
s32 Fighter_isComputer(Fighter *this) {
    return this->flags.bits.computer;
}

/* The fighter's model. */
Model *Fighter_getModel(Fighter *this) {
    return this->model;
}

/* Puts the fighter at a position in whole units (kept in 1/256ths; Fighter_getPosition reads it back).
 * The match depends on reading the three words before storing any, as vecCopy does. */
void Fighter_setPosition(Fighter *fighter, Vec3 *in) {
    s32 x = in->vx << 8;
    s32 y = in->vy << 8;
    s32 z = in->vz << 8;

    fighter->position.vx = x;
    fighter->position.vy = y;
    fighter->position.vz = z;
}

/* The fighter's position in whole units (kept in 1/256ths); returns out. */
Vec3 *Fighter_getPosition(Fighter *fighter, Vec3 *out) {
    out->vx = fighter->position.vx >> 8;
    out->vy = fighter->position.vy >> 8;
    out->vz = fighter->position.vz >> 8;
    return out;
}

/* The fighter's position before its last move, in whole units; returns out. */
Vec3 *Fighter_getLastPosition(Fighter *fighter, Vec3 *out) {
    out->vx = fighter->lastPosition.vx >> 8;
    out->vy = fighter->lastPosition.vy >> 8;
    out->vz = fighter->lastPosition.vz >> 8;
    return out;
}

/* Where the fighter's velocity takes it next step, in whole units; returns out. */
Vec3 *Fighter_getNextPosition(Fighter *fighter, Vec3 *out) {
    out->vx = (fighter->position.vx + fighter->velocity.vx) >> 8;
    out->vy = (fighter->position.vy + fighter->velocity.vy) >> 8;
    out->vz = (fighter->position.vz + fighter->velocity.vz) >> 8;
    return out;
}

/* The VRAM row of the fighter's textures: 0x100 for side 1. */
s32 Fighter_getVramY(Fighter *this) {
    return this->vramY;
}

/* The fighter's params (FIGHTER_PARAMS' row of its character). */
const FighterParams *Fighter_getParams(Fighter *this) {
    return this->params;
}

/* The character's row of FIGHTER_PART_MAPS: which model part each attack bit is (Fighter_getPartMask reads it). */
const s8 *Fighter_getPartMap(Fighter *this) {
    /* The match depends on the table taken into a local first (the game computes its address before the load). */
    const s8 (*rows)[10] = FIGHTER_PART_MAPS;

    return rows[this->character];
}

/* The fighter's input history. */
InputHistory *Fighter_getInput(Fighter *this) {
    return this->input;
}

/* Destroys a scene object and frees it, as `delete` does: nothing for NULL (scene_graph.c's inline). */
static inline void sceneObjectDelete(SceneObject *object) {
    if (object != NULL) {
        object->vtable->destroy.func((u8 *)object + object->vtable->destroy.delta, DESTROY_DELETE);
    }
}

/* Fighter's destructor: frees the body boxes and deletes the model, takes the collider out of its list (its
 * destructor inlined), then destroys the entity. */
void Fighter_destroy(Entity *entity, s32 flags) {
    Fighter *this = (Fighter *)entity; /* the fighters' destructors pass their Entity */
    ListNode *node;

    this->entity.vtable = &FIGHTER_VTABLE.entries.entity;
    if (this->bodyBoxes != 0) {
        operatorVecDelete((void *)this->bodyBoxes); /* a Box[], typed s32 as its getter returns it */
    }
    sceneObjectDelete(&this->model->group.object);
    this->collider.vtable = COLLISION_SHAPE_VTABLE;
    /* listRemove(&this->collider.link), in the access order the game's compiler used */
    node = &this->collider.link;
    this->collider.link.next->prev = this->collider.link.prev;
    node->prev->next = this->collider.link.next;
    this->collider.link.next = node;
    this->collider.link.prev = node;
    entityDestroy(&this->entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Whether the fighter's character can evolve (FIGHTER_PARAM_EVOLVED clear). */
s32 Fighter_canEvolve(Fighter *this) {
    return !(Fighter_getParams(this)->flags & FIGHTER_PARAM_EVOLVED);
}

/* Whether the fighter's side has one form: its gauge does not drain and feeds special 3 (flags.singleForm). */
s32 Fighter_isSingleForm(Fighter *this) {
    return this->flags.bits.singleForm;
}

/* Adds the fighter's model to group. */
void Fighter_addModelTo(Fighter *this, Group *group) {
    /* The match depends on reading the model into a local first (the game loads it before moving group). */
    Model *model = this->model;

    groupAddChild(group, &model->group.object);
}

/* Takes the fighter's model out of the group it is a child of. */
void Fighter_removeModel(Fighter *this) {
    listRemove(&this->model->group.object.link);
}

/* Whether Fighter_lockSteering locked the air control for this frame; clears the lock. */
s32 Fighter_takeSteeringLock(Fighter *this) {
    s32 set = this->flags.bits.steeringLocked;

    this->flags.bits.steeringLocked = 0;
    return set;
}

/* Probes the map (TerrainProbe_cast) on the segment from 0x26 to 0x1E26 below the fighter's position (y grows
 * down); returns what TerrainProbe_cast returns. The USA release first checks that the fighter landed. */
#if VERSION_JP
s32 Fighter_probeFloorBelow(Fighter *this) {
    Vec3 from;
    Vec3 to;
    TerrainProbe probe;

    Fighter_getPosition(this, &from);
    from.vy += 0x26;
    Fighter_getPosition(this, &to);
    to.vy += 0x1E26;
    TerrainProbe_init(&probe);
    return TerrainProbe_cast(&probe, &from, &to);
}
#else
s32 Fighter_probeFloorBelow(Fighter *this) {
    Vec3 from;
    Vec3 to;
    TerrainProbe probe;

    if (!this->flags.bits.landed) {
        return 0;
    }
    Fighter_getPosition(this, &from);
    from.vy += 0x26;
    Fighter_getPosition(this, &to);
    to.vy += 0x1E26;
    TerrainProbe_init(&probe);
    return TerrainProbe_cast(&probe, &from, &to);
}
#endif

/* Whether the fighter stands on the ground. */
s32 Fighter_isOnGround(Fighter *this) {
    return this->flags.bits.onGround;
}

/* Marks air move `move` used and returns 1, or returns 0 when it was used since the fighter left the ground. */
s32 Fighter_tryUseAirMove(Fighter *this, s32 move) {
    s32 bit = 1 << move;

    if (this->airMovesUsed & bit) {
        return 0;
    }
    this->airMovesUsed |= bit;
    return 1;
}

void Fighter_updateModel(Fighter *this);
void Fighter_setInput(Fighter *this, struct InputHistory *input);
void Fighter_move(Fighter *this);
void Fighter_applyPose(Fighter *this);
void Fighter_updatePhysics(Fighter *this);
void Fighter_updateRotation(Fighter *this);
void Fighter_updateTransform(Fighter *this, Vec3 *offset);

/* The fighter's frame, unless its side's tick takes it (BattleSide_tick): drops a holder that is gone, and while held
 * only updates the model. Else reads the input, moves unless frozen, applies the pose, counts down the invulnerable
 * frames, dropThroughFrames and comboResetFrames (whose end clears the combo), runs both states' tick slot, goes back
 * to the clip when the action clip is done, runs the timed effects, the physics (or holds a frozen fighter on the
 * ground), the rotation and the transform. The match depends on the void prototypes above (implicit int declarations
 * give 7 diffs) and on comboResetFrames's end kept in a flag. */
void Fighter_tick(Fighter *this, s32 arg) {
    Vec3 position;
    s32 done;

    if (BattleSide_tick(this->battleSide)) {
        return;
    }
    if (this->holderHandle != 0 && getEntityByHandle(this->holderHandle) == NULL) {
        Fighter_detach(this);
    }
    if (this->holder != NULL) {
        Fighter_updateModel(this);
        return;
    }
    Fighter_setInput(this, Fight_getInput(this->fight, this->side));
    this->flags.bits.cancelable = 0;
    if (!this->flags.bits.frozen) {
        Fighter_move(this);
    }
    Fighter_applyPose(this);
    if (this->invulnerableFrames > 0) {
        this->invulnerableFrames--;
    }
    if (this->dropThroughFrames > 0) {
        this->dropThroughFrames--;
    }
    done = 0;
    if (this->comboResetFrames > 0) {
        this->comboResetFrames--;
        done = this->comboResetFrames == 0;
    }
    if (done) {
        this->comboHits = 0;
    }
    this->bodyState->vtable[1].func((u8 *)this->bodyState + this->bodyState->vtable[1].delta);
    this->attackState->vtable[1].func((u8 *)this->attackState + this->attackState->vtable[1].delta);
    if (this->actionClip >= 0 && Fighter_isActionClipDone(this)) {
        this->actionClip = -1;
        Fighter_setClip(this, this->clip, this->clipBlendFrames, 0);
    }
    ((void (*)(Fighter *, s32))Fighter_tickItemEffect)(this, arg);
    ((void (*)(Fighter *, s32))Fighter_tickTypeEffect)(this, arg);
    if (this->flags.bits.frozen) {
        this->flags.bits.onGround = 1;
        this->flags.bits.landed = 1;
    } else {
        Fighter_updatePhysics(this);
    }
    if (this->flags.bits.landed) {
        this->airMovesUsed = 0;
    }
    Fighter_updateRotation(this);
    Fighter_getPosition(this, &position);
    Fighter_updateTransform(this, &position);
    Fighter_updateModel(this);
}

/* Takes one off a tick count down to 0. The match depends on reading the count into a local: jump threading
 * would drop the reload of the count before the caller's own test. */
static inline void countDown(s32 *ticks) {
    s32 left = *ticks;

    if (left > 0) {
        *ticks = left - 1;
    }
}

/* Turns the collider on at the fighter's height above the origin of the model's matrix; the USA release keeps it
 * off while that point is 8 or more off the z = 0 plane. The match depends on taking the matrix as a parameter:
 * the game keeps its address in a saved register across the call. */
static inline void Fighter_placeCollider(Fighter *this, MATRIX *matrix) {
    VECTOR offset;

    offset.vy = -Fighter_getParams(this)->height;
    offset.vx = 0;
    offset.vz = 0;
    matrixTransformVec(matrix, &offset, &offset);
#if VERSION_JP
    this->collider.flags.bits.disabled = 0;
#else
    this->collider.flags.bits.disabled = abs(offset.vz) >= 8;
#endif
    this->collider.position.vx = offset.vx;
    this->collider.position.vy = offset.vy;
    this->collider.position.vz = offset.vz;
}

/* Steps the model: a fighter out of life that fell below the stage stops; the animation waits while unk49C counts
 * down; a free fighter (not held) puts its collider at its height point and updates its boxes, a held one turns
 * its collider off; then the face. */
void Fighter_updateModel(Fighter *this) {
    Model *model;

    if (!Fighter_isFlinching(this)) {
        Fighter_startComboReset(this, 1);
    }
    if (this->battleSide->life <= 0 && this->position.vy > (0x1E00 << 8)) {
        this->force.vx = 0;
        this->force.vy = 0;
        this->force.vz = 0;
        this->forcePad = 0;
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        this->velocity.vz = 0;
        this->velocityPad = 0;
    }
    countDown(&this->unk49C);
    if (this->unk49C <= 0) {
        modelUpdateAnimation(this->model);
    }
    if (this->holder == NULL) {
        model = this->model;
        model->group.object.transform.valid = 0;
        Fighter_placeCollider(this, &model->group.object.transform.local.m);
        Fighter_updateBoxes(this);
    } else {
        this->collider.flags.bits.disabled = 1;
    }
    Fighter_updateFace(this);
}

/* Out of an attack, shows face 1 (hurt) while the body flinches, is knocked down or out, or is dizzy, else
 * face 0. */
void Fighter_updateFace(Fighter *this) {
    if (Fighter_isAttackIdle(this)) {
        s32 state = Fighter_getBodyState(this)->state;

        Fighter_setFace(this, (state >= FIGHTER_STATE_FLINCH && state <= FIGHTER_STATE_KNOCKED_OUT)
                                  || state == FIGHTER_STATE_DIZZY);
    }
}

/* Once the round asked for a pose (pendingPose): a dizzy body stands up again (stun cleared, FighterStateGround_init);
 * an idle one starts the end pose (FighterStatePose_initEndPose) or the win pose (FighterStatePose_initWinPose) and
 * turns as its params say. */
void Fighter_applyPose(Fighter *this) {
    const FighterParams *params;

    if (this->pendingPose == -1) {
        return;
    }
    switch (this->bodyState->state) {
    case FIGHTER_STATE_DIZZY:
        BattleSide_clearStun(Fighter_getBattleSide(this));
        FighterStateGround_init(this->bodyState, 1);
        break;
    case FIGHTER_STATE_IDLE:
        params = Fighter_getParams(this);
        if (this->pendingPose != FIGHTER_STATE_END_POSE) {
            FighterStatePose_initWinPose(this->bodyState);
            if (params->flags & FIGHTER_PARAM_WIN_POSE_BACK) {
                Fighter_faceAway(this);
            } else if (params->flags & FIGHTER_PARAM_WIN_POSE_FRONT) {
                Fighter_faceCamera(this);
            } else if (params->flags & FIGHTER_PARAM_POSE_RIGHT) {
                Fighter_faceRight(this, 0);
            } else if (params->flags & FIGHTER_PARAM_POSE_LEFT) {
                Fighter_faceLeft(this, 0);
            }
        } else {
            FighterStatePose_initEndPose(this->bodyState);
            if (params->flags & FIGHTER_PARAM_END_POSE_BACK) {
                Fighter_faceAway(this);
            } else if (params->flags & FIGHTER_PARAM_END_POSE_FRONT) {
                Fighter_faceCamera(this);
            } else if (params->flags & FIGHTER_PARAM_POSE_RIGHT) {
                Fighter_faceRight(this, 0);
            } else if (params->flags & FIGHTER_PARAM_POSE_LEFT) {
                Fighter_faceLeft(this, 0);
            }
        }
        break;
    }
}

#if !VERSION_JP
/* The fighter's flag unk4 (USA only). */
static inline s32 Fighter_getUnk4(Fighter *this) {
    return this->flags.bits.unk4;
}
#endif

/* The physics step: gravity (0x71C, times the mass) into the force, Fighter_keepOutOfWalls, then the ground test; on
 * the ground a fighter not held by dropThroughFrames lands on the floor, and a landed fighter that is not dashing takes
 * the arena's friction; a crawl under 0x100 stops. The dash flag lasts one step. The USA release skips the ground test
 * while dropThroughFrames holds, and also runs the floor steps off the ground with unk4. The match depends on the
 * gravity in its own local (the product first in the add). */
void Fighter_updatePhysics(Fighter *this) {
    s32 gravity = ((s64)this->mass * 0x71C) >> 16;
    s32 landed;
#if !VERSION_JP
    s32 free;
#endif

    this->force.vy += gravity;
#if VERSION_JP
    Fighter_keepOutOfWalls(this);
    this->flags.bits.onGround = Fighter_checkGround(this);
    this->flags.bits.landed = 0;
    if (this->flags.bits.onGround) {
        landed = 0;
        if (this->dropThroughFrames <= 0) {
            landed = Fighter_landOnFloor(this);
            this->flags.bits.landed = landed;
        }
#else
    free = this->dropThroughFrames <= 0;
    Fighter_keepOutOfWalls(this);
    if (free) {
        this->flags.bits.onGround = Fighter_checkGround(this);
    } else {
        this->flags.bits.onGround = 0;
    }
    this->flags.bits.landed = 0;
    /* The match depends on reading unk4 through Fighter_getUnk4: or-ed in place, the two bit tests fold into one
     * mask test */
    if (this->flags.bits.onGround || Fighter_getUnk4(this)) {
        landed = 0;
        if (free) {
            landed = Fighter_landOnFloor(this);
            this->flags.bits.landed = landed;
        }
#endif
        if (landed && !this->flags.bits.dashing) {
            Vec3 friction;
            Vec3 *force = Fighter_getFriction(this, &friction);
            s32 x = this->force.vx;
            s32 y = this->force.vy;
            s32 z = this->force.vz;

            x += force->vx;
            y += force->vy;
            z += force->vz;
            this->force.vx = x;
            this->force.vy = y;
            this->force.vz = z;
        }
        if (abs(this->velocity.vx) < 0x100) {
            this->velocity.vx = 0;
        }
    }
    this->flags.bits.dashing = 0;
}

#if VERSION_JP
/* Keeps the fighter out of the walls, each physics step (the Japanese build's map-ray version). */
void Fighter_keepOutOfWalls(Fighter *this) {
    VECTOR pos;
    VECTOR cur;
    VECTOR left;
    union {
        TerrainProbe probe;
        VECTOR right;
    } probeRight;
    s32 unused[2]; /* unused, but it is in the original stack frame */
    VECTOR *p;
    s32 hit = 0;
    s32 y;

    Fighter_getLastPosition(this, (Vec3 *)&pos);
    Fighter_getPosition(this, (Vec3 *)&cur);
    p = &pos;
    {
        s32 x0 = pos.vx, y0 = pos.vy, z0 = pos.vz;
        x0 -= cur.vx;
        y0 -= cur.vy;
        z0 -= cur.vz;
        left.vx = x0;
        left.vy = y0;
        left.vz = z0;
    }
    if (vecGetLength((VECTOR *)&left) >= 0x80) {
        pos.vy -= 0x80;
        TerrainProbe_init(&probeRight.probe);
        if (TerrainProbe_cast(&probeRight.probe, (Vec3 *)p, (Vec3 *)&cur)) {
            TerrainProbe_getHitPoint(&probeRight.probe, (Vec3 *)p);
            Fighter_setPosition(this, (Vec3 *)p);
        }
    }
    Fighter_getPosition(this, (Vec3 *)&pos);
    cur = pos;
    y = pos.vy - 0x40;
    if (this->flags.bits.landed) {
        y = pos.vy - 0x80;
    }
    cur.vy = y;
    left = cur;
    left.vx = pos.vx - 0x80;
    probeRight.right = cur;
    probeRight.right.vx = pos.vx + 0x80;
    hit = castMapRay((Vec3 *)&left, (Vec3 *)&cur) != 0;
    hit |= castMapRay((Vec3 *)&probeRight.right, (Vec3 *)&cur) != 0;
    if (hit) {
        s32 x = cur.vx;
        s32 l = left.vx + 0x80;
        s32 rx;
        s32 r;
        s32 m;

        l -= x;
        rx = probeRight.right.vx - 0x80;
        r = rx - x;
        m = l + r;
        if (l != 0 && r != 0) {
            m /= 2;
        }
        pos.vx += m;
        this->position.vx = pos.vx << 8;
    }
}
#else
/* Keeps the fighter out of the walls, each physics step: clears unk4; when the last move was 0x80 or longer and
 * the floor probe finds a line between the last and the new position, moves back to the hit point pushed by the
 * normal's x times 0x80 and takes the velocity's part along the normal off it (vx and vy). Then casts a probe
 * 0x400 each way at the height 0x40 up (0x80 when landed) and, for each side that hits a wall within 0x80, moves
 * by the overlap (the mean when both sides hit). The match depends on the difference worked out in a block of
 * locals, the pushes added first in the sums, the second hit or-ed in as `(hit | 1) != 0` and right.vx - 0x80
 * in its own local. */
void Fighter_keepOutOfWalls(Fighter *this) {
    VECTOR pos;
    VECTOR cur;
    VECTOR diff;
    VECTOR mid;
    VECTOR left;
    VECTOR right;
    TerrainProbe probe;
    TerrainProbe *floor = &this->floorProbe;
    VECTOR *p;
    s32 hit;
    s32 x;
    s32 y;
    s32 unused[2]; /* unused, but it is in the original stack frame */

    this->flags.bits.unk4 = 0;
    Fighter_getLastPosition(this, (Vec3 *)&pos);
    Fighter_getPosition(this, (Vec3 *)&cur);
    p = &pos;
    {
        s32 x0 = pos.vx, y0 = pos.vy, z0 = pos.vz;
        x0 -= cur.vx;
        y0 -= cur.vy;
        z0 -= cur.vz;
        diff.vx = x0;
        diff.vy = y0;
        diff.vz = z0;
    }
    if (vecGetLength(&diff) >= 0x80 && TerrainProbe_cast(floor, (Vec3 *)p, (Vec3 *)&cur)) {
        VECTOR *normal = TerrainProbe_getNormal(floor);
        s32 d;

        TerrainProbe_getHitPoint(floor, (Vec3 *)p);
        {
            s32 push = ((s64)normal->vx * 0x80) >> 12;
            pos.vx = push + pos.vx;
        }
        d = -vecDot12((VECTOR *)&this->velocity, normal);
        {
            s32 dv = ((s64)d * normal->vx) >> 12;
            this->velocity.vx = dv + this->velocity.vx;
        }
        {
            s32 dv = ((s64)d * normal->vy) >> 12;
            this->velocity.vy = dv + this->velocity.vy;
        }
        Fighter_setPosition(this, (Vec3 *)p);
    }
    hit = 0;
    Fighter_getPosition(this, (Vec3 *)&pos);
    mid = pos;
    y = pos.vy - 0x40;
    if (this->flags.bits.landed) {
        y = pos.vy - 0x80;
    }
    left.vx = pos.vx - 0x80;
    mid.vy = y;
    left.vy = y;
    left.vz = pos.vz;
    left.pad = pos.pad;
    right.vy = y;
    right.vz = pos.vz;
    right.pad = pos.pad;
    right.vx = pos.vx + 0x80;
    TerrainProbe_init(&probe);
    x = mid.vx;
    mid.vx = x + 0x400;
    if (TerrainProbe_cast(&probe, (Vec3 *)&mid, (Vec3 *)&left)) {
        TerrainProbe_getHitPoint(&probe, (Vec3 *)&diff);
        if (diff.vx <= x) {
            hit = 1;
            *(Vec3 *)&left = *(Vec3 *)&diff;
        }
    }
    mid.vx = x - 0x400;
    if (TerrainProbe_cast(&probe, (Vec3 *)&mid, (Vec3 *)&right)) {
        TerrainProbe_getHitPoint(&probe, (Vec3 *)&diff);
        if (diff.vx >= x) {
            hit = (hit | 1) != 0;
            *(Vec3 *)&right = *(Vec3 *)&diff;
        }
    }
    if (hit) {
        s32 l, r, m;

        l = left.vx + 0x80;
        l -= x;
        {
            s32 rx = right.vx - 0x80;
            r = rx - x;
        }
        m = l + r;
        if (l != 0 && r != 0) {
            m /= 2;
        }
        pos.vx += m;
        this->position.vx = pos.vx << 8;
    }
}
#endif

/* Whether the fighter stands on the ground (Fighter_isOnGround) and the map node its floor probe found last
 * moves with matrix (TerrainProbe_getMatrix): it stands on that moving part of the stage. */
s32 Fighter_isStandingOn(Fighter *this, MATRIX *matrix) {
    if (!Fighter_isOnGround(this)) {
        return 0;
    }
    return matrix == TerrainProbe_getMatrix(&this->floorProbe);
}

/* How far above the last position Fighter_checkGround's second segment starts: 0x80, 0x40 in the USA release. */
#if VERSION_JP
#define GROUND_CHECK_RISE 0x80
#else
#define GROUND_CHECK_RISE 0x40
#endif

/* Whether the floor probe finds the map (TerrainProbe_cast) on the segment from 0x80 above to 8 below the fighter's
 * position, or else on the one from above its last position to its position (y grows down). */
s32 Fighter_checkGround(Fighter *this) {
    TerrainProbe *probe = &this->floorProbe;
    Vec3 from;
    Vec3 to;

    Fighter_getPosition(this, &from);
    Fighter_getPosition(this, &to);
    from.vy -= 0x80;
    to.vy += 8;
    if (TerrainProbe_cast(probe, &from, &to)) {
        return 1;
    }
    Fighter_getLastPosition(this, &from);
    from.vy -= GROUND_CHECK_RISE;
    Fighter_getPosition(this, &to);
    return TerrainProbe_cast(probe, &from, &to) != 0;
}

Vec3 *Fighter_getMomentum(Fighter *this, Vec3 *out);
void Fighter_applyImpulse(Fighter *this);

/* Unless the fighter moves away from the floor its probe found (velocity . normal > 0), puts it on the hit point
 * and pushes it off the floor by the momentum's part into it (-(momentum . normal) normal, in x and y); returns
 * whether it did. */
s32 Fighter_landOnFloor(Fighter *this) {
    VECTOR *normal = TerrainProbe_getNormal(&this->floorProbe);
    VECTOR push;
    s32 dot;
    s32 x, y, z;

    if (vecDot12(normal, (VECTOR *)&this->velocity) > 0) {
        return 0;
    }
    Fighter_setPosition(this, TerrainProbe_getHitPoint(&this->floorProbe, (Vec3 *)&push));
    Fighter_getMomentum(this, (Vec3 *)&push);
    dot = -vecDot12(&push, normal);
    push.vx = ((s64)dot * normal->vx) >> 12;
    push.vy = ((s64)dot * normal->vy) >> 12;
    push.vz = 0;
    /* The match depends on the force sum reading everything before writing (as vecAddInPlace). */
    x = this->force.vx;
    y = this->force.vy;
    z = this->force.vz;
    x += push.vx;
    y += push.vy;
    z += push.vz;
    this->force.vx = x;
    this->force.vy = y;
    this->force.vz = z;
    Fighter_applyImpulse(this);
    return 1;
}

/* Accelerates the fighter towards speed along x: takes the arena's friction (Fighter_getFriction) off the force, then
 * adds (speed - velocity.vx) scaled by the mass and by ARENA_GRIP (both 16.16) to force.vx. The match depends on the
 * friction taken off through locals (all three read before any write), before the grip's scale. */
void Fighter_accelerateTo(Fighter *this, s32 speed) {
    Vec3 friction;
    Vec3 *f = Fighter_getFriction(this, &friction);
    s32 accel = ((s64)(speed - this->velocity.vx) * this->mass) >> 16;

    {
        s32 x = this->force.vx;
        s32 y = this->force.vy;
        s32 z = this->force.vz;

        x -= f->vx;
        y -= f->vy;
        z -= f->vz;
        this->force.vx = x;
        this->force.vy = y;
        this->force.vz = z;
    }
    accel = ((s64)accel * ARENA_GRIP) >> 16;
    this->force.vx += accel;
}

/* The arena's friction on the fighter: -velocity.vx scaled by the mass, then by ARENA_FRICTION (both 16.16),
 * along x only; returns out. */
Vec3 *Fighter_getFriction(Fighter *this, Vec3 *out) {
    s32 scaled = ((s64)-this->velocity.vx * this->mass) >> 16;

    out->vy = 0;
    out->vz = 0;
    out->vx = ((s64)scaled * ARENA_FRICTION) >> 16;
    return out;
}

/* Whether there is floor `distance` ahead of the fighter: castMapRay on the vertical segment from 0x100 below to
 * 0x4C above its position (y grows down), moved along x by distance times its facing (Fighter_getFacing). */
s32 Fighter_hasFloorAhead(Fighter *this, s32 distance) {
    Vec3 from;
    Vec3 to;
    s32 delta;

    Fighter_getPosition(this, &from);
    delta = distance * Fighter_getFacing(this);
    to.vz = from.vz;
    to.vy = from.vy - 0x4C;
    from.vy += 0x100;
    from.vx += delta;
    to.vx = from.vx;
    return castMapRay(&from, &to);
}

/* Plays a voice: sound in the fighter's group (side, character) + 0x40; keeps its handle. */
s32 Fighter_playVoice(Fighter *this, s32 sound) {
    s32 handle = soundControlPlaySound(&SOUND_CONTROL, sound, (this->side << 7) + this->character + 0x40);

    this->voiceHandle = handle;
    return handle;
}

/* Plays sound in the fighter's group (side, character). */
s32 Fighter_playSound(Fighter *this, s32 sound) {
    /* The match depends on the u8 local: the game reads both fields as bytes (lbu). */
    u8 group = this->character + (this->side << 7);

    return soundControlPlaySound(&SOUND_CONTROL, sound, group);
}

/* Steps an angle by diff: all of it when it is within 3, else a quarter of it.
 * The match depends on reading the angle first and on a new result in each arm. */
static inline void stepAngle(s32 *angle, s32 diff) {
    s32 value = *angle;
    s32 result;

    if (diff < -3 || diff > 3) {
        result = value + diff / 4;
    } else {
        result = value + diff;
    }
    *angle = result;
}

/* Turns the fighter's rotation toward its target rotation, the short way round (12-bit angles). */
void Fighter_updateRotation(Fighter *this) {
    s32 dx = ((this->targetRotation.vx - this->rotation.vx - 0x800) & 0xFFF) - 0x800;
    s32 dy = ((this->targetRotation.vy - this->rotation.vy - 0x800) & 0xFFF) - 0x800;
    s32 dz = ((this->targetRotation.vz - this->rotation.vz - 0x800) & 0xFFF) - 0x800;

    stepAngle(&this->rotation.vx, dx);
    stepAngle(&this->rotation.vy, dy);
    stepAngle(&this->rotation.vz, dz);
}

/* Rebuilds the model's local matrix: at unk3C8 + offset, turned by rotation.vz then vx about the point height above it
 * (the params'), then by rotation.vy; shows the model and passes the fighter to the fight's virtual method at 0x28.
 * While hitFlashFrames counts down its odd frames light the fighter white. The match depends on the position summed in
 * locals, stored, then read back through a pointer before the identity's words are written. */
void Fighter_updateTransform(Fighter *this, Vec3 *offset) {
    s16 height = Fighter_getParams(this)->height;
    Model *model = this->model;
    MatrixWords *local;
    Vec3 pos;
    VECTOR white;
    Fight *fight;
    Lights *lights;

    model->group.object.transform.valid = 0;
    local = &model->group.object.transform.local;
    this->model->group.object.hidden = 0;
    {
        s32 x = this->unk3C8.vx, y = this->unk3C8.vy, z = this->unk3C8.vz;
        x += offset->vx;
        y += offset->vy;
        z += offset->vz;
        pos.vx = x;
        pos.vy = y;
        pos.vz = z;
    }
    {
        Vec3 *p = &pos;
        s32 x = p->vx, y = p->vy, z = p->vz;
        model->group.object.transform.local.words[0] = 0x1000;
        model->group.object.transform.local.words[1] = 0;
        model->group.object.transform.local.words[2] = 0x1000;
        model->group.object.transform.local.words[3] = 0;
        model->group.object.transform.local.words[4] = 0x1000;
        model->group.object.transform.local.m.t[0] = x;
        model->group.object.transform.local.m.t[1] = y;
        model->group.object.transform.local.m.t[2] = z;
    }
    matrixTranslate(&local->m, 0, -height, 0);
    matrixRotateZ(&local->m, this->rotation.vz);
    matrixRotateX(&local->m, this->rotation.vx);
    matrixTranslate(&local->m, 0, height, 0);
    matrixRotateY(&local->m, this->rotation.vy);
    fight = this->fight;
    fight->vtable[5].func((u8 *)fight + fight->vtable[5].delta, this);
    if (this->hitFlashFrames > 0) {
        this->hitFlashFrames--;
    }
    if (this->hitFlashFrames & 1) {
        lights = &this->lights;
        white.vx = 0x1000;
        white.vy = 0x1000;
        white.vz = 0x1000;
        lightsSetBackColor(lights, &white);
        lightsSetColor0(lights, &white);
        lightsSetColor1(lights, &white);
        lightsSetColor2(lights, &white);
    }
}

/* Turns the fighter to face left (facing -1); at once when `now` is set. */
void Fighter_faceLeft(Fighter *this, s32 now) {
    this->targetRotation.vy = FIGHTER_YAW_LEFT;
    if (now) {
        this->rotation.vy = FIGHTER_YAW_LEFT;
    }
}

/* Turns the fighter to face right (facing 1); at once when `now` is set. */
void Fighter_faceRight(Fighter *this, s32 now) {
    this->targetRotation.vy = FIGHTER_YAW_RIGHT;
    if (now) {
        this->rotation.vy = FIGHTER_YAW_RIGHT;
    }
}

/* Turns the fighter's back to the camera. */
void Fighter_faceAway(Fighter *this) {
    this->targetRotation.vy = FIGHTER_YAW_AWAY;
}

/* Turns the fighter to face the camera. */
void Fighter_faceCamera(Fighter *this) {
    this->targetRotation.vy = FIGHTER_YAW_CAMERA;
}

/* Mirrors the input's left and right while the fighter faces left (InputHistory_setMirrored). */
void Fighter_mirrorInput(Fighter *this, void *input) {
    InputHistory_setMirrored(input, this->targetRotation.vy == FIGHTER_YAW_LEFT);
}

/* The entity a collider's hit came from when it is a fighter (ENTITY_KIND_FIGHTER), else NULL. */
Entity *getHitFighter(CollisionSphere *collider) {
    Entity *entity = collider->entity;

    if (entityGetKind(entity) != ENTITY_KIND_FIGHTER) {
        return NULL;
    }
    return entity;
}

void MoveReward_set(MoveReward *this, u16 score, u16 gauge);

/* Sets what move `move` (MOVE_*) pays when it hits: `score` points and the params' evolution gauge for it. */
void Fighter_setMoveReward(Fighter *this, s32 move, s32 score) {
    MoveReward_set(&this->rewards[move], score, Fighter_getParams(this)->gaugeGains[move]);
}

/* The input step of every fighter (the handleInput slot): reads the held and pressed buttons (unmirrored), counts
 * down the cooldowns at 0x334, 0x338 and 0x33C and, outside the bonus fight, takes the first button that acts: R1
 * (cooldown 0x33C over) requests the evolution when the side can evolve, else action 3 when
 * BattleSide_canUseSpecial3 allows it; circle spawns the item's projectiles for item effects 4 to 6, else action 1
 * (cooldown 0x334 over); triangle action 2 (cooldown 0x338 over); square action 0 (the actions go to both states'
 * slot 4). Else, holding cross, it hands cross pressed with down held to slot 3, or whether cross was just pressed
 * to slot 2. */
void Fighter_handleInput(void *arg0, void *arg1) {
    Fighter *this = arg0;
    InputHistory *input = arg1;
    u32 held;
    u32 pressed;

    InputHistory_setMirrored(input, 0);
    held = InputHistory_getHeld(input);
    pressed = InputHistory_getPressed(input);
    if (this->special1Cooldown > 0) {
        this->special1Cooldown--;
    }
    if (this->special2Cooldown > 0) {
        this->special2Cooldown--;
    }
    if (this->special3Cooldown > 0) {
        this->special3Cooldown--;
    }
    /* The match depends on the do/while (0) block the bonus fight's test breaks out of (a plain if around the
     * buttons fills the branch's delay slot with the action's argument instead of the next test). */
    do {
        if (this->fight->modeFlags & FIGHT_MODE_BONUS) {
            break;
        }
        if (this->special3Cooldown <= 0 && (pressed & PADR1)) {
            if (BattleSide_canEvolve(this->battleSide)) {
                Fighter_requestEvolution(this);
                return;
            }
            if (BattleSide_canUseSpecial3(this->battleSide)) {
                this->bodyState->vtable[4].func((u8 *)this->bodyState + this->bodyState->vtable[4].delta, 3);
                this->attackState->vtable[4].func((u8 *)this->attackState + this->attackState->vtable[4].delta, 3);
                return;
            }
        }
        if (pressed & PADRright) {
            s32 index = this->itemEffect.kind - 4;

            if ((u32)index < 3) {
                spawnItemProjectiles(this, index);
                return;
            }
            if (this->special1Cooldown <= 0) {
                this->bodyState->vtable[4].func((u8 *)this->bodyState + this->bodyState->vtable[4].delta, 1);
                this->attackState->vtable[4].func((u8 *)this->attackState + this->attackState->vtable[4].delta, 1);
                return;
            }
        }
        if (this->special2Cooldown <= 0 && (pressed & PADRup)) {
            this->bodyState->vtable[4].func((u8 *)this->bodyState + this->bodyState->vtable[4].delta, 2);
            this->attackState->vtable[4].func((u8 *)this->attackState + this->attackState->vtable[4].delta, 2);
            return;
        }
        if (pressed & PADRleft) {
            this->bodyState->vtable[4].func((u8 *)this->bodyState + this->bodyState->vtable[4].delta, 0);
            this->attackState->vtable[4].func((u8 *)this->attackState + this->attackState->vtable[4].delta, 0);
            return;
        }
    } while (0);
    if (held & PADRdown) {
        if ((pressed & PADRdown) && (held & PAD_DOWN)) {
            this->bodyState->vtable[3].func((u8 *)this->bodyState + this->bodyState->vtable[3].delta);
            this->attackState->vtable[3].func((u8 *)this->attackState + this->attackState->vtable[3].delta);
        } else {
            this->bodyState->vtable[2].func((u8 *)this->bodyState + this->bodyState->vtable[2].delta, (pressed >> 6) & 1);
            this->attackState->vtable[2].func((u8 *)this->attackState + this->attackState->vtable[2].delta, (pressed >> 6) & 1);
        }
    }
}

/* Keeps the fighter's input and hands it to the handleInput slot (Fighter_tick calls it with what
 * Fight_getInput returns). */
void Fighter_setInput(Fighter *this, struct InputHistory *input) {
    FighterVtable *vtable;

    this->input = input;
    vtable = GET_FIGHTER_VTABLE(this);
    vtable->handleInput.func((u8 *)this + vtable->handleInput.delta, input);
}

/* Starts a vibration of the fighter's pad (its side's port), unless the computer plays it, a demo plays or
 * the vibration option is off. */
void Fighter_vibratePad(Fighter *this, s32 mode, u8 power0, u8 power1, s32 duration, s32 priority) {
    PadManager *padManager;

    if (this->flags.bits.computer) {
        return;
    }
    if (GAME_STATE.demo != 0) {
        return;
    }
    if (GAME_STATE.save.vibration == 0) {
        return;
    }
    /* The match depends on reading the pad manager in its own statement: the game loads it before the
     * stack arguments. */
    padManager = PAD_MANAGER_INSTANCE;
    padManagerStartVibration(padManager, this->side, mode, power0, power1, duration, priority);
}

/* The fighter's momentum: its velocity scaled by its mass (16.16); returns out. */
Vec3 *Fighter_getMomentum(Fighter *this, Vec3 *out) {
    s32 scale = this->mass;

    out->vx = ((s64)this->velocity.vx * scale) >> 16;
    out->vy = ((s64)this->velocity.vy * scale) >> 16;
    out->vz = ((s64)this->velocity.vz * scale) >> 16;
    return out;
}

/* Whether hits miss the fighter: knocked down or out, getting up, throwing, or in its invulnerable frames. */
s32 Fighter_isInvulnerable(Fighter *this) {
    s32 state = Fighter_getBodyState(this)->state;
    s32 attack = Fighter_getAttackState(this)->state;
    s32 result = 0;

    if (state == FIGHTER_STATE_GET_UP || state == FIGHTER_STATE_KNOCKED_DOWN || state == FIGHTER_STATE_KNOCKED_OUT
        || attack == FIGHTER_STATE_THROW || this->invulnerableFrames > 0) {
        result = 1;
    }
    return result;
}

/* Whether the fighter guards, standing or crouching. */
s32 Fighter_isGuarding(Fighter *this) {
    s32 state = Fighter_getBodyState(this)->state;

    return state >= FIGHTER_STATE_GUARD && state <= FIGHTER_STATE_CROUCH_GUARD;
}

/* Whether the fighter's guard stops hit: a standing guard unless bit 28 of hit is set, a crouching one unless bit
 * 27 is. The match depends on the early return for the states outside the guard range. */
s32 Fighter_blocks(Fighter *this, u32 hit) {
    s32 state = Fighter_getBodyState(this)->state;
    u32 bit;

    if (state < FIGHTER_STATE_GUARD || state > FIGHTER_STATE_CROUCH_GUARD) {
        return 0;
    }
    if (state == FIGHTER_STATE_GUARD) {
        bit = hit >> 28;
    } else if (state == FIGHTER_STATE_CROUCH_GUARD) {
        bit = hit >> 27;
    } else {
        return 0;
    }
    return !(bit & 1);
}

/* While an item's effect of kind 1 or 2 runs, scales the damage of hit by its power (in 1/256ths), keeping
 * the hit's flags. */
u32 Fighter_scaleDamage(Fighter *this, u32 hit) {
    if (this->itemEffect.kind == 1 || this->itemEffect.kind == 2) {
        /* The match depends on one variable for the count's steps (separate expressions take other
         * registers). */
        s32 damage = hit & HIT_DAMAGE_MASK;

        damage = (damage * this->itemEffect.power) >> 8;
        hit = damage | (hit & ~HIT_DAMAGE_MASK);
    }
    return hit;
}

/* percentages (-5, 0 or 5) by two indexes of 0 to 3 */
const s8 TYPE_MATCHUP_PERCENTS[4][4] = {
    { 0, 0, 0, 0 },
    { 0, 0, -5, 5 },
    { 0, 5, 0, -5 },
    { 0, -5, 5, 0 },
};

/* value with the percentage of hitType against fighterType added (TYPE_MATCHUP_PERCENTS). */
s32 applyTypeMatchup(s32 hitType, s32 fighterType, s32 value) {
    return value * (TYPE_MATCHUP_PERCENTS[hitType][fighterType] + 100) / 100;
}

/* Applies a hit (its word, the knockback and the stun) to the fighter: detaches the opponent, vibrates the pad, stops
 * the voice and scales the damage by the opponent's item effect and by the type matchup (applyTypeMatchup: the hit's
 * type, bits 24 and 25, against the params' type); types 1 to 3 also start the type effect for 60 frames. Adds the
 * knockback to the force and turns towards it, takes the params' defense/256 off the damage and, when it blocks
 * (Fighter_blocks), takes the knockback's vy back, gives the gauge of gaugeGains[14] and, for chip hits
 * (HIT_FLAG_CHIP), the damage (a quarter of it from 5 up), and pays the opponent the gauge of the move's reward (bits
 * 18 to 21). Else it gives the gauge of gaugeGains[13], sets hitFlashFrames to 10, pays a combo hit's (HIT_FLAG_COMBO)
 * whole reward scaled by the combo count, adds the stun and takes the damage, then hands the hit to the body and attack
 * states (slot 5). The match depends on the hit copied to one damage variable at the top (worked on in place) and the
 * force added through locals. */
void Fighter_takeHit(Fighter *this, u32 hit, Vec3 *velocity, s32 stun) {
    s32 damage = hit;
    Fighter *opponent = Fighter_getOpponent(this);
    u32 flags;
    s32 type;
    const FighterParams *params;
    MoveReward *reward;

    Fighter_detach(opponent);
    Fighter_vibratePad(this, 0, 0xFF, 0xFF, 10, 0);
    stopSound(this->voiceHandle);
    this->voiceHandle = 0;
    damage = Fighter_scaleDamage(opponent, damage);
    flags = damage & ~HIT_DAMAGE_MASK;
    damage &= HIT_DAMAGE_MASK;
    type = (flags >> HIT_TYPE_SHIFT) & 3;
    damage = applyTypeMatchup(type, (Fighter_getParams(this)->flags >> 8) & 3, damage);
    switch (type) {
    case 0:
        break;
    case 1:
        Fighter_startTypeEffect(this, 1, 60, 0);
        break;
    case 2:
        Fighter_startTypeEffect(this, 2, 60, 0);
        break;
    case 3:
        Fighter_startTypeEffect(this, 3, 60, 0);
        break;
    }
    {
        s32 x = this->force.vx, y = this->force.vy, z = this->force.vz;
        x += velocity->vx;
        y += velocity->vy;
        z += velocity->vz;
        this->force.vx = x;
        this->force.vy = y;
        this->force.vz = z;
    }
    if (velocity->vx != 0) {
        if (velocity->vx < 0) {
            Fighter_faceRight(this, 1);
        } else {
            Fighter_faceLeft(this, 1);
        }
    }
    params = Fighter_getParams(this);
    reward = &opponent->rewards[(flags >> HIT_MOVE_SHIFT) & 0xF];
    damage -= damage * params->defense / 256;
    if (Fighter_blocks(this, flags)) {
        this->force.vy -= velocity->vy;
        if (damage > 0 && (Fighter_canEvolve(this) || Fighter_isSingleForm(this))) {
            BattleSide_addGauge(this->battleSide, params->gaugeGains[14]);
        }
        if (flags & HIT_FLAG_CHIP) {
            if (damage >= 5) {
                damage /= 4;
            }
            BattleSide_takeDamage(this->battleSide, damage);
        }
        MoveReward_giveGauge(reward, opponent);
        return;
    }
    if (damage > 0 && (Fighter_canEvolve(this) || Fighter_isSingleForm(this))) {
        BattleSide_addGauge(this->battleSide, params->gaugeGains[13]);
    }
    this->hitFlashFrames = 10;
    if (flags & HIT_FLAG_COMBO) {
        MoveReward_scale(reward, Fighter_countComboHit(this));
        MoveReward_give(reward, opponent);
    }
    BattleSide_addStun(this->battleSide, stun);
    BattleSide_takeDamage(this->battleSide, damage);
    this->bodyState->vtable[5].func((u8 *)this->bodyState + this->bodyState->vtable[5].delta, flags);
    this->attackState->vtable[5].func((u8 *)this->attackState + this->attackState->vtable[5].delta, flags);
}

/* Asks for the win pose once the round ends. */
void Fighter_requestWinPose(Fighter *this) {
    this->pendingPose = FIGHTER_STATE_WIN_POSE;
}

/* Asks for the end pose once the round ends. */
void Fighter_requestEndPose(Fighter *this) {
    this->pendingPose = FIGHTER_STATE_END_POSE;
}

/* Puts the body in the held state (FighterStateHeld_init), with arg. */
void Fighter_hold(Fighter *this, s32 arg) {
    FighterStateHeld_init(this->bodyState, arg);
}

void func_80079298(void) {
}

/* The fighter's body state. */
FighterState *Fighter_getBodyState(Fighter *this) {
    return this->bodyState;
}

/* The fighter's attack state. */
FighterState *Fighter_getAttackState(Fighter *this) {
    return this->attackState;
}

/* The FIGHTER_STATE_* of the fighter's body (Fighter_getBodyState). */
s32 Fighter_getBodyStateId(Fighter *this) {
    return Fighter_getBodyState(this)->state;
}

/* The FIGHTER_STATE_* of the fighter's attack (Fighter_getAttackState). */
s32 Fighter_getAttackStateId(Fighter *this) {
    return Fighter_getAttackState(this)->state;
}

/* Clears what the hits added into the fighter's collider and returns it (Fight_checkHits hands it to
 * shapeListCollide). */
CollisionSphere *Fighter_resetCollider(Fighter *this) {
    this->collider.hitDamage = 0;
    this->collider.hitKind = 0;
    this->collider.hitKnockback.vx = 0;
    this->collider.hitKnockback.vy = 0;
    this->collider.hitKnockback.vz = 0;
    this->collider.hitKnockbackPad = 0;
    return &this->collider;
}

/* Stops the model's clip (Fighter_playActionClip with -1). */
void Fighter_stopActionClip(Fighter *this) {
    Fighter_playActionClip(this, -1, 0, 0, -1);
}

/* While the side has life left: ends both timed effects and asks the side to evolve (BattleSide_requestEvolution). */
void Fighter_requestEvolution(Fighter *this) {
    if (this->battleSide->life > 0) {
        Fighter_clearItemEffect(this);
        Fighter_clearTypeEffect(this);
        BattleSide_requestEvolution(this->battleSide);
    }
}

void Fighter_spawnEvolutionCutIn(Fighter *this);

/* Starts the evolution scene: moves the fighter to the fight's group that holds the fight while it is not empty
 * (Fight_addEvolutionEntity), makes the scene's entity (Fighter_spawnEvolutionCutIn) and points the camera at its side
 * (cameraFocus side + 1); returns whether that entity exists. */
s32 Fighter_beginEvolutionScene(Fighter *this) {
    listRemove(&this->entity.link);
    Fight_addEvolutionEntity(this->fight, &this->entity);
    Fighter_spawnEvolutionCutIn(this);
    this->fight->cameraFocus = this->side + 1;
    return getEntityByHandle(this->cutInHandle) != NULL;
}

/* Constructs, in place, the entity of class CUTIN_VTABLE for side (game_0g). */
Entity *CutIn_init(void *place, s32 side);

/* For the nine characters with a tamer (CHARACTER_TAMERS: 0, 2, 3, 11, 12 and 17 to 20): makes the evolution's
 * CutIn_init entity of its side, keeps its handle and plays the side's fighter sound. */
void Fighter_spawnEvolutionCutIn(Fighter *this) {
    Entity *entity;

    switch (this->character) {
    case 0:
    case 2:
    case 3:
    case 11:
    case 12:
    case 17:
    case 18:
    case 19:
    case 20:
        entity = CutIn_init(entityOperatorNew(0x40), this->side);
        this->cutInHandle = entityGetHandle(entity);
        entityAddSibling(&this->entity, entity);
        soundControlPlaySound(&SOUND_CONTROL, gameStateGetFighterSound(&GAME_STATE, this->side), 0);
        break;
    }
}

/* Ends the evolution scene: destroys the entity of 0x248, moves the fighter back to the fight's entities
 * (Fight_addEntity) and gives the camera back to both sides (cameraFocus 0). */
void Fighter_endEvolutionScene(Fighter *this) {
    destroyEntityByHandle(this->cutInHandle);
    this->cutInHandle = 0;
    listRemove(&this->entity.link);
    Fight_addEntity(this->fight, &this->entity);
    this->fight->cameraFocus = 0;
}

FighterState *FighterStateIntro_init(FighterState *this);

/* Puts the fighter where from is, reading from's three words before storing any (as vecCopy does). */
static inline void Fighter_copyPosition(Fighter *this, Fighter *from) {
    s32 x = from->position.vx;
    s32 y = from->position.vy;
    s32 z = from->position.vz;

    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
}

/* Sets the fighter's last position to from's position, read first as in Fighter_copyPosition. */
static inline void Fighter_copyLastPosition(Fighter *this, Fighter *from) {
    s32 x = from->position.vx;
    s32 y = from->position.vy;
    s32 z = from->position.vz;

    this->lastPosition.vx = x;
    this->lastPosition.vy = y;
    this->lastPosition.vz = z;
}

/* Turns the fighter the way from faces: rotation and targetRotation keep only from's y. */
static inline void Fighter_copyFacing(Fighter *this, Fighter *from) {
    s32 facing = from->rotation.vy;
    s32 targetFacing;

    this->rotation.vx = 0;
    this->rotation.vy = facing;
    this->rotation.vz = 0;
    targetFacing = from->targetRotation.vy;
    this->targetRotation.vx = 0;
    this->targetRotation.vy = targetFacing;
    this->targetRotation.vz = 0;
}

/* The fighter takes over from previous, the other form of its side (BattleSide_swapCharacter): it starts where
 * previous is, at rest, facing its way; it joins previous's entity group in its place and its model takes the
 * place of previous's in their group, both models hidden. previous is left in its idle states (ground, or intro
 * for an evolved form), detached from its opponent, its collider disabled (US: both colliders) and its voice
 * stopped. The match depends on each copy being an inline of its own (Fighter_copyPosition, ...), its words
 * read first. */
void Fighter_takeOverFrom(Fighter *this, Fighter *previous) {
    Model *previousModel;

    Fighter_copyPosition(this, previous);
    Fighter_copyLastPosition(this, previous);
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->velocityPad = 0;
    this->force.vx = 0;
    this->force.vy = 0;
    this->force.vz = 0;
    this->forcePad = 0;
    Fighter_copyFacing(this, previous);
    entityGroupAppend(func_8002BDF4(&previous->entity), &this->entity);
    listRemove(&previous->entity.link);
    previousModel = previous->model;
    listInsertAfter(&previousModel->group.object.link, &this->model->group.object.link);
    listRemove(&previousModel->group.object.link);
    this->model->group.object.hidden = 1;
    previousModel->group.object.hidden = 1;
    if (Fighter_canEvolve(previous)) {
        FighterStateGround_init(previous->bodyState, 1);
    } else {
        FighterStateIntro_init(previous->bodyState);
    }
    FighterAttackIdle_init(previous->attackState);
    Fighter_detach(previous);
    Fighter_detach(Fighter_getOpponent(previous));
    previous->comboResetFrames = 0;
    previous->comboHits = 0;
    previous->collider.flags.bits.disabled = 1;
#if !VERSION_JP
    this->collider.flags.bits.disabled = 1;
#endif
    stopSound(previous->voiceHandle);
    previous->voiceHandle = 0;
}

/* Starts clip (FIGHTER_CLIP_*) with the play count of the character's .loop file, keeping clip and blendFrames,
 * when Fighter_isActionClipDone allows it; a negative clip stops the model. */
void Fighter_setClip(Fighter *this, s32 clip, s32 blendFrames, s32 frame) {
    Model *model = this->model;

    if (clip < 0) {
        modelStartClip(model, -1, 0, 0, 0);
        return;
    }
    this->clip = clip;
    this->clipBlendFrames = blendFrames;
    if (Fighter_isActionClipDone(this)) {
        modelStartClip(model, clip, blendFrames, charaGetClipPlays(this->chara, clip), frame);
        modelSetLoopFrame(model, charaGetLoopFrame(this->chara, clip));
    }
}

/* Puts the model in the first pose of clip: starts it, runs the animation twice, then stops the model. */
void Fighter_poseAtClipStart(Fighter *this, s32 clip) {
    Model *model = this->model;
    s32 i;

    /* The match depends on counting down to 0 (an upward count is reversed into a bgez loop). */
    for (i = 2; i != 0; i--) {
        modelStartClip(model, clip, 0, 0, 0);
        modelUpdateAnimation(model);
    }
    modelStartClip(model, -1, 0, 0, 0);
}

/* Plays clip over the movement clip (a negative one stops the model); plays < 0 takes the count from the
 * character's .loop file. The match depends on the ternary: assigning plays loads it at the entry. */
void Fighter_playActionClip(Fighter *this, s32 clip, s32 blendFrames, s32 frame, s32 plays) {
    Model *model = this->model;

    if (clip < 0) {
        modelStartClip(model, -1, 0, 0, 0);
        return;
    }
    this->actionClip = clip;
    modelStartClip(model, clip, blendFrames, plays < 0 ? charaGetClipPlays(this->chara, clip) : plays, frame);
    modelSetLoopFrame(model, charaGetLoopFrame(this->chara, clip));
}

/* Whether the model has no clip of that number, or the character's .loop file plays it 0x1000 times or
 * more. */
s32 Fighter_lacksClip(Fighter *this, s32 clip) {
    s32 plays;

    if (animatorIsClipEmpty(&this->model->animator, clip)) {
        return 1;
    }
    /* The match depends on the s32 local: comparing the u16 itself gives an unsigned sltiu. */
    plays = charaGetClipPlays(this->chara, clip);
    return plays >= 0x1000;
}

/* Whether the model is stopped; once it is, the action clip is forgotten (-1). */
s32 Fighter_isModelStopped(Fighter *this) {
    s32 stopped = modelIsStopped(this->model);

    if (stopped && this->actionClip >= 0) {
        this->actionClip = -1;
    }
    return stopped;
}

/* Whether the model is done with the movement clip: stopped, no clip, or playing another. */
s32 Fighter_isClipDone(Fighter *this) {
    Model *model = this->model;

    if (modelIsStopped(model)) {
        return 1;
    }
    if (this->clip < 0) {
        return 1;
    }
    return modelGetClip(model) != this->clip;
}

/* Whether the model is done with the action clip: stopped, no clip, or playing another. */
s32 Fighter_isActionClipDone(Fighter *this) {
    Model *model = this->model;

    if (modelIsStopped(model)) {
        return 1;
    }
    if (this->actionClip < 0) {
        return 1;
    }
    return modelGetClip(model) != this->actionClip;
}

/* Freezes the fighter: sets a flag, adds 1 to its life, stops it (velocity and force), and resets its body state
 * (FighterStateGround_init with 1) and its attack state (FighterAttackIdle_init). */
void Fighter_freeze(Fighter *this) {
    this->flags.bits.frozen = 1;
    Fighter_addLife(this, 1);
    this->force.vx = 0;
    this->force.vy = 0;
    this->force.vz = 0;
    this->forcePad = 0;
    this->velocity.vx = 0;
    this->velocity.vy = 0;
    this->velocity.vz = 0;
    this->velocityPad = 0;
    FighterStateGround_init(this->bodyState, 1);
    FighterAttackIdle_init(this->attackState);
}

/* Locks the fighter's air control for this frame (FighterStateJump_steer, Fighter_takeSteeringLock). */
void Fighter_lockSteering(Fighter *this) {
    this->flags.bits.steeringLocked = 1;
}

/* Lets the attack be cancelled for this frame (Fighter_runAttack, past the attack's cancel frame). */
void Fighter_setCancelable(Fighter *this) {
    this->flags.bits.cancelable = 1;
}

/* Keeps circle from starting special 1 for `frames` frames. */
void Fighter_setSpecial1Cooldown(Fighter *this, s32 frames) {
    this->special1Cooldown = frames;
}

/* Keeps triangle from starting special 2 for `frames` frames. */
void Fighter_setSpecial2Cooldown(Fighter *this, s32 frames) {
    this->special2Cooldown = frames;
}

/* Keeps R1 from starting special 3 or the evolution for `frames` frames. */
void Fighter_setSpecial3Cooldown(Fighter *this, s32 frames) {
    this->special3Cooldown = frames;
}

/* Gives the fighter its faces. */
void Fighter_setFaceTable(Fighter *this, const FaceEntry *table) {
    this->faceTable = table;
}

/* Shows face `face` of the face table, unless it is the one already drawn (kept complemented once drawn). */
void Fighter_setFace(Fighter *this, s32 face) {
    s32 *current = &this->face;

    if (~*current != face) {
        *current = face;
    }
}

/* A step of the fighter's motion: keeps the position as the last one, adds force / mass to the velocity
 * (integrateForce), clears the force and moves the position by what integrateForce returns. */
void Fighter_move(Fighter *this) {
    Vec3 step;
    s32 x;
    s32 y;
    s32 z;

    this->lastPosition = this->position;
    integrateForce(&step, &this->velocity, &this->force, this->mass);
    this->force.vx = 0;
    this->force.vy = 0;
    this->force.vz = 0;
    this->forcePad = 0;
    /* The match depends on the position read into locals before the step is added (all loads first). */
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x += step.vx;
    y += step.vy;
    z += step.vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
}

/* Adds force / mass to the velocity (integrateForce), then clears the force. */
void Fighter_applyImpulse(Fighter *this) {
    Vec3 mid;

    integrateForce(&mid, &this->velocity, &this->force, this->mass);
    this->force.vx = 0;
    this->force.vy = 0;
    this->force.vz = 0;
    this->forcePad = 0;
}

/* Adds force / mass (divide16, 16.16) to velocity and sets move to the mean of the old and new velocity. The match
 * depends on the new velocity's z stored first and the sums with the old velocity kept in the locals. */
void integrateForce(Vec3 *move, Vec3 *velocity, Vec3 *force, s32 mass) {
    s32 ax = divide16(force->vx, mass);
    s32 ay = divide16(force->vy, mass);
    s32 az = divide16(force->vz, mass);
    s32 x = velocity->vx;
    s32 y = velocity->vy;
    s32 z = velocity->vz;
    s32 nx = x + ax;
    s32 ny = y + ay;
    s32 nz = z + az;

    velocity->vz = nz;
    x += nx;
    y += ny;
    z += nz;
    velocity->vx = nx;
    velocity->vy = ny;
    move->vx = x / 2;
    move->vy = y / 2;
    move->vz = z / 2;
}
/* distances added by Fighter_getOpponentInReach, by its index */
const s16 REACH_DISTANCES[] = { 0x28, 0x60, 0x80 };


/* NULL unless the other character (Fight_getOpponent) passes Fighter_isThrowable; else Fighter_findOpponentInCone with
 * AXIS_Z, the square of both characters' Fighter_getRadius plus REACH_DISTANCES[index], and 0x155. */
Fighter *Fighter_getOpponentInReach(Fighter *this, s32 index) {
    Fighter *other = Fight_getOpponent(this->fight, this);
    s32 distance;

    if (!Fighter_isThrowable(other)) {
        return 0;
    }
    distance = Fighter_getRadius(this) + Fighter_getRadius(other) + REACH_DISTANCES[index];
    return Fighter_findOpponentInCone(this, &AXIS_Z, distance * distance, 0x155);
}

/* Whether the fighter can be thrown: landed, and not Fighter_isInvulnerable. */
s32 Fighter_isThrowable(Fighter *this) {
    if (Fighter_isInvulnerable(this) != 0) {
        return 0;
    }
    return this->flags.bits.landed;
}

/* The fighter's radius: three quarters of its params' height. */
s32 Fighter_getRadius(Fighter *this) {
    s32 size = Fighter_getParams(this)->height;

    return size - size / 4;
}

/* The way the fighter faces: 1 (right) when its target rotation is FIGHTER_YAW_RIGHT, else -1. */
s32 Fighter_getFacing(Fighter *this) {
    s32 side = -1;

    if (this->targetRotation.vy == FIGHTER_YAW_RIGHT) {
        side = 1;
    }
    return side;
}

/* FighterState_getClip on the fighter's body state. */
s32 Fighter_getClip(Fighter *this) {
    return FighterState_getClip(this->bodyState);
}

/* transformGetWorld inlined: the parent's world times the local one, or the local one at the root. The match
 * depends on the parent being read through object and the rest through transform. */
static inline MATRIX *transformGetWorldInline(SceneObject *object) {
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


/* The other fighter, if it is in the cone of half-angle angle around axis (the fighter's model matrix turns it) and
 * no further than range (squared), else NULL. The match depends on the opponent worked out before the locals and on
 * the distance worked out through a pointer to it. */
Fighter *Fighter_findOpponentInCone(Fighter *this, const VECTOR *axis, s32 range, s32 angle) {
    Fighter *opponent = Fight_getOpponent(this->fight, this);
    VECTOR toOpponent;
    VECTOR direction;
    VECTOR *to = &toOpponent;
    s32 length;

    {
        s32 x = opponent->position.vx;
        s32 y = opponent->position.vy;
        s32 z = opponent->position.vz;

        x -= this->position.vx;
        y -= this->position.vy;
        z -= this->position.vz;
        toOpponent.vx = x;
        toOpponent.vy = y;
        toOpponent.vz = z;
    }
    length = vecGetLengthSquared16(to);
    if (length > range || length == 0) {
        return NULL;
    }
    vecNormalize(to, to);
    matrixRotateVec(transformGetWorldInline(&this->model->group.object), &direction, (VECTOR *)axis);
    if (getArcCos(vecDot12(&direction, &toOpponent)) > angle) {
        return NULL;
    }
    return opponent;
}

/* The model part of the highest of attack bits `parts`, or -1 when there is none. */
s32 Fighter_getPart(Fighter *this, s32 parts) {
    const s8 *map = Fighter_getPartMap(this);
    s32 zeros;

    if (parts == 0) {
        return -1;
    }
    gte_leadingZeros(parts, zeros);
    return map[31 - zeros];
}

/* The model part bits of attack bits `parts`: one bit per part, through the part map. */
s32 Fighter_getPartMask(Fighter *this, s32 parts) {
    const s8 *map = Fighter_getPartMap(this);
    s32 mask = 0;
    s32 zeros;
    s32 bit;

    while (parts != 0) {
        gte_leadingZeros(parts, zeros);
        bit = 31 - zeros;
        mask |= 1 << map[bit];
        parts ^= 1 << bit;
    }
    return mask;
}

/* Adds the model parts of attack bits `parts` (Fighter_getPartMask) to the parts that hit. */
void Fighter_addAttackParts(Fighter *this, s32 parts) {
    this->attackParts |= Fighter_getPartMask(this, parts);
}

/* Makes the model parts of attack bits `parts` (Fighter_getPartMask) the parts that hit. */
void Fighter_setAttackParts(Fighter *this, s32 parts) {
    this->attackParts = Fighter_getPartMask(this, parts);
}

/* The hits of the fighter's combo (Fighter_countComboHit counts them). */
s32 Fighter_getComboHits(Fighter *this) {
    return this->comboHits;
}

/* Counts a hit of the fighter's combo; returns the new count. */
s32 Fighter_countComboHit(Fighter *this) {
    return ++this->comboHits;
}

/* With on, starts the 5 frames after which the combo count resets (unless they run already); else stops them. */
void Fighter_startComboReset(Fighter *this, s32 on) {
    if (on) {
        if (this->comboResetFrames <= 0) {
            this->comboResetFrames = 5;
        }
    } else {
        this->comboResetFrames = 0;
    }
}

s32 getWallSide(Vec3 *point, s32 dy, s32 width);

/* Pushes two overlapping fighters apart (unless either is invulnerable): when their distance on x/y is under the sum of
 * their Fighter_getRadius radii, each moves half the overlap along the normalized direction between them (x only, at
 * least sum if it is too steep; away from a's velocity when they are at the same point), except a side whose wall
 * (getWallSide) blocks it; then Fighter_keepOutOfWalls for both. The match depends on the direction subtracted in
 * locals, the side results reused for the pushes and the moves applied on all three axes, each in its own block. */
void pushFightersApart(Fighter *a, Fighter *b) {
    Vec3 posA;
    Vec3 posB;
    VECTOR diff;
    Vec3 moveA;
    Vec3 moveB;
    s32 sum;
    s32 len;
    s32 sideA;
    s32 sideB;

    if (Fighter_isInvulnerable(a) || Fighter_isInvulnerable(b)) {
        return;
    }
    Fighter_getPosition(a, &posA);
    Fighter_getPosition(b, &posB);
    {
        s32 bx = posB.vx, by = posB.vy, ax = posA.vx, ay = posA.vy;
        diff.vz = 0;
        bx -= ax;
        by -= ay;
        diff.vx = bx;
        diff.vy = by;
    }
    sum = Fighter_getRadius(a) + Fighter_getRadius(b);
    len = vecGetLength(&diff);
    if (len >= sum) {
        return;
    }
    if (len == 0) {
        VectorNormal(&diff, (VECTOR *)&a->velocity);
        diff.vx = -diff.vx;
        diff.vy = -diff.vy;
    } else {
        VectorNormal(&diff, &diff);
        if (abs(diff.vx) < sum / 3) {
            diff.vx = sum;
        }
    }
    sideA = getWallSide(&posA, -0x33, Fighter_getParams(a)->height);
    sideB = getWallSide(&posB, -0x33, Fighter_getParams(b)->height);
    len = (sum - len) / 2;
    if (diff.vx > 0) {
        sideA = sideA < 0 ? 0 : len;
        sideB = sideB > 0 ? 0 : len;
    } else {
        sideA = sideA > 0 ? 0 : len;
        sideB = sideB < 0 ? 0 : len;
    }
    moveA = *(Vec3 *)&diff;
    moveB = *(Vec3 *)&diff;
    moveA.vx = moveA.vx * sideA / 4096;
    moveA.vy = 0;
    moveB.vx = moveB.vx * sideB / 4096;
    moveB.vy = 0;
    {
        s32 bx = posB.vx, by = posB.vy, bz = posB.vz;
        bx += moveB.vx;
        by += moveB.vy;
        bz += moveB.vz;
        posB.vx = bx;
        posB.vy = by;
        posB.vz = bz;
    }
    {
        s32 ax = posA.vx, ay = posA.vy, az = posA.vz;
        ax -= moveA.vx;
        ay -= moveA.vy;
        az -= moveA.vz;
        posA.vx = ax;
        posA.vy = ay;
        posA.vz = az;
    }
    Fighter_setPosition(a, &posA);
    Fighter_setPosition(b, &posB);
    Fighter_keepOutOfWalls(a);
    Fighter_keepOutOfWalls(b);
}

/* Tests castMapRay toward point (raised by dy) from both sides, a third more than width away: -1 for the left
 * one only, 1 for the right one only, else 0. */
s32 getWallSide(Vec3 *point, s32 dy, s32 width) {
    Vec3 left;
    Vec3 center;
    Vec3 right;
    s32 reach = width + width / 3;
    s32 side = 0;

    center.vx = point->vx;
    center.vz = point->vz;
    center.vy = point->vy + dy;
    left.vx = center.vx - reach;
    left.vy = center.vy;
    left.vz = center.vz;
    right.vx = center.vx + reach;
    right.vy = center.vy;
    right.vz = center.vz;
    if (castMapRay(&left, &center)) {
        side = -1;
    }
    if (castMapRay(&right, &center)) {
        side++;
    }
    return side;
}

#if VERSION_US
/* Lets the fighter fall through the floor for 8 frames (dropThroughFrames; the JP build stores it in
 * FighterStateGround_drop itself). */
void Fighter_startDropThrough(Fighter *this) {
    this->dropThroughFrames = 8;
}
#endif

/* Writes the model's node `node` moved by offset (matrixTransformVec of its world matrix) to out and returns it. It
 * inlines transformGetWorld. */
VECTOR *Fighter_getNodePosition(Fighter *this, VECTOR *out, s32 node, const VECTOR *offset) {
    MATRIX *world = transformGetWorldInline(&this->model->parts[node]->mesh.object);

    matrixTransformVec(world, out, offset);
    return out;
}

/* Writes the point halfway between the model's nodes node0 and node1 (each moved by its offset,
 * Fighter_getNodePosition) to out and returns it. */
VECTOR *Fighter_getNodesMidpoint(Fighter *this, VECTOR *out, s32 node0, VECTOR *offset0, s32 node1, VECTOR *offset1) {
    VECTOR first;

    Fighter_getNodePosition(this, &first, node0, offset0);
    Fighter_getNodePosition(this, out, node1, offset1);
    out->vx = (out->vx + first.vx) / 2;
    out->vy = (out->vy + first.vy) / 2;
    out->vz = (out->vz + first.vz) / 2;
    return out;
}

/* Writes the top of the fighter (its position raised by its params' height) to out and returns it. */
Vec3 *Fighter_getTopPosition(Fighter *this, Vec3 *out) {
    Fighter_getPosition(this, out);
    out->vy -= Fighter_getParams(this)->height;
    return out;
}

/* Writes the opponent's position, in whole units, to out and returns it. */
Vec3 *Fighter_getOpponentPosition(Fighter *this, Vec3 *out) {
    return Fighter_getPosition(Fighter_getOpponent(this), out);
}

/* As Fighter_getOpponentPosition, through Fighter_getTopPosition. */
Vec3 *Fighter_getOpponentTopPosition(Fighter *this, Vec3 *out) {
    return Fighter_getTopPosition(Fighter_getOpponent(this), out);
}

/* With a count above 0 (at most 8), spawns a dust cloud (ParticleSpray_init, kind 6, color 0xFFFFFF) at the
 * fighter's position, moving 14 * dir the way it faces and 6 up, and hands it to Fighter_addEntity. */
void Fighter_spawnDust(Fighter *this, s32 dir, s32 arg2, s32 count) {
    if (count > 0) {
        Vec3 position;
        Vec3 velocity;
        s32 speed;
        Entity *child;

        if (count > 8) {
            count = 8;
        }
        /* The match depends on speed: scaling dir itself reorders the parameter copies. */
        speed = dir * Fighter_getFacing(this);
        Fighter_getPosition(this, &position);
        velocity.vx = speed * 14;
        velocity.vy = -6;
        velocity.vz = 0;
        child = allocEntityMemory(0x48);
        if (child != NULL) {
            ParticleSpray_init(entityOperatorNewAt(0x48, child), 6, &position, &velocity, arg2, count, 0xFFFFFF);
        }
        Fighter_addEntity(this, child);
    }
}

Vec3 *Fighter_getContactPoint(Fighter *this, Vec3 *out);

/* Spawns a hit spark (HitSpark_init, color 0x808080) of size between the two fighters (Fighter_getContactPoint), and
 * hands it to Fighter_addEntity. */
void Fighter_spawnHitSpark(Fighter *this, s32 size) {
    Vec3 position;
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        HitSpark_init(entityOperatorNewAt(0x48, child), Fighter_getContactPoint(this, &position), &ZERO_VECTOR, size,
                      0x808080);
    }
    Fighter_addEntity(this, child);
}

/* Spawns a guard flash (vtable GUARD_FLASH_VTABLE on Particle_initById with frame 8, no velocity, the size given, color
 * 0xA0A0A0) between the two fighters (Fighter_getContactPoint), and hands it to Fighter_addEntity. */
void Fighter_spawnGuardFlash(Fighter *this, s32 size) {
    Vec3 position;
    Entity *entity;
    Entity *child = allocEntityMemory(0x58);

    if (child != NULL) {
        entity = entityOperatorNewAt(0x58, child);
        Particle_initById((Particle *)entity, 8, (VECTOR *)Fighter_getContactPoint(this, &position), &ZERO_VECTOR,
                      size, 0xA0A0A0, 0);
        entity->vtable = &GUARD_FLASH_VTABLE.entries;
    }
    Fighter_addEntity(this, child);
}

/* Writes the point a quarter of the way from the opponent's top (Fighter_getOpponentTopPosition) toward this fighter's
 * (Fighter_getTopPosition), in x and y, to out and returns it: where their hit lands. */
Vec3 *Fighter_getContactPoint(Fighter *this, Vec3 *out) {
    Vec3 own;

    Fighter_getTopPosition(this, &own);
    Fighter_getOpponentTopPosition(this, out);
    out->vx += (own.vx - out->vx) / 4;
    out->vy += (own.vy - out->vy) / 4;
    return out;
}

/* Spawns a guard flash (size 0x60) when the opponent guards, else a hit spark (size 0x100). */
void Fighter_spawnContactEffect(Fighter *this) {
    if (Fighter_isGuarding(Fighter_getOpponent(this))) {
        Fighter_spawnGuardFlash(this, 0x60);
    } else {
        Fighter_spawnHitSpark(this, 0x100);
    }
}

/* Draws the fighter's face once it changes (then marks it drawn by complementing it): a frame buffer copy
 * (DR_MOVE) for each of its moves, 0x100 lower in both rectangle and position for side 1's VRAM half. */
void Fighter_draw(Fighter *this, Camera *camera) {
    s32 *face = &this->face;
    const FaceEntry *table = this->faceTable;
    const FaceEntry *entry;
    const FaceMove *item;
    const FaceMove *end;
    s32 index;
    s16 dy; /* The match depends on its type: a frame buffer coordinate, as RECT's (s32 swaps the add) */
    u_long *ot;

    if (table == NULL) {
        return;
    }
    index = *face;
    if (index < 0) {
        return;
    }
    entry = &table[index];
    *face = ~index;
    item = entry->moves;
    end = item + entry->count;
    dy = (this->side != 0) << 8;
    ot = camera->ot.firstDrawn;
    while (item != end) {
        RECT rect = *item->rect;
        const RECT *position;

        rect.y += dy;
        position = item->position;
        item++;
        AddPrim(ot, allocDrMove(&rect, position->x, position->y + dy));
    }
}

/* Works the boxes of every part of the fighter's model out of the parts' corners (boxSetCorners), the ones whose bit
 * is in attackParts into the attack boxes too. */
void Fighter_updateBoxes(Fighter *this) {
    Box *body = (Box *)this->bodyBoxes;
    Box *attack = (Box *)this->attackBoxes;
    ListNode *children = &this->model->group.children;
    u32 parts = this->attackParts;
    ListNode *node = children->next;

    while (node != children) {
        VECTOR points[8];
        SVECTOR *corners = meshGetCorners((Mesh *)node);
        MATRIX *world = transformGetWorldInline(&((Mesh *)node)->object);

        node = node->next;
        matrixTransformSvecs(world, points, corners, 8);
        boxSetCorners(body, points, world);
        body++;
        if (parts & 1) {
            boxSetCorners(attack, points, world);
            attack++;
        }
        parts >>= 1;
    }
    this->bodyBoxCount = body - (Box *)this->bodyBoxes;
    this->attackBoxCount = attack - (Box *)this->attackBoxes;
}

/* The boxes of the fighter's model parts (Box[], Fighter_updateBoxes). */
s32 Fighter_getBodyBoxes(Fighter *this) {
    return this->bodyBoxes;
}

/* How many body boxes there are. */
s32 Fighter_getBodyBoxCount(Fighter *this) {
    return this->bodyBoxCount;
}

/* The boxes of the model parts that hit now (Box[]). */
s32 Fighter_getAttackBoxes(Fighter *this) {
    return this->attackBoxes;
}

/* How many attack boxes there are. */
s32 Fighter_getAttackBoxCount(Fighter *this) {
    return this->attackBoxCount;
}

/* Adds a collision shape to its side's list of the fight (Fight_addSide0Shape / Fight_addSide1Shape). node is
 * passed on untouched in $a1. */
void Fighter_addShape(Fighter *this, ListNode *node) {
    switch (this->side) {
    case 0:
        Fight_addSide0Shape(this->fight, node);
        break;
    case 1:
        Fight_addSide1Shape(this->fight, node);
        break;
    }
}

/* Adds entity, if there is one, to the fight's entities.
 * It returns nothing: Wormmon_guard puts a constant in $v0 right after calling it,
 * which a call with a value would keep it from. */
void Fighter_addEntity(Fighter *this, Entity *entity) {
    Fight_addEntity(this->fight, entity);
}

void Fighter_attachToPart(Fighter *this, MeshPart *part, u32 handle);

/* Attaches the fighter to part `index` of holder's model (Fighter_attachToPart): holder holds it. */
void Fighter_attachTo(Fighter *this, Fighter *holder, s32 index) {
    MeshPart *part = holder->model->parts[index];

    Fighter_attachToPart(this, part, entityGetHandle(&holder->entity));
}

/* Unless the model is already attached, attaches its transform to part's (to none when part is NULL) and
 * keeps the holder's handle and entity. */
void Fighter_attachToPart(Fighter *this, MeshPart *part, u32 handle) {
    if (this->holderHandle == 0) {
        transformAttach(&this->model->group.object.transform, part != NULL ? &part->mesh.object.transform : NULL);
        this->holderHandle = handle;
        this->holder = getEntityByHandle(handle);
    }
}


/* Undoes Fighter_attachToPart: detaches the model and takes its local translation (x, y, in 1/256ths, z 0) as the
 * position, then calls Fighter_keepOutOfWalls. */
void Fighter_detach(Fighter *this) {
    Model *model;
    s32 y;

    if (this->holderHandle != 0) {
        this->holderHandle = 0;
        this->holder = NULL;
        transformDetach(&this->model->group.object.transform);
        model = this->model;
        this->position.vx = model->group.object.transform.local.m.t[0] << 8;
        /* The match depends on y: the game reads it before it clears vz. */
        y = model->group.object.transform.local.m.t[1];
        this->position.vz = 0;
        this->position.vy = y << 8;
        Fighter_keepOutOfWalls(this);
    }
}

/* Whether the fighter flinches, on the ground or in the air. */
s32 Fighter_isFlinching(Fighter *this) {
    s32 state = Fighter_getBodyState(this)->state;

    return state >= FIGHTER_STATE_FLINCH && state <= FIGHTER_STATE_AIR_FLINCH;
}

/* Whether the fighter attacks with nothing (attack state FIGHTER_STATE_IDLE, as FighterState_isAttackIdle). */
s32 Fighter_isAttackIdle(Fighter *this) {
    return this->attackState->state == FIGHTER_STATE_IDLE;
}

/* The fighter's opponent (Fight_getOpponent). */
Fighter *Fighter_getOpponent(Fighter *this) {
    return Fight_getOpponent(this->fight, this);
}

/* The getUp slot: on its first frame, plays the get-up clip. */
void Fighter_getUp(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_setClip(this, FIGHTER_CLIP_GET_UP, 2, 0);
    }
}

/* The walkLeft slot: on its first frame, plays the walk clip, faces left and raises dust; then speeds toward
 * the params' walk speed, leftward. */
void Fighter_walkLeft(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_setClip(this, FIGHTER_CLIP_WALK, 4, 0);
        Fighter_faceLeft(this, 0);
        Fighter_spawnDust(this, -1, 0x60, Fighter_canEvolve(this) ? 2 : 3);
    }
    Fighter_accelerateTo(this, -Fighter_getParams(this)->walkSpeed);
}

/* The walkRight slot: on its first frame, plays the walk clip, faces right and raises dust; then speeds toward
 * the params' walk speed, rightward. */
void Fighter_walkRight(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_setClip(this, FIGHTER_CLIP_WALK, 4, 0);
        Fighter_faceRight(this, 0);
        Fighter_spawnDust(this, -1, 0x60, Fighter_canEvolve(this) ? 2 : 3);
    }
    Fighter_accelerateTo(this, Fighter_getParams(this)->walkSpeed);
}

/* Which side of the fighter getWallSide finds blocked (-1 left, 1 right, 0 none); the JP release
 * does not test it, so there it is always 0. */
static inline s32 dashBlockedSide(Fighter *this) {
#if VERSION_JP
    return 0;
#else
    Vec3 position;

    Fighter_getPosition(this, &position);
    return getWallSide(&position, -0x33, Fighter_getParams(this)->height);
#endif
}

/* The dashLeft slot: on its first frame, plays the dash clip, pushes left by the params' dash speed (times the
 * mass, 16.16) unless the left side is blocked, faces left and raises dust; every frame sets flags.bits.dashing. */
void Fighter_dashLeft(Fighter *this, s32 frame) {
    if (frame == 0) {
        s32 delta;

        Fighter_setClip(this, FIGHTER_CLIP_DASH, 1, 0);
        if (dashBlockedSide(this) >= 0) {
            delta = ((s64)Fighter_getParams(this)->dashSpeed * this->mass) >> 16;
            this->force.vx -= delta;
        }
        Fighter_faceLeft(this, 0);
        Fighter_spawnDust(this, -1, 0x60, Fighter_canEvolve(this) ? 3 : 4);
    }
    this->flags.bits.dashing = 1;
}

/* The dashRight slot: on its first frame, plays the dash clip, pushes right by the params' dash speed (times the mass,
 * 16.16) unless the right side is blocked, faces right and raises dust; every frame sets flags.bits.dashing. */
void Fighter_dashRight(Fighter *this, s32 frame) {
    if (frame == 0) {
        s32 delta;

        Fighter_setClip(this, FIGHTER_CLIP_DASH, 1, 0);
        if (dashBlockedSide(this) <= 0) {
            /* The match depends on delta: as one expression, the sum takes unk3B4's register. */
            delta = ((s64)Fighter_getParams(this)->dashSpeed * this->mass) >> 16;
            this->force.vx += delta;
        }
        Fighter_faceRight(this, 0);
        Fighter_spawnDust(this, -1, 0x60, Fighter_canEvolve(this) ? 3 : 4);
    }
    this->flags.bits.dashing = 1;
}

/* The jump slot: pushes up by the params' jump speed (times the mass, 16.16) from a standstill, plays the jump
 * clip, raises dust on both sides when on the ground, and keeps the x speed within 1.5 walk speeds. */
void Fighter_jump(Fighter *this) {
    s32 value = Fighter_getParams(this)->jumpSpeed;
    s32 scale = this->mass;

    this->force.vy = ((s64)-value * scale) >> 16;
    this->velocity.vy = 0;
    Fighter_setClip(this, FIGHTER_CLIP_JUMP, 1, 0);
    if (Fighter_isOnGround(this)) {
        s32 count = Fighter_canEvolve(this) ? 2 : 3;

        Fighter_spawnDust(this, 1, 0x60, count);
        Fighter_spawnDust(this, -1, 0x60, count);
    }
    value = Fighter_getParams(this)->walkSpeed;
    value += Fighter_getParams(this)->walkSpeed / 2;
    if (value < this->velocity.vx) {
        this->velocity.vx = value;
    } else if (this->velocity.vx < -value) {
        this->velocity.vx = -value;
    }
}

/* The crouch slot: plays the crouch clip. */
void Fighter_crouch(Fighter *this) {
    Fighter_setClip(this, FIGHTER_CLIP_CROUCH, 2, 0);
}

/* The guard slot: on its first frame, plays the guard clip. */
void Fighter_guard(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_setClip(this, FIGHTER_CLIP_GUARD, 3, 0);
    }
}

/* The crouchGuard slot: on its first frame, plays the crouching guard clip. */
void Fighter_crouchGuard(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_setClip(this, FIGHTER_CLIP_CROUCH_GUARD, 3, 0);
    }
}

struct DizzyRing *DizzyRing_init(struct DizzyRing *this, Fighter *fighter);

/* The buttons that count as mashing out of a dizzy spell: the directions, L1, R1 and the four face buttons. */
#define DIZZY_MASH_BUTTONS                                                                                       \
    (PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT | PADL1 | PADR1 | PADRup | PADRright | PADRdown | PADRleft)

/* The dizzy slot: on its first frame, spawns the ring of stars over the head (DizzyRing_init) and plays the dizzy
 * clip; every frame, each button mashed this frame runs the model's animation one more step. */
void Fighter_dizzy(Fighter *this, s32 frame) {
    Entity *child;
    u16 steps;

    if (frame == 0) {
        child = allocEntityMemory(0xE4);
        if (child != NULL) {
            DizzyRing_init(entityOperatorNewAt(0xE4, child), this);
        }
        Fighter_addEntity(this, child);
        Fighter_setClip(this, FIGHTER_CLIP_DIZZY, 6, 0);
    }
    /* One step per button mashed: a 16-bit population count of the presses. */
    steps = InputHistory_getPressed(Fight_getInput(this->fight, this->side)) & DIZZY_MASH_BUTTONS;
    steps = steps - ((steps >> 1) & 0x5555);
    steps = ((steps >> 2) & 0x3333) + (steps & 0x3333);
    steps = (steps + (steps >> 4)) & 0x0F0F;
    steps = (steps >> 8) + (steps & 0xFF);
    while (steps--) {
        modelUpdateAnimation(this->model);
    }
}

/* The flinch slot: on its first frame, plays the flinch clip. */
void Fighter_flinch(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_setClip(this, FIGHTER_CLIP_FLINCH, 1, 0);
    }
}

/* The airFlinch slot: plays the air flinch clip. */
void Fighter_airFlinch(Fighter *this) {
    Fighter_setClip(this, FIGHTER_CLIP_AIR_FLINCH, 1, 0);
}

/* the first of the two voices of a character's attacks, by CHARACTER_* */
const s16 FIGHTER_ATTACK_VOICES[] = {
    0x75, 0x7D, 0x83, 0x89, 0x90, 0x98, 0xA1, 0xAA,
    0xB1, 0xB9, 0xC1, 0xC7, 0xCD, 0xD6, 0xDD, 0xE5,
    0xED, 0xF3, 0xF9, 0xFD, 0x103, 0x10B, 0x114, 0x11D,
};


/* Runs attack's frame: at frame 0 one of the character's two attack voices, the hit the attack lands, the lunge (scaled
 * by the mass, x by the facing) added to the force, the knockback (x by the facing) and, on the ground, dust for a
 * strong lunge; after it, the drag (velocity.vx * drag >> 12) added to the force. The parts hit in the active frames,
 * and after the cancel frame the next attack may chain (Fighter_setCancelable). The match depends on the voice summed
 * in a local, the lunge's x product kept in an s64, the knockback's x stored last and the drag taken into a local. */
void Fighter_runAttack(Fighter *this, s32 frame, const Attack *attack, s32 kind) {
    s32 damage = attack->hitDamage;
    const s32 *lunge = &attack->lungeX;
    Vec3 *force;
    s64 lungeX;
    s32 voice;
    s32 knockbackX;
    s32 drag;

    if (frame == 0) {
        voice = mersenneTwisterGenerate(&RANDOM) & 1;
        voice += FIGHTER_ATTACK_VOICES[this->character];
        Fighter_playVoice(this, voice);
        this->hitDamage = damage;
        this->hitKind = kind;
        lungeX = (s64)attack->lungeX * this->mass >> 16;
        this->force.vx += (s32)lungeX * Fighter_getFacing(this);
        force = &this->force;
        this->force.vy -= (s64)lunge[1] * this->mass >> 16;
        knockbackX = attack->knockbackX * Fighter_getFacing(this);
        this->hitKnockback.vy = -attack->knockbackY;
        this->hitKnockback.vz = 0;
        this->hitKnockback.vx = knockbackX;
        if (Fighter_isOnGround(this)) {
            s32 length = vecGetLength((VECTOR *)force);

            if (length >= 0x100) {
                Fighter_spawnDust(this, -1, 0x60, length / 5460);
            }
        }
    } else {
        drag = (s64)this->velocity.vx * lunge[2] >> 12;
        this->force.vx += drag;
    }
    if (frame >= attack->firstActiveFrame && frame <= attack->lastActiveFrame) {
        Fighter_setAttackParts(this, attack->parts);
    } else {
        this->attackParts = 0;
    }
    if (frame > lunge[3]) {
        Fighter_setCancelable(this);
    }
}

/* The attack1 slot: plays the attack 1 clip on its first frame, then runs the params' attack 1. */
void Fighter_attack1(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_ATTACK1, 0, 0, -1);
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[0], 1);
}

/* The attack2 slot: on its first frame, plays the attack 2 clip and stops; then runs the params' attack 2. */
void Fighter_attack2(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_ATTACK2, 0, 0, -1);
        Fighter_accelerateTo(this, 0);
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[1], 1);
}

/* The attack3 slot: on its first frame, plays the attack 3 clip and halves the x speed; then runs the params'
 * attack 3. */
void Fighter_attack3(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_ATTACK3, 0, 0, -1);
        this->velocity.vx -= this->velocity.vx / 2;
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[2], 2);
}

/* The upAttack slot: on its first frame, plays the up attack clip and stops; then runs the params' up
 * attack. */
void Fighter_upAttack(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_UP_ATTACK, 0, 0, -1);
        Fighter_accelerateTo(this, 0);
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[4], 1);
}

/* The dashAttack slot: on its first frame, stops the movement clip, plays the dash attack clip and stops along
 * x; then runs the params' dash attack. */
void Fighter_dashAttack(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    if (frame == 0) {
        Fighter_setClip(this, -1, 0, 0);
        Fighter_playActionClip(this, FIGHTER_CLIP_DASH_ATTACK, 2, 0, -1);
        this->velocity.vx = 0;
        this->force.vx = 0;
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[3], 2);
}

/* The crouchAttack slot: plays the crouch attack clip on its first frame, then runs the params' crouch
 * attack. */
void Fighter_crouchAttack(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_CROUCH_ATTACK, 0, 0, -1);
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[5], 1);
}

/* The throw slot: plays the throw clip on its first frame. */
void Fighter_throw(Fighter *this, s32 frame) {
    Fighter_lockSteering(this);
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_THROW, 0, 0, -1);
    }
}

/* The special1 slot: plays the special 1 clip on its first frame (the fighters override it). */
void Fighter_special1(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL1, 0, 0, -1);
    }
}

/* The special2 slot: plays the special 2 clip on its first frame (the fighters override it). */
void Fighter_special2(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL2, 0, 0, -1);
    }
}

/* The special3 slot: plays the special 3 clip on its first frame (the fighters override it). */
void Fighter_special3(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_SPECIAL3, 0, 0, -1);
    }
}

/* The airSpecial3 slot: plays the air special 3 clip on its first frame (the fighters override it). */
void Fighter_airSpecial3(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL3, 2, 0, -1);
    }
}

/* The airAttack slot: plays the air attack clip on its first frame, then runs the params' air attack. */
void Fighter_airAttack(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_ATTACK, 2, 0, -1);
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[8], 1);
}

/* The airUpAttack slot: on its first frame, plays the air up attack clip and stops falling; then runs the
 * params' air up attack. */
void Fighter_airUpAttack(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_UP_ATTACK, 2, 0, -1);
        this->velocity.vy = 0;
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[6], 1);
}

/* The airSideAttack slot: on its first frame, plays the params' air side clip and stops; then runs the params'
 * air side attack. */
void Fighter_airSideAttack(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, Fighter_getParams(this)->airSideClip, 2, 0, -1);
        this->force.vx = 0;
        this->velocity.vx = 0;
        this->velocity.vy = 0;
        this->velocity.vz = 0;
        this->velocityPad = 0;
    }
    Fighter_runAttack(this, frame, &Fighter_getParams(this)->attacks[7], 1);
}

/* The airSpecial1 slot: plays the air special 1 clip on its first frame (the fighters override it). */
void Fighter_airSpecial1(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL1, 2, 0, -1);
    }
}

/* The airSpecial2 slot: plays the air special 2 clip on its first frame (the fighters override it). */
void Fighter_airSpecial2(Fighter *this, s32 frame) {
    if (frame == 0) {
        Fighter_playActionClip(this, FIGHTER_CLIP_AIR_SPECIAL2, 2, 0, -1);
    }
}

s32 Fighter_blocks(Fighter *this, u32 hit);

/* g++'s new of the guard flash (GUARD_FLASH_VTABLE, 0x58 bytes: Particle_initById with frame 8, no velocity,
 * size 0x60, color 0xA0A0A0) at the contact (the translation of the matrix of the box met): NULL when the allocation
 * fails. */
static inline Entity *newGuardFlash(MATRIX *contact) {
    Entity *child = allocEntityMemory(0x58);

    if (child != NULL) {
        Particle *flash = entityOperatorNewAt(0x58, child);

        Particle_initById(flash, 8, (VECTOR *)contact->t, &ZERO_VECTOR, 0x60, 0xA0A0A0, 0);
        flash->entity.vtable = &GUARD_FLASH_VTABLE.entries;
    }
    return child;
}

/* g++'s new of a hit spark (HitSpark_init, 0x48 bytes) at the contact with velocity: NULL when the allocation
 * fails. */
static inline Entity *newHitSpark(MATRIX *contact, Vec3 *velocity) {
    Entity *child = allocEntityMemory(0x48);

    if (child != NULL) {
        HitSpark_init(entityOperatorNewAt(0x48, child), (Vec3 *)contact->t, (VECTOR *)velocity, 0xC0, 0x808080);
    }
    return child;
}

/* The hitOpponent slot (the fight calls it when this fighter's attack box meets other, with a copy of that box's
 * matrix): lands the pending hit of the attack on other (Fighter_takeHit, with its knockback and kind), spawns at the
 * matrix's translation a guard flash when other blocks it (Fighter_blocks), else a hit spark, and clears the pending
 * hit. */
void Fighter_hitOpponent(Fighter *this, Fighter *other, MATRIX *contact) {
    if (this->hitDamage != 0) {
        Vec3 *velocity = &this->hitKnockback;

        Fighter_takeHit(other, this->hitDamage, velocity, this->hitKind);
        /* The match depends on the two news as inlines (a ternary of their results). */
        Fighter_addEntity(this, Fighter_blocks(other, this->hitDamage) ? newGuardFlash(contact)
                                                                       : newHitSpark(contact, velocity));
        this->hitKnockback.vx = 0;
        this->hitKnockback.vy = 0;
        this->hitKnockback.vz = 0;
        this->hitKnockbackPad = 0;
        this->hitDamage = 0;
        this->hitKind = 0;
    }
}

/* Constructs a hit of owner's: its damage, its kind, then its knockback.
 * The match depends on reading the vector's three words before storing any, as vecCopy does. */
Hit *Hit_init(Hit *this, struct Fighter *owner, s32 damage, Vec3 *knockback, s32 kind) {
    s32 x, y, z;

    this->vtable = HIT_VTABLE;
    this->owner = owner;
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

/* Sets the hit's damage and kind. */
void Hit_set(Hit *this, s32 damage, s32 kind) {
    this->damage = damage;
    this->kind = kind;
}

/* Sets the hit's knockback, reading all three components before writing any. */
void Hit_setKnockback(Hit *this, VECTOR *knockback) {
    s32 x, y, z;

    x = knockback->vx;
    y = knockback->vy;
    z = knockback->vz;
    this->knockback.vx = x;
    this->knockback.vy = y;
    this->knockback.vz = z;
}

/* Hit's first method (its part touched sum's): adds its damage (saturating at HIT_DAMAGE_MASK), its kind and
 * its knockback into the target's collider sum, whose flags it replaces with its own. */
void Hit_apply(Hit *this, CollisionSphere *sum) {
    u32 flags = this->damage & ~HIT_DAMAGE_MASK;
    /* The match depends on starting count with this object's part, then adding
     * sum's: count then lives in $a3 */
    s32 count = this->damage & HIT_DAMAGE_MASK;
    s32 x, y, z;

    count += sum->hitDamage & HIT_DAMAGE_MASK;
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

/* TrackedHit's first method: Hit_apply with sum, then sets bit 0 of the flags when sum's entity is a fighter
 * and bit 1 when it is a fighter's object (entityGetKind). */
void TrackedHit_apply(TrackedHit *this, CollisionSphere *sum) {
    Entity *target;

    Hit_apply(&this->base, sum);
    target = sum->entity;
    if (target != NULL) {
        if (entityGetKind(target) == ENTITY_KIND_FIGHTER) {
            this->flags |= 1;
        }
        if (entityGetKind(target) == ENTITY_KIND_FIGHTER_OBJECT) {
            this->flags |= 2;
        }
    }
}

/* Whether the hit struck a fighter. */
s32 TrackedHit_hitFighter(TrackedHit *this) {
    return this->flags & 1;
}

/* Whether the hit struck a fighter's object; no caller found. */
s32 TrackedHit_hitFighterObject(TrackedHit *this) {
    return (this->flags >> 1) & 1;
}

/* Constructs a TrackedHit on Hit_init's (the same arguments) with nothing struck yet. */
TrackedHit *TrackedHit_init(TrackedHit *this, Fighter *owner, s32 damage, Vec3 *knockback, s32 kind) {
    Hit_init(&this->base, owner, damage, knockback, kind);
    this->base.vtable = TRACKED_HIT_VTABLE;
    this->flags &= ~1;
    this->flags &= ~2;
    return this;
}

/* Constructs a move's pay with nothing to pay. */
MoveReward *MoveReward_init(MoveReward *this) {
    this->score = 0;
    this->gauge = 0;
    return this;
}

/* Sets the score and the evolution gauge the move pays. */
void MoveReward_set(MoveReward *this, u16 score, u16 gauge) {
    this->score = score;
    this->gauge = gauge;
}

/* Multiplies the score by scale and grows the gauge by (scale - 1) percent of itself (the combo bonus). */
MoveReward *MoveReward_scale(MoveReward *this, s32 scale) {
    this->score *= scale;
    this->gauge += this->gauge * (scale - 1) / 100;
    return this;
}

/* Pays the score to fighter (Fighter_addScore) and the gauge with MoveReward_giveGauge, then clears the score. */
void MoveReward_give(MoveReward *this, Fighter *fighter) {
    Fighter_addScore(fighter, this->score);
    MoveReward_giveGauge(this, fighter);
    this->score = 0;
}

/* Pays the gauge to fighter (Fighter_addGauge) when it can evolve (Fighter_canEvolve or Fighter_isSingleForm), then
 * clears it. */
void MoveReward_giveGauge(MoveReward *this, Fighter *fighter) {
    if (Fighter_canEvolve(fighter) || Fighter_isSingleForm(fighter)) {
        Fighter_addGauge(fighter, this->gauge);
    }
    this->gauge = 0;
}

const VtableEntry CONTROLLER_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, func_8003DF08),
    VTABLE_ENTRY(0, func_8003DF08),
    VTABLE_END,
};

/* Constructs the controller of side (its side object). */
Controller *Controller_init(Controller *this, BattleSide *side) {
    this->vtable = CONTROLLER_VTABLE;
    this->side = side;
    return this;
}

/* Controller's destructor. */
void Controller_destroy(Controller *this, s32 flags) {
    this->vtable = CONTROLLER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* The buttons the controller presses this frame: its virtual method at 8 (pure in Controller) for the side's
 * current fighter. */
s32 Controller_getButtons(Controller *this) {
    VtableEntryS32 *entry = (VtableEntryS32 *)&this->vtable[1];

    return entry->func((u8 *)this + entry->delta, this->side->current);
}

void Fighter_endMove(void) {
}

void Fighter_intro(void) {
}

/* The destructor of the class of virtual table HIT_VTABLE: CollisionOwner's, inlined. */
void Hit_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* The destructor of the class of virtual table TRACKED_HIT_VTABLE: CollisionOwner's, inlined. */
void TrackedHit_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

const VtableEntry TRACKED_HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, TrackedHit_apply),
    VTABLE_ENTRY(0, TrackedHit_destroy),
    VTABLE_END,
};

const VtableEntry HIT_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, Hit_apply),
    VTABLE_ENTRY(0, Hit_destroy),
    VTABLE_END,
};

const FighterVtableData FIGHTER_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            VTABLE_ENTRY(0, Fighter_tick),
            VTABLE_ENTRY(0, Fighter_draw),
            VTABLE_ENTRY(0, Fighter_destroy),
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
        VTABLE_ENTRY(0, Fighter_attack1),
        VTABLE_ENTRY(0, Fighter_attack2),
        VTABLE_ENTRY(0, Fighter_attack3),
        VTABLE_ENTRY(0, Fighter_upAttack),
        VTABLE_ENTRY(0, Fighter_dashAttack),
        VTABLE_ENTRY(0, Fighter_crouchAttack),
        VTABLE_ENTRY(0, Fighter_throw),
        VTABLE_ENTRY(0, Fighter_special1),
        VTABLE_ENTRY(0, Fighter_special2),
        VTABLE_ENTRY(0, Fighter_special3),
        VTABLE_ENTRY(0, Fighter_airSpecial3),
        VTABLE_ENTRY(0, Fighter_airAttack),
        VTABLE_ENTRY(0, Fighter_airUpAttack),
        VTABLE_ENTRY(0, Fighter_airSideAttack),
        VTABLE_ENTRY(0, Fighter_airSpecial1),
        VTABLE_ENTRY(0, Fighter_airSpecial2),
    },
    VTABLE_END,
};
