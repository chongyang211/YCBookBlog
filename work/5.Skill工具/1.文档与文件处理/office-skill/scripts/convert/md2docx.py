#!/usr/bin/env python3
"""Markdown → Word (.docx)。依赖 pandoc，缺失时给中文安装提示。"""
import argparse
import pathlib
import shutil
import subprocess
import sys

def die(msg):
    print(msg, file=sys.stderr)
    sys.exit(1)

def main():
    ap = argparse.ArgumentParser(description="Markdown 转 Word 文档（经 pandoc）")
    ap.add_argument("input", help="输入 .md 文件")
    ap.add_argument("output", nargs="?", help="输出 .docx 路径（默认同名 .docx）")
    ap.add_argument("--toc", action="store_true", help="生成目录")
    ap.add_argument("--reference-doc", help="样式模板 .docx（字体、页边距、标题样式以它为准）")
    ap.add_argument("--extract-media", help="文档内图片输出目录（相对 output）")
    args = ap.parse_args()

    src = pathlib.Path(args.input)
    if not src.is_file():
        die(f"输入文件不存在：{src}")
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".docx")

    if shutil.which("pandoc") is None:
        die("未找到 pandoc。安装：macOS `brew install pandoc`；Debian/Ubuntu `sudo apt install pandoc`；Windows `winget install pandoc`")

    cmd = ["pandoc", str(src), "-f", "markdown", "-t", "docx", "-o", str(out)]
    if args.toc:
        cmd += ["--toc"]
    if args.reference_doc:
        cmd += ["--reference-doc", args.reference_doc]
    if args.extract_media:
        cmd += ["--extract-media", args.extract_media]

    try:
        subprocess.run(cmd, check=True)
    except subprocess.CalledProcessError as e:
        die(f"pandoc 转换失败（退出码 {e.returncode}），请检查 Markdown 语法")
    print(f"✓ 已生成 {out}")

if __name__ == "__main__":
    main()
