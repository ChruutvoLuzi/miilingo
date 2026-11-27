#include "lesson.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "content.h"
#include "gfx.h"
#include "lang.h"
#include "note.h"
#include "save.h"
#include "scene.h"
#include "screens.h"
#include "speech.h"

#define MAX_Q 40
#define MAX_TILES 12
#define TOK_LEN 32
#define PAIRS 5
#define POOL 24
#define MIX_WORDS 10        /* words in a mixed round */
#define MIX_SENTS 6         /* its sentences: three are asked, the rest lend extra tiles */
#define MIX_ASKED 3
#define MIX_BYTES 4096      /* room for their text */

#define TILE_H 26.0f
#define TILE_GAP 5.0f
#define TILE_PAD 9.0f
#define TILE_SCALE 0.5f
#define ROW_LEFT 8.0f
#define ROW_RIGHT 312.0f
#define ANSWER_Y 6.0f
#define BANK_Y 104.0f
#define BANK_ROWS 3

typedef enum { EX_CHOICE, EX_MATCH, EX_BUILD, EX_TYPE } ExType;
typedef enum { PH_INPUT, PH_FEEDBACK } Phase;

typedef struct {
    u8 type;
    u8 reverse;         /* choice: 0 shows the new language, 1 shows the app language */
    u8 item;            /* word or sentence index in the unit */
    u8 opts[4];         /* choice: word indices, one of them is item */
    u8 pairs[PAIRS];    /* match: word indices */
    u8 npairs;
} Exercise;

static struct {
    const UnitInfo *info;
    UnitData data;      /* the unit's text for this course */
    int target_lang;
    int lesson_idx;
    int lessons;        /* lessons this unit has in this course */
    bool practice;
    bool mix;               /* a mixed round: the words come from several units and info is NULL */
    u32 mix_unit[MIX_WORDS];    /* the unit each of its words is from, as UnitInfo.id */
    u8 mix_word[MIX_WORDS];     /* and the word's number in that unit */

    Exercise q[MAX_Q];
    int qlen, qpos;
    int goal, done;     /* progress bar: exercises to get right, and how many are */
    int mistakes;
    int xp;

    Phase phase;
    bool ok;
    bool spelling;      /* typed answer was right apart from accents or case */
    bool paused;
    bool wait_release;  /* after the keyboard: ignore input until nothing is held */
    int talk;           /* frames the current speaker keeps moving its mouth */
    u32 asked;          /* frame the exercise came up: the board is written from then */
    u32 answered;       /* frame the answer was judged */
    char solution[160];
    char said[MAX_TILES * TOK_LEN]; /* the learner's answer, for the Mii's bubble */

    int picked;         /* choice */

    struct {            /* match */
        u8 left[PAIRS], right[PAIRS];
        bool done_l[PAIRS], done_r[PAIRS];
        int n, remaining;
        int sel_l, sel_r;
        int wrong_l, wrong_r, wrong_timer;
        int said_timer;     /* frames the pair just tried stays in the Mii's bubble */
        bool said_ok;
        u32 said_at;        /* frame it was tried */
        bool had_mistake;
    } m;

    struct {            /* build */
        char tok[MAX_TILES][TOK_LEN];
        Rect slot[MAX_TILES];   /* fixed place of each tile in the word bank */
        bool used[MAX_TILES];
        int n;
        int placed[MAX_TILES];
        int nplaced;
        char expect[160];
    } b;

    char typed[128];    /* type */
} L;

static const Rect R_MAIN = { 50, 197, 220, 36 };
static const Rect R_TYPE = { 65, 22, 190, 96 };
static const Rect R_SHOW = { 90, 138, 140, 40 };
static const Rect R_TYPED = { 30, 28, 260, 120 };   /* the paper a typed answer is shown on */
static const Rect R_ASK = { 24, 12, 272, 84 };      /* the paper that asks whether to quit */
static const Rect R_KEEP = { 24, 112, 130, 108 };
static const Rect R_QUIT = { 166, 112, 130, 108 };
/* The sheet a sentence is put together on. Its lines run under the answer rows. */
static const Rect R_SHEET = { 3, 1, 314, 100 };

static Rect rect_choice(int i) { return (Rect){ 11 + (i % 2) * 155, 6 + (i / 2) * 95, 143, 88 }; }
static Rect rect_left(int i) { return (Rect){ 8, 6 + i * 38, 148, 31 }; }
static Rect rect_right(int i) { return (Rect){ 164, 6 + i * 38, 148, 31 }; }

/* ---- small helpers ------------------------------------------------------ */

static int rnd(int n)
{
    return rand() % n;
}

static void shuffle_u8(u8 *a, int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = rnd(i + 1);
        u8 t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}

static void shuffle_ex(Exercise *a, int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = rnd(i + 1);
        Exercise t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}

/* Which side of a word or sentence: the app language or the one being learnt. */
enum { BASE, TARGET };

static const char *word(int item, int side)
{
    return L.data.word[item][side];
}

static const char *sentence(int item, int side)
{
    return L.data.sent[item][side];
}

