#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>

#include "platform/macos/MacNowPlayingAdapter.h"

#include <QFileInfo>
#include <QString>

// 接收 MPRemoteCommand 的 target；命令转成 Qt 信号发回主线程（ObjC 类只能定义在全局作用域）
@interface MPCommandTarget : NSObject
@property (nonatomic, copy) void (^onPlay)(void);
@property (nonatomic, copy) void (^onPause)(void);
@property (nonatomic, copy) void (^onToggle)(void);
@property (nonatomic, copy) void (^onNext)(void);
@property (nonatomic, copy) void (^onPrevious)(void);
@property (nonatomic, copy) void (^onSeek)(double seconds);
@end

// MPRemoteCommand 要求 action 方法返回 MPRemoteCommandHandlerStatus（或带 completion handler），
// 否则 addTarget:action: 会抛 NSInternalInconsistencyException。
@implementation MPCommandTarget
- (MPRemoteCommandHandlerStatus)play        { if (self.onPlay)      self.onPlay();      return MPRemoteCommandHandlerStatusSuccess; }
- (MPRemoteCommandHandlerStatus)pause       { if (self.onPause)     self.onPause();     return MPRemoteCommandHandlerStatusSuccess; }
- (MPRemoteCommandHandlerStatus)toggle      { if (self.onToggle)    self.onToggle();    return MPRemoteCommandHandlerStatusSuccess; }
- (MPRemoteCommandHandlerStatus)next        { if (self.onNext)      self.onNext();      return MPRemoteCommandHandlerStatusSuccess; }
- (MPRemoteCommandHandlerStatus)previous    { if (self.onPrevious)  self.onPrevious();  return MPRemoteCommandHandlerStatusSuccess; }
- (MPRemoteCommandHandlerStatus)seek:(MPRemoteCommandEvent*)event {
    if (self.onSeek && [event isKindOfClass:[MPChangePlaybackPositionCommandEvent class]])
        self.onSeek(((MPChangePlaybackPositionCommandEvent*)event).positionTime);
    return MPRemoteCommandHandlerStatusSuccess;
}
@end

namespace mp {

namespace {

struct MacImpl {
    MPCommandTarget* target = nullptr;
    NSMutableArray* commands = nullptr;   // 已注册 target 的 MPRemoteCommand，析构时逐个 removeTarget
};

} // namespace

MacNowPlayingAdapter::MacNowPlayingAdapter(QObject* parent)
    : SystemMediaAdapter(parent) {
    @autoreleasepool {
        auto* impl = new MacImpl;
        impl->target = [[MPCommandTarget alloc] init];
        impl->commands = [[NSMutableArray alloc] init];
        m_impl = impl;

        MacNowPlayingAdapter* adapter = this;
        impl->target.onPlay      = ^{ emit adapter->playRequested(); };
        impl->target.onPause     = ^{ emit adapter->pauseRequested(); };
        // 抽象层没有 toggle 信号：按本地缓存的播放状态二选一
        impl->target.onToggle    = ^{
            if (adapter->m_state == PlaybackState::Playing) emit adapter->pauseRequested();
            else                                             emit adapter->playRequested();
        };
        impl->target.onNext      = ^{ emit adapter->nextRequested(); };
        impl->target.onPrevious  = ^{ emit adapter->previousRequested(); };
        impl->target.onSeek      = ^(double seconds){ emit adapter->seekRequested(static_cast<qint64>(seconds * 1000.0)); };

        MPRemoteCommandCenter* cc = [MPRemoteCommandCenter sharedCommandCenter];
        auto add = [&](MPRemoteCommand* cmd, SEL action) {
            [cmd addTarget:impl->target action:action];
            [impl->commands addObject:cmd];
        };
        add(cc.playCommand,                    @selector(play));
        add(cc.pauseCommand,                   @selector(pause));
        add(cc.togglePlayPauseCommand,         @selector(toggle));
        add(cc.nextTrackCommand,               @selector(next));
        add(cc.previousTrackCommand,           @selector(previous));
        add(cc.changePlaybackPositionCommand,  @selector(seek:));
    }
}

MacNowPlayingAdapter::~MacNowPlayingAdapter() {
    @autoreleasepool {
        auto* impl = static_cast<MacImpl*>(m_impl);
        if (!impl) return;
        for (MPRemoteCommand* cmd in impl->commands)
            [cmd removeTarget:impl->target];
        [impl->commands release];
        [impl->target release];
        // 撤下控制中心条目，避免残留"幽灵"播放项
        [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo = nil;
        delete impl;
    }
}

void MacNowPlayingAdapter::setMetadata(const MediaItem& item) {
    m_item = item;
    m_durationMs = item.durationMs > 0 ? item.durationMs : m_durationMs;
    publish();
}

void MacNowPlayingAdapter::setPlaybackState(PlaybackState s) {
    m_state = s;
    publish();
}

void MacNowPlayingAdapter::setPosition(qint64 positionMs, qint64 durationMs) {
    m_positionMs = positionMs;
    if (durationMs > 0) m_durationMs = durationMs;
    publish();
}

void MacNowPlayingAdapter::publish() {
    @autoreleasepool {
        NSMutableDictionary* info = [NSMutableDictionary dictionary];
        const QString title = m_item.title.isEmpty() ? QStringLiteral("MiniPlayer") : m_item.title;
        info[MPMediaItemPropertyTitle] = title.toNSString();
        if (!m_item.artist.isEmpty() && m_item.artist != QLatin1String("Unknown"))
            info[MPMediaItemPropertyArtist] = m_item.artist.toNSString();
        if (!m_item.album.isEmpty() && m_item.album != QLatin1String("Unknown"))
            info[MPMediaItemPropertyAlbumTitle] = m_item.album.toNSString();
        if (m_durationMs > 0)
            info[MPMediaItemPropertyPlaybackDuration] = @(m_durationMs / 1000.0);
        info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = @(m_positionMs / 1000.0);
        info[MPNowPlayingInfoPropertyPlaybackRate] = @(m_state == PlaybackState::Playing ? 1.0 : 0.0);

        // 封面：扫描阶段由 yc_media 落到缓存文件，这里直接读成 NSImage
        if (!m_item.coverPath.isEmpty() && QFileInfo::exists(m_item.coverPath)) {
            NSImage* image = [[NSImage alloc] initWithContentsOfFile:m_item.coverPath.toNSString()];
            if (image) {
                MPMediaItemArtwork* art = [[MPMediaItemArtwork alloc]
                    initWithBoundsSize:image.size
                           requestHandler:^NSImage*(CGSize) { return image; }];
                if (art) info[MPMediaItemPropertyArtwork] = art;
            }
        }

        MPNowPlayingInfoCenter* center = [MPNowPlayingInfoCenter defaultCenter];
        center.nowPlayingInfo = info;
        switch (m_state) {
            case PlaybackState::Playing:
            case PlaybackState::Loading:
                center.playbackState = MPNowPlayingPlaybackStatePlaying; break;
            case PlaybackState::Idle:
                center.playbackState = MPNowPlayingPlaybackStateStopped; break;
            case PlaybackState::Error:
                center.playbackState = MPNowPlayingPlaybackStateInterrupted; break;
            case PlaybackState::Paused:
            case PlaybackState::Ended:
            default:
                center.playbackState = MPNowPlayingPlaybackStatePaused; break;
        }
    }
}

SystemMediaAdapter* createMacNowPlayingAdapter(QObject* parent) {
    return new MacNowPlayingAdapter(parent);
}

} // namespace mp
