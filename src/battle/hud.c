/* The battle's messages (READY? FIGHT!, KO, YOU WIN!, TIME UP, GAME OVER and the rest), the text and font they draw
 * with, the continue screen and the score tally after a won round. */

#include "common.h"
#include "strings.h"
#include "battle/game_classes.h"
#include "engine/game/game_state.h"
#include "engine/gfx/box.h"
#include "engine/gfx/display.h"
#include "engine/gfx/prim/alloc_line_f2.h"
#include "engine/gfx/prim/alloc_line_g2.h"
#include "engine/gfx/prim/alloc_poly_f3.h"
#include "engine/gfx/prim/alloc_poly_f4.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/math/sin_cos.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"
#include "engine/text/console.h"

extern const EntityVtableData SCORE_TALLY_VTABLE;

/* A battle message kind's layout (BATTLE_MESSAGE_LAYOUTS), copied into the message. */
typedef struct BattleMessageLayout {
    /* 0x0 */ s16 charStep;  /* the step of a character (home's w and h) */
    /* 0x2 */ s16 textWidth; /* the width of the text */
    /* 0x4 */ u8 *text;      /* hudTextSetText copies it into hudText */
} BattleMessageLayout;


/* A battle message (BattleMessage_init, 0x59C bytes): its kind's layout and text from BATTLE_MESSAGE_LAYOUTS, and
 * the kind's tick and draw members from BATTLE_MESSAGE_TICKS and BATTLE_MESSAGE_DRAWS, which the entity's own tick
 * and draw run. */
typedef struct BattleMessage {
    /* 0x000 */ Entity entity;
    /* 0x018 */ BattleMessageLayout layout; /* from BATTLE_MESSAGE_LAYOUTS */
    /* 0x020 */ RECT home;     /* x centred, y 0x50; drawGlyphAtCursor's metrics: x of a new line, w (twice
                                * a space), h (a line); TIME UP slides the cursor to it */
    /* 0x028 */ RECT cursor;   /* where BattleMessage_drawTyped starts drawing the text */
    /* 0x030 */ s32 shownChars; /* BattleMessage_drawTyped: how many characters it draws */
    /* 0x034 */ s32 palette;   /* clut row 0x1E9 + palette; EVOLUTION_MESSAGE_PALETTES[character] for EVOLUTION */
    /* 0x038 */ s32 state;
    /* 0x03C */ s32 frame;     /* counted every tick, restarted by the states */
    /* 0x040 */ HudText hudText;
    /* 0x58C */ MemberFunction tick; /* the kind's entry of BATTLE_MESSAGE_TICKS */
    /* 0x594 */ MemberFunction draw; /* the kind's entry of BATTLE_MESSAGE_DRAWS */
} BattleMessage;

extern const EntityVtableData BATTLE_MESSAGE_VTABLE;
/* the EVOLUTION message's palette, by character */
extern const s8 EVOLUTION_MESSAGE_PALETTES[];
/* by BATTLE_MESSAGE_* kind */
extern const BattleMessageLayout BATTLE_MESSAGE_LAYOUTS[];
extern MemberFunction BATTLE_MESSAGE_TICKS[];
extern MemberFunction BATTLE_MESSAGE_DRAWS[];

/* Constructs a battle message of a BATTLE_MESSAGE_* kind (clamped to the table): the EVOLUTION message plays sound
 * 0x45 in character's palette (EVOLUTION_MESSAGE_PALETTES), TIME UP plays sound 0x47 and GAME OVER stops the music
 * for track 0x12; then takes the kind's layout, homes the text centred on the screen at y 0x50, a character's step
 * apart, with the cursor there, and takes the kind's tick and draw.
 * The match depends on the clamp going into its own variable (clamping the parameter swaps the prologue's
 * parameter copies). */
Entity *BattleMessage_init(BattleMessage *this, s32 requestedKind, s32 character) {
    s32 kind;

    entityInit(&this->entity, 0);
    this->entity.vtable = &BATTLE_MESSAGE_VTABLE.entries;
    kind = requestedKind;
    if (kind >= 0) {
        if (kind > BATTLE_MESSAGE_DEMONSTRATION) {
            kind = BATTLE_MESSAGE_DEMONSTRATION;
        }
    } else {
        kind = 0;
    }
    this->palette = 0;
    switch (kind) {
    case BATTLE_MESSAGE_GAME_OVER:
        stopMusic();
        stopSongs();
        stopMusic();
        seekMusicTrack(0x12, 1);
        soundControlResumeMusic(&SOUND_CONTROL);
        break;
    case BATTLE_MESSAGE_EVOLUTION:
        soundControlPlaySound(&SOUND_CONTROL, 0x45, 0);
        this->palette = EVOLUTION_MESSAGE_PALETTES[character];
        break;
    case BATTLE_MESSAGE_TIME_UP:
        soundControlPlaySound(&SOUND_CONTROL, 0x47, 0);
        break;
    }
    {
        /* The match depends on the table in its own local here (its address is set before kind's shift), on step
         * read before the copy and on setRECT's order (x, the long sum, first). */
        const BattleMessageLayout *layouts = BATTLE_MESSAGE_LAYOUTS;
        const BattleMessageLayout *layout = &layouts[kind];
        s32 step = layout->charStep;

        this->layout = *layout;
        setRECT(&this->home, (320 - layout->textWidth + step) / 2, 0x50, step, step);
    }
    this->cursor = this->home;
    this->shownChars = 0;
    this->state = 0;
    this->frame = 0;
    this->tick = BATTLE_MESSAGE_TICKS[kind];
    this->draw = BATTLE_MESSAGE_DRAWS[kind];
    return &this->entity;
}

/* The battle message's tick: runs its kind's tick, (this->*tick)(arg) as g++ 2.95 expands it. */
void BattleMessage_tick(BattleMessage *this, s32 arg) {
    VirtualFunction method;
    void (*func)();
    s32 index;
    s32 delta;
    s32 offset;

    index = this->tick.index;
    if (index >= 0) {
        method = (*(VirtualFunction **)((u8 *)this + this->tick.u.vtableOffset))[index - 1];
        func = method.entry.func;
    } else {
        func = this->tick.u.func;
    }
    delta = this->tick.delta;
    offset = index >= 0 ? method.entry.delta + delta : delta;
    func((u8 *)this + offset, arg);
}

/* The battle message's draw: runs its kind's draw on the camera's last drawn slot, (this->*draw)(ot). */
void BattleMessage_draw(BattleMessage *this, Camera *camera) {
    /* The match depends on ot read first, before the dispatch. */
    u_long *ot = camera->ot.lastDrawn;
    VirtualFunction method;
    void (*func)();
    s32 index;
    s32 delta;
    s32 offset;

    index = this->draw.index;
    if (index >= 0) {
        method = (*(VirtualFunction **)((u8 *)this + this->draw.u.vtableOffset))[index - 1];
        func = method.entry.func;
    } else {
        func = this->draw.u.func;
    }
    delta = this->draw.delta;
    offset = index >= 0 ? method.entry.delta + delta : delta;
    func((u8 *)this + offset, ot);
}

/* The NEW CHALLENGER and DOUBLE KO tick (BATTLE_MESSAGE_TICKS): types the text out a character a frame, and deletes
 * the message after 91 frames. */
void BattleMessage_tickTypeOut(BattleMessage *this) {
    this->shownChars++;
    this->frame++;
    if (this->frame >= 91) {
        entityDelete(&this->entity);
    }
}

void BattleMessage_drawTyped(BattleMessage *this, u_long *ot);
void drawShadeBands(u_long *ot, s32 brightness);

void drawGlyphAtCursor(u_long *ot, RECT *cursor, RECT *metrics, u8 c, s32 palette);
void addFontTpage(u_long *ot);
s32 getFontGlyphUv(u8 c);

/* A draw of BATTLE_MESSAGE_DRAWS: draws the first shownChars characters of the text (drawGlyphAtCursor) from the
 * cursor, then the font's tpage (addFontTpage). */
void BattleMessage_drawTyped(BattleMessage *this, u_long *ot) {
    s32 count = this->shownChars;
    u8 *c = this->layout.text;
    RECT cursor = this->cursor;

    while (count > 0 && *c != 0) {
        drawGlyphAtCursor(ot, &cursor, &this->home, *c, this->palette);
        c++;
        count--;
    }
    addFontTpage(ot);
}

void hudTextDraw(HudText *this, u_long *ot, s32 x, s32 y);

/* A draw of BATTLE_MESSAGE_DRAWS: draws the hud text (hudTextDraw) centred on the screen's width, at y 0x50. */
void BattleMessage_drawCentered(BattleMessage *this, u_long *ot) {
    s32 width = (this->hudText.length - 1) * this->hudText.step;

    hudTextDraw(&this->hudText, ot, (320 - width) / 2, 0x50);
}

void hudTextSetText(HudText *this, u8 *text);
void hudTextSetOffsets(HudText *this, s32 dx, s32 dy);
void hudTextSetOffsetRange(HudText *this, s32 dx, s32 dy, s32 start, s32 count);
void hudTextArrangeOnCircle(HudText *this, s32 radius, s32 angle, s32 step);
void hudTextSetPalettes(HudText *this, s32 palette);
void hudTextSetPaletteRange(HudText *this, s32 palette, s32 start, s32 count);
void hudTextSetSize(HudText *this, s32 size);
void hudTextSetSizeRange(HudText *this, s32 w, s32 h, s32 start, s32 count);
void hudTextSetScale(HudText *this, s32 scale);
void hudTextSetGray(HudText *this, s32 gray);
void hudTextSetOpacity(HudText *this, s32 opacity);
void hudTextSetOpacityRange(HudText *this, s32 opacity, s32 start, s32 count);

/* The READY? FIGHT! tick (BATTLE_MESSAGE_TICKS), the round's call: "READY?" turns in on a closing circle
 * (hudTextArrangeOnCircle, its characters a sixth of a turn apart) while its size shrinks, waits 9 frames, turns
 * out on an opening circle while it grows; then "FIGHT!" (US: "RUMBLE!") shrinks from 0x80 while it fades in, its
 * gray falls from 0x100 and it fades out, and the message is deleted. */
