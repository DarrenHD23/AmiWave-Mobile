/*
 * AmiWave desktop: the player thread. libmad decodes (with AmiWave's
 * graphic equaliser inside layer III), SDL plays (a queue of about a third
 * of a second), and the last samples are kept for the visualisers.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "aw.h"
#include "mad.h"

/* libmad's allocations (libmad/config.h) */
void *aw_mad_malloc(size_t n) { return malloc(n ? n : 1); }
void *aw_mad_calloc(size_t n, size_t s) { return calloc(n ? n : 1, s ? s : 1); }
void  aw_mad_free(void *p) { free(p); }

enum { C_NONE, C_PLAY, C_STOP, C_QUIT };

static SDL_Thread *th;
static SDL_mutex *lk;
static SDL_cond *cv;
static int cmd = C_NONE;
static char cmd_url[1024];
static volatile int abort_flag;     /* a new command: stop waiting */
static volatile int paused, volume = 48;
static volatile long seek_req = -1;     /* in 1/100000 of the length */
static struct DPlayerState st;

static SDL_AudioDeviceID dev;
static unsigned long dev_rate;          /* the device's, fixed once it's open */
static unsigned long src_rate = 44100;  /* the song's */
static SDL_AudioStream *conv;           /* song rate to device rate, when they differ */

static short visr[VIS_RING];
static unsigned long vis_written;   /* frames into the queue, ever */

/* ---- the equaliser (as src/player.c) ----------------------------------- */
extern mad_fixed_t const *volatile aw_eq_gain;   /* layer3.c */
static mad_fixed_t eq_tab[576 + 32];
static int eq_on, eq_pre, eq_seq, eq_tab_seq = -1;
static unsigned long eq_tab_rate;
static signed char eq_band[10];
static int eq_headroom;
static const long eq_db[43] = {
    16937132,19003775,21322586,23924335,26843546,30118954,33794022,37917516,42544153,47735324,53559915,
    60095213,67427938,75655391,84886745,95244494,106866080,119905714,134536424,150952350,169371322,
    190037749,213225862,239243352,268435456,301189535,337940217,379175160,425441527,477353244,535599149,
    600952130,674279380,756553907,848867446,952444939,1068660799,1199057137,1345364236,1509523501,
    1693713225,1900377495,2132258619
};
static const unsigned short eq_fc[10] = { 60, 170, 310, 600, 1000, 3000, 6000, 12000, 14000, 16000 };

static long ilog2q8(unsigned long x)
{
    int n = 0;
    if (!x) return 0;
    while ((x >> n) > 1) n++;
    return ((long)n << 8) + (long)(n >= 8 ? (x >> (n - 8)) & 255 : (x << (8 - n)) & 255);
}

static mad_fixed_t eq_gain_at(unsigned long f)
{
    long db16, lf = ilog2q8(f), q;
    int k;
    if (f <= eq_fc[0]) db16 = eq_band[0] * 16;
    else if (f >= eq_fc[9]) db16 = eq_band[9] * 16;
    else {
        for (k = 0; k < 9 && f > eq_fc[k + 1]; k++) ;
        {
            long la = ilog2q8(eq_fc[k]), lb = ilog2q8(eq_fc[k + 1]);
            long t = lb > la ? ((lf - la) << 8) / (lb - la) : 0;
            db16 = (eq_band[k] * 16 * (256 - t) + eq_band[k + 1] * 16 * t) >> 8;
        }
    }
    db16 += eq_pre * 16 - eq_headroom * 16;
    if (db16 < -24 * 16) db16 = -24 * 16;
    if (db16 > 18 * 16) db16 = 18 * 16;
    q = db16 + 24 * 16;
    k = (int)(q >> 4);
    if (k >= 42) return eq_db[42];
    return eq_db[k] + (mad_fixed_t)(((eq_db[k + 1] - eq_db[k]) >> 4) * (q & 15));
}

static void eq_refresh(unsigned long rate)
{
    int i, flat = 1;
    SDL_LockMutex(lk);
    if (eq_seq == eq_tab_seq && rate == eq_tab_rate) { SDL_UnlockMutex(lk); return; }
    eq_tab_seq = eq_seq;
    eq_tab_rate = rate;
    if (eq_on) {
        flat = eq_pre == 0;
        for (i = 0; i < 10 && flat; i++) if (eq_band[i]) flat = 0;
    }
    aw_eq_gain = NULL;
    if (!flat) {
        eq_headroom = 0;
        for (i = 0; i < 10; i++) if (eq_band[i] + eq_pre > eq_headroom) eq_headroom = eq_band[i] + eq_pre;
        for (i = 0; i < 576; i++) eq_tab[i] = eq_gain_at((unsigned long)((2 * i + 1) * rate / 2304));
        for (i = 0; i < 32; i++) eq_tab[576 + i] = eq_gain_at((unsigned long)((2 * i + 1) * rate / 128));
        aw_eq_gain = eq_tab;
    }
    SDL_UnlockMutex(lk);
}

/* ---- state -------------------------------------------------------------- */

static void set_state(int state, const char *msg)
{
#ifdef __ANDROID__
    {
        char c[300];
        snprintf(c, sizeof(c), "player state %d %s; %s", state, msg ? msg : "", st.loc);
        aw_crumb(c);
    }
#endif
    SDL_LockMutex(lk);
    st.state = state;
    aw_strlcpy(st.message, msg ? msg : "", sizeof(st.message));
    st.seq++;
    SDL_UnlockMutex(lk);
}

