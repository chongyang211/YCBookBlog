#include "PlayerService.h"
#include "data/MediaRepository.h"
#include "QueueLogic.h"

#include <QUrl>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaMetaData>
#include <QStringDecoder>
#include <QFile>
#include <QFileInfo>
#include <QDir>

#if MINIPLAYER_WITH_YC_COMMON
#include <yc/yc_common.hpp>
#endif

namespace mp {

namespace {

// settings 表中的键
constexpr const char* kKeyQueue         = "queue";          // JSON：{ids:[], index:n}
constexpr const char* kKeyLastMediaId   = "lastMediaId";
constexpr const char* kKeyPlaybackRate  = "playbackRate";
constexpr const char* kKeyRestoreOnStart = "restoreOnStart";

/** 与媒体文件同目录、同主文件名的 .lrc 路径；不存在返回空串 */
QString sidecarLrcPath(const QString& mediaPath) {
    const QFileInfo fi(mediaPath);
    const QString lrc = fi.dir().filePath(fi.completeBaseName() + QStringLiteral(".lrc"));
    return QFileInfo::exists(lrc) ? lrc : QString();
}

QString readTextFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    // 歌词文件常见 GBK 编码；按 UTF-8 解码失败时退回本地编码
    const QByteArray raw = f.readAll();
    QStringDecoder utf8(QStringDecoder::Utf8);
    if (utf8.isValid()) {
        const QString text = utf8(raw);
        if (!utf8.hasError()) return text;
    }
    return QString::fromLocal8Bit(raw);
}

} // namespace

PlayerService::PlayerService(MediaRepository* repo, QObject* parent)
    : QObject(parent), m_repo(repo) {

    m_player = new QMediaPlayer(this);
    m_audio  = new QAudioOutput(this);
    m_player->setAudioOutput(m_audio);
    applyVolume();
    applyRate();

    // ---- 引擎事件翻译：Qt 6 新信号（§05 Step 5.1） ----
    connect(m_player, &QMediaPlayer::mediaStatusChanged,
            this, &PlayerService::onMediaStatusChanged);
    connect(m_player, &QMediaPlayer::playbackStateChanged,
            this, &PlayerService::onPlaybackStateChanged);
    connect(m_player, &QMediaPlayer::errorOccurred,
            this, &PlayerService::onErrorOccurred);
    connect(m_player, &QMediaPlayer::positionChanged,
            this, &PlayerService::onEnginePositionChanged);
    connect(m_player, &QMediaPlayer::durationChanged,
            this, &PlayerService::onEngineDurationChanged);

    // 200ms 节流广播（§05 Step 5.3）
    m_ticker = new QTimer(this);
    m_ticker->setInterval(200);
    connect(m_ticker, &QTimer::timeout, this, &PlayerService::onTick);

    // 恢复音量/循环模式/倍速
    if (m_repo) {
        bool ok = false;
        const float v = m_repo->getSetting(QStringLiteral("volume"), QStringLiteral("0.8")).toFloat(&ok);
        if (ok) m_volume = qBound(0.0f, v, 1.0f);
        const QString lm = m_repo->getSetting(QStringLiteral("loopMode"), QStringLiteral("order"));
        if      (lm == QStringLiteral("single")) m_loopMode = LoopMode::Single;
        else if (lm == QStringLiteral("random")) m_loopMode = LoopMode::Random;
        else                                     m_loopMode = LoopMode::Order;
        const QString rs = m_repo->getSetting(QLatin1String(kKeyPlaybackRate), QStringLiteral("1.0"));
        bool rok = false;
        const qreal rate = rs.toFloat(&rok);
        if (rok) m_rate = qBound(0.25, rate, 4.0);
        applyVolume();
        applyRate();
    }
}

PlayerService::~PlayerService() = default;

void PlayerService::setAutoSkipOnError(bool enabled, int delayMs) {
    m_autoSkipOnError = enabled;
    m_autoSkipDelayMs = qMax(0, delayMs);
}

