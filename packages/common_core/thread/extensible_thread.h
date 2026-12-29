// Copyright © 1998 - 2024 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：声明 ExtensibleThread，在 Thread 的任务循环上外挂一个"每任务完成后"的回调钩子。
// ② 使用场景：需要在线程上叠加轮询逻辑时，如脚本引擎 tick、定时巡检：注册插件回调，每执行完一个任务顺带跑一轮。
// ③ 与其他文件的关系：继承 thread.h 的 Thread，重写其 OnTaskDone 钩子；由 thread_manager.h 的工厂方法创建。
//

#pragma once

// 标准库头：function 存回调，mutex 保护回调的并发读写
#include <functional>
#include <mutex>

#include "thread.h"

namespace facility {

// 设计思想：模板方法模式的轻量应用。基类 Thread 定好主循环骨架，把"每任务完成后"
// 这个扩展点开放为虚函数 OnTaskDone；本类用运行期可替换的回调（而非继承重写）实现扩展。
// 线程安全性：回调的设置（任意线程）与执行（本线程）可能并发，用 plugin_mtx_ 保护；
// 回调体本身在任务线程内执行，与其他任务串行。
// 可插桩的线程：在 Thread 的基础上，允许外部注入一个"插件上下文"回调，
// 该回调会在【每个任务执行完成后】被调用（例如驱动脚本引擎的一轮 tick）。
class ExtensibleThread : public Thread {
 public:
  // 设置插件回调（线程安全）；传空函数表示取消回调
  void SetPluginCtxHandler(std::function<void()>&& handler);

 protected:
  // 继承基类构造函数（本类仍由 ThreadManager 工厂创建，不对外开放构造）
  using Thread::Thread;
  // 虚析构：通过 Thread* 基类指针 delete 子类对象时保证正确析构
  ~ExtensibleThread() override = default;

  // 重写基类钩子：在任务线程内被 RunCtx 调用，任务执行完后触发插件回调
  void OnTaskDone() override;  // 重写钩子：任务执行完后触发插件回调

 private:
  std::mutex plugin_mtx_;                 // 保护插件回调的读写（可能与投递方并发）
  std::function<void()> plugin_ctx_handler_;  // 任务完成后的回调（可为空）
};
}  // namespace facility
