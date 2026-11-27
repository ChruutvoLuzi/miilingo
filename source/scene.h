/* The top screen's classroom in pixel art: the wall with the blackboard, the
   console owner's Mii at a desk and the parrot that teaches. The Mii is the
   one thing here that is not pixel art. The bottom screen shows the top of
   that desk. */
#ifndef SCENE_H
#define SCENE_H

#include "gfx.h"

typedef enum { MOOD_IDLE, MOOD_HAPPY, MOOD_SAD } Mood;

typedef enum {
    TAIL_MII,       /* spoken by the Mii, on the left */
    TAIL_PARROT     /* spoken by the parrot, on the right */
} Tail;

/* The blackboard's writing surface on the top screen. */
#define BOARD_CX 199.0f
#define BOARD_TOP 10.0f
#define BOARD_BOTTOM 128.0f
#define BOARD_TEXT_W 250.0f     /* widest line that keeps clear of the frame */

/* Chalk colours. */
#define CHALK        RGB(0xFFFFFF)
#define CHALK_DIM    RGB(0xB7D3C2)
#define CHALK_YELLOW RGB(0xFFD067)
#define CHALK_GREEN  RGB(0xC6F08A)
#define CHALK_PINK   RGB(0xFFB3AA)

/* Stereo depths: the board hangs behind the screen, bubbles float in front. */
#define DEPTH_BOARD 5.0f
#define DEPTH_BUBBLE -4.0f

/* Where a speech bubble fits between the two characters. */
#define BUBBLE_AREA ((Rect){ 122, 154, 172, 56 })

/* Reads the owner's Mii from the console and loads the pixel art. */
void scene_init(void);
/* Call once per frame; loads the Mii's picture when it is due. */
void scene_poll(void);
void scene_exit(void);

/* The room and the empty board. Leaves the depth at DEPTH_BOARD and the font
   at FONT_CHALK, so whatever is drawn next is chalked on the board. */
void scene_room(void);
/* The desk top that fills the bottom screen, for the notes of note.h to lie
   on. Without the art the screen keeps the colour it was cleared to, which
   should be COL_WOOD. */
void scene_desktop(void);
/* Text chalked on the board a few letters per frame, starting at frame t0
   (see gfx_frame). Placed like gfx_text_box. Returns the frame it is finished,
   which is where the next text can start. */
u32 scene_write(const char *s, float cx, float cy, float maxw, int maxlines, float scale, u32 c, u32 t0);
/* The Mii, the desks and the parrot. A happy parrot nods and a sad one shakes
   its head, starting at frame mood_since and again every few seconds while
   the mood lasts. Sets its own depths and goes back to FONT_APP. */
void scene_draw(bool mii_talks, bool parrot_talks, Mood parrot_mood, u32 mood_since);
/* Moves the Mii with its desk and the parrot with its desk sideways by this
   many pixels in the scene_draw calls that follow, for sliding them in.
   Set both back to 0 afterwards. */
void scene_slide(float mii_dx, float parrot_dx);
/* Speech bubble with a tail towards the speaker. Leaves the depth at
   DEPTH_BUBBLE and the font at FONT_APP for the text inside. */
void scene_bubble(Rect r, Tail tail);

#endif