/* ====================== 队列 / 装载 ====================== */

void PlayerService::loadQueue(const QVector<MediaItem>& items, int startIndex, bool autoplay) {
    m_queue = items;
    m_errorStreak = 0;
    emit queueChanged();
    if (items.isEmpty()) return;
    startIndex = qBound(0, startIndex, items.size() - 1);
    const MediaItem& it = items[startIndex];
    m_current = it;
    emit currentChanged(m_current);
    m_positionMs = 0;
    emit positionChanged(0);
    loadIntoEngine(it, autoplay);
    persistQueueAndPosition();
}

void PlayerService::clearQueue() {
    m_player->stop();
    m_queue.clear();
    m_current = MediaItem();
    setState(PlaybackState::Idle);
    emit queueChanged();
    emit currentChanged(m_current);
    persistQueueAndPosition();
}

void PlayerService::removeFromQueue(const QString& id) {
    const int idx = QueueLogic::indexOf(m_queue, id);
    if (idx < 0) return;
    const int curIdx = currentIndex();
    const int nextIdx = QueueLogic::pickAfterRemove(m_queue.size(), idx, curIdx);
    m_queue.remove(idx);
    emit queueChanged();

    if (idx != curIdx) {          // 移除的不是当前曲：只刷新队列
        persistQueueAndPosition();
        return;
    }
    if (nextIdx < 0) {
        clearQueue();
        return;
    }
    const MediaItem next = m_queue[nextIdx];
    m_current = next;
    emit currentChanged(m_current);
    loadIntoEngine(next, isPlaying());
    persistQueueAndPosition();
}

void PlayerService::jumpTo(const QString& id) {
    const int idx = QueueLogic::indexOf(m_queue, id);
    if (idx < 0) return;
    m_errorStreak = 0;
    m_current = m_queue[idx];
    emit currentChanged(m_current);
    m_positionMs = 0;
    emit positionChanged(0);
    loadIntoEngine(m_current, true);
    persistQueueAndPosition();
}

void PlayerService::playNext(const MediaItem& item) {
    if (!item.isValid()) return;
    if (m_queue.isEmpty()) {
        loadQueue({ item }, 0, true);
        return;
    }
    int insertAt = m_queue.size();
    const int curIdx = currentIndex();
    if (curIdx >= 0) {
        insertAt = curIdx + 1;
        // 同一首已紧邻当前曲时不重复插入
        if (m_queue[curIdx].id == item.id || (insertAt < m_queue.size() && m_queue[insertAt].id == item.id))
            return;
    }
    m_queue.insert(insertAt, item);
    emit queueChanged();
    persistQueueAndPosition();
}

void PlayerService::appendToQueue(const MediaItem& item) {
    if (!item.isValid()) return;
    if (m_queue.isEmpty()) {
        loadQueue({ item }, 0, true);
        return;
    }
    m_queue.push_back(item);
    emit queueChanged();
    persistQueueAndPosition();
}

void PlayerService::moveQueueItem(int from, int to) {
    if (from < 0 || to < 0 || from >= m_queue.size() || to >= m_queue.size() || from == to) return;
    m_queue = QueueLogic::moved(m_queue, from, to);
    emit queueChanged();
    persistQueueAndPosition();
}

