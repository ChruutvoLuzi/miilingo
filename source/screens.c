#include "screens.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#include "content.h"
#include "gfx.h"
#include "lesson.h"
#include "note.h"
#include "save.h"
#include "scene.h"
#include "speech.h"

#define COURSES_PER_PAGE 3
#define UNITS_PER_PAGE 4

/* ---- shared drawing ----------------------------------------------------- */

static u32 s_entered;   /* frame the current screen came up: its board is written from then */

void ui_entered(void)
{
    s_entered = gfx_frame();
}

/* Both diagonals of a flag as bands that stay inside the rectangle. */
static void diagonals(float x, float y, float w, float h, float inset, float t, u32 c)
{
    float l = x + inset, r = x + w - inset;
    gfx_tri(l, y, l + t, y, r, y + h, c);
    gfx_tri(l, y, r, y + h, r - t, y + h, c);
    gfx_tri(r - t, y, r, y, l + t, y + h, c);
    gfx_tri(r - t, y, l + t, y + h, l, y + h, c);
}

void ui_flag(int lang, float x, float y, float w, float h)
{
    const Language *l = &g_langs[lang];
    float t = w / 3.0f, s = h / 3.0f;

    gfx_rect(x - 1, y - 1, w + 2, h + 2, COL_LINE);
    switch (l->flag) {
    case FLAG_ROWS:
        gfx_rect(x, y, w, s, RGB(l->flag_rgb[0]));
        gfx_rect(x, y + s, w, s, RGB(l->flag_rgb[1]));
        gfx_rect(x, y + 2 * s, w, h - 2 * s, RGB(l->flag_rgb[2]));
        break;
    case FLAG_COLUMNS:
        gfx_rect(x, y, t, h, RGB(l->flag_rgb[0]));
        gfx_rect(x + t, y, t, h, RGB(l->flag_rgb[1]));
        gfx_rect(x + 2 * t, y, w - 2 * t, h, RGB(l->flag_rgb[2]));
        break;
    case FLAG_UK: {
        float band = w * 0.16f, thin = w * 0.06f;
        float cross = h * 0.34f, inner = h * 0.2f;
        u32 red = RGB(0xC8102E);
        gfx_rect(x, y, w, h, RGB(0x012169));
        diagonals(x, y, w, h, 0, band, COL_WHITE);
        diagonals(x, y, w, h, (band - thin) / 2, thin, red);
        gfx_rect(x + (w - cross) / 2, y, cross, h, COL_WHITE);
        gfx_rect(x, y + (h - cross) / 2, w, cross, COL_WHITE);
        gfx_rect(x + (w - inner) / 2, y, inner, h, red);
        gfx_rect(x, y + (h - inner) / 2, w, inner, red);
        break;
    }
    default:
        /* no flag known: the language code on a plain badge */
        gfx_rect(x, y, w, h, COL_BLUE);
        gfx_text_fit(l->code, x + w / 2, y + h / 2, w - 4, h / 40.0f, COL_WHITE);
        break;
    }
}

/* One line chalked on the board, centred at height cy. */
static u32 board_line(const char *s, float cy, float scale, u32 c, u32 t0)
{
    return scene_write(s, BOARD_CX, cy, BOARD_TEXT_W, 1, scale, c, t0);
}

static u32 board_streak(float cy, float scale, u32 c, u32 t0)
{
    char buf[64];
    snprintf(buf, sizeof buf, tr(S_STREAK), (int)save_streak());
    return board_line(buf, cy, scale, c, t0);
}

static void arrow(Rect r, bool right, bool enabled)
{
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2, d = right ? 6.0f : -6.0f;
    note_begin(r, enabled ? NOTE_YELLOW : NOTE_FADED, right ? 3 : 5);
    gfx_tri(cx - d, cy - 7, cx - d, cy + 7, cx + d, cy, enabled ? NOTE_INK : NOTE_INK_FADED);
    note_end();
}

/* ---- the unit list of the current course -------------------------------- */

static int *s_list;         /* indices into g_units, one level after the other */
static int s_nlist;
static int *s_first;        /* entry of s_list each page starts with; one more entry holds s_nlist */
static int s_npages;
static int s_page;
static bool s_mix_ok;       /* there are enough finished lessons for a mixed round */

