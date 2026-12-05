/* The boot logo (the task "Boot Logo", title/bootlogo.tim). */

#include "common.h"
#include <libetc.h>
#include "engine/cd/file_load.h"
#include "engine/gfx/display.h"
#include "engine/gfx/ordering_table.h"
#include "engine/gfx/prim/alloc_sprt.h"
#include "engine/pad/pad.h"
#include "engine/system/memory.h"
#include "engine/task/task.h"
#include "overlay.h"
#include "title/title_classes.h"

/* A key of the boot logo's fade in: the frames it takes to reach it from the previous key, and the two
 * values it brings the logo to. drawBootLogo draws with the first, the brightness; nothing draws the second,
 * which only the last key raises (to 0x80, as the logo fades to 0). */
typedef struct BootLogoKey {
    /* 0x0 */ s16 frames;
    /* 0x2 */ u8 level;
    /* 0x3 */ u8 unk3;
} BootLogoKey;

/* A sprite of the boot logo's texture: its place and size on screen, and where its pixels and CLUT are in VRAM. */
typedef struct BootLogoSprite {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 w;
    /* 0x6 */ s16 h;
    /* 0x8 */ u8 u;
    /* 0x9 */ u8 v;
    /* 0xA */ u16 clutX;
    /* 0xC */ u16 clutY;
} BootLogoSprite;

extern const BootLogoSprite BOOT_LOGO_SPRITES[];

/* The boot logo's task (virtual table BOOT_LOGO_TASK_VTABLE), a TickTask. */
typedef struct BootLogoTask {
    /* 0x00 */ Task task;
    /* 0x20 */ s32 updateArg;
    /* 0x24 */ s32 state; /* BOOT_LOGO_STATE_* */
    /* 0x28 */ s32 key;   /* the key being faded from */
    /* 0x2C */ s32 frame; /* in the state, or the key */
    /* 0x30 */ union {
        struct {
            s16 level;
            s16 unk32;
        } values; /* where the fade out starts from, then goes down to 0 */
        s32 both; /* both values at once: 0 once both reached 0 */
    } fade;
} BootLogoTask;

/* BootLogoTask.state */
#define BOOT_LOGO_STATE_KEYS 0     /* fading through the keys */
#define BOOT_LOGO_STATE_FADE_OUT 1
#define BOOT_LOGO_STATE_WAIT_END 2

#define BOOT_LOGO_TASK_PRIORITY 0x2000

extern const TickTaskVtableData BOOT_LOGO_TASK_VTABLE;

/* the buttons that skip the boot logo: Start, circle and cross in Japan, Start and any of the four in the
 * US */
#if VERSION_JP
#define BOOT_LOGO_SKIP (PADstart | PADRright | PADRdown)
#else
#define BOOT_LOGO_SKIP (PADstart | PADRup | PADRright | PADRdown | PADRleft)
#endif

/* the keys of the fade in, the last one at index 3 */
extern const BootLogoKey BOOT_LOGO_KEYS[];

void drawBootLogo(u_long *ot, s32 index, u8 level);

/* Constructs the boot logo task in memory (context unused): the fade in starts at the first key, the display
 * goes to 640 by 480, vsync mode 0 and black, and title/bootlogo.tim is uploaded to VRAM. */
struct Task *bootLogoTaskInit(void *memory, struct SystemContext *context) {
    BootLogoTask *this = memory;
    Display *display;
    u32 *tims;

    taskInit(&this->task, BOOT_LOGO_TASK_PRIORITY, "Boot Logo");
    this->task.vtable = &BOOT_LOGO_TASK_VTABLE.entries.task;
    this->state = BOOT_LOGO_STATE_KEYS;
    this->key = 0;
    this->frame = 0;
    this->fade.values.level = 0;
    this->fade.values.unk32 = 0;
    display = CURRENT_DISPLAY;
    displaySetSize(display, 640, 480);
    displayClear(display);
    displaySetVsyncMode(display, 0);
    displaySetClearColor(display, 0, 0, 0);
    displayWaitFrame(display);
    tims = loadFile("title/bootlogo.tim");
    uploadTims(tims);
    mainHeapFree(tims);
    return &this->task;
}

/* The boot logo's frame: fades the logo through the keys (a skip button starts the fade out from where it
 * is), fades it out by 8 a frame, then ends the task 4 frames later. Draws the logo at its level until then.
 * The match depends on state 2 being a case of its own (three cases make GCC test 1 first, then < 2) and on
 * one variable for each value of the fade out. */
