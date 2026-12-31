// service/PlaybackService.java —— 后台播放宿主（spec-0-app-player-feature-parity FR-1）
// Media3 官方架构：MediaSessionService 托管 ExoPlayer + MediaSession，
// 通知栏/锁屏控制与媒体键由 Media3 默认媒体通知自动提供。
// UI 侧（MainViewModel）通过同进程 Binder 拿到 PlayerManager 交互（单一进程应用，
// 不引入 MediaController 跨进程镜像——偏离记录见 tasks/spec 修订记录）。
package com.ycbook.miniplayer.service;

import android.content.Intent;
import android.os.Binder;
import android.os.IBinder;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.media3.common.C;
import androidx.media3.common.AudioAttributes;
import androidx.media3.common.ForwardingPlayer;
import androidx.media3.common.Player;
import androidx.media3.exoplayer.ExoPlayer;
import androidx.media3.session.MediaSession;
import androidx.media3.session.MediaSessionService;

import com.ycbook.miniplayer.data.MediaRepository;

import java.util.concurrent.CopyOnWriteArrayList;

public class PlaybackService extends MediaSessionService {

    /** 本地 Binder：同进程 UI 直接取 PlayerManager（v0.1 ViewModel 直持的替代宿主） */
    public class LocalBinder extends Binder {
        public PlaybackService service() { return PlaybackService.this; }
    }

    private PlayerManager manager;
    private MediaSession session;
    private MediaRepository repository;
    private final CopyOnWriteArrayList<PlayerManager.StateChanged> stateListeners =
            new CopyOnWriteArrayList<>();

    @Override
    public void onCreate() {
        super.onCreate();

        // ExoPlayer 由 Service 构建：音频焦点自动处理（来电暂停/ducking）+ WakeMode
        ExoPlayer player = new ExoPlayer.Builder(this)
                .setAudioAttributes(new AudioAttributes.Builder()
                        .setUsage(C.USAGE_MEDIA)
                        .setContentType(C.AUDIO_CONTENT_TYPE_MUSIC)
                        .build(), /* handleAudioFocus= */ true)
                .setWakeMode(C.WAKE_MODE_LOCAL)
                .build();

        repository = new MediaRepository(this);
        manager = new PlayerManager(player, s -> {
            for (PlayerManager.StateChanged l : stateListeners) l.onChange(s);
        });
        manager.setReporter(repository::recordPlay);

        // ForwardingPlayer：向会话侧声明 next/prev 恒可用并接管为 QueueLogic 决策
        //（原生按钮可用性依赖播放列表位置，接管后锁屏/通知栏切歌语义与 UI 按钮完全一致）
        ForwardingPlayer sessionPlayer = new ForwardingPlayer(player) {
            @Override
            public boolean isCommandAvailable(int command) {
                if (command == Player.COMMAND_SEEK_TO_NEXT_MEDIA_ITEM
                        || command == Player.COMMAND_SEEK_TO_PREVIOUS_MEDIA_ITEM) {
                    return manager.hasQueue();
                }
                return super.isCommandAvailable(command);
            }

            @NonNull
            @Override
            public Commands getAvailableCommands() {
                return super.getAvailableCommands().buildUpon()
                        .add(Player.COMMAND_SEEK_TO_NEXT_MEDIA_ITEM)
                        .add(Player.COMMAND_SEEK_TO_PREVIOUS_MEDIA_ITEM)
                        .build();
            }

            @Override
            public void seekToNextMediaItem() { manager.next(); }

            @Override
            public void seekToPreviousMediaItem() { manager.previous(); }
        };

        session = new MediaSession.Builder(this, sessionPlayer).build();
    }

    @Nullable
    @Override
    public MediaSession onGetSession(@NonNull MediaSession.ControllerInfo controllerInfo) {
        return session;
    }

    @Nullable
    @Override
    public IBinder onBind(@NonNull Intent intent) {
        // 无 action = 同进程本地绑定（UI）；带 action 交给 Media3 会话绑定
        if (intent.getAction() == null) {
            return new LocalBinder();
        }
        return super.onBind(intent);
    }

    // ======== 对 UI 侧暴露 ========

    public PlayerManager playerManager() { return manager; }

    /** 状态监听注册（ViewModel 连接后把 PlayerState 转 LiveData） */
    public void addStateListener(PlayerManager.StateChanged l) { stateListeners.add(l); }

    public void removeStateListener(PlayerManager.StateChanged l) { stateListeners.remove(l); }

    @Override
    public void onDestroy() {
        if (session != null) session.release();
        if (manager != null) manager.release();
        if (repository != null) repository.shutdown();
        super.onDestroy();
    }
}