void BattleMessage_tickReadyFight(BattleMessage *this) {
    HudText *text = &this->hudText;

    switch (this->state) {
    case 0:
        hudTextSetText(text, "READY?");
        hudTextSetSize(text, 0x80);
        hudTextSetOffsets(text, 0, -0x60);
        this->state++;
        break;
    case 1:
        hudTextSetSize(text, 0x80 - this->frame * 6);
        hudTextArrangeOnCircle(text, 0xA0 - this->frame * 10, -this->frame << 8, 0x2AA);
        if (this->frame >= 16) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 2:
        if (this->frame >= 9) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 3:
        hudTextSetSize(text, (this->frame << 3) + 0x20);
        hudTextArrangeOnCircle(text, this->frame * 320 / 12, -this->frame << 8, 0x2AA);
        if (this->frame >= 12) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 4:
#if VERSION_JP
        hudTextSetText(text, "FIGHT!");
#else
        hudTextSetText(text, "RUMBLE!");
#endif
        hudTextSetPalettes(text, 1);
        hudTextSetSize(text, 0x80);
        hudTextSetOpacity(text, 0);
        this->state++;
        break;
    case 5:
        hudTextSetSize(text, 0x80 - this->frame * 12);
        hudTextSetOpacity(text, this->frame << 4);
        if (this->frame >= 8) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 6:
        hudTextSetGray(text, 0x100 - (this->frame << 3));
        if (this->frame >= 16) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 7:
        hudTextSetOpacity(text, 0x80 - (this->frame << 3));
        if (this->frame >= 16) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->frame++;
}

/* The NEW CHALLENGER draw (BATTLE_MESSAGE_DRAWS): the typed text, then the shade bands (drawShadeBands) in the next
 * slot of ot, darker as the frames go by. */
void BattleMessage_drawNewChallenger(BattleMessage *this, u_long *ot) {
    BattleMessage_drawTyped(this, ot);
    drawShadeBands(ot + 1, 90 - this->frame);
}

/* The EVOLUTION tick (BATTLE_MESSAGE_TICKS): in state 0 types the text out on even frames up to its last
 * character, then in state 1 blinks that last character (the cursor '_'); deletes the message after 46 frames. The
 * length is the text's width over the step of a character (JP: 10, written as the literals 9 and 10). The match
 * depends on this being a copy of the parameter. */
void BattleMessage_tickEvolution(BattleMessage *arg) {
#if VERSION_JP
    BattleMessage *this = arg;

    switch (this->state) {
    case 0:
        if ((this->frame ^ 1) & 1) {
            if (++this->shownChars >= 9) {
                this->state = 1;
            }
        }
        break;
    case 1:
        this->shownChars = (this->frame & 2) ? 9 : 10;
        break;
    }
#else
    BattleMessage *this = arg;
    s32 length = this->layout.textWidth / this->layout.charStep;

    switch (this->state) {
    case 0:
        length--;
        /* The match depends on the store-flag test (xori + andi); !(frame & 1) gives andi + bnez. */
        if ((this->frame ^ 1) & 1) {
            if (++this->shownChars >= length) {
                this->state = 1;
            }
        }
        break;
    case 1:
        if (this->frame & 2) {
            length--;
        }
        this->shownChars = length;
        break;
    }
#endif
    if (++this->frame >= 46) {
        entityDelete(&this->entity);
    }
}

/* The EVOLUTION draw (BATTLE_MESSAGE_DRAWS): the typed text, then the shade bands (drawShadeBands) in the next slot
 * of ot, their brightness rising and falling with half a turn of the sine over the message's 45 frames. */
void BattleMessage_drawEvolution(BattleMessage *this, u_long *ot) {
    BattleMessage_drawTyped(this, ot);
    drawShadeBands(ot + 1, (COS_SIN_TABLE[((this->frame << 11) / 45) & 0xFFF].sin * 255) >> 12);
}

/* The KO tick (BATTLE_MESSAGE_TICKS): in state 0 copies the text into the hud text and moves its two letters apart;
 * in 1 brings them in by quarters while the gray goes up to 0xFF, in 2 dims it from 0xFF down to 0x80, waits 17
 * frames in 3, and in 4 darkens it while the two letters drift apart again, deleting the message after 17
 * frames. The match depends on this being a copy of the parameter (it then takes s1 and the text s2) and
 * on state 1's loop having a counter of its own (seed: Ashar2shahid's US func_800CC2C4). */
void BattleMessage_tickKo(BattleMessage *arg) {
    BattleMessage *this = arg;
    HudText *text = &this->hudText;
    s32 i;
    s32 way;

    switch (this->state) {
    case 0:
        hudTextSetText(text, this->layout.text);
        hudTextSetOffsetRange(text, 0x58, -0xB0, 0, 1);
        hudTextSetOffsetRange(text, -0x58, 0xB0, 1, 1);
        hudTextSetSize(text, 0x30);
        this->state++;
        break;
    case 1: {
        s32 n;

        for (n = 0; n < 2; n++) {
            text->chars[n].dx >>= 2;
            text->chars[n].dy >>= 2;
        }
        hudTextSetGray(text, (this->frame << 5) + 0x7F);
        if (this->frame >= 4) {
            this->frame = 0;
            this->state++;
        }
        break;
    }
    case 2:
        hudTextSetGray(text, 0xFF - (this->frame << 4));
        if (this->frame >= 8) {
            hudTextSetGray(text, 0x80);
            this->state++;
        }
        break;
    case 3:
        if (this->frame >= 17) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 4:
        hudTextSetGray(text, 0x80 - (this->frame << 3));
        for (i = 0; i < 2; i++) {
            way = (i == 0) ? 1 : -1;
            text->chars[i].dx -= way * this->frame;
            text->chars[i].dy += way * (this->frame << 1);
        }
        if (this->frame >= 17) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->frame++;
}

/* Draws the KO message's two letters as slanted POLY_FT4s (the top 8 to the right and the bottom 8 to the left of
 * the box), each at its HudText character's offset around (0x7C + 0x48 * i, 0x50), in the character's color and its
 * glyph (getFontGlyphUv) 0x20 square, clut 0x7ABB, tpage 0x3E, then addFontTpage.
 * The match depends on the (u16) cast of dy (the game reads it as a half word) and on the glyph word's do-while. */
void BattleMessage_drawKo(BattleMessage *this, u_long *ot) {
    HudText *text = &this->hudText;
    s32 left = 0x7C;
    s32 i;

    for (i = 0; i < 2; i++) {
        HudTextChar *ch = &text->chars[i];
        POLY_FT4 *poly;
        s16 x;
        s16 y;
        s32 u;
        s32 v;
        s32 uv;

        do {
            uv = getFontGlyphUv(text->text[i]);

            v = (uv >> 8) & 0xFF;
            u = uv & 0xFF;
        } while (0);
        x = ch->dx + left - (ch->w >> 1);
        y = (u16)ch->dy + 0x50 - (ch->h >> 1);
        poly = allocPolyFT4();
        poly->r0 = ch->color.r;
        poly->g0 = ch->color.g;
        poly->b0 = ch->color.b;
        setXYWH(poly, x, y, ch->w, ch->h);
        poly->x0 += 8;
        poly->x1 += 8;
        poly->x2 -= 8;
        poly->x3 -= 8;
        setUVWH(poly, u, v, 31, 31);
        poly->tpage = 0x3E;
        poly->clut = 0x7ABB;
        AddPrim(ot, poly);
        left += 0x48;
    }
    addFontTpage(ot);
}

/* The YOU WIN! tick (BATTLE_MESSAGE_TICKS): over 12 frames "YOU" closes in from the left (its 2nd and 3rd letters
 * 3 and 5 times faster) while it shrinks from wide to 0x20 square and fades in; over 8 frames the 4 characters
 * from the 5th (palette 1) shrink from tall to square while they fade in; then the gray falls from 0xFF over 32
 * frames and the text fades out over 16, and the message is deleted. */
void BattleMessage_tickYouWin(BattleMessage *this) {
    HudText *text = &this->hudText;
    s32 shown;
    s32 left;

    switch (this->state) {
    case 0:
        hudTextSetText(text, this->layout.text);
        hudTextSetOffsetRange(text, 8, 0, 0, 3);
        hudTextSetOffsetRange(text, -8, 0, 4, 4);
        hudTextSetPaletteRange(text, 1, 4, 4);
        hudTextSetSizeRange(text, 0xA0, 0x20, 0, 3);
        hudTextSetSizeRange(text, 0x20, 0xA0, 4, 4);
        hudTextSetOpacity(text, 0);
        this->state++;
        break;
    case 1:
        shown = (this->frame << 7) / 12;
        left = 0x80 - shown;
        hudTextSetOffsetRange(text, 8 - left, 0, 0, 1);
        hudTextSetOffsetRange(text, 8 - left * 3, 0, 1, 1);
        hudTextSetOffsetRange(text, 8 - left * 5, 0, 2, 1);
        hudTextSetSizeRange(text, left + 0x20, left / 8 + 0x20, 0, 3);
        hudTextSetOpacityRange(text, shown, 0, 3);
        if (this->frame >= 12) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 2:
        shown = this->frame << 4;
        left = 0x80 - shown;
        hudTextSetSizeRange(text, left / 8 + 0x20, left + 0x20, 4, 4);
        hudTextSetOpacityRange(text, shown, 4, 4);
        if (this->frame >= 8) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 3:
        hudTextSetGray(text, 0xFF - (this->frame << 2));
        if (this->frame >= 32) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 4:
        hudTextSetOpacity(text, 0x80 - (this->frame << 3));
        if (this->frame >= 16) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->frame++;
}

/* The YOU LOSE tick (BATTLE_MESSAGE_TICKS): YOU WIN!'s, but in state 1, on its first frame, palette 2 for the 4
 * characters from the 5th, and in state 3 the gray held at 0x80. */
void BattleMessage_tickYouLose(BattleMessage *this) {
    HudText *text;

    BattleMessage_tickYouWin(this);
    /* The match depends on the text's address taken once, before the switch. */
    text = &this->hudText;
    switch (this->state) {
    case 1:
        if (this->frame == 1) {
            hudTextSetPaletteRange(text, 2, 4, 4);
        }
        break;
    case 3:
        hudTextSetGray(text, 0x80);
        break;
    }
}

void hudTextSetSizes(HudText *this, s32 w, s32 h);

/* The PLAYER WIN tick (BATTLE_MESSAGE_TICKS), for "1P WIN" and "2P WIN": copies the text, moves its first two
 * characters 8 right and the four from the 4th 8 left, and gives the first two the palette 2 for 1P and 1 for 2P;
 * all characters are 0x20 wide and 0xA0 tall, and invisible. In state 1 they shrink to 0x20 square over 8 frames
 * while they fade in, state 2 waits 31 frames, and in 3 the text fades out over 16 frames and the message is
 * deleted. */
void BattleMessage_tickPlayerWin(BattleMessage *this) {
    HudText *text = &this->hudText;
    s32 shown;

    switch (this->state) {
    case 0:
        hudTextSetText(text, this->layout.text);
        hudTextSetOffsetRange(text, 8, 0, 0, 2);
        hudTextSetOffsetRange(text, -8, 0, 3, 4);
        /* the match depends on reading the character through this, not through text, as an unsigned byte */
        if ((u8)this->hudText.text[0] == 0x31) {
            hudTextSetPaletteRange(text, 2, 0, 2);
        } else {
            hudTextSetPaletteRange(text, 1, 0, 2);
        }
        hudTextSetSizes(text, 0x20, 0xA0);
        hudTextSetOpacity(text, 0);
        this->state++;
        break;
    case 1:
        shown = this->frame * 0x10;
        hudTextSetSizes(text, 0x20, 0xA0 - shown);
        hudTextSetOpacity(text, shown);
        if (this->frame >= 8) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 2:
        if (this->frame >= 0x1F) {
            this->frame = 0;
            this->state = 3;
        }
        break;
    case 3:
        hudTextSetOpacity(text, 0x80 - this->frame * 8);
        if (this->frame >= 0x10) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->frame++;
}

/* The TIME UP tick (BATTLE_MESSAGE_TICKS): slides the cursor in from x 320 to home by quarters, opens its height by
 * 4 a frame, waits 61 frames, then closes it by 4 a frame and deletes the message. */
void BattleMessage_tickTimeUp(BattleMessage *this) {
    switch (this->state) {
    case 0:
        this->cursor.x = 320;
        this->cursor.h = 0;
        this->state++;
        break;
    case 1:
        this->cursor.x += (this->home.x - this->cursor.x) >> 2;
        if (this->cursor.x <= this->home.x) {
            this->shownChars = 7;
            this->state++;
        }
        break;
    case 2:
        this->cursor.h += 4;
        if (this->cursor.h >= this->home.h) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 3:
        if (this->frame >= 61) {
            this->state++;
        }
        break;
    case 4:
        this->cursor.h -= 4;
        if (this->cursor.h <= 0) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->frame++;
}

/* The TIME UP draw (BATTLE_MESSAGE_DRAWS): the typed text while the cursor has a height; else two green lines
 * with their dark shadows, from the cursor's centre to the right and mirrored on the screen's other half. */
void BattleMessage_drawTimeUp(BattleMessage *this, u_long *ot) {
    s32 x;
    s32 y;
    s32 start;
    s32 end;
    LINE_F2 *left;
    LINE_F2 *leftShadow;
    LINE_F2 *right;
    LINE_F2 *rightShadow;

    if (this->cursor.h > 0) {
        BattleMessage_drawTyped(this, ot);
        return;
    }
    x = this->cursor.x - (this->cursor.w >> 1);
    y = this->cursor.y;
    left = allocLineF2();
    leftShadow = allocLineF2();
    right = allocLineF2();
    rightShadow = allocLineF2();
    setRGB0(left, 0x6D, 0xBE, 0);
    setRGB0(leftShadow, 0, 0x20, 0);
    setRGB0(right, 0x6D, 0xBE, 0);
    setRGB0(rightShadow, 0, 0x20, 0);
    /* The match depends on the ends kept in locals, the shadow and the mirror computed from them. */
    start = x + 1;
    end = x + 0xCE;
    setXY2(left, start, y, end, y);
    setXY2(leftShadow, start + 1, y + 1, end + 1, y + 1);
    setXY2(right, SCREEN_WIDTH - 1 - start, y, SCREEN_WIDTH - 1 - end, y);
    setXY2(rightShadow, SCREEN_WIDTH - 1 - start + 1, y + 1, SCREEN_WIDTH - 1 - end + 1, y + 1);
    AddPrim(ot, left);
    AddPrim(ot, leftShadow);
    AddPrim(ot, right);
    AddPrim(ot, rightShadow);
}

void func_800CD534(HudText *this, s32 unk10, s32 step);

/* The DRAW GAME tick: state 0 copies the text, moves its first four characters 8 right and the four from the 6th 8
 * left, both 0x60 up, and has func_800CD534 give every character a drop speed; state 1 drops each character
 * (dy += unk10, bouncing at 0 with unk10 = -unk10 >> 2, unk10 + 1 a frame) for 41 frames, then func_800CD534
 * (0, 0); state 2 lets the first frame characters (at most all) fall on for 33 frames and deletes the message. The
 * USA one moves only the first four characters (no x change) up. */
void BattleMessage_tickDrawGame(BattleMessage *arg) {
    BattleMessage *this = arg;
    HudText *text = &this->hudText;
    s32 *length = &this->hudText.length;
    HudTextChar *c;
    HudTextChar *d;
    s32 i;
    s32 n;
    s32 k;

    switch (this->state) {
    case 0:
        hudTextSetText(text, this->layout.text);
#if VERSION_JP
        hudTextSetOffsetRange(text, 8, -0x60, 0, 4);
        hudTextSetOffsetRange(text, -8, -0x60, 5, 4);
#else
        hudTextSetOffsetRange(text, 0, -0x60, 0, 4);
#endif
        func_800CD534(text, this->hudText.length, -1);
        this->state++;
        break;
    case 1:
        /* The match depends on the character pointer taken from the index in the loop, and on state 2 having its
         * own. */
        for (i = 0; i < *length; i++) {
            c = &text->chars[i];
            c->dy += c->unk10;
            if (c->dy > 0) {
                c->dy = 0;
                c->unk10 = -c->unk10 >> 2;
            }
            c->unk10++;
        }
        if (this->frame >= 0x29) {
            this->frame = 0;
            func_800CD534(text, 0, 0);
            this->state++;
        }
        break;
    case 2:
        n = this->frame;
        if (this->hudText.length < n) {
            n = this->hudText.length;
        }
        if (n > 0) {
            d = text->chars;
            k = n;
            do {
                d->dy += d->unk10;
                d->unk10++;
                d++;
            } while (--k != 0);
        }
        if (this->frame >= 0x21) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->frame++;
}


s32 spawnGlyphShards(EntityGroup *group, s32 x, s32 y, u8 c);

/* The GAME OVER tick (BATTLE_MESSAGE_TICKS): copies the text into the hud text at a scale of 0x8200, brings the
 * scale down to 0x200 and back to 0x1000 along a cosine over 96 frames, waits 61 frames, breaks the 9 characters
 * into glyph shards in the message's group (spawnGlyphShards, 16 or 32 apart from x 0x18, at y 0x40) with
 * SOUND_BURST, and deletes the message 61 frames later. */
void BattleMessage_tickGameOver(BattleMessage *this) {
    HudText *text = &this->hudText;
    s32 angle;
    s32 scale;
    EntityGroup *group;
    u8 *c;
    u8 *end;
    s32 x;

    switch (this->state) {
    case 0:
        hudTextSetText(text, this->layout.text);
        hudTextSetOffsetRange(text, 8, 0, 0, 4);
        hudTextSetOffsetRange(text, -8, 0, 5, 4);
        hudTextSetPalettes(text, 2);
        hudTextSetScale(text, 0x8200);
        this->state++;
        break;
    case 1:
        angle = this->frame << 5;
        if (angle < 0x800) {
            scale = (COS_SIN_TABLE[angle & 0xFFF].cos << 2) + 0x3200;
        } else {
            scale = (COS_SIN_TABLE[angle & 0xFFF].cos * 7) >> 3;
        }
        hudTextSetScale(text, scale + 0x1000);
        if (this->frame >= 0x60) {
            this->frame = 0;
            this->state++;
        }
        break;
    case 2:
        if (this->frame >= 61) {
            this->state++;
        }
        break;
    case 3:
        group = func_8002BDF4(&this->entity);
        /* The match depends on walking c to end with the test at the bottom: an index loop keeps the add of
         * c + i (gcc does not reduce it), a pointer for loop adds a test before the first character. */
        c = this->layout.text;
        end = c + 9;
        x = 0x18;
        do {
            if (spawnGlyphShards(group, x, 0x40, *c) == 0) {
                x += 32;
            } else {
                x += 16;
            }
            c++;
        } while (c != end);
        soundControlPlaySound(&SOUND_CONTROL, SOUND_BURST, 0);
        this->frame = 0;
        this->state++;
        break;
    case 4:
        if (this->frame >= 61) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->frame++;
}

/* The GAME OVER draw (BATTLE_MESSAGE_DRAWS): the text centred at its scale, until 2 frames after it has burst into
 * shards (state 4). */
void BattleMessage_drawGameOver(BattleMessage *this, u_long *ot) {
    if (this->state < 4 || this->frame < 2) {
        s32 width = (this->hudText.length - 1) * this->hudText.step;

        /* The match depends on width scaled in place (one expression ties the product to the other register). */
        width = (width * this->hudText.scale) >> 12;
        hudTextDraw(&this->hudText, ot, (320 - width) / 2, 0x50);
    }
}

/* How many characters BattleMessage_tickDemonstration shows in the visible half of its blink. */
#if VERSION_JP
#define DEMONSTRATION_SHOWN_CHARS 16
#else
#define DEMONSTRATION_SHOWN_CHARS 4
#endif

/* The DEMONSTRATION tick (BATTLE_MESSAGE_TICKS): on its first frame goes to state 1 and moves the text (JP: y 0x78;
 * US: x and y 0x20), then shows the text or nothing, by turns of 16 frames. */
void BattleMessage_tickDemonstration(BattleMessage *this) {
    if (this->state == 0) {
        this->state = 1;
#if VERSION_JP
        this->cursor.y = 0x78;
        this->home.y = 0x78;
        this->shownChars = 13;
#else
        this->cursor.x = 0x20;
        this->home.x = 0x20;
        this->cursor.y = 0x20;
        this->home.y = 0x20;
#endif
    }
    this->shownChars = (this->frame & 0x10) ? 0 : DEMONSTRATION_SHOWN_CHARS;
    this->frame++;
}

void BattleMessage_drawKo(BattleMessage *this, u_long *ot);

/* By BATTLE_MESSAGE_* kind: the message's tick and its draw. */
MemberFunction BATTLE_MESSAGE_TICKS[] = {
    NONVIRTUAL_MEMBER(BattleMessage_tickReadyFight),    /* READY_FIGHT */
    NONVIRTUAL_MEMBER(BattleMessage_tickTypeOut),       /* NEW_CHALLENGER */
    NONVIRTUAL_MEMBER(BattleMessage_tickEvolution),     /* EVOLUTION */
    NONVIRTUAL_MEMBER(BattleMessage_tickKo),            /* KO */
    NONVIRTUAL_MEMBER(BattleMessage_tickYouWin),        /* YOU_WIN */
    NONVIRTUAL_MEMBER(BattleMessage_tickYouLose),       /* YOU_LOSE */
    NONVIRTUAL_MEMBER(BattleMessage_tickPlayerWin),     /* P1_WIN */
    NONVIRTUAL_MEMBER(BattleMessage_tickPlayerWin),     /* P2_WIN */
    NONVIRTUAL_MEMBER(BattleMessage_tickTimeUp),        /* TIME_UP */
    NONVIRTUAL_MEMBER(BattleMessage_tickDrawGame),      /* DRAW_GAME */
    NONVIRTUAL_MEMBER(BattleMessage_tickTypeOut),       /* DOUBLE_KO */
    NONVIRTUAL_MEMBER(BattleMessage_tickGameOver),      /* GAME_OVER */
    NONVIRTUAL_MEMBER(BattleMessage_tickDemonstration), /* DEMONSTRATION */
};
MemberFunction BATTLE_MESSAGE_DRAWS[] = {
    NONVIRTUAL_MEMBER(BattleMessage_drawCentered),      /* READY_FIGHT */
    NONVIRTUAL_MEMBER(BattleMessage_drawNewChallenger), /* NEW_CHALLENGER */
    NONVIRTUAL_MEMBER(BattleMessage_drawEvolution),     /* EVOLUTION */
    NONVIRTUAL_MEMBER(BattleMessage_drawKo),            /* KO */
    NONVIRTUAL_MEMBER(BattleMessage_drawCentered),      /* YOU_WIN */
    NONVIRTUAL_MEMBER(BattleMessage_drawCentered),      /* YOU_LOSE */
    NONVIRTUAL_MEMBER(BattleMessage_drawCentered),      /* P1_WIN */
    NONVIRTUAL_MEMBER(BattleMessage_drawCentered),      /* P2_WIN */
    NONVIRTUAL_MEMBER(BattleMessage_drawTimeUp),        /* TIME_UP */
    NONVIRTUAL_MEMBER(BattleMessage_drawCentered),      /* DRAW_GAME */
    NONVIRTUAL_MEMBER(BattleMessage_drawTyped),         /* DOUBLE_KO */
    NONVIRTUAL_MEMBER(BattleMessage_drawGameOver),      /* GAME_OVER */
    NONVIRTUAL_MEMBER(BattleMessage_drawTyped),         /* DEMONSTRATION */
};
/* A zero word after the tables that nothing reads: the end of hud's .data, or the .data of the next object
 * (battle_loading or game_0k), which the binary cannot tell apart. */
s32 D_800D3774 = 0;

/* Sets *length to the text's length, at most HUD_TEXT_MAX. */
static inline void setClampedLength(s32 *length, u8 *text) {
    *length = strlen(text) < HUD_TEXT_MAX ? strlen(text) : HUD_TEXT_MAX;
}

/* Copies text (at most HUD_TEXT_MAX characters) and resets every character: no offset, size 0x20, grey color,
 * palette 0; the step is 0x20 and the scale 1.
 * The match depends on the length being set by an inline that takes its address (setClampedLength): the game
 * computes &this->length into a saved register before the first strlen and reloads the field for strncpy. A plain
 * field store puts it in strncpy's delay slot and passes the value instead. */
void hudTextSetText(HudText *this, u8 *text) {
    s32 i;

    setClampedLength(&this->length, text);
    strncpy(this->text, text, this->length);
    for (i = 0; i < this->length; i++) {
        this->chars[i].dx = 0;
        this->chars[i].dy = 0;
        this->chars[i].w = 0x20;
        this->chars[i].h = 0x20;
        *(u32 *)&this->chars[i].color = 0x80808080; /* the color and cd, a word at once */
        this->chars[i].palette = 0;
        this->chars[i].unk10 = 0;
    }
    this->step = 0x20;
    this->scale = 0x1000;
}

/* Sets every character's offset. */
void hudTextSetOffsets(HudText *this, s32 dx, s32 dy) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].dx = dx;
        this->chars[i].dy = dy;
    }
}

/* Sets the offset of count characters from start on (as far as the text goes). */
void hudTextSetOffsetRange(HudText *this, s32 dx, s32 dy, s32 start, s32 count) {
    s32 end = this->length;
    s32 i;

    /* The match depends on end starting at the length (the other way round, the registers differ). */
    if (start + count < end) {
        end = start + count;
    }
    for (i = start; i < end; i++) {
        this->chars[i].dx = dx;
        this->chars[i].dy = dy;
    }
}

/* Puts the characters on a circle of radius: the first at angle, each next one step further (dx the sine, dy the
 * cosine). */
void hudTextArrangeOnCircle(HudText *this, s32 radius, s32 angle, s32 step) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].dx = (radius * COS_SIN_TABLE[angle & 0xFFF].sin) >> 12;
        this->chars[i].dy = (radius * COS_SIN_TABLE[angle & 0xFFF].cos) >> 12;
        angle += step;
    }
}

/* Sets every character's palette. */
void hudTextSetPalettes(HudText *this, s32 palette) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].palette = palette;
    }
}

