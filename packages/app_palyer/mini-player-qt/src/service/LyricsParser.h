// LyricsParser：LRC 歌词解析 + 二分定位。
// 对应书中 §07 阶段⑥ Step 7.1。
//
// 解析底层走 yc_common 的 yc_lrc_*（多时间戳、[offset]、同时间戳双语行），
// 未链接 yc_common 时回退到手写正则实现。
//
// LRC 格式：
//   [00:12.34]歌词文本
//   [00:12.34][00:30.00]重复行（支持一行多时间戳）
//   [ti:曲名][ar:艺术家][offset:+200]  元数据头
#pragma once

#include <QString>
#include <QVector>
#include <QHash>

namespace mp {

struct LyricLine {
    qint64 timeMs = 0;
    QString text;
    QString translation;   // 双语歌词的第二行，没有则空
};

struct LyricsDocument {
    QVector<LyricLine> lines;        // 按时间升序
    QHash<QString, QString> meta;    // ti/ar/al/by/offset...
    // [offset:xxx] 全局偏移。注意：行时间已是偏移后的值时此字段为 0
    //（yc 路径把它折算进 timeMs；回退路径把它记在这里，由 LyricsWidget 在定位时扣除）
    qint64 offsetMs = 0;
};

class LyricsParser {
public:
    /** 把 LRC 文本解析为文档；无效行安静跳过 */
    static LyricsDocument parse(const QString& lrcText);

    /** 二分查找 posMs 对应的当前行索引（返回 -1 表示还没开始） */
    static int findLineIndex(const QVector<LyricLine>& lines, qint64 posMs);
};

} // namespace mp
