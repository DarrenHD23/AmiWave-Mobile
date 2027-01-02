/*
 * AmiWave Mobile: the app. A touch interface (four screens under a tab
 * bar, sheets for choices), the Winamp skins (skinwin.c), the playlist,
 * the radio directory, favourites and the settings.
 */
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "aw.h"
#include "rgbgfx.h"
#include "vis.h"
#include "viz.h"
#include "skin.h"
#include "skinwin.h"
#include "fontdata.h"
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE) || defined(AW_FAKE_MOBILE)
#define AW_MOBILE 1
#endif
#if defined(__APPLE__) && TARGET_OS_IPHONE
#define AW_IOS 1
#endif

/* native file dialogs (dfiles.c / dmac.m): calls add() for each chosen file */
int aw_choose_files(void (*add)(const char *utf8_path));

/* ---- themes and equaliser presets (as src/main.c, src/mhi.c) ---------- */

struct Theme { const char *name; unsigned char grad[5][3]; unsigned char peak[3]; unsigned char bg[3][3]; };
static const struct Theme themes[] = {
    { "Sunset", { {0x4c,0xd4,0xea}, {0x55,0x78,0xea}, {0x96,0x4e,0xe2}, {0xdc,0x4a,0xcc}, {0xff,0x48,0x98} },
      {0xff,0xdc,0xcc}, { {0x0c,0x0e,0x1c}, {0x2c,0x12,0x2c}, {0x9a,0x2c,0x22} } },
    { "Ocean", { {0xb0,0xff,0xec}, {0x30,0xd8,0xd0}, {0x18,0x98,0xd8}, {0x18,0x58,0xc8}, {0x28,0x2c,0xa8} },
      {0xff,0xff,0xff}, { {0x04,0x0a,0x18}, {0x06,0x1c,0x30}, {0x0c,0x40,0x5c} } },
    { "Fire", { {0xff,0xf4,0x80}, {0xff,0xc0,0x30}, {0xff,0x78,0x18}, {0xe0,0x30,0x20}, {0x90,0x10,0x30} },
      {0xff,0xff,0xe0}, { {0x10,0x06,0x06}, {0x28,0x0c,0x08}, {0x5a,0x1c,0x0a} } },
    { "Amiga", { {0xff,0xff,0xff}, {0xff,0xaa,0x22}, {0xff,0x88,0x00}, {0x33,0x77,0xcc}, {0x00,0x55,0xaa} },
      {0xff,0xff,0xff}, { {0x00,0x0c,0x22}, {0x00,0x22,0x55}, {0x00,0x44,0x88} } },
    /* (the rest: their accent, the play button's colour, is the fifth) */
    { "Synthwave", { {0x00,0xf0,0xff}, {0x3d,0x7c,0xff}, {0x8a,0x3f,0xfc}, {0xff,0x8a,0x00}, {0xff,0x2e,0x97} },
      {0x99,0xf9,0xff}, { {0x0b,0x04,0x20}, {0x2a,0x0a,0x3e}, {0x6a,0x15,0x50} } },
    { "Forest", { {0xe4,0xf7,0xa8}, {0x9b,0xdb,0x6e}, {0x4c,0xb3,0x5e}, {0x2a,0x8f,0x5a}, {0x46,0xc9,0x79} },
      {0xf4,0xfb,0xdc}, { {0x06,0x12,0x0c}, {0x0e,0x2a,0x1a}, {0x2c,0x5a,0x2a} } },
    { "Aurora", { {0xa0,0xff,0xe0}, {0x4f,0xe3,0xb0}, {0x3b,0xc4,0xe8}, {0x6c,0x7b,0xff}, {0xb0,0x5c,0xff} },
      {0xd9,0xff,0xf2}, { {0x05,0x0a,0x1a}, {0x0c,0x1e,0x3a}, {0x2a,0x1a,0x5a} } },
    { "Candy", { {0xff,0xd1,0xe8}, {0xff,0x9a,0xcb}, {0xff,0x6f,0xb5}, {0xc7,0x7d,0xff}, {0xff,0x5c,0xa8} },
      {0xff,0xec,0xf5}, { {0x16,0x0b,0x1e}, {0x2e,0x12,0x36}, {0x5a,0x1e,0x4a} } },
    { "Gold", { {0xff,0xf3,0xb0}, {0xff,0xd1,0x66}, {0xe9,0xb9,0x49}, {0xc9,0x96,0x2f}, {0xf2,0xc1,0x4e} },
      {0xff,0xfa,0xdf}, { {0x0a,0x0a,0x0f}, {0x1a,0x17,0x12}, {0x3a,0x2e,0x14} } },
    { "Coral", { {0xb8,0xf2,0xe6}, {0x5e,0xd3,0xb6}, {0xff,0xc2,0xb4}, {0xff,0x8f,0x7e}, {0xff,0x6f,0x61} },
      {0xe2,0xf9,0xf5}, { {0x0c,0x14,0x14}, {0x12,0x30,0x28}, {0x3a,0x2a,0x26} } },
    { "C64", { {0xb4,0xe4,0xf0}, {0x7a,0xbf,0xc7}, {0xa0,0xa0,0xff}, {0x6c,0x5e,0xb5}, {0x8c,0x7c,0xff} },
      {0xe1,0xf4,0xf9}, { {0x1a,0x16,0x40}, {0x28,0x20,0x6a}, {0x40,0x31,0x8d} } },
    { "Arctic", { {0xff,0xff,0xff}, {0xd6,0xf0,0xff}, {0x8f,0xd3,0xff}, {0x4a,0xa8,0xff}, {0x3d,0x8b,0xff} },
      {0xff,0xff,0xff}, { {0x04,0x10,0x1c}, {0x0a,0x22,0x38}, {0x16,0x4a,0x6e} } },
    { "Sakura", { {0xff,0xe4,0xec}, {0xff,0xb7,0xc9}, {0xf7,0x8d,0xa7}, {0xd9,0x6b,0x8a}, {0xf0,0x62,0x92} },
      {0xff,0xf4,0xf7}, { {0x15,0x0a,0x10}, {0x2e,0x14,0x20}, {0x5a,0x24,0x38} } },
    { "Terminal", { {0xcc,0xff,0xcc}, {0x7c,0xff,0x7c}, {0x33,0xe0,0x33}, {0x18,0xb3,0x18}, {0x39,0xff,0x6a} },
      {0xea,0xff,0xea}, { {0x02,0x08,0x02}, {0x06,0x1a,0x08}, {0x0e,0x3a,0x12} } },
    { "Coleco", { {0xff,0xd2,0x3f}, {0xff,0x8c,0x1a}, {0xe8,0x30,0x2a}, {0x2e,0x86,0xde}, {0xe8,0x30,0x2a} },
      {0xff,0xed,0xb2}, { {0x0a,0x0a,0x0b}, {0x18,0x18,0x1c}, {0x3a,0x3a,0x42} } },
    { "Jaguar", { {0xff,0xb3,0xa8}, {0xff,0x6a,0x55}, {0xe1,0x06,0x00}, {0x8e,0x00,0x00}, {0xff,0x3b,0x2f} },
      {0xff,0xe0,0xdc}, { {0x05,0x05,0x05}, {0x1a,0x06,0x06}, {0x3a,0x0a,0x0a} } },
    { "3DO", { {0xff,0xe0,0x66}, {0xf4,0xa3,0x00}, {0xe2,0x33,0x2d}, {0x2d,0x9c,0xdb}, {0xf4,0xb4,0x00} },
      {0xff,0xf2,0xc1}, { {0x08,0x08,0x0a}, {0x16,0x14,0x1a}, {0x33,0x30,0x2a} } },
    { "Saturn", { {0xc9,0xd4,0xff}, {0x8c,0xa0,0xff}, {0x4c,0x6b,0xff}, {0x2a,0x3b,0xb5}, {0x5a,0x78,0xff} },
      {0xe9,0xed,0xff}, { {0x09,0x0b,0x16}, {0x14,0x1a,0x33}, {0x2a,0x33,0x66} } },
    { "Dreamcast", { {0xff,0xe7,0xc2}, {0xff,0xb6,0x5c}, {0xff,0x8a,0x1f}, {0xf1,0x5a,0x22}, {0xff,0x6a,0x00} },
      {0xff,0xf5,0xe6}, { {0x0f,0x0f,0x14}, {0x1e,0x1a,0x1a}, {0x3a,0x2a,0x1e} } },
    { "SNES", { {0x5b,0x8d,0xef}, {0x3d,0xbe,0x5a}, {0xf4,0xc4,0x30}, {0xe0,0x43,0x3a}, {0x8a,0x6f,0xe0} },
      {0xbd,0xd1,0xf8}, { {0x12,0x12,0x16}, {0x25,0x25,0x2e}, {0x45,0x45,0x52} } },
    { "Starlight", { {0xff,0x3b,0x6b}, {0xff,0x9f,0x1c}, {0x2e,0xc4,0xb6}, {0x3a,0x86,0xff}, {0x9b,0x5c,0xff} },
      {0xff,0xb0,0xc3}, { {0x07,0x08,0x0f}, {0x12,0x15,0x28}, {0x26,0x2a,0x4a} } },
    { "Callback", { {0xbf,0xe6,0xff}, {0x6e,0xc6,0xff}, {0x2f,0x8f,0xe0}, {0x1c,0x5f,0xb8}, {0xff,0x3b,0x30} },
      {0xe5,0xf5,0xff}, { {0x05,0x10,0x1c}, {0x0a,0x22,0x38}, {0x12,0x3a,0x5e} } },
    { "1960s", { {0xff,0xb0,0x00}, {0xff,0x6f,0x00}, {0xe9,0x1e,0x63}, {0x9c,0x27,0xb0}, {0x00,0xbc,0xd4} },
      {0xff,0xdf,0x99}, { {0x14,0x0a,0x18}, {0x26,0x12,0x32}, {0x3e,0x1a,0x4a} } },
    { "1970s", { {0xf2,0xc1,0x4e}, {0xf7,0x81,0x54}, {0xd4,0x5d,0x2e}, {0x8c,0x4a,0x2f}, {0xf0,0x8a,0x4b} },
      {0xf9,0xe6,0xb8}, { {0x1c,0x12,0x0c}, {0x2e,0x1c,0x12}, {0x4a,0x2c,0x18} } },
    { "1980s", { {0x00,0xe5,0xff}, {0xff,0xd3,0x00}, {0xff,0x3c,0xac}, {0x7b,0x2f,0xf7}, {0xff,0x3c,0xac} },
      {0x99,0xf4,0xff}, { {0x12,0x0a,0x24}, {0x1e,0x10,0x40}, {0x3a,0x1a,0x5e} } },
    { "1990s", { {0x2e,0xc4,0xb6}, {0xff,0xbf,0x00}, {0xff,0x33,0x66}, {0x6a,0x4c,0x93}, {0x2e,0xc4,0xb6} },
      {0xab,0xe7,0xe1}, { {0x10,0x14,0x18}, {0x1a,0x22,0x28}, {0x2a,0x36,0x40} } },
    { "2000s", { {0xe0,0xf7,0xff}, {0x9f,0xdf,0xff}, {0x3f,0xa9,0xf5}, {0xb3,0x88,0xff}, {0x3f,0xa9,0xf5} },
      {0xf2,0xfb,0xff}, { {0x0a,0x14,0x20}, {0x12,0x24,0x36}, {0x22,0x40,0x5e} } },
    { "2010s", { {0xfe,0xda,0x75}, {0xfa,0x7e,0x1e}, {0xd6,0x29,0x76}, {0x96,0x2f,0xbf}, {0xd6,0x29,0x76} },
      {0xfe,0xf0,0xc7}, { {0x11,0x11,0x18}, {0x1e,0x16,0x26}, {0x3a,0x1e,0x3a} } },
};
#define NTHEMES ((int)(sizeof(themes) / sizeof(themes[0])))

#define NEQ 6
static const signed char eq_preset[NEQ][10] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 6, 5, 4, 2, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 2, 4, 5, 6 },
    { 6, 4, 2, 0, -1, -1, 0, 2, 4, 5 }, { -2, -2, -1, 0, 2, 3, 3, 2, 0, -1 }, { 4, 3, 1, -1, -2, -1, 1, 3, 4, 4 },
};
static const char *const eq_name[NEQ] = { "Flat", "Bass boost", "Treble boost", "Loudness", "Vocal", "Rock" };

/* app.mode: the visualiser, 0 AmiWave's LED wall, 1..18 the others (viz.c),
   then the workout ones (19 beat pulse, 20 intervals, 21 energy climb) */
#define NWORKOUT 3
#define W_BEAT (VIZ_STYLES)
#define W_INTERVAL (VIZ_STYLES + 1)
#define W_ENERGY (VIZ_STYLES + 2)

/* ---- the app's settings and lists --------------------------------------- */

struct PlItem { char loc[1024]; char name[AW_STR]; };
struct PlList { struct PlItem *it; int n, cap; };

static struct {
    int theme, mode, visoff, volume, shuffle, repeat, title_move;
    char skin[256];
    int skin_half, skin_eq, skin_pl, skin_smooth;
    int eq_on, eq_p;
    signed char eq_band[10];
    int eq_pre;
    int cur, keep_on, metal, show_art, art_online, wbest, ep_old, pod_list, radio_list, rgenre, light, vis_ofs;
    char plname[64];            /* the saved playlist loaded (or saved) last */
    int x, y, w, h;
    int lx, ly, lw, lh;         /* the list window */
} app;

static void recent_load(void);
static void prog_load(void);
static struct PlList pl, favs, pods;
static struct PlList dls;                /* podcast downloads: the episode's address, the file */     /* pods: the podcasts starred (feed, name) */

static void pl_add(struct PlList *l, const char *loc, const char *name)
{
    if (l->n == l->cap) {
        int c = l->cap ? l->cap * 2 : 64;
        struct PlItem *p = realloc(l->it, (size_t)c * sizeof(*p));
        if (!p) return;
        l->it = p;
        l->cap = c;
    }
    aw_strlcpy(l->it[l->n].loc, loc, sizeof(l->it[0].loc));
    if (name && name[0]) aw_strlcpy(l->it[l->n].name, name, sizeof(l->it[0].name));
    else {
        const char *d = aw_display_name(loc);
        if (aw_looks_utf8((const unsigned char *)d, (long)strlen(d)))
            aw_utf8_to_latin1(l->it[l->n].name, (const unsigned char *)d, (long)strlen(d), sizeof(l->it[0].name));
        else aw_strlcpy(l->it[l->n].name, d, sizeof(l->it[0].name));
    }
    l->n++;
}

static void pl_remove(struct PlList *l, int i)
{
    if (i < 0 || i >= l->n) return;
    memmove(l->it + i, l->it + i + 1, (size_t)(l->n - i - 1) * sizeof(*l->it));
    l->n--;
}

static int pl_find(const struct PlList *l, const char *loc)
{
    int i;
    for (i = 0; i < l->n; i++) if (!strcmp(l->it[i].loc, loc)) return i;
    return -1;
}

/* ---- files ------------------------------------------------------------- */

static char pref_dir[1024], base_dir[1024];

const char *aw_pref_dir(void)
{
    if (!pref_dir[0]) {
        char *p = SDL_GetPrefPath("AmiWave", "AmiWave");
        aw_strlcpy(pref_dir, p ? p : "", sizeof(pref_dir));
        SDL_free(p);
    }
    return pref_dir;
}

const char *aw_base_dir(void)
{
    if (!base_dir[0]) {
        char *p = SDL_GetBasePath();
        aw_strlcpy(base_dir, p ? p : "", sizeof(base_dir));
        SDL_free(p);
    }
    return base_dir;
}

static void path_in(char *out, long size, const char *dir, const char *name)
{
    snprintf(out, (size_t)size, "%s%s", dir, name);
}

static void list_save(const struct PlList *l, const char *file)
{
    char path[1200];
    SDL_RWops *f;
    int i;
    path_in(path, sizeof(path), aw_pref_dir(), file);
    f = SDL_RWFromFile(path, "wb");
    if (!f) return;
    SDL_RWwrite(f, "#EXTM3U\n", 1, 8);
    for (i = 0; i < l->n; i++) {
        char nm[AW_STR * 2], line[AW_STR * 2 + 1100];
        aw_latin1_to_utf8(nm, l->it[i].name, sizeof(nm));
        snprintf(line, sizeof(line), "#EXTINF:-1,%s\n%s\n", nm, l->it[i].loc);
        SDL_RWwrite(f, line, 1, strlen(line));
    }
    SDL_RWclose(f);
}

static char *read_all(const char *path, long *len)
{
    SDL_RWops *f = SDL_RWFromFile(path, "rb");
    Sint64 n;
    char *b;
    if (!f) return NULL;
    n = SDL_RWsize(f);
    if (n < 0 || n > 64 * 1024 * 1024) { SDL_RWclose(f); return NULL; }
    b = malloc((size_t)n + 1);
    if (b && SDL_RWread(f, b, 1, (size_t)n) != (size_t)n) { free(b); b = NULL; }
    SDL_RWclose(f);
    if (b) { b[n] = 0; if (len) *len = (long)n; }
    return b;
}

static void list_load(struct PlList *l, const char *file)
{
    char path[1200], name[AW_STR] = "";
    char *b, *p;
    path_in(path, sizeof(path), aw_pref_dir(), file);
    b = read_all(path, NULL);
    if (!b) return;
    for (p = strtok(b, "\r\n"); p; p = strtok(NULL, "\r\n")) {
        if (!strncmp(p, "#EXTINF:", 8)) {
            const char *c = strchr(p, ',');
            if (c) aw_utf8_to_latin1(name, (const unsigned char *)c + 1, (long)strlen(c + 1), sizeof(name));
        } else if (p[0] && p[0] != '#') {
            pl_add(l, p, name);
            name[0] = 0;
        }
    }
    free(b);
}

static int disc_genre_i;                 /* the discover chart: in genres[] */
static void podart_set(const char *feed, const char *art);
static const char *podart_get(const char *feed);
static void prefs_save(void)
{
    char path[1200], buf[2048];
    SDL_RWops *f;
    int i;
    path_in(path, sizeof(path), aw_pref_dir(), "prefs.txt");
    f = SDL_RWFromFile(path, "wb");
    if (!f) return;
    snprintf(buf, sizeof(buf),
             "theme=%d\nmode=%d\nvisoff=%d\nvolume=%d\nshuffle=%d\nrepeat=%d\ntitlemove=%d\n"
             "skin=%s\nskinhalf=%d\nskineq=%d\nskinpl=%d\nskinsmooth=%d\neqon=%d\neqp=%d\neqpre=%d\n"
             "visofs=%d\nlight=%d\nradiolist=%d\nrgenre=%d\npodlist=%d\ngenre=%d\nepold=%d\ncur=%d\nkeepon=%d\nmetal=%d\nshowart=%d\nartonline=%d\nwbest=%d\nplname=%s\nwin=%d %d %d %d\nlistwin=%d %d %d %d\neq=",
             app.theme, app.mode, app.visoff, app.volume, app.shuffle, app.repeat, app.title_move,
             app.skin, app.skin_half, app.skin_eq, app.skin_pl, app.skin_smooth, app.eq_on, app.eq_p, app.eq_pre,
             app.vis_ofs, app.light, app.radio_list, app.rgenre, app.pod_list, disc_genre_i, app.ep_old, app.cur, app.keep_on, app.metal, app.show_art, app.art_online, app.wbest, app.plname, app.x, app.y, app.w, app.h, app.lx, app.ly, app.lw, app.lh);
    for (i = 0; i < 10; i++) snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), "%d%s", app.eq_band[i], i < 9 ? " " : "\n");
    SDL_RWwrite(f, buf, 1, strlen(buf));
    SDL_RWclose(f);
    list_save(&pl, "playlist.m3u");
    list_save(&favs, "favourites.m3u");
}

static void prefs_load(void)
{
    char path[1200], *b, *p;
    app.theme = 0; app.mode = 0; app.volume = 48; app.title_move = 1; app.metal = 1; app.show_art = 1; app.art_online = 1;
    app.skin_half = 4; app.skin_eq = 1; app.skin_pl = 1; app.skin_smooth = 1;
    app.cur = -1; app.x = app.y = -1; app.w = 520; app.h = 270;
    app.lx = app.ly = -1; app.lw = 420; app.lh = 480;
    path_in(path, sizeof(path), aw_pref_dir(), "prefs.txt");
    b = read_all(path, NULL);
    if (b) {
        for (p = strtok(b, "\r\n"); p; p = strtok(NULL, "\r\n")) {
            char *v = strchr(p, '=');
            if (!v) continue;
            *v++ = 0;
            if (!strcmp(p, "theme")) app.theme = atoi(v) % NTHEMES;
            else if (!strcmp(p, "mode")) app.mode = atoi(v);
            else if (!strcmp(p, "visoff")) app.visoff = atoi(v);
            else if (!strcmp(p, "volume")) app.volume = atoi(v);
            else if (!strcmp(p, "shuffle")) app.shuffle = atoi(v);
            else if (!strcmp(p, "repeat")) app.repeat = atoi(v);
            else if (!strcmp(p, "titlemove")) app.title_move = atoi(v);
            else if (!strcmp(p, "skin")) aw_strlcpy(app.skin, v, sizeof(app.skin));
            else if (!strcmp(p, "skinhalf")) app.skin_half = atoi(v);
            else if (!strcmp(p, "skineq")) app.skin_eq = atoi(v);
            else if (!strcmp(p, "skinpl")) app.skin_pl = atoi(v);
            else if (!strcmp(p, "skinsmooth")) app.skin_smooth = atoi(v);
            else if (!strcmp(p, "eqon")) app.eq_on = atoi(v);
            else if (!strcmp(p, "eqp")) app.eq_p = atoi(v);
            else if (!strcmp(p, "eqpre")) app.eq_pre = atoi(v);
            else if (!strcmp(p, "cur")) app.cur = atoi(v);
            else if (!strcmp(p, "keepon")) app.keep_on = atoi(v);
            else if (!strcmp(p, "epold")) app.ep_old = atoi(v);
            else if (!strcmp(p, "genre")) disc_genre_i = atoi(v);
            else if (!strcmp(p, "metal")) app.metal = atoi(v);
            else if (!strcmp(p, "podlist")) app.pod_list = atoi(v);
            else if (!strcmp(p, "radiolist")) app.radio_list = atoi(v);
            else if (!strcmp(p, "light")) app.light = atoi(v);
            else if (!strcmp(p, "visofs")) app.vis_ofs = atoi(v);
            else if (!strcmp(p, "rgenre")) app.rgenre = atoi(v);
            else if (!strcmp(p, "showart")) app.show_art = atoi(v);
            else if (!strcmp(p, "artonline")) app.art_online = atoi(v);
            else if (!strcmp(p, "wbest")) app.wbest = atoi(v);
            else if (!strcmp(p, "plname")) aw_strlcpy(app.plname, v, sizeof(app.plname));
            else if (!strcmp(p, "win")) sscanf(v, "%d %d %d %d", &app.x, &app.y, &app.w, &app.h);
            else if (!strcmp(p, "listwin")) sscanf(v, "%d %d %d %d", &app.lx, &app.ly, &app.lw, &app.lh);
            else if (!strcmp(p, "eq")) {
                int i, k[10] = { 0 };
                sscanf(v, "%d %d %d %d %d %d %d %d %d %d", k, k + 1, k + 2, k + 3, k + 4, k + 5, k + 6, k + 7, k + 8, k + 9);
                for (i = 0; i < 10; i++) app.eq_band[i] = (signed char)(k[i] < -12 ? -12 : k[i] > 12 ? 12 : k[i]);
            }
        }
        free(b);
    }
    if (app.mode < 0 || app.mode >= VIZ_STYLES + NWORKOUT) app.mode = 0;
    if (app.volume < 0 || app.volume > 64) app.volume = 48;
    if (app.skin_half < 2 || app.skin_half > 4) app.skin_half = 2;
    if (app.eq_p < 0 || app.eq_p >= NEQ) app.eq_p = 0;
    if (app.w < 300) app.w = 300;
    if (app.h < 150) app.h = 150;
    list_load(&pl, "playlist.m3u");
    list_load(&favs, "favourites.m3u");
    list_load(&pods, "podcasts.m3u");
    list_load(&dls, "downloads.m3u");
    prog_load();
    recent_load();
    if (app.cur >= pl.n) app.cur = pl.n - 1;
}


/* ---- the window and the shared state --------------------------------------- */

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static int tex_w, tex_h;
static uint32_t *fb;
static long fb_size;
static int quit;
static unsigned long tick;              /* 25 a second */
static int hq_force_full = 1;
static struct VisState vis;
static struct Viz viz;
static unsigned long viz_ms;
static short vis_window[VIS_SAMPLES];
static struct DPlayerState ps;
static char note[160];                  /* a short message for a few seconds */
static unsigned long note_until;
static int seeking, seek_pm, seek_show;
static float px_scale = 1;              /* window points to pixels */
static uint32_t *scr;
static long scr_size;
static int scr_w, scr_h;
static SDL_Rect sk_dst;
static int in_background;

static void set_note(const char *s)
{
    aw_strlcpy(note, s, sizeof(note));
    note_until = tick + 75;
}

/* ---- Winamp skins -------------------------------------------------------- */

static struct Skin skin, skin_base;
static int skin_loaded, skin_mode;
static struct SkinWin skw;
static int sk_vis, sk_remaining, sk_top, sk_sel = -1, sk_btn, sk_drag, sk_dc_row = -1;
static unsigned long sk_dc_t;
static char sk_note[96];
static unsigned long sk_note_until;


#define MAX_SKINS 64
static char skin_list[MAX_SKINS][128];
static int nskins;

int skin_mode_on(void) { return skin_mode; }

static void skin_note(const char *s)
{
    aw_strlcpy(sk_note, s, sizeof(sk_note));
    sk_note_until = tick + 50;
}

int aw_list_dir(const char *dir, void (*found)(const char *name, int is_dir));

static void skin_found(const char *n, int is_dir)
{
    long l = (long)strlen(n);
    int i;
    if (nskins >= MAX_SKINS || n[0] == '.' || l >= 120) return;
    if (!is_dir && !(l > 4 && (!aw_strnicmp(n + l - 4, ".wsz", 4) || !aw_strnicmp(n + l - 4, ".zip", 4)))) return;
    for (i = 0; i < nskins; i++) if (!strcmp(skin_list[i], n)) return;
    aw_strlcpy(skin_list[nskins++], n, sizeof(skin_list[0]));
}

static void skin_scan_dir(const char *dir) { aw_list_dir(dir, skin_found); }

static void skin_scan(void)
{
    char d[1200];
    int i, j;
    nskins = 0;
#ifdef __ANDROID__
    {   /* inside the APK (assets/skins), where no folder can be listed */
        static const char *const builtin[] = { "Classic Amiga.wsz", "Dark.wsz", "Graphite.wsz", "LCD.wsz", "Modern.wsz", "Neon.wsz" };
        int k;
        for (k = 0; k < 6; k++) skin_found(builtin[k], 0);
    }
#endif
    path_in(d, sizeof(d), aw_base_dir(), "skins");
    skin_scan_dir(d);
    path_in(d, sizeof(d), aw_pref_dir(), "skins");
    skin_scan_dir(d);
    for (i = 1; i < nskins; i++)            /* sorted */
        for (j = i; j > 0 && SDL_strcasecmp(skin_list[j - 1], skin_list[j]) > 0; j--) {
            char t[128];
            strcpy(t, skin_list[j]); strcpy(skin_list[j], skin_list[j - 1]); strcpy(skin_list[j - 1], t);
        }
}

struct DirCtx { char dir[1200]; };
static unsigned char *read_from_dir(void *ctx, const char *name, long *len)
{
    struct DirCtx *c = ctx;
    char p[1400];
    snprintf(p, sizeof(p), "%s/%s", c->dir, name);
    {
        unsigned char *b = (unsigned char *)read_all(p, len);
        if (b) return b;
    }
    /* any case: try lower case */
    {
        char lo[200];
        int i;
        for (i = 0; name[i] && i < 199; i++) lo[i] = (char)((name[i] >= 'A' && name[i] <= 'Z') ? name[i] + 32 : name[i]);
        lo[i] = 0;
        snprintf(p, sizeof(p), "%s/%s", c->dir, lo);
        return (unsigned char *)read_all(p, len);
    }
}

static int skin_load_named(struct Skin *s, const char *name, const struct Skin *base)
{
    char p[1200];
    int k;
    const char *dirs[2];
    dirs[0] = aw_base_dir();
    dirs[1] = aw_pref_dir();
    for (k = 0; k < 2; k++) {
        long len;
        char *z;
        snprintf(p, sizeof(p), "%sskins/%s", dirs[k], name);
        z = read_all(p, &len);
        if (z) {
            int ok = skin_load_zip(s, (unsigned char *)z, len, base);
            free(z);
            if (ok) return 1;
        } else {
            struct DirCtx c;
            aw_strlcpy(c.dir, p, sizeof(c.dir));
            if (skin_load_dir(s, read_from_dir, &c, base)) return 1;
        }
    }
    return 0;
}

static int skin_load(const char *name)
{
    if (skin_loaded) { skin_free(&skin); skin_loaded = 0; }
    if (!name[0]) return 0;
    skin_loaded = skin_load_named(&skin, name, NULL);
    if (!skin_loaded) {         /* missing pictures: Modern's stand in */
        if (!skin_base.loaded && !skin_load_named(&skin_base, "Modern.wsz", NULL)) return 0;
        skin_loaded = skin_load_named(&skin, name, &skin_base);
    }
    return skin_loaded;
}

static int skin_h(void) { return skinwin_height(app.skin_eq, app.skin_pl); }

static void apply_window_mode(void);
static void radio_search(const char *what);

static void skin_resize(void)
{
    int w = SKW_SIZE(SKW_W, app.skin_half), h = SKW_SIZE(skin_h(), app.skin_half);
    skinwin_setup(&skw, &skin, app.skin_half, app.skin_eq, app.skin_pl);
#ifndef AW_MOBILE
    SDL_SetWindowSize(win, w, h);
#else
    (void)w; (void)h;
#endif
    scr_w = 0;
    hq_force_full = 1;
}

static const char *sk_pl_name(void *ctx, int i) { (void)ctx; return i >= 0 && i < pl.n ? pl.it[i].name : ""; }

static void skin_state(struct SkinState *s)
{
    static char title[AW_STR * 2 + 40], status[200];
    static int bars[19], peaks[19], scope[76];
    int i, rows = skinwin_pl_rows(&skw);
    memset(s, 0, sizeof(*s));
    s->state = ps.state == PS_PAUSED ? 2 : (ps.state == PS_PLAYING || ps.state == PS_CONNECTING || ps.state == PS_BUFFERING) ? 1 : 0;
    s->elapsed = (long)(ps.elapsed_ms / 1000);
    s->total = ps.stream ? 0 : (long)(ps.duration_ms / 1000);
    s->remaining = sk_remaining;
    if (sk_note[0] && tick < sk_note_until) s->title = sk_note;
    else {
        char *p = title;
        const char *t = ps.title[0] ? ps.title : (app.cur >= 0 && app.cur < pl.n) ? pl.it[app.cur].name : "AmiWave " AW_VERSION;
        if (app.cur >= 0) { sprintf(p, "%d. ", app.cur + 1); p += strlen(p); }
        if (ps.artist[0] && !strstr(t, ps.artist)) { strcpy(p, ps.artist); strcat(p, " - "); p += strlen(p); }
        strcpy(p, t);
        if (s->total) { p += strlen(p); sprintf(p, " (%ld:%02ld)", s->total / 60, s->total % 60); }
        if (ps.state == PS_ERROR && ps.message[0]) aw_strlcpy(title, ps.message, sizeof(title));
        s->title = title;
    }
    s->kbps = (int)ps.bitrate;
    s->khz = (int)((ps.rate + 500) / 1000);
    s->stereo = s->state ? 1 : -1;
    s->volume = app.volume * 100 / 64;
    if (!ps.stream && ps.seekable && ps.duration_ms)
        s->pos = (seeking || seek_show > 0) ? seek_pm : (int)((unsigned long long)ps.elapsed_ms * 1000 / ps.duration_ms);
    else s->pos = -1;
    if (s->pos > 1000) s->pos = 1000;
    s->shuffle = app.shuffle;
    s->repeat = app.repeat;
    s->show_eq = app.skin_eq;
    s->show_pl = app.skin_pl;
    s->eq_on = app.eq_on;
    for (i = 0; i < 10; i++) s->eq[i] = app.eq_band[i];
    s->pre = app.eq_pre;
    s->vis_mode = app.visoff ? 2 : sk_vis;
    s->viz = &viz;
    s->wave = vis_window;
    s->vis_frame = tick;
    for (i = 0; i < 19; i++) {
        int b = i * VIZ_BANDS / 19;
        long l = vis.level[b] >> 10, k = vis.peak[b] >> 10;
        bars[i] = l < 0 ? 0 : l > 16 ? 16 : (int)l;
        peaks[i] = k < 0 ? 0 : k > 16 ? 16 : (int)k;
    }
    for (i = 0; i < 76; i++) {
        long v = vis_window[i * VIS_SAMPLES / 76] / 2048;
        scope[i] = v < -8 ? -8 : v > 7 ? 7 : (int)v;
    }
    s->bars = bars; s->peaks = peaks; s->scope = scope;
    s->blink = ps.state != PS_PAUSED || (tick / 12) % 2 == 0;
    s->active = (SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS) != 0;
    if (sk_top > pl.n - rows) sk_top = pl.n - rows;
    if (sk_top < 0) sk_top = 0;
    if (sk_sel >= pl.n) sk_sel = pl.n - 1;
    s->pl_count = pl.n;
    s->pl_cur = app.cur;
    s->pl_sel = sk_sel;
    s->pl_top = sk_top;
    s->pl_name = sk_pl_name;
    s->pl_total = -1;
    s->marquee_t = tick;
    if (note[0] && tick < note_until) aw_strlcpy(status, note, sizeof(status));
    else if (ps.state == PS_PLAYING || ps.state == PS_PAUSED)
        sprintf(status, "Decoding %d%%%s", ps.dec_pct, ps.stream ? "   stream" : "");
    else if (ps.state == PS_CONNECTING) strcpy(status, "Connecting...");
    else strcpy(status, "Tap Settings below for options");
    s->status = status;
}

static int skin_w(void) { return SKW_SIZE(SKW_W, app.skin_half); }
static int skin_hh(void) { return SKW_SIZE(skin_h(), app.skin_half); }

/* screen pixels to the skin's */
static void to_skin(int x, int y, int *sx, int *sy)
{
    *sx = sk_dst.w ? (int)((long)(x - sk_dst.x) * skin_w() / sk_dst.w) : x;
    *sy = sk_dst.h ? (int)((long)(y - sk_dst.y) * skin_hh() / sk_dst.h) : y;
}

static int ensure_fb(int w, int h)
{
    long need = (long)w * h * 4;
    if (need > fb_size) {
        free(fb);
        fb = malloc((size_t)need);
        fb_size = fb ? need : 0;
        hq_force_full = 1;
    }
    return fb != NULL;
}

static int ensure_scr(int w, int h)
{
    long need = (long)w * h * 4;
    if (need > scr_size) {
        free(scr);
        scr = malloc((size_t)need);
        scr_size = scr ? need : 0;
    }
    if (!scr) return 0;
    scr_w = w;
    scr_h = h;
    if (!tex || tex_w != w || tex_h != h) {
        if (tex) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        tex_w = w;
        tex_h = h;
    }
    return tex != NULL;
}

/* src (sw x sh) into the screen at d, scaled (nearest pixel) */
static void blit_scaled(const uint32_t *src, int sw, int sh, const SDL_Rect *d)
{
    int x, y;
    if (d->w <= 0 || d->h <= 0) return;
    if (d->w == sw && d->h == sh) {
        for (y = 0; y < sh; y++) {
            int dy = d->y + y;
            if (dy < 0 || dy >= scr_h) continue;
            memcpy(scr + (long)dy * scr_w + d->x, src + (long)y * sw, (size_t)sw * 4);
        }
        return;
    }
    {
        static int *xmap;
        static int xmap_n;
        if (xmap_n < d->w) { free(xmap); xmap = malloc(sizeof(int) * (size_t)d->w); xmap_n = xmap ? d->w : 0; }
        if (!xmap) return;
        for (x = 0; x < d->w; x++) xmap[x] = (int)((long)x * sw / d->w);
        for (y = 0; y < d->h; y++) {
            int dy = d->y + y;
            const uint32_t *s = src + (long)((long)y * sh / d->h) * sw;
            uint32_t *o;
            if (dy < 0 || dy >= scr_h) continue;
            o = scr + (long)dy * scr_w + d->x;
            for (x = 0; x < d->w; x++) o[x] = s[xmap[x]];
        }
    }
}

static void fill_scr(uint32_t c)
{
    long i, n = (long)scr_w * scr_h;
    for (i = 0; i < n; i++) scr[i] = c;
}

/* ---- playing --------------------------------------------------------------- */

static const char *dl_local(const char *url);
static struct Prog *prog_find(const char *url);
static void art_hint(const char *loc, const char *url);
static const char *art_hint_for(const char *loc);
static void prog_start(const char *url, unsigned long feed_dur);

/* the player's title, artist (and so its cover) are for this list entry:
   the same address, the same through the phone's decoder, or its download */
static int ps_for(const char *loc)
{
    const char *d;
    if (!ps.loc[0] || !loc || !loc[0]) return 0;
    if (!strcmp(ps.loc, loc)) return 1;
    if (!strncmp(ps.loc, "pcast:", 6) && !strcmp(ps.loc + 6, loc)) return 1;
    d = dl_local(loc);
    return d && !strcmp(ps.loc, d);
}

static void play_index(int i)
{
    const char *local;
    if (i < 0 || i >= pl.n) return;
    app.cur = i;
#ifdef __ANDROID__
    {
        char c[300];
        snprintf(c, sizeof(c), "play %d of %d: %s", i + 1, pl.n, pl.it[i].loc);
        aw_crumb(c);
    }
#endif
    local = dl_local(pl.it[i].loc);         /* a podcast episode downloaded: the file */
    if (prog_find(pl.it[i].loc)) {
        prog_start(pl.it[i].loc, 0);
        app.show_art = 1;       /* an episode starts on its show's cover */
        {
            const char *h = art_hint_for(pl.it[i].loc);
            if (h) art_hint(pl.it[i].loc, h);       /* kept with its progress */
        }
    }
    if (!local && prog_find(pl.it[i].loc) && aac_streams()) {
        /* a streamed episode: through the phone's decoder, which can seek
           in it (go on where it was left, skip 15 s) */
        char u[1100];
        snprintf(u, sizeof(u), "pcast:%s", pl.it[i].loc);
        player_play(u);
    } else player_play(local ? local : pl.it[i].loc);
    hq_force_full = 1;
}

