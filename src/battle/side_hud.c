/* A side's HUD at the bottom of the screen: the life and evolution gauges, the score, the timer, the round wins,
 * the hit counter and the portrait; drawn on the left and mirrored on the right. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/color.h"
#include "engine/gfx/display.h"
#include "engine/gfx/prim/alloc_dr_area.h"
#include "engine/gfx/prim/alloc_line_f4.h"
#include "engine/gfx/prim/alloc_poly_f3.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/text/console.h"
#include <memory.h>
#include "gte.h"

/* A gauge of the side HUD (its life and its evolution gauge), each set up by sideGaugeInit with 0x10000 at 0xC. */
typedef struct SideGauge {
    /* 0x0 */ s32 value;  /* 0 to 0x10000 for all of it */
    /* 0x4 */ s32 target; /* the length the value gives */
    /* 0x8 */ s32 shown;  /* the length drawn, a step a frame towards target */
    /* 0xC */ s32 unkC;
} SideGauge;

/* The side HUD's combo counter: shown when the hit count rises to 2 or more, fading with its timer. */
typedef struct HitCounter {
    /* 0x0 */ s32 value; /* the count shown */
    /* 0x4 */ s32 last;  /* the count of the last frame */
    /* 0x8 */ s32 timer; /* 0x200 when shown, down to 0 */
} HitCounter;

/* A side's HUD (SideHud_init, made twice by Fight): its tick reads the side each frame, its draw draws it. */
typedef struct SideHud {
    /* 0x00 */ Entity entity;
    /* 0x18 */ SideGauge life;           /* the side's life, 120 px */
    /* 0x28 */ SideGauge evolutionGauge; /* the side's gauge, 70 px */
    /* 0x38 */ BattleSide *owner;
    /* 0x3C */ s32 character;         /* Fighter_getCharacter of the side's current fighter */
    /* 0x40 */ s32 lastCharacter;     /* the character of the last frame */
    /* 0x44 */ s32 previousCharacter; /* the one before the last change */
    /* 0x48 */ s32 unk48;             /* SideHud_init's 4th argument */
    /* 0x4C */ s32 changeFlash;       /* 0x80 when the character changes, -8 a frame */
    /* 0x50 */ s32 side; /* 0: SideHud_drawLeft draws it, else SideHud_drawRight (SideHud_draw) */
    /* 0x54 */ s32 timeLeft;  /* the fight's time (0xD28) */
    /* 0x58 */ s32 score;     /* Fight_getScore */
    /* 0x5C */ s32 roundWins; /* Fight_getWins */
    /* 0x60 */ s32 frame;     /* counted every tick */
    /* 0x64 */ HitCounter hitCounter;
    /* 0x70 */ s32 visible; /* !Fight_isRoundOver; SideHud_draw draws nothing while 0 */
    /* 0x74 */ s32 pulse;   /* 0x80 to 0x100 by 8 */
} SideHud;

extern const EntityVtableData SIDE_HUD_VTABLE;

void sideGaugeInit(SideGauge *this, s32 value, s32 unkC);
void hitCounterClear(HitCounter *counter);
void sideGaugeUpdate(SideGauge *this, s32 length);
void hitCounterTick(HitCounter *counter);
void hitCounterSet(HitCounter *counter, s32 count);

/* Inline copies of game_0e.c's BattleSide getters (BattleSide_getLife, _getLifeMax, _getGauge: no callers, the
 * out-of-line copies of inline methods). */
static inline s32 getLifeInline(BattleSide *side) {
    return side->life;
}

static inline s32 getLifeMaxInline(BattleSide *side) {
    return side->lifeMax;
}

static inline s32 getGaugeInline(BattleSide *side) {
    return side->gauge;
}

/* Constructs the HUD of owner's side: its gauges from the side's life (unkC the life's maximum, 0x10000 at most)
 * and evolution gauge, the current fighter's character, a cleared hit counter, shown, pulse 0x80.
 * The match depends on the life read through the getter inline: a call in the arguments is evaluated first, so
 * the life loads before the maximum's test (the field read loads it after: 2 diffs). */
SideHud *SideHud_init(SideHud *this, BattleSide *owner, s32 side, s32 unk48) {
    Fighter *fighter;
    s32 lifeMax;
    s32 character;

    entityInit(&this->entity, 0);
    this->entity.vtable = &SIDE_HUD_VTABLE.entries;
    fighter = owner->current;
    lifeMax = getLifeMaxInline(owner);
    sideGaugeInit(&this->life, getLifeInline(owner), lifeMax > 0x10000 ? 0x10000 : lifeMax);
    sideGaugeInit(&this->evolutionGauge, getGaugeInline(owner), 0x10000);
    this->owner = owner;
    character = Fighter_getCharacter(fighter);
    this->previousCharacter = character;
    this->lastCharacter = character;
    this->character = character;
    this->unk48 = unk48;
    this->changeFlash = 0;
    this->side = side;
    this->timeLeft = 0;
    this->score = 0;
    this->roundWins = 0;
    this->frame = 0;
    hitCounterClear(&this->hitCounter);
    this->visible = 1;
    this->pulse = 0x80;
    return this;
}