/* Splits a sentence into words and drops the closing punctuation. */
static int split(const char *s, char out[][TOK_LEN], int max)
{
    char buf[160];
    size_t len = strlen(s);
    int n = 0;
    char *p = buf;

    if (len >= sizeof buf) len = sizeof buf - 1;
    memcpy(buf, s, len);
    buf[len] = '\0';
    while (len > 0 && strchr(".!? ", buf[len - 1]))
        buf[--len] = '\0';

    while (n < max) {
        char *e;
        size_t wl;
        while (*p == ' ') p++;
        if (!*p)
            break;
        e = p;
        while (*e && *e != ' ') e++;
        wl = (size_t)(e - p);
        if (wl >= TOK_LEN) wl = TOK_LEN - 1;
        memcpy(out[n], p, wl);
        out[n][wl] = '\0';
        n++;
        p = e;
    }
    return n;
}

/* Lower case, no accents, no punctuation, single spaces. Used to accept a
   typed answer that only differs in those. */
static void fold(const char *in, char *out, size_t n)
{
    /* U+00C0 to U+00FF */
    static const char *const latin1[64] = {
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o", "", "o", "u", "u", "u", "u", "y", "", "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o", "", "o", "u", "u", "u", "u", "y", "", "y",
    };
    const unsigned char *p = (const unsigned char *)in;
    size_t o = 0;
    bool space = false;

    while (*p && o + 3 < n) {
        const char *add = NULL;
        char one[2] = { 0, 0 };

        if (*p < 0x80) {
            if (isalnum(*p)) {
                one[0] = (char)tolower(*p);
                add = one;
            } else if (*p == ' ' || *p == '-') {
                space = true;
            }
            p++;
        } else if (*p == 0xC3 && p[1] >= 0x80 && p[1] <= 0xBF) {
            add = latin1[p[1] - 0x80];
            p += 2;
        } else if (*p == 0xC5 && (p[1] == 0x92 || p[1] == 0x93)) {
            add = "oe";
            p += 2;
        } else {
            p++;
            while ((*p & 0xC0) == 0x80) p++;
        }

        if (add && *add) {
            if (space && o > 0)
                out[o++] = ' ';
            space = false;
            while (*add)
                out[o++] = *add++;
        }
    }
    out[o] = '\0';
}

static bool same_folded(const char *a, const char *b)
{
    char fa[160], fb[160];
    fold(a, fa, sizeof fa);
    fold(b, fb, sizeof fb);
    return strcmp(fa, fb) == 0;
}

/* Equal apart from ASCII case and spaces around the text. */
static bool same_text(const char *a, const char *b)
{
    size_t la, lb;
    while (*a == ' ') a++;
    while (*b == ' ') b++;
    la = strlen(a);
    lb = strlen(b);
    while (la > 0 && a[la - 1] == ' ') la--;
    while (lb > 0 && b[lb - 1] == ' ') lb--;
    return la == lb && strncasecmp(a, b, la) == 0;
}

static void note_word(int item, bool ok)
{
    /* A mixed round counts the mistake where the word comes from. */
    UnitSave *us = save_unit(L.mix ? L.mix_unit[item] : L.info->id, true);
    u8 *m;

    if (!us)
        return;
    m = &us->miss[L.mix ? L.mix_word[item] : item];
    if (ok) {
        if (*m > 0) (*m)--;
    } else {
        *m = (u8)(*m + 2 > 9 ? 9 : *m + 2);
    }
}

/* Speaks the current exercise's text in the new language, as far as the
   learner has already seen it. */
static void say_current(void)
{
    const Exercise *e = &L.q[L.qpos];
    bool shown = e->type == EX_CHOICE && !e->reverse;

    if (!g_save.voice || e->type == EX_MATCH || (!shown && L.phase != PH_FEEDBACK))
        return;
    speech_say(L.target_lang, e->type == EX_BUILD ? sentence(e->item, TARGET) : word(e->item, TARGET));
}

/* ---- building the queue ------------------------------------------------- */

static void push(Exercise e)
{
    if (L.qlen < MAX_Q)
        L.q[L.qlen++] = e;
}

static Exercise make_simple(ExType type, int item)
{
    Exercise e;
    memset(&e, 0, sizeof e);
    e.type = (u8)type;
    e.item = (u8)item;
    return e;
}

/* True when two words read the same in either language. Such a pair cannot
   be told apart on screen. */
static bool same_word(int a, int b)
{
    return a == b || strcmp(word(a, BASE), word(b, BASE)) == 0 || strcmp(word(a, TARGET), word(b, TARGET)) == 0;
}

static Exercise make_choice(int item, bool reverse)
{
    Exercise e = make_simple(EX_CHOICE, item);
    u8 others[MAX_WORDS];
    int n = 0;

    for (int i = 0; i < L.data.nwords; i++)
        if (!same_word(i, item))
            others[n++] = (u8)i;
    if (n < 3) {
        /* too many look-alikes: take any other word */
        n = 0;
        for (int i = 0; i < L.data.nwords; i++)
            if (i != item)
                others[n++] = (u8)i;
    }
    shuffle_u8(others, n);
    e.reverse = reverse;
    e.opts[0] = (u8)item;
    for (int i = 1; i < 4; i++)
        e.opts[i] = others[i - 1];
    shuffle_u8(e.opts, 4);
    return e;
}

