# deploy_fixup.cmake —— macdeployqt 收尾修补（macOS 打包链最后一环）
#
# 用法：cmake -DAPP_DIR=<MiniPlayer.app 路径> -P packaging/deploy_fixup.cmake
#
# 背景（2026-12-30 实测，Homebrew Qt 6.12.0 / macdeployqt）：
#   1. 纯 QtWidgets 应用会被 macdeployqt 拖入 platforminputcontexts/libqtvirtualkeyboardplugin
#      及整个 QML 栈（QtQuick/QtQml*/QtVirtualKeyboard*）——应用零消费，白占几十 MB；
#   2. 转拷的框架（QtQmlMeta/QtQmlWorkerScript/QtQmlModels/QtDBus/QtVirtualKeyboard*）
#      不做重定位，内部残留 /opt/homebrew 绝对路径，二次运行 macdeployqt 也不自愈
#      （"File exists, skip copy"）。
#
# 处理：①删 virtualkeyboard 插件与仅被它引用的框架；②对 bundle 内所有 Mach-O 的
#       绝对 /opt/homebrew 加载命令与安装 ID 做 install_name_tool 重定位；③ad-hoc 重签。

if(NOT APP_DIR)
    message(FATAL_ERROR "[deploy_fixup] 需要 -DAPP_DIR=<.app 路径>")
endif()
set(_fw "${APP_DIR}/Contents/Frameworks")
set(_plugins "${APP_DIR}/Contents/PlugIns")

# ---------- ① 剪枝：virtualkeyboard 插件与其独占框架 ----------
set(_vk_plugin "${_plugins}/platforminputcontexts/libqtvirtualkeyboardplugin.dylib")
if(EXISTS "${_vk_plugin}")
    file(REMOVE "${_vk_plugin}")
    message(STATUS "[deploy_fixup] 已删 virtualkeyboard 插件（纯 Widgets 应用无 QML 消费）")
endif()
foreach(_fwname
        QtQuick QtQml QtQmlMeta QtQmlWorkerScript QtQmlModels
        QtVirtualKeyboard QtVirtualKeyboardQml)
    if(EXISTS "${_fw}/${_fwname}.framework")
        file(REMOVE_RECURSE "${_fw}/${_fwname}.framework")
        message(STATUS "[deploy_fixup] 已删独占框架 ${_fwname}.framework")
    endif()
endforeach()

# ---------- ② 重定位：绝对 /opt/homebrew 加载命令与安装 ID ----------
file(GLOB_RECURSE _bins "${APP_DIR}/*")
set(_changed 0)
foreach(_bin ${_bins})
    if(IS_DIRECTORY "${_bin}")
        continue()
    endif()
    execute_process(COMMAND file "${_bin}" OUTPUT_VARIABLE _ftype OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT _ftype MATCHES "shared library")
        continue()
    endif()
    # LC_LOAD_DYLIB：/opt/homebrew/... → bundle 内同 basename
    # 注意 Homebrew Qt 框架在 .../lib/<Name>.framework（不含 /Frameworks/ 组件），
    # 故按「取路径中 <Name>.framework 首段」提取
    execute_process(COMMAND otool -l "${_bin}" COMMAND grep -A2 "LC_LOAD_DYLIB"
                    COMMAND grep "name /opt/homebrew" OUTPUT_VARIABLE _loads
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_loads)
        string(REGEX MATCHALL "name [^ \t]+[A-Za-z0-9_.]+\\.framework/Versions/[A-Za-z0-9_.]+/[A-Za-z0-9_.]+" _pairs "${_loads}")
        foreach(_p ${_pairs})
            string(REGEX REPLACE "^name " "" _old "${_p}")
            string(REGEX MATCH "[A-Za-z0-9_.]+\\.framework" _fwbase "${_old}")
            string(REGEX MATCH "\\.framework/(.*)$" _suf "${_old}")
            if(_fwbase AND EXISTS "${_fw}/${_fwbase}")
                math(EXPR _changed "${_changed} + 1")
                execute_process(COMMAND install_name_tool -change "${_old}"
                        "@executable_path/../Frameworks/${_fwbase}/${CMAKE_MATCH_1}"
                        "${_bin}" OUTPUT_QUIET ERROR_QUIET)
            endif()
        endforeach()
    endif()
    # LC_ID_DYLIB：框架自身安装 ID 若为绝对路径 → @rpath 化
    execute_process(COMMAND otool -D "${_bin}" OUTPUT_VARIABLE _id
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_id MATCHES "/opt/homebrew/.*/([A-Za-z0-9_.]+\\.framework.*)")
        math(EXPR _changed "${_changed} + 1")
        execute_process(COMMAND install_name_tool -id
                "@rpath/${CMAKE_MATCH_1}" "${_bin}" OUTPUT_QUIET ERROR_QUIET)
    endif()
endforeach()
message(STATUS "[deploy_fixup] 重定位修补 ${_changed} 处")

# ---------- ③ ad-hoc 重签（install_name_tool 会使原签名失效） ----------
execute_process(COMMAND codesign --force --deep --sign - "${APP_DIR}"
                RESULT_VARIABLE _rc OUTPUT_QUIET ERROR_QUIET)
if(NOT _rc EQUAL 0)
    message(WARNING "[deploy_fixup] ad-hoc 重签失败 rc=${_rc}（本机运行无碍，跨机分发前需解决）")
else()
    message(STATUS "[deploy_fixup] 已 ad-hoc 重签 ${APP_DIR}")
endif()
