#include "QueuePanel.h"

#include "service/PlayerService.h"

#include <QListWidget>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QTimer>
#include <algorithm>

namespace mp {

QueuePanel::QueuePanel(PlayerService* player, QWidget* parent)
    : QDockWidget(tr("播放队列"), parent), m_player(player) {
    setObjectName(QStringLiteral("queuePanel"));
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);

    m_list = new QListWidget(this);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setAlternatingRowColors(true);
    m_list->setWordWrap(false);

    auto* removeBtn = new QPushButton(tr("移除"), this);
    auto* clearBtn  = new QPushButton(tr("清空"), this);
    auto* upBtn     = new QPushButton(tr("上移"), this);
    auto* downBtn   = new QPushButton(tr("下移"), this);
    for (auto* b : { removeBtn, clearBtn, upBtn, downBtn }) b->setCursor(Qt::PointingHandCursor);

    auto* tools = new QHBoxLayout();
    tools->setContentsMargins(6, 6, 6, 6);
    tools->setSpacing(6);
    tools->addWidget(upBtn);
    tools->addWidget(downBtn);
    tools->addStretch();
    tools->addWidget(removeBtn);
    tools->addWidget(clearBtn);

    auto* body = new QWidget(this);
    auto* lay = new QVBoxLayout(body);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    lay->addLayout(tools);
    lay->addWidget(m_list, 1);
    setWidget(body);

    connect(m_list, &QListWidget::activated,       this, &QueuePanel::onActivated);
    connect(removeBtn, &QPushButton::clicked,      this, &QueuePanel::onRemoveSelected);
    connect(clearBtn,  &QPushButton::clicked,      m_player, &PlayerService::clearQueue);
    connect(upBtn,     &QPushButton::clicked,      this, &QueuePanel::onMoveUp);
    connect(downBtn,   &QPushButton::clicked,      this, &QueuePanel::onMoveDown);

    // 拖动排序：QListWidget 内部已移动完行，把结果同步回 PlayerService
    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex&, int start, int, const QModelIndex&, int destination) {
        onRowsMoved(start, destination > start ? destination - 1 : destination);
    });

    connect(m_player, &PlayerService::queueChanged,   this, &QueuePanel::rebuild);
    connect(m_player, &PlayerService::currentChanged, this, &QueuePanel::rebuild);
    rebuild();
}

void QueuePanel::rebuild() {
    const QString currentId = m_player->current().id;
    const QString selectedId = m_list->currentItem() ? m_list->currentItem()->data(Qt::UserRole).toString()
                                                     : QString();
    m_list->clear();
    int selectRow = -1;
    const QVector<MediaItem>& q = m_player->queue();
    for (int i = 0; i < q.size(); ++i) {
        const MediaItem& it = q[i];
        const QString label = QStringLiteral("%1. %2%3")
            .arg(i + 1).arg(it.title,
                 it.id == currentId ? QStringLiteral("  ▶ 正在播放") : QString());
        auto* item = new QListWidgetItem(label, m_list);
        item->setData(Qt::UserRole, it.id);
        item->setToolTip(it.filePath);
        if (it.id == currentId) {
            QFont f = item->font(); f.setBold(true); item->setFont(f);
            item->setData(Qt::ForegroundRole, QColor(0x7c, 0x3a, 0xed));
        }
        if (it.id == selectedId) selectRow = i;
    }
    if (selectRow >= 0) m_list->setCurrentRow(selectRow);
    setWindowTitle(tr("播放队列 · %1 首").arg(q.size()));
}

void QueuePanel::onActivated(const QModelIndex& idx) {
    if (!idx.isValid()) return;
    m_player->jumpTo(idx.data(Qt::UserRole).toString());
}

int QueuePanel::selectedRow() const {
    const auto rows = m_list->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : rows.first().row();
}

void QueuePanel::onRemoveSelected() {
    // 从后往前删，避免下标漂移
    const auto rows = m_list->selectionModel()->selectedRows();
    QList<int> ordered;
    for (const QModelIndex& r : rows) ordered << r.row();
    std::sort(ordered.begin(), ordered.end(), [](int a, int b){ return a > b; });
    for (int row : ordered) {
        const QString id = m_list->item(row)->data(Qt::UserRole).toString();
        m_player->removeFromQueue(id);
    }
}

void QueuePanel::onMoveUp()   { const int r = selectedRow(); if (r > 0) m_player->moveQueueItem(r, r - 1); }
void QueuePanel::onMoveDown() {
    const int r = selectedRow();
    if (r >= 0 && r < m_player->queue().size() - 1) m_player->moveQueueItem(r, r + 1);
}

void QueuePanel::onRowsMoved(int from, int to) {
    // rowsMoved 信号里不能直接改模型，推到下一轮事件循环
    QTimer::singleShot(0, this, [this, from, to]{ m_player->moveQueueItem(from, to); });
}

} // namespace mp