static int list_lessons(int i)
{
    return content_lessons(&g_units[s_list[i]], g_save.app, g_save.target);
}

static bool list_complete(int i)
{
    return save_done(g_units[s_list[i]].id) >= list_lessons(i);
}

static bool same_level(int i, int j)
{
    return strcasecmp(g_units[s_list[i]].level, g_units[s_list[j]].level) == 0;
}

/* Built-in units of a level open one after the other, and the first one of
   every level is open from the start. A user's own sets are always open. */
static bool list_open(int i)
{
    if (g_units[s_list[i]].custom)
        return true;
    for (int j = i - 1; j >= 0 && same_level(j, i); j--)
        if (!g_units[s_list[j]].custom)
            return list_complete(j);
    return true;
}

/* A unit's number within its level. */
static int list_number(int i)
{
    int n = 1;
    for (int j = i - 1; j >= 0 && same_level(j, i); j--)
        n++;
    return n;
}

static int page_first(int p)
{
    return s_first ? s_first[p] : 0;
}

/* The level of the units on the current page; empty when they have none. */
static const char *page_level(void)
{
    return page_first(s_page) < s_nlist ? g_units[s_list[page_first(s_page)]].level : "";
}

/* Collects the units of the current course, level by level in the order the
   levels first come up, and opens the page with the first unit that still
   has lessons. Every level starts on a new page. */
static void units_enter(void)
{
    size_t cap = (size_t)(g_unit_count ? g_unit_count : 1);
    int first = 0, end;

    s_mix_ok = lesson_mix_available();
    free(s_list);
    free(s_first);
    s_list = malloc(cap * sizeof *s_list);
    s_first = malloc((cap + 1) * sizeof *s_first);
    s_nlist = 0;
    s_npages = 0;
    s_page = 0;
    if (!s_list || !s_first) {
        free(s_list);
        free(s_first);
        s_list = s_first = NULL;
        s_npages = 1;
        return;
    }

    for (int u = 0; u < g_unit_count; u++)
        if (content_lessons(&g_units[u], g_save.app, g_save.target) > 0)
            s_list[s_nlist++] = u;

    for (int i = 0; i < s_nlist; i = end) {
        end = i + 1;
        for (int j = end; j < s_nlist; j++) {
            if (same_level(j, i)) {
                int v = s_list[j];
                for (int k = j; k > end; k--)
                    s_list[k] = s_list[k - 1];
                s_list[end++] = v;
            }
        }
        for (int p = i; p < end; p += UNITS_PER_PAGE)
            s_first[s_npages++] = p;
    }
    if (s_npages == 0)
        s_first[s_npages++] = 0;
    s_first[s_npages] = s_nlist;

    while (first < s_nlist - 1 && list_complete(first))
        first++;
    while (s_page + 1 < s_npages && s_first[s_page + 1] <= first)
        s_page++;
}

/* ---- title: the board alone until the learner starts -------------------- */

#define TITLE_ZOOM (4.0f / 3.0f)    /* the board and its frame are as wide as the screen at this size */
#define ZOOM_FRAMES 48      /* widening the view to the whole room */
#define SLIDE_AT 22         /* frame the Mii and the parrot start to slide in */
#define SLIDE_FRAMES 42
#define SLIDE_FROM 150.0f   /* how far outside the screen they start */

static bool s_started;      /* the learner has pressed start */
static u32 s_started_at;    /* frame of that press */
static bool s_from_title;   /* the course list has come up from the title screen */
static u32 s_handoff;       /* frame it did */

static const Rect R_START = { 60, 76, 200, 88 };

/* The app's name across the top of the board. */
static void board_title(void)
{
    const float scale = 1.5f;
    float wmii, wrest, x;

    gfx_text_size("Mii", scale, &wmii, NULL);
    gfx_text_size("lingo", scale, &wrest, NULL);
    x = BOARD_CX - (wmii + wrest) / 2.0f;
    gfx_text("lingo", x + wmii, 13, scale, CHALK, AL_LEFT);
    gfx_depth(-6);
    gfx_text("Mii", x, 13, scale, CHALK_YELLOW, AL_LEFT);
    gfx_depth(DEPTH_BOARD);
}

