/* The title screen (the task "Title Logo", title/title.tim). Built as C++: the task has g++'s destructor and
 * virtual table, the destructor deletes the sprites as g++'s delete does (tested for NULL), and tick calls the
 * steps through a table of pointers to member functions. */

/* writes out the virtual table of its header's class */
#pragma implementation
#include "common.h"
#include <abs.h>
#include <libetc.h>
#include "engine/cd/file_load.h"
#include "engine/debug/system_menu.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/display.h"
#include "engine/gfx/fade.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/build_line_g2.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/gfx/sprite.h"
#include "engine/math/matrix.h"
#include "engine/math/random.h"
#include "engine/math/sin_cos.h"
#include "engine/math/vector.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"
#include "engine/sound/sound.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"
#include "title/title_classes.h"
#include "title/title_logo.h"

/* TitleLogoTask.step, the index of TITLE_LOGO_STEPS */
#define TITLE_LOGO_STEP_WAIT 0
#define TITLE_LOGO_STEP_SHOW_LOGO 1
#define TITLE_LOGO_STEP_WAIT_START 2
#define TITLE_LOGO_STEP_HIDE_LOGO 3
#define TITLE_LOGO_STEP_FADE_SONGS 4
#define TITLE_LOGO_STEP_FADE_OUT 5
#define TITLE_LOGO_STEP_END (-1) /* the task ends once the fade is done */

/* The entity class of vtable TITLE_STREAK_VTABLE (TitleStreak_init), which moves until it is out of the title. */
typedef struct TitleStreak {
    /* 0x00 */ Entity entity;
    /* 0x18 */ TitleLogoTask *owner;
    /* 0x1C */ VECTOR position;
    /* 0x2C */ VECTOR velocity; /* from a random angle */
    /* 0x3C */ u8 unk3C[0x40 - 0x3C]; /* the tick allocates 0x40 bytes */
} TitleStreak;

/* The entity class of vtable TITLE_SPARKLE_VTABLE (TitleSparkle_init): TitleStreak's fields, then its speed (the
 * velocity's length) and the distance it went. */
typedef struct TitleSparkle {
    /* 0x00 */ Entity entity;
    /* 0x18 */ TitleLogoTask *owner;
    /* 0x1C */ VECTOR position;
    /* 0x2C */ VECTOR velocity;
    /* 0x3C */ s16 frame;
    /* 0x3E */ s16 brightness; /* rises to 0x80 */
    /* 0x40 */ u32 randomAngle; /* the random number its angle comes from */
    /* 0x44 */ s32 speed;
    /* 0x48 */ s32 distance;
} TitleSparkle;

#if VERSION_JP
/* The entity class of vtable TITLE_LETTER_VTABLE (TitleLetter_init, Japan only, which nothing makes): a letter
 * of a 7-letter word (TITLE_LETTERS: the second and the fourth are one glyph of the strip) that waits, then
 * drifts from a random point of an ellipse to (256, 240) in 0x78 frames as a semi-transparent quad, growing
 * and fading. Positions are 20.12 fixed point. */
typedef struct TitleLetter {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 x;
    /* 0x1C */ s32 y;
    /* 0x20 */ s32 vx; /* the distance to (256, 240) over 0x78 frames */
    /* 0x24 */ s32 vy;
    /* 0x28 */ s32 scale; /* 0x1000 for 1 */
    /* 0x2C */ s32 frame; /* starts at -20 times its index: a delay, drawn from 0 */
    /* 0x30 */ u8 u;      /* its glyph in the strip at v 0xB2 of page 0x2A (TITLE_LETTERS, by its index) */
    /* 0x31 */ u8 width;  /* of the glyph, in texels; the draw scales it */
    /* 0x32 */ u8 brightness; /* 0xF0, down by 1 a frame */
    /* 0x33 */ u8 unk33;
    /* 0x34 */ u16 clut;
} TitleLetter;

/* TitleLogoPiece's phases (TitleLogoPiece_tick) */
#define TITLE_LOGO_PIECE_WAIT 0   /* until the timer, negative, reaches 0 */
#define TITLE_LOGO_PIECE_ORBIT 1  /* circles (256, 240) for 200 frames, the radius easing to its target */
#define TITLE_LOGO_PIECE_RETURN 2 /* flies back to its home and stops spinning */
#define TITLE_LOGO_PIECE_REST 3   /* at home for 0x80 frames, then deleted */

/* The entity class of vtable TITLE_LOGO_PIECE_VTABLE (TitleLogoPiece_init, Japan only): an 8x8 square of the
 * logo's texture that waits, circles the screen's centre, then flies back to its place in the logo, spinning.
 * Positions are 20.12 fixed point. */
typedef struct TitleLogoPiece {
    /* 0x00 */ Entity entity;
    /* 0x18 */ union {
        struct {
            s32 angle;        /* about (256, 240), 0x1000 a turn */
            s32 radius;
            s32 speed;        /* added to the angle each frame, -15 to 15 */
            s32 targetRadius; /* the radius eases to it, 0 to 426 */
        } orbit;
        struct {
            s32 x;
            s32 y;
            s32 vx; /* the way home over the return's frames */
            s32 vy;
        } flight;
    } move; /* by phase: the orbit, then the flight home */
    /* 0x28 */ s32 homeX; /* its place in the logo: (u, v) from (159, 120) */
    /* 0x2C */ s32 homeY;
    /* 0x30 */ s16 phase; /* TITLE_LOGO_PIECE_* */
    /* 0x32 */ s16 timer;
    /* 0x34 */ u8 u;      /* of its square of the logo's texture */
    /* 0x35 */ u8 v;
    /* 0x36 */ u8 unk36[2];
    /* 0x38 */ s32 spin;  /* the square's angle about z */
} TitleLogoPiece; /* size 0x3C */
#endif

/* Destroys a sprite and frees it, as `delete` does: nothing for NULL. */
static inline void spriteDelete(Sprite *sprite) {
    if (sprite != NULL) {
        spriteDestroy(sprite, DESTROY_DELETE);
    }
}

EXTERN_C_BEGIN
/* the virtual tables of the entity classes above */
extern const EntityVtableData TITLE_SPARKLE_VTABLE;
extern const EntityVtableData TITLE_STREAK_VTABLE;
#if VERSION_JP
extern const EntityVtableData TITLE_LETTER_VTABLE;
extern const EntityVtableData TITLE_LOGO_PIECE_VTABLE;
#endif

/* the title camera's eye, target and up */
extern const VECTOR TITLE_CAMERA_UP;
extern const VECTOR TITLE_CAMERA_TARGET;
extern const VECTOR TITLE_CAMERA_EYE;
extern const char PATH_TITLE_TIM[]; /* "title/title.tim" */
extern const VECTOR SPARKLE_CORNERS[]; /* a sparkle's four corners, 0x20 by 0x20 about its centre */

/* the sum of an angle's sines (at 1/256), and the angle, which turns by 4 a frame (.bss: statics, which g++ leaves
 * out of .data) */
static s32 TITLE_SPIN;
static s32 TITLE_SPIN_PHASE;

void TitleLogoTask_initTunnel(TitleLogoTask *task);
#if VERSION_US
void TitleLogoTask_readClut(TitleLogoTask *task);
void TitleLogoTask_pulseClut(TitleLogoTask *task);
#endif
void TitleLogoTask_drawTunnel(TitleLogoTask *task);
void TitleLogoTask_drawRingLines(TitleLogoTask *task);
void TitleLogoTask_drawPanels(TitleLogoTask *task);
void TitleLogoTask_drawLogo(TitleLogoTask *task, u_long *ot);
void TitleLogoTask_drawPressStart(TitleLogoTask *task, u_long *ot);
void TitleLogoTask_checkSkip(TitleLogoTask *task);
void TitleLogoTask_checkStart(TitleLogoTask *task);
#if VERSION_JP
void TitleLogoTask_spawnLogoPieces(TitleLogoTask *task);
void func_800683D0(void);
TitleLogoPiece *TitleLogoPiece_init(TitleLogoPiece *piece, TitleLogoTask *owner, s16 u, s16 v);
void TitleLogoPiece_destroy(Entity *entity, s32 flags);
void TitleLogoPiece_tick(TitleLogoPiece *piece, TitleLogoTask *owner);
void TitleLogoPiece_draw(TitleLogoPiece *piece);
TitleLetter *TitleLetter_init(TitleLetter *letter, TitleLogoTask *owner, s32 index, u16 clut);
void TitleLetter_destroy(Entity *entity, s32 flags);
void TitleLetter_tick(TitleLetter *letter);
void TitleLetter_draw(TitleLetter *letter);
#endif
TitleStreak *TitleStreak_init(TitleStreak *streak, TitleLogoTask *owner);
void TitleStreak_destroy(Entity *entity, s32 flags);
void TitleStreak_tick(TitleStreak *streak);
void TitleStreak_draw(TitleStreak *streak);
TitleSparkle *TitleSparkle_init(TitleSparkle *sparkle, TitleLogoTask *owner);
void TitleSparkle_destroy(Entity *entity, s32 flags);
void TitleSparkle_tick(TitleSparkle *sparkle);
void TitleSparkle_draw(TitleSparkle *sparkle);
EXTERN_C_END

