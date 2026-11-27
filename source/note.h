/* The bottom screen's sticky notes. Whatever can be tapped is a coloured note
   stuck to the desk; text that is only read lies on white paper. Each note is
   turned a little, so its neighbours need a few pixels of room. Test taps
   with note_hit, which turns the area the same way. */
#ifndef NOTE_H
#define NOTE_H

#include "gfx.h"

/* Papers. */
#define NOTE_YELLOW RGB(0xFFE873)   /* something to choose */
#define NOTE_BLUE   RGB(0xA9DCF6)
#define NOTE_PINK   RGB(0xFFB8D4)
#define NOTE_GREEN  RGB(0xB4EA8C)   /* right, or the way onwards */
#define NOTE_RED    RGB(0xFF9488)   /* wrong */
#define NOTE_ORANGE RGB(0xFFBD6A)   /* picked up, or waiting for a tap */
#define NOTE_FADED  RGB(0xE2D7BA)   /* out of play */
#define NOTE_PAPER  RGB(0xFBF7EC)   /* not a note: white paper for text that is only read */

/* Inks. */
#define NOTE_INK       COL_INK
#define NOTE_INK_SOFT  RGB(0x6F6958)    /* lesser text */
#define NOTE_INK_FADED RGB(0x8F866F)    /* on NOTE_FADED */

/* The paper of a note. What is drawn until note_end lies on it, turned with
   it and written in the handwriting font. Notes with different seeds lie at
   different angles; a negative seed lays the paper straight. */
void note_begin(Rect r, u32 paper, int seed);
void note_end(void);
/* A whole note with its label, which is wrapped and shrunk to fit. */
void note(Rect r, const char *label, u32 paper, u32 ink, float scale, int seed);
/* True when the stylus went down on a note this frame. Takes the r and seed
   the note is drawn with, so the area is turned like the paper. Uses up the
   tap. */
bool note_hit(Rect r, int seed);
/* Width of a label in the handwriting of the notes. */
float note_text_width(const char *s, float scale);

#endif
