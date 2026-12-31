/*
 * AmiWave desktop: sources. Local MP3 files (ID3 tags, length, seeking)
 * and http / https streams through libcurl (Shoutcast / Icecast titles,
 * .pls / .m3u links followed).
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <curl/curl.h>
#include "aw.h"
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#ifdef __ANDROID__
#include <unistd.h>
#endif

/* where https finds the certificates it trusts */
static void set_ca(CURL *h)
{
#if defined(_WIN32) && defined(CURLSSLOPT_NATIVE_CA)       /* Windows: the system's */
    curl_easy_setopt(h, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_NATIVE_CA);
#elif defined(__ANDROID__)                                  /* the system's folder */
    static const char *dir;
    if (!dir) dir = access("/apex/com.android.conscrypt/cacerts", R_OK) == 0 ?
                    "/apex/com.android.conscrypt/cacerts" : "/system/etc/security/cacerts";
    curl_easy_setopt(h, CURLOPT_CAPATH, dir);
#elif defined(__APPLE__) && TARGET_OS_IPHONE                /* our own copy, in the app */
    static char ca[1200];
    if (!ca[0]) snprintf(ca, sizeof(ca), "%scacert.pem", aw_base_dir());
    curl_easy_setopt(h, CURLOPT_CAINFO, ca);
#else
    {   /* (tests: a CA bundle for a curl built without one) */
        const char *ca = getenv("AW_CAINFO");
        if (ca) curl_easy_setopt(h, CURLOPT_CAINFO, ca);
    }
#endif
}

#define RING_SIZE (4 * 1024 * 1024)      /* minutes of an MP3 read ahead: a dropout is bridged */

/* ---- ID3 tags ----------------------------------------------------------- */

static void id3_text(char *dst, long dsize, const unsigned char *p, long len)
{
    unsigned char enc;
    long i;
    dst[0] = 0;
    if (len < 1) return;
    enc = p[0];
    p++; len--;
    if (enc == 1 || enc == 2) {          /* UTF-16 (with BOM) / UTF-16BE: to UTF-8, then Latin-1 */
        int be = 1;
        char *u = malloc((size_t)len * 2 + 4);
        long o = 0;
        if (!u) return;
        if (enc == 1 && len >= 2) {
            if (p[0] == 0xFF && p[1] == 0xFE) be = 0;
            if ((p[0] == 0xFF && p[1] == 0xFE) || (p[0] == 0xFE && p[1] == 0xFF)) { p += 2; len -= 2; }
        }
        for (i = 0; i + 1 < len; i += 2) {
            unsigned cp = be ? (unsigned)(p[i] << 8) | p[i + 1] : (unsigned)(p[i + 1] << 8) | p[i];
            if (!cp) break;
            if (cp < 0x80) u[o++] = (char)cp;
            else if (cp < 0x800) { u[o++] = (char)(0xC0 | (cp >> 6)); u[o++] = (char)(0x80 | (cp & 0x3F)); }
            else { u[o++] = (char)(0xE0 | (cp >> 12)); u[o++] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[o++] = (char)(0x80 | (cp & 0x3F)); }
        }
        aw_utf8_to_latin1(dst, (const unsigned char *)u, o, dsize);
        free(u);
    } else if (enc == 3 || aw_looks_utf8(p, len)) {
        aw_utf8_to_latin1(dst, p, len, dsize);
    } else {
        long o = 0;
        for (i = 0; i < len && p[i] && o < dsize - 1; i++) dst[o++] = (char)p[i];
        dst[o] = 0;
    }
    aw_trim(dst);
}

static unsigned long be32(const unsigned char *p) { return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | p[3]; }
static unsigned long syncsafe(const unsigned char *p) { return ((unsigned long)(p[0] & 0x7f) << 21) | ((unsigned long)(p[1] & 0x7f) << 14) | ((unsigned long)(p[2] & 0x7f) << 7) | (p[3] & 0x7f); }

