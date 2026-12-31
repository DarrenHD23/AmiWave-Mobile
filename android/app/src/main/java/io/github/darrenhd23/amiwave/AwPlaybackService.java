package io.github.darrenhd23.amiwave;

import android.app.Notification;
import android.app.Service;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;

/* Keeps AmiWave running (a foreground service, "media playback") while it
   plays in the background; shows AwMedia's notification. Paused, it lets
   go of the foreground but the notification stays. */
public class AwPlaybackService extends Service {
    private static AwPlaybackService self;

    @Override public IBinder onBind(Intent i) { return null; }

    @Override public int onStartCommand(Intent intent, int flags, int id) {
        self = this;
        Notification n = AwMedia.current();
        AwMedia.channel(this);
        if (n == null) {    /* (startForeground is a must after startForegroundService) */
            Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(this, AwMedia.CHANNEL) : new Notification.Builder(this);
            n = b.setSmallIcon(android.R.drawable.ic_media_play).setContentTitle("AmiWave").build();
        }
        try {
            if (Build.VERSION.SDK_INT >= 29) startForeground(AwMedia.NOTE_ID, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
            else startForeground(AwMedia.NOTE_ID, n);
        } catch (Throwable e) { }
        return START_NOT_STICKY;
    }

    /* playing: in the foreground; paused: not (the notification can be swiped away) */
    static void refresh(boolean playing) {
        AwPlaybackService s = self;
        if (s == null) return;
        try {
            Notification n = AwMedia.current();
            if (playing && n != null) {
                if (Build.VERSION.SDK_INT >= 29) s.startForeground(AwMedia.NOTE_ID, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
                else s.startForeground(AwMedia.NOTE_ID, n);
            } else if (Build.VERSION.SDK_INT >= 24) s.stopForeground(Service.STOP_FOREGROUND_DETACH);
            else s.stopForeground(false);
        } catch (Throwable e) { }
    }

    static void end() {
        AwPlaybackService s = self;
        self = null;
        if (s == null) return;
        try {
            if (Build.VERSION.SDK_INT >= 24) s.stopForeground(Service.STOP_FOREGROUND_REMOVE); else s.stopForeground(true);
            s.stopSelf();
        } catch (Throwable e) { }
    }

    /* swiped away from the recent apps: AmiWave closes, notification and
       all, so the next start is a clean one */
    @Override public void onTaskRemoved(Intent root) {
        AwMedia.hideNow();
        self = null;
        try { stopForeground(true); } catch (Throwable e) { }
        stopSelf();
        android.os.Process.killProcess(android.os.Process.myPid());
    }

    @Override public void onDestroy() { if (self == this) self = null; super.onDestroy(); }
}