static int pending(void)
{
    int c;
    SDL_LockMutex(lk);
    c = cmd;
    SDL_UnlockMutex(lk);
    return c != C_NONE;
}

static unsigned long dev_buf;       /* frames in the device's own buffer */

/* ---- the sound out: our own queue, read by the device's callback ---------
   Not SDL's queue: that can only be emptied at once, and cutting the
   sound mid-wave clicks. Here a stop, a change of song or a seek fades the
   next few milliseconds out and drops the rest; a start fades in; a pause
   fades out before the device stops and in again after. */
#define AQ (1 << 16)                /* frames, stereo 16-bit */
#define FADE 384                    /* frames: 8 ms at 48 kHz */
static short aq[AQ * 2];
static unsigned long aq_r, aq_n;    /* read position, frames queued */
static int cb_ramp = 1440;          /* the callback's fade in after a pause: FADE = none */
static long cb_left = -1;           /* pausing: frames still to play, then hold (-1: play on) */
static int dev_paused = 1;
/* Ran dry (a song's start, or the decoder fell behind): silence until a
   good part of a second is queued again, then in with a fade. A song
   that starts before it's buffered, and stops and starts on every
   hiccup, is the buzz and the pops; this is a clean start instead. */
static int cb_dry = 1;
static volatile int cb_go;
/* after a clear: the faded end left to play, then dry, whatever comes
   next (the next song, or the place sought) waits to be well buffered and
   comes in with the fade: without this it went straight on after the
   fade, barely buffered, and on a phone that is slow to open the next file
   it ran out a moment later: cut off, a click */
static unsigned long cb_tail;          /* the decoder: all there is is queued (the end), play it */
static unsigned long cb_refill;     /* frames to have before going on (set with the device) */

/* ---- the sound check: what the app itself sends out, watched for clicks
   (a sudden jump against the sound around it), running dry and the
   device not asking in time; Settings > About copies it as a report */
#define CK_EV 24
static struct { unsigned long ms; long jump, level; char kind; int song; } ck_ev[CK_EV];
static int ck_n, ck_songs, ck_dry_mid, ck_cbs, ck_len;
static volatile int ck_mark;        /* a clear or a start: watch the next third of a second */
static long ck_p1[2], ck_p2[2], ck_avg;
static unsigned long ck_since = ~0UL;
static Uint32 ck_last, ck_maxgap, ck_late;
static int ck_skip[CK_EV], ck_nskip;        /* frames left out at each song's start */
static void player_note_start(int n) { ck_skip[ck_nskip % CK_EV] = n; ck_nskip++; }

static void ck_add(char kind, long jump, long level)
{
    int k = ck_n < CK_EV ? ck_n : CK_EV - 1;
    if (ck_n >= CK_EV) memmove(&ck_ev[0], &ck_ev[1], sizeof(ck_ev[0]) * (CK_EV - 1));
    ck_ev[k].ms = ck_since == ~0UL ? 999999 : dev_rate ? (unsigned long)((unsigned long long)ck_since * 1000 / dev_rate) : 0;
    ck_ev[k].jump = jump;
    ck_ev[k].level = level;
    ck_ev[k].kind = kind;
    ck_ev[k].song = ck_songs;
    ck_n++;
}

/* fade in after running dry: a smooth (cosine) curve over 30 ms */
#define FIN 1440
static short fin_tab[FIN];

static void SDLCALL audio_cb(void *ud, Uint8 *out, int len)
{
    short *o = (short *)out;
    int n = len / 4, i;
    (void)ud;
    Uint32 now = SDL_GetTicks();
    int c;
    ck_cbs++;
    ck_len = n;
    if (ck_last) {
        Uint32 gap = now - ck_last, want = dev_rate ? (Uint32)(n * 1000UL / dev_rate) : 20;
        if (gap > ck_maxgap) ck_maxgap = gap;
        if (gap > want * 2 && !cb_dry) { ck_late++; ck_add('L', (long)gap, (long)want * 2); }   /* the phone's buffers ran out */
    }
    ck_last = now;
    if (ck_mark) { ck_mark = 0; ck_since = 0; }
    if (cb_dry && aq_n && (aq_n >= cb_refill || cb_go)) { cb_dry = 0; cb_ramp = 0; ck_since = 0; ck_songs++; }
    for (i = 0; i < n; i++) {
        if (aq_n && cb_left != 0 && !cb_dry) {
            short a = aq[aq_r * 2], b = aq[aq_r * 2 + 1];
            if (cb_ramp < FIN) { a = (short)(a * fin_tab[cb_ramp] / 32767); b = (short)(b * fin_tab[cb_ramp] / 32767); cb_ramp++; }
            o[i * 2] = a; o[i * 2 + 1] = b;
            aq_r = (aq_r + 1) & (AQ - 1);
            aq_n--;
            if (cb_left > 0) cb_left--;
            if (cb_tail && !--cb_tail) { cb_dry = 1; cb_go = 0; }
            else if (!aq_n && cb_left != 0) {                /* (the last one): dry from here */
                long lv = a < 0 ? -a : a;
                if (!cb_go && lv > 600) { ck_dry_mid++; ck_add('D', 0, lv); }   /* ran out mid-sound */
                cb_dry = 1; cb_go = 0;
            }
        } else o[i * 2] = o[i * 2 + 1] = 0;
        for (c = 0; c < 2; c++) {
            long v = o[i * 2 + c], d2 = v - 2 * ck_p1[c] + ck_p2[c];
            if (d2 < 0) d2 = -d2;
            if (ck_since < dev_rate / 3 && d2 > ck_avg * 8 + 2500) ck_add('J', d2, ck_avg);
            if (c == 0) ck_avg += (d2 - ck_avg) / 48;
            ck_p2[c] = ck_p1[c]; ck_p1[c] = v;
        }
        if (ck_since != ~0UL) ck_since++;
    }
}

