// MediaScanner：后台扫描目录，产出 MediaItem[]。
// 对应书中 §04 阶段② Step 4.2-4.6。
//
// 关键取舍：
//   1. 用 QDirIterator（Qt 原生）而非 std::filesystem —— Qt 版本处理符号链接循环更稳
//   2. 放 QThread（UI 层通过 moveToThread 挂载），确保 10 万文件也不冻结 UI
//   3. 元数据在扫描时用 yc_media（标签 / 时长 / 封面）读取；引擎播放时的
//      QMediaMetaData 只作为时长回填的补充。scanner 负责"发现文件 + 稳定 ID + 标签"
#pragma once

#include <QObject>
#include <QStringList>
#include <QAtomicInteger>
#include "types/MediaItem.h"

namespace mp {

class MediaScanner : public QObject {
    Q_OBJECT
public:
    explicit MediaScanner(QObject* parent = nullptr);

    /** 支持的扩展名（小写，含点） */
    static const QStringList& audioExts();
    static const QStringList& videoExts();

    /** 根据文件 File 直接解析 MediaItem（主线程亦可，不扫目录） */
    static MediaItem itemFromFile(const QString& absolutePath);

    /** 用 yc_media 读取标签/时长/封面并写入 item（封面落缓存目录，coverPath 指向缓存文件） */
    static void applyTags(MediaItem& item);

    /** 根据 path+size+mtime 组合生成稳定 id */
    static QString stableId(const QString& absolutePath, qint64 size, qint64 mtime);

public slots:
    /** 后台扫描：遍历目录（支持多个根），分批 emit found + progress + finished */
    void scanDirectories(const QStringList& roots);

    /** 取消当前扫描（下一个文件边界检查） */
    void cancel();

signals:
    void started(int roughTotalGuess);
    void progress(int done, int total);
    void batchFound(QVector<mp::MediaItem> items);   // 每批上报，避免 UI 频繁刷新
    void finished(int totalFound);
    void failed(const QString& reason);

private:
    QAtomicInteger<int> m_cancelled = 0;
};

} // namespace mp
