#ifndef DTBE_TITLE_CREDITS_H
#define DTBE_TITLE_CREDITS_H

/* The credits' task (title/credits.cpp, C++ only). */

/* CreditsTask's virtual table stays in the overlay's assembly (.rodata), so credits.cpp writes it out nowhere. */
#pragma interface

#include "common.h"
#include "engine/task/task.h"
#include "engine/text/font.h"

/* The credits' task, as its constructor builds it: /credit.txt's lines scroll up over the slides of
 * /title/credit.tim until Start or frame 0x1480. Its update keeps the argument and calls tick, as the other
 * TickTasks of the overlay. */
class CreditsTask : public Task {
public:
    /* 0x20 */ s32 updateArg; /* the argument of the last update */
    /* 0x24 */ u8 *text;   /* /credit.txt, its lines cut apart by splitLines */
    /* 0x28 */ u8 **lines; /* the start of each line of text */
    /* 0x2C */ Font *font;
    /* 0x30 */ u16 *fontData; /* /credit.k15 */
    /* 0x34 */ s32 lineCount; /* creditsCountLines' count of text */
    /* 0x38 */ s32 frame;     /* the slides, the pictures and the end are timed by it */
    /* 0x3C */ s32 leaving;   /* set on Start or at frame 0x1480: the task ends once the fade out is done */
    /* 0x40 */ s32 scroll;    /* in lines, 16.16 (the pixel is (scroll >> 12) & 0xF): 0x800 more a frame */

    CreditsTask(struct SystemContext *context) __asm__("creditsTaskInit");
    ~CreditsTask();
    void update(s32 arg) __asm__("CreditsTask_update");
    /* the frame: the text, the slides and pictures, and the fade out */
    virtual void tick(s32 arg) __asm__("CreditsTask_tick");
}; /* size 0x44 */

#endif /* DTBE_TITLE_CREDITS_H */
