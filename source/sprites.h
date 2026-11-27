/* Made by tools/make_art.py. Change the drawings there, not this file. */
#ifndef SPRITES_H
#define SPRITES_H

#define SHEET_FILE "romfs:/gfx/sprites.png"

/* Sizes and anchor points, in art pixels (two screen pixels each). */
#define ROOM_PAD 4        /* the room is this much wider than the screen on each side */
#define SURFACE_X 4       /* the board's writing surface inside its sprite */
#define SURFACE_Y 4
#define SURFACE_W 135
#define SURFACE_H 59
#define DESK_TOP 6        /* row of a desk's surface inside its sprite */
#define BODY_CX 20        /* the parrot's centre line inside the body sprite */
#define BODY_FOOT 43      /* row the perch stands on */
#define HEAD_DX 8         /* the head sprite's place on the body sprite */
#define HEAD_DY (-8)

enum {
    SPR_ROOM,
    SPR_BOARD,
    SPR_DESK_MII,
    SPR_DESK_PARROT,
    SPR_CHALK,
    SPR_BODY,
    SPR_BODY_FLAP,
    SPR_DESKTOP,
    SPR_HEAD,       /* the first of 24 heads, see SPR_HEAD_AT */
    SPR_COUNT = SPR_HEAD + 24
};

enum { HEAD_FRONT, HEAD_LEFT, HEAD_RIGHT, HEAD_DOWN };
enum { EYES_OPEN, EYES_SHUT, EYES_HAPPY };
#define SPR_HEAD_AT(pose, beak_open, eyes) (SPR_HEAD + (pose) * 6 + ((beak_open) ? 3 : 0) + (eyes))

/* Place of each sprite on the sheet. */
static const struct { unsigned short x, y, w, h; } k_sprites[SPR_COUNT] = {
    { 0, 0, 208, 120 },
    { 209, 0, 144, 74 },
    { 354, 0, 62, 20 },
    { 417, 0, 62, 20 },
    { 480, 0, 9, 9 },
    { 0, 121, 40, 44 },
    { 41, 121, 40, 44 },
    { 82, 121, 160, 120 },
    { 243, 121, 24, 26 },
    { 268, 121, 24, 26 },
    { 293, 121, 24, 26 },
    { 318, 121, 24, 26 },
    { 343, 121, 24, 26 },
    { 368, 121, 24, 26 },
    { 393, 121, 24, 26 },
    { 418, 121, 24, 26 },
    { 443, 121, 24, 26 },
    { 468, 121, 24, 26 },
    { 0, 242, 24, 26 },
    { 25, 242, 24, 26 },
    { 50, 242, 24, 26 },
    { 75, 242, 24, 26 },
    { 100, 242, 24, 26 },
    { 125, 242, 24, 26 },
    { 150, 242, 24, 26 },
    { 175, 242, 24, 26 },
    { 200, 242, 24, 26 },
    { 225, 242, 24, 26 },
    { 250, 242, 24, 26 },
    { 275, 242, 24, 26 },
    { 300, 242, 24, 26 },
    { 325, 242, 24, 26 },
};

#endif
