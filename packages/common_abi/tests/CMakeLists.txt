# yc_common 测试
#
# yc_common_tests：全部 C++ 用例（单个可执行文件，按套件注册为多个 ctest）
# yc_c11_smoke   ：纯 C11 严格模式编译烟雾
#
# 优先链接动态库：用例只调用公共接口，可同时验证导出白名单没有遗漏。

if(TARGET yc_common)
  set(_yc_test_lib yc_common)
else()
  set(_yc_test_lib yc_common_static)
endif()

set(YC_TEST_SOURCES
  main.cpp
  base_codec_hash_test.cpp
  executor_scheduler_test.cpp
  bus_test.cpp
  cache_test.cpp
  kv_test.cpp
  net_test.cpp
  media_test.cpp
  log_test.cpp
  cpp_wrapper_test.cpp
)

add_executable(yc_common_tests ${YC_TEST_SOURCES})
target_link_libraries(yc_common_tests PRIVATE ${_yc_test_lib})
set_target_properties(yc_common_tests PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED ON
  CXX_EXTENSIONS OFF)
if(YC_WITH_THREADS)
  target_link_libraries(yc_common_tests PRIVATE Threads::Threads)
endif()
if(MSVC)
  target_compile_options(yc_common_tests PRIVATE /W4 /utf-8 /EHsc)
else()
  target_compile_options(yc_common_tests PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
  if(YC_WERROR)
    target_compile_options(yc_common_tests PRIVATE -Werror)
  endif()
endif()
if(NOT YC_WITH_THREADS)
  target_compile_definitions(yc_common_tests PRIVATE YC_TEST_NO_THREADS=1)
endif()

# Windows 上把 dll 拷到测试旁边
if(WIN32 AND TARGET yc_common)
  add_custom_command(TARGET yc_common_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:yc_common> $<TARGET_FILE_DIR:yc_common_tests>)
endif()

foreach(_suite base codec hash executor scheduler bus cache kv net media log cpp)
  add_test(NAME yc.${_suite} COMMAND yc_common_tests "${_suite}.")
  set_tests_properties(yc.${_suite} PROPERTIES TIMEOUT 120)
endforeach()

# ---- 纯 C11 编译烟雾 ----
add_executable(yc_c11_smoke compile_smoke.c)
target_link_libraries(yc_c11_smoke PRIVATE ${_yc_test_lib})
set_target_properties(yc_c11_smoke PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(TARGET yc_common_static AND _yc_test_lib STREQUAL "yc_common_static")
  # 静态库内含 C++ 代码，需用 C++ 链接器
  set_target_properties(yc_c11_smoke PROPERTIES LINKER_LANGUAGE CXX)
endif()
if(MSVC)
  target_compile_options(yc_c11_smoke PRIVATE /W4 /utf-8)
else()
  target_compile_options(yc_c11_smoke PRIVATE -Wall -Wextra -Wpedantic -Wstrict-prototypes)
  if(YC_WERROR)
    target_compile_options(yc_c11_smoke PRIVATE -Werror)
  endif()
endif()
if(WIN32 AND TARGET yc_common)
  add_custom_command(TARGET yc_c11_smoke POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:yc_common> $<TARGET_FILE_DIR:yc_c11_smoke>)
endif()
add_test(NAME yc.c11_smoke COMMAND yc_c11_smoke)
