#include "miiface.h"

#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "gfx.h"

#define RENDER_URL "http://mii-unsecure.ariankordi.net/miis/image.png"
#define CACHE_DIR "sdmc:/3ds/Miilingo"
#define TEX 128             /* requested picture size, and the largest one accepted */
#define MAX_PNG (256 * 1024)
#define START_DELAY 3       /* frames drawn before loading, so the screen is not black meanwhile */

enum { FACE_NORMAL, FACE_TALK, FACE_COUNT };

static const char *const k_expression[FACE_COUNT] = { "normal", "normal_open_mouth" };

static CFLStoreData s_mii;
static u32 s_hash;
static int s_countdown;     /* 0 = idle */
static C3D_Tex s_tex[FACE_COUNT];
static Tex3DS_SubTexture s_sub[FACE_COUNT];
static bool s_have[FACE_COUNT];

/* ---- what is sent ------------------------------------------------------- */

static u16 crc16(const u8 *p, size_t n)
{
    u16 crc = 0;
    while (n--) {
        crc ^= (u16)(*p++ << 8);
        for (int i = 0; i < 8; i++)
            crc = (u16)((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
    }
    return crc;
}

/* Keeps the appearance and drops everything that identifies a person or a
   console. The checksum has to match the changed data again. */
static void strip_identity(CFLStoreData *m)
{
    u16 crc;

    m->miiData.system_id = 0;
    memset(m->miiData.mac, 0, sizeof m->miiData.mac);
    memset(m->miiData.mii_name, 0, sizeof m->miiData.mii_name);
    memset(m->miiData.author_name, 0, sizeof m->miiData.author_name);
    m->miiData.mii_name[0] = 'M';
    m->miiData.mii_name[1] = 'i';
    m->miiData.mii_name[2] = 'i';
    crc = crc16((const u8 *)m, sizeof *m - 2);
    m->crc16 = (u16)((crc << 8) | (crc >> 8)); /* stored big-endian */
}

static u32 fnv1a(const u8 *p, size_t n)
{
    u32 h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

/* Base64 with the three characters a URL cannot carry percent-encoded. */
static void base64_url(const u8 *in, size_t n, char *out, size_t cap)
{
    static const char tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t o = 0;

    for (size_t i = 0; i < n && o + 13 < cap; i += 3) {
        u32 v = (u32)in[i] << 16;
        char q[4];
        if (i + 1 < n) v |= (u32)in[i + 1] << 8;
        if (i + 2 < n) v |= in[i + 2];
        q[0] = tab[v >> 18];
        q[1] = tab[(v >> 12) & 63];
        q[2] = i + 1 < n ? tab[(v >> 6) & 63] : '=';
        q[3] = i + 2 < n ? tab[v & 63] : '=';
        for (int k = 0; k < 4; k++) {
            const char *esc = q[k] == '+' ? "%2B" : q[k] == '/' ? "%2F" : q[k] == '=' ? "%3D" : NULL;
            if (esc) {
                memcpy(out + o, esc, 3);
                o += 3;
            } else {
                out[o++] = q[k];
            }
        }
    }
    out[o] = '\0';
}

/* ---- getting the PNG ---------------------------------------------------- */

static void cache_path(int face, char *out, size_t n)
{
    snprintf(out, n, CACHE_DIR "/mii_%08lx_%d.png", (unsigned long)s_hash, face);
}

static u8 *read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    u8 *buf;

    if (!f)
        return NULL;
    buf = malloc(MAX_PNG);
    *len = buf ? fread(buf, 1, MAX_PNG, f) : 0;
    fclose(f);
    if (*len == 0) {
        free(buf);
        return NULL;
    }
    return buf;
}

static void write_file(const char *path, const u8 *data, size_t len)
{
    FILE *f;

    mkdir("sdmc:/3ds", 0777);
    mkdir(CACHE_DIR, 0777);
    f = fopen(path, "wb");
    if (!f)
        return;
    fwrite(data, 1, len, f);
    fclose(f);
}

static bool online(void)
{
    u32 wifi = 0;

    if (R_FAILED(acInit()))
        return false;
    ACU_GetWifiStatus(&wifi);
    acExit();
    return wifi != 0;
}

static u8 *download(int face, size_t *len)
{
    char data[400], url[640];
    httpcContext ctx;
    u32 status = 0, got = 0;
    size_t size = 0;
    u8 *buf;
    Result r;

    base64_url((const u8 *)&s_mii, sizeof s_mii, data, sizeof data);
    snprintf(url, sizeof url,
             RENDER_URL "?data=%s&type=face&width=%d&texResolution=128&resourceType=low"
             "&shaderType=wiiu_blinn&scale=1&expression=%s",
             data, TEX, k_expression[face]);

    if (R_FAILED(httpcOpenContext(&ctx, HTTPC_METHOD_GET, url, 0)))
        return NULL;
    httpcSetKeepAlive(&ctx, HTTPC_KEEPALIVE_DISABLED);
    httpcAddRequestHeaderField(&ctx, "User-Agent", "Miilingo");
    if (R_FAILED(httpcBeginRequest(&ctx)) ||
        R_FAILED(httpcGetResponseStatusCodeTimeout(&ctx, &status, 8000000000ULL)) || status != 200) {
        httpcCloseContext(&ctx);
        return NULL;
    }

    buf = malloc(MAX_PNG);
    if (!buf) {
        httpcCloseContext(&ctx);
        return NULL;
    }
    do {
        r = httpcDownloadData(&ctx, buf + size, MAX_PNG - size, &got);
        size += got;
    } while (r == (Result)HTTPC_RESULTCODE_DOWNLOADPENDING && size < MAX_PNG);
    httpcCloseContext(&ctx);

    if (R_FAILED(r) || size == 0) {
        free(buf);
        return NULL;
    }
    *len = size;
    return buf;
}

/* ---- PNG to texture ----------------------------------------------------- */

static bool load_png(int face, const u8 *data, size_t len)
{
    u16 w, h;

    if (!gfx_png_texture(data, len, TEX, true, &s_tex[face], &w, &h))
        return false;
    s_sub[face].width = w;
    s_sub[face].height = h;
    s_sub[face].left = 0.0f;
    s_sub[face].right = (float)w / s_tex[face].width;
    s_sub[face].top = 1.0f;
    s_sub[face].bottom = 1.0f - (float)h / s_tex[face].height;
    return true;
}

/* ---- public ------------------------------------------------------------- */

void miiface_start(const CFLStoreData *mii)
{
    s_mii = *mii;
    strip_identity(&s_mii);
    s_hash = fnv1a((const u8 *)&s_mii, sizeof s_mii);
    s_countdown = START_DELAY;
}

void miiface_poll(void)
{
    bool net = false, tried_net = false;

    if (s_countdown == 0 || --s_countdown > 0)
        return;

    for (int face = 0; face < FACE_COUNT; face++) {
        char path[96];
        size_t len = 0;
        u8 *png;

        cache_path(face, path, sizeof path);
        png = read_file(path, &len);
        if (!png) {
            if (!tried_net) {
                tried_net = true;
                net = online() && R_SUCCEEDED(httpcInit(0));
            }
            if (!net)
                break;
            png = download(face, &len);
            if (!png)
                break; /* server unreachable: do not wait for the next one too */
            if (load_png(face, png, len)) {
                s_have[face] = true;
                write_file(path, png, len);
            }
        } else if (load_png(face, png, len)) {
            s_have[face] = true;
        }
        free(png);
    }
    if (net)
        httpcExit();
}

bool miiface_draw(float cx, float bottom, float size, bool mouth_open)
{
    int face = mouth_open && s_have[FACE_TALK] ? FACE_TALK : FACE_NORMAL;
    C2D_Image img;
    float scale;

    if (!s_have[face])
        return false;
    img.tex = &s_tex[face];
    img.subtex = &s_sub[face];
    scale = size / (float)s_sub[face].width;
    gfx_image(img, cx - size / 2.0f, bottom - s_sub[face].height * scale, scale);
    return true;
}

void miiface_exit(void)
{
    for (int face = 0; face < FACE_COUNT; face++) {
        if (s_have[face])
            C3D_TexDelete(&s_tex[face]);
        s_have[face] = false;
    }
}