static void parse_id3v2(struct DSource *s, const unsigned char *tag, long size, int ver)
{
    long pos = 0;
    while (pos + 10 <= size) {
        const unsigned char *f = tag + pos;
        long fsize, hdr;
        char id[5];
        if (ver == 2) {
            if (pos + 6 > size || f[0] == 0) break;
            memcpy(id, f, 3); id[3] = 0;
            fsize = (f[3] << 16) | (f[4] << 8) | f[5];
            hdr = 6;
        } else {
            if (f[0] == 0) break;
            memcpy(id, f, 4); id[4] = 0;
            fsize = (ver == 4) ? (long)syncsafe(f + 4) : (long)be32(f + 4);
            hdr = 10;
        }
        if (fsize <= 0 || pos + hdr + fsize > size) break;
        if (!strcmp(id, "TIT2") || !strcmp(id, "TT2") || !strcmp(id, "TPE1") || !strcmp(id, "TP1")) {
            /* the frame's own flags: extra bytes before the text, or text we
               can't read (compressed, encrypted); unsynchronised text undone */
            const unsigned char *d = f + hdr;
            long dl = fsize;
            unsigned char fl = ver >= 3 ? f[9] : 0, *un = NULL;
            int skip = 0;
            if (ver == 4) {
                if (fl & 0x0C) skip = 1;
                if (fl & 0x40) { d++; dl--; }
                if (fl & 0x01) { d += 4; dl -= 4; }
                if ((fl & 0x02) && dl > 0 && (un = malloc((size_t)dl)) != NULL) {
                    long i, o = 0;
                    for (i = 0; i < dl; i++) { un[o++] = d[i]; if (d[i] == 0xFF && i + 1 < dl && d[i + 1] == 0) i++; }
                    d = un; dl = o;
                }
            } else if (ver == 3) {
                if (fl & 0xC0) skip = 1;
                if (fl & 0x20) { d++; dl--; }
            }
            if (!skip && dl > 0) {
                if (id[1] == 'I') id3_text(s->title, sizeof(s->title), d, dl);
                else id3_text(s->artist, sizeof(s->artist), d, dl);
            }
            free(un);
        }
        pos += hdr + fsize;
    }
}

static int file_open(struct DSource *s, const char *path)
{
    unsigned char h[10];
    long start = 0, end;
#ifdef __ANDROID__
    if (!strncmp(path, "content://", 10)) s->f = aw_android_open(path);
    else
#endif
    s->f = SDL_RWFromFile(path, "rb");
    if (!s->f) { snprintf(s->error, sizeof(s->error), "Can't open %s", aw_display_name(path)); return -1; }
    if (SDL_RWread(s->f, h, 1, 10) == 10 && h[0] == 'I' && h[1] == 'D' && h[2] == '3') {
        long size = (long)syncsafe(h + 6);
        int ver = h[3];
        start = 10 + size + ((h[5] & 0x10) ? 10 : 0);
        if (size > 0 && size < 4 * 1024 * 1024 && !(h[5] & 0x80)) {
            unsigned char *tag = malloc((size_t)size);
            if (tag) {
                if ((long)SDL_RWread(s->f, tag, 1, (size_t)size) == size) {
                    long skip = 0;
                    if ((h[5] & 0x40) && ver >= 3 && size > 4)
                        skip = (ver == 4) ? (long)syncsafe(tag) : (long)be32(tag) + 4;
                    if (skip < size) parse_id3v2(s, tag + skip, size - skip, ver);
                }
                free(tag);
            }
        }
    }
    /* a second ID3v2 tag right after the first (some taggers add one): its
       picture would be decoded as noise */
    {
        int more;
        for (more = 0; more < 3; more++) {
            unsigned char h2[10];
            SDL_RWseek(s->f, start, RW_SEEK_SET);
            if (SDL_RWread(s->f, h2, 1, 10) != 10 || h2[0] != 'I' || h2[1] != 'D' || h2[2] != '3' || h2[3] < 2 || h2[3] > 4) break;
            start += 10 + (long)syncsafe(h2 + 6) + ((h2[5] & 0x10) ? 10 : 0);
        }
    }
    end = (long)SDL_RWsize(s->f);
    s->audio_start = start;
    s->audio_end = end;
    if (end > 128) {
        unsigned char v1[128];
        SDL_RWseek(s->f, end - 128, RW_SEEK_SET);
        if (SDL_RWread(s->f, v1, 1, 128) == 128 && v1[0] == 'T' && v1[1] == 'A' && v1[2] == 'G') {
            s->audio_end = end - 128;
            if (!s->title[0]) {
                char t[31];
                memcpy(t, v1 + 3, 30); t[30] = 0;
                aw_utf8_to_latin1(s->title, (unsigned char *)t, 30, sizeof(s->title)); aw_trim(s->title);
                memcpy(t, v1 + 33, 30); t[30] = 0;
                aw_utf8_to_latin1(s->artist, (unsigned char *)t, 30, sizeof(s->artist)); aw_trim(s->artist);
            }
        }
    }
    /* an APE tag (and Lyrics3) at the end, before any ID3v1: not audio either
       (played, it's a burst of noise at the end of the song) */
    {
        int pass;
        for (pass = 0; pass < 2; pass++) {
            unsigned char ft[32];
            long e = s->audio_end;
            if (e - s->audio_start < 64) break;
            SDL_RWseek(s->f, e - 32, RW_SEEK_SET);
            if (SDL_RWread(s->f, ft, 1, 32) != 32) break;
            if (!memcmp(ft, "APETAGEX", 8)) {
                long tsz = (long)ft[12] | (long)ft[13] << 8 | (long)ft[14] << 16 | (long)ft[15] << 24;
                long flags = (long)ft[20] | (long)ft[21] << 8 | (long)ft[22] << 16 | (long)ft[23] << 24;
                if (flags & 0x80000000L) tsz += 32;             /* it has a header too */
                if (tsz > 0 && tsz < e - s->audio_start) s->audio_end = e - tsz;
            } else if (!memcmp(ft + 23, "LYRICS200", 9)) {
                long tsz;                                      /* 6 digits before LYRICS200 */
                char d[7];
                memcpy(d, ft + 17, 6); d[6] = 0;
                tsz = atol(d) + 15;
                if (tsz > 15 && tsz < e - s->audio_start) s->audio_end = e - tsz;
            } else break;
        }
    }
    if (s->audio_end > s->audio_start) {
        unsigned char *b = malloc(16384);
        if (b) {
            long n;
            SDL_RWseek(s->f, s->audio_start, RW_SEEK_SET);
            n = (long)SDL_RWread(s->f, b, 1, 16384);
            if (n > 0 && mp3_info(&s->mi, b, n, (unsigned long)(s->audio_end - s->audio_start)) && s->mi.duration_ms)
                s->seekable = 1;
            free(b);
        }
    }
    SDL_RWseek(s->f, s->audio_start, RW_SEEK_SET);
    /* no ID3 title: the file's name, but not for Android's content:// links,
       whose last part is a number (the list keeps its real name) */
    if (!s->title[0] && strncmp(path, "content://", 10)) {
        const char *n = aw_display_name(path);
        if (aw_looks_utf8((const unsigned char *)n, (long)strlen(n)))
            aw_utf8_to_latin1(s->title, (const unsigned char *)n, (long)strlen(n), sizeof(s->title));
        else
            aw_strlcpy(s->title, n, sizeof(s->title));
        {   /* without .mp3 */
            char *dot = strrchr(s->title, '.');
            if (dot && strlen(dot) <= 5) *dot = 0;
        }
    }
    return 0;
}

