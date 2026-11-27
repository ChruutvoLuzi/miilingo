#include "gfx.h"

#include <citro2d.h>
#include <math.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Everything is drawn at one depth value, so later draws cover earlier ones. */
#define Z 0.5f
#define MIN_SCALE 0.35f
#define LINE_H 30.0f /* system font line height at scale 1 */

Input g_in;

static C3D_RenderTarget *s_top_l, *s_top_r, *s_bot;
static C2D_TextBuf s_buf, s_mbuf;
/* The app's own fonts. A font that did not load is NULL, which citro2d takes
   as the system font. */
static C2D_Font s_fonts[FONT_COUNT];
static int s_font;      /* the one in use */
/* How much larger a font is drawn so that its letters match the app font's:
   handwriting has small letters for its line height. */
static const float k_font_size[FONT_COUNT] = { 1.0f, CHALK_SIZE };
static float s_slider; /* 3D slider, 0..1 */
static float s_eye;    /* -1 left image, +1 right image, 0 bottom screen */
static float s_xoff;
static u32 s_frame;
static C3D_Mtx s_view; /* the view before gfx_turn */
static C3D_Mtx s_zoom_view; /* the view before gfx_zoom */

void gfx_init(void)
{
    gfxInitDefault();
    gfxSet3D(true);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    s_top_l = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    s_top_r = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
    s_bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    /* The system font differs between consoles and emulators, so the app
       brings its own. Needs romfsInit() first. */
    s_fonts[FONT_APP] = C2D_FontLoad("romfs:/font.bcfnt");
    s_fonts[FONT_CHALK] = C2D_FontLoad("romfs:/chalk.bcfnt");
    s_buf = C2D_TextBufNew(4096);
    s_mbuf = C2D_TextBufNew(512);
}

void gfx_exit(void)
{
    for (int i = 0; i < FONT_COUNT; i++)
        if (s_fonts[i])
            C2D_FontFree(s_fonts[i]);
    C2D_TextBufDelete(s_mbuf);
    C2D_TextBufDelete(s_buf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
}

void gfx_read_input(void)
{
    touchPosition tp;
    hidScanInput();
    g_in.down = hidKeysDown();
    g_in.held = hidKeysHeld();
    hidTouchRead(&tp);
    g_in.tap = (g_in.down & KEY_TOUCH) != 0;
    g_in.tx = tp.px;
    g_in.ty = tp.py;
}

void gfx_frame_begin(void)
{
    s_slider = osGet3DSliderState();
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TextBufClear(s_buf);
    s_frame++;
}

u32 gfx_frame(void)
{
    return s_frame;
}

bool gfx_top_begin(int eye, u32 bg)
{
    C3D_RenderTarget *t = eye ? s_top_r : s_top_l;
    if (eye && s_slider <= 0.0f)
        return false;
    s_eye = eye ? 1.0f : -1.0f;
    s_xoff = 0.0f;
    s_font = FONT_APP;
    C2D_TargetClear(t, bg);
    C2D_SceneBegin(t);
    return true;
}

void gfx_bottom_begin(u32 bg)
{
    s_eye = 0.0f;
    s_xoff = 0.0f;
    s_font = FONT_APP;
    C2D_TargetClear(s_bot, bg);
    C2D_SceneBegin(s_bot);
}

void gfx_frame_end(void)
{
    C3D_FrameEnd(0);
}

void gfx_depth(float d)
{
    s_xoff = s_eye * d * s_slider * 0.5f;
}

void gfx_rect(float x, float y, float w, float h, u32 c)
{
    C2D_DrawRectSolid(x + s_xoff, y, Z, w, h, c);
}

void gfx_circle(float cx, float cy, float r, u32 c)
{
    C2D_DrawCircleSolid(cx + s_xoff, cy, Z, r, c);
}

void gfx_ellipse(float cx, float cy, float rx, float ry, u32 c)
{
    C2D_DrawEllipseSolid(cx - rx + s_xoff, cy - ry, Z, rx * 2.0f, ry * 2.0f, c);
}

void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c)
{
    C2D_DrawTriangle(x0 + s_xoff, y0, c, x1 + s_xoff, y1, c, x2 + s_xoff, y2, c, Z);
}

void gfx_image(C2D_Image img, float x, float y, float scale)
{
    C2D_DrawImageAt(img, x + s_xoff, y, Z, NULL, scale, scale);
}

u32 gfx_shade(u32 c, float f)
{
    u32 r = (u32)((c & 0xFF) * f), g = (u32)(((c >> 8) & 0xFF) * f), b = (u32)(((c >> 16) & 0xFF) * f);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (c & 0xFF000000u) | (b << 16) | (g << 8) | r;
}

void gfx_turn(float cx, float cy, float angle)
{
    C2D_ViewSave(&s_view);
    C2D_ViewTranslate(cx + s_xoff, cy);
    C2D_ViewRotate(angle);
    C2D_ViewTranslate(-cx - s_xoff, -cy);
}

void gfx_turn_end(void)
{
    C2D_ViewRestore(&s_view);
}