static int random_track(void)
{
    if (pl.n <= 1) return 0;
    {
        int k = (int)(((unsigned)rand()) % (unsigned)(pl.n - 1));
        return k >= app.cur ? k + 1 : k;
    }
}

static int episode_step(int dir);

static void next_track(int dir)
{
    if (episode_step(dir)) return;          /* a podcast episode: the show's next or previous */
    if (!pl.n) return;
    if (app.shuffle && dir > 0) { play_index(random_track()); return; }
    {
        int i = app.cur + dir;
        if (i >= pl.n) i = app.repeat ? 0 : pl.n - 1;
        if (i < 0) i = app.repeat ? pl.n - 1 : 0;
        play_index(i);
    }
}

static void play_pause(void)
{
    if (ps.state == PS_PLAYING && ps.stream) player_stop();
    else if (ps.state == PS_PLAYING) player_pause(1);
    else if (ps.state == PS_PAUSED) player_pause(0);
    else if (ps.state == PS_CONNECTING || ps.state == PS_BUFFERING) player_stop();
    else if (pl.n) play_index(app.cur < 0 ? 0 : app.cur);
}

static void set_volume(int v)
{
    app.volume = v < 0 ? 0 : v > 64 ? 64 : v;
    player_volume(app.volume);
}

static void eq_send(void) { player_eq(app.eq_on, app.eq_band, app.eq_pre); }

static void toggle_fav(void)
{
    int k;
    if (app.cur < 0 || app.cur >= pl.n) return;
    k = pl_find(&favs, pl.it[app.cur].loc);
    if (k >= 0) { pl_remove(&favs, k); set_note("Removed from the favourites"); }
    else { pl_add(&favs, pl.it[app.cur].loc, pl.it[app.cur].name); set_note("Added to the favourites"); }
    list_save(&favs, "favourites.m3u");
}


/* ---- picking songs from the phone for the playlist ------------------------- */
static struct PlList lib;               /* the phone's music, as Android (or Files) lists it */
static char pick_filter[128];           /* a search in it */

static void lib_cb(const char *path)
{
    if (pl_find(&lib, path) < 0) pl_add(&lib, path, aw_choose_name);
}

/* ---- ticking rows to add them to a playlist ----------------------------------
   In the song picker (mtab 4) always; in the radio stations and in a show's
   episodes after Select. The ticked ones then go to the playlist playing,
   a saved one, or a new one (the Add to sheet). */
static unsigned char *picked;           /* one per row of the list ticked in */
static int npicked, picked_cap, sel_mode;
static struct PlList addq;              /* what the Add to sheet will add */
static int addq_podcast;                /* (episodes: remembered as podcast episodes) */

static void sel_reset(int n)
{
    if (n > picked_cap) {
        unsigned char *p = realloc(picked, (size_t)n);
        if (!p) return;
        picked = p;
        picked_cap = n;
    }
    if (picked) memset(picked, 0, (size_t)picked_cap);
    npicked = 0;
}

static void sel_end(void) { sel_mode = 0; npicked = 0; if (picked) memset(picked, 0, (size_t)picked_cap); }

static int screen_pick(void);

static void pick_open(void)
{
    int n;
    lib.n = 0;
    n = aw_choose_files(lib_cb);
    if (n < 0) { set_note("AmiWave needs \"Music and audio\" allowed: Settings, Apps, AmiWave, Permissions"); return; }
    if (!lib.n) {
#ifdef AW_IOS
        set_note("Copy MP3s to AmiWave in the Files app first");
#else
        set_note("No music found on this device");
#endif
        return;
    }
    sel_reset(lib.n);
    pick_filter[0] = 0;
    sel_mode = 1;
    screen_pick();
}

static void pick_toggle(int k)
{
    if (!picked || k < 0 || k >= picked_cap) return;
    picked[k] = !picked[k];
    npicked += picked[k] ? 1 : -1;
}

static int list_count(void);
static int filter_ok(int k);

static void pick_all(int on)
{
    int k, n = list_count();
    if (!picked) return;
    npicked = 0;
    for (k = 0; k < n && k < picked_cap; k++) {
        if (filter_ok(k)) picked[k] = (unsigned char)on;
        npicked += picked[k];
    }
}

/* what's in addq onto list l: how many were new */
static int addq_into(struct PlList *l)
{
    int i, added = 0;
    for (i = 0; i < addq.n; i++)
        if (pl_find(l, addq.it[i].loc) < 0) { pl_add(l, addq.it[i].loc, addq.it[i].name); added++; }
    return added;
}

static void add_file_cb(const char *path)
{
    if (pl_find(&pl, path) < 0) pl_add(&pl, path, aw_choose_name);
}

static void open_files(int play)
{
    int before = pl.n;
    if (aw_choose_files(add_file_cb) < 0) {
        set_note("AmiWave needs \"Music and audio\" allowed: Settings, Apps, AmiWave, Permissions");
        return;
    }
    if (pl.n > before) {
        char t[64];
        list_save(&pl, "playlist.m3u");
        snprintf(t, sizeof(t), "%d added to the playlist", pl.n - before);
        set_note(t);
        if (play && ps.state != PS_PLAYING) play_index(before);
    }
#ifdef __ANDROID__
    else set_note("No new MP3s found on this device");
#elif defined(AW_IOS)
    else set_note("Copy MP3s to AmiWave in the Files app first");
#endif
}

/* the screens and the lists' places (the touch interface, below) */
enum { SCR_PLAYER, SCR_MUSIC, SCR_VIS, SCR_SETTINGS, NSCR };
static int screen, mtab;                /* mtab: 0 playlist, 1 radio, 2 favourites, 3 podcasts, 4 picking songs, 5 device songs */
static int pod_view;                    /* podcasts: 0 the shows, 1 one show's episodes */
/* scroll[NSCR]: the sheet; MS(t): music's lists (t 0..3 as mtab, 4 episodes) */
#define MS(t) (NSCR + 1 + (t))
#define LIBT (mtab == 4 || mtab == 5)   /* the device's songs: picking (4) or the Device button (5) */
static int scroll[NSCR + 8];            /* pixels */
static int scroll_max[NSCR + 8];        /* (MS(5): picking songs; MS(6): the player's episodes) */

/* ---- text entry (Open URL, radio search) ---------------------------------- */

enum { TE_NONE, TE_URL, TE_SEARCH, TE_FILTER, TE_PODCAST, TE_EPFILTER, TE_PLSAVE, TE_PICKFILTER, TE_NEWPL };
static void addto_new(const char *name);
static void playlist_save_as(const char *name);
static char ep_filter[128];             /* a search in one show's episodes */
static void pod_search(const char *what);
static char filter[128];                /* the playlist's search */
static char radio_what[256];
static int screen_music_radio(void);
static int te_kind;
static char te_text[512];
static char te_prompt[64];

/* the last searches of each kind (0 the playlist, 1 radio, 2 podcasts),
   newest first, kept in searches.txt as "kind<tab>text" (Latin-1) */
#define NRECENT 8
static char recent[4][NRECENT][128];      /* 3: searches in episodes */

static int recent_kind(int te) { return te == TE_FILTER || te == TE_PICKFILTER ? 0 : te == TE_SEARCH ? 1 : te == TE_PODCAST ? 2 : te == TE_EPFILTER ? 3 : -1; }

static void recent_save(void)
{
    char path[1200], line[160];
    SDL_RWops *f;
    int k, i;
    path_in(path, sizeof(path), aw_pref_dir(), "searches.txt");
    f = SDL_RWFromFile(path, "wb");
    if (!f) return;
    for (k = 0; k < 4; k++)
        for (i = 0; i < NRECENT; i++)
            if (recent[k][i][0]) {
                char u[400];
                aw_latin1_to_utf8(u, recent[k][i], sizeof(u));
                snprintf(line, sizeof(line), "%d\t%.150s\n", k, u);
                SDL_RWwrite(f, line, 1, strlen(line));
            }
    SDL_RWclose(f);
}

static void recent_load(void)
{
    char path[1200], *b, *p;
    int n[4] = { 0, 0, 0, 0 };
    path_in(path, sizeof(path), aw_pref_dir(), "searches.txt");
    b = read_all(path, NULL);
    if (!b) return;
    for (p = strtok(b, "\r\n"); p; p = strtok(NULL, "\r\n")) {
        int k = p[0] - '0';
        if (k < 0 || k > 3 || p[1] != '\t' || n[k] >= NRECENT) continue;
        aw_utf8_to_latin1(recent[k][n[k]++], (const unsigned char *)p + 2, (long)strlen(p + 2), sizeof(recent[0][0]));
    }
    free(b);
}

static void recent_add(int kind, const char *l1)
{
    int i, j;
    char t[128];
    if (kind < 0 || !l1[0]) return;
    aw_strlcpy(t, l1, sizeof(t));
    aw_trim(t);
    if (!t[0]) return;
    for (i = 0; i < NRECENT - 1 && aw_strnicmp(recent[kind][i], t, 128); i++) ;
    for (j = i; j > 0; j--) aw_strlcpy(recent[kind][j], recent[kind][j - 1], sizeof(recent[0][0]));
    aw_strlcpy(recent[kind][0], t, sizeof(recent[0][0]));
    recent_save();
}

static void text_entry(int kind, const char *prompt)
{
    te_kind = kind;
    te_text[0] = 0;
    aw_strlcpy(te_prompt, prompt, sizeof(te_prompt));
    /* a fresh start for the keyboard: nothing left over from the last box */
    if (SDL_IsTextInputActive()) SDL_StopTextInput();
    SDL_FlushEvents(SDL_TEXTEDITING, SDL_TEXTINPUT);
    SDL_StartTextInput();
}


static void text_done(int ok)
{
    int kind = te_kind;
    te_kind = TE_NONE;
    SDL_StopTextInput();
    if (!ok) return;
    if (kind == TE_FILTER && !te_text[0]) { filter[0] = 0; return; }
    if (kind == TE_EPFILTER && !te_text[0]) { ep_filter[0] = 0; return; }
    if (kind == TE_PICKFILTER && !te_text[0]) { pick_filter[0] = 0; return; }
    if (!te_text[0]) return;
    {
        char l1[300];
        aw_utf8_to_latin1(l1, (unsigned char *)te_text, (long)strlen(te_text), sizeof(l1));
        recent_add(recent_kind(kind), l1);
    }
    if (kind == TE_URL) {
        char u[600];
        if (aw_strnicmp(te_text, "http", 4)) snprintf(u, sizeof(u), "http://%s", te_text);
        else aw_strlcpy(u, te_text, sizeof(u));
        pl_add(&pl, u, NULL);
        list_save(&pl, "playlist.m3u");
        play_index(pl.n - 1);
    } else if (kind == TE_SEARCH) {
        char l1[512];
        aw_utf8_to_latin1(l1, (unsigned char *)te_text, (long)strlen(te_text), sizeof(l1));
        screen_music_radio();
        radio_search(l1);
    } else if (kind == TE_PODCAST) {
        char l1[256];
        aw_utf8_to_latin1(l1, (unsigned char *)te_text, (long)strlen(te_text), sizeof(l1));
        screen = SCR_MUSIC; mtab = 3; pod_view = 0;
        pod_search(l1);
    } else if (kind == TE_PLSAVE) {
        char l1[64];
        aw_utf8_to_latin1(l1, (unsigned char *)te_text, (long)strlen(te_text), sizeof(l1));
        playlist_save_as(l1);
    } else if (kind == TE_NEWPL) {
        char l1[64];
        aw_utf8_to_latin1(l1, (unsigned char *)te_text, (long)strlen(te_text), sizeof(l1));
        addto_new(l1);
    } else if (kind == TE_PICKFILTER) {
        aw_utf8_to_latin1(pick_filter, (unsigned char *)te_text, (long)strlen(te_text), sizeof(pick_filter));
        scroll[MS(5)] = 0;
    } else if (kind == TE_EPFILTER) {
        aw_utf8_to_latin1(ep_filter, (unsigned char *)te_text, (long)strlen(te_text), sizeof(ep_filter));
        scroll[MS(4)] = 0;
    } else if (kind == TE_FILTER) {
        aw_utf8_to_latin1(filter, (unsigned char *)te_text, (long)strlen(te_text), sizeof(filter));
    }
}

static struct Station stations[RADIO_MAX];
static int nstations;
static char radio_msg[128] = "Fetching the top stations...";
static SDL_Thread *radio_th;
static volatile int radio_done;
static struct Station radio_res[RADIO_MAX];
static int radio_n;
static char radio_err[128];
/* the station kinds: a tag in the directory ("" all of them; "@" the
   phone's own country) */
static const struct { const char *name, *tag; } rgenres[] = {
    { "All", "" }, { "Near me", "@" }, { "Pop", "pop" }, { "Rock", "rock" }, { "Classic rock", "classic rock" },
    { "80s", "80s" }, { "90s", "90s" }, { "Oldies", "oldies" }, { "Dance", "dance" }, { "Electronic", "electronic" },
    { "Hip hop", "hip hop" }, { "Jazz", "jazz" }, { "Classical", "classical" }, { "Country", "country" },
    { "Chillout", "chillout" }, { "Metal", "metal" }, { "News", "news" }, { "Talk", "talk" }, { "Sports", "sports" },
    { "Christian", "christian" } };
#define NRGENRES ((int)(sizeof(rgenres) / sizeof(rgenres[0])))
static char radio_cc[4];
static int radio_thread(void *ud)
{
    int g = app.rgenre >= 0 && app.rgenre < NRGENRES ? app.rgenre : 0;
    char cc[4];
    (void)ud;
    aw_strlcpy(cc, radio_cc, sizeof(cc));
    if (cc[0] >= 'a') { cc[0] = (char)(cc[0] - 32); cc[1] = (char)(cc[1] - 32); }
    radio_n = radio_fetch(radio_what, rgenres[g].tag[0] == '@' ? NULL : rgenres[g].tag,
                          rgenres[g].tag[0] == '@' && cc[0] ? cc : NULL, radio_res, RADIO_MAX, radio_err, sizeof(radio_err));
    radio_done = 1;
    return 0;
}

static void radio_search(const char *what)
{
    if (radio_th) return;
    aw_strlcpy(radio_what, what ? what : "", sizeof(radio_what));
    if (!radio_cc[0]) {     /* the phone's country, for "Near me" */
        SDL_Locale *lc = SDL_GetPreferredLocales();
        if (lc) {
            int i;
            for (i = 0; lc[i].language; i++)
                if (lc[i].country && strlen(lc[i].country) == 2) { aw_strlcpy(radio_cc, lc[i].country, sizeof(radio_cc)); break; }
            SDL_free(lc);
        }
        if (!radio_cc[0]) aw_strlcpy(radio_cc, "US", sizeof(radio_cc));
    }
    snprintf(radio_msg, sizeof(radio_msg), what && *what ? "Searching for %s..." : "Fetching the stations...", what);
    radio_done = 0;
    radio_th = SDL_CreateThread(radio_thread, "AmiWave radio", NULL);
}

static void radio_list_new(void);

static void radio_poll(void)
{
    if (radio_th && radio_done) {
        SDL_WaitThread(radio_th, NULL);
        radio_th = NULL;
        nstations = radio_n;
        memcpy(stations, radio_res, sizeof(stations[0]) * (size_t)radio_n);
        if (nstations && radio_what[0]) snprintf(radio_msg, sizeof(radio_msg), "%d stations for %s", nstations, radio_what);
        else if (nstations) snprintf(radio_msg, sizeof(radio_msg), "%d stations", nstations);
        else aw_strlcpy(radio_msg, radio_err, sizeof(radio_msg));
        radio_list_new();
    }
}

/* ---- podcasts: a search (or the starred ones), and one show's episodes ---- */

static struct Podcast pod_shows[PODCAST_MAX], pod_res[PODCAST_MAX];
static int npod_shows, pod_res_n;
static struct Episode pod_eps[EPISODE_MAX], pod_eres[EPISODE_MAX];
static int npod_eps, pod_eres_n;
static long date_key(const char *d);
static int ep_cmp_old;
static int ep_cmp(const void *a, const void *b)
{
    const struct Episode *x = a, *y = b;
    long kx = date_key(x->date), ky = date_key(y->date);
    if (kx == ky) return 0;
    return ep_cmp_old ? (kx < ky ? -1 : 1) : (kx > ky ? -1 : 1);
}
/* the show's episodes newest first, or oldest first (a stable sort: the
   feed's order kept within a day) */
static void eps_sort(struct Episode *e, int n)
{
    int i, j;
    ep_cmp_old = app.ep_old;
    for (i = 1; i < n; i++) {           /* insertion: stable, and n is small */
        struct Episode t = e[i];
        for (j = i; j > 0 && ep_cmp(&e[j - 1], &t) > 0; j--) e[j] = e[j - 1];
        e[j] = t;
    }
}
static char pod_what[256];               /* the search; empty: the starred podcasts */
static char pod_msg[160] = "";
static char pod_show[128], pod_feed[512]; /* the show whose episodes are shown */
static char pod_res_title[128], pod_err[128], pod_res_art[512], pod_art[512];
static SDL_Thread *pod_th;
static volatile int pod_done;
static int pod_job;                      /* 1 search, 2 episodes, 3 discover */

/* ---- discover: with no search, under your podcasts: suggestions (from your
   last podcast searches) and Apple's chart of the top shows ---- */
#define DISC_MAX 64
static struct Podcast dsc[DISC_MAX], disc_res[DISC_MAX];
static char disc_sub[DISC_MAX][96], disc_res_sub[DISC_MAX][96];
static int ndisc, disc_res_n, dvis[DISC_MAX], ndvis;
static unsigned long disc_at;            /* when it came (ms); 0 never */
static char disc_cc[4] = "us";
static const struct { const char *name; int id; } genres[] = {
    { "All", 0 }, { "Arts", 1301 }, { "Business", 1321 }, { "Comedy", 1303 }, { "Education", 1304 },
    { "Fiction", 1483 }, { "Health & Fitness", 1512 }, { "History", 1487 }, { "Kids & Family", 1305 },
    { "Leisure", 1502 }, { "Music", 1310 }, { "News", 1489 }, { "Religion & Spirituality", 1314 },
    { "Science", 1533 }, { "Society & Culture", 1324 }, { "Sports", 1545 }, { "Technology", 1318 },
    { "True Crime", 1488 }, { "TV & Film", 1309 } };
#define NGENRES ((int)(sizeof(genres) / sizeof(genres[0])))
static char disc_terms[3][128];

static int disc_has(const struct Podcast *a, int n, const char *feed)
{
    int i;
    for (i = 0; i < n; i++) if (!strcmp(a[i].feed, feed)) return 1;
    return 0;
}

static void disc_job(void)
{
    struct Podcast tmp[8];
    char e[128];
    int t, i, n = 0, c;
    for (t = 0; t < 3 && disc_terms[t][0]; t++) {      /* suggested: a few for each of your searches */
        int m = podcast_search(disc_terms[t], tmp, 8, e, sizeof(e)), took = 0;
        for (i = 0; i < m && took < 4 && n < DISC_MAX; i++) {
            if (disc_has(disc_res, n, tmp[i].feed)) continue;
            disc_res[n] = tmp[i];
            snprintf(disc_res_sub[n], sizeof(disc_res_sub[0]), "Suggested: you looked for %s", disc_terms[t]);
            n++; took++;
        }
    }
    {
        static struct Podcast top[50];
        int m = podcast_top(genres[disc_genre_i].id, disc_cc, top, 50, pod_err, sizeof(pod_err));
        for (i = 0, c = 0; i < m && n < DISC_MAX; i++) {
            c++;
            if (disc_has(disc_res, n, top[i].feed)) continue;
            disc_res[n] = top[i];
            snprintf(disc_res_sub[n], sizeof(disc_res_sub[0]), "#%d in %s%s", c,
                     disc_genre_i ? genres[disc_genre_i].name : "Top podcasts", top[i].author[0] ? " \xb7 " : "");
            if (top[i].author[0]) {
                long l = (long)strlen(disc_res_sub[n]);
                aw_strlcpy(disc_res_sub[n] + l, top[i].author, (long)sizeof(disc_res_sub[0]) - l);
            }
            n++;
        }
    }
    disc_res_n = n;
}

/* the ones shown: not already yours */
static void disc_rebuild(void)
{
    int i;
    for (i = ndvis = 0; i < ndisc; i++) if (pl_find(&pods, dsc[i].feed) < 0) dvis[ndvis++] = i;
}

static int pod_thread(void *ud)
{
    (void)ud;
    if (pod_job == 3) disc_job();
    else if (pod_job == 1) pod_res_n = podcast_search(pod_what, pod_res, PODCAST_MAX, pod_err, sizeof(pod_err));
    else pod_eres_n = podcast_episodes(pod_feed, pod_eres, EPISODE_MAX, pod_res_title, sizeof(pod_res_title),
                                       pod_res_art, sizeof(pod_res_art), pod_err, sizeof(pod_err));
    pod_done = 1;
    return 0;
}

static void pod_search(const char *what)
{
    if (pod_th) return;
    aw_strlcpy(pod_what, what ? what : "", sizeof(pod_what));
    if (!pod_what[0]) { npod_shows = 0; pod_msg[0] = 0; return; }   /* the starred ones */
    snprintf(pod_msg, sizeof(pod_msg), "Searching for %s...", pod_what);
    pod_job = 1;
    pod_done = 0;
    npod_shows = 0;
    pod_th = SDL_CreateThread(pod_thread, "AmiWave podcasts", NULL);
}

/* discover again (with no search shown): when it's an hour old, or asked */
static void disc_fetch(int force)
{
    int t, n = 0;
    if (force) disc_at = 0;         /* (if busy now: as soon as it's free) */
    if (disc_genre_i < 0 || disc_genre_i >= NGENRES) disc_genre_i = 0;
    if (pod_th || pod_what[0]) return;
    if (!force && disc_at && SDL_GetTicks() - disc_at < 3600000UL) return;
    for (t = 0; t < NRECENT && n < 3; t++) if (recent[2][t][0]) aw_strlcpy(disc_terms[n++], recent[2][t], sizeof(disc_terms[0]));
    for (; n < 3; n++) disc_terms[n][0] = 0;
    {
        SDL_Locale *lc = SDL_GetPreferredLocales();     /* the phone's country, for the chart */
        if (lc) {
            int i;
            for (i = 0; lc[i].language; i++)
                if (lc[i].country && strlen(lc[i].country) == 2) {
                    disc_cc[0] = (char)tolower((unsigned char)lc[i].country[0]);
                    disc_cc[1] = (char)tolower((unsigned char)lc[i].country[1]);
                    disc_cc[2] = 0;
                    break;
                }
            SDL_free(lc);
        }
    }
    disc_at = SDL_GetTicks() | 1;
    snprintf(pod_msg, sizeof(pod_msg), "Finding podcasts...");
    pod_job = 3;
    pod_done = 0;
    pod_th = SDL_CreateThread(pod_thread, "AmiWave podcasts", NULL);
}

static void pod_open(const char *feed, const char *name)
{
    if (pod_th) return;
    aw_strlcpy(pod_feed, feed, sizeof(pod_feed));
    aw_strlcpy(pod_show, name, sizeof(pod_show));
    snprintf(pod_msg, sizeof(pod_msg), "Fetching the episodes...");
    pod_res_art[0] = 0;
    ep_filter[0] = 0;
    sel_end();
    pod_view = 1;
    npod_eps = 0;
    scroll[MS(4)] = 0;
    pod_job = 2;
    pod_done = 0;
    pod_th = SDL_CreateThread(pod_thread, "AmiWave podcasts", NULL);
}

static void pod_poll(void)
{
    if (!pod_th || !pod_done) return;
    SDL_WaitThread(pod_th, NULL);
    pod_th = NULL;
    if (pod_job == 3) {
        if (disc_res_n) {
            ndisc = disc_res_n;
            memcpy(dsc, disc_res, sizeof(dsc[0]) * (size_t)ndisc);
            memcpy(disc_sub, disc_res_sub, sizeof(disc_sub[0]) * (size_t)ndisc);
            pod_msg[0] = 0;
        } else { aw_strlcpy(pod_msg, pod_err, sizeof(pod_msg)); disc_at = 0; }
        disc_rebuild();
    } else if (pod_job == 1) {
        npod_shows = pod_res_n;
        memcpy(pod_shows, pod_res, sizeof(pod_shows[0]) * (size_t)pod_res_n);
        if (npod_shows) snprintf(pod_msg, sizeof(pod_msg), "%d podcasts for %s", npod_shows, pod_what);
        else aw_strlcpy(pod_msg, pod_err, sizeof(pod_msg));
        scroll[MS(3)] = 0;
    } else {
        npod_eps = pod_eres_n;
        memcpy(pod_eps, pod_eres, sizeof(pod_eps[0]) * (size_t)pod_eres_n);
        eps_sort(pod_eps, npod_eps);
        if (pod_res_title[0] && !pod_show[0]) aw_strlcpy(pod_show, pod_res_title, sizeof(pod_show));
        if (pod_res_art[0]) aw_strlcpy(pod_art, pod_res_art, sizeof(pod_art));
        if (pod_art[0] && pl_find(&pods, pod_feed) >= 0) podart_set(pod_feed, pod_art);
        if (npod_eps) snprintf(pod_msg, sizeof(pod_msg), "%d episodes", npod_eps);
        else aw_strlcpy(pod_msg, pod_err, sizeof(pod_msg));
    }
}

/* a podcast starred: kept in podcasts.m3u (its feed, its name) */
/* ---- covers of the shows, small, for the tiles: fetched one at a time
   in the background, kept on disk (Covers/) and the last ones in memory ---- */
#define TH_SIZE 144
#define NTHUMB 120
static struct Thumb { char url[512]; uint32_t *px; int state; unsigned long used; } thumbs[NTHUMB];
static SDL_Thread *th_thread;
static volatile int th_done;
static int th_job = -1;
static uint32_t *th_res;
static char th_url[512];

static unsigned long th_hash(const char *s)
{
    unsigned long h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h & 0xFFFFFFFFUL;
}

static int th_work(void *ud)
{
    char dir[1200], path[1300];
    uint32_t *big, *out = NULL;
    long len = 0;
    (void)ud;
    snprintf(dir, sizeof(dir), "%sCovers", aw_pref_dir());
    snprintf(path, sizeof(path), "%s/%08lx.raw", dir, th_hash(th_url));
    {   /* had before */
        char *b = read_all(path, &len);
        if (b && len == TH_SIZE * TH_SIZE * 4) { th_res = (uint32_t *)b; th_done = 1; return 0; }
        free(b);
    }
    big = art_from_url(th_url);
    if (big) {
        out = malloc(TH_SIZE * TH_SIZE * 4);
        if (out) {          /* ART_SIZE down to TH_SIZE: an average of each square */
            int x, y;
            for (y = 0; y < TH_SIZE; y++)
                for (x = 0; x < TH_SIZE; x++) {
                    int x0 = x * ART_SIZE / TH_SIZE, x1 = (x + 1) * ART_SIZE / TH_SIZE, y0 = y * ART_SIZE / TH_SIZE, y1 = (y + 1) * ART_SIZE / TH_SIZE;
                    unsigned long r = 0, g = 0, bl = 0, n = 0;
                    int i, j;
                    for (j = y0; j < y1; j++) for (i = x0; i < x1; i++) {
                        uint32_t c = big[j * ART_SIZE + i];
                        r += c >> 16 & 255; g += c >> 8 & 255; bl += c & 255; n++;
                    }
                    if (!n) n = 1;
                    out[y * TH_SIZE + x] = 0xFF000000U | (uint32_t)(r / n) << 16 | (uint32_t)(g / n) << 8 | (uint32_t)(bl / n);
                }
            {
                SDL_RWops *f;
                mkdir(dir, 0755);
                f = SDL_RWFromFile(path, "wb");
                if (f) { SDL_RWwrite(f, out, 1, TH_SIZE * TH_SIZE * 4); SDL_RWclose(f); }
            }
        }
        free(big);
    }
    th_res = out;
    th_done = 1;
    return 0;
}

/* each frame: a fetched cover in; the next wanted one (most recently asked) out */
static void th_poll(void)
{
    int i, best = -1;
    if (th_thread && th_done) {
        SDL_WaitThread(th_thread, NULL);
        th_thread = NULL;
        if (th_job >= 0 && !strcmp(thumbs[th_job].url, th_url)) {
            free(thumbs[th_job].px);
            thumbs[th_job].px = th_res;
            thumbs[th_job].state = th_res ? 2 : 3;
        } else free(th_res);
        th_res = NULL;
        th_job = -1;
    }
    if (th_thread) return;
    for (i = 0; i < NTHUMB; i++)
        if (thumbs[i].url[0] && thumbs[i].state == 0 && SDL_GetTicks() - thumbs[i].used < 1500 &&
            (best < 0 || thumbs[i].used > thumbs[best].used)) best = i;
    if (best < 0) return;
    th_job = best;
    thumbs[best].state = 1;
    aw_strlcpy(th_url, thumbs[best].url, sizeof(th_url));
    th_done = 0;
    th_thread = SDL_CreateThread(th_work, "AmiWave covers", NULL);
    if (!th_thread) { thumbs[best].state = 3; th_job = -1; }
}

/* the cover for url (NULL while it comes, or if there is none) */
static const uint32_t *thumb(const char *url)
{
    int i, free_i = -1, old = -1;
    if (!url || !url[0] || strlen(url) >= sizeof(thumbs[0].url)) return NULL;
    for (i = 0; i < NTHUMB; i++) {
        if (!strcmp(thumbs[i].url, url)) { thumbs[i].used = SDL_GetTicks(); return thumbs[i].state == 2 ? thumbs[i].px : NULL; }
        if (!thumbs[i].url[0]) { if (free_i < 0) free_i = i; }
        else if (i != th_job && (old < 0 || thumbs[i].used < thumbs[old].used)) old = i;
    }
    i = free_i >= 0 ? free_i : old;
    if (i < 0) return NULL;
    free(thumbs[i].px);
    memset(&thumbs[i], 0, sizeof(thumbs[0]));
    aw_strlcpy(thumbs[i].url, url, sizeof(thumbs[0].url));
    thumbs[i].used = SDL_GetTicks();
    return NULL;
}

/* your podcasts' covers: podart.txt, "feed<tab>cover address" */
static struct PlList podart;            /* (loc: the feed, name: the cover) */
static int podart_loaded;
static const char *podart_get(const char *feed)
{
    int k;
    if (!podart_loaded) { podart_loaded = 1; list_load(&podart, "podart.m3u"); }
    k = pl_find(&podart, feed);
    return k >= 0 ? podart.it[k].name : NULL;
}
static void podart_set(const char *feed, const char *art)
{
    int k;
    if (!art || !art[0] || !feed[0] || strlen(art) >= AW_STR) return;
    podart_get(feed);
    k = pl_find(&podart, feed);
    if (k >= 0 && !strcmp(podart.it[k].name, art)) return;
    if (k >= 0) aw_strlcpy(podart.it[k].name, art, sizeof(podart.it[0].name));
    else pl_add(&podart, feed, art);
    list_save(&podart, "podart.m3u");
}

static void pod_star(const char *feed, const char *name)
{
    int k = pl_find(&pods, feed);
    if (k >= 0) { pl_remove(&pods, k); set_note("Removed from your podcasts"); }
    else { pl_add(&pods, feed, name); set_note("Added to your podcasts"); }
    list_save(&pods, "podcasts.m3u");
    disc_rebuild();
}

/* any row's star: a song, a station or an episode into the favourites */
static void fav_star(const char *loc, const char *name)
{
    int k = pl_find(&favs, loc);
    if (k >= 0) { pl_remove(&favs, k); set_note("Removed from the favourites"); }
    else { pl_add(&favs, loc, name); set_note("Added to the favourites"); }
    list_save(&favs, "favourites.m3u");
}

/* ---- podcast episodes: how far each was listened to ------------------------
   progress.txt: "address<tab>position ms<tab>length ms<tab>finished". The
   length from the player, else from the feed (a streamed MP3 has none).
   Played again, an episode goes on where it was left. */
#define NPROG 600
static struct Prog { char url[512]; unsigned long pos, dur; int fin; char date[16]; char art[400]; } prog[NPROG];
static int nprog, prog_dirty;
static unsigned long prog_saved_at;
static unsigned long resume_ms;          /* to seek to once the episode plays */
static char resume_loc[512];

static struct Prog *prog_find(const char *url)
{
    int i;
    for (i = 0; i < nprog; i++) if (!strcmp(prog[i].url, url)) return &prog[i];
    return NULL;
}

static struct Prog *prog_get(const char *url)
{
    struct Prog *p = prog_find(url);
    if (p) return p;
    if (nprog == NPROG) { memmove(prog, prog + 1, sizeof(prog[0]) * (NPROG - 1)); nprog--; }
    p = &prog[nprog++];
    memset(p, 0, sizeof(*p));
    aw_strlcpy(p->url, url, sizeof(p->url));
    return p;
}

static void prog_save(void)
{
    char path[1200], line[1400];
    SDL_RWops *f;
    int i;
    path_in(path, sizeof(path), aw_pref_dir(), "progress.txt");
    f = SDL_RWFromFile(path, "wb");
    if (!f) return;
    for (i = 0; i < nprog; i++) {
        snprintf(line, sizeof(line), "%s\t%lu\t%lu\t%d\t%s\t%s\n", prog[i].url, prog[i].pos, prog[i].dur, prog[i].fin, prog[i].date, prog[i].art);
        SDL_RWwrite(f, line, 1, strlen(line));
    }
    SDL_RWclose(f);
    prog_dirty = 0;
}

static void prog_load(void)
{
    char path[1200], *b, *p;
    path_in(path, sizeof(path), aw_pref_dir(), "progress.txt");
    b = read_all(path, NULL);
    if (!b) return;
    for (p = strtok(b, "\r\n"); p && nprog < NPROG; p = strtok(NULL, "\r\n")) {
        char *t1 = strchr(p, '\t'), *t2, *t3, *t4;
        if (!t1) continue;
        *t1++ = 0;
        t2 = strchr(t1, '\t'); if (!t2) continue; *t2++ = 0;
        t3 = strchr(t2, '\t'); if (!t3) continue; *t3++ = 0;
        t4 = strchr(t3, '\t'); if (t4) *t4++ = 0;     /* the episode's date, its show's cover (later files) */
        memset(&prog[nprog], 0, sizeof(prog[0]));
        if (t4) {
            char *t5 = strchr(t4, '\t');
            if (t5) { *t5++ = 0; aw_strlcpy(prog[nprog].art, t5, sizeof(prog[0].art)); }
            aw_strlcpy(prog[nprog].date, t4, sizeof(prog[0].date));
        }
        aw_strlcpy(prog[nprog].url, p, sizeof(prog[0].url));
        prog[nprog].pos = strtoul(t1, NULL, 10);
        prog[nprog].dur = strtoul(t2, NULL, 10);
        prog[nprog].fin = atoi(t3);
        nprog++;
    }
    free(b);
}

/* an episode's date kept with its progress, for lists that don't have the feed */
static void prog_date(const char *url, const char *date)
{
    struct Prog *p;
    if (!date || !date[0]) return;
    p = prog_get(url);
    if (strcmp(p->date, date)) { aw_strlcpy(p->date, date, sizeof(p->date)); prog_dirty = 1; }
}

/* "30 Dec 2026" as a number that sorts by time (0 when it can't be read) */
static long date_key(const char *d)
{
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int day = 0, year = 0;
    char m[8] = "";
    const char *f;
    if (sscanf(d, "%d %3s %d", &day, m, &year) != 3) return 0;
    f = strstr(mon, m);
    if (!f || !m[0]) return 0;
    return (long)year * 10000 + (long)((f - mon) / 3 + 1) * 100 + day;
}

/* 0..1000 listened, or -1 when not known */
static int prog_pm(const char *url)
{
    struct Prog *p = prog_find(url);
    if (!p || !p->dur) return -1;
    return p->pos >= p->dur ? 1000 : (int)(p->pos * 1000 / p->dur);
}

/* an episode starts: remember it, and where to go on from */
static void prog_start(const char *url, unsigned long feed_dur)
{
    struct Prog *p = prog_get(url);
    if (feed_dur && !p->dur) p->dur = feed_dur;
    resume_ms = !p->fin && p->pos > 15000 ? p->pos - 3000 : 0;
    aw_strlcpy(resume_loc, url, sizeof(resume_loc));
    if (p->fin) { p->fin = 0; p->pos = 0; }     /* heard again from the start */
    prog_dirty = 1;
}

/* every picture: the playing episode's place (and the resume, once it can) */
static void prog_tick(void)
{
    struct Prog *p;
    const char *loc;
    if (app.cur < 0 || app.cur >= pl.n) return;
    loc = pl.it[app.cur].loc;
    p = prog_find(loc);
    if (!p) return;
    if (resume_ms && !strcmp(resume_loc, loc) && ps.state == PS_PLAYING) {
        if (ps.seekable && ps.duration_ms) player_seek_ms((long)resume_ms, ps.duration_ms);
        resume_ms = 0;
    }
    if (ps.state == PS_PLAYING && ps.elapsed_ms > 1000) {
        if (ps.duration_ms) p->dur = ps.duration_ms;
        p->pos = ps.elapsed_ms;
        if (p->dur && p->pos + 30000 >= p->dur && p->dur > 60000) p->fin = 1;
        prog_dirty = 1;
    }
    if (prog_dirty && SDL_GetTicks() - prog_saved_at > 5000) { prog_save(); prog_saved_at = SDL_GetTicks(); }
}

/* the episode played to its end */
static void prog_finished(const char *url)
{
    struct Prog *p = prog_find(url);
    if (!p) return;
    p->fin = 1;
    p->pos = p->dur;
    prog_save();
}

/* the show an episode was played from: next and previous go along its
   episode list (as shown, newest first: next is the one below) */
static struct { char url[512], title[160], date[32]; long secs; int not_mp3; } ctx_eps[EPISODE_MAX];
static int nctx;
static char ctx_show[128], ctx_art[512];

