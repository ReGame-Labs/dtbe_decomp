/* The character and stage selection (the task "Character Select", charasel.tim and mapsel.tim). Built as C++:
 * the task has g++'s destructor and virtual table, and CharacterSelectTask_drawGrid passes its DVECTOR by value
 * through one stack copy per call, g++'s argument temporary (C passes the variable itself). */

#include "common.h"
#include "gte.h"
#include <stdio.h>
#include <libetc.h>
#include "engine/cd/file_load.h"
#include "engine/debug/system_menu.h"
#include "engine/game/game_state.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/display.h"
#include "engine/gfx/fade.h"
#include "engine/gfx/prim/alloc_dr_area.h"
#include "engine/gfx/prim/alloc_poly_f4.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"

/* Pair with chara_select.h's #pragma interface so g++ emits the virtual
 * table here, before the static const tables. */
#pragma implementation
#include "title/chara_select.h"
#include "title/title_classes.h"
#include "psyq.h"

/* CharacterSelectTask.step */
#define CHARACTER_SELECT_STEP_ENTER 0
#define CHARACTER_SELECT_STEP_PICK 1
#define CHARACTER_SELECT_STEP_ARENA_EXIT 2
#define CHARACTER_SELECT_STEP_RUN_EXIT 3
#define CHARACTER_SELECT_STEP_RUN_LOAD 4
#define CHARACTER_SELECT_STEP_RUN_SHOW 5
#define CHARACTER_SELECT_STEP_ARENA_LOAD 6
#define CHARACTER_SELECT_STEP_ARENA 7
#define CHARACTER_SELECT_STEP_FADE_SONGS 8
#define CHARACTER_SELECT_STEP_FADE_OUT 9
#define CHARACTER_SELECT_STEP_END 10

/* CharacterSelectTask.arenaStep (CharacterSelectTask_drawArena) */
#define ARENA_STEP_INIT 0
#define ARENA_STEP_SLIDE_IN 1
#define ARENA_STEP_OPEN_PICTURE 2
#define ARENA_STEP_PICK 3
#define ARENA_STEP_CONFIRMED 4
#define ARENA_STEP_ZOOM_INIT 5
#define ARENA_STEP_ZOOM_OUT 6
#define ARENA_STEP_FADE_PICTURE 7
#define ARENA_STEP_BLACK_OUT 8
#define ARENA_STEP_END 9

/* The character grid in cell order. D_80064C44 is the character field of
 * the first cell. */
static const GridCell GRID_CELLS[CHARACTER_COUNT] = {
    /* Specials */
    { 1, 0, CHARACTER_GOKUMON, CHARACTER_GOKUMON, -1, 22, 0 },
    { 1, 0, CHARACTER_BLACKWARGREYMON, CHARACTER_BLACKWARGREYMON, -1, 23, 0 },
    { 1, 0, CHARACTER_OMEGAMON, CHARACTER_OMEGAMON, 9, 10, 0 },
    { 0, 0, CHARACTER_IMPMON, CHARACTER_BEELZEBUMON, -1, 7, 0 },
    { 0, 0, CHARACTER_BEELZEBUMON, CHARACTER_BEELZEBUMON, -1, 8, 0 },
    { 1, 0, CHARACTER_IMPERIALDRAMON_PALADIN_MODE, CHARACTER_IMPERIALDRAMON_PALADIN_MODE, 10, 6, 0 },
    /* Rookies */
    { 0, 0, CHARACTER_GABUMON, CHARACTER_METALGARURUMON, 1, 2, 0 },
    { 0, 0, CHARACTER_AGUMON, CHARACTER_WARGREYMON, 0, 0, 0 },
    { 0, 0, CHARACTER_PATAMON, CHARACTER_SERAPHIMON, 2, 11, 0 },
    { 0, 0, CHARACTER_TERRIERMON, CHARACTER_SAINTGARGOMON, 7, 18, 0 },
    { 0, 0, CHARACTER_GUILMON, CHARACTER_DUKEMON, 6, 3, 0 },
    { 0, 0, CHARACTER_RENAMON, CHARACTER_SAKUYAMON, 8, 12, 0 },
    { 0, 0, CHARACTER_WORMMON, CHARACTER_STINGMON, 5, 20, 0 },
    { 0, 0, CHARACTER_V_MON, CHARACTER_IMPERIALDRAMON, 4, 19, 0 },
    { 0, 0, CHARACTER_TAILMON, CHARACTER_HOLYDRAMON, 3, 17, 0 },
    /* Evolutions */
    { 0, 0, CHARACTER_METALGARURUMON, CHARACTER_METALGARURUMON, 1, 9, 0 },
    { 0, 0, CHARACTER_WARGREYMON, CHARACTER_WARGREYMON, 0, 21, 0 },
    { 0, 0, CHARACTER_SERAPHIMON, CHARACTER_SERAPHIMON, 2, 15, 0 },
    { 0, 0, CHARACTER_SAINTGARGOMON, CHARACTER_SAINTGARGOMON, 7, 14, 0 },
    { 0, 0, CHARACTER_DUKEMON, CHARACTER_DUKEMON, 6, 1, 0 },
    { 0, 0, CHARACTER_SAKUYAMON, CHARACTER_SAKUYAMON, 8, 13, 0 },
    { 0, 0, CHARACTER_STINGMON, CHARACTER_STINGMON, 5, 16, 0 },
    { 0, 0, CHARACTER_IMPERIALDRAMON, CHARACTER_IMPERIALDRAMON, 10, 5, 0 },
    { 0, 0, CHARACTER_HOLYDRAMON, CHARACTER_HOLYDRAMON, 3, 4, 0 },
};

/* The cell to place the cursor on for each character. */
static const s32 CHARACTER_CELLS[CHARACTER_COUNT] = {
    7, 19, 6, 10, 23, 22, 5, 3, 4, 15, 2, 8,
    11, 20, 18, 17, 21, 14, 9, 13, 12, 16, 0, 1,
};

EXTERN_C_BEGIN
void CharacterSelectTask_pickCharacter(CharacterSelectSide *side, CharacterSelectTask *task);
void CharacterSelectTask_pickGauge(CharacterSelectSide *side, CharacterSelectTask *task);
void uploadTimAt(u32 *tims, const RECT *places, s32 index);
void uploadSidePictures(u32 *file, s32 character, s32 tamer, s32 side);
void uploadRunPictures(u32 *file, s32 character, s32 tamer);
s32 CharacterSelectTask_isTamerPictureWide(CharacterSelectTask *task, s32 side);
void CharacterSelectTask_loadTamerVoice(CharacterSelectTask *task, s32 side, s32 tamer);
void CharacterSelectTask_stepEnter(CharacterSelectTask *task);
void CharacterSelectTask_stepPick(CharacterSelectTask *task);
void CharacterSelectTask_tickHostVoice(CharacterSelectTask *task);
s32 CharacterSelectTask_isBackedOut(CharacterSelectTask *task);
s32 CharacterSelectTask_checkChallenger(CharacterSelectTask *task);
void CharacterSelectTask_joinSide(CharacterSelectTask *task, s32 character, s32 side);
void CharacterSelectTask_pickCharacters(CharacterSelectTask *task);
void CharacterSelectTask_pickVersus(CharacterSelectTask *task);
void CharacterSelectTask_storePicks(CharacterSelectTask *task);
void CharacterSelectTask_stepRunExit(CharacterSelectTask *task);
void CharacterSelectTask_loadRunPictures(CharacterSelectTask *task);
void CharacterSelectTask_waitConfirm(CharacterSelectTask *task);
void CharacterSelectTask_stepArenaExit(CharacterSelectTask *task);
void CharacterSelectTask_loadArenaPictures(CharacterSelectTask *task);
void CharacterSelectTask_stepArena(CharacterSelectTask *task);
void CharacterSelectTask_startFadeOut(CharacterSelectTask *task);
void CharacterSelectTask_stepFadeOut(CharacterSelectTask *task);
void CharacterSelectTask_storeArena(CharacterSelectTask *task);
void CharacterSelectTask_draw(CharacterSelectTask *task, s32 arg);
void getCellPosition(DVECTOR *pos, s32 x, s32 y, s32 cell);
void drawGridBackdrop(u_long *ot, s32 x, s32 y);
void drawScrollingStrip(u_long *ot, s32 x, s32 y, s32 frame);
void drawSelectSideStrips(u_long *ot, s32 frame);
/* scrolls drawSingleFightSideStrips' strips, 0 to 0x9F (.bss: a static, which g++ leaves out of .data) */
static s32 SINGLE_FIGHT_STRIP_SCROLL;
void drawSingleFightSideStrips(u_long *ot, s32 frame);
void drawCharacterPortrait(u_long *ot, s32 x, s32 y, s32 index, s32 side);
void drawLeftPlateShade(u_long *ot, s32 x, s32 y);
void drawRightPlateShade(u_long *ot, s32 x, s32 y);
void drawLeftCellInfo(u_long *ot, s32 index, s32 frame);
void drawRightCellInfo(u_long *ot, s32 index, s32 frame);
void drawGaugeFromRight(u_long *ot, DVECTOR pos, s32 level);
void drawGaugeFromLeft(u_long *ot, DVECTOR pos, s32 level);
void CharacterSelectTask_drawGrid(CharacterSelectTask *task, u_long *ot, s32 x, s32 y, s32 cell0, s32 cell1,
                                  s32 frame);
void drawSelectBackground(CharacterSelectTask *task, u_long *ot);
void func_8006F274(u_long *ot, s32 x, s32 y, s32 rookie);
void func_8006F31C(u_long *ot, s32 x, s32 y, s32 rookie);
void CharacterSelectTask_drawArena(CharacterSelectTask *task, u_long *ot);
void CharacterSelectTask_pickArena(CharacterSelectTask *task);
void func_8006FE5C(struct Unk8006FE5C *object, Camera *camera);
/* Draws sprite `sprite` of SELECT_SPRITES's table at pos in ot: mirrored left to right as a POLY_FT4 when
 * poly is set, else as a SPRT (with its own DR_TPAGE). */
void drawSelectSprite(u_long *ot, DVECTOR *pos, s32 sprite, s32 poly);
void drawSelectSpriteShaded(u_long *ot, DVECTOR *pos, s32 sprite, s32 shade, s32 poly);
u32 getTriangularSum(s32 count);
EXTERN_C_END

extern const VECTOR CHARACTER_SELECT_CAMERA_UP;
extern const VECTOR CHARACTER_SELECT_CAMERA_TARGET;
extern const VECTOR CHARACTER_SELECT_CAMERA_EYE;
extern const char PATH_CHARASEL_TIM[20];
extern s32 EVOLVED_ROW_PICKABLE;

/* The task's name in the scheduler. */
extern const char STR_CHARACTER_SELECT[20] = "Character Select";

/* Set up the screen, host and sounds, then restore the arena and characters for this mode.
 * The grid is indexed by cell, while the unlock bits are indexed by character. The match depends on
 * keeping the transform pointers across the allocation and on the local grid pointer in the sides loop. */
CharacterSelectTask::CharacterSelectTask(SystemContext *context, s32 selectFlags)
    : Task(0x2000, (char *)STR_CHARACTER_SELECT) {
    Display *display;
    PadManager *pads;
    u32 *file;
    Vec3 *position;
    Vec3 *rotation;
    s32 i;
    s32 cell;
    u32 pickable;

    cameraInit(&this->camera, 0xC);
    entityGroupInit(&this->entities);
    soundControlUnloadSeps(&SOUND_CONTROL);
    soundControlUnloadVabs(&SOUND_CONTROL);
    soundControlLoadSound(&SOUND_CONTROL, 0x8002, 1);
    soundControlLoadSound(&SOUND_CONTROL, 0x8007, 1);
    cameraReset(&this->camera);
    matrixInitLookAt(&this->view, (VECTOR *)&CHARACTER_SELECT_CAMERA_EYE,
                     (VECTOR *)&CHARACTER_SELECT_CAMERA_TARGET, (VECTOR *)&CHARACTER_SELECT_CAMERA_UP);
    cameraSetView(&this->camera, &this->view);
    display = CURRENT_DISPLAY;
    displaySetSize(display, 0x140, 0xF0);
    displaySetVsyncMode(display, 0);
    displaySetClearColor(display, 0, 0, 0);
    displayDisable(display, DISPLAY_NO_DRAW_SYNC);
    displayDisable(display, DISPLAY_DITHER);
    pads = PAD_MANAGER_INSTANCE;
    resetPads(pads);
    padManagerSetRepeat(pads, 0x10, 4);

    position = &this->position;
    rotation = &this->rotation;
    this->position.vx = 0;
    this->position.vy = 0;
    this->position.vz = -0x380;
    this->rotation.vx = 0;
    this->rotation.vy = 0x800;
    this->rotation.vz = 0;
    this->chara = (TitleChara *)NEW_ENTITY_OF(TitleChara, TitleChara_init, &this->camera, position, rotation);
    if (this->chara != NULL) {
        entityGroupAppend(&this->entities, (Entity *)this->chara);
    }
    this->chara->interruptible = 1;

    file = (u32 *)loadFile((char *)PATH_CHARASEL_TIM);
    uploadTims(file);
    mainHeapFree(file);
    soundControlLoadSound(&SOUND_CONTROL, 0x5C, 1);
    soundControlLoadSound(&SOUND_CONTROL, 0x17, 1);
    soundControlLoadSound(&SOUND_CONTROL, 0x23, 1);

    this->backedOut = 0;
    this->challengerJoined = 0;
    this->step = CHARACTER_SELECT_STEP_ENTER;
    this->selectFlags = selectFlags;
    this->exitTime = 0;
    this->unk98 = 0;
    this->fade = 0;
    this->frame = 0;
    this->tamerVoiceSound = 0;
    this->sound = 0;

    if (GAME_STATE.singleFight == 0) {
        this->arena = GAME_STATE.arena;
    } else if (!(this->selectFlags & SELECT_BONUS)) {
        this->arena = GAME_STATE.lastVersusArena;
    } else {
        this->arena = GAME_STATE.lastBonusArena;
    }
    if (!(this->selectFlags & SELECT_BONUS)) {
        if (this->arena >= ARENA_FIGHT_COUNT) {
            this->arena = 0;
        }
    } else {
        /* Advance past locked bonus games, wrapping at the last one. */
        for (s32 attempt = 0; attempt < BONUS_GAME_COUNT; attempt++) {
            if (GAME_STATE.save.bonusGamesUnlocked & ARENA_BIT(this->arena)) {
                break;
            }
            this->arena++;
            if (this->arena >= ARENA_BONUS + BONUS_GAME_COUNT) {
                this->arena = ARENA_BONUS;
            }
        }
    }

    if (GAME_STATE.singleFight == 0) {
        this->characters[0] = CHARACTER_AGUMON;
        this->characters[1] = CHARACTER_V_MON;
        if (GAME_STATE.challenge != 0) {
            s32 side = GAME_STATE.challengerSide ^ 1;
            this->characters[side] = GAME_STATE.fighters[side].character;
        }
    } else {
        this->characters[0] = GAME_STATE.lastCharacters[0];
        this->characters[1] = GAME_STATE.lastCharacters[1];
    }
    this->tamers[0] = GAME_STATE.fighters[0].tamer;
    this->tamers[1] = GAME_STATE.fighters[1].tamer;

    EVOLVED_ROW_PICKABLE = 0;
    pickable = gameStateGetPickableCharacters(&GAME_STATE);
    for (i = 0; i < CHARACTER_COUNT; i++) {
        if (pickable & CHARACTER_BIT(i)) {
            cell = CHARACTER_CELLS[i];
            this->pickable[cell] = 1;
            if (cell >= 0xF) {
                EVOLVED_ROW_PICKABLE = 1;
            }
        } else {
            this->pickable[CHARACTER_CELLS[i]] = 0;
        }
    }
    if (GAME_STATE.singleFight == 0) {
        for (i = 0xF; i < CHARACTER_COUNT; i++) {
            this->pickable[i] = 0;
        }
    }

    for (i = 0; i < FIGHTER_COUNT; i++) {
        GridCell *grid = (GridCell *)GRID_CELLS;

        this->sides[i].index = i;
        this->sides[i].entry = &grid[CHARACTER_CELLS[this->characters[i]]];
        this->sides[i].pickFlash = 0;
        this->sides[i].gaugeFlash = 0;
        this->sides[i].cell = CHARACTER_CELLS[this->characters[i]];
        this->sides[i].cellFrame = 0;
        this->sides[i].tamer = 0;
    }
    this->sides[0].picked = (this->selectFlags & (SELECT_SIDE_0 | SELECT_COMPUTER_0)) == 0;
    this->sides[0].gaugePicked = (this->selectFlags & (SELECT_SIDE_0 | SELECT_COMPUTER_0)) == 0;
    this->sides[1].picked = (this->selectFlags & (SELECT_SIDE_1 | SELECT_COMPUTER_1)) == 0;
    this->sides[1].gaugePicked = (this->selectFlags & (SELECT_SIDE_1 | SELECT_COMPUTER_1)) == 0;
    this->sides[0].computer = (this->selectFlags >> 4) & 1;
    this->sides[1].computer = (this->selectFlags >> 5) & 1;
    this->sides[0].gauge = GAME_STATE.fighters[0].versusGauge;
    this->sides[1].gauge = GAME_STATE.fighters[1].versusGauge;
    this->sides[0].gaugeSlide = 0xE;
    this->sides[1].gaugeSlide = 0xE;
    soundControlPlaySound(&SOUND_CONTROL, 0x8002, 0);
}