/* ---- streams -------------------------------------------------------------- */

static void ring_put(struct DSource *s, const unsigned char *d, long n)
{
    /* the caller holds the lock and made room */
    while (n > 0) {
        long tail = (s->rhead + s->rcount) % s->rsize;
        long k = s->rsize - tail;
        if (k > n) k = n;
        memcpy(s->ring + tail, d, (size_t)k);
        s->rcount += k;
        d += k;
        n -= k;
    }
}

static void parse_meta(struct DSource *s)
{
    const char *p = strstr(s->metabuf, "StreamTitle='");
    char text[AW_STR], *dash;
    const char *end;
    if (!p) return;
    p += 13;
    end = strstr(p, "';");
    if (!end) end = p + strlen(p);
    if (end - p > AW_STR - 6) end = p + AW_STR - 6;
    if (aw_looks_utf8((const unsigned char *)p, end - p)) aw_utf8_to_latin1(text, (const unsigned char *)p, end - p, sizeof(text));
    else { memcpy(text, p, (size_t)(end - p)); text[end - p] = 0; }
    aw_trim(text);
    if (!text[0]) return;
    dash = strstr(text, " - ");
    if (dash) {
        *dash = 0;
        aw_strlcpy(s->artist, text, sizeof(s->artist));
        aw_strlcpy(s->title, dash + 3, sizeof(s->title));
        aw_trim(s->artist);
        aw_trim(s->title);
    } else {
        aw_strlcpy(s->title, text, sizeof(s->title));
        aw_strlcpy(s->artist, s->station, sizeof(s->artist));
    }
    s->info_changed = 1;
}

