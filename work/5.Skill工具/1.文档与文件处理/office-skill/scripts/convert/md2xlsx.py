#!/usr/bin/env python3
"""Markdown → Excel (.xlsx)。把 Markdown 管道表格逐张写入工作表，每张表一个 sheet。"""
import argparse
import pathlib
import re
import sys

def die(msg):
    print(msg, file=sys.stderr)
    sys.exit(1)

ALIGN_ROW = re.compile(r"^\|?[\s:\-|]+\|?\s*$")

def parse_tables(text):
    """从 Markdown 文本中提取所有管道表格，返回 [(标题或None, 行块)]。"""
    tables = []
    current = []
    heading = None
    for line in text.splitlines():
        s = line.strip()
        if s.startswith("|") and s.endswith("|"):
            current.append(s)
        else:
            if current:
                tables.append((heading, current))
                current = []
            if s.startswith("#"):
                heading = s.lstrip("#").strip()
    if current:
        tables.append((heading, current))
    return tables

def rows_from_block(block):
    rows = []
    for line in block:
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        rows.append(cells)
    if len(rows) >= 2 and ALIGN_ROW.match(block[1]):
        rows.pop(1)
    width = max(len(r) for r in rows)
    return [r + [""] * (width - len(r)) for r in rows]

def main():
    ap = argparse.ArgumentParser(description="Markdown 表格转 Excel（每张管道表一个 sheet）")
    ap.add_argument("input", help="输入 .md 文件")
    ap.add_argument("output", nargs="?", help="输出 .xlsx 路径（默认同名 .xlsx）")
    args = ap.parse_args()

    try:
        from openpyxl import Workbook
        from openpyxl.styles import Font
    except ImportError:
        die("缺少 openpyxl。安装：pip install openpyxl")

    src = pathlib.Path(args.input)
    if not src.is_file():
        die(f"输入文件不存在：{src}")
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".xlsx")

    tables = parse_tables(src.read_text(encoding="utf-8"))
    if not tables:
        die("未在 Markdown 中找到管道表格（| 列 | 列 | 形式），正文段落不会写入 Excel")

    wb = Workbook()
    wb.remove(wb.active)
    used = set()
    for idx, (heading, block) in enumerate(tables, 1):
        name = (heading or f"表格{idx}")[:31]
        for ch in "[]:*?/\\":
            name = name.replace(ch, " ")
        name = name.strip() or f"表格{idx}"
        base, n = name, 2
        while name in used:
            name = f"{base}-{n}"
            n += 1
        used.add(name)
        ws = wb.create_sheet(name)
        rows = rows_from_block(block)
        for r, row in enumerate(rows, 1):
            for c, cell in enumerate(row, 1):
                ws.cell(row=r, column=c, value=cell)
        for c in range(1, len(rows[0]) + 1):
            ws.cell(row=1, column=c).font = Font(bold=True)

    wb.save(out)
    print(f"✓ 已生成 {out}（{len(tables)} 张表）")

if __name__ == "__main__":
    main()