/* Sets the palette of count characters from start on (as far as the text goes). */
void hudTextSetPaletteRange(HudText *this, s32 palette, s32 start, s32 count) {
    s32 end = this->length;
    s32 i;

    /* The match depends on end starting at the length (the other way round, the registers differ). */
    if (start + count < end) {
        end = start + count;
    }
    for (i = start; i < end; i++) {
        this->chars[i].palette = palette;
    }
}

/* Sets every character's glyph to a square of size. */
void hudTextSetSize(HudText *this, s32 size) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].w = size;
        this->chars[i].h = size;
    }
}

/* Sets every character's glyph size. */
void hudTextSetSizes(HudText *this, s32 w, s32 h) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].w = w;
        this->chars[i].h = h;
    }
}

/* Sets the glyph size of count characters from start on (as far as the text goes). */
void hudTextSetSizeRange(HudText *this, s32 w, s32 h, s32 start, s32 count) {
    s32 end = this->length;
    s32 i;

    /* The match depends on end starting at the length (the other way round, the registers differ). */
    if (start + count < end) {
        end = start + count;
    }
    for (i = start; i < end; i++) {
        this->chars[i].w = w;
        this->chars[i].h = h;
    }
}

/* Sets the text's scale (4.12 fixed point). */
void hudTextSetScale(HudText *this, s32 scale) {
    this->scale = scale;
}

