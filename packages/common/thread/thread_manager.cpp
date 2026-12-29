// Copyright © 1998 - 2023 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：ThreadManager 的实现，包括单例、全局线程的批量启动和动态建线程工厂。
// ② 使用场景：进程启动阶段构造单例时自动拉起全部常驻线程与线程池；业务运行期按需 CreateThread。
// ③ 与其他文件的关系：驱动 thread.h（创建并启动 Thread）与 thread_pool.h（启动线程池）。
//

#include "thread_manager.h"

namespace facility {

// 编译期校验：线程名数量必须与全局线程数量一致，避免漏配/多配
static_assert(sizeof(kGlobalThreadNames) / sizeof(const char *) == static_cast<size_t>(kGlobalThreadAll),
              "all global threads must have names");

ThreadManager *ThreadManager::Instance() {
  // Meyers 单例：函数内静态变量，C++11 起保证初始化线程安全；首次调用时构造，进程退出时自动析构
  static ThreadManager inst;
  return &inst;
}

// 工厂方法：创建一条普通常驻线程并立即启动
Thread *ThreadManager::CreateThread(std::string_view name) {
  // 堆上创建：线程对象生命周期独立于调用栈，由调用方负责释放
  auto thr = new Thread;
  // 先命名再启动，日志里才能认出这条线程
  thr->SetName(name);
  // Start 内部会等线程初始化完成，返回后线程即可接收 Post
  thr->Start();
  // 所有权交给调用方（建议用 unique_ptr/delete 托管）
  return thr;
}

// 工厂方法：创建一条带插件钩子的线程并立即启动（用法同 CreateThread）
ExtensibleThread *ThreadManager::CreateExtensibleThread(std::string_view name) {
  // 与上面唯一区别：类型是 ExtensibleThread，可通过 SetPluginCtxHandler 插桩
  auto thr = new ExtensibleThread;
  thr->SetName(name);
  thr->Start();
  return thr;
}

// 私有构造：单例在首次 Instance() 时完成全部线程与线程池的启动
ThreadManager::ThreadManager() { Init(); }

ThreadManager::~ThreadManager() = default;  // thrs_ 中 unique_ptr 析构时各自 Stop + join

void ThreadManager::Init() {
  // 逐个创建并启动全部预置常驻线程（两段式：先构造对象，再命名、启动）
  for (int i = kMainThread; i < kGlobalThreadAll; i++) {
    // unique_ptr 接管线程对象，ThreadManager 析构时自动 Stop + join
    thrs_[i] = std::unique_ptr<Thread>(new Thread());
    // 按 kGlobalThreadNames 表命名，顺序必须与枚举一致（上面 static_assert 已校验）
    thrs_[i]->SetName(kGlobalThreadNames[i]);
    thrs_[i]->Start();  // 逐个启动；Start 内部会等线程初始化完成
  }
  ThreadPool::Instance()->Start();  // 全局线程就绪后再启动线程池
}

}  // namespace facility
