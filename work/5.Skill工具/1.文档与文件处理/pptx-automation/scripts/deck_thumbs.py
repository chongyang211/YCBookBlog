#!/usr/bin/env python3
"""deck_thumbs：逐页缩略图 + 拼贴网格（挑版式 / 视觉 QA 用）。

用法：
    python3 deck_thumbs.py deck.pptx [--prefix mydeck] [--dpi 120] [--cols 4]

--prefix 务必按文稿命名：同目录多份文稿用默认值会互相覆盖网格。
依赖 soffice / pdftoppm（见 deck_convert），缺 Pillow 时退化为仅逐页图。
"""
import argparse
import os
import subprocess
import sys

# 技能包内不落 __pycache__（发布前自检会把它判为测试残留）
sys.dont_write_bytecode = True

from PIL import Image, ImageDraw

from deck_convert import _find_soffice


def main():
    ap = argparse.ArgumentParser(description="逐页缩略图与拼贴网格")
    ap.add_argument("deck")
    ap.add_argument("--prefix", default="thumbs", help="输出前缀，务必按文稿命名")
    ap.add_argument("--dpi", type=int, default=120)
    ap.add_argument("--cols", type=int, default=4)
    a = ap.parse_args()
    if _find_soffice() is None or os.system("which pdftoppm > /dev/null 2>&1") != 0:
        print("依赖缺失，先跑：`python3 scripts/deck_convert.py %s` 查看中文安装提示" % a.deck,
              file=sys.stderr)
        sys.exit(3)

    here = os.path.dirname(os.path.abspath(__file__))
    r = subprocess.run([sys.executable, os.path.join(here, "deck_convert.py"),
                        a.deck, "--dpi", str(a.dpi)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        sys.stdout.write(r.stdout)
        sys.stderr.write(r.stderr)
        sys.exit(r.returncode)
    lines = [l for l in r.stdout.strip().splitlines() if os.path.exists(l)]
    imgs = [l for l in lines if l.endswith(".jpg")]
    out = os.path.join(os.path.dirname(imgs[0]), a.prefix + "-grid.jpg")

    try:
        tiles = [Image.open(p) for p in imgs]
        w = max(t.width for t in tiles)
        h = max(t.height for t in tiles)
        cols = min(a.cols, len(tiles))
        rows = (len(tiles) + cols - 1) // cols
        pad = 12
        grid = Image.new("RGB", (cols * (w + pad) + pad, rows * (h + pad + 18) + pad),
                         "#EEEEEE")
        draw = ImageDraw.Draw(grid)
        for i, t in enumerate(tiles):
            x = pad + (i % cols) * (w + pad)
            y = pad + (i // cols) * (h + pad + 18)
            grid.paste(t, (x, y))
            draw.text((x + 4, y + h + 2), "P%d" % (i + 1), fill="#333333")
        grid.save(out, quality=85)
        print("网格：%s（每格标 P1..P%d）" % (os.path.abspath(out), len(tiles)))
    except Exception as e:
        print("拼贴失败（逐页图仍可用）：%s" % e, file=sys.stderr)
    for p in imgs:
        print(os.path.abspath(p))


if __name__ == "__main__":
    main()
