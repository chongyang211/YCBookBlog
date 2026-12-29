// data/MediaRepository.java —— DB 优先缓存 + 历史 + 断点（文档 §05.2 / §05.3）
package com.ycbook.miniplayer.data;

import android.content.Context;

import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * Repository 职责（架构篇 §1.5 MediaRepository 契约）：
 *  - 扫描结果入库（IGNORE upsert，保用户数据）
 *  - 播放历史记录 + 200 条上限
 *  - 断点续播查询
 *  - 收藏切换
 * 所有方法内部切后台线程，调用方（ViewModel）永远不阻塞。
 */
public class MediaRepository {

    public interface Callback<T> { void onResult(T data); }

    private final MediaDao dao;
    private final MediaScanner scanner;
    private final ExecutorService io = Executors.newSingleThreadExecutor();

    public MediaRepository(Context ctx) {
        dao = AppDatabase.get(ctx).mediaDao();
        scanner = new MediaScanner(ctx);
    }

    // ======== 扫描与入库 ========

    /** 全量重扫 → upsert 入库 → 回调最新列表（后台线程执行） */
    public void refreshLibrary(final Callback<List<MediaItem>> cb) {
        io.execute(() -> {
            List<MediaItem> fresh = scanner.scanSync();
            if (!fresh.isEmpty()) {
                dao.insertMedia(fresh.toArray(new MediaItem[0]));
                // ⚠ v0.1 未做 pruneMissing（设备删掉的歌仍留在库）—— TODO 见 README
            }
            cb.onResult(fresh);
        });
    }

    // ======== 播放历史 / 断点续播 ========

    /** 播放上报：每 5 秒 + onStop 兜底各调一次 */
    public void recordPlay(String mediaId, long positionMs) {
        io.execute(() -> {
            PlayRecord r = new PlayRecord();
            r.mediaId = mediaId;
            r.playedAt = System.currentTimeMillis();
            r.positionMs = positionMs;
            dao.insertRecord(r);
            dao.trimHistory();
        });
    }

    /** 查断点：null 或无效值由调用方判定（文档 §05.3 的"有效断点"规则） */
    public void getLastPosition(String mediaId, final Callback<Long> cb) {
        io.execute(() -> cb.onResult(dao.getLastPosition(mediaId)));
    }

    // ======== 收藏 ========

    public void toggleFavorite(String mediaId) {
        io.execute(() -> {
            if (dao.isFavorite(mediaId) > 0) {
                Favorite f = new Favorite();
                f.mediaId = mediaId;
                dao.removeFavorite(f);
            } else {
                Favorite f = new Favorite();
                f.mediaId = mediaId;
                f.favoredAt = System.currentTimeMillis();
                dao.addFavorite(f);
            }
        });
    }

    public void shutdown() {
        io.shutdown();
    }
}
