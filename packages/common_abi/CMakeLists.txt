# yc_common —— 跨平台 C ABI 基础库
#
# 分层：本目录只有 C ABI 薄转换（src/*），业务逻辑全部来自 packages/common_core 的
# C++ 基础模块（以 OBJECT 库编入，产物仍是单个 yc_common 动态库 / 静态库，
# 只导出 yc_* 符号）。
#
# 独立构建并运行测试：
#   cmake -S packages/common_abi -B packages/common_abi/build -DCMAKE_BUILD_TYPE=Debug
#   cmake --build packages/common_abi/build -j
#   ctest --test-dir packages/common_abi/build --output-on-failure
#
# 作为子项目使用：
#   add_subdirectory(<path>/common_abi yc_common)
#   target_link_libraries(app PRIVATE YcCommon::yc_common_static)   # 或 YcCommon::yc_common
#
# 安装后使用：
#   find_package(YcCommon 1 REQUIRED)
#   target_link_libraries(app PRIVATE YcCommon::yc_common)

cmake_minimum_required(VERSION 3.16)

# 版本号唯一来源：include/yc/yc_version.h
file(READ "${CMAKE_CURRENT_LIST_DIR}/include/yc/yc_version.h" _yc_ver_h)
foreach(_part MAJOR MINOR PATCH)
  string(REGEX MATCH "#define YC_VERSION_${_part} ([0-9]+)" _m "${_yc_ver_h}")
  if(NOT _m)
    message(FATAL_ERROR "cannot parse YC_VERSION_${_part} from yc_version.h")
  endif()
  set(YC_VERSION_${_part} ${CMAKE_MATCH_1})
endforeach()
string(REGEX MATCH "#define YC_ABI_VERSION_MAJOR ([0-9]+)" _m "${_yc_ver_h}")
set(YC_ABI_MAJOR ${CMAKE_MATCH_1})