static void episode_ctx_set(void)
{
    int i;
    for (i = 0; i < npod_eps && i < EPISODE_MAX; i++) {
        aw_strlcpy(ctx_eps[i].url, pod_eps[i].url, sizeof(ctx_eps[0].url));
        aw_strlcpy(ctx_eps[i].title, pod_eps[i].title, sizeof(ctx_eps[0].title));
        aw_strlcpy(ctx_eps[i].date, pod_eps[i].date, sizeof(ctx_eps[0].date));
        ctx_eps[i].secs = pod_eps[i].secs;
        ctx_eps[i].not_mp3 = pod_eps[i].not_mp3;
    }
    nctx = i;
    aw_strlcpy(ctx_show, pod_show, sizeof(ctx_show));
    aw_strlcpy(ctx_art, pod_art, sizeof(ctx_art));
}

static void art_hint(const char *loc, const char *url);
static struct Prog *prog_get(const char *url);

/* the playing episode's place in its show's list, or -1 */
static int episode_now(void)
{
    int i;
    if (!nctx || app.cur < 0 || app.cur >= pl.n) return -1;
    for (i = 0; i < nctx; i++) if (!strcmp(ctx_eps[i].url, pl.it[app.cur].loc)) return i;
    return -1;
}

/* another of the show's episodes, from the player's list */
static void episode_play(int j)
{
    char nm[AW_STR];
    int k;
    if (j < 0 || j >= nctx) return;
    if (ctx_eps[j].not_mp3 && !aac_available()) { set_note("That episode is AAC: AmiWave can't play it here"); return; }
    snprintf(nm, sizeof(nm), "%s - %s", ctx_show, ctx_eps[j].title);
    art_hint(ctx_eps[j].url, ctx_art);
    if (!prog_find(ctx_eps[j].url)) prog_get(ctx_eps[j].url);
    if (ctx_eps[j].secs > 0 && !prog_find(ctx_eps[j].url)->dur) prog_find(ctx_eps[j].url)->dur = (unsigned long)ctx_eps[j].secs * 1000;
    prog_date(ctx_eps[j].url, ctx_eps[j].date);
    k = pl_find(&pl, ctx_eps[j].url);
    if (k < 0) { pl_add(&pl, ctx_eps[j].url, nm); k = pl.n - 1; list_save(&pl, "playlist.m3u"); }
    play_index(k);
}

static int episode_step(int dir)
{
    int i, j;
    char nm[AW_STR];
    if (!nctx || app.cur < 0 || app.cur >= pl.n) return 0;
    for (i = 0; i < nctx && strcmp(ctx_eps[i].url, pl.it[app.cur].loc); i++) ;
    if (i == nctx) return 0;                /* not one of the show's: the playlist as usual */
    j = i + dir;
    if (j < 0 || j >= nctx) { set_note(dir > 0 ? "That was the last episode" : "That's the newest episode"); return 1; }
    if (ctx_eps[j].not_mp3 && !aac_available()) { set_note("That episode is AAC: AmiWave can't play it here"); return 1; }
    snprintf(nm, sizeof(nm), "%s - %s", ctx_show, ctx_eps[j].title);
    art_hint(ctx_eps[j].url, ctx_art);
    if (!prog_find(ctx_eps[j].url)) prog_get(ctx_eps[j].url);
    if (ctx_eps[j].secs > 0 && !prog_find(ctx_eps[j].url)->dur) prog_find(ctx_eps[j].url)->dur = (unsigned long)ctx_eps[j].secs * 1000;
    {
        int k = pl_find(&pl, ctx_eps[j].url);
        if (k < 0) { pl_add(&pl, ctx_eps[j].url, nm); k = pl.n - 1; list_save(&pl, "playlist.m3u"); }
        play_index(k);
    }
    return 1;
}

/* ---- podcast downloads: one at a time, in a thread, into Podcasts/ ----------- */

#include <sys/stat.h>
#define DLQ 24
static struct { char url[512], path[1200], name[AW_STR]; } dlq[DLQ];
static int dlq_n;
static SDL_Thread *dl_th;
static volatile int dl_done, dl_pct, dl_stop, dl_result;

static const char *dl_local(const char *url)
{
    int k = pl_find(&dls, url);
    if (k < 0) return NULL;
    {   /* still there? */
        SDL_RWops *f = SDL_RWFromFile(dls.it[k].name, "rb");
        if (!f) return NULL;
        SDL_RWclose(f);
    }
    return dls.it[k].name;
}

static int dl_queued(const char *url)        /* -1 not, 0 now, 1.. waiting */
{
    int i;
    for (i = 0; i < dlq_n; i++) if (!strcmp(dlq[i].url, url)) return i;
    return -1;
}

static int dl_thread(void *ud)
{
    (void)ud;
    dl_result = aw_http_download(dlq[0].url, dlq[0].path, &dl_pct, &dl_stop);
    dl_done = 1;
    return 0;
}

static void dl_next(void)
{
    if (dl_th || !dlq_n) return;
    dl_pct = 0;
    dl_done = 0;
    dl_stop = 0;
    dl_th = SDL_CreateThread(dl_thread, "AmiWave download", NULL);
}

static void dl_add(const char *url, const char *name, int aac)
{
    char dir[1200], file[200];
    int i, o = 0;
    if (dl_local(url) || dl_queued(url) >= 0 || dlq_n >= DLQ) return;
    snprintf(dir, sizeof(dir), "%sPodcasts", aw_pref_dir());
    mkdir(dir, 0755);
    for (i = 0; name[i] && o < 120; i++) {      /* a safe file name from "Show - Episode" */
        unsigned char c = (unsigned char)name[i];
        file[o++] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ? (char)c : '_';
    }
    file[o] = 0;
    aw_strlcpy(dlq[dlq_n].url, url, sizeof(dlq[0].url));
    snprintf(dlq[dlq_n].path, sizeof(dlq[0].path), "%s/%s_%u.%s", dir, file, (unsigned)(SDL_GetTicks() & 0xFFFF), aac ? "m4a" : "mp3");
    aw_strlcpy(dlq[dlq_n].name, name, sizeof(dlq[0].name));
    dlq_n++;
    set_note(dlq_n > 1 ? "Waiting to download" : "Downloading...");
    dl_next();
}

static void dl_delete(const char *url)
{
    int k = pl_find(&dls, url);
    if (k < 0) return;
    remove(dls.it[k].name);
    pl_remove(&dls, k);
    list_save(&dls, "downloads.m3u");
    set_note("Download deleted");
}

static void dl_poll(void)
{
    if (!dl_th || !dl_done) return;
    SDL_WaitThread(dl_th, NULL);
    dl_th = NULL;
    if (dl_result == 0) {
        pl_add(&dls, dlq[0].url, dlq[0].path);
        list_save(&dls, "downloads.m3u");
        set_note("Downloaded: you can skip around in it now");
    } else if (!dl_stop) set_note("The download didn't work");
    memmove(dlq, dlq + 1, sizeof(dlq[0]) * (size_t)(dlq_n - 1));
    dlq_n--;
    dl_next();
}

/* ---- saved playlists: Playlists/<name>.m3u ------------------------------------ */

#include <dirent.h>
#define MAX_PLAYLISTS 60
static char pls[MAX_PLAYLISTS][64];
static int npls;

static void playlists_scan(void)
{
    char dir[1200];
    DIR *d;
    struct dirent *e;
    npls = 0;
    snprintf(dir, sizeof(dir), "%sPlaylists", aw_pref_dir());
    d = opendir(dir);
    if (!d) return;
    while ((e = readdir(d)) != NULL && npls < MAX_PLAYLISTS) {
        long l = (long)strlen(e->d_name);
        if (l > 4 && !aw_strnicmp(e->d_name + l - 4, ".m3u", 4) && l - 4 < 64) {
            char u[64];
            memcpy(u, e->d_name, (size_t)(l - 4));
            u[l - 4] = 0;
            aw_utf8_to_latin1(pls[npls++], (const unsigned char *)u, l - 4, sizeof(pls[0]));
        }
    }
    closedir(d);
    {   /* by name */
        int i, j;
        for (i = 1; i < npls; i++)
            for (j = i; j > 0 && aw_strnicmp(pls[j - 1], pls[j], 64) > 0; j--) {
                char t[64];
                memcpy(t, pls[j], 64); memcpy(pls[j], pls[j - 1], 64); memcpy(pls[j - 1], t, 64);
            }
    }
}

/* the file for a name: letters, digits, spaces, - _ kept */
static void playlist_file(char *out, long size, const char *name)
{
    char safe[64], u[200];
    int i, o = 0;
    for (i = 0; name[i] && o < 60; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || c < 32) continue;
        safe[o++] = (char)c;
    }
    safe[o] = 0;
    aw_trim(safe);
    aw_latin1_to_utf8(u, safe[0] ? safe : "Playlist", sizeof(u));
    snprintf(out, size, "Playlists/%s.m3u", u);
}

static void playlist_save_as(const char *name)
{
    char rel[300], dir[1200];
    if (!name[0]) return;
    snprintf(dir, sizeof(dir), "%sPlaylists", aw_pref_dir());
    mkdir(dir, 0755);
    playlist_file(rel, sizeof(rel), name);
    list_save(&pl, rel);
    aw_strlcpy(app.plname, name, sizeof(app.plname));
    aw_trim(app.plname);
    set_note("Playlist saved");
}

/* ---- the playlist rearranged by dragging a row's grip ---- */
static int mv_on, mv_from, mv_off, mv_fy, mv_t, mv_ly0, mv_rowh;

static void pl_move(int from, int to)
{
    struct PlItem t;
    if (from == to || from < 0 || to < 0 || from >= pl.n || to >= pl.n) return;
    t = pl.it[from];
    if (from < to) memmove(&pl.it[from], &pl.it[from + 1], sizeof(t) * (size_t)(to - from));
    else memmove(&pl.it[to + 1], &pl.it[to], sizeof(t) * (size_t)(from - to));
    pl.it[to] = t;
    if (app.cur == from) app.cur = to;                  /* the one playing keeps playing */
    else if (from < app.cur && to >= app.cur) app.cur--;
    else if (from > app.cur && to <= app.cur) app.cur++;
    list_save(&pl, "playlist.m3u");
    if (app.plname[0]) {        /* the saved playlist of that name too */
        char rel[300];
        playlist_file(rel, sizeof(rel), app.plname);
        list_save(&pl, rel);
    }
}

static void playlist_load(const char *name)
{
    char rel[300], playing[1024] = "";
    int i;
    if (app.cur >= 0 && app.cur < pl.n && ps.state != PS_STOPPED) aw_strlcpy(playing, pl.it[app.cur].loc, sizeof(playing));
    playlist_file(rel, sizeof(rel), name);
    pl.n = 0;
    list_load(&pl, rel);
    app.cur = -1;
    for (i = 0; playing[0] && i < pl.n; i++) if (!strcmp(pl.it[i].loc, playing)) { app.cur = i; break; }
    aw_strlcpy(app.plname, name, sizeof(app.plname));
    list_save(&pl, "playlist.m3u");
    scroll[MS(0)] = 0;
    {
        char t[96];
        snprintf(t, sizeof(t), "%s: %d songs", name, pl.n);
        set_note(t);
    }
}

static void playlist_delete(const char *name)
{
    char rel[300], path[1200];
    playlist_file(rel, sizeof(rel), name);
    path_in(path, sizeof(path), aw_pref_dir(), rel);
    remove(path);
    if (!strcmp(app.plname, name)) app.plname[0] = 0;
    set_note("Playlist deleted");
}

/* ---- the Add to sheet's targets ------------------------------------------- */

static const char *row_loc(int k);
static const char *row_name(int k);

/* the ticked rows into addq; 0 when none */
static int sel_collect(void)
{
    int k, n = list_count();
    addq.n = 0;
    addq_podcast = mtab == 3 && pod_view;
    for (k = 0; k < n && k < picked_cap; k++)
        if (picked[k]) {
            pl_add(&addq, row_loc(k), row_name(k));
            if (addq_podcast) {     /* still a podcast episode later: its place kept, its picture */
                struct Prog *pg = prog_get(row_loc(k));
                if (!pg->dur && pod_eps[k].secs > 0) pg->dur = (unsigned long)pod_eps[k].secs * 1000;
                prog_date(row_loc(k), pod_eps[k].date);
                art_hint(row_loc(k), pod_art);
            }
        }
    return addq.n;
}

static void sel_done(int added, const char *where)
{
    char t[128];
    if (added) snprintf(t, sizeof(t), "%d added to %s", added, where);
    else snprintf(t, sizeof(t), "Those are in %s already", where);
    set_note(t);
    sel_end();
    if (mtab == 4) mtab = 0;
}

static void addto_saved(const char *name);
static void addto_current(void)
{
    int added;
    if (app.plname[0]) { addto_saved(app.plname); return; }    /* kept under its name too */
    added = addq_into(&pl);
    list_save(&pl, "playlist.m3u");
    sel_done(added, "the playlist");
}

static void addto_saved(const char *name)
{
    struct PlList t = { 0 };
    char rel[300], dir[1200];
    int added;
    playlist_file(rel, sizeof(rel), name);
    list_load(&t, rel);
    {   /* addq onto t */
        int i;
        added = 0;
        for (i = 0; i < addq.n; i++)
            if (pl_find(&t, addq.it[i].loc) < 0) { pl_add(&t, addq.it[i].loc, addq.it[i].name); added++; }
    }
    snprintf(dir, sizeof(dir), "%sPlaylists", aw_pref_dir());
    mkdir(dir, 0755);
    list_save(&t, rel);
    if (!strcmp(app.plname, name)) {    /* the one playing: it gets them too */
        addq_into(&pl);
        list_save(&pl, "playlist.m3u");
    }
    free(t.it);
    sel_done(added, name);
}

static void addto_new(const char *name)
{
    struct PlList t = { 0 };
    char rel[300], dir[1200];
    int i;
    if (!name[0]) return;
    for (i = 0; i < addq.n; i++) pl_add(&t, addq.it[i].loc, addq.it[i].name);
    snprintf(dir, sizeof(dir), "%sPlaylists", aw_pref_dir());
    mkdir(dir, 0755);
    playlist_file(rel, sizeof(rel), name);
    list_save(&t, rel);
    free(t.it);
    {
        char where[96];
        snprintf(where, sizeof(where), "the new playlist %s", name);
        sel_done(t.n, where);
    }
}

/* ---- cover art: for what's playing, in a thread ----------------------------
   A podcast episode: its show's picture (remembered when it was started);
   a file: the MP3's own picture, else (Settings: look up online) Apple's
   directory by its artist and title; a station: the directory by the
   artist and song it sends. Cleared when the song changes. */
static rgb_t mixc(rgb_t a, rgb_t b, int k);
static uint32_t *art_img;               /* ART_SIZE square, or NULL */
static rgb_t art_avg;
static char art_have[1400];             /* the key art_img is for */
static char art_asked[1400];            /* the key the thread works on */
static SDL_Thread *art_th;
static volatile int art_done;
static uint32_t *art_res;
static char art_j_loc[1024], art_j_what[400], art_j_url[512], art_j_artist[200], art_j_title[300];
static int art_j_stream, art_j_online;
static struct { char loc[512], url[512]; } art_hints[32];
static int art_nhints;

static void art_hint(const char *loc, const char *url)
{
    int i;
    if (!url || !url[0]) return;
    for (i = 0; i < art_nhints; i++) if (!strcmp(art_hints[i].loc, loc)) break;
    if (i == art_nhints) {
        if (art_nhints < 32) art_nhints++;
        else { memmove(art_hints, art_hints + 1, sizeof(art_hints[0]) * 31); i = 31; }
    }
    aw_strlcpy(art_hints[i].loc, loc, sizeof(art_hints[0].loc));
    aw_strlcpy(art_hints[i].url, url, sizeof(art_hints[0].url));
    {   /* an episode keeps its show's cover with its progress (after a restart too) */
        struct Prog *p = prog_find(loc);
        if (p && strcmp(p->art, url) && strlen(url) < sizeof(p->art)) { aw_strlcpy(p->art, url, sizeof(p->art)); prog_dirty = 1; }
    }
}

static const char *art_hint_for(const char *loc)
{
    int i;
    struct Prog *p;
    for (i = 0; i < art_nhints; i++) if (!strcmp(art_hints[i].loc, loc)) return art_hints[i].url;
    p = prog_find(loc);
    return p && p->art[0] ? p->art : NULL;
}

static int art_thread(void *ud)
{
    uint32_t *im = NULL;
    (void)ud;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);     /* the sound goes first */
    if (art_j_url[0]) im = art_from_url(art_j_url);
    if (!im && !art_j_stream && aw_strnicmp(art_j_loc, "http", 4)) im = art_from_file(art_j_loc);
    if (!im && art_j_online && art_j_artist[0] && art_j_title[0]) im = art_lookup_song(art_j_artist, art_j_title, 0);
    else if (!im && art_j_online && art_j_what[0]) {     /* a stream's "Artist - Title" */
        const char *d = strstr(art_j_what, " - ");
        if (d) {
            char a[200];
            aw_strlcpy(a, art_j_what, (long)(d - art_j_what) + 1 < (long)sizeof(a) ? (long)(d - art_j_what) + 1 : (long)sizeof(a));
            im = art_lookup_song(a, d + 3, 0);
        }
    }
    art_res = im;
    art_done = 1;
    return 0;
}

static void art_poll(void)
{
    char key[1400], what[400];
    const char *loc;
    if (art_th && art_done) {
        SDL_WaitThread(art_th, NULL);
        art_th = NULL;
        free(art_img);
        art_img = art_res;
        art_res = NULL;
        aw_strlcpy(art_have, art_asked, sizeof(art_have));
        if (art_img) {          /* the average colour, a little brighter */
            unsigned long r = 0, g = 0, b = 0;
            int i;
            for (i = 0; i < ART_SIZE * ART_SIZE; i += 7) { r += art_img[i] >> 16 & 255; g += art_img[i] >> 8 & 255; b += art_img[i] & 255; }
            i = ART_SIZE * ART_SIZE / 7 + 1;
            art_avg = mixc(RGB(r / i, g / i, b / i), 0xFFFFFF, 30);
        }
    }
    if (app.cur < 0 || app.cur >= pl.n) return;
    loc = pl.it[app.cur].loc;
    /* the player's title and artist only once they're this song's: a
       left-over name from the song before must not fetch its cover */
    if (!ps_for(loc)) {
        if (strncmp(art_have, loc, strlen(loc)) || art_have[strlen(loc)] != '|') { free(art_img); art_img = NULL; art_have[0] = 0; }
        return;
    }
    what[0] = 0;
    if (ps.artist[0] && ps.title[0]) snprintf(what, sizeof(what), "%s - %s", ps.artist, ps.title);
    else if (ps.stream && ps.title[0] && strstr(ps.title, " - ")) aw_strlcpy(what, ps.title, sizeof(what));
    snprintf(key, sizeof(key), "%s|%s", loc, art_hint_for(loc) ? "" : what);
    if (!strcmp(key, art_asked) || art_th) return;
    if (strcmp(key, art_have)) { free(art_img); art_img = NULL; art_have[0] = 0; }
    /* not while a song is starting: decoding a big cover then could hold up
       the sound */
    if ((ps.state == PS_PLAYING && ps.elapsed_ms < 1200) || ps.state == PS_CONNECTING || ps.state == PS_BUFFERING) return;
    aw_strlcpy(art_asked, key, sizeof(art_asked));
    aw_strlcpy(art_j_loc, loc, sizeof(art_j_loc));
    aw_strlcpy(art_j_what, what, sizeof(art_j_what));
    aw_strlcpy(art_j_artist, ps.stream ? "" : ps.artist, sizeof(art_j_artist));
    aw_strlcpy(art_j_title, ps.stream ? "" : ps.title, sizeof(art_j_title));
    aw_strlcpy(art_j_url, art_hint_for(loc) ? art_hint_for(loc) : "", sizeof(art_j_url));
    art_j_stream = ps.stream || !aw_strnicmp(loc, "http", 4);
    art_j_online = app.art_online;
    if (!art_j_url[0] && art_j_stream && !what[0]) { aw_strlcpy(art_have, key, sizeof(art_have)); return; }   /* nothing to go on */
    art_done = 0;
    art_th = SDL_CreateThread(art_thread, "AmiWave art", NULL);
}

/* ---- skins: choosing one ---------------------------------------------------- */


static void apply_window_mode(void)
{
    int want = app.skin[0] && skin_loaded;
    if (want && !skin_mode) {
        skin_mode = 1;
#ifndef AW_MOBILE
        SDL_GetWindowSize(win, &norm_w, &norm_h);
        SDL_SetWindowBordered(win, SDL_FALSE);
        SDL_SetWindowResizable(win, SDL_FALSE);
#endif
        skinwin_smooth = app.skin_smooth;
        skin_resize();
        sk_vis = app.visoff ? 2 : app.mode > 0 && app.mode < VIZ_STYLES ? SKV_STYLE + app.mode - 1 : 0;
    } else if (!want && skin_mode) {
        skin_mode = 0;
        skinwin_free(&skw);
#ifndef AW_MOBILE
        SDL_SetWindowBordered(win, SDL_TRUE);
        SDL_SetWindowResizable(win, SDL_TRUE);
        SDL_SetWindowSize(win, norm_w ? norm_w : app.w, norm_h ? norm_h : app.h);
#endif
    } else if (want) skin_resize();
    scr_w = 0;
    hq_force_full = 1;
}

static void set_skin(const char *name)
{
    aw_strlcpy(app.skin, name, sizeof(app.skin));
    if (name[0] && !skin_load(name)) {
        set_note("That skin couldn't be read");
        app.skin[0] = 0;
    }
    apply_window_mode();
}

/* ---- skins: the mouse -------------------------------------------------------- */

static void skin_action(int h)
{
    switch (h) {
    case SKH_CLOSE: case SKH_MINIMIZE: case SKH_OPTIONS: case SKH_ABOUT: break;
    case SKH_SHADE: app.skin_eq = app.skin_pl = 0; skin_resize(); break;
    case SKH_PREV: case SKH_PL_PREV: next_track(-1); break;
    case SKH_NEXT: case SKH_PL_NEXT: next_track(1); break;
    case SKH_PLAY: case SKH_PL_PLAY:
        if (ps.state == PS_PAUSED) player_pause(0);
        else if (sk_sel >= 0 && sk_sel != app.cur && app.skin_pl) play_index(sk_sel);
        else play_index(app.cur < 0 ? 0 : app.cur);
        break;
    case SKH_PAUSE: case SKH_PL_PAUSE: if (ps.state == PS_PLAYING || ps.state == PS_PAUSED) player_pause(ps.state == PS_PLAYING); break;
    case SKH_STOP: case SKH_PL_STOP: player_stop(); break;
    case SKH_EJECT: case SKH_PL_EJECT: open_files(1); break;
    case SKH_SHUFFLE: app.shuffle = !app.shuffle; skin_note(app.shuffle ? "Shuffle on" : "Shuffle off"); break;
    case SKH_REPEAT: app.repeat = !app.repeat; skin_note(app.repeat ? "Repeat on" : "Repeat off"); break;
    case SKH_EQBTN: app.skin_eq = !app.skin_eq; skin_resize(); break;
    case SKH_PLBTN: app.skin_pl = !app.skin_pl; skin_resize(); break;
    case SKH_EQ_CLOSE: app.skin_eq = 0; skin_resize(); break;
    case SKH_PL_CLOSE: app.skin_pl = 0; skin_resize(); break;
    case SKH_EQ_ON: app.eq_on = !app.eq_on; skin_note(app.eq_on ? "Equaliser on" : "Equaliser off"); eq_send(); break;
    case SKH_EQ_AUTO: skin_note("EQ: use Presets to step through"); break;
    case SKH_EQ_PRESETS: {
        char t[64];
        app.eq_p = (app.eq_p + 1) % NEQ;
        memcpy(app.eq_band, eq_preset[app.eq_p], 10);
        app.eq_pre = 0;
        app.eq_on = 1;
        snprintf(t, sizeof(t), "EQ preset: %s", eq_name[app.eq_p]);
        skin_note(t);
        eq_send();
        break;
    }
    case SKH_PL_ADD: open_files(0); break;
    case SKH_PL_REM:
        if (sk_sel >= 0 && sk_sel < pl.n) {
            pl_remove(&pl, sk_sel);
            if (app.cur > sk_sel) app.cur--;
            list_save(&pl, "playlist.m3u");
        }
        break;
    case SKH_PL_SEL: sk_sel = app.cur; break;
    case SKH_PL_MISC: case SKH_PL_LISTBTN: break;
    }
}

static void skin_slide(int what, int x, int y)
{
    struct SkinState s;
    int v;
    skin_state(&s);
    v = skinwin_value(&skw, &s, what, x, y);
    if (what == SKH_VOLUME) set_volume((v * 64 + 500) / 1000);
    else if (what == SKH_POS) seek_pm = v;
    else if (what == SKH_PL_SCROLL) sk_top = v;
    else if (what == SKH_EQ_PRE) { if (app.eq_pre != v) { app.eq_pre = v; eq_send(); } }
    else if (what >= SKH_EQ_BAND0 && what < SKH_EQ_BAND0 + 10) {
        int b = what - SKH_EQ_BAND0;
        if (app.eq_band[b] != v) { app.eq_band[b] = (signed char)v; eq_send(); }
    }
}

static void skin_down(int x, int y, int shift)
{
    struct SkinState s;
    int h;
    skin_state(&s);
    h = skinwin_hit(&skw, &s, x, y);
    switch (h) {
    case SKH_NONE: case SKH_DRAG: break;
    case SKH_TIME: sk_remaining = !sk_remaining; break;
    case SKH_VIS: {
        static const char *const own[3] = { "Visualiser: analyser", "Visualiser: scope", "Visualiser: off" };
        int last = SKV_STYLE + VIZ_STYLES - 2, cur = app.visoff ? 2 : sk_vis;
        if (!shift) sk_vis = cur == 1 ? SKV_STYLE : cur == last ? 2 : cur == 2 ? 0 : cur + 1;
        else sk_vis = cur == SKV_STYLE ? 1 : cur == 0 ? 2 : cur == 2 ? last : cur - 1;
        app.visoff = sk_vis == 2;
        if (sk_vis >= SKV_STYLE) {
            char t[64];
            snprintf(t, sizeof(t), "Visualiser: %s", viz_style_names[sk_vis - SKV_STYLE + 1]);
            skin_note(t);
        } else skin_note(own[sk_vis]);
        break;
    }
    case SKH_BALANCE: break;
    case SKH_PL_LIST: {
        int row = skinwin_value(&skw, &s, SKH_PL_LIST, x, y);
        if (row >= 0) {
            if (row == sk_dc_row && SDL_GetTicks() - sk_dc_t < 450) { play_index(row); sk_dc_row = -1; }
            else { sk_dc_row = row; sk_dc_t = SDL_GetTicks(); }
            sk_sel = row;
        }
        break;
    }
    case SKH_VOLUME: case SKH_POS: case SKH_PL_SCROLL: case SKH_EQ_PRE:
        if (h == SKH_POS) seeking = 1;
        sk_drag = h;
        skw.pressed = h;
        skin_slide(h, x, y);
        break;
    default:
        if (h >= SKH_EQ_BAND0 && h < SKH_EQ_BAND0 + 10) { sk_drag = h; skw.pressed = h; skin_slide(h, x, y); }
        else { sk_btn = h; skw.pressed = h; }
        break;
    }
}

static void skin_up(int x, int y)
{
    struct SkinState s;
    if (sk_drag == SKH_POS) { seeking = 0; seek_show = 25; player_seek(seek_pm); }
    if (sk_btn) {
        int b = sk_btn;
        skin_state(&s);
        sk_btn = 0;
        skw.pressed = 0;
        if (skinwin_hit(&skw, &s, x, y) == b) skin_action(b);
    }
    sk_drag = 0;
    skw.pressed = 0;
}

static void skin_move(int x, int y)
{
    if (sk_drag) skin_slide(sk_drag, x, y);
    else if (sk_btn) {
        struct SkinState s;
        skin_state(&s);
        skw.pressed = skinwin_hit(&skw, &s, x, y) == sk_btn ? sk_btn : 0;
    }
}

/* ---- the visualiser, 25 times a second ------------------------------------------ */

static unsigned long frame_no;          /* 50 a second */

/* ---- the beat and the workout ----------------------------------------------
   The tempo from the bass: the rise in the lowest bands' level, 50 times a
   second, kept for 10 s; every half second its autocorrelation over the
   lags of 80..180 BPM picks the period. A beat is a rise well over the
   recent average, at least 0.6 of a period after the last. The workout
   counts only while music plays. */
#define FLUX_N 512
static struct {
    float flux[FLUX_N]; int fpos, fcount;
    float prev, avg;
    float bpm, conf;                    /* smoothed; 0..1 how sure */
    int since_beat;                     /* pictures since the last beat */
    float pulse;                        /* 1 on a beat, falling */
    float loud;                         /* 0..1, smoothed */
    unsigned long elapsed, onbeat;      /* ms of workout, of music on a steady beat */
    unsigned long int_start;            /* the intervals' start (elapsed) */
    int songs, streak, last_cur;
    float song_bpm_sum; int song_bpm_n;
    unsigned char hist[240]; int nhist;  /* energy every 5 s */
    unsigned long hist_next;
    float esum; long en;
} wk = { .last_cur = -2 };

static int workout_energy(void)
{
    float t = wk.bpm > 0 ? (wk.bpm - 80) / 100.0f : 0;
    float e;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    e = 0.62f * wk.loud + 0.38f * t * (wk.conf > 0.3f ? 1 : 0.5f);
    return (int)(e * 100 + 0.5f);
}

static void workout_step(void)
{
    float e = 0, f, mean = 0;
    int i, playing = ps.state == PS_PLAYING;
    long all = 0;
    for (i = 0; i < 4; i++) e += vis.level[i] / (float)(vis.nrows * 256);
    for (i = 0; i < VIZ_BANDS; i++) all += vis.level[i];
    f = e - wk.prev;
    wk.prev = e;
    if (f < 0 || !playing) f = 0;
    wk.flux[wk.fpos] = f;
    wk.fpos = (wk.fpos + 1) % FLUX_N;
    if (wk.fcount < FLUX_N) wk.fcount++;
    wk.avg = wk.avg * 0.97f + f * 0.03f;
    wk.loud = wk.loud * 0.95f + 0.05f * (playing ? (float)all / (VIZ_BANDS * vis.nrows * 256.0f) * 1.6f : 0);
    if (wk.loud > 1) wk.loud = 1;
    wk.pulse *= 0.86f;
    wk.since_beat++;
    {
        int per = wk.bpm > 0 ? (int)(3000 / wk.bpm) : 25;
        if (playing && f > wk.avg * 1.8f + 0.02f && wk.since_beat > per * 6 / 10) { wk.pulse = 1; wk.since_beat = 0; }
    }
    if (playing && wk.fcount >= 250 && frame_no % 25 == 0) {
        float best = 0, sum = 0, lagv[40];
        int lag, bl = 0, n = wk.fcount;
        for (i = 0; i < n; i++) mean += wk.flux[i];
        mean /= n;
        for (lag = 16; lag <= 38; lag++) {
            float acc = 0;
            for (i = lag; i < n; i++) {
                int a = (wk.fpos - 1 - i + 2 * FLUX_N) % FLUX_N, b = (wk.fpos - 1 - i + lag + 2 * FLUX_N) % FLUX_N;
                acc += (wk.flux[a] - mean) * (wk.flux[b] - mean);
            }
            lagv[lag] = acc;
            sum += acc > 0 ? acc : 0;
            if (acc > best) { best = acc; bl = lag; }
        }
        if (bl && best > 0) {
            /* a bit finer than a whole picture: the peak's parabola */
            float y0 = bl > 16 ? lagv[bl - 1] : best, y2 = bl < 38 ? lagv[bl + 1] : best;
            float dd = y0 - 2 * best + y2, off = dd < 0 ? 0.5f * (y0 - y2) / dd : 0;
            float bpm = 3000.0f / (bl + off), conf = sum > 0 ? best / sum * 4 : 0;
            if (bpm < 90) bpm *= 2;
            if (conf > 1) conf = 1;
            if (wk.bpm <= 0 || fabsf(bpm - wk.bpm) > 12) wk.bpm = wk.conf < 0.25f || wk.bpm <= 0 ? bpm : wk.bpm * 0.7f + bpm * 0.3f;
            else wk.bpm = wk.bpm * 0.8f + bpm * 0.2f;
            wk.conf = wk.conf * 0.7f + conf * 0.3f;
        }
    }
    if (!playing) { if (ps.state != PS_PAUSED) wk.conf *= 0.99f; return; }
    wk.elapsed += 20;
    if (wk.conf > 0.35f && wk.since_beat < (wk.bpm > 0 ? 3000 / wk.bpm * 3 / 2 : 40)) wk.onbeat += 20;
    if (wk.bpm > 0) { wk.song_bpm_sum += wk.bpm; wk.song_bpm_n++; }
    if (app.cur != wk.last_cur) {
        if (wk.last_cur != -2) {
            float avg = wk.song_bpm_n ? wk.song_bpm_sum / wk.song_bpm_n : 0;
            wk.songs++;
            wk.streak = avg >= 120 ? wk.streak + 1 : 0;
        }
        wk.last_cur = app.cur;
        wk.song_bpm_sum = 0;
        wk.song_bpm_n = 0;
    }
    wk.esum += (float)workout_energy();
    wk.en++;
    if (wk.elapsed >= wk.hist_next) {
        int ev = wk.en ? (int)(wk.esum / wk.en) : 0;
        if (wk.nhist == 240) { memmove(wk.hist, wk.hist + 1, 239); wk.nhist--; }
        wk.hist[wk.nhist++] = (unsigned char)ev;
        wk.esum = 0; wk.en = 0;
        wk.hist_next = wk.elapsed + 5000;
        if (ev > app.wbest && wk.elapsed > 60000) app.wbest = ev;
    }
}

static void update_vis(void)
{
    int bands[VIZ_BANDS], peaks[VIZ_BANDS], i;
    if (ps.state == PS_PLAYING && player_vis(vis_window)) vis_update_spectrum(&vis, vis_window);
    else {
        memset(vis_window, 0, sizeof(vis_window));
        if (ps.state == PS_PAUSED || ps.state == PS_PLAYING) vis_update_fall(&vis);
        else vis_update_idle(&vis);
    }
    viz_ms += 20;
    workout_step();
    if (seek_show > 0 && (frame_no & 1)) seek_show--;
    /* (the cards on Visuals show every style: always moved on) */
    /* the other styles' motion (rings, particles, the waterfall) is set
       per 25th of a second: moved on every other picture, from the newest
       spectrum */
    if (frame_no & 1) return;
    for (i = 0; i < VIZ_BANDS; i++) {
        long l = vis.level[i] * 4096 / (vis.nrows * 256L), p = vis.peak[i] * 4096 / (vis.nrows * 256L);
        bands[i] = l > 4096 ? 4096 : l < 0 ? 0 : (int)l;
        peaks[i] = p > 4096 ? 4096 : p < 0 ? 0 : (int)p;
    }
    viz_step(&viz, viz_ms, ps.state == PS_PLAYING, bands, peaks);
}

static void title_update(void)
{
    static unsigned long seq = ~0UL;
    if (ps.seq != seq) {
        char t[AW_STR * 2], u[AW_STR * 4];
        seq = ps.seq;
        if (ps.title[0]) snprintf(t, sizeof(t), "AmiWave - %s", ps.title);
        else aw_strlcpy(t, "AmiWave", sizeof(t));
        aw_latin1_to_utf8(u, t, sizeof(u));
        (void)u;
        /* a file's title goes to the playlist */
        /* (a title from the file's tags: with an artist, or when the list has no name) */
        if (app.cur >= 0 && app.cur < pl.n && ps.title[0] && !ps.stream && aw_strnicmp(pl.it[app.cur].loc, "http", 4) &&
            (ps.artist[0] || !pl.it[app.cur].name[0]) &&
            (!strcmp(ps.loc, pl.it[app.cur].loc) || (dl_local(pl.it[app.cur].loc) && !strcmp(ps.loc, dl_local(pl.it[app.cur].loc))))) {
            if (ps.artist[0]) snprintf(pl.it[app.cur].name, sizeof(pl.it[0].name), "%s - %s", ps.artist, ps.title);
            else aw_strlcpy(pl.it[app.cur].name, ps.title, sizeof(pl.it[0].name));
        }
    }
}

/* ======================================================================
 * The touch interface: four screens under a tab bar (Player, Music,
 * Radio = Music's Radio tab, Visuals, Settings), sheets that slide up for
 * choices, the Winamp skin scaled to the width with big buttons under it.
 * Everything is drawn with rgbgfx into one picture the size of the screen.
 * Sizes are in dp (points), DP() turns them into pixels.
 * ====================================================================== */

static int W, H;                        /* the screen, pixels */
static float S = 1;                     /* pixels per dp */
#define DP(v) ((int)((v) * S + 0.5f))
static int inset_top, inset_bot, inset_side;
static struct RBuf R;


/* ---- colours ------------------------------------------------------------ */

static rgb_t C_BG, C_SURF, C_SURF2, C_LINE, C_TEXT, C_DIM, C_ACC, C_ACC2, C_ONACC;
static rgb_t C_HI, C_CUR, C_STAR, C_ACCF;   /* (C_ACCF: the accent as a fill under dark ink) */        /* away from the background (white / black); a playing row's title */

static rgb_t mixc(rgb_t a, rgb_t b, int k)      /* k/256 of b */
{
    int r = (int)((a >> 16 & 255) * (256 - k) + (b >> 16 & 255) * k) >> 8;
    int g = (int)((a >> 8 & 255) * (256 - k) + (b >> 8 & 255) * k) >> 8;
    int bl = (int)((a & 255) * (256 - k) + (b & 255) * k) >> 8;
    return RGB(r, g, bl);
}

static rgb_t trgb(const unsigned char *c) { return RGB(c[0], c[1], c[2]); }