void player_sound_report(char *buf, size_t size)
{
    size_t u;
    int i, k = ck_n < CK_EV ? ck_n : CK_EV;
    SDL_LockAudioDevice(dev);
    u = (size_t)snprintf(buf, size, "AmiWave sound check (%s)\nOut: %s, %lu Hz, %d frames a call, %d calls\n"
                         "Starts: %d. Ran dry mid-sound: %d. Late calls: %lu (longest wait %lu ms, %lu ms is safe)\n%s\n",
                         AW_VERSION, SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none",
                         dev_rate, ck_len, ck_cbs, ck_songs, ck_dry_mid, (unsigned long)ck_late, (unsigned long)ck_maxgap, dev_rate ? (unsigned long)ck_len * 2000 / dev_rate : 0,
                         ck_n ? "Found (J jump / D dry / L late: start no., ms after it, size or wait, level or limit):" : "No jumps found in what the app sends out.");
    if (ck_nskip && u < size) {
        int j0 = ck_nskip > 8 ? ck_nskip - 8 : 0, j;
        u += (size_t)snprintf(buf + u, size - u, "Frames left out at the last starts:");
        for (j = j0; j < ck_nskip && u < size; j++) u += (size_t)snprintf(buf + u, size - u, " %d", ck_skip[j % CK_EV]);
        if (u < size) u += (size_t)snprintf(buf + u, size - u, "\n");
    }
    for (i = 0; i < k && u < size; i++)
        u += (size_t)snprintf(buf + u, size - u, "%c #%d %lu ms %ld %ld\n", ck_ev[i].kind, ck_ev[i].song, ck_ev[i].ms, ck_ev[i].jump, ck_ev[i].level);
    SDL_UnlockAudioDevice(dev);
}

static void aq_put_raw(const short *pcm, unsigned long n)
{
    unsigned long i, w;
    SDL_LockAudioDevice(dev);
    if (n > AQ - aq_n) n = AQ - aq_n;
    w = (aq_r + aq_n) & (AQ - 1);
    for (i = 0; i < n; i++) {
        aq[w * 2] = pcm[i * 2];
        aq[w * 2 + 1] = pcm[i * 2 + 1];
        w = (w + 1) & (AQ - 1);
    }
    aq_n += n;
    SDL_UnlockAudioDevice(dev);
}

/* a song's frames into the queue, at the device's rate */
static void aq_put(const short *pcm, unsigned long n)
{
    static short tmp[4096 * 2];
    int got;
    if (!conv) { aq_put_raw(pcm, n); return; }
    SDL_AudioStreamPut(conv, pcm, (int)(n * 4));
    while ((got = SDL_AudioStreamGet(conv, tmp, sizeof(tmp))) > 0) aq_put_raw(tmp, (unsigned long)got / 4);
}

/* stop the sound without a click: the next FADE frames fade to nothing, the
   rest goes */
static void aq_clear(void)
{
    unsigned long i, k;
    if (!dev) { aq_n = 0; return; }
    SDL_LockAudioDevice(dev);
    k = aq_n < FADE * 5 ? aq_n : FADE * 5;          /* 40 ms: a soft end, not a tick */
    if (cb_left == 0 || cb_dry) k = 0;              /* paused or dry: already silent */
    cb_left = -1;
    for (i = 0; i < k; i++) {
        unsigned long p = (aq_r + i) & (AQ - 1);
        long g = (long)((unsigned long long)(k - i) * (k - i) * 4096 / ((unsigned long long)k * k));   /* a curve down to 0 */
        aq[p * 2] = (short)(aq[p * 2] * g / 4096);
        aq[p * 2 + 1] = (short)(aq[p * 2 + 1] * g / 4096);
    }
    aq_n = k;
    cb_go = k > 0;                  /* (the faded end plays, then dry for the next) */
    cb_tail = k;
    if (!k) { cb_dry = 1; cb_go = 0; }
    ck_mark = 1;
    SDL_UnlockAudioDevice(dev);
    if (conv) SDL_AudioStreamClear(conv);
}

