#!/usr/bin/env bash
# common.sh —— yc_common 平台构建脚本共享库（被 build_all.sh / pack_sdk.sh 与各目标脚本 source）。
#
# 提供统一流水线：prepare → configure → build → test → verify → install → post_install → package。
# 平台差异由各目标脚本通过变量与钩子提供，最后调用 ycp_build_main "$@"：
#   YCP_TARGET          目标名（mac-arm64 / win-x64 / android ...），决定原生测试判定
#   YCP_IS_WINDOWS      1 = Windows 目标（zip / PE 导出表校验 / 调试符号分离方式）
#   YCP_CMAKE_EXTRA     追加给 cmake 的参数数组
#   ycp_prepare         前置检查（工具链、主机），缺工具时调用 ycp_skip（退出码 75，由 build_all 记为 SKIP）
#   ycp_lib_path        构建目录中动态库的相对路径
#   ycp_post_install    安装后的平台收尾（依赖闭包校验 / 加载自检），可空实现
# 需要整体改写某个阶段的脚本，可覆盖同名 ycp_stage_* 函数（见 build_android.sh / build_wasm.sh）。
#
# 兼容 macOS 自带 bash 3.2：不用关联数组、mapfile、${var,,}；空数组展开统一写成 ${arr[@]+"${arr[@]}"}。
set -euo pipefail

# ------------------------------------------------------------------ 日志与工具

YCP_SKIP_RC=75   # EX_TEMPFAIL：缺工具 / 非适用主机，由 build_all.sh 记为 SKIP

log()  { printf '\033[1;34m[%s]\033[0m %s\n' "${YCP_TAG:-pack}" "$*"; }
warn() { printf '\033[1;33m[%s] WARN:\033[0m %s\n' "${YCP_TAG:-pack}" "$*" >&2; }
die()  { printf '\033[1;31m[%s] ERROR:\033[0m %s\n' "${YCP_TAG:-pack}" "$*" >&2; exit 1; }
skip() { printf '\033[1;33m[%s] SKIP:\033[0m %s\n' "${YCP_TAG:-pack}" "$*" >&2; exit "${YCP_SKIP_RC}"; }

need_cmd() { command -v "$1" >/dev/null 2>&1 || die "缺少命令: $1（$2）"; }

cpu_count() {
    if command -v nproc >/dev/null 2>&1; then nproc; else sysctl -n hw.ncpu; fi
}

sha256_of() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$@"; else shasum -a 256 "$@"; fi
}

host_os() { case "$(uname -s)" in Darwin) echo mac ;; Linux) echo linux ;; *) echo other ;; esac; }

host_target() {
    local os arch
    os="$(uname -s)"; arch="$(uname -m)"
    case "${os}-${arch}" in
        Darwin-arm64)  echo mac-arm64 ;;
        Darwin-x86_64) echo mac-x64 ;;
        Linux-x86_64)  echo linux-x64 ;;
        *) die "不支持的主机平台: ${os}-${arch}" ;;
    esac
}

real_path() { python3 -c 'import os,sys; print(os.path.realpath(sys.argv[1]))' "$1"; }

# ------------------------------------------------------------------ 根路径