static void set_colours(void)
{
    const struct Theme *t = &themes[app.theme];
    C_HI = 0xFFFFFF;        /* (first: the dark surfaces below are mixed with it) */
    C_BG = mixc(trgb(t->bg[0]), 0, 40);
    C_SURF = mixc(C_BG, C_HI, 14);
    C_SURF2 = mixc(C_BG, C_HI, 26);
    C_LINE = mixc(C_BG, C_HI, 34);
    C_TEXT = RGB(0xF2, 0xF0, 0xFA);
    C_DIM = RGB(0x9C, 0x97, 0xB6);
    C_ACC = trgb(t->grad[4]);
    C_ACC2 = trgb(t->grad[0]);
    if (app.theme == 3) C_ACC = trgb(t->grad[2]);           /* Amiga: orange */
    C_ONACC = RGB(0x14, 0x08, 0x10);
    C_HI = 0xFFFFFF;
    C_CUR = mixc(C_ACC, 0xFFFFFF, 90);
    C_STAR = RGB(0xFF, 0xD1, 0x66);
    C_ACCF = C_ACC;
    if (app.light) {
        C_STAR = RGB(0xE0, 0x9A, 0x00);        /* daytime: near white, a hint of the colours; dark text */
        C_BG = mixc(RGB(0xF6, 0xF5, 0xFA), trgb(t->bg[1]), 10);
        C_SURF = mixc(C_BG, 0x000000, 14);
        C_SURF2 = mixc(C_BG, 0x000000, 28);
        C_LINE = mixc(C_BG, 0x000000, 40);
        C_TEXT = RGB(0x18, 0x16, 0x22);
        C_DIM = RGB(0x5E, 0x5A, 0x72);
        C_ACC2 = mixc(C_ACC2, 0x000000, 70);    /* (the cyan ones: deeper, to read on white) */
        {   /* fills (under dark ink): lighter, a dark accent (Ocean's blue) most */
            int lum = (int)((C_ACC >> 16 & 255) * 3 + (C_ACC >> 8 & 255) * 6 + (C_ACC & 255)) / 10;
            C_ACCF = mixc(C_ACC, 0xFFFFFF, lum < 120 ? 150 : 70);
        }
        C_HI = 0x000000;
        C_CUR = mixc(C_ACC, 0x000000, 60);
    }
    {   /* the ink on the accent: white on a dark accent (Ocean's blue in dark mode), else dark */
        int lf = (int)((C_ACCF >> 16 & 255) * 3 + (C_ACCF >> 8 & 255) * 6 + (C_ACCF & 255)) / 10;
        C_ONACC = lf < 120 ? RGB(0xF6, 0xF4, 0xFF) : RGB(0x14, 0x08, 0x10);
    }
}

/* ---- fonts and text ------------------------------------------------------- */

static struct { struct RFont *f; int bold, px; } fcache[16];

static struct RFont *font(int bold, int dp)
{
    int px = DP(dp), i, free_i = -1;
    for (i = 0; i < 16; i++) {
        if (fcache[i].f && fcache[i].bold == bold && fcache[i].px == px) return fcache[i].f;
        if (!fcache[i].f && free_i < 0) free_i = i;
    }
    if (free_i < 0) { rf_close(fcache[15].f); fcache[15].f = NULL; free_i = 15; }
    fcache[free_i].f = rf_open(bold ? &font_bold : &font_book, px);
    fcache[free_i].bold = bold;
    fcache[free_i].px = px;
    return fcache[free_i].f;
}

static void fonts_drop(void)
{
    int i;
    for (i = 0; i < 16; i++) { rf_close(fcache[i].f); fcache[i].f = NULL; }
}

/* text with its top at y; maxw cuts it with dots */
static void text(int x, int y, const char *s, int bold, int dp, rgb_t c, int maxw)
{
    struct RFont *f = font(bold, dp);
    if (!f || !s) return;
    rf_text(&R, f, x, y + rf_ascent(f), s, maxw > 0 ? maxw : W, c, 255);
}

static int textw(const char *s, int bold, int dp)
{
    struct RFont *f = font(bold, dp);
    return f && s ? rf_width(f, s) : 0;
}

/* a title: too long for its room, it moves along (Settings > Move long
   titles): a rest at the start, then it slides through and comes round
   again; off, it's cut with dots */
static void text_move(int x, int y, const char *s, int bold, int dp, rgb_t c, int maxw)
{
    int tw = textw(s, bold, dp);
    if (!app.title_move || tw <= maxw || maxw <= 0) { text(x, y, s, bold, dp, c, maxw); return; }
    {
        int gap = DP(48), loop = tw + gap;
        Uint32 speed = (Uint32)DP(36);                  /* per second */
        Uint32 rest = 2000, run = (Uint32)loop * 1000 / (speed ? speed : 1);
        static char seen[AW_STR];
        static Uint32 since;
        Uint32 t;
        if (strncmp(seen, s, sizeof(seen) - 1)) { aw_strlcpy(seen, s, sizeof(seen)); since = SDL_GetTicks(); }
        t = (SDL_GetTicks() - since) % (rest + run);        /* from its start when the title changes */
        int off = t < rest ? 0 : (int)((t - rest) * speed / 1000);
        int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1;
        if (R.cx0 < x) R.cx0 = x;
        if (!R.cx1 || R.cx1 > x + maxw) R.cx1 = x + maxw;
        if (!R.cy1) { R.cy0 = 0; R.cy1 = H; }
        text(x - off, y, s, bold, dp, c, tw + DP(8));
        if (off > tw + gap - maxw) text(x - off + loop, y, s, bold, dp, c, tw + DP(8));
        R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
    }
}

/* centred in the box x0..x1, vertically on cy */
static void text_c(int x0, int x1, int cy, const char *s, int bold, int dp, rgb_t c)
{
    struct RFont *f = font(bold, dp);
    int w;
    if (!f) return;
    w = rf_width(f, s);
    if (w > x1 - x0) w = x1 - x0;
    rf_text(&R, f, x0 + (x1 - x0 - w) / 2, cy - rf_height(f) / 2 + rf_ascent(f), s, x1 - x0, c, 255);
}

/* ---- shapes and icons --------------------------------------------------- */

static void box(int x0, int y0, int x1, int y1, int rad, rgb_t c, int a)
{
    rg_rrect(&R, TOFX(x0), TOFX(y0), TOFX(x1), TOFX(y1), TOFX(rad), c, a);
}

static void disc(int cx, int cy, int r, rgb_t c, int a) { rg_disc(&R, TOFX(cx), TOFX(cy), TOFX(r), c, a); }

/* ---- brushed metal (Settings: Brushed metal buttons) ----------------------
   A button's face: fine horizontal brush marks (noise per row, drifting
   slowly along it), light from above (a bright band a third of the way
   down, darker to the bottom), a bevelled rim; tinted with the theme's
   colour by `tint` (0 plain steel .. 256 the colour itself). */
static unsigned mhash(unsigned x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}

static int brush(int x, int y)
{
    int seg = DP(40) > 8 ? DP(40) : 8, xs = x / seg, f = (x % seg) * 256 / seg;
    int a = (int)(mhash((unsigned)(y * 131 + xs * 7919)) & 63), b = (int)(mhash((unsigned)(y * 131 + (xs + 1) * 7919)) & 63);
    int fine = (int)(mhash((unsigned)(y * 977 + 13)) & 31);
    return ((a * (256 - f) + b * f) >> 8) + fine - 47;
}

static void metal_box_lit(int x0, int y0, int x1, int y1, int rad, rgb_t tint_c, int tint, int lit);
static void metal_box(int x0, int y0, int x1, int y1, int rad, rgb_t tint_c, int tint)
{
    metal_box_lit(x0, y0, x1, y1, rad, tint_c, tint, 256);
}

/* lit: 256 bright steel, less for darker metal */
static void metal_box_lit(int x0, int y0, int x1, int y1, int rad, rgb_t tint_c, int tint, int lit)
{
    int x, y, bx0 = x0, by0 = y0, bx1 = x1, by1 = y1, h = y1 - y0, rim = DP(2) > 1 ? DP(2) : 1;
    int tr, tg, tb;
    float r = (float)rad;
    if (app.light) {        /* daytime: brighter steel, a lighter tint (not a dark disc) */
        int lum = (int)((tint_c >> 16 & 255) * 3 + (tint_c >> 8 & 255) * 6 + (tint_c & 255)) / 10;
        tint_c = mixc(tint_c, 0xFFFFFF, lum < 120 ? 150 : 90);
        lit = lit >= 256 ? 256 : lit + (256 - lit) * 3 / 4;
    }
    tr = (int)(tint_c >> 16 & 255); tg = (int)(tint_c >> 8 & 255); tb = (int)(tint_c & 255);
    if (h < 2 || x1 - x0 < 2) return;
    if (R.cx1) { if (bx0 < R.cx0) bx0 = R.cx0; if (by0 < R.cy0) by0 = R.cy0; if (bx1 > R.cx1) bx1 = R.cx1; if (by1 > R.cy1) by1 = R.cy1; }
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > R.w) bx1 = R.w;
    if (by1 > R.h) by1 = R.h;
    if (r > (x1 - x0) / 2.0f) r = (x1 - x0) / 2.0f;
    if (r > h / 2.0f) r = h / 2.0f;
    for (y = by0; y < by1; y++) {
        float py = y + 0.5f, t = (py - y0) / h, band = (t - 0.3f) / 0.16f;
        int base = (app.light ? 236 - (int)(70 * t) : 222 - (int)(112 * t)) + (int)(40.0f / (1.0f + band * band));
        uint32_t *row = R.px + (long)y * R.w;
        for (x = bx0; x < bx1; x++) {
            /* the rounded box's signed distance (negative inside) */
            float px = x + 0.5f;
            float qx = fabsf(px - (x0 + x1) * 0.5f) - ((x1 - x0) * 0.5f - r);
            float qy = fabsf(py - (y0 + y1) * 0.5f) - (h * 0.5f - r);
            float mx = qx > 0 ? qx : 0, my = qy > 0 ? qy : 0, mq = qx > qy ? qx : qy;
            float d = sqrtf(mx * mx + my * my) + (mq < 0 ? mq : 0) - r, in = -d;
            int cov, l, cr, cg, cb;
            uint32_t o;
            cov = (int)((0.5f - d) * 256);
            if (cov <= 0) continue;
            if (cov > 256) cov = 256;
            l = (base + brush(x, y) * 9 / 20) * lit >> 8;
            if (lit == 256) {       /* the rim, on buttons (not on a bar edge to edge) */
                if (in < rim) l += t < 0.5f ? 46 : -58;     /* lit on top, shaded below */
                else if (in < rim * 2) l += t < 0.5f ? 16 : -20;
            }
            if (l < 0) l = 0;
            if (l > 255) l = 255;
            cr = (l * (256 - tint) + (tr * l / 200) * tint) >> 8;
            cg = (l * (256 - tint) + (tg * l / 200) * tint) >> 8;
            cb = (l * (256 - tint) + (tb * l / 200) * tint) >> 8;
            if (cr > 255) cr = 255;
            if (cg > 255) cg = 255;
            if (cb > 255) cb = 255;
            o = row[x];
            if (cov < 256) {
                cr = ((int)(o >> 16 & 255) * (256 - cov) + cr * cov) >> 8;
                cg = ((int)(o >> 8 & 255) * (256 - cov) + cg * cov) >> 8;
                cb = ((int)(o & 255) * (256 - cov) + cb * cov) >> 8;
            }
            row[x] = (o & 0xFF000000U) | ((uint32_t)cr << 16) | ((uint32_t)cg << 8) | (uint32_t)cb;
        }
    }
}

/* a round button: brushed metal, or flat when that is off */
static void button_disc(int cx, int cy, int r, rgb_t flat, rgb_t tint_c, int tint)
{
    if (app.metal && app.light) disc(cx, cy, r + DP(1), mixc(C_BG, 0x000000, 34), 255);    /* an edge, on a light page */
    if (app.metal) metal_box(cx - r, cy - r, cx + r, cy + r, r, tint_c, tint);
    else disc(cx, cy, r, flat, 255);
}

static void button_box(int x0, int y0, int x1, int y1, int rad, rgb_t flat, rgb_t tint_c, int tint)
{
    if (app.metal && app.light) box(x0 - DP(1), y0 - DP(1), x1 + DP(1), y1 + DP(1), rad + DP(1), mixc(C_BG, 0x000000, 34), 255);
    if (app.metal) metal_box(x0, y0, x1, y1, rad, tint_c, tint);
    else box(x0, y0, x1, y1, rad, flat, 255);
}

#define METAL_INK RGB(0x16, 0x14, 0x1E)     /* icons on metal */

static void line(int x0, int y0, int x1, int y1, int t, rgb_t c)
{
    rg_capsule(&R, TOFX(x0), TOFX(y0), TOFX(x1), TOFX(y1), TOFX(t) / 2, c, 255);
}

static void tri(int x0, int y0, int x1, int y1, int x2, int y2, rgb_t c)
{
    int p[6];
    p[0] = TOFX(x0); p[1] = TOFX(y0); p[2] = TOFX(x1); p[3] = TOFX(y1); p[4] = TOFX(x2); p[5] = TOFX(y2);
    rg_poly(&R, p, 3, c, 255);
}

enum { IC_PLAY, IC_PAUSE, IC_STOP, IC_PREV, IC_NEXT, IC_SHUF, IC_REP, IC_STAR, IC_STAR_O, IC_VOL, IC_PLUS,
       IC_DOTS, IC_SEARCH, IC_GEAR, IC_LIST, IC_RADIO, IC_BARS, IC_CHEV, IC_CHECK, IC_X, IC_BACK15, IC_FWD15, IC_DOWN, IC_NOTE };

/* what shows through a hole in an icon (the gear's middle) when it isn't
   the page: the tab bar's metal */
static rgb_t icon_hole;
static int icon_hole_on;

/* an icon about s pixels across, centred on cx, cy */
static void icon(int kind, int cx, int cy, int s, rgb_t c)
{
    int h = s / 2, t = s / 9 < 2 ? 2 : s / 9;
    switch (kind) {
    case IC_PLAY: tri(cx - h * 6 / 10, cy - h, cx - h * 6 / 10, cy + h, cx + h * 9 / 10, cy, c); break;
    case IC_PAUSE:
        box(cx - h * 8 / 10, cy - h * 9 / 10, cx - h * 2 / 10, cy + h * 9 / 10, t / 2, c, 255);
        box(cx + h * 2 / 10, cy - h * 9 / 10, cx + h * 8 / 10, cy + h * 9 / 10, t / 2, c, 255);
        break;
    case IC_STOP: box(cx - h * 7 / 10, cy - h * 7 / 10, cx + h * 7 / 10, cy + h * 7 / 10, t / 2, c, 255); break;
    case IC_PREV:
        box(cx - h * 9 / 10, cy - h * 8 / 10, cx - h * 6 / 10, cy + h * 8 / 10, 1, c, 255);
        tri(cx + h * 8 / 10, cy - h * 8 / 10, cx + h * 8 / 10, cy + h * 8 / 10, cx - h * 5 / 10, cy, c);
        break;
    case IC_NEXT:
        box(cx + h * 6 / 10, cy - h * 8 / 10, cx + h * 9 / 10, cy + h * 8 / 10, 1, c, 255);
        tri(cx - h * 8 / 10, cy - h * 8 / 10, cx - h * 8 / 10, cy + h * 8 / 10, cx + h * 5 / 10, cy, c);
        break;
    case IC_SHUF:
        line(cx - h, cy + h * 6 / 10, cx + h * 6 / 10, cy - h * 6 / 10, t, c);
        line(cx - h, cy - h * 6 / 10, cx - h / 4, cy - h / 10, t, c);
        line(cx + h / 6, cy + h / 4, cx + h * 6 / 10, cy + h * 6 / 10, t, c);
        tri(cx + h, cy - h * 6 / 10, cx + h * 4 / 10, cy - h, cx + h * 4 / 10, cy - h * 2 / 10, c);
        tri(cx + h, cy + h * 6 / 10, cx + h * 4 / 10, cy + h * 2 / 10, cx + h * 4 / 10, cy + h, c);
        break;
    case IC_REP:
        line(cx - h * 8 / 10, cy - h * 4 / 10, cx + h * 6 / 10, cy - h * 4 / 10, t, c);
        line(cx - h * 8 / 10, cy - h * 4 / 10, cx - h * 8 / 10, cy + h * 1 / 10, t, c);
        line(cx + h * 8 / 10, cy + h * 4 / 10, cx - h * 6 / 10, cy + h * 4 / 10, t, c);
        line(cx + h * 8 / 10, cy + h * 4 / 10, cx + h * 8 / 10, cy - h * 1 / 10, t, c);
        tri(cx + h, cy - h * 4 / 10, cx + h * 4 / 10, cy - h * 8 / 10, cx + h * 4 / 10, cy, c);
        tri(cx - h, cy + h * 4 / 10, cx - h * 4 / 10, cy, cx - h * 4 / 10, cy + h * 8 / 10, c);
        break;
    case IC_BACK15: case IC_FWD15: {   /* a round arrow and "15" in it */
        int k, dir = kind == IC_FWD15 ? 1 : -1, r = h * 85 / 100, px = 0, py = 0;
        for (k = 0; k <= 14; k++) {     /* from the top, round 300 degrees */
            float an = -1.5708f - dir * (0.35f + k * 5.2f / 14);
            int qx = cx + (int)(cosf(an) * r), qy = cy + (int)(sinf(an) * r);
            if (k) line(px, py, qx, qy, t, c);
            px = qx; py = qy;
        }
        {   /* the arrowhead at the start, pointing round */
            int ax = cx + (int)(cosf(-1.5708f - dir * 0.35f) * r), ay = cy + (int)(sinf(-1.5708f - dir * 0.35f) * r);
            tri(ax + dir * h * 5 / 10, ay, ax - dir * h * 2 / 10, ay - h * 4 / 10, ax - dir * h * 2 / 10, ay + h * 4 / 10, c);
        }
        {
            struct RFont *f = font(1, (int)(s * 0.36f / S + 0.5f));
            if (f) rf_text(&R, f, cx - rf_width(f, "15") / 2, cy - rf_height(f) / 2 + rf_ascent(f) + h / 10, "15", W, c, 255);
        }
        break;
    }
    case IC_DOWN:                       /* an arrow down onto a line */
        line(cx, cy - h * 8 / 10, cx, cy + h * 3 / 10, t, c);
        tri(cx - h * 5 / 10, cy, cx + h * 5 / 10, cy, cx, cy + h * 5 / 10, c);
        line(cx - h * 7 / 10, cy + h * 8 / 10, cx + h * 7 / 10, cy + h * 8 / 10, t, c);
        break;
    case IC_STAR: case IC_STAR_O: {
        int p[20], i;
        for (i = 0; i < 10; i++) {
            int r = (i & 1) ? h * 45 / 100 : h;
            /* sin/cos of 36-degree steps, from the top, times 1000 */
            static const int sn[10] = { 0, 588, 951, 951, 588, 0, -588, -951, -951, -588 };
            static const int cs[10] = { -1000, -809, -309, 309, 809, 1000, 809, 309, -309, -809 };
            p[i * 2] = TOFX(cx) + TOFX(r) * sn[i] / 1000;
            p[i * 2 + 1] = TOFX(cy) + TOFX(r) * cs[i] / 1000 + TOFX(h) / 10;
        }
        rg_poly(&R, p, 10, c, 255);
        if (kind == IC_STAR_O) {
            for (i = 0; i < 10; i++) {
                p[i * 2] = TOFX(cx) + (p[i * 2] - TOFX(cx)) * 6 / 10;
                p[i * 2 + 1] = TOFX(cy) + TOFX(h) / 10 + (p[i * 2 + 1] - TOFX(cy) - TOFX(h) / 10) * 6 / 10;
            }
            rg_poly(&R, p, 10, C_BG, 255);
        }
        break;
    }
    case IC_VOL: {
        int p[12];
        p[0] = TOFX(cx - h); p[1] = TOFX(cy - h * 3 / 10); p[2] = TOFX(cx - h * 5 / 10); p[3] = TOFX(cy - h * 3 / 10);
        p[4] = TOFX(cx); p[5] = TOFX(cy - h * 8 / 10); p[6] = TOFX(cx); p[7] = TOFX(cy + h * 8 / 10);
        p[8] = TOFX(cx - h * 5 / 10); p[9] = TOFX(cy + h * 3 / 10); p[10] = TOFX(cx - h); p[11] = TOFX(cy + h * 3 / 10);
        rg_poly(&R, p, 6, c, 255);
        {
            int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1;
            R.cx0 = cx + h / 6; R.cy0 = oy1 ? oy0 : 0; R.cx1 = ox1 ? ox1 : W; R.cy1 = oy1 ? oy1 : H;
            rg_ring(&R, TOFX(cx), TOFX(cy), TOFX(h * 6 / 10), TOFX(t), c, 255);
            R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
        }
        break;
    }
    case IC_PLUS: line(cx - h * 7 / 10, cy, cx + h * 7 / 10, cy, t * 13 / 10, c); line(cx, cy - h * 7 / 10, cx, cy + h * 7 / 10, t * 13 / 10, c); break;
    case IC_DOTS: disc(cx - h * 7 / 10, cy, t, c, 255); disc(cx, cy, t, c, 255); disc(cx + h * 7 / 10, cy, t, c, 255); break;
    case IC_SEARCH:
        rg_ring(&R, TOFX(cx - h / 6), TOFX(cy - h / 6), TOFX(h * 5 / 10), TOFX(t), c, 255);
        line(cx + h * 3 / 10, cy + h * 3 / 10, cx + h * 8 / 10, cy + h * 8 / 10, t, c);
        break;
    case IC_GEAR: {
        int i;
        static const int sx[8] = { 0, 707, 1000, 707, 0, -707, -1000, -707 }, sy[8] = { -1000, -707, 0, 707, 1000, 707, 0, -707 };
        for (i = 0; i < 8; i++) disc(cx + h * 75 * sx[i] / 100000, cy + h * 75 * sy[i] / 100000, t * 13 / 10, c, 255);
        disc(cx, cy, h * 7 / 10, c, 255);
        disc(cx, cy, h * 3 / 10, icon_hole_on ? icon_hole : C_BG, 255);
        break;
    }
    case IC_NOTE:                       /* a pair of quavers */
        disc(cx - h * 5 / 10, cy + h * 6 / 10, h * 3 / 10, c, 255);
        disc(cx + h * 5 / 10, cy + h * 4 / 10, h * 3 / 10, c, 255);
        line(cx - h * 2 / 10, cy + h * 6 / 10, cx - h * 2 / 10, cy - h * 6 / 10, t, c);
        line(cx + h * 8 / 10, cy + h * 4 / 10, cx + h * 8 / 10, cy - h * 8 / 10, t, c);
        line(cx - h * 2 / 10, cy - h * 6 / 10, cx + h * 8 / 10, cy - h * 8 / 10, t + t / 2, c);
        break;
    case IC_LIST:
        line(cx - h * 8 / 10, cy - h * 6 / 10, cx + h * 4 / 10, cy - h * 6 / 10, t, c);
        line(cx - h * 8 / 10, cy, cx + h * 4 / 10, cy, t, c);
        line(cx - h * 8 / 10, cy + h * 6 / 10, cx, cy + h * 6 / 10, t, c);
        line(cx + h * 6 / 10, cy + h * 2 / 10, cx + h * 6 / 10, cy + h, t, c);
        line(cx + h * 2 / 10, cy + h * 6 / 10, cx + h, cy + h * 6 / 10, t, c);
        break;
    case IC_RADIO:
        rg_rrect(&R, TOFX(cx - h * 9 / 10), TOFX(cy - h * 2 / 10), TOFX(cx + h * 9 / 10), TOFX(cy + h * 8 / 10), TOFX(t), c, 255);
        rg_rrect(&R, TOFX(cx - h * 9 / 10 + t), TOFX(cy - h * 2 / 10 + t), TOFX(cx + h * 9 / 10 - t), TOFX(cy + h * 8 / 10 - t), TOFX(t / 2), C_BG, 255);
        line(cx - h * 4 / 10, cy - h * 2 / 10, cx + h * 6 / 10, cy - h * 8 / 10, t, c);
        disc(cx - h * 4 / 10, cy + h * 3 / 10, t * 12 / 10, c, 255);
        line(cx + h / 10, cy + h * 3 / 10, cx + h * 5 / 10, cy + h * 3 / 10, t, c);
        break;
    case IC_BARS:
        line(cx - h * 8 / 10, cy + h * 8 / 10, cx - h * 8 / 10, cy + h * 1 / 10, t * 12 / 10, c);
        line(cx - h * 3 / 10, cy + h * 8 / 10, cx - h * 3 / 10, cy - h * 6 / 10, t * 12 / 10, c);
        line(cx + h * 2 / 10, cy + h * 8 / 10, cx + h * 2 / 10, cy - h * 1 / 10, t * 12 / 10, c);
        line(cx + h * 7 / 10, cy + h * 8 / 10, cx + h * 7 / 10, cy - h * 8 / 10, t * 12 / 10, c);
        break;
    case IC_CHEV: line(cx - h / 4, cy - h / 2, cx + h / 4, cy, t, c); line(cx + h / 4, cy, cx - h / 4, cy + h / 2, t, c); break;
    case IC_CHECK: line(cx - h / 2, cy, cx - h / 8, cy + h * 4 / 10, t, c); line(cx - h / 8, cy + h * 4 / 10, cx + h * 6 / 10, cy - h * 5 / 10, t, c); break;
    case IC_X: line(cx - h / 2, cy - h / 2, cx + h / 2, cy + h / 2, t, c); line(cx + h / 2, cy - h / 2, cx - h / 2, cy + h / 2, t, c); break;
    }
}

/* ---- what can be touched ---------------------------------------------------- */

enum {
    H_NONE, H_TAB, H_PLAY, H_PREV, H_NEXT, H_SHUF, H_REP, H_FAV, H_SEEK, H_VOL, H_VIS, H_ARTTOG, H_SKIPB, H_SKIPF,
    H_SEG, H_ADD, H_SEARCH, H_ROW, H_ROWMORE, H_ROWSTAR, H_PODBACK, H_PODSTAR, H_EPSEARCH, H_PLACT, H_VISROW, H_VISDONE, H_PICKACT, H_SELECT, H_CTXEP, H_PLROW, H_EPSORT, H_DLEP, H_DLSP, H_GRIP, H_GENRE, H_DISCRETRY, H_SPSTAR, H_PODVIEW, H_RGENRE, H_LIGHT, H_VISOFS, H_TICK, H_PLLINE, H_MINI, H_MINIPLAY, H_VISCARD,
    H_THEME, H_EQON, H_EQP, H_EQBAND, H_TOGGLE, H_SKINROW, H_ABOUTROW, H_URLROW, H_SNDCHECK,
    H_SHEETROW, H_SHEETBG, H_SKIN, H_TE_OK, H_TE_CANCEL, H_SCROLL, H_RECENT, H_RECENT_CLEAR
};
struct Hit { int x0, y0, x1, y1, id, arg, drag; };
static struct Hit hits[400];
static int nhits;

static void hit_add(int x0, int y0, int x1, int y1, int id, int arg, int drag)
{
    if (nhits >= 400) return;
    hits[nhits].x0 = x0; hits[nhits].y0 = y0; hits[nhits].x1 = x1; hits[nhits].y1 = y1;
    hits[nhits].id = id; hits[nhits].arg = arg; hits[nhits].drag = drag;
    nhits++;
}

static const struct Hit *hit_at(int x, int y)
{
    int i;
    for (i = nhits - 1; i >= 0; i--)         /* the last drawn is on top */
        if (x >= hits[i].x0 && x < hits[i].x1 && y >= hits[i].y0 && y < hits[i].y1) return &hits[i];
    return NULL;
}

/* ---- sheets: a panel that slides up with a list of choices --------------------- */

enum { SH_NONE, SH_ROW, SH_SKIN, SH_ABOUT, SH_ADD, SH_PLLOAD, SH_PLDEL, SH_ADDTO, SH_GENRE, SH_RGENRE, SH_CRASH };
static int sheet, sheet_arg;
struct SheetItem { char label[96]; int act; int check; };
static struct SheetItem sitems[72];
static int nsitems;
static char sheet_title[160];
enum { A_PLAY = 1, A_FAV_ADD, A_FAV_REM, A_PL_REM, A_TO_PL, A_SKIN_NONE, A_SKIN0 = 100,
       A_ADD_DEVICE = 300, A_ADD_URL, A_PL_CLEAR, A_DL, A_DL_DEL, A_PL_DELMENU, A_PICK, A_TO_CUR, A_TO_NEW,
       A_GENRE0 = 1000, A_RGENRE0 = 1100, A_CRASHCOPY = 1200, A_NOTHING, A_TO_PL0 = 400, A_PLLOAD0 = 500, A_PLDEL0 = 700 };

static void sadd(const char *label, int act, int check)
{
    if (nsitems >= 72) return;
    aw_strlcpy(sitems[nsitems].label, label, sizeof(sitems[0].label));
    sitems[nsitems].act = act;
    sitems[nsitems].check = check;
    nsitems++;
}

/* podcasts: the search's shows, or the starred ones when there's no search */
static int pod_listing_starred(void) { return !pod_what[0]; }
static int list_count(void)
{
    if (LIBT) return lib.n;
    if (mtab == 3) return pod_view ? npod_eps : pod_listing_starred() ? pods.n + ndvis : npod_shows;
    return mtab == 0 ? pl.n : mtab == 1 ? nstations : favs.n;
}
static const char *row_loc(int k)
{
    if (LIBT) return lib.it[k].loc;
    if (mtab == 3) return pod_view ? pod_eps[k].url : pod_listing_starred() ? (k < pods.n ? pods.it[k].loc : dsc[dvis[k - pods.n]].feed) : pod_shows[k].feed;
    return mtab == 0 ? pl.it[k].loc : mtab == 1 ? stations[k].url : favs.it[k].loc;
}
static const char *row_name(int k)
{
    if (LIBT) return lib.it[k].name[0] ? lib.it[k].name : aw_display_name(lib.it[k].loc);
    if (mtab == 3) {
        static char t[AW_STR];
        if (!pod_view) return pod_listing_starred() ? (k < pods.n ? pods.it[k].name : dsc[dvis[k - pods.n]].name) : pod_shows[k].name;
        snprintf(t, sizeof(t), "%s - %s", pod_show, pod_eps[k].title);     /* "Show - Episode" */
        return t;
    }
    return mtab == 0 ? pl.it[k].name : mtab == 1 ? stations[k].name : favs.it[k].name;
}

/* a show row's cover address (or NULL) */
static const char *row_art(int k)
{
    if (mtab == 1 && k >= 0 && k < nstations) return stations[k].favicon;
    if (mtab != 3 || pod_view || k < 0 || k >= list_count()) return NULL;
    if (!pod_listing_starred()) return pod_shows[k].art;
    if (k >= pods.n) return dsc[dvis[k - pods.n]].art;
    return podart_get(pods.it[k].loc);
}

/* the report of the last time AmiWave stopped (crash.txt), if any: shown
   once, with a button that copies it (for an e-mail or a message) */
static char *crash_text;
static void sheet_open(int kind, int arg);
static void crash_check(void)
{
    char path[1200];
    path_in(path, sizeof(path), aw_pref_dir(), "crash.txt");
    crash_text = read_all(path, NULL);
    if (!crash_text) return;
    remove(path);
    if (!crash_text[0]) { free(crash_text); crash_text = NULL; return; }
    sheet_open(SH_CRASH, 0);
}

static void sheet_open(int kind, int arg)
{
    sheet = kind;
    sheet_arg = arg;
    nsitems = 0;
    scroll[NSCR + 2] = scroll[NSCR + 2];        /* (lists keep their place) */
    if (kind == SH_ROW) {
        int fav = pl_find(&favs, row_loc(arg)) >= 0;
        aw_strlcpy(sheet_title, row_name(arg), sizeof(sheet_title));
        sadd("Play", A_PLAY, -1);
        if (mtab != 0) sadd("Add to the playlist", A_TO_PL, -1);
        sadd(fav ? "Remove from the favourites" : "Add to the favourites", fav ? A_FAV_REM : A_FAV_ADD, -1);
        if (mtab == 0) sadd("Remove from the playlist", A_PL_REM, -1);
        if (mtab == 3 && pod_view) {
            if (dl_local(row_loc(arg))) sadd("Delete the download", A_DL_DEL, -1);
            else if (dl_queued(row_loc(arg)) < 0 && (!pod_eps[arg].not_mp3 || aac_available())) sadd("Download (to listen offline, and skip around)", A_DL, -1);
        } else if (pl_find(&dls, row_loc(arg)) >= 0) sadd("Delete the download", A_DL_DEL, -1);
    } else if (kind == SH_CRASH) {
        char line[120];
        const char *p = crash_text;
        int n = 0;
        aw_strlcpy(sheet_title, "AmiWave stopped last time", sizeof(sheet_title));
        sadd("Copy the report (to send it)", A_CRASHCOPY, -1);
        while (p && *p && n < 14) {         /* its first lines */
            const char *e = strchr(p, '\n');
            long l = e ? (long)(e - p) : (long)strlen(p);
            if (l >= (long)sizeof(line)) l = sizeof(line) - 1;
            memcpy(line, p, (size_t)l);
            line[l] = 0;
            if (line[0]) { sadd(line, A_NOTHING, -1); n++; }
            p = e ? e + 1 : NULL;
        }
    } else if (kind == SH_RGENRE) {
        int i;
        aw_strlcpy(sheet_title, "Stations", sizeof(sheet_title));
        for (i = 0; i < NRGENRES; i++) {
            char t[64];
            if (rgenres[i].tag[0] == '@') snprintf(t, sizeof(t), "Near me (%s)", radio_cc[0] ? radio_cc : "your country");
            else aw_strlcpy(t, i ? rgenres[i].name : "All the stations (the most played)", sizeof(t));
            sadd(t, A_RGENRE0 + i, i == app.rgenre);
        }
    } else if (kind == SH_GENRE) {
        int i;
        aw_strlcpy(sheet_title, "Top podcasts in", sizeof(sheet_title));
        for (i = 0; i < NGENRES; i++) sadd(i ? genres[i].name : "All the podcasts", A_GENRE0 + i, i == disc_genre_i);
    } else if (kind == SH_SKIN) {
        int i;
        aw_strlcpy(sheet_title, "Winamp skin", sizeof(sheet_title));
        sadd("None (AmiWave's own look)", A_SKIN_NONE, !app.skin[0]);
        skin_scan();
        for (i = 0; i < nskins && nsitems < 70; i++) {
            char t[96];
            long l = (long)strlen(skin_list[i]);
            aw_utf8_to_latin1(t, (const unsigned char *)skin_list[i], l, sizeof(t));
            if (l > 4 && t[strlen(t) - 4] == '.') t[strlen(t) - 4] = 0;
            sadd(t, A_SKIN0 + i, !strcmp(app.skin, skin_list[i]));
        }
    } else if (kind == SH_ADD && arg == 1) {
        aw_strlcpy(sheet_title, "A new playlist", sizeof(sheet_title));
        sadd("Start an empty playlist (save this one first?)", A_PL_CLEAR, -1);
    } else if (kind == SH_ADD) {
        aw_strlcpy(sheet_title, "Add to the playlist", sizeof(sheet_title));
#ifdef AW_IOS
        sadd("Choose songs in AmiWave's folder (Files app)", A_PICK, -1);
        sadd("All the music in AmiWave's folder", A_ADD_DEVICE, -1);
#else
        sadd("Choose songs on this device", A_PICK, -1);
        sadd("All the music on this device", A_ADD_DEVICE, -1);
#endif
        sadd("A stream address (http://...)", A_ADD_URL, -1);
        if (pl.n) sadd("Clear the playlist", A_PL_CLEAR, -1);
    } else if (kind == SH_ADDTO) {
        int i;
        char t[120];
        playlists_scan();
        snprintf(sheet_title, sizeof(sheet_title), "Add %d to", addq.n);
        snprintf(t, sizeof(t), "The playlist playing now%s%s", app.plname[0] ? ": " : "", app.plname);
        sadd(t, A_TO_CUR, -1);
        for (i = 0; i < npls && i < 90 && nsitems < 69; i++) {
            if (!strcmp(pls[i], app.plname)) continue;
            sadd(pls[i], A_TO_PL0 + i, -1);
        }
        sadd("A new playlist...", A_TO_NEW, -1);
    } else if (kind == SH_PLLOAD || kind == SH_PLDEL) {
        int i;
        playlists_scan();
        aw_strlcpy(sheet_title, kind == SH_PLLOAD ? (npls ? "Load a playlist" : "No saved playlists yet: Save one first") : "Delete a saved playlist", sizeof(sheet_title));
        for (i = 0; i < npls && nsitems < 70; i++) {
            char t[96];
            if (kind == SH_PLDEL) snprintf(t, sizeof(t), "Delete \"%s\"", pls[i]);
            else aw_strlcpy(t, pls[i], sizeof(t));
            sadd(t, (kind == SH_PLLOAD ? A_PLLOAD0 : A_PLDEL0) + i, kind == SH_PLLOAD ? !strcmp(pls[i], app.plname) : -1);
        }
        if (kind == SH_PLLOAD && npls) sadd("Delete a saved playlist...", A_PL_DELMENU, -1);
    } else if (kind == SH_ABOUT) {
        aw_strlcpy(sheet_title, "AmiWave Mobile " AW_VERSION, sizeof(sheet_title));
    }
}

static void list_play(int k);
static int screen_music_radio(void) { screen = SCR_MUSIC; mtab = 1; return 0; }
static int screen_pick(void) { screen = SCR_MUSIC; mtab = 4; scroll[MS(5)] = 0; return 0; }
static void radio_list_new(void) { scroll[MS(1)] = 0; if (mtab == 1) sel_end(); }

