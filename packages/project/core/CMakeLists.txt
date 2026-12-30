cmake_minimum_required(VERSION 3.21)
project(box_core VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BOX_BUILD_TESTS "Build tests and smoke app" ON)

# ---------------- yc_common（跨平台 C ABI 基础库：codec / hash / log） ----------------
# 常开依赖。优先用已安装的包；找不到时以子目录方式链入源码树，只编静态库、不编测试/示例/安装规则。
# project 只用同步的 codec / hash / log：关闭 media（wasm 体积）并关闭 shared（避免多余产物）。
# wasm 构建不经 CMake，由 scripts/build-wasm.sh 先调用 common_abi 的 build_wasm.sh 再链接 libyc_common.a。
find_package(YcCommon 1 QUIET)
if(NOT YcCommon_FOUND)
    set(BOX_YC_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../common_abi" CACHE PATH "Path to packages/common_abi")
    if(NOT EXISTS "${BOX_YC_COMMON_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "[box_core] yc_common not found: install it (pack_sdk.sh) or fix BOX_YC_COMMON_DIR=${BOX_YC_COMMON_DIR}")
    endif()
    set(YC_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(YC_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(YC_WITH_MEDIA OFF CACHE BOOL "" FORCE)
    add_subdirectory("${BOX_YC_COMMON_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/yc_common" EXCLUDE_FROM_ALL)
endif()

# OBJECT 库：所有对象无条件链入最终产物，保证 BOX_REGISTER_MODULE 注册器不被裁剪
add_library(box_core OBJECT
    src/abi/box_api.cpp
    src/support/json.cpp
    src/support/hash.cpp
    src/support/crypto.cpp
    src/support/asn1.cpp
    third_party/qrcodegen/qrcodegen.cpp
    third_party/pugixml/pugixml.cpp
    src/modules/devtools/hello.cpp
    src/modules/devtools/json.cpp
    src/modules/devtools/json_diff.cpp
    src/modules/devtools/json_codegen.cpp
    src/modules/devtools/json_path.cpp
    src/modules/devtools/json_convert.cpp
    src/modules/devtools/jwt.cpp
    src/modules/devtools/regex.cpp
    src/modules/devtools/cron.cpp
    src/modules/devtools/curl.cpp
    src/modules/devtools/hash.cpp
    src/modules/devtools/codec.cpp
    src/modules/devtools/uuid.cpp
    src/modules/devtools/timestamp.cpp
    src/modules/devtools/qrcode_gen.cpp
    src/modules/devtools/lorem.cpp
    src/modules/network/ip.cpp
    src/modules/network/url.cpp
    src/modules/network/status.cpp
    src/modules/security/aes.cpp
    src/modules/security/keyinfo.cpp
    src/modules/security/kdf.cpp
    src/modules/security/legacy.cpp
    src/modules/calc/radix.cpp
    src/modules/calc/unit.cpp
    src/modules/calc/color.cpp
    src/modules/calc/datecalc.cpp
    src/modules/text/wordcount.cpp
    src/modules/text/passgen.cpp
    src/modules/text/case.cpp
    src/modules/text/diff.cpp
    src/modules/text/clean.cpp
    src/modules/media/image/image_inspect.cpp
)
add_library(box::core ALIAS box_core)

# 头文件搜索路径与链接要求随 box_core 传播到 box_tests / box_smoke
target_link_libraries(box_core PUBLIC YcCommon::yc_common_static)

target_include_directories(box_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/yaml-cpp)

# yaml-cpp 0.8.0 源码（vendor，含 contrib）
file(GLOB YAML_CPP_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/yaml-cpp/src/*.cpp)
target_sources(box_core PRIVATE ${YAML_CPP_SOURCES})

target_compile_options(box_core PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>)

if(BOX_BUILD_TESTS)
    enable_testing()

    include(FetchContent)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.16.0)
    FetchContent_MakeAvailable(googletest)

    add_executable(box_tests
        tests/json_test.cpp
        tests/abi_test.cpp
        tests/hash_test.cpp
        tests/crypto_test.cpp
        tests/aes_gcm_test.cpp
        tests/keyinfo_test.cpp
        tests/codec_v2_test.cpp
        tests/qrcode_v2_test.cpp
        tests/network_ip_test.cpp
        tests/network_url_test.cpp
        tests/curl_test.cpp
        tests/modules_test.cpp
        tests/json_path_test.cpp
        tests/json_convert_test.cpp
        tests/p0_tools_test.cpp
        tests/p1_tools_test.cpp
        tests/media_inspect_test.cpp
    tests/media_fixtures_test.cpp
    tests/legacy_sm_test.cpp
    tests/numeric_edge_test.cpp
    tests/codec_compat_test.cpp)
    target_link_libraries(box_tests PRIVATE box_core GTest::gtest_main)
    # 共享黄金夹具目录（packages/project/fixtures/media，与 vitest 共用）
    target_compile_definitions(box_tests PRIVATE
        BOX_MEDIA_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../fixtures/media")
    include(GoogleTest)
    gtest_discover_tests(box_tests)

    add_executable(box_smoke apps/smoke.cpp)
    target_link_libraries(box_smoke PRIVATE box_core)
endif()