Screen title_update(void)
{
    /* Buttons only: the circle pad also sets bits in the key state. The first
       frames are left out because a key can read as newly pressed while the
       app is still starting. */
    const u32 buttons = KEY_A | KEY_B | KEY_X | KEY_Y | KEY_L | KEY_R | KEY_START | KEY_SELECT
                        | KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT;

    if (!s_started) {
        if (gfx_frame() > 20 && (g_in.tap || (g_in.down & buttons))) {
            s_started = true;
            s_started_at = gfx_frame();
        }
        return SCR_TITLE;
    }
    if (gfx_frame() - s_started_at < SLIDE_AT + SLIDE_FRAMES)
        return SCR_TITLE;
    s_from_title = true;
    s_handoff = gfx_frame();
    return SCR_HOME;
}

void title_draw_top(void)
{
    float out = 0.0f, in = 0.0f;    /* how far the view has widened and the two have slid in, 0 to 1 */
    float away, zoom;

    if (s_started) {
        float f = (float)(gfx_frame() - s_started_at);
        out = f / ZOOM_FRAMES;
        in = (f - SLIDE_AT) / SLIDE_FRAMES;
        if (out > 1.0f) out = 1.0f;
        if (in < 0.0f) in = 0.0f;
        if (in > 1.0f) in = 1.0f;
    }
    out = out * out * (3.0f - 2.0f * out);                          /* starts and stops gently */
    away = SLIDE_FROM * (1.0f - in) * (1.0f - in) * (1.0f - in);    /* comes to rest gently */

    /* The view keeps the top of the room at the top of the screen, so the
       board sits on its wall and nothing above the room shows. */
    zoom = TITLE_ZOOM + (1.0f - TITLE_ZOOM) * out;
    gfx_zoom(TOP_W / 2.0f, SCR_H / 2.0f / zoom, zoom);
    scene_room();
    board_title();
    if (speech_available())
        board_line(tr(S_TAGLINE), 76, 0.5f, CHALK, 0);
    scene_slide(-away, away);
    scene_draw(false, false, MOOD_IDLE, 0);
    scene_slide(0, 0);
    gfx_zoom_end();
}

void title_draw_bottom(void)
{
    Rect r = R_START;

    if (s_started)
        return;
    r.y += roundf(2.0f * sinf(gfx_frame() * 0.07f));    /* the note bobs a little */
    note(r, tr(S_PRESS_START), NOTE_ORANGE, NOTE_INK, 0.9f, 2);
}

/* ---- home: pick a course ------------------------------------------------ */

static int s_targets[MAX_LANGS];    /* languages with at least one unit from the app language */
static int s_ntargets;
static int s_targets_for = -1;      /* app language the list was made for */
static int s_home_page;

static const Rect R_PROMPT = { 44, 7, 232, 30 };
static const Rect R_APP_LANG = { 24, 194, 220, 36 };
static const Rect R_APP_LANG_SHORT = { 8, 194, 148, 36 };
static const Rect R_GEAR = { 252, 194, 44, 36 };        /* opens the settings */
static const Rect R_GEAR_SHORT = { 162, 194, 44, 36 };
static const Rect R_HOME_PREV = { 212, 194, 46, 36 };
static const Rect R_HOME_NEXT = { 266, 194, 46, 36 };
#define GEAR_SEED 10

static Rect rect_course(int i) { return (Rect){ 12 + i * 101, 52, 94, 114 }; }

static void home_refresh(void)
{
    if (s_targets_for == g_save.app)
        return;
    s_targets_for = g_save.app;
    s_ntargets = 0;
    s_home_page = 0;
    for (int l = 0; l < g_lang_count; l++) {
        if (l == g_save.app)
            continue;
        for (int u = 0; u < g_unit_count; u++) {
            if (content_lessons(&g_units[u], g_save.app, l) > 0) {
                s_targets[s_ntargets++] = l;
                break;
            }
        }
    }
}

static int home_pages(void)
{
    return (s_ntargets + COURSES_PER_PAGE - 1) / COURSES_PER_PAGE;
}