extern const VECTOR CHARACTER_SELECT_CAMERA_UP = { 0, ONE, 0, ONE };
extern const VECTOR CHARACTER_SELECT_CAMERA_TARGET = { 0, 0, 0, ONE };
extern const VECTOR CHARACTER_SELECT_CAMERA_EYE = { 0, 0, -0xA00, ONE };

/* The character selection screen's textures. */
extern const char PATH_CHARASEL_TIM[20] = "title/charasel.tim";

/* The character select's destructor: turns dithering back on, deletes the host, leaves the scene's result
 * for the sequencer (-1 when a side backed out, else CHARACTER_SELECT_CHALLENGE when a player joined in, 0
 * otherwise), unloads the sounds and destroys the entities and the camera; g++ then destroys the Task. */
CharacterSelectTask::~CharacterSelectTask() {
    s32 result;

    displayEnable(CURRENT_DISPLAY, DISPLAY_DITHER);
    entityDelete(&this->chara->entity);
    /* The match depends on the result set, then overridden: a ternary branches around the second load. */
    result = this->challengerJoined != 0;
    if (this->backedOut) {
        result = -1;
    }
    SYSTEM_CONTEXT.sceneResult = result;
    soundControlUnloadVabs(&SOUND_CONTROL);
    soundControlUnloadSeps(&SOUND_CONTROL);
    entityGroupDestroy(&this->entities, DESTROY_BASES);
    cameraDestroy(&this->camera, DESTROY_BASES);
}

/* The cells reached by moving left, right, up and down from each cell. */
extern const s32 CELL_NEIGHBORS[CHARACTER_COUNT][4] = {
    { 5, 1, 15, 6 }, { 0, 2, 16, 7 }, { 1, 3, 17, 8 },
    { 2, 4, 21, 12 }, { 3, 5, 22, 13 }, { 4, 0, 23, 14 },
    { 14, 7, 0, 15 }, { 6, 8, 1, 16 }, { 7, 9, 2, 17 },
    { 8, 10, 18, 18 }, { 9, 11, 19, 19 }, { 10, 12, 20, 20 },
    { 11, 13, 3, 21 }, { 12, 14, 4, 22 }, { 13, 6, 5, 23 },
    { 23, 16, 6, 0 }, { 15, 17, 7, 1 }, { 16, 18, 8, 2 },
    { 17, 19, 9, 9 }, { 18, 20, 10, 10 }, { 19, 21, 11, 11 },
    { 20, 22, 12, 3 }, { 21, 23, 13, 4 }, { 22, 15, 14, 5 },
};

/* The pair of cells that conflict with each pick. A character without a
 * partner has its own cell in both slots. */
extern const s32 CELL_PAIRS[CHARACTER_COUNT][2] = {
    { 0, 0 }, { 1, 1 }, { 2, 2 },
    { 3, 4 }, { 3, 4 }, { 5, 5 },
    { 6, 15 }, { 7, 16 }, { 8, 17 },
    { 9, 18 }, { 10, 19 }, { 11, 20 },
    { 12, 21 }, { 13, 22 }, { 14, 23 },
    { 6, 15 }, { 7, 16 }, { 8, 17 },
    { 9, 18 }, { 10, 19 }, { 11, 20 },
    { 12, 21 }, { 13, 22 }, { 14, 23 },
};

/* The host's refusal line: sound 0x1E in the JP release, 0x1C in the US. */
#if VERSION_JP
#define SOUND_REFUSE_LINE 0x1E
#else
#define SOUND_REFUSE_LINE 0x1C
#endif

/* The character pick: a picked side unpicks with cancel; else the cursor moves through CELL_NEIGHBORS and
 * confirm picks the cell when task->pickable[cell] is 1 and it does not clash with the other side's pick (the
 * pair of CELL_PAIRS the cell belongs to, unless Select is held). A pick plays the confirm, the model's clip 9
 * and the host's line; a refused pick plays the refusal and the host's refusal line. */
void CharacterSelectTask_pickCharacter(CharacterSelectSide *side, CharacterSelectTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;
    s32 pad = side->index;
    u32 held;
    u32 pressed;
    u32 repeated;
    s32 cell;

    if (side->computer) {
        pad ^= 1;
    }
    held = padManagerGetHeld(pads, pad);
    pressed = padManagerGetPressed(pads, pad);
    repeated = padManagerGetRepeated(pads, pad);
    if (side->picked) {
        if (pressed & PAD_CANCEL) {
            side->picked = 0;
            side->gaugePicked = 0;
            side->tamer = 0;
            soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_BACK, 0);
        }
        return;
    }
    cell = side->cell;
    if (repeated & PAD_LEFT) {
        side->cell = CELL_NEIGHBORS[side->cell][0];
    }
    if (repeated & PAD_RIGHT) {
        side->cell = CELL_NEIGHBORS[side->cell][1];
    }
    if (repeated & PAD_UP) {
        side->cell = CELL_NEIGHBORS[side->cell][2];
    }
    if (repeated & PAD_DOWN) {
        side->cell = CELL_NEIGHBORS[side->cell][3];
    }
    if (cell != side->cell) {
        side->cellFrame = 0;
        soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_CURSOR, 0);
    }
    if (pressed & PAD_CONFIRM) {
        s32 allowed = 1;
        s32 conflict = 0;
        s32 pairs[CHARACTER_COUNT][2];
        s32 pickable;

        memcpy(pairs, CELL_PAIRS, sizeof(pairs));
        if (pairs[side->cell][0] == task->sides[side->index ^ 1].cell ||
            pairs[side->cell][1] == task->sides[side->index ^ 1].cell) {
            conflict = 1;
        }
        if (conflict && (held & PADselect)) {
            conflict = 0;
        }
        if (GAME_STATE.singleFight != 0 ||
            (task->selectFlags & (SELECT_SIDE_0 | SELECT_SIDE_1)) == (SELECT_SIDE_0 | SELECT_SIDE_1)) {
            if (task->sides[side->index ^ 1].picked != 0 && conflict != 0) {
                allowed = 0;
            }
        } else if (GAME_STATE.challenge != 0 && conflict != 0) {
            allowed = 0;
        }
        pickable = task->pickable[side->cell];
        if (pickable == 1 && allowed != 0) {
            soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_CONFIRM, 0);
            side->picked = pickable;
            if (EVOLVED_ROW_PICKABLE != 0) {
                side->tamer = (held & (PADL1 | PADR1)) != 0;
            }
            side->pickFlash = 0x7F;
            TitleChara_setAction(task->chara, 9);
            side->justPicked = pickable;
        } else {
            soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_REFUSE, 0);
            if (TitleChara_getAction(task->chara) != 0xA) {
                TitleChara_setAction(task->chara, 0xA);
                if (isSoundPlaying(task->sound) == 1) {
                    stopSound(task->sound);
                }
                task->sound = soundControlPlaySound(&SOUND_CONTROL, SOUND_REFUSE_LINE, 0);
            }
        }
        task->voiceStep = 3;
    }
}

/* A side's versus gauge pick: left/right move the gauge 0 to VERSUS_GAUGE_MAX (toward the screen's middle is up), confirm picks
 * it and cancel goes back (to the character pick when the gauge is not picked yet). */
void CharacterSelectTask_pickGauge(CharacterSelectSide *side, CharacterSelectTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;
    s32 pad = side->index;
    u32 pressed;
    u32 repeated;
    s32 gauge;

    if (side->computer) {
        pad ^= 1;
    }
    pressed = padManagerGetPressed(pads, pad);
    repeated = padManagerGetRepeated(pads, pad);
    if (side->gaugePicked) {
        if (pressed & PAD_CANCEL) {
            side->gaugePicked = 0;
            soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_BACK, 0);
        }
        return;
    }
    if (pressed & PAD_CANCEL) {
        side->picked = 0;
        soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_BACK, 0);
        return;
    }
    gauge = side->gauge;
    if (side->index == 0) {
        if (repeated & PADLleft) {
            if (++side->gauge > VERSUS_GAUGE_MAX) {
                side->gauge = VERSUS_GAUGE_MAX;
            }
        }
        if (repeated & PADLright) {
            if (--side->gauge < 0) {
                side->gauge = 0;
            }
        }
    } else {
        if (repeated & PADLright) {
            if (++side->gauge > VERSUS_GAUGE_MAX) {
                side->gauge = VERSUS_GAUGE_MAX;
            }
        }
        if (repeated & PADLleft) {
            if (--side->gauge < 0) {
                side->gauge = 0;
            }
        }
    }
    if (gauge != side->gauge) {
        soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_CURSOR, 0);
    }
    if (pressed & PAD_CONFIRM) {
        soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_CONFIRM, 0);
        side->gaugePicked = 1;
        side->gaugeFlash = 0x7F;
        TitleChara_setAction(task->chara, 9);
        side->justPicked = 1;
    }
}

/* Loads TIM number index of the run tims into VRAM, its image at places[0] and its CLUT at places[1]
 * instead of the TIM's own rects. */
void uploadTimAt(u32 *tims, const RECT *places, s32 index) {
    TIM_IMAGE image;

    OpenTIM((u_long *)findTim(tims, index));
    if (ReadTIM(&image) != NULL) {
        if (image.paddr != NULL) {
            LoadImage2((RECT *)&places[0], image.paddr);
        }
        if (image.caddr != NULL) {
            LoadImage2((RECT *)&places[1], image.caddr);
        }
    }
}

/* What the character select knows of a character's tamers (CHARACTER_TAMERS, by character). */
typedef struct CharacterTamers {
    /* 0x00 */ s32 rookie;     /* its l/r TIM has the rookie's picture first */
    /* 0x04 */ s32 tamerPair;  /* its tamer picture is the wide one (two tamers) */
    /* 0x08 */ s32 tamerCount; /* 0 to 2: the tamer pictures in its TIM (2: picked with L1/R1) */
    /* 0x0C */ s32 voices[2][2]; /* by tamer: the first voice line and how many */
} CharacterTamers;

/* The pictures and voice lines for each character. D_80064E88 is the first
 * character's tamerCount. */
static const CharacterTamers CHARACTER_TAMERS[CHARACTER_COUNT] = {
    { 1, 0, 2, { { 0x1ED, 5 }, { 0x198, 5 } } },
    { 0, 0, 1, { { 0x24C, 4 }, { 0, 0 } } },
    { 1, 0, 2, { { 0x1FC, 5 }, { 0x1A6, 5 } } },
    { 1, 0, 1, { { 0x247, 5 }, { 0, 0 } } },
    { 0, 0, 2, { { 0x21F, 5 }, { 0x1C9, 5 } } },
    { 0, 0, 1, { { 0x22E, 5 }, { 0, 0 } } },
    { 0, 1, 1, { { 0x280, 7 }, { 0, 0 } } },
    { 1, 0, 0, { { 0, 0 }, { 0, 0 } } },
    { 0, 0, 0, { { 0, 0 }, { 0, 0 } } },
    { 0, 0, 2, { { 0x201, 5 }, { 0x1AB, 5 } } },
    { 0, 1, 2, { { 0x1E0, 8 }, { 0x273, 8 } } },
    { 1, 0, 2, { { 0x20B, 5 }, { 0x1B5, 5 } } },
    { 1, 0, 1, { { 0x264, 5 }, { 0, 0 } } },
    { 0, 0, 1, { { 0x269, 5 }, { 0, 0 } } },
    { 0, 0, 1, { { 0x25A, 5 }, { 0, 0 } } },
    { 0, 0, 2, { { 0x210, 5 }, { 0x1BA, 5 } } },
    { 0, 0, 2, { { 0x23D, 5 }, { 0x1D8, 3 } } },
    { 1, 0, 2, { { 0x21A, 5 }, { 0x1C4, 5 } } },
    { 1, 0, 1, { { 0x255, 5 }, { 0, 0 } } },
    { 1, 0, 1, { { 0x229, 5 }, { 0, 0 } } },
    { 1, 0, 2, { { 0x238, 5 }, { 0x1D3, 5 } } },
    { 0, 0, 2, { { 0x1F2, 5 }, { 0x19D, 4 } } },
    { 0, 0, 0, { { 0, 0 }, { 0, 0 } } },
    { 0, 0, 0, { { 0, 0 }, { 0, 0 } } },
};

