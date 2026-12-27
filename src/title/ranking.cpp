/* The ranking (title/ranking.tim). Built as C++: the task has g++'s destructor and virtual table, and
 * RankingTask_drawLines keeps its ZasciiPrinter's address in a stack slot for g++'s cleanup. */

/* writes out the virtual table of its header's class */
#pragma implementation
#include "common.h"
#include <libetc.h>
#include <stdio.h>
#include "engine/cd/file_load.h"
#include "engine/game/game_state.h"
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
#include "title/ranking.h"
#include "title/title_classes.h"

EXTERN_C_BEGIN
/* full-width "0.%-10s 000000": the rank, the name, and the score at text[0x10] */
extern const char STR_RANKING_LINE_FORMAT[];

SprtColorWords *drawImage(u_long *ot, s32 x, s32 y, const TitleImage *image);
void drawSideStrips(u_long *ot, s32 frame);

/* name_entry.cpp's */
void NameEntry_update(NameEntry *entry);
void NameEntry_draw(NameEntry *entry);
void NameEntry_storeRecord(NameEntry *entry, void *arg);
NameEntry *NameEntry_init(NameEntry *entry, s32 mode, s32 maxLength);
void NameEntry_open(NameEntry *entry);
void NameEntry_close(NameEntry *entry);
s32 NameEntry_openForScore(NameEntry *entry, RankingTable *table);
/* name_entry.cpp defines these two without a parameter, but the ranking passes them the entry */
void loadZasciiTim(NameEntry *entry);
void loadInputTim(NameEntry *entry);

s32 RankingTask_isSkipPressed(RankingTask *task);
void loadRankingTexture(RankingTask *task);
void writeWideNumber(u8 *text, s32 value, s32 digits);
void RankingTask_initLines(RankingTask *task);
void RankingTask_drawLines(RankingTask *task);
void RankingTask_drawFace(RankingTask *task, s32 character, s32 x, s32 y);
void RankingTask_drawLineBar(RankingTask *task, s32 x, s32 y);
void func_80073F8C(void);
void RankingTask_draw(RankingTask *task);
EXTERN_C_END

/* the ranking's pictures in /title/ranking.tim; RankingTask_draw draws the first, the 0x140 x 0xF0 background,
 * by hand */
static const TitleImage RANKING_IMAGES[] = {
    TITLE_IMAGE(0x7, 0, 0, 448, 255, 320, 240),
    TITLE_IMAGE(0x17, 0, 24, 448, 511, 248, 32),
    TITLE_IMAGE(0x17, 0, 0, 576, 251, 288, 24),
    TITLE_IMAGE(0x17, 0, 56, 448, 510, 128, 16),
    TITLE_IMAGE(0x17, 0, 72, 448, 509, 16, 64),
};

/* Draws image at (x, y): a SPRT, then the DR_TPAGE of its texture page, added to ot. Returns the SPRT. */
SprtColorWords *drawImage(u_long *ot, s32 x, s32 y, const TitleImage *image) {
    SprtColorWords *sprt = (SprtColorWords *)allocSprt();

    sprt->xy = (y << 16) | (x & 0xFFFF);
    sprt->uvClut = image->uvClut.word;
    sprt->wh = image->wh.word;
    AddPrim(ot, sprt);
    AddPrim(ot, allocDrTpage(image->tpage));
    return sprt;
}

/* Draws two columns of six 16 by 64 strips (texture (0..15, 0x48..0x88)) that scroll with frame: down at x 0x12E,
 * up at x 2. */
/* The match depends on frame & 0x3F written in each loop (GCSE shares the two) and on y declared per loop
 * (a function-wide y keeps the second loop's counter from being reversed). */
