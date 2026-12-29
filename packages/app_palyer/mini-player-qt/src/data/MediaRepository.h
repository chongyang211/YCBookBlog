// MediaRepository：对上层暴露 "全部/音频/视频/我喜欢/历史" + 读写元数据。
// 对应书中 §06 阶段④ Step 6.4-6.5。
//
// 全程使用预处理语句 + 参数绑定——这是 SQL 注入的终极防线（安全守则）。
#pragma once

#include <QObject>
#include <QVector>
#include <QString>
#include "types/MediaItem.h"

namespace mp {

class MediaRepository : public QObject {
    Q_OBJECT
public:
    explicit MediaRepository(QObject* parent = nullptr);

    // ---- media CRUD ----
    bool upsertBatch(const QVector<MediaItem>& items);
    bool upsertMetadata(const QString& id, const QString& title, const QString& artist,
                        const QString& album, qint64 durationMs);
    QVector<MediaItem> listAll();
    QVector<MediaItem> listByType(MediaType type);
    MediaItem getById(const QString& id);
    bool removeById(const QString& id);
    QVector<MediaItem> search(const QString& keyword);

    // ---- 收藏 ----
    bool toggleFavorite(const QString& id);
    bool isFavorite(const QString& id);
    QVector<MediaItem> listFavorites();

    // ---- 播放历史 / 断点续播 ----
    bool recordPlay(const QString& id, qint64 positionMs);
    qint64 lastPosition(const QString& id);
    QVector<MediaItem> listHistory(int limit = 100);
    bool trimHistory(int keepLast = 200);

    // ---- KV 设置 ----
    bool setSetting(const QString& key, const QString& value);
    QString getSetting(const QString& key, const QString& def = {});

    // ---- 清空（§Settings）----
    bool clearAll();
};

} // namespace mp