static void sheet_act(int act)
{
    int k = sheet_arg;
    sheet = SH_NONE;
    switch (act) {
    case A_PLAY: list_play(k); break;
    case A_DL: { char u[512], n[AW_STR]; aw_strlcpy(u, row_loc(k), sizeof(u)); aw_strlcpy(n, row_name(k), sizeof(n)); dl_add(u, n, mtab == 3 && pod_view && pod_eps[k].not_mp3); break; }
    case A_DL_DEL: { char u[512]; aw_strlcpy(u, row_loc(k), sizeof(u)); dl_delete(u); break; }
    case A_TO_PL:
        if (pl_find(&pl, row_loc(k)) < 0) { pl_add(&pl, row_loc(k), row_name(k)); list_save(&pl, "playlist.m3u"); }
        set_note("Added to the playlist");
        break;
    case A_FAV_ADD:
        pl_add(&favs, row_loc(k), row_name(k));
        list_save(&favs, "favourites.m3u");
        set_note("Added to the favourites");
        break;
    case A_FAV_REM: {
        int f = pl_find(&favs, row_loc(k));
        if (f >= 0) { pl_remove(&favs, f); list_save(&favs, "favourites.m3u"); }
        set_note("Removed from the favourites");
        break;
    }
    case A_PL_REM:
        if (k >= 0 && k < pl.n) {
            pl_remove(&pl, k);
            if (app.cur > k) app.cur--;
            else if (app.cur == k) app.cur = -1;
            list_save(&pl, "playlist.m3u");
        }
        break;
    case A_SKIN_NONE: set_skin(""); break;
    case A_ADD_DEVICE: open_files(1); break;
    case A_ADD_URL: text_entry(TE_URL, "Stream address (http:// or https://)"); break;
    case A_PL_CLEAR: pl.n = 0; app.cur = -1; app.plname[0] = 0; list_save(&pl, "playlist.m3u"); break;
    case A_PL_DELMENU: sheet_open(SH_PLDEL, 0); break;
    case A_PICK: pick_open(); break;
    case A_TO_CUR: addto_current(); break;
    case A_TO_NEW: text_entry(TE_NEWPL, "Name the new playlist"); break;
    case A_CRASHCOPY: if (crash_text) { SDL_SetClipboardText(crash_text); set_note("The report is copied: paste it in a message"); } break;
    case A_NOTHING: return;
    default:
        if (act >= A_RGENRE0 && act < A_RGENRE0 + NRGENRES) {  /* another kind of station */
            app.rgenre = act - A_RGENRE0;
            prefs_save();
            scroll[MS(1)] = 0;
            sel_end();
            radio_search(radio_what);
        } else
        if (act >= A_GENRE0 && act < A_GENRE0 + NGENRES) {     /* another chart */
            disc_genre_i = act - A_GENRE0;
            prefs_save();
            scroll[MS(3)] = 0;
            disc_fetch(1);
        } else
        if (act >= A_TO_PL0 && act < A_TO_PL0 + npls) addto_saved(pls[act - A_TO_PL0]);
        else if (act >= A_PLLOAD0 && act < A_PLLOAD0 + npls) playlist_load(pls[act - A_PLLOAD0]);
        else if (act >= A_PLDEL0 && act < A_PLDEL0 + npls) playlist_delete(pls[act - A_PLDEL0]);
        else
        if (act >= A_SKIN0 && act < A_SKIN0 + MAX_SKINS) set_skin(skin_list[act - A_SKIN0]);
        break;
    }
}

static void draw_sheet(void)
{
    int i, rowh = DP(56), pad = DP(16), top, y, hdr = DP(56);
    int n = nsitems, maxh = H * 7 / 10, h;
    box(0, 0, W, H, 0, 0, 150);                                 /* the dimmed screen */
    hit_add(0, 0, W, H, H_SHEETBG, 0, 0);
    if (sheet == SH_ABOUT) {
        static char snd[64];
        static const char *lines[] = {
            "Internet radio and MP3 player, from the Amiga.",
            "MP3 decoding: libmad. Radio directory:",
            "radio-browser.info. Winamp 2.x skins.",
            "",
            "github.com/DarrenHD23/AmiWave-Mobile",
        };
        snprintf(snd, sizeof(snd), "Sound out: %s", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none");
        lines[3] = snd;
        h = hdr + DP(22) * 5 + DP(56) + pad * 2 + inset_bot;
        top = H - h;
        box(0, top, W, H + DP(24), DP(24), C_SURF, 255);
        hit_add(0, top, W, H, H_NONE, 0, 0);
        text(pad + inset_side, top + DP(20), sheet_title, 1, 20, C_TEXT, W - 2 * pad);
        for (i = 0; i < 5; i++) text(pad + inset_side, top + hdr + DP(4) + i * DP(22), lines[i], 0, 15, C_DIM, W - 2 * pad);
        {   /* the sound check, copied to send */
            int by = top + hdr + DP(4) + 5 * DP(22) + DP(8), bx = pad + inset_side;
            const char *bt = "Copy the sound check";
            int bw = textw(bt, 1, 15) + DP(28);
            box(bx, by, bx + bw, by + DP(40), DP(20), C_ACCF, 255);
            text(bx + DP(14), by + DP(11), bt, 1, 15, C_TEXT, 0);
            hit_add(bx, by, bx + bw, by + DP(40), H_SNDCHECK, 0, 0);
        }
        return;
    }
    h = hdr + n * rowh + pad + inset_bot;
    if (h > maxh) h = maxh;
    top = H - h;
    box(inset_side, top, W - inset_side, H + DP(24), DP(24), C_SURF, 255);
    hit_add(0, top, W, H, H_NONE, 0, 0);
    box(W / 2 - DP(18), top + DP(8), W / 2 + DP(18), top + DP(12), DP(2), C_LINE, 255);
    text(pad + inset_side, top + DP(22), sheet_title, 1, 17, C_TEXT, W - 2 * pad - 2 * inset_side);
    {
        int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1, sc = scroll[NSCR + 2 + 0] * 0;
        int area_y0 = top + hdr, area_y1 = H - inset_bot;
        static int sheet_scroll;
        int total = n * rowh;
        if (total > area_y1 - area_y0) {
            scroll_max[NSCR] = total - (area_y1 - area_y0);
            if (sheet_scroll > scroll_max[NSCR]) sheet_scroll = scroll_max[NSCR];
            if (sheet_scroll < 0) sheet_scroll = 0;
            sc = sheet_scroll;
            hit_add(0, area_y0, W, area_y1, H_SCROLL, NSCR, 1);
            scroll[NSCR] = sheet_scroll;
        }
        R.cx0 = 0; R.cy0 = area_y0; R.cx1 = W; R.cy1 = area_y1;
        for (i = 0, y = area_y0 - sc; i < n; i++, y += rowh) {
            if (y + rowh < area_y0 || y > area_y1) continue;
            if (sitems[i].check > 0) icon(IC_CHECK, inset_side + pad + DP(10), y + rowh / 2, DP(20), C_ACC);
            text(inset_side + pad + DP(32), y + (rowh - rf_height(font(0, 16))) / 2, sitems[i].label, 0, 16,
                 sitems[i].act == A_PL_REM || sitems[i].act == A_PL_CLEAR || sitems[i].act == A_FAV_REM ? RGB(0xFF, 0x8C, 0x8C) : C_TEXT,
                 W - 2 * pad - DP(40) - 2 * inset_side);
            if (i < n - 1) box(inset_side + pad + DP(32), y + rowh - 1, W - inset_side - pad, y + rowh, 0, C_LINE, 255);
            hit_add(0, y > area_y0 ? y : area_y0, W, y + rowh < area_y1 ? y + rowh : area_y1, H_SHEETROW, i, 0);
        }
        R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
        (void)sheet_scroll;
    }
}

/* ---- the visualiser -------------------------------------------------------------- */

static void cv_rect(void *c, int x0, int y0, int x1, int y1, uint32_t col, int a) { rg_rrect((struct RBuf *)c, x0, y0, x1, y1, 0, col, a); }
static void cv_rrect(void *c, int x0, int y0, int x1, int y1, int r, uint32_t col, int a) { rg_rrect((struct RBuf *)c, x0, y0, x1, y1, r, col, a); }
static void cv_disc(void *c, int x, int y, int r, uint32_t col, int a) { rg_disc((struct RBuf *)c, x, y, r, col, a); }
static void cv_ring(void *c, int x, int y, int r, int t, uint32_t col, int a) { rg_ring((struct RBuf *)c, x, y, r, t, col, a); }
static void cv_line(void *c, int x0, int y0, int x1, int y1, int t, uint32_t col, int a)
{
    int rad = t / 2 < FX / 2 ? FX / 2 : t / 2;
    rg_capsule((struct RBuf *)c, x0, y0, x1, y1, rad, col, a);
}
static void cv_poly(void *c, const int *p, int n, uint32_t col, int a) { rg_poly((struct RBuf *)c, p, n, col, a); }

#define NSTYLES (VIZ_STYLES + NWORKOUT)   /* 0: AmiWave's LED wall, 1..18 the others, the workouts */

static const char *style_name(int s)
{
    static const char *const wn[NWORKOUT] = { "Workout: beat pulse", "Workout: intervals", "Workout: energy climb" };
    return s == 0 ? "LED spectrum" : s >= VIZ_STYLES ? wn[s - VIZ_STYLES] : viz_style_names[s];
}

/* the visualiser in the box x, y, w, h */
/* ---- cover art, drawn -------------------------------------------------------- */

/* the art as a square of side `side` at x,y with rounded corners */
static void draw_img(const uint32_t *img, int isz, int x, int y, int side, int rad);
static void draw_art(int x, int y, int side, int rad) { if (art_img) draw_img(art_img, ART_SIZE, x, y, side, rad); }

/* a square picture (isz pixels a side) into a square, corners rounded */
static void draw_img(const uint32_t *img, int isz, int x, int y, int side, int rad)
{
    int bx0 = x, by0 = y, bx1 = x + side, by1 = y + side, i, j;
    float r = (float)rad, hs = side * 0.5f, cxf = x + hs, cyf = y + hs;
    const uint32_t *art_img = img;
    if (!art_img || side < 2) return;
    if (R.cx1) { if (bx0 < R.cx0) bx0 = R.cx0; if (by0 < R.cy0) by0 = R.cy0; if (bx1 > R.cx1) bx1 = R.cx1; if (by1 > R.cy1) by1 = R.cy1; }
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > R.w) bx1 = R.w;
    if (by1 > R.h) by1 = R.h;
    for (j = by0; j < by1; j++) {
        uint32_t *row = R.px + (long)j * R.w;
        const uint32_t *src = art_img + (long)((j - y) * isz / side) * isz;
        float py = j + 0.5f, qy = fabsf(py - cyf) - (hs - r), my = qy > 0 ? qy : 0;
        for (i = bx0; i < bx1; i++) {
            uint32_t c = src[(i - x) * isz / side], o;
            float px = i + 0.5f, qx = fabsf(px - cxf) - (hs - r), mx = qx > 0 ? qx : 0;
            int cov = 256;
            if (mx > 0 && my > 0) {
                float d = sqrtf(mx * mx + my * my) - r;
                cov = (int)((0.5f - d) * 256);
                if (cov <= 0) continue;
                if (cov > 256) cov = 256;
            }
            if (cov < 256) {
                o = row[i];
                c = 0xFF000000U |
                    (uint32_t)((((o >> 16 & 255) * (256 - cov)) + ((c >> 16 & 255) * cov)) >> 8) << 16 |
                    (uint32_t)((((o >> 8 & 255) * (256 - cov)) + ((c >> 8 & 255) * cov)) >> 8) << 8 |
                    (uint32_t)((((o & 255) * (256 - cov)) + ((c & 255) * cov)) >> 8);
            }
            row[i] = c;
        }
    }
}

/* ---- the workout visualisers ------------------------------------------------- */

static void wtext_c(int cx, int cy, const char *t, int bold, int px, rgb_t c)
{
    float dp = px / S;
    struct RFont *f = font(bold, (int)(dp + 0.5f));
    int w;
    if (!f || !t) return;
    w = rf_width(f, t);
    rf_text(&R, f, cx - w / 2, cy - rf_height(f) / 2 + rf_ascent(f), t, W, c, 255);
}

static void wtext(int x, int y, const char *t, int bold, int px, rgb_t c, int maxw)
{
    struct RFont *f = font(bold, (int)(px / S + 0.5f));
    if (!f || !t) return;
    rf_text(&R, f, x, y + rf_ascent(f), t, maxw > 0 ? maxw : W, c, 255);
}

static void fmt_mmss(char *o, unsigned long ms)
{
    unsigned long sec = ms / 1000;
    if (sec >= 3600) sprintf(o, "%lu:%02lu:%02lu", sec / 3600, sec / 60 % 60, sec % 60);
    else sprintf(o, "%lu:%02lu", sec / 60, sec % 60);
}

static void draw_beat(int x, int y, int w, int h)
{
    rgb_t mint = RGB(0x5C, 0xF2, 0xC0), dim = RGB(0x9F, 0xD8, 0xC6), bg = RGB(0x07, 0x1A, 0x1E);
    int small = h < DP(150), cx = x + w / 2, cy = y + (small ? h / 2 : h * 42 / 100);
    int rad = (small ? (w < h ? w : h) * 42 / 100 : (w < h * 76 / 100 ? w : h * 76 / 100) * 40 / 100), i;
    char t[48];
    box(x, y, x + w, y + h, DP(12), bg, 255);
    /* waves going out on each beat, the steady ring, the beat glow */
    for (i = 0; i < 2; i++) {
        float age = 1 - wk.pulse;                   /* 0 on the beat .. 1 */
        float a = age + i * 0.5f, k;
        if (a > 1) a -= 1;
        k = 0.8f + a * 0.45f;
        rg_ring(&R, TOFX(cx), TOFX(cy), TOFX((int)(rad * k)), TOFX(DP(2)), mint, (int)(200 * (1 - a)));
    }
    rg_ring(&R, TOFX(cx), TOFX(cy), TOFX(rad * 92 / 100), TOFX(DP(small ? 3 : 8)), mixc(bg, mint, 40), 255);
    {   /* the ring fills with the share of the workout on the beat */
        float share = wk.elapsed ? (float)wk.onbeat / wk.elapsed : 0;
        int n = (int)(share * 72 + 0.5f), seg;
        for (seg = 0; seg < n; seg++) {
            float an = -1.5708f + seg * 6.2832f / 72;
            disc(cx + (int)(cosf(an) * rad * 92 / 100), cy + (int)(sinf(an) * rad * 92 / 100), DP(small ? 1.5f : 4), mint, 255);
        }
    }
    disc(cx, cy, (int)(rad * (0.70f + 0.10f * wk.pulse)), mixc(bg, mint, (int)(30 + 60 * wk.pulse)), 255);
    if (wk.bpm > 0 && wk.conf > 0.15f) sprintf(t, "%d", (int)(wk.bpm + 0.5f)); else strcpy(t, "--");
    wtext_c(cx, cy - (small ? 0 : rad / 8), t, 1, small ? rad * 7 / 10 : rad * 62 / 100, 0xFFFFFF);
    if (small) return;
    wtext_c(cx, cy + rad * 34 / 100, "BPM", 1, DP(13), mint);
    {
        int ty = y + h * 42 / 100 + rad + DP(14);
        const char *msg = ps.state != PS_PLAYING ? "Press play to start" :
                          wk.conf < 0.3f ? "Finding the beat..." : wk.bpm >= 120 ? "Step on every beat" : "Find your rhythm";
        char a[16], b[16], line[80];
        wtext_c(cx, ty, msg, 1, DP(20), 0xFFFFFF);
        fmt_mmss(a, wk.elapsed);
        fmt_mmss(b, wk.onbeat);
        snprintf(line, sizeof(line), "%s workout  \xb7  %s on the beat  \xb7  %d songs", a, b, wk.songs);
        if (ty + DP(30) < y + h - DP(6)) wtext_c(cx, ty + DP(26), line, 0, DP(13), dim);
    }
}

static void draw_interval(int x, int y, int w, int h)
{
    static const rgb_t fire[3] = { RGB(0xC2, 0x18, 0x2B), RGB(0xFF, 0x7A, 0x45), RGB(0xFF, 0xD2, 0x4A) };
    const int work = 40000, rest = 20000, rounds = 8;
    unsigned long t = wk.elapsed - wk.int_start, per = work + rest;
    int round = (int)(t / per), in_work, left, small = h < DP(150), i, bars = small ? 12 : 16;
    int by0, by1, bx0 = x + DP(small ? 4 : 12), bx1 = x + w - DP(small ? 4 : 12), bw;
    unsigned long into;
    char tt[16];
    if (round >= rounds) round = rounds - 1, t = (unsigned long)round * per + per - 1;
    into = t - (unsigned long)round * per;
    in_work = into < (unsigned long)work;
    left = (int)(((in_work ? work : per) - into + 999) / 1000);
    box(x, y, x + w, y + h, DP(12), RGB(0x16, 0x07, 0x08), 255);
    if (!small) {   /* the rounds */
        int sw = (w - DP(24) - DP(4) * (rounds - 1)) / rounds;
        for (i = 0; i < rounds; i++) {
            int sx = x + DP(12) + i * (sw + DP(4));
            box(sx, y + DP(10), sx + sw, y + DP(15), DP(2), i < round ? fire[1] : i == round ? fire[2] : mixc(RGB(0x16, 0x07, 0x08), fire[1], 60), 255);
        }
    }
    sprintf(tt, "0:%02d", left);
    if (small) {
        wtext_c(x + w / 2, y + h * 30 / 100, tt, 1, h * 26 / 100, 0xFFFFFF);
        by0 = y + h * 52 / 100;
    } else {
        int ty = y + DP(28);
        char r[24];
        wtext_c(x + w / 2, ty + DP(8), in_work ? "WORK" : "REST", 1, DP(15), in_work ? fire[2] : RGB(0x7C, 0xD8, 0xFF));
        wtext_c(x + w / 2, ty + DP(8) + h * 15 / 100, tt, 1, h * 24 / 100, 0xFFFFFF);
        {
            const char *msg = ps.state != PS_PLAYING ? "Press play to start the rounds" :
                              !in_work ? "Breathe. The next round is coming" :
                              left <= 10 ? "Last seconds: give it everything!" :
                              wk.loud > 0.55f ? "Max effort!" : "Push!";
            int mw = textw(msg, 1, 14) + DP(28), my = ty + DP(8) + h * 30 / 100;
            box(x + w / 2 - mw / 2, my - DP(14), x + w / 2 + mw / 2, my + DP(14), DP(14), in_work ? RGB(0xFF, 0x3D, 0x2E) : RGB(0x1E, 0x4E, 0x7A), 255);
            wtext_c(x + w / 2, my, msg, 1, DP(14), 0xFFFFFF);
        }
        snprintf(r, sizeof(r), "Round %d of %d", round + 1, rounds);
        wtext(x + DP(12), y + h - DP(22), r, 1, DP(12), RGB(0xFF, 0xB8, 0x9A), 0);
        by0 = y + h * 56 / 100;
    }
    by1 = y + h - DP(small ? 4 : 30);
    bw = (bx1 - bx0) / bars;
    for (i = 0; i < bars; i++) {
        long lv = vis.level[i * VIZ_BANDS / bars] * (long)(by1 - by0) / (vis.nrows * 256L);
        int top = by1 - (int)lv, k;
        if (top < by0) top = by0;
        for (k = by1; k > top; k -= DP(2)) {   /* red at the foot to yellow at the top */
            int f = (by1 - k) * 2 * 256 / (by1 - by0 + 1);
            rgb_t c = f < 256 ? mixc(fire[0], fire[1], f) : mixc(fire[1], fire[2], f - 256 > 255 ? 255 : f - 256);
            box(bx0 + i * bw + DP(1), k - DP(2), bx0 + (i + 1) * bw - DP(2), k, 0, c, 255);
        }
    }
    if (!small) {   /* the max effort line */
        int ly = by1 - (by1 - by0) * 82 / 100;
        for (i = bx0; i < bx1; i += DP(8)) box(i, ly, i + DP(4), ly + DP(2), 0, fire[2], 200);
        wtext(bx1 - textw("MAX EFFORT", 1, 10), ly - DP(16), "MAX EFFORT", 1, DP(10), fire[2], 0);
    }
}

static void draw_energy(int x, int y, int w, int h)
{
    static const rgb_t grad[4] = { RGB(0x4B, 0x3B, 0xFF), RGB(0xB0, 0x48, 0xFF), RGB(0xFF, 0x48, 0x98), RGB(0xFF, 0xB6, 0x48) };
    rgb_t bg = RGB(0x0E, 0x0A, 0x24), dim = RGB(0xB9, 0xAE, 0xE0);
    int e = ps.state == PS_PLAYING ? workout_energy() : 0, small = h < DP(150), i;
    int mw = small ? w / 4 : DP(48), mx = x + DP(small ? 4 : 12), my0 = y + DP(small ? 4 : 12), my1 = y + h - DP(small ? 4 : (h > DP(240) ? 120 : 12));
    char t[40];
    box(x, y, x + w, y + h, DP(12), bg, 255);
    /* the meter */
    box(mx, my0, mx + mw, my1, mw / 2, mixc(bg, 0xFFFFFF, 18), 255);
    {
        int fill = (my1 - my0 - DP(8)) * e / 100, k, top = my1 - DP(4) - fill;
        for (k = my1 - DP(4); k > top; k -= DP(2)) {
            int f = (my1 - k) * 3 * 256 / (my1 - my0 + 1), seg = f / 256;
            rgb_t c = seg >= 3 ? grad[3] : mixc(grad[seg], grad[seg + 1], f % 256);
            box(mx + DP(4), k - DP(2), mx + mw - DP(4), k, 0, c, 255);
        }
    }
    sprintf(t, "%d%%", e);
    if (small) { wtext_c(x + w * 62 / 100, y + h / 2, t, 1, h * 30 / 100, 0xFFFFFF); return; }
    {
        int tx = mx + mw + DP(16), lvl = e / 25 + 1;
        char l[48];
        wtext(tx, my0, "ENERGY", 1, DP(12), dim, 0);
        wtext(tx, my0 + DP(16), t, 1, DP(54), 0xFFFFFF, 0);
        if (lvl > 4) lvl = 4;
        snprintf(l, sizeof(l), "Level %d%s", lvl, lvl == 4 ? ": at the top!" : "");
        wtext(tx, my0 + DP(84), l, 1, DP(18), 0xFFFFFF, x + w - tx - DP(8));
        if (wk.streak > 0) { snprintf(l, sizeof(l), "%d-song streak", wk.streak); wtext(tx, my0 + DP(110), l, 1, DP(14), grad[3], 0); }
        else wtext(tx, my0 + DP(110), ps.state == PS_PLAYING ? "Keep it climbing" : "Press play to start", 0, DP(14), dim, x + w - tx - DP(8));
    }
    if (h > DP(240)) {      /* the climb: energy every 5 s, and the best so far */
        int cx0 = x + DP(12), cx1 = x + w - DP(12), cy0 = y + h - DP(100), cy1 = y + h - DP(26), n = wk.nhist;
        char a[16];
        box(cx0 - DP(4), cy0 - DP(8), cx1 + DP(4), cy1 + DP(20), DP(10), mixc(bg, 0xFFFFFF, 10), 255);
        if (app.wbest > 0) {
            int by = cy1 - (cy1 - cy0) * app.wbest / 100;
            for (i = cx0; i < cx1; i += DP(8)) box(i, by, i + DP(4), by + DP(1), 0, grad[3], 180);
        }
        for (i = 1; i < n; i++) {
            int xa = cx0 + (i - 1) * (cx1 - cx0) / (n > 24 ? n - 1 : 24), xb = cx0 + i * (cx1 - cx0) / (n > 24 ? n - 1 : 24);
            int ya = cy1 - (cy1 - cy0) * wk.hist[i - 1] / 100, yb = cy1 - (cy1 - cy0) * wk.hist[i] / 100;
            line(xa, ya, xb, yb, DP(3), mixc(grad[0], grad[2], i * 256 / n));
        }
        if (n) {
            int xn = cx0 + (n - 1) * (cx1 - cx0) / (n > 24 ? n - 1 : 24), yn = cy1 - (cy1 - cy0) * wk.hist[n - 1] / 100;
            disc(xn, yn, DP(5), 0xFFFFFF, 255);
        }
        fmt_mmss(a, wk.elapsed);
        wtext(cx0, cy1 + DP(4), "This workout", 0, DP(11), dim, 0);
        wtext(cx1 - textw(a, 0, 11), cy1 + DP(4), a, 0, DP(11), dim, 0);
    }
}

static void draw_vis(int style, int x, int y, int w, int h)
{
    const struct Theme *t = &themes[app.theme];
    int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1;
    /* its own box, inside any clip already set (a list scrolled part way) */
    R.cx0 = x; R.cy0 = y; R.cx1 = x + w; R.cy1 = y + h;
    if (ox1) {
        if (R.cx0 < ox0) R.cx0 = ox0;
        if (R.cy0 < oy0) R.cy0 = oy0;
        if (R.cx1 > ox1) R.cx1 = ox1;
        if (R.cy1 > oy1) R.cy1 = oy1;
    }
    if (R.cx1 <= R.cx0 || R.cy1 <= R.cy0) { R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1; return; }
    if (style == W_BEAT) draw_beat(x, y, w, h);
    else if (style == W_INTERVAL) draw_interval(x, y, w, h);
    else if (style == W_ENERGY) draw_energy(x, y, w, h);
    else if (style == 0) {
        /* square cells: 32 columns across, as many rows as fit */
        int cols = 32, rows, gap = w / 160 + 1, cw, ch, c, r;
        cw = (w - gap * (cols - 1)) / cols;
        if (cw < 2) cw = 2;
        rows = (h + gap) / (cw + gap);
        if (rows > 40) rows = 40;
        if (rows < 4) rows = 4;
        ch = (h - gap * (rows - 1)) / rows;
        if (ch < 2) ch = 2;
        for (c = 0; c < cols; c++) {
            long lv = vis.level[c] * rows / (vis.nrows * 256L), pk = vis.peak[c] * rows / (vis.nrows * 256L);
            int cx = x + c * (cw + gap) + (w - cols * (cw + gap) + gap) / 2;
            for (r = 0; r < rows; r++) {
                int cy = y + h - (r + 1) * (ch + gap) + gap;
                int k = r * 5 / rows;
                rgb_t col;
                if (r < lv) col = trgb(t->grad[4 - k]);
                else if (r == pk && pk > 0) col = trgb(t->peak);
                else col = mixc(C_BG, trgb(t->grad[4 - k]), 30);
                box(cx, cy, cx + cw, cy + ch, ch / 4, col, 255);
            }
        }
    } else {
        struct VizCanvas cv;
        struct VizColours vc;
        cv.ctx = &R; cv.rect = cv_rect; cv.rrect = cv_rrect; cv.disc = cv_disc; cv.ring = cv_ring;
        cv.line = cv_line; cv.poly = cv_poly; cv.text = NULL;
        vc.grad = t->grad;
        vc.cap = trgb(t->peak);
        viz_draw(&viz, &cv, style, x, y, w, h, &vc, vis_window);
    }
    R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
}

/* ---- the tab bar -------------------------------------------------------------- */

/* a tiny window (Samsung's pop-up view, a small split screen): only the
   mini player, no tab bar */
static int tiny_win(void) { return H < DP(300) || W < DP(240); }
static int tabbar_h(void) { return tiny_win() ? 0 : DP(66) + inset_bot; }

/* a rounded box shaded corner to corner from c1 (top left) to c2 */
static void grad_box(int x0, int y0, int x1, int y1, int rad, rgb_t c1, rgb_t c2, int alpha)
{
    int x, y, bx0 = x0, by0 = y0, bx1 = x1, by1 = y1, w = x1 - x0, h = y1 - y0;
    float r = (float)rad;
    if (w < 2 || h < 2) return;
    if (R.cx1) { if (bx0 < R.cx0) bx0 = R.cx0; if (by0 < R.cy0) by0 = R.cy0; if (bx1 > R.cx1) bx1 = R.cx1; if (by1 > R.cy1) by1 = R.cy1; }
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > R.w) bx1 = R.w;
    if (by1 > R.h) by1 = R.h;
    for (y = by0; y < by1; y++) {
        uint32_t *row = R.px + (long)y * R.w;
        float py = y + 0.5f;
        for (x = bx0; x < bx1; x++) {
            float px = x + 0.5f;
            float qx = fabsf(px - (x0 + x1) * 0.5f) - (w * 0.5f - r), qy = fabsf(py - (y0 + y1) * 0.5f) - (h * 0.5f - r);
            float mx = qx > 0 ? qx : 0, my = qy > 0 ? qy : 0, mq = qx > qy ? qx : qy;
            float d = sqrtf(mx * mx + my * my) + (mq < 0 ? mq : 0) - r;
            int cov = (int)((0.5f - d) * 256), k;
            rgb_t c;
            uint32_t o;
            if (cov <= 0) continue;
            if (cov > 256) cov = 256;
            cov = cov * alpha / 255;
            k = (int)(((x - x0) + (y - y0)) * 256 / (w + h));
            c = mixc(c1, c2, k < 0 ? 0 : k > 256 ? 256 : k);
            o = row[x];
            row[x] = 0xFF000000U | mixc(o & 0xFFFFFF, c, cov);
        }
    }
}

/* the bottom bar: candy tiles, each tab its own colour from the scheme;
   the one shown bigger, glowing, its name in its colour */
static void draw_tabbar(void)
{
    static const char *const names[5] = { "Player", "Music", "Radio", "Playlist", "Settings" };
    static const int icons[5] = { IC_PLAY, IC_NOTE, IC_RADIO, IC_LIST, IC_GEAR };
    const struct Theme *t = &themes[app.theme];
    int i, y0 = H - tabbar_h(), tw = (W - 2 * inset_side - DP(12)) / 5;
    box(0, y0, W, H, 0, app.light ? mixc(C_BG, 0xFFFFFF, 160) : mixc(C_BG, 0x000000, 60), 255);
    box(0, y0, W, y0 + 1, 0, C_LINE, 255);
    for (i = 0; i < 5; i++) {
        int on = (i == 0 && screen == SCR_PLAYER) || (i == 1 && screen == SCR_MUSIC && (mtab == 2 || mtab == 3 || mtab == 5)) ||
                 (i == 2 && screen == SCR_MUSIC && mtab == 1) || (i == 3 && screen == SCR_MUSIC && (mtab == 0 || mtab == 4)) ||
                 (i == 4 && (screen == SCR_SETTINGS || screen == SCR_VIS));
        int x0 = inset_side + DP(6) + i * tw, x1 = x0 + tw, cx = (x0 + x1) / 2, cy = y0 + DP(26);
        int half = on ? DP(20) : DP(17);
        rgb_t c1 = trgb(t->grad[(i + 1) % 5]), c2 = trgb(t->grad[(i + 2) % 5]), mid, lab;
        /* (a white or very light colour of the scheme would hide the white
           icon: toward the scheme's accent instead) */
        int l1 = (int)((c1 >> 16 & 255) * 3 + (c1 >> 8 & 255) * 6 + (c1 & 255)) / 10;
        int l2 = (int)((c2 >> 16 & 255) * 3 + (c2 >> 8 & 255) * 6 + (c2 & 255)) / 10;
        rgb_t acc = trgb(t->grad[app.theme == 3 ? 2 : 4]);
        if (l1 > 185) c1 = mixc(c1, acc, 150);
        if (l2 > 185) c2 = mixc(c2, acc, 150);
        mid = mixc(c1, c2, 128);
        if (on) {   /* the glow under it */
            grad_box(cx - half - DP(4), cy - half - DP(1), cx + half + DP(4), cy + half + DP(5), half + DP(4), mid, mid, app.light ? 45 : 70);
            grad_box(cx - half - DP(1), cy - half + DP(1), cx + half + DP(1), cy + half + DP(3), half * 6 / 10 + DP(1), mid, mid, app.light ? 70 : 100);
        }
        grad_box(cx - half, cy - half, cx + half, cy + half, half * 6 / 10, c1, c2, on ? 255 : 210);
        icon_hole_on = 1;       /* the gear's middle: the tile */
        icon_hole = mixc(c1, c2, 128);
        icon(icons[i], cx + (icons[i] == IC_PLAY ? DP(1) : 0), cy, on ? DP(20) : DP(17), 0xFFFFFF);
        icon_hole_on = 0;
        lab = on ? (app.light ? mixc(mid, 0x000000, 110) : mixc(mid, 0xFFFFFF, 40)) : C_DIM;
        text_c(x0, x1, y0 + DP(54), names[i], 1, 11, lab);
        hit_add(x0, y0, x1, H, H_TAB, i, 0);
    }
}

/* ---- the screens ------------------------------------------------------------------ */

static void fmt_time(char *b, unsigned long ms)
{
    unsigned long s = ms / 1000;
    if (s >= 3600) sprintf(b, "%lu:%02lu:%02lu", s / 3600, s / 60 % 60, s % 60);
    else sprintf(b, "%lu:%02lu", s / 60, s % 60);
}

static int seek_pos(void)              /* 0..1000, -1 none */
{
    if (ps.stream || !ps.duration_ms || (ps.state != PS_PLAYING && ps.state != PS_PAUSED)) return -1;
    if (seeking || seek_show > 0) return seek_pm;
    return (int)((unsigned long long)ps.elapsed_ms * 1000 / ps.duration_ms);
}

static int fav_now(void)
{
    return app.cur >= 0 && app.cur < pl.n && pl_find(&favs, pl.it[app.cur].loc) >= 0;
}

static int is_playing(void) { return ps.state == PS_PLAYING || ps.state == PS_CONNECTING || ps.state == PS_BUFFERING; }

static void slider(int x0, int x1, int cy, int pm, rgb_t c, int thick, int knob, int id)
{
    int kx = x0 + (int)((long)(x1 - x0) * (pm < 0 ? 0 : pm) / 1000);
    box(x0, cy - thick / 2, x1, cy + thick / 2 + 1, thick / 2, C_SURF2, 255);
    if (pm >= 0) {
        box(x0, cy - thick / 2, kx, cy + thick / 2 + 1, thick / 2, c, 255);
        disc(kx, cy, knob, 0xFFFFFF, 255);
    }
    hit_add(x0 - DP(12), cy - DP(22), x1 + DP(12), cy + DP(22), id, 0, 1);
}

/* skipping 15 s: for what can seek (files, downloaded podcasts) */
static int skip_ok(void)
{
    return ps.seekable && ps.duration_ms > 20000 && (ps.state == PS_PLAYING || ps.state == PS_PAUSED);
}
#define SKIP_ROOM (skip_ok() ? DP(56) : 0)

/* the round transport buttons: previous, play/pause, next, with shuffle
   and repeat at the sides; across x0..x1, centred on cy */
static void transport(int x0, int x1, int cy, int big)
{
    int mid = (x0 + x1) / 2, rp = DP(big / 2), rs = DP(big * 36 / 100), gap = DP(10);
    int px = mid - rp - gap - rs, nx = mid + rp + gap + rs;
    int pi = ps.state == PS_PLAYING && ps.stream ? IC_STOP : is_playing() ? IC_PAUSE : IC_PLAY;
    disc(mid, cy + DP(app.light ? 3 : 6), rp, app.metal ? 0 : C_ACC, app.light ? 26 : app.metal ? 90 : 60);     /* its shadow */
    button_disc(mid, cy, rp, C_ACCF, C_ACC, 190);
    icon(pi, mid + (pi == IC_PLAY ? DP(3) : 0), cy, DP(big * 4 / 10), C_ONACC);
    hit_add(mid - rp, cy - rp, mid + rp, cy + rp, H_PLAY, 0, 0);
    if (app.metal) { int a = app.light ? 22 : 80, o = DP(app.light ? 2 : 4); disc(px, cy + o, rs, 0, a); disc(nx, cy + o, rs, 0, a); }
    button_disc(px, cy, rs, C_SURF2, C_ACC, 46);
    icon(IC_PREV, px, cy, DP(big * 3 / 10), app.metal ? METAL_INK : C_TEXT);
    hit_add(px - rs, cy - rs, px + rs, cy + rs, H_PREV, 0, 0);
    button_disc(nx, cy, rs, C_SURF2, C_ACC, 46);
    icon(IC_NEXT, nx, cy, DP(big * 3 / 10), app.metal ? METAL_INK : C_TEXT);
    hit_add(nx - rs, cy - rs, nx + rs, cy + rs, H_NEXT, 0, 0);
    if (skip_ok()) {    /* back and forward 15 s, above previous and next */
        int sr = DP(20), sy = cy - rs - DP(12) - sr;
        button_disc(px, sy, sr, C_SURF2, C_ACC, 46);
        icon(IC_BACK15, px, sy, DP(26), app.metal ? METAL_INK : C_TEXT);
        hit_add(px - sr - DP(6), sy - sr - DP(6), px + sr + DP(6), sy + sr + DP(4), H_SKIPB, 0, 0);
        button_disc(nx, sy, sr, C_SURF2, C_ACC, 46);
        icon(IC_FWD15, nx, sy, DP(26), app.metal ? METAL_INK : C_TEXT);
        hit_add(nx - sr - DP(6), sy - sr - DP(6), nx + sr + DP(6), sy + sr + DP(4), H_SKIPF, 0, 0);
    }
    {
        int sx = (x0 + px - rs) / 2, rx = (x1 + nx + rs) / 2, r = DP(22);
        icon(IC_SHUF, sx, cy, DP(24), app.shuffle ? C_ACC : C_DIM);
        hit_add(sx - r, cy - r, sx + r, cy + r, H_SHUF, 0, 0);
        icon(IC_REP, rx, cy, DP(24), app.repeat ? C_ACC : C_DIM);
        hit_add(rx - r, cy - r, rx + r, cy + r, H_REP, 0, 0);
    }
}

static void now_texts(const char **title, const char **artist)
{
    static char t[AW_STR], a[AW_STR * 2];
    const char *name = app.cur >= 0 && app.cur < pl.n ? pl.it[app.cur].name : "";
    /* the player's title and artist only when they're for this song (they change a moment later) */
    const char *loc = app.cur >= 0 && app.cur < pl.n ? pl.it[app.cur].loc : "";
    int mine = ps_for(loc);
    aw_strlcpy(t, ps.title[0] && mine ? ps.title : name[0] ? name : "AmiWave", sizeof(t));
    a[0] = 0;
    if (ps.state == PS_ERROR || ps.message[0]) aw_strlcpy(a, ps.message, sizeof(a));
    else if (ps.artist[0] && mine) aw_strlcpy(a, ps.artist, sizeof(a));
    else if (!pl.n) aw_strlcpy(a, "Add music under Music, or pick a station under Radio", sizeof(a));
    else if (ps.state == PS_STOPPED) aw_strlcpy(a, "Press play", sizeof(a));
    *title = t;
    *artist = a;
}

static void chip(int *x, int y, const char *s)
{
    int w = textw(s, 1, 12) + DP(20);
    box(*x, y, *x + w, y + DP(26), DP(13), C_SURF2, 255);
    text_c(*x, *x + w, y + DP(13), s, 1, 12, (app.light ? C_TEXT : RGB(0xC9, 0xC6, 0xDA)));
    *x += w + DP(8);
}

static void draw_player_info(int x0, int x1, int *y)
{
    const char *title, *artist;
    char c1[32], c2[32];
    int cx = x0;
    now_texts(&title, &artist);
    text_move(x0, *y, title, 1, 24, C_TEXT, x1 - x0);
    *y += DP(32);
    text(x0, *y, artist, 0, 15, ps.state == PS_ERROR ? RGB(0xFF, 0x8C, 0x8C) : (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)), x1 - x0);
    *y += DP(26);
    if (ps.state == PS_PLAYING || ps.state == PS_PAUSED) {
        if (ps.stream) chip(&cx, *y, "LIVE");
        if (ps.bitrate) { sprintf(c1, "MP3 \xb7 %lu kbps", ps.bitrate); chip(&cx, *y, c1); }
        if (ps.rate) { sprintf(c2, "%lu.%lu kHz", ps.rate / 1000, ps.rate % 1000 / 100); chip(&cx, *y, c2); }
        if (ps.stream && ps.net_kb) { sprintf(c1, "%ld KB ahead", ps.net_kb); chip(&cx, *y, c1); }
    } else if (ps.state == PS_CONNECTING) chip(&cx, *y, "Connecting...");
    else if (ps.state == PS_BUFFERING) chip(&cx, *y, "Buffering...");
    *y += DP(38);
}