void drawSideStrips(u_long *ot, s32 frame) {
    s32 i;

    for (i = 0; i < 6; i++) {
        POLY_FT4 *poly = allocPolyFT4();
        s32 y = i * 64 + (frame & 0x3F);

        setRGB0(poly, 0x80, 0x80, 0x80);
        poly->x0 = 0x12E;
        poly->y0 = y - 64;
        poly->x1 = 0x13E;
        poly->y1 = y - 64;
        poly->x2 = 0x12E;
        poly->y2 = y;
        poly->x3 = 0x13E;
        poly->y3 = y;
        setUV4(poly, 0, 0x48, 0x10, 0x48, 0, 0x88, 0x10, 0x88);
        poly->tpage = 0x17;
        poly->clut = 0x7F5C;
        SetSemiTrans(poly, 1);
        AddPrim(ot, poly);
    }
    for (i = 0; i < 6; i++) {
        POLY_FT4 *poly = allocPolyFT4();
        s32 y = i * 64 - (frame & 0x3F);

        setRGB0(poly, 0x80, 0x80, 0x80);
        poly->x0 = 2;
        poly->y0 = y;
        poly->x1 = 0x12;
        poly->y1 = y;
        poly->x2 = 2;
        poly->y2 = y + 64;
        poly->x3 = 0x12;
        poly->y3 = y + 64;
        setUV4(poly, 0, 0x48, 0x10, 0x48, 0, 0x88, 0x10, 0x88);
        poly->tpage = 0x17;
        poly->clut = 0x7F5C;
        SetSemiTrans(poly, 1);
        AddPrim(ot, poly);
    }
}

/* The ranking's task: the records of the save, a name entry of 5 characters, a white 320 by 240 screen fading
 * in over 20 frames. With enterName the entry opens for the player's score (a sound when it does). */
RankingTask::RankingTask(struct SystemContext *context, s32 enterName) : Task(0, "no name") {
    Display *display;

    RankingTable_init(&this->records, (RankingRecord *)GAME_STATE.save.records, 8);
    NameEntry_init(&this->entry, NAME_ENTRY_MODE_NAME, 5);
    fadeControlFadeOut(&FADE_CONTROL, 0);
    fadeControlFadeIn(&FADE_CONTROL, 20);
    display = CURRENT_DISPLAY;
    displaySetSize(display, 320, 240);
    displaySetVsyncMode(display, 0);
    displaySetClearColor(display, 0xF0, 0xF0, 0xF0);
    this->enterName = enterName;
    this->frame = 0;
    loadRankingTexture(this);
    loadZasciiTim(&this->entry);
    if (this->enterName) {
        NameEntry_open(&this->entry);
        this->entry.maxLength = 5;
        loadInputTim(&this->entry);
        NameEntry_openForScore(&this->entry, &this->records);
    } else {
        NameEntry_close(&this->entry);
    }
    if (this->entry.active) {
        soundControlLoadSound(&SOUND_CONTROL, 0x8004, 1);
        soundControlPlaySound(&SOUND_CONTROL, 0x8004, 0);
    }
}

/* The destructor of the ranking's task: clears the screen to black, unloads the sounds, then destroys the
 * name entry and the records; g++ then destroys the Task. */
RankingTask::~RankingTask() {
    displaySetClearColor(CURRENT_DISPLAY, 0, 0, 0);
    soundControlUnloadSeps(&SOUND_CONTROL);
    soundControlUnloadVabs(&SOUND_CONTROL);
    NameEntry_destroy(&this->entry, DESTROY_BASES);
    RankingTable_destroy(&this->records, DESTROY_BASES);
}

/* The ranking's frame: runs the name entry while it is open; else draws the ranking, fades out at frame 0x1CC
 * (or on Start or the confirm button) and kills the task once the fade is done. */
void RankingTask::tick(s32 arg) {
    NameEntry *entry = &this->entry;

    if (this->entry.active != 0) {
        NameEntry_update(entry);
        NameEntry_draw(entry);
        return;
    }
    if (this->frame == 0) {
        if (this->entry.finished != 0) {
            NameEntry_storeRecord(entry, &this->records);
        }
        RankingTask_initLines(this);
    }
    RankingTask_drawLines(this);
    RankingTask_draw(this);
    if (++this->frame == 0x1CC) {
        fadeControlFadeOut(&FADE_CONTROL, 0x14);
    }
    if (this->frame < 0x1E1 && RankingTask_isSkipPressed(this) == 0) {
        return;
    }
    if (fadeControlIsDone(&FADE_CONTROL)) {
        fadeControlFadeIn(&FADE_CONTROL, 0x14);
        taskKill(this);
    }
}

