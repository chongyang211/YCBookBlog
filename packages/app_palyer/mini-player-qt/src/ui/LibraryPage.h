// LibraryPage：媒体库页 —— 三 Tab 列表 + 导入目录 + 搜索。
// 对应书中 §04 阶段② + §08 阶段⑦。
#pragma once

#include <QWidget>
#include <QPoint>
#include "types/MediaItem.h"   // 槽签名用到 QVector<mp::MediaItem>，moc 需要完整类型

class QLineEdit;
class QTabWidget;
class QListView;
class QLabel;
class QThread;
class QTimer;
class QDragEnterEvent;
class QDropEvent;

namespace mp {

class PlayerService;
class MediaRepository;
class MediaScanner;
class MediaListModel;
class MediaListDelegate;

class LibraryPage : public QWidget {
    Q_OBJECT
public:
    LibraryPage(PlayerService* player, MediaRepository* repo, QWidget* parent = nullptr);
    ~LibraryPage() override;

public slots:
    void reload();   // 当前 Tab + 搜索关键字下重新拉数据
    /** 把键盘焦点交给搜索框（Ctrl/⌘+F） */
    void focusSearch();

protected:
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private slots:
    void onImportDirectory();
    void onScanBatchFound(QVector<mp::MediaItem> items);
    void onScanFinished(int total);
    void onItemActivated(const QModelIndex& idx);
    void onSearchChanged(const QString& kw);
    void onTabChanged(int idx);
    void onContextMenu(const QPoint& pos);
    void toggleFavorite(const QString& id);
    void importFiles(const QStringList& files);

private:
    enum TabIndex { TabAll = 0, TabAudio, TabVideo, TabFavorite, TabHistory };

    /** 后台扫描一组目录（会取消正在进行的扫描） */
    void startScan(const QStringList& roots);
    void stopScan();

    PlayerService*  m_player;
    MediaRepository* m_repo;

    QTabWidget*     m_tabs;
    QLineEdit*      m_search;
    QListView*      m_list;
    MediaListModel* m_model;
    MediaListDelegate* m_delegate;
    QLabel*         m_statusLabel;

    QTimer*         m_searchDebounce = nullptr;   // 搜索防抖（每实例一个，避免 static 重复 connect）
    QTimer*         m_refreshTimer = nullptr;     // 扫描入库后的节流刷新
    QThread*        m_scanThread = nullptr;
    MediaScanner*   m_scanner = nullptr;
};

} // namespace mp
