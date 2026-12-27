#include "common.h"
#include "engine/game/sequencer.h"
#include "engine/cd/file_load.h"
#include "engine/debug/system_menu.h"
#include "engine/game/game_state.h"
#include "engine/game/loading_screen.h"
#include "engine/gfx/display.h"
#include "engine/gfx/fade.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"
#include "engine/system/handle_table.h"
#include "engine/system/memory.h"
#include "engine/system/ram_heap.h"
#include "engine/system/thread.h"
#include "engine/task/task.h"
#include "libetc.h"
#include "stdio.h"
#include "vtable.h"
#include "overlay.h"

/* The scenes the sequencer runs (appSequencerRunScene), each a task built in
 * an overlay; the names in quotes are the tasks'. */

/* Creates the boot logo ("Boot Logo"). */
Task *createBootLogoTask(void) {
    return bootLogoTaskInit(operatorNew(0x34), &SYSTEM_CONTEXT);
}

/* Creates the title ("Title Logo"); a result other than 0 starts the demo. */
Task *createTitleTask(void) {
    return titleLogoTaskInit(operatorNew(TITLE_LOGO_TASK_SIZE), &SYSTEM_CONTEXT);
}

/* Creates the select scene ("Character Select"): the characters, and the
 * arena or the bonus game, as GameState.selectFlags says. */
Task *createCharacterSelectTask(void) {
    return characterSelectTaskInit(operatorNew(0x234), &SYSTEM_CONTEXT, GAME_STATE.selectFlags);
}

/* Creates the fight scene ("game main process"): fights and bonus games; its
 * result is a FIGHT_RESULT_*. */
Task *createFightTask(void) {
    return gameMainTaskInit(operatorNew(0x64), &SYSTEM_CONTEXT);
}

/* Creates the guide of the bonus game ("Guide Logo"). */
Task *createBonusGuideTask(void) {
    return guideLogoTaskInit(operatorNew(0xA90), &SYSTEM_CONTEXT, GAME_STATE.bonusGame);
}

/* Creates the credits. */
Task *createCreditsTask(void) {
    return creditsTaskInit(operatorNew(0x44), &SYSTEM_CONTEXT);
}

/* Creates the ranking; its argument is 0 after the demo. */
Task *createRankingTask(void) {
    return rankingTaskInit(operatorNew(0x474), &SYSTEM_CONTEXT, !GAME_STATE.demo);
}

/* Creates the movie scene, which plays /a.str. */
Task *createMovieTask(void) {
    return movieTaskInit(operatorNew(0x28));
}

/* Creates the main menu ("MainMenu"): its result is a MAIN_MENU_CHOICE_*, or
 * another to go back. */
Task *createMainMenuTask(void) {
    return mainMenuTaskInit(operatorNew(0x90), 0);
}

/* Creates the options ("Option"). */
Task *createOptionTask(void) {
    return optionTaskInit(operatorNew(0x8C));
}

/* Creates the memory card scene that loads the save. */
Task *createLoadTask(void) {
    return memoryCardTaskInit(operatorNew(0x58), MEMORY_CARD_LOAD);
}

/* Creates the memory card scene that saves. */
Task *createSaveTask(void) {
    return memoryCardTaskInit(operatorNew(0x58), MEMORY_CARD_SAVE);
}

/* the name of the sequencer's task */
char D_80010108[24] __attribute__((section(".rodata"))) = "Application Sequencer";
/* the path of a scene's overlay on the disc */
char OVERLAY_PATH_FORMAT[16] __attribute__((section(".rodata"))) = "/bin/%s.bin";

/* The virtual table of AppSequencer. The header declares APP_SEQUENCER_VTABLE
 * with Task's entries only, so the definition, which also has the zero entry
 * g++ ends a table with, takes that symbol by an asm label. */
const TaskVtableData APP_SEQUENCER_VTABLE_DATA __asm__("APP_SEQUENCER_VTABLE") VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        { 0, 0, appSequencerDestroy },
        { 0, 0, appSequencerUpdate },
        { 0, 0, appSequencerSurvives },
    },
    VTABLE_END,
};

/* Builds the sequencer. With randomFights, it only runs random fights. */
AppSequencer *appSequencerInit(AppSequencer *this, s32 randomFights) {
    taskInit(&this->task, APP_SEQUENCER_PRIORITY, D_80010108);
    this->task.vtable = &APP_SEQUENCER_VTABLE;
    threadInit(&this->thread, runAppSequencerThread, APP_SEQUENCER_STACK_SIZE, this, 0);
    this->scene = 0;
    APP_SEQUENCER_HANDLE = this->task.handle;
    if (randomFights) {
        this->state = SEQUENCER_RANDOM_FIGHTS;
    } else {
        this->state = SEQUENCER_BOOT;
    }
    return this;
}

