#!/usr/bin/env bash
# pack_sdk.sh —— 把各单平台包聚合为统一 SDK 包 yc_common-sdk-<版本>.zip。
#
# 布局：
#   include/                      公共头（各平台包必须逐字节一致，门禁校验）
#   lib/<target>/                 每个目标一份自洽的 CMake 前缀（include/ lib/ [bin/]），CMAKE_PREFIX_PATH 直接指向即可
#   share/yc_common/              README / CHANGELOG / bindings/typescript/yc_common.ts
#   README.md  SHA256SUMS  manifest.json
#
# 门禁：公共头一致性 → manifest 与目录双向核对 → 交付库二进制路径脱敏扫描 →
#       find_package 冒烟构建 examples/c（主机原生目标在本次范围内时执行）。
#
# 用法：
#   bash scripts/build_package/pack_sdk.sh [选项]
# 选项：
#   --out <目录>        输出目录（默认 packages/common_abi/build/dist）
#   --targets <t,t,..>  参与聚合的目标，默认 mac-arm64 mac-x64 win-x64 win-ia32（android / wasm 为独立形态，不聚合）
#   --reuse-stage       跳过构建，直接复用 <out>/stage/<target>/ 下的既有平台包
#   --skip-tests --clean --jobs <N>   转发给平台构建脚本
#   -h, --help          显示本说明
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

usage() { sed -n '2,/^set -euo/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; }

DEFAULT_TARGETS="mac-arm64 mac-x64 win-x64 win-ia32"
OUT_DIR=""
TARGETS=""
REUSE_STAGE=0
FORWARD=()

while [ $# -gt 0 ]; do
    case "$1" in
        --out)         OUT_DIR="${2:?--out 需要参数}"; shift 2 ;;
        --targets)     TARGETS="${2:?--targets 需要参数}"; shift 2 ;;
        --reuse-stage) REUSE_STAGE=1; shift ;;
        --skip-tests)  FORWARD+=(--skip-tests); shift ;;
        --clean)       FORWARD+=(--clean); shift ;;
        --jobs)        FORWARD+=(--jobs "${2:?--jobs 需要参数}"); shift 2 ;;
        -h|--help)     usage; exit 0 ;;
        *) die "未知选项: $1" ;;
    esac
done

YCP_TAG="sdk"
YCP_TARGET="sdk"   # ycp_write_manifest 记录 target 字段用；下方再补 targets 列表
OUT_DIR="${OUT_DIR:-${YCP_ABI_ROOT}/build/dist}"
TARGETS="${TARGETS//,/ }"
TARGETS="${TARGETS:-${DEFAULT_TARGETS}}"

# ------------------------------------------------------------------ 1. 平台构建（或复用）

pkg_of() { printf '%s/stage/%s/yc_common-%s-%s' "${OUT_DIR}" "$1" "${YCP_VERSION}" "$1"; }

if [ "${REUSE_STAGE}" -eq 0 ]; then
    log "构建平台包: ${TARGETS}"
    for t in ${TARGETS}; do
        script="${SCRIPT_DIR}/build_${t//-/_}.sh"
        [ -f "${script}" ] || die "当前主机无该目标的构建脚本: ${script##*/}"
        log "---- ${t} ----"
        bash "${script}" --out "${OUT_DIR}" ${FORWARD[@]+"${FORWARD[@]}"}
    done
else
    warn "--reuse-stage: 跳过构建，直接复用既有平台包（注意确认其与当前源码一致）"
fi

# ------------------------------------------------------------------ 2. 聚合

SDK_NAME="yc_common-sdk-${YCP_VERSION}"
ASSEMBLE="${OUT_DIR}/sdk"
PKG_DIR="${ASSEMBLE}/${SDK_NAME}"
rm -rf "${ASSEMBLE}"
mkdir -p "${PKG_DIR}"

first_pkg_dir=""
for t in ${TARGETS}; do
    pkg_dir="$(pkg_of "${t}")"
    [ -d "${pkg_dir}" ] || die "缺少平台包: ${pkg_dir}（先构建，或去掉 --reuse-stage）"
    [ -f "${pkg_dir}/manifest.json" ] || die "平台包缺 manifest.json: ${pkg_dir}"

    # lib/<target>/ 保持平台包 lib/ 与 bin/ 的原始布局，并把公共头随迁一份：
    # install(EXPORT) 的 INTERFACE_INCLUDE_DIRECTORIES 指向 ${_IMPORT_PREFIX}/include，缺它 find_package 会失败。
    mkdir -p "${PKG_DIR}/lib/${t}"
    cp -R "${pkg_dir}/lib" "${PKG_DIR}/lib/${t}/lib"
    cp -R "${pkg_dir}/include" "${PKG_DIR}/lib/${t}/include"
    if [ -d "${pkg_dir}/bin" ]; then
        cp -R "${pkg_dir}/bin" "${PKG_DIR}/lib/${t}/bin"
    fi

    # 公共头：首目标拷入根目录，其余目标逐字节比对（一致性门禁）
    if [ -z "${first_pkg_dir}" ]; then
        first_pkg_dir="${pkg_dir}"
        cp -R "${pkg_dir}/include" "${PKG_DIR}/include"
        if [ -d "${pkg_dir}/share" ]; then cp -R "${pkg_dir}/share" "${PKG_DIR}/share"; fi
    else
        diff -r "${first_pkg_dir}/include" "${pkg_dir}/include" >/dev/null 2>&1 || \
            die "各平台包公共头不一致: include（目标 ${t} 与首个目标不符）"
    fi
    log "已聚合 ${t}"
done
log "公共头一致性门禁通过"