/* raw stream bytes: audio to the ring, metadata parsed (lock held) */
static void feed_raw(struct DSource *s, const unsigned char *d, long n)
{
    long i = 0;
    if (s->metaint <= 0) { ring_put(s, d, n); return; }
    while (i < n) {
        if (s->metastate == 0) {
            long take = n - i;
            if (take > s->metaleft) take = s->metaleft;
            ring_put(s, d + i, take);
            i += take;
            s->metaleft -= take;
            if (s->metaleft == 0) s->metastate = 1;
        } else if (s->metastate == 1) {
            s->metalen = d[i++] * 16;
            s->metapos = 0;
            if (s->metalen == 0) { s->metastate = 0; s->metaleft = s->metaint; }
            else s->metastate = 2;
        } else {
            long take = n - i;
            if (take > s->metalen - s->metapos) take = s->metalen - s->metapos;
            if (s->metapos + take <= 4096) memcpy(s->metabuf + s->metapos, d + i, (size_t)take);
            i += take;
            s->metapos += take;
            if (s->metapos >= s->metalen) {
                s->metabuf[s->metalen < 4096 ? s->metalen : 4096] = 0;
                parse_meta(s);
                s->metastate = 0;
                s->metaleft = s->metaint;
            }
        }
    }
}

struct NetCtx {
    struct DSource *s;
    int playlist;               /* the body is a .pls / .m3u: kept, not played */
    char *body;
    long blen;
    long status;
    int got_body;               /* the first body bytes were checked */
    char icy[2048];             /* an "ICY 200 OK" head (HTTP/0.9 to curl) */
    long icylen;
    long clen, crange_total;    /* this answer's length; "Content-Range: .../total" */
    long resume, skip;          /* asked from byte resume; answered from the start: skip that */
    long fresh;                 /* body bytes this time */
};

static size_t on_header(char *buf, size_t sz, size_t n, void *ud)
{
    struct NetCtx *c = ud;
    struct DSource *s = c->s;
    size_t len = sz * n;
    char line[512], *v;
    if (len >= sizeof(line)) return len;
    memcpy(line, buf, len);
    line[len] = 0;
    aw_trim(line);
    if (!aw_strnicmp(line, "HTTP/", 5) || !aw_strnicmp(line, "ICY ", 4)) {
        /* a new response (after a redirect): start over */
        const char *sp = strchr(line, ' ');
        c->status = sp ? atol(sp + 1) : 0;
        c->clen = c->crange_total = 0;
        c->skip = c->resume && c->status == 200 ? c->resume : 0;   /* the Range ignored */
        SDL_LockMutex(s->lock);
        s->metaint = 0;
        SDL_UnlockMutex(s->lock);
        c->playlist = 0;
        return len;
    }
    v = strchr(line, ':');
    if (!v) return len;
    *v++ = 0;
    while (*v == ' ') v++;
    SDL_LockMutex(s->lock);
    if (!aw_strnicmp(line, "icy-metaint", 12)) { s->metaint = atol(v); s->metaleft = s->metaint; s->metastate = 0; }
    else if (!aw_strnicmp(line, "icy-name", 9)) {
        if (aw_looks_utf8((unsigned char *)v, (long)strlen(v))) aw_utf8_to_latin1(s->station, (unsigned char *)v, (long)strlen(v), sizeof(s->station));
        else aw_strlcpy(s->station, v, sizeof(s->station));
        s->info_changed = 1;
    } else if (!aw_strnicmp(line, "icy-br", 7)) s->bitrate = (unsigned long)atol(v);
    else if (!aw_strnicmp(line, "content-length", 15)) c->clen = atol(v);
    else if (!aw_strnicmp(line, "content-range", 14)) {
        const char *sl = strchr(v, '/');
        if (sl && sl[1] != '*') c->crange_total = atol(sl + 1);
    }
    else if (!aw_strnicmp(line, "content-type", 13)) {
        if (aw_stristr(v, "scpls") || aw_stristr(v, "mpegurl") || aw_stristr(v, "x-mpegurl") || aw_stristr(v, "text/"))
            c->playlist = 1;
    }
    SDL_UnlockMutex(s->lock);
    return len;
}

