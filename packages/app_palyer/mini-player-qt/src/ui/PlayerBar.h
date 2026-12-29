// PlayerBar：底部常驻控制条。
// 对应书中 §05 Step 5.8 的 ControlBar + Web §8.5 PlayerBar 的桌面对照实现。
#pragma once

#include <QFrame>

class QLabel;
class QPushButton;
class QSlider;
class QWidget;

namespace mp {

class PlayerService;
class MediaRepository;
class CoverLabel;
class ProgressSlider;

class PlayerBar : public QFrame {
    Q_OBJECT
public:
    explicit PlayerBar(PlayerService* player, MediaRepository* repo, QWidget* parent = nullptr);

signals:
    void gotoPlayingPage();
    /** 请求显示/隐藏播放队列面板 */
    void queueToggled();
    /** 当前曲目的喜欢状态变化（由其他入口修改时同步按钮） */
    void favoriteChanged(bool favored);

private slots:
    void onCurrentChanged();
    void onStateChanged();
    void onPositionChanged(qint64 ms);
    void onDurationChanged(qint64 ms);
    void onVolumeChanged();
    void onMutedChanged();
    void onLoopModeChanged();
    void onRateChanged();
    void toggleFavorite();

private:
    void refreshLoopIcon();
    void refreshRateLabel();
    void refreshFavoriteIcon();

    PlayerService*   m_player;
    MediaRepository* m_repo;

    CoverLabel*   m_cover;
    QLabel*       m_title;
    QLabel*       m_artist;
    QPushButton*  m_loopBtn;
    QPushButton*  m_rateBtn;
    QPushButton*  m_favBtn;
    QPushButton*  m_queueBtn;
    QPushButton*  m_prevBtn;
    QPushButton*  m_playBtn;
    QPushButton*  m_nextBtn;
    QPushButton*  m_muteBtn;
    QSlider*      m_volSlider;
    QLabel*       m_posLabel;
    QLabel*       m_durLabel;
    ProgressSlider* m_progress;
};

} // namespace mp
