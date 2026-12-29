// data/Favorite.java —— 我喜欢
package com.ycbook.miniplayer.data;

import androidx.annotation.NonNull;
import androidx.room.Entity;
import androidx.room.PrimaryKey;

@Entity(tableName = "favorite")
public class Favorite {

    @NonNull
    @PrimaryKey
    public String mediaId;

    public long favoredAt;
}
