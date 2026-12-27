#include "common.h"
#include "engine/sound/sound_control.h"
#include "engine/cd/file_load.h"
#include "engine/cd/read.h"
#include "engine/cd/xa_player.h"
#include "engine/lib/list.h"
#include "engine/math/lerp.h"
#include "engine/sound/sound.h"
#include "engine/sound/sound_effect.h"
#include "engine/sound/voice_pause.h"
#include "engine/system/memory.h"
#include "engine/task/task.h"
#include "libsnd.h"
#include "memory.h"
#include "stdio.h"
#include "psyq.h"
#include "vtable.h"
#include "overlay.h"

/* the name of the sound task */
char D_80010058[16] __attribute__((section(".rodata"))) = "Sound Control";
/* the sound definitions; the zeros that fill it out include the empty string
 * that follows it in the game */
char D_80010068[24] __attribute__((section(".rodata"))) = "/sound/digimon.sdf";

/* The strings below are small data: declared without their sizes first, so
 * that this file addresses them absolutely, as the original does. */

/* soundFileLoad's path format and the directory of the sound files */
extern char D_8006416C[];
char D_8006416C[8] = "%s/%s%s";
extern char D_80064174[];
char D_80064174[8] = "/sound";
/* the extensions of a sequence, and of a VAB's header and samples */
extern char D_8006417C[];
char D_8006417C[8] = ".sep";
extern char D_80064184[];
char D_80064184[4] = ".vh";
extern char D_80064188[];
char D_80064188[4] = ".vb";
/* the XA tracks' file */
extern char D_8006418C[];
char D_8006418C[8] = "/a.xap";

/* Builds a SoundFile with nothing loaded. */
SoundFile *soundFileInit(SoundFile *this, s32 id) {
    this->link.next = &this->link;
    this->link.prev = &this->link;
    this->vtable = &SOUND_FILE_VTABLE.entries;
    this->id = id;
    this->data = NULL;
    this->resident = 0;
    return this;
}