/* pausing: fade the next frames out, let them play, then stop the device */
static void dev_pause(int on)
{
    if (!dev || on == dev_paused) return;
    if (on) {
        unsigned long i, k;
        SDL_LockAudioDevice(dev);
        k = aq_n < FADE ? aq_n : FADE;
        for (i = 0; i < k; i++) {
            unsigned long p = (aq_r + i) & (AQ - 1);
            int g = (int)(FADE - FADE * i / k);
            aq[p * 2] = (short)(aq[p * 2] * g / FADE);
            aq[p * 2 + 1] = (short)(aq[p * 2 + 1] * g / FADE);
        }
        /* the frames after those wait, silent until the fade in */
        cb_left = (long)k;
        SDL_UnlockAudioDevice(dev);
        SDL_Delay((Uint32)(k * 1000 / (dev_rate ? dev_rate : 44100) + dev_buf * 1000 / (dev_rate ? dev_rate : 44100) + 5));
        SDL_LockAudioDevice(dev);
        cb_ramp = 0;                /* fade in on the way back */
        SDL_UnlockAudioDevice(dev);
        SDL_PauseAudioDevice(dev, 1);
    } else {
        SDL_LockAudioDevice(dev);
        cb_left = -1;
        SDL_UnlockAudioDevice(dev);
        SDL_PauseAudioDevice(dev, 0);
    }
    dev_paused = on;
}

/* the device opens once, at its own rate (no closing and opening between
   songs: that pops); a song at another rate goes through conv */
static int open_audio(unsigned long rate)
{
    SDL_AudioSpec want, have;
    if (!dev) {
        memset(&want, 0, sizeof(want));
        want.freq = 48000;
        want.format = AUDIO_S16SYS;
        want.channels = 2;
#ifdef __ANDROID__
        /* on a phone, longer: the sound thread was kept waiting up to ~60 ms
           at a song's start (the phone busy with the new cover and the
           notification), longer than two 1024-frame buffers last (43 ms): the
           phone ran out of sound for a moment, the click on every song. 4096
           frames twice is 170 ms; the visualiser allows for it */
        want.samples = 4096;
#else
        want.samples = 1024;            /* short: the visualiser stays close to what is heard */
#endif
        want.callback = audio_cb;
        dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_SAMPLES_CHANGE | SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
        if (!dev) return 0;
        if (have.format != AUDIO_S16SYS || have.channels != 2) {    /* (SDL converts these itself) */
            SDL_CloseAudioDevice(dev);
            dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_SAMPLES_CHANGE);
            if (!dev) return 0;
        }
        aq_n = 0;
        dev_buf = have.samples;
        dev_rate = (unsigned long)have.freq;
        cb_refill = dev_rate / 4;           /* a quarter second in the queue before sound */
        cb_dry = 1;
        dev_paused = 1;
        cb_ramp = FIN;
        cb_left = -1;
        {
            int j;
            for (j = 0; j < FIN; j++) fin_tab[j] = (short)(32767 * (0.5 - 0.5 * cos(3.14159265358979 * j / FIN)));
        }
        src_rate = 0;
        if (!paused) { SDL_PauseAudioDevice(dev, 0); dev_paused = 0; }
    }
    if (rate != src_rate) {
        if (conv) { SDL_FreeAudioStream(conv); conv = NULL; }
        if (rate != dev_rate) conv = SDL_NewAudioStream(AUDIO_S16SYS, 2, (int)rate, AUDIO_S16SYS, 2, (int)dev_rate);
        src_rate = rate;
    }
    return 1;
}

/* what is still to be heard, in the song's frames */
static unsigned long queued_frames(void)
{
    if (!dev) return 0;
    return dev_rate && src_rate && src_rate != dev_rate ? (unsigned long)((unsigned long long)aq_n * src_rate / dev_rate) : aq_n;
}

static short clip16(mad_fixed_t s)
{
    s += 1L << (MAD_F_FRACBITS - 16);
    if (s >= MAD_F_ONE) s = MAD_F_ONE - 1;
    else if (s < -MAD_F_ONE) s = -MAD_F_ONE;
    return (short)(s >> (MAD_F_FRACBITS + 1 - 16));
}

/* ---- playing one location ----------------------------------------------- */

#define INBUF 32768

/* ---- AAC and the rest, through the phone's decoder (daac.c) ------------- */

struct AacDl { const char *url; char path[1300]; volatile int pct, done, result; };

static int aac_dl_thread(void *ud)
{
    struct AacDl *d = ud;
    d->result = aw_http_download(d->url, d->path, &d->pct, &abort_flag);
    d->done = 1;
    return 0;
}

/* waits ms (less if a command comes); 1 if one came */
static int wait_or_cmd(unsigned long ms)
{
    unsigned long t = 0;
    while (t < ms) { if (pending()) return 1; SDL_Delay(50); t += 50; }
    return pending();
}