/* The note that opens the settings: a gear wheel. */
static void gear_note(Rect r)
{
    const float in = 6.0f, out = 11.5f, half = 2.7f;    /* a tooth: from, to, half its width */
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2;

    note_begin(r, NOTE_ORANGE, GEAR_SEED);
    for (int i = 0; i < 8; i++) {
        float a = (float)i * 0.7853982f;        /* an eighth of a turn */
        float dx = cosf(a), dy = sinf(a);       /* along the tooth */
        float px = -dy * half, py = dx * half;  /* across it */
        float x0 = cx + dx * in, y0 = cy + dy * in, x1 = cx + dx * out, y1 = cy + dy * out;

        gfx_tri(x0 - px, y0 - py, x0 + px, y0 + py, x1 + px, y1 + py, NOTE_INK);
        gfx_tri(x0 - px, y0 - py, x1 + px, y1 + py, x1 - px, y1 - py, NOTE_INK);
    }
    gfx_circle(cx, cy, 8.5f, NOTE_INK);
    gfx_circle(cx, cy, 3.5f, NOTE_ORANGE);
    note_end();
}

Screen home_update(void)
{
    bool paged;

    home_refresh();
    paged = home_pages() > 1;

    if (g_in.down & KEY_START)
        return SCR_EXIT;

    for (int i = 0; i < COURSES_PER_PAGE; i++) {
        int k = s_home_page * COURSES_PER_PAGE + i;
        if (k < s_ntargets && note_hit(rect_course(i), k)) {
            g_save.target = s_targets[k];
            save_write();
            units_enter();
            return SCR_UNITS;
        }
    }

    if (paged) {
        if (((g_in.down & (KEY_R | KEY_DRIGHT)) || note_hit(R_HOME_NEXT, 3)) && s_home_page + 1 < home_pages())
            s_home_page++;
        if (((g_in.down & (KEY_L | KEY_DLEFT)) || note_hit(R_HOME_PREV, 5)) && s_home_page > 0)
            s_home_page--;
    }

    if (note_hit(paged ? R_APP_LANG_SHORT : R_APP_LANG, 7)) {
        g_save.app = (u8)((g_save.app + 1) % APP_LANGS);
        save_write();
    }
    if ((g_in.down & KEY_SELECT) || note_hit(paged ? R_GEAR_SHORT : R_GEAR, GEAR_SEED))
        return SCR_SETTINGS;
    return SCR_HOME;
}

void home_draw_top(void)
{
    static const char *const hello[] = { "Hello!", "Hallo!", "Ciao!", "Bonjour!" };
    static const Rect bubble = { 190, 158, 104, 34 };
    u32 f = gfx_frame();
    u32 t = s_entered;

    scene_room();
    board_title();

    if (!speech_available())
        t = scene_write(tr(S_NO_SOUND), BOARD_CX, 76, BOARD_TEXT_W, 2, 0.42f, CHALK_PINK, t);
    else if (s_from_title && s_entered == s_handoff)
        board_line(tr(S_TAGLINE), 76, 0.5f, CHALK, 0);  /* the title screen has chalked it already */
    else
        t = board_line(tr(S_TAGLINE), 76, 0.5f, CHALK, t);
    t = board_streak(100, 0.5f, CHALK_YELLOW, t);
    board_line(tr(S_EXIT_HINT), 118, 0.4f, CHALK_DIM, t);

    /* The parrot greets in a different language every two seconds. */
    scene_draw(false, f % 120 < 40, MOOD_IDLE, 0);
    scene_bubble(bubble, TAIL_PARROT);
    gfx_text_fit(hello[(f / 120) % 4], bubble.x + bubble.w / 2, bubble.y + bubble.h / 2,
                 bubble.w - 16, 0.55f, COL_INK);
}

