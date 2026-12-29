#!/usr/bin/env bash
# build_android.sh —— yc_common Android（NDK CMake 工具链）。
#
# ABI：arm64-v8a / armeabi-v7a / x86_64（可用 YCP_ANDROID_ABIS 覆盖），ANDROID_STL=c++_static。
# 产物：build/dist/yc_common-<版本>-android.zip
#   include/yc/*.h *.hpp
#   lib/<abi>/libyc_common.so        纯 C ABI 的 .so，只依赖 libc / libm / libdl / liblog
#   manifest.json
# 不做 AAR（本库无 Java 层）；JNI 包装由接入方按需封装。
#
# 单独使用：bash scripts/build_package/build_android.sh [选项]
#   NDK 查找：ANDROID_NDK_ROOT / ANDROID_NDK_HOME，否则取 $ANDROID_HOME/ndk 下最高版本
# 选项：--out <目录> --jobs <N> --clean（--skip-tests 无意义：交叉目标不运行测试）
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

YCP_TAG="android"
YCP_TARGET="android"
YCP_IS_WINDOWS=0
YCP_PKG_ZIP=1
YCP_ANDROID_ABIS="${YCP_ANDROID_ABIS:-arm64-v8a armeabi-v7a x86_64}"
YCP_ANDROID_PLATFORM="${YCP_ANDROID_PLATFORM:-android-21}"
YCP_NDK=""
YCP_NDK_BIN=""

ycp_prepare() {
    local sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Library/Android/sdk}}" v highest=""
    YCP_NDK="${ANDROID_NDK_ROOT:-${ANDROID_NDK_HOME:-}}"
    if [ -z "${YCP_NDK}" ]; then
        [ -d "${sdk}/ndk" ] || skip "未找到 Android NDK：设置 ANDROID_NDK_ROOT，或在 ${sdk}/ndk 下安装 NDK"
        for v in "${sdk}"/ndk/*/; do
            [ -f "${v}source.properties" ] || continue
            v="${v%/}"; v="${v##*/}"
            # 版本号按数字逐段比较，取最高
            if [ -z "${highest}" ] || [ "$(printf '%s\n%s\n' "${v}" "${highest}" | sort -V | tail -1)" = "${v}" ]; then
                highest="${v}"
            fi
        done
        [ -n "${highest}" ] || skip "${sdk}/ndk 下没有可用的 NDK"
        YCP_NDK="${sdk}/ndk/${highest}"
    fi
    [ -f "${YCP_NDK}/build/cmake/android.toolchain.cmake" ] || die "不是有效的 NDK 目录: ${YCP_NDK}"
    local prebuilt
    prebuilt="$(ls "${YCP_NDK}/toolchains/llvm/prebuilt" 2>/dev/null | grep -E '^(darwin|linux)-' | head -1)"
    [ -n "${prebuilt}" ] || die "NDK 缺少当前主机的 prebuilt 工具链: ${YCP_NDK}"
    YCP_NDK_BIN="${YCP_NDK}/toolchains/llvm/prebuilt/${prebuilt}/bin"
    YCP_ELF_NM="${YCP_NDK_BIN}/llvm-nm"
    log "NDK: ${YCP_NDK}（ABI: ${YCP_ANDROID_ABIS}）"
    [ "${YCP_PIPE_CLEAN}" -eq 0 ] || rm -rf "${YCP_ABI_ROOT}/build/yc-android"
    mkdir -p "${YCP_ABI_ROOT}/build/yc-android"
}

android_dir() { echo "${YCP_ABI_ROOT}/build/yc-android/$1"; }

ycp_stage_configure() { :; }

ycp_stage_build() {
    local abi
    for abi in ${YCP_ANDROID_ABIS}; do
        local common
        common="$(ycp_cmake_common_args)"
        # shellcheck disable=SC2086
        cmake -S "${YCP_ABI_ROOT}" -B "$(android_dir "${abi}")" -DCMAKE_BUILD_TYPE="${YCP_PIPE_BUILD_TYPE}" ${common} \
              -DCMAKE_TOOLCHAIN_FILE="${YCP_NDK}/build/cmake/android.toolchain.cmake" \
              -DANDROID_ABI="${abi}" -DANDROID_PLATFORM="${YCP_ANDROID_PLATFORM}" \
              -DANDROID_STL=c++_static -DCMAKE_PLATFORM_NO_VERSIONED_SONAME=ON \
              > "$(android_dir "${abi}").configure.log" 2>&1 ||
            { tail -20 "$(android_dir "${abi}").configure.log" >&2; die "配置失败（${abi}），完整日志: $(android_dir "${abi}").configure.log"; }
        log "编译 ${abi}（日志: $(android_dir "${abi}").build.log）"
        # tests / examples 已关闭，all = 共享库 + 静态库（安装规则含静态库）
        cmake --build "$(android_dir "${abi}")" -j"${YCP_PIPE_JOBS}" \
              > "$(android_dir "${abi}").build.log" 2>&1 ||
            { grep -E "error|Error" "$(android_dir "${abi}").build.log" | head -20 >&2; die "编译失败（${abi}）"; }
    done
}

ycp_stage_test() { warn "android 为交叉编译，测试需在设备 / 模拟器上执行"; }

ycp_stage_verify() {
    local abi needed
    for abi in ${YCP_ANDROID_ABIS}; do
        local so="$(android_dir "${abi}")/libyc_common.so"
        [ -f "${so}" ] || die "未找到 ${abi} 的动态库: ${so}"
        ycp_check_exports "${so}"
        needed="$("${YCP_NDK_BIN}/llvm-readelf" -d "${so}" | awk '/NEEDED/ {print $NF}' | tr -d '[]' | sort | tr '\n' ' ')"
        local bad
        bad="$(printf '%s\n' ${needed} | grep -vE '^(libc|libm|libdl|liblog)\.so$' || true)"
        [ -z "${bad}" ] || die "${abi}: 依赖了非基础系统库: ${bad}"
        log "${abi}: 依赖闭包只含系统库（${needed:-无}）"
    done
}

ycp_stage_install() {
    local abi prefix
    rm -rf "${YCP_PIPE_STAGE}"; mkdir -p "${YCP_PIPE_PKG_DIR}/lib"
    for abi in ${YCP_ANDROID_ABIS}; do
        prefix="$(android_dir "${abi}")/install"
        rm -rf "${prefix}"; mkdir -p "${prefix}"
        cmake --install "$(android_dir "${abi}")" --prefix "${prefix}" > /dev/null
        # 安装目录里的 .so 可能是带版本号的软链；Android 约定直接用平名真身
        mkdir -p "${YCP_PIPE_PKG_DIR}/lib/${abi}"
        cp "$(real_path "${prefix}/lib/libyc_common.so")" "${YCP_PIPE_PKG_DIR}/lib/${abi}/libyc_common.so"
        "${YCP_NDK_BIN}/llvm-strip" --strip-unneeded "${YCP_PIPE_PKG_DIR}/lib/${abi}/libyc_common.so"
        if [ ! -d "${YCP_PIPE_PKG_DIR}/include" ]; then
            cp -R "${prefix}/include" "${YCP_PIPE_PKG_DIR}/include"
        else
            diff -r "${YCP_PIPE_PKG_DIR}/include" "${prefix}/include" >/dev/null || die "各 ABI 的头文件不一致: ${abi}"
        fi
    done
}

ycp_stage_post_install() {
    local abi
    for abi in ${YCP_ANDROID_ABIS}; do
        ycp_check_exports "${YCP_PIPE_PKG_DIR}/lib/${abi}/libyc_common.so"
    done
}

ycp_run_pipeline "$@"