/* Sets the life and the evolution gauge to the side's and steps their lengths (120 and 70 px).
 * The match depends on the gauges passed as pointers: the game keeps the evolution gauge's in a saved register. */
static inline void updateGauges(SideGauge *life, SideGauge *evolutionGauge, BattleSide *owner) {
    life->value = getLifeInline(owner);
    evolutionGauge->value = getGaugeInline(owner);
    sideGaugeUpdate(life, 120);
    sideGaugeUpdate(evolutionGauge, 70);
}

/* Reads the side each frame: the current fighter's character (a change starts the portrait's flash), the gauges,
 * the time, the score, the round wins and the hit count, whether the round goes on, the pulse and the frame. */
void SideHud_tick(SideHud *this) {
    Fighter *fighter = this->owner->current;
    Fight *fight = CURRENT_FIGHT;

    this->character = Fighter_getCharacter(fighter);
    if (this->character != this->lastCharacter) {
        this->previousCharacter = this->lastCharacter;
        this->changeFlash = 0x80;
    }
    this->lastCharacter = this->character;
    if (this->changeFlash > 0) {
        this->changeFlash -= 8;
    }
    updateGauges(&this->life, &this->evolutionGauge, this->owner);
    this->timeLeft = fight->timeLeft;
    this->score = Fight_getScore(fight, this->side);
    this->roundWins = Fight_getWins(fight, this->side);
    hitCounterSet(&this->hitCounter, Fighter_getComboHits(fighter));
    hitCounterTick(&this->hitCounter);
    this->visible = Fight_isRoundOver(fight) ^ 1;
    this->pulse += 8;
    if (this->pulse >= 0x100) {
        this->pulse = 0x80;
    }
    this->frame++;
}

/* Sets up a gauge with its value and unkC, its lengths at 0. */
void sideGaugeInit(SideGauge *this, s32 value, s32 unkC) {
    this->value = value;
    this->target = 0;
    this->shown = 0;
    this->unkC = unkC;
}

/* Sets the target to the gauge's full length scaled by the value (0x10000 for all of it), and moves the shown length
 * a step towards it; while the value is positive, both are 2 at least. */
void sideGaugeUpdate(SideGauge *this, s32 length) {
    this->target = length * this->value / 0x10000;
    if (this->shown != this->target) {
        s32 shown;

        if (this->shown < this->target) {
            shown = this->shown + 1;
        } else {
            shown = this->shown - 1;
        }
        this->shown = shown;
    }
    if (this->value > 0) {
        if (this->target < 2) {
            this->target = 2;
        }
        if (this->shown < 2) {
            this->shown = 2;
        }
    }
}

/* Clears the hit counter. */
void hitCounterClear(HitCounter *counter) {
    counter->value = 0;
    counter->last = 0;
    counter->timer = 0;
}

/* Runs the hit counter's timer down to 0: by an eighth above 0x100, by 4 below. The match depends on the step
 * stored through a pointer to the timer (the game computes its address before the test) and kept in a variable of
 * its own. */
void hitCounterTick(HitCounter *counter) {
    s32 *timer = &counter->timer;
    s32 value = *timer;
    s32 next;

    if (value > 0x100) {
        next = value - (value >> 3);
    } else {
        next = value - 4;
    }
    *timer = next;
    if (counter->timer <= 0) {
        counter->timer = 0;
    }
}

/* Takes the side's hit count of this frame: a count of 2 or more above the last one is shown (value) and restarts the
 * timer at 0x200. */
void hitCounterSet(HitCounter *counter, s32 count) {
    if (count >= 2 && counter->last < count) {
        counter->timer = 0x200;
        counter->value = count;
    }
    counter->last = count;
}

/* Draws the hit counter while its timer runs, centered on x at y / 2: the count (at most 99, its tens only from 10)
 * in digits of the HUD texture (5 a row, 24 by 32 apart) colored by a hue from cyan at 0 towards red at 100, then
 * the grey "hits" label. Sizes are timer / 0x100 of the texture's, at least that (it shrinks in as the timer runs
 * down from 0x200), while the digits keep 24 pixels apart. */