static Exercise make_match(const u8 *words, int n)
{
    Exercise e = make_simple(EX_MATCH, 0);
    u8 tmp[MAX_WORDS];

    memcpy(tmp, words, (size_t)n);
    shuffle_u8(tmp, n);
    e.npairs = (u8)(n < PAIRS ? n : PAIRS);
    memcpy(e.pairs, tmp, e.npairs);
    return e;
}

/* Asks for a word in the new language: typed, or picked from four notes
   when the learner has switched typing off. */
static Exercise make_recall(int item)
{
    return g_save.typing ? make_simple(EX_TYPE, item) : make_choice(item, true);
}

static void build_queue(void)
{
    const UnitSave *us = L.mix ? NULL : save_unit(L.info->id, false);
    int n = L.data.nwords;
    int chunks = content_chunks(n);
    u8 set[MAX_WORDS];
    int ns = 0;

    if (L.mix) {
        /* The words came in random order. Each is asked once, two of them
           typed, and a few of the sentences are built. */
        int take = L.data.nsents < MIX_ASKED ? L.data.nsents : MIX_ASKED;

        for (int i = 0; i < take; i++)
            push(make_simple(EX_BUILD, i));
        for (int i = 0; i < n; i++) {
            push(i < 2 ? make_recall(i) : make_choice(i, rnd(2) != 0));
            set[ns++] = (u8)i;
        }
        push(make_match(set, ns));
        shuffle_ex(L.q, L.qlen);
        return;
    }

    if (!L.practice && L.lesson_idx < chunks) {
        /* New words: ask for the meaning of each one, then mix. Nothing is
           shown beforehand; a wrong guess brings the answer and comes back
           later. The last of these lessons also takes the words left over. */
        int from = L.lesson_idx * WORDS_PER_LESSON;
        int to = L.lesson_idx == chunks - 1 ? n : from + WORDS_PER_LESSON;
        int start;

        for (int i = from; i < to; i++) set[ns++] = (u8)i;
        for (int i = 0; i < ns; i++)
            push(make_choice(set[i], false));
        start = L.qlen;
        for (int i = 0; i < ns; i++)
            push(make_choice(set[i], true));
        push(make_match(set, ns));
        shuffle_ex(&L.q[start], L.qlen - start);
        return;
    }

    for (int i = 0; i < n; i++) set[ns++] = (u8)i;
    shuffle_u8(set, ns);
    if (L.practice) {
        /* Words missed most often come first; the shuffle above settles ties. */
        for (int i = 1; us && i < ns; i++) {
            u8 v = set[i];
            int j = i;
            while (j > 0 && us->miss[set[j - 1]] < us->miss[v]) {
                set[j] = set[j - 1];
                j--;
            }
            set[j] = v;
        }
        if (ns > 6) ns = 6;
    } else if (ns > 10) {
        ns = 10;
    }

    {
        u8 si[MAX_SENTS];
        int nsent = L.data.nsents;
        int take = L.practice ? 3 : 5;
        int ntype = L.practice ? 2 : 3;

        for (int i = 0; i < nsent; i++) si[i] = (u8)i;
        shuffle_u8(si, nsent);
        if (take > nsent) take = nsent;
        for (int i = 0; i < take; i++)
            push(make_simple(EX_BUILD, si[i]));
        for (int i = 0; i < ns; i++) {
            if (i < ntype)
                push(make_recall(set[i]));
            else if (i < ntype + 4)
                push(make_choice(set[i], rnd(2) != 0));
        }
        push(make_match(set, ns));
        shuffle_ex(L.q, L.qlen);
    }
}

/* ---- setting up one exercise -------------------------------------------- */

static void setup_match(const Exercise *e)
{
    memset(&L.m, 0, sizeof L.m);
    L.m.n = e->npairs;
    L.m.remaining = e->npairs;
    memcpy(L.m.left, e->pairs, e->npairs);
    memcpy(L.m.right, e->pairs, e->npairs);
    shuffle_u8(L.m.right, L.m.n);
    L.m.sel_l = L.m.sel_r = -1;
    L.m.wrong_l = L.m.wrong_r = -1;
}

/* Places the tiles in the word bank. Returns the number of rows used. */
static int layout_bank(void)
{
    float x = ROW_LEFT, y = BANK_Y;
    int rows = 1;

    for (int i = 0; i < L.b.n; i++) {
        float w = note_text_width(L.b.tok[i], TILE_SCALE) + 2.0f * TILE_PAD;
        if (x + w > ROW_RIGHT && x > ROW_LEFT) {
            x = ROW_LEFT;
            y += TILE_H + TILE_GAP;
            rows++;
        }
        L.b.slot[i] = (Rect){ x, y, w, TILE_H };
        x += w + TILE_GAP;
    }
    return rows;
}

/* Where the chosen tiles sit in the answer area, in the order chosen. */
static void layout_answer(Rect out[MAX_TILES])
{
    float x = ROW_LEFT, y = ANSWER_Y;

    for (int k = 0; k < L.b.nplaced; k++) {
        float w = L.b.slot[L.b.placed[k]].w;
        if (x + w > ROW_RIGHT && x > ROW_LEFT) {
            x = ROW_LEFT;
            y += TILE_H + TILE_GAP;
        }
        out[k] = (Rect){ x, y, w, TILE_H };
        x += w + TILE_GAP;
    }
}