/* Sets every character's color to a gray. */
void hudTextSetGray(HudText *this, s32 gray) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].color.r = this->chars[i].color.g = this->chars[i].color.b = gray;
    }
}

/* Sets every character's opacity (the color's cd byte, 0 to 0x80). */
void hudTextSetOpacity(HudText *this, s32 opacity) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].color.cd = opacity;
    }
}

/* Sets the opacity of count characters from start on (as far as the text goes). */
void hudTextSetOpacityRange(HudText *this, s32 opacity, s32 start, s32 count) {
    s32 end = this->length;
    s32 i;

    /* The match depends on end starting at the length (the other way round, the registers differ). */
    if (start + count < end) {
        end = start + count;
    }
    for (i = start; i < end; i++) {
        this->chars[i].color.cd = opacity;
    }
}

/* Sets every character's unk10, adding step for each next one. */
void func_800CD534(HudText *this, s32 unk10, s32 step) {
    s32 i;

    for (i = 0; i < this->length; i++) {
        this->chars[i].unk10 = unk10;
        unk10 += step;
    }
}

void drawGlyph(u_long *ot, RECT *rect, s32 palette, CVECTOR *color, u8 c);

/* Draws the text from (x, y): every character's glyph (drawGlyph) at its place plus its offset, with its size,
 * offset and step scaled by the scale, then the font's tpage (addFontTpage). The step goes through
 * step * length * scale / length. The match depends on place set before step. */
void hudTextDraw(HudText *this, u_long *ot, s32 x, s32 y) {
    s32 place = x << 12;
    s32 step = this->step * this->length * this->scale / this->length;
    s32 i;

    for (i = 0; i < this->length; i++) {
        HudTextChar *c = &this->chars[i];
        RECT rect;

        rect.x = ((c->dx * this->scale) >> 12) + (place >> 12);
        rect.y = ((c->dy * this->scale) >> 12) + y;
        rect.w = (c->w * this->scale) >> 12;
        rect.h = (c->h * this->scale) >> 12;
        drawGlyph(ot, &rect, c->palette, &c->color, this->text[i]);
        place += step;
    }
    addFontTpage(ot);
}

extern const EntityVtableData CONTINUE_PROMPT_VTABLE;

/* Constructs the continue screen for side, with 0x149 frames left, clears GAME_STATE.continued and starts music
 * track 0x11 (once). */
ContinuePrompt *ContinuePrompt_init(ContinuePrompt *this, s32 side) {
    entityInit(&this->entity, 0);
    this->entity.vtable = &CONTINUE_PROMPT_VTABLE.entries;
    this->framesLeft = 0x149;
    this->side = side;
    this->unk20 = 0;
    this->unk28 = 0;
    this->gameOverHandle = 0;
    GAME_STATE.continued = 0;
    stopMusic();
    seekMusicTrack(0x11, 1);
    soundControlResumeMusic(&SOUND_CONTROL);
    return this;
}

/* The tick of the continue screen: START continues (the music stops, sounds 0x15 and 0x43, GAME_STATE.continued)
 * and deletes it; a face button rounds the countdown down to whole seconds; when it runs out, sound 0x44 and the
 * GAME OVER message, after which it is deleted. */
void ContinuePrompt_tick(ContinuePrompt *this) {
    u32 pressed;
    Entity *message;

    if (this->gameOverHandle != 0) {
        if (getEntityByHandle(this->gameOverHandle) == NULL) {
            entityDelete(&this->entity);
        }
        return;
    }
    pressed = padManagerGetPressed(PAD_MANAGER_INSTANCE, this->side);
    if (pressed & PADstart) {
        stopSongs();
        stopMusic();
        soundControlPlaySound(&SOUND_CONTROL, 0x15, 0);
        soundControlPlaySound(&SOUND_CONTROL, 0x43, 0);
        GAME_STATE.continued = 1;
        entityDelete(&this->entity);
        return;
    }
    if (pressed & (PADRup | PADRright | PADRdown | PADRleft)) {
        this->framesLeft = this->framesLeft / 30 * 30;
    }
    if (--this->framesLeft <= 0) {
        stopSongs();
        soundControlPlaySound(&SOUND_CONTROL, 0x44, 0);
        message = BattleMessage_init(entityOperatorNew(0x59C), BATTLE_MESSAGE_GAME_OVER, 0);
        this->gameOverHandle = entityGetHandle(message);
        entityAddSibling(&this->entity, message);
    }
}

/* The draw of the continue screen until GAME OVER shows: "CONTINUE?" at (0x20, 0x30) and the seconds left at
 * (0xA0, 0xC0), on the camera's last drawn slot. */
void ContinuePrompt_draw(ContinuePrompt *this, Camera *camera) {
    if (this->gameOverHandle == 0) {
        u8 text[] = "CONTINUE?";
        u8 *c = text;
        RECT metrics;
        RECT cursor;
        u_long *ot;

        metrics.x = 0x20;
        metrics.y = 0x30;
        metrics.w = 0x20;
        metrics.h = 0x20;
        ot = camera->ot.lastDrawn + 1;
        cursor = metrics;
        while (*c != 0) {
            drawGlyphAtCursor(ot, &cursor, &metrics, *c, 0);
            c++;
        }
        cursor.x = 0xA0;
        cursor.y = 0xC0;
        drawGlyphAtCursor(ot, &cursor, &cursor, this->framesLeft / 30 + '0', 0);
        addFontTpage(ot);
    }
}

/* The score tally after a won round (ScoreTally_init), made for a human winner: the round's bonuses (Fight_getBonus)
 * counted 100 a frame into the side's score. */
typedef struct ScoreTally {
    /* 0x00 */ Entity entity;
    /* 0x18 */ s32 player; /* the pad port padManagerGetPressed reads */
    /* 0x1C */ s32 unk1C;  /* the player cannot skip while set */
    /* 0x20 */ s32 unk20;  /* opens the panel while set */
    /* 0x24 */ s32 bonusIndex; /* the bonus being counted */
    /* 0x28 */ s32 bonuses[3]; /* Fight_getBonus with 0 to 2 (or 3, 4) */
    /* 0x34 */ s32 score;      /* Fight_getScore */
    /* 0x38 */ s32 barLength; /* ScoreTally_drawBars' length, eased to 0xF2 */
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44;
    /* 0x48 */ s32 unk48;
    /* 0x4C */ RECT panel;
    /* 0x54 */ s32 wait;       /* frames left before the next state */
    /* 0x58 */ s32 brightness; /* 0 to 0x80: the fade in and out */
    /* 0x5C */ s32 state;
    /* 0x60 */ s32 frame; /* ScoreTally_tick counts it every frame */
} ScoreTally;

/* adds the tally's three bonuses into its score and clears them */
void ScoreTally_addAll(ScoreTally *this);

/* Constructs the tally for side: in a bonus game (FIGHT_MODE_BONUS), the bonuses 3 and 4 with no panel; else the
 * bonuses 0 to 2, the panel opening when the first is not 0. The bars start off screen (barLength and the fields
 * after it), the panel empty, and the tally waits 90 frames unless it cannot be skipped. */
