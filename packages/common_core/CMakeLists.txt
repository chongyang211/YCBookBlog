# common — 基础设施库（线程 / 网络 / 调度器 / 日志 / 缓存 / 事件总线 + 跨平台基础模块）
#
# 独立构建 + 运行示例（CMakePresets，产物在 build/<preset>/）：
#   cmake --preset full            # 全量（threads+json+network+media，17 个示例）
#   cmake --preset min             # 无 json/network（14 个示例）
#   cmake --preset min-nt          # 无线程裁剪构建（不编示例）
#   cmake --build --preset full
#   ./build/full/examples/common_example_thread
#
# 被 core 消费（历史集成方式，已废弃；仅存档说明）：
#   core/CMakeLists.txt 的 -DBOX_USE_COMMON=ON 曾以
#   add_subdirectory(../common common_build)   # 旧目录名，现为 common_core
#   引入并链接 common::thread / common::network / common::scheduler
#
# 被 common_abi（C ABI 封装层）消费：
#   set(COMMON_WITH_JSON OFF) / set(COMMON_WITH_NETWORK OFF) / set(COMMON_BUILD_EXAMPLES OFF)
#   set(COMMON_OBJECT_LIBS ON)        # 新增基础模块编成 OBJECT 库，直接并入 yc_common
#   add_subdirectory(../common_core common_core_build EXCLUDE_FROM_ALL)
#
# 目录即 include 根：源码内 include 形如 "thread/thread.h"、"network/http_client.h"
#
# 构建开关（独立构建时默认全开，行为与原先一致）：
#   COMMON_WITH_THREADS   线程相关模块（thread / scheduler / log 的 Logger）；
#                         关闭后新增模块退化为单线程（executor 只支持 kManual 等）
#   COMMON_WITH_JSON      依赖 nlohmann/json 的模块（cache 的 LruTtlCache / eventbus 的 EventBus）
#   COMMON_WITH_NETWORK   网络模块（cpr + json，需要 COMMON_WITH_JSON 与 COMMON_WITH_THREADS）
#   COMMON_BUILD_EXAMPLES 可运行示例
#   COMMON_OBJECT_LIBS    新增基础模块以 OBJECT 库形式提供（供 common_abi 并入动态/静态库）
#   COMMON_WITH_MEDIA     媒体模块（格式嗅探 / 标签 / 时长 / LRC），无第三方依赖

cmake_minimum_required(VERSION 3.16)
project(box_common VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(COMMON_WITH_THREADS "Build thread-based modules" ON)
option(COMMON_WITH_JSON "Build modules depending on nlohmann/json" ON)
option(COMMON_WITH_NETWORK "Build network module (cpr + json)" ON)
option(COMMON_BUILD_EXAMPLES "Build common runnable examples" ON)
option(COMMON_OBJECT_LIBS "Build the base modules as OBJECT libraries" OFF)
option(COMMON_WITH_MEDIA "Build media module (probe / tags / lrc)" ON)

# 测试只在本包独立构建时默认开启（被 common_abi 以 add_subdirectory 嵌入时不注册测试目标）
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_common_top_level ON)
else()
    set(_common_top_level OFF)
endif()
option(COMMON_BUILD_TESTS "Build common_core unit tests (ctest)" ${_common_top_level})

if(COMMON_WITH_NETWORK AND (NOT COMMON_WITH_JSON OR NOT COMMON_WITH_THREADS))
    message(FATAL_ERROR "COMMON_WITH_NETWORK requires COMMON_WITH_JSON and COMMON_WITH_THREADS")
endif()

if(COMMON_WITH_THREADS)
    find_package(Threads REQUIRED)
endif()

# ====== 第三方依赖（network / cache / eventbus 模块使用）======
include(FetchContent)

if(COMMON_WITH_JSON)
    # nlohmann/json 版本与 core/third_party vendored 版本保持一致（v3.12.0）
    FetchContent_Declare(json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.12.0)
    FetchContent_MakeAvailable(json)
endif()

if(COMMON_WITH_NETWORK)
    # cpr：libcurl 的现代 C++ 封装（HttpHttpClient 底层实现）
    FetchContent_Declare(cpr
        GIT_REPOSITORY https://github.com/libcpr/cpr.git
        GIT_TAG 1.10.5)
    FetchContent_MakeAvailable(cpr)
endif()

set(_common_legacy_libs "")

if(COMMON_WITH_THREADS)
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
    list(APPEND _common_legacy_libs common_thread)
endif()

if(COMMON_WITH_NETWORK)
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
    list(APPEND _common_legacy_libs common_network)
endif()

