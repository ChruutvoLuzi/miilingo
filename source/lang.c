#include "lang.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "save.h"
#include "tsv.h"

#define LANG_FILE "romfs:/languages.tsv"

Language g_langs[MAX_LANGS];
int g_lang_count;

static const char *const s_text[S_COUNT][APP_LANGS] = {
    [S_TAGLINE]       = { "Language lessons for your 3DS", "Sprachlektionen für deinen 3DS" },
    [S_PRESS_START]   = { "Press to start", "Zum Starten drücken" },
    [S_HOME_PROMPT]   = { "What do you want to learn?", "Was möchtest du lernen?" },
    [S_APP_LANG]      = { "App language: %s", "App-Sprache: %s" },
    [S_STREAK]        = { "Day streak: %d", "Tage in Folge: %d" },
    [S_XP]            = { "XP: %d", "XP: %d" },
    [S_EXIT_HINT]     = { "START: quit", "START: beenden" },
    [S_NO_SOUND]      = { "No sound: 3ds/dspfirm.cdc is missing on the SD card",
                          "Kein Ton: 3ds/dspfirm.cdc fehlt auf der SD-Karte" },
    [S_LESSON_N]      = { "Lesson %d of %d", "Lektion %d von %d" },
    [S_PRACTICE]      = { "Practice", "Üben" },
    [S_LOCKED]        = { "Locked", "Gesperrt" },
    [S_UNITS_HINT]    = { "Tap a unit to start. Finish all its lessons to unlock the next one.",
                          "Tippe eine Einheit an. Nach allen Lektionen ist die nächste freigeschaltet." },
    [S_BACK]          = { "Back", "Zurück" },
    [S_WHAT_MEANS]    = { "What does this mean?", "Was bedeutet das?" },
    [S_HOW_SAY]       = { "How do you say this in %s?", "Wie sagt man das auf %s?" },
    [S_MATCH]         = { "Tap the matching pairs", "Tippe die passenden Paare an" },
    [S_BUILD]         = { "Build this sentence in %s", "Bilde diesen Satz auf %s" },
    [S_TYPE]          = { "Type this in %s", "Schreibe das auf %s" },
    [S_OF]            = { "%d of %d", "%d von %d" },
    [S_CHECK]         = { "Check", "Prüfen" },
    [S_CONTINUE]      = { "Continue", "Weiter" },
    [S_TYPE_BTN]      = { "Type answer", "Antwort eingeben" },
    [S_SHOW_ANSWER]   = { "Show answer", "Lösung zeigen" },
    [S_KBD_HINT]      = { "Your answer", "Deine Antwort" },
    [S_YOUR_ANSWER]   = { "You typed:", "Deine Eingabe:" },
    [S_CORRECT]       = { "Correct!", "Richtig!" },
    [S_ANSWER_IS]     = { "Correct answer:", "Richtige Antwort:" },
    [S_SPELLING]      = { "Right, but check the spelling:", "Richtig, aber achte auf die Schreibweise:" },
    [S_QUIT_Q]        = { "Quit this lesson? You will lose your progress in it.",
                          "Lektion beenden? Dein Fortschritt darin geht verloren." },
    [S_QUIT_YES]      = { "Quit lesson", "Lektion beenden" },
    [S_QUIT_NO]       = { "Keep going", "Weiterlernen" },
    [S_DONE_TITLE]    = { "Lesson complete", "Lektion geschafft" },
    [S_DONE_PRACTICE] = { "Practice complete", "Übung geschafft" },
    [S_MISTAKES]      = { "Mistakes: %d", "Fehler: %d" },
    [S_NO_MISTAKES]   = { "No mistakes", "Keine Fehler" },
    [S_XP_GAIN]       = { "+%d XP", "+%d XP" },
    [S_SETTINGS]      = { "Settings", "Einstellungen" },
    [S_SET_VOICE]     = { "Read aloud", "Vorlesen" },
    [S_SET_TYPING]    = { "Typing exercises", "Schreibübungen" },
    [S_ON]            = { "On", "An" },
    [S_OFF]           = { "Off", "Aus" },
    [S_VOICE_HINT]    = { "Read aloud: the parrot says every word and sentence.",
                          "Vorlesen: Der Papagei spricht jedes Wort und jeden Satz." },
    [S_TYPING_HINT]   = { "Typing exercises: when they are off, you pick the word from four notes.",
                          "Schreibübungen: Sind sie aus, wählst du das Wort aus vier Zetteln." },
};

