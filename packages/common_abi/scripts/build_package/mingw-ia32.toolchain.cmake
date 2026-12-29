# Windows ia32 交叉编译入口（薄壳）：实现统一在 mingw.toolchain.cmake。
set(YCP_WIN_ARCH ia32)
include("${CMAKE_CURRENT_LIST_DIR}/mingw.toolchain.cmake")
