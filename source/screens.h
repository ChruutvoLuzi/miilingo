/* Menu screens around the lessons, and drawing shared by all screens. */
#ifndef SCREENS_H
#define SCREENS_H

#include "lang.h"

typedef enum { SCR_TITLE, SCR_HOME, SCR_SETTINGS, SCR_UNITS, SCR_LESSON, SCR_RESULT, SCR_EXIT } Screen;

/* Call when another screen comes up. Its text is then chalked on the board
   from the start. */
void ui_entered(void);
/* Flag of a language (an index into g_langs), or a badge with its code. */
void ui_flag(int lang, float x, float y, float w, float h);

/* The start screen: the board alone until the learner starts, then the view
   widens to the room and the Mii and the parrot slide in. */
Screen title_update(void);
void title_draw_top(void);
void title_draw_bottom(void);

Screen home_update(void);
void home_draw_top(void);
void home_draw_bottom(void);

/* Switches for reading aloud and for the typing exercises. */
Screen settings_update(void);
void settings_draw_top(void);
void settings_draw_bottom(void);

Screen units_update(void);
void units_draw_top(void);
void units_draw_bottom(void);

Screen result_update(void);
void result_draw_top(void);
void result_draw_bottom(void);

#endif