static int play_aac(const char *url)
{
    short *pcm = malloc(2048 * 2 * sizeof(short));
    unsigned long rate = 44100, dur = 0, base_ms = 0, frames_base;
    const char *loc = url;
    struct AacDl dl;
    int started = 0, ramp = 0, result = 0, remote = !aw_strnicmp(url, "http", 4);
    unsigned long last_at = 0;
    long n, i;
    if (!pcm) { set_state(PS_ERROR, "Out of memory"); return -1; }
    if (remote && !aac_streams()) {
        /* iOS decodes files: the episode comes down first, into the cache */
        SDL_Thread *t;
        memset(&dl, 0, sizeof(dl));
        dl.url = url;
        snprintf(dl.path, sizeof(dl.path), "%saac-cache.m4a", aw_pref_dir());
        t = SDL_CreateThread(aac_dl_thread, "AmiWave AAC download", &dl);
        if (!t) { free(pcm); set_state(PS_ERROR, "Can't start the download"); return -1; }
        while (!dl.done) {
            char m[64];
            snprintf(m, sizeof(m), "Loading the episode... %d%%", dl.pct);
            set_state(PS_BUFFERING, m);
            SDL_Delay(200);
        }
        SDL_WaitThread(t, NULL);
        if (pending()) { free(pcm); return 0; }
        if (dl.result) { free(pcm); set_state(PS_ERROR, "The episode didn't download"); return -1; }
        loc = dl.path;
    }
    {
        int tries, ok = 0;
        for (tries = 0; tries < (remote && loc == url ? 5 : 1) && !pending(); tries++) {
            if (tries) { set_state(PS_CONNECTING, "Connecting again..."); if (wait_or_cmd(1000u << tries)) break; }
            if (aac_open(loc, &rate, &dur)) { ok = 1; break; }
        }
        if (!ok) {
            free(pcm);
            if (pending()) return 0;
            set_state(PS_ERROR, remote ? "Can't reach the episode" : "Can't play this file");
            return -1;
        }
    }
    SDL_LockMutex(lk);
    aw_strlcpy(st.loc, url, sizeof(st.loc));
    st.title[0] = st.artist[0] = 0;     /* the list's name shows */
    st.duration_ms = dur;
    st.seekable = dur > 0;
    st.stream = 0;
    st.elapsed_ms = 0;
    st.bitrate = 0;
    st.seq++;
    SDL_UnlockMutex(lk);
    if (dev) aq_clear();
    frames_base = vis_written;
    for (;;) {
        if (pending()) { result = 0; break; }
        if (paused) { dev_pause(1); SDL_Delay(20); continue; }
        dev_pause(0);
        if (seek_req >= 0 && dur) {
            long pm = seek_req;
            seek_req = -1;
            base_ms = (unsigned long)((unsigned long long)dur * (unsigned long)pm / 100000);
            aac_seek(base_ms);
            if (dev) aq_clear();
            frames_base = vis_written;
            ramp = 0;
        }
        n = aac_read(pcm, 1152, &rate);
        if (remote && loc == url && started && (n < 0 || (n == 0 && dur > 0 && st.elapsed_ms + 15000 < dur)) &&
            st.elapsed_ms > last_at + 2000) {       /* (not again with nothing played since) */
            /* the connection broke (or ended early): open it again where it
               was, quietly, for as long as it takes (a few minutes) */
            unsigned long at = st.elapsed_ms, wait = 1000;
            last_at = at;
            int tries, ok = 0;
            aac_close();
            for (tries = 0; tries < 40 && !pending(); tries++) {
                set_state(PS_BUFFERING, "Reconnecting...");
                if (wait_or_cmd(tries ? wait : 300)) break;
                if (wait < 8000) wait *= 2;
                if (aac_open(loc, &rate, &dur)) { ok = 1; break; }
            }
            if (pending()) { result = 0; break; }
            if (!ok) { set_state(PS_ERROR, "The connection was lost"); result = -1; break; }
            if (at > 1500) aac_seek(at - 1500);     /* a moment back: nothing missed */
            base_ms = at > 1500 ? at - 1500 : 0;
            if (dev) aq_clear();
            frames_base = vis_written;
            ramp = 0;
            SDL_LockMutex(lk);
            st.state = PS_PLAYING;
            st.message[0] = 0;
            st.seq++;
            SDL_UnlockMutex(lk);
            continue;
        }
        if (n < 0) { set_state(PS_ERROR, started ? "The sound broke off" : "Can't play this file"); result = -1; break; }
        if (n == 0) {           /* the end: let the queue play out */
            while (queued_frames() > 0 && !pending()) { cb_go = 1; SDL_Delay(20); }
            result = pending() ? 0 : 1;
            break;
        }
        if (!open_audio(rate)) { set_state(PS_ERROR, "No sound output"); result = -1; break; }
        if (!started) {
            started = 1;
            SDL_LockMutex(lk);
            st.state = PS_PLAYING;
            st.message[0] = 0;
            st.rate = rate;
            st.seq++;
            SDL_UnlockMutex(lk);
        }
        {
            int vol = volume;
            SDL_LockMutex(lk);
            for (i = 0; i < n; i++) {
                short a = pcm[i * 2], b = pcm[i * 2 + 1];
                if (ramp < 512) { a = (short)(a * ramp / 512); b = (short)(b * ramp / 512); ramp++; }
                visr[(vis_written + i) % VIS_RING] = (short)(((int)a + b) / 2);
                pcm[i * 2] = (short)(a * vol / 64);
                pcm[i * 2 + 1] = (short)(b * vol / 64);
            }
            vis_written += (unsigned long)n;
            SDL_UnlockMutex(lk);
        }
        aq_put(pcm, (unsigned long)n);
        while (queued_frames() > src_rate * 6 / 10 && !pending() && !paused && seek_req < 0) SDL_Delay(10);
        SDL_LockMutex(lk);
        {
            unsigned long played = vis_written - frames_base - queued_frames();
            st.elapsed_ms = base_ms + (unsigned long)((unsigned long long)played * 1000 / (src_rate ? src_rate : 44100));
        }
        SDL_UnlockMutex(lk);
    }
    aac_close();
    free(pcm);
    return result;
}

