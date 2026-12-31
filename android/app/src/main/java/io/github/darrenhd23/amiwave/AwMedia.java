package io.github.darrenhd23.amiwave;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.graphics.Bitmap;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import java.util.concurrent.ConcurrentLinkedQueue;

/* What's playing, for the rest of Android: a media session (the lock
   screen, headphones' buttons, Bluetooth in a car) and the notification
   (swipe down: the title, back, play/pause, next, a seek bar). The C player
   tells it what's on (update); the buttons come back as commands the C side
   reads each frame (poll). A foreground service keeps AmiWave alive while
   it plays in the background. */
class AwMedia {
    static final int CMD_PLAY = 1, CMD_PAUSE = 2, CMD_NEXT = 3, CMD_PREV = 4, CMD_STOP = 5, CMD_SEEK = 6, CMD_TOGGLE = 7;
    static final String ACTION = "io.github.darrenhd23.amiwave.MEDIA";
    static final String CHANNEL = "playback";
    static final int NOTE_ID = 1;
    private static final ConcurrentLinkedQueue<long[]> cmds = new ConcurrentLinkedQueue<>();
    private static MediaSession session;
    private static Context app;
    private static Notification note;
    private static Bitmap art;
    private static String title = "", artist = "";
    private static boolean playing, shown, serviceOn;
    private static long dur, pos;

    static Notification current() { return note; }

    private static void push(int cmd, long arg) { cmds.add(new long[] { cmd, arg }); }

    /* the next command: cmd | (arg << 8), 0 none */
    static long poll() {
        long[] c = cmds.poll();
        return c == null ? 0 : (c[0] & 255) | (c[1] << 8);
    }

    private static final Handler ui = new Handler(Looper.getMainLooper());

    /* the channel first: a notification on a channel that isn't there
       would stop the service (and the app) */
    static void channel(Context c) {
        if (Build.VERSION.SDK_INT < 26) return;
        NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
        if (nm.getNotificationChannel(CHANNEL) != null) return;
        NotificationChannel ch = new NotificationChannel(CHANNEL, "Playing", NotificationManager.IMPORTANCE_LOW);
        ch.setDescription("What AmiWave is playing, with its buttons");
        ch.setShowBadge(false);
        nm.createNotificationChannel(ch);
    }

    private static void init(Context ctx) {
        if (session != null || Build.VERSION.SDK_INT < 21) return;
        app = ctx.getApplicationContext();
        channel(app);
        MediaSession ms = new MediaSession(app, "AmiWave");
        session = ms;
        session.setCallback(new MediaSession.Callback() {
            @Override public void onPlay() { push(CMD_PLAY, 0); }
            @Override public void onPause() { push(CMD_PAUSE, 0); }
            @Override public void onSkipToNext() { push(CMD_NEXT, 0); }
            @Override public void onSkipToPrevious() { push(CMD_PREV, 0); }
            @Override public void onStop() { push(CMD_STOP, 0); }
            @Override public void onSeekTo(long ms) { push(CMD_SEEK, ms); }
        }, ui);
        session.setFlags(MediaSession.FLAG_HANDLES_MEDIA_BUTTONS | MediaSession.FLAG_HANDLES_TRANSPORT_CONTROLS);
        BroadcastReceiver r = new BroadcastReceiver() {
            @Override public void onReceive(Context c, Intent i) { push(i.getIntExtra("cmd", 0), 0); }
        };
        IntentFilter f = new IntentFilter(ACTION);
        if (Build.VERSION.SDK_INT >= 33) app.registerReceiver(r, f, Context.RECEIVER_NOT_EXPORTED);
        else app.registerReceiver(r, f);
    }

