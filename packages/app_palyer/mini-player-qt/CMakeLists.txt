# =============================================================================
# MiniPlayer · Qt 桌面端 · 一份 CMakeLists.txt 产出 Linux/macOS/Windows 三端二进制
# 对应书中 10.Apps/05.综合音视频案例/05.Qt桌面三端版.md
# =============================================================================
# 本工程 95% 代码三端共用，5% 平台特化放在 src/platform/<os>/。
# 关键取舍：
#   1. CMake 而非 qmake（Qt 6 官方已转向 CMake，三端 IDE 都原生支持）
#   2. CMAKE_AUTOMOC/AUTORCC 全开（信号槽+资源文件无需手动 moc）
#   3. 不用 if-else 包裹跨平台源码——全靠 find_package 自动桥接
# =============================================================================

cmake_minimum_required(VERSION 3.21)
project(MiniPlayer VERSION 0.1.0 LANGUAGES CXX)

# macOS 平台特化走 Objective-C++ (.mm)
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# MSVC 中文源码必备：/utf-8（否则 C4819 警告 + 可能乱码）
if(MSVC)
    add_compile_options(/utf-8 /W3 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ---------------- Qt 6 ----------------
# find_package 会同时在 Linux/macOS/Windows 下工作
# Linux: 需要 DBus（§09 MPRIS）
find_package(Qt6 6.4 REQUIRED COMPONENTS
    Core Gui Widgets Multimedia MultimediaWidgets Sql
)
find_package(Qt6 QUIET COMPONENTS Test)
find_package(Qt6 QUIET COMPONENTS DBus)

# ---------------- yc_common（跨平台 C ABI 基础库） ----------------
# 优先用已安装的包；找不到时以子目录方式链入源码树，只编静态库、不编测试/示例/安装规则。
set(MINIPLAYER_WITH_YC_COMMON ON)
find_package(YcCommon 1 QUIET)
if(NOT YcCommon_FOUND)
    set(_yc_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../common_abi")
    if(NOT EXISTS "${_yc_dir}/CMakeLists.txt")
        message(FATAL_ERROR "[MiniPlayer] yc_common not found: install it or set MINIPLAYER_WITH_YC_COMMON=OFF")
    endif()
    set(YC_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(YC_BUILD_STATIC ON CACHE BOOL "" FORCE)
    add_subdirectory("${_yc_dir}" "${CMAKE_CURRENT_BINARY_DIR}/yc_common" EXCLUDE_FROM_ALL)
endif()

qt_standard_project_setup()

# ---------------- 源码分组 ----------------
# 除 main.cpp 外的源码编成静态库 miniplayer_lib，主程序与 QtTest 共用。
set(MINIPLAYER_LIB_SOURCES
    # types/
    src/types/MediaItem.h

    # data/
    src/data/DbManager.h
    src/data/DbManager.cpp
    src/data/MediaRepository.h
    src/data/MediaRepository.cpp
    src/data/MediaScanner.h
    src/data/MediaScanner.cpp

    # service/
    src/service/PlayerService.h
    src/service/PlayerService.cpp
    src/service/QueueLogic.h
    src/service/QueueLogic.cpp
    src/service/LyricsParser.h
    src/service/LyricsParser.cpp
    src/service/SleepTimer.h
    src/service/SleepTimer.cpp
    src/service/ThemeManager.h
    src/service/ThemeManager.cpp

    # ui/
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/LibraryPage.h
    src/ui/LibraryPage.cpp
    src/ui/PlayingPage.h
    src/ui/PlayingPage.cpp
    src/ui/SettingsPage.h
    src/ui/SettingsPage.cpp
    src/ui/PlayerBar.h
    src/ui/PlayerBar.cpp
    src/ui/QueuePanel.h
    src/ui/QueuePanel.cpp
    src/ui/LyricsWidget.h
    src/ui/LyricsWidget.cpp

    # ui/components/
    src/ui/components/ProgressSlider.h
    src/ui/components/ProgressSlider.cpp
    src/ui/components/CoverLabel.h
    src/ui/components/CoverLabel.cpp
    src/ui/components/MediaListModel.h
    src/ui/components/MediaListModel.cpp
    src/ui/components/MediaListDelegate.h
    src/ui/components/MediaListDelegate.cpp
    src/ui/components/ToastHost.h
    src/ui/components/ToastHost.cpp

    # platform/（抽象接口 + 工厂，三端共享）
    src/platform/SystemMediaAdapter.h
    src/platform/SystemMediaAdapter.cpp
    src/platform/stub/StubAdapter.h
    src/platform/stub/StubAdapter.cpp
)

add_library(miniplayer_lib STATIC ${MINIPLAYER_LIB_SOURCES})
target_include_directories(miniplayer_lib PUBLIC src)
target_link_libraries(miniplayer_lib PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    Qt6::Sql
)
if(MINIPLAYER_WITH_YC_COMMON)
    target_link_libraries(miniplayer_lib PUBLIC YcCommon::yc_common_static)
    target_compile_definitions(miniplayer_lib PUBLIC MINIPLAYER_WITH_YC_COMMON=1)
endif()

# ---------------- 可执行目标 ----------------
qt_add_executable(MiniPlayer
    WIN32           # Windows 子系统（无控制台窗口）
    MACOSX_BUNDLE   # macOS 产出 .app
    src/main.cpp
)

# 资源文件（QSS、图标……）
qt_add_resources(MiniPlayer "app_resources"
    PREFIX "/"
    FILES
        resources/style.qss
)

target_include_directories(MiniPlayer PRIVATE src)

target_link_libraries(MiniPlayer PRIVATE miniplayer_lib)

# 新增代码零告警
if(NOT MSVC)
    target_compile_options(miniplayer_lib PRIVATE -Werror)
    target_compile_options(MiniPlayer PRIVATE -Werror)
endif()

# ---------------- 平台特化：系统媒体控制（§09） ----------------
# Linux → MPRIS（QtDBus）；macOS → MPNowPlayingInfoCenter（.mm）；Windows → SMTC（仅 MSVC，mingw 降级 Stub）
set(_miniplayer_adapter "stub")
set(_miniplayer_adapter_sources)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(Qt6DBus_FOUND)
        set(_miniplayer_adapter "mpris")
        set(_miniplayer_adapter_sources
            src/platform/linux/MprisAdapter.h
            src/platform/linux/MprisAdaptors.h
            src/platform/linux/MprisAdapter.cpp)
        target_link_libraries(MiniPlayer PRIVATE Qt6::DBus)
    endif()
elseif(APPLE)
    set(_miniplayer_adapter "macos")
    set(_miniplayer_adapter_sources
        src/platform/macos/MacNowPlayingAdapter.h
        src/platform/macos/MacNowPlayingAdapter.mm)
elseif(WIN32 AND MSVC)
    set(_miniplayer_adapter "smtc")
    set(_miniplayer_adapter_sources
        src/platform/windows/SmtcAdapter.h
        src/platform/windows/SmtcAdapter.cpp)
endif()
target_sources(MiniPlayer PRIVATE ${_miniplayer_adapter_sources})
target_compile_definitions(MiniPlayer PRIVATE MINIPLAYER_MEDIA_ADAPTER="${_miniplayer_adapter}")
message(STATUS "[MiniPlayer] system media adapter: ${_miniplayer_adapter}")

# ---------------- macOS Bundle 元信息 ----------------
if(APPLE)
    set_target_properties(MiniPlayer PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "MiniPlayer"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.yccoding.miniplayer"
    MACOSX_BUNDLE_COPYRIGHT "© 2026 YCCoding"
    MACOSX_BUNDLE_ICON_FILE "app.icns"
)
    # icns 打进 bundle 的 Resources/（占位图标：复用 project Tauri 同品牌素材，正式素材同名替换）
    set_source_files_properties(resources/app.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(MiniPlayer PRIVATE resources/app.icns)
    target_link_libraries(MiniPlayer PRIVATE "-framework MediaPlayer")
endif()

# Windows 可执行图标（仅 WIN32 分支；mingw 的 windres 与 MSVC rc.exe 均认 .rc）
if(WIN32)
    target_sources(MiniPlayer PRIVATE src/app.rc)
endif()

# ---------------- 测试（QtTest） ----------------
if(Qt6Test_FOUND)
    enable_testing()
    qt_add_executable(miniplayer_tests
        tests/testmain.cpp
        tests/tst_queueLogic.cpp
        tests/tst_lyricsParser.cpp
        tests/tst_repository.cpp
        tests/tst_playerService.cpp
    )
    target_link_libraries(miniplayer_tests PRIVATE miniplayer_lib Qt6::Test)
    add_test(NAME miniplayer_tests COMMAND miniplayer_tests)
    set_tests_properties(miniplayer_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
else()
    message(STATUS "[MiniPlayer] Qt6Test not found, tests skipped")
endif()

# ---------------- 安装（为 CPack / windeployqt / macdeployqt 铺路） ----------------
install(TARGETS MiniPlayer
    RUNTIME DESTINATION bin
    BUNDLE  DESTINATION .
)

# ---------------- 构建后部署（deployqt） ----------------
# 设计（plan D1）：部署挂 POST_BUILD 而非独立脚本——`cmake --build` 后 bundle 即自包含，
# CPack 打的是部署好的 bundle。只挂 MiniPlayer；miniplayer_tests 不部署。
# common_abi 是静态链接（YcCommon::yc_common_static），无需任何原生库拷贝步骤——
# 不要仿照 Electron 端的 resources/native 做法。
if(APPLE)
    find_program(MACDEPLOYQT_EXECUTABLE macdeployqt
        HINTS "${Qt6_DIR}/../../../bin" REQUIRED)
    add_custom_command(TARGET MiniPlayer POST_BUILD
        COMMAND ${MACDEPLOYQT_EXECUTABLE} $<TARGET_BUNDLE_DIR:MiniPlayer> -verbose=1
        COMMAND ${CMAKE_COMMAND}
            -DAPP_DIR=$<TARGET_BUNDLE_DIR:MiniPlayer>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/packaging/deploy_fixup.cmake
        COMMENT "[MiniPlayer] macdeployqt + fixup（剪枝 virtualkeyboard/QML 栈 + 重定位 + 重签）"
        VERBATIM
    )
elseif(WIN32)
    # windeployqt 把 Qt DLL/插件拷到可执行文件同目录（本机为 mac 未实测，风险项登记；
    # 需在 Windows 环境跑 cmake --build 验证）。MSVC 与 mingw 均可用。
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt
        HINTS "${Qt6_DIR}/../../../bin")
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET MiniPlayer POST_BUILD
            COMMAND ${WINDEPLOYQT_EXECUTABLE} $<TARGET_FILE:MiniPlayer>
            COMMENT "[MiniPlayer] windeployqt（Qt DLL 部署）"
            VERBATIM
        )
    else()
        message(WARNING "[MiniPlayer] windeployqt 未找到——构建产物将缺 Qt DLL，无法独立分发")
    endif()
endif()

# ---------------- CPack（安装包产出） ----------------
# macOS：cpack -G DragNDrop → dist 风格 .dmg（BUNDLE DESTINATION . 装到卷根）
# Windows：cpack -G NSIS（主）；NSIS 工具链缺失时 TGZ 兜底仍可产出可分发包
set(CPACK_PACKAGE_NAME "MiniPlayer")
set(CPACK_PACKAGE_VENDOR "YCCoding")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "MiniPlayer · 跨平台音视频播放器")
if(APPLE)
    set(CPACK_GENERATOR "DragNDrop")
    # install 步的 RPATH 修补会使构建期 ad-hoc 签名失效（Apple Silicon 拒绝加载）。
    # 必须 CPACK_PRE_BUILD_SCRIPTS（staging 重签后才进 dmg）；POST_BUILD_SCRIPTS 在包文件
    # 产出之后才执行、改不到 dmg 内容（实测踩坑），见 packaging/cpack_pre_sign.cmake
    set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/cpack_pre_sign.cmake")
elseif(WIN32)
    set(CPACK_GENERATOR "NSIS;TGZ")
endif()
include(CPack)
