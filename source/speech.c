#include "speech.h"

#include <3ds.h>
#include <opusfile.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lang.h"

#define RATE 48000                  /* opusfile always decodes to this */
#define MAX_SAMPLES (RATE * 12)     /* longest clip, in mono samples */
#define MAX_FILE (512 * 1024)
#define CHANNEL 0
#define STACK (64 * 1024)
#define TEXT_MAX 200

/* Where clips can be, in the order they are tried. */
static const char *const k_roots[] = { "sdmc:/3ds/Miilingo", "romfs:" };

static struct {
    bool on;
    Thread thread;
    LightEvent wake;
    LightLock lock;
    volatile bool quit;
    bool pending;
    char pending_code[8];
    char pending_text[TEXT_MAX];

    s16 *pcm;                       /* linear memory, as the DSP needs */
    ndspWaveBuf wave;
} S;

/* The same name tools/make_audio.py gives a clip: FNV-1a of the text. */
static u32 fnv1a(const char *s)
{
    u32 h = 2166136261u;
    for (; *s; s++)
        h = (h ^ (u8)*s) * 16777619u;
    return h;
}

static u8 *read_clip(const char *code, const char *text, size_t *len)
{
    u32 h = fnv1a(text);

    for (size_t r = 0; r < sizeof k_roots / sizeof k_roots[0]; r++) {
        char path[160];
        FILE *f;
        long size;
        u8 *buf;

        snprintf(path, sizeof path, "%s/audio/%s/%02lx/%08lx.opus", k_roots[r], code,
                 (unsigned long)(h >> 24), (unsigned long)h);
        f = fopen(path, "rb");
        if (!f)
            continue;
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fseek(f, 0, SEEK_SET);
        buf = size > 0 && size <= MAX_FILE ? malloc((size_t)size) : NULL;
        if (buf && fread(buf, 1, (size_t)size, f) != (size_t)size) {
            free(buf);
            buf = NULL;
        }
        fclose(f);
        if (buf) {
            *len = (size_t)size;
            return buf;
        }
    }
    return NULL;
}

static void play(const char *code, const char *text)
{
    size_t len = 0;
    u8 *file = read_clip(code, text, &len);
    OggOpusFile *of;
    int channels, total = 0;

    ndspChnWaveBufClear(CHANNEL);
    if (!file)
        return;
    of = op_open_memory(file, len, NULL);
    if (!of) {
        free(file);
        return;
    }
    channels = op_channel_count(of, -1) == 2 ? 2 : 1;
    while (total < MAX_SAMPLES) {
        /* op_read gives samples per channel; the buffer counts single values */
        int n = op_read(of, S.pcm + total, MAX_SAMPLES - total, NULL);
        if (n <= 0)
            break;
        total += n * channels;
    }
    op_free(of);
    free(file);
    if (total == 0)
        return;

    ndspChnSetFormat(CHANNEL, channels == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    memset(&S.wave, 0, sizeof S.wave);
    S.wave.data_pcm16 = S.pcm;
    S.wave.nsamples = (u32)(total / channels);
    DSP_FlushDataCache(S.pcm, (u32)total * sizeof(s16));
    ndspChnWaveBufAdd(CHANNEL, &S.wave);
}

static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        LightEvent_Wait(&S.wake);
        if (S.quit)
            break;
        for (;;) {
            char code[sizeof S.pending_code], text[TEXT_MAX];

            LightLock_Lock(&S.lock);
            if (!S.pending) {
                LightLock_Unlock(&S.lock);
                break;
            }
            S.pending = false;
            memcpy(code, S.pending_code, sizeof code);
            memcpy(text, S.pending_text, sizeof text);
            LightLock_Unlock(&S.lock);

            play(code, text);
        }
    }
}

bool speech_init(void)
{
    float mix[12] = { 1.0f, 1.0f };
    s32 prio = 0x30;

    memset(&S, 0, sizeof S);
    if (R_FAILED(ndspInit()))
        return false;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(CHANNEL);
    ndspChnSetInterp(CHANNEL, NDSP_INTERP_LINEAR);
    ndspChnSetRate(CHANNEL, RATE);
    ndspChnSetFormat(CHANNEL, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetMix(CHANNEL, mix);

    S.pcm = linearAlloc(MAX_SAMPLES * sizeof(s16));
    if (!S.pcm) {
        ndspExit();
        return false;
    }
    LightEvent_Init(&S.wake, RESET_ONESHOT);
    LightLock_Init(&S.lock);
    /* One step below the main thread, so drawing never waits for a clip. */
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    S.thread = threadCreate(worker, NULL, STACK, prio + 1, -2, false);
    if (!S.thread) {
        linearFree(S.pcm);
        ndspExit();
        return false;
    }
    S.on = true;
    return true;
}

void speech_exit(void)
{
    if (!S.on)
        return;
    S.quit = true;
    LightEvent_Signal(&S.wake);
    threadJoin(S.thread, U64_MAX);
    threadFree(S.thread);
    ndspChnWaveBufClear(CHANNEL);
    ndspExit();
    linearFree(S.pcm);
    S.on = false;
}

bool speech_available(void)
{
    return S.on;
}

void speech_say(int lang, const char *text)
{
    if (!S.on || !text || !*text || lang < 0 || lang >= g_lang_count)
        return;
    LightLock_Lock(&S.lock);
    snprintf(S.pending_code, sizeof S.pending_code, "%s", g_langs[lang].code);
    snprintf(S.pending_text, sizeof S.pending_text, "%s", text);
    S.pending = true;
    LightLock_Unlock(&S.lock);
    LightEvent_Signal(&S.wake);
}

bool speech_playing(void)
{
    return S.on && ndspChnIsPlaying(CHANNEL);
}
