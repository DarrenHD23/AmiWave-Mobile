/*
 * AmiWave Mobile: cover art. From an MP3's own ID3v2 picture (APIC / PIC,
 * the front cover first), or looked up in Apple's free directory: a song
 * by its artist and title (what a radio station sends), a podcast by its
 * name; or straight from a picture's address (a podcast's feed gives one).
 * JPEG and PNG, decoded with stb_image, cut to a square and scaled to
 * ART_SIZE. All blocking: the app runs these in a thread.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "aw.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 8192
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include "third_party/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

/* a picture's bytes into ART_SIZE x ART_SIZE 0xFFRRGGBB, the middle square
   of it, box-filtered down */
static uint32_t *decode(const unsigned char *data, long len)
{
    int w, h, n, x, y, side, ox, oy;
    unsigned char *px = stbi_load_from_memory(data, (int)len, &w, &h, &n, 3);
    uint32_t *out;
    if (!px) return NULL;
    out = malloc(sizeof(uint32_t) * ART_SIZE * ART_SIZE);
    if (!out) { stbi_image_free(px); return NULL; }
    side = w < h ? w : h;
    ox = (w - side) / 2;
    oy = (h - side) / 2;
    for (y = 0; y < ART_SIZE; y++) {
        int y0 = oy + y * side / ART_SIZE, y1 = oy + (y + 1) * side / ART_SIZE;
        if (y1 <= y0) y1 = y0 + 1;
        for (x = 0; x < ART_SIZE; x++) {
            int x0 = ox + x * side / ART_SIZE, x1 = ox + (x + 1) * side / ART_SIZE, i, j;
            unsigned long r = 0, g = 0, b = 0, c = 0;
            if (x1 <= x0) x1 = x0 + 1;
            for (j = y0; j < y1; j += (y1 - y0 > 4 ? 2 : 1))
                for (i = x0; i < x1; i += (x1 - x0 > 4 ? 2 : 1)) {
                    const unsigned char *p = px + ((long)j * w + i) * 3;
                    r += p[0]; g += p[1]; b += p[2]; c++;
                }
            out[y * ART_SIZE + x] = 0xFF000000U | (uint32_t)(r / c) << 16 | (uint32_t)(g / c) << 8 | (uint32_t)(b / c);
        }
    }
    stbi_image_free(px);
    return out;
}

static unsigned long syncsafe(const unsigned char *p) { return ((unsigned long)(p[0] & 0x7f) << 21) | ((unsigned long)(p[1] & 0x7f) << 14) | ((unsigned long)(p[2] & 0x7f) << 7) | (p[3] & 0x7f); }
static unsigned long be32(const unsigned char *p) { return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | p[3]; }

/* past a text in encoding enc (0/3 one zero byte, 1/2 two) */
static const unsigned char *skip_str(const unsigned char *p, const unsigned char *e, int enc)
{
    if (enc == 1 || enc == 2) {
        while (p + 1 < e && (p[0] || p[1])) p += 2;
        return p + 2 <= e ? p + 2 : e;
    }
    while (p < e && *p) p++;
    return p < e ? p + 1 : e;
}

uint32_t *art_from_file(const char *path)
{
    SDL_RWops *f;
    unsigned char h[10], *tag;
    long size, pos;
    int ver;
    const unsigned char *best = NULL;
    long best_len = 0;
    int best_type = -1;
    uint32_t *img = NULL;
#ifdef __ANDROID__
    if (!strncmp(path, "content://", 10)) f = aw_android_open(path);
    else
#endif
    f = SDL_RWFromFile(path, "rb");
    if (!f) return NULL;
    if (SDL_RWread(f, h, 1, 10) != 10 || h[0] != 'I' || h[1] != 'D' || h[2] != '3' || h[3] < 2 || h[3] > 4) { SDL_RWclose(f); return NULL; }
    ver = h[3];
    size = (long)syncsafe(h + 6);
    if (size <= 0 || size > 16 * 1024 * 1024) { SDL_RWclose(f); return NULL; }
    tag = malloc((size_t)size);
    if (!tag) { SDL_RWclose(f); return NULL; }
    if ((long)SDL_RWread(f, tag, 1, (size_t)size) != size) { free(tag); SDL_RWclose(f); return NULL; }
    SDL_RWclose(f);
    pos = 0;
    if (ver >= 3 && (h[5] & 0x40) && size > 4) {            /* an extended header */
        long xs = ver == 4 ? (long)syncsafe(tag) : (long)be32(tag) + 4;
        if (xs > 0 && xs < size) pos = xs;
    }
    while (pos + (ver == 2 ? 6 : 10) <= size) {
        const unsigned char *fr = tag + pos, *d, *e;
        long fs, hdr = ver == 2 ? 6 : 10;
        int type = 0, enc;
        if (!fr[0]) break;                                   /* padding */
        fs = ver == 2 ? ((long)fr[3] << 16 | (long)fr[4] << 8 | fr[5]) : ver == 4 ? (long)syncsafe(fr + 4) : (long)be32(fr + 4);
        if (fs <= 0 || pos + hdr + fs > size) break;
        d = fr + hdr;
        e = d + fs;
        if ((ver == 2 && !memcmp(fr, "PIC", 3)) || (ver > 2 && !memcmp(fr, "APIC", 4))) {
            enc = d[0];
            if (ver == 2) d += 4;                            /* encoding, "JPG" */
            else d = skip_str(d + 1, e, 0);                  /* encoding, the MIME type */
            if (d < e) { type = *d; d++; }
            d = skip_str(d, e, enc);                         /* the description */
            if (d < e && (best_type != 3) && (type == 3 || best_type < 0)) {
                best = d; best_len = (long)(e - d); best_type = type;
            }
        }
        pos += hdr + fs;
    }
    if (best) img = decode(best, best_len);
    free(tag);
    return img;
}

