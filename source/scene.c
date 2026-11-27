#include "scene.h"

#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "miiface.h"
#include "sprites.h"

#define PX 2.0f             /* screen pixels per art pixel */

/* Where things stand on the top screen. */
#define BOARD_X 56.0f
#define BOARD_Y 2.0f
#define DESK_Y 210.0f
#define DESK_PARROT_X 276.0f
#define MII_X 58.0f
#define FLOOR 220.0f        /* the Mii's drawing is measured from here; its desk hides what is below */
#define PARROT_X 350.0f     /* the parrot's centre line */
#define PARROT_FOOT 226.0f  /* the desk top its perch stands on */

static C3D_Tex s_sheet;     /* all the pixel art, see tools/make_art.py */
static bool s_have_sheet;
static float s_mii_dx, s_parrot_dx;     /* see scene_slide */

/* Mii Maker palettes, in the order the Mii data numbers them. */
static const u32 k_skin[] = {
    RGB(0xFFD3AD), RGB(0xFFB66B), RGB(0xDE7942), RGB(0xFFAA8C), RGB(0xAD5129), RGB(0x632C18),
};
static const u32 k_hair[] = {
    RGB(0x1E1A18), RGB(0x402010), RGB(0x5C180A), RGB(0x7C3A14),
    RGB(0x787880), RGB(0x4E3E10), RGB(0x875818), RGB(0xD0A04A),
};
static const u32 k_eye[] = {
    RGB(0x000000), RGB(0x6C7070), RGB(0x663C2C), RGB(0x605E30), RGB(0x4654A8), RGB(0x387058),
};
static const u32 k_shirt[] = {
    RGB(0xD21E14), RGB(0xFF6E19), RGB(0xFFD820), RGB(0x78D220), RGB(0x007830), RGB(0x0A48B4),
    RGB(0x3CAADE), RGB(0xF55A7D), RGB(0x7328AD), RGB(0x483818), RGB(0xE0E0E0), RGB(0x181814),
};
static const u32 k_mouth[] = {
    RGB(0xD85422), RGB(0xF00C08), RGB(0xF54864), RGB(0xE08A66), RGB(0x8C5040),
};
static const u32 k_glasses[] = {
    RGB(0x181818), RGB(0x603810), RGB(0xA81008), RGB(0x203068), RGB(0xA86000), RGB(0x787068),
};

#define PICK(tab, i) ((tab)[(i) < sizeof(tab) / sizeof((tab)[0]) ? (i) : 0])

static struct {
    char name[40];
    u32 skin, hair, brow, eye, shirt, mouth, frames, beard;
    bool glasses, has_beard, mustache;
    float eye_dx, eye_dy, eye_k, brow_dx, brow_dy, nose_dy, mouth_dy;
} A;

static bool is_light(u32 c)
{
    return (c & 0xFF) * 3 + ((c >> 8) & 0xFF) * 6 + ((c >> 16) & 0xFF) > 1500;
}

static void use_defaults(void)
{
    memset(&A, 0, sizeof A);
    A.skin = k_skin[0];
    A.hair = k_hair[1];
    A.brow = k_hair[1];
    A.eye = k_eye[0];
    A.shirt = COL_TEAL;
    A.mouth = k_mouth[0];
    A.eye_dx = 9.5f;
    A.brow_dx = 9.5f;
    A.eye_k = 1.0f;
}

static void use_mii(const MiiData *m)
{
    u16 name16[11];
    u8 name8[sizeof A.name];
    u32 brow;
    ssize_t n;

    memcpy(name16, m->mii_name, sizeof m->mii_name);
    name16[10] = 0;
    n = utf16_to_utf8(name8, name16, sizeof name8 - 1);
    if (n < 0) n = 0;
    name8[n] = 0;
    memcpy(A.name, name8, (size_t)n + 1);

    A.skin = PICK(k_skin, m->face_style.skinColor);
    A.hair = PICK(k_hair, m->hair_details.color);
    A.brow = PICK(k_hair, m->eyebrow_details.color);
    A.eye = PICK(k_eye, m->eye_details.color);
    A.shirt = PICK(k_shirt, m->mii_details.shirt_color);
    A.mouth = PICK(k_mouth, m->mouth_details.color);
    A.frames = PICK(k_glasses, m->glasses_details.color);
    A.beard = PICK(k_hair, m->beard_details.color);
    A.glasses = m->glasses_details.style != 0;
    A.has_beard = m->beard_details.style != 0;
    A.mustache = m->mustache_details.mustache_style != 0;

    /* libctru's eyebrow bit-fields sit one bit too low from the rotation
       onwards, so the spacing and height are read from the raw word. */
    memcpy(&brow, &m->eyebrow_details, sizeof brow);

    /* Offsets from the Mii Maker defaults, so the face keeps its proportions. */
    A.eye_dx = 9.5f + ((int)m->eye_details.xspacing - 2) * 0.9f;
    A.eye_dy = ((int)m->eye_details.yposition - 12) * 0.8f;
    A.eye_k = 1.0f + ((int)m->eye_details.scale - 4) * 0.08f;
    A.brow_dx = 9.5f + ((int)((brow >> 21) & 0xF) - 2) * 0.9f;
    A.brow_dy = ((int)((brow >> 25) & 0x1F) - 10) * 0.8f;
    A.nose_dy = ((int)m->nose_details.yposition - 9) * 0.6f;
    A.mouth_dy = ((int)m->mustache_details.mouth_yposition - 13) * 0.6f;
}

