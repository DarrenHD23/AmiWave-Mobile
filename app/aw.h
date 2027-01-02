/*
 * AmiWave for Windows, macOS, Android and iOS (SDL2)
 *
 * The same decoder (libmad), renderer (hqrender.c, rgbgfx.c), visualisers
 * (vis.c, viz.c) and Winamp skins (skin.c, skinwin.c) as the Amiga
 * versions, with the window, sound, network and files done through SDL2
 * and libcurl.
 */
#ifndef AW_DESKTOP_H
#define AW_DESKTOP_H

#include <stddef.h>
#include <stdint.h>
#include "SDL.h"
#include "mp3info.h"

#define AW_VERSION "1.3"
#define AW_STR 256

/* ---- text (dtext.c) ---------------------------------------------------- */

/* UTF-8 to the Latin-1 the fonts have (other letters spelt in Latin) */
void aw_utf8_to_latin1(char *dst, const unsigned char *src, long len, long dsize);
int  aw_looks_utf8(const unsigned char *s, long len);
/* Latin-1 to UTF-8 (for the system: file names, window titles) */
void aw_latin1_to_utf8(char *dst, const char *src, long dsize);
void aw_strlcpy(char *dst, const char *src, long size);
void aw_trim(char *s);
int  aw_strnicmp(const char *a, const char *b, int n);
const char *aw_stristr(const char *h, const char *n);
const char *aw_display_name(const char *location);

/* ---- sources: files and http(s) streams (dsource.c) -------------------- */

struct DSource {
    int   is_net;
    SDL_RWops *f;
    long  audio_start, audio_end;
    struct Mp3Info mi;
    int   seekable;

    /* network: a ring buffer that a curl thread fills */
    SDL_Thread *thread;
    SDL_mutex *lock;
    SDL_cond *cond;
    unsigned char *ring;
    long  rsize, rhead, rcount;
    volatile int stop;          /* set: the thread lets go */
    int   eof, err;             /* the thread finished (err: with an error) */
    char  url[1024];

    /* ICY metadata */
    long  metaint, metaleft;
    int   metastate;
    long  metalen, metapos;
    char  metabuf[4096 + 16];

    /* what we know: Latin-1 */
    char  station[128];
    char  title[AW_STR];
    char  artist[AW_STR];
    int   info_changed;
    unsigned long bitrate;      /* icy-br, kbit/s; 0 unknown */
    char  error[256];
    /* keeping it going: the body bytes so far, all of them (0 unknown: a
       live stream), and a reconnect under way */
    long  got, total;
    volatile int retrying;
};

int  dsrc_open(struct DSource *s, const char *location, volatile int *abort_flag);
/* >0 bytes, 0 end, -1 error, -2 interrupted */
long dsrc_read(struct DSource *s, unsigned char *buf, long len, volatile int *abort_flag);
int  dsrc_seek(struct DSource *s, long p100k);
long dsrc_buffered(struct DSource *s);
int  dsrc_retrying(struct DSource *s);
void dsrc_close(struct DSource *s);
/* a whole http(s) body into memory (radio directory); malloc'ed, or NULL */
void  aw_net_init(void);
char *aw_http_get(const char *url, long *len);
int   aw_http_download(const char *url, const char *path, volatile int *progress, volatile int *stop);

/* ---- the player (dplayer.c) -------------------------------------------- */

enum { PS_STOPPED, PS_CONNECTING, PS_BUFFERING, PS_PLAYING, PS_PAUSED, PS_ERROR };

#define VIS_RING 131072         /* recent mono samples for the visualiser (more than the queue and the output delay: ~3 s) */

struct DPlayerState {
    int   state;
    int   finished;             /* the track played to its end (state STOPPED) */
    char  title[AW_STR], artist[AW_STR], message[AW_STR];
    char  loc[1024];            /* what title and artist belong to */
    unsigned long rate, bitrate;
    unsigned long elapsed_ms, duration_ms;
    int   seekable, stream;
    unsigned long seq;          /* moves when anything above changes */
    long  net_kb;
    int   dec_pct;              /* decoding share of one core, % */
};