static size_t on_data(char *buf, size_t sz, size_t n, void *ud)
{
    struct NetCtx *c = ud;
    struct DSource *s = c->s;
    size_t len = sz * n, done = 0;
    if (s->stop) return 0;
    /* Shoutcast 1 answers "ICY 200 OK": curl takes that for HTTP/0.9 and
       hands its header lines over as data. Read them here. */
    if (!c->got_body && (c->icylen || (c->status == 0 && len >= 4 && !memcmp(buf, "ICY ", 4)) ||
                         (c->status == 0 && !c->icylen && len < 4 && !memcmp(buf, "ICY ", len)))) {
        long k = (long)len;
        char *end;
        if (c->icylen + k > (long)sizeof(c->icy) - 1) k = (long)sizeof(c->icy) - 1 - c->icylen;
        memcpy(c->icy + c->icylen, buf, (size_t)k);
        c->icylen += k;
        c->icy[c->icylen] = 0;
        end = strstr(c->icy, "\r\n\r\n");
        if (!end) {
            if (c->icylen >= (long)sizeof(c->icy) - 1) return 0;     /* no end to the head */
            return len;
        }
        {
            long head = (long)(end - c->icy) + 4, used_before = c->icylen - k, i0 = 0, i;
            for (i = 0; i < head; i++)
                if (c->icy[i] == '\n') { on_header(c->icy + i0, 1, (size_t)(i + 1 - i0), c); i0 = i + 1; }
            c->got_body = 1;
            /* the rest of this chunk is audio */
            done = (size_t)(head - used_before);
            if (done > len) done = len;
        }
    }
    c->got_body = 1;
    if (c->status >= 300) return len;   /* an error page (or a redirect's text): not audio */
    if (c->playlist) {                  /* keep the playlist text (small) */
        long m = (long)(len - done);
        if (c->blen + m < 65536) {
            char *b = realloc(c->body, (size_t)(c->blen + m + 1));
            if (!b) return 0;
            c->body = b;
            memcpy(c->body + c->blen, buf + done, (size_t)m);
            c->blen += m;
            c->body[c->blen] = 0;
        }
        return len;
    }
    if (c->skip > 0) {          /* resumed, but it came from the start: past what's had */
        long k = (long)(len - done);
        if (k > c->skip) k = c->skip;
        c->skip -= k;
        done += (size_t)k;
    }
    c->fresh += (long)(len - done);
    while (done < len) {
        long room = 0, k;
        SDL_LockMutex(s->lock);
        while (!s->stop && (room = s->rsize - s->rcount) < 4096)
            SDL_CondWaitTimeout(s->cond, s->lock, 100);
        if (s->stop) { SDL_UnlockMutex(s->lock); return 0; }
        k = (long)(len - done);
        if (k > room) k = room;
        /* metadata never goes to the ring, so feeding k raw bytes needs at most k */
        feed_raw(s, (const unsigned char *)buf + done, k);
        s->got += k;
        s->retrying = 0;
        done += (size_t)k;
        SDL_CondBroadcast(s->cond);
        SDL_UnlockMutex(s->lock);
    }
    return len;
}

static int on_progress(void *ud, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d)
{
    struct NetCtx *x = ud;
    (void)a; (void)b; (void)c; (void)d;
    return x->s->stop ? 1 : 0;
}

/* the first stream address in a .pls or .m3u body */
static int playlist_first_url(const char *body, char *out, long size)
{
    const char *p = body;
    while (p && *p) {
        const char *line = p, *e = line, *v = line;
        while (*e && *e != '\r' && *e != '\n') e++;
        if (!aw_strnicmp(line, "File", 4)) { v = strchr(line, '='); v = (v && v < e) ? v + 1 : e; }
        while (*v == ' ') v++;
        if (!aw_strnicmp(v, "http://", 7) || !aw_strnicmp(v, "https://", 8)) {
            long l = (long)(e - v);
            if (l >= size) l = size - 1;
            memcpy(out, v, (size_t)l);
            out[l] = 0;
            aw_trim(out);
            return 1;
        }
        p = e;
        while (*p == '\r' || *p == '\n') p++;
    }
    return 0;
}

static CURL *new_easy(const char *url, struct NetCtx *c)
{
    CURL *h = curl_easy_init();
    static struct curl_slist *hdrs;
    if (!h) return NULL;
    if (!hdrs) hdrs = curl_slist_append(NULL, "Icy-MetaData: 1");
    curl_easy_setopt(h, CURLOPT_URL, url);
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(h, CURLOPT_USERAGENT, "AmiWave/" AW_VERSION);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);       /* nothing at all for 20 s: give up */
    curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, on_header);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, c);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, on_data);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, c);
    curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, on_progress);
    curl_easy_setopt(h, CURLOPT_XFERINFODATA, c);
    curl_easy_setopt(h, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
    /* Shoutcast v1 answers "ICY 200 OK" */
    curl_easy_setopt(h, CURLOPT_HTTP09_ALLOWED, 1L);
    set_ca(h);
    return h;
}