static void setup_build(const Exercise *e)
{
    char ans[MAX_TILES][TOK_LEN];
    char other[MAX_TILES][TOK_LEN];
    char pool[POOL][TOK_LEN];
    u8 order[POOL];
    int nans, npool = 0, extra;

    memset(&L.b, 0, sizeof L.b);
    nans = split(sentence(e->item, TARGET), ans, MAX_TILES - 2);

    for (int i = 0; i < nans; i++) {
        if (i) strcat(L.b.expect, " ");
        strcat(L.b.expect, ans[i]);
    }

    /* Extra tiles come from the unit's other sentences. A word that only
       differs from an answer word in case would be a trick, so skip those. */
    for (int s = 0; s < L.data.nsents; s++) {
        int n;
        if (s == e->item)
            continue;
        n = split(sentence(s, TARGET), other, MAX_TILES);
        for (int k = 0; k < n && npool < POOL; k++) {
            bool dup = false;
            for (int i = 0; i < nans && !dup; i++)
                dup = strcasecmp(other[k], ans[i]) == 0;
            for (int i = 0; i < npool && !dup; i++)
                dup = strcasecmp(other[k], pool[i]) == 0;
            if (!dup)
                strcpy(pool[npool++], other[k]);
        }
    }
    for (int i = 0; i < npool; i++) order[i] = (u8)i;
    shuffle_u8(order, npool);

    extra = nans >= 5 ? 2 : 3;
    if (extra > npool) extra = npool;
    if (extra > MAX_TILES - nans) extra = MAX_TILES - nans;

    /* Drop extra tiles until the bank fits in its rows. */
    for (;;) {
        u8 mix[MAX_TILES];
        int n = nans + extra;

        for (int i = 0; i < n; i++) mix[i] = (u8)i;
        shuffle_u8(mix, n);
        for (int i = 0; i < n; i++) {
            int src = mix[i];
            strcpy(L.b.tok[i], src < nans ? ans[src] : pool[order[src - nans]]);
        }
        L.b.n = n;
        if (layout_bank() <= BANK_ROWS || extra == 0)
            break;
        extra--;
    }
}

static void begin_exercise(void)
{
    const Exercise *e = &L.q[L.qpos];

    L.phase = PH_INPUT;
    L.talk = 45;
    L.asked = gfx_frame();
    L.ok = false;
    L.spelling = false;
    L.picked = -1;
    L.typed[0] = '\0';
    L.solution[0] = '\0';
    L.said[0] = '\0';

    switch (e->type) {
    case EX_CHOICE:
        snprintf(L.solution, sizeof L.solution, "%s", word(e->item, e->reverse ? TARGET : BASE));
        break;
    case EX_MATCH:
        setup_match(e);
        break;
    case EX_BUILD:
        setup_build(e);
        snprintf(L.solution, sizeof L.solution, "%s", sentence(e->item, TARGET));
        break;
    case EX_TYPE:
        snprintf(L.solution, sizeof L.solution, "%s", word(e->item, TARGET));
        break;
    default:
        break;
    }
    say_current();
}

bool lesson_start(int unit_idx)
{
    const UnitInfo *info = &g_units[unit_idx];
    int done;

    content_free(&L.data);
    memset(&L, 0, sizeof L);
    L.info = info;
    L.target_lang = g_save.target;
    if (!content_load(info, g_save.app, g_save.target, &L.data))
        return false;

    L.lessons = content_chunks(L.data.nwords) + 1;
    done = save_done(info->id);
    L.practice = done >= L.lessons;
    L.lesson_idx = L.practice ? L.lessons : done;

    build_queue();
    L.goal = L.qlen;
    begin_exercise();
    return true;
}

/* ---- the mixed round ---------------------------------------------------- */

typedef struct {
    u16 unit;   /* index into g_units */
    u8 item;    /* word or sentence number in that unit */
} Pick;

/* Lists the words of every finished lesson of the current course, and the
   sentences of every unit whose review lesson is done, which is where its
   sentences come up. A NULL list is only counted. */
static void learnt(Pick *w, int *nw, Pick *s, int *ns)
{
    *nw = *ns = 0;
    for (int u = 0; u < g_unit_count; u++) {
        const UnitInfo *info = &g_units[u];
        int n = content_words(info, g_save.app, g_save.target);
        int chunks, done, known;

        if (n < MIN_WORDS)
            continue;
        chunks = content_chunks(n);
        done = save_done(info->id);
        known = done >= chunks ? n : done * WORDS_PER_LESSON;
        for (int i = 0; i < known; i++) {
            if (w)
                w[*nw] = (Pick){ (u16)u, (u8)i };
            (*nw)++;
        }
        if (done > chunks) {
            int m = content_sents(info, g_save.app, g_save.target);
            for (int i = 0; i < m; i++) {
                if (s)
                    s[*ns] = (Pick){ (u16)u, (u8)i };
                (*ns)++;
            }
        }
    }
}

static void shuffle_picks(Pick *a, int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = rnd(i + 1);
        Pick t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}