#   YCP_ABI_ROOT      packages/common_abi（唯一 CMake 入口，build/ 与 build/dist 都在这里）
#   YCP_REPO_ROOT     git 仓库根（manifest 的提交号与脏标记）
# 均可环境变量覆盖；缺省按脚本自身位置（<packages>/common_abi/scripts/build_package）推导。
: "${YCP_ABI_ROOT:="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"}"
: "${YCP_REPO_ROOT:="$(git -C "${YCP_ABI_ROOT}" rev-parse --show-toplevel 2>/dev/null || echo "${YCP_ABI_ROOT}/..")"}"
YCP_VERSION_HEADER="${YCP_ABI_ROOT}/include/yc/yc_version.h"
YCP_SYMBOLS_FILE="${YCP_ABI_ROOT}/abi/yc_common.symbols"
YCP_C11_SMOKE="${YCP_ABI_ROOT}/tests/compile_smoke.c"
YCP_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# ------------------------------------------------------------------ 版本解析
#   1. CI_VERSION：CI 导出的四段版本（优先）
#   2. 本地回退：yc_version.h 的三段版本 + 当天 MMdd
# 构建号按十进制解析（允许前导零），不得超过 9999。
if [ -n "${CI_VERSION:-}" ]; then
    YCP_CI_VERSION="$(printf '%s' "${CI_VERSION}" | tr -d '[:space:]')"
    IFS='.' read -r _v1 _v2 _v3 _v4 _vrest <<< "${YCP_CI_VERSION}"
    [ -z "${_vrest:-}" ] && [ -n "${_v4:-}" ] || die "非法 CI_VERSION '${YCP_CI_VERSION}'：必须为四段版本"
    for _seg in "${_v1:-}" "${_v2:-}" "${_v3:-}" "${_v4:-}"; do
        case "${_seg}" in ''|*[!0-9]*) die "非法 CI_VERSION '${YCP_CI_VERSION}'：各段必须为纯数字" ;; esac
    done
    YCP_VERSION_MAJOR="$((10#${_v1}))"
    YCP_VERSION_MINOR="$((10#${_v2}))"
    YCP_VERSION_PATCH="$((10#${_v3}))"
    YCP_BUILD_NUMBER_RAW="${_v4}"
else
    YCP_VERSION_MAJOR="$(sed -n 's/^#define YC_VERSION_MAJOR[[:space:]]*//p' "${YCP_VERSION_HEADER}")"
    YCP_VERSION_MINOR="$(sed -n 's/^#define YC_VERSION_MINOR[[:space:]]*//p' "${YCP_VERSION_HEADER}")"
    YCP_VERSION_PATCH="$(sed -n 's/^#define YC_VERSION_PATCH[[:space:]]*//p' "${YCP_VERSION_HEADER}")"
    case "${YCP_VERSION_MAJOR}${YCP_VERSION_MINOR}${YCP_VERSION_PATCH}" in
        ''|*[!0-9]*) die "无法从 ${YCP_VERSION_HEADER} 解析版本号" ;;
    esac
    YCP_BUILD_NUMBER_RAW="$(date +%m%d)"
fi
case "${YCP_BUILD_NUMBER_RAW}" in
    ''|*[!0-9]*) die "非法构建号 '${YCP_BUILD_NUMBER_RAW}'：必须为纯数字" ;;
esac
[ "$((10#${YCP_BUILD_NUMBER_RAW}))" -le 9999 ] || die "非法构建号 '${YCP_BUILD_NUMBER_RAW}'：不得超过 9999"
YCP_VERSION="${YCP_VERSION_MAJOR}.${YCP_VERSION_MINOR}.${YCP_VERSION_PATCH}.${YCP_BUILD_NUMBER_RAW}"
YCP_ABI_VERSION="$(sed -n 's/^#define YC_ABI_VERSION_MAJOR[[:space:]]*//p' "${YCP_VERSION_HEADER}").$(sed -n 's/^#define YC_ABI_VERSION_MINOR[[:space:]]*//p' "${YCP_VERSION_HEADER}")"

# ------------------------------------------------------------------ 导出符号校验
# 动态库导出的函数集合必须与白名单完全一致：多一个是内部符号泄漏，少一个是 ABI 缺失。
# ELF 目标（linux / android）通过 YCP_ELF_NM 指定能读 ELF 的 nm（默认 nm；交叉时由平台脚本换成 llvm-nm）。
ycp_expected_symbols() {
    grep -v '^#' "${YCP_SYMBOLS_FILE}" | grep -v '^[[:space:]]*$' | sort -u
}

