#!/usr/bin/env bash
# build_win_x64.sh —— yc_common Windows x64（mingw-w64 交叉编译）入口。
#
# 两个 Windows 架构的构建逻辑完全一致，统一由 common.sh 的 ycp_build_win 提供；
# 本文件只保留 build_all.sh 按目标名查找脚本所需的命名与架构参数。
# 产物：build/dist/yc_common-<版本>-win-x64.zip（bin/yc_common.dll、lib/yc_common.dll.a、
# lib/yc_common_static.a、lib/yc_common.def、include、lib/cmake）。
#
# 单独使用：bash scripts/build_package/build_win_x64.sh [选项]
# 选项：--build-type <Release|Debug> --out <目录> --jobs <N> --skip-tests --clean
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

ycp_build_win x64 "$@"