bool PlayerService::restoreLastSession() {
    if (!m_repo) return false;
    if (m_repo->getSetting(QLatin1String(kKeyRestoreOnStart), QStringLiteral("1")) != QLatin1String("1"))
        return false;

    const QByteArray raw = m_repo->getSetting(QLatin1String(kKeyQueue)).toUtf8();
    if (raw.isEmpty()) return false;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject obj = doc.object();
    const QJsonArray ids = obj.value(QStringLiteral("ids")).toArray();
    int savedIndex = obj.value(QStringLiteral("index")).toInt(-1);
    if (ids.isEmpty() || savedIndex < 0 || savedIndex >= ids.size()) return false;

    // 逐个还原；文件已不存在或已从曲库删除的条目跳过，并同步修正当前曲下标
    QVector<MediaItem> items;
    for (int i = 0; i < ids.size(); ++i) {
        const MediaItem it = m_repo->getById(ids[i].toString());
        if (!it.isValid() || !QFileInfo::exists(it.filePath)) {
            if (i < savedIndex) --savedIndex;
            continue;
        }
        items.push_back(it);
    }
    if (items.isEmpty()) return false;
    const int restoreIndex = qBound(0, savedIndex, items.size() - 1);

    m_queue = items;
    m_errorStreak = 0;
    emit queueChanged();
    m_current = items[restoreIndex];
    emit currentChanged(m_current);
    const qint64 pos = m_repo->lastPosition(m_current.id);
    m_positionMs = pos;
    emit positionChanged(pos);
    // 恢复时不自动播放，等用户点播放
    loadIntoEngine(m_current, false, pos);
    return true;
}

void PlayerService::loadIntoEngine(const MediaItem& item, bool autoplay, qint64 startMs) {
    // FR-8：先清掉尚未触发的旧 seek 连接 —— 快速切歌时旧连接若在新曲
    // LoadedMedia 时触发，会把进度跳到旧曲的续播位（串台）
    if (m_pendingSeekConn) {
        disconnect(m_pendingSeekConn);
        m_pendingSeekConn = QMetaObject::Connection();
    }
    // 注意：连续失败计数只在这里成功装载（LoadedMedia）时清零，不能在进入时清零，
    // 否则整队文件都不存在时会无限跳歌
    if (!QFileInfo::exists(item.filePath)) {
        // FR-6：文件不存在分支同样停播并清 source，不留错误态下旧音频继续出声
        m_player->stop();
        m_player->setSource(QUrl());
        handlePlaybackError(tr("文件已不存在：%1").arg(item.filePath));
        return;
    }
    setState(PlaybackState::Loading);
    m_durationMs = item.durationMs;
    emit durationChanged(m_durationMs);
    applySidecars(item);

    m_player->setSource(QUrl::fromLocalFile(item.filePath));

    if (startMs > 0) {
        // seek 要等到 BufferedMedia 之后——用一次性 lambda 等待
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = connect(m_player, &QMediaPlayer::mediaStatusChanged, this,
                        [this, conn, startMs](QMediaPlayer::MediaStatus st) {
            if (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) {
                m_player->setPosition(startMs);
                disconnect(*conn);
                            }
        });
        m_pendingSeekConn = *conn;
    }

    if (autoplay) m_player->play();
}

void PlayerService::applySidecars(const MediaItem& item) {
    QString text;
    const QString lrc = sidecarLrcPath(item.filePath);
    if (!lrc.isEmpty()) {
        text = readTextFile(lrc);
    }
#if MINIPLAYER_WITH_YC_COMMON
    if (text.isEmpty()) {
        const QByteArray path = item.filePath.toUtf8();
        const yc::MediaInfo info(std::string(path.constData(), static_cast<size_t>(path.size())), false);
        if (info) text = QString::fromStdString(info.lyrics());
    }
#endif
    setLyricsText(text);
}

void PlayerService::setLyricsText(const QString& text) {
    m_lyricsText = text;
    emit lyricsChanged(text);
}

/* ====================== 基础控制 ====================== */

void PlayerService::play() {
    if (!m_current.isValid()) return;
    m_player->play();
}

void PlayerService::pause() { m_player->pause(); }

void PlayerService::toggle() { isPlaying() ? pause() : play(); }

void PlayerService::seek(qint64 ms) {
    if (m_durationMs <= 0) return;
    ms = qBound<qint64>(0, ms, m_durationMs);
    m_player->setPosition(ms);
    m_positionMs = ms;
    emit positionChanged(ms);
}