void home_draw_bottom(void)
{
    char buf[64];
    bool paged;

    home_refresh();
    paged = home_pages() > 1;

    note(R_PROMPT, tr(S_HOME_PROMPT), NOTE_PAPER, NOTE_INK, 0.6f, 9);

    for (int i = 0; i < COURSES_PER_PAGE; i++) {
        /* a language keeps its colour on every page */
        static const u32 papers[] = { NOTE_YELLOW, NOTE_PINK, NOTE_BLUE, NOTE_GREEN };
        int k = s_home_page * COURSES_PER_PAGE + i;
        Rect r = rect_course(i);
        float cx = r.x + r.w / 2;
        int l;

        if (k >= s_ntargets)
            break;
        l = s_targets[k];
        note_begin(r, papers[l % 4], k);
        ui_flag(l, cx - 21, r.y + 16, 42, 28);
        gfx_text_fit(lang_name(l), cx, r.y + 66, r.w - 14, 0.7f, NOTE_INK);
        snprintf(buf, sizeof buf, tr(S_XP), (int)save_xp(l));
        gfx_text_fit(buf, cx, r.y + 92, r.w - 14, 0.5f, NOTE_INK_SOFT);
        note_end();
    }

    snprintf(buf, sizeof buf, tr(S_APP_LANG), lang_name(g_save.app));
    note(paged ? R_APP_LANG_SHORT : R_APP_LANG, buf, NOTE_ORANGE, NOTE_INK, 0.55f, 7);
    gear_note(paged ? R_GEAR_SHORT : R_GEAR);
    if (paged) {
        arrow(R_HOME_PREV, false, s_home_page > 0);
        arrow(R_HOME_NEXT, true, s_home_page + 1 < home_pages());
    }
}

/* ---- units: pick a lesson ----------------------------------------------- */

static const Rect R_BACK = { 10, 203, 100, 30 };
static const Rect R_MIX = { 116, 203, 42, 30 };     /* mixed practice, see mix_note */
static const Rect R_PREV = { 164, 203, 44, 30 };
static const Rect R_PAGE = { 216, 207, 42, 22 };    /* a slip of paper with the page number */
static const Rect R_NEXT = { 266, 203, 44, 30 };

static Rect rect_unit(int i) { return (Rect){ 11 + (i % 2) * 155, 6 + (i / 2) * 97, 143, 90 }; }

static int page_count(void)
{
    return s_npages < 1 ? 1 : s_npages;
}

/* The note that starts a mixed round: two arrows that cross, as on a
   shuffle button. */
static void mix_note(Rect r, bool enabled)
{
    const float t = 2.5f;       /* thickness of the lines */
    u32 ink = enabled ? NOTE_INK : NOTE_INK_FADED;
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    float x0 = cx - 13, x1 = cx - 6, x2 = cx + 2, x3 = cx + 8;  /* start, bend, bend, arrow head */

    note_begin(r, enabled ? NOTE_BLUE : NOTE_FADED, 2);
    for (int i = 0; i < 2; i++) {
        /* one line starts high and ends low, the other the other way round */
        float ya = cy + (i ? 5.0f : -5.0f), yb = cy + (i ? -5.0f : 5.0f);

        gfx_rect(x0, ya - t / 2, x1 - x0, t, ink);
        gfx_tri(x1, ya - t / 2, x1, ya + t / 2, x2, yb + t / 2, ink);
        gfx_tri(x1, ya - t / 2, x2, yb + t / 2, x2, yb - t / 2, ink);
        gfx_rect(x2, yb - t / 2, x3 - x2, t, ink);
        gfx_tri(x3, yb - 4.5f, x3, yb + 4.5f, x3 + 6, yb, ink);
    }
    note_end();
}

Screen units_update(void)
{
    if ((g_in.down & KEY_B) || note_hit(R_BACK, 8))
        return SCR_HOME;
    if (s_mix_ok && ((g_in.down & KEY_X) || note_hit(R_MIX, 2)) && lesson_start_mix())
        return SCR_LESSON;
    if (((g_in.down & (KEY_R | KEY_DRIGHT)) || note_hit(R_NEXT, 3)) && s_page + 1 < page_count())
        s_page++;
    if (((g_in.down & (KEY_L | KEY_DLEFT)) || note_hit(R_PREV, 5)) && s_page > 0)
        s_page--;

    for (int i = 0; i < UNITS_PER_PAGE; i++) {
        int k = page_first(s_page) + i;
        if (k < page_first(s_page + 1) && note_hit(rect_unit(i), k) && list_open(k)) {
            if (lesson_start(s_list[k]))
                return SCR_LESSON;
        }
    }
    return SCR_UNITS;
}