/* Copies a text into the round's own buffer. NULL when it is full. */
static const char *keep(char *buf, size_t *used, const char *s)
{
    size_t n = strlen(s) + 1;
    char *at = buf + *used;

    if (*used + n > MIX_BYTES)
        return NULL;
    memcpy(at, s, n);
    *used += n;
    return at;
}

bool lesson_mix_available(void)
{
    int nw, ns;

    learnt(NULL, &nw, NULL, &ns);
    return nw >= MIN_WORDS;
}

bool lesson_start_mix(void)
{
    size_t cap = (size_t)(g_unit_count ? g_unit_count : 1);
    Pick *w = malloc(cap * MAX_WORDS * sizeof *w);
    Pick *s = malloc(cap * MAX_SENTS * sizeof *s);
    char *buf = malloc(MIX_BYTES);
    size_t used = 0;
    int nw, ns;

    content_free(&L.data);
    memset(&L, 0, sizeof L);
    L.target_lang = g_save.target;
    L.mix = true;
    L.practice = true;
    if (!w || !s || !buf) {
        free(w);
        free(s);
        free(buf);
        return false;
    }

    learnt(w, &nw, s, &ns);
    shuffle_picks(w, nw);
    shuffle_picks(s, ns);

    /* Words in the order they were drawn. One that reads like a word already
       taken, in either language, is passed over: the two could not be told
       apart as answers. */
    for (int i = 0; i < nw && L.data.nwords < MIX_WORDS; i++) {
        const UnitInfo *info = &g_units[w[i].unit];
        UnitData d;

        if (!content_load(info, g_save.app, g_save.target, &d))
            continue;
        if (w[i].item < d.nwords) {
            const char *base = d.word[w[i].item][BASE], *target = d.word[w[i].item][TARGET];
            bool twin = false;

            for (int k = 0; k < L.data.nwords && !twin; k++)
                twin = strcmp(word(k, BASE), base) == 0 || strcmp(word(k, TARGET), target) == 0;
            if (!twin) {
                int k = L.data.nwords;
                L.data.word[k][BASE] = keep(buf, &used, base);
                L.data.word[k][TARGET] = keep(buf, &used, target);
                L.mix_unit[k] = info->id;
                L.mix_word[k] = w[i].item;
                if (L.data.word[k][BASE] && L.data.word[k][TARGET])
                    L.data.nwords++;
            }
        }
        content_free(&d);
    }
    for (int i = 0; i < ns && L.data.nsents < MIX_SENTS; i++) {
        UnitData d;

        if (!content_load(&g_units[s[i].unit], g_save.app, g_save.target, &d))
            continue;
        if (s[i].item < d.nsents) {
            int k = L.data.nsents;
            L.data.sent[k][BASE] = keep(buf, &used, d.sent[s[i].item][BASE]);
            L.data.sent[k][TARGET] = keep(buf, &used, d.sent[s[i].item][TARGET]);
            if (L.data.sent[k][BASE] && L.data.sent[k][TARGET])
                L.data.nsents++;
        }
        content_free(&d);
    }
    free(w);
    free(s);
    L.data.buf = buf;   /* content_free gives it back with the rest */

    if (L.data.nwords < MIN_WORDS) {
        content_free(&L.data);
        return false;
    }
    build_queue();
    L.goal = L.qlen;
    begin_exercise();
    return true;
}

/* ---- running ------------------------------------------------------------ */

/* Ends the current exercise. A wrong answer goes back to the end of the queue. */
static void resolve(bool ok)
{
    Exercise *e = &L.q[L.qpos];

    L.ok = ok;
    L.phase = PH_FEEDBACK;
    L.talk = 50;
    L.answered = gfx_frame();
    if (e->type == EX_CHOICE || e->type == EX_TYPE)
        note_word(e->item, ok);
    if (e->type != EX_CHOICE || e->reverse)
        say_current(); /* the answer, now that it is on screen */
    if (ok) {
        L.done++;
        return;
    }
    L.mistakes++;
    if (L.qlen < MAX_Q) {
        L.q[L.qlen] = *e;
        if (e->type == EX_CHOICE)
            shuffle_u8(L.q[L.qlen].opts, 4);
        L.qlen++;
    } else {
        L.done++; /* no room to ask again */
    }
}

static void finish(void)
{
    UnitSave *us = L.mix ? NULL : save_unit(L.info->id, true);
    CourseSave *c = save_course();

    if (L.practice) {
        L.xp = 5;
    } else {
        L.xp = 10 + (L.mistakes == 0 ? 5 : 0);
        if (us && us->done < L.lessons)
            us->done++;
    }
    if (c)
        c->xp += (u32)L.xp;
    save_mark_day();
    save_write();
}

static LessonStatus advance(void)
{
    L.qpos++;
    if (L.qpos >= L.qlen) {
        finish();
        return LESSON_DONE;
    }
    begin_exercise();
    return LESSON_RUNNING;
}

static bool ask_text(char *out, size_t n)
{
    SwkbdState kb;

    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, 40);
    swkbdSetHintText(&kb, tr(S_KBD_HINT));
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    out[0] = '\0';
    return swkbdInputText(&kb, out, n) == SWKBD_BUTTON_CONFIRM && out[0] != '\0';
}

