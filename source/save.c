#include "save.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define SAVE_MAGIC 0x474C4433u /* "3DLG" */
#define SAVE_VERSION 2u
#define SAVE_DIR "sdmc:/3ds/Miilingo"
#define SAVE_PATH SAVE_DIR "/save.bin"
#define MAX_COURSES 256
#define MAX_UNITS_SAVED 100000u

/* Bits of FileHead.off. A set bit switches something off, so a file from
   before the settings existed has everything on. */
#define OFF_VOICE 1u
#define OFF_TYPING 2u

/* On disk: FileHead, then for each course a CourseHead and its UnitSaves. */
typedef struct {
    u32 magic;
    u32 version;
    u8 app;
    u8 off;
    u8 pad[2];
    char target[8];
    u32 streak;
    u32 last_day;
    u32 ncourses;
} FileHead;

typedef struct {
    char base[8], target[8];
    u32 xp;
    u32 nunits;
} CourseHead;

SaveState g_save;

static CourseSave *s_courses;
static int s_ncourses;

static void clear(void)
{
    for (int i = 0; i < s_ncourses; i++)
        free(s_courses[i].units);
    free(s_courses);
    s_courses = NULL;
    s_ncourses = 0;
    memset(&g_save, 0, sizeof g_save);
    g_save.target = -1; /* the caller picks one */
    g_save.voice = true;
    g_save.typing = true;
}

static CourseSave *find_course(const char *base, const char *target, bool create)
{
    CourseSave *c;

    for (int i = 0; i < s_ncourses; i++)
        if (strcmp(s_courses[i].base, base) == 0 && strcmp(s_courses[i].target, target) == 0)
            return &s_courses[i];
    if (!create || s_ncourses >= MAX_COURSES)
        return NULL;
    c = realloc(s_courses, (size_t)(s_ncourses + 1) * sizeof *c);
    if (!c)
        return NULL;
    s_courses = c;
    c = &s_courses[s_ncourses++];
    memset(c, 0, sizeof *c);
    snprintf(c->base, sizeof c->base, "%s", base);
    snprintf(c->target, sizeof c->target, "%s", target);
    return c;
}

static bool read_courses(FILE *f, u32 count)
{
    for (u32 i = 0; i < count; i++) {
        CourseHead h;
        CourseSave *c;

        if (fread(&h, sizeof h, 1, f) != 1 || h.nunits > MAX_UNITS_SAVED)
            return false;
        h.base[sizeof h.base - 1] = '\0';
        h.target[sizeof h.target - 1] = '\0';
        c = find_course(h.base, h.target, true);
        if (!c)
            return false;
        c->xp = h.xp;
        if (h.nunits == 0)
            continue;
        c->units = malloc(h.nunits * sizeof *c->units);
        if (!c->units)
            return false;
        c->cap = (int)h.nunits;
        if (fread(c->units, sizeof *c->units, h.nunits, f) != h.nunits)
            return false;
        c->n = (int)h.nunits;
    }
    return true;
}

bool save_load(void)
{
    FILE *f = fopen(SAVE_PATH, "rb");
    FileHead h;
    bool ok;

    clear();
    if (!f)
        return false;
    ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == SAVE_MAGIC && h.version == SAVE_VERSION &&
         h.app < APP_LANGS && h.ncourses <= MAX_COURSES && read_courses(f, h.ncourses);
    fclose(f);
    if (!ok) {
        clear();
        return false;
    }
    h.target[sizeof h.target - 1] = '\0';
    g_save.app = h.app;
    g_save.voice = !(h.off & OFF_VOICE);
    g_save.typing = !(h.off & OFF_TYPING);
    g_save.target = lang_find(h.target);
    g_save.streak = h.streak;
    g_save.last_day = h.last_day;
    return true;
}

void save_write(void)
{
    FileHead h;
    FILE *f;

    mkdir("sdmc:/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    f = fopen(SAVE_PATH, "wb");
    if (!f)
        return;

    memset(&h, 0, sizeof h);
    h.magic = SAVE_MAGIC;
    h.version = SAVE_VERSION;
    h.app = g_save.app;
    h.off = (u8)((g_save.voice ? 0 : OFF_VOICE) | (g_save.typing ? 0 : OFF_TYPING));
    if (g_save.target >= 0 && g_save.target < g_lang_count)
        snprintf(h.target, sizeof h.target, "%s", g_langs[g_save.target].code);
    h.streak = g_save.streak;
    h.last_day = g_save.last_day;
    h.ncourses = (u32)s_ncourses;
    fwrite(&h, sizeof h, 1, f);

    for (int i = 0; i < s_ncourses; i++) {
        const CourseSave *c = &s_courses[i];
        CourseHead ch;

        memset(&ch, 0, sizeof ch);
        memcpy(ch.base, c->base, sizeof ch.base);
        memcpy(ch.target, c->target, sizeof ch.target);
        ch.xp = c->xp;
        ch.nunits = (u32)c->n;
        fwrite(&ch, sizeof ch, 1, f);
        if (c->n > 0)
            fwrite(c->units, sizeof *c->units, (size_t)c->n, f);
    }
    fclose(f);
}

static CourseSave *course_to(int target, bool create)
{
    if (target < 0 || target >= g_lang_count)
        return NULL;
    return find_course(g_langs[g_save.app].code, g_langs[target].code, create);
}

CourseSave *save_course(void)
{
    return course_to(g_save.target, true);
}

u32 save_xp(int target)
{
    const CourseSave *c = course_to(target, false);
    return c ? c->xp : 0;
}

UnitSave *save_unit(u32 id, bool create)
{
    CourseSave *c = course_to(g_save.target, create);
    UnitSave *u;

    if (!c)
        return NULL;
    for (int i = 0; i < c->n; i++)
        if (c->units[i].id == id)
            return &c->units[i];
    if (!create)
        return NULL;
    if (c->n == c->cap) {
        int cap = c->cap ? c->cap * 2 : 16;
        u = realloc(c->units, (size_t)cap * sizeof *u);
        if (!u)
            return NULL;
        c->units = u;
        c->cap = cap;
    }
    u = &c->units[c->n++];
    memset(u, 0, sizeof *u);
    u->id = id;
    return u;
}

int save_done(u32 id)
{
    const UnitSave *u = save_unit(id, false);
    return u ? u->done : 0;
}

/* The 3DS clock is local time, so this changes at local midnight. */
static u32 today(void)
{
    return (u32)(time(NULL) / 86400);
}

u32 save_streak(void)
{
    u32 d = today();
    if (g_save.last_day == d || g_save.last_day + 1 == d)
        return g_save.streak;
    return 0;
}

void save_mark_day(void)
{
    u32 d = today();
    if (g_save.last_day == d && g_save.streak > 0)
        return;
    g_save.streak = (g_save.last_day + 1 == d) ? g_save.streak + 1 : 1;
    g_save.last_day = d;
}
