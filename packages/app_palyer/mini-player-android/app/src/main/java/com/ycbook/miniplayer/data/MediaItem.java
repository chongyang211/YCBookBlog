// data/MediaItem.java —— Room 实体（对照架构篇 §1.3 MediaItem / 文档 §03.1）
package com.ycbook.miniplayer.data;

import androidx.annotation.NonNull;
import androidx.room.ColumnInfo;
import androidx.room.Entity;
import androidx.room.PrimaryKey;

/**
 * 媒体条目：音频/视频统一建模。
 * 稳定主键 id = SHA1(uri + size + mtime) —— 与 Qt / Web / Electron 端同一算法。
 */
@Entity(tableName = "media")
public class MediaItem {

    public enum MediaType { AUDIO, VIDEO }

    @PrimaryKey
    @NonNull
    public String id = "";

    @ColumnInfo(name = "type")
    public MediaType type = MediaType.AUDIO;

    /** MediaStore content URI（Scoped Storage 下没有 File 路径） */
    @NonNull
    public String uri = "";

    public String title;            // 缺省用 DISPLAY_NAME
    public String artist;
    public String album;
    public long durationMs;
    public int bitrateKbps;         // 0 = 未知

    @ColumnInfo(name = "coverPath")
    public String coverPath;        // 提取出的封面缓存路径，null = 占位

    public int rating;              // 0-5，0 = 未评分
    public long addedAt;
    public Long lastPlayedAt;       // null = 从未播放（Java 包装类可空，对照架构篇类型映射表）

    /** 扫描时的文件名 fallback（不落库，运行时计算） */
    @androidx.room.Ignore
    public String fallbackName;

    public boolean isVideo() { return type == MediaType.VIDEO; }
}