/* The entry of the sequencer's thread. */
void runAppSequencerThread(s32 unused, AppSequencer *this) {
    appSequencerRunScenes(this);
}

/* whether the game just started: the save is only loaded then. Its 1 is the
 * linker symbol D_1, which gives it its relocation. */
static s32 JUST_BOOTED = (s32)D_1;

/* the overlays of the title, the movie and the game scenes */
char TITLE_OVERLAY[8] = "title";
char MOVIE_OVERLAY[8] = "movie";
char GAME_OVERLAY[8] = "game";

/* The sequencer's thread: runs the scenes, state after state, for good. The
 * loop is a goto: as a for (;;), the check of the state that matches no case
 * branches elsewhere. */
void appSequencerRunScenes(AppSequencer *this) {
    soundControlUnloadVabs(&SOUND_CONTROL);
    soundControlUnloadSeps(&SOUND_CONTROL);
    stopMusic();
next:
    switch (this->state) {
    case SEQUENCER_BOOT:
        appSequencerRunScene(this, createBootLogoTask, TITLE_OVERLAY, 0);
        if (JUST_BOOTED) {
            JUST_BOOTED = 0;
            appSequencerRunScene(this, createLoadTask, TITLE_OVERLAY, 0);
        }
        /* fall through */
    case SEQUENCER_MOVIE:
        appSequencerRunScene(this, createMovieTask, MOVIE_OVERLAY, 0);
        /* fall through */
    case SEQUENCER_TITLE:
        if (appSequencerRunScene(this, createTitleTask, TITLE_OVERLAY, 1)) {
            gameStateSetUpDemo(&GAME_STATE);
            appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0);
            appSequencerRunScene(this, createRankingTask, TITLE_OVERLAY, 1);
            this->state = SEQUENCER_BOOT;
            break;
        }
        /* fall through */
    case SEQUENCER_MAIN_MENU:
        gameStateResetLastPicks(&GAME_STATE);
        switch (appSequencerRunScene(this, createMainMenuTask, TITLE_OVERLAY, 0)) {
        case MAIN_MENU_CHOICE_VS_COMPUTER:
            this->state = SEQUENCER_VS_COMPUTER;
            break;
        case MAIN_MENU_CHOICE_VERSUS:
            this->state = SEQUENCER_VERSUS;
            break;
        case MAIN_MENU_CHOICE_VERSUS_COMPUTER:
            this->state = SEQUENCER_VERSUS_COMPUTER;
            break;
        case MAIN_MENU_CHOICE_BONUS_VS_COMPUTER:
            this->state = SEQUENCER_BONUS_VS_COMPUTER;
            break;
        case MAIN_MENU_CHOICE_BONUS_VERSUS:
            this->state = SEQUENCER_BONUS_VERSUS;
            break;
        case MAIN_MENU_CHOICE_OPTIONS:
            this->state = SEQUENCER_OPTIONS;
            break;
        default:
            this->state = SEQUENCER_TITLE;
            break;
        }
        break;
    case SEQUENCER_VS_COMPUTER:
        this->state = appSequencerRunVsComputer(this);
        break;
    case SEQUENCER_VERSUS:
        this->state = appSequencerRunVersus(this, 0);
        break;
    case SEQUENCER_VERSUS_COMPUTER:
        this->state = appSequencerRunVersus(this, 1);
        break;
    case SEQUENCER_BONUS_VS_COMPUTER:
        this->state = appSequencerRunBonusVsComputer(this);
        break;
    case SEQUENCER_BONUS_VERSUS:
        this->state = appSequencerRunBonusVersus(this);
        break;
    case SEQUENCER_OPTIONS:
        this->state = appSequencerRunOptions(this);
        break;
    case SEQUENCER_RANDOM_FIGHTS:
        appSequencerRunRandomFights(this);
        break;
    }
    goto next;
}

/* Runs a run against the computer (gameStateSetUpVsComputer): the select scene
 * (createCharacterSelectTask), then the fights until the run ends, recording a cleared run
 * (gameStateRecordClear). Returns the state the sequencer runs next. */