static int net_thread(void *ud)
{
    struct DSource *s = ud;
    char url[1024];
    int hops;
    aw_strlcpy(url, s->url, sizeof(url));
    for (hops = 0; hops < 4; hops++) {
        struct NetCtx c;
        CURL *h;
        CURLcode r;
        memset(&c, 0, sizeof(c));
        c.s = s;
        /* a link that says it is a playlist by its name */
        {
            const char *q = strchr(url, '?'), *e = q ? q : url + strlen(url);
            if (e - url > 4 && (!aw_strnicmp(e - 4, ".pls", 4) || !aw_strnicmp(e - 4, ".m3u", 4) || (e - url > 5 && !aw_strnicmp(e - 5, ".m3u8", 5))))
                c.playlist = 1;
        }
        h = new_easy(url, &c);
        if (!h) break;
        r = curl_easy_perform(h);
        curl_easy_cleanup(h);
        if (!c.playlist && !s->stop) {
            /* the answer ended: all of it, or broken off? Broken: connect
               again, quietly, for a few minutes. A file goes on where it
               stopped (a Range); a live stream just goes on */
            int fails = 0;
            long wait = 500;
            if (!s->total) s->total = c.crange_total ? c.crange_total : c.clen > 0 && c.status == 200 ? c.clen : 0;
            while (!s->stop) {
                int broke = r != CURLE_OK || c.status >= 500 || c.status == 0 ||
                            (s->total > 0 && s->got < s->total) ||
                            s->metaint > 0;     /* a radio station hung up: it goes on */
                int live = s->total == 0 || s->metaint > 0;
                char rg[48];
                if (!broke || (c.status >= 400 && c.status < 500)) break;
                if (s->got == 0 && fails >= 3) break;           /* never got going: an error */
                if (c.fresh > 0) { fails = 0; wait = 500; }     /* it played some: count again */
                if (++fails > 30) break;                        /* minutes without a byte */
                s->retrying = 1;
                {
                    long t;
                    for (t = 0; t < wait && !s->stop; t += 50) SDL_Delay(50);
                }
                if (wait < 8000) wait *= 2;
                if (s->stop) break;
                free(c.body);
                memset(&c, 0, sizeof(c));
                c.s = s;
                h = new_easy(url, &c);
                if (!h) break;
                if (!live && s->got > 0) {
                    snprintf(rg, sizeof(rg), "%ld-", s->got);
                    curl_easy_setopt(h, CURLOPT_RANGE, rg);
                    c.resume = s->got;
                }
                SDL_LockMutex(s->lock);
                if (live) { s->metaint = 0; s->metastate = 0; }
                SDL_UnlockMutex(s->lock);
                r = curl_easy_perform(h);
                curl_easy_cleanup(h);
            }
            s->retrying = 0;
        }
        if (c.playlist && c.body) {
            char next[1024];
            int ok = playlist_first_url(c.body, next, sizeof(next));
            free(c.body);
            if (ok && !s->stop) { aw_strlcpy(url, next, sizeof(url)); continue; }
            SDL_LockMutex(s->lock);
            aw_strlcpy(s->error, "No stream address in the playlist", sizeof(s->error));
            s->err = 1;
            s->eof = 1;
            SDL_CondBroadcast(s->cond);
            SDL_UnlockMutex(s->lock);
            return 0;
        }
        free(c.body);
        SDL_LockMutex(s->lock);
        if (r != CURLE_OK && !s->stop) {
            snprintf(s->error, sizeof(s->error), "%s", curl_easy_strerror(r));
            s->err = 1;
        } else if (c.status >= 400) {
            snprintf(s->error, sizeof(s->error), "The server answered %ld", c.status);
            s->err = 1;
        }
        s->eof = 1;
        SDL_CondBroadcast(s->cond);
        SDL_UnlockMutex(s->lock);
        return 0;
    }
    SDL_LockMutex(s->lock);
    aw_strlcpy(s->error, "Too many playlist links", sizeof(s->error));
    s->err = s->eof = 1;
    SDL_CondBroadcast(s->cond);
    SDL_UnlockMutex(s->lock);
    return 0;
}

static int curl_ready;

/* once, at the start, before any thread uses the network (curl_global_init
   isn't safe to call from two threads at once) */
void aw_net_init(void)
{
    if (!curl_ready) { curl_global_init(CURL_GLOBAL_DEFAULT); curl_ready = 1; }
}