project(yc_common
  VERSION ${YC_VERSION_MAJOR}.${YC_VERSION_MINOR}.${YC_VERSION_PATCH}
  LANGUAGES C CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(YC_TOP_LEVEL ON)
else()
  set(YC_TOP_LEVEL OFF)
endif()

# ---------------- 选项 ----------------
if(EMSCRIPTEN)
  set(_yc_threads_default OFF)
  set(_yc_shared_default OFF)
else()
  set(_yc_threads_default ON)
  set(_yc_shared_default ON)
endif()

option(YC_BUILD_SHARED "Build shared library yc_common" ${_yc_shared_default})
option(YC_BUILD_STATIC "Build static library yc_common_static" ON)
option(YC_WITH_THREADS "Enable thread-based executors, scheduler and async log" ${_yc_threads_default})
option(YC_WITH_MEDIA "Enable media module (probe / tags / lrc)" ON)
option(YC_WITH_CURL "Enable built-in libcurl HTTP transport" OFF)
option(YC_BUILD_TESTS "Build tests" ${YC_TOP_LEVEL})
option(YC_BUILD_EXAMPLES "Build C examples" ${YC_TOP_LEVEL})
option(YC_WERROR "Treat warnings as errors" ${YC_TOP_LEVEL})
option(YC_INSTALL "Generate install rules" ${YC_TOP_LEVEL})
set(YC_SANITIZE "" CACHE STRING "Sanitizer: address | thread | undefined")
set(YC_VERSION_OVERRIDE "" CACHE STRING "Version string override, e.g. 1.0.0.1229")

if(NOT YC_BUILD_SHARED AND NOT YC_BUILD_STATIC)
  message(FATAL_ERROR "YC_BUILD_SHARED and YC_BUILD_STATIC cannot both be OFF")
endif()

if(YC_SANITIZE)
  if(MSVC)
    message(FATAL_ERROR "YC_SANITIZE is not supported with MSVC")
  endif()
  add_compile_options(-fsanitize=${YC_SANITIZE} -fno-omit-frame-pointer)
  add_link_options(-fsanitize=${YC_SANITIZE})
endif()

# ---------------- C++ 核心（packages/common_core）----------------
# 只取无第三方依赖的基础模块：关闭 json / network / 示例，线程开关跟随 YC_WITH_THREADS。
# core 的 option() 遵循 CMP0077，此处的普通变量即可覆盖其默认值。
set(YC_COMMON_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../common_core" CACHE PATH "Path to packages/common_core")
if(NOT EXISTS "${YC_COMMON_CORE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "common_core not found at ${YC_COMMON_CORE_DIR} (set YC_COMMON_CORE_DIR)")
endif()
set(COMMON_WITH_THREADS ${YC_WITH_THREADS})
set(COMMON_WITH_JSON OFF)
set(COMMON_WITH_NETWORK OFF)
set(COMMON_WITH_MEDIA ${YC_WITH_MEDIA})
set(COMMON_BUILD_EXAMPLES OFF)
set(COMMON_OBJECT_LIBS ON)
add_subdirectory("${YC_COMMON_CORE_DIR}" common_core_build EXCLUDE_FROM_ALL)
get_filename_component(_yc_core_abs "${YC_COMMON_CORE_DIR}" ABSOLUTE)
foreach(_m ${COMMON_BASE_MODULES})
  if(NOT MSVC)
    # 与 yc_* 源码一致：不把构建机绝对路径写进产物；按 YC_WERROR 统一警告门槛
    target_compile_options(${_m} PRIVATE "-ffile-prefix-map=${_yc_core_abs}=common_core")
    if(YC_WERROR)
      target_compile_options(${_m} PRIVATE -Werror)
    endif()
  endif()
endforeach()

# ---------------- 源码 ----------------
set(YC_SOURCES
  src/base/base.cpp
  src/log/log.cpp
  src/codec/codec.cpp
  src/hash/hash.cpp
  src/executor/executor.cpp
  src/scheduler/scheduler.cpp
  src/bus/bus.cpp
  src/cache/cache.cpp
  src/kv/kv.cpp
  src/net/net.cpp
  src/media/media.cpp
)
file(GLOB YC_PUBLIC_HEADERS CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/include/yc/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/yc/*.hpp")

set(YC_ABI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/abi")

if(YC_WITH_THREADS)
  set(THREADS_PREFER_PTHREAD_FLAG ON)
  find_package(Threads REQUIRED)
endif()
if(YC_WITH_CURL)
  find_package(CURL REQUIRED)
endif()

# 公共配置：两种库共用
function(yc_configure_target tgt)
  target_include_directories(${tgt}
    PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src
      ${_yc_core_abs})
  # core 模块的目标文件直接并入本库（安装导出不依赖任何 core 目标）
  foreach(_m ${COMMON_BASE_MODULES})
    target_sources(${tgt} PRIVATE $<TARGET_OBJECTS:${_m}>)
  endforeach()
  target_compile_definitions(${tgt} PRIVATE COMMON_HAS_THREADS=$<BOOL:${YC_WITH_THREADS}>)
  set_target_properties(${tgt} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON)
  target_compile_definitions(${tgt} PRIVATE
    YC_HAS_THREADS=$<BOOL:${YC_WITH_THREADS}>
    YC_HAS_MEDIA=$<BOOL:${YC_WITH_MEDIA}>
    YC_HAS_CURL=$<BOOL:${YC_WITH_CURL}>)
  if(YC_VERSION_OVERRIDE)
    target_compile_definitions(${tgt} PRIVATE YC_VERSION_OVERRIDE_STRING="${YC_VERSION_OVERRIDE}")
  endif()
  if(MSVC)
    target_compile_options(${tgt} PRIVATE /W4 /utf-8 /EHsc)
    if(YC_WERROR)
      target_compile_options(${tgt} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wno-missing-field-initializers)
    if(YC_WERROR)
      target_compile_options(${tgt} PRIVATE -Werror)
    endif()
    # 不把构建机绝对路径写进产物（__FILE__ 与调试信息）
    target_compile_options(${tgt} PRIVATE "-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=yc_common")
  endif()
  if(YC_WITH_THREADS)
    target_link_libraries(${tgt} PRIVATE Threads::Threads)
  endif()
  if(YC_WITH_CURL)
    target_link_libraries(${tgt} PRIVATE CURL::libcurl)
  endif()
  if(ANDROID)
    target_link_libraries(${tgt} PRIVATE log)
  endif()
endfunction()

set(YC_INSTALL_TARGETS "")

# ---------------- 静态库 ----------------
if(YC_BUILD_STATIC)
  add_library(yc_common_static STATIC ${YC_SOURCES})
  add_library(YcCommon::yc_common_static ALIAS yc_common_static)
  yc_configure_target(yc_common_static)
  target_compile_definitions(yc_common_static PUBLIC YC_STATIC)
  # 静态库的使用方需要自行链接这些依赖
  if(YC_WITH_THREADS)
    target_link_libraries(yc_common_static INTERFACE Threads::Threads)
  endif()
  if(YC_WITH_CURL)
    target_link_libraries(yc_common_static INTERFACE CURL::libcurl)
  endif()
  if(ANDROID)
    target_link_libraries(yc_common_static INTERFACE log)
  endif()
  list(APPEND YC_INSTALL_TARGETS yc_common_static)
endif()

# ---------------- 动态库 ----------------
if(YC_BUILD_SHARED)
  add_library(yc_common SHARED ${YC_SOURCES})
  add_library(YcCommon::yc_common ALIAS yc_common)
  yc_configure_target(yc_common)
  target_compile_definitions(yc_common PRIVATE YC_BUILDING)
  set_target_properties(yc_common PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${YC_ABI_MAJOR}
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
  if(APPLE)
    set_target_properties(yc_common PROPERTIES INSTALL_NAME_DIR "@rpath" BUILD_WITH_INSTALL_NAME_DIR ON)
    target_link_options(yc_common PRIVATE "LINKER:-exported_symbols_list,${YC_ABI_DIR}/yc_common.exp")
    set_property(TARGET yc_common APPEND PROPERTY LINK_DEPENDS "${YC_ABI_DIR}/yc_common.exp")
  elseif(WIN32)
    set_target_properties(yc_common PROPERTIES PREFIX "" RUNTIME_OUTPUT_NAME yc_common)
    if(MSVC)
      target_link_options(yc_common PRIVATE "/DEF:${YC_ABI_DIR}/yc_common.def")
    else()
      target_sources(yc_common PRIVATE "${YC_ABI_DIR}/yc_common.def")
      # 静态链入 libgcc / libstdc++ / winpthread，产物只依赖系统 DLL
      target_link_options(yc_common PRIVATE -static-libgcc -static-libstdc++ -static)
    endif()
  elseif(NOT EMSCRIPTEN)
    target_link_options(yc_common PRIVATE "LINKER:--version-script=${YC_ABI_DIR}/yc_common.ld")
    set_property(TARGET yc_common APPEND PROPERTY LINK_DEPENDS "${YC_ABI_DIR}/yc_common.ld")
    if(ANDROID)
      # Android 15 起要求 16KB 页对齐
      target_link_options(yc_common PRIVATE "LINKER:-z,max-page-size=16384")
    endif()
  endif()
  list(APPEND YC_INSTALL_TARGETS yc_common)
endif()

# ---------------- 测试与示例 ----------------
if(YC_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
if(YC_BUILD_EXAMPLES)
  add_subdirectory(examples/c)
endif()

# ---------------- 安装 ----------------
if(YC_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  install(TARGETS ${YC_INSTALL_TARGETS}
    EXPORT YcCommonTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
  install(FILES ${YC_PUBLIC_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/yc)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/bindings")
    install(DIRECTORY bindings/ DESTINATION ${CMAKE_INSTALL_DATADIR}/yc_common/bindings
      PATTERN "node_modules" EXCLUDE)
  endif()
  install(FILES README.md DESTINATION ${CMAKE_INSTALL_DATADIR}/yc_common)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/CHANGELOG.md")
    install(FILES CHANGELOG.md DESTINATION ${CMAKE_INSTALL_DATADIR}/yc_common)
  endif()
  if(WIN32 AND YC_BUILD_SHARED)
    install(FILES "${YC_ABI_DIR}/yc_common.def" DESTINATION ${CMAKE_INSTALL_LIBDIR})
  endif()
  install(EXPORT YcCommonTargets NAMESPACE YcCommon:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/YcCommon)
  configure_package_config_file(cmake/YcCommonConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/YcCommonConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/YcCommon)
  write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/YcCommonConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/YcCommonConfig.cmake"
                "${CMAKE_CURRENT_BINARY_DIR}/YcCommonConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/YcCommon)
endif()

message(STATUS "yc_common ${PROJECT_VERSION}: shared=${YC_BUILD_SHARED} static=${YC_BUILD_STATIC} "
               "threads=${YC_WITH_THREADS} media=${YC_WITH_MEDIA} curl=${YC_WITH_CURL}")