/* the kinds of a side's pictures */
#define SIDE_PICTURE_ROOKIE 0
#define SIDE_PICTURE_CHARACTER 1
#define SIDE_PICTURE_TAMER 2
#define SIDE_PICTURE_WIDE_TAMER 3 /* 64 pixels wide */

/* The image and CLUT rectangles in VRAM by picture kind and side. */
static const RECT SIDE_PICTURE_PLACES[4][FIGHTER_COUNT][2] = {
    {
        { { 320, 256, 40, 104 }, { 320, 506, 256, 1 } },
        { { 384, 256, 40, 104 }, { 320, 507, 256, 1 } },
    },
    {
        { { 448, 256, 64, 144 }, { 320, 508, 256, 1 } },
        { { 512, 256, 64, 144 }, { 320, 509, 256, 1 } },
    },
    {
        { { 576, 256, 36, 128 }, { 320, 510, 256, 1 } },
        { { 640, 256, 36, 128 }, { 320, 511, 256, 1 } },
    },
    {
        { { 576, 256, 64, 128 }, { 320, 510, 256, 1 } },
        { { 640, 256, 64, 128 }, { 320, 511, 256, 1 } },
    },
};

/* Uploads a side's pictures from its l/r TIM file: the rookie's picture first for a rookie, the character's, then
 * the picture of its tamer (the second one for tamer 1 when it has two), wide for a tamer pair and for tamer 0 of
 * Holydramon and Tailmon, tamer 1 of Stingmon and Wormmon. */
void uploadSidePictures(u32 *file, s32 character, s32 tamer, s32 side) {
    s32 index;
    const RECT *places;

    if (CHARACTER_TAMERS[character].rookie == 1) {
        /* the match depends on the rookie row in a variable: the game loads the table before side * 16 */
        const RECT (*rookiePlaces)[2] = SIDE_PICTURE_PLACES[SIDE_PICTURE_ROOKIE];

        uploadTimAt(file, rookiePlaces[side], 0);
        uploadTimAt(file, SIDE_PICTURE_PLACES[SIDE_PICTURE_CHARACTER][side], 1);
        index = 2;
    } else {
        uploadTimAt(file, SIDE_PICTURE_PLACES[SIDE_PICTURE_CHARACTER][side], 0);
        index = 1;
    }
    if (CHARACTER_TAMERS[character].tamerCount != 0) {
        if (CHARACTER_TAMERS[character].tamerPair == 1 || (character == CHARACTER_HOLYDRAMON && tamer == 0) ||
            (character == CHARACTER_TAILMON && tamer == 0) || (character == CHARACTER_STINGMON && tamer == 1) ||
            (character == CHARACTER_WORMMON && tamer == 1)) {
            places = SIDE_PICTURE_PLACES[SIDE_PICTURE_WIDE_TAMER][side];
        } else {
            places = SIDE_PICTURE_PLACES[SIDE_PICTURE_TAMER][side];
        }
        if (CHARACTER_TAMERS[character].tamerCount == 1 || tamer == 0) {
            uploadTimAt(file, places, index);
        } else {
            uploadTimAt(file, places, index + 1);
        }
    }
}

/* The image and CLUT rectangles for the run's name plate. */
static const RECT NAME_PLATE_PLACE[2] = {
    { 640, 0, 36, 104 },
    { 320, 505, 16, 1 },
};

/* Uploads the pictures of the run's side from its TIM file as uploadSidePictures does for side 0, then the name
 * plate, the TIM after the tamer pictures. */
void uploadRunPictures(u32 *file, s32 character, s32 tamer) {
    s32 index;
    const RECT *places;

    if (CHARACTER_TAMERS[character].rookie == 1) {
        places = SIDE_PICTURE_PLACES[SIDE_PICTURE_ROOKIE][0];
        uploadTimAt(file, places, 0);
        uploadTimAt(file, SIDE_PICTURE_PLACES[SIDE_PICTURE_CHARACTER][0], 1);
        index = 2;
    } else {
        uploadTimAt(file, SIDE_PICTURE_PLACES[SIDE_PICTURE_CHARACTER][0], 0);
        index = 1;
    }
    if (CHARACTER_TAMERS[character].tamerCount != 0) {
        if (CHARACTER_TAMERS[character].tamerPair == 1 || (character == CHARACTER_HOLYDRAMON && tamer == 0) ||
            (character == CHARACTER_TAILMON && tamer == 0) || (character == CHARACTER_STINGMON && tamer == 1) ||
            (character == CHARACTER_WORMMON && tamer == 1)) {
            places = SIDE_PICTURE_PLACES[SIDE_PICTURE_WIDE_TAMER][0];
        } else {
            places = SIDE_PICTURE_PLACES[SIDE_PICTURE_TAMER][0];
        }
        if (CHARACTER_TAMERS[character].tamerCount == 1 || tamer == 0) {
            uploadTimAt(file, places, index);
        } else {
            uploadTimAt(file, places, index + 1);
        }
    }
    index += CHARACTER_TAMERS[character].tamerCount;
    uploadTimAt(file, NAME_PLATE_PLACE, index);
}

/* Whether side's tamer picture is the 64-pixel-wide one (SIDE_PICTURE_WIDE_TAMER): tamer 0 of Holydramon and
 * Tailmon, tamer 1 of Stingmon and Wormmon. */
s32 CharacterSelectTask_isTamerPictureWide(CharacterSelectTask *task, s32 side) {
    if (((task->characters[side] == CHARACTER_HOLYDRAMON || task->characters[side] == CHARACTER_TAILMON) &&
         task->tamers[side] == 0) ||
        (task->characters[side] == CHARACTER_STINGMON && task->tamers[side] == 1) ||
        (task->characters[side] == CHARACTER_WORMMON && task->tamers[side] == 1)) {
        return 1;
    }
    return 0;
}

/* Picks one of the side's tamer's voice lines at random and loads it. */
void CharacterSelectTask_loadTamerVoice(CharacterSelectTask *task, s32 side, s32 tamer) {
    s32 line;
    s32 first;
    s32 count;

    line = mersenneTwisterGenerate(&RANDOM) & 0x1FF;
    if (tamer != 0) {
        count = CHARACTER_TAMERS[task->characters[side]].voices[1][1];
        if (count == 0) {
            return;
        }
        first = CHARACTER_TAMERS[task->characters[side]].voices[1][0];
    } else {
        count = CHARACTER_TAMERS[task->characters[side]].voices[0][1];
        if (count == 0) {
            return;
        }
        first = CHARACTER_TAMERS[task->characters[side]].voices[0][0];
    }
    line -= line / count * count; /* the remainder, written out (the game multiplies back, % gives mfhi) */
    /* the first lines of two of the paired tamers are two-line exchanges, stored as pairs */
    if (CHARACTER_TAMERS[task->characters[side]].tamerPair != 0) {
        if (task->characters[side] == CHARACTER_IMPERIALDRAMON_PALADIN_MODE) {
            if (line < 4) {
                line *= 2;
                task->voiceHasReply[side] = 1;
            } else {
                line += 4;
            }
        }
        if (task->characters[side] == CHARACTER_OMEGAMON) {
            if (line < 5) {
                line *= 2;
                task->voiceHasReply[side] = 1;
            } else {
                line += 5;
            }
        }
    }
    task->voices[side] = first + line;
    soundControlLoadSound(&SOUND_CONTROL, first + line, 1);
}

/* The character select's frame: runs the step, then draws and counts the frame; the end step stores the picks
 * and kills the task. The cases are in the order of their blocks in the asm. */
void CharacterSelectTask::tick(s32 arg) {
    switch (this->step) {
    case CHARACTER_SELECT_STEP_ENTER:
        CharacterSelectTask_stepEnter(this);
        break;
    case CHARACTER_SELECT_STEP_PICK:
        CharacterSelectTask_stepPick(this);
        break;
    case CHARACTER_SELECT_STEP_RUN_EXIT:
        CharacterSelectTask_stepRunExit(this);
        break;
    case CHARACTER_SELECT_STEP_RUN_LOAD:
        CharacterSelectTask_loadRunPictures(this);
        /* fall through */
    case CHARACTER_SELECT_STEP_RUN_SHOW:
        this->position.vy -= 8;
        if (this->position.vy < 0x104) {
            this->position.vy = 0x104;
        }
        this->position.vx = 200;
        this->rotation.vy = 0x880;
        TitleChara_setTransform(this->chara, &this->position, &this->rotation);
        CharacterSelectTask_waitConfirm(this);
        break;
    case CHARACTER_SELECT_STEP_ARENA_EXIT:
        CharacterSelectTask_stepArenaExit(this);
        break;
    case CHARACTER_SELECT_STEP_ARENA_LOAD:
        CharacterSelectTask_loadArenaPictures(this);
        break;
    case CHARACTER_SELECT_STEP_ARENA:
        CharacterSelectTask_stepArena(this);
        break;
    case CHARACTER_SELECT_STEP_FADE_SONGS:
        CharacterSelectTask_startFadeOut(this);
        break;
    case CHARACTER_SELECT_STEP_FADE_OUT:
        CharacterSelectTask_stepFadeOut(this);
        break;
    case CHARACTER_SELECT_STEP_END:
    default:
        CharacterSelectTask_storeArena(this);
        taskKill(this);
        return;
    }
    CharacterSelectTask_draw(this, arg);
    this->frame++;
}

/* The enter step: waits 32 frames, then goes to the pick with the host's lines from the first. */
void CharacterSelectTask_stepEnter(CharacterSelectTask *task) {
    if (++task->unk98 >= 32) {
        task->step = CHARACTER_SELECT_STEP_PICK;
        task->voiceStep = 0;
    }
}

/* The pick step: after the host's lines, a side backing out (not in a challenge) plays the back sound and goes to
 * the fade with nothing picked. Else each side's justPicked is cleared and its flashes count down by 0x10
 * to 0, and a versus pick goes on in CharacterSelectTask_pickVersus, any other in
 * CharacterSelectTask_pickCharacters. */
void CharacterSelectTask_stepPick(CharacterSelectTask *task) {
    s32 i;

    CharacterSelectTask_tickHostVoice(task);
    if (!GAME_STATE.challenge && CharacterSelectTask_isBackedOut(task)) {
        soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_BACK, 0);
        task->selectFlags = 0;
        task->step = CHARACTER_SELECT_STEP_FADE_SONGS;
        return;
    }
    for (i = 0; i < FIGHTER_COUNT; i++) {
        task->sides[i].justPicked = 0;
        task->sides[i].pickFlash -= 0x10;
        if (task->sides[i].pickFlash < 0) {
            task->sides[i].pickFlash = 0;
        }
        task->sides[i].gaugeFlash -= 0x10;
        if (task->sides[i].gaugeFlash < 0) {
            task->sides[i].gaugeFlash = 0;
        }
    }
    if ((task->selectFlags & (SELECT_VERSUS | SELECT_BONUS)) != SELECT_VERSUS) {
        CharacterSelectTask_pickCharacters(task);
    } else {
        CharacterSelectTask_pickVersus(task);
    }
}

/* The host's lines: plays sounds 0x23, 0x24 and 0x25 in turn, each handed to the model to speak (0x24 once
 * 0x23 ended and 90 frames passed, 0x25 likewise after 300); voice step 7 stops the sound if it still plays. */
void CharacterSelectTask_tickHostVoice(CharacterSelectTask *task) {
    if (--task->voiceWait < 0) {
        task->voiceWait = 0;
    }
    switch (task->voiceStep) {
    case 0:
        TitleChara_setAction(task->chara, TITLE_CHARA_TALK);
        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x23, 0);
        TitleChara_setVoice(task->chara, task->sound);
        task->voiceStep++;
        break;
    case 1:
        if (!isSoundPlaying(task->sound)) {
            task->voiceWait = 90;
            task->voiceStep++;
        }
        break;
    case 2:
        if (!isSoundPlaying(task->sound) && task->voiceWait == 0) {
            TitleChara_setAction(task->chara, TITLE_CHARA_TALK);
            task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x24, 0);
            TitleChara_setVoice(task->chara, task->sound);
            task->voiceStep++;
        }
        break;
    case 3:
        if (!isSoundPlaying(task->sound)) {
            task->voiceWait = 300;
            task->voiceStep++;
        }
        break;
    case 4:
        if (!isSoundPlaying(task->sound) && task->voiceWait == 0) {
            TitleChara_setAction(task->chara, TITLE_CHARA_TALK);
            task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x25, 0);
            TitleChara_setVoice(task->chara, task->sound);
            task->voiceStep = 7;
        }
        break;
    case 7:
        if (isSoundPlaying(task->sound) == 1) {
            stopSound(task->sound);
        }
        task->voiceStep++;
        break;
    }
}

/* Whether a side backed out: cancel pressed on a side being picked that has not picked yet (either side
 * when both are being picked). Sets backedOut and returns it. */
s32 CharacterSelectTask_isBackedOut(CharacterSelectTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;
    s32 cancel0 = padManagerGetPressed(pads, 0) & PAD_CANCEL;
    s32 cancel1 = padManagerGetPressed(pads, 1) & PAD_CANCEL;

    switch (task->selectFlags & (SELECT_SIDE_0 | SELECT_SIDE_1)) {
    case SELECT_SIDE_0:
        if (!task->sides[0].picked && cancel0) {
            task->backedOut = 1;
        }
        break;
    case SELECT_SIDE_1:
        if (!task->sides[1].picked && cancel1) {
            task->backedOut = 1;
        }
        break;
    case SELECT_SIDE_0 | SELECT_SIDE_1:
        if (!task->sides[0].picked && !task->sides[1].picked && (cancel0 | cancel1)) {
            task->backedOut = 1;
        }
        break;
    }
    return task->backedOut;
}