int dsrc_open(struct DSource *s, const char *location, volatile int *abort_flag)
{
    memset(s, 0, sizeof(*s));
    if (aw_strnicmp(location, "http://", 7) && aw_strnicmp(location, "https://", 8))
        return file_open(s, location);
    if (!curl_ready) { curl_global_init(CURL_GLOBAL_DEFAULT); curl_ready = 1; }
    s->is_net = 1;
    s->rsize = RING_SIZE;
    s->ring = malloc((size_t)s->rsize);
    s->lock = SDL_CreateMutex();
    s->cond = SDL_CreateCond();
    if (!s->ring || !s->lock || !s->cond) { aw_strlcpy(s->error, "Out of memory", sizeof(s->error)); return -1; }
    aw_strlcpy(s->url, location, sizeof(s->url));
    s->thread = SDL_CreateThread(net_thread, "AmiWave network", s);
    if (!s->thread) { aw_strlcpy(s->error, "Can't start the network", sizeof(s->error)); return -1; }
    /* until the first bytes (or an error) */
    SDL_LockMutex(s->lock);
    while (!s->rcount && !s->eof && !(abort_flag && *abort_flag))
        SDL_CondWaitTimeout(s->cond, s->lock, 100);
    SDL_UnlockMutex(s->lock);
    if (abort_flag && *abort_flag) return -2;
    if (!s->rcount && s->err) return -1;
    if (!s->title[0] && s->station[0]) aw_strlcpy(s->title, s->station, sizeof(s->title));
    return 0;
}

long dsrc_read(struct DSource *s, unsigned char *buf, long len, volatile int *abort_flag)
{
    long n = 0;
    if (!s->is_net) {
        long left = s->audio_end - (long)SDL_RWtell(s->f);
        if (left <= 0) return 0;
        if (len > left) len = left;
        n = (long)SDL_RWread(s->f, buf, 1, (size_t)len);
        return n > 0 ? n : 0;
    }
    SDL_LockMutex(s->lock);
    while (!s->rcount && !s->eof && !(abort_flag && *abort_flag))
        SDL_CondWaitTimeout(s->cond, s->lock, 50);
    if (abort_flag && *abort_flag) { SDL_UnlockMutex(s->lock); return -2; }
    while (n < len && s->rcount) {
        long k = s->rsize - s->rhead;
        if (k > s->rcount) k = s->rcount;
        if (k > len - n) k = len - n;
        memcpy(buf + n, s->ring + s->rhead, (size_t)k);
        s->rhead = (s->rhead + k) % s->rsize;
        s->rcount -= k;
        n += k;
    }
    SDL_CondBroadcast(s->cond);
    if (!n && s->eof) n = s->err ? -1 : 0;
    SDL_UnlockMutex(s->lock);
    return n;
}

int dsrc_seek(struct DSource *s, long p100k)
{
    long off;
    if (s->is_net || !s->seekable) return -1;
    off = s->audio_start + (long)mp3_seek_offset_fine(&s->mi, p100k);
    return SDL_RWseek(s->f, off, RW_SEEK_SET) < 0 ? -1 : 0;
}

int dsrc_retrying(struct DSource *s) { return s->is_net && s->retrying; }

long dsrc_buffered(struct DSource *s)
{
    long n;
    if (!s->is_net) return 0;
    SDL_LockMutex(s->lock);
    n = s->rcount;
    SDL_UnlockMutex(s->lock);
    return n;
}

void dsrc_close(struct DSource *s)
{
    if (s->f) SDL_RWclose(s->f);
    if (s->thread) {
        SDL_LockMutex(s->lock);
        s->stop = 1;
        SDL_CondBroadcast(s->cond);
        SDL_UnlockMutex(s->lock);
        SDL_WaitThread(s->thread, NULL);
    }
    if (s->cond) SDL_DestroyCond(s->cond);
    if (s->lock) SDL_DestroyMutex(s->lock);
    free(s->ring);
    memset(s, 0, sizeof(*s));
}

/* ---- a whole body (the radio directory) --------------------------------- */

struct Mem { char *p; long n; };

static size_t mem_put(char *buf, size_t sz, size_t n, void *ud)
{
    struct Mem *m = ud;
    size_t len = sz * n;
    char *q;
    if (m->n + (long)len > 32 * 1024 * 1024) return 0;      /* (long podcast feeds) */
    q = realloc(m->p, (size_t)(m->n + (long)len + 1));
    if (!q) return 0;
    m->p = q;
    memcpy(m->p + m->n, buf, len);
    m->n += (long)len;
    m->p[m->n] = 0;
    return len;
}

char *aw_http_get(const char *url, long *len)
{
    struct Mem m = { NULL, 0 };
    CURL *h;
    CURLcode r;
    long code = 0;
    if (!curl_ready) { curl_global_init(CURL_GLOBAL_DEFAULT); curl_ready = 1; }
    h = curl_easy_init();
    if (!h) return NULL;
    curl_easy_setopt(h, CURLOPT_URL, url);
    curl_easy_setopt(h, CURLOPT_USERAGENT, "AmiWave/" AW_VERSION);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 60L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");       /* gzip: feeds are big */
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, mem_put);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &m);
    set_ca(h);
    r = curl_easy_perform(h);
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(h);
    if (r != CURLE_OK || code >= 400) { free(m.p); return NULL; }
    if (len) *len = m.n;
    return m.p;
}

