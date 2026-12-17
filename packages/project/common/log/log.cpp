// ============================================================================
// log/log.cpp — common::log 日志库实现
//
// 功能：实现 log.h 声明的单例日志器：异步队列、格式化、文件滚动
// 使用场景：被 common::log 的使用者间接链接，不直接 include
// 关系：对应接口在 log/log.h，用法示例在 examples/log_example.cpp
// ============================================================================

#include "log/log.h"

#include <chrono>
#include <ctime>      // localtime_r / std::tm / std::put_time
#include <iostream>   // std::cout（控制台输出）
#include <iomanip>    // std::put_time / std::setw
#include <sstream>
#include <utility>
#include <vector>

// C++17 文件系统库：建目录、查文件大小、滚动改名
#include <filesystem>

namespace clog {

// ---------------------------------------------------------------------------
// 单例
// ---------------------------------------------------------------------------

// 魔法单例：函数内 static 变量首次调用时构造，且 C++11 保证初始化线程安全
Logger& Logger::Instance() {
    static Logger inst;
    return inst;
}

// 析构：停后台线程、关文件（进程正常退出时执行，保证缓冲的日志都落盘）
Logger::~Logger() {
    {
        // 加队列锁置停机标志，再唤醒后台线程
        std::lock_guard<std::mutex> lock(q_mtx_);
        stop_ = true;
    }
    cv_.notify_all();                        // 唤醒可能在 wait 的后台线程
    if (worker_.joinable()) {                // join 等它把剩余日志写完再退出
        worker_.join();
    }
    if (stream_.is_open()) {                 // 关闭日志文件
        stream_.close();
    }
}

// ---------------------------------------------------------------------------
// 初始化与配置
// ---------------------------------------------------------------------------

// 初始化：记下配置、换算级别、启动后台线程；幂等（重复调用只更新级别）
void Logger::Init(const LogConfig& cfg) {
    std::lock_guard<std::mutex> lock(q_mtx_);
    cfg_ = cfg;
    // Off 用一个比所有级别都大的数表示阈值，让"数值不小于阈值才输出"的比较天然全拒
    level_.store(cfg.level == LogLevel::Off
                     ? 99
                     : static_cast<int>(cfg.level),
                 std::memory_order_relaxed);
    if (worker_.joinable()) {  // 已启动过则不再重复起线程
        return;
    }
    stop_ = false;                              // 复位停机标志（防二次 Init）
    worker_ = std::thread(&Logger::WorkerLoop, this);  // 启动消费者线程
}

// 运行期改级别：只动 atomic，业务线程立即按新级别过滤
void Logger::SetLevel(LogLevel level) {
    level_.store(level == LogLevel::Off ? 99 : static_cast<int>(level),
                 std::memory_order_relaxed);
}

// 读当前级别
LogLevel Logger::GetLevel() const {
    int v = level_.load(std::memory_order_relaxed);
    return v >= 99 ? LogLevel::Off : static_cast<LogLevel>(v);
}

// 级别是否启用：Off 永远不输出；消息级别数值不小于阈值才输出
// （级别数值越小越详细：阈值 Info 时，Debug/Trace 数值更小所以被丢弃）
// 用 relaxed 序列即可：这里只做过滤，不涉及跨线程数据依赖
bool Logger::Enabled(LogLevel level) const {
    return level != LogLevel::Off &&
           static_cast<int>(level) >= level_.load(std::memory_order_relaxed);
}

// 当前日志文件路径
std::string Logger::LogFilePath() const {
    return cfg_.file_path;
}

// ---------------------------------------------------------------------------
// 日志投递（生产者侧，任何线程可调）
// ---------------------------------------------------------------------------

// 核心入口：格式化后投进队列就返回，磁盘 IO 交给后台线程
void Logger::Log(LogLevel level, const char* file, int line,
                 const std::string& msg) {
    if (!Enabled(level)) {   // 双重保险：宏已过滤，直接调用本函数的也过滤
        return;
    }
    Item item;                                 // 组装一条日志
    item.level = level;
    item.text  = Format(level, file, line, msg);
    {
        std::lock_guard<std::mutex> lock(q_mtx_);  // 队列入队要加锁
        queue_.push_back(std::move(item));         // move 避免 string 拷贝
    }
    cv_.notify_one();   // 叫醒后台线程来消费（没有消费者在等也不出错）
}

// 阻塞等待队列清空且没有正在写的条目
void Logger::Flush() {
    std::unique_lock<std::mutex> lock(q_mtx_);
    // 条件变量谓词写法：假唤醒（系统原因无谓醒来）时谓词不满足会继续等
    cv_.wait(lock, [this] { return queue_.empty() && busy_.load() == 0; });
}

// ---------------------------------------------------------------------------
// 后台线程（消费者侧）
// ---------------------------------------------------------------------------

// 后台线程主循环：取日志，写文件、打控制台；stop_ 且队列空时退出
void Logger::WorkerLoop() {
    while (true) {
        Item item;
        {
            std::unique_lock<std::mutex> lock(q_mtx_);
            // 队列空且未停机就睡眠等待；条件变量内部会先释放锁，醒来再拿锁
            cv_.wait(lock, [this] { return !queue_.empty() || stop_; });
            if (queue_.empty()) {   // 走到这里队列必空：若同时 stop_ 则收工
                break;
            }
            item = std::move(queue_.front());  // 取走队头
            queue_.pop_front();
        }
        busy_.fetch_add(1);                    // 标记"正在写"，让 Flush 等得到
        // 文件与控制台输出都在锁外做：慢 IO 不占队列锁，业务线程投递不被卡
        if (cfg_.file_enabled) {
            WriteToFile(item.text);
        }
        if (cfg_.console) {
            // 控制台加独立锁，保证多线程日志整行不串（printf 撕裂问题）
            static std::mutex cout_mtx;
            std::lock_guard<std::mutex> lock(cout_mtx);
            std::cout << item.text << '\n';
        }
        {                                      // 持锁把 busy_ 减回 0：Flush 的谓词在锁内检查
            std::lock_guard<std::mutex> lock(q_mtx_);   // 不持锁减会产生"检查与等待之间"的唤醒丢失竞态
            busy_.fetch_sub(1);                // 写完，解除 Flush 的等待条件
        }
        cv_.notify_all();                      // 叫醒可能正在 Flush 的线程复查谓词
        if (stop_) {                           // 停机状态下尽快清空队列退出
            continue;
        }
    }
}

// ---------------------------------------------------------------------------
// 格式化
// ---------------------------------------------------------------------------

// 拼一行完整日志：2026-12-17 16:23:45.123 [I] [main.cpp:42] 内容
std::string Logger::Format(LogLevel level, const char* file, int line,
                           const std::string& msg) const {
    // 取当前墙上时间并拆到毫秒精度
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmv {};                          // 先清零再填充，避免脏内存
    localtime_r(&t, &tmv);                   // 线程安全版 localtime
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  now.time_since_epoch()) % 1000;  // 毫秒部分（0~999）

