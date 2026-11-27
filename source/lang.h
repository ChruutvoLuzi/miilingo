/* Languages and the app's own text. */
#ifndef LANG_H
#define LANG_H

#include <3ds.h>

/* The app's own text exists in these languages. They are always the first
   entries of the language list: 0 is English, 1 is German. */
#define APP_LANGS 2
/* Languages the content can use. A unit keeps them as bits of a 16-bit mask. */
#define MAX_LANGS 16

typedef enum { FLAG_NONE, FLAG_ROWS, FLAG_COLUMNS, FLAG_UK } FlagKind;

typedef struct {
    char code[8];               /* "en", "de", ... as used in the content files */
    char name[APP_LANGS][32];   /* its name in each app language */
    u8 flag;                    /* FlagKind */
    u32 flag_rgb[3];            /* stripe colours, 0xRRGGBB */
} Language;

extern Language g_langs[MAX_LANGS];
extern int g_lang_count;

/* Sets up the app languages and reads the rest from romfs:/languages.tsv. */
void lang_init(void);
/* Index of a language code, or -1. */
int lang_find(const char *code);
/* Like lang_find, but a new code is added to the list. -1 when the code is
   not usable or the list is full. */
int lang_add(const char *code);
/* Name of a language, written in the app language. */
const char *lang_name(int lang);

typedef enum {
    S_TAGLINE,
    S_PRESS_START,
    S_HOME_PROMPT,
    S_APP_LANG,
    S_STREAK,
    S_XP,
    S_EXIT_HINT,
    S_NO_SOUND,
    S_LESSON_N,
    S_PRACTICE,
    S_LOCKED,
    S_UNITS_HINT,
    S_BACK,
    S_WHAT_MEANS,
    S_HOW_SAY,
    S_MATCH,
    S_BUILD,
    S_TYPE,
    S_OF,
    S_CHECK,
    S_CONTINUE,
    S_TYPE_BTN,
    S_SHOW_ANSWER,
    S_KBD_HINT,
    S_YOUR_ANSWER,
    S_CORRECT,
    S_ANSWER_IS,
    S_SPELLING,
    S_QUIT_Q,
    S_QUIT_YES,
    S_QUIT_NO,
    S_DONE_TITLE,
    S_DONE_PRACTICE,
    S_MISTAKES,
    S_NO_MISTAKES,
    S_XP_GAIN,
    S_SETTINGS,
    S_SET_VOICE,
    S_SET_TYPING,
    S_ON,
    S_OFF,
    S_VOICE_HINT,
    S_TYPING_HINT,
    S_COUNT
} StrId;

/* Text in the language the app is currently set to. */
const char *tr(StrId id);

#endif
