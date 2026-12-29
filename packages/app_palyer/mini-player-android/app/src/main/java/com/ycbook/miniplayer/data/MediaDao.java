// data/MediaDao.java —— Room DAO（全部参数绑定，杜绝 SQL 注入 · 文档 §05.1）
package com.ycbook.miniplayer.data;

import androidx.lifecycle.LiveData;
import androidx.room.Dao;
import androidx.room.Delete;
import androidx.room.Insert;
import androidx.room.OnConflictStrategy;
import androidx.room.Query;
import androidx.room.Update;

import java.util.List;

@Dao
public interface MediaDao {

    // ======== 媒体表 ========

    /** IGNORE 策略：库里已有的不覆盖 —— 保护用户数据（rating 等） */
    @Insert(onConflict = OnConflictStrategy.IGNORE)
    void insertMedia(MediaItem... items);

    /** 只覆盖元数据字段，不动用户数据（文档 §05.2） */
    @Query("UPDATE media SET title = :title, artist = :artist, album = :album, " +
           "durationMs = :durationMs WHERE id = :id")
    void updateMetadata(String id, String title, String artist, String album, long durationMs);

    @Query("DELETE FROM media WHERE type = :type AND id NOT IN (:aliveIds)")
    void pruneMissing(String type, List<String> aliveIds);

    @Query("SELECT * FROM media ORDER BY title COLLATE NOCASE ASC")
    LiveData<List<MediaItem>> observeAll();

    @Query("SELECT * FROM media WHERE type = :type ORDER BY title COLLATE NOCASE ASC")
    LiveData<List<MediaItem>> observeByType(String type);

    // ======== 播放历史 ========

    @Query("SELECT COUNT(*) FROM play_record WHERE mediaId = :mediaId AND playedAt > :since")
    int recentPlayCount(String mediaId, long since);

    @Insert(onConflict = OnConflictStrategy.REPLACE)
    void insertRecord(PlayRecord record);

    /** 历史上限 200 条（对照 Web 端 Step 5.3 同一策略） */
    @Query("DELETE FROM play_record WHERE playedAt NOT IN " +
           "(SELECT playedAt FROM play_record ORDER BY playedAt DESC LIMIT 200)")
    void trimHistory();

    @Query("SELECT positionMs FROM play_record WHERE mediaId = :mediaId " +
           "ORDER BY playedAt DESC LIMIT 1")
    Long getLastPosition(String mediaId);

    // ======== 收藏 ========

    @Insert(onConflict = OnConflictStrategy.REPLACE)
    void addFavorite(Favorite f);

    @Delete
    void removeFavorite(Favorite f);

    @Query("SELECT COUNT(*) FROM favorite WHERE mediaId = :mediaId")
    int isFavorite(String mediaId);

    @Query("SELECT media.* FROM media INNER JOIN favorite ON media.id = favorite.mediaId " +
           "ORDER BY favorite.favoredAt DESC")
    LiveData<List<MediaItem>> observeFavorites();

    // ======== 搜索（§08）========

    @Query("SELECT * FROM media WHERE title LIKE :kw OR artist LIKE :kw OR album LIKE :kw " +
           "ORDER BY title COLLATE NOCASE ASC LIMIT 200")
    LiveData<List<MediaItem>> search(String kw);
}