void player_init(void);
void player_quit(void);
void player_play(const char *location);
void player_stop(void);
void player_pause(int on);
void player_seek(int permille);
void player_seek_ms(long ms, unsigned long duration_ms);
void player_volume(int v);      /* 0..64 */
/* equaliser: on, -12..12 dB for 10 bands, preamp */
void player_eq(int on, const signed char *bands, int pre);
void player_get(struct DPlayerState *st);
/* the 256 mono samples playing now; returns 0 when nothing plays */
int  player_vis(short *out256);
void player_sound_report(char *buf, size_t size);   /* the sound check, as text */
void player_out_latency(long ms);   /* after the device buffer, before it is heard */

/* ---- radio-browser.info (dradio.c) ------------------------------------- */

struct Station { char name[96]; char url[512]; int bitrate; char country[4]; char favicon[384]; };
#define RADIO_MAX 100
/* blocking: top stations (what empty) or a search; tag: only stations with
   that tag ("rock"), cc: only that country ("CA") (either may be NULL);
   returns the count */
int  radio_fetch(const char *what, const char *tag, const char *cc, struct Station *out, int max, char *err, int errlen);

/* dpodcast.c: Apple's podcast directory and the shows' RSS feeds (blocking) */
struct Podcast { char name[128]; char author[96]; char feed[512]; char art[512]; char genre[48]; long id; };
struct Episode { char title[160]; char url[512]; char date[32]; long secs; int not_mp3; };
#define PODCAST_MAX 50
#define EPISODE_MAX 200
int  podcast_search(const char *what, struct Podcast *out, int max, char *err, int errlen);
int  podcast_top(int genre, const char *cc, struct Podcast *out, int max, char *err, int errlen);
int  podcast_episodes(const char *feed, struct Episode *out, int max, char *title, int titlelen,
                      char *art, int artlen, char *err, int errlen);

/* daac.c: AAC (.m4a) and others through the phone's own decoder: 16-bit
   stereo frames. aac_streams(): links play directly (else download first) */
int  aac_available(void);
int  aac_streams(void);
int  aac_open(const char *loc, unsigned long *rate, unsigned long *duration_ms);
long aac_read(short *pcm, long max_frames, unsigned long *rate);
void aac_seek(unsigned long ms);
void aac_close(void);

/* dart.c: cover art, ART_SIZE square, 0xFFRRGGBB (free() it), or NULL */
#define ART_SIZE 320
uint32_t *art_from_file(const char *path);          /* the MP3's ID3 picture */
uint32_t *art_from_url(const char *url);
uint32_t *art_lookup(const char *what, int podcast); /* Apple's directory: "artist title" or a show */
uint32_t *art_lookup_song(const char *artist, const char *title, int podcast); /* only a cover by that artist */

/* ---- platform bits ------------------------------------------------------ */

/* the folder for prefs, playlist, favourites (ends in a separator) */
const char *aw_pref_dir(void);
/* the folder the program and its skins are in (ends in a separator) */
const char *aw_base_dir(void);

/* Android: the media library (dandroid.c) */
#ifdef __ANDROID__
int aw_android_has_audio_permission(void);
void aw_android_background(void);
void aw_android_bar_colors(unsigned nav, unsigned status);
void aw_android_media_update(const char *title, const char *artist, int state, long dur_ms, long pos_ms);
void aw_android_media_art(const uint32_t *px, int size);
long long aw_android_media_poll(void);
int  aw_android_out_latency(void);    /* ms after our buffer before it is heard; -1 not known */
void aw_crash_install(const char *dir);     /* a crash writes crash.txt there */
int aw_android_list_audio(void (*add)(const char *uri, const char *name));
SDL_RWops *aw_android_open(const char *uri);
#endif
/* what AmiWave is doing, for a crash report (Android; nothing elsewhere) */
#ifdef __ANDROID__
void aw_crumb(const char *s);
#else
#define aw_crumb(s) ((void)0)
#endif
/* a name for the next file the chooser adds (NULL: from the file name) */
extern const char *aw_choose_name;

#endif