ycp_check_exports() {
    local lib="$1" actual expected
    if [ "${YCP_IS_WINDOWS}" = 1 ]; then
        actual="$("${YCP_MINGW_PREFIX}-objdump" -p "${lib}" |
            awk '/\[Ordinal\/Name Pointer\] Table/ { in_table = 1; next }
                 in_table && /^[[:space:]]*\[/ { print $NF }' |
            sort -u)"
    elif [ "$(host_os)" = mac ] && [ -z "${YCP_ELF_NM:-}" ]; then
        actual="$(nm -gU "${lib}" | awk '$2 == "T" || $2 == "S" {sub(/^_/, "", $3); print $3}' | sort -u)"
    else
        actual="$(${YCP_ELF_NM:-nm} -D --defined-only "${lib}" |
            awk '$2 == "T" || $2 == "D" || $2 == "B" {print $3}' | sed 's/@.*//' | sort -u)"
    fi
    expected="$(ycp_expected_symbols)"
    if [ "${actual}" != "${expected}" ]; then
        diff <(printf '%s\n' "${expected}") <(printf '%s\n' "${actual}") | head -20 >&2 || true
        die "导出符号与白名单不一致: ${lib}"
    fi
    log "导出符号校验通过（$(printf '%s\n' "${expected}" | wc -l | tr -d ' ') 个符号）"
}

# ------------------------------------------------------------------ 归档（Python 生成，条目排序，可复现）
#   ycp_make_zip <目录> <顶层条目名> <归档文件>
#   ycp_make_tar <目录> <顶层条目名> <归档文件>
ycp_make_zip() {
    python3 - "$1" "$2" "$3" <<'PY'
import os, sys, zipfile
stage, entry, archive = sys.argv[1:4]
files = []
for d, _, fs in os.walk(os.path.join(stage, entry)):
    for f in fs:
        p = os.path.join(d, f)
        files.append((os.path.relpath(p, stage).replace(os.sep, "/"), p))
files.sort()
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zf:
    for arcname, path in files:
        zf.write(path, arcname)
PY
}

ycp_make_tar() {
    python3 - "$1" "$2" "$3" <<'PY'
import os, sys, tarfile
stage, entry, archive = sys.argv[1:4]
items = []
for d, _, fs in os.walk(os.path.join(stage, entry)):
    for f in fs:
        p = os.path.join(d, f)
        items.append((os.path.relpath(p, stage).replace(os.sep, "/"), p))
items.sort()
with tarfile.open(archive, "w:gz") as tf:
    for arcname, path in items:
        ti = tf.gettarinfo(path, arcname)
        ti.uid = ti.gid = 0; ti.uname = ti.gname = ""
        with open(path, "rb") as fh:
            tf.addfile(ti, fh)
PY
}

# ------------------------------------------------------------------ 统一流水线

YCP_TAG="${YCP_TAG:-pack}"
YCP_PIPE_BUILD_TYPE="Release"
YCP_PIPE_OUT=""
YCP_PIPE_JOBS=""
YCP_PIPE_RUN_TESTS=1
YCP_PIPE_CLEAN=0
YCP_PIPE_NATIVE_TARGET=""

