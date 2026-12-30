# common_core 单元测试（自建 yc_test 框架，与 common_abi/tests 同构）
#
# common_core_tests：全部 C++ 用例（单个可执行文件，按套件注册为多个 ctest）
# 测试源清单与模块编译开关（THREADS/JSON/NETWORK/MEDIA）同构裁剪：
# 无线程构建下 executor 仅 kManual、job_scheduler/topic_bus 的线程能力退化，
# 相关用例以 COMMON_TEST_HAS_THREADS 编译期分支处理。

set(_common_test_sources main.cpp)
# 无条件：零第三方依赖的基础模块（10 个）
list(APPEND _common_test_sources
  base_test.cpp codec_test.cpp digest_test.cpp log_engine_test.cpp
  executor_test.cpp kv_test.cpp job_scheduler_test.cpp topic_bus_test.cpp
  byte_cache_test.cpp net_test.cpp)
if(COMMON_WITH_THREADS)
  list(APPEND _common_test_sources thread_test.cpp scheduler_test.cpp log_test.cpp)
endif()
if(COMMON_WITH_JSON)
  list(APPEND _common_test_sources cache_test.cpp eventbus_test.cpp)
endif()
if(COMMON_WITH_NETWORK)
  list(APPEND _common_test_sources network_test.cpp)
endif()
if(COMMON_WITH_MEDIA)
  list(APPEND _common_test_sources media_test.cpp)
endif()

add_executable(common_core_tests ${_common_test_sources})
target_link_libraries(common_core_tests PRIVATE
  common_base common_codec common_digest common_log_engine common_executor
  common_kv common_job_scheduler common_topic_bus common_byte_cache common_net)
if(COMMON_WITH_THREADS)
  target_link_libraries(common_core_tests PRIVATE common_thread common_scheduler common_log)
endif()
if(COMMON_WITH_JSON)
  # common_cache 是 INTERFACE header-only：链接只为带 json include，无库可归档
  target_link_libraries(common_core_tests PRIVATE common_cache common_eventbus)
endif()
if(COMMON_WITH_NETWORK)
  target_link_libraries(common_core_tests PRIVATE common_network)
endif()
if(COMMON_WITH_MEDIA)
  target_link_libraries(common_core_tests PRIVATE common_media)
endif()
target_compile_definitions(common_core_tests
  PRIVATE COMMON_TEST_HAS_THREADS=$<BOOL:${COMMON_WITH_THREADS}>)
if(MSVC)
  target_compile_options(common_core_tests PRIVATE /W4 /utf-8 /EHsc)
else()
  target_compile_options(common_core_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

# 套件 → ctest（名称 yc.<module>，与 common_abi 对齐；TIMEOUT 120 是上限不是预期）
foreach(_suite base codec digest log_engine executor kv job_scheduler topic_bus byte_cache net)
  add_test(NAME yc.${_suite} COMMAND common_core_tests "${_suite}.")
  set_tests_properties(yc.${_suite} PROPERTIES TIMEOUT 120)
endforeach()
if(COMMON_WITH_THREADS)
  foreach(_suite thread scheduler log)
    add_test(NAME yc.${_suite} COMMAND common_core_tests "${_suite}.")
    set_tests_properties(yc.${_suite} PROPERTIES TIMEOUT 120)
  endforeach()
endif()
if(COMMON_WITH_JSON)
  foreach(_suite cache eventbus)
    add_test(NAME yc.${_suite} COMMAND common_core_tests "${_suite}.")
    set_tests_properties(yc.${_suite} PROPERTIES TIMEOUT 120)
  endforeach()
endif()
if(COMMON_WITH_NETWORK)
  add_test(NAME yc.network COMMAND common_core_tests "network.")
  set_tests_properties(yc.network PROPERTIES TIMEOUT 120)
endif()
if(COMMON_WITH_MEDIA)
  add_test(NAME yc.media COMMAND common_core_tests "media.")
  set_tests_properties(yc.media PROPERTIES TIMEOUT 120)
endif()
