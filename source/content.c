#include "content.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "tsv.h"

#define BUILTIN_DIR "romfs:/units"
#define CUSTOM_DIR "sdmc:/3ds/Miilingo/sets"
#define MAX_COLS (MAX_LANGS + 1)
#define NAME_LEN 96

/* Longer texts do not fit the buttons and tiles, so such cells count as empty.
   tools/check_content.py applies the same limits. */
#define WORD_BYTES 60
#define SENT_BYTES 120
#define SENT_WORDS 8

UnitInfo *g_units;
int g_unit_count;
static int s_cap;

/* ---- reading one unit file ---------------------------------------------- */

typedef struct {
    char *cur;
    const char *level;      /* text of the level row once it was read, else NULL */
    int col_lang[MAX_COLS];
    int ncols;
} Reader;

/* Reads the header row: "kind", then one language code per column. */
static bool reader_open(Reader *r, char *buf)
{
    char *cells[MAX_COLS];
    char *line;
    int n;

    r->cur = buf;
    r->level = NULL;
    r->ncols = 0;
    line = tsv_line(&r->cur);
    if (!line)
        return false;
    n = tsv_cells(line, cells, MAX_COLS);
    if (n < 3 || strcasecmp(cells[0], "kind") != 0)
        return false;
    r->ncols = n;
    r->col_lang[0] = -1;
    for (int i = 1; i < n; i++)
        r->col_lang[i] = lang_add(cells[i]);
    return true;
}

static bool cell_ok(int kind, const char *s)
{
    size_t len = strlen(s);
    int words = 0;
    bool in_word = false;

    if (len == 0)
        return false;
    if (kind == 'w')
        return len <= WORD_BYTES;
    if (kind != 's')
        return true;
    if (len > SENT_BYTES)
        return false;
    for (; *s; s++) {
        if (*s == ' ') {
            in_word = false;
        } else if (!in_word) {
            in_word = true;
            words++;
        }
    }
    return words <= SENT_WORDS;
}

/* Next title ('t'), word ('w') or sentence ('s') row; 0 at the end. text[l]
   is the row's text in language l, or NULL when it has none. A level row is
   kept in the reader and not returned. The index and
   the loader both go through here, so they agree on what a row holds. */
static int reader_next(Reader *r, const char *text[MAX_LANGS])
{
    char *cells[MAX_COLS];
    char *line;

    while ((line = tsv_line(&r->cur)) != NULL) {
        int n = tsv_cells(line, cells, MAX_COLS);
        int kind;

        /* The level is one cell for the whole unit, not one per language. */
        if (strcasecmp(cells[0], "level") == 0) {
            if (n > 1 && cells[1][0])
                r->level = cells[1];
            continue;
        }

        if (strcasecmp(cells[0], "title") == 0) kind = 't';
        else if (strcasecmp(cells[0], "word") == 0) kind = 'w';
        else if (strcasecmp(cells[0], "sentence") == 0) kind = 's';
        else continue;

        for (int l = 0; l < MAX_LANGS; l++)
            text[l] = NULL;
        for (int i = 1; i < n && i < r->ncols; i++) {
            int l = r->col_lang[i];
            if (l >= 0 && cell_ok(kind, cells[i]))
                text[l] = cells[i];
        }
        return kind;
    }
    return 0;
}

/* ---- the index ---------------------------------------------------------- */

/* "020-meeting-people.tsv" gives "meeting-people": the number only sets the order,
   so a unit can be renumbered without losing its progress. */
static void stem(const char *file, char *out, size_t n)
{
    const char *dot = strrchr(file, '.');
    size_t len;

    while (isdigit((unsigned char)*file) || *file == '-' || *file == '_') file++;
    len = dot && dot > file ? (size_t)(dot - file) : strlen(file);
    if (len >= n) len = n - 1;
    memcpy(out, file, len);
    out[len] = '\0';
}

static u32 unit_id(const char *name, bool custom)
{
    u32 h = custom ? 0x9E3779B9u : 2166136261u;
    for (; *name; name++)
        h = (h ^ (u8)tolower((unsigned char)*name)) * 16777619u;
    return h;
}

static void add_unit(const UnitInfo *u)
{
    if (g_unit_count == s_cap) {
        int cap = s_cap ? s_cap * 2 : 32;
        UnitInfo *p = realloc(g_units, (size_t)cap * sizeof *p);
        if (!p)
            return;
        g_units = p;
        s_cap = cap;
    }
    g_units[g_unit_count++] = *u;
}