const char *tr(StrId id)
{
    return s_text[id][g_save.app];
}

const char *lang_name(int lang)
{
    if (lang < 0 || lang >= g_lang_count)
        return "";
    return g_langs[lang].name[g_save.app];
}

int lang_find(const char *code)
{
    for (int i = 0; i < g_lang_count; i++)
        if (strcasecmp(g_langs[i].code, code) == 0)
            return i;
    return -1;
}

int lang_add(const char *code)
{
    size_t len = strlen(code);
    Language *l;
    int i = lang_find(code);

    if (i >= 0)
        return i;
    if (len < 2 || len >= sizeof l->code || g_lang_count >= MAX_LANGS)
        return -1;
    for (size_t k = 0; k < len; k++)
        if (!isalnum((unsigned char)code[k]) && code[k] != '-')
            return -1;

    l = &g_langs[g_lang_count];
    memset(l, 0, sizeof *l);
    for (size_t k = 0; k < len; k++)
        l->code[k] = (char)tolower((unsigned char)code[k]);
    /* Until the language file names it, a language goes by its code. */
    for (int a = 0; a < APP_LANGS; a++)
        snprintf(l->name[a], sizeof l->name[a], "%s", l->code);
    return g_lang_count++;
}

/* "uk", "rows:RRGGBB,RRGGBB,RRGGBB" or "columns:RRGGBB,RRGGBB,RRGGBB" */
static void set_flag(Language *l, const char *spec)
{
    unsigned a, b, c;

    if (strcasecmp(spec, "uk") == 0) {
        l->flag = FLAG_UK;
    } else if (sscanf(spec, "rows:%6x,%6x,%6x", &a, &b, &c) == 3) {
        l->flag = FLAG_ROWS;
        l->flag_rgb[0] = a; l->flag_rgb[1] = b; l->flag_rgb[2] = c;
    } else if (sscanf(spec, "columns:%6x,%6x,%6x", &a, &b, &c) == 3) {
        l->flag = FLAG_COLUMNS;
        l->flag_rgb[0] = a; l->flag_rgb[1] = b; l->flag_rgb[2] = c;
    }
}

static void describe(const char *code, const char *en, const char *de, const char *flag)
{
    int i = lang_add(code);

    if (i < 0)
        return;
    if (en && *en) snprintf(g_langs[i].name[0], sizeof g_langs[i].name[0], "%s", en);
    if (de && *de) snprintf(g_langs[i].name[1], sizeof g_langs[i].name[1], "%s", de);
    if (flag && *flag) set_flag(&g_langs[i], flag);
}

void lang_init(void)
{
    char *buf, *cur, *line;

    g_lang_count = 0;
    /* The app languages come first and work even without the file. */
    describe("en", "English", "Englisch", "uk");
    describe("de", "German", "Deutsch", "rows:000000,DD0000,FFCE00");

    buf = tsv_read(LANG_FILE);
    if (!buf)
        return;
    cur = buf;
    while ((line = tsv_line(&cur)) != NULL) {
        char *c[4] = { "", "", "", "" };
        int n = tsv_cells(line, c, 4);
        if (n < 1 || strcasecmp(c[0], "code") == 0)
            continue;
        describe(c[0], c[1], c[2], c[3]);
    }
    free(buf);
}
