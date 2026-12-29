// data/PlayRecord.java —— 播放历史（append-only，断点续播用）
package com.ycbook.miniplayer.data;

import androidx.annotation.NonNull;
import androidx.room.Entity;

@Entity(tableName = "play_record", primaryKeys = {"mediaId", "playedAt"})
public class PlayRecord {

    @NonNull
    public String mediaId;

    public long playedAt;
    public long positionMs;         // 播到哪里
}
