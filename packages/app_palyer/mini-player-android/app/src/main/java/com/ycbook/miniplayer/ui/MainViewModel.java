// ui/MainViewModel.java —— LiveData<PlayerState> 唯一镜像（文档 §04.3）
package com.ycbook.miniplayer.ui;

import android.app.Application;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;

import androidx.annotation.NonNull;
import androidx.lifecycle.AndroidViewModel;
import androidx.lifecycle.LiveData;
import androidx.lifecycle.MutableLiveData;

import com.ycbook.miniplayer.data.MediaItem;
import com.ycbook.miniplayer.data.MediaRepository;
import com.ycbook.miniplayer.service.PlaybackService;
import com.ycbook.miniplayer.service.PlayerManager;
import com.ycbook.miniplayer.service.PlayerState;

import java.util.ArrayDeque;
import java.util.List;
import java.util.function.Consumer;

/**
 * 状态中枢：
 *  - library / scanning：媒体库（Repository 喂）
 *  - playerState：播放状态的唯一数据源（PlaybackService 内 PlayerManager 事件翻译层喂）
 *
 * v0.2：播放核心迁入 PlaybackService（后台播放），ViewModel 绑定 Service 并转发状态；
 * onCleared 只解绑不释放播放器 —— 划掉 Activity 后播放不中断（FR-1）。
 */
public class MainViewModel extends AndroidViewModel {

    private final MutableLiveData<List<MediaItem>> library = new MutableLiveData<>();
    private final MutableLiveData<Boolean> scanning = new MutableLiveData<>(false);
    private final MutableLiveData<PlayerState> playerState =
            new MutableLiveData<>(PlayerState.idle());

    private final MediaRepository repository;
    private PlayerManager playerManager;

    /** Service 未连上时挂起的播放操作队列（连接建立后按序执行） */
    private final ArrayDeque<Consumer<PlayerManager>> pendingActions = new ArrayDeque<>();

    /** 状态中继（onCleared 时从 Service 反注册，避免泄漏） */
    private final PlayerManager.StateChanged stateRelay = s -> playerState.postValue(s);
    private PlaybackService connectedService;

    private final ServiceConnection connection = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName name, IBinder binder) {
            connectedService = ((PlaybackService.LocalBinder) binder).service();
            playerManager = connectedService.playerManager();
            // 断点续播上报由 Service 侧 repository 承担（与播放生命周期同寿）；
            // ViewModel 的 repository 只管媒体库扫描，随 UI 生命周期关闭。
            // 状态翻译层 → LiveData
            connectedService.addStateListener(stateRelay);
            if (!pendingActions.isEmpty()) {
                ArrayDeque<Consumer<PlayerManager>> actions = new ArrayDeque<>(pendingActions);
                pendingActions.clear();
                for (Consumer<PlayerManager> action : actions) action.accept(playerManager);
            }
        }

        @Override
        public void onServiceDisconnected(ComponentName name) {
            playerManager = null;
            connectedService = null;
        }
    };

    public MainViewModel(@NonNull Application app) {
        super(app);
        repository = new MediaRepository(app);
        // BIND_AUTO_CREATE：Service（进而播放器）与 UI 解耦生命周期，后台播放的根基
        app.bindService(new Intent(app, PlaybackService.class),
                connection, Context.BIND_AUTO_CREATE);
    }

    // ======== 暴露给 Activity 观察 ========

    public LiveData<List<MediaItem>> getLibrary()  { return library; }
    public LiveData<Boolean> getScanning()         { return scanning; }
    public LiveData<PlayerState> getPlayerState()  { return playerState; }

    // ======== 媒体库 ========

    public void refreshLibrary() {
        scanning.setValue(true);
        repository.refreshLibrary(items -> {
            // Callback 在 Repository 的后台线程 → postValue
            library.postValue(items);
            scanning.postValue(false);
        });
    }

    // ======== 播放（经 Service；未连接时挂起，连接后执行）========

    /**
     * 经 Service 执行播放操作。Repository 回调在 io 线程（如 playWithResume 的断点查询），
     * ExoPlayer 只允许主线程访问 —— 统一切主线程后再执行。
     */
    private void runWhenReady(Consumer<PlayerManager> action) {
        Runnable dispatch = () -> {
            if (playerManager != null) {
                action.accept(playerManager);
            } else {
                pendingActions.addLast(action);
            }
        };
        if (Looper.myLooper() == Looper.getMainLooper()) {
            dispatch.run();
        } else {
            new Handler(Looper.getMainLooper()).post(dispatch);
        }
    }

    public void playQueue(List<MediaItem> items, int index) {
        runWhenReady(pm -> pm.setQueue(items, index));
    }

    public void playWithResume(List<MediaItem> items, int index) {
        MediaItem target = items.get(index);
        // 先查断点，再开播（文档 §05.3 的三段接线）
        repository.getLastPosition(target.id, resumeMs -> {
            playQueue(items, index);
            if (resumeMs != null && resumeMs > 5000
                    && resumeMs < target.durationMs - 10000) {
                // ⭐ 有效断点才恢复（贴头/贴尾不恢复）—— 五端统一判定
                runWhenReady(pm -> pm.seekTo(resumeMs));
            }
        });
    }

    public void toggle()      { runWhenReady(PlayerManager::toggle); }
    public void next()        { runWhenReady(PlayerManager::next); }
    public void previous()    { runWhenReady(PlayerManager::previous); }
    public void seekTo(long ms) { runWhenReady(pm -> pm.seekTo(ms)); }
    public void cycleSpeed()  { runWhenReady(PlayerManager::cycleSpeed); }
    public void cycleMode()   { runWhenReady(PlayerManager::cycleMode); }

    /** SeekBar 拖动标志位透传（原 MainActivity 直调 player().setUserSeeking 的替代入口） */
    public void setUserSeeking(boolean v) { runWhenReady(pm -> pm.setUserSeeking(v)); }

    /** Activity onStop 兜底快照（存最后一次播放位置） */
    public void snapshotPosition() {
        runWhenReady(PlayerManager::snapshot);
    }

    @Override
    protected void onCleared() {
        // 只解绑，不释放播放器 —— 播放器归 Service 所有，后台播放不中断（FR-1）
        if (connectedService != null) connectedService.removeStateListener(stateRelay);
        getApplication().unbindService(connection);
        repository.shutdown();
        super.onCleared();
    }
}