static void scan_unit(const char *dir, const char *file, bool custom)
{
    UnitInfo u;
    Reader r;
    char name[NAME_LEN];
    char fallback[sizeof u.title[0]] = "";
    char *buf;

    memset(&u, 0, sizeof u);
    snprintf(u.path, sizeof u.path, "%s/%s", dir, file);
    buf = tsv_read(u.path);
    if (!buf)
        return;

    if (reader_open(&r, buf)) {
        const char *text[MAX_LANGS];
        int kind;

        while ((kind = reader_next(&r, text)) != 0) {
            u16 mask = 0;
            for (int l = 0; l < MAX_LANGS; l++)
                if (text[l])
                    mask |= (u16)(1u << l);

            if (kind == 't') {
                for (int l = 0; l < MAX_LANGS; l++) {
                    if (!text[l])
                        continue;
                    if (l < APP_LANGS)
                        snprintf(u.title[l], sizeof u.title[l], "%s", text[l]);
                    if (!fallback[0])
                        snprintf(fallback, sizeof fallback, "%s", text[l]);
                }
            } else if (kind == 'w') {
                if (u.nwords < MAX_WORDS)
                    u.wmask[u.nwords++] = mask;
            } else if (u.nsents < MAX_SENTS) {
                u.smask[u.nsents++] = mask;
            }
        }

        if (u.nwords >= MIN_WORDS) {
            stem(file, name, sizeof name);
            if (!fallback[0])
                snprintf(fallback, sizeof fallback, "%.*s", (int)sizeof fallback - 1, name);
            for (int a = 0; a < APP_LANGS; a++)
                if (!u.title[a][0])
                    snprintf(u.title[a], sizeof u.title[a], "%s", fallback);
            if (r.level)
                snprintf(u.level, sizeof u.level, "%s", r.level);
            u.id = unit_id(name, custom);
            u.custom = custom;
            add_unit(&u);
        }
    }
    free(buf);
}

static int by_name(const void *a, const void *b)
{
    return strcasecmp((const char *)a, (const char *)b);
}

/* Units come in the order of their file names. */
static void scan_dir(const char *dir, bool custom)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    char (*names)[NAME_LEN] = NULL;
    int n = 0, cap = 0;

    if (!d)
        return;
    while ((e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name);
        if (len < 5 || len >= NAME_LEN || strcasecmp(e->d_name + len - 4, ".tsv") != 0)
            continue;
        if (n == cap) {
            void *p = realloc(names, (size_t)(cap ? cap * 2 : 64) * NAME_LEN);
            if (!p)
                break;
            names = p;
            cap = cap ? cap * 2 : 64;
        }
        memcpy(names[n++], e->d_name, len + 1);
    }
    closedir(d);

    qsort(names, (size_t)n, NAME_LEN, by_name);
    for (int i = 0; i < n; i++)
        scan_unit(dir, names[i], custom);
    free(names);
}

void content_init(void)
{
    g_unit_count = 0;
    scan_dir(BUILTIN_DIR, false);
    scan_dir(CUSTOM_DIR, true);
}

int content_chunks(int nwords)
{
    int chunks = (nwords + 2) / WORDS_PER_LESSON;
    if (nwords < MIN_WORDS)
        return 0;
    return chunks < 1 ? 1 : chunks;
}

int content_words(const UnitInfo *u, int base, int target)
{
    u16 both = (u16)((1u << base) | (1u << target));
    int n = 0;

    for (int i = 0; i < u->nwords; i++)
        if ((u->wmask[i] & both) == both)
            n++;
    return n;
}

int content_sents(const UnitInfo *u, int base, int target)
{
    u16 both = (u16)((1u << base) | (1u << target));
    int n = 0;

    for (int i = 0; i < u->nsents; i++)
        if ((u->smask[i] & both) == both)
            n++;
    return n;
}

int content_lessons(const UnitInfo *u, int base, int target)
{
    int n = content_words(u, base, target);

    return n < MIN_WORDS ? 0 : content_chunks(n) + 1;
}

/* ---- loading one unit --------------------------------------------------- */

bool content_load(const UnitInfo *u, int base, int target, UnitData *out)
{
    Reader r;
    const char *text[MAX_LANGS];
    int kind, wrow = 0, srow = 0;

    memset(out, 0, sizeof *out);
    out->buf = tsv_read(u->path);
    if (!out->buf)
        return false;
    if (reader_open(&r, out->buf)) {
        while ((kind = reader_next(&r, text)) != 0) {
            bool both = text[base] && text[target];

            if (kind == 'w' && wrow++ < MAX_WORDS && both) {
                out->word[out->nwords][0] = text[base];
                out->word[out->nwords][1] = text[target];
                out->nwords++;
            } else if (kind == 's' && srow++ < MAX_SENTS && both) {
                out->sent[out->nsents][0] = text[base];
                out->sent[out->nsents][1] = text[target];
                out->nsents++;
            }
        }
    }
    if (out->nwords < MIN_WORDS) {
        content_free(out);
        return false;
    }
    return true;
}

void content_free(UnitData *d)
{
    free(d->buf);
    memset(d, 0, sizeof *d);
}
