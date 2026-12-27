/* The guide (the task "Guide Logo", title/guide.tim): the minigames' explanations. Built as C++: the task has
 * g++'s destructor and virtual table, and the destructor deletes the host through g++'s virtual delete (tested
 * for NULL). */

#include "common.h"
#include <libetc.h>
#include "engine/cd/file_load.h"
#include "engine/debug/system_menu.h"
#include "engine/game/game_state.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/display.h"
#include "engine/gfx/fade.h"
#include "engine/gfx/prim/alloc_dr_mode.h"
#include "engine/gfx/prim/alloc_poly_ft4.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/lib/string.h"
#include "engine/math/matrix.h"
#include "engine/math/random.h"
#include "engine/pad/pad.h"
#include "engine/sound/sound_control.h"
#include "engine/system/main.h"
#include "engine/system/memory.h"
#include "engine/task/entity.h"
#include "engine/text/font.h"

/* Write out GuideLogoTask's virtual table. Keep this immediately before guide.h so the pragma is not the
 * first preprocessed line when try_match strips line markers. */
#pragma implementation
#include "title/guide.h"
#include "title/title_classes.h"

EXTERN_C_BEGIN

void GuideLogoTask_createModel(GuideLogoTask *task);
void GuideLogoTask_startText(GuideLogoTask *task);
void func_80072560(GuideLogoTask *task);
void GuideLogoTask_resetText(GuideLogoTask *task);
void func_80073208(void);
void GuideLogoTask_drawBonusGamePicture(GuideLogoTask *task);
void GuideLogoTask_drawTextWindow(GuideLogoTask *task);
void GuideLogoTask_typeText(GuideLogoTask *task);
void GuideLogoTask_drawPageMark(GuideLogoTask *task);
void GuideLogoTask_clearLeaving(GuideLogoTask *task);
SprtColorWords *guideDrawImage(u_long *ot, s32 x, s32 y, const TitleImage *image);
void guideDrawSideStrips(u_long *ot, s32 frame);
void GuideLogoTask_readPads(GuideLogoTask *task);
void GuideLogoTask_drawExplanation(GuideLogoTask *task);
void GuideLogoTask_drawScreen(GuideLogoTask *task);
void func_800726E4(void);
void func_800728D0(void);
void func_80073200(void);
void GuideLogoTask_tickLeaving(GuideLogoTask *task);
EXTERN_C_END

/* The bonus games' explanations, which GuideLogoTask_typeText types out. */
#if VERSION_JP
extern const char GUIDE_TEXT_BASKETBALL[] =
    "<c3><va>たまいれゲーム<c>のせつめいを\n"
    "するでクル〜!\n"
    "\n"
    "\n"
    "コントローラの<c0>□ボタン<c>を\n"
    "おすとゲージがたまるクル。\n"
    "はなすと、デジモンがボールを\n"
    "なげるクル〜。<v2>\n"
    "カゴにボールがはいると、\n"
    "とくてんゲットでクル！<v5>\n"
    "\n"
    "\n"
    "ボールは、ボタンをながくおすほどとおくへとどくクル〜！<v9>\n"
    "\n"
    "\n"
    "はやくボールを<c0>１０<c>コ\n"
    "いれたらかちでクル〜！<v8>\n"
    "\n";
extern const char GUIDE_TEXT_EVOLUTION_RACE[] =
    "<c3><va>しんかきょうそう<c>のせつめいを\n"
    "するでクル〜!\n"
    "\n"
    "\n"
    "コントローラの<c0>□ボタン<c>をおして、デジモンのまえにあるパンチング\n"
    "ボールをたたくクル〜。<v0>\n"
    "\n"
    "いっぱいたたくと、\n"
    "しんかゲージがたまるクル〜。\n"
    "\n"
    "\n"
    "じかんないに、あいてよりはやく\n"
    "ゲージをいっぱいにできれば、\n"
    "かちだクル〜！<v1>";
extern const char GUIDE_TEXT_TARGET[] =
    "<c3><va>まとあてゲーム<c>のせつめいを\n"
    "するでクル〜!\n"
    "\n"
    "\n"
    "コントローラの<c0>□ボタン<c>をおすと\n"
    "ゲージがたまるクル。\n"
    "はなすと、デジモンがボールを\n"
    "なげるクル〜。<v7>\n"
    "ういているマトに\n"
    "ボールがあたると\n"
    "とくてんをゲットできるクル〜！\n"
    "\n"
    "ボールは、ボタンをながくおすほどとおくへとどくクル〜！<v9>\n"
    "\n"
    "\n"
    "じかんないに、\n"
    "なんてんとれるクル〜！？<v4>";