s32 appSequencerRunVsComputer(AppSequencer *this) {
    s32 result;
    s32 next = SEQUENCER_TITLE;

start:
    gameStateSetUpVsComputer(&GAME_STATE);
    result = appSequencerRunScene(this, createCharacterSelectTask, TITLE_OVERLAY, 1);
    if (result < 0) {
        return SEQUENCER_MAIN_MENU;
    }
    if (result == CHARACTER_SELECT_CHALLENGE) {
        gameStateSetUpChallenge(&GAME_STATE);
    }
step:
    if (gameStateIsOutsideRun(&GAME_STATE)) {
        if (appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0) == FIGHT_RESULT_SELECT) {
            goto start;
        }
        gameStateRestoreFighters(&GAME_STATE);
    }
fight:
    switch (appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0)) {
    case FIGHT_RESULT_RUN_OVER: /* listed in the game: its jump table starts at 0 */
        break;
    case FIGHT_RESULT_BONUS_GAME:
        appSequencerRunScene(this, createBonusGuideTask, TITLE_OVERLAY, 1);
        goto fight;
    case FIGHT_RESULT_RUN_CLEARED:
        if (!GAME_STATE.challenge) {
            gameStateRecordClear(&GAME_STATE);
            next = SEQUENCER_BOOT;
            appSequencerRunScene(this, createCreditsTask, TITLE_OVERLAY, 0);
        }
        break;
    case FIGHT_RESULT_CHALLENGE:
        gameStateSetUpChallenge(&GAME_STATE);
        while (appSequencerRunScene(this, createCharacterSelectTask, TITLE_OVERLAY, 1) < 0) {
        }
        goto step;
    case FIGHT_RESULT_FIGHT_AGAIN:
        goto fight;
    case FIGHT_RESULT_SELECT:
        goto start;
    }
    if (!GAME_STATE.challenge) {
        appSequencerRunScene(this, createRankingTask, TITLE_OVERLAY, 1);
    }
    if (gameStateHasUnsavedProgress(&GAME_STATE)) {
        appSequencerRunScene(this, createSaveTask, TITLE_OVERLAY, 1);
    }
    return next;
}

/* Runs fights of two sides (gameStateSetUpVersus; computer gives side 2 to the
 * computer), back to the select scene after each, until it is left. The
 * fight loop keeps its head on top, as in the game, only with a goto. */
s32 appSequencerRunVersus(AppSequencer *this, s32 computer) {
    s32 result;

    for (;;) {
        gameStateSetUpVersus(&GAME_STATE, computer);
        result = appSequencerRunScene(this, createCharacterSelectTask, TITLE_OVERLAY, 1);
        if (result < 0) {
            break;
        }
        if (result == CHARACTER_SELECT_CHALLENGE) {
            gameStateSetUpChallenge(&GAME_STATE);
        }
    fight:
        if (GAME_STATE.challenge) {
            GAME_STATE.challenge = 0;
            if (appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0) == FIGHT_RESULT_SELECT) {
                continue;
            }
            gameStateRestoreFighters(&GAME_STATE);
        }
        if (appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0) != FIGHT_RESULT_CHALLENGE) {
            continue;
        }
        gameStateSetUpChallenge(&GAME_STATE);
        while (appSequencerRunScene(this, createCharacterSelectTask, TITLE_OVERLAY, 1) < 0) {
        }
        goto fight;
    }
    return SEQUENCER_MAIN_MENU;
}

/* Runs fights set up by gameStateSetUpBonusVsComputer until the select scene is left. */
s32 appSequencerRunBonusVsComputer(AppSequencer *this) {
    s32 result;

    for (;;) {
        gameStateSetUpBonusVsComputer(&GAME_STATE);
        result = appSequencerRunScene(this, createCharacterSelectTask, TITLE_OVERLAY, 1);
        if (result < 0) {
            break;
        }
        if (result == CHARACTER_SELECT_CHALLENGE) {
            gameStateSetUpChallenge(&GAME_STATE);
        }
        GAME_STATE.bonusGame = GAME_STATE.arena - ARENA_BONUS;
        appSequencerRunScene(this, createBonusGuideTask, TITLE_OVERLAY, 1);
        appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0);
    }
    return SEQUENCER_MAIN_MENU;
}

/* Runs fights set up by gameStateSetUpBonusVersus until the select scene is left. */
s32 appSequencerRunBonusVersus(AppSequencer *this) {
    for (;;) {
        gameStateSetUpBonusVersus(&GAME_STATE);
        if (appSequencerRunScene(this, createCharacterSelectTask, TITLE_OVERLAY, 1) < 0) {
            break;
        }
        GAME_STATE.bonusGame = GAME_STATE.arena - ARENA_BONUS;
        appSequencerRunScene(this, createBonusGuideTask, TITLE_OVERLAY, 1);
        appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0);
    }
    return SEQUENCER_MAIN_MENU;
}

