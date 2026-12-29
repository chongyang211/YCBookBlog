#!/usr/bin/env bash
# build_mac_x64.sh —— yc_common macOS Intel（x86_64）交付构建。
#
# 产物：build/dist/yc_common-<版本>-mac-x64.tar.gz（布局同 mac-arm64）。
# 交叉编译：在 arm64 主机上不运行测试；加载自检经 Rosetta 的 x86_64 Python 执行。
#
# 单独使用：bash scripts/build_package/build_mac_x64.sh [选项]
# 或经 build_all.sh mac-x64 / host / all 调用。
# 选项：--build-type <Release|Debug> --out <目录> --jobs <N> --skip-tests --clean
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

ycp_build_mac x64 x86_64 "$@"
