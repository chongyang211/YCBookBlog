#!/usr/bin/env bash
# build_linux_x64.sh —— yc_common Linux x86_64 交付构建。
#
# 产物：build/dist/yc_common-<版本>-linux-x64.tar.gz（布局同 mac 目标）。
# 要求：在 Linux x86_64 上原生构建；其他主机上可用 Docker 容器代跑——
#   YCP_LINUX_IMAGE=<镜像> bash scripts/build_package/build_linux_x64.sh
#   （镜像需含 bash / cmake / g++ / python3，如 ubuntu:24.04；要求 Docker 守护进程在运行）
# 两者都不满足时明确记为 SKIP，不假装成功。
# 收尾：ldd 依赖闭包只允许基础系统库。
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

YCP_TAG="linux-x64"
YCP_TARGET="linux-x64"
YCP_IS_WINDOWS=0
YCP_CMAKE_EXTRA=()

ycp_prepare() {
    if [ "$(uname -s)-$(uname -m)" = "Linux-x86_64" ]; then
        return 0
    fi
    # ---- 非Linux 主机：经 Docker 在容器内重新调用本脚本（容器内走上面的原生分支）----
    [ -n "${YCP_LINUX_IMAGE:-}" ] || skip "linux-x64 需在 Linux x86_64 主机上原生构建；或设置 YCP_LINUX_IMAGE=<镜像> 经 Docker 构建（需 Docker 守护进程运行）"
    need_cmd docker "容器构建"
    docker info >/dev/null 2>&1 || skip "Docker 守护进程未运行，无法经容器构建 linux-x64"
    local out_abs
    out_abs="$(cd "${YCP_PIPE_OUT}" 2>/dev/null && pwd || true)"
    mkdir -p "${YCP_PIPE_OUT}"
    out_abs="$(python3 -c 'import os,sys; print(os.path.abspath(sys.argv[1]))' "${YCP_PIPE_OUT}")"
    log "容器内构建（镜像 ${YCP_LINUX_IMAGE}）"
    local fwd=()
    [ "${YCP_PIPE_RUN_TESTS}" -eq 1 ] || fwd+=(--skip-tests)
    [ "${YCP_PIPE_CLEAN}" -eq 0 ] || fwd+=(--clean)
    set +e
    docker run --rm -v "${YCP_ABI_ROOT}:${YCP_ABI_ROOT}" -v "${out_abs}:${out_abs}" \
        -w "${YCP_ABI_ROOT}" -e YCP_REPO_ROOT="${YCP_REPO_ROOT}" \
        "${YCP_LINUX_IMAGE}" bash scripts/build_package/build_linux_x64.sh --out "${out_abs}" --jobs "${YCP_PIPE_JOBS}" ${fwd[@]+"${fwd[@]}"}
    exit $?
}

ycp_lib_path() { echo "libyc_common.so"; }

ycp_post_install() {
    local lib="$1/lib/libyc_common.so" extra
    extra="$(ldd "${lib}" | awk '/=> \// {print $1}' |
             grep -vE '^(libc\.so|libm\.so|libdl\.so|libpthread\.so|librt\.so|libstdc\+\+\.so|libgcc_s\.so|ld-linux)' || true)"
    [ -z "${extra}" ] || die "动态库依赖了非基础系统库: ${extra}"
    log "动态库依赖闭包只含基础系统库"
}

ycp_build_main "$@"
