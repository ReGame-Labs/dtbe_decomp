/* The credits (/credit.txt, /credit.k15, /title/credit.tim). Built as C++: the task has g++'s destructor and
 * virtual table, the destructor's buffers go through delete[] (g++ tests the pointer before
 * __builtin_vec_delete), and the tick ends with its TextPrinter's destructor. */

#include "common.h"
#include <libetc.h>
#include "engine/cd/read.h"
#include "engine/cd/file_load.h"
#include "engine/gfx/display.h"
#include "engine/gfx/fade.h"
#include "engine/gfx/ordering_table.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"
#include "engine/text/font.h"
#include "title/credits.h"
#include "title/title_classes.h"
#include "psyq.h"
#include "vtable.h"

EXTERN_C_BEGIN
/* the path of the credits' text, a pointer to the "/credit.txt" kept after STR_CREDITS_TASK_NAME */
extern char *CREDITS_TEXT_PATH;

/* creditsTaskInit's strings, kept as data: "no name" is followed by the "/credit.txt" of CREDITS_TEXT_PATH, and
 * "/title/credit.tim" by four zero bytes nothing reads, neither of which the literals of a C function give. */
INCLUDE_RODATA("title/nonmatchings/credits", STR_CREDITS_TASK_NAME);
extern char STR_CREDITS_TASK_NAME[]; /* "no name" */
INCLUDE_RODATA("title/nonmatchings/credits", PATH_CREDIT_K15);
extern char PATH_CREDIT_K15[]; /* "/credit.k15" */
INCLUDE_RODATA("title/nonmatchings/credits", PATH_CREDIT_TIM);
extern char PATH_CREDIT_TIM[]; /* "/title/credit.tim" */

s32 creditsCountLines(const u8 *text);
void splitLines(u8 **lines, u8 *text);
void setTimClutsStp(u32 *tims);
#if VERSION_JP
void drawCreditsOpeningPicture(u_long *ot, s32 x, s32 y, s32 brightness);
#endif
void drawCreditsEndPicture(u_long *ot, s32 x, s32 y, s32 brightness);
void drawCreditsSlide(u_long *ot, s32 x, s32 y, s32 slide, s32 brightness);
EXTERN_C_END

/* The credits' task: a 512 by 240 black screen, the text of CREDITS_TEXT_PATH cut into lines, the font
 * /credit.k15 and the pictures of /title/credit.tim, a fade in over 90 frames and music track 16 from its start. */
CreditsTask::CreditsTask(struct SystemContext *context) : Task(0, STR_CREDITS_TASK_NAME) {
    Display *display;
    u32 size;
    u32 *tims;

    display = CURRENT_DISPLAY;
    displaySetSize(display, 512, 240);
    displaySetVsyncMode(display, 0);
    displaySetClearColor(display, 0, 0, 0);
    displayClear(display);
    size = getFileSize(CREDITS_TEXT_PATH);
    this->text = new u8[size + 1];
    loadFileSync(this->text, CREDITS_TEXT_PATH, 0, 0);
    this->text[size] = '\0';
    this->lineCount = creditsCountLines(this->text);
    this->lines = new u8 *[this->lineCount];
    splitLines(this->lines, this->text);
    this->fontData = (u16 *)loadFile(PATH_CREDIT_K15);
    this->font = fontInit((Font *)operatorNew(sizeof(Font)), this->fontData);
    cacheReset(&getFontCache()->cache);
    tims = (u32 *)loadFile(PATH_CREDIT_TIM);
    setTimClutsStp(tims);
    uploadTims(tims);
    mainHeapFree(tims);
    fadeControlFadeOut(&FADE_CONTROL, 0);
    fadeControlFadeIn(&FADE_CONTROL, 90);
    this->scroll = 0xFFF10000;
    this->frame = 0;
    this->leaving = 0;
    seekMusicTrack(16, 1);
    soundControlResumeMusic(&SOUND_CONTROL);
}

/* Sets the STP bit of every CLUT color of a run of TIMs (/title/credit.tim), before they go to VRAM. */
void setTimClutsStp(u32 *tims) {
    TIM_IMAGE image;

    OpenTIM((u_long *)tims);
    while (ReadTIM(&image) != NULL) {
        u16 *color = (u16 *)image.caddr;

        if (color != NULL) {
            s32 count = image.crect->w * image.crect->h;
            s32 i;

            for (i = 0; i < count; i++) {
                color[i] |= 0x8000;
            }
        }
    }
}