static void draw_seek(int x0, int x1, int *y)
{
    char e[16], d[16];
    int pos = seek_pos();
    slider(x0, x1, *y + DP(10), pos, C_ACC, DP(6), DP(10), H_SEEK);
    if (ps.state == PS_PLAYING || ps.state == PS_PAUSED) {
        unsigned long el = (seeking || seek_show > 0) && ps.duration_ms ? ps.duration_ms * (unsigned long)seek_pm / 1000 : ps.elapsed_ms;
        fmt_time(e, el);
        if (ps.duration_ms && !ps.stream) fmt_time(d, ps.duration_ms); else strcpy(d, ps.stream ? "LIVE" : "");
        text(x0, *y + DP(24), e, 0, 13, (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)), 0);
        text(x1 - textw(d, 0, 13), *y + DP(24), d, 0, 13, (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)), 0);
    }
    *y += DP(46);
}

static void draw_volume(int x0, int x1, int cy)
{
    icon(IC_VOL, x0 + DP(11), cy, DP(22), (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)));
    slider(x0 + DP(36), x1 - DP(52), cy, app.volume * 1000 / 64, C_ACC2, DP(4), DP(9), H_VOL);
    icon(fav_now() ? IC_STAR : IC_STAR_O, x1 - DP(20), cy, DP(24), C_STAR);
    hit_add(x1 - DP(44), cy - DP(22), x1, cy + DP(22), H_FAV, 0, 0);
}

static void draw_skin_player(int y0, int y1);

/* the cover's colour washing down from the top */
static void art_backdrop(int to)
{
    int yy, step = DP(4) > 1 ? DP(4) : 1;
    rgb_t top = mixc(C_BG, art_avg, 120);
    for (yy = 0; yy < to; yy += step) box(0, yy, W, yy + step, 0, mixc(top, C_BG, yy * 256 / to), 255);
}

/* Cover / Visualiser, at the top right */
static void art_toggle(int x1, int cy)
{
    const char *l = app.show_art ? "Visualiser" : "Cover";
    int w = textw(l, 1, 13) + DP(28);
    box(x1 - w, cy - DP(16), x1, cy + DP(16), DP(16), mixc(C_BG, C_HI, 40), 255);
    text_c(x1 - w, x1, cy, l, 1, 13, C_TEXT);
    hit_add(x1 - w - DP(6), cy - DP(22), x1 + DP(6), cy + DP(22), H_ARTTOG, 0, 0);
}

/* text over up to two lines, broken at a space; returns the lines used */
static int text2(int x, int y, const char *t, int bold, int size, rgb_t c, int w, int gap)
{
    struct RFont *f = font(bold, size);
    char l1[300];
    int n = (int)strlen(t), cut = n;
    if (n >= (int)sizeof(l1)) n = cut = (int)sizeof(l1) - 1;
    aw_strlcpy(l1, t, (long)cut + 1);
    while (cut > 0 && f && rf_width(f, l1) > w) {
        int c2 = cut - 1;
        while (c2 > 0 && t[c2] != ' ') c2--;
        cut = c2 > 0 ? c2 : cut - 1;
        aw_strlcpy(l1, t, (long)cut + 1);
    }
    text(x, y, l1, bold, size, c, w);
    if (cut >= (int)strlen(t)) return 1;
    text(x, y + gap, t + cut + (t[cut] == ' '), bold, size, c, w);
    return 2;
}

/* an episode of a show playing (portrait): the cover small beside the
   title, the controls, and under them the show's episodes to scroll and tap */
/* a download button: an arrow into a tray; downloading: in the accent
   with how far; downloaded: a filled accent disc */
static void dl_button(int cx, int cy, const char *url)
{
    int q = dl_queued(url), r = DP(13);
    rgb_t c = C_DIM;
    if (dl_local(url)) {
        box(cx - r, cy - r, cx + r, cy + r, r, C_ACCF, 255);
        c = C_ONACC;
    } else if (q >= 0) {
        char pc[16];
        box(cx - r, cy - r, cx + r, cy + r, r, mixc(C_BG, C_ACCF, 90), 255);
        if (q == 0) {       /* how far, under it: a bar and the percent */
            int w = 2 * r * dl_pct / 100;
            box(cx - r, cy + r + DP(3), cx + r, cy + r + DP(6), DP(1), mixc(C_BG, C_HI, 40), 255);
            box(cx - r, cy + r + DP(3), cx - r + (w > DP(2) ? w : DP(2)), cy + r + DP(6), DP(1), C_ACC, 255);
            snprintf(pc, sizeof(pc), "%d%%", dl_pct);
        } else aw_strlcpy(pc, "Waiting", sizeof(pc));
        text_c(cx - DP(30), cx + DP(30), cy + r + DP(15), pc, 1, 11, C_ACC);
        c = app.light ? C_TEXT : C_ACC;
    }
    line(cx, cy - DP(7), cx, cy + DP(3), DP(2), c);
    line(cx - DP(4), cy - DP(1), cx, cy + DP(3), DP(2), c);
    line(cx + DP(4), cy - DP(1), cx, cy + DP(3), DP(2), c);
    line(cx - DP(6), cy + DP(7), cx + DP(6), cy + DP(7), DP(2), c);
}

static void dl_tap(const char *url, const char *name, int aac)
{
    if (dl_local(url)) set_note("Downloaded: it plays offline");
    else if (dl_queued(url) >= 0) set_note(dl_queued(url) == 0 ? "Downloading..." : "Waiting to download");
    else { dl_add(url, name, aac); set_note("Downloading for offline listening"); }
}

/* the split player's list: 0 the show's episodes, 1 the playlist */
static int sp_n(int src) { return src ? pl.n : nctx; }
static const char *sp_url(int src, int i) { return src ? pl.it[i].loc : ctx_eps[i].url; }
static const char *sp_title(int src, int i)
{
    const char *d;
    if (!src) return ctx_eps[i].title;
    d = strstr(pl.it[i].name, " - ");       /* "Show - Episode": the episode */
    return d ? d + 3 : pl.it[i].name[0] ? pl.it[i].name : aw_display_name(pl.it[i].loc);
}
static void sp_show(int src, int i, char *out, long size)
{
    const char *d;
    if (!src) { aw_strlcpy(out, ctx_show, size); return; }
    d = strstr(pl.it[i].name, " - ");
    if (d && d - pl.it[i].name < size) { memcpy(out, pl.it[i].name, (size_t)(d - pl.it[i].name)); out[d - pl.it[i].name] = 0; }
    else aw_strlcpy(out, app.plname[0] ? app.plname : "Playlist", size);
}
static long sp_secs(int src, int i);
static const char *sp_date(int src, int i)
{
    struct Prog *pg;
    if (!src) return ctx_eps[i].date;
    pg = prog_find(pl.it[i].loc);
    return pg ? pg->date : "";
}
/* "30 Dec 2026 · 24 min" */
static void sp_sub(int src, int i, char *out, long size)
{
    long t = sp_secs(src, i);
    const char *d = sp_date(src, i);
    char len[32] = "";
    if (t >= 3600) snprintf(len, sizeof(len), "%ld h %02ld min", t / 3600, t / 60 % 60);
    else if (t >= 60) snprintf(len, sizeof(len), "%ld min", (t + 30) / 60);
    else if (t > 0) snprintf(len, sizeof(len), "%ld s", t);
    snprintf(out, size, "%s%s%s", d, d[0] && len[0] ? " \xb7 " : "", len);
}
static long sp_secs(int src, int i)
{
    struct Prog *pg;
    if (!src) return ctx_eps[i].secs;
    pg = prog_find(pl.it[i].loc);
    return pg && pg->dur ? (long)(pg->dur / 1000) : 0;
}

static void draw_player_episodes(int src, int now)
{
    int pad = DP(20) + inset_side, y = inset_top + DP(14), x0 = pad, x1 = W - pad, bottom = H - tabbar_h();
    int side = DP(104), ly0, ly1, rowh = DP(78), i, total, idx = MS(6);
    static int last_now = -1, last_src = -1;
    const char *title, *artist;
    if (art_img && app.show_art) art_backdrop(H * 40 / 100);
    text(x0, y, "Ami", 1, 22, C_TEXT, 0);
    text(x0 + textw("Ami", 1, 22), y, "Wave", 1, 22, C_ACC, 0);
    if (art_img) art_toggle(x1, y + DP(14));
    y += DP(40);
    /* the picture (cover or visualiser) small, the episode beside it */
    if (art_img && app.show_art) draw_art(x0, y, side, DP(14));
    else {
        box(x0, y, x0 + side, y + side, DP(14), (app.light ? mixc(C_BG, C_ACC, 22) : mixc(C_BG, trgb(themes[app.theme].bg[1]), 120)), 255);
        draw_vis(app.mode, x0 + DP(6), y + DP(6), side - DP(12), side - DP(12));
    }
    hit_add(x0, y, x0 + side, y + side, H_VIS, 0, 0);
    now_texts(&title, &artist);
    {
        const char *t = sp_title(src, now);
        int tx = x0 + side + DP(14), tw = x1 - tx;
        char shw[200];
        sp_show(src, now, shw, sizeof(shw));
        text(tx, y + DP(4), shw, 1, 13, C_ACC, tw);
        /* the title over two lines when it's long */
        {
            struct RFont *f = font(1, 17);
            char l1[160];
            int n = (int)strlen(t), cut = n;
            while (cut > 0 && f && rf_width(f, (aw_strlcpy(l1, t, (long)cut + 1), l1)) > tw) {
                int c = cut - 1;
                while (c > 0 && t[c] != ' ') c--;
                cut = c > 0 ? c : cut - 1;
            }
            aw_strlcpy(l1, t, (long)cut + 1);
            text(tx, y + DP(24), l1, 1, 17, C_TEXT, tw);
            if (cut < n) text(tx, y + DP(46), t + cut + (t[cut] == ' '), 1, 17, C_TEXT, tw);
        }
        if (ps.state == PS_ERROR || ps.state == PS_CONNECTING || ps.state == PS_BUFFERING)
            text(tx, y + DP(74), artist, 0, 13, ps.state == PS_ERROR ? RGB(0xFF, 0x8C, 0x8C) : C_DIM, tw);
        else {
            char d[64];
            sp_sub(src, now, d, sizeof(d));
            text(tx, y + DP(74), d, 0, 13, C_DIM, tw);
        }
    }
    y += side + DP(12);
    draw_seek(x0, x1, &y);
    y += SKIP_ROOM;
    transport(x0 - DP(8), x1 + DP(8), y + DP(40), 76);
    y += DP(90);
    /* the episodes */
    box(0, y, W, y + 1, 0, C_LINE, 255);
    text(x0, y + DP(8), src ? "Up next in the playlist" : "Episodes", 1, 13, C_DIM, 0);
    ly0 = y + DP(30);
    ly1 = bottom;
    if (now != last_now || src != last_src) {      /* the one playing comes into view */
        int want = now * rowh - (ly1 - ly0) / 3;
        scroll[idx] = want < 0 ? 0 : want;
        last_now = now; last_src = src;
    }
    {
        int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1;
        R.cx0 = 0; R.cy0 = ly0; R.cx1 = W; R.cy1 = ly1;
        hit_add(0, ly0, W, ly1, H_SCROLL, idx, 1);
        for (i = 0; i < sp_n(src); i++) {
            int ry = ly0 + i * rowh - scroll[idx], cur = i == now, pm, sy;
            struct Prog *pg;
            char sub[96];
            if (ry + rowh < ly0 || ry > ly1) continue;
            if (cur) box(0, ry, W, ry + rowh, 0, mixc(C_BG, C_ACC, 30), 255);
            /* the star (the favourites) on the left; the one playing: its sign under it */
            icon(pl_find(&favs, sp_url(src, i)) >= 0 ? IC_STAR : IC_STAR_O, x0 + DP(9), ry + DP(17), DP(18), C_STAR);
            if (cur) icon(is_playing() ? IC_BARS : IC_PLAY, x0 + DP(9), ry + DP(47), DP(14), C_ACC);
            sy = text2(x0 + DP(30), ry + DP(6), sp_title(src, i), 1, 15, cur ? C_CUR : C_TEXT, x1 - x0 - DP(70), DP(20)) == 2 ? DP(20) : 0;
            if (aw_strnicmp(sp_url(src, i), "http", 4) == 0 && prog_find(sp_url(src, i))) dl_button(x1 - DP(14), ry + rowh / 2, sp_url(src, i));
            pg = prog_find(sp_url(src, i));
            pm = prog_pm(sp_url(src, i));
            if (pg && pg->fin) {
                rgb_t g = RGB(0x4C, 0xD9, 0x7B);
                icon(IC_CHECK, x0 + DP(37), ry + sy + DP(36), DP(12), g);
                text(x0 + DP(47), ry + sy + DP(29), "Finished", 1, 12, g, 0);
                sp_sub(src, i, sub, sizeof(sub));
                text(x0 + DP(55) + textw("Finished", 1, 12), ry + sy + DP(29), sub, 0, 12, C_DIM, x1 - x0 - DP(80) - textw("Finished", 1, 12));
            } else {
                sp_sub(src, i, sub, sizeof(sub));
                text(x0 + DP(30), ry + sy + DP(29), sub, 0, 12, C_DIM, x1 - x0 - DP(30));
                if (pm > 0) {
                    int bx0 = x0 + DP(30), bw = (x1 - bx0) * 7 / 10, by = ry + sy + DP(48);
                    box(bx0, by, bx0 + bw, by + DP(4), DP(2), mixc(C_BG, C_HI, 30), 255);
                    box(bx0, by, bx0 + (bw * pm / 1000 > DP(4) ? bw * pm / 1000 : DP(4)), by + DP(4), DP(2), RGB(0x4C, 0xD9, 0x7B), 255);
                }
            }
            hit_add(0, ry > ly0 ? ry : ly0, W, ry + rowh < ly1 ? ry + rowh : ly1, src ? H_PLROW : H_CTXEP, i, 0);
            if (aw_strnicmp(sp_url(src, i), "http", 4) == 0 && prog_find(sp_url(src, i)))
                hit_add(x1 - DP(40), ry > ly0 ? ry : ly0, W, ry + rowh < ly1 ? ry + rowh : ly1, H_DLSP, i + src * 10000, 0);
            if (ry + DP(36) > ly0)
                hit_add(0, ry > ly0 ? ry : ly0, x0 + DP(26), ry + DP(36), H_SPSTAR, i + src * 10000, 0);
        }
        R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
    }
    total = sp_n(src) * rowh;
    scroll_max[idx] = total > ly1 - ly0 ? total - (ly1 - ly0) : 0;
    if (scroll[idx] > scroll_max[idx]) scroll[idx] = scroll_max[idx];
}

/* the picture: the cover, or the visualiser (a tap switches) */
static void small_picture(int x, int y, int side)
{
    if (art_img && app.show_art) draw_art(x, y, side, DP(12));
    else {
        box(x, y, x + side, y + side, DP(12), app.light ? mixc(C_BG, C_ACC, 22) : mixc(C_BG, trgb(themes[app.theme].bg[1]), 120), 255);
        draw_vis(app.mode, x + DP(4), y + DP(4), side - DP(8), side - DP(8));
    }
    hit_add(x, y, x + side, y + side, H_VIS, 0, 0);
}

/* a tiny window: the picture, the names and back / play / next */
static void draw_tiny(void)
{
    int pad = DP(10), side = H - 2 * pad, tx, tw, by, r;
    const char *title, *artist;
    if (side > W * 4 / 10) side = W * 4 / 10;
    if (side < DP(40)) side = 0;
    if (side) small_picture(pad, (H - side) / 2, side);
    tx = pad + side + (side ? DP(10) : 0);
    tw = W - tx - pad;
    now_texts(&title, &artist);
    text2(tx, pad, title, 1, 14, C_TEXT, tw, DP(18));
    text(tx, pad + DP(38), artist, 0, 12, C_DIM, tw);
    r = (H - pad - (pad + DP(58))) / 2;
    if (r > DP(26)) r = DP(26);
    if (r < DP(14)) r = DP(14);
    by = H - pad - r;
    {
        int cx = tx + tw / 2, gap = r * 2 + DP(14);
        int pi = ps.state == PS_PLAYING && ps.stream ? IC_STOP : is_playing() ? IC_PAUSE : IC_PLAY;
        button_disc(cx - gap, by, r * 8 / 10, C_SURF2, C_ACC, 46);
        icon(IC_PREV, cx - gap, by, r, app.metal ? METAL_INK : C_TEXT);
        hit_add(cx - gap - r, by - r, cx - gap + r, by + r, H_PREV, 0, 0);
        button_disc(cx, by, r, C_ACCF, C_ACC, 190);
        icon(pi, cx + (pi == IC_PLAY ? DP(2) : 0), by, r, C_ONACC);
        hit_add(cx - r, by - r, cx + r, by + r, H_PLAY, 0, 0);
        button_disc(cx + gap, by, r * 8 / 10, C_SURF2, C_ACC, 46);
        icon(IC_NEXT, cx + gap, by, r, app.metal ? METAL_INK : C_TEXT);
        hit_add(cx + gap - r, by - r, cx + gap + r, by + r, H_NEXT, 0, 0);
    }
}

/* upright but short (a pop-up window, split screen): the picture small
   beside the names, then the seek bar and the buttons */
static void draw_player_compact(void)
{
    int pad = DP(16) + inset_side, y = inset_top + DP(10), x0 = pad, x1 = W - pad, bottom = H - tabbar_h();
    int side = DP(96), tx, tw, room;
    const char *title, *artist;
    if (side > (x1 - x0) * 4 / 10) side = (x1 - x0) * 4 / 10;
    small_picture(x0, y, side);
    tx = x0 + side + DP(12);
    tw = x1 - tx;
    now_texts(&title, &artist);
    text2(tx, y + DP(4), title, 1, 16, C_TEXT, tw, DP(21));
    text(tx, y + DP(50), artist, 0, 13, C_DIM, tw);
    y += side + DP(10);
    draw_seek(x0, x1, &y);
    room = bottom - y;
    if (room > DP(60)) {
        int big = room > DP(150) ? 76 : room > DP(110) ? 60 : 48;
        if (skip_ok() && room > DP(170)) y += SKIP_ROOM;
        transport(x0 - DP(8), x1 + DP(8), y + DP(big / 2 + 6), big);
    }
}

static void draw_player(void)
{
    int pad = DP(20) + inset_side, y = inset_top + DP(14), x0 = pad, x1 = W - pad;
    int bottom = H - tabbar_h();
    int land = W > H;
    if (skin_mode) { draw_skin_player(inset_top, bottom); return; }
    if (!land && bottom - inset_top < DP(560)) { draw_player_compact(); return; }     /* short: a pop-up window */
    if (!land && episode_now() >= 0 && nctx > 1) { draw_player_episodes(0, episode_now()); return; }
    if (!land && app.cur >= 0 && app.cur < pl.n && pl.n > 1 && prog_find(pl.it[app.cur].loc)) {    /* a podcast in a playlist */
        draw_player_episodes(1, app.cur);
        return;
    }
    if (!land) {
        int vh, cover = art_img && app.show_art;
        if (cover) art_backdrop(H * 60 / 100);
        text(x0, y, "Ami", 1, 22, C_TEXT, 0);
        text(x0 + textw("Ami", 1, 22), y, "Wave", 1, 22, C_ACC, 0);
        if (art_img) art_toggle(x1, y + DP(14));
        y += DP(40);
        /* what's under the visualiser needs about 300 dp: it gets the rest */
        vh = bottom - y - DP(330) - SKIP_ROOM;
        if (vh > W) vh = W;
        if (vh < DP(150)) vh = DP(150);
        if (cover) {
            int side = vh < x1 - x0 + DP(8) ? vh : x1 - x0 + DP(8);
            box((x0 + x1) / 2 - side / 2 + DP(2), y + DP(8), (x0 + x1) / 2 + side / 2 + DP(2), y + side + DP(10), DP(22), 0, app.light ? 28 : 90);
            draw_art((x0 + x1) / 2 - side / 2, y, side, DP(20));
        } else {
            box(x0 - DP(4), y, x1 + DP(4), y + vh, DP(20), (app.light ? mixc(C_BG, C_ACC, 22) : mixc(C_BG, trgb(themes[app.theme].bg[1]), 120)), 255);
            text(x0 + DP(10), y + DP(10), style_name(app.mode), 1, 12, (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)), x1 - x0 - DP(60));
            draw_vis(app.mode, x0 + DP(8), y + DP(34), x1 - x0 - DP(8), vh - DP(44));
        }
        hit_add(x0, y, x1, y + vh, H_VIS, 0, 1);
        y += vh + DP(6);
        text_c(x0, x1, y + DP(8), cover ? "Tap the cover for the visualiser" : "Swipe or tap the picture for another visualiser", 0, 12, C_DIM);
        y += DP(26);
        draw_player_info(x0, x1, &y);
        draw_seek(x0, x1, &y);
        y += SKIP_ROOM;
        transport(x0 - DP(8), x1 + DP(8), y + DP(44), 84);
        y += DP(102);
        draw_volume(x0, x1, y + DP(16));
    } else {
        /* sideways: the visualiser on the left, the rest on the right */
        int mid = W * 52 / 100, ry = inset_top + DP(16), cover = art_img && app.show_art;
        if (cover) {
            int side = bottom - inset_top - DP(24);
            if (side > mid - x0 - DP(10)) side = mid - x0 - DP(10);
            art_backdrop(H);
            draw_art(x0 + (mid - DP(10) - x0 - side) / 2, inset_top + DP(12), side, DP(20));
        } else {
            box(x0, inset_top + DP(12), mid - DP(10), bottom - DP(12), DP(20), (app.light ? mixc(C_BG, C_ACC, 22) : mixc(C_BG, trgb(themes[app.theme].bg[1]), 120)), 255);
            text(x0 + DP(12), inset_top + DP(22), style_name(app.mode), 1, 12, (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)), mid - x0);
            draw_vis(app.mode, x0 + DP(10), inset_top + DP(44), mid - x0 - DP(30), bottom - inset_top - DP(66));
        }
        if (art_img) art_toggle(x1, inset_top + DP(24));
        hit_add(x0, inset_top, mid, bottom, H_VIS, 0, 1);
        x0 = mid + DP(10);
        {   /* from the bottom up, so the buttons always clear the tab bar:
               volume, the buttons (and the 15 s ones above), the seek bar;
               the song's name and details in what's left at the top */
            int vol_cy = bottom - DP(26), t_cy = vol_cy - DP(56), big = 64;
            int top_of_buttons = t_cy - DP(big / 2) - DP(8) - (skip_ok() ? DP(50) : 0);
            int seek_y = top_of_buttons - DP(46);
            if (art_img) ry += DP(10);
            if (seek_y - ry >= DP(96)) draw_player_info(x0, x1, &ry);
            else {      /* short: the title and artist, no chips */
                const char *title, *artist;
                now_texts(&title, &artist);
                text_move(x0, ry, title, 1, 20, C_TEXT, x1 - x0 - DP(90));
                text(x0, ry + DP(28), artist, 0, 14, ps.state == PS_ERROR ? RGB(0xFF, 0x8C, 0x8C) : (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)), x1 - x0);
            }
            draw_seek(x0, x1, &seek_y);
            transport(x0, x1, t_cy, big);
            draw_volume(x0, x1, vol_cy);
        }
    }
}

/* the skin, as big as the width allows, and big buttons under it */
static void draw_skin_player(int y0, int y1)
{
    struct SkinState s;
    struct SkinRect r[SKW_MAX_RECTS];
    int w = skin_w(), h = skin_hh(), area = y1 - y0 - DP(110);
    long dw = W - 2 * inset_side, dh = dw * h / w;
    if (dh > area) { dh = area; dw = dh * w / h; }
    if (!ensure_fb(w, h)) return;
    skin_state(&s);
    skinwin_draw(&skw, &s, fb, w, h, r, 1);
    sk_dst.w = (int)dw; sk_dst.h = (int)dh;
    sk_dst.x = (W - sk_dst.w) / 2; sk_dst.y = y0 + DP(6);
    blit_scaled(fb, w, h, &sk_dst);
    hit_add(sk_dst.x, sk_dst.y, sk_dst.x + sk_dst.w, sk_dst.y + sk_dst.h, H_SKIN, 0, 1);
    transport(inset_side + DP(12), W - inset_side - DP(12), sk_dst.y + sk_dst.h + (y1 - sk_dst.y - sk_dst.h) / 2, 76);
}

static void header(const char *title, int *y, int with_add)
{
    int pad = DP(20) + inset_side;
    text(pad, *y, title, 1, 28, C_TEXT, W / 2);
    if (with_add) {
        int bw = DP(92), x1 = W - DP(16) - inset_side;
        button_box(x1 - bw, *y - DP(2), x1, *y + DP(42), DP(22), C_ACCF, C_ACC, 190);
        icon(IC_PLUS, x1 - bw + DP(24), *y + DP(20), DP(18), C_ONACC);
        text(x1 - bw + DP(40), *y + DP(9), with_add == 2 ? "Find" : "Add", 1, 15, C_ONACC, 0);
        hit_add(x1 - bw, *y - DP(2), x1, *y + DP(42), H_ADD, 0, 0);
    }
    *y += DP(52);
}

static void list_play(int k)
{
    if (k < 0 || k >= list_count()) return;
    if (mtab == 3 && !pod_view) {
        if (!pod_listing_starred() && k < npod_shows) aw_strlcpy(pod_art, pod_shows[k].art, sizeof(pod_art));
        else if (pod_listing_starred() && k >= pods.n) aw_strlcpy(pod_art, dsc[dvis[k - pods.n]].art, sizeof(pod_art));
        else pod_art[0] = 0;
        pod_open(row_loc(k), row_name(k));
        return;
    }
    if (mtab == 3 && pod_view && pod_eps[k].not_mp3 && !aac_available()) { set_note("This episode is AAC (.m4a): AmiWave plays MP3 only"); return; }
    if (mtab == 3 && pod_view) {
        episode_ctx_set();
        art_hint(row_loc(k), pod_art);
        if (!prog_find(row_loc(k))) prog_get(row_loc(k));
        if (pod_eps[k].secs > 0 && !prog_find(row_loc(k))->dur) prog_find(row_loc(k))->dur = (unsigned long)pod_eps[k].secs * 1000;
        prog_date(row_loc(k), pod_eps[k].date);
    }
    if (mtab == 0) { nctx = 0; play_index(k); }     /* from the playlist: next and back go along it */
    else {
        const char *loc = row_loc(k), *nm = row_name(k);
        int i = pl_find(&pl, loc);
        if (i < 0) { pl_add(&pl, loc, nm); i = pl.n - 1; list_save(&pl, "playlist.m3u"); }
        play_index(i);
    }
}

static int filter_ok(int k)
{
    char lo[AW_STR];
    if (mtab == 3 && pod_view) return !ep_filter[0] || aw_stristr(pod_eps[k].title, ep_filter) != NULL;
    if (LIBT) return !pick_filter[0] || aw_stristr(row_name(k), pick_filter) != NULL;
    if (mtab != 0 || !filter[0]) return 1;
    aw_strlcpy(lo, pl.it[k].name, sizeof(lo));
    return aw_stristr(lo, filter) != NULL;
}

/* the row's star: on when it's in the favourites (a show: in your podcasts) */
static int row_starred(int k)
{
    if (mtab == 3 && !pod_view) return pl_find(&pods, row_loc(k)) >= 0;
    return mtab == 2 || pl_find(&favs, row_loc(k)) >= 0;
}

static void row_star(int k)
{
    if (k < 0 || k >= list_count()) return;
    if (mtab == 3 && !pod_view) {
        char nm[AW_STR];
        aw_strlcpy(nm, row_name(k), sizeof(nm));
        if (row_art(k) && row_art(k)[0]) podart_set(row_loc(k), row_art(k));     /* (before it moves) */
        pod_star(row_loc(k), nm);
    } else {
        char loc[1024], nm[AW_STR];
        aw_strlcpy(loc, row_loc(k), sizeof(loc));
        aw_strlcpy(nm, row_name(k), sizeof(nm));
        fav_star(loc, nm);
    }
}

/* the shows as tiles: their covers in a grid, the name under each; the
   star on the cover. Returns the grid's height */
static int draw_show_tiles(int pad, int ly0, int ly1, int sc, int n)
{
    int gap = DP(12), cols = (W - 2 * pad + gap) / (DP(104) + gap), tw, th, k;
    static const unsigned char tc[5][3] = { {0x4C,0xD4,0xEA}, {0x55,0x78,0xEA}, {0x96,0x4E,0xE2}, {0xDC,0x4A,0xCC}, {0xFF,0x48,0x98} };
    if (cols < 2) cols = 2;
    tw = (W - 2 * pad - (cols - 1) * gap) / cols;
    th = tw + DP(52);
    for (k = 0; k < n; k++) {
        int x = pad + (k % cols) * (tw + gap), y = ly0 + DP(4) + (k / cols) * th - sc, hy0, hy1;
        const uint32_t *im;
        const char *badge = NULL;
        char b[16];
        if (y + th < ly0 || y > ly1) continue;
        hy0 = y > ly0 ? y : ly0;
        hy1 = y + th < ly1 ? y + th : ly1;
        im = thumb(row_art(k));
        if (im) draw_img(im, TH_SIZE, x, y, tw, DP(12));
        else {      /* while it comes (or none): a colour and the first letter */
            char l[2];
            box(x, y, x + tw, y + tw, DP(12), RGB(tc[k % 5][0], tc[k % 5][1], tc[k % 5][2]), 120);
            l[0] = row_name(k)[0]; l[1] = 0;
            text_c(x, x + tw, y + tw / 2, l, 1, 30, 0xFFFFFF);
        }
        if (mtab == 1) {        /* a station: its quality */
            if (stations[k].bitrate) { snprintf(b, sizeof(b), "%dk", stations[k].bitrate); badge = b; }
        } else if (pod_listing_starred() && k >= pods.n) {       /* where it came from */
            const char *ds = disc_sub[dvis[k - pods.n]];
            if (ds[0] == '#') { int q = 0; while (ds[q] && ds[q] != ' ' && q < 15) { b[q] = ds[q]; q++; } b[q] = 0; badge = b; }
            else badge = "For you";
        }
        if (badge) {
            int bw = textw(badge, 1, 11) + DP(12);
            box(x + DP(6), y + DP(6), x + DP(6) + bw, y + DP(24), DP(9), 0x000000, 170);
            text_c(x + DP(6), x + DP(6) + bw, y + DP(15), badge, 1, 11, 0xFFFFFF);
        }
        /* the star, on a dark disc at the corner */
        box(x + tw - DP(32), y + DP(4), x + tw - DP(4), y + DP(32), DP(14), 0x000000, 150);
        icon(row_starred(k) ? IC_STAR : IC_STAR_O, x + tw - DP(18), y + DP(18), DP(16), C_STAR);
        text2(x + DP(2), y + tw + DP(6), row_name(k), 1, 13, C_TEXT, tw - DP(4), DP(18));
        hit_add(x, hy0, x + tw, hy1, H_ROW, k, 0);
        if (y + DP(40) > ly0) hit_add(x + tw - DP(40), y > ly0 ? y : ly0, x + tw, y + DP(40), H_ROWSTAR, k, 0);
    }
    return (n + cols - 1) / cols * th + DP(8);
}

/* the tiles / list switch: two small buttons ending at x1 */
static int view_switch(int x1, int y)
{
    int bw = DP(34), i, cur = mtab == 1 ? app.radio_list : app.pod_list;
    for (i = 1; i >= 0; i--) {      /* 0 tiles, 1 list (the podcasts' or the stations') */
        int bx1 = x1 - (1 - i) * (bw + DP(4)), bx0 = bx1 - bw, on = cur == i, cx = (bx0 + bx1) / 2, cy = y + DP(11);
        rgb_t c = on ? C_ONACC : C_DIM;
        box(bx0, y - DP(4), bx1, y + DP(26), DP(8), on ? C_ACC : C_SURF2, on ? 230 : 120);
        if (i == 0) {
            int q;
            for (q = 0; q < 4; q++) box(cx - DP(7) + (q & 1) * DP(8), cy - DP(7) + (q >> 1) * DP(8), cx - DP(1) + (q & 1) * DP(8), cy - DP(1) + (q >> 1) * DP(8), DP(1), c, 255);
        } else {
            int q;
            for (q = 0; q < 3; q++) box(cx - DP(8), cy - DP(6) + q * DP(6) - DP(1), cx + DP(8), cy - DP(6) + q * DP(6) + DP(1), DP(1), c, 255);
        }
        hit_add(bx0, y - DP(8), bx1, y + DP(30), H_PODVIEW, i, 0);
    }
    return 2 * bw + DP(4);
}

/* ticking rows: Add (to a playlist), All, None, Cancel; what's left of
   the row says what's being ticked */
static void sel_bar(int *y, const char *what)
{
    int pad = DP(16) + inset_side, bx = W - pad, k2;
    char addl[32];
    const char *acts[4];
    snprintf(addl, sizeof(addl), "Add %d", npicked);
    acts[0] = addl; acts[1] = "All"; acts[2] = "None"; acts[3] = "Cancel";
    for (k2 = 3; k2 >= 0; k2--) {
        int bw = textw(acts[k2], 1, 14) + DP(26);
        if (k2 == 0) button_box(bx - bw, *y, bx, *y + DP(40), DP(20), C_ACCF, C_ACC, 190);
        else button_box(bx - bw, *y, bx, *y + DP(40), DP(20), C_SURF2, C_ACC, 46);
        text_c(bx - bw, bx, *y + DP(20), acts[k2], 1, 14, k2 == 0 ? C_ONACC : app.metal ? METAL_INK : C_TEXT);
        hit_add(bx - bw, *y - DP(4), bx, *y + DP(44), H_PICKACT, k2, 0);
        bx -= bw + DP(8);
    }
    text(pad + DP(4), *y + DP(10), what, 1, 15, C_TEXT, bx - pad - DP(10));
    *y += DP(52);
}

/* a Select button at the right of a search box row (x1 the row's end) */
static int select_button(int x1, int y, int h)
{
    int bw = textw("Select", 1, 14) + DP(28);
    button_box(x1 - bw, y, x1, y + h, h / 2, C_SURF2, C_ACC, 46);
    text_c(x1 - bw, x1, y + h / 2, "Select", 1, 14, app.metal ? METAL_INK : C_TEXT);
    hit_add(x1 - bw, y - DP(4), x1, y + h + DP(4), H_SELECT, 0, 0);
    return bw + DP(8);
}

/* Music's tabs in the order shown; mtab values (the playlist has its own screen) */
static const int seg_tab[4] = { 5, 3, 1, 2 };

/* the Device button: the songs on this device (looked for once, and again on a pull) */
static void device_scan(void)
{
    int n;
    lib.n = 0;
    n = aw_choose_files(lib_cb);
    if (n < 0) set_note("AmiWave needs \"Music and audio\" allowed: Settings, Apps, AmiWave, Permissions");
    pick_filter[0] = 0;
    scroll[MS(5)] = 0;
}

