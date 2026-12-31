/*
 * AmiWave Mobile: podcasts. Searching is Apple's free podcast directory
 * (the iTunes Search API, no key needed), which gives each show's RSS
 * feed; the feed gives the episodes and their MP3s. Both blocking: the
 * app runs them in a thread of their own.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "aw.h"

/* ---- JSON (just enough for the directory's answer) ------------------------ */

static const char *json_str(const char *p, char *dst, long dsize)
{
    char u[1024];
    long o = 0;
    while (*p && *p != '"') {
        unsigned c = (unsigned char)*p++;
        if (c == '\\' && *p) {
            c = (unsigned char)*p++;
            if (c == 'n' || c == 't' || c == 'r') c = ' ';
            else if (c == 'u' && p[0] && p[1] && p[2] && p[3]) {
                char hx[5] = { p[0], p[1], p[2], p[3], 0 };
                unsigned cp = (unsigned)strtoul(hx, NULL, 16);
                p += 4;
                if (o < (long)sizeof(u) - 4) {
                    if (cp < 0x80) u[o++] = (char)cp;
                    else if (cp < 0x800) { u[o++] = (char)(0xC0 | (cp >> 6)); u[o++] = (char)(0x80 | (cp & 0x3F)); }
                    else { u[o++] = (char)(0xE0 | (cp >> 12)); u[o++] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[o++] = (char)(0x80 | (cp & 0x3F)); }
                }
                continue;
            }
        }
        if (o < (long)sizeof(u) - 1) u[o++] = (char)c;
    }
    u[o] = 0;
    if (dst) aw_utf8_to_latin1(dst, (unsigned char *)u, o, dsize);
    return *p ? p + 1 : p;
}

/* past a value that isn't a string: a number, true, or a whole [..] / {..} */
static const char *json_skip(const char *p, const char *e)
{
    int depth = 0;
    while (p < e) {
        if (*p == '"') { p = json_str(p + 1, NULL, 0); continue; }
        if (*p == '[' || *p == '{') depth++;
        else if (*p == ']' || *p == '}') { if (!depth) return p; depth--; }
        else if (*p == ',' && !depth) return p;
        p++;
    }
    return p;
}