static void update_match(void)
{
    if (L.m.wrong_timer > 0 && --L.m.wrong_timer == 0)
        L.m.wrong_l = L.m.wrong_r = -1;
    if (L.m.said_timer > 0)
        L.m.said_timer--;

    for (int i = 0; i < L.m.n; i++) {
        if (!L.m.done_l[i] && note_hit(rect_left(i), L.qpos + i)) L.m.sel_l = i;
        if (!L.m.done_r[i] && note_hit(rect_right(i), L.qpos + i + 6)) L.m.sel_r = i;
    }
    if (L.m.sel_l < 0 || L.m.sel_r < 0)
        return;

    /* The Mii says the pair, and the parrot answers it for a moment. */
    snprintf(L.said, sizeof L.said, "%s = %s", word(L.m.left[L.m.sel_l], BASE), word(L.m.right[L.m.sel_r], TARGET));
    L.m.said_ok = same_word(L.m.left[L.m.sel_l], L.m.right[L.m.sel_r]);
    L.m.said_at = gfx_frame();
    L.m.said_timer = 80;
    L.talk = 40;

    if (L.m.said_ok) {
        L.m.done_l[L.m.sel_l] = true;
        L.m.done_r[L.m.sel_r] = true;
        L.m.remaining--;
        note_word(L.m.left[L.m.sel_l], true);
    } else {
        L.m.wrong_l = L.m.sel_l;
        L.m.wrong_r = L.m.sel_r;
        L.m.wrong_timer = 24;
        note_word(L.m.left[L.m.sel_l], false);
        if (!L.m.had_mistake) {
            L.m.had_mistake = true;
            L.mistakes++;
        }
    }
    L.m.sel_l = L.m.sel_r = -1;

    if (L.m.remaining == 0) {
        L.ok = true;
        L.phase = PH_FEEDBACK;
        L.talk = 50;
        L.answered = gfx_frame();
        L.done++;
    }
}

static void update_build(void)
{
    Rect r[MAX_TILES];

    layout_answer(r);
    for (int k = 0; k < L.b.nplaced; k++) {
        if (note_hit(r[k], L.b.placed[k])) {
            L.b.used[L.b.placed[k]] = false;
            for (int j = k; j + 1 < L.b.nplaced; j++)
                L.b.placed[j] = L.b.placed[j + 1];
            L.b.nplaced--;
            return;
        }
    }
    for (int i = 0; i < L.b.n; i++) {
        if (!L.b.used[i] && note_hit(L.b.slot[i], i)) {
            L.b.used[i] = true;
            L.b.placed[L.b.nplaced++] = i;
            return;
        }
    }
    if (L.b.nplaced > 0 && (note_hit(R_MAIN, 4) || (g_in.down & KEY_A))) {
        /* said holds every tile with a space after it */
        char *p = L.said;
        for (int k = 0; k < L.b.nplaced; k++) {
            const char *tok = L.b.tok[L.b.placed[k]];
            size_t n = strlen(tok);
            if (k) *p++ = ' ';
            memcpy(p, tok, n);
            p += n;
        }
        *p = '\0';
        resolve(strcmp(L.said, L.b.expect) == 0);
    }
}

static void update_type(void)
{
    if (note_hit(R_SHOW, L.qpos + 1)) {
        resolve(false);
        return;
    }
    if (note_hit(R_TYPE, L.qpos) || (g_in.down & KEY_A)) {
        if (ask_text(L.typed, sizeof L.typed)) {
            bool ok = same_folded(L.typed, L.solution);
            L.spelling = ok && !same_text(L.typed, L.solution);
            snprintf(L.said, sizeof L.said, "%s", L.typed);
            resolve(ok);
        }
        L.wait_release = true;
    }
}

LessonStatus lesson_update(void)
{
    const Exercise *e = &L.q[L.qpos];

    if (L.talk > 0)
        L.talk--;
    /* Whatever closed the keyboard (stylus on OK, a button) must be let go
       first, or it would count as the next tap. */
    if (L.wait_release) {
        if (g_in.held == 0)
            L.wait_release = false;
        return LESSON_RUNNING;
    }

    if (L.paused) {
        if (note_hit(R_QUIT, 1))
            return LESSON_QUIT;
        if (note_hit(R_KEEP, 0) || (g_in.down & (KEY_B | KEY_START)))
            L.paused = false;
        return LESSON_RUNNING;
    }
    if (g_in.down & (KEY_B | KEY_START)) {
        L.paused = true;
        return LESSON_RUNNING;
    }
    if (g_in.down & KEY_Y)
        say_current();

    if (L.phase == PH_FEEDBACK) {
        if (note_hit(R_MAIN, 4) || (g_in.down & KEY_A))
            return advance();
        return LESSON_RUNNING;
    }

    switch (e->type) {
    case EX_CHOICE:
        for (int i = 0; i < 4; i++) {
            if (note_hit(rect_choice(i), L.qpos * 3 + i)) {
                L.picked = i;
                snprintf(L.said, sizeof L.said, "%s", word(e->opts[i], e->reverse ? TARGET : BASE));
                resolve(e->opts[i] == e->item);
                break;
            }
        }
        break;
    case EX_MATCH:
        update_match();
        break;
    case EX_BUILD:
        update_build();
        break;
    case EX_TYPE:
        update_type();
        break;
    }
    return LESSON_RUNNING;
}

