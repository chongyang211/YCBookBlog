// Copyright © 1998 - 2023 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：ThreadPool 的实现，核心是工人线程的主循环（等任务、取任务、执行）。
// ② 使用场景：不直接 include，通过 thread_pool.h 的 Post/Stop 接口使用。
// ③ 与其他文件的关系：与 thread.cpp 的 RunCtx 结构几乎一致，差别是这里多个工人共享一条队列。
//

#include "thread_pool.h"

#include <pthread.h>

namespace facility {

namespace {

// 设置当前线程名（不同平台签名不同）
void SetCurrentThreadName(const std::string& name) {
#if defined(__APPLE__)
  // macOS 只允许给"当前线程"改名，无需传线程句柄
  ::pthread_setname_np(name.c_str());
#else
  // 其他平台需显式传入线程自己的 pthread 句柄
  ::pthread_setname_np(::pthread_self(), name.c_str());
#endif
}

}  // namespace

// 单例入口：返回进程内唯一的线程池
ThreadPool* ThreadPool::Instance() {
  static ThreadPool pool;  // 函数内静态变量：C++11 起初始化线程安全
  return &pool;
}

// 析构收尾：先请求停止，再逐个 join，防止工人线程访问已析构的对象
ThreadPool::~ThreadPool() {
  Stop();
  // 逐个等待每条工人线程退出
  for (auto& thr : thrs_) {
    // joinable 检查避免对未启动/已 join 的线程重复 join 导致异常
    if (thr && thr->joinable()) thr->join();
  }
}

// 请求停止：置标记并广播所有工人；可在任意线程调用，多次调用幂等
void ThreadPool::Stop() {
  {
    // 临界区只置标记，锁持有时间极短
    std::lock_guard<std::mutex> lock(mtx_);
    stopped_ = true;
  }
  cv_.notify_all();  // 唤醒所有阻塞中的工人
}

// 私有构造：只预留工人槽位，真正的线程在 Start() 里创建
ThreadPool::ThreadPool() : thrs_(kInitalThreadsNum) {}

// 入队（生产者侧）：可被任意线程并发调用
void ThreadPool::Enqueue(std::function<void()> task) {
  {
    // 加锁入队，先检查停止标记，停止后不再接收新任务
    std::lock_guard<std::mutex> lock(mtx_);
    // 已停止则静默丢弃任务
    if (stopped_) return;
    // FIFO：新任务排到队尾，谁抢到谁执行
    tasks_.push_back(std::move(task));
  }
  // 锁外通知，只唤醒一个空闲工人即可
  cv_.notify_one();  // 唤醒任意一个空闲工人
}

// 启动：创建全部工人线程，每条进入相同的主循环（由 ThreadManager::Init 调用，只执行一次）
void ThreadPool::Start() {
  // 逐个创建工人线程
  for (size_t i = 0; i < thrs_.size(); i++) {
    // 按值捕获 i 作为工人编号，捕获 this 访问共享队列
    thrs_[i] = std::make_unique<std::thread>([i, this]() {
      // 给工人命名（如 thr_p_0/thr_p_1），便于日志区分
      SetCurrentThreadName("thr_p_" + std::to_string(i));
      while (true) {  // 工人主循环：等任务 → 取任务 → 执行
        // 每轮在锁内取一个任务，再到锁外执行
        std::function<void()> task;
        {
          // unique_lock 配合条件变量 wait 使用（wait 内部要解锁再加锁）
          std::unique_lock<std::mutex> lock(mtx_);
          // 条件变量防自旋：没任务就睡眠让出 CPU；谓词同时防虚假唤醒
          cv_.wait(lock, [this]() { return stopped_ || !tasks_.empty(); });  // 防虚假唤醒
          // 被唤醒后先复查：队列空且要求停止才退出本工人
          if (tasks_.empty()) {
            if (stopped_) return;  // 停止且队列已空 → 工人退出
            continue;
          }
          // 移动取走队头任务，避免拷贝可调用对象；多个工人抢任务由互斥锁保证只被一人取到
          task = std::move(tasks_.front());
          tasks_.pop_front();
        }
        // 锁外执行，避免长时间占用锁阻塞其他工人取任务
        if (task) task();  // 锁外执行，避免阻塞其他工人取任务
      }
    });
  }
}
}  // namespace facility
