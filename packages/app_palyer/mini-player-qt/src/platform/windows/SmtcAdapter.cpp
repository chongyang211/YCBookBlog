#include "platform/windows/SmtcAdapter.h"
#include "platform/stub/StubAdapter.h"

#include <QWidget>
#include <QMetaObject>
#include <QFileInfo>
#include <QUrl>

// 只有 MSVC + 已安装 Windows SDK 的 C++/WinRT 头文件时才编入真实实现
#if defined(_MSC_VER) && defined(__has_include)
#if __has_include(<winrt/Windows.Foundation.h>) && __has_include(<winrt/Windows.Media.h>)
#define MINIPLAYER_HAS_WINRT 1
#endif
#endif

#ifdef MINIPLAYER_HAS_WINRT

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <windows.systemmediatransportcontrolsinterop.h>

namespace winrt {
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Media;
}

namespace {

winrt::Windows::Media::SystemMediaTransportControls smtcFromHwnd(void* hwnd) {
    auto interop = winrt::get_activation_factory<winrt::Windows::Media::SystemMediaTransportControls,
                                                 ISystemMediaTransportControlsInterop>();
    winrt::Windows::Media::SystemMediaTransportControls controls{ nullptr };
    winrt::check_hresult(interop->GetForWindow(static_cast<HWND>(hwnd),
        winrt::guid_of<winrt::Windows::Media::SystemMediaTransportControls>(),
        winrt::put_abi(controls)));
    return controls;
}

} // namespace

namespace mp {

SmtcAdapter::SmtcAdapter(void* hwnd, QObject* parent)
    : SystemMediaAdapter(parent) {
    try {
        auto controls = smtcFromHwnd(hwnd);
        controls.IsPlayEnabled(true);
        controls.IsPauseEnabled(true);
        controls.IsNextEnabled(true);
        controls.IsPreviousEnabled(true);
        controls.IsStopEnabled(false);

        // ButtonPressed 在后台线程回调：排队到 Qt 主线程再处理
        SmtcAdapter* self = this;
        auto token = controls.ButtonPressed([self](const auto&, const auto& args) {
            self->onSystemButton(static_cast<int>(args.Button()));
        });

        m_impl = new winrt::Windows::Media::SystemMediaTransportControls(controls);
        m_token = new winrt::event_token(token);
    } catch (const winrt::hresult_error& err) {
        qWarning("[SMTC] init failed: %s", winrt::to_string(err.message()).c_str());
        m_impl = nullptr;
    }
}

SmtcAdapter::~SmtcAdapter() {
    if (!m_impl) return;
    auto* controls = static_cast<winrt::Windows::Media::SystemMediaTransportControls*>(m_impl);
    auto* token = static_cast<winrt::event_token*>(m_token);
    controls->ButtonPressed(*token);
    delete token;
    delete controls;
}

void SmtcAdapter::onSystemButton(int button) {
    // 跨线程：转到 Qt 主线程
    QMetaObject::invokeMethod(this, [this, button]{
        switch (static_cast<winrt::Windows::Media::SystemMediaTransportControlsButton>(button)) {
            case winrt::Windows::Media::SystemMediaTransportControlsButton::Play:  emit playRequested();  break;
            case winrt::Windows::Media::SystemMediaTransportControlsButton::Pause: emit pauseRequested(); break;
            case winrt::Windows::Media::SystemMediaTransportControlsButton::Next:  emit nextRequested();  break;
            case winrt::Windows::Media::SystemMediaTransportControlsButton::Previous: emit previousRequested(); break;
            default: break;
        }
    }, Qt::QueuedConnection);
}

void SmtcAdapter::setMetadata(const MediaItem& item) {
    m_item = item;
    if (item.durationMs > 0) m_durationMs = item.durationMs;
    publishMetadata();
    publishTimeline();
}

void SmtcAdapter::setPlaybackState(PlaybackState s) {
    m_state = s;
    if (!m_impl) return;
    auto* controls = static_cast<winrt::Windows::Media::SystemMediaTransportControls*>(m_impl);
    using S = winrt::Windows::Media::MediaPlaybackStatus;
    switch (s) {
        case PlaybackState::Playing:
        case PlaybackState::Loading:  controls->PlaybackStatus(S::Playing); break;
        case PlaybackState::Paused:
        case PlaybackState::Ended:    controls->PlaybackStatus(S::Paused);  break;
        case PlaybackState::Idle:
        case PlaybackState::Error:
        default:                      controls->PlaybackStatus(S::Closed);  break;
    }
}

void SmtcAdapter::setPosition(qint64 positionMs, qint64 durationMs) {
    m_positionMs = positionMs;
    if (durationMs > 0) m_durationMs = durationMs;
    publishTimeline();
}

void SmtcAdapter::publishMetadata() {
    if (!m_impl) return;
    auto* controls = static_cast<winrt::Windows::Media::SystemMediaTransportControls*>(m_impl);
    auto display = controls->DisplayUpdater();
    display.Type(winrt::Windows::Media::MediaPlaybackType::Music);
    auto music = display.MusicProperties();
    music.Title(m_item.title.toStdWString());
    music.Artist(m_item.artist == QLatin1String("Unknown") ? L"" : m_item.artist.toStdWString());
    music.AlbumTitle(m_item.album == QLatin1String("Unknown") ? L"" : m_item.album.toStdWString());
    if (!m_item.coverPath.isEmpty() && QFileInfo::exists(m_item.coverPath)) {
        try {
            const auto file = winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(
                m_item.coverPath.toStdWString()).get();
            display.Thumbnail(winrt::Windows::Storage::Streams::RandomAccessStreamReference::CreateFromFile(file));
        } catch (...) {}
    }
    display.Update();
}

void SmtcAdapter::publishTimeline() {
    if (!m_impl) return;
    auto* controls = static_cast<winrt::Windows::Media::SystemMediaTransportControls*>(m_impl);
    winrt::Windows::Media::SystemMediaTransportControlsTimelineProperties timeline;
    const auto pos = std::chrono::milliseconds(m_positionMs);
    const auto end = std::chrono::milliseconds(m_durationMs > 0 ? m_durationMs : m_positionMs);
    timeline.StartTime(winrt::clock::now() - pos);
    timeline.EndTime(winrt::clock::now() - pos + end);
    timeline.MinSeekWideRange(std::chrono::milliseconds(0));
    timeline.MaxSeekWideRange(end);
    timeline.MinSeekRewind(std::chrono::seconds(10));
    timeline.MaxSeekRewind(std::chrono::seconds(10));
    timeline.MinSeekForward(std::chrono::seconds(30));
    timeline.MaxSeekForward(std::chrono::seconds(30));
    controls->UpdateTimelineProperties(timeline);
}

SystemMediaAdapter* createSmtcAdapter(QObject* parent) {
    auto* widget = qobject_cast<QWidget*>(parent);
    if (!widget) return new StubAdapter(parent);
    const void* hwnd = reinterpret_cast<const void*>(widget->winId());
    auto* adapter = new SmtcAdapter(const_cast<void*>(hwnd), parent);
    return adapter;
}

} // namespace mp

#else   // !MINIPLAYER_HAS_WINRT → mingw 或缺少 WinRT 头文件：降级 Stub

namespace mp {

SystemMediaAdapter* createSmtcAdapter(QObject* parent) {
    return new StubAdapter(parent);
}

} // namespace mp

#endif  // MINIPLAYER_HAS_WINRT