/* Destroys a SoundFile: frees its data and takes it out of its list. */
void soundFileDestroy(SoundFile *this, s32 flags) {
    this->vtable = &SOUND_FILE_VTABLE.entries;
    mainHeapFree(this->data);
    this->link.next->prev = this->link.prev;
    this->link.prev->next = this->link.next;
    this->link.next = &this->link;
    this->link.prev = &this->link;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Keeps the file loaded for good. */
void soundFileSetResident(SoundFile *this) {
    this->resident = 1;
}

/* Loads /sound/<name><ext> into this, through its setData. */
void soundFileLoad(SoundFile *this, char *name, char *ext) {
    char path[128];
    s32 size;
    void *buffer;

    sprintf(path, D_8006416C, D_80064174, name, ext);
    size = getFileSize(path);
    buffer = mainHeapAllocLargest(size);
    turnXaOff();
    setCdfsDone(finishSoundFileRead);
    /* the read hands the file to finishSoundFileRead as its user word */
    setCdfsUser((s32)this);
    queueFileLoad(buffer, path, 0, size);
    setCdfsDone(NULL);
    setCdfsUser(0);
}

/* The end of a sound file's read: inflates the data when it is compressed,
 * or else copies it out of the read buffer, frees the buffer and hands the
 * data to the file's setData. */
void finishSoundFileRead(void *data, u32 size, char *name, s32 user) {
    /* soundFileLoad passed the file as the read's user word */
    SoundFile *file = (SoundFile *)user;
    void *inflated;
    void *copy;

    if (isFileCompressed(data)) {
        inflated = decompressFile(data);
        mainHeapFree(data);
        file->vtable->setData.func((u8 *)file + file->vtable->setData.delta, inflated);
        return;
    }
    copy = mainHeapAllocBest(size);
    memcpy(copy, data, size);
    mainHeapFree(data);
    file->vtable->setData.func((u8 *)file + file->vtable->setData.delta, copy);
}

/* Builds the SoundFile of sequence id and loads it. */
SoundFile *soundFileInitSep(SoundFile *this, s32 id) {
    soundFileInit(this, id);
    this->vtable = &SEP_FILE_VTABLE.entries;
    soundFileLoad(this, getSepName(id & 0xFFFF), D_8006417C);
    return this;
}

/* Destroys the SoundFile of a sequence: closes the sequence first. */
void soundFileDestroySep(SoundFile *this, s32 flags) {
    this->vtable = &SEP_FILE_VTABLE.entries;
    closeSep(this->id);
    soundFileDestroy(this, flags);
}

/* Opens the sequence just loaded. */
void soundFileSetSepData(SoundFile *this, void *data) {
    /* the sound ids are 16 bits */
    openSep((u16)this->id, data);
    this->data = data;
}

/* Builds the SoundFile of VAB id and loads its header and samples. */
SoundFile *soundFileInitVab(SoundFile *this, s32 id) {
    char *name;

    soundFileInit(this, id);
    this->vtable = &VAB_FILE_VTABLE.entries;
    name = getVabName(id & 0xFFFF);
    soundFileLoad(this, name, D_80064184);
    soundFileLoad(this, name, D_80064188);
    return this;
}

/* Destroys the SoundFile of a VAB: closes the VAB first. */
void soundFileDestroyVab(SoundFile *this, s32 flags) {
    this->vtable = &VAB_FILE_VTABLE.entries;
    closeVab(this->id);
    soundFileDestroy(this, flags);
}

/* Opens the VAB header just loaded, or sends the samples loaded after it to
 * the sound memory. */
void soundFileSetVabData(SoundFile *this, void *data) {
    /* the sound ids are 16 bits */
    if (this->data == NULL) {
        openVabHead((u16)this->id, data);
        this->data = data;
        return;
    }
    transferVabBody((u16)this->id, data);
    mainHeapFree(data);
}

/* Makes this an empty list. */
ListNode *listInit(ListNode *this) {
    this->next = this;
    this->prev = this;
    return this;
}

/* Deletes the files of the list that are not resident. */
void soundFileListUnloadAll(ListNode *this) {
    ListNode *node = this->next;
    ListNode *next;
    SoundFile *file;

    if (this != node) {
        do {
            /* the link is the first member of the file */
            file = (SoundFile *)node;
            next = node->next;
            if (!file->resident && file != NULL) {
                file->vtable->destroy.func((u8 *)file + file->vtable->destroy.delta, DESTROY_DELETE);
            }
            node = next;
        } while (this != node);
    }
}

/* Adds node at the end of the list. */
void listPushBack(ListNode *this, ListNode *node) {
    node->next = this;
    node->prev = this->prev;
    this->prev->next = node;
    this->prev = node;
}

/* Counts the nodes of the list. */
s32 listCount(ListNode *this) {
    ListNode *node = this->next;
    s32 count = 0;

    if (this != node) {
        do {
            node = node->next;
            count++;
        } while (this != node);
    }
    return count;
}

/* Finds the file of the list with the id, or NULL. */
SoundFile *soundFileListFind(ListNode *this, s32 id) {
    ListNode *node = this->next;

    if (this != node) {
        do {
            /* the link is the first member of the file */
            if (((SoundFile *)node)->id == id) {
                return (SoundFile *)node;
            }
            node = node->next;
        } while (this != node);
    }
    return NULL;
}

/* Deletes the file of the list with the id unless it is resident. */
void soundFileListUnload(ListNode *this, s32 id) {
    SoundFile *file = soundFileListFind(this, id);

    if (file != NULL && !file->resident) {
        file->vtable->destroy.func((u8 *)file + file->vtable->destroy.delta, DESTROY_DELETE);
    }
}

/* Builds the sound task. */
SoundControl *soundControlInit(SoundControl *this) {
    /* SoundControl starts with a Task (see engine/sound/sound_control.h) */
    taskInit((Task *)this, SOUND_CONTROL_PRIORITY, D_80010058);
    this->vtable = &SOUND_CONTROL_VTABLE.entries;
    listInit(&this->vabs);
    listInit(&this->seps);
    lerpInit(&this->volume, SOUND_VOLUME_NORMAL);
    this->echoVolume = 0;
    this->pauseCount = 0;
    return this;
}

/* Starts the sound library, the sound definitions and the XA audio, and
 * loads the sound effects every scene uses for good. */
void soundControlStart(SoundControl *this) {
    u32 size = getSongMemorySize(SOUND_SEP_MAX, SOUND_SEQ_MAX);
    void *sdf;

    startSoundSystem(operatorVecNew((size >> 2) * 4), SOUND_SEP_MAX, SOUND_SEQ_MAX);
    SsSetTickMode(SS_TICKVSYNC);
    SsStart();
    setReverb(SS_REV_TYPE_STUDIO_A, 42, 42);
    SpuReserveReverbWorkArea(SPU_ON);
    sdf = loadFile(D_80010068);
    this->sdf = sdf;
    setSndDef(sdf);
    this->unk24 = 0;
    initXa();
    this->trackCount = loadXaTracks(XA_TRACKS, D_8006418C);
    setXaTracks(XA_TRACKS, this->trackCount);
    soundFileSetResident(soundControlLoadVab(this, getSoundEffectVab(15)));
}

/* Loads VAB id, making room if it has to; a negative id unloads VAB -id. */
SoundFile *soundControlLoadVab(SoundControl *this, s32 id) {
    SoundFile *file = NULL;

    if (id < 0) {
        this->pauseCount = 0;
        setSoundEffectsPaused(0);
        soundFileListUnload(&this->vabs, -id);
    } else {
        file = soundFileListFind(&this->vabs, id);
        if (file != NULL) {
            return file;
        }
        if (listCount(&this->vabs) >= SOUND_VAB_MAX) {
            soundControlUnloadVabs(this);
        }
        file = soundFileInitVab(operatorNew(sizeof(SoundFile)), id);
        listPushBack(&this->vabs, &file->link);
    }
    return file;
}

/* Loads sequence id, making room if it has to; a negative id unloads
 * sequence -id. */
SoundFile *soundControlLoadSep(SoundControl *this, s32 id) {
    SoundFile *file = NULL;

    if (id < 0) {
        soundFileListUnload(&this->seps, -id);
    } else {
        file = soundFileListFind(&this->seps, id);
        if (file != NULL) {
            return file;
        }
        if (listCount(&this->seps) >= SOUND_SEP_MAX) {
            soundControlUnloadSeps(this);
        }
        file = soundFileInitSep(operatorNew(sizeof(SoundFile)), id);
        listPushBack(&this->seps, &file->link);
    }
    return file;
}

/* Unloads the VABs that are not resident. */
void soundControlUnloadVabs(SoundControl *this) {
    this->pauseCount = 0;
    setSoundEffectsPaused(0);
    soundFileListUnloadAll(&this->vabs);
}

/* Unloads the sequences that are not resident. */
void soundControlUnloadSeps(SoundControl *this) {
    soundFileListUnloadAll(&this->seps);
}

/* The sound task's update: pauses or resumes the sound effects, runs the
 * sound system, applies the volume and plays the echo's next repeat. */
void soundControlUpdate(SoundControl *this) {
    s16 volume;
    s32 echoVolume;
    s32 frame;

    setSoundEffectsPaused(this->pauseCount != 0);
    updateSoundSystem();
    volume = lerpUpdate(&this->volume);
    SsSetSerialVol(SS_SERIAL_A, volume, volume);
    echoVolume = this->echoVolume;
    if (echoVolume > SOUND_ECHO_END) {
        frame = this->echoFrame++;
        if (frame == frame / SOUND_ECHO_INTERVAL * SOUND_ECHO_INTERVAL) {
            playSoundEffectAtVolume(this->echoEffect & 0xFFFF, echoVolume & 0xFF, echoVolume & 0xFF);
            this->echoVolume -= echoVolume >> 1;
        }
    }
}

/* Loads the song or the sound effects of id. */
void soundControlLoadSound(SoundControl *this, s32 id, s32 wait) {
    if (id & SOUND_ID_SONG) {
        soundControlLoadSong(this, id & SOUND_ID_NUMBER, wait);
        return;
    }
    soundControlLoadSoundEffect(this, id, wait);
}

/* Whether the sound files asked for are all loaded. */
s32 isSoundLoaded(void) {
    return syncCdfs(-1) == 0;
}

/* Unloads the song or the sound effects of id. */
void soundControlUnloadSound(SoundControl *this, s32 id) {
    if (id & SOUND_ID_SONG) {
        soundControlLoadSong(this, -(id & SOUND_ID_NUMBER), 1);
        return;
    }
    soundControlLoadSoundEffect(this, -id, 1);
}

/* Plays song id, or the sound effects id in the group. */
s32 soundControlPlaySound(SoundControl *this, s32 id, u8 group) {
    if (id & SOUND_ID_SONG) {
        playSong(id & SOUND_ID_NUMBER);
        return 0;
    }
    setNextSoundEffectGroup(group);
    return playSoundEffect(id);
}

/* Plays a sound effect as an echo: now, then twice more SOUND_ECHO_INTERVAL
 * frames apart, each at half the volume (soundControlUpdate plays them). */
void soundControlPlayEcho(SoundControl *this, s32 effect) {
    this->echoEffect = effect;
    this->echoVolume = SOUND_ECHO_START;
    this->echoFrame = 0;
}

/* Stops the sound effect of handle. */
void stopSound(u32 handle) {
    stopSoundEffect(handle);
}

/* Whether the sound effect of handle is still playing. */
u32 isSoundPlaying(u32 handle) {
    return (u32)~getSoundEffectVoice(handle) >> 31;
}

/* Stops every song. */
void stopSongs(void) {
    stopAllSongs();
}

/* Loads song id, its VAB and its sequence; a negative id unloads song -id. */
void soundControlLoadSong(SoundControl *this, s32 id, s32 wait) {
    s32 number = id < 0 ? -id : id;
    s32 vab;
    s32 sep;

    if (number < getSongCount()) {
        vab = getSongVab(number & 0xFFFF);
        sep = getSongSep(number & 0xFFFF);
        if (id < 0) {
            soundControlLoadSep(this, -sep);
            soundControlLoadVab(this, -vab);
            return;
        }
        soundControlLoadVab(this, vab);
        soundControlLoadSep(this, sep);
        if (wait) {
            syncCdfs(0);
        }
    }
}

/* Loads the VAB of sound effects id; a negative id unloads it. */
void soundControlLoadSoundEffect(SoundControl *this, s32 id, s32 wait) {
    s32 number = id < 0 ? -id : id;
    s32 vab;

    if (number < getSoundEffectCount()) {
        vab = getSoundEffectVab(number & 0xFFFF);
        if (id < 0) {
            soundControlLoadVab(this, -vab);
            return;
        }
        soundControlLoadVab(this, vab);
        if (wait) {
            syncCdfs(0);
        }
    }
}

/* Loads song id and plays it. */
void soundControlLoadAndPlaySong(SoundControl *this, s32 id) {
    soundControlLoadSong(this, id, 1);
    playSong(id & 0xFFFF);
}

/* Loads the sound effects id and plays them: the handle of the effect played,
 * or -1. */
s32 soundControlLoadAndPlaySoundEffect(SoundControl *this, s32 id) {
    soundControlLoadSoundEffect(this, id, 1);
    return playSoundEffect(id & 0xFFFF);
}

const SoundFileVtableData VAB_FILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        { 0, 0, soundFileSetVabData },
        { 0, 0, soundFileDestroyVab },
    },
    VTABLE_END,
};