void hitCounterDraw(HitCounter *counter, u_long *ot, s32 x, s32 y) {
    s32 timer = counter->timer;
    s32 scale;
    HsvColor hsv;
    CVECTOR rgb;
    POLY_FT4 *label;
    s32 count;
    s32 digit;
    u8 u;
    u8 v;
    s32 left;
    s32 top;
    s32 w;
    s32 h;
    s32 i;

    if (timer <= 0) {
        return;
    }
    scale = timer;
    if (scale < 0x100) {
        scale = 0x100;
    }
    w = scale * 23 >> 8;
    left = x - (w >> 1);
    h = scale * 31 >> 8;
    top = y - (y >> 1);
    count = counter->value;
    if (count > 99) {
        count = 99;
    }
    hsv.hue = HUE_TURN / 2 - count * (HUE_TURN / 2) / 100;
    hsv.saturation = 0xFF;
    /* scale is at least 0x100 here, so the value is always 0xFF */
    hsv.value = scale < 0x100 ? scale : 0xFF;
    convertHsvToRgb(&rgb, hsv.hue, hsv.saturation, hsv.value);
    for (i = 0; i < 2; i++) {
        POLY_FT4 *digitPoly;

        if (i == 0) {
            if (count < 10) {
                continue;
            }
            digit = count / 10;
        } else {
            digit = count % 10;
        }
        u = digit % 5 * 24 + 0x80;
        v = digit / 5 * 32;
        digitPoly = allocPolyFT4();
        setRGB0(digitPoly, rgb.r, rgb.g, rgb.b);
        setXYWH(digitPoly, left, top, w, h);
        setUVWH(digitPoly, u, v, 23, 31);
        digitPoly->clut = 0x7BB7;
        digitPoly->tpage = 0x1D;
        AddPrim(ot, digitPoly);
        left += 24;
    }
    left += w - 24;
    w = scale * 79 >> 8;
    label = allocPolyFT4();
    setRGB0(label, hsv.value, hsv.value, hsv.value);
    setXYWH(label, left, top, w, h);
    setUVWH(label, 0x80, 0x40, 0x4F, 0x1F);
    label->clut = 0x7BF7;
    label->tpage = 0x1D;
    AddPrim(ot, label);
}

void SideHud_drawLeft(SideHud *this, u_long *ot);
void SideHud_drawRight(SideHud *this, u_long *ot);
void SideHud_drawFighterMarker(SideHud *this, s32 arg);

/* Draws the side's HUD after the last slot of the camera's ordering table, the left or the mirrored right layout,
 * then its fighter's marker (SideHud_drawFighterMarker) while it is still visible. */
void SideHud_draw(SideHud *this, Camera *camera) {
    u_long *ot;

    if (this->visible) {
        ot = camera->ot.lastDrawn + 1;
        if (this->side == 0) {
            SideHud_drawLeft(this, ot);
        } else {
            SideHud_drawRight(this, ot);
        }
        if (this->visible) {
            SideHud_drawFighterMarker(this, (s32)camera);
        }
    }
}

/* the parts of the HUD, each drawn at (x, y) */
void SideHud_drawPortrait(SideHud *this, u_long *ot, s32 x, s32 y);
void SideHud_drawRoundWins(SideHud *this, u_long *ot, s32 x, s32 y);
void SideHud_drawTimer(SideHud *this, u_long *ot, s32 x, s32 y);
void SideHud_drawScore(SideHud *this, u_long *ot, s32 x, s32 y);
void SideHud_drawHealthGauge(SideHud *this, u_long *ot, s32 x, s32 y);
void SideHud_drawEvolutionGauge(SideHud *this, u_long *ot, s32 x, s32 y);
void SideHud_drawBackdrop(SideHud *this, u_long *ot, s32 x, s32 y);
void hitCounterDraw(HitCounter *counter, u_long *ot, s32 x, s32 y);

/* Draws the left side's HUD: the timer, the gauges, the round wins and the score, then the hit counter at x 0xC8
 * (0xBC from 10 up), y 0x30, and the portrait (SideHud_drawPortrait). */
void SideHud_drawLeft(SideHud *this, u_long *ot) {
    HitCounter *counter;
    s32 x;

    SideHud_drawTimer(this, ot, 0x94, 0xCD);
    SideHud_drawHealthGauge(this, ot, 0xF, 0xD8);
    SideHud_drawEvolutionGauge(this, ot, 0x41, 0xCC);
    SideHud_drawRoundWins(this, ot, 0x76, 0xBE);
    SideHud_drawScore(this, ot, 0x43, 0xBE);
    SideHud_drawBackdrop(this, ot, 4, 0xB8);
    AddPrim(ot, allocDrTpageMode(0, 0, 0xF));
    /* The match depends on the counter pointer: its address is computed before the test, as in the game. */
    counter = &this->hitCounter;
    if (counter->value < 10) {
        x = 0xC8;
    } else {
        x = 0xBC;
    }
    hitCounterDraw(counter, ot + 2, x, 0x30);
    SideHud_drawPortrait(this, ot, 0xF, 0xBD);
}

