/* Course content, read from data files.
 *
 * A unit is one tab-separated file: a header row naming the language of each
 * column, then title, level, word and sentence rows. Built-in units are in
 * romfs:/units, a user's own sets in sdmc:/3ds/Miilingo/sets. A unit belongs
 * to every course whose two languages both have a column in it.
 *
 * At start only a small index of every unit is kept. The text of a unit is
 * read when one of its lessons starts.
 */
#ifndef CONTENT_H
#define CONTENT_H

#include <3ds.h>
#include <stdbool.h>

#include "lang.h"

#define MAX_WORDS 40            /* word rows read per unit; also fixed by the save file */
#define MAX_SENTS 20            /* sentence rows read per unit */
#define MIN_WORDS 4             /* a unit needs this many words for a course */
#define WORDS_PER_LESSON 5

typedef struct {
    char path[160];
    u32 id;                         /* from the file name; progress is saved under it */
    bool custom;                    /* a user's own set from the SD card */
    char title[APP_LANGS][48];
    char level[8];                  /* "A1", "A2", ... from the level row; empty when there is none */
    u8 nwords, nsents;              /* rows in the file */
    u16 wmask[MAX_WORDS];           /* languages each word row has a text for */
    u16 smask[MAX_SENTS];
} UnitInfo;

extern UnitInfo *g_units;
extern int g_unit_count;

/* Builds the index. Needs lang_init() first. */
void content_init(void);

/* Words and sentences a unit has in both languages of a course. They are
   numbered in this order in UnitData. */
int content_words(const UnitInfo *u, int base, int target);
int content_sents(const UnitInfo *u, int base, int target);
/* Lessons that teach new words in a unit of n words. */
int content_chunks(int nwords);
/* All lessons of a unit for one course: the teaching lessons and a review.
   0 when the unit does not have enough words in both languages. */
int content_lessons(const UnitInfo *u, int base, int target);

/* The text of a unit for one course: [0] is the app language, [1] the
   language being learnt. */
typedef struct {
    char *buf;
    int nwords, nsents;
    const char *word[MAX_WORDS][2];
    const char *sent[MAX_SENTS][2];
} UnitData;

bool content_load(const UnitInfo *u, int base, int target, UnitData *out);
void content_free(UnitData *d);

#endif