static void draw_music(void)
{
    static const char *const segs[4] = { "Device", "Podcasts", "Radio", "Favourites" };
    int pad = DP(16) + inset_side, y = inset_top + DP(16), i, k, rowh = mtab == 3 && !pod_view ? DP(64) : DP(82), sc;
    int bottom = H - tabbar_h(), mini = app.cur >= 0 && app.cur < pl.n;
    int sw = (W - 2 * pad - DP(8)) / 4, ly0, ly1, total = 0;
    int idx = LIBT ? MS(5) : mtab == 3 ? MS(3 + pod_view) : MS(mtab), pods_mode = mtab == 3, picking = mtab == 4 || sel_mode;
    const char *msg = NULL;
    header(mtab == 1 ? "Radio" : mtab == 3 ? "Podcasts" : mtab == 0 ? "Playlist" : mtab == 4 ? "Choose songs" : "Music", &y,
           mtab == 2 || LIBT ? 0 : mtab == 0 ? 1 : 2);
    if (mtab == 4) {
        char nm[48];
        snprintf(nm, sizeof(nm), "%d songs", lib.n);
        sel_bar(&y, nm);
    } else if (mtab == 0) {        /* the playlist: its name, and save / load / new */
        static const char *const acts[3] = { "Save", "Load", "New" };
        int k2, gap = DP(10), bw = (W - 2 * pad - 2 * gap) / 3;
        char nm[160];
        for (k2 = 0; k2 < 3; k2++) {    /* three buttons across, the loaded playlist under them */
            int bx0 = pad + k2 * (bw + gap);
            button_box(bx0, y, bx0 + bw, y + DP(40), DP(20), C_SURF2, C_ACC, 46);
            text_c(bx0, bx0 + bw, y + DP(20), acts[k2], 1, 14, app.metal ? METAL_INK : C_TEXT);
            hit_add(bx0, y - DP(4), bx0 + bw, y + DP(44), H_PLACT, k2, 0);
        }
        y += DP(50);
        icon(IC_LIST, pad + DP(12), y + DP(10), DP(16), C_ACC);
        text(pad + DP(28), y + DP(1), "Currently loaded:", 1, 13, C_DIM, 0);
        snprintf(nm, sizeof(nm), "%s \xb7 %d %s", app.plname[0] ? app.plname : "Not saved yet", pl.n, pl.n == 1 ? "item" : "items");
        text(pad + DP(34) + textw("Currently loaded:", 1, 13), y + DP(1), nm, 1, 13, C_TEXT, W - 2 * pad - DP(40) - textw("Currently loaded:", 1, 13));
        y += DP(32);
    } else {
        box(pad, y, W - pad, y + DP(48), DP(14), C_SURF, 255);
        for (i = 0; i < 4; i++) {
            int x0 = pad + DP(4) + i * sw, on = seg_tab[i] == mtab;
            if (on) box(x0, y + DP(4), x0 + sw, y + DP(44), DP(10), C_SURF2, 255);
            text_c(x0 + DP(2), x0 + sw - DP(2), y + DP(24), segs[i], 1, 14, on ? C_TEXT : C_DIM);
            hit_add(x0, y, x0 + sw, y + DP(48), H_SEG, seg_tab[i], 0);
        }
        y += DP(58);
        {   /* the playlist loaded: where ticked rows go */
            char nm[160];
            snprintf(nm, sizeof(nm), "%s \xb7 %d", app.plname[0] ? app.plname : "Not saved", pl.n);
            icon(IC_LIST, pad + DP(12), y + DP(10), DP(16), C_ACC);
            text(pad + DP(28), y + DP(1), "Playlist:", 1, 13, C_DIM, 0);
            text(pad + DP(32) + textw("Playlist:", 1, 13), y + DP(1), nm, 1, 13, C_TEXT, W - 2 * pad - DP(110));
            icon(IC_CHEV, W - pad - DP(8), y + DP(10), DP(12), C_DIM);
            hit_add(pad, y - DP(6), W - pad, y + DP(26), H_PLLINE, 0, 0);
            y += DP(30);
        }
    }
    if (pods_mode && pod_view) {         /* back to the shows, and the show */
        box(pad, y, W - pad, y + DP(44), DP(12), C_SURF, 255);
        line(pad + DP(24), y + DP(16), pad + DP(18), y + DP(22), DP(2.5f), C_TEXT);
        line(pad + DP(18), y + DP(22), pad + DP(24), y + DP(28), DP(2.5f), C_TEXT);
        text(pad + DP(36), y + DP(12), pod_show, 1, 16, C_TEXT, W - 2 * pad - DP(90));
        {
            int st = pl_find(&pods, pod_feed) >= 0;
            icon(st ? IC_STAR : IC_STAR_O, W - pad - DP(24), y + DP(22), DP(22), C_STAR);
            hit_add(W - pad - DP(48), y, W - pad, y + DP(44), H_PODSTAR, 0, 0);
        }
        hit_add(pad, y, W - pad - DP(48), y + DP(44), H_PODBACK, 0, 0);
        y += DP(52);
        if (npod_eps && sel_mode) sel_bar(&y, "Episodes");
        else if (npod_eps) {     /* a search in the episodes, and the order */
            int x1, bw = textw("Oldest", 1, 13) + DP(40);
            const char *lab = app.ep_old ? "Oldest" : "Newest";
            button_box(W - pad - bw, y, W - pad, y + DP(40), DP(20), C_SURF2, C_ACC, 46);
            {   /* an arrow: down for newest first, up for oldest first */
                int ax = W - pad - bw + DP(16), ay = y + DP(20), d = app.ep_old ? -1 : 1;
                rgb_t ic = app.metal ? METAL_INK : C_TEXT;
                line(ax, ay - DP(7) * d, ax, ay + DP(7) * d, DP(2), ic);
                line(ax - DP(5), ay + DP(2) * d, ax, ay + DP(7) * d, DP(2), ic);
                line(ax + DP(5), ay + DP(2) * d, ax, ay + DP(7) * d, DP(2), ic);
            }
            text_c(W - pad - bw + DP(24), W - pad - DP(4), y + DP(20), lab, 1, 13, app.metal ? METAL_INK : C_TEXT);
            hit_add(W - pad - bw, y - DP(4), W - pad, y + DP(44), H_EPSORT, 0, 0);
            x1 = W - pad - bw - DP(8);
            box(pad, y, x1, y + DP(40), DP(12), C_SURF, 255);
            icon(IC_SEARCH, pad + DP(22), y + DP(20), DP(16), C_DIM);
            text(pad + DP(42), y + DP(11), ep_filter[0] ? ep_filter : "Search the episodes", 0, 15, ep_filter[0] ? C_TEXT : C_DIM, x1 - pad - DP(84));
            if (ep_filter[0]) {
                icon(IC_X, x1 - DP(22), y + DP(20), DP(14), C_DIM);
                hit_add(x1 - DP(44), y, x1, y + DP(40), H_EPSEARCH, 1, 0);
                hit_add(pad, y, x1 - DP(44), y + DP(40), H_EPSEARCH, 0, 0);
            } else hit_add(pad, y, x1, y + DP(40), H_EPSEARCH, 0, 0);
            y += DP(48);
        }
        if (pod_th || !npod_eps) msg = pod_msg;
    } else if (mtab == 1 && sel_mode) {
        sel_bar(&y, "Stations");
    } else if (mtab == 5 && sel_mode) {
        sel_bar(&y, "Songs");
    } else if (mtab == 2 && sel_mode) {
        sel_bar(&y, "Favourites");
    } else if (mtab != 2) {       /* the search box (and Select, for stations) */
        int sx1 = W - pad;
        int has = LIBT ? pick_filter[0] != 0 : mtab == 0 ? filter[0] != 0 : mtab == 1 ? (radio_what[0] && !radio_th) : (pod_what[0] && !pod_th);
        const char *shown = LIBT ? (pick_filter[0] ? pick_filter : "Search your music") :
                            mtab == 0 ? (filter[0] ? filter : "Search the playlist") :
                            mtab == 1 ? (has ? radio_what : "Search 40,000 stations") :
                            (has ? pod_what : "Search podcasts");
        box(pad, y, sx1, y + DP(44), DP(12), C_SURF, 255);
        icon(IC_SEARCH, pad + DP(22), y + DP(22), DP(18), C_DIM);
        text(pad + DP(42), y + DP(12), shown, 0, 16, has ? C_TEXT : C_DIM, sx1 - pad - DP(84));
        if (has) {
            icon(IC_X, sx1 - DP(22), y + DP(22), DP(16), C_DIM);
            hit_add(sx1 - DP(44), y, sx1, y + DP(44), H_SEARCH, 1, 0);
            hit_add(pad, y, sx1 - DP(44), y + DP(44), H_SEARCH, 0, 0);
        } else hit_add(pad, y, sx1, y + DP(44), H_SEARCH, 0, 0);
        y += DP(52);
        if (mtab == 1) {        /* which stations; how it's going; tiles or list */
            int g = app.rgenre >= 0 && app.rgenre < NRGENRES ? app.rgenre : 0, vx;
            char gn[64];
            if (rgenres[g].tag[0] == '@') snprintf(gn, sizeof(gn), "Near me (%s)", radio_cc);
            else aw_strlcpy(gn, rgenres[g].name, sizeof(gn));
            icon(IC_RADIO, pad + DP(10), y + DP(10), DP(15), C_ACC);
            text(pad + DP(24), y + DP(1), "Stations:", 1, 13, C_DIM, 0);
            vx = W - pad - view_switch(W - pad, y) - DP(10);
            {
                int gx = pad + DP(30) + textw("Stations:", 1, 13), gw = vx - gx - DP(18);
                int shown = textw(gn, 1, 13) < gw ? textw(gn, 1, 13) : gw;
                text(gx, y + DP(1), gn, 1, 13, C_ACC, gw);
                icon(IC_CHEV, gx + shown + DP(10), y + DP(10), DP(11), C_ACC);
            }
            hit_add(pad, y - DP(6), vx, y + DP(26), H_RGENRE, 0, 0);
            y += DP(30);
            if (radio_th) { text(pad + DP(24), y - DP(4), "Finding stations...", 0, 13, C_DIM, 0); y += DP(22); }
            if (!radio_th && !nstations) msg = radio_msg;
        }
        if (pods_mode && !pod_what[0]) {    /* discover: which chart; how it's going */
            char g[80];
            disc_fetch(0);
            snprintf(g, sizeof(g), "%s", genres[disc_genre_i].name);
            {   /* the chart's name (cut short before the switch); how it's going on a line of its own */
                int vx = W - pad - view_switch(W - pad, y) - DP(10);
                int gx = pad + DP(30) + textw("Top podcasts:", 1, 13), gw = vx - gx - DP(18), shown;
                icon(IC_STAR, pad + DP(10), y + DP(10), DP(15), C_STAR);
                text(pad + DP(24), y + DP(1), "Top podcasts:", 1, 13, C_DIM, 0);
                text(gx, y + DP(1), g, 1, 13, C_ACC, gw);
                shown = textw(g, 1, 13) < gw ? textw(g, 1, 13) : gw;
                icon(IC_CHEV, gx + shown + DP(10), y + DP(10), DP(11), C_ACC);
                hit_add(pad, y - DP(6), vx, y + DP(26), H_GENRE, 0, 0);
                y += DP(30);
                if (pod_th || (!ndisc && pod_msg[0])) {
                    text(pad + DP(24), y - DP(4), pod_th ? "Finding podcasts..." : "The directory didn't answer: tap to try again", 0, 13, C_DIM, W - 2 * pad - DP(24));
                    if (!pod_th) hit_add(pad, y - DP(8), W - pad, y + DP(18), H_DISCRETRY, 0, 0);
                    y += DP(22);
                }
            }
        } else if (pods_mode && !pod_view && npod_shows && !pod_th) {     /* search results: the count, and the switch */
            text(pad + DP(4), y, pod_msg, 0, 14, C_DIM, W - 2 * pad - DP(90));
            view_switch(W - pad, y);
            y += DP(30);
        } else if (pods_mode) {
            if (pod_th || (pod_what[0] && !npod_shows)) msg = pod_msg;
            else if (pod_what[0]) msg = pod_msg;
        }
    }
    if (msg && msg[0]) {
        text(pad + DP(4), y, msg, 0, 14, C_DIM, W - 2 * pad);
        y += DP(26);
    }
    ly0 = y;
    ly1 = bottom - (mini ? DP(74) : 0);
    sc = scroll[idx];
    {
        int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1, n = list_count(), row = 0;
        int more = !(pods_mode && !pod_view) && !picking;    /* shows open on a tap, picks tick: no ... */
        int tick = mtab == 5 || mtab == 1 || mtab == 2 || (pods_mode && pod_view);    /* a tick box first */
        int eps = pods_mode && pod_view;     /* episodes: the title over two lines, wide */
        int sh = tick && !eps ? DP(40) : 0;      /* the square and star after it */
        int tx = pad + DP(46) + sh, tw = W - pad - tx - (more ? DP(40) : DP(22)) - (eps || mtab == 0 ? DP(40) : 0);
        static const unsigned char tiles[5][3] = { {0x4C,0xD4,0xEA}, {0x55,0x78,0xEA}, {0x96,0x4E,0xE2}, {0xDC,0x4A,0xCC}, {0xFF,0x48,0x98} };
        R.cx0 = 0; R.cy0 = ly0; R.cx1 = W; R.cy1 = ly1;
        int grip = mtab == 0 && !filter[0] && !picking && pl.n > 1, mv = grip && mv_on, kk;
        int showtiles = ((pods_mode && !pod_view && !app.pod_list) || (mtab == 1 && !app.radio_list)) && !picking, tiles_h = 0;
        hit_add(0, ly0, W, ly1, H_SCROLL, idx, 1);
        if (mv) {   /* dragging a row: where it would go; the list scrolls at the edges */
            if (mv_fy < ly0 + DP(50) && scroll[idx] > 0) scroll[idx] -= DP(9);
            if (mv_fy > ly1 - DP(50) && scroll[idx] < scroll_max[idx]) scroll[idx] += DP(9);
            if (scroll[idx] < 0) scroll[idx] = 0;
            if (scroll[idx] > scroll_max[idx]) scroll[idx] = scroll_max[idx];
            sc = scroll[idx];
            mv_t = (mv_fy - mv_off + rowh / 2 - ly0 + sc) / rowh;
            if (mv_t < 0) mv_t = 0;
            if (mv_t > pl.n - 1) mv_t = pl.n - 1;
        }
        mv_ly0 = ly0; mv_rowh = rowh;
        if (showtiles) { tiles_h = draw_show_tiles(pad, ly0, ly1, sc, n); row = n; }
        for (kk = 0; kk < (showtiles ? 0 : n); kk++) {
            int ry, cur, hy0, hy1;
            char sub[200], mark[8];
            const char *nm;
            /* while dragging, the dragged row is drawn last (on top) */
            k = !mv ? kk : kk < mv_from ? kk : kk < n - 1 ? kk + 1 : mv_from;
            if (!filter_ok(k)) continue;
            ry = ly0 + row * rowh - sc;
            row++;
            if (mv) {
                int vi = k;
                if (k == mv_from) ry = mv_fy - mv_off;
                else {
                    if (mv_from < mv_t && k > mv_from && k <= mv_t) vi = k - 1;
                    else if (mv_t < mv_from && k >= mv_t && k < mv_from) vi = k + 1;
                    ry = ly0 + vi * rowh - sc;
                }
            }
            if (ry + rowh < ly0 || ry > ly1) continue;
            if (mv && k == mv_from) {   /* lifted */
                box(0, ry, W, ry + rowh, 0, mixc(C_BG, C_ACC, 55), 255);
                box(0, ry, W, ry + 1, 0, C_ACC, 255);
                box(0, ry + rowh - 1, W, ry + rowh, 0, C_ACC, 255);
            }
            hy0 = ry > ly0 ? ry : ly0;
            hy1 = ry + rowh < ly1 ? ry + rowh : ly1;
            cur = app.cur >= 0 && app.cur < pl.n && !strcmp(row_loc(k), pl.it[app.cur].loc);
            if (cur) box(0, ry, W, ry + rowh, 0, mixc(C_BG, C_ACC, 26), 255);
            /* a small coloured square, and the star under it: one tap and
               it's a favourite */
            if (picking || tick) {      /* a tick box: on, the row goes onto the playlist */
                int on = sel_mode && picked && k < picked_cap && picked[k], cy = ry + rowh / 2;
                if (on) {
                    box(pad + DP(4), cy - DP(14), pad + DP(32), cy + DP(14), DP(7), C_ACC, 255);
                    icon(IC_CHECK, pad + DP(18), cy, DP(18), C_ONACC);
                } else {
                    box(pad + DP(4), cy - DP(14), pad + DP(32), cy + DP(14), DP(7), C_DIM, 255);
                    box(pad + DP(6), cy - DP(12), pad + DP(30), cy + DP(12), DP(5), C_BG, 255);
                }
                if (!picking) hit_add(pad - DP(8), hy0, pad + DP(38), hy1, H_TICK, k, 0);
            }
            if (eps) {      /* the download button; the star on the right, over the ... */
                dl_button(W - pad - DP(54), ry + rowh / 2, pod_eps[k].url);
                icon(row_starred(k) ? IC_STAR : IC_STAR_O, W - pad - DP(14), ry + DP(22), DP(20), C_STAR);
                hit_add(W - pad - DP(40), hy0, W, ry + DP(40) > hy0 ? ry + DP(40) : hy0, H_ROWSTAR, k, 0);
            } else if (!picking || tick) {
            if (mtab == 0) sprintf(mark, "%d", k + 1);
            else strcpy(mark, mtab == 1 ? "R" : mtab == 3 ? (pod_view ? "\xbb" : "P") : "\xa4");
            box(pad + sh + DP(4), ry + DP(7), pad + sh + DP(32), ry + DP(29), DP(6), RGB(tiles[k % 5][0], tiles[k % 5][1], tiles[k % 5][2]), 255);
            text_c(pad + sh + DP(4), pad + sh + DP(32), ry + DP(18), mark, 1, k + 1 >= 100 && mtab == 0 ? 9 : 11, C_BG);
            icon(row_starred(k) ? IC_STAR : IC_STAR_O, pad + sh + DP(18), ry + DP(45), DP(20), C_STAR);
            hit_add(pad + (sh ? sh - DP(2) : -DP(8)), ry + DP(31) > hy0 ? ry + DP(31) : hy0, pad + sh + DP(44), hy1, H_ROWSTAR, k, 0);
            }
            nm = row_name(k);
            sub[0] = 0;
            if (mtab == 1) {
                if (stations[k].bitrate) sprintf(sub, "MP3 %d kbps%s%s", stations[k].bitrate, stations[k].country[0] ? " \xb7 " : "", stations[k].country);
                else aw_strlcpy(sub, stations[k].country, sizeof(sub));
            } else if (pods_mode && !pod_view) {
                aw_strlcpy(sub, !pod_listing_starred() ? pod_shows[k].author : k < pods.n ? "Your podcast" : disc_sub[dvis[k - pods.n]], sizeof(sub));
            } else if (pods_mode && (dl_local(pod_eps[k].url) || dl_queued(pod_eps[k].url) >= 0)) {
                int q = dl_queued(pod_eps[k].url);
                if (q == 0) snprintf(sub, sizeof(sub), "Downloading %d%%", dl_pct);
                else if (q > 0) aw_strlcpy(sub, "Waiting to download", sizeof(sub));
                else snprintf(sub, sizeof(sub), "Downloaded \xb7 %s", pod_eps[k].date);
            } else if (pods_mode && pod_eps[k].not_mp3 && !aac_available()) {
                snprintf(sub, sizeof(sub), "%s%sAAC, not MP3: can't play it yet", pod_eps[k].date, pod_eps[k].date[0] ? " \xb7 " : "");
            } else if (pods_mode) {
                const struct Episode *e = &pod_eps[k];
                if (e->secs >= 3600) snprintf(sub, sizeof(sub), "%s%s%ld h %02ld min", e->date, e->date[0] ? " \xb7 " : "", e->secs / 3600, e->secs / 60 % 60);
                else if (e->secs > 0) snprintf(sub, sizeof(sub), "%s%s%ld min", e->date, e->date[0] ? " \xb7 " : "", (e->secs + 30) / 60);
                else aw_strlcpy(sub, e->date, sizeof(sub));
            } else {
                const char *loc = row_loc(k);
                aw_strlcpy(sub, !aw_strnicmp(loc, "http", 4) ? "Stream" : !strncmp(loc, "content:", 8) ? "On this device" : "File", sizeof(sub));
            }
            {   /* "Artist - Title": the title on top, the artist under it */
                const char *dash = strstr(nm, " - ");
                char top[AW_STR];
                if (pods_mode && pod_view) aw_strlcpy(top, pod_eps[k].title, sizeof(top));
                else if (dash && mtab != 1 && !pods_mode) {
                    aw_strlcpy(top, dash + 3, sizeof(top));
                    aw_strlcpy(sub, nm, sizeof(sub));
                    if ((long)(dash - nm) < (long)sizeof(sub)) sub[dash - nm] = 0;
                } else aw_strlcpy(top, nm, sizeof(top));
                {   /* listened: Finished with a tick, or a green bar of how far */
                    const char *loc = row_loc(k);
                    struct Prog *pg = prog_find(loc);
                    int pm = prog_pm(loc);
                    int sy = DP(33);
                    if (rowh > DP(64)) sy = text2(tx, ry + DP(8), top, 1, 16, cur ? C_CUR : C_TEXT, tw, DP(21)) == 2 ? DP(54) : DP(33);
                    else text(tx, ry + DP(10), top, 1, 16, cur ? C_CUR : C_TEXT, tw);
                    if (pg && pg->fin) {
                        rgb_t g = RGB(0x4C, 0xD9, 0x7B);
                        icon(IC_CHECK, tx + DP(7), ry + sy + DP(8), DP(14), g);
                        text(tx + DP(18), ry + sy, "Finished", 1, 13, g, 0);
                        text(tx + DP(18) + textw("Finished", 1, 13) + DP(8), ry + sy, sub, 0, 13, C_DIM, tw - DP(26) - textw("Finished", 1, 13));
                    } else {
                        text(tx, ry + sy, sub, 0, 13, C_DIM, tw);
                        if (pm > 0) {
                            int bw = tw * 7 / 10, by = ry + sy + DP(20);
                            box(tx, by, tx + bw, by + DP(4), DP(2), mixc(C_BG, C_HI, 30), 255);
                            box(tx, by, tx + (bw * pm / 1000 > DP(4) ? bw * pm / 1000 : DP(4)), by + DP(4), DP(2), RGB(0x4C, 0xD9, 0x7B), 255);
                        }
                    }
                }
            }
            if (picking) {
                hit_add(pad - DP(8), hy0, W, hy1, H_ROW, k, 0);
            } else if (more) {
                icon(IC_DOTS, W - pad - DP(14), eps ? ry + DP(58) : ry + rowh / 2, DP(18), C_DIM);
                hit_add(W - pad - DP(40), eps && ry + DP(40) > hy0 ? ry + DP(40) : hy0, W, hy1, H_ROWMORE, k, 0);
                hit_add(pad + sh + DP(44), hy0, W - pad - DP(40), hy1, H_ROW, k, 0);
                if (!eps) hit_add(pad + (sh ? sh - DP(2) : -DP(8)), hy0, pad + sh + DP(44), ry + DP(31) > hy0 ? ry + DP(31) : hy0, H_ROW, k, 0);
            } else {
                icon(IC_CHEV, W - pad - DP(10), ry + rowh / 2, DP(14), C_DIM);
                hit_add(pad + DP(44), hy0, W, hy1, H_ROW, k, 0);
                hit_add(pad - DP(8), hy0, pad + DP(44), ry + DP(31) > hy0 ? ry + DP(31) : hy0, H_ROW, k, 0);
            }
            if (eps && !picking) hit_add(W - pad - DP(76), hy0, W - pad - DP(32), hy1, H_DLEP, k, 0);   /* over the row's tap */
            if (grip) {     /* the grip: hold and drag to move the row */
                int gx = W - pad - DP(52), gy = ry + rowh / 2, gl;
                for (gl = -1; gl <= 1; gl++) box(gx - DP(9), gy + gl * DP(6) - DP(1), gx + DP(9), gy + gl * DP(6) + DP(1), DP(1), mv && k == mv_from ? C_ACC : C_DIM, 255);
                hit_add(gx - DP(22), hy0, gx + DP(18), hy1, H_GRIP, k, 1);
            }
        }
        total = showtiles ? tiles_h : row * rowh;
        if (!row) {
            const char *e = mtab == 0 ? (filter[0] ? "Nothing in the playlist matches" : "The playlist is empty: press Add") :
                            mtab == 1 ? "" : LIBT ? (lib.n ? "No songs match" : "No music found on this device") :
                            mtab == 3 ? (pod_view && ep_filter[0] && npod_eps ? "No episodes match" : pod_view || pod_th || pod_what[0] ? "" : "Search for a podcast; star one to keep it here") :
                            "No favourites yet: tap a star";
            text_c(pad, W - pad, ly0 + DP(40), e, 0, 15, C_DIM);
        }
        R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
    }
    scroll_max[idx] = total > ly1 - ly0 ? total - (ly1 - ly0) : 0;
    if (mini) {
        const char *title, *artist;
        int my0 = bottom - DP(70), my1 = bottom - DP(6), px0 = inset_side + DP(8), px1 = W - inset_side - DP(8);
        char tm[40], e[16], d[16];
        now_texts(&title, &artist);
        box(px0, my0, px1, my1, DP(16), C_SURF2, 255);
        if (art_img) draw_art(px0 + DP(10), my0 + DP(10), DP(44), DP(8));
        else draw_vis(0, px0 + DP(10), my0 + DP(10), DP(44), DP(44));
        text_move(px0 + DP(64), my0 + DP(12), title, 1, 15, C_TEXT, px1 - px0 - DP(130));
        fmt_time(e, ps.elapsed_ms);
        if (ps.duration_ms && !ps.stream) { fmt_time(d, ps.duration_ms); snprintf(tm, sizeof(tm), "%s / %s", e, d); }
        else snprintf(tm, sizeof(tm), "%s", ps.state == PS_STOPPED ? "Stopped" : e);
        text(px0 + DP(64), my0 + DP(34), tm, 0, 13, (app.light ? C_DIM : RGB(0xB9, 0xB4, 0xD0)), px1 - px0 - DP(130));
        hit_add(px0, my0, px1 - DP(60), my1, H_MINI, 0, 0);
        button_disc(px1 - DP(34), (my0 + my1) / 2, DP(24), C_ACCF, C_ACC, 190);
        icon(is_playing() ? (ps.stream ? IC_STOP : IC_PAUSE) : IC_PLAY, px1 - DP(34) + (is_playing() ? 0 : DP(2)), (my0 + my1) / 2, DP(20), C_ONACC);
        hit_add(px1 - DP(60), my0, px1, my1, H_MINIPLAY, 0, 0);
    }
}

static void draw_visuals(void)
{
    int pad = DP(16) + inset_side, y = inset_top + DP(16), s, cardh = DP(92), sc = scroll[SCR_VIS];
    int ly0, ly1 = H - tabbar_h(), total;
    int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1;
    int cols = W > H ? 2 : 1, cw = (W - 2 * pad - (cols - 1) * DP(10)) / cols;
    header("Visualisers", &y, 0);
    {
        int bw = textw("Done", 1, 15) + DP(32), bx1 = W - DP(16) - inset_side;
        button_box(bx1 - bw, inset_top + DP(14), bx1, inset_top + DP(58), DP(22), C_ACCF, C_ACC, 190);
        text_c(bx1 - bw, bx1, inset_top + DP(36), "Done", 1, 15, C_ONACC);
        hit_add(bx1 - bw, inset_top + DP(10), bx1, inset_top + DP(62), H_VISDONE, 0, 0);
    }
    text(DP(20) + inset_side, y - DP(14), "Tap one to use it. Swipe the player's picture to go through them.", 0, 13, C_DIM, W - 2 * pad);
    y += DP(14);
    ly0 = y;
    R.cx0 = 0; R.cy0 = ly0; R.cx1 = W; R.cy1 = ly1;
    hit_add(0, ly0, W, ly1, H_SCROLL, SCR_VIS, 1);
    for (s = 0; s < NSTYLES; s++) {
        int cx = pad + (s % cols) * (cw + DP(10)), cy = ly0 + (s / cols) * (cardh + DP(10)) - sc, on = s == app.mode;
        if (cy + cardh < ly0 || cy > ly1) continue;
        box(cx, cy, cx + cw, cy + cardh, DP(16), on ? C_ACC : C_LINE, 255);
        box(cx + (on ? DP(2) : 1), cy + (on ? DP(2) : 1), cx + cw - (on ? DP(2) : 1), cy + cardh - (on ? DP(2) : 1), DP(15), on ? C_SURF2 : C_SURF, 255);
        box(cx + DP(10), cy + DP(10), cx + DP(10) + DP(140), cy + cardh - DP(10), DP(10), mixc(C_BG, 0, 60), 255);
        draw_vis(s, cx + DP(14), cy + DP(14), DP(132), cardh - DP(28));
        text(cx + DP(162), cy + DP(22), style_name(s), 1, 16, C_TEXT, cw - DP(206));
        disc(cx + cw - DP(22), cy + cardh / 2, DP(11), on ? C_ACC : C_LINE, 255);
        if (!on) disc(cx + cw - DP(22), cy + cardh / 2, DP(9), C_SURF, 255);
        hit_add(cx, cy > ly0 ? cy : ly0, cx + cw, cy + cardh < ly1 ? cy + cardh : ly1, H_VISCARD, s, 0);
    }
    R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
    total = (NSTYLES + cols - 1) / cols * (cardh + DP(10));
    scroll_max[SCR_VIS] = total > ly1 - ly0 ? total - (ly1 - ly0) : 0;
}

static void toggle_row(int x0, int x1, int y, const char *label, int on, int arg, int last)
{
    int sw = DP(52), sh = DP(30), sx = x1 - sw, sy = y + (DP(50) - sh) / 2;
    text(x0, y + DP(15), label, 0, 16, C_TEXT, x1 - x0 - sw - DP(10));
    box(sx, sy, sx + sw, sy + sh, sh / 2, on ? C_ACC : C_SURF2, 255);
    button_disc(on ? sx + sw - sh / 2 : sx + sh / 2, sy + sh / 2, sh / 2 - DP(3), 0xFFFFFF, C_ACC, 0);
    if (!last) box(x0, y + DP(50) - 1, x1, y + DP(50), 0, C_LINE, 255);
    hit_add(x0, y, x1, y + DP(50), H_TOGGLE, arg, 0);
}

