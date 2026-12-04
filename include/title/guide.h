#ifndef DTBE_TITLE_GUIDE_H
#define DTBE_TITLE_GUIDE_H

/* The guide's task (title/guide.cpp, C++ only). */

/* GuideLogoTask's virtual table stays in the overlay's assembly (.rodata), so guide.cpp writes it out nowhere. */
#pragma interface

#include "common.h"
#include "engine/gfx/camera.h"
#include "engine/math/matrix.h"
#include "engine/math/random.h"
#include "engine/task/entity.h"
#include "engine/task/task.h"
#include "title/title_classes.h"

/* The guide logo task, which its constructor sets up: the host explains a bonus game in a window, typing its
 * text a character a frame, four lines a page. Its update keeps the argument and calls tick, as the other
 * TickTasks of the overlay. */
class GuideLogoTask : public Task {
public:
    /* 0x020 */ s32 updateArg; /* the argument of the last update */
    /* 0x024 */ EntityGroup entities;
    /* 0x034 */ TitleChara *chara; /* the guide's host (title_chara.c) */
    /* 0x038 */ u32 sound; /* a sound's handle (stopSound) */
    /* 0x03C */ Camera camera;
    /* 0x078 */ MatrixWords view; /* GuideLogoTask_tick looks at the guide through it */
    /* 0x098 */ VECTOR unk98; /* (0xC00, 0xC00, 0xC00) from GuideLogoTask_createModel; nothing reads it */
    /* 0x0A8 */ MersenneTwister random;
    /* 0xA6C */ u16 frame; /* counted every tick: the strips and the page mark follow it */
    /* 0xA6E */ s16 leaving; /* -1 once the guide fades out to leave */
    /* 0xA70 */ s16 leaveFrame; /* frames since it started leaving */
    /* 0xA72 */ s16 typeDelay; /* counts to 0x21 before the typing starts */
    /* 0xA74 */ u16 bonusGame; /* the constructor's argument: which text (GUIDE_TEXTS) and pictures */
    /* 0xA76 */ u16 typeAll; /* the confirm button set it: type the rest of the page at once */
    /* 0xA78 */ u16 typed; /* characters typed so far */
    /* 0xA7A */ u16 nextPageCount; /* the next page's first character count, and nextPageText its text */
    /* 0xA7C */ u16 pageCount; /* the page's, and pageText its text */
    /* 0xA7E */ u8 unkA7E[0xA80 - 0xA7E];
    /* 0xA80 */ u8 *nextPageText; /* in the text of bonusGame */
    /* 0xA84 */ u8 *pageText;
    /* 0xA88 */ s16 pageFull; /* GuideLogoTask_drawPageMark draws its blinking mark while it is set */
    /* 0xA8A */ s16 textDone; /* the whole text is out: the confirm button leaves */
    /* 0xA8C */ u32 playedVoices; /* a bit per voice tag already played (GuideLogoTask_typeText) */

    GuideLogoTask(struct SystemContext *context, u16 bonusGame) __asm__("guideLogoTaskInit");
    ~GuideLogoTask();
    void update(s32 arg) __asm__("GuideLogoTask_update");
    /* the frame: the host, the screen and the text, or the way out */
    virtual void tick(s32 arg) __asm__("GuideLogoTask_tick");
}; /* size 0xA90 */

#endif /* DTBE_TITLE_GUIDE_H */