/* 1: played to the end; 0: stopped by a command; -1: failed */
static int play_one(const char *url)
{
    struct DSource src;
    struct mad_stream ms;
    struct mad_frame mf;
    struct mad_synth msy;
    unsigned char *in = malloc(INBUF + MAD_BUFFER_GUARD);
    short *pcm = malloc(1152 * 2 * sizeof(short));
    unsigned long base_ms = 0, frames_base = 0, t_dec = 0, t_win = SDL_GetTicks(), audio_ms = 0;
    int eof = 0, result = 0, started = 0, r;
    int ramp = 0;                   /* a fade in over the first 10 ms (start, seek): no click */
    int lock = 0, odd = 0;          /* frames in a row that agree; ones that don't, since */
    const unsigned char *exp_next = NULL;   /* where the next frame should start (NULL: not known) */
    int skipped = 0;
    int reconn = 0;                 /* showing "Reconnecting..." */
    unsigned lk_rate = 0, lk_layer = 0, lk_mode = 0;
    long remain = 0;

    if (!in || !pcm) { free(in); free(pcm); set_state(PS_ERROR, "Out of memory"); return -1; }
    if (!strncmp(url, "pcast:", 6)) {   /* a podcast episode: the phone's decoder, which can seek */
        free(in); free(pcm);
        set_state(PS_CONNECTING, "Connecting...");
        return play_aac(url + 6);
    }
    if (!aw_strnicmp(url, "http", 4)) set_state(PS_CONNECTING, "Connecting...");
    r = dsrc_open(&src, url, &abort_flag);
    if (r) {
        if (r == -2) { dsrc_close(&src); free(in); free(pcm); return 0; }
        set_state(PS_ERROR, src.error[0] ? src.error : "Can't open it");
        dsrc_close(&src);
        free(in); free(pcm);
        return -1;
    }
    SDL_LockMutex(lk);
    aw_strlcpy(st.loc, url, sizeof(st.loc));
    aw_strlcpy(st.title, src.title, sizeof(st.title));
    aw_strlcpy(st.artist, src.artist, sizeof(st.artist));
    st.duration_ms = src.seekable ? src.mi.duration_ms : 0;
    st.seekable = src.seekable;
    st.stream = src.is_net;
    st.elapsed_ms = 0;
    st.bitrate = src.bitrate;
    st.seq++;
    SDL_UnlockMutex(lk);

    mad_stream_init(&ms);
    mad_frame_init(&mf);
    mad_synth_init(&msy);
    if (dev) aq_clear();
    frames_base = vis_written;

    for (;;) {
        unsigned int i, n;
        unsigned long t0;
        if (pending()) { result = 0; break; }
        if (paused) {
            dev_pause(1);
            SDL_Delay(20);
            if (src.is_net && dsrc_buffered(&src) > 200 * 1024) { /* a long pause on the radio: it goes on */ }
            continue;
        }
        dev_pause(0);
        if (seek_req >= 0) {
            long pm = seek_req;
            seek_req = -1;
            if (src.seekable && dsrc_seek(&src, pm) == 0) {
                mad_frame_finish(&mf); mad_stream_finish(&ms); mad_synth_finish(&msy);
                mad_stream_init(&ms); mad_frame_init(&mf); mad_synth_init(&msy);
                remain = 0;
                eof = 0;
                if (dev) aq_clear();
                base_ms = (unsigned long)((unsigned long long)src.mi.duration_ms * (unsigned long)pm / 100000);
                ramp = 0;
                lock = 0;
                frames_base = vis_written;
            }
        }
        /* refill */
        if (ms.buffer == NULL || ms.error == MAD_ERROR_BUFLEN) {
            long got;
            if (eof) {
                /* all decoded: let the queue play out */
                while (queued_frames() > 0 && !pending()) { cb_go = 1; SDL_Delay(20); }
                result = pending() ? 0 : 1;
                break;
            }
            if (ms.next_frame) {
                remain = (long)(ms.bufend - ms.next_frame);
                if (exp_next) exp_next = exp_next == ms.next_frame ? in : NULL;
                memmove(in, ms.next_frame, (size_t)remain);
            } else { remain = 0; exp_next = NULL; }
            if (started && src.is_net && dsrc_retrying(&src) && dsrc_buffered(&src) == 0 && !reconn) {
                reconn = 1;         /* the read-ahead ran out while it connects again */
                set_state(PS_BUFFERING, "Reconnecting...");
            }
            got = dsrc_read(&src, in + remain, INBUF - remain, &abort_flag);
            if (reconn && got > 0) {
                reconn = 0;
                SDL_LockMutex(lk);
                st.state = PS_PLAYING;
                st.message[0] = 0;
                st.seq++;
                SDL_UnlockMutex(lk);
            }
            while (!started && remain == 0 && got > 0 && got < 16) {     /* enough to tell what it is */
                long more = dsrc_read(&src, in + got, INBUF - got, &abort_flag);
                if (more <= 0) break;
                got += more;
            }
            if (got == -2) { result = 0; break; }
            if (got < 0) {
                if (started) { set_state(PS_ERROR, src.error[0] ? src.error : "The stream broke off"); result = -1; }
                else { set_state(PS_ERROR, src.error[0] ? src.error : "Can't read it"); result = -1; }
                break;
            }
            if (!started && remain == 0 && got >= 12 && (!memcmp(in + 4, "ftyp", 4) || !memcmp(in, "ADIF", 4) ||
                                                        !memcmp(in, "OggS", 4) || !memcmp(in, "fLaC", 4) ||
                                                        (in[0] == 0xFF && (in[1] & 0xF6) == 0xF0))) {    /* ADTS AAC */
                /* not MP3: AAC in an MP4 (.m4a, many podcasts), Ogg, FLAC: the
                   phone's own decoder */
                if (aac_available()) { result = 2; break; }
                set_state(PS_ERROR, !memcmp(in + 4, "ftyp", 4) || !memcmp(in, "ADIF", 4) ?
                          "This is AAC (.m4a): AmiWave plays MP3 only" : "Not an MP3: AmiWave plays MP3 only");
                result = -1;
                break;
            }
            if (got == 0) { memset(in + remain, 0, MAD_BUFFER_GUARD); got = MAD_BUFFER_GUARD; eof = 1; }
            mad_stream_buffer(&ms, in, (unsigned long)(remain + got));
            ms.error = MAD_ERROR_NONE;
        }
        t0 = SDL_GetTicks();
        eq_refresh(mf.header.samplerate ? mf.header.samplerate : 44100);
        if (mad_frame_decode(&mf, &ms)) {
            if (ms.error == MAD_ERROR_BUFLEN) continue;
            if (ms.error == MAD_ERROR_BADDATAPTR) { exp_next = ms.next_frame; continue; }   /* a real frame, its reservoir not there */
            if (MAD_RECOVERABLE(ms.error)) { if (lock < 3) { lock = 0; skipped++; } continue; }
            set_state(PS_ERROR, "MP3 decoding error");
            result = -1;
            break;
        }
        /* only frames that look like the song's: at the start, two in a row
           alike first (leftover tag data can hold something that looks like
           a frame and decodes as noise); later, a lone odd one is skipped */
        /* at the start: three in a row, each right after the one before (not
           found by searching through other bytes), before any is played */
        {
            int joined = !exp_next || ms.this_frame == exp_next;
            exp_next = ms.next_frame;
            if (lock < 3 && !joined) { lock = 0; skipped++; continue; }
        }
        if (mf.header.samplerate != lk_rate || (unsigned)mf.header.layer != lk_layer || (MAD_NCHANNELS(&mf.header) == 1) != (lk_mode == 1)) {
            if (lock >= 3 && ++odd < 3) continue;
            skipped++;
            lk_rate = mf.header.samplerate; lk_layer = (unsigned)mf.header.layer; lk_mode = MAD_NCHANNELS(&mf.header) == 1;
            lock = 1;
            odd = 0;
            continue;
        }
        odd = 0;
        if (lock < 3) {
            lock++;
            if (lock < 3) { skipped++; continue; }
            player_note_start(skipped);
        }
        mad_synth_frame(&msy, &mf);
        t_dec += SDL_GetTicks() - t0;
        if (!open_audio(mf.header.samplerate)) { set_state(PS_ERROR, "No sound output"); result = -1; break; }
        if (!started) {
            started = 1;
            SDL_LockMutex(lk);
            st.state = PS_PLAYING;
            st.message[0] = 0;
            st.rate = mf.header.samplerate;
            if (!st.bitrate || !src.is_net) st.bitrate = mf.header.bitrate / 1000;
            st.seq++;
            SDL_UnlockMutex(lk);
        }
        n = msy.pcm.length;
        {
            const mad_fixed_t *l = msy.pcm.samples[0];
            const mad_fixed_t *rr = msy.pcm.channels == 2 ? msy.pcm.samples[1] : msy.pcm.samples[0];
            int vol = volume;
            SDL_LockMutex(lk);
            for (i = 0; i < n; i++) {
                short a = clip16(l[i]), b = clip16(rr[i]);
                if (ramp < 512) { a = (short)(a * ramp / 512); b = (short)(b * ramp / 512); ramp++; }
                visr[(vis_written + i) % VIS_RING] = (short)(((int)a + b) / 2);
                pcm[i * 2] = (short)(a * vol / 64);
                pcm[i * 2 + 1] = (short)(b * vol / 64);
            }
            vis_written += n;
            SDL_UnlockMutex(lk);
        }
        aq_put(pcm, n);
        {   /* AW_DUMP=file: a copy of what is played, for testing */
            static FILE *dump;
            static int tried;
            if (!tried) { const char *d = getenv("AW_DUMP"); tried = 1; if (d) dump = fopen(d, "wb"); }
            if (dump) { fwrite(pcm, 4, (size_t)n, dump); fflush(dump); }
        }
        audio_ms += n * 1000 / (mf.header.samplerate ? mf.header.samplerate : 44100);
        /* stay about a third of a second ahead */
        while (queued_frames() > src_rate * 6 / 10 && !pending() && !paused && seek_req < 0) SDL_Delay(10);
        SDL_LockMutex(lk);
        {
            unsigned long played = vis_written - frames_base - queued_frames();
            st.elapsed_ms = base_ms + (unsigned long)((unsigned long long)played * 1000 / (src_rate ? src_rate : 44100));
        }
        if (src.is_net) {
            SDL_LockMutex(src.lock);
            if (src.info_changed) {
                aw_strlcpy(st.title, src.title, sizeof(st.title));
                aw_strlcpy(st.artist, src.artist, sizeof(st.artist));
                src.info_changed = 0;
                st.seq++;
            }
            st.net_kb = src.rcount / 1024;
            SDL_UnlockMutex(src.lock);
        }
        if (SDL_GetTicks() - t_win >= 1000) {
            unsigned long span = SDL_GetTicks() - t_win;
            st.dec_pct = (int)(t_dec * 100 / (span ? span : 1));
            t_dec = 0;
            t_win = SDL_GetTicks();
        }
        SDL_UnlockMutex(lk);
    }
    mad_synth_finish(&msy);
    mad_frame_finish(&mf);
    mad_stream_finish(&ms);
    dsrc_close(&src);
    free(in);
    free(pcm);
    (void)audio_ms;
    if (result == 2) result = play_aac(url);
    return result;
}