Entity *ScoreTally_init(ScoreTally *this, Fight *fight, s32 side) {
    s32 bonus;
    s32 wait;

    entityInit(&this->entity, 0);
    this->entity.vtable = &SCORE_TALLY_VTABLE.entries;
    this->player = side;
    if (!(fight->modeFlags & FIGHT_MODE_BONUS)) {
        bonus = Fight_getBonus(fight, side, 0);
        this->unk1C = 0;
        this->unk20 = bonus != 0;
        if (this->unk20) {
            this->bonusIndex = 0;
        } else {
            this->bonusIndex = 1;
        }
        this->bonuses[0] = bonus;
        this->bonuses[1] = Fight_getBonus(fight, side, 1);
        this->bonuses[2] = Fight_getBonus(fight, side, 2);
        this->score = Fight_getScore(fight, side);
    } else {
        this->unk1C = 1;
        this->unk20 = 0;
        this->bonusIndex = 1;
        this->bonuses[0] = 0;
        this->bonuses[1] = Fight_getBonus(fight, side, 3);
        this->bonuses[2] = Fight_getBonus(fight, side, 4);
        this->score = Fight_getScore(fight, side);
    }
    this->barLength = 0;
    this->unk3C = -0x60;
    this->unk40 = -0x180;
    this->unk44 = 0x198;
    this->unk48 = 0x32C;
    this->panel.x = 0;
    this->panel.y = 0;
    this->panel.w = 0;
    this->panel.h = 0;
    if (this->unk1C) {
        wait = 0;
    } else {
        wait = 90;
    }
    this->wait = wait;
    this->brightness = 0;
    this->state = 0;
    this->frame = 0;
    return &this->entity;
}

/* Destroys the score tally: adds what is left of the bonuses into the score first (ScoreTally_addAll). */
void ScoreTally_destroy(Entity *this, s32 flags) {
    this->vtable = &SCORE_TALLY_VTABLE.entries;
    ScoreTally_addAll((struct ScoreTally *)this);
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}


void ScoreTally_skipOnPress(ScoreTally *this);

/* Runs the score tally: fades in while barLength and the fields after it ease to their final values, opens the
 * panel (when unk20) and shrinks it into place, then takes up to 100 a frame from each bonus into the score, and
 * fades out and deletes the tally. Waits `wait` frames between states, and in states 1 to 6 the player can skip
 * (ScoreTally_skipOnPress) unless unk1C. */
void ScoreTally_tick(ScoreTally *this) {
    s32 step;
    s32 *bonus;
    s32 taken;

    if (this->state >= 1 && this->state <= 6 && this->unk1C == 0) {
        ScoreTally_skipOnPress(this);
    }
    switch (this->state) {
    case 1:
        this->brightness += 8;
        if (this->brightness > 0x80) {
            this->brightness = 0x80;
        }
        step = (0xEA - this->barLength) >> 1;
        if (step <= 0) {
            step = 1;
        }
        this->barLength += step;
        this->unk3C -= this->unk3C >> 1;
        this->unk40 -= this->unk40 >> 1;
        this->unk44 += (0xE8 - this->unk44) >> 1;
        this->unk48 += (0xC5 - this->unk48) >> 1;
        if (this->barLength >= 0xF2) {
            if (this->unk20) {
                this->panel.x = 0xA0;
                this->panel.y = 0x60;
                this->panel.w = 0x200;
                this->panel.h = 0x80;
                this->state++;
            } else {
                this->state = 6;
            }
        }
        break;
    case 2:
        this->panel.w += (0xE0 - this->panel.w) >> 1;
        this->panel.h += (0x38 - this->panel.h) >> 1;
        if (this->panel.w <= 0xE0) {
            this->wait = 30;
            this->state++;
        }
        break;
    case 4:
        this->panel.x += (0x40 - this->panel.x) >> 1;
        this->panel.y += (0x95 - this->panel.y) >> 1;
        this->panel.w += (0x60 - this->panel.w) >> 1;
        this->panel.h += (0x18 - this->panel.h) >> 1;
        if (this->panel.w <= 0x60) {
            this->wait = 20;
            this->state++;
        }
        break;
    case 6:
        if (this->wait <= 0) {
            bonus = &this->bonuses[this->bonusIndex];
            if (*bonus > 0) {
                taken = *bonus;
                if (taken > 100) {
                    taken = 100;
                }
                *bonus -= taken;
                this->score += taken;
            } else {
                this->bonusIndex++;
                if (this->bonusIndex >= 3) {
                    this->wait = 30;
                    this->state++;
                }
            }
        }
        break;
    /* The match depends on the waiting states' case being here, after case 6 (the game's block order). */
    case 0:
    case 3:
    case 5:
    case 7:
        if (this->wait <= 0) {
            this->state++;
        }
        break;
    case 8:
        this->brightness -= 8;
        if (this->brightness <= 0) {
            entityDelete(&this->entity);
            return;
        }
        break;
    }
    this->wait--;
    this->frame++;
}


/* The buttons that make ScoreTally_skipOnPress skip: the four face buttons, and START too in US. */
#if VERSION_JP
#define SCORE_TALLY_SKIP_BUTTONS 0xF0
#else
#define SCORE_TALLY_SKIP_BUTTONS 0x8F0
#endif

/* When the player presses a skip button: adds the bonuses into the score at once (ScoreTally_addAll) and sets the
 * fields from 0x38 to their final values. */
void ScoreTally_skipOnPress(ScoreTally *this) {
    if (padManagerGetPressed(PAD_MANAGER_INSTANCE, this->player) & SCORE_TALLY_SKIP_BUTTONS) {
        ScoreTally_addAll(this);
        this->barLength = 0xF2;
        this->unk3C = 0;
        this->unk40 = 0;
        this->unk44 = 0xE8;
        this->unk48 = 0xC5;
        if (this->unk20) {
            this->panel.x = 0x40;
            this->panel.y = 0x94;
            this->panel.w = 0x60;
            this->panel.h = 0x18;
        }
        this->wait = 10;
        this->brightness = 0x80;
        this->state = 7;
    }
}

/* Adds the three bonuses into the score and clears them. */
void ScoreTally_addAll(ScoreTally *this) {
    s32 i;

    for (i = 0; i < 3; i++) {
        this->score += this->bonuses[i];
        this->bonuses[i] = 0;
    }
}

void ScoreTally_drawPanel(ScoreTally *this, u_long *ot);
void ScoreTally_drawNumber(ScoreTally *this, u_long *ot, RECT *rect, s32 value);
void ScoreTally_drawBars(ScoreTally *this, u_long *ot);
void func_800CE388(ScoreTally *this, u_long *ot);
void drawShadeBands(u_long *ot, s32 brightness);

/* The tally's four number rectangles. */
typedef struct NumberRects {
    /* 0x0 */ RECT r[4];
} NumberRects;

/* Draws the tally: the panel, the bonuses' numbers from their four rectangles (the first skipped while the tally
 * opens), the bars and backdrops, and the shade bands. */
void ScoreTally_draw(ScoreTally *this, Camera *camera) {
    if (this->state > 0) {
        u_long *ot = camera->ot.lastDrawn + 1;
        NumberRects rects;
        NumberRects n;
        s32 i;

        if (this->panel.w > 0) {
            ScoreTally_drawPanel(this, ot);
        }
        memset(&n.r[0], 0, sizeof(RECT));
        n.r[0].x = 0x29;
        n.r[0].y = 0xA2;
        n.r[0].w = 9;
        n.r[0].h = 12;
        memset(&n.r[1], 0, sizeof(RECT));
        n.r[1].x = this->unk3C + 0x34;
        n.r[1].y = 0x52;
        n.r[1].w = 6;
        n.r[1].h = 8;
        memset(&n.r[2], 0, sizeof(RECT));
        n.r[2].x = this->unk40 + 0x34;
        n.r[2].y = 0x7A;
        n.r[2].w = 6;
        n.r[2].h = 8;
        memset(&n.r[3], 0, sizeof(RECT));
        n.r[3].x = this->unk48 + 0x20;
        n.r[3].y = 0x80;
        n.r[3].w = 12;
        n.r[3].h = 16;
        rects = n;
        if (this->unk20 == 0 || this->state < 5) {
            i = 1;
        } else {
            i = 0;
        }
        for (; i < 4; i++) {
            ScoreTally_drawNumber(this, ot, &rects.r[i], (&this->bonuses[0])[i]);
        }
        ScoreTally_drawBars(this, ot);
        func_800CE388(this, ot);
        if (GAME_STATE.arena != 6) {
            drawShadeBands(ot, this->brightness);
        }
    }
}

void drawSemiTransRect(u_long *ot, RECT *rect);
void func_800CEEDC(u_long *ot, s32 arg);

/* Draws the tally's bars from barLength (which eases to 0xF2): two bars of up to 0xEA by 8 sliding in from the right
 * at y 16 and from the left at y 40; past 0xEA, func_800CEEDC with 16 times the excess and two 0xAC-wide bands
 * growing from the bars towards each other. One draw mode (tpage 30) goes in last, so it applies first.
 * The match depends on the first excess left as an expression (a local keeps it in a saved register). */
void ScoreTally_drawBars(ScoreTally *this, u_long *ot) {
    RECT rect;
    DR_TPAGE *mode;
    s32 length;
    s32 extra;

    if (this->barLength - 0xEA > 0) {
        func_800CEEDC(ot, (this->barLength - 0xEA) << 4);
    }
    mode = allocDrTpageMode(0, 0, 30);
    length = this->barLength;
    if (length > 0xEA) {
        length = 0xEA;
    }
    memset(&rect, 0, sizeof(rect));
    rect.x = 320 - length;
    rect.y = 16;
    rect.w = length;
    rect.h = 8;
    drawSemiTransRect(ot, &rect);
    rect.x = 0;
    rect.y += 24;
    drawSemiTransRect(ot, &rect);
    extra = this->barLength - 0xEA;
    if (extra > 0) {
        rect.x = 0x4E;
        rect.y = 24;
        rect.w = 0xAC;
        rect.h = extra;
        drawSemiTransRect(ot, &rect);
        rect.y = 40 - extra;
        rect.x -= 8;
        drawSemiTransRect(ot, &rect);
    }
    AddPrim(ot, mode);
}

/* func_800CE388's texture words (u, v and clut) for drawSemiTransSprite */
const u32 D_8006DC90[10] = {
    0x7B7BB0C8, 0x7B7BA080, 0x7A3BC038, 0x7A3BE008, 0x7B7BB080,
    0x7A3BC038, 0x7A3BE008, 0x7B7BA0C8, 0x7A3BC020, 0x7A3BC000,
};

/* One of the tally's rectangles. As with QuadPoint below, the match depends on the zero-length array
 * making the compiler clear each rectangle before setting its fields. */
typedef struct TallyRect {
    /* 0x0 */ RECT rect;
    /* 0x8 */ s16 end[0];
} TallyRect;

typedef struct TallyLabels {
    /* 0x0 */ TallyRect rects[4];
} TallyLabels;

/* Each backdrop has a sprite at the end and a quad stretched from it to the edge of the screen. */
typedef struct TallyBar {
    /* 0x00 */ TallyRect cap;
    /* 0x08 */ TallyRect fill;
    /* 0x10 */ TallyRect uv;
} TallyBar;

typedef struct TallyBackdrops {
    /* 0x0 */ TallyBar bars[6];
} TallyBackdrops;

void drawSemiTransSprite(u_long *ot, RectWords *rect, const u32 *uvClut);
void drawSemiTransQuad(u_long *ot, RECT *rect, const RECT *uv, u16 clut);

#define tallyKeepRect(rect) __asm__ volatile("" : : "r"(rect))

/* Draws the tally's three labels and the two backdrops for each. Only the first label changes in a bonus game.
 * The match depends on copying the two sets of rectangles separately, grouping each cap with its fill and
 * texture rectangle, and keeping the next sprite's rectangle in a register around the label draws. */