ycp_parse_common_args() {
    YCP_PIPE_BUILD_TYPE="Release"
    YCP_PIPE_OUT="${YCP_ABI_ROOT}/build/dist"
    YCP_PIPE_JOBS=""
    YCP_PIPE_RUN_TESTS=1
    YCP_PIPE_CLEAN=0
    while [ $# -gt 0 ]; do
        case "$1" in
            --build-type) YCP_PIPE_BUILD_TYPE="${2:?--build-type 需要参数}"; shift 2 ;;
            --out)        YCP_PIPE_OUT="${2:?--out 需要参数}"; shift 2 ;;
            --jobs)       YCP_PIPE_JOBS="${2:?--jobs 需要参数}"; shift 2 ;;
            --skip-tests) YCP_PIPE_RUN_TESTS=0; shift ;;
            --clean)      YCP_PIPE_CLEAN=1; shift ;;
            -h|--help)    sed -n '2,/^set -euo/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; exit 0 ;;
            *) die "未知选项: $1（--help 查看用法）" ;;
        esac
    done
    case "$(printf '%s' "${YCP_PIPE_BUILD_TYPE}" | tr '[:upper:]' '[:lower:]')" in
        release) YCP_PIPE_BUILD_TYPE="Release" ;;
        debug)   YCP_PIPE_BUILD_TYPE="Debug" ;;
        *) die "--build-type 只能是 Release/Debug（大小写不敏感）" ;;
    esac
    [ -n "${YCP_PIPE_JOBS}" ] || YCP_PIPE_JOBS="$(cpu_count)"
    YCP_PIPE_NATIVE_TARGET="$(host_target)"
    # 原生目标才构建并运行测试；交叉目标只出库
    YCP_PIPE_BUILD_TESTS=OFF
    [ "${YCP_TARGET}" != "${YCP_PIPE_NATIVE_TARGET}" ] || YCP_PIPE_BUILD_TESTS=ON
    YCP_PIPE_BUILD_DIR="${YCP_ABI_ROOT}/build/yc-${YCP_TARGET}"
    YCP_PIPE_PKG="yc_common-${YCP_VERSION}-${YCP_TARGET}"
    YCP_PIPE_STAGE="${YCP_PIPE_OUT}/stage/${YCP_TARGET}"
    YCP_PIPE_PKG_DIR="${YCP_PIPE_STAGE}/${YCP_PIPE_PKG}"
    YCP_PIPE_LIB=""
}

ycp_stage_prepare() {
    log "========== ${YCP_TARGET}（${YCP_PIPE_BUILD_TYPE}）=========="
    need_cmd cmake "构建"
    need_cmd python3 "生成 manifest 与归档"
    ycp_prepare
    [ "${YCP_PIPE_CLEAN}" -eq 0 ] || rm -rf "${YCP_PIPE_BUILD_DIR}"
    mkdir -p "${YCP_PIPE_BUILD_DIR}"
}

ycp_cmake_common_args() {
    # 共享库 + 静态库都出；示例不出；告警即错误（同时作用于 core 模块）
    printf '%s\n' \
        "-DYC_BUILD_SHARED=ON" "-DYC_BUILD_STATIC=ON" \
        "-DYC_BUILD_TESTS=${YCP_PIPE_BUILD_TESTS}" \
        "-DYC_BUILD_EXAMPLES=OFF" "-DYC_INSTALL=ON" "-DYC_WERROR=ON" \
        "-DYC_VERSION_OVERRIDE=${YCP_VERSION}"
}

ycp_stage_configure() {
    local common
    common="$(ycp_cmake_common_args)"
    # shellcheck disable=SC2086
    cmake -S "${YCP_ABI_ROOT}" -B "${YCP_PIPE_BUILD_DIR}" \
          -DCMAKE_BUILD_TYPE="${YCP_PIPE_BUILD_TYPE}" ${common} \
          ${YCP_CMAKE_EXTRA[@]+"${YCP_CMAKE_EXTRA[@]}"} \
          > "${YCP_PIPE_BUILD_DIR}.configure.log" 2>&1 ||
        { tail -20 "${YCP_PIPE_BUILD_DIR}.configure.log" >&2; die "配置失败，完整日志: ${YCP_PIPE_BUILD_DIR}.configure.log"; }
}

ycp_stage_build() {
    log "编译中（${YCP_PIPE_JOBS} 并行，日志: ${YCP_PIPE_BUILD_DIR}.build.log）"
    cmake --build "${YCP_PIPE_BUILD_DIR}" -j"${YCP_PIPE_JOBS}" \
          > "${YCP_PIPE_BUILD_DIR}.build.log" 2>&1 ||
        { grep -E "error|Error" "${YCP_PIPE_BUILD_DIR}.build.log" | head -20 >&2; die "编译失败，完整日志: ${YCP_PIPE_BUILD_DIR}.build.log"; }
}