/* read by CharacterSelectTask_checkChallenger, never written: always 0 */
s32 D_8007B230 = 0;
/* set by characterSelectTaskInit when a pickable character's cell is in the evolutions' row (15 on); gates the
 * L1/R1 tamer choice */
s32 EVOLVED_ROW_PICKABLE = 0;

/* A challenger joins by Start on the pad of a side no player is picking: side 0 joins on Agumon (Gabumon when
 * side 1 has Agumon), side 1 on V-mon (Wormmon when side 0 has V-mon), unless D_8007B230 is set. Returns
 * whether one joined. Nothing in the game calls it. */
s32 CharacterSelectTask_checkChallenger(CharacterSelectTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;
    s32 start0 = padManagerGetPressed(pads, 0) & PADstart;
    s32 start1 = padManagerGetPressed(pads, 1) & PADstart;

    if ((task->selectFlags & (SELECT_SIDE_0 | SELECT_COMPUTER_0)) != SELECT_SIDE_0 && start0) {
        if (D_8007B230 == 0 && task->characters[1] == CHARACTER_AGUMON) {
            task->characters[0] = CHARACTER_GABUMON;
        } else {
            task->characters[0] = CHARACTER_AGUMON;
        }
        CharacterSelectTask_joinSide(task, task->characters[0], 0);
        return 1;
    }
    if ((task->selectFlags & (SELECT_SIDE_1 | SELECT_COMPUTER_1)) != SELECT_SIDE_1 && start1) {
        if (D_8007B230 == 0 && task->characters[0] == CHARACTER_V_MON) {
            task->characters[1] = CHARACTER_WORMMON;
        } else {
            task->characters[1] = CHARACTER_V_MON;
        }
        CharacterSelectTask_joinSide(task, task->characters[1], 1);
        return 1;
    }
    return 0;
}

/* Puts a player in side's place: the cursor on the cell of character, nothing picked, flashes cleared,
 * challengerJoined set, SELECT_SIDE on and SELECT_COMPUTER off for the side. The match depends on cells assigned
 * in the entry expression's comma: the game adds the side's address first, loads the addresses of GRID_CELLS and
 * CHARACTER_CELLS together before the first store, and keeps the cursor's address in cells. */
void CharacterSelectTask_joinSide(CharacterSelectTask *task, s32 character, s32 side) {
    GridCell *cells;

    task->sides[side].entry = &(cells = (GridCell *)GRID_CELLS, cells)[CHARACTER_CELLS[character]];
    task->sides[side].picked = 0;
    task->sides[side].gaugePicked = 0;
    task->sides[side].computer = 0;
    task->sides[side].tamer = 0;
    task->sides[side].cell = CHARACTER_CELLS[task->characters[side]];
    task->sides[side].pickFlash = 0;
    task->sides[side].gaugeFlash = 0;
    task->challengerJoined = 1;
    task->selectFlags = (task->selectFlags | (1 << side)) & ~(1 << (side + 4));
}

/* The character picks (not versus): each side that picks moves its cursor and picks; a computer side picks
 * once the other side picked (side 1 also waits for the frame of that pick to pass). Once both sides picked and
 * their flashes faded, stores the picks and leaves for the arena pick (a single fight, or two players) or the
 * run's pictures. */
void CharacterSelectTask_pickCharacters(CharacterSelectTask *task) {
    if (task->selectFlags & SELECT_SIDE_0) {
        CharacterSelectTask_pickCharacter(&task->sides[0], task);
    } else if ((task->selectFlags & SELECT_COMPUTER_0) && task->sides[1].picked) {
        CharacterSelectTask_pickCharacter(&task->sides[0], task);
    }
    if (task->selectFlags & SELECT_SIDE_1) {
        CharacterSelectTask_pickCharacter(&task->sides[1], task);
    } else if ((task->selectFlags & SELECT_COMPUTER_1) && task->sides[0].picked && !task->sides[0].justPicked) {
        CharacterSelectTask_pickCharacter(&task->sides[1], task);
    }
    if (task->sides[0].picked && !task->sides[0].pickFlash && task->sides[1].picked && !task->sides[1].pickFlash) {
        CharacterSelectTask_storePicks(task);
        if (GAME_STATE.singleFight ||
            (task->selectFlags & (SELECT_SIDE_0 | SELECT_SIDE_1)) == (SELECT_SIDE_0 | SELECT_SIDE_1)) {
            task->step = CHARACTER_SELECT_STEP_ARENA_EXIT;
        } else {
            task->step = CHARACTER_SELECT_STEP_RUN_EXIT;
        }
    }
}

/* A side's versus pick: its character, then its gauge. */
static inline void pickCharacterOrGauge(CharacterSelectSide *side, CharacterSelectTask *task) {
    if (!side->picked) {
        CharacterSelectTask_pickCharacter(side, task);
    } else {
        CharacterSelectTask_pickGauge(side, task);
    }
}

/* A player's side's versus pick: as pickCharacterOrGauge, but its gauge waits while side 1 is the computer's and
 * the other side has its character picked. */
static inline void pickPlayerCharacterOrGauge(CharacterSelectSide *side, CharacterSelectSide *other,
                                              CharacterSelectTask *task) {
    if (!side->picked) {
        CharacterSelectTask_pickCharacter(side, task);
    } else if (!(task->selectFlags & SELECT_COMPUTER_1) || !other->picked) {
        CharacterSelectTask_pickGauge(side, task);
    }
}

/* The versus picks: each side picks its character, then its gauge (a player's side as pickPlayerCharacterOrGauge
 * says). A computer side picks once the other side picked its gauge (side 1 also waits for the frame of that pick
 * to pass). Once both gauges are picked and their flashes faded, stores the picks and leaves for the arena pick. */
void CharacterSelectTask_pickVersus(CharacterSelectTask *task) {
    if (task->selectFlags & SELECT_SIDE_0) {
        pickPlayerCharacterOrGauge(&task->sides[0], &task->sides[1], task);
    } else if ((task->selectFlags & SELECT_COMPUTER_0) && task->sides[1].gaugePicked) {
        pickCharacterOrGauge(&task->sides[0], task);
    }
    if (task->selectFlags & SELECT_SIDE_1) {
        pickPlayerCharacterOrGauge(&task->sides[1], &task->sides[0], task);
    } else if ((task->selectFlags & SELECT_COMPUTER_1) && task->sides[0].gaugePicked && !task->sides[0].justPicked) {
        pickCharacterOrGauge(&task->sides[1], task);
    }
    if (task->sides[0].gaugePicked && !task->sides[0].gaugeFlash && task->sides[1].gaugePicked &&
        !task->sides[1].gaugeFlash) {
        CharacterSelectTask_storePicks(task);
        task->step = CHARACTER_SELECT_STEP_ARENA_EXIT;
    }
}

/* The flags that enable a player or computer pick on each side. */
extern const s32 SIDE_SELECT_MASKS[FIGHTER_COUNT] = {
    SELECT_SIDE_0 | SELECT_COMPUTER_0,
    SELECT_SIDE_1 | SELECT_COMPUTER_1,
};

/* Stores each picked side's character and tamer in GAME_STATE, recolors a side when needed, and starts a
 * run for an unpicked side (it gets the run's character). */
void CharacterSelectTask_storePicks(CharacterSelectTask *task) {
    s32 unpicked = -1;
    s32 side;
    s32 character;
    s32 tamer;

    for (side = 0; side < FIGHTER_COUNT; side++) {
        if (!(task->selectFlags & SIDE_SELECT_MASKS[side])) {
            unpicked = side;
            continue;
        }
        character = GRID_CELLS[task->sides[side].cell].character;
        if (CHARACTER_TAMERS[character].tamerCount == 2) {
            tamer = task->sides[side].tamer;
        } else {
            tamer = 0;
        }
        task->characters[side] = character;
        task->tamers[side] = tamer;
        GAME_STATE.fighters[side].character = character;
        GAME_STATE.fighters[side].tamer = tamer;
    }
    if (GAME_STATE.singleFight) {
        GAME_STATE.lastCharacters[0] = task->characters[0];
        GAME_STATE.lastCharacters[1] = task->characters[1];
        GAME_STATE.fighters[0].altColor = 0;
        gameStateSetAltColor(&GAME_STATE, 1);
    } else if (GAME_STATE.challenge) {
        /* The match depends on the test in a local: a single-bit test in the call is shifted down. */
        s32 side1Picked = task->selectFlags & SELECT_SIDE_1;

        gameStateSetAltColor(&GAME_STATE, side1Picked != 0);
    }
    if (!GAME_STATE.challenge && unpicked >= 0) {
        gameStateStartRun(&GAME_STATE);
        task->characters[unpicked] = GAME_STATE.fighters[unpicked].character;
        GAME_STATE.fighters[unpicked].tamer = 0;
        task->tamers[unpicked] = 0;
        gameStateSetAltColor(&GAME_STATE, unpicked ^ 1);
    }
}

/* The run's exit: moves the model up by 4 and turns it about y; once exitTime reaches 0x380 (8 a call),
 * goes to load the run's pictures with the model back at height 500. */
void CharacterSelectTask_stepRunExit(CharacterSelectTask *task) {
    task->position.vy -= 4;
    task->rotation.vy += 0x30;
    TitleChara_setTransform(task->chara, &task->position, &task->rotation);
    task->exitTime += 8;
    if (task->exitTime >= 0x380) {
        task->step = CHARACTER_SELECT_STEP_RUN_LOAD;
        task->position.vy = 500;
    }
}

/* The arena selection screen's textures. */
extern const char PATH_MAPSEL_TIM[20] = "title/mapsel.tim";

/* The picked character's pictures for the left side and for a run. */
extern const char PATH_LEFT_PICTURES_TIM[20] = "title/map/l%02d.tim";

/* The right side's picture path and the empty string that follows it. */
extern const char PATH_RIGHT_PICTURES_TIM[24] = "title/map/r%02d.tim";

/* Loads the run's pictures: unloads sound 0x17 and the host's first line (0x23), uploads MAPSEL.TIM, then the
 * picked side's pictures file (side 1's when it picks, else side 2's) and its tamer's voice; goes to the show
 * step. */
void CharacterSelectTask_loadRunPictures(CharacterSelectTask *task) {
    char path[64];
    u32 *file;

    soundControlUnloadSound(&SOUND_CONTROL, 0x17);
    soundControlUnloadSound(&SOUND_CONTROL, 0x23);
    file = (u32 *)loadFile((char *)PATH_MAPSEL_TIM);
    uploadTims(file);
    mainHeapFree(file);
    if (task->selectFlags & SELECT_SIDE_0) {
        sprintf(path, PATH_LEFT_PICTURES_TIM, task->characters[0]);
        file = (u32 *)loadFile(path);
        uploadRunPictures(file, task->characters[0], task->tamers[0]);
        mainHeapFree(file);
        CharacterSelectTask_loadTamerVoice(task, 0, task->tamers[0]);
    } else {
        sprintf(path, PATH_LEFT_PICTURES_TIM, task->characters[1]);
        file = (u32 *)loadFile(path);
        uploadRunPictures(file, task->characters[1], task->tamers[1]);
        mainHeapFree(file);
        CharacterSelectTask_loadTamerVoice(task, 1, task->tamers[1]);
    }
    task->step = CHARACTER_SELECT_STEP_RUN_SHOW;
}


/* The end of the run's pictures steps: the confirm button on any pad goes to the fade. */
void CharacterSelectTask_waitConfirm(CharacterSelectTask *task) {
    if (padManagerGetPressed(PAD_MANAGER_INSTANCE, -1) & PAD_CONFIRM) {
        task->step = CHARACTER_SELECT_STEP_FADE_SONGS;
    }
}

/* The arena's exit: moves the model up by 4 and turns it about y; once exitTime reaches 0x380 (8 a call),
 * goes to load the arena pick's pictures. */
void CharacterSelectTask_stepArenaExit(CharacterSelectTask *task) {
    task->position.vy -= 4;
    task->rotation.vy += 0x30;
    TitleChara_setTransform(task->chara, &task->position, &task->rotation);
    task->exitTime += 8;
    if (task->exitTime >= 0x380) {
        task->step = CHARACTER_SELECT_STEP_ARENA_LOAD;
    }
}

/* Loads the arena pick's pictures: unloads sound 0x17 and the host's first line (0x23), uploads MAPSEL.TIM,
 * then the left side's pictures file and the right side's, each with its tamer's voice; goes to the arena step
 * and loads sound 0x27. */
void CharacterSelectTask_loadArenaPictures(CharacterSelectTask *task) {
    char path[64];
    u32 *file;

    soundControlUnloadSound(&SOUND_CONTROL, 0x17);
    soundControlUnloadSound(&SOUND_CONTROL, 0x23);
    file = (u32 *)loadFile((char *)PATH_MAPSEL_TIM);
    uploadTims(file);
    mainHeapFree(file);
    task->voiceHasReply[0] = 0;
    task->voiceHasReply[1] = 0;
    sprintf(path, PATH_LEFT_PICTURES_TIM, task->characters[0]);
    file = (u32 *)loadFile(path);
    uploadSidePictures(file, task->characters[0], task->tamers[0], 0);
    mainHeapFree(file);
    CharacterSelectTask_loadTamerVoice(task, 0, task->tamers[0]);
    sprintf(path, PATH_RIGHT_PICTURES_TIM, task->characters[1]);
    file = (u32 *)loadFile(path);
    uploadSidePictures(file, task->characters[1], task->tamers[1], 1);
    mainHeapFree(file);
    CharacterSelectTask_loadTamerVoice(task, 1, task->tamers[1]);
    task->step = CHARACTER_SELECT_STEP_ARENA;
    task->voiceWait = 0;
    task->voiceStep = 0;
    soundControlLoadSound(&SOUND_CONTROL, 0x27, 1);
}

/* The arena step: picks the arena; back at the pick step, clears exitTime. */
void CharacterSelectTask_stepArena(CharacterSelectTask *task) {
    CharacterSelectTask_pickArena(task);
    if (task->step == CHARACTER_SELECT_STEP_PICK) {
        task->exitTime = 0;
    }
}

/* Starts fading the songs out (step 0x44) and goes to the fade out. */
void CharacterSelectTask_startFadeOut(CharacterSelectTask *task) {
    fadeSongs(0x44);
    task->step = CHARACTER_SELECT_STEP_FADE_OUT;
}

