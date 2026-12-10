#!/usr/bin/env bash
# mindmap-skill 打包脚本：按 WorkBuddy 开放平台要求压缩「技能目录本身」，
# zip 内顶层为 mindmap-skill/SKILL.md；自动排除开发期产物。
set -euo pipefail
SKILL_DIR="$(cd "$(dirname "$0")" && pwd)"
PARENT="$(dirname "$SKILL_DIR")"
NAME="$(basename "$SKILL_DIR")"
OUT="$SKILL_DIR/$NAME.zip"

# 校验顶层结构（发布前硬门槛）
[ -f "$SKILL_DIR/SKILL.md" ] || { echo "错误：顶层缺少 SKILL.md"; exit 1; }

rm -f "$OUT"
cd "$PARENT"
zip -rq "$OUT" "$NAME" \
  -x "*/__pycache__/*" "*.pyc" "*.DS_Store" "*/tests/*" "*/.git/*"

echo "已生成 ${OUT}："
unzip -l "$OUT" | sed -n '1,4p;$p'
echo "顶层文件预览："
unzip -l "$OUT" | awk '{print $4}' | grep -E "^${NAME}/[^/]+/?$" || true