static void load_sheet(void)
{
    FILE *f = fopen(SHEET_FILE, "rb");
    u8 *buf = NULL;
    long size;
    u16 w, h;

    if (!f)
        return;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size > 0)
        buf = malloc((size_t)size);
    if (buf && fread(buf, 1, (size_t)size, f) == (size_t)size)
        s_have_sheet = gfx_png_texture(buf, (size_t)size, 1024, false, &s_sheet, &w, &h);
    free(buf);
    fclose(f);
}

static void sprite(int id, float x, float y)
{
    Rect src = { k_sprites[id].x, k_sprites[id].y, k_sprites[id].w, k_sprites[id].h };
    gfx_sprite(&s_sheet, src, x, y, PX);
}

void scene_init(void)
{
    FriendMii mii;

    load_sheet();
    use_defaults();
    if (R_FAILED(frdInit(false)))
        return;
    memset(&mii, 0, sizeof mii);
    if (R_SUCCEEDED(FRD_GetMyMii(&mii)) && mii.miiData.version == 3 && mii.miiData.mii_name[0] != 0) {
        use_mii(&mii.miiData);
        miiface_start(&mii);
    }
    frdExit();
}

void scene_poll(void)
{
    miiface_poll();
}

void scene_exit(void)
{
    miiface_exit();
    if (s_have_sheet)
        C3D_TexDelete(&s_sheet);
    s_have_sheet = false;
}

void scene_room(void)
{
    gfx_font(FONT_CHALK);
    if (s_have_sheet) {
        /* The room is wider than the screen, so its shift in 3D shows no edge. */
        gfx_depth(8);
        sprite(SPR_ROOM, -ROOM_PAD * PX, 0);
        gfx_depth(DEPTH_BOARD);
        sprite(SPR_BOARD, BOARD_X, BOARD_Y);
    } else {
        /* Without the art a plain green board keeps the chalk readable. */
        gfx_depth(DEPTH_BOARD);
        gfx_rect(BOARD_X + SURFACE_X * PX, BOARD_Y + SURFACE_Y * PX, SURFACE_W * PX, SURFACE_H * PX, RGB(0x386B51));
    }
}

void scene_desktop(void)
{
    if (s_have_sheet)
        sprite(SPR_DESKTOP, 0, 0);
}

/* Down to a whole art pixel. */
static float snap(float v)
{
    return floorf(v / PX) * PX;
}

u32 scene_write(const char *s, float cx, float cy, float maxw, int maxlines, float scale, u32 c, u32 t0)
{
    int n = s ? gfx_text_chars(s) : 0;
    /* Two frames a letter; a long text hurries to be done in 45. */
    int frames = n * 2 > 45 ? 45 : n * 2;
    int dt = (int)(gfx_frame() - t0);
    float px, py;

    if (n == 0)
        return t0;
    if (dt >= frames) {
        gfx_text_box(s, cx, cy, maxw, maxlines, scale, c);
    } else if (dt >= 0 && gfx_text_box_part(s, cx, cy, maxw, maxlines, scale, c, dt * n / frames, &px, &py)
               && s_have_sheet) {
        /* the chalk, its tip on the end of the line */
        sprite(SPR_CHALK, snap(px - 3.0f), snap(py - 15.0f));
    }
    return t0 + (u32)frames;
}

static void outline(float x, float y, float w, float h, u32 c)
{
    gfx_rect(x, y, w, 1.5f, c);
    gfx_rect(x, y + h - 1.5f, w, 1.5f, c);
    gfx_rect(x, y, 1.5f, h, c);
    gfx_rect(x + w - 1.5f, y, 1.5f, h, c);
}

