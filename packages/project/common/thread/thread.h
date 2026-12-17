// Copyright © 1998 - 2023 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：声明 facility::Thread，即"单线程 + 任务队列"的基础执行单元。
// ② 使用场景：需要把一串操作串行化到同一条线程执行时（天然免锁），如 UI 刷新、设备状态上报。
// ③ 与其他文件的关系：thread_manager.h 用它创建全局常驻线程；extensible_thread.h 继承它加插件钩子；thread_pool.h 是它的"多工人并行版"。
//

#pragma once

// 一组标准库头：互斥锁/条件变量（同步）、deque（任务队列）、function（任务包装）、thread（系统线程）等
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace facility {

// 设计思想：生产者-消费者模型。任意线程调用 Post() 生产任务（生产者），
// Thread 自己的主循环 RunCtx() 消费任务（消费者），靠 mutex + 条件变量同步。
// 线程安全性：Post/Stop 可在任意线程调用（内部加锁）；所有任务在同一线程 FIFO 串行执行，
// 因此任务之间访问共享数据不需要再加锁，这是本类最大的价值。
// 带任务队列的独立线程：投递的任务在本线程内按 FIFO 串行执行，
// 调用 Stop() 后主循环处理完剩余任务并退出。
class Thread {
 public:
  // 禁止拷贝与赋值：系统线程通过 this 指针反向引用本对象，拷贝会造成悬垂指针
  Thread& operator=(const Thread&) = delete;
  Thread(const Thread&) = delete;
  virtual ~Thread();  // 析构前先 Stop() 再 join，保证线程安全退出

  // 取线程名（按值返回，避免外部持有内部引用）
  inline std::string GetName() { return name_; }
  void Stop();  // 置停止标记并唤醒主循环；不打断正在执行的任务

 public:
  // 把一个可调用对象投递到本线程执行（线程安全）
  template <typename Func>
  inline void Post(Func&& func) {
    // 统一包装成 std::function<void()> 入队；完美转发避免多余拷贝
    Enqueue(std::function<void()>(std::forward<Func>(func)));
  }

  // 同 GetName，保留两个入口是历史习惯；效果完全一样
  inline std::string Name() { return name_; }
  unsigned long int Id() { return id_; }  // NOLINT  // 线程唯一 ID（由 thread::id 哈希而来）

 protected:
  Thread();    // 只允许 Threads / 子类创建
  void Start();  // 新建系统线程，并等待其初始化（SetupThreadLocal）完成后返回
  void SetupThreadLocal();  // 绑定线程局部指针、生成 id_、设置系统线程名
  inline void SetName(std::string_view name) { name_ = name; }  // 需在 Start() 前调用

  // 在当前线程（通常是主线程）内跑主循环，不新建系统线程
  template <typename Func>
  void StartInCurrentThread(Func&& func) {
    // 先绑定线程局部数据，保证 this_thread::Handle() 在本线程可用
    SetupThreadLocal();
    // 把外部传入的函数作为第一个任务入队
    Post(std::move(func));
    // 直接在当前线程进入主循环，本函数直到 Stop() 才返回
    RunCtx();
  }

  friend class ThreadManager;  // 全局线程的创建与生命周期由 ThreadManager 统一管理

 protected:
  // 每执行完一个任务后调用，子类可重写做扩展（默认空实现）
  virtual void OnTaskDone();

  // 线程主循环：不断从任务队列取任务并执行，直到 Stop()
  virtual void RunCtx();

 private:
  // Post 的实际实现；任意线程可调用
  void Enqueue(std::function<void()> task);  // 入队（线程安全）；已停止则丢弃任务

 private:
  // 线程 ID，由系统线程 id 哈希而来，仅用于日志与比较，不用于数组索引
  unsigned long int id_ = 0;  // NOLINT                  // 线程 ID
  std::string name_;                                    // 线程名（便于调试/打点）
  std::unique_ptr<std::thread> thr_ = nullptr;           // 底层系统线程；为空表示复用当前线程

  std::mutex mtx_;                                      // 保护 tasks_ 与 stopped_
  std::condition_variable cv_;                          // 有新任务或停止时唤醒主循环
  std::deque<std::function<void()>> tasks_;             // 待执行任务队列（FIFO）
  bool stopped_ = false;                                // 停止标记
};

/**
 * 主要调用this_thread命名空间下的函数即可
 *
 * 举例1：
 * this_thread::Post([]() {
 *  printf("detached run");
 * });
 */
namespace this_thread {
Thread* Handle();  // 当前线程的 Thread 指针；非本框架创建的线程返回 nullptr

// 把任务投递到"当前线程自己的队列"，即自我调度：常用于在回调里把后续动作转回本线程排队处理
template <typename Func>
inline void Post(Func&& func) {
  // 注意：当前线程若不是框架创建的（Handle() 为 nullptr）会直接解引用崩溃，需确保线程来自本框架
  Handle()->Post(std::forward<Func>(func));
}
}  // namespace this_thread
}  // namespace facility