#else
extern const char GUIDE_TEXT_BASKETBALL[] =
    "<va>I'll explain how this <c3>Basketball\n"
    "Game<c> works!\n"
    "\n"
    "\n"
    "Press the <c0>□  button<c> and a gauge\n"
    "will appear.\n"
    "Release the <c0>□  button<c> and your\n"
    "Digimon will throw a ball.<v2>\n"
    "If the ball goes into the\n"
    "basket, you'll get one point!<v5>\n"
    "\n"
    "\n"
    "The longer you hold the \n"
    "<c0>□  button<c>, the farther the\n"
    "ball will go!<v9>\n"
    "\n"
    "Whoever gets <c0>10 balls<c> in \n"
    "the basket first wins!<v8>";
extern const char GUIDE_TEXT_EVOLUTION_RACE[] =
    "<va>Let me explain how this\n"
    "<c3>Digivolve Race<c> works!\n"
    "\n"
    "\n"
    "Press the <c0>□  button<c> and\n"
    "hit the punching ball\n"
    "in front of your Digimon!<v0>\n"
    "\n"
    "Hit the ball and your\n"
    "Digivolve Point Gauge will\n"
    "increase.\n"
    "\n"
    "Whoever hits the punching ball\n"
    "the most within the time limit,\n"
    "wins!<v1>";
extern const char GUIDE_TEXT_TARGET[] =
    "<va>I'll explain how this\n"
    "<c3>Target Game<c> works!\n"
    "\n"
    "\n"
    "Press the <c0>□  button<c> and your\n"
    "ball will increase in size.\n"
    "Release the <c0>□  button<c> and your\n"
    "Digimon will shoot a ball.<v7>\n"
    "If the ball hits the target,\n"
    "you'll get some points!\n"
    "\n"
    "\n"
    "The longer you hold the \n"
    "<c0>□  button<c>, the farther the\n"
    "ball will go!<v9>\n"
    "\n"
    "How many points can you get \n"
    "within the time limit?<v4>";
#endif

/* the bonus games' explanations, by bonus game (BONUS_GAME_*) */
u8 *GUIDE_TEXTS[BONUS_GAME_COUNT] = {
    (u8 *)GUIDE_TEXT_BASKETBALL,
    (u8 *)GUIDE_TEXT_EVOLUTION_RACE,
    (u8 *)GUIDE_TEXT_TARGET,
};

/* The same as drawImage. */
SprtColorWords *guideDrawImage(u_long *ot, s32 x, s32 y, const TitleImage *image) {
    SprtColorWords *sprt = (SprtColorWords *)allocSprt();

    sprt->xy = (y << 16) | (x & 0xFFFF);
    sprt->uvClut = image->uvClut.word;
    sprt->wh = image->wh.word;
    AddPrim(ot, sprt);
    AddPrim(ot, allocDrTpage(image->tpage));
    return sprt;
}

/* drawSideStrips with texture (0..15, 0x40..0x80), page 0x16 and CLUT 0x7F18: two columns of six scrolling
 * strips. The match depends on the same forms as drawSideStrips's. */
void guideDrawSideStrips(u_long *ot, s32 frame) {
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
        setUV4(poly, 0, 0x40, 0x10, 0x40, 0, 0x80, 0x10, 0x80);
        poly->tpage = 0x16;
        poly->clut = 0x7F18;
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
        setUV4(poly, 0, 0x40, 0x10, 0x40, 0, 0x80, 0x10, 0x80);
        poly->tpage = 0x16;
        poly->clut = 0x7F18;
        SetSemiTrans(poly, 1);
        AddPrim(ot, poly);
    }
}

/* The guide logo task for bonusGame: its entities, a camera of 12 slots and the random generator, a 320 by 240
 * black screen, both pads reset (repeat after 16 frames, every 8), /title/guide.tim in VRAM, the host and the
 * text; then a fade in over 20 frames, the guide's voices loaded and sound 0x8006 played. */
