#!/usr/bin/env bash
# build_all.sh —— yc_common 一键构建全部目标产物（总入口）。
#
# 流程：质量门禁（一次）→ 逐目标调用 build_<target>.sh → 汇总 OK / FAIL / SKIP → 生成 SHA256SUMS。
# 缺工具或主机不适用的目标由平台脚本以退出码 75 报告，这里记为 SKIP，不算失败。
#
# 用法：
#   bash scripts/build_package/build_all.sh [选项] [目标...]
#
# 目标（缺省为 host）：
#   host          当前主机的原生目标
#   all           当前主机上可构建的全部目标（macOS：mac-arm64 mac-x64 win-x64 win-ia32 android wasm）
#   mac-arm64 / mac-x64      macOS（需 macOS 主机；x64 交叉编译，经 Rosetta 做加载自检）
#   linux-x64                Linux x86_64（需 Linux 主机，或 YCP_LINUX_IMAGE 经 Docker）
#   win-x64 / win-ia32       Windows（mingw-w64 交叉编译，macOS / Linux 均可）
#   android                  arm64-v8a / armeabi-v7a / x86_64（需 NDK）
#   wasm                     静态库 libyc_common_static.a（需 emsdk，默认 ../project/emsdk）
#
# 选项（转发给各目标脚本）：
#   --build-type <Release|Debug>   构建类型，默认 Release
#   --out <目录>                   产物目录，默认 packages/common_abi/build/dist
#   --jobs <N>                     并行编译数，默认 CPU 核数
#   --skip-tests                   跳过原生目标的 ctest
#   --skip-gates                   跳过质量门禁（导出清单漂移检查、纯 C11 编译烟雾）
#   --clean                        构建前清空构建目录
#   -h, --help                     显示本说明
#
# 产物（--out 目录下）：
#   yc_common-<版本>-<目标>.tar.gz | zip   单平台包
#   SHA256SUMS                           全部单平台包的校验和
#   symbols/<版本>/<目标>/                调试符号（不进交付包）
#
# 退出码：全部目标 OK 或 SKIP 为 0；任一目标 FAIL 为 1（其余目标仍会继续构建）。
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

usage() { sed -n '2,/^set -euo/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; }

buildable_targets() {  # 当前主机上可构建的目标（缺工具的会在目标脚本内记为 SKIP）
    case "$(host_os)" in
        mac)   echo "mac-arm64 mac-x64 win-x64 win-ia32 android wasm" ;;
        linux) echo "linux-x64 win-x64 win-ia32 android wasm" ;;
        *)     die "不支持的主机系统: $(uname -s)" ;;
    esac
}

# ------------------------------------------------------------------ 参数解析

BUILD_TYPE="Release"
OUT_DIR=""
JOBS=""
RUN_GATES=1
TARGETS=()
FORWARD=()

while [ $# -gt 0 ]; do
    case "$1" in
        --build-type) BUILD_TYPE="${2:?--build-type 需要参数}"; FORWARD+=(--build-type "$2"); shift 2 ;;
        --out)        OUT_DIR="${2:?--out 需要参数}"; FORWARD+=(--out "$2"); shift 2 ;;
        --jobs)       JOBS="${2:?--jobs 需要参数}"; FORWARD+=(--jobs "$2"); shift 2 ;;
        --skip-tests) FORWARD+=(--skip-tests); shift ;;
        --skip-gates) RUN_GATES=0; shift ;;
        --clean)      FORWARD+=(--clean); shift ;;
        -h|--help)    usage; exit 0 ;;
        -*)           die "未知选项: $1（--help 查看用法）" ;;
        *)            TARGETS+=("$1"); shift ;;
    esac
done
case "${BUILD_TYPE}" in Release|Debug) ;; *) die "--build-type 只能是 Release 或 Debug" ;; esac
[ ${#TARGETS[@]} -gt 0 ] || TARGETS=(host)

EXPANDED=()
for t in "${TARGETS[@]}"; do
    case "$t" in
        host) EXPANDED+=("$(host_target)") ;;
        all)  for x in $(buildable_targets); do EXPANDED+=("$x"); done ;;
        mac-arm64|mac-x64|linux-x64|win-x64|win-ia32|android|wasm) EXPANDED+=("$t") ;;
        *) die "未知目标: ${t}（可选 host / all / mac-arm64 / mac-x64 / linux-x64 / win-x64 / win-ia32 / android / wasm）" ;;
    esac
done

# ------------------------------------------------------------------ 质量门禁（与目标无关，只跑一次）

run_gates() {
    log "质量门禁：导出清单漂移检查、纯 C11 编译烟雾"
    need_cmd python3 "运行 abi/gen_exports.py"
    python3 "${YCP_ABI_ROOT}/abi/gen_exports.py" --check
    if command -v clang >/dev/null 2>&1; then
        clang -fsyntax-only -Wall -Wextra -Werror -std=c11 -xc -I "${YCP_ABI_ROOT}/include" "${YCP_C11_SMOKE}" ||
            die "纯 C11 编译烟雾失败: ${YCP_C11_SMOKE}"
        log "纯 C11 编译烟雾通过"
    else
        warn "未找到 clang，跳过纯 C11 编译烟雾"
    fi
}

# ------------------------------------------------------------------ 主流程

log "yc_common ${YCP_VERSION}（abi ${YCP_ABI_VERSION}），目标: ${EXPANDED[*]}（${BUILD_TYPE}）"
[ "${RUN_GATES}" -eq 0 ] || run_gates
OUT_DIR="${OUT_DIR:-${YCP_ABI_ROOT}/build/dist}"
mkdir -p "${OUT_DIR}"

RESULTS=()
FAILED=0
for target in "${EXPANDED[@]}"; do
    # 目标名用连字符（mac-arm64），脚本文件名用下划线（build_mac_arm64.sh）
    local_script="${SCRIPT_DIR}/build_${target//-/_}.sh"
    if [ ! -f "${local_script}" ]; then
        RESULTS+=("SKIP  ${target}（无 ${local_script##*/}，当前主机不支持该目标）")
        continue
    fi
    set +e
    ( set -euo pipefail; bash "${local_script}" ${FORWARD[@]+"${FORWARD[@]}"} )
    rc=$?
    set -e
    case ${rc} in
        0)             RESULTS+=("OK    ${target}") ;;
        "${YCP_SKIP_RC}") RESULTS+=("SKIP  ${target}（缺少工具或主机不适用，见上方说明）") ;;
        *)             RESULTS+=("FAIL  ${target}（exit ${rc}）"); FAILED=1 ;;
    esac
done

# 校验和：覆盖当前版本的全部单平台包
(
    cd "${OUT_DIR}"
    : > SHA256SUMS
    for f in yc_common-"${YCP_VERSION}"-*.tar.gz yc_common-"${YCP_VERSION}"-*.zip; do
        [ -f "$f" ] && sha256_of "$f" >> SHA256SUMS
    done
    true
)

echo
log "结果汇总（输出目录: ${OUT_DIR}）"
printf '  %s\n' "${RESULTS[@]}"
[ ! -s "${OUT_DIR}/SHA256SUMS" ] || { log "SHA256SUMS:"; sed 's/^/  /' "${OUT_DIR}/SHA256SUMS"; }
exit ${FAILED}