static void draw_settings(void)
{
    int pad = DP(16) + inset_side, y0 = inset_top + DP(16), y, i, sc = scroll[SCR_SETTINGS];
    int ly0, ly1 = H - tabbar_h(), x0 = pad, x1 = W - pad, in = DP(14);
    int ox0 = R.cx0, oy0 = R.cy0, ox1 = R.cx1, oy1 = R.cy1;
    header("Settings", &y0, 0);
    ly0 = y0;
    R.cx0 = 0; R.cy0 = ly0; R.cx1 = W; R.cy1 = ly1;
    hit_add(0, ly0, W, ly1, H_SCROLL, SCR_SETTINGS, 1);
    y = ly0 - sc;

    /* light (daytime) or dark */
    box(x0, y, x1, y + DP(60), DP(16), C_SURF, 255);
    text(x0 + in, y + DP(20), "Appearance", 0, 16, C_TEXT, 0);
    {
        static const char *const m[2] = { "Dark", "Light" };
        int bw = DP(84), k;
        for (k = 0; k < 2; k++) {
            int bx1 = x1 - in - (1 - k) * (bw + DP(6)), bx0 = bx1 - bw, on = app.light == k;
            box(bx0, y + DP(12), bx1, y + DP(48), DP(18), on ? C_ACCF : C_SURF2, 255);
            text_c(bx0, bx1, y + DP(30), m[k], 1, 14, !on ? C_TEXT :
                   ((C_ACCF >> 16 & 255) * 3 + (C_ACCF >> 8 & 255) * 6 + (C_ACCF & 255)) / 10 < 120 ? 0xFFFFFF : C_ONACC);
            hit_add(bx0, y + DP(6), bx1, y + DP(54), H_LIGHT, k, 0);
        }
    }
    y += DP(72);

    /* colours */
    {   /* (four to a row) */
        int rows = (NTHEMES + 3) / 4;
        box(x0, y, x1, y + DP(38) + rows * DP(80), DP(16), C_SURF, 255);
    }
    text(x0 + in, y + DP(14), "COLOURS", 1, 12, C_DIM, 0);
    {
        int sw = (x1 - x0 - 2 * in - 3 * DP(8)) / 4;
        for (i = 0; i < NTHEMES; i++) {
            int sx = x0 + in + (i % 4) * (sw + DP(8)), sy = y + DP(38) + (i / 4) * DP(80), k;
            if (i == app.theme) box(sx - DP(3), sy - DP(3), sx + sw + DP(3), sy + DP(47), DP(14), C_TEXT, 255);
            for (k = 0; k < 5; k++) {       /* the theme's five colours as a strip */
                int a = sx + k * sw / 5, b = sx + (k + 1) * sw / 5;
                rg_rect(&R, a, sy, b - 1, sy + DP(44) - 1, trgb(themes[i].grad[k]), 255);
            }
            text_c(sx, sx + sw, sy + DP(60), themes[i].name, 1, 12, i == app.theme ? C_TEXT : C_DIM);
            hit_add(sx, sy, sx + sw, sy + DP(70), H_THEME, i, 0);
        }
    }
    y += DP(38) + (NTHEMES + 3) / 4 * DP(80) + DP(12);

    /* equaliser */
    {
        int eh = DP(218), cx, cy, bw;
        box(x0, y, x1, y + eh, DP(16), C_SURF, 255);
        text(x0 + in, y + DP(16), "EQUALISER", 1, 12, C_DIM, 0);
        {
            int sw = DP(52), sh = DP(30), sx = x1 - in - sw, sy = y + DP(8);
            box(sx, sy, sx + sw, sy + sh, sh / 2, app.eq_on ? C_ACC : C_SURF2, 255);
            disc(app.eq_on ? sx + sw - sh / 2 : sx + sh / 2, sy + sh / 2, sh / 2 - DP(3), 0xFFFFFF, 255);
            hit_add(sx - DP(10), y, x1, y + DP(46), H_EQON, 0, 0);
        }
        cx = x0 + in; cy = y + DP(50);
        for (i = 0; i < NEQ; i++) {
            int w = textw(eq_name[i], 1, 13) + DP(24);
            if (cx + w > x1 - in) { cx = x0 + in; cy += DP(40); }
            box(cx, cy, cx + w, cy + DP(34), DP(17), i == app.eq_p && app.eq_on ? C_ACC2 : C_SURF2, 255);
            text_c(cx, cx + w, cy + DP(17), eq_name[i], 1, 13, i == app.eq_p && app.eq_on ? (app.light ? 0xFFFFFF : RGB(6, 32, 42)) : C_TEXT);
            hit_add(cx, cy, cx + w, cy + DP(34), H_EQP, i, 0);
            cx += w + DP(6);
        }
        cy += DP(48);
        bw = (x1 - x0 - 2 * in) / 10;
        for (i = 0; i < 10; i++) {
            static const char *const f[10] = { "31", "62", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
            int bx = x0 + in + i * bw + bw / 2, t0 = cy, t1 = cy + DP(70), ky = t0 + (t1 - t0) * (12 - app.eq_band[i]) / 24;
            box(bx - DP(3), t0, bx + DP(3), t1, DP(3), C_SURF2, 255);
            box(bx - DP(10), ky - DP(6), bx + DP(10), ky + DP(6), DP(6), app.eq_on ? C_ACC2 : C_DIM, 255);
            text_c(bx - bw / 2, bx + bw / 2, t1 + DP(12), f[i], 0, 11, C_DIM);
            hit_add(bx - bw / 2, t0 - DP(10), bx + bw / 2, t1 + DP(10), H_EQBAND, i, 1);
        }
        eh = cy + DP(100) - y;
        y += eh + DP(12);
    }

    /* switches */
    box(x0, y, x1, y + 6 * DP(50) + DP(8), DP(16), C_SURF, 255);
    toggle_row(x0 + in, x1 - in, y + DP(4), "Brushed metal buttons", app.metal, 4, 0);
    toggle_row(x0 + in, x1 - in, y + DP(54), "Look up cover art online", app.art_online, 5, 0);
    toggle_row(x0 + in, x1 - in, y + DP(104), "Shuffle", app.shuffle, 0, 0);
    toggle_row(x0 + in, x1 - in, y + DP(154), "Repeat the playlist", app.repeat, 1, 0);
    toggle_row(x0 + in, x1 - in, y + DP(204), "Move long titles", app.title_move, 2, 0);
    toggle_row(x0 + in, x1 - in, y + DP(254), "Keep the screen on", app.keep_on, 3, 1);
    y += 6 * DP(50) + DP(20);

    /* more */
    box(x0, y, x1, y + 5 * DP(50) + DP(18), DP(16), C_SURF, 255);
    text(x0 + in, y + DP(19), "Visualisers", 0, 16, C_TEXT, 0);
    text(x1 - in - DP(16) - textw(style_name(app.mode), 0, 15), y + DP(20), style_name(app.mode), 0, 15, C_DIM, 0);
    icon(IC_CHEV, x1 - in - DP(6), y + DP(29), DP(14), C_DIM);
    box(x0 + in, y + DP(54) - 1, x1 - in, y + DP(54), 0, C_LINE, 255);
    hit_add(x0, y, x1, y + DP(54), H_VISROW, 0, 0);
    y += DP(54);
    {   /* the pictures' timing: a nudge on top of what the phone reports */
        char v[48];
        int bw = DP(44), k;
        if (!app.vis_ofs) aw_strlcpy(v, "In time", sizeof(v));
        else snprintf(v, sizeof(v), "%d ms %s", app.vis_ofs < 0 ? -app.vis_ofs : app.vis_ofs, app.vis_ofs < 0 ? "earlier" : "later");
        text(x0 + in, y + DP(6), "Visualiser timing", 0, 16, C_TEXT, 0);
        text(x0 + in, y + DP(28), v, 0, 13, C_DIM, 0);
        for (k = 0; k < 2; k++) {       /* - earlier, + later */
            int bx1 = x1 - in - (1 - k) * (bw + DP(8)), bx0 = bx1 - bw;
            button_box(bx0, y + DP(8), bx1, y + DP(44), DP(18), C_SURF2, C_ACC, 46);
            if (k) text_c(bx0, bx1, y + DP(26), "+", 1, 20, app.metal ? METAL_INK : C_TEXT);
            if (!k) box(bx0 + bw / 2 - DP(7), y + DP(25), bx0 + bw / 2 + DP(7), y + DP(28), DP(1), app.metal ? METAL_INK : C_TEXT, 255);
            hit_add(bx0, y + DP(2), bx1, y + DP(50), H_VISOFS, k ? 20 : -20, 0);
        }
        box(x0 + in, y + DP(54) - 1, x1 - in, y + DP(54), 0, C_LINE, 255);
        y += DP(54);
    }
    {
        char skn[96];
        long l = (long)strlen(app.skin);
        aw_utf8_to_latin1(skn, (const unsigned char *)app.skin, l, sizeof(skn));
        if (l > 4 && skn[strlen(skn) - 4] == '.') skn[strlen(skn) - 4] = 0;
        if (!skn[0]) strcpy(skn, "None");
        text(x0 + in, y + DP(19), "Winamp skin", 0, 16, C_TEXT, 0);
        text(x1 - in - DP(16) - textw(skn, 0, 15), y + DP(20), skn, 0, 15, C_DIM, 0);
        icon(IC_CHEV, x1 - in - DP(6), y + DP(29), DP(14), C_DIM);
        box(x0 + in, y + DP(54) - 1, x1 - in, y + DP(54), 0, C_LINE, 255);
        hit_add(x0, y, x1, y + DP(54), H_SKINROW, 0, 0);
        text(x0 + in, y + DP(69), "Open a stream address", 0, 16, C_TEXT, 0);
        icon(IC_CHEV, x1 - in - DP(6), y + DP(79), DP(14), C_DIM);
        box(x0 + in, y + DP(104) - 1, x1 - in, y + DP(104), 0, C_LINE, 255);
        hit_add(x0, y + DP(54), x1, y + DP(104), H_URLROW, 0, 0);
        text(x0 + in, y + DP(119), "About AmiWave", 0, 16, C_TEXT, 0);
        text(x1 - in - DP(16) - textw(AW_VERSION, 0, 15), y + DP(120), AW_VERSION, 0, 15, C_DIM, 0);
        icon(IC_CHEV, x1 - in - DP(6), y + DP(129), DP(14), C_DIM);
        hit_add(x0, y + DP(104), x1, y + DP(158), H_ABOUTROW, 0, 0);
    }
    y += 3 * DP(50) + DP(20);
    R.cx0 = ox0; R.cy0 = oy0; R.cx1 = ox1; R.cy1 = oy1;
    scroll_max[SCR_SETTINGS] = y + sc - ly0 > ly1 - ly0 ? y + sc - ly0 - (ly1 - ly0) : 0;
}

/* a short message over the tab bar, for a few seconds */
static void draw_toast(void)
{
    const char *s = NULL;
    if (note[0] && tick < note_until) s = note;
    else if (skin_mode && sk_note[0] && tick < sk_note_until) s = sk_note;
    if (!s) return;
    {
        int w = textw(s, 1, 14) + DP(32), y1 = H - tabbar_h() - DP(12);
        if (w > W - DP(32)) w = W - DP(32);
        box((W - w) / 2, y1 - DP(40), (W + w) / 2, y1, DP(20), mixc(C_SURF2, C_HI, 30), 245);
        text_c((W - w) / 2 + DP(12), (W + w) / 2 - DP(12), y1 - DP(20), s, 1, 14, C_TEXT);
    }
}

static void draw_text_entry(void)
{
    int x0 = DP(12) + inset_side, x1 = W - DP(12) - inset_side, y0 = inset_top + DP(24), h = DP(176), bw;
    char shown[600];
    box(0, 0, W, H, 0, 0, 150);
    box(x0, y0, x1, y0 + h, DP(18), C_SURF, 255);
    text(x0 + DP(16), y0 + DP(16), te_prompt, 1, 15, (app.light ? C_TEXT : RGB(0xC9, 0xC6, 0xDA)), x1 - x0 - DP(32));
    box(x0 + DP(12), y0 + DP(48), x1 - DP(12), y0 + DP(100), DP(10), C_SURF2, 255);
    aw_utf8_to_latin1(shown, (unsigned char *)te_text, (long)strlen(te_text), sizeof(shown) - 2);
    strcat(shown, (tick / 12) % 2 ? "_" : " ");
    {
        const char *t = shown;
        while (textw(t, 0, 17) > x1 - x0 - DP(48) && *t) t++;
        text(x0 + DP(24), y0 + DP(63), t, 0, 17, C_TEXT, x1 - x0 - DP(48));
    }
    bw = (x1 - x0 - DP(36)) / 2;
    box(x0 + DP(12), y0 + DP(116), x0 + DP(12) + bw, y0 + DP(160), DP(22), C_SURF2, 255);
    text_c(x0 + DP(12), x0 + DP(12) + bw, y0 + DP(138), "Cancel", 1, 15, C_TEXT);
    hit_add(x0 + DP(12), y0 + DP(116), x0 + DP(12) + bw, y0 + DP(160), H_TE_CANCEL, 0, 0);
    box(x1 - DP(12) - bw, y0 + DP(116), x1 - DP(12), y0 + DP(160), DP(22), C_ACCF, 255);
    text_c(x1 - DP(12) - bw, x1 - DP(12), y0 + DP(138), "OK", 1, 15, C_ONACC);
    hit_add(x1 - DP(12) - bw, y0 + DP(116), x1 - DP(12), y0 + DP(160), H_TE_OK, 0, 0);
    {   /* the recent searches of this kind, to tap */
        int k = recent_kind(te_kind), n = 0, i, ry = y0 + h + DP(10);
        if (k >= 0) for (i = 0; i < NRECENT; i++) if (recent[k][i][0]) n++;
        if (n) {
            int rh = DP(46), bottom = ry + DP(40) + n * rh;
            if (bottom > H - DP(8)) n = (H - DP(8) - ry - DP(40)) / rh;
            if (n > 0) {
                box(x0, ry, x1, ry + DP(40) + n * rh + DP(6), DP(18), C_SURF, 255);
                text(x0 + DP(16), ry + DP(12), "Recent searches", 1, 13, C_DIM, 0);
                text(x1 - DP(16) - textw("Clear", 1, 13), ry + DP(12), "Clear", 1, 13, C_ACC, 0);
                hit_add(x1 - DP(80), ry, x1, ry + DP(40), H_RECENT_CLEAR, k, 0);
                for (i = 0; i < n; i++) {
                    int yy = ry + DP(40) + i * rh;
                    if (i) box(x0 + DP(16), yy, x1 - DP(16), yy + 1, 0, C_LINE, 255);
                    icon(IC_SEARCH, x0 + DP(28), yy + rh / 2, DP(16), C_DIM);
                    text(x0 + DP(48), yy + DP(13), recent[k][i], 0, 16, C_TEXT, x1 - x0 - DP(64));
                    hit_add(x0, yy, x1, yy + rh, H_RECENT, i, 0);
                }
            }
        }
    }
    {
        SDL_Rect r;
        r.x = (int)(x0 / px_scale); r.y = (int)(y0 / px_scale); r.w = (int)((x1 - x0) / px_scale); r.h = (int)(h / px_scale);
        SDL_SetTextInputRect(&r);
    }
}

/* ---- touch ------------------------------------------------------------------------ */

static struct Hit down_hit;
static int down_valid, down_x, down_y, dragging, drag_idx, drag_start_scroll, vel;
static unsigned long down_t, last_move_t;
static int last_move_y, fling;

static int pm_in(int x, int x0, int x1)
{
    long pm = (long)(x - x0) * 1000 / (x1 - x0 > 0 ? x1 - x0 : 1);
    return pm < 0 ? 0 : pm > 1000 ? 1000 : (int)pm;
}

static void eq_band_at(int band, int y, const struct Hit *h)
{
    int t0 = h->y0 + DP(10), t1 = h->y1 - DP(10);
    int v = 12 - (int)((long)(y - t0) * 24 / (t1 - t0 > 0 ? t1 - t0 : 1));
    if (v < -12) v = -12;
    if (v > 12) v = 12;
    if (app.eq_band[band] != v) { app.eq_band[band] = (signed char)v; app.eq_on = 1; eq_send(); }
}

static void set_style(int s)
{
    char t[96];
    app.mode = (s % NSTYLES + NSTYLES) % NSTYLES;
    if (app.mode == W_INTERVAL) wk.int_start = wk.elapsed;     /* the rounds start now */
    snprintf(t, sizeof(t), "%s", style_name(app.mode));
    set_note(t);
}

/* the picture's next look: the cover, then each visualiser, then (past
   the last, or before the first) the cover again when there is one */
static void vis_step(int dir)
{
    static int seen;        /* visualisers shown since the cover */
    if (art_img && app.show_art) { app.show_art = 0; seen = 1; set_style(app.mode); return; }
    if (art_img && seen >= NSTYLES) {     /* all of them once: the cover again */
        app.show_art = 1;
        app.mode = (app.mode + dir + NSTYLES) % NSTYLES;    /* (the next round starts there) */
        set_note("The cover");
        return;
    }
    seen++;
    set_style(app.mode + dir);
}

#ifdef __ANDROID__
/* Android's notification and lock screen: what's on, when it changes; and
   their buttons (and headphones', a car's) back here */
static void media_sync(void)
{
    static char last_t[AW_STR], last_a[AW_STR];
    static int last_state = -1;
    static long last_dur = -1, last_pos;
    static unsigned long last_t_ms;
    static const uint32_t *last_art = (const uint32_t *)1;
    const char *title, *artist;
    int state = ps.state == PS_PLAYING ? 1 : ps.state == PS_PAUSED ? 2 :
                ps.state == PS_CONNECTING || ps.state == PS_BUFFERING ? 3 : ps.state == PS_STOPPED ? 0 : 2;
    long dur = ps.stream ? 0 : (long)ps.duration_ms, pos = (long)ps.elapsed_ms, expect;
    long long c;
    unsigned long now = SDL_GetTicks();
    if (app.cur < 0 && state != 0) state = 0;
    {   /* between two songs (a moment stopped): keep the notification as it is */
        static unsigned long stopped_at;
        if (state == 0 && last_state > 0) {
            if (!stopped_at) stopped_at = now | 1;
            if (now - stopped_at < 3000) state = last_state == 1 ? 3 : last_state;
        } else stopped_at = 0;
    }
    now_texts(&title, &artist);
    expect = last_pos + (last_state == 1 ? (long)(now - last_t_ms) : 0);
    if (art_img != last_art) {      /* the cover first, so the update shows it */
        last_art = art_img;
        aw_android_media_art(art_img, ART_SIZE);
    }
    if (state != last_state || dur != last_dur || strcmp(title, last_t) || strcmp(artist, last_a) ||
        (dur > 0 && labs(pos - expect) > 3000)) {
        aw_strlcpy(last_t, title, sizeof(last_t));
        aw_strlcpy(last_a, artist, sizeof(last_a));
        last_state = state;
        last_dur = dur;
        aw_android_media_update(title, artist, state, dur, pos);
        last_pos = pos;
        last_t_ms = now;
    } else if (state == 1 && now - last_t_ms > 10000) { last_pos = pos; last_t_ms = now; }
    while ((c = aw_android_media_poll()) != 0) {
        int cmd = (int)(c & 255);
        long arg = (long)(c >> 8);
        if (cmd == 1 && !is_playing()) play_pause();        /* play */
        else if (cmd == 2 && is_playing()) play_pause();    /* pause */
        else if (cmd == 7) play_pause();
        else if (cmd == 3) next_track(1);
        else if (cmd == 4) next_track(-1);
        else if (cmd == 5) { if (is_playing()) play_pause(); }      /* swiped away / stop: a pause */
        else if (cmd == 6 && ps.seekable && ps.duration_ms) player_seek_ms(arg, ps.duration_ms);
    }
}
#endif

static void tap(const struct Hit *h, int x, int y)
{
    switch (h->id) {
    case H_TAB:
        sel_end();
        if (h->arg == 0) screen = SCR_PLAYER;
        else if (h->arg == 1) { screen = SCR_MUSIC; if (mtab < 2 || mtab == 4) { mtab = 5; device_scan(); } }
        else if (h->arg == 2) { screen = SCR_MUSIC; mtab = 1; if (!nstations && !radio_th) radio_search(""); }
        else if (h->arg == 3) { screen = SCR_MUSIC; mtab = 0; }
        else screen = SCR_SETTINGS;
        break;
    case H_PLAY: play_pause(); break;
    case H_PREV: next_track(-1); break;
    case H_NEXT: next_track(1); break;
    case H_SHUF: app.shuffle = !app.shuffle; set_note(app.shuffle ? "Shuffle on" : "Shuffle off"); break;
    case H_REP: app.repeat = !app.repeat; set_note(app.repeat ? "Repeat on" : "Repeat off"); break;
    case H_FAV: toggle_fav(); break;
    case H_VIS: vis_step(1); break;
    case H_ARTTOG: app.show_art = !app.show_art; break;
    case H_CTXEP: episode_play(h->arg); break;
    case H_PLROW: play_index(h->arg); break;
    case H_GENRE: sheet_open(SH_GENRE, 0); break;
    case H_PODVIEW: {
        int *v = mtab == 1 ? &app.radio_list : &app.pod_list;
        if (*v != h->arg) { *v = h->arg; scroll[mtab == 1 ? MS(1) : MS(3)] = 0; prefs_save(); }
        break;
    }
    case H_RGENRE: sheet_open(SH_RGENRE, 0); break;
    case H_SPSTAR: {    /* a star in the player's list: the favourites */
        int src = h->arg / 10000, i = h->arg % 10000;
        char u[1024], n[AW_STR];
        if (i >= sp_n(src)) break;
        aw_strlcpy(u, sp_url(src, i), sizeof(u));
        if (src) aw_strlcpy(n, pl.it[i].name, sizeof(n));
        else snprintf(n, sizeof(n), "%s - %s", ctx_show, ctx_eps[i].title);
        fav_star(u, n);
        break;
    }
    case H_DISCRETRY: disc_fetch(1); break;
    case H_DLEP:
        if (h->arg < npod_eps) {
            char n[AW_STR];
            snprintf(n, sizeof(n), "%s - %s", pod_show, pod_eps[h->arg].title);
            dl_tap(pod_eps[h->arg].url, n, pod_eps[h->arg].not_mp3);
        }
        break;
    case H_DLSP: {
        int src = h->arg / 10000, i = h->arg % 10000;
        if (i >= sp_n(src)) break;
        if (src) {      /* AAC by its name (the feed said so when it was added) */
            const char *u = pl.it[i].loc, *q = strchr(u, '?');
            long l = q ? (long)(q - u) : (long)strlen(u);
            dl_tap(u, pl.it[i].name, l > 4 && (!aw_strnicmp(u + l - 4, ".m4a", 4) || !aw_strnicmp(u + l - 4, ".aac", 4)));
        }
        else {
            char n[AW_STR];
            snprintf(n, sizeof(n), "%s - %s", ctx_show, ctx_eps[i].title);
            dl_tap(ctx_eps[i].url, n, ctx_eps[i].not_mp3);
        }
        break;
    }
    case H_EPSORT:      /* newest first <-> oldest first */
        app.ep_old = !app.ep_old;
        sel_end();
        eps_sort(pod_eps, npod_eps);
        scroll[MS(4)] = 0;
        if (nctx && !strcmp(ctx_show, pod_show)) episode_ctx_set();    /* next and back follow it */
        set_note(app.ep_old ? "Oldest episodes first" : "Newest episodes first");
        prefs_save();
        break;
    case H_SKIPB: player_seek_ms((long)ps.elapsed_ms - 15000, ps.duration_ms); break;
    case H_SKIPF: player_seek_ms((long)ps.elapsed_ms + 15000, ps.duration_ms); break;
    case H_SEG:
        sel_end();
        if (mtab == 3 && h->arg == 3 && pod_view) pod_view = 0;     /* tapped again: back to the shows */
        mtab = h->arg;
        if (mtab == 1 && !nstations && !radio_th) radio_search("");
        if (mtab == 5) device_scan();
        break;
    case H_ADD:
        if (mtab == 0) sheet_open(SH_ADD, 0);
        else if (mtab == 1) text_entry(TE_SEARCH, "Search the radio stations");
        else if (mtab == 3) text_entry(TE_PODCAST, "Search podcasts");
        break;
    case H_SEARCH:
        if (h->arg == 1) {
            if (LIBT) pick_filter[0] = 0;
            else if (mtab == 0) filter[0] = 0;
            else if (mtab == 3) pod_search("");
            else { radio_what[0] = 0; radio_search(""); }
        } else if (mtab == 3) text_entry(TE_PODCAST, "Search podcasts");
        else if (LIBT) text_entry(TE_PICKFILTER, "Search your music");
        else text_entry(mtab == 0 ? TE_FILTER : TE_SEARCH, mtab == 0 ? "Search the playlist" : "Search the radio stations");
        break;
    case H_ROWSTAR: if (sel_mode) pick_toggle(h->arg); else row_star(h->arg); break;
    case H_PICKACT:
        if (h->arg == 0) { if (npicked && sel_collect()) sheet_open(SH_ADDTO, 0); else set_note("Tick what to add first"); }
        else if (h->arg == 1) pick_all(1);
        else if (h->arg == 2) pick_all(0);
        else { sel_end(); if (mtab == 4) mtab = 0; }
        break;
    case H_SELECT:
        sel_reset(list_count());
        sel_mode = 1;
        break;
    case H_TICK:        /* a row's tick box: starts ticking, the last one off ends it */
        if (!sel_mode) { sel_reset(list_count()); sel_mode = 1; }
        pick_toggle(h->arg);
        if (!npicked && mtab != 4) sel_end();
        break;
    case H_PLLINE: sel_end(); mtab = 0; break;
    case H_PODBACK: pod_view = 0; sel_end(); break;
    case H_PLACT:
        if (h->arg == 0) {
            text_entry(TE_PLSAVE, "Save the playlist as");
            aw_latin1_to_utf8(te_text, app.plname, sizeof(te_text));
        } else if (h->arg == 1) sheet_open(SH_PLLOAD, 0);
        else sheet_open(SH_ADD, 1);
        break;
    case H_VISROW: screen = SCR_VIS; break;
    case H_VISDONE: screen = SCR_SETTINGS; break;
    case H_EPSEARCH:
        if (h->arg == 1) { ep_filter[0] = 0; scroll[MS(4)] = 0; }
        else text_entry(TE_EPFILTER, "Search the episodes");
        break;
    case H_PODSTAR: pod_star(pod_feed, pod_show); break;
    case H_ROW: if (sel_mode) pick_toggle(h->arg); else list_play(h->arg); break;
    case H_ROWMORE: sheet_open(SH_ROW, h->arg); break;
    case H_MINI: screen = SCR_PLAYER; break;
    case H_MINIPLAY: play_pause(); break;
    case H_VISCARD: set_style(h->arg); break;
    case H_THEME: app.theme = h->arg; set_colours(); break;
    case H_LIGHT: app.light = h->arg; set_colours(); prefs_save(); break;
    case H_VISOFS:      /* +: the pictures later, -: earlier */
        app.vis_ofs += h->arg;
        if (app.vis_ofs > 500) app.vis_ofs = 500;
        if (app.vis_ofs < -300) app.vis_ofs = -300;
        prefs_save();
        break;
    case H_EQON: app.eq_on = !app.eq_on; eq_send(); break;
    case H_EQP:
        app.eq_p = h->arg;
        memcpy(app.eq_band, eq_preset[app.eq_p], 10);
        app.eq_pre = 0;
        app.eq_on = 1;
        eq_send();
        break;
    case H_TOGGLE:
        if (h->arg == 0) app.shuffle = !app.shuffle;
        else if (h->arg == 1) app.repeat = !app.repeat;
        else if (h->arg == 2) app.title_move = !app.title_move;
        else if (h->arg == 3) { app.keep_on = !app.keep_on; if (app.keep_on) SDL_DisableScreenSaver(); else SDL_EnableScreenSaver(); }
        else if (h->arg == 4) app.metal = !app.metal;
        else { app.art_online = !app.art_online; art_asked[0] = 0; }
        break;
    case H_SKINROW: sheet_open(SH_SKIN, 0); break;
    case H_URLROW: text_entry(TE_URL, "Stream address (http:// or https://)"); break;
    case H_ABOUTROW: sheet_open(SH_ABOUT, 0); break;
    case H_SNDCHECK: {
        static char rep[2400];
        player_sound_report(rep, sizeof(rep));
        SDL_SetClipboardText(rep);
        set_note("The sound check is copied: paste it in a message");
        break;
    }
    case H_SHEETROW: sheet_act(sitems[h->arg].act); break;
    case H_SHEETBG: sheet = SH_NONE; break;
    case H_TE_OK: text_done(1); break;
    case H_RECENT: {
        int k = recent_kind(te_kind);
        if (k >= 0 && recent[k][h->arg][0]) {
            aw_latin1_to_utf8(te_text, recent[k][h->arg], sizeof(te_text));
            text_done(1);
        }
        break;
    }
    case H_RECENT_CLEAR:
        memset(recent[h->arg], 0, sizeof(recent[0]));
        recent_save();
        break;
    case H_TE_CANCEL: text_done(0); break;
    case H_SKIN: {
        int sx, sy;
        to_skin(x, y, &sx, &sy);
        skin_up(sx, sy);
        break;
    }
    }
}

static void pointer_down(int x, int y)
{
    const struct Hit *h = hit_at(x, y);
    down_valid = h != NULL;
    if (h) down_hit = *h;
    down_x = x; down_y = y; down_t = SDL_GetTicks();
    dragging = 0;
    fling = 0;
    vel = 0;
    last_move_y = y; last_move_t = down_t;
    if (!h) return;
    if (h->id == H_GRIP) {      /* pick the row up */
        mv_on = 1; mv_from = mv_t = h->arg; mv_fy = y;
        mv_off = y - (mv_ly0 + h->arg * mv_rowh - scroll[MS(0)]);
        return;
    }
    if (h->id == H_SEEK && seek_pos() >= 0 && ps.seekable) { seeking = 1; seek_pm = pm_in(x, h->x0 + DP(12), h->x1 - DP(12)); }
    else if (h->id == H_VOL) set_volume(pm_in(x, h->x0 + DP(12), h->x1 - DP(12)) * 64 / 1000);
    else if (h->id == H_EQBAND) eq_band_at(h->arg, y, h);
    else if (h->id == H_SKIN) {
        int sx, sy;
        to_skin(x, y, &sx, &sy);
        skin_down(sx, sy, 0);
    }
}

/* a drag in a list: which scroll it moves (the list under the finger) */
static int scroll_under(int x, int y)
{
    int i;
    for (i = nhits - 1; i >= 0; i--)
        if (hits[i].id == H_SCROLL && x >= hits[i].x0 && x < hits[i].x1 && y >= hits[i].y0 && y < hits[i].y1) return hits[i].arg;
    return -1;
}

static void pointer_move(int x, int y)
{
    unsigned long now = SDL_GetTicks();
    if (!down_valid) return;
    if (mv_on) { mv_fy = y; return; }
    if (down_hit.id == H_SEEK && seeking) { seek_pm = pm_in(x, down_hit.x0 + DP(12), down_hit.x1 - DP(12)); return; }
    if (down_hit.id == H_VOL) { set_volume(pm_in(x, down_hit.x0 + DP(12), down_hit.x1 - DP(12)) * 64 / 1000); return; }
    if (down_hit.id == H_EQBAND) { eq_band_at(down_hit.arg, y, &down_hit); return; }
    if (down_hit.id == H_SKIN) { int sx, sy; to_skin(x, y, &sx, &sy); skin_move(sx, sy); return; }
    if (!dragging && (abs(y - down_y) > DP(10) || abs(x - down_x) > DP(10))) {
        int si = scroll_under(down_x, down_y);
        if (si >= 0 && abs(y - down_y) > abs(x - down_x)) { dragging = 1; drag_idx = si; drag_start_scroll = scroll[si]; }
        else if (down_hit.id == H_VIS && abs(x - down_x) > abs(y - down_y)) dragging = 2;
        else dragging = 3;              /* not a tap any more */
    }
    if (dragging == 1) {
        int v = drag_start_scroll - (y - down_y);
        if (v < 0) v = 0;
        if (v > scroll_max[drag_idx]) v = scroll_max[drag_idx];
        scroll[drag_idx] = v;
        if (now > last_move_t) vel = (int)((long)(last_move_y - y) * 20 / (long)(now - last_move_t));   /* px per 20 ms */
        last_move_y = y; last_move_t = now;
    }
}

static void pointer_up(int x, int y)
{
    if (!down_valid) return;
    down_valid = 0;
    if (mv_on) {        /* put it down */
        mv_on = 0;
        if (mv_t != mv_from && mtab == 0 && screen == SCR_MUSIC) pl_move(mv_from, mv_t);
        return;
    }
    if (down_hit.id == H_SEEK && seeking) { seeking = 0; seek_show = 25; player_seek(seek_pm); return; }
    if (down_hit.id == H_VOL || down_hit.id == H_EQBAND) return;
    if (dragging == 1) { if (SDL_GetTicks() - last_move_t < 80) fling = vel; return; }
    if (dragging == 2) {
        vis_step(x < down_x ? 1 : -1);
        return;
    }
    if (dragging == 3 && down_hit.id != H_SKIN) return;
    {
        const struct Hit *h = hit_at(x, y);
        if (down_hit.id == H_SKIN) { tap(&down_hit, x, y); return; }
        if (h && h->id == down_hit.id && h->arg == down_hit.arg) tap(h, x, y);
    }
}

static void scroll_fling(void)
{
    if (!fling || down_valid) return;
    scroll[drag_idx] += fling;
    if (scroll[drag_idx] < 0) { scroll[drag_idx] = 0; fling = 0; }
    if (scroll[drag_idx] > scroll_max[drag_idx]) { scroll[drag_idx] = scroll_max[drag_idx]; fling = 0; }
    fling = fling * 94 / 100;
}

/* ---- the frame ------------------------------------------------------------------------ */

static void layout(void)
{
    int w, h, ww, wh;
    SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_GetWindowSize(win, &ww, &wh);
    px_scale = ww ? (float)w / ww : 1;
    S = px_scale;
#ifdef __ANDROID__
    {
        float ddpi = 0;
        if (SDL_GetDisplayDPI(0, &ddpi, NULL, NULL) == 0 && ddpi > 0) S = ddpi / 160.0f;
        if (S < 1) S = 1;
    }
#endif
    /* a phone narrower than 360 dp: everything a little smaller */
    if (w / S < 360) S = w / 360.0f;
    W = w; H = h;
    inset_top = DP(8); inset_bot = 0; inset_side = 0;
#ifdef AW_IOS
    if (h > w) { inset_top = DP(50); inset_bot = DP(20); }
    else { inset_side = DP(44); inset_bot = DP(14); }
#endif
    fonts_drop();
}

static void render_frame(void)
{
    int w, h;
    SDL_GetRendererOutputSize(ren, &w, &h);
    if (w != W || h != H) layout();
    if (!ensure_scr(w, h)) return;
    R.px = scr; R.w = w; R.h = h; R.cx0 = R.cy0 = R.cx1 = R.cy1 = 0;
    nhits = 0;
    fill_scr(0xFF000000u | C_BG);
#ifdef __ANDROID__
    {   /* Android's own bars in matching colours (no grey band under ours) */
        static unsigned last = 1;
        unsigned nav = app.metal ? mixc(RGB(0x34, 0x34, 0x3A), C_ACC, 14) : mixc(C_BG, C_HI, 10);
        static unsigned last_bg = 1;
        if (nav != last || C_BG != last_bg) { aw_android_bar_colors(nav, C_BG); last = nav; last_bg = C_BG; }
    }
#endif
    if (tiny_win()) draw_tiny();        /* a tiny window: the mini player alone */
    else {
        switch (screen) {
        case SCR_PLAYER: draw_player(); break;
        case SCR_MUSIC: draw_music(); break;
        case SCR_VIS: draw_visuals(); break;
        default: draw_settings(); break;
        }
        draw_tabbar();
        draw_toast();
    }
    if (sheet) draw_sheet();
    if (te_kind) draw_text_entry();
    SDL_UpdateTexture(tex, NULL, scr, w * 4);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderPresent(ren);
}

/* Android's back: close what is open, go back to the player, or leave the
   app in the background playing */
static void go_back(void)
{
    if (te_kind) text_done(0);
    else if (sheet) sheet = SH_NONE;
    else if (screen == SCR_MUSIC && mtab == 3 && pod_view) pod_view = 0;
    else if (sel_mode) { sel_end(); if (mtab == 4) mtab = 0; }
    else if (screen == SCR_VIS) screen = SCR_SETTINGS;
    else if (screen != SCR_PLAYER) screen = SCR_PLAYER;
    else {
#ifdef __ANDROID__
        aw_android_background();
#endif
    }
}

int main(int argc, char **argv)
{
    unsigned long next_tick;
    (void)argc; (void)argv;
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "Portrait LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");          /* keeps playing in the background */
    SDL_SetHint("SDL_ANDROID_BLOCK_ON_PAUSE_PAUSEAUDIO", "0");
    SDL_SetHint(SDL_HINT_AUDIO_CATEGORY, "playback");            /* iOS: plays with the switch on silent */
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "1");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
#ifdef __ANDROID__
    /* the sound through OpenSL ES, native: SDL's default on Android writes
       it through Java (AudioTrack), where any pause of Java (its memory
       clean-ups, as when a cover is handed to the notification at a new
       song) starves the sound for a moment: a click */
    SDL_SetHint(SDL_HINT_AUDIODRIVER, "openslES,android");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
#ifdef __ANDROID__
    aw_crash_install(aw_pref_dir());
#endif
    prefs_load();
    srand(SDL_GetTicks() ^ 0x5a5a);
    {
        SDL_DisplayMode dm;
        int dw = 1080, dh = 1920;
        if (SDL_GetDesktopDisplayMode(0, &dm) == 0) { dw = dm.w; dh = dm.h; }
#ifdef AW_FAKE_MOBILE
        if (getenv("AW_W")) dw = atoi(getenv("AW_W"));
        if (getenv("AW_H")) dh = atoi(getenv("AW_H"));
        win = SDL_CreateWindow("AmiWave", 0, 0, dw, dh, SDL_WINDOW_RESIZABLE);
#else
        win = SDL_CreateWindow("AmiWave", 0, 0, dw, dh, SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
#endif
    }
    if (!win) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
    if (!ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    viz_init(&viz);
    vis_rate = 50;
    vis_setup(&vis, VIZ_BANDS, 64);
    set_colours();
    layout();
    if (app.keep_on) SDL_DisableScreenSaver(); else SDL_EnableScreenSaver();
    aw_net_init();
    player_init();
    player_volume(app.volume);
    eq_send();
    if (app.skin[0] && skin_load(app.skin)) apply_window_mode();
    else app.skin[0] = 0;
    if (getenv("AW_SCREEN")) screen = atoi(getenv("AW_SCREEN")) % NSCR;      /* (previews) */
    if (getenv("AW_TAB")) { mtab = atoi(getenv("AW_TAB")) % 4; if (mtab == 1) radio_search(""); }
    crash_check();
    if (getenv("AW_POD")) pod_search(getenv("AW_POD"));          /* (previews) */
#ifdef AW_FAKE_MOBILE
    if (getenv("AW_DISCTEST")) {    /* (a check of Apple's chart: printed, then out) */
        static struct Podcast t[50];
        char e[128] = "";
        int n = podcast_top(atoi(getenv("AW_DISCTEST")), "us", t, 25, e, sizeof(e)), i;
        printf("chart: %d %s\n", n, e);
        for (i = 0; i < n; i++) printf("%2d %-40s | %-24s | %s | %s\n", i + 1, t[i].name, t[i].author, t[i].genre, t[i].feed);
        exit(n ? 0 : 1);
    }
    if (getenv("AW_RADIOTEST")) {   /* (a check of the station directory: printed, then out) */
        static struct Station t[RADIO_MAX];
        char e[128] = "";
        const char *tg = getenv("AW_RADIOTEST");
        int n = radio_fetch("", tg[0] == '@' ? NULL : tg, tg[0] == '@' ? tg + 1 : NULL, t, 20, e, sizeof(e)), i;
        printf("stations: %d %s\n", n, e);
        for (i = 0; i < n; i++) printf("%2d %-34s %3dk %s | %s\n", i + 1, t[i].name, t[i].bitrate, t[i].country, t[i].favicon);
        exit(n ? 0 : 1);
    }
    if (getenv("AW_FAKERADIO")) {
        static const char *const nm[] = { "BBC Radio 1", "Classic Rock 109", "Jazz FM", "181.fm The Eagle", "KEXP 90.3", "Radio Paradise" };
        int i;
        for (i = 0; i < 6; i++) {
            aw_strlcpy(stations[i].name, nm[i], sizeof(stations[0].name));
            snprintf(stations[i].url, sizeof(stations[0].url), "https://example.com/s%d.mp3", i);
            if (i < 4) snprintf(stations[i].favicon, sizeof(stations[0].favicon), "https://example.com/art%d.jpg", i);
            stations[i].bitrate = 128 + 64 * (i % 2);
            aw_strlcpy(stations[i].country, "GB", sizeof(stations[0].country));
        }
        nstations = 6; aw_strlcpy(radio_cc, "CA", sizeof(radio_cc));
    }
    if (getenv("AW_FAKEDISC")) {
        static const char *const nm[] = { "The Daily", "Crime Junkie", "The Joe Rogan Experience", "Huberman Lab", "StarTalk Radio", "Hard Fork" };
        int i;
        for (i = 0; i < 6; i++) {
            aw_strlcpy(dsc[i].name, nm[i], sizeof(dsc[0].name));
            snprintf(dsc[i].feed, sizeof(dsc[0].feed), "https://example.com/%d.xml", i);
            snprintf(dsc[i].art, sizeof(dsc[0].art), "https://example.com/art%d.jpg", i);
            if (i < 2) snprintf(disc_sub[i], sizeof(disc_sub[0]), "Suggested: you looked for space");
            else snprintf(disc_sub[i], sizeof(disc_sub[0]), "#%d in Top podcasts \xb7 Somebody", i - 1);
        }
        ndisc = 6; disc_at = 1; disc_rebuild();
    }
#endif
#ifdef AW_FAKE_MOBILE
    if (getenv("AW_FAKEEPS")) {     /* (previews: the playlist as a show's episodes) */
        for (nctx = 0; nctx < pl.n && nctx < EPISODE_MAX; nctx++) {
            aw_strlcpy(ctx_eps[nctx].url, pl.it[nctx].loc, sizeof(ctx_eps[0].url));
            aw_strlcpy(ctx_eps[nctx].title, pl.it[nctx].name, sizeof(ctx_eps[0].title));
            ctx_eps[nctx].secs = 1800 + nctx * 300;
        }
        aw_strlcpy(ctx_show, "A Test Show", sizeof(ctx_show));
        if (getenv("AW_FAKEPOD")) {
            for (npod_eps = 0; npod_eps < nctx; npod_eps++) {
                memset(&pod_eps[npod_eps], 0, sizeof(pod_eps[0]));
                aw_strlcpy(pod_eps[npod_eps].url, ctx_eps[npod_eps].url, sizeof(pod_eps[0].url));
                aw_strlcpy(pod_eps[npod_eps].title, ctx_eps[npod_eps].title, sizeof(pod_eps[0].title));
                pod_eps[npod_eps].secs = ctx_eps[npod_eps].secs;
            }
            aw_strlcpy(pod_eps[0].title, "[Q&A+] How Long Before The Voyagers Get Overtaken by the probes we launch next?", sizeof(pod_eps[0].title));
            {
                static const char *const dd[] = { "30 Dec 2026", "2 Nov 2025", "28 Dec 2026", "15 Jan 2026", "24 Dec 2026", "1 Mar 2024", "23 Dec 2026" };
                int q;
                for (q = 0; q < npod_eps && q < 7; q++) aw_strlcpy(pod_eps[q].date, dd[q], sizeof(pod_eps[0].date));
                eps_sort(pod_eps, npod_eps);
            }
            aw_strlcpy(pod_show, "Universe Today Podcast", sizeof(pod_show));
            pod_view = 1; mtab = 3; screen = SCR_MUSIC;
        }
        play_index(1);
    }
#endif
    if (argc > 1) { int k = pl_find(&pl, argv[1]); if (k < 0) { pl_add(&pl, argv[1], NULL); k = pl.n - 1; } play_index(k); }

    next_tick = SDL_GetTicks();
    while (!quit) {
        SDL_Event e;
        long wait = (long)(next_tick - SDL_GetTicks());
        if (wait < 0) wait = 0;
        if (SDL_WaitEventTimeout(&e, (int)wait)) {
            do {
                if (e.type == SDL_QUIT) { quit = 1; break; }
                if (e.type == SDL_APP_WILLENTERBACKGROUND) { prefs_save(); in_background = 1; continue; }
                if (e.type == SDL_APP_DIDENTERFOREGROUND) { in_background = 0; layout(); continue; }
                if (e.type == SDL_APP_TERMINATING) { prefs_save(); continue; }
                if (e.type == SDL_KEYDOWN && (e.key.keysym.sym == SDLK_AC_BACK || (e.key.keysym.sym == SDLK_ESCAPE && !te_kind))) { go_back(); continue; }
                if (e.type == SDL_RENDER_DEVICE_RESET || e.type == SDL_RENDER_TARGETS_RESET) {
                    /* (the window moved to a pop-up or split screen and back): a new texture */
                    if (tex) SDL_DestroyTexture(tex);
                    tex = NULL;
                    layout();
                    continue;
                }
                if (e.type == SDL_WINDOWEVENT) {
                    if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) layout();
                } else if (e.type == SDL_TEXTINPUT && te_kind) {
                    if (strlen(te_text) + strlen(e.text.text) < sizeof(te_text) - 1) strcat(te_text, e.text.text);
                } else if (e.type == SDL_KEYDOWN && te_kind) {
                    SDL_Keycode k = e.key.keysym.sym;
                    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) text_done(1);
                    else if (k == SDLK_ESCAPE) text_done(0);
                    else if (k == SDLK_BACKSPACE && te_text[0]) {
                        long n = (long)strlen(te_text);
                        do n--; while (n > 0 && ((unsigned char)te_text[n] & 0xC0) == 0x80);
                        te_text[n] = 0;
                    }
                } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                    pointer_down((int)(e.button.x * px_scale), (int)(e.button.y * px_scale));
                } else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
                    pointer_up((int)(e.button.x * px_scale), (int)(e.button.y * px_scale));
                } else if (e.type == SDL_MOUSEMOTION) {
                    pointer_move((int)(e.motion.x * px_scale), (int)(e.motion.y * px_scale));
                } else if (e.type == SDL_MOUSEWHEEL) {
                    int mx, my, si;
                    SDL_GetMouseState(&mx, &my);
                    si = scroll_under((int)(mx * px_scale), (int)(my * px_scale));
                    if (si >= 0) {
                        scroll[si] -= e.wheel.y * DP(48);
                        if (scroll[si] < 0) scroll[si] = 0;
                        if (scroll[si] > scroll_max[si]) scroll[si] = scroll_max[si];
                    }
                }
            } while (SDL_PollEvent(&e));
        }
        if ((long)(SDL_GetTicks() - next_tick) >= 0) {
            /* 50 pictures a second: the visualiser follows the music
               closely; the rest (notes, blinking) counts at 25 */
            next_tick += 20;
            if ((long)(SDL_GetTicks() - next_tick) > 200) next_tick = SDL_GetTicks() + 20;
            if (++frame_no & 1) tick++;
            player_get(&ps);
            if (ps.finished) {
                ps.finished = 0;
                if (app.cur >= 0 && app.cur < pl.n) prog_finished(pl.it[app.cur].loc);
                if (episode_step(1)) ;
                else
                if (app.shuffle && pl.n > 1) play_index(random_track());
                else if (app.cur + 1 < pl.n) play_index(app.cur + 1);
                else if (app.repeat && pl.n) play_index(0);
                else player_stop();
            }
            title_update();
            prog_tick();
            art_poll();             /* (in the background too: the notification's cover) */
            {   /* the pictures in time with what's heard: the output's own delay, and the nudge */
                static unsigned long last;
                static int sys = 0;
                if (!last || SDL_GetTicks() - last > 3000) {
                    last = SDL_GetTicks() | 1;
#ifdef __ANDROID__
                    sys = aw_android_out_latency();
                    if (sys < 0) sys = 60;
#endif
                }
                player_out_latency(sys + app.vis_ofs);
            }
#ifdef __ANDROID__
            media_sync();
#endif
            if (!in_background) {
                update_vis();
                radio_poll();
                pod_poll();
                th_poll();
                dl_poll();
                scroll_fling();
                render_frame();
            }
        }
    }
    if (getenv("AW_SNDCHECK")) {    /* (previews: the sound check printed) */
        static char rep[2400];
        player_sound_report(rep, sizeof(rep));
        fputs(rep, stderr);
    }
    prefs_save();
    if (prog_dirty) prog_save();
    dl_stop = 1;                    /* a download under way stops */
    if (dl_th) SDL_WaitThread(dl_th, NULL);
    player_quit();
#ifdef __ANDROID__
    aw_android_media_update("", "", 0, 0, 0);       /* the notification and the service go */
    SDL_Delay(300);
#endif
    SDL_Quit();
#ifdef __ANDROID__
    exit(0);        /* the process too: a fresh start next time (SDL can't start twice in one) */
#endif
    return 0;
}
