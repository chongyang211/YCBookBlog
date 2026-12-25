cmake_minimum_required(VERSION 4.1)
project(c_demo C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(c_demo main.c)

# 教程配套案例：每个 cNN_*.c 对应一个独立可执行目标
# （对应 09.CodeX/01.C语言入门精通/01.入门教程/ 下的章节文档，
#   运行交互菜单选案例，或 ./cNN <小节号> 直接运行指定案例）
find_package(Threads REQUIRED)
file(GLOB CHAPTER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/c[0-9]*.c)
foreach(_src ${CHAPTER_SOURCES})
    get_filename_component(_target ${_src} NAME_WE)
    add_executable(${_target} ${_src})
    target_link_libraries(${_target} PRIVATE Threads::Threads)
endforeach()