void func_800CE388(ScoreTally *this, u_long *ot) {
    s32 firstX = this->unk3C;
    s32 secondX = this->unk40;
    s32 thirdX = this->unk44;
    s32 scoreX = this->unk48;
    TallyLabels labels;
    TallyLabels labelInit = { {
        { { firstX + 16, 0x3C, 0x28, 16 } },
        { { firstX + 16, 0x3C, 0x40, 16 } },
        { { secondX + 12, 0x64, 0x44, 16 } },
        { { thirdX + 16, 0x64, 0x28, 16 } },
    } };
    TallyBackdrops backdrops;
    TallyBackdrops barInit;
    TallyRect *nextCap;
    TallyRect *label;
    const u32 *uvClut;

    labels = labelInit;
    barInit = (TallyBackdrops){ {
        {
            { { firstX + 0x50, 0x38, 16, 0x18 } },
            { { 0, 0x38, firstX + 0x50, 0x17 } },
            { { 0x34, 0xC0, 3, 0x17 } },
        },
        {
            { { firstX + 0x30, 0x50, 0x30, 12 } },
            { { 0, 0x50, firstX + 0x30, 11 } },
            { { 4, 0xE0, 3, 11 } },
        },
        {
            { { secondX + 0x50, 0x60, 16, 0x18 } },
            { { 0, 0x60, secondX + 0x50, 0x17 } },
            { { 0x34, 0xC0, 3, 0x17 } },
        },
        {
            { { secondX + 0x30, 0x78, 0x30, 12 } },
            { { 0, 0x78, secondX + 0x30, 11 } },
            { { 4, 0xE0, 3, 11 } },
        },
        {
            { { thirdX, 0x60, 16, 0x18 } },
            { { thirdX + 16, 0x60, 320 - thirdX, 0x17 } },
            { { 0x30, 0xC0, 3, 0x17 } },
        },
        {
            { { scoreX, 0x78, 0x20, 0x20 } },
            { { scoreX + 0x20, 0x78, 320 - scoreX, 0x1F } },
            { { 0x1E, 0xC0, 1, 0x1F } },
        },
    } };
    backdrops = barInit;

    label = &labels.rects[1];
    if (this->unk1C) {
        label--;
        tallyKeepRect(label);
    }
    uvClut = D_8006DC90;
    if (!this->unk1C) {
        uvClut++;
    }
    drawSemiTransSprite(ot, (RectWords *)label++, uvClut);
    uvClut++;
    if (this->unk1C) {
        label++;
        uvClut++;
    }
    drawSemiTransSprite(ot, (RectWords *)&backdrops.bars[0].cap, uvClut++);
    drawSemiTransQuad(ot, &backdrops.bars[0].fill.rect, &backdrops.bars[0].uv.rect, 0x7A3B);
    drawSemiTransSprite(ot, (RectWords *)&backdrops.bars[1].cap, uvClut++);
    drawSemiTransQuad(ot, &backdrops.bars[1].fill.rect, &backdrops.bars[1].uv.rect, 0x7A3B);

    nextCap = &backdrops.bars[2].cap;
    tallyKeepRect(nextCap);
    drawSemiTransSprite(ot, (RectWords *)label++, uvClut++);
    drawSemiTransSprite(ot, (RectWords *)nextCap, uvClut++);
    drawSemiTransQuad(ot, &backdrops.bars[2].fill.rect, &backdrops.bars[2].uv.rect, 0x7A3B);
    drawSemiTransSprite(ot, (RectWords *)&backdrops.bars[3].cap, uvClut++);
    drawSemiTransQuad(ot, &backdrops.bars[3].fill.rect, &backdrops.bars[3].uv.rect, 0x7A3B);

    nextCap = &backdrops.bars[4].cap;
    drawSemiTransSprite(ot, (RectWords *)label++, uvClut++);
    tallyKeepRect(nextCap);
    drawSemiTransSprite(ot, (RectWords *)nextCap, uvClut++);
    drawSemiTransQuad(ot, &backdrops.bars[4].fill.rect, &backdrops.bars[4].uv.rect, 0x7A3B);
    drawSemiTransSprite(ot, (RectWords *)&backdrops.bars[5].cap, uvClut++);
    drawSemiTransQuad(ot, &backdrops.bars[5].fill.rect, &backdrops.bars[5].uv.rect, 0x7A3B);
    addFontTpage(ot);
}

#undef tallyKeepRect

/* the panel's texture rectangle (u, v, w, h) */
const RECT SCORE_TALLY_PANEL_UV = { 0, 0xA0, 0x7F, 0x1F };

/* The rectangle of the tally's panel, whose x and y are its centre. */
static inline RECT getPanelRect(ScoreTally *this) {
    RECT rect;

    memset(&rect, 0, sizeof(rect));
    rect.x = this->panel.x - (this->panel.w >> 1);
    rect.y = this->panel.y - (this->panel.h >> 1);
    rect.w = this->panel.w;
    rect.h = this->panel.h;
    return rect;
}

/* Draws the tally's panel. The match depends on the rectangle copied twice before the call (getPanelRect's
 * result into rect, then into box, declared first): the game builds it at sp+0x20 and passes sp+0x10. */
void ScoreTally_drawPanel(ScoreTally *this, u_long *ot) {
    RECT box;
    RECT rect = getPanelRect(this);

    box = rect;
    drawSemiTransQuad(ot, &box, &SCORE_TALLY_PANEL_UV, 0x7BBB);
}

/* 100000 down to 1, then 0: the decimal places of the tally's numbers (ScoreTally_drawNumber). */
const s32 SCORE_TALLY_DECIMAL_PLACES[] = { 100000, 10000, 1000, 100, 10, 1, 0 };

/* Draws a number of the tally, value (at most 999999), from rect's x and y, a digit after the other and rect->w
 * further right each: one POLY_FT4 per digit of the HUD texture, leading zeros skipped. Digits are 8 x 10 at v 0x6B
 * for a rect narrower than 9, else 12 x 16 at v 0x58. The match depends on the (s16) cast of the right edge, on the
 * clamp starting from 999999, and on the color stored as one word. */
void ScoreTally_drawNumber(ScoreTally *this, u_long *ot, RECT *rect, s32 value) {
    s32 clamp = 999999;
    s32 number;
    s32 started;
    const s32 *places;
    s32 place;
    s32 step;
    s32 height;
    s32 top;
    s32 u;
    POLY_FT4 *poly;

    if (value < clamp) {
        clamp = value;
    }
    number = clamp;
    started = 0;
    places = SCORE_TALLY_DECIMAL_PLACES;
    if (rect->w < 9) {
        top = 0x6B;
        step = 8;
        height = 10;
    } else {
        top = 0x58;
        step = 12;
        height = 16;
    }
    while ((place = *places++) != 0) {
        u = 0;
        if (number >= place) {
            started = 1;
            while (number >= place) {
                number -= place;
                u += step;
            }
        }
        if (place == 1) {
            started = 1;
        }
        if (started) {
            poly = allocPolyFT4();
            *(u32 *)&poly->r0 = (poly->code << 24) | 0x808080;
            poly->x0 = rect->x;
            poly->y0 = rect->y;
            poly->x1 = (s16)(rect->x - 1) + rect->w;
            poly->y1 = rect->y;
            poly->x2 = rect->x;
            poly->y2 = rect->y + rect->h;
            poly->x3 = (s16)(rect->x - 1) + rect->w;
            poly->y3 = rect->y + rect->h;
            poly->u0 = u;
            poly->v0 = top;
            poly->u1 = u + step;
            poly->v1 = top;
            poly->u2 = u;
            poly->v2 = top + height;
            poly->u3 = u + step;
            poly->v3 = top + height;
            poly->tpage = 0xF;
            poly->clut = getClut(0x3C0, 0x7B);
            AddPrim(ot, poly);
        }
        rect->x += rect->w;
    }
}

const CVECTOR SEMI_TRANS_RECT_COLOR = { 0xF0, 0, 0x28, 0 };

/* A corner of a quad. The match depends on the zero-length array: it makes the game clear each corner with
 * memset before setting it. */
typedef struct QuadPoint {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 end[0];
} QuadPoint;

/* The four corners of a quad, as a word at a time. */
typedef struct QuadPoints {
    /* 0x0 */ QuadPoint points[4];
} QuadPoints;

/* Draws rect as a semi-transparent flat quad (POLY_F4) of SEMI_TRANS_RECT_COLOR, red (0xF0, 0, 0x28). */
void drawSemiTransRect(u_long *ot, RECT *rect) {
    CVECTOR color = SEMI_TRANS_RECT_COLOR;
    QuadPoints quad;
    QuadPoints corners = { {
        { rect->x, rect->y },
        { rect->x + rect->w + rect->h, rect->y },
        { -rect->h + rect->x, rect->y + rect->h },
        { rect->x + rect->w, rect->y + rect->h },
    } };
    POLY_F4 *poly;

    quad = corners;
    poly = allocPolyF4();
    *(u32 *)&poly->r0 = *(u32 *)&color | (poly->code << 24);
    *(u32 *)&poly->x0 = *(u32 *)&quad.points[0];
    *(u32 *)&poly->x1 = *(u32 *)&quad.points[1];
    *(u32 *)&poly->x2 = *(u32 *)&quad.points[2];
    *(u32 *)&poly->x3 = *(u32 *)&quad.points[3];
    setSemiTrans(poly, 1);
    AddPrim(ot, poly);
}

/* func_800CEEDC's initializers: two sizes and a sprite's u, v (0x48, 0xC0) and clut */
const DVECTOR D_8006DCE0 = { 0x68, 0x14 };
const DVECTOR D_8006DCE4 = { 0x70, 0x18 };
const u16 D_8006DCE8[2] = { 0xC048, 0x7BFB };

/* Sets color to a grey of the given brightness, cleared first. */
static inline void setGrey(CVECTOR *color, s32 brightness) {
    memset(color, 0, sizeof(*color));
    color->r = brightness;
    color->g = brightness;
    color->b = brightness;
}

/* A grey of the given brightness. */
static inline CVECTOR getGrey(s32 brightness) {
    CVECTOR color;

    setGrey(&color, brightness);
    return color;
}

/* Draws the tally's brightness over the whole screen: a bright sprite (D_8006DCE0's place, D_8006DCE4's size,
 * D_8006DCE8's texture and clut) at brightness; below 0x80 also two draw modes (tpage 0x3E and 0x5E) and a second,
 * semi-transparent sprite over it. */
void func_800CEEDC(u_long *ot, s32 brightness) {
    CVECTOR grey;
    CVECTOR color;
    DVECTOR position;
    DVECTOR size;
    DVECTOR uvClut;
    SpriteWords *sprite;
    DR_TPAGE *mode;
    DR_TPAGE *mode2;

    setGrey(&color, brightness);
    grey = color;
    position = D_8006DCE0;
    size = D_8006DCE4;
    uvClut = *(const DVECTOR *)D_8006DCE8;
    sprite = (SpriteWords *)allocSprt();
    sprite->rgbCode = *(u32 *)&grey | (((SPRT *)sprite)->code << 24);
    sprite->xy = *(u32 *)&position;
    sprite->uvClut = *(u32 *)&uvClut;
    sprite->wh = *(u32 *)&size;
    if (brightness < 0x80) {
        setSemiTrans((SPRT *)sprite, 1);
    } else {
        setSemiTrans((SPRT *)sprite, 0);
    }
    AddPrim(ot, sprite);
    if (brightness < 0x80) {
        mode = allocDrTpageMode(0, 0, 0x3E);
        mode2 = allocDrTpageMode(0, 0, 0x5E);
        sprite = (SpriteWords *)allocSprt();
        sprite->rgbCode = *(u32 *)&grey | (((SPRT *)sprite)->code << 24);
        sprite->xy = *(u32 *)&position;
        sprite->uvClut = *(u32 *)&uvClut;
        sprite->wh = *(u32 *)&size;
        setSemiTrans((SPRT *)sprite, 1);
        AddPrim(ot, mode);
        AddPrim(ot, sprite);
        AddPrim(ot, mode2);
    }
}

