// 应用入口。
// 对应书中 §03 阶段① MVP 骨架。
//
// Qt 的"心跳" = QApplication::exec() 的事件循环：
//   - 一切 Widget 事件、信号槽排队、QTimer、QMediaPlayer 回调都走这个 loop
//   - 任何同步耗时操作（如主线程遍历 10 万文件）都会堵死 UI → §04 要移到 QThread

#include <QApplication>
#include <QFile>
#include <QDir>
#include <QStandardPaths>

#include "data/DbManager.h"
#include "service/ThemeManager.h"
#include "platform/SystemMediaAdapter.h"
#include "ui/MainWindow.h"
#include "types/MediaItem.h"

#include <yc/yc_log.h>

// 平台适配器工厂（定义在各平台的适配器源文件里，只编进主程序）
namespace mp {
#ifdef Q_OS_MACOS
SystemMediaAdapter* createMacNowPlayingAdapter(QObject* parent);
#endif
#ifdef Q_OS_LINUX
SystemMediaAdapter* createMprisAdapter(QObject* parent);
#endif
#ifdef Q_OS_WIN
SystemMediaAdapter* createSmtcAdapter(QObject* parent);
#endif
}

namespace {

// Qt 消息 → yc_log 级别
int qtLevelFor(QtMsgType type) {
    switch (type) {
        case QtDebugMsg:    return YC_LOG_DEBUG;
        case QtInfoMsg:     return YC_LOG_INFO;
        case QtWarningMsg:  return YC_LOG_WARN;
        case QtCriticalMsg:
        case QtFatalMsg:
        default:            return YC_LOG_ERROR;
    }
}

/**
 * Qt 消息处理器：把 qDebug/qWarning/qCritical 转发到 yc_log（统一分级、滚动文件）。
 * yc_log 控制台输出直接写 stderr、不经 Qt，不会递归。
 */
void qtMessageToYcLog(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    const QByteArray file = ctx.file ? QByteArray(ctx.file) : QByteArray();
    const QByteArray message = msg.toUtf8();
    yc_log_write(qtLevelFor(type), "qt", file.constData(), ctx.line, message.constData());
    if (type == QtFatalMsg) {
        yc_log_flush(1000);
        abort();
    }
}

// 初始化 yc_log：写 <AppData>/logs/miniplayer.log，2MB 滚动、保留 5 份、异步落盘
void initYcLog(const QString& dataDir) {
    const QString logDir = dataDir + QStringLiteral("/logs");
    QDir().mkpath(logDir);
    const QByteArray logPath = (logDir + QStringLiteral("/miniplayer.log")).toUtf8();

    yc_log_config cfg;
    yc_log_config_init(&cfg);
    cfg.level          = YC_LOG_INFO;
    cfg.console        = 1;
    cfg.file_path      = logPath.constData();
    cfg.max_file_bytes = 2 * 1024 * 1024;
    cfg.max_files      = 5;
    cfg.async          = 1;
    if (yc_log_init(&cfg) != YC_OK) {
        qWarning("[main] yc_log_init failed, log file disabled");
    }
    qInstallMessageHandler(qtMessageToYcLog);
}

// 按平台注入系统媒体控制实现（MINIPLAYER_MEDIA_ADAPTER 由 CMake 按系统给出）
void installMediaAdapter() {
#if defined(MINIPLAYER_MEDIA_ADAPTER)
    const QString adapter = QStringLiteral(MINIPLAYER_MEDIA_ADAPTER);
#else
    const QString adapter = QStringLiteral("stub");
#endif
    if (adapter == QLatin1String("macos")) {
#ifdef Q_OS_MACOS
        mp::SystemMediaAdapter::setFactory([](QObject* parent) { return mp::createMacNowPlayingAdapter(parent); });
#endif
    } else if (adapter == QLatin1String("mpris")) {
#ifdef Q_OS_LINUX
        mp::SystemMediaAdapter::setFactory([](QObject* parent) { return mp::createMprisAdapter(parent); });
#endif
    } else if (adapter == QLatin1String("smtc")) {
#ifdef Q_OS_WIN
        mp::SystemMediaAdapter::setFactory([](QObject* parent) { return mp::createSmtcAdapter(parent); });
#endif
    }
}

} // namespace

int main(int argc, char* argv[]) {
    // 注册自定义类型（Q_DECLARE_METATYPE 不够，还要 qRegisterMetaType 才能跨线程传）
    qRegisterMetaType<mp::MediaItem>("mp::MediaItem");
    qRegisterMetaType<mp::PlaybackState>("mp::PlaybackState");
    qRegisterMetaType<mp::LoopMode>("mp::LoopMode");
    // Scanner 跨 QThread 用 Qt::QueuedConnection 投递 QVector<MediaItem>——
    // Qt 6 的 QVector 已是 QList 别名；两种名字都注册一遍更稳
    qRegisterMetaType<QList<mp::MediaItem>>("QList<mp::MediaItem>");
    qRegisterMetaType<QVector<mp::MediaItem>>("QVector<mp::MediaItem>");

    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("YCCoding");
    QCoreApplication::setOrganizationDomain("yccoding.com");
    QCoreApplication::setApplicationName("MiniPlayer");
    QCoreApplication::setApplicationVersion("0.1.0");

    // ---------------- 数据目录与日志 ----------------
    // Linux  : ~/.local/share/MiniPlayer/
    // macOS  : ~/Library/Application Support/MiniPlayer/
    // Windows: %APPDATA%/MiniPlayer
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);

    initYcLog(dataDir);
    qInfo("[main] start, data dir: %s", qUtf8Printable(dataDir));

    // ---------------- 数据库初始化 ----------------
    const QString dbPath = dataDir + QStringLiteral("/library.db");
    if (!mp::DbManager::instance().init(dbPath)) {
        qWarning("[main] 数据库初始化失败: %s", qUtf8Printable(dbPath));
        // 不致命——内存模式仍可运行
    }

    // ---------------- 系统媒体控制（锁屏 / 控制中心 / 媒体键） ----------------
    installMediaAdapter();

    // ---------------- 主题（深浅色自动跟随系统） ----------------
    mp::ThemeManager::instance().applyInitial();

    // 加载全局 QSS（打包进资源文件）
    QFile qssFile(QStringLiteral(":/resources/style.qss"));
    if (qssFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qssFile.readAll()));
    }

    // ---------------- 主窗口 ----------------
    mp::MainWindow w;
    w.resize(1200, 760);
    w.show();

    const int rc = app.exec();

    yc_log_flush(1000);   // 异步模式下退出前刷盘，避免丢尾部日志
    yc_log_shutdown();
    return rc;
}