/* the } that closes the object whose { is just before p */
static const char *obj_end(const char *p, const char *e)
{
    int depth = 0;
    while (p < e) {
        if (*p == '"') { p = json_str(p + 1, NULL, 0); continue; }
        if (*p == '{' || *p == '[') depth++;
        else if (*p == '}' || *p == ']') { if (!depth) return p; depth--; }
        p++;
    }
    return e;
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

/* Apple's results (a search or a lookup) into out: the shows with a feed */
static int parse_results(const char *body, long len, struct Podcast *out, int max)
{
    const char *p = strstr(body, "\"results\""), *end = body + len;
    int n = 0;
    p = p ? strchr(p, '[') : NULL;
    while (p && p < end && n < max) {
        const char *o = strchr(p, '{'), *e, *k;
        struct Podcast s;
        if (!o) break;
        e = obj_end(o + 1, end);
        memset(&s, 0, sizeof(s));
        k = o + 1;
        while (k < e) {
            char key[40];
            const char *ks = strchr(k, '"');
            if (!ks || ks >= e) break;
            k = json_str(ks + 1, key, sizeof(key));
            while (k < e && (*k == ' ' || *k == ':')) k++;
            if (*k == '"') {
                char val[600];
                k = json_str(k + 1, val, sizeof(val));
                if (!strcmp(key, "collectionName")) aw_strlcpy(s.name, val, sizeof(s.name));
                else if (!strcmp(key, "artistName")) aw_strlcpy(s.author, val, sizeof(s.author));
                else if (!strcmp(key, "feedUrl")) aw_strlcpy(s.feed, val, sizeof(s.feed));
                else if (!strcmp(key, "artworkUrl600")) aw_strlcpy(s.art, val, sizeof(s.art));
                else if (!strcmp(key, "primaryGenreName")) aw_strlcpy(s.genre, val, sizeof(s.genre));
            } else {
                if (!strcmp(key, "collectionId")) s.id = atol(k);
                k = json_skip(k, e);
            }
            while (k < e && (*k == ',' || *k == ' ' || *k == '\n' || *k == '\r')) k++;
        }
        aw_trim(s.name);
        if (s.name[0] && s.feed[0]) out[n++] = s;
        p = e < end ? e + 1 : end;
    }
    return n;
}

int podcast_search(const char *what, struct Podcast *out, int max, char *err, int errlen)
{
    char url[600], q[300], utf[300];
    char *body;
    long len = 0;
    int n;
    aw_latin1_to_utf8(utf, what, sizeof(utf));
    url_enc(q, utf, sizeof(q));
    snprintf(url, sizeof(url), "https://itunes.apple.com/search?media=podcast&entity=podcast&limit=%d&term=%s", max, q);
    body = aw_http_get(url, &len);
    if (!body) { aw_strlcpy(err, "The podcast directory didn't answer", errlen); return 0; }
    n = parse_results(body, len, out, max);
    free(body);
    if (!n) aw_strlcpy(err, "No podcasts found", errlen);
    return n;
}

/* Apple's chart of the top shows (genre 0: all of them) for a country
   ("us", "ca", ...): the ids from the chart, then the shows (with their
   feeds) in one lookup, put back in the chart's order */
int podcast_top(int genre, const char *cc, struct Podcast *out, int max, char *err, int errlen)
{
    char url[1400], g[24] = "";
    long ids[60], len = 0;
    int nid = 0, n, i, j, k;
    char *body;
    const char *p;
    struct Podcast *got;
    if (max > 60) max = 60;
    if (genre) snprintf(g, sizeof(g), "/genre=%d", genre);
    snprintf(url, sizeof(url), "https://itunes.apple.com/%s/rss/toppodcasts/limit=%d%s/json", cc && cc[0] ? cc : "us", max, g);
    body = aw_http_get(url, &len);
    if (!body) { aw_strlcpy(err, "The podcast directory didn't answer", errlen); return 0; }
    for (p = body; nid < max && (p = strstr(p, "\"im:id\"")) != NULL; ) {
        p += 7;
        while (*p == ':' || *p == ' ' || *p == '"') p++;
        if (*p >= '0' && *p <= '9') {
            long v = atol(p);
            for (j = 0; j < nid && ids[j] != v; j++) ;
            if (j == nid) ids[nid++] = v;
        }
    }
    free(body);
    if (!nid) { aw_strlcpy(err, "No chart came back", errlen); return 0; }
    k = snprintf(url, sizeof(url), "https://itunes.apple.com/lookup?entity=podcast&id=");
    for (i = 0; i < nid && k < (int)sizeof(url) - 24; i++) k += snprintf(url + k, sizeof(url) - (size_t)k, "%s%ld", i ? "," : "", ids[i]);
    body = aw_http_get(url, &len);
    if (!body) { aw_strlcpy(err, "The podcast directory didn't answer", errlen); return 0; }
    got = malloc(sizeof(*got) * (size_t)nid);
    if (!got) { free(body); return 0; }
    n = parse_results(body, len, got, nid);
    free(body);
    for (i = 0, k = 0; i < nid && k < max; i++)         /* the chart's order */
        for (j = 0; j < n; j++) if (got[j].id == ids[i]) { out[k++] = got[j]; break; }
    free(got);
    if (!k) aw_strlcpy(err, "No podcasts found", errlen);
    return k;
}

/* ---- RSS ------------------------------------------------------------------- */

/* text from XML (CDATA, entities, tags inside dropped) into Latin-1 */
static void xml_text(char *dst, long dsize, const char *s, const char *e)
{
    char u[1200];
    long o = 0;
    while (s < e && o < (long)sizeof(u) - 4) {
        if (!strncmp(s, "<![CDATA[", 9)) {
            const char *c = strstr(s + 9, "]]>");
            const char *ce = c && c < e ? c : e;
            s += 9;
            while (s < ce && o < (long)sizeof(u) - 4) {
                char ch = *s++;
                if (ch == '<') { while (s < ce && *s != '>') s++; if (s < ce) s++; continue; }   /* HTML in it */
                u[o++] = ch == '\n' || ch == '\r' || ch == '\t' ? ' ' : ch;
            }
            s = ce < e ? ce + 3 : e;
            continue;
        }
        if (*s == '<') { while (s < e && *s != '>') s++; if (s < e) s++; continue; }
        if (*s == '&') {
            const char *sc = s + 1;
            unsigned cp = 0;
            while (sc < e && sc - s < 10 && *sc != ';') sc++;
            if (sc < e && *sc == ';') {
                if (s[1] == '#') cp = (unsigned)(s[2] == 'x' || s[2] == 'X' ? strtoul(s + 3, NULL, 16) : strtoul(s + 2, NULL, 10));
                else if (!strncmp(s, "&amp;", 5)) cp = '&';
                else if (!strncmp(s, "&lt;", 4)) cp = '<';
                else if (!strncmp(s, "&gt;", 4)) cp = '>';
                else if (!strncmp(s, "&quot;", 6)) cp = '"';
                else if (!strncmp(s, "&apos;", 6)) cp = '\'';
                else if (!strncmp(s, "&nbsp;", 6)) cp = ' ';
                if (cp) {
                    if (cp < 0x80) u[o++] = (char)cp;
                    else if (cp < 0x800) { u[o++] = (char)(0xC0 | (cp >> 6)); u[o++] = (char)(0x80 | (cp & 0x3F)); }
                    else if (cp < 0x10000) { u[o++] = (char)(0xE0 | (cp >> 12)); u[o++] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[o++] = (char)(0x80 | (cp & 0x3F)); }
                    s = sc + 1;
                    continue;
                }
            }
        }
        u[o++] = *s == '\n' || *s == '\r' || *s == '\t' ? ' ' : *s;
        s++;
    }
    u[o] = 0;
    aw_utf8_to_latin1(dst, (unsigned char *)u, o, dsize);
    aw_trim(dst);
    {   /* runs of spaces to one */
        char *r = dst, *w = dst;
        for (; *r; r++) if (*r != ' ' || (w > dst && w[-1] != ' ')) *w++ = *r;
        *w = 0;
    }
}

/* the text of the first <tag>...</tag> in s..e (tag given without <) */
static int xml_tag(const char *s, const char *e, const char *tag, char *dst, long dsize)
{
    char open[40], close[44];
    const char *a = s, *b, *c;
    long tl;
    snprintf(open, sizeof(open), "<%s", tag);
    snprintf(close, sizeof(close), "</%s>", tag);
    tl = (long)strlen(open);
    for (;;) {
        a = strstr(a, open);
        if (!a || a >= e) return 0;
        if (a[tl] == '>' || a[tl] == ' ' || a[tl] == '\t' || a[tl] == '\n') break;
        a += tl;
    }
    b = strchr(a, '>');
    if (!b || b >= e) return 0;
    if (b[-1] == '/') { dst[0] = 0; return 1; }
    b++;
    c = strstr(b, close);
    if (!c || c > e) c = e;
    xml_text(dst, dsize, b, c);
    return 1;
}

/* an attribute's value in the tag starting at s */
static int xml_attr(const char *s, const char *e, const char *name, char *dst, long dsize)
{
    const char *te = strchr(s, '>'), *a = s;
    long nl = (long)strlen(name);
    if (!te || te > e) te = e;
    while ((a = strstr(a, name)) != NULL && a < te) {
        if ((a[-1] == ' ' || a[-1] == '\t' || a[-1] == '\n') && a[nl] == '=' && (a[nl + 1] == '"' || a[nl + 1] == '\'')) {
            char q = a[nl + 1];
            const char *v = a + nl + 2, *ve = strchr(v, q);
            if (!ve || ve > te) return 0;
            xml_text(dst, dsize, v, ve);
            return 1;
        }
        a += nl;
    }
    return 0;
}

/* "3600", "59:12" or "1:02:03" in seconds */
static long dur_secs(const char *d)
{
    long a = 0, n = 0;
    for (; *d; d++) {
        if (*d >= '0' && *d <= '9') n = n * 10 + (*d - '0');
        else if (*d == ':') { a = (a + n) * 60; n = 0; }
        else break;
    }
    return a + n;
}

int podcast_episodes(const char *feed, struct Episode *out, int max, char *title, int titlelen,
                     char *art, int artlen, char *err, int errlen)
{
    char *body;
    const char *p, *end, *first;
    long len = 0;
    int n = 0;
    body = aw_http_get(feed, &len);
    if (!body) { aw_strlcpy(err, "The podcast's feed didn't load", errlen); return 0; }
    end = body + len;
    first = strstr(body, "<item");
    if (title) {
        title[0] = 0;
        xml_tag(body, first ? first : end, "title", title, titlelen);
    }
    if (art) {      /* the show's picture: <itunes:image href=...>, else <image><url> */
        const char *im = strstr(body, "<itunes:image");
        art[0] = 0;
        if (im && (!first || im < first)) xml_attr(im, first ? first : end, "href", art, artlen);
        if (!art[0]) {
            const char *ib = strstr(body, "<image>");
            if (ib && (!first || ib < first)) xml_tag(ib, first ? first : end, "url", art, artlen);
        }
    }
    p = first;
    while (p && p < end && n < max) {
        const char *ie = strstr(p, "</item>"), *enc;
        struct Episode ep;
        char dur[32];
        if (!ie) ie = end;
        memset(&ep, 0, sizeof(ep));
        xml_tag(p, ie, "title", ep.title, sizeof(ep.title));
        enc = strstr(p, "<enclosure");
        if (enc && enc < ie) {
            char type[64] = "";
            const char *q;
            xml_attr(enc, ie, "url", ep.url, sizeof(ep.url));
            xml_attr(enc, ie, "type", type, sizeof(type));
            q = strchr(ep.url, '?');
            /* AmiWave plays MP3: "audio/mpeg", or a .mp3; AAC (.m4a), Opus... not */
            if (type[0]) ep.not_mp3 = !aw_stristr(type, "mpeg") && !aw_stristr(type, "mp3");
            else {
                long l = q ? (long)(q - ep.url) : (long)strlen(ep.url);
                ep.not_mp3 = l > 4 && (!aw_strnicmp(ep.url + l - 4, ".m4a", 4) || !aw_strnicmp(ep.url + l - 4, ".aac", 4) ||
                                       !aw_strnicmp(ep.url + l - 4, ".ogg", 4) || !aw_strnicmp(ep.url + l - 5, ".opus", 5));
            }
        }
        if (xml_tag(p, ie, "pubDate", ep.date, sizeof(ep.date))) {
            /* "Wed, 30 Dec 2026 10:00:00 GMT": "30 Dec 2026" */
            char *c = strchr(ep.date, ',');
            char d[40];
            aw_strlcpy(d, c ? c + 1 : ep.date, sizeof(d));
            aw_trim(d);
            if (strlen(d) > 11 && d[11] == ' ') d[11] = 0;
            aw_strlcpy(ep.date, d, sizeof(ep.date));
        }
        if (xml_tag(p, ie, "itunes:duration", dur, sizeof(dur))) ep.secs = dur_secs(dur);
        if (ep.title[0] && ep.url[0] && aw_strnicmp(ep.url, "http", 4) == 0) out[n++] = ep;
        p = ie < end ? strstr(ie, "<item") : NULL;
    }
    free(body);
    if (!n) aw_strlcpy(err, "No episodes with sound in this feed", errlen);
    return n;
}