GuideLogoTask::GuideLogoTask(SystemContext *context, u16 bonusGame) : Task(0x2000, "Guide Logo") {
    Display *display;
    PadManager *pads;
    u32 *tims;

    entityGroupInit(&this->entities);
    cameraInit(&this->camera, 12);
    mersenneTwisterInit(&this->random);
    this->bonusGame = bonusGame;
    this->frame = 0;
    this->playedVoices = 0;
    cameraReset(&this->camera);
    display = CURRENT_DISPLAY;
    displaySetSize(display, 320, 240);
    displaySetVsyncMode(display, 0);
    displaySetClearColor(display, 0, 0, 0);
    resetPads(context->pads);
    pads = PAD_MANAGER_INSTANCE;
    resetPads(pads);
    padManagerSetRepeat(pads, 16, 8);
    seedRandom(&this->random);
    tims = (u32 *)loadFile("title/guide.tim");
    uploadTims(tims);
    mainHeapFree(tims);
    GuideLogoTask_clearLeaving(this);
    GuideLogoTask_createModel(this);
    GuideLogoTask_startText(this);
    func_80072560(this);
    fadeControlFadeOut(&FADE_CONTROL, 0);
    fadeControlFadeIn(&FADE_CONTROL, 20);
    soundControlLoadSound(&SOUND_CONTROL, 0x2F, 1);
    soundControlLoadSound(&SOUND_CONTROL, 0x32, 1);
    soundControlLoadSound(&SOUND_CONTROL, 0x36, 1);
    soundControlLoadSound(&SOUND_CONTROL, 0x3A, 1);
    soundControlLoadSound(&SOUND_CONTROL, 0x8006, 1);
    soundControlPlaySound(&SOUND_CONTROL, 0x8006, 0);
    this->sound = 0;
}

/* The destructor of the guide logo task: stops its sound, unloads the sounds, deletes the host, fades the
 * screen in, then destroys the camera and the entities; g++ then destroys the Task. */
GuideLogoTask::~GuideLogoTask() {
    stopSound(this->sound);
    soundControlUnloadSeps(&SOUND_CONTROL);
    soundControlUnloadVabs(&SOUND_CONTROL);
    entityDelete((Entity *)this->chara);
    fadeControlFadeIn(&FADE_CONTROL, 0);
    cameraDestroy(&this->camera, DESTROY_BASES);
    entityGroupDestroy(&this->entities, DESTROY_BASES);
}

/* GuideLogoTask_tick's view of the host: from 0xA00 in front of it, upright */
extern const VECTOR GUIDE_CAMERA_UP = { 0, ONE, 0, ONE };
extern const VECTOR GUIDE_CAMERA_TARGET = { 0, 0, 0, ONE };
extern const VECTOR GUIDE_CAMERA_EYE = { 0, 0, -0xA00, ONE };

/* Runs the guide's frame on the scratchpad stack: the original saves $fp and $sp at 0x1F8003F8 and points both
 * there, which C cannot say. The match depends on the asm taking this as a read-write operand: it then treats
 * the task as changed and recomputes the task's addresses after each switch. */
#define scratchStackEnter()                                                                                  \
    __asm__ volatile("lui $v0, 0x1F80; ori $v0, $v0, 0x400; addiu $v0, $v0, -8; sw $fp, 0($v0); "             \
                     "sw $sp, 4($v0); addu $sp, $v0, $zero; addu $fp, $sp, $zero"                             \
                     : "+r"(this)                                                                             \
                     :                                                                                        \
                     : "memory")
#define scratchStackLeave() __asm__ volatile("lw $fp, 0($sp); lw $sp, 4($sp)" : "+r"(this) : : "memory")

/* The guide's frame: looks at the host, reads the pads, ticks and draws the entities, draws the explanation and
 * the screen, then links the camera's ordering table after the frame's. */
void GuideLogoTask::tick(s32 arg) {
    matrixInitLookAt(&this->view.m, (VECTOR *)&GUIDE_CAMERA_EYE, (VECTOR *)&GUIDE_CAMERA_TARGET,
                     (VECTOR *)&GUIDE_CAMERA_UP);
    cameraSetView(&this->camera, &this->view.m);
    cameraClearOt(&this->camera);
    GuideLogoTask_readPads(this);
    GuideLogoTask_tickLeaving(this);
    scratchStackEnter();
    entityGroupTick(&this->entities, (s32)this);
    scratchStackLeave();
    scratchStackEnter();
    entityGroupDraw(&this->entities, (s32)this);
    scratchStackLeave();
    GuideLogoTask_drawExplanation(this);
    GuideLogoTask_drawScreen(this);
    orderingTableLinkAfter(&this->camera.ot, FRAME_OT.firstDrawn + 5);
    this->frame++;
}

