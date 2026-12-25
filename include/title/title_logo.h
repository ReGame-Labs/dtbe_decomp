#ifndef DTBE_TITLE_TITLE_LOGO_H
#define DTBE_TITLE_TITLE_LOGO_H

/* The title screen's task (title/title_logo.cpp, C++ only). */

/* title_logo.cpp writes TitleLogoTask's virtual table out (#pragma implementation), after its code. */
#pragma interface

#include "common.h"
#include <libgpu.h>
#include "engine/gfx/camera.h"
#include "engine/gfx/sprite.h"
#include "engine/math/grid_vertex.h"
#include "engine/math/random.h"
#include "engine/task/entity.h"
#include "engine/task/task.h"

/* The title logo task, which its constructor sets up and tick runs. The US title screen was rewritten: its
 * object has another sprite and other fields, so the layout is per version. Offsets and unk names are the
 * Japanese ones; the US object has 0x28 more bytes before startPressed and 0x2C more before camera. Its update
 * keeps the argument and calls tick, as the other TickTasks of the overlay. */
class TitleLogoTask : public Task {
public:
    /* 0x0020 */ s32 updateArg; /* the argument of the last update */
#if VERSION_JP
    /* 0x0024 */ EntityGroup group;
    /* 0x0034 */ Sprite *copyright;  /* title.tim's copyright lines */
    /* 0x0038 */ Sprite *pressStart; /* its "press the Start button", drawn by TitleLogoTask_drawPressStart */
    /* 0x003C */ RECT clutRect;      /* the CLUT of title.tim's third image */
#else
    /* 0x0024 */ RECT clutRect;  /* 16 by 1 pixels at (0x200, 0xFD): a CLUT */
    /* 0x002C */ u16 clut[16];   /* that CLUT, read back from VRAM by TitleLogoTask_readClut */
    /* 0x004C */ u16 clutPhase; /* the phase of the sine TitleLogoTask_pulseClut pulses the CLUT with */
    /* 0x004E */ u8 unk4E[0x50 - 0x4E];
    /* 0x0050 */ EntityGroup group;
    /* 0x0060 */ Sprite *sprites[3];
#endif
    /* 0x0044 */ s32 startPressed; /* Start was pressed on the title */
    /* 0x0048 */ s32 unk48; /* only cleared, by the constructor */
    /* 0x004C */ s32 stepFrame; /* frames since the step began */
    /* 0x0050 */ s32 spawnRate;      /* added to spawnCounter a frame: 2, up to 8 from the logo's exit */
    /* 0x0054 */ s32 logoBrightness; /* 0x80 up to 0xFF */
    /* 0x0058 */ s32 logoScale;      /* 0x1000 the logo's own size */
    /* 0x005C */ s32 promptPhase;    /* the angle the press Start prompt blinks with */
    /* 0x0060 */ s32 shownCopyrightLevel; /* the copyright's level while the logo shows (80 full); Japan copies it into
                                         * copyrightLevel each frame */
    /* 0x0064 */ MATRIX view;
    /* 0x0084 */ GridVertex ringPoints[6][33]; /* the tunnel's rings (TitleLogoTask_initTunnel); word-aligned:
                                               * its constructor keeps the 0x84/0x86/0x88 offsets in the stores, which
                                               * gcc folds into the loop's pointer for a halfword-aligned SVECTOR */
    /* 0x06B4 */ s16 lineLevel; /* the tunnel lines' level (TitleLogoTask_drawRingLines); Japan makes streaks while
                                 * it is not 0 */
    /* 0x06B6 */ s16 ringCount;  /* the rings TitleLogoTask_drawRingLines draws, plus one: one more each 64 frames */
    /* 0x06B8 */ s32 ringScales[16]; /* each drawn ring's scale, 0x1000 for 1 */
    /* 0x06F8 */ s16 copyrightLevel; /* the copyright's brightness, 80 for full */
    /* 0x06FA */ s16 logoPhase; /* the US logo's entrance (stepShowLogo): 0 grows, 1 shrinks back, 2 shakes */
#if VERSION_US
    /* 0x06FC */ s16 shakeX; /* the US logo's shake: a damped sine added to its position */
    /* 0x06FE */ s16 shakeY;
#endif
    /* 0x06FC */ MersenneTwister random; /* the entities' random angles (TitleStreak_init) */
    /* 0x10C0 */ Camera camera;
    /* 0x10FC */ s32 step; /* TITLE_LOGO_STEP_*: the index of TITLE_LOGO_STEPS */
    /* 0x1100 */ s32 spawnCounter; /* an entity is made each time its low bits are 0 */
    /* 0x1104 */ u16 soundStarted;
    /* 0x1106 */ u8 unk1106[0x1108 - 0x1106];
    /* 0x1108 */ u32 sound; /* a sound's handle (stopSound) */
#if VERSION_US
    /* 0x110C */ s16 makeStreaks; /* 0x1138 in the US object, which alone has it: streaks are made (and drawn)
                                 * instead of sparkles, from the tunnel's setup until a skip */
#endif

    TitleLogoTask(struct SystemContext *context) __asm__("titleLogoTaskInit");
    ~TitleLogoTask();
    void update(s32 arg) __asm__("TitleLogoTask_update");
    /* the frame: the step, the entities, the logo and the tunnel */
    virtual void tick(s32 arg) __asm__("TitleLogoTask_tick");

    /* the steps, which tick calls through TITLE_LOGO_STEPS */
    void stepWait() __asm__("TitleLogoTask_stepWait");
    void stepShowLogo() __asm__("TitleLogoTask_stepShowLogo");
    void stepWaitStart() __asm__("TitleLogoTask_stepWaitStart");
    void stepHideLogo() __asm__("TitleLogoTask_stepHideLogo");
    void stepFadeSongs() __asm__("TitleLogoTask_stepFadeSongs");
    void stepFadeOut() __asm__("TitleLogoTask_stepFadeOut");
    /* Steps 6 to 9 of TITLE_LOGO_STEPS, empty: stepFadeOut ends the steps before them. */
    void func_80067B60() __asm__("func_80067B60");
    void func_80067B68() __asm__("func_80067B68");
    void func_80067B70() __asm__("func_80067B70");
    void func_80067B78() __asm__("func_80067B78");
};

#endif /* DTBE_TITLE_TITLE_LOGO_H */
