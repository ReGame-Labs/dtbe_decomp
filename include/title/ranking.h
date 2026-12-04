#ifndef DTBE_TITLE_RANKING_H
#define DTBE_TITLE_RANKING_H

/* The ranking's task and its lines (title/ranking.cpp, C++ only). */

/* RankingTask's virtual table stays in the overlay's assembly (.rodata), so ranking.cpp writes it out nowhere. */
#pragma interface

#include "common.h"
#include "engine/task/task.h"
#include "title/title_classes.h"

/* One line of the ranking: a record's rank, name and score as RankingTask_initLines prints them. */
typedef struct RankingLine {
    /* 0x00 */ s16 x;         /* slides in to 16 (even lines) or 32 (odd ones) */
    /* 0x02 */ s16 character; /* the record's, whose face RankingTask_drawFace draws */
    /* 0x04 */ u8 text[0x50]; /* STR_RANKING_LINE_FORMAT, its digits full-width */
} RankingLine; /* size 0x54 */

/* The ranking's task (0x474 bytes as the sequencer allocates it), which tick runs: it shows the records' lines
 * one by one and fades out at frame 0x1CC. Its update keeps the argument and calls tick, as the other TickTasks
 * of the overlay. */
class RankingTask : public Task {
public:
    /* 0x020 */ s32 updateArg; /* the argument of the last update */
    /* 0x024 */ RankingTable records;
    /* 0x038 */ NameEntry entry;
    /* 0x108 */ s32 enterName;  /* the constructor's last argument (not in the demo): opens the name entry */
    /* 0x10C */ s32 frame;
    /* 0x110 */ s32 shownLines; /* the lines drawn: one more every 16 frames, up to 7 */
    /* 0x114 */ RankingLine lines[8];
    /* 0x3B4 */ u8 unk3B4[0x474 - 0x3B4];

    RankingTask(struct SystemContext *context, s32 enterName) __asm__("rankingTaskInit");
    ~RankingTask();
    void update(s32 arg) __asm__("RankingTask_update");
    /* the frame: the name entry, or the ranking and its fade out */
    virtual void tick(s32 arg) __asm__("RankingTask_tick");
}; /* size 0x474 */

#endif /* DTBE_TITLE_RANKING_H */
