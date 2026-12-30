package io.github.darrenhd23.amiwave;

import android.content.Context;
import android.media.MediaCodec;
import android.media.MediaExtractor;
import android.media.MediaFormat;
import android.net.Uri;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.ShortBuffer;
import java.util.HashMap;

/* AAC (and whatever else Android can decode: .m4a, .aac, Opus, FLAC...) for
   AmiWave's player: MediaExtractor reads the file, a link (streaming, with
   seeking) or a content:// address; MediaCodec decodes it to 16-bit PCM,
   handed to the C side as stereo frames. One at a time. */
class AacDecoder {
    private MediaExtractor ex;
    private MediaCodec codec;
    private final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
    private boolean inEos, outEos;
    private short[] pending = new short[8192];
    private int pendingPos, pendingLen;
    int rate = 44100, channels = 2;
    long durationMs;

    boolean open(Context ctx, String loc) {
        try {
            ex = new MediaExtractor();
            if (loc.startsWith("http://") || loc.startsWith("https://")) {
                HashMap<String, String> h = new HashMap<>();
                h.put("User-Agent", "AmiWave");
                ex.setDataSource(loc, h);
            } else if (loc.startsWith("content://")) {
                ex.setDataSource(ctx, Uri.parse(loc), null);
            } else {
                ex.setDataSource(loc);
            }
            int track = -1;
            MediaFormat fmt = null;
            for (int i = 0; i < ex.getTrackCount(); i++) {
                MediaFormat f = ex.getTrackFormat(i);
                String mime = f.getString(MediaFormat.KEY_MIME);
                if (mime != null && mime.startsWith("audio/")) { track = i; fmt = f; break; }
            }
            if (track < 0) { close(); return false; }
            ex.selectTrack(track);
            if (fmt.containsKey(MediaFormat.KEY_SAMPLE_RATE)) rate = fmt.getInteger(MediaFormat.KEY_SAMPLE_RATE);
            if (fmt.containsKey(MediaFormat.KEY_CHANNEL_COUNT)) channels = fmt.getInteger(MediaFormat.KEY_CHANNEL_COUNT);
            if (fmt.containsKey(MediaFormat.KEY_DURATION)) durationMs = fmt.getLong(MediaFormat.KEY_DURATION) / 1000;
            codec = MediaCodec.createDecoderByType(fmt.getString(MediaFormat.KEY_MIME));
            codec.configure(fmt, null, null, 0);
            codec.start();
            return true;
        } catch (Exception e) {
            close();
            return false;
        }
    }

    /* up to out.length / 2 stereo frames into out: the count, 0 at the end, -1 on an error */
    int read(short[] out) {
        try {
            for (int spins = 0; spins < 400; spins++) {
                if (pendingLen > 0) {
                    int ch = channels < 1 ? 1 : channels;
                    int frames = Math.min((pendingLen - pendingPos) / ch, out.length / 2);
                    for (int i = 0; i < frames; i++) {
                        short l = pending[pendingPos + i * ch];
                        short r = ch > 1 ? pending[pendingPos + i * ch + 1] : l;
                        out[i * 2] = l;
                        out[i * 2 + 1] = r;
                    }
                    pendingPos += frames * ch;
                    if (pendingPos >= pendingLen) { pendingLen = 0; pendingPos = 0; }
                    if (frames > 0) return frames;
                }
                if (outEos) return 0;
                if (!inEos) {
                    int ii = codec.dequeueInputBuffer(5000);
                    if (ii >= 0) {
                        ByteBuffer b = codec.getInputBuffer(ii);
                        int n = ex.readSampleData(b, 0);
                        if (n < 0) {
                            codec.queueInputBuffer(ii, 0, 0, 0, MediaCodec.BUFFER_FLAG_END_OF_STREAM);
                            inEos = true;
                        } else {
                            codec.queueInputBuffer(ii, 0, n, ex.getSampleTime(), 0);
                            ex.advance();
                        }
                    }
                }
                int oi = codec.dequeueOutputBuffer(info, 5000);
                if (oi >= 0) {
                    if (info.size > 0) {
                        ByteBuffer ob = codec.getOutputBuffer(oi);
                        ob.position(info.offset);
                        ob.limit(info.offset + info.size);
                        ShortBuffer sb = ob.order(ByteOrder.nativeOrder()).asShortBuffer();
                        int n = sb.remaining();
                        if (pending.length < n) pending = new short[n];
                        sb.get(pending, 0, n);
                        pendingLen = n;
                        pendingPos = 0;
                    }
                    codec.releaseOutputBuffer(oi, false);
                    if ((info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) outEos = true;
                } else if (oi == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                    MediaFormat f = codec.getOutputFormat();
                    if (f.containsKey(MediaFormat.KEY_SAMPLE_RATE)) rate = f.getInteger(MediaFormat.KEY_SAMPLE_RATE);
                    if (f.containsKey(MediaFormat.KEY_CHANNEL_COUNT)) channels = f.getInteger(MediaFormat.KEY_CHANNEL_COUNT);
                }
            }
            return outEos ? 0 : -1;     /* nothing came for a long time */
        } catch (Exception e) {
            return -1;
        }
    }

    void seek(long ms) {
        try {
            ex.seekTo(ms * 1000, MediaExtractor.SEEK_TO_CLOSEST_SYNC);
            codec.flush();
            inEos = outEos = false;
            pendingLen = pendingPos = 0;
        } catch (Exception e) { }
    }

    void close() {
        try { if (codec != null) { codec.stop(); codec.release(); } } catch (Exception e) { }
        try { if (ex != null) ex.release(); } catch (Exception e) { }
        codec = null;
        ex = null;
    }
}