    std::ostringstream os;
    os << std::put_time(&tmv, "%Y-%m-%d %H:%M:%S")      // 日期时间到秒
       << '.' << std::setw(3) << std::setfill('0')      // 毫秒固定 3 位补零
       << ms.count()
       << " [";                                         // 级别单字符标记
    switch (level) {                                    // T/D/I/W/E 五个标记
        case LogLevel::Trace: os << 'T'; break;
        case LogLevel::Debug: os << 'D'; break;
        case LogLevel::Info:  os << 'I'; break;
        case LogLevel::Warn:  os << 'W'; break;
        case LogLevel::Error: os << 'E'; break;
        default:              os << '?'; break;
    }
    os << "] [";                                        // 来源文件:行号
    // 只取文件名不要路径：日志里更短更易读
    std::string src = file ? file : "";
    auto pos = src.find_last_of("/\\");
    if (pos != std::string::npos) {
        src = src.substr(pos + 1);
    }
    os << src << ':' << line << "] " << msg;
    return os.str();
}

// ---------------------------------------------------------------------------
// 文件写入与滚动
// ---------------------------------------------------------------------------

// 写一行到当前文件；文件大小超上限则先滚动再写
void Logger::WriteToFile(const std::string& line) {
    std::lock_guard<std::mutex> lock(file_mtx_);   // 文件操作全程串行
    if (!stream_.is_open()) {                      // 首次写或滚动后未打开
        OpenFileLocked();
    }
    if (!stream_.is_open()) {                      // 打不开（权限/路径问题）就放弃，绝不抛异常打断业务
        return;
    }
    // 估算本行写入后的体积：+1 是换行符
    if (current_size_ + line.size() + 1 > cfg_.max_file_size) {
        RotateLocked();                            // 超限：滚动改名换新文件
    }
    stream_ << line << '\n';                       // 写入并立即冲刷：进程被杀也尽量不丢已产出的日志
    stream_.flush();
    current_size_ += line.size() + 1;              // 维护大小计数，免得反复查文件系统
}

// 打开日志文件：自动建父目录、append 模式续写、记录当前大小
void Logger::OpenFileLocked() {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path p(cfg_.file_path);                    // 统一成 path 对象方便取父目录
    if (p.has_parent_path()) {                     // 有目录部分才需要创建
        fs::create_directories(p.parent_path(), ec);  // 不存在则逐级创建，已存在不算错
        ec.clear();
    }
    if (fs::exists(p, ec)) {                       // 续写旧文件：先记下它已有多大
        current_size_ = fs::file_size(p, ec);
        if (ec) current_size_ = 0;
    } else {
        current_size_ = 0;                         // 新文件从 0 开始
    }
    ec.clear();
    stream_.open(p, std::ios::app);                // append 模式：进程重启不覆盖旧日志
}

// 滚动：app.log 变 app.log.1，.1 变 .2，以此类推；最老的（.max_files）被顶掉删除
void Logger::RotateLocked() {
    namespace fs = std::filesystem;
    stream_.close();                               // 先关当前文件才能改名
    std::error_code ec;
    // 从最老的开始往后挪：.N-1 改成 .N，腾出 .1 的位置
    // 反向（从大到小）挪才不会覆盖还没挪走的文件
    for (int i = cfg_.max_files - 1; i >= 1; --i) {
        fs::path from = cfg_.file_path + "." + std::to_string(i);
        fs::path to   = cfg_.file_path + "." + std::to_string(i + 1);
        if (fs::exists(from, ec)) {
            fs::rename(from, to, ec);              // POSIX rename 原子替换目标文件
            ec.clear();
        }
    }
    // 当前文件让位成 .1
    fs::rename(cfg_.file_path, cfg_.file_path + ".1", ec);
    ec.clear();
    OpenFileLocked();                              // 重新打开全新的 app.log
}

}  // namespace clog