/* The number of line breaks in text: creditsTaskInit's count of the credits' lines. */
s32 creditsCountLines(const u8 *text) {
    s32 lines = 0;
    u8 c;

    while ((c = *text++) != '\0') {
        if (c == '\n') {
            lines++;
        }
    }
    return lines;
}

/* Cuts text at its line breaks into lines, the start of each line that ends in one. */
void splitLines(u8 **lines, u8 *text) {
    u8 *line = text;
    u8 c;

    while ((c = *text++) != '\0') {
        if (c == '\n') {
            *lines++ = line;
            line = text;
            text[-1] = '\0';
        }
    }
}

/* The destructor of the credits task: stops the music, frees the text, its lines, the font and its data and
 * fades the screen in; g++ then destroys the Task. */
CreditsTask::~CreditsTask() {
    stopMusic();
    delete[] this->text;
    delete[] this->lines;
    if (this->font != NULL) {
        fontDestroy(this->font, DESTROY_DELETE);
    }
    mainHeapFree(this->fontData);
    fadeControlFadeIn(&FADE_CONTROL, 0);
}

#if VERSION_JP
#define CREDITS_SLIDES_START 0x12C /* the frame the first slide starts fading in */
#define CREDITS_SLIDE_FRAMES 0x280 /* from one slide's start to the next's */
#else
#define CREDITS_SLIDES_START 0x78
#define CREDITS_SLIDE_FRAMES 0x294
#endif

/* The credits' tick: scrolls the text up half a pixel a frame (16 lines of 16 pixels, each centered on x 368
 * with a red shadow), fades the seven slides in and out one after another, then the end picture; leaves on start
 * or at frame 0x1480 with a fade out and kills the task once it is done.
 * The match depends on the lines going through TextPrinter::print (its this copy keeps &printer in a saved
 * register shared with the destructor) and on the slides' own slideBrightness (a second use of brightness makes
 * it a global pseudo and moves the registers). */
void CreditsTask::tick(s32 arg) {
    u_long *ot;
    PadManager *pad;
    s32 first;
    s32 fine;
    s32 i;
    s32 line;
    s32 slide;
    s32 time;
    s32 slideFrames;
    s32 slideBrightness;
    s32 brightness;
#if VERSION_JP
    s32 y;
#endif

    if (this->killed) {
        return;
    }
    ot = FRAME_OT.firstDrawn + 5;
    pad = PAD_MANAGER_INSTANCE;
    TextPrinter printer(ot);
    printer.setShadow(1);
    printer.setShadowColor(0xFF0000);
    first = this->scroll >> 16;
    fine = (this->scroll >> 12) & 0xF;
    for (i = 0; i < 16; i++) {
        line = first + i;
        if (line < 0) {
            continue;
        }
        if (line >= this->lineCount) {
            break;
        }
        printer.x = 0x170 - strlen((char *)this->lines[line]) * 4;
        printer.y = i * 16 - fine;
        printer.print(this->lines[line]);
    }
    this->scroll += 0x800;
    slideFrames = CREDITS_SLIDE_FRAMES;
    for (slide = 0; slide < 7; slide++) {
        time = this->frame - slide * slideFrames - CREDITS_SLIDES_START;
        if (time > 0) {
            if (time < CREDITS_SLIDE_FRAMES + 0x20) {
                slideBrightness = 0x80;
                if (time < 0x20) {
                    slideBrightness = time * 4;
                }
                if (time > slideFrames) {
                    slideBrightness = 0x80 - (time - slideFrames) * 4;
                }
                drawCreditsSlide(ot, 0, 0, slide, slideBrightness);
            }
        }
    }
#if VERSION_JP
    y = 0x4C;
    brightness = this->frame * 4;
    if (brightness > 0x80) {
        brightness = 0x80;
    }
    if (this->frame > 0x5A) {
        y = 0xA6 - this->frame;
        if (y < -0x56) {
            y = -0x56;
        }
    }
    if (y > -0x56) {
        drawCreditsOpeningPicture(ot, 0x100, y, brightness);
    }
#endif
    brightness = this->frame - 0x12C0;
    if (brightness > 0x80) {
        brightness = 0x80;
    }
    if (brightness > 0) {
        drawCreditsEndPicture(ot, 0x100, 0x3C, brightness);
    }
    this->frame++;
    if (!this->leaving) {
        if (this->frame >= 0x1480 || (padManagerGetPressed(pad, -1) & PADstart)) {
            this->leaving = 1;
            fadeControlFadeOut(&FADE_CONTROL, 0x20);
        }
    } else if (fadeControlIsDone(&FADE_CONTROL)) {
        taskKill(this);
    }
}

