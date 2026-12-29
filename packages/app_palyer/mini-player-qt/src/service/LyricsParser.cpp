#include "LyricsParser.h"

#include <QRegularExpression>
#include <QHash>
#include <algorithm>

#if MINIPLAYER_WITH_YC_COMMON
#include <yc/yc_common.hpp>
#include <string_view>
#endif

namespace mp {

#if MINIPLAYER_WITH_YC_COMMON
// ---- 主路径：yc_lrc（common_core 手写解析器，多时间戳 / [offset] / 双语行均已处理）----

static QString lrcStr(const char* s) {
    return s ? QString::fromUtf8(s) : QString();
}

static LyricsDocument parseWithYc(const QString& lrcText) {
    LyricsDocument doc;
    const QByteArray utf8 = lrcText.toUtf8();
    yc::Lrc lrc(std::string_view(utf8.constData(), static_cast<size_t>(utf8.size())));
    if (!lrc) return doc;   // 没有任何带时间戳的行：返回空文档

    const int n = static_cast<int>(lrc.count());
    doc.lines.reserve(n);
    for (int i = 0; i < n; ++i) {
        const auto line = lrc.at(i);
        if (!line) continue;
        LyricLine l;
        l.timeMs      = line->time_ms;
        l.text        = lrcStr(line->text).trimmed();
        l.translation = lrcStr(line->translation).trimmed();
        doc.lines.push_back(l);
    }

    // 元数据头；[offset] 已由 yc 折算进每行 time_ms，offsetMs 必须保持 0，否则 LyricsWidget 会二次偏移
    static const char* const kTags[] = { "ti", "ar", "al", "by", "offset", "re", "ve" };
    for (const char* tag : kTags) {
        const auto v = lrc.tag(tag);
        if (v) doc.meta.insert(QString::fromLatin1(tag), QString::fromUtf8(v->c_str()));
    }
    return doc;
}

#else
// ---- 回退路径：未链接 yc_common 时的手写正则解析 ----

static LyricsDocument parseWithRegex(const QString& lrcText) {
    LyricsDocument doc;

    // 匹配时间戳 [mm:ss.xx] 或 [mm:ss]；一行可多个时间戳
    static const QRegularExpression kTimeRe(QStringLiteral(R"(\[(\d{1,2}):(\d{1,2})(?:[.:](\d{1,3}))?\])"));
    // 匹配元数据头 [ti:xxx]
    static const QRegularExpression kMetaRe(QStringLiteral(R"(^\s*\[([a-zA-Z]+):([^\]]*)\]\s*$)"));

    const QStringList rawLines = lrcText.split(QRegularExpression(QStringLiteral("\r?\n")));
    for (const QString& raw : rawLines) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) continue;

        // 元数据头
        auto metaMatch = kMetaRe.match(line);
        if (metaMatch.hasMatch()) {
            const QString key = metaMatch.captured(1).toLower();
            const QString val = metaMatch.captured(2).trimmed();
            doc.meta[key] = val;
            if (key == QStringLiteral("offset")) {
                // 支持 [offset:+200] / [offset:-200] / [offset:200]
                QString s = val;
                if (s.startsWith(QLatin1Char('+'))) s.remove(0, 1);
                bool ok = false;
                const qint64 ms = s.toLongLong(&ok);
                if (ok) doc.offsetMs = ms;
            }
            continue;
        }

        // 时间戳 + 文本：收集所有时间戳
        QVector<qint64> stamps;
        auto it = kTimeRe.globalMatch(line);
        int lastEnd = 0;
        while (it.hasNext()) {
            auto m = it.next();
            const qint64 mm = m.captured(1).toLongLong();
            const qint64 ss = m.captured(2).toLongLong();
            const QString msStr = m.captured(3);
            qint64 ms = 0;
            if (!msStr.isEmpty()) {
                if (msStr.size() == 2)      ms = msStr.toLongLong() * 10;
                else if (msStr.size() == 3) ms = msStr.toLongLong();
                else                        ms = msStr.toLongLong();
            }
            stamps.push_back(mm * 60'000 + ss * 1'000 + ms);
            lastEnd = m.capturedEnd();
        }
        if (stamps.isEmpty()) continue;
        const QString text = line.mid(lastEnd).trimmed();
        for (qint64 t : stamps) {
            doc.lines.push_back(LyricLine{ t, text, QString() });
        }
    }

    std::sort(doc.lines.begin(), doc.lines.end(),
              [](const LyricLine& a, const LyricLine& b){ return a.timeMs < b.timeMs; });
    return doc;
}
#endif

LyricsDocument LyricsParser::parse(const QString& lrcText) {
    LyricsDocument doc;
    if (lrcText.isEmpty()) return doc;
#if MINIPLAYER_WITH_YC_COMMON
    return parseWithYc(lrcText);
#else
    return parseWithRegex(lrcText);
#endif
}

int LyricsParser::findLineIndex(const QVector<LyricLine>& lines, qint64 posMs) {
    if (lines.isEmpty() || posMs < lines.first().timeMs) return -1;
    // 二分：最后一个 <= posMs 的
    int lo = 0, hi = lines.size() - 1, ans = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) >> 1;
        if (lines[mid].timeMs <= posMs) { ans = mid; lo = mid + 1; }
        else                             hi = mid - 1;
    }
    return ans;
}

} // namespace mp