/* the title logo task's steps, by step (TitleLogoTask.step) */
extern const void (TitleLogoTask::*TITLE_LOGO_STEPS[])();

/* The title logo task's constructor: its camera looking from TITLE_CAMERA_EYE on a 512x480 screen, title.tim's
 * images uploaded and its sprites made (the copyright lines and the press Start prompt; the US title has three
 * other sprites and reads its CLUT back), the sounds loaded, the tunnel built and the screen fading in. */
TitleLogoTask::TitleLogoTask(SystemContext *context) : Task(0x2000, "Title Logo") {
    Display *display;
    u32 *file;
    TIM_IMAGE tim;

    entityGroupInit(&this->group);
    mersenneTwisterInit(&this->random);
    cameraInit(&this->camera, 0);
    soundControlLoadSound(&SOUND_CONTROL, 0x8000, 1);
    cameraReset(&this->camera);
    matrixInitLookAt(&this->view, (VECTOR *)&TITLE_CAMERA_EYE, (VECTOR *)&TITLE_CAMERA_TARGET,
                     (VECTOR *)&TITLE_CAMERA_UP);
    cameraSetScreen(&this->camera, 512, 480, 16, 15);
    cameraSetView(&this->camera, &this->view);
    display = CURRENT_DISPLAY;
    displaySetSize(display, 512, 480);
    displayClear(display);
    displaySetVsyncMode(display, 0);
    displaySetClearColor(display, 0, 0, 0);
    displayWaitFrame(display);
    this->startPressed = 0;
    this->step = 0;
    this->unk48 = 0;
    this->stepFrame = 0;
    this->logoBrightness = 0x80;
    this->logoScale = 0;
#if VERSION_US
    this->logoPhase = 0;
    this->shakeX = 0;
    this->shakeY = 0;
#endif
    file = (u32 *)loadFile((char *)PATH_TITLE_TIM);
    uploadTims(file);
#if VERSION_JP
    OpenTIM((u_long *)findTim(file, 2));
    ReadTIM(&tim);
    this->clutRect = *tim.crect;
    ReadTIM(&tim);
    this->copyright = spriteInitFromTim((Sprite *)operatorNew(sizeof(Sprite)), &tim, 0);
    ReadTIM(&tim);
    this->pressStart = spriteInitFromTim((Sprite *)operatorNew(sizeof(Sprite)), &tim, 0);
#else
    OpenTIM((u_long *)findTim(file, 3));
    ReadTIM(&tim);
    this->sprites[0] = spriteInitFromTim((Sprite *)operatorNew(sizeof(Sprite)), &tim, 0);
    OpenTIM((u_long *)findTim(file, 8));
    ReadTIM(&tim);
    this->sprites[1] = spriteInitFromTim((Sprite *)operatorNew(sizeof(Sprite)), &tim, 0);
    ReadTIM(&tim);
    this->sprites[2] = spriteInitFromTim((Sprite *)operatorNew(sizeof(Sprite)), &tim, 0);
#endif
    mainHeapFree(file);
    this->promptPhase = 0;
#if VERSION_JP
    this->copyright->x = 0x60;
    this->copyright->y = 0x170;
    this->copyright->flags = (this->copyright->flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
#else
    this->sprites[0]->x = 0x24;
    this->sprites[0]->y = 0x170;
    this->sprites[0]->flags = (this->sprites[0]->flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    this->sprites[1]->x = 0x74;
    this->sprites[1]->y = 0x52;
    this->sprites[1]->flags = (this->sprites[1]->flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    this->sprites[2]->x = 0x20;
    this->sprites[2]->y = 0x22;
#endif
    this->shownCopyrightLevel = 0;
    this->copyrightLevel = 0;
    fadeControlFadeIn(&FADE_CONTROL, 0);
    soundControlPlaySound(&SOUND_CONTROL, 0x8000, 0);
    this->spawnCounter = 0;
#if VERSION_JP
    this->ringCount = 0;
#else
    this->lineLevel = 0;
#endif
    this->spawnRate = 2;
    TitleLogoTask_initTunnel(this);
    TITLE_SPIN = 0;
    TITLE_SPIN_PHASE = 0;
    this->soundStarted = 0;
    soundControlLoadSound(&SOUND_CONTROL, 0x16, 1);
#if VERSION_US
    TitleLogoTask_readClut(this);
#endif
}

#if VERSION_JP
/* the title camera's eye, target and up */
extern const VECTOR TITLE_CAMERA_UP = { 0, 0x1000, 0, 0x1000 };
extern const VECTOR TITLE_CAMERA_TARGET = { 0, 0, 0, 0x1000 };
extern const VECTOR TITLE_CAMERA_EYE = { 0, 0, -0xA00, 0x1000 };
extern const char PATH_TITLE_TIM[] = "title/title.tim";
#endif

/* The destructor of the title logo task: stops its sound, gives the display back its 320 x 240 size, tells
 * the system whether Start was left unpressed (SYSTEM_CONTEXT.sceneResult), deletes the sprites, unloads the
 * sounds, fades the screen in, then destroys the camera and the entities; g++ then destroys the Task. The US
 * object has a third sprite and deletes them in the other order. */
TitleLogoTask::~TitleLogoTask() {
    Display *display;

    stopSound(this->sound);
    display = CURRENT_DISPLAY;
    displayEnable(display, 0);
    displaySetSize(display, 0x140, 0xF0);
    SYSTEM_CONTEXT.sceneResult = this->startPressed == 0;
#if VERSION_JP
    spriteDelete(this->pressStart);
    spriteDelete(this->copyright);
#else
    spriteDelete(this->sprites[0]);
    spriteDelete(this->sprites[1]);
    spriteDelete(this->sprites[2]);
#endif
    soundControlUnloadSeps(&SOUND_CONTROL);
    soundControlUnloadVabs(&SOUND_CONTROL);
    fadeControlFadeIn(&FADE_CONTROL, 0);
    cameraDestroy(&this->camera, DESTROY_BASES);
    entityGroupDestroy(&this->group, DESTROY_BASES);
}

#if VERSION_JP
/* the title logo task's steps, by step */
extern const void (TitleLogoTask::*TITLE_LOGO_STEPS[])() __attribute__((section(".rodata"))) = {
    &TitleLogoTask::stepWait,
    &TitleLogoTask::stepShowLogo,
    &TitleLogoTask::stepWaitStart,
    &TitleLogoTask::stepHideLogo,
    &TitleLogoTask::stepFadeSongs,
    &TitleLogoTask::stepFadeOut,
    &TitleLogoTask::func_80067B60,
    &TitleLogoTask::func_80067B68,
    &TitleLogoTask::func_80067B70,
    &TitleLogoTask::func_80067B78,
};

/* The title screen's frame: kills the task once the fade ends at the end step, else runs the step, updates
 * and draws the entities, the logo and the screen fade, and makes an entity every 4 or 32 counts. */
void TitleLogoTask::tick(s32 arg) {
    u_long *ot;

    cameraClearOt(&this->camera);
    if (this->killed) {
        return;
    }
    if (this->step < 0) {
        if (fadeControlIsDone(&FADE_CONTROL)) {
            taskKill(this);
        }
        return;
    }
    (this->*TITLE_LOGO_STEPS[this->step])();

    ot = FRAME_OT.firstDrawn + 5;
    entityGroupTick(&this->group, (s32)this);
    entityGroupDraw(&this->group, (s32)this);
    TitleLogoTask_drawLogo(this, ot);
    TitleLogoTask_drawPressStart(this, ot);
    if (this->copyrightLevel != 0) {
        s32 level = (this->copyrightLevel << 7) / 80;
        u8 gray;

        if (level > 0x80) {
            level = 0x80;
        }
        gray = level;
        this->copyright->color = gray | (gray << 8) | (gray << 16);
        PRIM_BUFFER_FREE = (u8 *)spriteDraw(this->copyright, PRIM_BUFFER_FREE, ot);
    }
    TitleLogoTask_drawTunnel(this);
    if (this->lineLevel != 0) {
        if (!(this->spawnCounter & 3)) {
            Entity *entity = NEW_ENTITY_OF(TitleStreak, TitleStreak_init, this);

            if (entity != NULL) {
                entityGroupAppend(&this->group, entity);
            }
        }
    } else if (!(this->spawnCounter & 0x1F)) {
        Entity *entity = NEW_ENTITY_OF(TitleSparkle, TitleSparkle_init, this);

        if (entity != NULL) {
            entityGroupAppend(&this->group, entity);
        }
    }
    if (this->step >= TITLE_LOGO_STEP_HIDE_LOGO) {
        if (++this->spawnRate > 8) {
            this->spawnRate = 8;
        }
    }
    this->spawnCounter += this->spawnRate;
    orderingTableLinkAfter(&this->camera.ot, FRAME_OT.firstDrawn + 5);
    TITLE_SPIN += COS_SIN_TABLE[TITLE_SPIN_PHASE & 0xFFF].sin >> 8;
    TITLE_SPIN_PHASE += 4;
}

/* Waits 0x100 frames, then moves to the next step; Start or circle skips ahead (TitleLogoTask_checkSkip). The
 * copyright takes the level the steps set. */
void TitleLogoTask::stepWait() {
    if (++this->stepFrame > 0x100) {
        this->stepFrame = 0;
        this->step++;
    }
    TitleLogoTask_checkSkip(this);
    this->copyrightLevel = this->shownCopyrightLevel;
}

/* The logo's entrance over 0x78 frames: on the first frame the entities go and the press Start prompt turns
 * opaque; the logo brightens by 3 a frame and grows to 0x1000 (half of 0x1000 * frame / 60), and the copyright
 * follows the frame (x 80 / 60). Then moves to the next step. Start or circle skips ahead
 * (TitleLogoTask_checkSkip); the copyright takes the level. */
void TitleLogoTask::stepShowLogo() {
    s32 frame;

    if (this->stepFrame == 0) {
        entityGroupDestroyAll(&this->group);
        this->pressStart->flags &= ~SPRITE_SEMI_TRANS;
    }
    this->logoBrightness += 3;
    if (this->logoBrightness > 0xFF) {
        this->logoBrightness = 0xFF;
    }
    frame = this->stepFrame;
    this->logoScale = ((frame << 12) / 60) >> 1;
    this->shownCopyrightLevel = frame * 80 / 60;
    this->stepFrame = frame + 1;
    if (frame >= 0x78) {
        this->stepFrame = 0;
        this->step++;
    }
    TitleLogoTask_checkSkip(this);
    this->copyrightLevel = this->shownCopyrightLevel;
}
#else
/* Reads the 16-colour CLUT at (0x200, 0xFD) back from VRAM into clut. */
void TitleLogoTask_readClut(TitleLogoTask *task) {
    task->clutRect.x = 0x200;
    task->clutRect.y = 0xFD;
    task->clutPhase = 0;
    task->clutRect.w = 16;
    task->clutRect.h = 1;
    StoreImage(&task->clutRect, (u_long *)task->clut);
}

/* Pulses the CLUT's first and last colours with a sine of clutPhase (one brightening as the other dims, green
 * four times red and blue in each) and uploads it back to VRAM. */
void TitleLogoTask_pulseClut(TitleLogoTask *task) {
    s32 wave = COS_SIN_TABLE[(task->clutPhase << 6) & 0xFFF].sin >> 9;
    u8 rise = wave + 0x10;
    /* the match depends on the shifted levels in s32 locals: a u16 temp is an HImode subreg, which sched1 does
     * not launch next to its use, and the first colour's store then sinks to the call */
    s32 riseQuarter = rise >> 2;
    u8 fall;
    s32 fallQuarter;

    task->clut[0] = riseQuarter | (rise << 5) | (riseQuarter << 10);
    fall = 0xF - wave;
    fallQuarter = fall >> 2;
    task->clut[15] = fall | (fallQuarter << 5) | (fallQuarter << 10);
    LoadImage(&task->clutRect, (u_long *)task->clut);
    task->clutPhase++;
}

/* The title screen's frame (US): the Japanese copy's, but the copyright lines and the second picture are three
 * sprites, the middle one moved by the logo's shake while it settles. The step call is the Japanese copy's. */
void TitleLogoTask::tick(s32 arg) {
    u_long *ot;
    s32 level;

    cameraClearOt(&this->camera);
    if (this->killed) {
        return;
    }
    if (this->step < 0) {
        if (fadeControlIsDone(&FADE_CONTROL)) {
            taskKill(this);
        }
        return;
    }
    (this->*TITLE_LOGO_STEPS[this->step])();

    ot = FRAME_OT.firstDrawn + 5;
    entityGroupTick(&this->group, (s32)this);
    entityGroupDraw(&this->group, (s32)this);
    level = (this->copyrightLevel << 7) / 80;
    if (level > 0x80) {
        level = 0x80;
    }
    if (this->copyrightLevel != 0 && this->step >= TITLE_LOGO_STEP_WAIT_START) {
        u8 gray = level;
        u32 color = gray | (gray << 8) | (gray << 16);

        this->sprites[0]->color = color;
        PRIM_BUFFER_FREE = (u8 *)spriteDraw(this->sprites[0], PRIM_BUFFER_FREE, ot);
        this->sprites[2]->color = color;
        PRIM_BUFFER_FREE = (u8 *)spriteDraw(this->sprites[2], PRIM_BUFFER_FREE, ot);
    }
    if (this->step == TITLE_LOGO_STEP_SHOW_LOGO && this->logoPhase == 2) {
        this->sprites[1]->x = this->shakeX + 0x74;
        this->sprites[1]->y = this->shakeY + 0x52;
        this->sprites[1]->color = 0x808080;
        PRIM_BUFFER_FREE = (u8 *)spriteDraw(this->sprites[1], PRIM_BUFFER_FREE, ot);
    } else if (this->step >= TITLE_LOGO_STEP_WAIT_START) {
        u8 gray = level;

        this->sprites[1]->x = 0x74;
        this->sprites[1]->y = 0x52;
        this->sprites[1]->color = gray | (gray << 8) | (gray << 16);
        PRIM_BUFFER_FREE = (u8 *)spriteDraw(this->sprites[1], PRIM_BUFFER_FREE, ot);
    }
    TitleLogoTask_drawLogo(this, ot);
    TitleLogoTask_drawPressStart(this, ot);
    TitleLogoTask_drawTunnel(this);
    if (this->makeStreaks != 0) {
        if (!(this->spawnCounter & 3)) {
            Entity *entity = NEW_ENTITY_OF(TitleStreak, TitleStreak_init, this);

            if (entity != NULL) {
                entityGroupAppend(&this->group, entity);
            }
        }
    } else if (!(this->spawnCounter & 0x1F)) {
        Entity *entity = NEW_ENTITY_OF(TitleSparkle, TitleSparkle_init, this);

        if (entity != NULL) {
            entityGroupAppend(&this->group, entity);
        }
    }
    if (this->step >= TITLE_LOGO_STEP_HIDE_LOGO) {
        if (++this->spawnRate > 8) {
            this->spawnRate = 8;
        }
    }
    this->spawnCounter += this->spawnRate;
    orderingTableLinkAfter(&this->camera.ot, FRAME_OT.firstDrawn + 5);
    TITLE_SPIN += COS_SIN_TABLE[TITLE_SPIN_PHASE & 0xFFF].sin >> 8;
    TITLE_SPIN_PHASE += 4;
}

/* Waits 0x100 frames, then moves to the next step; Start or circle skips ahead (TitleLogoTask_checkSkip). */
void TitleLogoTask::stepWait() {
    if (++this->stepFrame > 0x100) {
        this->stepFrame = 0;
        this->step++;
    }
    TitleLogoTask_checkSkip(this);
}

/* The US logo's entrance over 0x78 frames: brightens the logo by 3 a frame; by logoPhase, its scale grows to
 * 0x1800 (0), shrinks back to 0x1000 (1), then shakeX and shakeY shake with sines over a growing divisor (2);
 * shownCopyrightLevel follows the frame (x 80 / 60). Then clears the shake and moves to the next step.
 * Start or circle skips ahead (TitleLogoTask_checkSkip). */
void TitleLogoTask::stepShowLogo() {
    s32 frame;

    if (this->stepFrame == 0) {
        entityGroupDestroyAll(&this->group);
    }
    this->logoBrightness += 3;
    if (this->logoBrightness > 0xFF) {
        this->logoBrightness = 0xFF;
    }
    switch (this->logoPhase) {
    case 0:
        this->logoScale = ((this->stepFrame << 15) / 60) >> 1;
        if (this->logoScale < 0x1800) {
            break;
        }
        this->logoPhase++;
        /* fallthrough */
    case 1:
        /* The match depends on the doubling written apart from the * 100: as * 200, gcc builds
         * another shift-and-add chain. */
        this->logoScale = 0x1800 - ((this->stepFrame - 23) << 1) * 100;
        if (this->logoScale > 0x1000) {
            break;
        }
        this->logoScale = 0x1000;
        this->logoPhase++;
        /* fallthrough */
    case 2: {
        s32 t = this->stepFrame - 34;
        s32 divisor = t * 46 + 0x80;

        this->shakeX = COS_SIN_TABLE[(t << 10) & 0xFFF].sin / divisor;
        this->shakeY = COS_SIN_TABLE[(t << 8) & 0xFFF].sin / divisor;
        break;
    }
    }
    frame = this->stepFrame;
    this->shownCopyrightLevel = frame * 80 / 60;
    this->stepFrame = frame + 1;
    if (frame >= 0x78) {
        this->stepFrame = 0;
        this->shakeX = 0;
        this->shakeY = 0;
        this->step++;
    }
    TitleLogoTask_checkSkip(this);
}
#endif

/* the frames the title waits for Start before it moves on */
#if VERSION_JP
#define TITLE_WAIT_START_FRAMES 2400
#else
#define TITLE_WAIT_START_FRAMES 1680
#endif

/* the smaller of a and b; the one it returns is evaluated twice */
#define MIN(a, b) ((a) > (b) ? (b) : (a))

/* Raises *level by 2 (MIN evaluates the increment twice) up to 80. */
static inline void raiseLevel(s32 *level) {
    *level = MIN(++*level, 80);
}

/* Waits for Start (TitleLogoTask_checkStart): starts sound 0x16 once, dims the logo by 4 a frame down to 0x80,
 * blinks the press Start prompt and raises the copyright by 2 a frame up to 80; after
 * TITLE_WAIT_START_FRAMES moves to the next step. */
void TitleLogoTask::stepWaitStart() {
    if (!this->soundStarted) {
        this->sound = soundControlPlaySound(&SOUND_CONTROL, 0x16, 0);
        this->soundStarted = 1;
    }
    this->logoBrightness -= 4;
    if (this->logoBrightness < 0x80) {
        this->logoBrightness = 0x80;
    }
    this->promptPhase += 0x30;
    /* The match depends on the double increment and on the level raised by an inline that takes its address
     * (the store after the join goes through it). */
    raiseLevel(&this->shownCopyrightLevel);
    if (++this->stepFrame >= TITLE_WAIT_START_FRAMES) {
        this->stepFrame = 0;
        this->step++;
    }
    TitleLogoTask_checkStart(this);
    this->copyrightLevel = this->shownCopyrightLevel;
}

/* Grows the logo's scale by 5 times the step's frame (up to 0x8000), takes the copyright's level down by 8
 * to 0 and brightens the logo * by 0x12 (up to 0xFF); after 0x3C frames moves to the next step. */
void TitleLogoTask::stepHideLogo() {
    this->logoScale += this->stepFrame * 5;
    this->copyrightLevel -= 8;
    if (this->copyrightLevel < 0) {
        this->copyrightLevel = 0;
    }
    if (this->logoScale > 0x8000) {
        this->logoScale = 0x8000;
    }
    this->logoBrightness += 0x12;
    if (this->logoBrightness > 0xFF) {
        this->logoBrightness = 0xFF;
    }
    if (++this->stepFrame > 0x3C) {
        this->step++;
    }
}

/* Starts fading the songs out (step 0x44) and moves to the next step. */
void TitleLogoTask::stepFadeSongs() {
    fadeSongs(0x44);
    this->step++;
}

/* Fades the screen out, over 0x40 frames once Start was pressed (else 0x80), and ends the steps. */
void TitleLogoTask::stepFadeOut() {
    fadeControlFadeOut(&FADE_CONTROL, this->startPressed != 0 ? 0x40 : 0x80);
    this->step = TITLE_LOGO_STEP_END;
}

/* Step 6 of TITLE_LOGO_STEPS, empty: stepFadeOut ends the steps before it. */
void TitleLogoTask::func_80067B60() {
}

/* Step 7 of TITLE_LOGO_STEPS, empty: stepFadeOut ends the steps before it. */
void TitleLogoTask::func_80067B68() {
}

/* Step 8 of TITLE_LOGO_STEPS, empty: stepFadeOut ends the steps before it. */
void TitleLogoTask::func_80067B70() {
}

/* Step 9 of TITLE_LOGO_STEPS, empty: stepFadeOut ends the steps before it. */
void TitleLogoTask::func_80067B78() {
}

/* Sets up the tunnel: lines off, every ring's scale 1, the 6 rings of 33 points (a closed circle of 32 steps, smaller
 * for the far rings, each 64 further away), and copies three 16x64 VRAM columns down 64 lines. */
void TitleLogoTask_initTunnel(TitleLogoTask *task) {
    s32 i;
    s32 ring;
    s32 point;
    RECT rect;

#if VERSION_JP
    task->lineLevel = 1;
#else
    task->makeStreaks = 1;
#endif
    /* counted up: loop.c reverses this loop (invariant stores only), as the game's countdown from [15] shows */
    for (i = 0; i < 16; i++) {
        task->ringScales[i] = 0x1000;
    }
    for (ring = 0; ring < 6; ring++) {
        for (point = 0; point < 33; point++) {
            s32 angle = (point * 0x80) & 0xF80;

            task->ringPoints[ring][point].vx = COS_SIN_TABLE[angle].sin >> (6 - ring);
            task->ringPoints[ring][point].vy = COS_SIN_TABLE[angle].cos >> (6 - ring);
            task->ringPoints[ring][point].vz = -((ring + 1) * 64);
        }
    }
    setRECT(&rect, 0x200, 0, 16, 64);
    MoveImage(&rect, 0x200, 64);
    setRECT(&rect, 0x210, 0, 16, 64);
    MoveImage(&rect, 0x210, 64);
    setRECT(&rect, 0x220, 0, 16, 64);
    MoveImage(&rect, 0x220, 64);
}

/* Draws the tunnel: its walls, then its rings' lines, both written at PRIM_BUFFER_FREE. The US build pulses
 * its CLUT first (TitleLogoTask_pulseClut). */
void TitleLogoTask_drawTunnel(TitleLogoTask *task) {
#if VERSION_US
    TitleLogoTask_pulseClut(task);
#endif
    TitleLogoTask_drawPanels(task);
    TitleLogoTask_drawRingLines(task);
}

/* The tunnel lines' level: Japan's lineLevel, the US object's makeStreaks (its title draws streaks instead of
 * sparkles), which falls by 4 a frame instead of 2. */
#if VERSION_JP
#define LINE_LEVEL(task) ((task)->lineLevel)
#define LINE_LEVEL_DECAY 2
#else
#define LINE_LEVEL(task) ((task)->makeStreaks)
#define LINE_LEVEL_DECAY 4
#endif

/* The rings drawn: the US object has no lineLevel, so its ringCount sits at lineLevel's place in the header's
 * Japanese layout (the header keeps one layout for both). */
#if VERSION_JP
#define RING_COUNT(task) ((task)->ringCount)
#else
#define RING_COUNT(task) (*(s16 *)&(task)->lineLevel)
#endif

/* Draws the tunnel's lines at PRIM_BUFFER_FREE: 33 lines of a circle (the walls' far rim, radius 0x10 at depth
 * 0x800) from the tunnel's level, then the rings' lines (32 a ring, from the sixth ring's points, scaled by each
 * ring's scale and 0x800 in front of the camera), one ring less than ringCount. A line's colour is its level,
 * dimmer in red and green. */
void TitleLogoTask_drawRingLines(TitleLogoTask *task) {
    MATRIX m;
    SVECTOR from;
    SVECTOR to;
    s16 x[2];
    s16 y[2];
    LineG2Shape shape;
    u8 *packet = PRIM_BUFFER_FREE;
    u_long *ot = task->camera.ot.slots;
    s32 shift = task->camera.zShift;
    s32 ring;
    s32 depth;
    s32 i;

    if (task->shownCopyrightLevel >= 80) {
        if (LINE_LEVEL(task) == 0) {
            return;
        }
        LINE_LEVEL(task) -= LINE_LEVEL_DECAY;
        if (LINE_LEVEL(task) < 0) {
            LINE_LEVEL(task) = 0;
        }
    } else if (!(task->stepFrame & 1)) {
        LINE_LEVEL(task)++;
        if (LINE_LEVEL(task) > 0x80) {
            LINE_LEVEL(task) = 0x80;
        }
    }
    shape.flags = 0;
    matrixInitRotationZ(&m, TITLE_SPIN);
    setModelMatrix(&m);
    for (i = 0, depth = 0x800; i < 33; i++) {
        s32 angle = (i * 0x80) & 0xF80;

        x[0] = COS_SIN_TABLE[angle].sin >> 7;
        y[0] = COS_SIN_TABLE[angle].cos >> 7;
        x[1] = COS_SIN_TABLE[angle].sin >> 2;
        y[1] = COS_SIN_TABLE[angle].cos >> 2;
        from.vx = x[0];
        from.vy = y[0];
        from.vz = depth;
        to.vx = x[1];
        to.vy = y[1];
        to.vz = 0;
        shape.ends[0] = &from;
        shape.ends[1] = &to;
        shape.colors[0] = (LINE_LEVEL(task) >> 2) | ((LINE_LEVEL(task) >> 1) << 8) | (LINE_LEVEL(task) << 16);
        shape.colors[1] = 0;
        packet = (u8 *)buildLineG2(&shape, packet, ot, shift);
    }
    if (((task->spawnCounter >> 1) & 0x1F) == 0) {
        RING_COUNT(task)++;
        if (RING_COUNT(task) > 16) {
            RING_COUNT(task) = 16;
        }
    }
    for (ring = 0; ring < RING_COUNT(task) - 1; ring++) {
        matrixInitRotationZ(&m, TITLE_SPIN);
        m.t[0] = 0;
        m.t[1] = 0;
        m.t[2] = 0x800;
        matrixScale(&m, task->ringScales[ring], task->ringScales[ring], ONE);
        setModelMatrix(&m);
        for (i = 0; i < 32; i++) {
            s16 x0 = task->ringPoints[5][i].vx;
            s16 y0 = task->ringPoints[5][i].vy;
            s16 z = task->ringPoints[5][i].vz;
            s16 x1 = task->ringPoints[5][i + 1].vx;
            s16 y1 = task->ringPoints[5][i + 1].vy;
            u32 color = (LINE_LEVEL(task) >> 2) | ((LINE_LEVEL(task) >> 1) << 8) | (LINE_LEVEL(task) << 16);

            from.vx = x0;
            from.vy = y0;
            from.vz = z;
            to.vx = x1;
            to.vy = y1;
            to.vz = z;
            shape.ends[0] = &from;
            shape.ends[1] = &to;
            shape.colors[0] = color;
            shape.colors[1] = color;
            packet = (u8 *)buildLineG2(&shape, packet, ot, shift);
        }
        task->ringScales[ring] = (task->ringScales[ring] + 0x10) & 0xFFF;
    }
    PRIM_BUFFER_FREE = packet;
}

/* Draws the tunnel's walls: between each of the first five rings and the next, 32 shaded POLY_GT4 panels (page 8,
 * the CLUT at (0x200, 0xFF), US 0xFD, 16 texels of a 12-panel strip each, scrolling with spawnCounter), turned
 * by TITLE_SPIN 0x800 in front of the camera. A ring's brightness is ring * 21 / 80 of the shown level (up to
 * 80), raised by the step's frame while the logo hides. Nothing while the level is 0. */
void TitleLogoTask_drawPanels(TitleLogoTask *task) {
    MATRIX m;
    PolyGT4Shape shape;
    u16 v = ~task->spawnCounter & 0x3F;
    u8 *packet = PRIM_BUFFER_FREE;
    u_long *ot;
    s32 shift;
    s32 ring;
    s32 i;

    shape.flags = 0;
    ot = task->camera.ot.slots;
    shift = task->camera.zShift;
    if (task->shownCopyrightLevel == 0) {
        return;
    }
    shape.tpage = 8;
#if VERSION_JP
    shape.clut = getClut(0x200, 0xFF);
#else
    shape.clut = getClut(0x200, 0xFD); /* the CLUT TitleLogoTask_pulseClut pulses */
#endif
    matrixInitRotationZ(&m, TITLE_SPIN);
    m.t[0] = 0;
    m.t[1] = 0;
    m.t[2] = 0x800;
    setModelMatrix(&m);
    for (ring = 0; ring < 5; ring++) {
        u8 level = task->shownCopyrightLevel;
        s32 ringShade;
        u16 inner;
        u16 outer;

        if (level > 80) {
            level = 80;
        }
        ringShade = level * 21;
        inner = ring * ringShade / 80;
        outer = (ring + 1) * ringShade / 80;
        if (task->step == TITLE_LOGO_STEP_HIDE_LOGO) {
            inner += task->stepFrame;
            if (inner > 0xFF) {
                inner = 0xFF;
            }
            outer += task->stepFrame;
            if (outer > 0xFF) {
                outer = 0xFF;
            }
        }
        /* The match depends on this order of the stores: loop.c hoists the invariants it meets first (v + 0x3F,
         * the inner colour) and leaves the outer colour, met last, to its second pass. */
        for (i = 0; i < 32; i++) {
            s16 u = (i % 12) * 16;

            shape.u0 = u;
            shape.v0 = v;
            shape.u1 = u + 15;
            shape.v1 = v;
            shape.u2 = u;
            shape.v2 = v + 0x3F;
            shape.u3 = u + 15;
            shape.v3 = v + 0x3F;
            shape.colors[0] = shape.colors[1] = inner | (inner << 8) | (inner << 16);
            shape.corners[0] = (SVECTOR *)&task->ringPoints[ring][i];
            shape.corners[1] = (SVECTOR *)&task->ringPoints[ring][i + 1];
            shape.corners[2] = (SVECTOR *)&task->ringPoints[ring + 1][i];
            shape.corners[3] = (SVECTOR *)&task->ringPoints[ring + 1][i + 1];
            shape.colors[2] = shape.colors[3] = outer | (outer << 8) | (outer << 16);
            packet = (u8 *)buildPolyGT4(&shape, packet, ot, shift);
        }
    }
    PRIM_BUFFER_FREE = packet;
}

#if VERSION_JP
/* Fills the tunnel with its logo pieces: one every 8 texels of the logo's 200 by 88 picture. */
void TitleLogoTask_spawnLogoPieces(TitleLogoTask *task) {
    Entity *piece = NULL;
    s32 u;
    s32 v;

    for (u = 0; u < 200; u += 8) {
        for (v = 0; v < 88; v += 8) {
            piece = NEW_ENTITY_OF(TitleLogoPiece, TitleLogoPiece_init, task, u, v);
            if (piece != NULL) {
                entityGroupAppend(&task->group, piece);
            }
        }
    }
}

/* Does nothing, in a stack frame of 0x18 bytes. */
void func_800683D0(void) {
    s32 unused[6]; /* unused, but it is in the original stack frame */
}

/* Draws the logo as two POLY_FT4 halves of 204x175 texels (pages 0x8A and 0x8C), scaled by logoScale about the
 * screen's centre line, growing up from y 0xE0. The match depends on `(logoScale << 1) * 0x58` for the top, as in
 * the US copy: the game multiplies 88 by a register holding twice the scale, and the height by 0xB0 apart. */
void TitleLogoTask_drawLogo(TitleLogoTask *task, u_long *ot) {
    s32 halfWidth;
    s32 x;
    s32 top;
    s32 height;
    POLY_FT4 *poly;

    if (task->logoScale == 0) {
        return;
    }
    halfWidth = (task->logoScale * 0xCC) >> 12;
    x = 0x100 - halfWidth;
    top = 0xE0 - (((task->logoScale << 1) * 0x58) >> 12);
    height = (task->logoScale * 0xB0) >> 12;
    poly = allocPolyFT4();
    poly->r0 = task->logoBrightness;
    poly->g0 = task->logoBrightness;
    poly->b0 = task->logoBrightness;
    setXY4(poly, x, top, x + halfWidth, top, x, top + height, x + halfWidth, top + height);
    setUV4(poly, 0, 0, 0xCC, 0, 0, 0xAF, 0xCC, 0xAF);
    poly->tpage = 0x8A;
    poly->clut = 0x3FE8;
    AddPrim(ot, poly);

    x = 0x100;
    poly = allocPolyFT4();
    poly->r0 = task->logoBrightness;
    poly->g0 = task->logoBrightness;
    poly->b0 = task->logoBrightness;
    setXY4(poly, x, top, x + halfWidth, top, x, top + height, x + halfWidth, top + height);
    setUV4(poly, 0, 0, 0xCC, 0, 0, 0xAF, 0xCC, 0xAF);
    poly->tpage = 0x8C;
    poly->clut = 0x3FE8;
    AddPrim(ot, poly);
}
#else
/* Draws the logo as two POLY_FT4 halves of 204x207 texels (pages 0x8A and 0x8C), scaled by logoScale about the
 * screen's centre line and moved by the shake. The match depends on `(logoScale << 1) * 0x58`: the game multiplies
 * 88 by a register holding twice the scale (`* 0xB0` gives another shift-and-add sequence), and on the shake added
 * in its own statements (in one expression the constants fold into the shake's add). */
void TitleLogoTask_drawLogo(TitleLogoTask *task, u_long *ot) {
    s32 halfWidth;
    s32 x;
    s32 top;
    s32 height;
    POLY_FT4 *poly;

    if (task->logoScale == 0) {
        return;
    }
    halfWidth = (task->logoScale * 0xCC) >> 12;
    x = 0x100 - halfWidth;
    top = 0x112 - (((task->logoScale << 1) * 0x58) >> 12);
    x += task->shakeX;
    top += task->shakeY;
    height = (task->logoScale * 0xCF) >> 12;
    poly = allocPolyFT4();
    poly->r0 = task->logoBrightness;
    poly->g0 = task->logoBrightness;
    poly->b0 = task->logoBrightness;
    setXY4(poly, x, top, x + halfWidth, top, x, top + height, x + halfWidth, top + height);
    setUV4(poly, 0, 0, 0xCC, 0, 0, 0xCF, 0xCC, 0xCF);
    poly->tpage = 0x8A;
    poly->clut = 0x3FE8;
    AddPrim(ot, poly);

    x = task->shakeX + 0x100;
    poly = allocPolyFT4();
    poly->r0 = task->logoBrightness;
    poly->g0 = task->logoBrightness;
    poly->b0 = task->logoBrightness;
    setXY4(poly, x, top, x + halfWidth, top, x, top + height, x + halfWidth, top + height);
    setUV4(poly, 0, 0, 0xCC, 0, 0, 0xCF, 0xCC, 0xCF);
    poly->tpage = 0x8C;
    poly->clut = 0x3FE8;
    AddPrim(ot, poly);
}
#endif

#if VERSION_JP
#define PRESS_START_Y 0x110
#else
#define PRESS_START_Y 0x142
#endif

/* Draws the press Start prompt (title.tim's 255 x 31 at (0, 0x58), clut 0x7FEB) at (0x80, PRESS_START_Y),
 * semi-transparent, blinking with promptPhase: as bright as 0x60 - 3/128 of its cosine, at most 0x80. Only in the
 * steps before the logo's exit. */
void TitleLogoTask_drawPressStart(TitleLogoTask *task, u_long *ot) {
    if (task->step < TITLE_LOGO_STEP_HIDE_LOGO && task->step != TITLE_LOGO_STEP_END) {
        s32 level = 0x60 - ((COS_SIN_TABLE[task->promptPhase & 0xFFF].cos * 3) >> 7);
        u8 brightness;

        /* The match depends on this if/else order (jump sets 0x80 first, in the branch's delay slot). */
        if (level <= 0x80) {
            brightness = level;
        } else {
            brightness = 0x80;
        }

        if (brightness != 0) {
            POLY_FT4 *poly = allocPolyFT4();

            setRGB0(poly, brightness, brightness, brightness);
            setXY4(poly, 0x80, PRESS_START_Y, 0x17F, PRESS_START_Y, 0x80, PRESS_START_Y + 0x1F, 0x17F,
                   PRESS_START_Y + 0x1F);
            setUV4(poly, 0, 0x58, 0xFF, 0x58, 0, 0x77, 0xFF, 0x77);
            poly->tpage = 0x3A;
            poly->clut = 0x7FEB;
            SetSemiTrans(poly, 1);
            AddPrim(ot, poly);
        }
    }
}

/* On Start or circle on either pad: destroys the group's entities and moves to the wait for Start, the
 * logo at full (brightness 0xFF, scale 0x1000, shownCopyrightLevel 0x50); the US build also clears makeStreaks
 * and the shake. */
void TitleLogoTask_checkSkip(TitleLogoTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;

    /* The match depends on both presses or-ed in one expression: the first result then takes the pad
     * manager's register (a variable for it costs a third one). */
    if ((padManagerGetPressed(pads, 0) | padManagerGetPressed(pads, 1)) & (PADstart | PADRright)) {
        entityGroupDestroyAll(&task->group);
        task->logoBrightness = 0xFF;
        task->logoScale = 0x1000;
        task->shownCopyrightLevel = 0x50;
        task->step = TITLE_LOGO_STEP_WAIT_START;
#if VERSION_US
        task->makeStreaks = 0;
        task->shakeX = 0;
        task->shakeY = 0;
#endif
    }
}

/* On Start on either pad: moves to the logo's exit (startPressed set, the prompt's phase and stepFrame
 * cleared). */
void TitleLogoTask_checkStart(TitleLogoTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;

    /* The match depends on one expression, as in TitleLogoTask_checkSkip. */
    if ((padManagerGetPressed(pads, 0) | padManagerGetPressed(pads, 1)) & PADstart) {
        task->startPressed = 1;
        task->promptPhase = 0;
        task->step = TITLE_LOGO_STEP_HIDE_LOGO;
        task->stepFrame = 0;
    }
}

#if VERSION_JP
/* The constructor of the entity class of vtable TITLE_LOGO_PIECE_VTABLE: the piece at (u, v) of the logo, with a
 * random start angle, orbit speed and radius, and a random wait of up to 63 frames. */
TitleLogoPiece *TitleLogoPiece_init(TitleLogoPiece *piece, TitleLogoTask *owner, s16 u, s16 v) {
    entityInit(&piece->entity, 0);
    piece->entity.vtable = &TITLE_LOGO_PIECE_VTABLE.entries;
    piece->move.orbit.angle = mersenneTwisterGenerate(&owner->random) & 0xFFF;
    piece->move.orbit.radius = 0;
    piece->move.orbit.speed = (s32)mersenneTwisterGenerate(&owner->random) % 16;
    piece->move.orbit.targetRadius = mersenneTwisterGenerate(&owner->random) % (426 << 12);
    piece->homeX = (u + 159) << 12;
    piece->homeY = (v + 120) << 12;
    piece->phase = TITLE_LOGO_PIECE_WAIT;
    piece->timer = -(mersenneTwisterGenerate(&owner->random) & 0x3F);
    piece->u = u;
    piece->v = v;
    piece->spin = 0;
    return piece;
}

/* The destructor of the entity class of vtable TITLE_LOGO_PIECE_VTABLE, which TitleLogoPiece_init installs. */
void TitleLogoPiece_destroy(Entity *entity, s32 flags) {
    entity->vtable = &TITLE_LOGO_PIECE_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* The piece's tick: waits for its timer; orbits for 200 frames (spinning, the angle moved by speed, the radius
 * easing to its target), then flies home from its orbit's point over 64 to 127 frames, facing the way, its spin
 * slowing; rests at home for 0x80 frames and deletes itself. */
void TitleLogoPiece_tick(TitleLogoPiece *piece, TitleLogoTask *owner) {
    s32 x;
    s32 y;
    s32 sin; /* The match depends on the sine read before the ellipse's height is divided. */

    switch (piece->phase) {
    case TITLE_LOGO_PIECE_WAIT:
        if (++piece->timer >= 0) {
            piece->phase++;
        }
        break;
    case TITLE_LOGO_PIECE_ORBIT:
        piece->spin += piece->move.orbit.speed << 4;
        piece->move.orbit.angle += piece->move.orbit.speed;
        piece->move.orbit.radius += (piece->move.orbit.targetRadius - piece->move.orbit.radius) >> 6;
        if (++piece->timer >= 200) {
            piece->timer = (mersenneTwisterGenerate(&owner->random) & 0x3F) + 0x40;
            /* the orbit's point, where the flight starts (the flight's fields share the orbit's) */
            x = (piece->move.orbit.radius >> 12) * COS_SIN_TABLE[piece->move.orbit.angle & 0xFFF].cos + (256 << 12);
            sin = COS_SIN_TABLE[piece->move.orbit.angle & 0xFFF].sin;
            y = (piece->move.orbit.radius * 480 / 512 >> 12) * sin + (240 << 12);
            piece->move.flight.x = x;
            piece->move.flight.y = y;
            piece->move.flight.vx = (piece->homeX - x) / piece->timer;
            piece->move.flight.vy = (piece->homeY - y) / piece->timer;
            piece->spin = ratan2(piece->move.flight.vy, piece->move.flight.vx);
            piece->phase++;
        }
        break;
    case TITLE_LOGO_PIECE_RETURN:
        piece->spin -= piece->spin >> 4;
        piece->move.flight.x += piece->move.flight.vx;
        piece->move.flight.y += piece->move.flight.vy;
        if (--piece->timer <= 0) {
            piece->timer = 0;
            piece->move.flight.vx = 0;
            piece->move.flight.vy = 0;
            piece->spin = 0;
            piece->phase++;
            piece->move.flight.x = piece->homeX;
            piece->move.flight.y = piece->homeY;
        }
        break;
    default:
        if (++piece->timer >= 0x80) {
            entityDelete(&piece->entity);
        }
        break;
    }
}

/* Draws the piece (nothing while it waits): its 8x8 square of the logo at (u, v) of page 0x9A, turned by spin
 * about its centre, at its orbit's point (an ellipse around (256, 240), 480/512 as high as wide) or its flight's. */
void TitleLogoPiece_draw(TitleLogoPiece *piece) {
    u_long *ot = FRAME_OT.firstDrawn + 3;
    s16 x;
    s32 y;

    if (piece->phase == TITLE_LOGO_PIECE_WAIT) {
        return;
    }
    if (piece->phase == TITLE_LOGO_PIECE_ORBIT) {
        s32 sin; /* The match depends on the sine read before the ellipse's height is divided. */

        x = ((piece->move.orbit.radius >> 12) * COS_SIN_TABLE[piece->move.orbit.angle & 0xFFF].cos >> 12) + 256;
        sin = COS_SIN_TABLE[piece->move.orbit.angle & 0xFFF].sin;
        y = ((piece->move.orbit.radius * 480 / 512 >> 12) * sin >> 12) + 240;
    } else {
        x = piece->move.flight.x >> 12;
        y = (s16)(piece->move.flight.y >> 12);
    }
    {
        /* The match depends on the corners initialized here, after the position. */
        VECTOR corners[4] = { { -4, -4, 0 }, { 4, -4, 0 }, { -4, 4, 0 }, { 4, 4, 0 } };
        MatrixWords m;
        POLY_FT4 *poly;

        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.m.t[0] = x;
        m.m.t[1] = y;
        m.m.t[2] = 0;
        matrixSetRotationZ(&m.m, piece->spin);
        matrixTransformVecs(&m.m, corners, corners, 4);
        poly = allocPolyFT4();
        setRGB0(poly, 0x80, 0x80, 0x80);
        poly->x0 = corners[0].vx;
        poly->y0 = corners[0].vy;
        poly->x1 = corners[1].vx;
        poly->y1 = corners[1].vy;
        poly->x2 = corners[2].vx;
        poly->y2 = corners[2].vy;
        poly->x3 = corners[3].vx;
        poly->y3 = corners[3].vy;
        poly->u0 = piece->u;
        poly->v0 = piece->v;
        poly->u1 = piece->u + 8;
        poly->v1 = piece->v;
        poly->u2 = piece->u;
        poly->v2 = piece->v + 8;
        poly->u3 = piece->u + 8;
        poly->v3 = piece->v + 8;
        poly->tpage = 0x9A;
        poly->clut = 0x3FE8;
        AddPrim(ot, poly);
    }
}

/* the (u, width) of each letter's glyph, by TitleLetter's index. The match depends on the const: its loads move
 * above the stores to the object. */
static const u8 TITLE_LETTERS[][2] = {
    { 0x01, 0x28 }, { 0x2C, 0x0C }, { 0x3B, 0x2D }, { 0x2C, 0x0C },
    { 0x6A, 0x30 }, { 0x9D, 0x2D }, { 0xCD, 0x28 }, { 0x00, 0x00 },
};

/* TitleLetter's constructor: starts at a random point of the ellipse around (256, 240) (radii 0x180 and 0x1E0
 * in 20.12, the angle spread by index), heading there in 0x78 frames after a delay of 20 frames per index. */
TitleLetter *TitleLetter_init(TitleLetter *letter, TitleLogoTask *owner, s32 index, u16 clut) {
    s32 angle;

    entityInit(&letter->entity, 0);
    letter->entity.vtable = &TITLE_LETTER_VTABLE.entries;
    angle = index * 0x249 + (mersenneTwisterGenerate(&owner->random) & 0x7FF);
    letter->x = 0x100000 - COS_SIN_TABLE[angle & 0xFFF].cos * 0x180;
    letter->y = 0xF0000 - COS_SIN_TABLE[angle & 0xFFF].sin * 0x1E0;
    letter->vx = (0x100000 - letter->x) / 0x78;
    letter->vy = (0xF0000 - letter->y) / 0x78;
    letter->scale = 0x1000;
    letter->frame = -index * 20;
    letter->u = TITLE_LETTERS[index][0];
    letter->width = TITLE_LETTERS[index][1];
    letter->brightness = 0xF0;
    letter->clut = clut;
    return letter;
}

/* The destructor of the entity class of vtable TITLE_LETTER_VTABLE, which TitleLetter_init installs. */
void TitleLetter_destroy(Entity *entity, s32 flags) {
    entity->vtable = &TITLE_LETTER_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* TitleLetter's tick: once its delay is over it moves, grows by 0x33 and fades by 1 a frame; it deletes
 * itself after frame 0xF0. */
void TitleLetter_tick(TitleLetter *letter) {
    if (letter->frame > 0) {
        letter->x += letter->vx;
        letter->y += letter->vy;
        letter->scale += 0x33;
        letter->brightness--;
    }
    if (++letter->frame > 0xF0) {
        entityDelete(&letter->entity);
    }
}

/* TitleLetter's draw, from frame 0: a semi-transparent POLY_FT4 of the width by 60 texels at (u, 0xB2) of
 * page 0x2A with its clut, scaled by scale and centred on (x, y), its shade brightness * 192 / 240. */
void TitleLetter_draw(TitleLetter *letter) {
    u_long *ot;
    s16 w, h, left, top;
    u8 shade;
    POLY_FT4 *poly;

    if (letter->frame < 0) {
        return;
    }
    ot = FRAME_OT.firstDrawn + 3;
    w = (letter->scale * letter->width) >> 12;
    h = (letter->scale * 60) >> 12;
    left = (letter->x >> 12) - (w >> 1);
    top = (letter->y >> 12) - (h >> 1);
    shade = letter->brightness * 192 / 240;
    poly = allocPolyFT4();
    poly->r0 = shade;
    poly->g0 = shade;
    poly->b0 = shade;
    poly->x0 = left;
    poly->y0 = top;
    poly->x1 = left + w;
    poly->y1 = top;
    poly->x2 = left;
    poly->y2 = top + h;
    poly->x3 = left + w;
    poly->y3 = top + h;
    poly->u0 = letter->u;
    poly->v0 = 0xB2;
    poly->u1 = letter->u + letter->width;
    poly->v1 = 0xB2;
    poly->u2 = letter->u;
    poly->v2 = 0xEE;
    poly->u3 = letter->u + letter->width;
    poly->v3 = 0xEE;
    poly->tpage = 0x2A;
    poly->clut = letter->clut;
    SetSemiTrans(poly, 1);
    AddPrim(ot, poly);
}
#endif

/* The constructor of the entity class of vtable TITLE_STREAK_VTABLE: at the origin of the owner (the title
 * logo task), moving at 1/512 of the sine and cosine of a random angle. */
TitleStreak *TitleStreak_init(TitleStreak *streak, TitleLogoTask *owner) {
    u32 angle;

    entityInit(&streak->entity, 0);
    streak->entity.vtable = &TITLE_STREAK_VTABLE.entries;
    streak->owner = owner;
    streak->position.vx = 0;
    streak->position.vy = 0;
    streak->position.vz = 0;
    streak->position.pad = 0;
    streak->velocity.vx = 0;
    streak->velocity.vy = 0;
    streak->velocity.vz = 0;
    streak->velocity.pad = 0;
    angle = mersenneTwisterGenerate(&owner->random);
    streak->velocity.vx = COS_SIN_TABLE[angle & 0xFFF].sin >> 9;
    streak->velocity.vy = COS_SIN_TABLE[angle & 0xFFF].cos >> 9;
    return streak;
}

/* The destructor of the entity class of vtable TITLE_STREAK_VTABLE, which TitleStreak_init installs. */
void TitleStreak_destroy(Entity *entity, s32 flags) {
    entity->vtable = &TITLE_STREAK_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* Moves the entity by its velocity and deletes it once it is more than 0x400 away in x or y.
 * The match depends on the vector sum reading everything before writing (as vecAddInPlace). */
void TitleStreak_tick(TitleStreak *streak) {
    s32 x = streak->position.vx;
    s32 y = streak->position.vy;
    s32 z = streak->position.vz;

    x += streak->velocity.vx;
    y += streak->velocity.vy;
    z += streak->velocity.vz;
    streak->position.vx = x;
    streak->position.vy = y;
    streak->position.vz = z;
    if (ABS(x) > 0x400 || ABS(y) > 0x400) {
        entityDelete(&streak->entity);
    }
}

/* Draws the streak as an additive line from its position back to 8 times its position less its velocity, black
 * to orange, in the owner's camera turned by TITLE_SPIN about z. */
void TitleStreak_draw(TitleStreak *streak) {
    SVECTOR from;
    SVECTOR to;
    MATRIX rotation;
    LineG2Shape shape;
    u_long *ot;
    s32 shift;
    u8 *packet;
    s16 x;
    s16 y;

#if VERSION_US
    if (streak->owner->makeStreaks == 0) {
        return;
    }
#endif
    ot = streak->owner->camera.ot.slots;
    shift = streak->owner->camera.zShift;
    packet = PRIM_BUFFER_FREE;
    shape.flags = 0;
    matrixInitRotationZ(&rotation, TITLE_SPIN);
    setModelMatrix(&rotation);
    from.vz = 0;
    to.vz = 0;
    shape.ends[0] = &from;
    /* The match depends on x and y as s16 locals: they are read with lh, the line's end with lhu. */
    x = streak->position.vx;
    y = streak->position.vy;
    from.vx = x;
    from.vy = y;
    shape.ends[1] = &to;
    to.vx = (streak->position.vx - streak->velocity.vx) << 3;
    to.vy = (streak->position.vy - streak->velocity.vy) << 3;
    shape.colors[0] = 0;
    shape.colors[1] = 0x806020;
    shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    PRIM_BUFFER_FREE = (u8 *)buildLineG2(&shape, packet, ot, shift);
}

/* The constructor of the entity class of vtable TITLE_SPARKLE_VTABLE: TitleStreak_init's, at 1/256 of the
 * sine and cosine, keeping the random number, the speed and a distance and frame of 0.
 * The match depends on the velocity's address taken into a local right after the owner is set (it stays in $s1
 * across the random call) and on the last three fields cleared in the order brightness, distance, frame. */
TitleSparkle *TitleSparkle_init(TitleSparkle *sparkle, TitleLogoTask *owner) {
    VECTOR *velocity;

    entityInit(&sparkle->entity, 0);
    sparkle->entity.vtable = &TITLE_SPARKLE_VTABLE.entries;
    sparkle->owner = owner;
    velocity = &sparkle->velocity;
    sparkle->position.vx = 0;
    sparkle->position.vy = 0;
    sparkle->position.vz = 0;
    sparkle->position.pad = 0;
    sparkle->velocity.vx = 0;
    sparkle->velocity.vy = 0;
    sparkle->velocity.vz = 0;
    sparkle->velocity.pad = 0;
    sparkle->randomAngle = mersenneTwisterGenerate(&owner->random);
    sparkle->velocity.vx = COS_SIN_TABLE[sparkle->randomAngle & 0xFFF].sin >> 8;
    sparkle->velocity.vy = COS_SIN_TABLE[sparkle->randomAngle & 0xFFF].cos >> 8;
    sparkle->speed = vecGetLength(velocity);
    sparkle->brightness = 0;
    sparkle->distance = 0;
    sparkle->frame = 0;
    return sparkle;
}

/* The destructor of the entity class of vtable TITLE_SPARKLE_VTABLE, which TitleSparkle_init installs. */
void TitleSparkle_destroy(Entity *entity, s32 flags) {
    entity->vtable = &TITLE_SPARKLE_VTABLE.entries;
    entityDestroy(entity, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(entity);
    }
}

/* Moves the entity on by its speed: brightens it by 1 a frame up to 0x80 for its first 0x200, then a quarter
 * of the way to 0x80 a frame; deletes it past 0x400, else counts its frames. */
void TitleSparkle_tick(TitleSparkle *sparkle) {
    sparkle->distance += sparkle->speed;
    if (sparkle->distance < 0x200) {
        sparkle->brightness++;
        if (sparkle->brightness > 0x80) {
            sparkle->brightness = 0x80;
        }
    } else {
        sparkle->brightness += (0x80 - sparkle->brightness) >> 2;
    }
    if (sparkle->distance > 0x400) {
        entityDelete(&sparkle->entity);
    } else {
        sparkle->frame++;
    }
}

/* The shape buildPolyFT4 projects: PolyGT4Shape twin without the colours (the battle overlays call the
 * same layout PolyFT4Shape; the title includes no battle header, so it keeps its own). */
typedef struct PolyFT4Shape {
    u32 flags;
    const SVECTOR *corners[4];
    u32 color;
    u16 uv0, clut;
    u16 uv1, tpage;
    u16 uv2, pad22;
    u16 uv3, pad26;
} PolyFT4Shape;

/* Draws a sparkle: its four corners (SPARKLE_CORNERS) turned by its frame, scaled by its brightness and moved
 * out by its distance (turned again by its random angle), and the semi-transparent quad between them at
 * PRIM_BUFFER_FREE. The match depends on: the cast to GridVertex in the loop (without it the loop's pointer
 * and &corners[0] merge and the shape's corner pointers take a register); value read between the first two
 * corner pointers (the load order sets sparkle's and scale's register priorities); and matrix for the first
 * matrixRotateZ (it keeps &m.m in fp for the calls after the loop). */
void TitleSparkle_draw(TitleSparkle *sparkle) {
    MatrixWords m;
    VECTOR screen[4];
    GridVertex corners[4];
    SVECTOR unused[4];
    PolyFT4Shape shape;
    u8 *packet = PRIM_BUFFER_FREE;
    u_long *ot = sparkle->owner->camera.ot.lastDrawn;
    s32 shift = sparkle->owner->camera.zShift;
    s16 brightness = 0x80 - (sparkle->distance >> 3);
    s32 scale = (0x80 - brightness) << 5;
    s32 i;
    s16 x, y, z;
    s16 value;

    shape.flags = 0;
    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    m.m.t[0] = 0;
    m.m.t[1] = 0;
    m.m.t[2] = 0;
    MATRIX *matrix = &m.m;
    matrixRotateZ(matrix, (u16)sparkle->frame << 4);
    for (i = 0; i < 4; i++) {
        matrixTransformVec(&m.m, &screen[i], &SPARKLE_CORNERS[i]);
        x = screen[i].vx;
        y = screen[i].vy;
        z = screen[i].vz;
        ((GridVertex *)corners)[i].vx = x;
        ((GridVertex *)corners)[i].vy = y;
        ((GridVertex *)corners)[i].vz = z;
    }
    m.words[0] = (u16)scale;
    m.words[1] = 0;
    m.words[2] = (u16)scale;
    m.words[3] = 0;
    m.words[4] = (u16)scale;
    m.m.t[0] = 0;
    m.m.t[1] = 0;
    m.m.t[2] = 0;
    MATRIX *translate = &m.m;
    matrixRotateZ(&m.m, sparkle->randomAngle);
    matrixTranslate(translate, 0, sparkle->distance, 0);
    setModelMatrix(&m.m);
    shape.corners[0] = (SVECTOR *)&corners[0];
    value = sparkle->brightness;
    shape.corners[1] = (SVECTOR *)&corners[1];
    shape.corners[2] = (SVECTOR *)&corners[2];
    shape.corners[3] = (SVECTOR *)&corners[3];
    ((u8 *)&shape.uv0)[0] = 0;
    ((u8 *)&shape.uv0)[1] = 0x78;
    ((u8 *)&shape.uv1)[0] = 0x1F;
    ((u8 *)&shape.uv1)[1] = 0x78;
    ((u8 *)&shape.uv2)[0] = 0;
    ((u8 *)&shape.uv2)[1] = 0x97;
    ((u8 *)&shape.uv3)[0] = 0x1F;
    ((u8 *)&shape.uv3)[1] = 0x97;
    shape.tpage = 0x3A;
    shape.clut = 0x7FE8;
    shape.color = (value >> 1) | (value << 8) | (value << 17);
    shape.flags = (shape.flags & ~SPRITE_ABR_MASK) | SPRITE_SEMI_TRANS | 1;
    PRIM_BUFFER_FREE = (u8 *)buildPolyFT4(&shape, packet, ot, shift);
}

/* Update: keeps arg and runs the task's tick. */
void TitleLogoTask::update(s32 arg) {
    this->updateArg = arg;
    tick(arg);
}

#if VERSION_US
/* the title camera's eye, target and up */
extern const VECTOR TITLE_CAMERA_UP = { 0, 0x1000, 0, 0x1000 };
extern const VECTOR TITLE_CAMERA_TARGET = { 0, 0, 0, 0x1000 };
extern const VECTOR TITLE_CAMERA_EYE = { 0, 0, -0xA00, 0x1000 };
extern const char PATH_TITLE_TIM[] = "title/title.tim";
/* the title logo task's steps, by step */
extern const void (TitleLogoTask::*TITLE_LOGO_STEPS[])() __attribute__((section(".rodata"))) = {
    &TitleLogoTask::stepWait,
    &TitleLogoTask::stepShowLogo,
    &TitleLogoTask::stepWaitStart,
    &TitleLogoTask::stepHideLogo,
    &TitleLogoTask::stepFadeSongs,
    &TitleLogoTask::stepFadeOut,
    &TitleLogoTask::func_80067B60,
    &TitleLogoTask::func_80067B68,
    &TitleLogoTask::func_80067B70,
    &TitleLogoTask::func_80067B78,
};
#endif

/* a sparkle's four corners, 0x20 by 0x20 about its centre, then four corners no code names */
extern const VECTOR SPARKLE_CORNERS[] = {
    { -0x20, -0x20, 0, 0x1000 },
    { 0x20, -0x20, 0, 0x1000 },
    { -0x20, 0x20, 0, 0x1000 },
    { 0x20, 0x20, 0, 0x1000 },
};
extern const SVECTOR D_80064570[4] = {
    { -0x10, -0x100, 0, 0x1000 },
    { 0x10, -0x100, 0, 0x1000 },
    { -0x10, 0, 0, 0x1000 },
    { 0x10, 0, 0, 0x1000 },
};

extern const EntityVtableData TITLE_SPARKLE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TitleSparkle_tick),
        VTABLE_ENTRY(0, TitleSparkle_draw),
        VTABLE_ENTRY(0, TitleSparkle_destroy),
    },
    VTABLE_END,
};

extern const EntityVtableData TITLE_STREAK_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TitleStreak_tick),
        VTABLE_ENTRY(0, TitleStreak_draw),
        VTABLE_ENTRY(0, TitleStreak_destroy),
    },
    VTABLE_END,
};

#if VERSION_JP
extern const EntityVtableData TITLE_LETTER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TitleLetter_tick),
        VTABLE_ENTRY(0, TitleLetter_draw),
        VTABLE_ENTRY(0, TitleLetter_destroy),
    },
    VTABLE_END,
};

extern const EntityVtableData TITLE_LOGO_PIECE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, TitleLogoPiece_tick),
        VTABLE_ENTRY(0, TitleLogoPiece_draw),
        VTABLE_ENTRY(0, TitleLogoPiece_destroy),
    },
    VTABLE_END,
};
#endif