static int thread_main(void *ud)
{
    (void)ud;
    /* ahead of the picture work and the cover decoding: the sound must never
       wait (a decoder that falls behind starves the device: a buzz) */
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    for (;;) {
        int c, r;
        char url[1024];
        SDL_LockMutex(lk);
        while (cmd == C_NONE) SDL_CondWait(cv, lk);
        c = cmd;
        cmd = C_NONE;
        abort_flag = 0;
        aw_strlcpy(url, cmd_url, sizeof(url));
        SDL_UnlockMutex(lk);
        if (c == C_QUIT) break;
        SDL_LockMutex(lk);
        st.title[0] = st.artist[0] = 0;
        st.loc[0] = 0;
        st.duration_ms = 0;
        st.seekable = 0;
        st.seq++;
        SDL_UnlockMutex(lk);
        if (c == C_STOP) {
            if (dev) aq_clear();
            set_state(PS_STOPPED, NULL);
            continue;
        }
        r = play_one(url);
        if (dev && pending()) aq_clear();
        SDL_LockMutex(lk);
        if (r == 1) { st.state = PS_STOPPED; st.finished = 1; st.seq++; }
        else if (r == 0 && cmd == C_NONE) { st.state = PS_STOPPED; st.seq++; }
        SDL_UnlockMutex(lk);
    }
    if (dev) SDL_CloseAudioDevice(dev);
    dev = 0;
    return 0;
}

