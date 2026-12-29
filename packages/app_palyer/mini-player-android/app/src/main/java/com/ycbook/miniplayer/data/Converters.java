// data/Converters.java —— Room 枚举 ↔ 字符串转换
package com.ycbook.miniplayer.data;

import androidx.room.TypeConverter;

public class Converters {

    @TypeConverter
    public static MediaItem.MediaType typeFromString(String value) {
        return value == null ? MediaItem.MediaType.AUDIO : MediaItem.MediaType.valueOf(value);
    }

    @TypeConverter
    public static String stringFromType(MediaItem.MediaType value) {
        return value == null ? MediaItem.MediaType.AUDIO.name() : value.name();
    }
}
