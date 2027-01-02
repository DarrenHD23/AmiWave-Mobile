/* AmiWave on Android: the music library and content:// files, through
   AmiWaveActivity's Java methods */
#ifdef __ANDROID__
#include <jni.h>
#include <stdio.h>
#include <string.h>
#include "aw.h"

static jclass act_class(JNIEnv *env, jobject *act)
{
    *act = (jobject)SDL_AndroidGetActivity();
    return *act ? (*env)->GetObjectClass(env, *act) : NULL;
}

int aw_android_has_audio_permission(void)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    int ok = 0;
    if (!c) return 0;
    m = (*env)->GetStaticMethodID(env, c, "hasAudioPermission", "()Z");
    if (m) ok = (*env)->CallStaticBooleanMethod(env, c, m) ? 1 : 0;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); ok = 0; }
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
    return ok;
}

/* the back button on the player: to the home screen, still playing */
void aw_android_background(void)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    if (!c) return;
    m = (*env)->GetStaticMethodID(env, c, "goBack", "()V");
    if (m) (*env)->CallStaticVoidMethod(env, c, m);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
}

void aw_android_bar_colors(unsigned nav, unsigned status)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    if (!c) return;
    m = (*env)->GetStaticMethodID(env, c, "setBarColors", "(II)V");
    if (m) (*env)->CallStaticVoidMethod(env, c, m, (jint)nav, (jint)status);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
}

/* what's playing, for the notification, the lock screen and Bluetooth
   (AwMedia); Latin-1 text. state: 0 stopped, 1 playing, 2 paused, 3 connecting */
void aw_android_media_update(const char *title, const char *artist, int state, long dur_ms, long pos_ms)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    char t8[700], a8[700];
    jstring jt, ja;
    if (!c) return;
    aw_latin1_to_utf8(t8, title ? title : "", sizeof(t8));
    aw_latin1_to_utf8(a8, artist ? artist : "", sizeof(a8));
    jt = (*env)->NewStringUTF(env, t8);
    ja = (*env)->NewStringUTF(env, a8);
    m = (*env)->GetStaticMethodID(env, c, "mediaUpdate", "(Ljava/lang/String;Ljava/lang/String;IJJ)V");
    if (m && jt && ja) (*env)->CallStaticVoidMethod(env, c, m, jt, ja, (jint)state, (jlong)dur_ms, (jlong)pos_ms);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (jt) (*env)->DeleteLocalRef(env, jt);
    if (ja) (*env)->DeleteLocalRef(env, ja);
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
}

/* the cover (size x size, 0xFFRRGGBB), or NULL for none */
void aw_android_media_art(const uint32_t *px, int size)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    jintArray arr = NULL;
    if (!c) return;
    if (px) {
        arr = (*env)->NewIntArray(env, size * size);
        if (arr) (*env)->SetIntArrayRegion(env, arr, 0, size * size, (const jint *)px);
    }
    m = (*env)->GetStaticMethodID(env, c, "mediaArt", "([II)V");
    if (m) (*env)->CallStaticVoidMethod(env, c, m, arr, (jint)size);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (arr) (*env)->DeleteLocalRef(env, arr);
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
}

/* Android's output delay after AmiWave's buffer, in ms (-1: not known) */
int aw_android_out_latency(void)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    int r = -1;
    if (!c) return -1;
    m = (*env)->GetStaticMethodID(env, c, "outputLatencyMs", "()I");
    if (m) r = (int)(*env)->CallStaticIntMethod(env, c, m);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); r = -1; }
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
    return r;
}

/* a button pressed there: cmd | arg << 8 (0: none) */
long long aw_android_media_poll(void)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    long long r = 0;
    if (!c) return 0;
    m = (*env)->GetStaticMethodID(env, c, "mediaPoll", "()J");
    if (m) r = (long long)(*env)->CallStaticLongMethod(env, c, m);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); r = 0; }
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
    return r;
}

/* each MP3 Android knows of: add(uri, name) */
int aw_android_list_audio(void (*add)(const char *uri, const char *name))
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    jobjectArray arr;
    int i, n = 0, len;
    if (!c) return 0;
    m = (*env)->GetStaticMethodID(env, c, "listAudio", "()[Ljava/lang/String;");
    arr = m ? (jobjectArray)(*env)->CallStaticObjectMethod(env, c, m) : NULL;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); arr = NULL; }
    if (arr) {
        len = (*env)->GetArrayLength(env, arr);
        for (i = 0; i < len; i++) {
            jstring s = (jstring)(*env)->GetObjectArrayElement(env, arr, i);
            const char *u = s ? (*env)->GetStringUTFChars(env, s, NULL) : NULL;
            if (u) {
                char line[2048], *tab;
                aw_strlcpy(line, u, sizeof(line));
                tab = strchr(line, '\t');
                if (tab) *tab++ = 0;
                add(line, tab ? tab : "");
                n++;
                (*env)->ReleaseStringUTFChars(env, s, u);
            }
            if (s) (*env)->DeleteLocalRef(env, s);
        }
        (*env)->DeleteLocalRef(env, arr);
    }
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
    return n;
}