void PlayerService::next(bool auto_) {
    const int idx = currentIndex();
    const int nextIdx = QueueLogic::pickNextIndex(m_queue.size(), idx, m_loopMode, auto_);
    if (nextIdx < 0) return;

    const MediaItem tgt = m_queue[nextIdx];
    m_current = tgt;
    emit currentChanged(m_current);
    m_positionMs = 0;
    emit positionChanged(0);
    loadIntoEngine(tgt, true);
    persistQueueAndPosition();
}

void PlayerService::previous() {
    // > 3s 回到开头（音乐软件惯例，§05 Step 5.5）
    if (m_current.isValid() && m_positionMs > 3000) { seek(0); return; }
    const int idx = currentIndex();
    const int prev = QueueLogic::pickPrevIndex(m_queue.size(), idx);
    if (prev < 0) return;
    const MediaItem tgt = m_queue[prev];
    m_current = tgt;
    emit currentChanged(m_current);
    m_positionMs = 0;
    emit positionChanged(0);
    loadIntoEngine(tgt, true);
    persistQueueAndPosition();
}

/* ====================== 控制项 ====================== */

void PlayerService::setVolume(float v) {
    m_volume = qBound(0.0f, v, 1.0f);
    if (m_muted && v > 0.0f) {   // 拖动音量自动解除静音
        m_muted = false;
        emit mutedChanged(false);
    }
    applyVolume();
    if (m_repo) m_repo->setSetting(QStringLiteral("volume"), QString::number(m_volume));
    emit volumeChanged(m_volume);
}

void PlayerService::setMuted(bool m) {
    if (m_muted == m) return;
    m_muted = m;
    applyVolume();
    emit mutedChanged(m);
}

void PlayerService::toggleMute() { setMuted(!m_muted); }

void PlayerService::setLoopMode(LoopMode mode) {
    if (m_loopMode == mode) return;
    m_loopMode = mode;
    emit loopModeChanged(mode);
    if (m_repo) {
        const QString s = (mode == LoopMode::Single) ? QStringLiteral("single") :
                          (mode == LoopMode::Random) ? QStringLiteral("random") :
                                                       QStringLiteral("order");
        m_repo->setSetting(QStringLiteral("loopMode"), s);
    }
}

void PlayerService::setPlaybackRate(qreal rate) {
    m_rate = qBound(0.25, rate, 4.0);
    applyRate();
    if (m_repo) m_repo->setSetting(QLatin1String(kKeyPlaybackRate), QString::number(m_rate));
    emit playbackRateChanged(m_rate);
}

void PlayerService::applyVolume() {
    // QAudioOutput::setVolume 期望线性 0..1；人耳对线性非线性，这里保持简单
    m_audio->setVolume(m_muted ? 0.0f : m_volume);
    m_audio->setMuted(m_muted);
}

void PlayerService::applyRate() { m_player->setPlaybackRate(m_rate); }

/* ====================== 引擎事件翻译 ====================== */

void PlayerService::setState(PlaybackState s) {
    if (m_state == s) return;
    m_state = s;
    emit stateChanged(s);
    if (s == PlaybackState::Playing) {
        if (!m_ticker->isActive()) m_ticker->start();
    } else {
        m_ticker->stop();
    }
}