void gfx_zoom(float cx, float cy, float scale)
{
    C2D_ViewSave(&s_zoom_view);
    C2D_ViewTranslate(TOP_W / 2.0f, SCR_H / 2.0f);
    C2D_ViewScale(scale, scale);
    C2D_ViewTranslate(-cx, -cy);
}

void gfx_zoom_end(void)
{
    C2D_ViewRestore(&s_zoom_view);
}

/* Position of a pixel inside one of the 8x8 tiles the GPU stores textures in. */
static u32 tile_index(u32 x, u32 y)
{
    u32 i = 0;
    for (int b = 0; b < 3; b++) {
        i |= ((x >> b) & 1) << (2 * b);
        i |= ((y >> b) & 1) << (2 * b + 1);
    }
    return i;
}

/* Texture sides are powers of two, 8 at least. */
static u32 tex_side(u32 n)
{
    u32 p = 8;
    while (p < n) p <<= 1;
    return p;
}

bool gfx_png_texture(const u8 *png, size_t len, u32 max_side, bool smooth, C3D_Tex *tex, u16 *w, u16 *h)
{
    GPU_TEXTURE_FILTER_PARAM filter = smooth ? GPU_LINEAR : GPU_NEAREST;
    png_image img;
    u8 *px;
    u32 *dst;
    u32 tw, th;

    memset(&img, 0, sizeof img);
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&img, png, len))
        return false;
    img.format = PNG_FORMAT_RGBA;
    if (img.width == 0 || img.height == 0 || img.width > max_side || img.height > max_side) {
        png_image_free(&img);
        return false;
    }
    px = malloc(PNG_IMAGE_SIZE(img));
    if (!px || !png_image_finish_read(&img, NULL, px, 0, NULL)) {
        png_image_free(&img);
        free(px);
        return false;
    }

    tw = tex_side(img.width);
    th = tex_side(img.height);
    if (!C3D_TexInit(tex, (u16)tw, (u16)th, GPU_RGBA8)) {
        free(px);
        return false;
    }
    C3D_TexSetFilter(tex, filter, filter);
    dst = (u32 *)tex->data;
    memset(dst, 0, tw * th * 4);
    /* Row 0 of the texture is the top of the picture (v = 1). */
    for (u32 y = 0; y < img.height; y++) {
        for (u32 x = 0; x < img.width; x++) {
            const u8 *p = px + (y * img.width + x) * 4;
            u32 at = ((y >> 3) * (tw >> 3) + (x >> 3)) * 64 + tile_index(x & 7, y & 7);
            dst[at] = ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
        }
    }
    C3D_TexFlush(tex);
    free(px);

    *w = (u16)img.width;
    *h = (u16)img.height;
    return true;
}

void gfx_sprite(C3D_Tex *tex, Rect src, float x, float y, float scale)
{
    Tex3DS_SubTexture sub;
    C2D_Image img = { tex, &sub };

    sub.width = (u16)src.w;
    sub.height = (u16)src.h;
    sub.left = src.x / tex->width;
    sub.right = (src.x + src.w) / tex->width;
    sub.top = 1.0f - src.y / tex->height;
    sub.bottom = 1.0f - (src.y + src.h) / tex->height;
    /* Whole screen pixels, or the art's pixels come out uneven. */
    C2D_DrawImageAt(img, x + roundf(s_xoff), y, Z, NULL, scale, scale);
}

void gfx_rrect(float x, float y, float w, float h, float r, u32 c)
{
    if (r * 2.0f > h) r = h / 2.0f;
    if (r * 2.0f > w) r = w / 2.0f;
    gfx_rect(x + r, y, w - 2.0f * r, h, c);
    gfx_rect(x, y + r, w, h - 2.0f * r, c);
    gfx_circle(x + r, y + r, r, c);
    gfx_circle(x + w - r, y + r, r, c);
    gfx_circle(x + r, y + h - r, r, c);
    gfx_circle(x + w - r, y + h - r, r, c);
}

void gfx_font(int font)
{
    /* Without the chalk font the board is written in the app font. */
    s_font = s_fonts[font] ? font : FONT_APP;
}

void gfx_text_size(const char *s, float scale, float *w, float *h)
{
    C2D_Text t;
    float tw = 0.0f, th = 0.0f;
    C2D_TextBufClear(s_mbuf);
    C2D_TextFontParse(&t, s_fonts[s_font], s_mbuf, s);
    scale *= k_font_size[s_font];
    C2D_TextGetDimensions(&t, scale, scale, &tw, &th);
    if (w) *w = tw;
    if (h) *h = th;
}

void gfx_text(const char *s, float x, float y, float scale, u32 c, int align)
{
    C2D_Text t;
    u32 flags = C2D_WithColor;
    if (!s || !*s)
        return;
    float k = k_font_size[s_font];

    if (align == AL_CENTER) flags |= C2D_AlignCenter;
    else if (align == AL_RIGHT) flags |= C2D_AlignRight;
    C2D_TextFontParse(&t, s_fonts[s_font], s_buf, s);
    C2D_TextOptimize(&t);
    /* An enlarged font keeps the middle of its line where the caller put it. */
    y -= (k - 1.0f) * LINE_H * scale / 2.0f;
    C2D_DrawText(&t, flags, x + s_xoff, y, Z, scale * k, scale * k, c);
}