/* Reads both pads: the cancel button starts leaving (fade out, the host's action 1); the confirm button sets
 * typeAll or plays the host's action 9, and leaves too once textDone is set. */
void GuideLogoTask_readPads(GuideLogoTask *task) {
    PadManager *pads = PAD_MANAGER_INSTANCE;
    s32 port;

    for (port = 0; port < 2; port++) {
        u32 pressed = padManagerGetPressed(pads, port);

        if ((pressed & PAD_CANCEL) && task->leaving == 0) {
            task->leaving = -1;
            fadeControlFadeOut(&FADE_CONTROL, 0x1E);
            TitleChara_setAction(task->chara, 1);
        }
        if (pressed & PAD_CONFIRM) {
            if (task->pageFull == 0) {
                task->typeAll = 1;
            } else if (TitleChara_getAction(task->chara) == TITLE_CHARA_IDLE) {
                TitleChara_setAction(task->chara, 9);
            }
            if (task->textDone != 0 && task->leaving == 0) {
                task->leaving = -1;
                fadeControlFadeOut(&FADE_CONTROL, 0x1E);
                TitleChara_setAction(task->chara, 1);
            }
        }
    }
}

/* Makes the guide's host (TitleChara_init), seen by its camera, at position turned by rotation. */
static inline TitleChara *guideNewChara(GuideLogoTask *task, Vec3 *position, Vec3 *rotation) {
    return (TitleChara *)NEW_ENTITY_OF(TitleChara, TitleChara_init, &task->camera, position, rotation);
}

/* Sets the view to the identity and 0x98 to (0xC00, 0xC00, 0xC00), then makes the host at
 * (-0x100, 0, 0), turned 0x78E about y, adds it to the entities and makes it interruptible. The match depends on
 * guideNewChara taking the position as a parameter: its copy keeps the address in $s2 across the allocation
 * (the rotation, at frame offset 0x10, gets integrate.c's constant equivalence and is folded back into
 * `sp + 0x20`; the position, at offset 0, does not). */
void GuideLogoTask_createModel(GuideLogoTask *task) {
    Vec3 position;
    Vec3 rotation;
    TitleChara *chara;

    task->view.words[0] = ONE;
    task->view.words[1] = 0;
    task->view.words[2] = ONE;
    task->view.words[3] = 0;
    task->view.words[4] = ONE;
    task->view.m.t[0] = 0;
    task->view.m.t[1] = 0;
    task->view.m.t[2] = 0;
    task->unk98.vx = 0xC00;
    task->unk98.vy = 0xC00;
    task->unk98.vz = 0xC00;
    task->unk98.pad = 0;
    position.vx = -0x100;
    position.vy = 0;
    position.vz = 0;
    rotation.vx = 0;
    rotation.vy = 0x78E;
    rotation.vz = 0;
    chara = guideNewChara(task, &position, &rotation);
    task->chara = chara;
    if (chara != NULL) {
        entityGroupAppend(&task->entities, &chara->entity);
    }
    task->chara->interruptible = 1;
}

/* Calls the empty func_80073208, then GuideLogoTask_resetText, which resets the typing (typeAll to textDone). */
void GuideLogoTask_startText(GuideLogoTask *task) {
    func_80073208();
    GuideLogoTask_resetText(task);
}

/* A frame of the guide: draws the blinking mark, counts typeDelay up to 0x21 and then runs
 * GuideLogoTask_typeText, then runs GuideLogoTask_drawBonusGamePicture and GuideLogoTask_drawTextWindow. */
void GuideLogoTask_drawExplanation(GuideLogoTask *task) {
    GuideLogoTask_drawPageMark(task);
    if (task->typeDelay > 0x20) {
        GuideLogoTask_typeText(task);
    } else {
        task->typeDelay++;
    }
    GuideLogoTask_drawBonusGamePicture(task);
    GuideLogoTask_drawTextWindow(task);
}