static void draw_mii(bool talks)
{
    u32 f = gfx_frame();
    float cx = MII_X + s_mii_dx;
    float hy = FLOOR - 64.0f + sinf(f * 0.05f); /* centre of the head */
    float ey = hy + 1.0f + A.eye_dy;
    float by = hy - 10.0f + A.brow_dy;
    float my = hy + 17.0f + A.mouth_dy;
    u32 pupil = A.eye == k_eye[0] ? COL_INK : gfx_shade(A.eye, 0.75f);
    bool blink = f % 190 < 6;
    float open = talks ? 2.0f + 3.0f * fabsf(sinf(f * 0.33f)) : 0.0f;

    /* The rendered picture when there is one, the drawing below otherwise. */
    if (miiface_draw(cx, FLOOR + 4.0f + sinf(f * 0.05f), 112.0f, talks && (f / 7) % 2 == 0))
        return;

    if (by > ey - 8.0f) by = ey - 8.0f; /* brows stay clear of the eyes */

    gfx_rrect(cx - 30, FLOOR - 28, 60, 40, 13, A.shirt);
    gfx_rect(cx - 6, hy + 22, 12, 12, gfx_shade(A.skin, 0.88f));

    /* hair behind the head, the head, then a fringe swept to one side */
    gfx_ellipse(cx, hy - 6, 29.5f, 27, A.hair);
    gfx_ellipse(cx, hy, 27, 29, A.skin);
    gfx_ellipse(cx - 5, hy - 22, 21, 10, A.hair);
    gfx_ellipse(cx + 12, hy - 20, 14, 9, A.hair);

    gfx_rrect(cx - A.brow_dx - 5, by, 10, 2.5f, 1.2f, A.brow);
    gfx_rrect(cx + A.brow_dx - 5, by, 10, 2.5f, 1.2f, A.brow);
    if (blink) {
        gfx_rect(cx - A.eye_dx - 3.5f, ey, 7, 1.5f, COL_INK);
        gfx_rect(cx + A.eye_dx - 3.5f, ey, 7, 1.5f, COL_INK);
    } else {
        gfx_ellipse(cx - A.eye_dx, ey, 3.0f * A.eye_k, 4.2f * A.eye_k, pupil);
        gfx_ellipse(cx + A.eye_dx, ey, 3.0f * A.eye_k, 4.2f * A.eye_k, pupil);
        gfx_circle(cx - A.eye_dx + 1, ey - 1.5f, 1, COL_WHITE);
        gfx_circle(cx + A.eye_dx + 1, ey - 1.5f, 1, COL_WHITE);
    }
    if (A.glasses) {
        outline(cx - A.eye_dx - 7.5f, ey - 7, 15, 14, A.frames);
        outline(cx + A.eye_dx - 7.5f, ey - 7, 15, 14, A.frames);
        gfx_rect(cx - A.eye_dx + 7.5f, ey - 1, 2 * A.eye_dx - 15, 1.5f, A.frames);
    }
    gfx_ellipse(cx, hy + 9 + A.nose_dy, 2.2f, 1.6f, gfx_shade(A.skin, 0.8f));

    if (A.has_beard)
        gfx_ellipse(cx, my + 4, 15, 8, A.beard);
    if (open > 0.0f) {
        gfx_ellipse(cx, my, 5, open, RGB(0x7A1F1F));
    } else if (A.has_beard) {
        gfx_rrect(cx - 6, my - 1, 12, 2.5f, 1, A.mouth);
    } else {
        /* a smile: the lower edge of an ellipse */
        gfx_ellipse(cx, my - 1, 6.5f, 3.5f, A.mouth);
        gfx_ellipse(cx, my - 3, 7.5f, 3.2f, A.skin);
    }
    if (A.mustache)
        gfx_rrect(cx - 9, my - 7, 18, 3.5f, 1.5f, A.beard);

    if (A.name[0])
        gfx_text_fit(A.name, cx, FLOOR - 11, 52, 0.4f, is_light(A.shirt) ? COL_INK : COL_WHITE);
}

/* How long the parrot nods or shakes its head, and how often it starts over
   while its mood lasts, in frames. */
#define NOD 20
#define SHAKE 18
#define TIMES 3
#define MOOD_LOOP 170

