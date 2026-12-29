// Copyright © 1998 - 2023 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：声明 ThreadPool，固定数量工人线程共享一个任务队列并行消费。
// ② 使用场景：投递"短平快、可并行"的任务（如一次解析、一次落盘），不关心在哪条工人线程执行。
// ③ 与其他文件的关系：与 Thread 同构（mutex+条件变量+deque），区别是多个工人并行消费；由 ThreadManager 拉起。
//

#pragma once

// 一组标准库头：同步原语、任务队列、可调用对象、工人线程容器
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace facility {

// 设计思想：多个工人线程竞争同一个共享队列（工作队列模式），天然负载均衡。
// 与 Thread 的区别：Thread 一条线程串行执行（任务间天然免锁）；ThreadPool 并行执行，
// 所以任务内部访问共享数据时必须自己加锁，任务之间也严禁依赖执行顺序。
// 同步方式与 Thread 相同：mutex + 条件变量（睡眠等待，不烧 CPU 的自旋）。
// 固定工人数量的线程池：多个工人线程竞争同一个任务队列，
// 适合"短平快、可并行"的任务；需要串行执行的场景请用 Thread。
class ThreadPool {
 public:
  static ThreadPool* Instance();  // 进程内唯一实例（懒初始化）
  ~ThreadPool();                  // 停止并 join 所有工人线程

  void Stop();  // 置停止标记并唤醒所有工人；已入队的任务不再执行

 public:
  static constexpr int kInitalThreadsNum = 2;  // 初始工人线程数

 public:
  // 线程安全，任意线程可调用；任务被任一空闲工人领取执行
  // 把任务投递到线程池的工人线程执行
  template <typename Func>
  inline void Post(Func&& func) {
    // 统一包装成 std::function<void()> 入队，与 Thread::Post 同一手法
    Enqueue(std::function<void()>(std::forward<Func>(func)));
  }

 private:
  ThreadPool();                          // 私有构造：只能通过 Instance() / Threads 获取
  void Start();                          // 创建并启动全部工人线程（由 ThreadManager::Init 调用）
  void Enqueue(std::function<void()> task);  // 入队（线程安全）；已停止则丢弃
  friend class ThreadManager;            // 生命周期由 ThreadManager 托管

 private:
  std::mutex mtx_;                              // 保护 tasks_ 与 stopped_
  std::condition_variable cv_;                  // 任务到达或停止时唤醒工人
  std::deque<std::function<void()>> tasks_;     // 共享任务队列（FIFO）
  bool stopped_ = false;                        // 停止标记
  std::vector<std::unique_ptr<std::thread>> thrs_;  // 工人线程集合
};
}  // namespace facility