const SoundFileVtableData SEP_FILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        { 0, 0, soundFileSetSepData },
        { 0, 0, soundFileDestroySep },
    },
    VTABLE_END,
};

const SoundFileVtableData SOUND_FILE_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        { 0, 0, func_8003DF08 },
        { 0, 0, soundFileDestroy },
    },
    VTABLE_END,
};

const SoundControlVtableData SOUND_CONTROL_VTABLE VTABLE_ALIGN = {
    {
        VTABLE_START(0),
        { 0, 0, soundControlDestroy },
        { 0, 0, soundControlUpdate },
        { 0, 0, taskSurvives },
    },
    VTABLE_END,
};

/* Seeks to an XA track, to loop it loops times once it plays (the player is
 * turned on; the music starts with soundControlResumeMusic). */
void seekMusicTrack(u32 track, s32 loops) {
    seekXaTrack(track);
    setXaLoops(loops);
}

/* Waits for the XA seek to end. */
void waitMusicSeek(void) {
    waitXaSeek();
}

/* Resumes the music at the normal volume. */
void soundControlResumeMusic(SoundControl *this) {
    soundControlFadeIn(this, 0);
    playXa();
}

/* Resumes the music at the full volume. */
void soundControlResumeMusicFull(SoundControl *this) {
    lerpStart(&this->volume, SOUND_VOLUME_FULL, 0);
    playXa();
}

