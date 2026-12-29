#!/usr/bin/env bash
# build_win_ia32.sh —— yc_common Windows 32 位（mingw-w64 交叉编译）入口。
# 实现见 common.sh 的 ycp_build_win；产物 yc_common-<版本>-win-ia32.zip。
# 单独使用：bash scripts/build_package/build_win_ia32.sh [选项]
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=common.sh
source "${SCRIPT_DIR}/common.sh"

ycp_build_win ia32 "$@"