ycp_stage_test() {
    [ "${YCP_PIPE_RUN_TESTS}" -eq 1 ] || return 0
    if [ "${YCP_TARGET}" = "${YCP_PIPE_NATIVE_TARGET}" ]; then
        log "运行测试（ctest）"
        ctest --test-dir "${YCP_PIPE_BUILD_DIR}" --output-on-failure > "${YCP_PIPE_BUILD_DIR}.test.log" 2>&1 ||
            { tail -30 "${YCP_PIPE_BUILD_DIR}.test.log" >&2; die "测试失败，完整日志: ${YCP_PIPE_BUILD_DIR}.test.log"; }
        grep -E "tests passed|tests failed" "${YCP_PIPE_BUILD_DIR}.test.log" | tail -1
    else
        warn "目标 ${YCP_TARGET} 为交叉编译，测试需在对应平台原生环境执行"
    fi
}

ycp_stage_verify() {
    YCP_PIPE_LIB="${YCP_PIPE_BUILD_DIR}/$(ycp_lib_path)"
    [ -f "${YCP_PIPE_LIB}" ] || die "未找到动态库: ${YCP_PIPE_LIB}"
    ycp_check_exports "${YCP_PIPE_LIB}"
}

ycp_stage_install() {
    rm -rf "${YCP_PIPE_STAGE}"; mkdir -p "${YCP_PIPE_STAGE}"
    cmake --install "${YCP_PIPE_BUILD_DIR}" --prefix "${YCP_PIPE_PKG_DIR}" > /dev/null
}

ycp_stage_post_install() {
    ycp_finalize_symbols "${YCP_PIPE_PKG_DIR}"
    if declare -F ycp_post_install >/dev/null 2>&1; then
        ycp_post_install "${YCP_PIPE_PKG_DIR}" "${YCP_PIPE_LIB}"
    fi
}

# 剥离交付库的调试符号并归档到 <out>/symbols/<版本>/<目标>/（符号不进交付包）。
# 须在 install 之后、package 之前执行。
ycp_finalize_symbols() {
    local pkg_dir="$1" lib real sym_dir
    sym_dir="${YCP_PIPE_OUT}/symbols/${YCP_VERSION}/${YCP_TARGET}"
    rm -rf "${sym_dir}"; mkdir -p "${sym_dir}"
    if [ "${YCP_IS_WINDOWS}" = 1 ]; then
        lib="${pkg_dir}/bin/yc_common.dll"
        [ -f "${lib}" ] || die "安装目录缺少动态库: ${lib}"
        "${YCP_MINGW_PREFIX}-objcopy" --only-keep-debug "${lib}" "${sym_dir}/yc_common.dll.debug"
        "${YCP_MINGW_PREFIX}-strip" --strip-unneeded "${lib}"
        ycp_check_exports "${lib}"
        log "已剥离调试符号并归档: symbols/${YCP_VERSION}/${YCP_TARGET}/yc_common.dll.debug"
        return 0
    fi
    lib="${pkg_dir}/lib/$(ycp_lib_path)"
    [ -f "${lib}" ] || die "安装目录缺少动态库: ${lib}"
    if [ "$(host_os)" = mac ] && [ -z "${YCP_ELF_NM:-}" ]; then
        need_cmd dsymutil "分离调试符号（Xcode Command Line Tools）"
        real="$(real_path "${lib}")"
        dsymutil "${real}" -o "${sym_dir}/libyc_common.dylib.dSYM" > /dev/null
        strip -S -x "${real}"
        # Mach-O（arm64 必需）修改后需重新签名
        codesign --force --sign - "${real}" > /dev/null
        ycp_check_exports "${lib}"
        log "已剥离调试符号并归档: symbols/${YCP_VERSION}/${YCP_TARGET}/libyc_common.dylib.dSYM"
    else
        real="$(real_path "${lib}")"
        objcopy --only-keep-debug "${real}" "${sym_dir}/libyc_common.so.debug"
        strip --strip-unneeded "${real}"
        ycp_check_exports "${lib}"
        log "已剥离调试符号并归档: symbols/${YCP_VERSION}/${YCP_TARGET}/libyc_common.so.debug"
    fi
}

