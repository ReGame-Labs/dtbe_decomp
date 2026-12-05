/* The zascii printer (ZasciiPrinter): a Printer that draws two-byte characters as 16 by 16 sprites of
 * /zascii.tim, for the ranking and the name entry. The boundary is unproven: no string marks it, only a cut
 * consistent with the order of .rodata. */

#include "common.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/gfx/prim/alloc_sprt_16.h"
#include "engine/text/font.h"
#include "engine/text/text_printer.h"
#include "title/title_classes.h"

extern const PrinterVtableData ZASCII_PRINTER_VTABLE;
extern const u16 ZASCII_CODES[];

/* The uv of code's cell in /zascii.tim: its index in ZASCII_CODES, 16 cells a row of 16 by 16. 0 for a code that is
 * not there. The match depends on the result in a variable set in both branches. */
u32 getZasciiUv(u16 code) {
    s32 index = findCodeIndex(ZASCII_CODES, 0xD0, code);
    u32 uv;
    s32 u;
    s32 v;

    if (index < 0) {
        uv = 0;
    } else {
        u = ((index - ((index >> 4) << 4)) << 4) & 0xFF;
        v = index & 0xF0;
        uv = (v << 8) | u;
    }
    return uv;
}

/* The zascii printer's constructor: draws into ot after texture page 0x3B (zascii.tim), in gray (0x808080) and
 * semi-transparent. */
ZasciiPrinter *ZasciiPrinter_init(ZasciiPrinter *this, u_long *ot) {
    this->printer.vtable = &ZASCII_PRINTER_VTABLE.entries;
    this->ot = addNestedOt(ot, allocDrTpage(0x3B));
    this->color = 0x2808080;
    return this;
}

/* Sets the color (0xBBGGRR), keeping it semi-transparent. */
void ZasciiPrinter_setColor(ZasciiPrinter *this, u32 color) {
    this->color = (color & 0xFFFFFF) | 0x2000000;
}

/* Prints code at (x, y) and moves the cursor past it: 16 pixels for a two-byte character (the two-byte space
 * draws nothing), 8 for a one-byte one, which it does not draw. */
void ZasciiPrinter_putChar(ZasciiPrinter *this, s32 x, s32 y, u32 code) {
    s32 width = TEXT_KANJI_WIDTH;

    if (code >= SJIS_FIRST) {
        if (code != SJIS_SPACE) {
            ZasciiPrinter_drawChar(this, x, y, code);
        }
    } else {
        width = TEXT_ASCII_WIDTH;
    }
    this->printer.x = x + width;
}

/* Draws character code at (x, y): a 16 by 16 sprite from the texture cell getZasciiUv finds, CLUT 0x742C. */
void ZasciiPrinter_drawChar(ZasciiPrinter *this, s32 x, s32 y, u32 code) {
    u32 uv = getZasciiUv(code);
    Sprt16Words *sprt = (Sprt16Words *)allocSprt16();
    u32 rgbCode = this->color;

    sprt->xy = (x & 0xFFFF) | (y << 16);
    sprt->uvClut = uv | 0x742C0000;
    sprt->rgbCode = rgbCode | (((SPRT_16 *)sprt)->code << 24);
    AddPrim(this->ot, sprt);
}

/* The zascii printer's destructor: Printer's. */
void ZasciiPrinter_destroy(Printer *this, s32 flags) {
    printerDestroy(this, flags);
}

const PrinterVtableData ZASCII_PRINTER_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        { 0, 0, ZasciiPrinter_putChar },
        { 0, 0, ZasciiPrinter_setColor },
        { 0, 0, func_80032878 },
        { 0, 0, ZasciiPrinter_destroy },
    },
    VTABLE_END,
};