/* a content:// address opened for reading */
SDL_RWops *aw_android_open(const char *uri)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act;
    jclass c = act_class(env, &act);
    jmethodID m;
    jstring js;
    int fd = -1;
    FILE *f;
    if (!c) return NULL;
    m = (*env)->GetStaticMethodID(env, c, "openFd", "(Ljava/lang/String;)I");
    js = (*env)->NewStringUTF(env, uri);
    if (m && js) fd = (*env)->CallStaticIntMethod(env, c, m, js);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); fd = -1; }
    if (js) (*env)->DeleteLocalRef(env, js);
    (*env)->DeleteLocalRef(env, c);
    (*env)->DeleteLocalRef(env, act);
    if (fd < 0) return NULL;
    f = fdopen(fd, "rb");
    if (!f) return NULL;
    return SDL_RWFromFP(f, SDL_TRUE);
}
#endif

/* ---- a crash's report, for the next start: crash.txt in the settings
   folder (the signal, what AmiWave was doing, and where in the code) ---- */
#ifdef __ANDROID__
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <unwind.h>
#include <stdlib.h>

static char crash_path[1100];
static volatile char crumb[400];
static struct sigaction old_sa[32];

void aw_crumb(const char *s)
{
    int i;
    for (i = 0; s && s[i] && i < (int)sizeof(crumb) - 1; i++) crumb[i] = s[i];
    crumb[i] = 0;
}

static void wr(int fd, const char *s) { if (s) write(fd, s, strlen(s)); }
static void wr_hex(int fd, unsigned long v)
{
    char b[24];
    int i = 22;
    b[23] = 0;
    do { b[i--] = "0123456789abcdef"[v & 15]; v >>= 4; } while (v && i > 1);
    b[i--] = 'x'; b[i] = '0';
    wr(fd, b + i);
}

struct Bt { int fd, n; };
static _Unwind_Reason_Code bt_one(struct _Unwind_Context *ctx, void *ud)
{
    struct Bt *b = ud;
    uintptr_t pc = _Unwind_GetIP(ctx);
    Dl_info di;
    if (!pc || b->n++ > 40) return _URC_END_OF_STACK;
    wr(b->fd, "  ");
    if (dladdr((void *)pc, &di) && di.dli_fname) {
        const char *f = strrchr(di.dli_fname, '/');
        wr(b->fd, f ? f + 1 : di.dli_fname);
        wr(b->fd, " +");
        wr_hex(b->fd, (unsigned long)(pc - (uintptr_t)di.dli_fbase));
        if (di.dli_sname) { wr(b->fd, " "); wr(b->fd, di.dli_sname); }
    } else wr_hex(b->fd, (unsigned long)pc);
    wr(b->fd, "\n");
    return _URC_NO_REASON;
}

static void on_crash(int sig, siginfo_t *si, void *uc)
{
    int fd = open(crash_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    (void)uc;
    if (fd >= 0) {
        struct Bt b;
        wr(fd, "AmiWave " AW_VERSION " stopped: signal ");
        wr(fd, sig == SIGSEGV ? "SEGV" : sig == SIGABRT ? "ABRT" : sig == SIGBUS ? "BUS" : sig == SIGFPE ? "FPE" : sig == SIGILL ? "ILL" : "?");
        wr(fd, " at ");
        wr_hex(fd, (unsigned long)(si ? si->si_addr : 0));
        wr(fd, "\ndoing: ");
        wr(fd, (const char *)crumb);
        wr(fd, "\nwhere:\n");
        b.fd = fd; b.n = 0;
        _Unwind_Backtrace(bt_one, &b);
        close(fd);
    }
    sigaction(sig, &old_sa[sig], NULL);     /* then Android's own handling */
    raise(sig);
}

void aw_crash_install(const char *dir)
{
    static const int sigs[] = { SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL };
    static char altstack[65536];
    stack_t ss;
    struct sigaction sa;
    unsigned i;
    snprintf(crash_path, sizeof(crash_path), "%scrash.txt", dir);
    ss.ss_sp = altstack; ss.ss_size = sizeof(altstack); ss.ss_flags = 0;
    sigaltstack(&ss, NULL);
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = on_crash;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++) sigaction(sigs[i], &sa, &old_sa[sigs[i]]);
}
#endif