/* Draws one semi-transparent sprite: the place and size from rect, the texture coordinates and clut from uvClut. */
void drawSemiTransSprite(u_long *ot, RectWords *rect, const u32 *uvClut) {
    SpriteWords *sprite = (SpriteWords *)allocSprt();

    sprite->rgbCode = (((SPRT *)sprite)->code << 24) | 0x808080;
    sprite->xy = rect->xy;
    sprite->uvClut = *uvClut;
    sprite->wh = rect->wh;
    /* The match depends on setting the semi-transparency after the size. */
    setSemiTrans((SPRT *)sprite, 1);
    AddPrim(ot, sprite);
}

/* Draws a semi-transparent textured quad over rect (tpage 0x1E) from the texture rectangle uv with clut. */
void drawSemiTransQuad(u_long *ot, RECT *rect, const RECT *uv, u16 clut) {
    POLY_FT4 *poly = allocPolyFT4();

    /* the color with the code, in one word */
    *(u32 *)&poly->r0 = (poly->code << 24) | 0x808080;
    poly->x0 = rect->x;
    poly->y0 = rect->y;
    poly->x1 = rect->x + rect->w;
    poly->y1 = rect->y;
    poly->x2 = rect->x;
    poly->y2 = rect->y + rect->h;
    poly->x3 = rect->x + rect->w;
    poly->y3 = rect->y + rect->h;
    poly->u0 = uv->x;
    poly->v0 = uv->y;
    poly->u1 = uv->x + uv->w;
    poly->v1 = uv->y;
    poly->u2 = uv->x;
    poly->v2 = uv->y + uv->h;
    poly->u3 = uv->x + uv->w;
    poly->v3 = uv->y + uv->h;
    poly->tpage = 0x1E;
    poly->clut = clut;
    setSemiTrans(poly, 1);
    AddPrim(ot, poly);
}

/* Darkens the screen around its middle behind a message: two POLY_G4 bands 320 wide, black at y 8 and 184 and
 * brightness grey at 96, subtracted from the screen. The match depends on the grey made by two inlines: memset
 * through setGrey's pointer is a call (a local's known alignment clears it with one sw), and getGrey's returned
 * copy is the second stack CVECTOR the colors are read from. */
void drawShadeBands(u_long *ot, s32 brightness) {
    CVECTOR grey = getGrey(brightness);
    DVECTOR points[6] = { { 0, 8 }, { 320, 8 }, { 0, 96 }, { 320, 96 }, { 0, 184 }, { 320, 184 } };
    PolyG4Words *band;

    band = (PolyG4Words *)allocPolyG4();
    band->rgbCode0 &= 0xFF000000;
    band->xy0 = *(u32 *)&points[0];
    band->rgb1 = 0;
    band->xy1 = *(u32 *)&points[1];
    band->rgb2 = *(u32 *)&grey;
    band->xy2 = *(u32 *)&points[2];
    band->rgb3 = *(u32 *)&grey;
    band->xy3 = *(u32 *)&points[3];
    SetSemiTrans(band, 1);
    AddPrim(ot, band);
    band = (PolyG4Words *)allocPolyG4();
    band->rgbCode0 = *(u32 *)&grey | (((POLY_G4 *)band)->code << 24);
    band->xy0 = *(u32 *)&points[2];
    band->rgb1 = *(u32 *)&grey;
    band->xy1 = *(u32 *)&points[3];
    band->rgb2 = 0;
    band->xy2 = *(u32 *)&points[4];
    band->rgb3 = 0;
    band->xy3 = *(u32 *)&points[5];
    SetSemiTrans(band, 1);
    AddPrim(ot, band);
    AddPrim(ot, allocDrTpage(getTPage(0, 2, 896, 256)));
}

/* Gives where the font has a character, as (v << 8) | u: the letters, then '0' to ':' (counted from '.'), then '!',
 * '?' and '_'; -1 for any other character. */
s32 getFontGlyphUv(u8 c) {
    s32 index = c;
    u32 v;
    u32 u;

    if ((u8)(index - 'A') < 26) {
        index = (u8)(index - 'A');
        v = (index << 2) & 0xE0;
        u = (index << 5) & 0xFF;
    } else if ((u32)(index - '0') < 11) {
        index = (u8)(index - '.');
        v = (((index & 0xF8) << 2) + 0x60) & 0xFF;
        u = (index << 5) & 0xFF;
    } else {
        switch (index) {
        case '!':
            u = 0xA0;
            v = 0x80;
            break;
        case '?':
            u = 0xC0;
            v = 0x80;
            break;
        case '_':
            u = 0xE0;
            v = 0x80;
            break;
        default:
            return -1;
        }
    }
    return (v << 8) | u;
}

/* Draws a character at the cursor: a newline moves it to the metrics' x and down a line, a space half the metrics'
 * w right, any other character's glyph (getFontGlyphUv) as a 0x20 POLY_FT4 of the HUD texture (tpage 0x1E) at the
 * cursor, in grey, then the cursor a step right. */
void drawGlyphAtCursor(u_long *ot, RECT *cursor, RECT *metrics, u8 c, s32 palette) {
    switch (c) {
    case '\n':
        cursor->x = metrics->x;
        cursor->y += metrics->h;
        break;
    case ' ':
        cursor->x += metrics->w >> 1;
        break;
    default: {
        POLY_FT4 *poly;
        u8 u, v;
        s16 x, y;

        do {
            s32 uv = getFontGlyphUv(c);

            v = (uv >> 8) & 0xFF;
            u = uv & 0xFF;
        } while (0);
        x = (s16)(cursor->x - (cursor->w >> 1));
        y = (s16)(cursor->y - (cursor->h >> 1));
        poly = allocPolyFT4();
        setRGB0(poly, 0x80, 0x80, 0x80);
        setXYWH(poly, x, y, cursor->w - 1, cursor->h - 1);
        setUVWH(poly, u, v, 31, 31);
        poly->tpage = 0x1E;
        poly->clut = getClut(0x3B0, palette + 0x1E9);
        AddPrim(ot, poly);
        cursor->x += metrics->w;
        break;
    }
    }
}

/* Draws a character's glyph as a 0x20 POLY_FT4 of the HUD texture (tpage 0x3E) centred on rect, in color's rgb
 * scaled by its cd; a cd below 0x80 also adds a second, grey POLY_FT4 (tpage 0x5E) over it. */
void drawGlyph(u_long *ot, RECT *rect, s32 palette, CVECTOR *color, u8 c) {
    POLY_FT4 *poly;
    POLY_FT4 *shade;
    s32 uv;
    s16 x, y;
    u8 u, v;
    u8 r, g, b;
    u8 opacity;

    if (color->cd == 0) {
        return;
    }
    uv = getFontGlyphUv(c);
    if (uv < 0) {
        return;
    }
    do {
        v = uv >> 8;
        u = uv;
    } while (0);
    opacity = color->cd;
    if (color->cd >= 0x80) {
        r = color->r;
        g = color->g;
        b = color->b;
        opacity = 0x80;
    } else {
        r = (color->r * opacity) >> 7;
        g = (color->g * opacity) >> 7;
        b = (color->b * opacity) >> 7;
    }
    x = rect->x - (rect->w >> 1);
    y = rect->y - (rect->h >> 1);
    poly = allocPolyFT4();
    setRGB0(poly, r, g, b);
    setXYWH(poly, x, y, rect->w - 1, rect->h - 1);
    setUVWH(poly, u, v, 31, 31);
    poly->tpage = 0x3E;
    poly->clut = getClut(0x3B0, palette + 0x1E9);
    SetSemiTrans(poly, opacity < 0x80);
    AddPrim(ot, poly);
    if (opacity < 0x80) {
        shade = allocPolyFT4();
        setRGB0(shade, opacity, opacity, opacity);
        *(u32 *)&shade->x0 = *(u32 *)&poly->x0;
        *(u32 *)&shade->x1 = *(u32 *)&poly->x1;
        *(u32 *)&shade->x2 = *(u32 *)&poly->x2;
        *(u32 *)&shade->x3 = *(u32 *)&poly->x3;
        *(u32 *)&shade->u0 = *(u32 *)&poly->u0;
        *(u32 *)&shade->u1 = *(u32 *)&poly->u1;
        *(u32 *)&shade->u2 = *(u32 *)&poly->u2;
        *(u32 *)&shade->u3 = *(u32 *)&poly->u3;
        shade->tpage = 0x5E;
        shade->clut = 0x7B3B;
        SetSemiTrans(shade, 1);
        AddPrim(ot, shade);
    }
}

/* A triangle piece of a 32x32 font glyph flying off the screen (GlyphShard_init, virtual table GLYPH_SHARD_VTABLE;
 * spawnGlyphShards makes them from GAME OVER's letters): it waits its delay, then falls spinning, bounces off the
 * screen's sides and once off the floor, and is deleted once it has fallen through. */
typedef struct GlyphShard {
    /* 0x00 */ Entity entity;
    /* 0x18 */ VECTOR corners[3]; /* the triangle around its position */
    /* 0x48 */ u8 uv[3][2];
    /* 0x4E */ u8 unk4E[0x50 - 0x4E];
    /* 0x50 */ VECTOR position; /* in 1/256 pixels */
    /* 0x60 */ VECTOR velocity; /* (0x800, 0, random) turned by a random angle; gravity 0x80 a frame */
    /* 0x70 */ VECTOR axis;     /* the spin's axis, random and normalized */
    /* 0x80 */ s32 angle;       /* about axis */
    /* 0x84 */ s32 spin;        /* added to angle each frame: random 0 to 0x1FF, reversed by the floor */
    /* 0x88 */ s32 scale;       /* 0x1000 at first, grows by velocity.vz each frame */
    /* 0x8C */ s32 bounces;     /* off the sides or the floor */
    /* 0x90 */ s32 delay;       /* frames before it moves: random 0 to 3 */
} GlyphShard; /* size 0x94 */

/* the corners of a glyph's 8x8 square around its center: a shard is three of them, 0-2 or 1-3 */
extern const EntityVtableData GLYPH_SHARD_VTABLE;

const VECTOR GLYPH_SHARD_CORNERS[4] = {
    { -4, -4, 0, 0 },
    { 4, -4, 0, 0 },
    { -4, 4, 0, 0 },
    { 4, 4, 0, 0 },
};

GlyphShard *GlyphShard_init(GlyphShard *this, Vec3 *position, VECTOR *corners, u8 (*uv)[2]);

/* Breaks c's glyph (getFontGlyphUv: u low byte, v high) into 16 shards in group: two per 8x8 cell of its 32x32
 * square, both at (x + i + 4, y + j + 4) for i and j from 0 to 24 by 8: the first the cell's corners 0-2 with uv
 * 0-2, the second corners 1-3 with uv 1-3. Returns -1 when the character has no glyph.
 * The match depends on v and u's assignments in a statement of their own (a do-while here) so that the outer
 * loop's index starts after pos.vz is cleared. */
