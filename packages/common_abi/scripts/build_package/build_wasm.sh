#!/usr/bin/env bash
# build_wasm.sh —— yc_common WebAssembly 静态库（供 project 的 wasm 目标链接）。
#
# 以 emcmake 构建静态库 libyc_common_static.a（YC_WITH_THREADS=OFF：执行器只支持 MANUAL、
# 调度器返回 YC_E_UNSUPPORTED、日志同步写）。
# 产物：build/dist/yc_common-<版本>-wasm.zip
#   include/yc/*.h *.hpp、lib/libyc_common_static.a、lib/cmake/YcCommon/、manifest.json
# 自检：用 emcc 把 examples/c/quickstart.c 链接到该静态库生成 quickstart.js，在 node 下运行通过。
#
# 单独使用：bash scripts/build_package/build_wasm.sh [选项]
#   emsdk 查找：EMSDK，否则 ../project/emsdk（与 project 共用一份）
# 选项：--build-type <Release|Debug> --out <目录> --jobs <N> --clean（--skip-tests 无意义）
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

YCP_TAG="wasm"
YCP_TARGET="wasm"
YCP_IS_WINDOWS=0
YCP_PKG_ZIP=1

ycp_prepare() {
    local emsdk="${EMSDK:-${YCP_ABI_ROOT}/../project/emsdk}"
    [ -f "${emsdk}/emsdk_env.sh" ] || skip "未找到 emsdk：设置 EMSDK 指向 emsdk 目录（默认 ../project/emsdk）"
    # emsdk_env.sh 把 emcc / emcmake 加进 PATH（当前 shell 生效）
    EMSDK_QUIET=1
    # shellcheck disable=SC1091
    source "${emsdk}/emsdk_env.sh" >/dev/null 2>&1
    need_cmd emcc "emsdk 环境"
    log "Emscripten: $(emcc --version | head -1)"
}

ycp_cmake_common_args() {
    printf '%s\n' \
        "-DYC_BUILD_SHARED=OFF" "-DYC_BUILD_STATIC=ON" \
        "-DYC_BUILD_TESTS=OFF" "-DYC_BUILD_EXAMPLES=OFF" "-DYC_INSTALL=ON" "-DYC_WERROR=ON" \
        "-DYC_VERSION_OVERRIDE=${YCP_VERSION}" "-DYC_WITH_THREADS=OFF"
}

ycp_stage_configure() {
    local common
    common="$(ycp_cmake_common_args)"
    # shellcheck disable=SC2086
    emcmake cmake -S "${YCP_ABI_ROOT}" -B "${YCP_PIPE_BUILD_DIR}" -DCMAKE_BUILD_TYPE="${YCP_PIPE_BUILD_TYPE}" ${common} \
          > "${YCP_PIPE_BUILD_DIR}.configure.log" 2>&1 ||
        { tail -20 "${YCP_PIPE_BUILD_DIR}.configure.log" >&2; die "配置失败，完整日志: ${YCP_PIPE_BUILD_DIR}.configure.log"; }
}

ycp_stage_test() { :; }
ycp_lib_path() { echo "libyc_common_static.a"; }

ycp_stage_verify() {
    YCP_PIPE_LIB="${YCP_PIPE_BUILD_DIR}/libyc_common_static.a"
    [ -f "${YCP_PIPE_LIB}" ] || die "未找到静态库: ${YCP_PIPE_LIB}"
    # wasm 对象文件里的导出函数：emnm 输出中类型为 T（代码段）的 yc_* 符号应与白名单一致
    local actual expected
    actual="$(emnm --defined-only "${YCP_PIPE_LIB}" 2>/dev/null | awk '$2 == "T" || $2 == "t" || $2 == "W" {print $3}' | sed 's/@.*//' | sort -u | grep '^yc_' || true)"
    expected="$(ycp_expected_symbols)"
    if [ "${actual}" != "${expected}" ]; then
        diff <(printf '%s\n' "${expected}") <(printf '%s\n' "${actual}") | head -20 >&2 || true
        die "静态库导出函数与白名单不一致: ${YCP_PIPE_LIB}"
    fi
    log "导出函数校验通过（$(printf '%s\n' "${expected}" | wc -l | tr -d ' ') 个符号）"
}

ycp_stage_install() {
    rm -rf "${YCP_PIPE_STAGE}"; mkdir -p "${YCP_PIPE_STAGE}"
    cmake --install "${YCP_PIPE_BUILD_DIR}" --prefix "${YCP_PIPE_PKG_DIR}" > /dev/null
}

# 链接自检：纯 C 示例链接到交付的静态库并运行，证明产物可被 wasm 目标链接使用。
ycp_stage_post_install() {
    local smoke="${YCP_PIPE_BUILD_DIR}/smoke"
    rm -rf "${smoke}"; mkdir -p "${smoke}"
    log "链接自检（quickstart.c + libyc_common_static.a → wasm）"
    # 静态库由 C++ 实现：纯 C 宿主链接时必须带上 C++ 运行库（-sDEFAULT_TO_CXX，或直接用 em++）
    emcc -O2 -sDEFAULT_TO_CXX=1 -sEXIT_RUNTIME=1 \
         -I"${YCP_PIPE_PKG_DIR}/include" "${YCP_ABI_ROOT}/examples/c/quickstart.c" \
         "${YCP_PIPE_PKG_DIR}/lib/libyc_common_static.a" -o "${smoke}/quickstart.js" \
         > "${smoke}/emcc.log" 2>&1 ||
        { tail -20 "${smoke}/emcc.log" >&2; die "链接自检失败，日志: ${smoke}/emcc.log"; }
    (cd "${smoke}" && node quickstart.js > run.log 2>&1) ||
        { tail -20 "${smoke}/run.log" >&2; die "链接自检：quickstart.js 运行失败"; }
    tail -3 "${smoke}/run.log" | sed 's/^/    /'
    log "链接自检通过（${smoke}/quickstart.wasm，$(du -k "${smoke}/quickstart.wasm" | cut -f1)KB）"
}

ycp_run_pipeline "$@"
