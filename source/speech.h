/* Spoken words and sentences.
 *
 * The clips are made on a PC by tools/make_audio.py and stored by language
 * and text. Built-in ones are in romfs:/audio; clips for a user's own sets
 * can be put in sdmc:/3ds/Miilingo/audio, which is looked at first. A text
 * without a clip is simply not spoken.
 */
#ifndef SPEECH_H
#define SPEECH_H

#include <stdbool.h>

/* Starts audio. Returns false when the console has no sound for homebrew
   (no sdmc:/3ds/dspfirm.cdc); every other call then does nothing. */
bool speech_init(void);
void speech_exit(void);
bool speech_available(void);

/* Plays the clip of a text in a language (an index into g_langs), replacing
   whatever is playing. Loading and decoding happen on a background thread. */
void speech_say(int lang, const char *text);
bool speech_playing(void);

#endif
