#!/usr/bin/env bash
# build-wasm.sh —— 编译 C++ 核心为 wasm，产出 web 应用所需的胶水与二进制
#
# 产物：
#   frontend/apps/web/src/wasm/box_core.js      ESM 工厂（MODULARIZE + EXPORT_ES6，默认导出）
#   frontend/apps/web/public/wasm/box_core.wasm wasm 本体（运行期经 BASE_URL+'wasm/' 加载）
#
# 产物不入库（.gitignore 已排除）；删掉重跑即可重建。
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)" # 项目根 packages/project/
CORE="$ROOT/core"
WEB="$ROOT/frontend/apps/web"
OUT_JS="$WEB/src/wasm/box_core.js"
OUT_WASM_DIR="$WEB/public/wasm"

# 1) 定位 emcc：优先已激活环境，其次回退本仓库的 emsdk 安装
if ! command -v emcc >/dev/null 2>&1; then
  if [ -f "$ROOT/emsdk/emsdk_env.sh" ]; then
    # shellcheck disable=SC1091
    source "$ROOT/emsdk/emsdk_env.sh"
  fi
fi
if ! command -v emcc >/dev/null 2>&1; then
  EMCC="$ROOT/emsdk/upstream/emscripten/emcc"
  if [ ! -x "$EMCC" ]; then
    echo "未找到 emcc：请先安装 emsdk（emsdk/）或在系统上自行安装 emscripten" >&2
    exit 1
  fi
  export PATH="$(dirname "$EMCC"):$PATH"
fi

# 1.5) yc_common 的 wasm 静态库：先走 common_abi 的出包脚本（含导出符号校验与链接自检），
# 再以安装布局（include/ + lib/libyc_common_static.a）参与链接。产物在 project/build/yc-wasm-dist。
YC_ABI="${YC_COMMON_DIR:-$ROOT/../common_abi}"
YC_WASM_DIST="$ROOT/build/yc-wasm-dist"
if [ ! -f "$YC_ABI/scripts/build_package/build_wasm.sh" ]; then
  echo "未找到 yc_common：$YC_ABI（可用 YC_COMMON_DIR 指定 packages/common_abi）" >&2
  exit 1
fi
mkdir -p "$YC_WASM_DIST"
bash "$YC_ABI/scripts/build_package/build_wasm.sh" --out "$YC_WASM_DIST" > "$YC_WASM_DIST/build.log" 2>&1 || {
  tail -20 "$YC_WASM_DIST/build.log" >&2
  echo "yc_common wasm 构建失败，完整日志：$YC_WASM_DIST/build.log" >&2
  exit 1
}
YC_PKG_DIR="$(ls -d "$YC_WASM_DIST"/stage/wasm/yc_common-*-wasm | tail -1)"
if [ ! -f "$YC_PKG_DIR/lib/libyc_common_static.a" ]; then
  echo "yc_common wasm 产物不完整：$YC_PKG_DIR" >&2
  exit 1
fi
echo "yc_common(wasm): $YC_PKG_DIR"

# 2) 收集核心源码（ABI + 支撑层 + 全部模块 + 第三方库，注册宏随静态初始化进注册表）
# nlohmann/json、toml++ 是纯头文件；pugixml 与 yaml-cpp 有编译单元
# *_l1.cpp 是 L1 独立 wasm 模块源码（DEV-25），由 build-media-wasm.sh 单独编译，不进主 wasm
SOURCES=$(find "$CORE/src" -name '*.cpp' ! -name '*_l1.cpp' | sort)
SOURCES="$SOURCES $CORE/third_party/qrcodegen/qrcodegen.cpp $CORE/third_party/pugixml/pugixml.cpp"
SOURCES="$SOURCES $(find "$CORE/third_party/yaml-cpp/src" -maxdepth 1 -name '*.cpp' | sort)"

# 3) 编译
mkdir -p "$WEB/src/wasm" "$OUT_WASM_DIR"
# em++ 而非 emcc：核心是 C++，需链接 libc++abi
# -fexceptions：nlohmann parse_error 与 qrcodegen data_too_long 依赖异常传播
# shellcheck disable=SC2086
em++ -O3 -std=c++17 -Wall -fexceptions \
  -I"$CORE" -I"$CORE/include" -I"$CORE/src" -I"$CORE/third_party/yaml-cpp" -I"$YC_PKG_DIR/include" $SOURCES \
  "$YC_PKG_DIR/lib/libyc_common_static.a" \
  -s MODULARIZE=1 \
  -s EXPORT_ES6=1 \
  -s EXPORT_NAME=BoxCore \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s ENVIRONMENT=web \
  -s EXPORTED_FUNCTIONS=_box_abi_version,_box_runtime_create,_box_runtime_destroy,_box_last_error,_box_free,_box_list_modules,_box_invoke,_box_game_create,_box_game_step,_box_game_snapshot,_box_game_restore,_box_game_destroy,_box_task_start,_box_task_poll,_box_task_result,_box_task_destroy \
  -s EXPORTED_RUNTIME_METHODS=UTF8ToString,stringToNewUTF8 \
  -o "$OUT_JS"

# 4) 分离的 wasm 搬进 public/wasm（dev 与 build 都从同一路径取）
if [ -f "$WEB/src/wasm/box_core.wasm" ]; then
  mv "$WEB/src/wasm/box_core.wasm" "$OUT_WASM_DIR/box_core.wasm"
fi

echo "OK"
ls -lh "$OUT_JS" "$OUT_WASM_DIR/box_core.wasm"
