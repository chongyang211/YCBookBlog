#!/usr/bin/env python3
"""Markdown → PowerPoint (.pptx)。依赖 pandoc，缺失时给中文安装提示。"""
import argparse
import pathlib
import shutil
import subprocess
import sys

def die(msg):
    print(msg, file=sys.stderr)
    sys.exit(1)

def main():
    ap = argparse.ArgumentParser(description="Markdown 转 PPT（经 pandoc，基础版式）")
    ap.add_argument("input", help="输入 .md 文件（## 为页标题，--- 分页）")
    ap.add_argument("output", nargs="?", help="输出 .pptx 路径（默认同名 .pptx）")
    ap.add_argument("--reference-doc", help="样式模板 .pptx")
    args = ap.parse_args()

    src = pathlib.Path(args.input)
    if not src.is_file():
        die(f"输入文件不存在：{src}")
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".pptx")

    if shutil.which("pandoc") is None:
        die("未找到 pandoc。安装：macOS `brew install pandoc`；Debian/Ubuntu `sudo apt install pandoc`；Windows `winget install pandoc`")

    cmd = ["pandoc", str(src), "-f", "markdown", "-t", "pptx", "-o", str(out)]
    if args.reference_doc:
        cmd += ["--reference-doc", args.reference_doc]

    try:
        subprocess.run(cmd, check=True)
    except subprocess.CalledProcessError as e:
        die(f"pandoc 转换失败（退出码 {e.returncode}）")
    print(f"✓ 已生成 {out}")
    print("提示：pandoc 产出的是基础版式；中文汇报的精细排版（场景模板、主题色、质检）请改走 pptx 模块（references/pptx.md）。")

if __name__ == "__main__":
    main()