if(COMMON_WITH_THREADS)
    # ====== 周期任务调度器 ======
    # 基准 tick + 倍频触发 + 错峰 + 优先级 + 同步/异步模式 + 统计
    # 示例见 examples/scheduler_example.cpp
    add_library(common_scheduler STATIC
        scheduler/periodic_task_scheduler.cpp)
    add_library(common::scheduler ALIAS common_scheduler)
    target_include_directories(common_scheduler PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(common_scheduler PUBLIC Threads::Threads)
    list(APPEND _common_legacy_libs common_scheduler)
endif()

# ====== 新增基础模块（无第三方依赖，可裁掉线程）======
# base          : Status / Errc 错误码 + 平台差异（UTF-8 路径、时钟、线程名）
# codec         : base64 / hex / percent 编解码 + UTF-8 校验
# digest        : CRC32 / MD5 / SHA-1 / SHA-256
# log_engine    : 进程级结构化日志引擎（sink / 同步异步 / 文件滚动），clog::LogEngine
# executor      : 串行 / 线程池 / 宿主驱动执行器，common::Executor
# kv            : 持久化键值存储（追加日志 + CRC），common::KvStore
# job_scheduler : 多实例定时任务（投递到 Executor），common::JobScheduler
# topic_bus     : '*' / '#' 通配的字节载荷事件总线，common::TopicBus
# byte_cache    : LRU + TTL 字节缓存（二进制存盘），common::ByteCache
# net           : HTTP 请求编排（宿主注入传输层、重试、超时、取消），common::net::HttpClient
# media         : 格式嗅探 / 标签 / 时长 / LRC 歌词，common::media（COMMON_WITH_MEDIA）
if(COMMON_OBJECT_LIBS)
    set(_common_base_type OBJECT)
else()
    set(_common_base_type STATIC)
endif()

function(common_add_base_module name)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPS" ${ARGN})
    add_library(common_${name} ${_common_base_type} ${ARG_SOURCES})
    add_library(common::${name} ALIAS common_${name})
    target_include_directories(common_${name} PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>)
    set_target_properties(common_${name} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(ARG_DEPS)
        target_link_libraries(common_${name} PUBLIC ${ARG_DEPS})
    endif()
    if(MSVC)
        target_compile_options(common_${name} PRIVATE /W4 /utf-8 /EHsc)
    else()
        target_compile_options(common_${name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    endif()
endfunction()

common_add_base_module(base SOURCES base/status.cpp base/platform.cpp)
target_compile_definitions(common_base PUBLIC COMMON_HAS_THREADS=$<BOOL:${COMMON_WITH_THREADS}>)
if(COMMON_WITH_THREADS)
    target_link_libraries(common_base PUBLIC Threads::Threads)
endif()
if(ANDROID)
    target_link_libraries(common_base PUBLIC log)
endif()

common_add_base_module(codec SOURCES codec/codec.cpp DEPS common_base)
common_add_base_module(digest SOURCES digest/digest.cpp DEPS common_codec)
common_add_base_module(log_engine SOURCES log/log_engine.cpp DEPS common_base)
common_add_base_module(executor SOURCES executor/executor.cpp DEPS common_log_engine)
common_add_base_module(kv SOURCES kv/kv_store.cpp DEPS common_digest common_log_engine)
common_add_base_module(job_scheduler SOURCES scheduler/job_scheduler.cpp DEPS common_executor)
common_add_base_module(topic_bus SOURCES eventbus/topic_bus.cpp DEPS common_executor)
common_add_base_module(byte_cache SOURCES cache/byte_cache.cpp DEPS common_digest common_log_engine)
common_add_base_module(net SOURCES net/http_client.cpp DEPS common_executor)
if(COMMON_WITH_MEDIA)
    common_add_base_module(media SOURCES
        media/media_probe.cpp
        media/media_info.cpp
        media/lrc.cpp
        media/id3.cpp
        media/flac.cpp
        media/mp4.cpp
        media/ogg.cpp
        media/wav.cpp
        DEPS common_base)
endif()

# 供上层（如 common_abi）一次性引用全部新增基础模块
set(COMMON_BASE_MODULES
    common_base common_codec common_digest common_log_engine common_executor
    common_kv common_job_scheduler common_topic_bus common_byte_cache common_net)
if(COMMON_WITH_MEDIA)
    list(APPEND COMMON_BASE_MODULES common_media)
endif()
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(COMMON_BASE_MODULES ${COMMON_BASE_MODULES} PARENT_SCOPE)
endif()

if(COMMON_WITH_THREADS)
    # ====== 日志库 ======
    # 分级 + 控制台/文件双输出 + 按大小滚动 + 后台线程异步落盘
    # 示例见 examples/log_example.cpp：CLOG_INFO("x=" << x)
    # 同模块的结构化日志引擎 clog::LogEngine（log/log_engine.h）随 common::log 一并提供
    add_library(common_log STATIC
        log/log.cpp)
    add_library(common::log ALIAS common_log)
    target_include_directories(common_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(common_log PUBLIC Threads::Threads common_log_engine)
    list(APPEND _common_legacy_libs common_log)
endif()

if(COMMON_WITH_JSON)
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
    target_link_libraries(common_eventbus PUBLIC nlohmann_json::nlohmann_json)
    if(COMMON_WITH_THREADS)
        target_link_libraries(common_eventbus PUBLIC Threads::Threads)
    endif()
    list(APPEND _common_legacy_libs common_eventbus)
endif()

# ====== 可运行示例（每个模块一个独立可执行程序）======
# 被 core add_subdirectory 引入时由调用方置 COMMON_BUILD_EXAMPLES=OFF 跳过
if(COMMON_BUILD_EXAMPLES)
    set(_common_examples "")
    if(COMMON_WITH_THREADS)
        add_executable(common_example_thread examples/thread_example.cpp)
        target_link_libraries(common_example_thread PRIVATE common::thread)
        list(APPEND _common_examples common_example_thread)
    endif()

    if(COMMON_WITH_NETWORK)
        add_executable(common_example_network examples/network_example.cpp)
        target_link_libraries(common_example_network PRIVATE common::network)
        list(APPEND _common_examples common_example_network)
    endif()

    if(COMMON_WITH_THREADS)
        add_executable(common_example_scheduler examples/scheduler_example.cpp)
        target_link_libraries(common_example_scheduler PRIVATE common::scheduler)

        add_executable(common_example_log examples/log_example.cpp)
        target_link_libraries(common_example_log PRIVATE common::log)
        list(APPEND _common_examples common_example_scheduler common_example_log)
    endif()

    if(COMMON_WITH_JSON)
        add_executable(common_example_cache examples/cache_example.cpp)
        target_link_libraries(common_example_cache PRIVATE common::cache)

        add_executable(common_example_eventbus examples/eventbus_example.cpp)
        target_link_libraries(common_example_eventbus PRIVATE common::eventbus)
        list(APPEND _common_examples common_example_cache common_example_eventbus)
    endif()

    if(COMMON_WITH_MEDIA)
        # 格式嗅探、标签与时长、LRC 解析，见 examples/media_example.cpp
        add_executable(common_example_media examples/media_example.cpp)
        target_link_libraries(common_example_media PRIVATE common::media)
        list(APPEND _common_examples common_example_media)
    endif()

    # 新增基础模块示例（这些模块全量构建，不随 COMMON_WITH_* 裁剪；
    # executor 示例覆盖 kSerial/kPool，需要线程，随 COMMON_WITH_THREADS 裁剪）
    add_executable(common_example_base examples/base_example.cpp)
    target_link_libraries(common_example_base PRIVATE common::base)

    add_executable(common_example_codec examples/codec_example.cpp)
    target_link_libraries(common_example_codec PRIVATE common::codec)

    add_executable(common_example_digest examples/digest_example.cpp)
    target_link_libraries(common_example_digest PRIVATE common::digest)

    add_executable(common_example_log_engine examples/log_engine_example.cpp)
    target_link_libraries(common_example_log_engine PRIVATE common::log_engine)

    add_executable(common_example_kv examples/kv_example.cpp)
    target_link_libraries(common_example_kv PRIVATE common::kv)

    add_executable(common_example_byte_cache examples/byte_cache_example.cpp)
    target_link_libraries(common_example_byte_cache PRIVATE common::byte_cache)

    add_executable(common_example_topic_bus examples/topic_bus_example.cpp)
    target_link_libraries(common_example_topic_bus PRIVATE common::topic_bus)

    add_executable(common_example_net examples/net_example.cpp)
    target_link_libraries(common_example_net PRIVATE common::net)
    list(APPEND _common_examples
        common_example_base common_example_codec common_example_digest
        common_example_log_engine common_example_kv common_example_byte_cache
        common_example_topic_bus common_example_net)

    if(COMMON_WITH_THREADS)
        add_executable(common_example_executor examples/executor_example.cpp)
        target_link_libraries(common_example_executor PRIVATE common::executor)

        add_executable(common_example_job_scheduler examples/job_scheduler_example.cpp)
        target_link_libraries(common_example_job_scheduler PRIVATE common::job_scheduler)
        list(APPEND _common_examples common_example_executor common_example_job_scheduler)
    endif()

    foreach(ex ${_common_examples})
        set_target_properties(${ex} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/examples)
        if(MSVC)
            target_compile_options(${ex} PRIVATE /W4)
        else()
            target_compile_options(${ex} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endforeach()
endif()

# ====== 单元测试（自建 yc_test 框架，与 common_abi/tests 同构）======
if(COMMON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

foreach(lib ${_common_legacy_libs})
    if(MSVC)
        target_compile_options(${lib} PRIVATE /W4)
    else()
        target_compile_options(${lib} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

message(STATUS "common: threads=${COMMON_WITH_THREADS} json=${COMMON_WITH_JSON} "
               "network=${COMMON_WITH_NETWORK} media=${COMMON_WITH_MEDIA} examples=${COMMON_BUILD_EXAMPLES} "
               "object_libs=${COMMON_OBJECT_LIBS}")
