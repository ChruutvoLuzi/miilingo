/* One lesson: a queue of exercises built from a unit, or from all the units
   the learner has got through so far. */
#ifndef LESSON_H
#define LESSON_H

#include <stdbool.h>

typedef enum { LESSON_RUNNING, LESSON_DONE, LESSON_QUIT } LessonStatus;

/* Starts the next unfinished lesson of a unit (an index into g_units) in the
   current course, or a practice round once all of its lessons are done.
   Returns false when the unit's file cannot be read. */
bool lesson_start(int unit_idx);
/* True when the current course has enough words from finished lessons for
   a mixed round. */
bool lesson_mix_available(void);
/* Starts a practice round on words picked at random from every finished
   lesson of the current course, with sentences from its finished units.
   Returns false when there are too few words yet. */
bool lesson_start_mix(void);
LessonStatus lesson_update(void);
void lesson_draw_top(void);
void lesson_draw_bottom(void);

/* Outcome of the lesson that just finished. */
int lesson_xp(void);
int lesson_mistakes(void);
bool lesson_is_practice(void);

#endif
