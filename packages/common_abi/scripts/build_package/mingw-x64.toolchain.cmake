# Windows x64 交叉编译入口（薄壳）：实现统一在 mingw.toolchain.cmake。
set(YCP_WIN_ARCH x64)
include("${CMAKE_CURRENT_LIST_DIR}/mingw.toolchain.cmake")
