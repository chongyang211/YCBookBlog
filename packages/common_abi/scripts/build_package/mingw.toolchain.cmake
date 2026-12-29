# 工具链共享实现：Windows x64 / ia32，经 mingw-w64 在 macOS / Linux 宿主上交叉编译。
# YCP_WIN_ARCH 由 mingw-<arch>.toolchain.cmake 薄入口设置后 include 本文件。
#
# 前置：安装 mingw-w64（macOS：brew install mingw-w64）。
# 用法（推荐）：bash scripts/build_package/build_all.sh win-x64
if(NOT DEFINED YCP_WIN_ARCH)
    message(FATAL_ERROR "YCP_WIN_ARCH 未设置（应为 x64 或 ia32），请经打包脚本调用")
endif()
if(YCP_WIN_ARCH STREQUAL "x64")
    set(CMAKE_SYSTEM_PROCESSOR x86_64)
    set(TOOL_PREFIX x86_64-w64-mingw32)
elseif(YCP_WIN_ARCH STREQUAL "ia32")
    set(CMAKE_SYSTEM_PROCESSOR x86)
    set(TOOL_PREFIX i686-w64-mingw32)
else()
    message(FATAL_ERROR "不支持的 YCP_WIN_ARCH: ${YCP_WIN_ARCH}（仅 x64 / ia32）")
endif()

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_C_COMPILER   ${TOOL_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${TOOL_PREFIX}-g++)

# 可执行程序用宿主原生工具链；库与头文件在目标 sysroot 与显式路径之间两找
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)

# 静态链接 libgcc / libstdc++：交付的 DLL 不依赖 mingw 运行时。
# __USE_MINGW_ANSI_STDIO：改用 mingw 自带的 ANSI C99 printf（MSVCRT 的 printf 不支持 %zu / %lld）。
# -Wno-builtin-declaration-mismatch：mingw 头文件不像 glibc 那样把复数函数 clog 定义为宏，
#   core 的 namespace clog 会触发“遮蔽内建函数”告警（仅命名遮蔽，不影响生成代码）。
set(CMAKE_CXX_FLAGS_INIT "-static-libgcc -static-libstdc++ -D__USE_MINGW_ANSI_STDIO=1 -Wno-builtin-declaration-mismatch")
set(CMAKE_C_FLAGS_INIT "-static-libgcc -D__USE_MINGW_ANSI_STDIO=1")