/* Draws the right side's HUD: SideHud_drawLeft's parts but the timer, mirrored, and the hit counter at x 0x1C. */
void SideHud_drawRight(SideHud *this, u_long *ot) {
    SideHud_drawHealthGauge(this, ot, 0xB9, 0xD8);
    SideHud_drawEvolutionGauge(this, ot, 0xB9, 0xCC);
    SideHud_drawRoundWins(this, ot, 0xBF, 0xBE);
    SideHud_drawScore(this, ot, 0xCD, 0xBE);
    SideHud_drawBackdrop(this, ot, 0xA0, 0xB8);
    AddPrim(ot, allocDrTpageMode(0, 0, 0xF));
    hitCounterDraw(&this->hitCounter, ot + 2, 0x1C, 0x30);
    SideHud_drawPortrait(this, ot, 0x102, 0xBD);
}

POLY_FT4 *SideHud_createPortrait(SideHud *this, s32 character, s32 x, s32 y, s32 brightness);

/* Draws the side's portrait at (x, y): the current character's, or while the character changes (changeFlash above
 * 0) the new one fading in and the previous one fading out over it; then a DR_TPAGE. */
void SideHud_drawPortrait(SideHud *this, u_long *ot, s32 x, s32 y) {
    POLY_FT4 *poly;

    /* The match depends on one poly for all three: the game keeps it in $v1 across the second call. */
    if (this->changeFlash <= 0) {
        poly = SideHud_createPortrait(this, this->character, x, y, 0x80);
        AddPrim(ot, poly);
    } else {
        poly = SideHud_createPortrait(this, this->character, x, y, 0x80 - this->changeFlash);
        setSemiTrans(poly, 1);
        AddPrim(ot, poly);
        poly = SideHud_createPortrait(this, this->previousCharacter, x, y, this->changeFlash);
        AddPrim(ot, poly);
    }
    AddPrim(ot, allocDrTpageMode(0, 0, 0xF));
}

/* Makes a character's 48x29 portrait at (x, y) and the given brightness: four portraits a row in the 8-bit sheet at
 * (0x300, 0x100), flipped on the right side, the clut row one down when unk48 is set and two when the character
 * does not evolve. The match depends on the chained uv stores (the game stores each pair right to left). */
POLY_FT4 *SideHud_createPortrait(SideHud *this, s32 character, s32 x, s32 y, s32 brightness) {
    u8 u = (character & 3) * 48;
    u8 v = (character >> 2) * 28;
    u8 left;
    u8 right;
    s32 clutRow;
    POLY_FT4 *poly;

    if (this->side == 0) {
        left = u;
        right = u + 47;
    } else {
        left = u + 47;
        right = u;
    }
    clutRow = 0;
    if (this->unk48 != 0) {
        clutRow = 1;
        if (FIGHTER_PARAMS[character].flags & FIGHTER_PARAM_EVOLVED) {
            clutRow = 2;
        }
    }
    poly = allocPolyFT4();
    setRGB0(poly, brightness, brightness, brightness);
    setXY4(poly, x, y, x + 47, y, x, y + 28, x + 47, y + 28);
    poly->u0 = poly->u2 = left;
    poly->u1 = poly->u3 = right;
    poly->v0 = poly->v1 = v;
    poly->v2 = poly->v3 = v + 28;
    poly->tpage = 0xBC;
    poly->clut = getClut(0x300, 0x1FA + clutRow);
    return poly;
}

/* Draws the round wins' mark at (x, y): a 12 x 12 sprite of the HUD texture at u 0x78, v 0x58. While the side has
 * wins its color pulses with the sine of the frame; otherwise it is dark and semi-transparent. */
void SideHud_drawRoundWins(SideHud *this, u_long *ot, s32 x, s32 y) {
    SPRT *sprt = allocSprt();

    if (this->roundWins != 0) {
        sprt->r0 = (COS_SIN_TABLE[(this->frame << 7) & 0xF80].sin >> 7) - 0x80;
        sprt->g0 = 0x80;
        sprt->b0 = 0x80;
    } else {
        sprt->r0 = 0x30;
        sprt->g0 = 0;
        sprt->b0 = 0;
        setSemiTrans(sprt, 1);
    }
    sprt->x0 = x;
    sprt->y0 = y;
    sprt->u0 = 0x78;
    sprt->v0 = 0x58;
    sprt->clut = getClut(0x3C0, 0x7B);
    sprt->w = 12;
    sprt->h = 12;
    AddPrim(ot, sprt);
}

