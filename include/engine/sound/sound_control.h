#ifndef DTBE_SOUND_SOUND_CONTROL_H
#define DTBE_SOUND_SOUND_CONTROL_H

/* The sound task: the VABs and sequences loaded from /sound, songs, XA music, fades. */

#include "common.h"
#include "vtable.h"
#include "engine/lib/list.h"
#include "engine/math/lerp.h"

EXTERN_C_BEGIN

/* the virtual table of SoundFile */
typedef struct SoundFileVtable {
    /* 0x00 */ VtableEntry unused;
    /* 0x08 */ VtableEntry setData; /* (SoundFile *, void *data) */
    /* 0x10 */ VtableEntry destroy; /* (SoundFile *, s32 flags) */
} SoundFileVtable;

/* a SoundFile virtual table as defined in C: the entries its objects point at, then the zero entry g++ ends a
 * virtual table with */
typedef struct SoundFileVtableData {
    /* 0x00 */ SoundFileVtable entries;
    /* 0x18 */ VtableEntry end;
} SoundFileVtableData;

/* A sound file loaded from /sound, kept in one of the lists of SoundControl:
 * a VAB (the .vh header and the .vb samples) or a .sep sequence. */
typedef struct SoundFile {
    /* 0x00 */ ListNode link;
    /* 0x08 */ s32 id;
    /* 0x0C */ void *data;
    /* 0x10 */ s32 resident; /* never unloaded to make room */
    /* 0x14 */ const SoundFileVtable *vtable;
} SoundFile;

/* the most files of each kind SoundControl keeps loaded */
#define SOUND_VAB_MAX 16
#define SOUND_SEP_MAX 8

/* the bit of a sound id that says it is a song; the rest is its number */
#define SOUND_ID_SONG 0x8000
#define SOUND_ID_NUMBER 0x7FFF

/* the TaskVtable (engine/task/task.h) of SoundControl */
typedef struct SoundControlVtable {
    /* 0x00 */ VtableEntry unused;
    /* 0x08 */ VtableEntry destroy;  /* soundControlDestroy */
    /* 0x10 */ VtableEntry update;   /* soundControlUpdate */
    /* 0x18 */ VtableEntryS32 survives; /* taskSurvives */
} SoundControlVtable;

/* SOUND_CONTROL_VTABLE as defined in C: its entries, then the zero entry g++ ends a virtual table with */
typedef struct SoundControlVtableData {
    /* 0x00 */ SoundControlVtable entries;
    /* 0x20 */ VtableEntry end;
} SoundControlVtableData;

/* The sound task: the loaded VABs and sequences and the master volume. It is
 * a Task (engine/task/task.h) whose virtual table is a SoundControlVtable, so
 * the Task's fields before the virtual table pointer are only bytes here. */
typedef struct SoundControl {
    /* 0x00 */ u8 task[0x1C]; /* the Task fields before its vtable */
    /* 0x1C */ const SoundControlVtable *vtable;
    /* 0x20 */ void *sdf; /* /sound/digimon.sdf */
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 trackCount; /* of the XA audio */
    /* 0x2C */ ListNode vabs;
    /* 0x34 */ ListNode seps;
    /* 0x3C */ Lerp volume;
    /* 0x50 */ s32 echoEffect; /* the sound effect the echo repeats */
    /* 0x54 */ s32 echoVolume; /* of its next repeat; it ends at SOUND_ECHO_END */
    /* 0x58 */ s32 echoFrame;
    /* 0x5C */ s32 pauseCount;
} SoundControl;

/* the priority of the sound task */
#define SOUND_CONTROL_PRIORITY 0x1000

/* SoundControl.volume: the full volume, and the most a fade goes to */
#define SOUND_VOLUME_FULL 0x7F
#define SOUND_VOLUME_NORMAL 0x50

/* the echo of soundControlPlayEcho: the effect plays at the start volume,
 * then again every SOUND_ECHO_INTERVAL frames at half the volume, while that
 * is above SOUND_ECHO_END */
#define SOUND_ECHO_START 127
#define SOUND_ECHO_INTERVAL 15
#define SOUND_ECHO_END 16

/* the most sequences of a SEP, which libsnd's table is sized for */
#define SOUND_SEQ_MAX 8

