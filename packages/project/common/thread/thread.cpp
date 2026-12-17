// Copyright © 1998 - 2023 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：Thread 类的实现，核心是主循环 RunCtx 与任务队列的入队/出队。
// ② 使用场景：一般不直接 include 本文件，通过 thread.h 的 Post/Stop 等接口使用。
// ③ 与其他文件的关系：实现 thread.h 声明的接口；用 thread_local 支撑 this_thread::Handle()。
//

#include "thread.h"

#include <future>
#include <pthread.h>

namespace facility {

// 当前系统线程对应的 Thread 对象（线程局部）。
// thread_local 保证每个系统线程各有一份独立指针，由 SetupThreadLocal 在线程内写入，
// this_thread::Handle() 在同一线程内读取，因此读写天然无竞争，不需要加锁。
static thread_local Thread* this_thr = nullptr;  // 当前线程对应的 Thread 对象（线程局部）

namespace {

// 设置当前线程名（不同平台签名不同）
void SetCurrentThreadName(const std::string& name) {
  // 空名字直接跳过，避免无意义的系统调用
  if (name.empty()) return;
#if defined(__APPLE__)
  // macOS 平台只能给"当前线程"改名，所以不需要传线程句柄
  ::pthread_setname_np(name.c_str());
#else
  // 其他平台支持给任意线程改名，需显式传入自己的 pthread 句柄
  ::pthread_setname_np(::pthread_self(), name.c_str());
#endif
}

}  // namespace

// 析构：负责安全收尾。先请求停止，再等待线程真正退出，
// 这样对象内存释放时绝不会还有线程在访问它的成员。
Thread::~Thread() {
  // 置停止标记并唤醒主循环，让它跑完队列里的剩余任务后退出
  Stop();
  // join 阻塞等待线程函数返回，防止"对象析构了线程还在跑"的经典悬垂 this 错误
  if (thr_ && thr_->joinable()) thr_->join();
}

// 构造函数：故意什么都不做，真正的系统线程推迟到 Start() 才创建（两段式初始化）
Thread::Thread() = default;

void Thread::Start() {
  // 等新线程跑完 SetupThreadLocal（填好 this_thr / id_）再返回，
  // 这样调用方在 Start() 之后立刻用 Id() 也能拿到正确的值。
  // 手法：promise/future 做一次性的"启动完成"握手。
  auto started = std::make_shared<std::promise<void>>();
  auto ready = started->get_future();
  // shared_ptr 拷贝进 lambda：promise 只能被 set 一次且 lambda 按值捕获，用共享指针管理其生命周期
  thr_ = std::make_unique<std::thread>([this, started]() {
    // 第一步：绑定线程局部数据（this_thr、id_、线程名）
    SetupThreadLocal();
    // 第二步：通知 Start() 里的等待者"初始化完成"
    started->set_value();
    // 第三步：进入主循环，直到 Stop() 被调用才返回
    RunCtx();
  });
  // 阻塞等待新线程完成初始化，保证 Start() 返回后线程已可用
  ready.wait();
}

// 请求停止：可在任意线程调用，且可多次调用（幂等）
void Thread::Stop() {
  {
    // 临界区只做一件事：把停止标记置真，锁持有时间极短
    std::lock_guard<std::mutex> lock(mtx_);
    stopped_ = true;
  }
  cv_.notify_all();  // 唤醒阻塞在 wait 上的主循环
}

// 绑定线程局部数据：必须在本系统线程内执行（写入 this_thr / id_）
void Thread::SetupThreadLocal() {
  // 记录"当前系统线程 ↔ Thread 对象"的映射，this_thread::Handle() 全靠它
  this_thr = this;
  // 用系统线程 id 的哈希值当作本框架的线程 ID，仅用于日志与比较
  id_ = static_cast<unsigned long int>(std::hash<std::thread::id>{}(std::this_thread::get_id()));  // NOLINT
  // 给系统线程命名，方便调试器和崩溃日志识别线程身份
  SetCurrentThreadName(name_);
}

// 入队：生产者侧，可被任意线程并发调用
void Thread::Enqueue(std::function<void()> task) {
  {
    // 加锁保护队列；先检查停止标记，避免停止后还往队列塞任务
    std::lock_guard<std::mutex> lock(mtx_);
    // 已停止则静默丢弃任务（调用方不应再依赖执行结果）
    if (stopped_) return;
    // FIFO：新任务排到队尾
    tasks_.push_back(std::move(task));
  }
  // 锁外再通知，减小临界区；只唤醒一个等待者即可（一次取一个任务）
  cv_.notify_one();  // 只唤醒一个等待者即可（一次取一个任务）
}

// 任务完成钩子的默认实现：什么都不做，留给子类（如 ExtensibleThread）重写
void Thread::OnTaskDone() {}

// 主循环（消费者）：在 Thread 自己的系统线程内执行，直到 Stop() 且队列排空才返回
void Thread::RunCtx() {
  // 兼容 StartInCurrentThread 场景：重复初始化是幂等的，无副作用
  SetupThreadLocal();
  while (true) {
    // 每轮先在锁内取一个任务，再到锁外执行
    std::function<void()> task;
    {
      // unique_lock 是配合条件变量 wait 的必要选择（wait 内部需要解锁再重新加锁）
      std::unique_lock<std::mutex> lock(mtx_);
      // 条件变量防自旋：没任务时线程睡眠让出 CPU；谓词同时防虚假唤醒，
      // 被"有新任务"或"被要求停止"二者之一唤醒才往下走
      cv_.wait(lock, [this]() { return stopped_ || !tasks_.empty(); });  // 防虚假唤醒
      // 只有"要求停止"且队列已排空才真正退出；还有任务则继续消费完
      if (tasks_.empty()) {
        if (stopped_) return;  // 停止且任务已排空 → 退出主循环
        continue;
      }
      // 用移动语义取走队头任务，避免拷贝可调用对象的开销
      task = std::move(tasks_.front());
      tasks_.pop_front();
    }
    // 锁外执行任务，避免持锁运行用户代码（用户代码里若再 Post 会死锁）
    if (task) task();  // 锁外执行任务，避免持锁运行用户代码
    // 每个任务执行完触发钩子，子类在这里扩展行为
    OnTaskDone();      // 任务完成钩子（子类可扩展）
  }
}

// 返回当前系统线程对应的 Thread 对象；普通线程（非本框架创建）返回 nullptr
Thread* this_thread::Handle() { return this_thr; }

}  // namespace facility