/* The fade out: by 4 a frame, then the end step; 0x98 follows as (0xFF - fade) / 8. */
void CharacterSelectTask_stepFadeOut(CharacterSelectTask *task) {
    task->fade += 4;
    if (task->fade >= 0x100) {
        task->fade = 0xFF;
        task->step = CHARACTER_SELECT_STEP_END;
    }
    task->unk98 = (0xFF - task->fade) >> 3;
}

/* The end of the scene: stores what was picked in GAME_STATE (the arena of a versus fight or a bonus game, and
 * each side's gauge after a versus pick). The match depends on the arena read into a local and stored to
 * GAME_STATE.arena first: an assignment chain stores right to left, and the bonus game reads the field again. */
void CharacterSelectTask_storeArena(CharacterSelectTask *task) {
    if (task->selectFlags & SELECT_VERSUS) {
        s32 arena = task->arena;

        GAME_STATE.arena = arena;
        GAME_STATE.lastVersusArena = arena;
    }
    if (task->selectFlags & SELECT_BONUS) {
        s32 arena = task->arena;

        GAME_STATE.arena = arena;
        GAME_STATE.lastBonusArena = arena;
        GAME_STATE.bonusGame = task->arena - ARENA_BONUS;
    }
    if ((task->selectFlags & (SELECT_VERSUS | SELECT_BONUS)) == SELECT_VERSUS) {
        GAME_STATE.fighters[0].versusGauge = task->sides[0].gauge;
        GAME_STATE.fighters[1].versusGauge = task->sides[1].gauge;
    }
}

#define select_keepReg(value) __asm__ volatile("" : : "r"(value))

/* Draw the grid or the sliding character pictures and their tamers. The match depends on the
 * two separate steps that extract the run's side and on keeping the second cursor and the
 * entity group live at the two branches marked below. */
void CharacterSelectTask_draw(CharacterSelectTask *task, s32 arg) {
    u_long *ot;
    s32 cell0;
    s32 cell1;
    s32 slide;
    s32 offset;
    s32 gridY;
    s32 side;
    DVECTOR pos;
    u_long *scratch;
    Camera *camera;

    cameraClearOt(&task->camera);
    ot = task->camera.ot.lastDrawn;
    fadeControlFadeTo(&FADE_CONTROL, 0, task->fade);
    switch (task->step) {
    case CHARACTER_SELECT_STEP_ENTER:
        task->gridSlide = 20;
        /* fall through */
    case CHARACTER_SELECT_STEP_PICK:
        cell0 = task->sides[0].cell;
        cell1 = task->sides[1].cell;
        if (--task->gridSlide < 0) {
            task->gridSlide = 0;
        }
        gridY = getTriangularSum(task->gridSlide);
        if (!GAME_STATE.challenge) {
            /* Show a computer's cursor once its opponent has finished picking. In versus
             * mode the opponent has to finish the gauge pick too. */
            if ((task->selectFlags & (SELECT_VERSUS | SELECT_BONUS)) != SELECT_VERSUS) {
                if ((!(task->selectFlags & SELECT_COMPUTER_0) || !task->sides[1].picked) &&
                    !(task->selectFlags & SELECT_SIDE_0)) {
                    cell0 = -1;
                }
                if ((task->selectFlags & SELECT_COMPUTER_1) && task->sides[0].picked) {
                    goto drawGrid;
                }
            } else {
                if ((!(task->selectFlags & SELECT_COMPUTER_0) || !task->sides[1].gaugePicked) &&
                    !(task->selectFlags & SELECT_SIDE_0)) {
                    cell0 = -1;
                }
                if ((task->selectFlags & SELECT_COMPUTER_1) && task->sides[0].gaugePicked) {
                    goto drawGrid;
                }
            }
            if (!(task->selectFlags & SELECT_SIDE_1)) {
                cell1 = -1;
            }
            select_keepReg(cell1);
        }
    drawGrid:
        CharacterSelectTask_drawGrid(task, ot, 0x10, gridY + 0x7A, cell0, cell1, task->frame);
        break;

    case CHARACTER_SELECT_STEP_RUN_LOAD:
    case CHARACTER_SELECT_STEP_ARENA_LOAD:
        task->frame = 0;
        task->arenaStep = ARENA_STEP_INIT;
        task->tamerVoiceWait = 60;
        task->tamerFlash[0] = 0;
        task->tamerFlash[1] = 0;
        task->tamerVoiceStep = 0;
        task->slideSoundPlayed = 0;
        break;

    case CHARACTER_SELECT_STEP_RUN_SHOW:
        if (--task->tamerVoiceWait < 0) {
            task->tamerVoiceWait = 0;
        }
        task->tamerFlash[0] -= 4;
        if (task->tamerFlash[0] < 0) {
            task->tamerFlash[0] = 0;
        }
        task->tamerFlash[1] -= 4;
        if (task->tamerFlash[1] < 0) {
            task->tamerFlash[1] = 0;
        }

        /* A run only shows the player's side, on the left. */
        side = task->selectFlags >> 1;
        side &= 1;
        if (CHARACTER_TAMERS[task->characters[side]].tamerCount != 0 && task->frame > 30) {
            slide = (task->frame - 30) * 8;
            if (slide > 0x80) {
                slide = 0x80;
            }
            pos.vx = 0xB4 - slide;
            pos.vy = 0xF0 - slide;
            if (CHARACTER_TAMERS[task->characters[side]].tamerPair == 1 ||
                CharacterSelectTask_isTamerPictureWide(task, side)) {
                if (CharacterSelectTask_isTamerPictureWide(task, side)) {
                    pos.vx -= 0x1C;
                }
                drawSelectSpriteShaded(ot, &pos, 0x14, task->tamerFlash[0] + 0x80, 0);
            } else {
                drawSelectSpriteShaded(ot, &pos, 0x12, task->tamerFlash[0] + 0x80, 0);
            }
        }

        slide = task->frame * 8;
        if (slide > 0xA8) {
            slide = 0xA8;
            if (!task->slideSoundPlayed) {
                task->slideSoundPlayed = 1;
                soundControlPlaySound(&SOUND_CONTROL, 0x5D, 0);
            }
        }
        func_8006F274(ot, slide - 0x9B, 8, CHARACTER_TAMERS[task->characters[side]].rookie);
        pos.vx = 0x142 - slide;
        pos.vy = 8;
        drawSelectSpriteShaded(ot, &pos, 0x16, 0x80, 0);

        switch (task->tamerVoiceStep) {
        case 0:
            if (!task->tamerVoiceWait) {
                if (CHARACTER_TAMERS[task->characters[side]].tamerCount != 0) {
                    task->tamerVoiceStep = 1;
                } else {
                    task->tamerVoiceWait = 0;
                    task->tamerVoiceStep = 5;
                }
            }
            break;
        case 1:
            task->tamerVoiceSound = soundControlPlaySound(&SOUND_CONTROL, task->voices[side], 0);
            task->tamerFlash[0] = 0x7F;
            task->tamerVoiceStep++;
            /* fall through */
        case 2:
            if (!isSoundPlaying(task->tamerVoiceSound)) {
                task->tamerVoiceWait = 20;
                if (task->voiceHasReply[side]) {
                    task->tamerVoiceStep = 3;
                } else {
                    task->tamerVoiceStep = 5;
                }
            }
            break;
        case 3:
            if (task->tamerVoiceWait) {
                break;
            }
            task->tamerVoiceSound = soundControlPlaySound(&SOUND_CONTROL, task->voices[side] + 1, 0);
            task->tamerVoiceStep++;
            /* fall through */
        case 4:
            if (!isSoundPlaying(task->tamerVoiceSound)) {
                task->tamerVoiceWait = 20;
                task->tamerVoiceStep = 5;
            }
            break;
        }
        break;

    case CHARACTER_SELECT_STEP_ARENA:
        if (--task->tamerVoiceWait < 0) {
            task->tamerVoiceWait = 0;
        }
        task->tamerFlash[0] -= 4;
        if (task->tamerFlash[0] < 0) {
            task->tamerFlash[0] = 0;
        }
        task->tamerFlash[1] -= 4;
        if (task->tamerFlash[1] < 0) {
            task->tamerFlash[1] = 0;
        }

        CharacterSelectTask_drawArena(task, ot);
        if (GAME_STATE.singleFight) {
            drawSingleFightSideStrips(ot, task->frame);
        }
        if (CHARACTER_TAMERS[task->characters[0]].tamerCount != 0 && task->frame > 30) {
            offset = (task->frame - 30) * 8;
            if (offset > 0x80) {
                offset = 0x80;
            }
            pos.vx = 0xB4 - offset;
            pos.vy = 0xF0 - offset;
            if (CHARACTER_TAMERS[task->characters[0]].tamerPair == 1 ||
                CharacterSelectTask_isTamerPictureWide(task, 0)) {
                pos.vx -= 0x24;
                if (CharacterSelectTask_isTamerPictureWide(task, 0)) {
                    pos.vx -= 0x1C;
                }
                drawSelectSpriteShaded(ot, &pos, 0x14, task->tamerFlash[0] + 0x80, 0);
            } else {
                pos.vx -= 0x24;
                drawSelectSpriteShaded(ot, &pos, 0x12, task->tamerFlash[0] + 0x80, 0);
            }
        }
        if (CHARACTER_TAMERS[task->characters[1]].tamerCount != 0 && task->frame > 30) {
            offset = (task->frame - 30) * 8;
            if (offset > 0x80) {
                offset = 0x80;
            }
            pos.vx = 0x8C + offset;
            pos.vy = 0xF0 - offset;
            if (CHARACTER_TAMERS[task->characters[1]].tamerPair == 1 ||
                CharacterSelectTask_isTamerPictureWide(task, 1)) {
                pos.vx -= 0x5C;
                if (CharacterSelectTask_isTamerPictureWide(task, 1)) {
                    pos.vx += 0x1C;
                }
                drawSelectSpriteShaded(ot, &pos, 0x15, task->tamerFlash[1] + 0x80, 0);
            } else {
                pos.vx -= 0x24;
                drawSelectSpriteShaded(ot, &pos, 0x13, task->tamerFlash[1] + 0x80, 0);
            }
        }

        slide = task->frame * 8;
        if (slide > 0xA8) {
            slide = 0xA8;
            if (!task->slideSoundPlayed) {
                task->slideSoundPlayed = 1;
                soundControlPlaySound(&SOUND_CONTROL, 0x5D, 0);
            }
        }
        func_8006F274(ot, slide - 0x9B, 8, CHARACTER_TAMERS[task->characters[0]].rookie);
        func_8006F31C(ot, 0x143 - slide, 8, CHARACTER_TAMERS[task->characters[1]].rookie);

        /* Play each tamer's line and optional reply, then open the arena pick or zoom. */
        switch (task->tamerVoiceStep) {
        case 0:
            if (!task->tamerVoiceWait) {
                if (CHARACTER_TAMERS[task->characters[0]].tamerCount != 0) {
                    task->tamerVoiceStep = 1;
                } else {
                    task->tamerVoiceWait = 0;
                    task->tamerVoiceStep = 5;
                }
            }
            break;
        case 1:
            task->tamerVoiceSound = soundControlPlaySound(&SOUND_CONTROL, task->voices[0], 0);
            task->tamerFlash[0] = 0x7F;
            task->tamerVoiceStep++;
            /* fall through */
        case 2:
            if (!isSoundPlaying(task->tamerVoiceSound)) {
                task->tamerVoiceWait = 20;
                if (task->voiceHasReply[0]) {
                    task->tamerVoiceStep = 3;
                } else if (CHARACTER_TAMERS[task->characters[1]].tamerCount != 0) {
                    task->tamerVoiceStep = 5;
                } else {
                    task->tamerVoiceStep = 9;
                }
            }
            break;
        case 3:
            if (task->tamerVoiceWait) {
                break;
            }
            task->tamerVoiceSound = soundControlPlaySound(&SOUND_CONTROL, task->voices[0] + 1, 0);
            task->tamerVoiceStep++;
            /* fall through */
        case 4:
            if (!isSoundPlaying(task->tamerVoiceSound)) {
                s32 count = CHARACTER_TAMERS[task->characters[1]].tamerCount;

                task->tamerVoiceWait = 20;
                if (count != 0) {
                    task->tamerVoiceStep = 5;
                } else {
                    task->tamerVoiceStep = 9;
                }
            }
            break;
        case 5:
            if (task->tamerVoiceWait) {
                break;
            }
            task->tamerVoiceSound = soundControlPlaySound(&SOUND_CONTROL, task->voices[1], 0);
            task->tamerFlash[1] = 0x7F;
            task->tamerVoiceStep++;
            /* fall through */
        case 6:
            if (!isSoundPlaying(task->tamerVoiceSound)) {
                task->tamerVoiceWait = 20;
                if (task->voiceHasReply[1]) {
                    task->tamerVoiceStep = 7;
                } else {
                    task->tamerVoiceStep = 9;
                }
            }
            break;
        case 7:
            if (!task->tamerVoiceWait) {
                task->tamerVoiceSound = soundControlPlaySound(&SOUND_CONTROL, task->voices[1] + 1, 0);
                task->tamerVoiceStep++;
            }
            break;
        case 8:
            if (!isSoundPlaying(task->tamerVoiceSound)) {
                task->tamerVoiceStep++;
            }
            break;
        case 9:
            if (!task->arenaStep && slide == 0xA8) {
                if (GAME_STATE.singleFight || (task->selectFlags & SELECT_BONUS)) {
                    task->arenaStep = ARENA_STEP_SLIDE_IN;
                } else {
                    task->arenaStep = ARENA_STEP_ZOOM_INIT;
                }
            }
            break;
        }
        /* With no tamers, start as soon as both pictures are in place. */
        if (!CHARACTER_TAMERS[task->characters[0]].tamerCount &&
            !CHARACTER_TAMERS[task->characters[1]].tamerCount && !task->arenaStep && slide == 0xA8) {
            if (GAME_STATE.singleFight || (task->selectFlags & SELECT_BONUS)) {
                task->arenaStep = ARENA_STEP_SLIDE_IN;
            } else {
                task->arenaStep = ARENA_STEP_ZOOM_INIT;
            }
        }
        break;
    }

    /* The host's tick and draw each use the top of the scratchpad as their stack. */
    scratch = getScratchAddr(0x100);
    scratchStackEnterAt(scratch);
    entityGroupTick(&task->entities, (s32)task);
    scratchStackRestore();
    if (task->step < CHARACTER_SELECT_STEP_ARENA) {
        EntityGroup *entities = &task->entities;

        select_keepReg(entities);
        scratch = getScratchAddr(0x100);
        scratchStackEnterAt(scratch);
        entityGroupDraw(entities, (s32)task);
        scratchStackRestore();
    }
    camera = &task->camera;
    drawSelectBackground(task, task->camera.ot.firstDrawn);
    orderingTableLinkAfter(&camera->ot, FRAME_OT.firstDrawn + 5);
}