/* Pauses the music. */
void pauseMusic(void) {
    pauseXa();
}

/* Stops the music. */
void stopMusic(void) {
    stopXa();
}

/* Fades the volume to the normal volume over duration frames. */
void soundControlFadeIn(SoundControl *this, s32 duration) {
    lerpStart(&this->volume, SOUND_VOLUME_NORMAL, duration);
}

/* Fades the music out over duration frames. */
void soundControlFadeOut(SoundControl *this, s32 duration) {
    lerpStart(&this->volume, 0, duration);
}

/* Fades the volume to volume, at most the normal volume, over duration frames. */
void soundControlFadeTo(SoundControl *this, s32 volume, s32 duration) {
    if (volume > SOUND_VOLUME_NORMAL) {
        volume = SOUND_VOLUME_NORMAL;
    }
    lerpStart(&this->volume, volume, duration);
}

/* Pauses the game's sound, or resumes it. */
void soundControlPause(SoundControl *this, s32 pause) {
    soundControlCountPause(this, pause);
    if (pause) {
        pauseMusic();
        soundControlPlaySound(this, SOUND_PAUSE, 0);
        return;
    }
    soundControlResumeMusic(this);
}

/* Counts the pauses: one more, or one fewer. */
void soundControlCountPause(SoundControl *this, s32 pause) {
    if (pause) {
        this->pauseCount++;
        return;
    }
    if (this->pauseCount > 0) {
        this->pauseCount--;
    }
}

/* Destroys the sound task, after emptying its lists. */
void soundControlDestroy(SoundControl *this, s32 flags) {
    ListNode *seps;
    ListNode *vabs;

    /* listRemove(&this->seps) and listRemove(&this->vabs), in the access
     * order the game's compiler used */
    seps = &this->seps;
    this->seps.next->prev = this->seps.prev;
    seps->prev->next = this->seps.next;
    this->seps.next = seps;
    this->seps.prev = seps;
    vabs = &this->vabs;
    this->vabs.next->prev = this->vabs.prev;
    vabs->prev->next = this->vabs.next;
    this->vabs.next = vabs;
    this->vabs.prev = vabs;
    /* SoundControl starts with a Task (see engine/sound/sound_control.h) */
    taskDestroy((Task *)this, flags);
}

/* The number of XA tracks. */
s32 soundControlGetTrackCount(SoundControl *this) {
    return this->trackCount;
}