/* the menus' sound effects */
#define SOUND_MENU_CURSOR 0xF   /* the cursor moved */
#define SOUND_MENU_CONFIRM 0x10
#define SOUND_MENU_BACK 0x11
#define SOUND_MENU_REFUSE 0x12  /* a locked item, a wrong code */
#define SOUND_MENU_STEP 0x13    /* an option's value moved */
#define SOUND_MENU_CODE 0x15    /* a right code */
/* the sound effect of the pause */
#define SOUND_PAUSE 0x14

/* something bursting apart in the battle: the GAME OVER letters into glyph shards (hud.c), st02's boxes */
#define SOUND_BURST 0x4D

/* the virtual tables of the VAB, the .sep and the base SoundFile */
extern const struct SoundFileVtableData VAB_FILE_VTABLE;
extern const struct SoundFileVtableData SEP_FILE_VTABLE;
extern const struct SoundFileVtableData SOUND_FILE_VTABLE;
extern const struct SoundControlVtableData SOUND_CONTROL_VTABLE;

/* the game's sound task */
extern struct SoundControl SOUND_CONTROL;

SoundFile *soundFileInit(SoundFile *soundFile, s32 id);
void soundFileDestroy(SoundFile *soundFile, s32 flags);
void soundFileSetResident(SoundFile *soundFile);
void soundFileLoad(SoundFile *soundFile, char *name, char *ext);
void finishSoundFileRead(void *data, u32 size, char *name, s32 user); /* a CdfsDoneFunc */
SoundFile *soundFileInitSep(SoundFile *soundFile, s32 id);
void soundFileDestroySep(SoundFile *soundFile, s32 flags);
void soundFileSetSepData(SoundFile *soundFile, void *data);
SoundFile *soundFileInitVab(SoundFile *soundFile, s32 id);
void soundFileDestroyVab(SoundFile *soundFile, s32 flags);
void soundFileSetVabData(SoundFile *soundFile, void *data);
ListNode *listInit(ListNode *listNode);
void soundFileListUnloadAll(ListNode *list);
void listPushBack(ListNode *list, ListNode *node);
s32 listCount(ListNode *list);
SoundFile *soundFileListFind(ListNode *list, s32 id);
void soundFileListUnload(ListNode *list, s32 id);
SoundControl *soundControlInit(SoundControl *soundControl);
void soundControlStart(SoundControl *soundControl);
SoundFile *soundControlLoadVab(SoundControl *soundControl, s32 id);
SoundFile *soundControlLoadSep(SoundControl *soundControl, s32 id);
void soundControlUnloadVabs(SoundControl *soundControl);
void soundControlUnloadSeps(SoundControl *soundControl);
void soundControlUpdate(SoundControl *soundControl);
void soundControlLoadSound(SoundControl *soundControl, s32 id, s32 wait);
s32 isSoundLoaded(void);
void soundControlUnloadSound(SoundControl *soundControl, s32 id);
s32 soundControlPlaySound(SoundControl *soundControl, s32 id, u8 group);
void soundControlPlayEcho(SoundControl *soundControl, s32 effect);
void stopSound(u32 handle);
u32 isSoundPlaying(u32 handle);
void stopSongs(void);
void soundControlLoadSong(SoundControl *soundControl, s32 id, s32 wait);
void soundControlLoadSoundEffect(SoundControl *soundControl, s32 id, s32 wait);
void soundControlLoadAndPlaySong(SoundControl *soundControl, s32 id);
s32 soundControlLoadAndPlaySoundEffect(SoundControl *soundControl, s32 id);

void seekMusicTrack(u32 track, s32 loops);
void waitMusicSeek(void);
void soundControlResumeMusic(SoundControl *soundControl);
void soundControlResumeMusicFull(SoundControl *soundControl);
void pauseMusic(void);
void stopMusic(void);
void soundControlFadeIn(SoundControl *soundControl, s32 duration);
void soundControlFadeOut(SoundControl *soundControl, s32 duration);
void soundControlFadeTo(SoundControl *soundControl, s32 volume, s32 duration);
void soundControlPause(SoundControl *soundControl, s32 pause);
void soundControlCountPause(SoundControl *soundControl, s32 pause);
void soundControlDestroy(SoundControl *soundControl, s32 flags);
s32 soundControlGetTrackCount(SoundControl *soundControl);

EXTERN_C_END

#endif /* DTBE_SOUND_SOUND_CONTROL_H */
