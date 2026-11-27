/* Drawing and touch helpers on top of citro2d. */
#ifndef GFX_H
#define GFX_H

#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>

#define TOP_W 400
#define BOT_W 320
#define SCR_H 240

/* 0xRRGGBB to the ABGR layout citro2d expects. */
#define RGB(hex) (0xFF000000u | (((u32)(hex) & 0xFFu) << 16) | ((u32)(hex) & 0xFF00u) | (((u32)(hex) >> 16) & 0xFFu))

#define COL_NAVY    RGB(0x1F2A44)
#define COL_NAVY2   RGB(0x2A3859)
#define COL_NAVY3   RGB(0x354670)
#define COL_PAPER   RGB(0xF6F2E9)
#define COL_WHITE   RGB(0xFFFFFF)
#define COL_INK     RGB(0x1E2233)
#define COL_MUTED   RGB(0x7A8194)
#define COL_PALE    RGB(0xC3CADB)
#define COL_LINE    RGB(0xD6CFBF)
#define COL_GHOST   RGB(0xE7E1D3)
#define COL_TEAL    RGB(0x1FA89A)
#define COL_TEAL_D  RGB(0x15786E)
#define COL_CORAL   RGB(0xE8574A)
#define COL_CORAL_D RGB(0xB23B31)
#define COL_AMBER   RGB(0xF5A623)
#define COL_AMBER_D RGB(0xC27F0E)
#define COL_BLUE    RGB(0x3D6FD9)
#define COL_BLUE_D  RGB(0x2A4FA3)
#define COL_GREY    RGB(0xB5B0A3)
#define COL_GREY_D  RGB(0x8F8A7D)
#define COL_WOOD    RGB(0xC49358)   /* the desk of the bottom screen, see scene_desktop */

typedef struct { float x, y, w, h; } Rect;

enum { AL_LEFT, AL_CENTER, AL_RIGHT };

/* The app font for everything, and the handwriting for the blackboard. */
enum { FONT_APP, FONT_CHALK, FONT_COUNT };
#define CHALK_SIZE 1.3f     /* the chalk font is drawn this much larger, see gfx.c */

typedef struct {
    u32 down;   /* buttons pressed this frame */
    u32 held;   /* buttons and stylus currently down */
    bool tap;   /* stylus touched down this frame */
    int tx, ty;
} Input;

extern Input g_in;

void gfx_init(void);
void gfx_exit(void);
void gfx_read_input(void);

void gfx_frame_begin(void);
/* Frames drawn so far, for animation. */
u32 gfx_frame(void);
/* eye 0 is the left image, 1 the right. Returns false when the 3D slider is
   off and the right image does not need drawing. */
bool gfx_top_begin(int eye, u32 bg);
void gfx_bottom_begin(u32 bg);
void gfx_frame_end(void);

/* Stereo depth of whatever is drawn next on the top screen. Positive values
   sit behind the screen, negative values in front of it. */
void gfx_depth(float d);

void gfx_rect(float x, float y, float w, float h, u32 c);
void gfx_rrect(float x, float y, float w, float h, float r, u32 c);
void gfx_circle(float cx, float cy, float r, u32 c);
void gfx_ellipse(float cx, float cy, float rx, float ry, u32 c);
void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c);
void gfx_image(C2D_Image img, float x, float y, float scale);
/* A colour made darker (f below 1) or lighter. */
u32 gfx_shade(u32 c, float f);

/* Everything drawn from here to gfx_turn_end is turned by angle (radians)
   about (cx, cy). Turns do not nest. */
void gfx_turn(float cx, float cy, float angle);
void gfx_turn_end(void);

/* Everything drawn on the top screen from here to gfx_zoom_end is enlarged
   scale times, with (cx, cy) in the middle of the screen. Zooms do not nest. */
void gfx_zoom(float cx, float cy, float scale);
void gfx_zoom_end(void);

/* Decodes a PNG of at most max_side pixels a side into a new texture and
   reports the picture's size. smooth blends pixels when the picture is drawn
   enlarged; pixel art wants it off. The picture starts at the texture's top
   left. Free the texture with C3D_TexDelete. */
bool gfx_png_texture(const u8 *png, size_t len, u32 max_side, bool smooth, C3D_Tex *tex, u16 *w, u16 *h);
/* The part src of a texture, in the picture's pixels, drawn scale times as
   large with its top left at (x, y). */
void gfx_sprite(C3D_Tex *tex, Rect src, float x, float y, float scale);

/* The font of the text drawn next. Each screen starts with FONT_APP. */
void gfx_font(int font);
void gfx_text_size(const char *s, float scale, float *w, float *h);
void gfx_text(const char *s, float x, float y, float scale, u32 c, int align);
/* One line centred on (cx, cy), shrunk until it is no wider than maxw. */
void gfx_text_fit(const char *s, float cx, float cy, float maxw, float scale, u32 c);
/* Word-wrapped block centred on (cx, cy), shrunk until it fits maxw and
   maxlines (up to 4). */
void gfx_text_box(const char *s, float cx, float cy, float maxw, int maxlines, float scale, u32 c);
/* The same block with only its first shown characters drawn, each where it
   will be once the block is complete. Returns true while characters are
   missing, and then sets the pen to the end of the last one, on its baseline.
   A negative shown draws everything. */
bool gfx_text_box_part(const char *s, float cx, float cy, float maxw, int maxlines, float scale, u32 c,
                       int shown, float *pen_x, float *pen_y);
/* Characters in a UTF-8 string. */
int gfx_text_chars(const char *s);

/* True when the stylus went down inside r this frame. Uses up the tap. For a
   note, use note_hit. */
bool gfx_hit(Rect r);

#endif