# ------------------------------------------------------------------ 3. README / SHA256SUMS / manifest

sed -e "s/__VERSION__/${YCP_VERSION}/g" \
    -e "s/__ABI_VERSION__/${YCP_ABI_VERSION}/g" \
    -e "s/__BUILD_DATE__/$(date -u +%Y-%m-%d)/" \
    -e "s/__TARGETS__/${TARGETS}/g" \
    "${SCRIPT_DIR}/sdk_README.md" > "${PKG_DIR}/README.md"
find "${PKG_DIR}" -name "__pycache__" -type d -prune -exec rm -rf {} + 2>/dev/null || true

ycp_write_manifest "${PKG_DIR}"   # 文件清单 + 每个文件的 sha256
python3 - "${PKG_DIR}" "${TARGETS}" <<'PY'
import json, os, sys
root, targets = sys.argv[1], sys.argv[2].split()
m = json.load(open(os.path.join(root, "manifest.json")))
m["name"] = "yc_common_sdk"; m["target"] = "multi"; m["targets"] = targets
json.dump(m, open(os.path.join(root, "manifest.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=2)
PY

# manifest 与目录双向核对：多记与多出都拒绝出包
if ! python3 - "${PKG_DIR}" <<'PY'
import json, os, sys
root = sys.argv[1]
listed = set(json.load(open(os.path.join(root, "manifest.json")))["files"])
actual = {os.path.relpath(os.path.join(d, f), root) for d, _, fs in os.walk(root) for f in fs if f != "manifest.json"}
for f in sorted(listed - actual):
    sys.stderr.write("manifest 多记（目录已无）: %s\n" % f)
for f in sorted(actual - listed):
    sys.stderr.write("目录多出（manifest 未记）: %s\n" % f)
sys.exit(1 if (listed - actual) or (actual - listed) else 0)
PY
then
    die "manifest 与目录不一致，拒绝出包"
fi
( cd "${PKG_DIR}" && python3 -c 'import json;[print(v+"  "+k) for k,v in sorted(json.load(open("manifest.json"))["files"].items())]' > SHA256SUMS )
log "manifest 与目录一致，SHA256SUMS 已生成"

# ------------------------------------------------------------------ 4. 二进制路径脱敏扫描
# 交付库内出现构建机绝对路径即拒绝出包（构建侧由 -ffile-prefix-map 重映射）。
leaked="$(find "${PKG_DIR}" -type f \( -name '*.dylib' -o -name '*.so' -o -name '*.dll' -o -name '*.a' \) -exec strings -a {} \; 2>/dev/null |
          grep -E '/Users/|/home/[a-z]|/opt/homebrew/Cellar' | grep -v 'mingw-w64' | sort -u | head -5 || true)"
if [ -n "${leaked}" ]; then
    printf '%s\n' "${leaked}" | sed 's/^/    /' >&2
    die "交付库泄漏构建机绝对路径，拒绝出包"
fi
log "二进制路径扫描通过"

# ------------------------------------------------------------------ 5. find_package 构建冒烟门禁
# 以 examples/c 在统一包（解压后形态）上验证 CMake 接入；只对主机原生目标执行。
smoke_target="$(host_target 2>/dev/null || true)"
if [ -z "${smoke_target}" ] || ! printf '%s\n' ${TARGETS} | grep -qx "${smoke_target}"; then
    log "主机原生目标不在本次打包范围（${TARGETS}），跳过 find_package 构建冒烟"
else
    need_cmd cmake "find_package 构建冒烟"
    smoke_dir="$(mktemp -d "${TMPDIR:-/tmp}/yc_find_smoke.XXXXXX")"
    cp "${YCP_ABI_ROOT}/examples/c/quickstart.c" "${smoke_dir}/"
    cat > "${smoke_dir}/CMakeLists.txt" <<'CM'
cmake_minimum_required(VERSION 3.16)
project(yc_smoke C)
find_package(YcCommon 1 REQUIRED)
add_executable(yc_smoke quickstart.c)
target_link_libraries(yc_smoke PRIVATE YcCommon::yc_common)
set_target_properties(yc_smoke PROPERTIES C_STANDARD 11)
CM
    if cmake -S "${smoke_dir}" -B "${smoke_dir}/build" -DCMAKE_PREFIX_PATH="${PKG_DIR}/lib/${smoke_target}" \
             -DCMAKE_BUILD_TYPE=Release > "${smoke_dir}/cmake.log" 2>&1 \
       && cmake --build "${smoke_dir}/build" >> "${smoke_dir}/cmake.log" 2>&1; then
        log "find_package 构建冒烟通过（目标 ${smoke_target}，CMAKE_PREFIX_PATH=<sdk>/lib/${smoke_target}）"
    else
        tail -20 "${smoke_dir}/cmake.log" >&2
        die "find_package 构建冒烟失败，构建日志: ${smoke_dir}/cmake.log"
    fi
    rm -rf "${smoke_dir}"
fi

# ------------------------------------------------------------------ 6. 压缩与校验和

archive="${OUT_DIR}/${SDK_NAME}.zip"
rm -f "${archive}"
ycp_make_zip "${ASSEMBLE}" "${SDK_NAME}" "${archive}"
( cd "${OUT_DIR}" && sha256_of "${SDK_NAME}.zip" > "${SDK_NAME}.zip.sha256" )

n_files="$(find "${PKG_DIR}" -type f | wc -l | tr -d ' ')"
log "统一 SDK 包已生成: ${archive}（${n_files} 个文件，$(du -h "${archive}" | cut -f1)）"
log "校验和: ${archive}.sha256"
