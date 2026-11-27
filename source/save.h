/* Progress, kept in one file on the SD card.
 *
 * Courses are stored under their two language codes and units under the id
 * from their file name, so progress survives new languages, new units and a
 * different order of either.
 */
#ifndef SAVE_H
#define SAVE_H

#include <3ds.h>
#include <stdbool.h>

#include "content.h"

typedef struct {
    u32 id;                 /* UnitInfo.id */
    u8 done;                /* lessons finished */
    u8 miss[MAX_WORDS];     /* recent mistakes per word; practice picks the highest */
    u8 pad[3];
} UnitSave;

typedef struct {
    char base[8], target[8];    /* language codes */
    u32 xp;
    UnitSave *units;
    int n, cap;
} CourseSave;

typedef struct {
    u8 app;                 /* app language, below APP_LANGS */
    bool voice;             /* the parrot reads words and sentences aloud */
    bool typing;            /* lessons have exercises that are typed */
    int target;             /* language being learnt, an index into g_langs */
    u32 streak;
    u32 last_day;           /* day number of the last finished lesson */
} SaveState;

extern SaveState g_save;

/* Loads the save file. Needs lang_init() first. Returns false when there is
   none yet and defaults were set. */
bool save_load(void);
void save_write(void);

/* The course from the app language to g_save.target; made on first use. The
   pointer is only good until another course is made. */
CourseSave *save_course(void);
/* XP of the course from the app language to a target; 0 when not started. */
u32 save_xp(int target);
/* A unit of the current course, or NULL when it has no progress yet and
   create is false. The pointer is only good until another unit is made. */
UnitSave *save_unit(u32 id, bool create);
/* Lessons finished in a unit of the current course. */
int save_done(u32 id);

/* The streak as it counts today: 0 once a day has been missed. */
u32 save_streak(void);
/* Records that a lesson was finished today. */
void save_mark_day(void);

#endif