ycp_write_manifest() {
    local dir="$1" commit dirty
    commit="$(git -C "${YCP_REPO_ROOT}" rev-parse --short HEAD 2>/dev/null || echo unknown)"
    dirty=false
    [ -z "$(git -C "${YCP_REPO_ROOT}" status --porcelain -- "${YCP_ABI_ROOT}" 2>/dev/null)" ] || dirty=true
    python3 - "${dir}" "${YCP_VERSION}" "${YCP_ABI_VERSION}" "${YCP_TARGET}" "${YCP_PIPE_BUILD_TYPE}" "${commit}" "${dirty}" <<'PY'
import datetime, hashlib, json, os, sys
root, version, abi, target, build_type, commit, dirty = sys.argv[1:8]
def digest(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()
files = {}
for d, _, fs in os.walk(root):
    for f in fs:
        if f == "manifest.json" and os.path.abspath(d) == os.path.abspath(root):
            continue
        rel = os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/")
        files[rel] = digest(os.path.join(d, f))
json.dump({
    "name": "yc_common", "version": version, "abi_version": abi, "target": target,
    "build_type": build_type, "source_commit": commit,
    "source_has_uncommitted_changes": dirty == "true",
    "built_at_utc": datetime.datetime.utcnow().strftime("%Y-%m-%dT%H:%M:%SZ"),
    "files": dict(sorted(files.items())),
}, open(os.path.join(root, "manifest.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=2)
PY
}

ycp_stage_package() {
    ycp_write_manifest "${YCP_PIPE_PKG_DIR}"
    mkdir -p "${YCP_PIPE_OUT}"
    local archive
    if [ "${YCP_IS_WINDOWS}" = 1 ] || [ "${YCP_PKG_ZIP:-0}" = 1 ]; then
        archive="${YCP_PIPE_OUT}/${YCP_PIPE_PKG}.zip"; rm -f "${archive}"
        ycp_make_zip "${YCP_PIPE_STAGE}" "${YCP_PIPE_PKG}" "${archive}"
    else
        archive="${YCP_PIPE_OUT}/${YCP_PIPE_PKG}.tar.gz"; rm -f "${archive}"
        ycp_make_tar "${YCP_PIPE_STAGE}" "${YCP_PIPE_PKG}" "${archive}"
    fi
    log "已生成 ${archive}（$(du -h "${archive}" | cut -f1)）"
}

ycp_run_pipeline() {
    [ -n "${YCP_TARGET:-}" ] || die "平台脚本必须设置 YCP_TARGET"
    ycp_parse_common_args "$@"
    for _stage in prepare configure build test verify install post_install package; do
        log "---- stage: ${_stage} ----"
        "ycp_stage_${_stage}"
    done
}

ycp_build_main() { ycp_run_pipeline "$@"; }

# ------------------------------------------------------------------ 平台共享实现

# macOS 两个架构只差架构名；x64 在 arm64 主机上经 Rosetta 做加载自检。
#   ycp_build_mac <目标名后缀> <CMAKE_OSX_ARCHITECTURES>
ycp_build_mac() {
    local name="$1" arch="$2"; shift 2
    YCP_TAG="mac-${name}"
    YCP_TARGET="mac-${name}"
    YCP_IS_WINDOWS=0
    YCP_CMAKE_EXTRA=()

    ycp_prepare() {
        [ "$(host_os)" = mac ] || skip "mac-${name} 只能在 macOS 上构建"
        YCP_CMAKE_EXTRA+=("-DCMAKE_OSX_ARCHITECTURES=${arch}" "-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0")
    }
    ycp_lib_path() { echo "libyc_common.dylib"; }
    ycp_post_install() {
        local pkg_dir="$1" non_system arch_out
        local lib="${pkg_dir}/lib/libyc_common.dylib"
        non_system="$(otool -L "${lib}" | awk '/^\t/ {print $1}' |
            grep -v '^/usr/lib/libc++\|^/usr/lib/libSystem\|^@rpath/libyc_common' || true)"
        [ -z "${non_system}" ] || die "依赖闭包含非系统库: ${non_system}"
        log "依赖闭包只含 libc++ / libSystem"
        arch_out="$(lipo -archs "${lib}")"
        [ "${arch_out}" = "${arch}" ] || die "架构不符: 期望 ${arch}，实际 ${arch_out}"
        ycp_selfcheck_load "${lib}" "${arch}"
    }
    ycp_build_main "$@"
}

# 原生架构直接用 ctypes 加载一次交付库，确认版本串；x64 库在 arm64 主机上用 Rosetta 的 x86_64 Python。
ycp_selfcheck_load() {
    local lib="$1" arch="$2" runner
    case "${arch}:$(uname -m)" in
        arm64:arm64|x86_64:x86_64) runner=(python3) ;;
        x86_64:arm64) runner=(arch -x86_64 /usr/bin/python3) ;;
        *) warn "无 ${arch} 架构的 Python，跳过加载自检"; return 0 ;;
    esac
    # 失败时由 python 断言报错并以非零退出，set -e 终止流水线
    "${runner[@]}" - "${lib}" "${YCP_VERSION}" "${YCP_ABI_VERSION}" <<'PY'
import ctypes, sys
lib = ctypes.CDLL(sys.argv[1])
lib.yc_version_string.restype = ctypes.c_char_p
lib.yc_abi_version.restype = ctypes.c_uint32
s = lib.yc_version_string().decode()
want = "yc_common " + sys.argv[2]
abi = (lib.yc_abi_version() >> 16, lib.yc_abi_version() & 0xFFFF)
assert s == want + " (abi " + sys.argv[3] + ")", "版本串不符: " + s
assert ".".join(map(str, abi)) == sys.argv[3], "ABI 版本不符: %s" % (abi,)
print("加载自检: " + s)
PY
    log "加载自检通过（ctypes, ${arch}）"
}

