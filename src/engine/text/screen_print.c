#include "common.h"
#include "engine/text/screen_print.h"
#include "engine/lib/format.h"
#include "engine/lib/string.h"
#include "libapi.h"
#include "libgpu.h"

/* the buffers screenVprint formats its text in, then turns it full-width in */
#define SCREEN_FORMAT_BUFFER ((u8 *)0x801FE000)
#define SCREEN_TEXT_BUFFER ((u8 *)0x801FA000)
/* the size of a character screenVprint draws, and the rows of the BIOS's glyphs */
#define SCREEN_GLYPH_SIZE 16
#define SCREEN_GLYPH_ROWS 15
/* where screenVprint starts its lines, and the column it wraps them at */
#define SCREEN_TEXT_LEFT 32
#define SCREEN_TEXT_TOP 16
#define SCREEN_TEXT_RIGHT 608

/* Writes formatted text on the screen, as printf does. */
void screenPrint(const char *format, ...) {
    VaList args;

    VA_START(args, format);
    screenVprint(format, args);
}

/* where screenVprint writes the next character on the screen */
static s32 SCREEN_TEXT_X = SCREEN_TEXT_LEFT;
static s32 SCREEN_TEXT_Y = SCREEN_TEXT_TOP;

/*
 * Writes formatted text on the screen, as vprintf does, in full-width
 * characters drawn straight into VRAM; a line wraps at SCREEN_TEXT_RIGHT.
 */
void screenVprint(const char *format, VaList args) {
    u8 *text = SCREEN_TEXT_BUFFER;
    s32 x;
    s32 y;
    u32 code;

    vsprintf(SCREEN_FORMAT_BUFFER, (u8 *)format, args);
    copyFullWidth(SCREEN_TEXT_BUFFER, SCREEN_FORMAT_BUFFER);
    x = SCREEN_TEXT_X;
    y = SCREEN_TEXT_Y;
    while ((code = *text++) != '\0') {
        if (code == '\n') {
            x = SCREEN_TEXT_LEFT;
            y += SCREEN_GLYPH_SIZE;
        } else if (code >= ' ') {
            screenPutChar(x, y, (code << 8) | *text++);
            x += SCREEN_GLYPH_SIZE;
            if (x >= SCREEN_TEXT_RIGHT) {
                x = SCREEN_TEXT_LEFT;
                y += SCREEN_GLYPH_SIZE;
            }
        }
    }
    SCREEN_TEXT_Y = y;
    SCREEN_TEXT_X = x;
}

/*
 * The area of VRAM screenPutChar draws a character in: it moves the corner
 * and keeps the size.
 */
RECT SCREEN_CHAR_RECT = { 0, 0, SCREEN_GLYPH_SIZE, SCREEN_GLYPH_SIZE };

/*
 * Draws a character in bold into VRAM at (x, y): reads the area, ORs the
 * glyph's rows (each widened by a pixel) into it and writes it back. The
 * glyph's pixels are 4 VRAM pixels wide, so each row is 16 bits widened to 32
 * by repeating it one bit over (bits |= bits >> 1), and the top bit of each
 * shift is the mask that widens a pixel to two. The pixel loop breaks early
 * on a zero row and after 16 pixels; the row loop holds the next row pointer
 * because the pixel pointer walks along with the inner loop.
 */
void screenPutChar(s16 x, s16 y, s32 code) {
    u8 *glyph = (u8 *)Krom2RawAdd(code);
    u16 buffer[SCREEN_GLYPH_SIZE * SCREEN_GLYPH_SIZE];
    SCREEN_CHAR_RECT.x = x;
    SCREEN_CHAR_RECT.y = y;
    StoreImage2(&SCREEN_CHAR_RECT, (u_long *)buffer);
    DrawSync(0);
    {
        s32 rows = SCREEN_GLYPH_ROWS;
        u16 *pixels = buffer;

        for (; rows != 0; rows--) {
            u16 *next = pixels + SCREEN_GLYPH_SIZE;
            s32 bits = (glyph[0] << 8) | glyph[1];

            glyph += 2;
            if (bits != 0) {
                s32 count;
                s32 mask;

                bits <<= 16;
                bits |= (u32)bits >> 1;
                count = SCREEN_GLYPH_SIZE;
                for (;;) {
                    mask = bits >> 31;
                    bits <<= 1;
                    *pixels |= mask;
                    pixels++;
                    if (--count == 0) {
                        break;
                    }
                    if (bits == 0) {
                        break;
                    }
                }
            }
            pixels = next;
        }
    }
    {
        RECT *rect = &SCREEN_CHAR_RECT;

        LoadImage2(rect, (u_long *)buffer);
    }
    DrawSync(0);
}
