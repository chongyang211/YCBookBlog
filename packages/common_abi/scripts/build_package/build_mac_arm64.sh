#!/usr/bin/env bash
# build_mac_arm64.sh —— yc_common macOS Apple Silicon（arm64）交付构建。
#
# 产物：build/dist/yc_common-<版本>-mac-arm64.tar.gz
#   include/yc/*.h *.hpp、lib/libyc_common.dylib（+ 版本软链）、lib/libyc_common_static.a、
#   lib/cmake/YcCommon/、share/yc_common/{README,CHANGELOG,bindings}、manifest.json
# 收尾：otool -L 闭包只允许 libc++ / libSystem；ctypes 加载自检 yc_version_string()。
#
# 单独使用：bash scripts/build_package/build_mac_arm64.sh [选项]
# 或经 build_all.sh mac-arm64 / host / all 调用。
# 选项：--build-type <Release|Debug> --out <目录> --jobs <N> --skip-tests --clean
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

ycp_build_mac arm64 arm64 "$@"
