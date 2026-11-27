#include "note.h"

#include <math.h>

#define NOTE_FONT FONT_CHALK
#define SKEW 2.2f           /* how far a note's ends leave the level, in pixels at most */
#define MAX_ANGLE 0.04f     /* narrow notes would turn too far for that */
#define SHADOW 0x50101C28u  /* dark brown, mostly see-through */

/* Angle of a note. The shares of SKEW are mixed so that neighbours differ. */
static float angle_of(Rect r, int seed)
{
    static const float k[] = { -1.0f, 0.6f, -0.35f, 0.9f, 0.4f, -0.75f, 1.0f, -0.55f, 0.25f, -0.9f, 0.7f };
    float a;

    if (seed < 0)
        return 0.0f;
    a = k[seed % (int)(sizeof k / sizeof k[0])] * SKEW / (r.w / 2.0f);
    if (a > MAX_ANGLE) a = MAX_ANGLE;
    if (a < -MAX_ANGLE) a = -MAX_ANGLE;
    return a;
}

void note_begin(Rect r, u32 paper, int seed)
{
    /* The bottom right corner is folded over. */
    float f = r.h * 0.16f;
    float x1 = r.x + r.w, y1 = r.y + r.h;

    if (f < 4.0f) f = 4.0f;
    if (f > 9.0f) f = 9.0f;

    gfx_turn(r.x + r.w / 2.0f, r.y + r.h / 2.0f, angle_of(r, seed));
    gfx_rect(r.x + 2.0f, r.y + 3.0f, r.w, r.h, SHADOW);
    /* The pieces overlap by a pixel, or the desk shows through where they meet. */
    gfx_rect(r.x, r.y, r.w, r.h - f, paper);
    gfx_rect(r.x, y1 - f - 1.0f, r.w - f, f + 1.0f, paper);
    gfx_rect(r.x, y1 - 1.5f, r.w - f, 1.5f, gfx_shade(paper, 0.9f));
    gfx_tri(x1 - f - 1.0f, y1 - f - 1.0f, x1, y1 - f - 1.0f, x1 - f - 1.0f, y1, gfx_shade(paper, 0.8f));
    gfx_font(NOTE_FONT);
}

void note_end(void)
{
    gfx_font(FONT_APP);
    gfx_turn_end();
}

void note(Rect r, const char *label, u32 paper, u32 ink, float scale, int seed)
{
    int lines = r.h >= 64.0f ? 3 : r.h >= 40.0f ? 2 : 1;

    note_begin(r, paper, seed);
    if (label)
        gfx_text_box(label, r.x + r.w / 2.0f, r.y + r.h / 2.0f, r.w - 14.0f, lines, scale, ink);
    note_end();
}

bool note_hit(Rect r, int seed)
{
    float a = angle_of(r, seed);
    float c = cosf(a), s = sinf(a);
    /* the middle of the touched pixel, seen from the middle of the note */
    float dx = g_in.tx + 0.5f - (r.x + r.w / 2.0f), dy = g_in.ty + 0.5f - (r.y + r.h / 2.0f);
    /* turned back by the note's angle */
    float x = c * dx + s * dy, y = c * dy - s * dx;

    if (!g_in.tap)
        return false;
    if (x < -r.w / 2.0f || x >= r.w / 2.0f || y < -r.h / 2.0f || y >= r.h / 2.0f)
        return false;
    g_in.tap = false;
    return true;
}

float note_text_width(const char *s, float scale)
{
    float w;

    gfx_font(NOTE_FONT);
    gfx_text_size(s, scale, &w, NULL);
    gfx_font(FONT_APP);
    return w;
}
