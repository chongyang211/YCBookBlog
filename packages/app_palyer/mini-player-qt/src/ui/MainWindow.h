// MainWindow：三栏 shell：左侧栏（Library/Playing/Settings）+ 主区 StackedWidget + 底部 PlayerBar。
// 对应书中 §03/§05 的主窗口组装。
#pragma once

#include <QMainWindow>

class QStackedWidget;
class QPushButton;

namespace mp {

class PlayerService;
class MediaRepository;
class LibraryPage;
class PlayingPage;
class SettingsPage;
class PlayerBar;
class QueuePanel;
class SystemMediaAdapter;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

public slots:
    /** 显示/隐藏播放队列面板 */
    void toggleQueuePanel();
    /** 把主窗口带到前台（系统媒体控制的 Raise） */
    void bringToFront();

private:
    void setupShortcuts();
    void activatePage(int page);

    QList<QPushButton*> m_navBtns;

    MediaRepository*     m_repo;
    PlayerService*       m_player;
    SystemMediaAdapter*  m_adapter;

    QStackedWidget*  m_mainStack;
    LibraryPage*     m_libraryPage;
    PlayingPage*     m_playingPage;
    SettingsPage*    m_settingsPage;
    PlayerBar*       m_playerBar;
    QueuePanel*      m_queuePanel;
};

} // namespace mp
