#!/usr/bin/env bash
# build-media-wasm.sh —— L1 独立媒体 wasm 模块构建（DEV-25 基座 / DEV-26 扩面）
#
# 口径（plan/05 §4.4）：按域自包含单文件（core/src/modules/media/*/*_l1.cpp），
# 指针式 C 接口、无第三方依赖、STANDALONE_WASM（无 JS 胶水，内存布局由 TS 加载器管理）。
# 产物：frontend/apps/web/public/wasm/l1/box_media_<domain>.wasm（运行期懒加载，不进入口）
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$ROOT/core"
OUT_DIR="$ROOT/frontend/apps/web/public/wasm/l1"

if ! command -v em++ >/dev/null 2>&1; then
  if [ -f "$ROOT/emsdk/emsdk_env.sh" ]; then
    # shellcheck disable=SC1091
    source "$ROOT/emsdk/emsdk_env.sh"
  fi
fi
if ! command -v em++ >/dev/null 2>&1; then
  echo "未找到 em++：请先安装 emsdk（emsdk/）" >&2
  exit 1
fi

mkdir -p "$OUT_DIR"

build_domain() {
  local domain="$1" src="$2" exports="$3"
  local out="$OUT_DIR/box_media_${domain}.wasm"
  em++ -O3 -std=c++17 -Wall -Wextra \
    -I"$CORE/src" \
    "$src" \
    -s STANDALONE_WASM=1 \
    -s ALLOW_MEMORY_GROWTH=1 \
    --no-entry \
    -s "EXPORTED_FUNCTIONS=$exports" \
    -o "$out"
  echo "OK $out ($(wc -c <"$out") bytes)"
}

# 音频域：PCM 纯函数（resample / gain / fades / peaks）
build_domain audio "$CORE/src/modules/media/audio/audio_l1.cpp" \
  "_box_media_audio_version,_box_media_audio_resample,_box_media_audio_gain,_box_media_audio_fades,_box_media_audio_peaks"

# 图片域：滤镜像素链 + 锐化（模糊走 CSS，不在 L1）
build_domain image "$CORE/src/modules/media/image/image_l1.cpp" \
  "_box_media_image_version,_box_media_image_filter,_box_media_image_sharpen"

# 体积门禁（plan/05 §4.4：L1 单域 ≤1MB）
for f in "$OUT_DIR"/*.wasm; do
  size=$(wc -c <"$f")
  if [ "$size" -gt 1048576 ]; then
    echo "体积门禁失败：$f = $size bytes > 1MB" >&2
    exit 1
  fi
done
echo "L1 体积门禁通过（单域 ≤1MB）"
