// service/PlayerManager.java —— 播放核心适配层：队列决策 + 事件翻译 + 位置节流
// 对应文档 §04.2（事件向上翻译铁律三 / 200ms 节流 / 播放模式决策树）
//
// v0.2（spec-0-app-player-feature-parity）：ExoPlayer 由 PlaybackService 构建并注入
//（含 AudioAttributes/音频焦点/WakeMode），本类收缩为"队列 + 状态适配层"，
// 队列以 Media3 播放列表托管（seekTo(index) 定位），决策走 QueueLogic 纯函数。
package com.ycbook.miniplayer.service;

import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;

import androidx.annotation.Nullable;
import androidx.media3.common.MediaMetadata;
import androidx.media3.common.PlaybackException;
import androidx.media3.common.PlaybackParameters;
import androidx.media3.common.Player;
import androidx.media3.exoplayer.ExoPlayer;

import com.ycbook.miniplayer.data.MediaItem;

import java.util.ArrayList;
import java.util.List;

public class PlayerManager implements Player.Listener {

    public interface StateChanged { void onChange(PlayerState s); }

    private static final long TICK_MS = 200;
    private static final long REPORT_MS = 5000;

    /** 整队失败保护上限（对照 Electron usePlayer.ts 的 MAX_ERROR_STREAK = 50） */
    private static final int MAX_ERROR_STREAK = 50;

    private final ExoPlayer player;
    private final StateChanged notifier;
    private final Handler handler = new Handler(Looper.getMainLooper());

    // —— 队列镜像（决策与状态聚合用；实际播放列表在 ExoPlayer 内）——
    private final List<MediaItem> queue = new ArrayList<>();
    private int queueIndex = -1;
    private PlayerState.PlayMode mode = PlayerState.PlayMode.SEQUENCE;

    // —— seek 拖动标志位（五端同款坑 · 文档 §04.4）——
    private volatile boolean userSeeking = false;

    // —— 位置节流 + 播放上报（文档 §05.3：每 5 秒存断点）——
    private long lastReportWallMs = 0;
    private float lastVolume = 1f;

    // —— 错误跳歌保护（FR-4：连错达上限即停，防死循环）——
    private int errorStreak = 0;
    @Nullable private String errorMessage = null;

    /** ExoPlayer 由宿主（PlaybackService）构建注入：AudioAttributes + handleAudioFocus + WakeMode */
    public PlayerManager(ExoPlayer player, StateChanged notifier) {
        this.player = player;
        this.notifier = notifier;
        player.addListener(this);
        startTick();
    }

    // ====================================================================
    // 队列契约
    // ====================================================================

    public void setQueue(List<MediaItem> items, int startIndex) {
        errorStreak = 0;
        errorMessage = null;
        queue.clear();
        if (items == null || items.isEmpty()) {
            // FR-2：空队列必须停播并清残留状态（v0.1 直接 return 留下旧曲在播）
            player.stop();
            player.clearMediaItems();
            queueIndex = -1;
            pushState();
            return;
        }
        queue.addAll(items);
        queueIndex = Math.max(0, Math.min(startIndex, queue.size() - 1));
        player.setMediaItems(toMedia3Items(), queueIndex, 0);
        player.prepare();
        player.play();
        pushState();
    }

    /** app MediaItem → Media3 播放列表项（mediaMetadata 带标题/艺术家，供锁屏/通知展示） */
    private List<androidx.media3.common.MediaItem> toMedia3Items() {
        List<androidx.media3.common.MediaItem> out = new ArrayList<>(queue.size());
        for (MediaItem m : queue) {
            out.add(new androidx.media3.common.MediaItem.Builder()
                    .setMediaId(m.id)
                    .setUri(Uri.parse(m.uri))
                    .setMediaMetadata(new MediaMetadata.Builder()
                            .setTitle(m.title)
                            .setArtist(m.artist)
                            .build())
                    .build());
        }
        return out;
    }

    public void playAt(int index) {
        if (index < 0 || index >= queue.size()) return;
        queueIndex = index;
        // ⭐ 播放列表已随 setQueue 建立，此处仅定位到目标曲目
        player.seekTo(index, 0);
        player.prepare();
        player.play();
        pushState();
    }

    // ====================================================================
    // 控制契约（架构篇 §1.5）
    // ====================================================================

    public void toggle() {
        if (queueIndex < 0) return;
        if (player.isPlaying()) player.pause();
        else player.play();
    }

    public void resume()  { if (queueIndex >= 0) player.play(); }
    public void pause()   { player.pause(); }

    public void seekTo(long ms) {
        player.seekTo(ms);
        pushState();          // 立即反馈，不等下一 tick
    }

    public void setSpeed(float rate) {
        player.setPlaybackParameters(new PlaybackParameters(rate));
        pushState();
    }

    /** 倍速五档循环：0.5 / 0.75 / 1.0 / 1.5 / 2.0（文档 §04.6） */
    public void cycleSpeed() {
        float[] speeds = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
        float cur = player.getPlaybackParameters().speed;
        for (int i = 0; i < speeds.length; i++) {
            if (speeds[i] == cur) { setSpeed(speeds[(i + 1) % speeds.length]); return; }
        }
        setSpeed(1.0f);
    }

    public void setVolume(float v) {
        lastVolume = Math.max(0f, Math.min(1f, v));
        player.setVolume(lastVolume);
        pushState();
    }

    public float getVolume() { return lastVolume; }

    public void setMuted(boolean m) {
        player.setVolume(m ? 0f : lastVolume);
        pushState();
    }

