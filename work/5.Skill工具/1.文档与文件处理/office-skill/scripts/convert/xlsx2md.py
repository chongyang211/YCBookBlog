#!/usr/bin/env python3
"""Excel (.xlsx) → Markdown。每个非空 sheet 输出一个章节与管道表格（取公式计算值）。"""
import argparse
import pathlib
import sys

def die(msg):
    print(msg, file=sys.stderr)
    sys.exit(1)

def sheet_to_md(ws):
    rows = [list(r) for r in ws.iter_rows(values_only=True)]
    # 去掉整行/整列为 None 的尾部与右部
    while rows and all(v is None or str(v).strip() == "" for v in rows[-1]):
        rows.pop()
    if not rows:
        return None
    width = 0
    for r in rows:
        for i, v in enumerate(r):
            if v is not None and str(v).strip() != "":
                width = max(width, i + 1)
    if width == 0:
        return None
    lines = []
    for r in rows:
        cells = []
        for v in (r[:width] + [None] * width)[:width]:
            text = "" if v is None else str(v)
            cells.append(text.replace("|", "\\|").replace("\n", "<br>"))
        lines.append("| " + " | ".join(cells) + " |")
    lines.insert(1, "| " + " | ".join(["---"] * width) + " |")
    return lines

def main():
    ap = argparse.ArgumentParser(description="Excel 转 Markdown（每个非空 sheet 一个章节）")
    ap.add_argument("input", help="输入 .xlsx 文件")
    ap.add_argument("output", nargs="?", help="输出 .md 路径（默认同名 .md）")
    args = ap.parse_args()

    try:
        import openpyxl
    except ImportError:
        die("缺少 openpyxl。安装：pip install openpyxl")

    src = pathlib.Path(args.input)
    if not src.is_file():
        die(f"输入文件不存在：{src}")
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".md")

    wb = openpyxl.load_workbook(str(src), data_only=True)
    blocks = []
    for ws in wb.worksheets:
        lines = sheet_to_md(ws)
        if lines:
            blocks.append(f"## {ws.title}\n\n" + "\n".join(lines))
    if not blocks:
        die("工作簿里没有非空工作表")
    out.write_text("\n\n".join(blocks) + "\n", encoding="utf-8")
    print(f"✓ 已生成 {out}（{len(blocks)} 个工作表）")

if __name__ == "__main__":
    main()