    private static PendingIntent button(int cmd) {
        Intent i = new Intent(ACTION).setPackage(app.getPackageName()).putExtra("cmd", cmd);
        int fl = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0);
        return PendingIntent.getBroadcast(app, cmd, i, fl);
    }

    /* the cover: ARGB pixels, size x size (null: none) */
    static void setArt(final int[] px, final int size) {
        ui.post(new Runnable() { public void run() {
            try {
                art = px != null ? Bitmap.createBitmap(px, size, size, Bitmap.Config.ARGB_8888) : null;
                if (session != null && shown) refresh();
            } catch (Throwable e) { }
        } });
    }

    /* state: 0 stopped, 1 playing, 2 paused, 3 connecting */
    static void update(final Context ctx, final String t, final String a, final int state, final long durMs, final long posMs) {
        ui.post(new Runnable() { public void run() { doUpdate(ctx, t, a, state, durMs, posMs); } });
    }

    /* (on the main thread: the session's callbacks come there) */
    private static void doUpdate(Context ctx, String t, String a, int state, long durMs, long posMs) {
        try {
            init(ctx);
            if (session == null) return;
            title = t != null ? t : "";
            artist = a != null ? a : "";
            playing = state == 1 || state == 3;
            dur = durMs;
            pos = posMs;
            if (state == 0) { hide(); return; }
            refresh();
            if (!serviceOn) {
                serviceOn = true;
                /* startService, not startForegroundService: that one has the
                   app stopped if the service can't go to the foreground in
                   time; this one just fails (in the background), and the
                   notification still shows */
                try { app.startService(new Intent(app, AwPlaybackService.class)); }
                catch (Throwable e) { serviceOn = false; }
            }
        } catch (Throwable e) { }
    }

    private static void refresh() {
        MediaMetadata.Builder md = new MediaMetadata.Builder()
            .putString(MediaMetadata.METADATA_KEY_TITLE, title)
            .putString(MediaMetadata.METADATA_KEY_ARTIST, artist)
            .putLong(MediaMetadata.METADATA_KEY_DURATION, dur > 0 ? dur : -1);
        if (art != null) md.putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, art);
        session.setMetadata(md.build());
        long acts = PlaybackState.ACTION_PLAY | PlaybackState.ACTION_PAUSE | PlaybackState.ACTION_PLAY_PAUSE |
                    PlaybackState.ACTION_SKIP_TO_NEXT | PlaybackState.ACTION_SKIP_TO_PREVIOUS | PlaybackState.ACTION_STOP;
        if (dur > 0) acts |= PlaybackState.ACTION_SEEK_TO;
        session.setPlaybackState(new PlaybackState.Builder()
            .setActions(acts)
            .setState(playing ? PlaybackState.STATE_PLAYING : PlaybackState.STATE_PAUSED, pos, playing ? 1f : 0f)
            .build());
        session.setActive(true);

        Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(app, CHANNEL) : new Notification.Builder(app);
        Intent open = app.getPackageManager().getLaunchIntentForPackage(app.getPackageName());
        if (open != null) {
            open.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_REORDER_TO_FRONT);
            b.setContentIntent(PendingIntent.getActivity(app, 0, open,
                PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0)));
        }
        b.setSmallIcon(android.R.drawable.ic_media_play)
         .setContentTitle(title)
         .setContentText(artist)
         .setVisibility(Notification.VISIBILITY_PUBLIC)
         .setShowWhen(false)
         .setOngoing(playing)
         .setDeleteIntent(button(CMD_STOP))
         .addAction(new Notification.Action(android.R.drawable.ic_media_previous, "Back", button(CMD_PREV)))
         .addAction(new Notification.Action(playing ? android.R.drawable.ic_media_pause : android.R.drawable.ic_media_play,
                                            playing ? "Pause" : "Play", button(CMD_TOGGLE)))
         .addAction(new Notification.Action(android.R.drawable.ic_media_next, "Next", button(CMD_NEXT)))
         .setStyle(new Notification.MediaStyle().setMediaSession(session.getSessionToken()).setShowActionsInCompactView(0, 1, 2));
        if (art != null) b.setLargeIcon(art);
        note = b.build();
        ((NotificationManager) app.getSystemService(Context.NOTIFICATION_SERVICE)).notify(NOTE_ID, note);
        shown = true;
        AwPlaybackService.refresh(playing);
    }

    /* at once, from the main thread (the app closing) */
    static void hideNow() { try { hide(); } catch (Throwable e) { } }

    private static void hide() {
        if (session != null) {
            session.setPlaybackState(new PlaybackState.Builder().setState(PlaybackState.STATE_STOPPED, 0, 0f).build());
            session.setActive(false);
        }
        if (serviceOn) { serviceOn = false; AwPlaybackService.end(); }
        if (shown && app != null) ((NotificationManager) app.getSystemService(Context.NOTIFICATION_SERVICE)).cancel(NOTE_ID);
        shown = false;
    }
}