void units_draw_top(void)
{
    const Rect bubble = BUBBLE_AREA;
    const CourseSave *c = save_course();
    char buf[64];
    u32 t;

    scene_room();

    ui_flag(g_save.target, BOARD_CX - 27, 20, 54, 36);
    /* the language, and the level of the page that is open */
    if (page_level()[0])
        snprintf(buf, sizeof buf, "%s %s", lang_name(g_save.target), page_level());
    else
        snprintf(buf, sizeof buf, "%s", lang_name(g_save.target));
    t = board_line(buf, 74, 0.9f, CHALK, s_entered);
    snprintf(buf, sizeof buf, tr(S_XP), c ? (int)c->xp : 0);
    t = board_line(buf, 99, 0.5f, CHALK_YELLOW, t);
    board_streak(116, 0.45f, CHALK_DIM, t);

    scene_draw(false, false, MOOD_IDLE, 0);
    scene_bubble(bubble, TAIL_PARROT);
    gfx_text_box(tr(S_UNITS_HINT), bubble.x + bubble.w / 2, bubble.y + bubble.h / 2, bubble.w - 20, 4, 0.42f,
                 COL_INK);
}

void units_draw_bottom(void)
{
    char buf[64];

    for (int i = 0; i < UNITS_PER_PAGE; i++) {
        int k = page_first(s_page) + i;
        Rect r = rect_unit(i);
        const UnitInfo *u;
        bool open, complete;
        int done, lessons;
        u32 paper;

        if (k >= page_first(s_page + 1))
            break;
        u = &g_units[s_list[k]];
        lessons = list_lessons(k);
        done = save_done(u->id);
        if (done > lessons) done = lessons;
        complete = done >= lessons;
        open = list_open(k);
        paper = !open ? NOTE_FADED : complete ? NOTE_GREEN : NOTE_YELLOW;

        note_begin(r, paper, k);
        gfx_circle(r.x + 23, r.y + 24, 14, !open ? COL_GREY_D : complete ? COL_AMBER : COL_TEAL);
        snprintf(buf, sizeof buf, "%d", list_number(k));
        gfx_text_fit(buf, r.x + 23, r.y + 24, 22, 0.55f, COL_WHITE);

        /* the title beside the number, on two lines when it is long */
        gfx_text_box(u->title[g_save.app], r.x + 89, r.y + 24, 94, 2, 0.55f, open ? NOTE_INK : NOTE_INK_FADED);
        if (!open)
            snprintf(buf, sizeof buf, "%s", tr(S_LOCKED));
        else if (complete)
            snprintf(buf, sizeof buf, "%s", tr(S_PRACTICE));
        else
            snprintf(buf, sizeof buf, tr(S_LESSON_N), done + 1, lessons);
        gfx_text(buf, r.x + 12, r.y + 47, 0.45f, open ? NOTE_INK_SOFT : NOTE_INK_FADED, AL_LEFT);

        /* lessons finished, as a bar */
        gfx_rrect(r.x + 12, r.y + 68, r.w - 24, 8, 4, gfx_shade(paper, 0.82f));
        if (done > 0)
            gfx_rrect(r.x + 12, r.y + 68, (r.w - 24) * (float)done / (float)lessons, 8, 4, COL_TEAL);
        note_end();
    }

    note(R_BACK, tr(S_BACK), NOTE_ORANGE, NOTE_INK, 0.55f, 8);
    mix_note(R_MIX, s_mix_ok);
    arrow(R_PREV, false, s_page > 0);
    arrow(R_NEXT, true, s_page + 1 < page_count());
    snprintf(buf, sizeof buf, "%d / %d", s_page + 1, page_count());
    note(R_PAGE, buf, NOTE_PAPER, NOTE_INK_SOFT, 0.5f, -1);
}

/* ---- settings: two switches --------------------------------------------- */

static Rect rect_setting(int i) { return (Rect){ 11 + i * 155, 40, 143, 114 }; }

/* A setting as a note with a switch on it. One that cannot be changed is
   faded and shows the switch off. */
