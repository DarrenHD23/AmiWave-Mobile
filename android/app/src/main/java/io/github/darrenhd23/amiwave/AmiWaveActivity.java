package io.github.darrenhd23.amiwave;

import android.Manifest;
import android.content.ContentResolver;
import android.content.ContentUris;
import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.provider.MediaStore;
import android.view.WindowManager;
import java.util.ArrayList;
import org.libsdl.app.SDL;
import org.libsdl.app.SDLActivity;

/* AmiWave on Android: SDL runs the C program (app/dmain.c). The C side
   calls these to find the music Android knows about and to open it: files
   in shared storage are read through Android's media library (content://),
   since apps can't simply list folders there any more. */
public class AmiWaveActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        /* a Java crash: its report (crash.txt), shown at the next start */
        final Thread.UncaughtExceptionHandler prev = Thread.getDefaultUncaughtExceptionHandler();
        final java.io.File crash = new java.io.File(getFilesDir(), "crash.txt");
        Thread.setDefaultUncaughtExceptionHandler(new Thread.UncaughtExceptionHandler() {
            public void uncaughtException(Thread t, Throwable e) {
                try {
                    java.io.PrintWriter w = new java.io.PrintWriter(new java.io.FileWriter(crash));
                    w.println("AmiWave stopped: " + e);
                    w.println("in thread: " + t.getName());
                    e.printStackTrace(w);
                    w.close();
                } catch (Throwable x) { }
                if (prev != null) prev.uncaughtException(t, e);
            }
        });
    }

    @Override
    protected void onDestroy() {
        /* closed for good (not just turned): the notification goes too */
        if (isFinishing()) AwMedia.hideNow();
        super.onDestroy();
    }

    static String audioPermission() {
        return Build.VERSION.SDK_INT >= 33 ? "android.permission.READ_MEDIA_AUDIO"
                                           : Manifest.permission.READ_EXTERNAL_STORAGE;
    }

    /* the system's navigation bar (and status bar) in AmiWave's colours, so
       no grey band shows under the tab bar */
    public static void setBarColors(final int nav, final int status) {
        final Context c = SDL.getContext();
        if (!(c instanceof Activity) || Build.VERSION.SDK_INT < 21) return;
        final Activity a = (Activity) c;
        a.runOnUiThread(new Runnable() { public void run() {
            try {
                a.getWindow().setNavigationBarColor(0xFF000000 | nav);
                a.getWindow().setStatusBarColor(0xFF000000 | status);
                /* light bars (light mode): dark icons on them */
                android.view.View d = a.getWindow().getDecorView();
                int f = d.getSystemUiVisibility();
                if (Build.VERSION.SDK_INT >= 23) f = light(status) ? f | 0x2000 : f & ~0x2000;     /* LIGHT_STATUS_BAR */
                if (Build.VERSION.SDK_INT >= 26) f = light(nav) ? f | 0x10 : f & ~0x10;            /* LIGHT_NAVIGATION_BAR */
                d.setSystemUiVisibility(f);
                if (Build.VERSION.SDK_INT >= 28) a.getWindow().setNavigationBarDividerColor(0xFF000000 | nav);
            } catch (Exception e) { }
        } });
    }

    private static boolean light(int c) {
        return ((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10 > 150;
    }

    /* what's playing, for the notification and the lock screen (AwMedia) */
    public static void mediaUpdate(String title, String artist, int state, long durMs, long posMs) {
        AwMedia.update(SDL.getContext(), title, artist, state, durMs, posMs);
    }
    public static void mediaArt(int[] px, int size) { AwMedia.setArt(px, size); }
    public static long mediaPoll() { return AwMedia.poll(); }

    /* how long after AmiWave's buffer the sound is heard (Android's mixer,
       the headphones; Bluetooth adds most), in ms: -1 not known */
    public static int outputLatencyMs() {
        try {
            android.media.AudioManager am = (android.media.AudioManager) SDL.getContext().getSystemService(android.content.Context.AUDIO_SERVICE);
            java.lang.reflect.Method m = android.media.AudioManager.class.getMethod("getOutputLatency", int.class);
            Object r = m.invoke(am, android.media.AudioManager.STREAM_MUSIC);
            int ms = r instanceof Integer ? (Integer) r : -1;
            if (ms >= 0 && ms < 2000) return ms;
        } catch (Throwable e) { }
        try {       /* not allowed: a guess from where the sound goes */
            android.media.AudioManager am = (android.media.AudioManager) SDL.getContext().getSystemService(android.content.Context.AUDIO_SERVICE);
            if (am.isBluetoothA2dpOn()) return 200;
            return 60;
        } catch (Throwable e) { }
        return -1;
    }

    /* the back button on the player: leave the app playing in the background */
    public static void goBack() {
        final Context c = SDL.getContext();
        if (c instanceof Activity) {
            final Activity a = (Activity) c;
            a.runOnUiThread(new Runnable() { public void run() { a.moveTaskToBack(true); } });
        }
    }

    /* AAC and the rest, through Android's decoders (AacDecoder): for the C player */
    private static AacDecoder aac;

    public static boolean aacOpen(String loc) {
        aacClose();
        AacDecoder d = new AacDecoder();
        if (!d.open(SDL.getContext(), loc)) return false;
        aac = d;
        return true;
    }
    public static int aacRate() { return aac != null ? aac.rate : 0; }
    public static long aacDurationMs() { return aac != null ? aac.durationMs : 0; }
    public static int aacRead(short[] out) { return aac != null ? aac.read(out) : -1; }
    public static void aacSeek(long ms) { if (aac != null) aac.seek(ms); }
    public static void aacClose() { if (aac != null) { aac.close(); aac = null; } }

    public static boolean hasAudioPermission() {
        Context c = SDL.getContext();
        if (c == null) return false;
        if (Build.VERSION.SDK_INT < 23) return true;
        return c.checkSelfPermission(audioPermission()) == PackageManager.PERMISSION_GRANTED;
    }

    /* every MP3 in Android's media library: "content uri \t name" */
    public static String[] listAudio() {
        ArrayList<String> out = new ArrayList<>();
        Context c = SDL.getContext();
        if (c == null) return new String[0];
        Uri base = MediaStore.Audio.Media.EXTERNAL_CONTENT_URI;
        String[] proj = { MediaStore.Audio.Media._ID, MediaStore.Audio.Media.TITLE,
                          MediaStore.Audio.Media.ARTIST, MediaStore.Audio.Media.DISPLAY_NAME,
                          MediaStore.Audio.Media.MIME_TYPE };
        Cursor q = null;
        try {
            q = c.getContentResolver().query(base, proj, null, null,
                    MediaStore.Audio.Media.ARTIST + " COLLATE NOCASE, " + MediaStore.Audio.Media.TITLE + " COLLATE NOCASE");
            if (q == null) return new String[0];
            while (q.moveToNext() && out.size() < 5000) {
                String disp = q.getString(3), mime = q.getString(4);
                boolean mp3 = (mime != null && (mime.equals("audio/mpeg") || mime.equals("audio/mp3")))
                           || (disp != null && (disp.toLowerCase().endsWith(".mp3") || disp.toLowerCase().endsWith(".mp2")));
                if (!mp3) continue;
                String title = q.getString(1), artist = q.getString(2), name;
                if (artist != null && artist.length() > 0 && !artist.equals("<unknown>") && title != null && title.length() > 0)
                    name = artist + " - " + title;
                else if (title != null && title.length() > 0) name = title;
                else name = disp != null ? disp : "";
                Uri u = ContentUris.withAppendedId(base, q.getLong(0));
                out.add(u.toString() + "\t" + name.replace('\t', ' ').replace('\n', ' '));
            }
        } catch (Exception e) {
            // no permission or no media library: nothing found
        } finally {
            if (q != null) q.close();
        }
        return out.toArray(new String[0]);
    }

    /* a file descriptor for a content:// address, or -1 */
    public static int openFd(String uri) {
        try {
            ContentResolver r = SDL.getContext().getContentResolver();
            ParcelFileDescriptor p = r.openFileDescriptor(Uri.parse(uri), "r");
            return p == null ? -1 : p.detachFd();
        } catch (Exception e) {
            return -1;
        }
    }
}