/* Runs the option scene, and the save scene if the progress changed. */
s32 appSequencerRunOptions(AppSequencer *this) {
    appSequencerRunScene(this, createOptionTask, TITLE_OVERLAY, 0);
    if (gameStateHasUnsavedProgress(&GAME_STATE)) {
        appSequencerRunScene(this, createSaveTask, TITLE_OVERLAY, 0);
    }
    return SEQUENCER_MAIN_MENU;
}

/* Runs random fights, forever. */
void appSequencerRunRandomFights(AppSequencer *this) {
    for (;;) {
        gameStateSetUpRandomFight(&GAME_STATE);
        appSequencerRunScene(this, createFightTask, GAME_OVERLAY, 0);
    }
}

/* Runs a scene: loads its overlay, behind the loading screen when asked,
 * waits for its task to end and returns SYSTEM_CONTEXT.sceneResult. The path
 * buffer and the loading screen are locals of two blocks that do not overlap,
 * and cc1 gives them the same stack slot. A counter declared in each block
 * gives the game's loops (the loading screen's counts 3 down to 0), and each
 * `display` is in a block of its own. */
s32 appSequencerRunScene(AppSequencer *this, Task *(*create)(void), char *overlay, s32 loading) {
    char path[64];
    Task *task;

    if (overlay != NULL) {
        sprintf(path, OVERLAY_PATH_FORMAT, overlay);
        loadCompressedFileInto(OVERLAY_MEMORY, path);
    }
    padManagerSetRepeat(PAD_MANAGER_INSTANCE, 0x10, 2);
    {
        Display *display = CURRENT_DISPLAY;

        displaySetSize(display, 0x140, 0xF0);
        displaySetVsyncMode(display, 1);
        displaySetClearColor(display, 0, 0, 0);
        displayDisable(display, 1);
        displayEnable(display, 0);
    }
    fadeControlFadeIn(&FADE_CONTROL, 0);
    if (loading) {
        s32 i;

        loadingScreenInit((LoadingScreen *)path);
        for (i = 3; i != 0; i--) {
            loadingScreenUpdate((LoadingScreen *)path);
            threadSwitchBack(&this->thread, 0);
        }
    }
    SYSTEM_CONTEXT.sceneResult = 0;
    task = create();
    this->scene = task->handle;
    schedulerInsertTask(this->task.scheduler, task);
    while (handleTableGet(TASK_HANDLES, this->scene) != NULL) {
        threadSwitchBack(&this->thread, 0);
    }
    this->scene = 0;
    {
        s32 i;

        for (i = 3; i >= 0; i--) {
            threadSwitchBack(&this->thread, 0);
        }
    }
    {
        Display *display = CURRENT_DISPLAY;

        displaySetSize(display, 0x100, 0xF0);
        displaySetClearColor(display, 0, 0, 0);
        displayEnable(display, 0);
    }
    {
        s32 i;

        for (i = 3; i >= 0; i--) {
            threadSwitchBack(&this->thread, 0);
        }
    }
    return SYSTEM_CONTEXT.sceneResult;
}

/* The update of the sequencer task: resets the game on L1 R1 Select Start.
 * Once killed, it only forgets its scene when the scene's task is gone; else
 * it resumes its thread. */
void appSequencerUpdate(AppSequencer *this) {
    PadManager *pads;
    u32 held;
    u32 pressed;
    s32 port;

    if (this->task.killed) {
        if (handleTableGet(TASK_HANDLES, this->scene) == NULL) {
            this->scene = 0;
        }
        return;
    }
    if (!SYSTEM_CONTEXT.resetDisabled) {
        pads = PAD_MANAGER_INSTANCE;
        for (port = 0; port < 2; port++) {
            held = padManagerGetHeld(pads, port);
            pressed = padManagerGetPressed(pads, port);
            /* the buttons held since an earlier frame */
            held ^= pressed;
            if ((held & RESET_BUTTONS) == RESET_BUTTONS && (pressed & PADstart)) {
                taskKill(&this->task);
                break;
            }
        }
    }
    threadSwitchTo(&this->thread, 0);
}

/* Kills the scene running. Returns -1 if there was one, else 0. */
s32 appSequencerSurvives(AppSequencer *this) {
    s32 result = 0;

    if (this->scene) {
        killTaskByHandle(this->scene);
        result = -1;
    }
    return result;
}

/* Destroys the sequencer. */
void appSequencerDestroy(AppSequencer *this, s32 flags) {
    threadDestroy(&this->thread, DESTROY_BASES);
    taskDestroy(&this->task, flags);
}
