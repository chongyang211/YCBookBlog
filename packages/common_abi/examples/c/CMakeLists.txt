# yc_common C 示例：演示纯 C 宿主如何使用日志、执行器、事件总线与 KV
if(TARGET yc_common)
  set(_yc_example_lib yc_common)
else()
  set(_yc_example_lib yc_common_static)
endif()

add_executable(yc_example_quickstart quickstart.c)
target_link_libraries(yc_example_quickstart PRIVATE ${_yc_example_lib})
set_target_properties(yc_example_quickstart PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(_yc_example_lib STREQUAL "yc_common_static")
  set_target_properties(yc_example_quickstart PROPERTIES LINKER_LANGUAGE CXX)
endif()
if(WIN32 AND TARGET yc_common)
  add_custom_command(TARGET yc_example_quickstart POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:yc_common> $<TARGET_FILE_DIR:yc_example_quickstart>)
endif()