/* ---- the GUI's side ----------------------------------------------------- */

void player_init(void)
{
    lk = SDL_CreateMutex();
    cv = SDL_CreateCond();
    th = SDL_CreateThread(thread_main, "AmiWave Player", NULL);
}

static void send(int c, const char *url)
{
    SDL_LockMutex(lk);
    cmd = c;
    if (url) aw_strlcpy(cmd_url, url, sizeof(cmd_url));
    abort_flag = 1;
    st.finished = 0;
    SDL_CondSignal(cv);
    SDL_UnlockMutex(lk);
}

void player_quit(void)
{
    if (!th) return;
    send(C_QUIT, NULL);
    SDL_WaitThread(th, NULL);
    th = NULL;
}

void player_play(const char *location) { paused = 0; seek_req = -1; send(C_PLAY, location); }
void player_stop(void) { paused = 0; send(C_STOP, NULL); }
void player_pause(int on)
{
    paused = on;
    SDL_LockMutex(lk);
    if (st.state == PS_PLAYING && on) st.state = PS_PAUSED;
    else if (st.state == PS_PAUSED && !on) st.state = PS_PLAYING;
    st.seq++;
    SDL_UnlockMutex(lk);
}
void player_seek(int permille) { seek_req = permille < 0 ? 0 : permille > 1000 ? 100000 : permille * 100L; }

/* to a time, ms (skipping 15 s): needs the length */
void player_seek_ms(long ms, unsigned long duration_ms)
{
    if (!duration_ms) return;
    if (ms < 0) ms = 0;
    if ((unsigned long)ms >= duration_ms) ms = (long)duration_ms - 500;
    seek_req = (long)((unsigned long long)ms * 100000 / duration_ms);
}
void player_volume(int v) { volume = v < 0 ? 0 : v > 64 ? 64 : v; }

void player_eq(int on, const signed char *bands, int pre)
{
    SDL_LockMutex(lk);
    eq_on = on;
    memcpy(eq_band, bands, 10);
    eq_pre = pre;
    eq_seq++;
    SDL_UnlockMutex(lk);
}

void player_get(struct DPlayerState *out)
{
    SDL_LockMutex(lk);
    *out = st;
    SDL_UnlockMutex(lk);
}

/* what comes after the device's buffer before it's heard (the phone's own
   mixing, Bluetooth), in ms: set by the app (Android asks the system), plus
   the person's own nudge; negative: the pictures later still */
static volatile long out_lat_ms;
void player_out_latency(long ms) { out_lat_ms = ms; }

int player_vis(short *out)
{
    unsigned long end, q, r = src_rate ? src_rate : 44100;
    long lat;
    int i;
    SDL_LockMutex(lk);
    /* what is being heard now: behind what was decoded by what is still
       queued, by the device's own buffer and by what comes after it */
    lat = (long)((unsigned long long)dev_buf * r / (dev_rate ? dev_rate : r)) + out_lat_ms * (long)r / 1000;
    if (cb_dry) lat = 0;            /* (held: nothing of the queue is heard yet) */
    q = queued_frames() + (lat > 0 ? (unsigned long)lat : 0);
    end = vis_written > q ? vis_written - q : 0;
    if (st.state != PS_PLAYING || end < 256) {
        SDL_UnlockMutex(lk);
        memset(out, 0, 256 * sizeof(short));
        return 0;
    }
    for (i = 0; i < 256; i++) out[i] = visr[(end - 256 + i) % VIS_RING];
    SDL_UnlockMutex(lk);
    return 1;
}