# Windows 两个架构统一实现；薄壳只传 x64 / ia32。
ycp_build_win() {
    local arch="$1"; shift
    YCP_TAG="win-${arch}"
    YCP_TARGET="win-${arch}"
    YCP_IS_WINDOWS=1
    YCP_CMAKE_EXTRA=()
    case "${arch}" in
        x64)  YCP_MINGW_PREFIX=x86_64-w64-mingw32 ;;
        ia32) YCP_MINGW_PREFIX=i686-w64-mingw32 ;;
        *) die "不支持的 Windows 架构: ${arch}" ;;
    esac

    ycp_prepare() {
        need_cmd "${YCP_MINGW_PREFIX}-g++" "安装 mingw-w64（macOS：brew install mingw-w64）"
        YCP_CMAKE_EXTRA+=("-DCMAKE_TOOLCHAIN_FILE=${YCP_SCRIPT_DIR}/mingw-${arch}.toolchain.cmake")
    }
    ycp_lib_path() { echo "yc_common.dll"; }
    ycp_post_install() {
        local lib="$1/bin/yc_common.dll" dlls
        dlls="$("${YCP_MINGW_PREFIX}-objdump" -p "${lib}" | awk '/DLL Name:/ {print tolower($3)}' | sort -u |
               grep -vE '^(kernel32|user32|advapi32|ws2_32|crypt32|msvcrt|ntdll|shell32|ole32|bcrypt|iphlpapi|secur32|ucrtbase|api-ms-win-.*)\.dll$' || true)"
        [ -z "${dlls}" ] || die "DLL 依赖了非系统库: ${dlls}"
        log "DLL 只依赖系统库"
    }
    ycp_build_main "$@"
}