    public void setMode(PlayerState.PlayMode m) { mode = m; pushState(); }
    public void cycleMode() {
        mode = (mode == PlayerState.PlayMode.SEQUENCE) ? PlayerState.PlayMode.REPEAT_ONE
             : (mode == PlayerState.PlayMode.REPEAT_ONE) ? PlayerState.PlayMode.SHUFFLE
             : PlayerState.PlayMode.SEQUENCE;
        pushState();
    }

    /** 手动下一首（FR-3：决策走 QueueLogic；单曲循环手动切歌也前进） */
    public void next()     { playAt(QueueLogic.pickNextIndex(queue.size(), queueIndex, mode, false)); }
    /** 手动上一首（对齐三端口径：按列表顺序倒退，不随机） */
    public void previous() { playAt(QueueLogic.pickPrevIndex(queue.size(), queueIndex)); }

    // ====================================================================
    // Player.Listener：引擎事件统一向上翻译（铁律三）
    // ====================================================================

    @Override
    public void onIsPlayingChanged(boolean isPlaying) {
        if (isPlaying) {
            // 播放成功即清错误计数（对照 Electron setEngineState('playing') 清 errorStreak）
            errorStreak = 0;
            errorMessage = null;
        }
        pushState();
    }

    @Override
    public void onMediaItemTransition(@Nullable androidx.media3.common.MediaItem mediaItem, int reason) {
        // 队列镜像跟随引擎（通知栏/会话侧切歌同样同步）
        queueIndex = player.getCurrentMediaItemIndex();
    }

    @Override
    public void onPlaybackStateChanged(int playbackState) {
        if (playbackState == Player.STATE_ENDED) {
            // 播完自动续播（受模式决策树控制；单曲循环在 QueueLogic 内停留重放）
            int n = QueueLogic.pickNextIndex(queue.size(), queueIndex, mode, true);
            if (n >= 0) playAt(n);
            else pushState();
        } else {
            pushState();
        }
    }

    @Override
    public void onPlayerError(PlaybackException error) {
        // FR-4/FR-5：错误文案 + 自动跳下一首 + 整队失败保护（口径对齐 Electron reportError）
        errorStreak++;
        MediaItem cur = current();
        String name = cur != null && cur.title != null ? cur.title : "未知曲目";
        boolean skip = queue.size() > 1
                && errorStreak <= queue.size()
                && errorStreak <= MAX_ERROR_STREAK;
        errorMessage = skip
                ? "「" + name + "」播放失败，已自动切换下一首"
                : "「" + name + "」播放失败";
        if (skip) {
            playAt(QueueLogic.pickNextIndex(queue.size(), queueIndex, mode, false));
        } else {
            pushState();      // 停留在 ERROR 态，UI 展示文案
        }
    }

    // ====================================================================
    // 位置节流：Handler 200ms（对照架构篇 §1.4 表 · Qt 端 QTimer 同款）
    // ====================================================================

    private final Runnable tick = new Runnable() {
        @Override public void run() {
            if (!userSeeking) {
                pushState();

                // 每 5 秒上报断点（repository 由宿主注入，见 setReporter）
                long wall = SystemClock.elapsedRealtime();
                MediaItem cur = current();
                // FR-2：current() 可为 null（队列空/下标越界），判空跳过本次上报
                if (reporter != null && cur != null && player.isPlaying()
                        && wall - lastReportWallMs >= REPORT_MS) {
                    reporter.accept(cur.id, player.getCurrentPosition());
                    lastReportWallMs = wall;
                }
            }
            handler.postDelayed(this, TICK_MS);
        }
    };

    private void startTick() { handler.post(tick); }

    /** 断点上报注入（v0.2 由 PlaybackService 连到 Repository） */
    public interface PositionReporter { void accept(String mediaId, long positionMs); }
    @Nullable private PositionReporter reporter;
    public void setReporter(PositionReporter r) { this.reporter = r; }

    // ====================================================================
    // 状态聚合与广播
    // ====================================================================

    @Nullable
    public MediaItem current() {
        return queueIndex >= 0 && queueIndex < queue.size() ? queue.get(queueIndex) : null;
    }

    /** 队列是否可用（MediaSession 侧 next/prev 按钮可用性判定用） */
    public boolean hasQueue() { return !queue.isEmpty(); }

    public ExoPlayer exoPlayer() { return player; }   // §04.7 PlayerView 挂渲染用 / MediaSession 托管

    private void pushState() {
        MediaItem cur = current();
        notifier.onChange(new PlayerState(
                mapState(),
                cur,
                player.getCurrentPosition(),
                player.getDuration(),
                player.getPlaybackParameters().speed,
                player.getVolume(),
                player.getVolume() == 0f,
                mode,
                -1, -1,
                errorMessage));
    }

    private PlayerState.State mapState() {
        switch (player.getPlaybackState()) {
            case Player.STATE_BUFFERING: return PlayerState.State.PREPARING;
            case Player.STATE_READY:
                return player.isPlaying()
                        ? PlayerState.State.PLAYING : PlayerState.State.PAUSED;
            case Player.STATE_ENDED:     return PlayerState.State.PAUSED;
            case Player.STATE_IDLE:
            default:
                return player.getPlayerError() != null || errorMessage != null
                        ? PlayerState.State.ERROR : PlayerState.State.IDLE;
        }
    }

    // ====================================================================
    // 生命周期
    // ====================================================================

    public void setUserSeeking(boolean v) { userSeeking = v; }

    /** 兜底快照（宿主 onStop 时调用，存最后一次位置） */
    public void snapshot() {
        if (reporter != null && current() != null) {
            reporter.accept(current().id, player.getCurrentPosition());
        }
    }

    public void release() {
        handler.removeCallbacksAndMessages(null);
        player.removeListener(this);
        player.release();
    }
}
