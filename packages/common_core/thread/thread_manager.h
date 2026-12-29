// Copyright © 1998 - 2023 Tencent. All Rights Reserved.
//
// ① 本文件干什么的：声明 ThreadManager，统一管理全局常驻线程（main/network/heartbeat/iot/ota_install）、线程池和动态建线程的工厂方法。
// ② 使用场景：业务侧想要一条"命名好的常驻线程"时直接 ThreadManager::NetworkThread()->Post(...)；需要并行跑零散任务时用 Pool()->Post(...)。
// ③ 与其他文件的关系：组合 thread.h（常驻线程）、thread_pool.h（并行池）、extensible_thread.h（插件线程），是整个线程模块的对外门面。
//

#pragma once

// 标准库头：array 存全局线程表，其余为工具类
#include <array>
#include <memory>
#include <string_view>
#include <utility>

// 本目录的三个核心组件：常驻线程 / 可插桩线程 / 线程池
#include "extensible_thread.h"
#include "thread.h"
#include "thread_pool.h"

namespace facility {

// 预置的全局线程类型（每项对应一条常驻线程）
enum GlobalThreadType {
  // 主线程：进程入口所在线程，也承担 UI 消息处理
  kMainThread = 0,
  kUiThread = kMainThread,  // UI 线程复用主线程
  // 网络：所有网络请求与响应都在这条线程串行处理
  kNetworkThread,
  // 心跳：周期性上报/保活任务
  kHeartBeatThread,
  // IoT：设备相关业务
  kIotThread,
  // OTA：固件/安装包下载与安装
  kOtaInstallThread,
};

constexpr int kGlobalThreadAll = kOtaInstallThread + 1;  // 全局线程总数（用于数组维度与遍历）

// 与 GlobalThreadType 枚举顺序一一对应的线程名表，用于系统线程命名与日志识别
constexpr const char *kGlobalThreadNames[] = {"main", "network", "heartbeat", "iot", "ota_install"};

// 全局线程与线程池的统一入口：负责创建、启动与销毁顺序
// 门面（Facade）设计：业务代码只认 ThreadManager，不直接 new 线程。
class ThreadManager {
 private:
  // Meyers 单例入口：返回进程内唯一实例（私有，外部只通过下面的静态便捷方法访问）
  static ThreadManager *Instance();  // 单例（函数内静态）

 public:
  // 下面一组是按类型取全局常驻线程的便捷入口，均返回裸指针（生命周期归 ThreadManager 管理），
  // 拿到后即可 Post 任务到对应线程串行执行
  static inline Thread *GlobalThread(GlobalThreadType type) { return Instance()->thrs_[type].get(); }
  static inline Thread *MainThread() { return GlobalThread(kMainThread); }
  static inline Thread *UiThread() { return GlobalThread(kUiThread); }
  static inline Thread *NetworkThread() { return GlobalThread(kNetworkThread); }
  static inline Thread *HeartBeatThread() { return GlobalThread(kHeartBeatThread); }
  static inline Thread *IotThread() { return GlobalThread(kIotThread); }
  static inline Thread *OtaInstallThread() { return GlobalThread(kOtaInstallThread); }

  // 取进程内唯一的线程池（见 thread_pool.h），适合投递可并行的短任务
  static inline ThreadPool *Pool() { return ThreadPool::Instance(); }

  // 创建独立线程（返回裸指针，由调用方持有并在合适时机释放）
  static Thread *CreateThread(std::string_view name);
  // 同上，但创建的是带插件钩子的 ExtensibleThread（任务循环可被外部插桩）
  static ExtensibleThread *CreateExtensibleThread(std::string_view name);

 private:
  // 把主线程包装成 Thread：在 main 线程内直接跑主循环，不新建系统线程
  template <typename Func>
  void RunMainThread(Func &&func) {
    // 两段式：先构造 Thread 对象（不创建系统线程）
    thrs_[kMainThread] = std::unique_ptr<Thread>(new Thread());
    // 命名为 main，方便日志识别
    thrs_[kMainThread]->SetName(kGlobalThreadNames[kMainThread]);
    // 复用当前线程（即 main 线程）进入消息主循环，func 是主循环的第一个任务
    thrs_[kMainThread]->StartInCurrentThread(std::move(func));
  }
  friend class Application;  // 由 Application 启动主线程循环

 private:
  // 创建并启动所有全局线程，随后启动线程池（在单例构造时执行，进程启动阶段完成）
  void Init();  // 创建并启动所有全局线程，随后启动线程池

 private:
  // 私有构造：外部只能通过 Instance() 获取单例，构造即完成初始化
  ThreadManager();
  ~ThreadManager();

  // 全局线程表（按类型索引）；unique_ptr 保证退出时自动 Stop + join
  std::array<std::unique_ptr<Thread>, static_cast<size_t>(kGlobalThreadAll)> thrs_;  // 全局线程表（按类型索引）
};

}  // namespace facility