void gfx_text_fit(const char *s, float cx, float cy, float maxw, float scale, u32 c)
{
    float w;
    gfx_text_size(s, scale, &w, NULL);
    if (w > maxw && w > 0.0f) {
        scale *= maxw / w;
        if (scale < MIN_SCALE) scale = MIN_SCALE;
    }
    gfx_text(s, cx, cy - LINE_H * scale / 2.0f, scale, c, AL_CENTER);
}

#define BOX_LINES 4
#define BOX_LEN 160

static void copy_str(char *dst, size_t n, const char *src)
{
    size_t len = strlen(src);
    if (len >= n) len = n - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

/* Greedy word wrap. Returns the number of lines and the widest line. */
static int wrap(const char *s, float maxw, float scale, char lines[BOX_LINES][BOX_LEN], float *widest)
{
    char cur[BOX_LEN] = "";
    char cand[BOX_LEN];
    int n = 0;
    float w;
    const char *p = s;

    *widest = 0.0f;
    while (*p) {
        const char *e;
        size_t len, wl;
        while (*p == ' ') p++;
        e = p;
        while (*e && *e != ' ') e++;
        if (e == p)
            break;
        wl = (size_t)(e - p);

        copy_str(cand, sizeof cand, cur);
        len = strlen(cand);
        if (len && len + 1 < sizeof cand) {
            cand[len++] = ' ';
            cand[len] = '\0';
        }
        if (wl > sizeof cand - 1 - len) wl = sizeof cand - 1 - len;
        memcpy(cand + len, p, wl);
        cand[len + wl] = '\0';

        gfx_text_size(cand, scale, &w, NULL);
        if (w > maxw && cur[0] && n < BOX_LINES - 1) {
            copy_str(lines[n++], BOX_LEN, cur);
            cand[0] = '\0';
            wl = (size_t)(e - p);
            if (wl > sizeof cand - 1) wl = sizeof cand - 1;
            memcpy(cand, p, wl);
            cand[wl] = '\0';
        }
        copy_str(cur, sizeof cur, cand);
        p = e;
    }
    if (cur[0])
        copy_str(lines[n++], BOX_LEN, cur);
    for (int i = 0; i < n; i++) {
        gfx_text_size(lines[i], scale, &w, NULL);
        if (w > *widest) *widest = w;
    }
    return n;
}

int gfx_text_chars(const char *s)
{
    int n = 0;
    for (; *s; s++)
        if ((*s & 0xC0) != 0x80)
            n++;
    return n;
}

/* Ends a UTF-8 string after its first n characters. */
static void cut_chars(char *s, int n)
{
    for (; *s; s++) {
        if ((*s & 0xC0) != 0x80 && n-- == 0) {
            *s = 0;
            return;
        }
    }
}

bool gfx_text_box_part(const char *s, float cx, float cy, float maxw, int maxlines, float scale, u32 c,
                       int shown, float *pen_x, float *pen_y)
{
    char lines[BOX_LINES][BOX_LEN];
    float widest, lh, y;
    int n;

    if (!s || !*s)
        return false;
    if (maxlines > BOX_LINES) maxlines = BOX_LINES;
    for (;;) {
        n = wrap(s, maxw, scale, lines, &widest);
        if ((n <= maxlines && widest <= maxw) || scale <= MIN_SCALE)
            break;
        scale *= 0.92f;
    }
    lh = LINE_H * scale;
    y = cy - n * lh / 2.0f;
    for (int i = 0; i < n; i++) {
        int len = gfx_text_chars(lines[i]);

        if (shown >= 0 && shown < len) {
            /* The line this far, starting where the whole line will start. */
            float full, part = 0.0f;
            gfx_text_size(lines[i], scale, &full, NULL);
            cut_chars(lines[i], shown);
            if (shown > 0) {
                gfx_text(lines[i], cx - full / 2.0f, y + i * lh, scale, c, AL_LEFT);
                gfx_text_size(lines[i], scale, &part, NULL);
            }
            if (pen_x) *pen_x = cx - full / 2.0f + part;
            if (pen_y) *pen_y = y + i * lh + lh * 0.8f;
            return true;
        }
        gfx_text(lines[i], cx, y + i * lh, scale, c, AL_CENTER);
        if (shown >= 0)
            shown -= len;
    }
    return false;
}

void gfx_text_box(const char *s, float cx, float cy, float maxw, int maxlines, float scale, u32 c)
{
    gfx_text_box_part(s, cx, cy, maxw, maxlines, scale, c, -1, NULL, NULL);
}

bool gfx_hit(Rect r)
{
    if (!g_in.tap)
        return false;
    if (g_in.tx < r.x || g_in.tx >= r.x + r.w || g_in.ty < r.y || g_in.ty >= r.y + r.h)
        return false;
    g_in.tap = false;
    return true;
}
