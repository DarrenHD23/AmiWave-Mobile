/*
 * AmiWave Mobile: AAC (.m4a, the sound of many podcasts) and other formats
 * through the phone's own decoders, as 16-bit stereo frames.
 *   Android: MediaExtractor + MediaCodec (AacDecoder.java), for files,
 *            content:// and links (streamed, seekable).
 *   iOS:     Extended Audio File Services, for files: a link is downloaded
 *            first (dplayer.c does that).
 *   Elsewhere (the Linux preview): none.
 */
#include <stdio.h>
#include <string.h>
#include "aw.h"

#if defined(__ANDROID__)
#include <jni.h>

static jshortArray jbuf;            /* a global reference, AAC_MAX * 2 shorts */
#define AAC_MAX 2048

static jclass act_class(JNIEnv *env)
{
    jobject act = (jobject)SDL_AndroidGetActivity();
    jclass c = act ? (*env)->GetObjectClass(env, act) : NULL;
    if (act) (*env)->DeleteLocalRef(env, act);
    return c;
}

static int ok(JNIEnv *env)
{
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); return 0; }
    return 1;
}

int aac_available(void) { return 1; }
int aac_streams(void) { return 1; }

int aac_open(const char *loc, unsigned long *rate, unsigned long *duration_ms)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jclass c = act_class(env);
    jmethodID m;
    jstring s;
    jboolean r = 0;
    if (!c) return 0;
    m = (*env)->GetStaticMethodID(env, c, "aacOpen", "(Ljava/lang/String;)Z");
    s = (*env)->NewStringUTF(env, loc);
    if (m && s) r = (*env)->CallStaticBooleanMethod(env, c, m, s);
    if (s) (*env)->DeleteLocalRef(env, s);
    if (!ok(env)) r = 0;
    if (r) {
        m = (*env)->GetStaticMethodID(env, c, "aacRate", "()I");
        *rate = m ? (unsigned long)(*env)->CallStaticIntMethod(env, c, m) : 44100;
        m = (*env)->GetStaticMethodID(env, c, "aacDurationMs", "()J");
        *duration_ms = m ? (unsigned long)(*env)->CallStaticLongMethod(env, c, m) : 0;
        ok(env);
        if (!jbuf) {
            jshortArray a = (*env)->NewShortArray(env, AAC_MAX * 2);
            if (a) { jbuf = (jshortArray)(*env)->NewGlobalRef(env, a); (*env)->DeleteLocalRef(env, a); }
        }
    }
    (*env)->DeleteLocalRef(env, c);
    return r && jbuf ? 1 : 0;
}

long aac_read(short *pcm, long max_frames, unsigned long *rate)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jclass c = act_class(env);
    jmethodID m;
    jint n = -1;
    if (!c || !jbuf) return -1;
    if (max_frames > AAC_MAX) max_frames = AAC_MAX;
    m = (*env)->GetStaticMethodID(env, c, "aacRead", "([S)I");
    if (m) n = (*env)->CallStaticIntMethod(env, c, m, jbuf);
    if (!ok(env)) n = -1;
    if (n > max_frames) n = (jint)max_frames;
    if (n > 0) (*env)->GetShortArrayRegion(env, jbuf, 0, n * 2, pcm);
    m = (*env)->GetStaticMethodID(env, c, "aacRate", "()I");     /* (it can change after the start) */
    if (m) { jint r = (*env)->CallStaticIntMethod(env, c, m); if (r > 0) *rate = (unsigned long)r; }
    ok(env);
    (*env)->DeleteLocalRef(env, c);
    return n;
}

void aac_seek(unsigned long ms)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jclass c = act_class(env);
    jmethodID m;
    if (!c) return;
    m = (*env)->GetStaticMethodID(env, c, "aacSeek", "(J)V");
    if (m) (*env)->CallStaticVoidMethod(env, c, m, (jlong)ms);
    ok(env);
    (*env)->DeleteLocalRef(env, c);
}

void aac_close(void)
{
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jclass c = act_class(env);
    jmethodID m;
    if (!c) return;
    m = (*env)->GetStaticMethodID(env, c, "aacClose", "()V");
    if (m) (*env)->CallStaticVoidMethod(env, c, m);
    ok(env);
    (*env)->DeleteLocalRef(env, c);
}

#elif defined(AW_IOS)
#include <AudioToolbox/AudioToolbox.h>

static ExtAudioFileRef xf;
static double file_rate;

int aac_available(void) { return 1; }
int aac_streams(void) { return 0; }

int aac_open(const char *loc, unsigned long *rate, unsigned long *duration_ms)
{
    CFURLRef u;
    AudioStreamBasicDescription f, cli;
    UInt32 sz;
    SInt64 frames = 0;
    OSStatus e;
    aac_close();
    u = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)loc, (CFIndex)strlen(loc), false);
    if (!u) return 0;
    e = ExtAudioFileOpenURL(u, &xf);
    CFRelease(u);
    if (e != noErr || !xf) { xf = NULL; return 0; }
    sz = sizeof(f);
    memset(&f, 0, sizeof(f));
    if (ExtAudioFileGetProperty(xf, kExtAudioFileProperty_FileDataFormat, &sz, &f) != noErr || f.mSampleRate <= 0) { aac_close(); return 0; }
    file_rate = f.mSampleRate;
    memset(&cli, 0, sizeof(cli));
    cli.mSampleRate = f.mSampleRate;
    cli.mFormatID = kAudioFormatLinearPCM;
    cli.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    cli.mChannelsPerFrame = 2;
    cli.mBitsPerChannel = 16;
    cli.mFramesPerPacket = 1;
    cli.mBytesPerFrame = 4;
    cli.mBytesPerPacket = 4;
    if (ExtAudioFileSetProperty(xf, kExtAudioFileProperty_ClientDataFormat, sizeof(cli), &cli) != noErr) { aac_close(); return 0; }
    sz = sizeof(frames);
    if (ExtAudioFileGetProperty(xf, kExtAudioFileProperty_FileLengthFrames, &sz, &frames) != noErr) frames = 0;
    *rate = (unsigned long)(file_rate + 0.5);
    *duration_ms = (unsigned long)(frames * 1000.0 / file_rate);
    return 1;
}

long aac_read(short *pcm, long max_frames, unsigned long *rate)
{
    AudioBufferList abl;
    UInt32 n = (UInt32)max_frames;
    if (!xf) return -1;
    abl.mNumberBuffers = 1;
    abl.mBuffers[0].mNumberChannels = 2;
    abl.mBuffers[0].mDataByteSize = n * 4;
    abl.mBuffers[0].mData = pcm;
    if (ExtAudioFileRead(xf, &n, &abl) != noErr) return -1;
    *rate = (unsigned long)(file_rate + 0.5);
    return (long)n;
}

void aac_seek(unsigned long ms)
{
    if (xf) ExtAudioFileSeek(xf, (SInt64)(ms / 1000.0 * file_rate));
}

void aac_close(void)
{
    if (xf) ExtAudioFileDispose(xf);
    xf = NULL;
}

#else

int aac_available(void) { return 0; }
int aac_streams(void) { return 0; }
int aac_open(const char *loc, unsigned long *rate, unsigned long *duration_ms) { (void)loc; (void)rate; (void)duration_ms; return 0; }
long aac_read(short *pcm, long max_frames, unsigned long *rate) { (void)pcm; (void)max_frames; (void)rate; return -1; }
void aac_seek(unsigned long ms) { (void)ms; }
void aac_close(void) { }

#endif