/* Whether Start or the confirm button was pressed on either pad. */
s32 RankingTask_isSkipPressed(RankingTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;

    return (padManagerGetPressed(pads, 0) | padManagerGetPressed(pads, 1)) & (PADstart | PAD_CONFIRM);
}

/* Loads "title/ranking.tim", uploads its TIMs to VRAM and frees it. The task is passed (rankingTaskInit does) but
 * not used. */
void loadRankingTexture(RankingTask *task) {
    u32 *file = (u32 *)loadFile("title/ranking.tim");

    uploadTims(file);
    mainHeapFree(file);
}

/* Writes value with digits digits, zero padded, as two-byte (full-width) digits into text.
 * The match depends on reading each digit in the loop's test and storing both bytes before text += 2. */
void writeWideNumber(u8 *text, s32 value, s32 digits) {
    u8 buffer[0x20];
    u8 *digit = buffer;
    u8 c;

    sprintf((char *)buffer, "%0*d", digits, value); /* the SDK's string functions take char */
    while ((c = *digit++) != 0) {
        text[0] = 0x82;
        text[1] = c + 0x1F;
        text += 2;
    }
}

extern const char STR_RANKING_LINE_FORMAT[] = "０．%-10s　００００００";

/* Prints a line for each record, in the table's order: its rank and score as full-width digits (the score
 * capped at 999999) around its name; even lines start off the right edge, odd ones their width off the left. */
void RankingTask_initLines(RankingTask *task) {
    RankingRecord *record;
    s32 i;

    record = RankingTable_first(&task->records);
    i = 0;
    task->shownLines = 0;
    /* The match depends on the text pointer in a local (the line's offset and text swap registers without it). */
    while (record != NULL) {
        u8 *text = task->lines[i].text;

        sprintf((char *)text, STR_RANKING_LINE_FORMAT, (char *)record->name); /* the SDK's string functions take char */
        writeWideNumber(text, i + 1, 1);
        writeWideNumber(&text[0x10], record->score > 999999 ? 999999 : record->score, 6);
        task->lines[i].character = record->character;
        task->lines[i].x = (i & 1) ? -(strlen((char *)text) * 16) : 0x140;
        record = RankingTable_next(&task->records);
        i++;
    }
}

/* Draws the ranking's lines: one more is shown every 16 frames (up to 7); each slides towards x 16 by a
 * sixteenth of the distance a frame (odd lines towards 32, but they stop only at 16), and the line of the
 * player's new rank blinks. A line is its face, its text (red fading to blue down the list) and its bar. */
void RankingTask_drawLines(RankingTask *task) {
    ZasciiPrinter printer(FRAME_OT.firstDrawn + 5);
    s32 i;
    s16 y;

    if ((task->frame & 0xF) == 0) {
        if (++task->shownLines >= 8) {
            task->shownLines = 7;
        }
    }
    for (i = 0; i < task->shownLines; i++) {
        if (task->lines[i].x != 16) {
            s32 even = (i & 1) == 0;

            /* The match depends on the += in each arm: its x read (lhu) is then shared with the test's (lh). */
            if (even) {
                task->lines[i].x += (16 - task->lines[i].x) >> 4;
            } else {
                task->lines[i].x += (32 - task->lines[i].x) >> 4;
            }
        }
        if (task->entry.rank == i + 1 && (task->frame >> 3) & 1) {
            continue;
        }
        y = i * 23 + 42;
        RankingTask_drawFace(task, task->lines[i].character, task->lines[i].x + 0xEE, y + 2);
        TEXT_SET_COLOR(printer, (0x80 - i * 20) | 0x6000 | ((i * 20) << 16));
        printer.x = task->lines[i].x + 5;
        printer.y = y + 4;
        printerPrint(&printer, (u8 *)"%s", task->lines[i].text);
        RankingTask_drawLineBar(task, task->lines[i].x + 2, y);
    }
}

