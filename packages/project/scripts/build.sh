#!/usr/bin/env bash
# 百宝箱核心：配置 + 构建 + 单测 + 冒烟
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build"
JOBS="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"

cmake -S "$ROOT/core" -B "$BUILD" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$BUILD" -j"$JOBS"
ctest --test-dir "$BUILD" --output-on-failure

echo "---- box_smoke ----"
"$BUILD/box_smoke"