#undef select_keepReg

/* The place of cell `cell` of the character grid, from (x, y): row 1 holds cells 0-5 with a gap after the third,
 * row 2 cells 6-14, row 3 the rest, 30 pixels apart. */
void getCellPosition(DVECTOR *pos, s32 x, s32 y, s32 cell) {
    if (cell < 6) {
        s32 left = cell * 30;

        pos->vx = left + 8;
        if (cell >= 3) {
            pos->vx = left + 0x62;
        }
        pos->vy = 11;
    } else if (cell < 15) {
        pos->vx = (cell - 6) * 30 + 8;
        pos->vy = 0x29;
    } else {
        pos->vx = (cell - 15) * 30 + 8;
        pos->vy = 0x47;
    }
    pos->vx += x;
    pos->vy += y;
}

/* Draws the grid's backdrop, drawn behind its cells: a 288x116 picture at (x, y) in three SPRTs from the 8-bit
 * pages at (512, 0), (576, 0) and (640, 0), row 0x78: 60 columns from u 0x44, then 128 and 100 from u 0. */
void drawGridBackdrop(u_long *ot, s32 x, s32 y) {
    DR_TPAGE *tpage;
    SPRT *sprt;

    tpage = allocDrTpage(getTPage(1, 0, 512, 0));
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setXY0(sprt, x, y);
    setUV0(sprt, 0x44, 0x78);
    setWH(sprt, 0x3C, 0x74);
    sprt->clut = 0x3DD8;
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);

    tpage = allocDrTpage(getTPage(1, 0, 576, 0));
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setXY0(sprt, x + 0x3C, y);
    setUV0(sprt, 0, 0x78);
    setWH(sprt, 0x80, 0x74);
    sprt->clut = 0x3DD8;
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);

    tpage = allocDrTpage(getTPage(1, 0, 640, 0));
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setXY0(sprt, x + 0xBC, y);
    setUV0(sprt, 0, 0x78);
    setWH(sprt, 0x64, 0x74);
    sprt->clut = 0x3DD8;
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
}

/* Draws the grid's scrolling strip: a 112x16 strip (v 0xEC of the page at (640, 256), semi-transparent) moving
 * left with frame (a pixel a frame from x + 0xBD, wrapping every 256 frames), clipped to the 160x16 window at
 * (x + 0x40, y + 0x14); the draw area is set back to the whole buffer after it. */
void drawScrollingStrip(u_long *ot, s32 x, s32 y, s32 frame) {
    /* The match depends on the scroll in its own variable (one expression folds to x + 0xBD - frame) and on the
     * order of the SPRT's fields below; frame is an s32 cut to a byte here, as drawGrid passes it unmasked. */
    s32 scroll = (u8)frame - 0xBD;
    s32 left = x - scroll;
    RECT area;
    RECT window;
    DR_TPAGE *tpage;
    SPRT *sprt;

    getDrawBufferRect(&area);
    AddPrim(ot, allocDrArea(&area));
    tpage = allocDrTpage(getTPage(0, 1, 640, 0));
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setXY0(sprt, left, y + 0x14);
    setUV0(sprt, 0, 0xEC);
    sprt->clut = 0x3D72;
    setWH(sprt, 0x70, 0x10);
    setSemiTrans(sprt, 1);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    getDrawBufferSubRect(&window, x + 0x40, y + 0x14, 0xA0, 0x10);
    if (window.h > 0) {
        AddPrim(ot, allocDrArea(&window));
    }
}

/* The select screen's drawSideStrips: three strips of 16 x 0x7C texels a side (page 0xA), scrolling with frame
 * (down on the right at x 0x138, up on the left at x 8) and opening to their full width over the first 8 frames,
 * then the two dark bars beside them. */
void drawSelectSideStrips(u_long *ot, s32 frame) {
    s32 halfWidth = frame;
    s32 i;
    POLY_F4 *bar;

    if (halfWidth > 8) {
        halfWidth = 8;
    }
    for (i = 0; i < 3; i++) {
        POLY_FT4 *poly = allocPolyFT4();
        s32 y = i * 0x80 + (frame & 0x7F);

        setRGB0(poly, 0x80, 0x80, 0x80);
        setXYWH(poly, 0x138 - halfWidth, y - 0x80, halfWidth * 2, 0x80);
        setUV4(poly, 0xC8, 0x78, 0xD8, 0x78, 0xC8, 0xF4, 0xD8, 0xF4);
        poly->tpage = 0xA;
        poly->clut = 0x3C72;
        SetSemiTrans(poly, 0);
        AddPrim(ot, poly);
    }
    for (i = 0; i < 3; i++) {
        POLY_FT4 *poly = allocPolyFT4();
        s32 y = i * 0x80 - (frame & 0x7F);

        setRGB0(poly, 0x80, 0x80, 0x80);
        setXYWH(poly, 8 - halfWidth, y, halfWidth * 2, 0x80);
        setUV4(poly, 0xD8, 0x78, 0xE8, 0x78, 0xD8, 0xF4, 0xE8, 0xF4);
        poly->tpage = 0xA;
        poly->clut = 0x3CB2;
        SetSemiTrans(poly, 0);
        AddPrim(ot, poly);
    }
    bar = allocPolyF4();
    setRGB0(bar, 0, 0, 0);
    setXY4(bar, 2, 0, 14, 0, 2, 0xFF, 14, 0xFF);
    SetSemiTrans(bar, 1);
    AddPrim(ot, bar);
    bar = allocPolyF4();
    setRGB0(bar, 0, 0, 0);
    setXY4(bar, 0x132, 0, 0x13E, 0, 0x132, 0xFF, 0x13E, 0xFF);
    SetSemiTrans(bar, 1);
    AddPrim(ot, bar);
    AddPrim(ot, allocDrTpage(0x15));
}

/* Draws grid entry index's portrait (108 x 120, an 8-bit picture: GRID_CELLS' picture 0-15 on the pages
 * from x 320 at y 256, 16 and up from x 384 at y 0, eight to a row, two rows) at (x, y). side is unused. */
void drawCharacterPortrait(u_long *ot, s32 x, s32 y, s32 index, s32 side) {
    /* The match depends on picture being an s16 (lh; an s32 reads it with lhu). */
    s16 picture = GRID_CELLS[index].picture;
    SPRT *sprt = allocSprt();
    DR_TPAGE *tpage;
    s32 column; /* the portrait's place in its row */
    s32 v;

    setXY0(sprt, x, y);
    if (picture < 8) {
        column = picture;
        tpage = allocDrTpage(getTPage(1, 0, 320 + (column * 54 & 0x3C0), 256));
        v = 0;
    } else if (picture < 16) {
        column = picture - 8;
        tpage = allocDrTpage(getTPage(1, 0, 320 + (column * 54 & 0x3C0), 256));
        v = 120;
    } else if (picture < 21) {
        column = picture - 16;
        tpage = allocDrTpage(getTPage(1, 0, 384 + (column * 54 & 0x3C0), 0));
        v = 0;
    } else {
        column = picture - 21;
        tpage = allocDrTpage(getTPage(1, 0, 384 + (column * 54 & 0x3C0), 0));
        v = 120;
    }
    sprt->u0 = column * 108 & 0x7F;
    sprt->v0 = v;
    if (picture < 16) {
        sprt->clut = getClut(320, 496 + picture);
    } else {
        sprt->clut = getClut(384, 232 + picture);
    }
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setWH(sprt, 108, 120);
    setSemiTrans(sprt, 0);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
}

/* The dark band behind the left side's cell plate: shades the screen from its left edge to a half circle of
 * radius 12 (half the plate's height) around (x, y), the plate's right end: 16 black semi-transparent quads, one
 * per 1/32 turn of the arc from -1/4 to 1/4 turn. The match depends on each end's x and y computed right after
 * its table reads (sched1 then keeps the reversed counter's decrement before the second end's sin read). */
void drawLeftPlateShade(u_long *ot, s32 x, s32 y) {
    s32 i;

    for (i = 0; i < 16; i++) {
        s32 from = (i - 8) * 0x80;
        s32 to = (i - 7) * 0x80;
        s32 cos0 = COS_SIN_TABLE[from & 0xFFF].cos;
        s32 sin0 = COS_SIN_TABLE[from & 0xFFF].sin;
        s32 x0 = x + cos0 / 340;
        s32 y0 = y + sin0 / 340;
        s32 cos1 = COS_SIN_TABLE[to & 0xFFF].cos;
        s32 sin1 = COS_SIN_TABLE[to & 0xFFF].sin;
        s32 x1 = x + cos1 / 340;
        s32 y1 = y + sin1 / 340;
        POLY_F4 *quad = allocPolyF4();

        quad->r0 = 0;
        quad->g0 = 0;
        quad->b0 = 0;
        quad->x0 = x0;
        quad->y0 = y0;
        quad->x1 = 0;
        quad->y1 = y0;
        quad->x2 = x1;
        quad->y2 = y1;
        quad->x3 = 0;
        quad->y3 = y1;
        SetSemiTrans(quad, 1);
        AddPrim(ot, quad);
    }
    AddPrim(ot, allocDrTpage(0x15));
}

/* drawLeftPlateShade's mirror for the right side's plate: shades the screen from its right edge (SCREEN_WIDTH)
 * to the half circle of radius 12 around (x, y). The match depends on each end's x and y computed right after
 * its table reads, as there. */
void drawRightPlateShade(u_long *ot, s32 x, s32 y) {
    s32 i;

    for (i = 0; i < 16; i++) {
        s32 from = (i - 8) * 0x80;
        s32 to = (i - 7) * 0x80;
        s32 cos0 = COS_SIN_TABLE[from & 0xFFF].cos;
        s32 sin0 = COS_SIN_TABLE[from & 0xFFF].sin;
        s32 x0 = x - cos0 / 340;
        s32 y0 = y + sin0 / 340;
        s32 cos1 = COS_SIN_TABLE[to & 0xFFF].cos;
        s32 sin1 = COS_SIN_TABLE[to & 0xFFF].sin;
        s32 x1 = x - cos1 / 340;
        s32 y1 = y + sin1 / 340;
        POLY_F4 *quad = allocPolyF4();

        quad->r0 = 0;
        quad->g0 = 0;
        quad->b0 = 0;
        quad->x0 = x0;
        quad->y0 = y0;
        quad->x1 = SCREEN_WIDTH;
        quad->y1 = y0;
        quad->x2 = x1;
        quad->y2 = y1;
        quad->x3 = SCREEN_WIDTH;
        quad->y3 = y1;
        SetSemiTrans(quad, 1);
        AddPrim(ot, quad);
    }
    AddPrim(ot, allocDrTpage(0x15));
}

/* Draws entry index's picture (128 x 24, from GRID_CELLS) sliding in from the left with frame, then
 * drawLeftPlateShade at its x and drawCharacterPortrait for the entry. */
void drawLeftCellInfo(u_long *ot, s32 index, s32 frame) {
    DR_TPAGE *tpage;
    SPRT *sprt;
    s32 picture;
    s32 x;
    s32 clutX;
    s32 right; /* the picture sits in the right half of its page */

    /* The match depends on the halfword read as u16 and cast to s16 into an s32 (lhu and two shifts, and an
     * SImode % 10), and below on the u flag kept in a local (as an expression, fold turns it into a branch). */
    picture = (s16)GRID_CELLS[index].picture;
    tpage = allocDrTpage(picture >= 10 ? 13 : 12);
    sprt = allocSprt();
    x = (frame - 16) * 16;
    if (x > 0x90) {
        x = 0x90;
    }
    right = picture < 10 || picture >= 20;
    setXY0(sprt, x - 0x80, 100);
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setUV0(sprt, right << 7, (picture % 10) * 24);
    clutX = picture >= 16 ? 0x310 : 0x300;
    sprt->clut = getClut(clutX, 0xF0 + (picture & 0xF));
    setWH(sprt, 0x80, 0x18);
    setSemiTrans(sprt, 0);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    drawLeftPlateShade(ot, x, 0x70);
    x = frame * 8;
    if (x > 0x80) {
        x = 0x80;
    }
    drawCharacterPortrait(ot, x - 0x6C, 0xC, index, 0);
}

/* As drawLeftCellInfo from the right: entry index's picture slides in from the right edge (0x140) with frame,
 * then drawRightPlateShade at its x and drawCharacterPortrait for the entry. */
void drawRightCellInfo(u_long *ot, s32 index, s32 frame) {
    DR_TPAGE *tpage;
    SPRT *sprt;
    s32 picture;
    s32 slide;
    s32 x;
    s32 clutX;
    s32 right; /* the picture sits in the right half of its page */

    /* The match depends on the halfword read as u16 and cast to s16 into an s32, and on the u flag kept in a
     * local, as in drawLeftCellInfo. */
    picture = (s16)GRID_CELLS[index].picture;
    tpage = allocDrTpage(picture >= 10 ? 13 : 12);
    sprt = allocSprt();
    slide = (frame - 16) * 16;
    if (slide > 0x90) {
        slide = 0x90;
    }
    x = 0x140 - slide;
    right = picture < 10 || picture >= 20;
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setXY0(sprt, x, 0x10);
    setUV0(sprt, right << 7, (picture % 10) * 24);
    clutX = picture >= 16 ? 0x310 : 0x300;
    sprt->clut = getClut(clutX, 0xF0 + (picture & 0xF));
    setWH(sprt, 0x80, 0x18);
    setSemiTrans(sprt, 0);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    drawRightPlateShade(ot, x, 0x1C);
    slide = frame * 8;
    if (slide > 0x80) {
        slide = 0x80;
    }
    drawCharacterPortrait(ot, 0x140 - slide, 0x21, index, 1);
}

/* Draws an 8-step gauge at pos: (level + 1) orange steps of 11, filled from the right, over a black
 * 0x58 x 13 bar. */
void drawGaugeFromRight(u_long *ot, DVECTOR pos, s32 level) {
    DR_TPAGE *tpage;
    TILE *tile;
    s32 width;

    tpage = allocDrTpage(5);
    tile = allocTile();
    setRGB0(tile, 0xFF, 0x80, 0);
    width = (level + 1) * 11;
    setXY0(tile, pos.vx + 0x5C - width, pos.vy + 0xF);
    setWH(tile, width, 0xD);
    SetSemiTrans(tile, 0);
    AddPrim(ot, tile);
    tile = allocTile();
    setRGB0(tile, 0, 0, 0);
    setXY0(tile, pos.vx + 4, pos.vy + 0xF);
    setWH(tile, 0x58, 0xD);
    SetSemiTrans(tile, 0);
    AddPrim(ot, tile);
    AddPrim(ot, tpage);
}