/* Draws character's face at (x, y), near the front of the frame: its 48 by 28 cell of page 0x9C (4 faces a
 * row), clut 0x7EB0, shrunk to 37 by 20, in neutral gray. */
void RankingTask_drawFace(RankingTask *task, s32 character, s32 x, s32 y) {
    u_long *ot = FRAME_OT.firstDrawn + 5;
    s32 u = (character & 3) * 48;
    s32 v = (u8)((character >> 2) * 28); /* The match depends on the byte cast here (andi 0xFF). */
    POLY_FT4 *poly = allocPolyFT4();

    poly->r0 = 0x80;
    poly->g0 = 0x80;
    poly->b0 = 0x80;
    poly->x0 = x;
    poly->y0 = y;
    poly->x1 = x + 37;
    poly->y1 = y;
    poly->x2 = x;
    poly->y2 = y + 20;
    poly->x3 = x + 37;
    poly->y3 = y + 20;
    poly->u0 = u;
    poly->v0 = v;
    poly->u1 = u + 47;
    poly->v1 = v;
    poly->u2 = u;
    poly->v2 = v + 27;
    poly->u3 = u + 47;
    poly->v3 = v + 27;
    /* The match depends on setting tpage before clut. */
    poly->tpage = 0x9C;
    poly->clut = 0x7EB0;
    AddPrim(ot, poly);
}

/* Draws the two halves of a line's bar at (x, y): the 0xFF by 0x17 bar of texture page 0x17, then the 0x1F by
 * 0x17 end of page 0x18, both in neutral gray with clut 0x3EE4. The match depends on h for the first bar's
 * height and tpage, and the literals for the second bar's. */
void RankingTask_drawLineBar(RankingTask *task, s32 x, s32 y) {
    u_long *ot = FRAME_OT.firstDrawn + 5;
    POLY_FT4 *poly;
    s32 h = 0x17;

    poly = allocPolyFT4();
    setRGB0(poly, 0x80, 0x80, 0x80);
    setXYWH(poly, x, y, 0xFF, 0x17);
    setUVWH(poly, 0, 0, 0xFF, h);
    poly->tpage = h;
    poly->clut = 0x3EE4;
    AddPrim(ot, poly);
    poly = allocPolyFT4();
    setRGB0(poly, 0x80, 0x80, 0x80);
    setXYWH(poly, x + 0xFF, y, 0x1F, 0x17);
    setUVWH(poly, 0, 0, 0x1F, 0x17);
    poly->tpage = 0x18;
    poly->clut = 0x3EE4;
    AddPrim(ot, poly);
}

/* An empty function that nothing calls. */
void func_80073F8C(void) {
}

/* Draws RankingTask_tick's screen: drawSideStrips's part, two of RANKING_IMAGES's sprites, then the 0x140 x 0xF0
 * picture at (0, 0) of texture pages 7 and 8. */
void RankingTask_draw(RankingTask *task) {
    u_long *ot = FRAME_OT.firstDrawn + 5;
    SPRT *sprt;
    DR_TPAGE *tpage;

    drawSideStrips(ot, task->frame);
    sprt = (SPRT *)drawImage(ot, 0x2F, 0xD, &RANKING_IMAGES[1]);
    setRGB0(sprt, 0x80, 0x80, 0x80);
    sprt = (SPRT *)drawImage(ot, 0x5E, 0xD0, &RANKING_IMAGES[3]);
    setRGB0(sprt, 0x80, 0x80, 0x80);
    tpage = allocDrTpage(7);
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setUV0(sprt, 0, 0);
    setXY0(sprt, 0, 0);
    setWH(sprt, 0x100, 0xF0);
    sprt->clut = getClut(0x1C0, 0xFF);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    tpage = allocDrTpage(8);
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setUV0(sprt, 0, 0);
    setXY0(sprt, 0x100, 0);
    setWH(sprt, 0x40, 0xF0);
    sprt->clut = getClut(0x1C0, 0xFF);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
}

/* Update: keeps arg and runs the task's tick. */
void RankingTask::update(s32 arg) {
    this->updateArg = arg;
    tick(arg);
}