uint32_t *art_from_url(const char *url)
{
    long len = 0;
    char *b = aw_http_get(url, &len);
    uint32_t *img;
    if (!b) return NULL;
    img = decode((const unsigned char *)b, len);
    free(b);
    return img;
}

static void url_enc(char *dst, const char *s, long dsize)
{
    static const char hex[] = "0123456789ABCDEF";
    long o = 0;
    for (; *s && o < dsize - 4; s++) {
        unsigned char c = (unsigned char)*s;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')
            dst[o++] = (char)c;
        else if (c == ' ') dst[o++] = '+';
        else { dst[o++] = '%'; dst[o++] = hex[c >> 4]; dst[o++] = hex[c & 15]; }
    }
    dst[o] = 0;
}

/* the first "artworkUrl100" in Apple's answer, as its 600 x 600 version */
static int first_artwork(const char *body, char *out, long outsize)
{
    const char *p = strstr(body, "\"artworkUrl100\"");
    const char *q, *e;
    char *s;
    if (!p) return 0;
    q = strchr(p + 15, '"');
    if (!q) return 0;
    q++;
    e = strchr(q, '"');
    if (!e || e - q >= outsize - 8) return 0;
    memcpy(out, q, (size_t)(e - q));
    out[e - q] = 0;
    while ((s = strstr(out, "\\/")) != NULL) memmove(s, s + 1, strlen(s));
    s = strstr(out, "100x100");
    if (s) { memcpy(s, "600x600", 7); }
    return 1;
}

/* letters and digits only, lower case, without a leading "the": for
   comparing artist names */
static void art_norm(char *out, const char *in, long size)
{
    long n = 0;
    if (!aw_strnicmp(in, "the ", 4)) in += 4;
    for (; *in && n < size - 1; in++) {
        unsigned char c = (unsigned char)*in;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80) out[n++] = (char)c;
    }
    out[n] = 0;
}

/* a JSON string value after key in [p, end), into out (unescaped \/) */
static int json_str(const char *p, const char *end, const char *key, char *out, long size)
{
    const char *k = strstr(p, key), *q, *e;
    char *s;
    if (!k || k >= end) return 0;
    q = strchr(k + strlen(key), '"');
    if (!q || q >= end) return 0;
    q++;
    for (e = q; *e && *e != '"' && e < end; e++) if (*e == '\\' && e[1]) e++;
    if (e - q >= size) return 0;
    memcpy(out, q, (size_t)(e - q));
    out[e - q] = 0;
    while ((s = strstr(out, "\\/")) != NULL) memmove(s, s + 1, strlen(s));
    return 1;
}

/* Apple's directory. A song (artist given): only a result by that artist
   counts, so a wrong cover is never shown; a show: the first */
uint32_t *art_lookup(const char *what, int podcast)
{
    return art_lookup_song(podcast ? NULL : "", what, podcast);
}

uint32_t *art_lookup_song(const char *artist, const char *title, int podcast)
{
    char url[900], term[500], q[600], utf[600], art[600], want[200];
    char *body;
    const char *p;
    long len = 0;
    uint32_t *img = NULL;
    if (!title || !title[0]) return NULL;
    if (artist && artist[0]) snprintf(term, sizeof(term), "%s %s", artist, title);
    else aw_strlcpy(term, title, sizeof(term));
    aw_latin1_to_utf8(utf, term, sizeof(utf));
    url_enc(q, utf, sizeof(q));
    snprintf(url, sizeof(url), "https://itunes.apple.com/search?media=%s&entity=%s&limit=%d&term=%s",
             podcast ? "podcast" : "music", podcast ? "podcast" : "song", artist && artist[0] ? 10 : 1, q);
    body = aw_http_get(url, &len);
    if (!body) return NULL;
    if (!artist || !artist[0]) {
        if (first_artwork(body, art, sizeof(art))) img = art_from_url(art);
        free(body);
        return img;
    }
    {   /* the artist in UTF-8, normalised, as Apple spells names */
        char a8[300];
        aw_latin1_to_utf8(a8, artist, sizeof(a8));
        art_norm(want, a8, sizeof(want));
    }
    p = strstr(body, "\"results\"");
    while (p && want[0] && !img) {
        const char *st = strstr(p, "\"wrapperType\""), *nx;
        char name[300], got[200];
        if (!st) break;
        nx = strstr(st + 13, "\"wrapperType\"");
        if (!nx) nx = st + strlen(st);
        if (json_str(st, nx, "\"artistName\"", name, sizeof(name))) {
            art_norm(got, name, sizeof(got));
            if (got[0] && (strstr(got, want) || strstr(want, got)) &&
                json_str(st, nx, "\"artworkUrl100\"", art, sizeof(art) - 8)) {
                char *s = strstr(art, "100x100");
                if (s) memcpy(s, "600x600", 7);
                img = art_from_url(art);
            }
        }
        p = nx;
        if (!*nx) break;
    }
    free(body);
    return img;
}
