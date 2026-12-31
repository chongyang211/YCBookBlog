# cpack_pre_sign.cmake —— CPack 打包前钩子（macOS）
#
# 背景：CPack 的 install 步会对可执行文件跑 install_name_tool 修 RPATH（产生
# "will invalidate the code signature" 警告），使构建期 POST_BUILD 的 ad-hoc 签名失效；
# Apple Silicon 内核拒绝加载无效签名的二进制，dmg 里的 app 会无法启动。
# 本脚本在 install 完成后、生成器（DragNDrop/NSIS）打包前对 staging 重签。
#
# 两个实测踩坑（2026-12-30）：
#   1. 必须挂 CPACK_PRE_BUILD_SCRIPTS——POST_BUILD_SCRIPTS 在包文件产出之后才执行，改不到 dmg；
#   2. staging 根的变量名是 CPACK_TEMPORARY_INSTALL_DIRECTORY
#      （CPACK_TEMP_PACKAGE_INSTALL_DIRECTORY 在此上下文不存在，为空值）。
#
# 挂接：CMakeLists 中 set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/cpack_pre_sign.cmake")

if(NOT APPLE)
    return()
endif()
set(_app "${CPACK_TEMPORARY_INSTALL_DIRECTORY}/MiniPlayer.app")
if(NOT EXISTS "${_app}")
    message(WARNING "[cpack_sign] staging app 不存在: ${_app}")
    return()
endif()
execute_process(
    COMMAND codesign --force --deep --sign - "${_app}"
    RESULT_VARIABLE _rc
    OUTPUT_QUIET ERROR_QUIET)
if(_rc EQUAL 0)
    message(STATUS "[cpack_sign] 已 ad-hoc 重签 ${_app}")
else()
    message(WARNING "[cpack_sign] 重签失败 rc=${_rc}（${_app}）")
endif()
