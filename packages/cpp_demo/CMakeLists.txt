cmake_minimum_required(VERSION 4.1)
project(cpp_demo)

set(CMAKE_CXX_STANDARD 20)

add_executable(cpp_demo main.cpp)

# 教程配套案例：每个 chNN_*.cpp 对应一个独立可执行目标
# （对应 09.CodeX/02.Cpp入门到精通/01.入门教程/ 下的章节文档，
#   运行交互菜单选案例，或 ./chNN <小节号> 直接运行指定案例）
file(GLOB CHAPTER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ch*.cpp)
foreach(_src ${CHAPTER_SOURCES})
    get_filename_component(_target ${_src} NAME_WE)
    add_executable(${_target} ${_src})
endforeach()