/* ---- a whole file to disk (podcast downloads) -------------------------------- */

struct Dl { SDL_RWops *f; volatile int *progress; volatile int *stop; long base, have, status, skip; };

static size_t dl_put(char *buf, size_t sz, size_t n, void *ud)
{
    struct Dl *d = ud;
    size_t len = sz * n, off = 0;
    if (d->stop && *d->stop) return 0;
    if (d->status >= 300) return len;           /* an error page: not the episode */
    if (d->skip > 0) {          /* a resume answered from the start: past what's had */
        off = (size_t)(d->skip < (long)len ? d->skip : (long)len);
        d->skip -= (long)off;
    }
    if (off < len && SDL_RWwrite(d->f, buf + off, 1, len - off) != len - off) return 0;
    d->have += (long)(len - off);
    return len;
}

static size_t dl_head(char *buf, size_t sz, size_t n, void *ud)
{
    struct Dl *d = ud;
    if (sz * n > 5 && !aw_strnicmp(buf, "HTTP/", 5)) {
        const char *sp = memchr(buf, ' ', sz * n);
        d->status = sp ? atol(sp + 1) : 0;
        d->skip = d->base && d->status == 200 ? d->base : 0;
    }
    return sz * n;
}

static int dl_progress(void *ud, curl_off_t total, curl_off_t now, curl_off_t ut, curl_off_t un)
{
    struct Dl *d = ud;
    (void)ut; (void)un; (void)now;
    if (d->progress && total > 0) {
        long all = d->status == 206 ? (long)total + d->base : (long)total;
        if (all > 0) *d->progress = (int)((long long)d->have * 100 / all);
    }
    return d->stop && *d->stop ? 1 : 0;
}

/* url to path (through path.part); progress 0..100; 0 when it's all there.
   A broken connection goes on where it stopped (some minutes of tries) */
int aw_http_download(const char *url, const char *path, volatile int *progress, volatile int *stop)
{
    char part[1300], rg[48];
    struct Dl d;
    CURL *h;
    CURLcode r = CURLE_OK;
    long wait = 1000;
    int tries;
    if (!curl_ready) { curl_global_init(CURL_GLOBAL_DEFAULT); curl_ready = 1; }
    snprintf(part, sizeof(part), "%s.part", path);
    memset(&d, 0, sizeof(d));
    d.f = SDL_RWFromFile(part, "wb");
    d.progress = progress;
    d.stop = stop;
    if (!d.f) return -1;
    for (tries = 0; tries < 25; tries++) {
        long before = d.have;
        h = curl_easy_init();
        if (!h) break;
        d.base = d.have;
        d.status = 0;
        curl_easy_setopt(h, CURLOPT_URL, url);
        curl_easy_setopt(h, CURLOPT_USERAGENT, "AmiWave/" AW_VERSION);
        curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(h, CURLOPT_MAXREDIRS, 10L);
        curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 20L);
        curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 30L);
        curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, dl_put);
        curl_easy_setopt(h, CURLOPT_WRITEDATA, &d);
        curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, dl_head);
        curl_easy_setopt(h, CURLOPT_HEADERDATA, &d);
        curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, dl_progress);
        curl_easy_setopt(h, CURLOPT_XFERINFODATA, &d);
        if (d.have) { snprintf(rg, sizeof(rg), "%ld-", d.have); curl_easy_setopt(h, CURLOPT_RANGE, rg); }
        set_ca(h);
        r = curl_easy_perform(h);
        curl_easy_cleanup(h);
        if (stop && *stop) break;
        if (r == CURLE_OK && d.status < 300) break;             /* all of it */
        if (r == CURLE_OK && d.status == 416 && d.have) { r = CURLE_OK; d.status = 200; break; }  /* had it all */
        if (d.status >= 400 && d.status < 500) break;           /* not there, not allowed */
        if (d.have > before) wait = 1000;                       /* it got further: count again */
        {
            long t;
            for (t = 0; t < wait && !(stop && *stop); t += 50) SDL_Delay(50);
        }
        if (wait < 8000) wait *= 2;
    }
    SDL_RWclose(d.f);
    if (r != CURLE_OK || d.status >= 300 || (stop && *stop) || !d.have) { remove(part); return -1; }
    remove(path);
    if (rename(part, path)) { remove(part); return -1; }
    return 0;
}
