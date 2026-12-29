# common — 基础设施库（线程 / 网络 / 调度器）
#
# 独立构建 + 运行示例：
#   cmake -S <common 绝对路径> -B <common>/build -DCMAKE_BUILD_TYPE=Release
#   cmake --build <common>/build -j
#   <common>/build/examples/common_example_thread
#   <common>/build/examples/common_example_network
#   <common>/build/examples/common_example_scheduler
#
# 被 core 消费（core/CMakeLists.txt 中 -DBOX_USE_COMMON=ON）：
#   add_subdirectory(../common common_build)
#   target_link_libraries(目标 PRIVATE common::thread / common::network / common::scheduler)
#
# 目录即 include 根：源码内 include 形如 "thread/thread.h"、"network/http_client.h"

cmake_minimum_required(VERSION 3.16)
project(box_common VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

# ====== 第三方依赖（network 模块使用）======
# nlohmann/json 版本与 core/third_party vendored 版本保持一致（v3.12.0）
include(FetchContent)

FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0)
FetchContent_MakeAvailable(json)

# cpr：libcurl 的现代 C++ 封装（HttpHttpClient 底层实现）
FetchContent_Declare(cpr
    GIT_REPOSITORY https://github.com/libcpr/cpr.git
    GIT_TAG 1.10.5)
FetchContent_MakeAvailable(cpr)

# ====== 通用线程设施库 ======
# 命名线程（Thread/ThreadManager）+ 线程池 + 可扩展线程
# 示例见 examples/thread_example.cpp：ThreadManager::IotThread()->Post(...)
add_library(common_thread STATIC
    thread/thread.cpp
    thread/thread_pool.cpp
    thread/thread_manager.cpp
    thread/extensible_thread.cpp)
add_library(common::thread ALIAS common_thread)
target_include_directories(common_thread PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(common_thread PUBLIC Threads::Threads)

# ====== 通用网络库 ======
# HttpClient（链式 + 拦截器链）+ ApiClient（Response<T>）+ 内置测试服务器
# 示例见 examples/network_example.cpp：client.Get("/x").Query(...).Send()
add_library(common_network STATIC
    network/http_client.cpp
    network/api_client.cpp
    network/interceptor.cpp
    network/mini_test_server.cpp)
add_library(common::network ALIAS common_network)
target_include_directories(common_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(common_network PUBLIC cpr::cpr nlohmann_json::nlohmann_json Threads::Threads)

# ====== 周期任务调度器 ======
# 基准 tick + 倍频触发 + 错峰 + 优先级 + 同步/异步模式 + 统计
# 示例见 examples/scheduler_example.cpp
add_library(common_scheduler STATIC
    scheduler/periodic_task_scheduler.cpp)
add_library(common::scheduler ALIAS common_scheduler)
target_include_directories(common_scheduler PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(common_scheduler PUBLIC Threads::Threads)

# ====== 日志库 ======
# 分级 + 控制台/文件双输出 + 按大小滚动 + 后台线程异步落盘
# 示例见 examples/log_example.cpp：CLOG_INFO("x=" << x)
add_library(common_log STATIC
    log/log.cpp)
add_library(common::log ALIAS common_log)
target_include_directories(common_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(common_log PUBLIC Threads::Threads)

# ====== 数据缓存（header-only 模板，无 .cpp）======
# LRU 淘汰 + TTL 过期 + JSON 落盘恢复
# 示例见 examples/cache_example.cpp：cache::LruTtlCache<std::string, int>
add_library(common_cache INTERFACE)
add_library(common::cache ALIAS common_cache)
target_include_directories(common_cache INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(common_cache INTERFACE nlohmann_json::nlohmann_json)

# ====== 事件总线 ======
# 发布/订阅（观察者模式）+ 通配主题 + 同步/异步派发
# 示例见 examples/eventbus_example.cpp：bus.Subscribe("sensor.*", handler)
add_library(common_eventbus STATIC
    eventbus/event_bus.cpp)
add_library(common::eventbus ALIAS common_eventbus)
target_include_directories(common_eventbus PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(common_eventbus PUBLIC nlohmann_json::nlohmann_json Threads::Threads)

# ====== 可运行示例（每个模块一个独立可执行程序）======
# 被 core add_subdirectory 引入时由调用方置 COMMON_BUILD_EXAMPLES=OFF 跳过
option(COMMON_BUILD_EXAMPLES "Build common runnable examples" ON)

if(COMMON_BUILD_EXAMPLES)
    add_executable(common_example_thread examples/thread_example.cpp)
    target_link_libraries(common_example_thread PRIVATE common::thread)

    add_executable(common_example_network examples/network_example.cpp)
    target_link_libraries(common_example_network PRIVATE common::network)

    add_executable(common_example_scheduler examples/scheduler_example.cpp)
    target_link_libraries(common_example_scheduler PRIVATE common::scheduler)

    add_executable(common_example_log examples/log_example.cpp)
    target_link_libraries(common_example_log PRIVATE common::log)

    add_executable(common_example_cache examples/cache_example.cpp)
    target_link_libraries(common_example_cache PRIVATE common::cache)

    add_executable(common_example_eventbus examples/eventbus_example.cpp)
    target_link_libraries(common_example_eventbus PRIVATE common::eventbus)

    foreach(ex common_example_thread common_example_network common_example_scheduler
               common_example_log common_example_cache common_example_eventbus)
        set_target_properties(${ex} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/examples)
        if(MSVC)
            target_compile_options(${ex} PRIVATE /W4)
        else()
            target_compile_options(${ex} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endforeach()
endif()

foreach(lib common_thread common_network common_scheduler common_log common_eventbus)
    if(MSVC)
        target_compile_options(${lib} PRIVATE /W4)
    else()
        target_compile_options(${lib} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
