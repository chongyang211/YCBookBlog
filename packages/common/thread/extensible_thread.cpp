// Copyright © 1998 - 2024 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：ExtensibleThread 的实现，就两个方法：注册插件回调、任务完成后触发它。
// ② 使用场景：与 extensible_thread.h 配套，一般通过 ThreadManager::CreateExtensibleThread 使用。
// ③ 与其他文件的关系：实现 extensible_thread.h；被 thread_manager.cpp 的工厂方法调用。
//

#include "extensible_thread.h"

namespace facility {

// 注册/替换插件回调：可在任意线程调用（投递方与任务线程并发访问时靠 plugin_mtx_ 互斥）
void ExtensibleThread::SetPluginCtxHandler(std::function<void()>&& handler) {
  // 临界区只有一次移动赋值，锁持有时间极短
  std::lock_guard<std::mutex> lock(plugin_mtx_);
  // 移动语义接管回调对象，避免拷贝开销
  plugin_ctx_handler_ = std::move(handler);
}

// 任务完成钩子：只会在本线程（任务执行线程）内被 RunCtx 调用，与任务串行执行
void ExtensibleThread::OnTaskDone() {
  // 先准备一份本地回调
  std::function<void()> handler;
  {
    // 锁内拷贝出来：若直接锁外执行 handler，可能与另一线程的 SetPluginCtxHandler 竞争同一对象
    std::lock_guard<std::mutex> lock(plugin_mtx_);
    handler = plugin_ctx_handler_;  // 拷一份出来，保证在锁外执行
  }
  // 锁外调用：避免持锁执行用户代码（可能死锁或长时间阻塞）；回调可能为空，判空后跳过
  if (handler) handler();  // 锁外调用：避免持锁执行用户代码（可能死锁或长时间阻塞）
}

}  // namespace facility