/* Draws an 8-step gauge at pos: (level + 1) orange steps of 11, filled from the left, over a black
 * 0x58 x 13 bar. */
void drawGaugeFromLeft(u_long *ot, DVECTOR pos, s32 level) {
    DR_TPAGE *tpage;
    TILE *tile;
    s32 width;

    tpage = allocDrTpage(5);
    tile = allocTile();
    setRGB0(tile, 0xFF, 0x80, 0);
    width = (level + 1) * 11;
    setXY0(tile, pos.vx + 4, pos.vy + 0xF);
    setWH(tile, width, 0xD);
    SetSemiTrans(tile, 0);
    AddPrim(ot, tile);
    tile = allocTile();
    setRGB0(tile, 0, 0, 0);
    setXY0(tile, pos.vx + 4, pos.vy + 0xF);
    setWH(tile, 0x58, 0xD);
    SetSemiTrans(tile, 0);
    AddPrim(ot, tile);
    AddPrim(ot, tpage);
}

/* Draws the character grid at (x, y) with the sides' cursors on cell0 and cell1 (-1 for none; sprite 3 for a
 * computer's cursor, else 0 and 1, lightened by the pick's flash), the cover of each cell not pickable, the
 * backdrop, the strips and the title; in a versus pick the gauge panels slide down while their side picks (out
 * once it has picked) with each side's gauge; then the info of each cursor's cell while it is pickable. */
void CharacterSelectTask_drawGrid(CharacterSelectTask *task, u_long *ot, s32 x, s32 y, s32 cell0, s32 cell1,
                                  s32 frame) {
    DVECTOR pos;
    s32 cell;

    drawSelectSideStrips(ot, frame);
    if (cell0 >= 0) {
        getCellPosition(&pos, x, y, cell0);
        if (task->sides[0].computer) {
            drawSelectSpriteShaded(ot, &pos, 3, task->sides[0].pickFlash + 0x80, 0);
        } else {
            drawSelectSpriteShaded(ot, &pos, 0, task->sides[0].pickFlash + 0x80, 0);
        }
    }
    if (cell1 >= 0) {
        getCellPosition(&pos, x, y, cell1);
        if (task->sides[1].computer) {
            drawSelectSpriteShaded(ot, &pos, 3, task->sides[1].pickFlash + 0x80, 0);
        } else {
            drawSelectSpriteShaded(ot, &pos, 1, task->sides[1].pickFlash + 0x80, 0);
        }
    }
    for (cell = 0; cell < CHARACTER_COUNT; cell++) {
        if (task->pickable[cell] == 0) {
            getCellPosition(&pos, x, y, cell);
            drawSelectSprite(ot, &pos, 2, 0);
        }
    }
    drawGridBackdrop(ot, x, y);
    drawScrollingStrip(ot, x, y, frame);
    pos.vx = x + 100;
    pos.vy = y + 14;
    drawSelectSprite(ot, &pos, 4, 0);
    if ((task->selectFlags & (SELECT_VERSUS | SELECT_BONUS)) == SELECT_VERSUS) {
        if (task->sides[0].picked) {
            if (--task->sides[0].gaugeSlide < 0) {
                task->sides[0].gaugeSlide = 0;
            }
        } else if (++task->sides[0].gaugeSlide >= 16) {
            task->sides[0].gaugeSlide = 15;
        }
        pos.vx = x + 7;
        /* the match depends on the shift: `* 4` loads gaugeSlide whole (lw), the game reads its low half */
        pos.vy = y - 25 + (task->sides[0].gaugeSlide << 2);
        drawSelectSpriteShaded(ot, &pos, 5, task->sides[0].gaugeFlash + 0x80, 0);
        drawGaugeFromRight(ot, pos, task->sides[0].gauge);
        if (task->sides[1].picked) {
            if (--task->sides[1].gaugeSlide < 0) {
                task->sides[1].gaugeSlide = 0;
            }
        } else if (++task->sides[1].gaugeSlide >= 16) {
            task->sides[1].gaugeSlide = 15;
        }
        pos.vx = x + 0xB9;
        pos.vy = y - 25 + (task->sides[1].gaugeSlide << 2);
        drawSelectSpriteShaded(ot, &pos, 6, task->sides[1].gaugeFlash + 0x80, 0);
        drawGaugeFromLeft(ot, pos, task->sides[1].gauge);
    }
    /* pickable[-1] is read before the test, as the game does */
    if (task->pickable[cell0] == 1 && cell0 >= 0) {
        drawLeftCellInfo(ot, cell0, ++task->sides[0].cellFrame);
    }
    if (task->pickable[cell1] == 1 && cell1 >= 0) {
        drawRightCellInfo(ot, cell1, ++task->sides[1].cellFrame);
    }
}

/* Draws the select screen's background: five 64 by 240 strips across the screen, strip i from the 4-bit
 * texels at VRAM x 704 + i * 16 (u i * 64 of its page), clut 0x3C32, in neutral gray. task is unused. */
void drawSelectBackground(CharacterSelectTask *task, u_long *ot) {
    s32 i;

    for (i = 0; i < 5; i++) {
        DR_TPAGE *tpage = allocDrTpage(getTPage(0, 0, 704 + i * 16, 0));
        SPRT *sprt = allocSprt();

        setRGB0(sprt, 0x80, 0x80, 0x80);
        setXY0(sprt, i * 64, 0);
        setUV0(sprt, i * 64, 0);
        sprt->clut = 0x3C32;
        setWH(sprt, 64, 240);
        AddPrim(ot, sprt);
        AddPrim(ot, tpage);
    }
}

/* The single fight select's side strips (drawn only when GAME_STATE.singleFight), drawSelectSideStrips' shape: three
 * 16 x 0x80 strips a side, 0xA0 apart (pages 7 and 6), scrolling by one a frame (down on the right at x 0x138, up on
 * the left at x 8) and opening to their full width over the first 8 frames, then the two dark bars beside them. The
 * match depends on one poly variable for both loops (a pseudo set in two blocks, so global) and on the scroll read
 * as a u16. */
void drawSingleFightSideStrips(u_long *ot, s32 frame) {
    s32 halfWidth = frame;
    s32 i;
    POLY_FT4 *poly;
    POLY_F4 *bar;

    if (halfWidth > 8) {
        halfWidth = 8;
    }
    if (++SINGLE_FIGHT_STRIP_SCROLL >= 0xA0) {
        SINGLE_FIGHT_STRIP_SCROLL = 0;
    }
    for (i = 0; i < 3; i++) {
        poly = allocPolyFT4();
        setRGB0(poly, 0x80, 0x80, 0x80);
        setXYWH(poly, 0x138 - halfWidth, (u16)SINGLE_FIGHT_STRIP_SCROLL + i * 0xA0 - 0xA0, halfWidth * 2, 0x80);
        setUV4(poly, 0xE8, 0, 0xF8, 0, 0xE8, 0xA0, 0xF8, 0xA0);
        poly->tpage = 7;
        poly->clut = 0x3D58;
        SetSemiTrans(poly, 0);
        AddPrim(ot, poly);
    }
    for (i = 0; i < 3; i++) {
        poly = allocPolyFT4();
        setRGB0(poly, 0x80, 0x80, 0x80);
        setXYWH(poly, 8 - halfWidth, i * 0xA0 - (u16)SINGLE_FIGHT_STRIP_SCROLL, halfWidth * 2, 0x80);
        setUV4(poly, 0xE8, 0, 0xF8, 0, 0xE8, 0xA0, 0xF8, 0xA0);
        poly->tpage = 6;
        poly->clut = 0x3D18;
        SetSemiTrans(poly, 0);
        AddPrim(ot, poly);
    }
    bar = allocPolyF4();
    setRGB0(bar, 0, 0, 0);
    setXY4(bar, 2, 0, 14, 0, 2, 0xFF, 14, 0xFF);
    SetSemiTrans(bar, 1);
    AddPrim(ot, bar);
    bar = allocPolyF4();
    setRGB0(bar, 0, 0, 0);
    setXY4(bar, 0x132, 0, 0x13E, 0, 0x132, 0xFF, 0x13E, 0xFF);
    SetSemiTrans(bar, 1);
    AddPrim(ot, bar);
    AddPrim(ot, allocDrTpage(0x15));
}

/* Draws sprites 7, 14 (for a rookie: CharacterTamers.rookie of the left side's character) and 16 of
 * SELECT_SPRITES at (x, y) in ot. */
void func_8006F274(u_long *ot, s32 x, s32 y, s32 rookie) {
    DVECTOR pos;

    pos.vx = x;
    pos.vy = y;
    drawSelectSprite(ot, &pos, 7, 0);
    if (rookie) {
        pos.vx = x + 0x3A;
        pos.vy = y + 0x30;
        drawSelectSprite(ot, &pos, 14, 0);
    }
    pos.vx = x + 0xA;
    pos.vy = y + 8;
    drawSelectSprite(ot, &pos, 16, 0);
}

/* Draws sprites 8, 15 (for a rookie, as func_8006F274) and 17 of SELECT_SPRITES at (x, y) in ot, for the right
 * side. */
void func_8006F31C(u_long *ot, s32 x, s32 y, s32 rookie) {
    DVECTOR pos;

    pos.vx = x;
    pos.vy = y;
    drawSelectSprite(ot, &pos, 8, 0);
    if (rookie) {
        pos.vx = x + 0xF;
        pos.vy = y + 0x30;
        drawSelectSprite(ot, &pos, 15, 0);
    }
    pos.vx = x + 0xF;
    pos.vy = y + 8;
    drawSelectSprite(ot, &pos, 17, 0);
}

/* A sprite of the select screens (SELECT_SPRITES, then ARENA_PICTURES by arena): its place and size in the
 * texture page, its palette and the page. */
typedef struct SelectSprite {
    /* 0x0 */ u8 u;
    /* 0x1 */ u8 v;
    /* 0x2 */ u8 w;
    /* 0x3 */ u8 h;
    /* 0x4 */ u16 clut;
    /* 0x6 */ u16 tpage;
} SelectSprite;

/* The selection screens' panels, portraits and labels. */
static const SelectSprite SELECT_SPRITES[23] = {
    { 120, 0, 32, 32, getClut(800, 243), getTPage(0, 0, 640, 0) },
    { 88, 0, 32, 32, getClut(800, 244), getTPage(0, 0, 640, 0) },
    { 56, 0, 32, 32, getClut(800, 246), getTPage(0, 0, 640, 0) },
    { 56, 32, 32, 32, getClut(800, 248), getTPage(0, 0, 640, 0) },
    { 152, 0, 88, 24, getClut(800, 247), getTPage(0, 0, 640, 0) },
    { 56, 64, 96, 32, getClut(816, 241), getTPage(0, 0, 640, 0) },
    { 152, 64, 96, 32, getClut(816, 240), getTPage(0, 0, 640, 0) },
    { 0, 0, 152, 176, getClut(384, 240), getTPage(0, 0, 384, 0) },
    { 0, 0, 152, 176, getClut(384, 241), getTPage(0, 0, 448, 0) },
    { 152, 0, 80, 120, getClut(384, 242), getTPage(0, 0, 384, 0) },
    { 152, 0, 80, 120, getClut(384, 243), getTPage(0, 0, 448, 0) },
    { 0, 80, 72, 16, getClut(384, 247), getTPage(0, 0, 512, 0) },
    { 72, 80, 72, 16, getClut(384, 247), getTPage(0, 0, 512, 0) },
    { 0, 96, 120, 16, getClut(384, 248), getTPage(0, 0, 512, 0) },
    { 0, 0, 80, 104, getClut(320, 506), getTPage(1, 0, 320, 256) },
    { 0, 0, 80, 104, getClut(320, 507), getTPage(1, 0, 384, 256) },
    { 0, 0, 128, 144, getClut(320, 508), getTPage(1, 0, 448, 256) },
    { 0, 0, 128, 144, getClut(320, 509), getTPage(1, 0, 512, 256) },
    { 0, 0, 72, 128, getClut(320, 510), getTPage(1, 0, 576, 256) },
    { 0, 0, 72, 128, getClut(320, 511), getTPage(1, 0, 640, 256) },
    { 0, 0, 128, 128, getClut(320, 510), getTPage(1, 0, 576, 256) },
    { 0, 0, 128, 128, getClut(320, 511), getTPage(1, 0, 640, 256) },
    { 0, 0, 144, 104, getClut(320, 505), getTPage(0, 0, 640, 0) },
};

/* The arena previews in fight and bonus game order. */
static const SelectSprite ARENA_PICTURES[ARENA_FIGHT_COUNT + BONUS_GAME_COUNT] = {
    { 0, 0, 80, 64, getClut(768, 496), getTPage(1, 0, 896, 0) },
    { 0, 64, 80, 64, getClut(768, 497), getTPage(1, 0, 896, 0) },
    { 0, 128, 80, 64, getClut(768, 498), getTPage(1, 0, 896, 0) },
    { 0, 192, 80, 64, getClut(768, 499), getTPage(1, 0, 896, 0) },
    { 80, 128, 80, 64, getClut(768, 500), getTPage(1, 0, 896, 0) },
    { 80, 192, 80, 64, getClut(768, 501), getTPage(1, 0, 896, 0) },
    { 32, 192, 80, 64, getClut(768, 502), getTPage(1, 0, 960, 0) },
    { 0, 168, 80, 64, getClut(768, 503), getTPage(1, 0, 768, 256) },
    { 80, 168, 80, 64, getClut(768, 504), getTPage(1, 0, 768, 256) },
    { 32, 168, 80, 64, getClut(768, 505), getTPage(1, 0, 832, 256) },
};

/* Corners of the zooming arena picture relative to its center. */
extern const VECTOR D_80064B88[4] = {
    { -76, -40, 0 },
    { 75, -40, 0 },
    { -76, 39, 0 },
    { 75, 39, 0 },
};

