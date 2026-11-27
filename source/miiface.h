/* A real render of the owner's Mii.
 *
 * Homebrew cannot run Nintendo's Mii renderer, so the picture comes from the
 * community render server that mii-transfer-3ds also uses. It is fetched over
 * Wi-Fi the first time and kept on the SD card afterwards. Only the Mii's
 * appearance is sent: names, console ID and MAC address are blanked first.
 * Without a picture the scene falls back to its own drawing.
 */
#ifndef MIIFACE_H
#define MIIFACE_H

#include <3ds.h>
#include <stdbool.h>

/* Hands over the Mii to render. Nothing is loaded yet. */
void miiface_start(const CFLStoreData *mii);
/* Call once per frame. Loads the pictures a few frames after start, from the
   SD card or else from the network; that one call can take a few seconds. */
void miiface_poll(void);
/* Draws the picture, size pixels square, centred on cx with its lower edge at
   bottom. Returns false when there is no picture to draw. */
bool miiface_draw(float cx, float bottom, float size, bool mouth_open);
void miiface_exit(void);

#endif