void BootLogoTask_tick(BootLogoTask *this) {
    PadManager *pads = PAD_MANAGER_INSTANCE;
    u_long *ot;
    u8 level;
    u8 unk3;

    switch (this->state) {
    case BOOT_LOGO_STATE_KEYS: {
        const BootLogoKey *from = &BOOT_LOGO_KEYS[this->key];
        const BootLogoKey *to = &BOOT_LOGO_KEYS[this->key + 1];

        level = from->level + (to->level - from->level) * this->frame / to->frames;
        unk3 = from->unk3 + (to->unk3 - from->unk3) * this->frame / to->frames;
        if (++this->frame >= to->frames) {
            this->key++;
            this->frame = 0;
            if (this->key >= 3) {
                this->state = BOOT_LOGO_STATE_WAIT_END;
                break;
            }
        }
        if (padManagerGetPressed(pads, -1) & BOOT_LOGO_SKIP) {
            this->fade.values.level = level;
            this->fade.values.unk32 = unk3;
            this->state++;
        }
        break;
    }
    case BOOT_LOGO_STATE_FADE_OUT: {
        s32 levelLeft;
        s32 unk32Left;

        level = this->fade.values.level;
        levelLeft = this->fade.values.level - 8;
        if (levelLeft < 0) {
            levelLeft = 0;
        }
        this->fade.values.level = levelLeft;
        unk32Left = this->fade.values.unk32 - 8;
        if (unk32Left < 0) {
            unk32Left = 0;
        }
        this->fade.values.unk32 = unk32Left;
        if (this->fade.both == 0) {
            this->frame = 0;
            this->state = BOOT_LOGO_STATE_WAIT_END;
        }
        break;
    }
    case BOOT_LOGO_STATE_WAIT_END:
    default:
        if (++this->frame >= 4) {
            taskKill(&this->task);
        }
        return;
    }
    ot = FRAME_OT.firstDrawn;
    drawBootLogo(ot, 0, level);
    AddPrim(ot, allocDrTpage(0x2A));
}

/* Draws the image index of BOOT_LOGO_SPRITES to the ordering table ot with the given brightness level (semi-trans
 * unless level is 128). */
void drawBootLogo(u_long *ot, s32 index, u8 level) {
    const BootLogoSprite *sprite;
    s16 x, y, w, h;
    u8 u, v;
    u16 clutX, clutY;
    SPRT *sprt;
    s32 offset;

    if (level == 0) {
        return;
    }

    sprite = BOOT_LOGO_SPRITES;
    offset = (s32)sprite;
    offset += index * sizeof(BootLogoSprite);
    sprite = (const BootLogoSprite *)offset;

    x = sprite->x;
    y = sprite->y;
    w = sprite->w;
    h = sprite->h;
    u = sprite->u;
    v = sprite->v;
    clutX = sprite->clutX;
    clutY = sprite->clutY;

    sprt = allocSprt();
    sprt->r0 = level;
    sprt->g0 = level;
    sprt->b0 = level;
    sprt->x0 = x;
    sprt->y0 = y;
    sprt->w = w;
    sprt->u0 = u;
    sprt->v0 = v;
    sprt->clut = getClut(clutX, clutY);
    sprt->h = h;
    SetSemiTrans(sprt, level != 128);
    AddPrim(ot, sprt);
}

/* The destructor of bootLogoTaskInit's task (virtual table BOOT_LOGO_TASK_VTABLE): Task's. */
void BootLogoTask_destroy(Task *this, s32 flags) {
    taskDestroy(this, flags);
}

/* Update: keeps arg and runs the task's tick. */
void BootLogoTask_update(TickTask *this, s32 arg) {
    this->updateArg = arg;
    this->vtable->tick.func((u8 *)this + this->vtable->tick.delta, arg);
}

const TickTaskVtableData BOOT_LOGO_TASK_VTABLE VTABLE_ALIGN = {
    {
        {
            VTABLE_START(0),
            { 0, 0, BootLogoTask_destroy },
            { 0, 0, BootLogoTask_update },
            { 0, 0, taskSurvives },
        },
        { 0, 0, BootLogoTask_tick },
    },
    VTABLE_END,
};

const BootLogoSprite BOOT_LOGO_SPRITES[] = {
    { 0xE8, 0x98, 0xB0, 0xB0, 0, 0, 0x280, 0xFF },
};

const BootLogoKey BOOT_LOGO_KEYS[] = {
    { 0, 0, 0 },
    { 0x3C, 0x80, 0 },
    { 0xB4, 0x80, 0 },
    { 0x3C, 0, 0x80 },
};