/* An empty function that guideLogoTaskInit calls with the task. */
void func_80072560(GuideLogoTask *task) {
}

/* the guide's pictures in /title/guide.tim */
static const TitleImage GUIDE_IMAGES[] = {
    TITLE_IMAGE(0x6, 0, 0, 384, 255, 320, 240),
    TITLE_IMAGE(0x16, 160, 0, 384, 509, 80, 64),
    TITLE_IMAGE(0x17, 0, 0, 448, 511, 96, 16),
    TITLE_IMAGE(0x18, 0, 0, 512, 511, 128, 80),
    TITLE_IMAGE(0x8, 0, 0, 512, 255, 240, 32),
    TITLE_IMAGE(0x8, 0, 32, 512, 254, 240, 32),
    TITLE_IMAGE(0x8, 0, 64, 512, 253, 240, 32),
    TITLE_IMAGE(0x18, 128, 0, 512, 510, 16, 16),
    TITLE_IMAGE(0x16, 0, 0, 384, 511, 80, 64),
    TITLE_IMAGE(0x16, 80, 0, 384, 510, 80, 64),
    TITLE_IMAGE(0x16, 160, 0, 384, 509, 80, 64),
    TITLE_IMAGE(0x18, 144, 0, 512, 509, 16, 16),
    TITLE_IMAGE(0x18, 160, 0, 512, 508, 16, 16),
    TITLE_IMAGE(0x16, 0, 64, 384, 508, 16, 64),
    TITLE_IMAGE(0x8, 0, 96, 512, 252, 192, 16),
};

/* Draws the guide logo screen: guideDrawSideStrips's strips at the frame count, picture 4 + bonusGame (the
 * game's title) and picture 14 of GUIDE_IMAGES, then the 0x140 x 0xF0 picture at (0, 0) of texture pages 6
 * and 7 (RankingTask_draw's shape). */
void GuideLogoTask_drawScreen(GuideLogoTask *task) {
    u_long *ot = task->camera.ot.head;
    const TitleImage *pictures;
    SPRT *sprt;
    DR_TPAGE *tpage;

    guideDrawSideStrips(ot, task->frame);
    /* The match depends on the table in a local, set after the first call (it then keeps s1). */
    pictures = GUIDE_IMAGES;
    sprt = (SPRT *)guideDrawImage(ot, 0x2F, 0xD, &pictures[(u16)(task->bonusGame + 4)]);
    setRGB0(sprt, 0x80, 0x80, 0x80);
    sprt = (SPRT *)guideDrawImage(ot, 0x46, 0xD1, &pictures[14]);
    setRGB0(sprt, 0x80, 0x80, 0x80);
    tpage = allocDrTpage(6);
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setUV0(sprt, 0, 0);
    setXY0(sprt, 0, 0);
    setWH(sprt, 0x100, 0xF0);
    sprt->clut = getClut(0x180, 0xFF);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    tpage = allocDrTpage(7);
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setUV0(sprt, 0, 0);
    setXY0(sprt, 0x100, 0);
    setWH(sprt, 0x40, 0xF0);
    sprt->clut = getClut(0x180, 0xFF);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
}

/* An empty function that nothing calls. */
void func_800726E4(void) {
}

/* Draws the bonus game's picture in its frame: the 0x6C by 0x4F frame at (0x9E, 0x30) of texture page 0x18 (clut
 * at (0x200, 0x1FF)), then the 0x50 by 0x40 picture of bonusGame at (0xAA, 0x36) of page 0x16, from its texel
 * column (u 0, 0x50 or 0xA0) and with its clut. */
void GuideLogoTask_drawBonusGamePicture(GuideLogoTask *task) {
    DVECTOR uvs[3] = { { 0, 0 }, { 0x50, 0 }, { 0xA0, 0 } }; /* each picture's (u, v) */
    DVECTOR cluts[3] = { { 0x180, 0x1FF }, { 0x180, 0x1FE }, { 0x180, 0x1FD } }; /* its clut's (x, y) */
    u_long *ot = task->camera.ot.slots;
    DR_TPAGE *tpage;
    SPRT *sprt;

    tpage = allocDrTpage(0x18);
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    setUV0(sprt, 0, 0);
    setXY0(sprt, 0x9E, 0x30);
    setWH(sprt, 0x6C, 0x4F);
    sprt->clut = getClut(0x200, 0x1FF);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
    tpage = allocDrTpage(0x16);
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    sprt->u0 = uvs[task->bonusGame].vx;
    sprt->v0 = uvs[task->bonusGame].vy;
    setXY0(sprt, 0xAA, 0x36);
    setWH(sprt, 0x50, 0x40);
    sprt->clut = getClut(cluts[task->bonusGame].vx, cluts[task->bonusGame].vy);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
}

