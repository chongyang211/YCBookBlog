// ============================================================================
// base/build_config.h — common 构建裁剪开关
//
// 功能：给源码提供统一的能力宏，由 CMake 选项 COMMON_WITH_THREADS 注入
// 使用场景：新增模块（executor / log_engine / job_scheduler / topic_bus）
//       在无线程构建（如 wasm）下退化为单线程实现或返回 Errc::kUnsupported
// ============================================================================
#ifndef COMMON_BASE_BUILD_CONFIG_H_
#define COMMON_BASE_BUILD_CONFIG_H_

// 1 = 可用 std::thread；0 = 无线程构建
#ifndef COMMON_HAS_THREADS
#define COMMON_HAS_THREADS 1
#endif

#endif  // COMMON_BASE_BUILD_CONFIG_H_