/* Draws the round's seconds left (timeLeft / 30, at most 99) at (x, y): two 12x16 digits of the HUD texture's row at
 * v 0x58. The match depends on the digits' x copied from x after the clamp (the game copies the parameter there),
 * and on each digit's u computed before allocSprt. */
void SideHud_drawTimer(SideHud *this, u_long *ot, s32 x, s32 y) {
    s32 digits[2];
    s32 seconds = this->timeLeft / 30;
    s32 digitX;
    s32 i;

    if (seconds > 99) {
        seconds = 99;
    }
    digitX = x;
    digits[0] = seconds / 10;
    digits[1] = seconds % 10;
    for (i = 0; i < 2; i++) {
        s32 u = digits[i] * 12;
        SPRT *sprt = allocSprt();

        sprt->r0 = 0x80;
        sprt->g0 = 0x80;
        sprt->b0 = 0x80;
        sprt->x0 = digitX;
        sprt->y0 = y;
        sprt->u0 = u;
        sprt->v0 = 0x58;
        sprt->clut = getClut(0x3C0, 0x7B);
        sprt->w = 12;
        sprt->h = 16;
        AddPrim(ot, sprt);
        digitX += 12;
    }
}

/* 100000 down to 1, then 0: the decimal places of the score (SideHud_drawScore). */
const s32 SIDE_HUD_DECIMAL_PLACES[] = { 100000, 10000, 1000, 100, 10, 1, 0 };

/* The smaller of a and b. */
static inline s32 min(s32 a, s32 b) {
    return a < b ? a : b;
}

/* The greater of a and b. */
static inline s32 max(s32 a, s32 b) {
    return a > b ? a : b;
}

/* Draws the score (at most 999999) at (x, y): six 8x10 digits of the HUD texture's row at v 0x6B, the leading zeros
 * semi-transparent. */
void SideHud_drawScore(SideHud *this, u_long *ot, s32 x, s32 y) {
    /* The match depends on the clamp going through min: the game clamps in a temporary that starts at 999999 and
     * copies it to score; a ternary in place starts from the score. */
    s32 score = min(this->score, 999999);
    s32 leading = 1;
    const s32 *places = SIDE_HUD_DECIMAL_PLACES;
    s32 place;

    while ((place = *places++) != 0) {
        s32 u = 0;
        SPRT *sprt;

        while (score >= place) {
            leading = 0;
            score -= place;
            u += 8;
        }
        if (place == 1) {
            leading = 0;
        }
        sprt = allocSprt();
        sprt->r0 = 0x80;
        sprt->g0 = 0x80;
        sprt->b0 = 0x80;
        sprt->x0 = x;
        sprt->y0 = y;
        sprt->u0 = u;
        sprt->v0 = 0x6B;
        sprt->clut = getClut(0x3C0, 0x7B);
        sprt->w = 8;
        sprt->h = 10;
        setSemiTrans(sprt, leading);
        AddPrim(ot, sprt);
        x += 8;
    }
}

/* The life gauge's texture by side: u and v. */
const u8 HEALTH_GAUGE_UVS[2][2] = { { 0x0F, 0x20 }, { 0x19, 0x4C } };
/* The life gauge's colors, left end then right end: the bar, then the part being lost behind it. */
const u32 HEALTH_GAUGE_COLORS[2][2] = { { 0x00A0FFFF, 0x003264FF }, { 0x00000080, 0x00000080 } };

/* The life gauge at (x, y), 120 x 8 at full scale: twice, the lost part (from the lower of target and shown to the
 * higher, semi-transparent) and the bar, each a gouraud POLY_GT4 clipped by a DR_AREA to its length; side 0's grows
 * from the right end, side 1's from the left. */