/* The arena pick's animation (ARENA_STEP_*) and drawing. Up to the confirmation it slides the pick in and
 * opens the picture of the arena (ARENA_PICTURES); then a picture zooms out and the screen fades to black,
 * and the scene goes to its fade. The pick's sprites take rect's x and y as their position: the game keeps
 * one stack slot for both. The match depends on pictureHalfHeight being a plain int (through the s32 typedef,
 * narrowing the picture's bottom y to a short reassociates it as (y + 0x2B) - h), on one variable for the
 * scale and on the translation being set before the scale words. */
void CharacterSelectTask_drawArena(CharacterSelectTask *task, u_long *ot) {
    switch (task->arenaStep) {
    case ARENA_STEP_INIT:
        task->arenaSlide = 0;
        task->arenaY = 0x72;
        task->pictureHalfHeight = 0;
        task->arenaSlideFrames = 0;
        task->arenaFrame = 0;
        break;
    case ARENA_STEP_SLIDE_IN:
        task->arenaSlide += 8;
        if (task->arenaSlide > 0xA0) {
            task->arenaSlide = 0xA0;
            task->arenaStep++;
            soundControlPlaySound(&SOUND_CONTROL, 0x5D, 0);
        }
        task->arenaSlideFrames++;
        break;
    case ARENA_STEP_OPEN_PICTURE:
        task->pictureHalfHeight += 2;
        if (task->pictureHalfHeight > 0x20) {
            task->pictureHalfHeight = 0x20;
            task->arenaStep++;
        }
        break;
    case ARENA_STEP_CONFIRMED:
        task->arenaY += 8;
        if (task->arenaY > 0x100) {
            task->arenaY = 0x100;
        }
        if (--task->arenaSlideFrames < 0) {
            task->arenaSlideFrames = 0;
        }
        if (task->arenaY == 0x100 && task->arenaSlideFrames == 0) {
            task->arenaStep++;
        }
        /* fall through */
    case ARENA_STEP_PICK:
        task->arenaFrame++;
        break;
    case ARENA_STEP_ZOOM_INIT:
        task->zoomScale = 0x4000;
        task->zoomAngle = 0;
        task->blackLevel = 0;
        task->zoomFrames = 0;
        task->zoomBrightness = 0;
        task->arenaStep++;
        /* fall through */
    case ARENA_STEP_ZOOM_OUT:
        task->zoomScale -= 0x200;
        if (task->zoomScale < 0x1000) {
            task->zoomScale = 0x1000;
            task->zoomBrightness = 0x7F;
            task->arenaStep++;
            soundControlPlaySound(&SOUND_CONTROL, 0x5D, 0);
        }
        break;
    case ARENA_STEP_FADE_PICTURE:
        task->zoomBrightness -= 2;
        if (task->zoomBrightness < 0) {
            task->zoomBrightness = 0;
        }
        if (task->zoomFrames++ > 60) {
            task->arenaStep++;
        }
        break;
    case ARENA_STEP_BLACK_OUT:
        task->blackLevel += 8;
        if (task->blackLevel >= 0xFF) {
            task->blackLevel = 0xFF;
            task->arenaStep++;
        }
        task->zoomScale += 0x200;
        task->zoomAngle += 0x80;
        break;
    case ARENA_STEP_END:
        task->step = CHARACTER_SELECT_STEP_FADE_SONGS;
        break;
    }
    if (task->arenaStep >= ARENA_STEP_ZOOM_INIT) {
        if (task->blackLevel != 0) {
            DR_TPAGE *tpage = allocDrTpage(0x25);
            TILE *tile = allocTile();

            setRGB0(tile, task->blackLevel, task->blackLevel, task->blackLevel);
            setXY0(tile, 0, 0);
            setWH(tile, 320, 240);
            SetSemiTrans(tile, 1);
            AddPrim(ot, tile);
            AddPrim(ot, tpage);
        }
        {
            VECTOR corners[4];
            VECTOR screen[4];
            MatrixWords m;
            u32 scale;
            POLY_FT4 *poly;

            memcpy(corners, D_80064B88, sizeof(corners));
            scale = (u16)task->zoomScale;
            m.m.t[0] = 0xA0;
            m.m.t[1] = 0xA0;
            m.m.t[2] = 0;
            m.words[0] = scale;
            m.words[1] = 0;
            m.words[2] = scale;
            m.words[3] = 0;
            m.words[4] = scale;
            matrixRotateZ(&m.m, task->zoomAngle);
            matrixTransformVecs(&m.m, screen, corners, 4);
            poly = allocPolyFT4();
            setXY4(poly, screen[0].vx, screen[0].vy, screen[1].vx, screen[1].vy, screen[2].vx, screen[2].vy,
                   screen[3].vx, screen[3].vy);
            setUV4(poly, 0, 0, 0x97, 0, 0, 0x4F, 0x97, 0x4F);
            setRGB0(poly, task->zoomBrightness + 0x80, task->zoomBrightness + 0x80, task->zoomBrightness + 0x80);
            poly->tpage = 0x88;
            poly->clut = 0x3D98;
            setSemiTrans(poly, 1);
            AddPrim(ot, poly);
        }
    } else {
        RECT rect;

        rect.x = task->arenaSlide - 0x50;
        rect.y = task->arenaY;
        drawSelectSprite(ot, (DVECTOR *)&rect, 9, 0);
        rect.x = 320 - task->arenaSlide;
        drawSelectSprite(ot, (DVECTOR *)&rect, 10, 0);
        if (task->pictureHalfHeight > 0) {
            const SelectSprite *picture = &ARENA_PICTURES[task->arena];
            POLY_FT4 *poly = allocPolyFT4();

            setRGB0(poly, 0x80, 0x80, 0x80);
            setXYWH(poly, 0x78, task->arenaY + 0x2B - task->pictureHalfHeight, 0x50, task->pictureHalfHeight * 2);
            setUVWH(poly, picture->u, picture->v, 0x4F, 0x3F);
            poly->tpage = picture->tpage;
            poly->clut = picture->clut;
            SetSemiTrans(poly, 0);
            AddPrim(ot, poly);
        }
        getDrawBufferRect(&rect);
        AddPrim(ot, allocDrArea(&rect));
        if (task->arenaSlide == 0xA0) {
            rect.x = 0xE8 - (u8)task->arenaFrame;
            rect.y = task->arenaY + 0x5A;
            drawSelectSprite(ot, (DVECTOR *)&rect, 13, 0);
        }
        getDrawBufferSubRect(&rect, 0x5A, task->arenaY + 0x5A, 0x8C, 0x12);
        if (rect.h > 0) {
            AddPrim(ot, allocDrArea(&rect));
        }
        rect.x = task->arenaSlide - 0x48;
        rect.y = task->arenaY + 0x5A;
        drawSelectSpriteShaded(ot, (DVECTOR *)&rect, 11, 0x80, 0);
        rect.x = 320 - task->arenaSlide;
        drawSelectSpriteShaded(ot, (DVECTOR *)&rect, 12, 0x80, 0);
    }
}

/* The arena pick, while its step is ARENA_STEP_PICK: plays sounds 0x27, 0x28 and 0x29 in turn (0x29 again
 * every 300 frames), left and right step through the arenas (a fight's 0 to 5, the boss's too once a run was
 * won; with SELECT_BONUS the bonus games, skipping those not unlocked yet) and the confirm
 * button confirms it.
 * The match depends on save.bonusGamesUnlocked being a u32 (with an s32 mask, fold turns the bit test into a
 * shift of the mask) and on each loop having its own counter. */
void CharacterSelectTask_pickArena(CharacterSelectTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;
    u32 pressed = padManagerGetPressed(pads, -1);
    u32 repeated = padManagerGetRepeated(pads, -1);
    s32 first;
    s32 last;

    if (task->arenaStep != ARENA_STEP_PICK) {
        return;
    }
    if (--task->voiceWait < 0) {
        task->voiceWait = 0;
    }
    task->voiceWait--;
    switch (task->voiceStep) {
    case 0:
        task->voiceWait = 60;
        break;
    case 1:
        if (task->voiceWait == 0) {
            task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x27, 0);
            task->voiceStep++;
        }
        break;
    case 2:
        if (!isSoundPlaying(task->sound)) {
            task->voiceWait = 90;
            task->voiceStep++;
        }
        break;
    case 3:
        if (task->voiceWait == 0) {
            task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x28, 0);
            task->voiceStep++;
        }
        break;
    case 4:
        if (!isSoundPlaying(task->sound)) {
            task->voiceWait = 300;
            task->voiceStep++;
        }
        break;
    case 5:
        if (task->voiceWait == 0) {
            task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x29, 0);
            task->voiceStep = 4;
        }
        break;
    case 7:
        if (isSoundPlaying(task->sound) == 1) {
            stopSound(task->sound);
        }
        task->voiceStep++;
        break;
    }
    first = 0;
    last = ARENA_PICK_COUNT - 1;
    if (GAME_STATE.save.cleared & 0xFFF) {
        last = ARENA_BOSS;
    }
    if (task->selectFlags & SELECT_BONUS) {
        first = ARENA_BONUS;
        last = ARENA_BONUS + BONUS_GAME_COUNT - 1;
    }
    if (repeated & (PAD_LEFT | PAD_RIGHT)) {
        soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_CURSOR, 0);
    }
    if (!(task->selectFlags & SELECT_BONUS)) {
        if (repeated & PAD_LEFT) {
            if (--task->arena < first) {
                task->arena = last;
            }
        }
        if (repeated & PAD_RIGHT) {
            if (++task->arena > last) {
                task->arena = first;
            }
        }
    } else {
        if (repeated & PAD_LEFT) {
            s32 i;

            for (i = 0; i < BONUS_GAME_COUNT; i++) {
                if (--task->arena < first) {
                    task->arena = last;
                }
                if (GAME_STATE.save.bonusGamesUnlocked & ARENA_BIT(task->arena)) {
                    break;
                }
            }
        }
        if (repeated & PAD_RIGHT) {
            s32 i;

            for (i = 0; i < BONUS_GAME_COUNT; i++) {
                if (++task->arena > last) {
                    task->arena = first;
                }
                if (GAME_STATE.save.bonusGamesUnlocked & ARENA_BIT(task->arena)) {
                    break;
                }
            }
        }
    }
    if (pressed & PAD_CONFIRM) {
        soundControlPlaySound(&SOUND_CONTROL, SOUND_MENU_CONFIRM, 0);
        task->arenaStep = ARENA_STEP_CONFIRMED;
    }
}

/* An object with a model at 0x84; nothing references func_8006FE5C. */
typedef struct Unk8006FE5C {
    /* 0x00 */ u8 unk0[0x84];
    /* 0x84 */ Model *model;
} Unk8006FE5C;

/* Animates the model at 0x84 and draws it in camera. */
void func_8006FE5C(Unk8006FE5C *object, Camera *camera) {
    Model *model = object->model;

    modelUpdateAnimation(model);
    SCENE_OBJECT_INVALIDATE(&model->group.object);
    sceneObjectDrawInView(&model->group.object, camera);
}

/* Draws SELECT_SPRITES[sprite] at pos: a POLY_FT4 mirrored left to right when poly is set, else a SPRT. */
void drawSelectSprite(u_long *ot, DVECTOR *pos, s32 sprite, s32 poly) {
    /* The match depends on the table in its own local: its address is set before the index's shift. */
    const SelectSprite *sprites = SELECT_SPRITES;
    const SelectSprite *image = &sprites[sprite];

    if (poly) {
        POLY_FT4 *quad = allocPolyFT4();

        setRGB0(quad, 0x80, 0x80, 0x80);
        quad->x0 = pos->vx;
        quad->y0 = pos->vy;
        quad->x1 = pos->vx + image->w;
        quad->y1 = pos->vy;
        quad->x2 = pos->vx;
        quad->y2 = pos->vy + image->h;
        quad->x3 = pos->vx + image->w;
        quad->y3 = pos->vy + image->h;
        quad->u0 = quad->u2 = image->u + image->w - 1;
        quad->u1 = quad->u3 = image->u - 1;
        quad->v0 = quad->v1 = image->v;
        quad->v2 = quad->v3 = image->v + image->h;
        quad->tpage = image->tpage;
        quad->clut = image->clut;
        AddPrim(ot, quad);
    } else {
        DR_TPAGE *tpage = allocDrTpage(image->tpage);
        SPRT *sprt = allocSprt();

        setRGB0(sprt, 0x80, 0x80, 0x80);
        sprt->x0 = pos->vx;
        sprt->y0 = pos->vy;
        sprt->u0 = image->u;
        sprt->v0 = image->v;
        sprt->clut = image->clut;
        sprt->w = image->w;
        sprt->h = image->h;
        AddPrim(ot, sprt);
        AddPrim(ot, tpage);
    }
}

/* drawSelectSprite with a grey of shade instead of 0x80. */
void drawSelectSpriteShaded(u_long *ot, DVECTOR *pos, s32 sprite, s32 shade, s32 poly) {
    const SelectSprite *sprites = SELECT_SPRITES;
    const SelectSprite *image = &sprites[sprite];

    if (poly) {
        POLY_FT4 *quad = allocPolyFT4();

        setRGB0(quad, shade, shade, shade);
        quad->x0 = pos->vx;
        quad->y0 = pos->vy;
        quad->x1 = pos->vx + image->w;
        quad->y1 = pos->vy;
        quad->x2 = pos->vx;
        quad->y2 = pos->vy + image->h;
        quad->x3 = pos->vx + image->w;
        quad->y3 = pos->vy + image->h;
        quad->u0 = quad->u2 = image->u + image->w - 1;
        quad->u1 = quad->u3 = image->u - 1;
        quad->v0 = quad->v1 = image->v;
        quad->v2 = quad->v3 = image->v + image->h;
        quad->tpage = image->tpage;
        quad->clut = image->clut;
        AddPrim(ot, quad);
    } else {
        DR_TPAGE *tpage = allocDrTpage(image->tpage);
        SPRT *sprt = allocSprt();

        setRGB0(sprt, shade, shade, shade);
        sprt->x0 = pos->vx;
        sprt->y0 = pos->vy;
        sprt->u0 = image->u;
        sprt->v0 = image->v;
        sprt->clut = image->clut;
        sprt->w = image->w;
        sprt->h = image->h;
        AddPrim(ot, sprt);
        AddPrim(ot, tpage);
    }
}

/* The sum 0 + 1 + ... + count - 1. */
u32 getTriangularSum(s32 count) {
    s32 i;
    u32 sum = 0;

    for (i = 0; i < count; i++) {
        sum += i;
    }
    return sum;
}

/* Update: keeps arg and runs the task's tick. */
void CharacterSelectTask::update(s32 arg) {
    this->updateArg = arg;
    tick(arg);
}