/* ---- drawing ------------------------------------------------------------ */

static void instruction(const Exercise *e, char *buf, size_t n)
{
    switch (e->type) {
    case EX_CHOICE:
        if (e->reverse)
            snprintf(buf, n, tr(S_HOW_SAY), lang_name(L.target_lang));
        else
            snprintf(buf, n, "%s", tr(S_WHAT_MEANS));
        break;
    case EX_MATCH:
        snprintf(buf, n, "%s", tr(S_MATCH));
        break;
    case EX_BUILD:
        snprintf(buf, n, tr(S_BUILD), lang_name(L.target_lang));
        break;
    default:
        snprintf(buf, n, tr(S_TYPE), lang_name(L.target_lang));
        break;
    }
}

void lesson_draw_top(void)
{
    const Rect bubble = BUBBLE_AREA;
    const Exercise *e = &L.q[L.qpos];
    char head[96], count[32];
    const char *asked;      /* what the parrot wants to know, chalked on the board */
    bool feedback = L.phase == PH_FEEDBACK;
    bool talking = L.talk > 0;
    bool build = e->type == EX_BUILD;
    bool pair = e->type == EX_MATCH && !feedback && L.m.said_timer > 0;     /* a pair was just tried */
    /* The Mii keeps quiet until the learner has answered, then says that answer. */
    bool answered = (feedback || pair) && L.said[0];
    bool missed = feedback && (!L.ok || L.spelling);
    float fill = L.goal > 0 ? 228.0f * (float)L.done / (float)L.goal : 0.0f;
    u32 chalk = !L.ok ? CHALK_PINK : L.spelling ? CHALK_YELLOW : CHALK_GREEN;
    Mood mood = MOOD_IDLE;
    u32 mood_since = 0, t;

    switch (e->type) {
    case EX_CHOICE:
        asked = word(e->item, e->reverse ? BASE : TARGET);
        break;
    case EX_MATCH:
        snprintf(count, sizeof count, tr(S_OF), L.m.n - L.m.remaining, L.m.n);
        asked = count;
        break;
    case EX_BUILD:
        asked = sentence(e->item, BASE);
        break;
    default:
        asked = word(e->item, BASE);
        break;
    }
    if (feedback) {
        mood = L.ok ? MOOD_HAPPY : MOOD_SAD;
        mood_since = L.answered;
    } else if (pair) {
        mood = L.m.said_ok ? MOOD_HAPPY : MOOD_SAD;
        mood_since = L.m.said_at;
    }

    scene_room();

    /* progress, as a bar drawn in chalk */
    gfx_rect(84, 14, 232, 8, CHALK);
    gfx_rect(86, 16, 228, 4, RGB(0x386B51));
    if (fill > 0.0f)
        gfx_rect(86, 16, fill < 4.0f ? 4.0f : (float)((int)fill / 2 * 2), 4, CHALK_YELLOW);

    /* top line: what to do, then how it went */
    if (feedback) {
        snprintf(head, sizeof head, "%s", tr(!L.ok ? S_ANSWER_IS : L.spelling ? S_SPELLING : S_CORRECT));
        t = scene_write(head, BOARD_CX, 34, BOARD_TEXT_W, 1, 0.5f, chalk, L.answered);
    } else {
        /* the instruction is on the board at once, only what is asked gets written */
        instruction(e, head, sizeof head);
        gfx_text_box(head, BOARD_CX, 34, BOARD_TEXT_W, 1, 0.45f, CHALK_DIM);
        t = L.asked;
    }

    if (missed && build) {
        /* the right sentence needs the room of the one that was asked */
        scene_write(L.solution, BOARD_CX, 80, BOARD_TEXT_W, 3, 0.75f, chalk, t);
    } else {
        scene_write(asked, BOARD_CX, 73, BOARD_TEXT_W, build ? 3 : 2, build ? 0.7f : 0.9f, CHALK,
                    feedback ? L.asked : t);
        if (missed && L.solution[0])
            scene_write(L.solution, BOARD_CX, 114, BOARD_TEXT_W, 1, 0.6f, chalk, t);
    }

    scene_draw(talking && answered, speech_playing() || (talking && !answered), mood, mood_since);

    if (answered) {
        scene_bubble(bubble, TAIL_MII);
        gfx_text_box(L.said, bubble.x + bubble.w / 2, bubble.y + bubble.h / 2, bubble.w - 20,
                     build ? 3 : 2, build ? 0.55f : 0.7f, COL_INK);
    }
}

static void draw_choice(const Exercise *e)
{
    int side = e->reverse ? TARGET : BASE;

    for (int i = 0; i < 4; i++) {
        u32 paper = NOTE_YELLOW, ink = NOTE_INK;
        if (L.phase == PH_FEEDBACK) {
            if (e->opts[i] == e->item) {
                paper = NOTE_GREEN;
            } else if (i == L.picked) {
                paper = NOTE_RED;
            } else {
                paper = NOTE_FADED; ink = NOTE_INK_FADED;
            }
        }
        /* the notes lie differently from one exercise to the next */
        note(rect_choice(i), word(e->opts[i], side), paper, ink, 0.7f, L.qpos * 3 + i);
    }
}