/* An empty function that nothing calls. */
void func_800728D0(void) {
}

/* One corner of the text window: its position and the direction its corner piece faces. */
typedef struct GuideWindowCorner {
    s16 x;
    s16 y;
    s16 dx;
    s16 dy;
} GuideWindowCorner;

typedef struct GuideWindowCorners {
    GuideWindowCorner corner[4];
} GuideWindowCorners;

/* The four corners in order, top left, bottom left, top right, bottom right. */
extern const GuideWindowCorners GUIDE_WINDOW_CORNERS = {
    {
        { 0x19, 0x80, -1, -1 },
        { 0x19, 0xC4, -1, 1 },
        { 0x11E, 0x80, 1, -1 },
        { 0x11E, 0xC4, 1, 1 },
    },
};

/* The original leaves eight bytes at sp+0x48 between the saved ot/mode and the x/y pointers. The empty
 * barrier keeps that slot in the spill area. Its output is never read. */
#define guide_keepFrameSlot(slot) __asm__ volatile("" : "=X"(slot))

/* Opens the text window as typeDelay counts up. The corners move four pixels across and one vertically each
 * frame. The four textured edges surround a semi-transparent tile behind the text.
 * The match depends on reading typeDelay before allocDrMode, taking the difference after it and keeping the
 * unused slot after mode. */
void GuideLogoTask_drawTextWindow(GuideLogoTask *task) {
    GuideWindowCorners corners = GUIDE_WINDOW_CORNERS;
    s16 x[4];
    s16 y[4];
    u_long *ot = task->camera.ot.slots;
    s32 delay = task->typeDelay;
    DR_MODE *mode = allocDrMode(0x18, NULL);
    s64 unused; /* unused, but it is in the original stack frame */
    s32 closed = 0x20 - delay;
    s32 i;

    for (i = 0; i < 4; i++) {
        SPRT *sprt;

        /* typeDelay stops at 0x21. Shift as unsigned for the last step, when closed is -1. */
        x[i] = corners.corner[i].x - corners.corner[i].dx * (s32)((u32)closed << 2);
        y[i] = corners.corner[i].y - corners.corner[i].dy * closed;
        sprt = allocSprt();
        setRGB0(sprt, 0x80, 0x80, 0x80);
        setUV0(sprt, 0x80, 0);
        setXY0(sprt, x[i], y[i]);
        setWH(sprt, 8, 8);
        sprt->clut = getClut(0x200, 0x1FE);
        AddPrim(ot, sprt);
    }
    AddPrim(ot, mode);

    for (i = 0; i < 2; i++) {
        POLY_FT4 *poly = allocPolyFT4();

        setXY4(poly, x[i], y[i] + 2, x[i + 2], y[i] + 2, x[i], y[i] + 6, x[i + 2], y[i] + 6);
        setUV4(poly, 0xA0, 0, 0xAF, 0, 0xA0, 4, 0xAF, 4);
        setRGB0(poly, 0x80, 0x80, 0x80);
        poly->tpage = 0x18;
        poly->clut = getClut(0x200, 0x1FC);
        AddPrim(ot, poly);

        poly = allocPolyFT4();
        setXY4(poly, x[i * 2] + 2, y[i * 2], x[i * 2] + 6, y[i * 2], x[i * 2] + 2, y[i * 2 + 1], x[i * 2] + 6,
               y[i * 2 + 1]);
        setUV4(poly, 0x90, 0, 0x94, 0, 0x90, 0xF, 0x94, 0xF);
        setRGB0(poly, 0x80, 0x80, 0x80);
        poly->tpage = 0x18;
        poly->clut = getClut(0x200, 0x1FD);
        AddPrim(ot, poly);
    }
    {
        TILE *tile;

        mode = allocDrMode(0x45, NULL);
        tile = allocTile();
        setRGB0(tile, 0x80, 0x80, 0x80);
        setSemiTrans(tile, 1);
        setXY0(tile, x[0] + 6, y[0] + 4);
        setWH(tile, x[2] - x[0], y[1] - y[0]);
        AddPrim(ot, tile);
        AddPrim(ot, mode);
    }
    guide_keepFrameSlot(unused);
}

