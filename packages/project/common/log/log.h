// ============================================================================
// log/log.h — common::log 日志库对外接口
//
// 功能：分级日志（Trace/Debug/Info/Warn/Error）+ 控制台与文件双输出 +
//       文件按大小滚动清理 + 后台线程异步落盘（业务线程不做磁盘 IO）
// 使用场景：任何需要打日志的工程；用来替代各处自制的 std::cout Logger
// 关系：实现在 log/log.cpp，示例见 examples/log_example.cpp
// ============================================================================

#ifndef COMMON_LOG_LOG_H_
#define COMMON_LOG_LOG_H_

#include <atomic>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>

// 日志命名空间：clog（common log）
namespace clog {

// 日志级别：数值越小越详细，过滤时"低于设定级别"的日志被丢弃
enum class LogLevel {
    Trace = 0,   // 追踪：最细粒度的流程跟踪，只在排查问题时开
    Debug = 1,   // 调试：开发期调试信息
    Info  = 2,   // 信息：正常运行的关键节点，默认级别
    Warn  = 3,   // 警告：有问题但不影响继续运行
    Error = 4,   // 错误：出错且影响了本次操作
    Off   = 5,   // 关闭：作为"设定级别"使用时表示一条都不输出
};

// 日志配置：Init 时一次性传入
struct LogConfig {
    LogLevel    level = LogLevel::Info;   // 最低输出级别，低于它的日志直接丢弃
    bool        console = true;           // 是否同时输出到控制台（std::cout）
    bool        file_enabled = false;     // 是否写入文件
    std::string file_path = "app.log";    // 日志文件路径（滚动文件在它后面加 .1 .2 ...）
    std::uintmax_t max_file_size = 10 * 1024 * 1024;  // 单文件上限（字节），超过触发滚动
    int         max_files = 5;            // 最多保留几个历史滚动文件，防磁盘被写满
};

// 全局日志器（单例）：所有线程共用一个实例
// 设计思想：业务线程只把日志文本投进内存队列，真正的格式化落盘由后台线程做，
// 这样磁盘慢不会拖慢业务线程（典型的生产者-消费者模型）
class Logger {
public:
    // 魔法单例：C++11 起函数内静态变量的初始化是线程安全的
    static Logger& Instance();

    // 初始化配置并启动后台写线程；建议在 main 最开头调用一次，重复调用只刷新级别
    void Init(const LogConfig& cfg);

    // 运行期动态调整输出级别（线程安全，立即生效）
    void SetLevel(LogLevel level);

    // 读取当前输出级别（线程安全）
    LogLevel GetLevel() const;

    // 判断某级别当前是否会被输出；宏用它提前短路，避免白白拼日志字符串
    bool Enabled(LogLevel level) const;

    // 核心入口：投递一条日志（任何线程可调，线程安全）
    // file/line 由宏自动填调用位置，msg 为已拼好的文本
    void Log(LogLevel level, const char* file, int line, const std::string& msg);

    // 阻塞直到队列里所有日志都已写完（退出前、断言文件内容前调用）
    void Flush();

    // 当前日志文件路径（未开文件日志时返回配置里的路径）
    std::string LogFilePath() const;

    // 析构时停掉后台线程并冲刷文件，进程退出不丢日志
    ~Logger();

    Logger(const Logger&) = delete;             // 单例禁止拷贝
    Logger& operator=(const Logger&) = delete;  // 单例禁止赋值

private:
    Logger() = default;  // 只允许 Instance() 创建

    // 一条待写日志：级别决定控制台颜色标记，text 是格式化好的整行
    struct Item {
        LogLevel    level;
        std::string text;
    };

    // 后台线程主循环：不断从队列取日志，写文件 + 打控制台
    void WorkerLoop();

    // 把一行日志写入当前文件，超过大小上限时触发滚动（调用方需持有 file_mtx_）
    void WriteToFile(const std::string& line);

    // 滚动：app.log 改名为 app.log.1，旧的 .1 变 .2，依次后移，删掉超数的最老文件
    void RotateLocked();

    // 打开（或重新打开）日志文件，并记录当前文件大小
    void OpenFileLocked();

    // 格式化一条日志为整行文本：时间 [级别] [文件:行号] 内容
    std::string Format(LogLevel level, const char* file, int line,
                       const std::string& msg) const;

    // 配置（Init 之后只读，无需加锁）
    LogConfig cfg_;
    // 当前输出级别，用 atomic 存整数：Log 是全程序最热的路径之一，要免锁快速过滤
    std::atomic<int> level_{static_cast<int>(LogLevel::Info)};

    // ---- 内存队列（生产者：各业务线程；消费者：后台线程）----
    std::mutex              q_mtx_;    // 保护队列与 stop_ 标志
    std::condition_variable cv_;       // 队列非空或收到停止时唤醒后台线程（防自旋空转）
    std::deque<Item>        queue_;    // 待写日志队列
    bool                    stop_ = false;  // 停机标志：置位后队列写完即退出
    std::atomic<int>        busy_{0};  // 正在落盘的条数：Flush 等它归零保证真正写完
    std::thread             worker_;   // 后台写线程

    // ---- 文件写入（只有后台线程调用，但为稳妥仍加锁）----
    std::mutex    file_mtx_;           // 保护下面三个文件相关成员
    std::ofstream stream_;             // 当前日志文件流（append 模式）
    std::uintmax_t current_size_ = 0;  // 当前文件已写字节数，用于判断是否该滚动
};

}  // namespace clog

// ---------------------------------------------------------------------------
// 便捷宏：CLOG_INFO("x=" << x) 写法，流式拼接，自动带上文件与行号
// ---------------------------------------------------------------------------

// 通用宏：先判级别避免白拼字符串，再格式化并投递
#define CLOG_LOG(lvl, msg)                                                        \
    do {                                                                          \
        if (clog::Logger::Instance().Enabled(lvl)) {                              \
            std::ostringstream clog_ss_;                                          \
            clog_ss_ << msg;                                                      \
            clog::Logger::Instance().Log(lvl, __FILE__, __LINE__, clog_ss_.str());\
        }                                                                         \
    } while (0)

#define CLOG_TRACE(msg) CLOG_LOG(clog::LogLevel::Trace, msg)
#define CLOG_DEBUG(msg) CLOG_LOG(clog::LogLevel::Debug, msg)
#define CLOG_INFO(msg)  CLOG_LOG(clog::LogLevel::Info, msg)
#define CLOG_WARN(msg)  CLOG_LOG(clog::LogLevel::Warn, msg)
#define CLOG_ERROR(msg) CLOG_LOG(clog::LogLevel::Error, msg)

#endif  // COMMON_LOG_LOG_H_