void SideHud_drawHealthGauge(SideHud *this, u_long *ot, s32 x, s32 y) {
    s32 lengths[2];
    RECT area;
    /* The match depends on textureU going through the table in a local (its address is set before the side's
     * shift) and textureV indexing it directly (its own sum from the table + 1). */
    const u8 (*textures)[2] = HEALTH_GAUGE_UVS;
    const u8 *textureU = &textures[this->side][0];
    const u8 *textureV = &HEALTH_GAUGE_UVS[this->side][1];
    s32 width = this->life.unkC * 120 / 0x10000;
    s32 excess; /* width beyond the full 120 (negative when shorter): side 0's bar keeps its right end */
    s32 i;
    s32 left;
    s32 clipX;
    const u32 *colors;
    u32 leftColor;
    u32 rightColor;
    u8 u;
    PolyGT4Words *poly;

    {
        s32 target = this->life.target;
        s32 shown = this->life.shown;

        lengths[0] = min(target, shown);
        lengths[1] = max(target, shown);
    }
    getDrawBufferRect(&area);
    AddPrim(ot, allocDrArea(&area));
    excess = width - 120;
    for (i = 0, colors = HEALTH_GAUGE_COLORS[0]; i < 2; colors += 2, i++) {
        if (this->side == 0) {
            leftColor = colors[0];
            rightColor = colors[1];
            left = (s16)(x - excess);
            clipX = (s16)(x - (s16)(lengths[i] - 120));
            u = *textureU - excess;
        } else {
            leftColor = colors[1];
            rightColor = colors[0];
            clipX = (s16)x;
            left = clipX;
            u = *textureU;
        }
        poly = (PolyGT4Words *)allocPolyGT4();
        poly->rgb1 = rightColor;
        poly->rgb2 = leftColor;
        poly->rgb3 = rightColor;
        poly->x0 = left;
        poly->y0 = y;
        poly->x1 = left + width;
        poly->y1 = y;
        poly->x2 = left;
        poly->y2 = y + 8;
        poly->x3 = left + width;
        poly->y3 = y + 8;
        poly->rgbCode0 = leftColor | (((POLY_GT4 *)poly)->code << 24);
        poly->u0 = u;
        poly->v0 = *textureV;
        poly->u1 = u + width;
        poly->v1 = *textureV;
        poly->u2 = u;
        poly->v2 = *textureV + 8;
        poly->u3 = u + width;
        poly->v3 = *textureV + 8;
        poly->tpage = 0xF;
        poly->clut = 0x1EBC;
        setSemiTrans(poly, i);
        AddPrim(ot, poly);
        getDrawBufferSubRect(&area, clipX, y, lengths[i], 8);
        AddPrim(ot, allocDrArea(&area));
    }
}

/* The evolution gauge's texture by side: u and v. */
const u8 EVOLUTION_GAUGE_UVS[2][2] = { { 0x41, 0x14 }, { 0x19, 0x40 } };
/* The evolution gauge's colors, left end then right end: the bar, then the part being lost behind it. */
const u32 EVOLUTION_GAUGE_COLORS[2][2] = { { 0x00FFFF00, 0x00FF8040 }, { 0x00FF0000, 0x00FF0000 } };
/* The same while the full gauge flashes. */
const u32 EVOLUTION_GAUGE_FLASH_COLORS[2][2] = { { 0x00FFFFFF, 0x00FFC080 }, { 0x00D08080, 0x00D08080 } };

void SideHud_drawEvolutionGlow(SideHud *this, u_long *ot, s32 x, s32 y);

/* The evolution gauge at (x, y), 70 x 9: its glow when full, then twice, the lost part (from the lower of target
 * and shown to the higher, semi-transparent) and the bar, each a gouraud POLY_GT4 clipped by a DR_AREA to its
 * length; side 0's grows from the right end, side 1's from the left. The full gauge flashes every 2 frames. */
void SideHud_drawEvolutionGauge(SideHud *this, u_long *ot, s32 x, s32 y) {
    s32 lengths[2];
    RECT area;
    /* The match depends on the table's local, as in SideHud_drawHealthGauge. */
    const u8 (*textures)[2] = EVOLUTION_GAUGE_UVS;
    const u8 *textureU = &textures[this->side][0];
    const u8 *textureV = &EVOLUTION_GAUGE_UVS[this->side][1];
    const u32 *palette;
    const u32 *colors;
    s32 i;
    s32 clipX;
    u32 leftColor;
    u32 rightColor;
    PolyGT4Words *poly;

    if (this->evolutionGauge.value == this->evolutionGauge.unkC) {
        SideHud_drawEvolutionGlow(this, ot, x, y);
        palette = (this->frame & 2) ? EVOLUTION_GAUGE_COLORS[0] : EVOLUTION_GAUGE_FLASH_COLORS[0];
    } else {
        palette = EVOLUTION_GAUGE_COLORS[0];
    }
    {
        s32 target = this->evolutionGauge.target;
        s32 shown = this->evolutionGauge.shown;

        lengths[0] = min(target, shown);
        lengths[1] = max(target, shown);
    }
    getDrawBufferRect(&area);
    AddPrim(ot, allocDrArea(&area));
    for (i = 0, colors = palette; i < 2; colors += 2, i++) {
        if (this->side == 0) {
            leftColor = colors[0];
            rightColor = colors[1];
            clipX = (s16)(x - (lengths[i] - 70));
        } else {
            leftColor = colors[1];
            rightColor = colors[0];
            clipX = (s16)x;
        }
        poly = (PolyGT4Words *)allocPolyGT4();
        poly->rgb1 = rightColor;
        poly->rgb2 = leftColor;
        poly->rgb3 = rightColor;
        poly->x0 = x;
        poly->y0 = y;
        poly->x1 = x + 70;
        poly->y1 = y;
        poly->x2 = x;
        poly->y2 = y + 9;
        poly->x3 = x + 70;
        poly->y3 = y + 9;
        poly->rgbCode0 = leftColor | (((POLY_GT4 *)poly)->code << 24);
        poly->u0 = *textureU;
        poly->v0 = *textureV;
        poly->u1 = *textureU + 70;
        poly->v1 = *textureV;
        poly->u2 = *textureU;
        poly->v2 = *textureV + 9;
        poly->u3 = *textureU + 70;
        poly->v3 = *textureV + 9;
        poly->tpage = 0xF;
        poly->clut = 0x1EBC;
        setSemiTrans(poly, i);
        AddPrim(ot, poly);
        getDrawBufferSubRect(&area, clipX, y, lengths[i], 9);
        AddPrim(ot, allocDrArea(&area));
    }
}

