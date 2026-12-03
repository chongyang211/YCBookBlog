#!/usr/bin/env python3
"""deck_convert：pptx -> pdf -> 逐页图片（视觉 QA 的底座）。

用法：
    python3 deck_convert.py deck.pptx [--dpi 150] [--dir out_dir]

soffice / pdftoppm 任一缺失时报中文错误与安装提示，退出码 3。
转换后打印逐页图片的绝对路径，直接交给看图工具。
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys
import tempfile

SOFFICE_CANDIDATES = [
    shutil.which("soffice"),
    "/Applications/LibreOffice.app/Contents/MacOS/soffice",
    "/usr/bin/soffice",
    "/usr/local/bin/soffice",
]


def _find_soffice():
    for c in SOFFICE_CANDIDATES:
        if c and os.path.exists(c):
            return c
    return None


def main():
    ap = argparse.ArgumentParser(description="pptx 转 PDF 与逐页图片")
    ap.add_argument("deck")
    ap.add_argument("--dpi", type=int, default=150)
    ap.add_argument("--dir", default=None, help="输出目录（默认临时目录）")
    a = ap.parse_args()
    soffice = _find_soffice()
    pdftoppm = shutil.which("pdftoppm")
    if not soffice:
        print("缺少 LibreOffice（soffice）。安装：macOS `brew install --cask libreoffice`，"
              "Ubuntu `sudo apt install libreoffice`。", file=sys.stderr)
        sys.exit(3)
    if not pdftoppm:
        print("缺少 pdftoppm（Poppler）。安装：macOS `brew install poppler`，"
              "Ubuntu `sudo apt install poppler-utils`。", file=sys.stderr)
        sys.exit(3)
    out_dir = a.dir or tempfile.mkdtemp(prefix="deck_convert_")
    os.makedirs(out_dir, exist_ok=True)

    # pptx -> pdf
    r = subprocess.run([soffice, "--headless", "--convert-to", "pdf",
                        "--outdir", out_dir, os.path.abspath(a.deck)],
                       capture_output=True, text=True, timeout=300)
    pdfs = glob.glob(os.path.join(out_dir, "*.pdf"))
    if r.returncode != 0 or not pdfs:
        print("LibreOffice 转换失败：%s" % (r.stderr or r.stdout).strip(), file=sys.stderr)
        sys.exit(4)
    pdf = pdfs[0]

    # pdf -> jpg
    for old in glob.glob(os.path.join(out_dir, "slide-*.jpg")):
        os.remove(old)
    r = subprocess.run([pdftoppm, "-jpeg", "-r", str(a.dpi), pdf,
                        os.path.join(out_dir, "slide")],
                       capture_output=True, text=True, timeout=300)
    if r.returncode != 0:
        print("pdftoppm 失败：%s" % (r.stderr or r.stdout).strip(), file=sys.stderr)
        sys.exit(4)
    imgs = sorted(glob.glob(os.path.join(out_dir, "slide-*.jpg")))
    if not imgs:
        print("未生成任何图片，请检查 PDF 是否有页", file=sys.stderr)
        sys.exit(4)
    print("PDF：%s" % os.path.abspath(pdf))
    for p in imgs:
        print(os.path.abspath(p))


if __name__ == "__main__":
    main()