#undef guide_keepFrameSlot

/* Resets the typing to the first page of the bonus game's text (GUIDE_TEXTS). */
void GuideLogoTask_resetText(GuideLogoTask *task) {
    u8 *value;

    task->typeAll = 0;
    task->typed = 0;
    task->nextPageCount = 0;
    task->pageCount = 0;
    value = GUIDE_TEXTS[task->bonusGame];
    task->pageFull = 0;
    task->textDone = 0;
    task->nextPageText = value;
    task->pageText = value;
}

/* A TextPrinter's virtual putChar, inlined as the game has it (the virtual table read from the stack). */
#define TEXT_PUT_CHAR(printer, x, y, code) \
    (printer).vtable->putChar.func((u8 *)&(printer) + (printer).vtable->putChar.delta, x, y, code)

/* Types out the guide's text (GUIDE_TEXTS by bonusGame) a character more each frame, four lines of 16 columns
 * a page, from (0x20, 0x86); the confirm button turns a full page. Tags: "<cN>" sets one of five colours,
 * "<i" and two more characters skip a column, "<vN>" plays voice N once (and the host's TITLE_CHARA_TALK).
 * The match depends on three forms: each colour case calls setColor itself, with its text++ after the call
 * (cross-jumping merges the calls' tails and leaves the virtual table read in each case); `c - '0'` switched
 * on, not stored (one register for the character and the index); the printer declared after the strlen (g++
 * then keeps its address for the destructor in $s4 across the loop). */
void GuideLogoTask_typeText(GuideLogoTask *task) {
    s32 x = 0x20;
    s32 y = 0x86;
    s32 column = 0;
    s32 line;
#if !VERSION_JP
    s32 narrow; /* characters printed on the line, each half a column wide */
#endif
    s32 length;
    s32 count;
    u8 *text;
    u32 c;
    u32 voice;
    u_long *ot = task->camera.ot.slots;
    PadManager *pads = PAD_MANAGER_INSTANCE;

    length = strlen((char *)GUIDE_TEXTS[task->bonusGame]); /* the SDK's string functions take char */
    TextPrinter printer(ot);
#if VERSION_JP
    printer.setShadow(1);
    printer.setShadowColor(0x404040);
#endif
    line = 0;
#if !VERSION_JP
    narrow = 0;
#endif
    if (task->pageFull == 0) {
        task->typed++;
        if (task->typed > length) {
#if VERSION_JP
            task->typed = length >> 1;
#else
            task->typed = length;
#endif
        }
    }
    if ((padManagerGetPressed(pads, -1) & PAD_CONFIRM) && task->pageFull != 0) {
        task->pageFull = 0;
        task->typeAll = 0;
        task->pageCount = task->nextPageCount;
        task->pageText = task->nextPageText;
    }
    count = task->pageCount;
    text = task->pageText;
    for (;;) {
        c = *text++;
        if (c == 0) {
            task->textDone = 1;
            break;
        }
        if (task->typeAll == 0) {
            if (count >= task->typed) {
                break;
            }
        } else if (task->pageFull != 0) {
            break;
        }
        switch (c) {
        case '\n':
            x = 0x20;
            y += 0x10;
            count++;
            column = 0;
#if !VERSION_JP
            narrow = 0;
#endif
            line++;
            break;
        case '\t':
            x += 0x40;
            column += 4;
            count++;
            break;
        case '<':
            c = *text++;
            switch (c) {
            case 'c':
                c = *text++;
                switch (c - '0') {
                case 0:
                    TEXT_SET_COLOR(printer, 0x404080);
                    text++;
                    break;
                case 1:
                    TEXT_SET_COLOR(printer, 0x408040);
                    text++;
                    break;
                case 2:
                    TEXT_SET_COLOR(printer, 0x804040);
                    text++;
                    break;
                case 3:
                    TEXT_SET_COLOR(printer, 0x408080);
                    text++;
                    break;
                default:
                    TEXT_SET_COLOR(printer, 0x808080);
                    break;
                }
                break;
            case 'i':
                x += 0x10;
                column++;
                text += 2;
                break;
            case 'v':
                c = *text++;
                voice = c - '0';
                if (!(task->playedVoices & (1 << voice))) {
                    if (task->sound != 0) {
                        stopSound(task->sound);
                    }
                    switch (voice) {
                    case 0:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x2F, 0);
                        break;
                    case 1:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x30, 0);
                        break;
                    case 2:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x32, 0);
                        break;
                    case 3:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x33, 0);
                        break;
                    case 4:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x34, 0);
                        break;
                    case 5:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x35, 0);
                        break;
                    case 6:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x36, 0);
                        break;
                    case 7:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x37, 0);
                        break;
                    case 8:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x38, 0);
                        break;
                    case 9:
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x39, 0);
                        break;
                    case 'a' - '0':
                        task->sound = soundControlPlaySound(&SOUND_CONTROL, 0x3E, 0);
                        break;
                    }
                    TitleChara_setVoice(task->chara, task->sound);
                    TitleChara_setAction(task->chara, TITLE_CHARA_TALK);
                    task->playedVoices |= 1 << voice;
                }
                text++;
                break;
            }
            break;
        default:
            if (IS_SJIS_LEAD(c)) {
                c = (c << 8) | *text++;
            }
            printer.x = x;
            printer.y = y;
            TEXT_PUT_CHAR(printer, x, y, c);