/* The evolution gauge's glow (SideHud_drawEvolutionGauge), while the side's fighter can evolve: a semi-transparent
 * 40x32 sprite centred on (x, y), 0x46 further right for side 1, its size pulsing by a quarter with the sine
 * of the frame (a full turn every 8 frames). The match depends on the sizes written as size * sin >> 14. */
void SideHud_drawEvolutionGlow(SideHud *this, u_long *ot, s32 x, s32 y) {
    RECT rect;
    s32 sin;
    POLY_FT4 *poly;

    if (!Fighter_canEvolve(this->owner->current)) {
        return;
    }
    sin = COS_SIN_TABLE[(this->frame << 9) & 0xE00].sin;
    rect.w = ((sin * 40) >> 14) + 40;
    rect.h = ((sin * 32) >> 14) + 32;
    rect.x = x - rect.w / 2 + this->side * 0x46;
    rect.y = y - rect.h / 2;
    poly = allocPolyFT4();
    setRGB0(poly, 0x80, 0x80, 0x80);
    setXYWH(poly, rect.x, rect.y, rect.w, rect.h);
    setUVWH(poly, 0x80, 0x98, 0x27, 0x1F);
    poly->tpage = 0xF;
    poly->clut = 0x1FBC;
    setSemiTrans(poly, 1);
    AddPrim(ot, poly);
}

/* Draws the side's 156 x 43 semi-transparent backdrop at x, y: side 0's image at u 4, v 0 of clut row 0x78, side
 * 1's at u 0, v 0x2C of row 0x79. */
void SideHud_drawBackdrop(SideHud *this, u_long *ot, s32 x, s32 y) {
    s32 clutY = this->side + 0x78;
    s32 u;
    s32 v;
    SPRT *sprt;

    if (this->side == 0) {
        u = 4;
        v = 0;
    } else {
        u = 0;
        v = 0x2C;
    }
    sprt = allocSprt();
    sprt->r0 = 0x80;
    sprt->g0 = 0x80;
    sprt->b0 = 0x80;
    sprt->x0 = x;
    sprt->y0 = y;
    sprt->u0 = u;
    sprt->v0 = v;
    sprt->clut = getClut(0x3C0, clutY);
    sprt->w = 0x9C;
    sprt->h = 0x2B;
    setSemiTrans(sprt, 1);
    AddPrim(ot, sprt);
}

/* The marker's arrow: its tip, then its two back corners, pointing along x; the pool SideHud_drawFighterMarker's
 * local copy is initialized from. */
const VECTOR FIGHTER_MARKER_ARROW[3] = {
    { 18, 0, 0, 0 },
    { 10, 4, 0, 0 },
    { 10, -4, 0, 0 },
};

/* Draws the marker of the side's fighter: its position and its top (raised by its params' height) through
 * RotTransPers, a sprite picked by Fighter_isComputer, and an arrow (FIGHTER_MARKER_ARROW) turned toward it (ratan2). */