s32 spawnGlyphShards(EntityGroup *group, s32 x, s32 y, u8 c) {
    u8 uv[4][2];
    Vec3 pos;
    s32 glyph;
    u8 u;
    u8 v;
    s32 i;
    s32 j;

    glyph = getFontGlyphUv(c);
    if (glyph < 0) {
        return -1;
    }
    do {
        v = glyph >> 8;
        u = glyph;
    } while (0);
    pos.vz = 0;
    for (i = 0; i < 32; i += 8) {
        for (j = 0; j < 32; j += 8) {
            Entity *shard;

            pos.vx = x + i + 4;
            pos.vy = y + j + 4;
            uv[0][0] = uv[2][0] = u + i;
            uv[1][0] = uv[3][0] = u + i + 8;
            uv[0][1] = uv[1][1] = v + j;
            uv[2][1] = uv[3][1] = v + j + 8;
            shard = NEW_ENTITY(sizeof(GlyphShard), GlyphShard_init, (Vec3 *)&pos, (VECTOR *)GLYPH_SHARD_CORNERS, uv);
            if (shard != NULL) {
                entityGroupAppend(group, shard);
            }
            shard = NEW_ENTITY(sizeof(GlyphShard), GlyphShard_init, (Vec3 *)&pos, (VECTOR *)&GLYPH_SHARD_CORNERS[1],
                               &uv[1]);
            if (shard != NULL) {
                entityGroupAppend(group, shard);
            }
        }
    }
    return 0;
}

/* Copies a corner's x, y and z, read first as vecCopy does. */
static inline void setCorner(VECTOR *dst, VECTOR *src) {
    s32 x = src->vx;
    s32 y = src->vy;
    s32 z = src->vz;

    dst->vx = x;
    dst->vy = y;
    dst->vz = z;
}

/* Sets the shard's velocity to (0x800, 0, depth). */
static inline void setVelocity(GlyphShard *this, s32 depth) {
    this->velocity.vx = 0x800;
    this->velocity.vy = 0;
    this->velocity.vz = depth;
}

/* Turns v by a random angle about the z axis. */
static inline void turnRandomly(VECTOR *v, MersenneTwister *random) {
    MATRIX turn;

    matrixInitRotationZ(&turn, mersenneTwisterGenerate(random));
    matrixTransformVec(&turn, v, v);
}

/* Constructs a shard of three corners (copied, read first as vecCopy does) and uv's, at position (in pixels): it
 * flies off at 0x800 a frame turned by a random angle, with random depth speed (signed, below 128), spins about a
 * random normalized axis at random 0 to 0x1FF a frame, at scale 0x1000, after a random delay of 0 to 3 frames.
 * The match depends on RANDOM's address in a local (kept in a saved register), the velocity set through setVelocity
 * and turned through turnRandomly: its pointer argument is evaluated before the angle's random call, as the game
 * keeps &this->velocity across that call. */
GlyphShard *GlyphShard_init(GlyphShard *this, Vec3 *position, VECTOR *corners, u8 (*uv)[2]) {
    MersenneTwister *random;
    s32 i;
    s32 x;
    s32 y;
    s32 z;

    entityInit(&this->entity, 0);
    this->entity.vtable = &GLYPH_SHARD_VTABLE.entries;
    random = &RANDOM;
    for (i = 0; i < 3; i++) {
        setCorner(&this->corners[i], &corners[i]);
    }
    this->uv[0][0] = uv[0][0];
    this->uv[0][1] = uv[0][1];
    this->uv[1][0] = uv[1][0];
    this->uv[1][1] = uv[1][1];
    this->uv[2][0] = uv[2][0];
    this->uv[2][1] = uv[2][1];
    this->position.vx = position->vx << 8;
    this->position.vy = position->vy << 8;
    this->position.vz = position->vz << 8;
    setVelocity(this, (s32)mersenneTwisterGenerate(random) % 128);
    turnRandomly(&this->velocity, random);
    x = mersenneTwisterGenerate(random);
    y = mersenneTwisterGenerate(random);
    z = mersenneTwisterGenerate(random);
    this->axis.vx = x;
    this->axis.vy = y;
    this->axis.vz = z;
    vecNormalize(&this->axis, &this->axis);
    this->angle = 0;
    this->spin = mersenneTwisterGenerate(random) & 0x1FF;
    this->scale = 0x1000;
    this->bounces = 0;
    this->delay = mersenneTwisterGenerate(random) & 3;
    return this;
}

/* Waits its delay; then moves by its velocity under gravity (0x80) and bounces off the screen's sides (x at 0 or 320
 * pixels and past); before any bounce, the floor (y 200) bounces it up at half speed and reverses its spin; after
 * one, it is deleted once below y 256. Then turns by its spin and grows by velocity.vz. */
void GlyphShard_tick(GlyphShard *this) {
    s32 x, y, z;

    if (this->delay > 0) {
        this->delay--;
        return;
    }
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x += this->velocity.vx;
    y += this->velocity.vy;
    z += this->velocity.vz;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    this->velocity.vy += 0x80;
    if (this->position.vx <= 0 || this->position.vx >= 320 << 8) {
        this->velocity.vx = -this->velocity.vx;
        this->bounces++;
    }
    if (this->bounces > 0) {
        if (this->position.vy > 256 << 8) {
            entityDelete(&this->entity);
            return;
        }
    } else if (this->position.vy >= 200 << 8) {
        this->bounces++;
        this->velocity.vy = -this->velocity.vy >> 1;
        this->spin = -this->spin;
    }
    this->angle += this->spin;
    this->scale += this->velocity.vz;
}

/* The draw of a glyph shard: its corners turned about its axis by its angle, scaled and moved to its position (in
 * pixels), as a grey POLY_FT3 of the font's texture (tpage 0x1E, clut 0x7AFB) on the camera's last drawn slot. */
void GlyphShard_draw(GlyphShard *this, Camera *camera) {
    u_long *ot = camera->ot.lastDrawn;
    VECTOR corners[3];
    VECTOR position;
    MatrixWords m;
    POLY_FT3 *poly;

    m.words[0] = ONE;
    m.words[1] = 0;
    m.words[2] = ONE;
    m.words[3] = 0;
    m.words[4] = ONE;
    position.vx = this->position.vx >> 8;
    position.vy = this->position.vy >> 8;
    position.vz = this->position.vz >> 8;
    m.m.t[0] = position.vx;
    m.m.t[1] = position.vy;
    m.m.t[2] = position.vz;
    matrixSetRotationAxis(&m.m, &this->axis, this->angle);
    matrixScale(&m.m, this->scale, this->scale, this->scale);
    matrixTransformVecs(&m.m, corners, this->corners, 3);
    poly = allocPolyFT3();
    poly->r0 = 0x80;
    poly->g0 = 0x80;
    poly->b0 = 0x80;
    poly->x0 = corners[0].vx;
    poly->y0 = corners[0].vy;
    poly->x1 = corners[1].vx;
    poly->y1 = corners[1].vy;
    poly->x2 = corners[2].vx;
    poly->y2 = corners[2].vy;
    poly->u0 = this->uv[0][0];
    poly->v0 = this->uv[0][1];
    poly->u1 = this->uv[1][0];
    poly->v1 = this->uv[1][1];
    poly->u2 = this->uv[2][0];
    poly->v2 = this->uv[2][1];
    poly->tpage = 0x1E;
    poly->clut = 0x7AFB;
    AddPrim(ot, poly);
}

/* Destroys a battle message. */
void BattleMessage_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Destroys the continue screen. */
void ContinuePrompt_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Destroys a glyph shard. */
void GlyphShard_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

/* Adds the font's DR_TPAGE (tpage 30) to the ordering table slot, after its glyphs. */
void addFontTpage(u_long *ot) {
    AddPrim(ot, allocDrTpageMode(0, 0, 30));
}

const EntityVtableData GLYPH_SHARD_VTABLE = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, GlyphShard_tick),
        VTABLE_ENTRY(0, GlyphShard_draw),
        VTABLE_ENTRY(0, GlyphShard_destroy),
    },
    VTABLE_END,
};

const EntityVtableData SCORE_TALLY_VTABLE = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ScoreTally_tick),
        VTABLE_ENTRY(0, ScoreTally_draw),
        VTABLE_ENTRY(0, ScoreTally_destroy),
    },
    VTABLE_END,
};

const EntityVtableData CONTINUE_PROMPT_VTABLE = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, ContinuePrompt_tick),
        VTABLE_ENTRY(0, ContinuePrompt_draw),
        VTABLE_ENTRY(0, ContinuePrompt_destroy),
    },
    VTABLE_END,
};

const EntityVtableData BATTLE_MESSAGE_VTABLE = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, BattleMessage_tick),
        VTABLE_ENTRY(0, BattleMessage_draw),
        VTABLE_ENTRY(0, BattleMessage_destroy),
    },
    VTABLE_END,
};
const s8 EVOLUTION_MESSAGE_PALETTES[CHARACTER_COUNT] = {
    1, 1, 2, 1, 2, 2, 0, 2, 2, 2, 0, 0,
    2, 2, 0, 0, 0, 2, 0, 2, 0, 1, 0, 0,
};
#if VERSION_JP
const char STR_READY_FIGHT[] = "READY? FIGHT!";
#else
const char STR_READY_FIGHT[] = "READY? RUMBLE!";
#endif
const char STR_NEW_CHALLENGER[] = " HERE COMES\n      A NEW\nCHALLENGER!";
#if VERSION_JP
const char STR_EVOLUTION[] = "EVOLUTION_";
#else
const char STR_EVOLUTION[] = "DIGIVOLUTION_";
#endif
const char STR_KO[] = "KO";
const char STR_YOU_WIN[] = "YOU WIN!";
const char STR_YOU_LOSE[] = "YOU LOSE";
const char STR_1P_WIN[] = "1P WIN!";
const char STR_2P_WIN[] = "2P WIN!";
const char STR_TIME_UP[] = "TIME UP";
#if VERSION_JP
const char STR_DRAW_GAME[] = "DRAW GAME";
#else
const char STR_DRAW_GAME[] = "DRAW";
#endif
const char STR_DOUBLE_KO[] = "DOUBLE KO";
const char STR_GAME_OVER[] = "GAME OVER";
#if VERSION_JP
const char STR_DEMONSTRATION[] = "DEMONSTRATION";
#else
const char STR_DEMONSTRATION[] = "DEMO";
#endif

const BattleMessageLayout BATTLE_MESSAGE_LAYOUTS[] = {
#if VERSION_JP
    { 32, 192, (u8 *)STR_READY_FIGHT },
#else
    { 32, 224, (u8 *)STR_READY_FIGHT },
#endif
    { 24, 264, (u8 *)STR_NEW_CHALLENGER },
#if VERSION_JP
    { 24, 240, (u8 *)STR_EVOLUTION },
#else
    { 20, 260, (u8 *)STR_EVOLUTION },
#endif
    { 64, 128, (u8 *)STR_KO },
    { 32, 240, (u8 *)STR_YOU_WIN },
    { 32, 240, (u8 *)STR_YOU_LOSE },
    { 32, 208, (u8 *)STR_1P_WIN },
    { 32, 208, (u8 *)STR_2P_WIN },
    { 32, 208, (u8 *)STR_TIME_UP },
#if VERSION_JP
    { 32, 272, (u8 *)STR_DRAW_GAME },
#else
    { 32, 128, (u8 *)STR_DRAW_GAME },
#endif
    { 32, 272, (u8 *)STR_DOUBLE_KO },
    { 32, 272, (u8 *)STR_GAME_OVER },
#if VERSION_JP
    { 20, 260, (u8 *)STR_DEMONSTRATION },
#else
    { 28, 112, (u8 *)STR_DEMONSTRATION },
#endif
};
