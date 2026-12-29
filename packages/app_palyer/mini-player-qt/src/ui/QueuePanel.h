// QueuePanel：播放队列面板（QDockWidget，停靠在主窗口右侧）。
// 功能：查看队列、双击跳播、拖动排序、移除选中、清空；当前播放曲高亮。
#pragma once

#include <QDockWidget>

class QListWidget;
class QModelIndex;

namespace mp {

class PlayerService;

class QueuePanel : public QDockWidget {
    Q_OBJECT
public:
    explicit QueuePanel(PlayerService* player, QWidget* parent = nullptr);

private slots:
    void rebuild();
    void onActivated(const QModelIndex& idx);
    void onRemoveSelected();
    void onMoveUp();
    void onMoveDown();
    void onRowsMoved(int from, int to);

private:
    int selectedRow() const;

    PlayerService* m_player;
    QListWidget*   m_list;
};

} // namespace mp
