// data/MediaScanner.java —— MediaStore 扫描 + 元数据兜底 + 封面缓存
// 对应文档 §03.2 / §03.3 / §03.4
package com.ycbook.miniplayer.data;

import android.content.ContentResolver;
import android.content.ContentUris;
import android.content.Context;
import android.database.Cursor;
import android.media.MediaMetadataRetriever;
import android.net.Uri;
import android.os.Build;
import android.provider.MediaStore;

import java.io.File;
import java.io.FileOutputStream;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.List;

/**
 * 扫描策略（文档 §03.2 的取舍结论）：MediaStore 优先。
 * 只在元数据缺失时才用 MediaMetadataRetriever 兜底 —— Retriever 是重武器，
 * 每个 instance 占一个 fd，必须 finally release（文档 §03.4 的第一大资源坑）。
 */
public class MediaScanner {

    /** 小于 10 秒的音频跳过（架构篇 ScanConfig.minDurationMs，SQL 层过滤） */
    private static final long MIN_DURATION_MS = 10_000;

    private final Context context;

    public MediaScanner(Context context) {
        this.context = context.getApplicationContext();
    }

    /** 同步扫描（调用方保证在后台线程） */
    public List<MediaItem> scanSync() {
        List<MediaItem> out = new ArrayList<>();
        out.addAll(queryKind(true));
        out.addAll(queryKind(false));
        return out;
    }

    // ====================================================================
    // MediaStore 查询
    // ====================================================================

    private List<MediaItem> queryKind(boolean audio) {
        List<MediaItem> out = new ArrayList<>();
        ContentResolver cr = context.getContentResolver();

        Uri collection = audio
                ? MediaStore.Audio.Media.EXTERNAL_CONTENT_URI
                : MediaStore.Video.Media.EXTERNAL_CONTENT_URI;

        String[] projection;
        if (audio) {
            projection = new String[]{
                    MediaStore.Audio.Media._ID,
                    MediaStore.Audio.Media.DISPLAY_NAME,
                    MediaStore.Audio.Media.SIZE,
                    MediaStore.Audio.Media.DATE_MODIFIED,
                    MediaStore.Audio.Media.DURATION,
                    MediaStore.Audio.Media.TITLE,
                    MediaStore.Audio.Media.ARTIST,
                    MediaStore.Audio.Media.ALBUM,
            };
        } else {
            projection = new String[]{
                    MediaStore.Video.Media._ID,
                    MediaStore.Video.Media.DISPLAY_NAME,
                    MediaStore.Video.Media.SIZE,
                    MediaStore.Video.Media.DATE_MODIFIED,
                    MediaStore.Video.Media.DURATION,
                    MediaStore.Video.Media.TITLE,
            };
        }

        // DURATION 过滤：短音频（录音碎片/微信语音）直接不进列表
        String selection = MediaStore.Audio.Media.DURATION + " >= ?";
        String[] args = {String.valueOf(MIN_DURATION_MS)};
        String sortOrder = (audio ? MediaStore.Audio.Media.TITLE
                                  : MediaStore.Video.Media.TITLE) + " COLLATE NOCASE ASC";

        try (Cursor c = cr.query(collection, projection, selection, args, sortOrder)) {
            if (c == null) return out;

            while (c.moveToNext()) {
                MediaItem m = new MediaItem();
                long rowId = c.getLong(c.getColumnIndexOrThrow(MediaStore.Audio.Media._ID));
                m.uri = ContentUris.withAppendedId(collection, rowId).toString();
                m.type = audio ? MediaItem.MediaType.AUDIO : MediaItem.MediaType.VIDEO;
                m.durationMs = safeLong(c, MediaStore.Audio.Media.DURATION);
                m.addedAt = System.currentTimeMillis();

                String displayName = safeString(c, MediaStore.Audio.Media.DISPLAY_NAME);
                m.fallbackName = stripExt(displayName);
                m.title = safeString(c, MediaStore.Audio.Media.TITLE);
                if (m.title == null || m.title.trim().isEmpty()) {
                    m.title = m.fallbackName;
                }
                m.artist = safeString(c, MediaStore.Audio.Media.ARTIST);
                m.album = safeString(c, MediaStore.Audio.Media.ALBUM);

                // Retriever 兜底（FLAC Vorbis Comment 等系统不解析的场景）
                fillMetadataIfNeeded(m);

                m.id = stableId(m.uri,
                        safeLong(c, MediaStore.Audio.Media.SIZE),
                        safeLong(c, MediaStore.Audio.Media.DATE_MODIFIED));
                out.add(m);
            }
        }
        return out;
    }