/* the two-byte codes of /zascii.tim's cells, in order: a row of the table is a row of the texture */
const u16 ZASCII_CODES[] = {
    /* ．：＿ー０１２３４５６７８９ＡＢ */
    0x8144, 0x8146, 0x8151, 0x815B, 0x824F, 0x8250, 0x8251, 0x8252, 0x8253, 0x8254, 0x8255, 0x8256, 0x8257, 0x8258, 0x8260, 0x8261,
    /* ＣＤＥＦＧＨＩＪＫＬＭＮＯＰＱＲ */
    0x8262, 0x8263, 0x8264, 0x8265, 0x8266, 0x8267, 0x8268, 0x8269, 0x826A, 0x826B, 0x826C, 0x826D, 0x826E, 0x826F, 0x8270, 0x8271,
    /* ＳＴＵＶＷＸＹＺぁあぃいぅうぇえ */
    0x8272, 0x8273, 0x8274, 0x8275, 0x8276, 0x8277, 0x8278, 0x8279, 0x829F, 0x82A0, 0x82A1, 0x82A2, 0x82A3, 0x82A4, 0x82A5, 0x82A6,
    /* ぉおかがきぎくぐけげこごさざしじ */
    0x82A7, 0x82A8, 0x82A9, 0x82AA, 0x82AB, 0x82AC, 0x82AD, 0x82AE, 0x82AF, 0x82B0, 0x82B1, 0x82B2, 0x82B3, 0x82B4, 0x82B5, 0x82B6,
    /* すずせぜそぞただちぢっつづてでと */
    0x82B7, 0x82B8, 0x82B9, 0x82BA, 0x82BB, 0x82BC, 0x82BD, 0x82BE, 0x82BF, 0x82C0, 0x82C1, 0x82C2, 0x82C3, 0x82C4, 0x82C5, 0x82C6,
    /* どなにぬねのはばぱひびぴふぶぷへ */
    0x82C7, 0x82C8, 0x82C9, 0x82CA, 0x82CB, 0x82CC, 0x82CD, 0x82CE, 0x82CF, 0x82D0, 0x82D1, 0x82D2, 0x82D3, 0x82D4, 0x82D5, 0x82D6,
    /* べぺほぼぽまみむめもゃやゅゆょよ */
    0x82D7, 0x82D8, 0x82D9, 0x82DA, 0x82DB, 0x82DC, 0x82DD, 0x82DE, 0x82DF, 0x82E0, 0x82E1, 0x82E2, 0x82E3, 0x82E4, 0x82E5, 0x82E6,
    /* らりるれろゎわゐゑをんァアィイゥ */
    0x82E7, 0x82E8, 0x82E9, 0x82EA, 0x82EB, 0x82EC, 0x82ED, 0x82EE, 0x82EF, 0x82F0, 0x82F1, 0x8340, 0x8341, 0x8342, 0x8343, 0x8344,
    /* ウェエォオカガキギクグケゲコゴサ */
    0x8345, 0x8346, 0x8347, 0x8348, 0x8349, 0x834A, 0x834B, 0x834C, 0x834D, 0x834E, 0x834F, 0x8350, 0x8351, 0x8352, 0x8353, 0x8354,
    /* ザシジスズセゼソゾタダチヂッツヅ */
    0x8355, 0x8356, 0x8357, 0x8358, 0x8359, 0x835A, 0x835B, 0x835C, 0x835D, 0x835E, 0x835F, 0x8360, 0x8361, 0x8362, 0x8363, 0x8364,
    /* テデトドナニヌネノハバパヒビピフ */
    0x8365, 0x8366, 0x8367, 0x8368, 0x8369, 0x836A, 0x836B, 0x836C, 0x836D, 0x836E, 0x836F, 0x8370, 0x8371, 0x8372, 0x8373, 0x8374,
    /* ブプヘベペホボポマミムメモャヤュ */
    0x8375, 0x8376, 0x8377, 0x8378, 0x8379, 0x837A, 0x837B, 0x837C, 0x837D, 0x837E, 0x8380, 0x8381, 0x8382, 0x8383, 0x8384, 0x8385,
    /* ユョヨラリルレロヮワヰヱヲンヴ位 */
    0x8386, 0x8387, 0x8388, 0x8389, 0x838A, 0x838B, 0x838C, 0x838D, 0x838E, 0x838F, 0x8390, 0x8391, 0x8392, 0x8393, 0x8394, 0x88CA,
};