void SideHud_drawFighterMarker(SideHud *this, s32 arg) {
    Camera *camera = (Camera *)arg;
    Fighter *fighter;
    SVECTOR screen;
    SVECTOR top;
    VECTOR position;
    SVECTOR corner;
    MatrixWords m;
    VECTOR arrow[3];
    u_long *ot;
    s16 *screenX;
    s16 *screenY;
    s16 *topX;
    s16 *topY;
    long depth;
    long flag;
    SPRT *sprt;
    DR_TPAGE *tpage;
    LINE_F4 *line;
    POLY_F3 *poly;
    s32 z;
    s32 angle;
    s32 pulse;
    u8 u;
    u8 v;
    u16 clut;
    s32 r0, b0, r1, g1, b1;

    gte_loadRotTransKeepA1A3(SCRATCH_VIEW_MATRIX);
    ot = camera->ot.lastDrawn + 3;
    fighter = this->owner->current;
    flag = 0;
    screenX = &screen.vx;
    screenY = &screen.vy;
    topX = &top.vx;
    topY = &top.vy;
    Fighter_getTopPosition(fighter, (Vec3 *)&position);
    corner.vx = position.vx;
    corner.vy = position.vy;
    corner.vz = position.vz;
    z = RotTransPers(&corner, (long *)&screen, &depth, &flag);
    if (flag < 0) {
        return;
    }
    if ((u16)(*screenX - 0x21) < 0xFF && *screenY >= 0x21 && *screenY < 0xB0 && z < 0x500) {
        return;
    }
    corner.vy -= Fighter_getParams(fighter)->height;
    RotTransPers(&corner, (long *)&top, &depth, &flag);
    if (flag < 0) {
        return;
    }
    *topY -= 0x20;
    *topX = *topX < 0x20 ? 0x20 : *topX > 0x120 ? 0x120 : *topX;
    *topY = *topY < 0x20 ? 0x20 : *topY > 0xB8 ? 0xB8 : *topY;
    clut = getClut(0x3C0, this->side + 0x7C);
    if (Fighter_isComputer(fighter)) {
        u = 0x60;
        v = 0xA8;
    } else {
        u = this->side * 16 + 0x60;
        v = 0x98;
    }
    pulse = this->pulse;
    tpage = allocDrTpage(0xF);
    sprt = allocSprt();
    sprt->r0 = pulse;
    sprt->g0 = pulse;
    sprt->b0 = pulse;
    sprt->x0 = *topX - 8;
    sprt->y0 = *topY - 8;
    sprt->u0 = u;
    sprt->v0 = v;
    sprt->w = 16;
    sprt->h = 16;
    sprt->clut = clut;
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    {
        s32 dx = *screenX - *topX;
        s32 dy = *screenY - *topY;

        position.vx = dx;
        position.vy = dy;
        position.vz = 0;
    }
    if (vecGetLength(&position) < 0x21) {
        return;
    }
    angle = ratan2(*screenY - *topY, *screenX - *topX);
    {
        s32 tx = *topX;
        s32 ty = *topY;

        m.words[0] = ONE;
        m.words[1] = 0;
        m.words[2] = ONE;
        m.words[3] = 0;
        m.words[4] = ONE;
        m.m.t[0] = tx;
        m.m.t[1] = ty;
        m.m.t[2] = 0;
    }
    matrixSetRotationZ(&m.m, angle);
    memcpy(arrow, FIGHTER_MARKER_ARROW, sizeof(arrow));
    matrixTransformVecs(&m.m, arrow, arrow, 3);
    if (this->side == 0) {
        r0 = 0x28;
        b0 = 0xD0;
        r1 = 0x88;
        b1 = 0xF0;
    } else {
        r0 = 0xD0;
        b0 = 0x28;
        r1 = 0xF0;
        b1 = 0x88;
    }
    r0 = (r0 * pulse) >> 7;
    if (r0 >= 0x100) {
        r0 = 0xFF;
    }
    b0 = (b0 * pulse) >> 7;
    if (b0 >= 0x100) {
        b0 = 0xFF;
    }
    r1 = (r1 * pulse) >> 7;
    if (r1 >= 0x100) {
        r1 = 0xFF;
    }
    g1 = (pulse * 0xC0) >> 7;
    if (g1 >= 0x100) {
        g1 = 0xFF;
    }
    b1 = (b1 * pulse) >> 7;
    if (b1 >= 0x100) {
        b1 = 0xFF;
    }
    line = allocLineF4();
    line->r0 = r0;
    line->g0 = 0;
    line->b0 = b0;
    line->x0 = arrow[0].vx;
    line->y0 = arrow[0].vy;
    line->x1 = arrow[1].vx;
    line->y1 = arrow[1].vy;
    line->x2 = arrow[2].vx;
    line->y2 = arrow[2].vy;
    line->x3 = arrow[0].vx;
    line->y3 = arrow[0].vy;
    AddPrim(ot, line);
    poly = allocPolyF3();
    poly->r0 = r1;
    poly->g0 = g1;
    poly->b0 = b1;
    *(u32 *)&poly->x0 = *(u32 *)&line->x0;
    *(u32 *)&poly->x1 = *(u32 *)&line->x1;
    *(u32 *)&poly->x2 = *(u32 *)&line->x2;
    AddPrim(ot, poly);
}

/* Destroys a side's HUD. */
void SideHud_destroy(Entity *this, s32 flags) {
    entityDestroy(this, 0);
    if (flags & DESTROY_FREE) {
        entityOperatorDelete(this);
    }
}

const EntityVtableData SIDE_HUD_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        VTABLE_ENTRY(0, SideHud_tick),
        VTABLE_ENTRY(0, SideHud_draw),
        VTABLE_ENTRY(0, SideHud_destroy),
    },
    VTABLE_END,
};