    // ====================================================================
    // Retriever 兜底（文档 §03.4）
    // ====================================================================

    private void fillMetadataIfNeeded(MediaItem m) {
        boolean needTitle = m.title == null || m.title.equals(m.fallbackName);
        boolean needArtist = m.artist == null
                || m.artist.isEmpty() || "<unknown>".equals(m.artist);

        if (!needTitle && !needArtist && m.coverPath != null) return;

        MediaMetadataRetriever r = new MediaMetadataRetriever();
        try {
            r.setDataSource(context, Uri.parse(m.uri));   // content URI 重载
            if (needTitle) {
                String t = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_TITLE);
                m.title = (t != null && !t.trim().isEmpty()) ? t : m.fallbackName;
            }
            if (needArtist) {
                String a = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_ARTIST);
                m.artist = (a != null && !a.trim().isEmpty()) ? a : "未知艺术家";
            }
            if (m.album == null || m.album.isEmpty()) {
                String al = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_ALBUM);
                m.album = al;
            }
            if (m.bitrateKbps == 0) {
                String br = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_BITRATE);
                if (br != null) {
                    try { m.bitrateKbps = (int) (Long.parseLong(br) / 1000); }
                    catch (NumberFormatException ignored) { }
                }
            }
            if (m.coverPath == null) {
                byte[] art = r.getEmbeddedPicture();      // APIC 帧
                if (art != null && art.length > 0) {
                    m.coverPath = saveCoverCache(m.id != null ? m.id : m.title, art);
                }
            }
        } catch (Exception ignored) {
            // 单文件解析失败不中断整轮扫描
        } finally {
            // ⭐⭐ 不 release = fd 泄漏，扫几百首直接 Too many open files
            try { r.release(); } catch (Exception ignored) { }
        }
    }

    private String saveCoverCache(String key, byte[] data) {
        try {
            File dir = new File(context.getCacheDir(), "covers");
            if (!dir.exists() && !dir.mkdirs()) return null;
            File f = new File(dir, (key == null ? "art" : key.hashCode() + "") + ".jpg");
            try (FileOutputStream os = new FileOutputStream(f)) {
                os.write(data);
            }
            return f.getAbsolutePath();
        } catch (Exception e) {
            return null;
        }
    }

    // ====================================================================
    // 工具
    // ====================================================================

    /**
     * ⭐ 稳定 ID：SHA1(uri + size + mtime)。
     * 与 Qt 端 QCryptographicHash、Web 端 SubtleCrypto、Electron 端 node:crypto 同一算法。
     */
    private String stableId(String uri, long size, long mtime) {
        try {
            MessageDigest md = MessageDigest.getInstance("SHA-1");
            md.update(uri.getBytes("UTF-8"));
            md.update(String.valueOf(size).getBytes("UTF-8"));
            md.update(String.valueOf(mtime).getBytes("UTF-8"));
            StringBuilder sb = new StringBuilder();
            for (byte b : md.digest()) sb.append(String.format("%02x", b));
            return sb.substring(0, 16).toString();
        } catch (Exception e) {
            return String.valueOf(uri.hashCode());   // 降级
        }
    }

    private static String stripExt(String name) {
        if (name == null) return "";
        int dot = name.lastIndexOf('.');
        return dot > 0 ? name.substring(0, dot) : name;
    }

    private static long safeLong(Cursor c, String col) {
        int i = c.getColumnIndex(col);
        return (i >= 0 && !c.isNull(i)) ? c.getLong(i) : 0;
    }

    private static String safeString(Cursor c, String col) {
        int i = c.getColumnIndex(col);
        return (i >= 0 && !c.isNull(i)) ? c.getString(i) : null;
    }
}