#if VERSION_JP
/* Draws the credits' opening picture, only in the Japanese release: 408 x 88 of texture page 0x9A, as two 204 x 88
 * halves stacked in the texture (v 0 and 88) side by side from x - 204, y, as bright as brightness; nothing at
 * brightness 0. */
void drawCreditsOpeningPicture(u_long *ot, s32 x, s32 y, s32 brightness) {
    if (brightness != 0) {
        DR_TPAGE *tpage = allocDrTpage(0x9A);
        SPRT *sprt = allocSprt();

        sprt->x0 = x - 204;
        sprt->r0 = brightness;
        sprt->g0 = brightness;
        sprt->b0 = brightness;
        sprt->y0 = y;
        sprt->u0 = 0;
        sprt->v0 = 0;
        sprt->w = 204;
        sprt->h = 88;
        sprt->clut = 0x3E20;
        AddPrim(ot, sprt);
        sprt = allocSprt();
        sprt->r0 = brightness;
        sprt->g0 = brightness;
        sprt->b0 = brightness;
        sprt->x0 = x;
        sprt->y0 = y;
        sprt->u0 = 0;
        sprt->v0 = 88;
        sprt->w = 204;
        sprt->h = 88;
        sprt->clut = 0x3DE0;
        AddPrim(ot, sprt);
        AddPrim(ot, tpage);
    }
}
#endif

/* Draws the credits' end picture (256 x 120 from texture page 13) at x - 128, y, as bright as brightness;
 * nothing at brightness 0. */
void drawCreditsEndPicture(u_long *ot, s32 x, s32 y, s32 brightness) {
    if (brightness != 0) {
        DR_TPAGE *tpage = allocDrTpage(13);
        SPRT *sprt = allocSprt();

        sprt->x0 = x - 128;
        sprt->r0 = brightness;
        sprt->g0 = brightness;
        sprt->b0 = brightness;
        sprt->y0 = y;
        sprt->u0 = 0;
        sprt->v0 = 0;
        sprt->w = 256;
        sprt->h = 120;
        sprt->clut = 0x3DA0;
        AddPrim(ot, sprt);
        AddPrim(ot, tpage);
    }
}

/* Draws slide (0 to 6) of /title/credit.tim at x, y: its 112 x 240 texture stretched to 222 x 239, as bright as
 * brightness and semi-transparent; in VRAM slides 0 to 4 are texture pages from x 0x200 at y 0, 5 and 6 from
 * x 0x200 at y 0x100, each with its clut on row 0xFF - slide. Nothing at brightness 0. */
void drawCreditsSlide(u_long *ot, s32 x, s32 y, s32 slide, s32 brightness) {
    if (brightness != 0) {
        POLY_FT4 *poly = allocPolyFT4();
        s32 tx;
        u16 ty;

        setRGB0(poly, brightness, brightness, brightness);
        poly->x0 = x;
        poly->y0 = y;
        poly->x1 = x + 0xDE;
        poly->y1 = y;
        poly->x2 = x;
        poly->y2 = y + 0xEF;
        poly->x3 = x + 0xDE;
        poly->y3 = y + 0xEF;
        setUV4(poly, 0, 0, 0x6F, 0, 0, 0xEF, 0x6F, 0xEF);
        if (slide < 5) {
            tx = slide * 64 + 0x200;
            ty = 0;
        } else {
            tx = slide * 64 + 0xC0;
            ty = 0x100;
        }
        /* The match depends on ty being a u16 and on the x bits or-ed with the modes before ty's bit (srl, then
         * the ori on the x bits). */
        poly->tpage = (ty >> 4) | (((tx & 0x3FF) >> 6) | getTPage(1, 1, 0, 0));
        poly->clut = getClut(0x200, 0xFF - slide);
        SetSemiTrans(poly, 1);
        AddPrim(ot, poly);
    }
}

/* Update: keeps arg and runs the task's tick. */
void CreditsTask::update(s32 arg) {
    this->updateArg = arg;
    tick(arg);
}

INCLUDE_RODATA("title/nonmatchings/credits", _vt.11CreditsTask);
