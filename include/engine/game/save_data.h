#ifndef DTBE_GAME_SAVE_DATA_H
#define DTBE_GAME_SAVE_DATA_H

/* The save data: the options, the button slots and the progress, checked by its MD5. */

#include "common.h"
#include "engine/lib/md5.h"
#include "engine/pad/button_map.h"

EXTERN_C_BEGIN

/* One of the buttons the options let the player assign. The slots are also
 * the pad buttons the player gives them, by slot index. */
typedef struct ButtonSlot {
    /* 0x0 */ u16 button;
    /* 0x2 */ u16 padButton;    /* the pad button of slot index i: by default each slot's own */
    /* 0x4 */ u16 defaultIndex; /* the slot whose padButton it gets by default */
} ButtonSlot;

/* how many button slots the save data maps */
#define BUTTON_SLOT_COUNT 6

/* The options and progress kept on the memory card. Its MD5 tells whether it
 * changed since it was saved. */
typedef struct {
    /* 0x000 */ s32 mono; /* the sound output: mono, or stereo */
    /* 0x004 */ s32 autoSave; /* saves after the options and the runs when the progress changed */
    /* 0x008 */ s32 noTimeLimit; /* the fights' clock never runs down, but in the bonus games */
    /* 0x00C */ s32 vibration; /* the pads shake in the fights */
    /* 0x010 */ s32 level; /* of the fights (GameState.level) */
    /* 0x014 */ s16 screenX;
    /* 0x016 */ s16 screenY;
    /* 0x018 */ u32 bonusGamesUnlocked; /* ARENA_BIT of each bonus game played to a win (unlockBonusGame) */
    /* 0x01C */ u32 unlocked; /* a bit for each character that can be picked */
    /* 0x020 */ u32 cleared;  /* a bit for each character a run was won with */
    /* 0x024 */ u16 buttons[2][BUTTON_SLOT_COUNT]; /* a slot index for each slot, by player */
    /* 0x03C */ u8 records[8][0x40]; /* the ranking's records (title.bin's RankingRecord) */
    /* 0x23C */ u8 md5[MD5_DIGEST_SIZE];
} SaveData;

extern const struct ButtonSlot BUTTON_SLOTS[]; /* the slots of the button options */

void saveDataApplyOptions(SaveData *saveData);
void saveDataResetButtons(SaveData *saveData);
void saveDataApplyButtons(SaveData *saveData, ButtonMap *map0, ButtonMap *map1);
u16 saveDataGetButtonSlot(SaveData *saveData, s32 player, s32 slot);
void saveDataSetButtonSlot(SaveData *saveData, s32 player, s32 slot, s32 index);

s32 saveDataIsValid(SaveData *saveData);
void saveDataStoreMd5(SaveData *saveData);
void saveDataGetMd5(SaveData *saveData, u8 *digest);

EXTERN_C_END

#endif /* DTBE_GAME_SAVE_DATA_H */