#if VERSION_JP
            x += 0x10;
            count++;
            column++;
#else
            x += 8;
            count++;
            column++;
            narrow++;
#endif
            break;
        }
#if VERSION_JP
        if (column >= 0x10) {
#else
        if (column > (narrow + 0x22) / 2 - 1) {
#endif
            x = 0x20;
            y += 0x10;
            line++;
            column = 0;
#if !VERSION_JP
            narrow = 0;
#endif
        }
        if (line >= 4) {
            x = 0x20;
            y = 0x86;
            task->pageFull = 1;
            task->typed = count;
            task->nextPageCount = count;
            task->nextPageText = text;
            task->typeAll = 0;
        }
    }
}

/* An empty function that nothing calls. */
void func_80073200(void) {
}

/* An empty function that GuideLogoTask_startText calls. */
void func_80073208(void) {
}

/* While pageFull is set, draws a 16 by 16 mark at (0x110, 0xB4) of texture page 0x17 that blinks every 8 frames
 * (u 0x40 and 0x50). The match depends on the blink phase kept in a local: the test is then a computed
 * truth value (srl, xori, andi), not a branch on the bit. */
void GuideLogoTask_drawPageMark(GuideLogoTask *task) {
    u_long *ot = task->camera.ot.slots;
    DR_TPAGE *tpage;
    SPRT *sprt;
    s32 firstFrame;

    if (task->pageFull == 0) {
        return;
    }
    tpage = allocDrTpage(0x17);
    sprt = allocSprt();
    setRGB0(sprt, 0x80, 0x80, 0x80);
    firstFrame = (task->frame & 8) == 0;
    if (firstFrame) {
        setUV0(sprt, 0x40, 0);
    } else {
        setUV0(sprt, 0x50, 0);
    }
    setXY0(sprt, 0x110, 0xB4);
    setWH(sprt, 0x10, 0x10);
    sprt->clut = getClut(0x1C0, 0x1FE);
    AddPrim(ot, sprt);
    AddPrim(ot, tpage);
}

/* Clears leaving, leaveFrame and typeDelay. */
void GuideLogoTask_clearLeaving(GuideLogoTask *task) {
    task->leaving = 0;
    task->leaveFrame = 0;
    task->typeDelay = 0;
}

/* While leaving: stops the sound at frame 0x20 and kills the task after frame 0x80. */
void GuideLogoTask_tickLeaving(GuideLogoTask *task) {
    if (task->leaving != 0) {
        if (task->leaveFrame == 0x20) {
            stopSound(task->sound);
        }
        if (task->leaveFrame >= 0x80) {
            taskKill(task);
        } else {
            task->leaveFrame++;
        }
    }
}

/* Update: keeps arg and runs the task's tick. */
void GuideLogoTask::update(s32 arg) {
    this->updateArg = arg;
    tick(arg);
}