/* paper tells the two languages apart while a note is still in play. */
static void draw_match_side(Rect r, const char *label, u32 paper, int seed, bool done, bool selected, bool wrong)
{
    u32 ink = NOTE_INK;
    if (done) {
        paper = NOTE_FADED; ink = NOTE_INK_FADED;
    } else if (wrong) {
        paper = NOTE_RED;
    } else if (selected) {
        paper = NOTE_ORANGE;
        r.x -= 1; r.y -= 2;     /* picked up */
    }
    note(r, label, paper, ink, 0.55f, seed);
}

static void draw_match(void)
{
    for (int i = 0; i < L.m.n; i++) {
        draw_match_side(rect_left(i), word(L.m.left[i], BASE), NOTE_YELLOW, L.qpos + i,
                        L.m.done_l[i], L.m.sel_l == i, L.m.wrong_l == i);
        draw_match_side(rect_right(i), word(L.m.right[i], TARGET), NOTE_BLUE, L.qpos + i + 6,
                        L.m.done_r[i], L.m.sel_r == i, L.m.wrong_r == i);
    }
}

static void draw_build(void)
{
    const u32 rule = RGB(0x9DB7E8);
    const u32 gone = 0x18101C28u;   /* a faint mark where a word was taken from the bank */
    Rect r[MAX_TILES];
    u32 paper = NOTE_YELLOW;

    /* A sheet of lined paper, with a line under each answer row. */
    note_begin(R_SHEET, NOTE_PAPER, -1);
    for (int i = 1; i <= 3; i++)
        gfx_rect(ROW_LEFT, ANSWER_Y + i * (TILE_H + TILE_GAP) - 2, ROW_RIGHT - ROW_LEFT, 1, rule);
    note_end();

    /* A word keeps its angle when it moves between the bank and the sheet. */
    for (int i = 0; i < L.b.n; i++) {
        if (L.b.used[i])
            gfx_rect(L.b.slot[i].x, L.b.slot[i].y, L.b.slot[i].w, L.b.slot[i].h, gone);
        else
            note(L.b.slot[i], L.b.tok[i], NOTE_YELLOW, NOTE_INK, TILE_SCALE, i);
    }

    if (L.phase == PH_FEEDBACK)
        paper = L.ok ? NOTE_GREEN : NOTE_RED;
    layout_answer(r);
    for (int k = 0; k < L.b.nplaced; k++)
        note(r[k], L.b.tok[L.b.placed[k]], paper, NOTE_INK, TILE_SCALE, L.b.placed[k]);
}

static void draw_type(void)
{
    if (L.phase == PH_INPUT) {
        note(R_TYPE, tr(S_TYPE_BTN), NOTE_ORANGE, NOTE_INK, 0.8f, L.qpos);
        note(R_SHOW, tr(S_SHOW_ANSWER), NOTE_YELLOW, NOTE_INK_SOFT, 0.55f, L.qpos + 1);
    } else if (L.typed[0]) {
        note_begin(R_TYPED, NOTE_PAPER, L.qpos);
        gfx_text_fit(tr(S_YOUR_ANSWER), 160, R_TYPED.y + 26, R_TYPED.w - 30, 0.5f, NOTE_INK_SOFT);
        gfx_text_box(L.typed, 160, R_TYPED.y + 70, R_TYPED.w - 30, 2, 0.8f, NOTE_INK);
        note_end();
    }
}

void lesson_draw_bottom(void)
{
    const Exercise *e = &L.q[L.qpos];

    if (L.paused) {
        note_begin(R_ASK, NOTE_PAPER, 2);
        gfx_text_box(tr(S_QUIT_Q), 160, R_ASK.y + R_ASK.h / 2, R_ASK.w - 30, 3, 0.55f, NOTE_INK);
        note_end();
        note(R_KEEP, tr(S_QUIT_NO), NOTE_GREEN, NOTE_INK, 0.7f, 0);
        note(R_QUIT, tr(S_QUIT_YES), NOTE_RED, NOTE_INK, 0.7f, 1);
        return;
    }

    switch (e->type) {
    case EX_CHOICE:
        draw_choice(e);
        break;
    case EX_MATCH:
        draw_match();
        break;
    case EX_BUILD:
        draw_build();
        break;
    case EX_TYPE:
        draw_type();
        break;
    }

    if (L.phase == PH_FEEDBACK) {
        note(R_MAIN, tr(S_CONTINUE), L.ok ? NOTE_GREEN : NOTE_RED, NOTE_INK, 0.7f, 4);
    } else if (e->type == EX_BUILD) {
        if (L.b.nplaced > 0)
            note(R_MAIN, tr(S_CHECK), NOTE_ORANGE, NOTE_INK, 0.7f, 4);
        else
            note(R_MAIN, tr(S_CHECK), NOTE_FADED, NOTE_INK_FADED, 0.7f, 4);
    }
}

int lesson_xp(void) { return L.xp; }
int lesson_mistakes(void) { return L.mistakes; }
bool lesson_is_practice(void) { return L.practice; }