static void setting_note(Rect r, const char *label, bool on, bool usable, int seed)
{
    const float w = 46.0f, h = 22.0f;   /* the switch */
    float cx = r.x + r.w / 2, x = cx - w / 2, y = r.y + 58;

    on = on && usable;
    note_begin(r, usable ? NOTE_YELLOW : NOTE_FADED, seed);
    gfx_text_box(label, cx, r.y + 30, r.w - 14, 2, 0.6f, usable ? NOTE_INK : NOTE_INK_FADED);
    gfx_rrect(x, y, w, h, h / 2, on ? COL_TEAL : COL_GREY_D);
    gfx_circle(on ? x + w - h / 2 : x + h / 2, y + h / 2, h / 2 - 3, COL_WHITE);
    gfx_text_fit(tr(on ? S_ON : S_OFF), cx, r.y + 97, r.w - 14, 0.5f, usable ? NOTE_INK_SOFT : NOTE_INK_FADED);
    note_end();
}

Screen settings_update(void)
{
    if ((g_in.down & (KEY_B | KEY_SELECT)) || note_hit(R_BACK, 8))
        return SCR_HOME;
    /* Without sound there is nothing to switch. */
    if (speech_available() && note_hit(rect_setting(0), 1)) {
        g_save.voice = !g_save.voice;
        save_write();
    }
    if (note_hit(rect_setting(1), 4)) {
        g_save.typing = !g_save.typing;
        save_write();
    }
    return SCR_SETTINGS;
}

void settings_draw_top(void)
{
    u32 t;

    scene_room();
    t = board_line(tr(S_SETTINGS), 30, 0.9f, CHALK, s_entered);
    if (speech_available())
        t = scene_write(tr(S_VOICE_HINT), BOARD_CX, 68, BOARD_TEXT_W, 2, 0.42f, CHALK, t);
    else
        t = scene_write(tr(S_NO_SOUND), BOARD_CX, 68, BOARD_TEXT_W, 2, 0.42f, CHALK_PINK, t);
    scene_write(tr(S_TYPING_HINT), BOARD_CX, 104, BOARD_TEXT_W, 2, 0.42f, CHALK, t);
    scene_draw(false, false, MOOD_IDLE, 0);
}

void settings_draw_bottom(void)
{
    setting_note(rect_setting(0), tr(S_SET_VOICE), g_save.voice, speech_available(), 1);
    setting_note(rect_setting(1), tr(S_SET_TYPING), g_save.typing, true, 4);
    note(R_BACK, tr(S_BACK), NOTE_ORANGE, NOTE_INK, 0.55f, 8);
}

/* ---- result: lesson finished -------------------------------------------- */

static const Rect R_DONE = { 85, 66, 150, 108 };

Screen result_update(void)
{
    if (note_hit(R_DONE, 6) || (g_in.down & KEY_A)) {
        units_enter();
        return SCR_UNITS;
    }
    return SCR_RESULT;
}

void result_draw_top(void)
{
    char buf[64];
    int mistakes = lesson_mistakes();
    u32 t;

    scene_room();

    t = board_line(tr(lesson_is_practice() ? S_DONE_PRACTICE : S_DONE_TITLE), 32, 0.85f, CHALK, s_entered);
    snprintf(buf, sizeof buf, tr(S_XP_GAIN), lesson_xp());
    gfx_depth(-6);
    t = board_line(buf, 70, 1.3f, CHALK_YELLOW, t);
    gfx_depth(DEPTH_BOARD);
    if (mistakes > 0)
        snprintf(buf, sizeof buf, tr(S_MISTAKES), mistakes);
    else
        snprintf(buf, sizeof buf, "%s", tr(S_NO_MISTAKES));
    t = board_line(buf, 102, 0.5f, mistakes > 0 ? CHALK : CHALK_GREEN, t);
    board_streak(118, 0.45f, CHALK_DIM, t);

    scene_draw(false, false, MOOD_HAPPY, s_entered);
}

void result_draw_bottom(void)
{
    note(R_DONE, tr(S_CONTINUE), NOTE_GREEN, NOTE_INK, 0.9f, 6);
}