static void draw_parrot(bool talks, bool listens, Mood mood, u32 since)
{
    u32 f = gfx_frame();
    u32 t = (f - since) % MOOD_LOOP;
    int pose = HEAD_FRONT, eyes = EYES_OPEN;
    float dx = 0.0f, dy = 0.0f;     /* the head's shift, in art pixels */
    bool flap = false;
    bool beak = talks && (f / 6) % 2 == 0;
    float x = PARROT_X - BODY_CX * PX + s_parrot_dx, y = PARROT_FOOT - BODY_FOOT * PX;

    if (!s_have_sheet)
        return;

    if (mood == MOOD_HAPPY) {
        eyes = EYES_HAPPY;
        if (t < TIMES * NOD) {
            /* down in two steps, up in one */
            u32 p = t % NOD;
            if (p < 4) {
                dy = 1.0f;
            } else if (p < 10) {
                dy = 2.0f;
                pose = HEAD_DOWN;
            } else if (p < 14) {
                dy = 1.0f;
            }
            flap = t < 2 * NOD && (t / 7) % 2 == 0;
        }
    } else if (mood == MOOD_SAD && t < TIMES * SHAKE) {
        /* left, middle, right, middle */
        u32 p = t % SHAKE;
        eyes = EYES_SHUT;
        if (p < 5) {
            pose = HEAD_LEFT;
            dx = -1.0f;
        } else if (p >= 9 && p < 14) {
            pose = HEAD_RIGHT;
            dx = 1.0f;
        }
    } else {
        if ((f + 70) % 230 < 6)
            eyes = EYES_SHUT;
        /* looks over to the Mii while it talks, and now and then */
        if (listens || f % 420 >= 384) {
            pose = HEAD_LEFT;
            dx = -1.0f;
        }
    }

    sprite(flap ? SPR_BODY_FLAP : SPR_BODY, x, y);
    sprite(SPR_HEAD_AT(pose, beak, eyes), x + (HEAD_DX + dx) * PX, y + (HEAD_DY + dy) * PX);
}

void scene_slide(float mii_dx, float parrot_dx)
{
    s_mii_dx = snap(mii_dx);
    s_parrot_dx = snap(parrot_dx);
}

void scene_draw(bool mii_talks, bool parrot_talks, Mood parrot_mood, u32 mood_since)
{
    gfx_font(FONT_APP);
    gfx_depth(-1);
    draw_mii(mii_talks);
    if (s_have_sheet) {
        gfx_depth(-3);
        sprite(SPR_DESK_MII, s_mii_dx, DESK_Y);
        gfx_depth(-2);
        sprite(SPR_DESK_PARROT, DESK_PARROT_X + s_parrot_dx, DESK_Y);
    }
    draw_parrot(parrot_talks, mii_talks && !parrot_talks, parrot_mood, mood_since);
}

/* A box with stepped corners, made of rows that do not overlap, so that a
   see-through colour stays even. */
static void blob(float x, float y, float w, float h, u32 c)
{
    gfx_rect(x + 4, y, w - 8, 2, c);
    gfx_rect(x + 2, y + 2, w - 4, 2, c);
    gfx_rect(x, y + 4, w, h - 8, c);
    gfx_rect(x + 2, y + h - 4, w - 4, 2, c);
    gfx_rect(x + 4, y + h - 2, w - 8, 2, c);
}

void scene_bubble(Rect r, Tail tail)
{
    const u32 shadow = 0x4633221Eu; /* ink, mostly see-through */
    float x = snap(r.x), y = snap(r.y), w = snap(r.w), h = snap(r.h);
    /* The tail is a small staircase with its tip at the bottom, low on the
       Mii's side and high on the parrot's. */
    float ty = tail == TAIL_MII ? y + h - 24 : y + 8;
    float side = tail == TAIL_MII ? x : x + w - 2;
    float dir = tail == TAIL_MII ? -1.0f : 1.0f;

    if (ty > y + h - 14) ty = y + h - 14;

    gfx_font(FONT_APP);
    gfx_depth(DEPTH_BUBBLE);
    blob(x + 2, y + 2, w, h, shadow);
    blob(x, y, w, h, COL_INK);
    for (int i = 0; i < 4; i++) {
        float len = 2.0f * (i + 1) + 2.0f;
        gfx_rect(dir < 0 ? side + 2 - len : side, ty + 2 * i, len, 2, COL_INK);
    }
    gfx_rect(dir < 0 ? side - 8 : side, ty + 8, 10, 2, COL_INK);

    blob(x + 2, y + 2, w - 4, h - 4, COL_WHITE);
    for (int i = 1; i < 4; i++) {
        float len = 2.0f * i + 2.0f;
        gfx_rect(dir < 0 ? side + 2 - len : side, ty + 2 * i, len, 2, COL_WHITE);
    }
}