void PlayerService::onMediaStatusChanged(QMediaPlayer::MediaStatus st) {
    switch (st) {
        case QMediaPlayer::LoadingMedia:
            setState(PlaybackState::Loading);
            break;
        case QMediaPlayer::LoadedMedia:
        case QMediaPlayer::BufferedMedia: {
            // ---- 元数据到位：回填 Title/Artist/Album/Duration（§05 Step 5.1）----
            m_errorStreak = 0;
            if (m_repo && m_current.isValid()) {
                const QMediaMetaData md = m_player->metaData();
                const QString title  = md.stringValue(QMediaMetaData::Title);
                const QString artist = md.stringValue(QMediaMetaData::ContributingArtist).isEmpty()
                                       ? md.stringValue(QMediaMetaData::AlbumArtist)
                                       : md.stringValue(QMediaMetaData::ContributingArtist);
                const QString album  = md.stringValue(QMediaMetaData::AlbumTitle);
                const qint64  dur    = m_player->duration();
                // 扫描阶段已用 yc_media 读到标签时，SQL 侧用 COALESCE(NULLIF) 保留已有非空值
                m_repo->upsertMetadata(m_current.id, title, artist, album, dur);
                // 更新内存快照（UI 可据此刷新）
                if (!title.isEmpty())  m_current.title  = title;
                if (!artist.isEmpty()) m_current.artist = artist;
                if (!album.isEmpty())  m_current.album  = album;
                if (dur > 0) m_current.durationMs = dur;
                emit metadataResolved(m_current);
            }
            break;
        }
        case QMediaPlayer::EndOfMedia:
            setState(PlaybackState::Ended);
            next(true);
            break;
        case QMediaPlayer::InvalidMedia:
            handlePlaybackError(tr("无效的媒体（格式不支持或文件损坏）"));
            break;
        default: break;
    }
}

void PlayerService::onPlaybackStateChanged(QMediaPlayer::PlaybackState st) {
    switch (st) {
        case QMediaPlayer::PlayingState: setState(PlaybackState::Playing); break;
        case QMediaPlayer::PausedState:  setState(PlaybackState::Paused);  break;
        case QMediaPlayer::StoppedState:
            if (m_state != PlaybackState::Error && m_state != PlaybackState::Ended)
                setState(PlaybackState::Paused);
            break;
    }
}

void PlayerService::onErrorOccurred(QMediaPlayer::Error, const QString& text) {
    handlePlaybackError(text.isEmpty() ? tr("无法播放该文件") : text);
}

void PlayerService::handlePlaybackError(const QString& text) {
    m_errorText = text;
    setState(PlaybackState::Error);

    // 整队都试过仍失败：停止，避免无限跳歌
    const int size = m_queue.size();
    if (m_autoSkipOnError && size > 1 && m_errorStreak >= size) {
        emit errorOccurred(tr("队列中的 %1 首曲目都无法播放，已停止").arg(size));
        return;
    }
    const bool canSkip = m_autoSkipOnError && size > 1;
    emit errorOccurred(canSkip ? tr("%1\n已自动跳到下一首").arg(text) : text);
    if (!canSkip) return;

    ++m_errorStreak;
    const QString failingId = m_current.id;
    QTimer::singleShot(m_autoSkipDelayMs, this, [this, failingId]{
        // 延迟期间用户已手动切歌则不再自动跳
        if (m_current.id != failingId || m_state != PlaybackState::Error) return;
        next(true);
    });
}

void PlayerService::onEnginePositionChanged(qint64 posMs) {
    if (m_seeking) return;          // 拖动时不被覆盖（§05 Step 5.4）
    m_positionMs = posMs;
    // 不在这里 emit —— 由 200ms 节流 tick 发射，防 UI 洪水
}

void PlayerService::onEngineDurationChanged(qint64 durMs) {
    if (durMs <= 0) return;
    m_durationMs = durMs;
    emit durationChanged(durMs);
}

void PlayerService::onTick() {
    if (!m_seeking) emit positionChanged(m_positionMs);
    // 每 5 秒记录一次断点
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastRecordedAtMs >= 5000 && m_current.isValid() && m_repo) {
        m_repo->recordPlay(m_current.id, m_positionMs);
        m_lastRecordedAtMs = now;
    }
}

void PlayerService::persistQueueAndPosition() {
    if (!m_repo) return;
    // 队列整体 + 当前曲下标落库，重启后由 restoreLastSession() 还原
    QJsonArray ids;
    for (const MediaItem& it : m_queue) ids.append(it.id);
    QJsonObject obj;
    obj.insert(QStringLiteral("ids"), ids);
    obj.insert(QStringLiteral("index"), currentIndex());
    m_repo->setSetting(QLatin1String(kKeyQueue),
                       QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
    m_repo->setSetting(QLatin1String(kKeyLastMediaId), m_current.id);
}

} // namespace mp
