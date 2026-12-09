#!/usr/bin/env python3
"""PowerPoint (.pptx) → Markdown。用 python-pptx 提取每页标题、正文、表格与备注。"""
import argparse
import pathlib
import sys

def die(msg):
    print(msg, file=sys.stderr)
    sys.exit(1)

def table_to_md(shape):
    rows = []
    for row in shape.table.rows:
        cells = [cell.text.strip().replace("|", "\\|").replace("\n", "<br>") for cell in row.cells]
        rows.append(cells)
    if not rows:
        return []
    lines = ["| " + " | ".join(rows[0]) + " |",
             "| " + " | ".join(["---"] * len(rows[0])) + " |"]
    for r in rows[1:]:
        lines.append("| " + " | ".join(r) + " |")
    return lines

def main():
    ap = argparse.ArgumentParser(description="PPT 转 Markdown（逐页提取标题、正文、表格与备注）")
    ap.add_argument("input", help="输入 .pptx 文件")
    ap.add_argument("output", nargs="?", help="输出 .md 路径（默认同名 .md）")
    args = ap.parse_args()

    try:
        from pptx import Presentation
    except ImportError:
        die("缺少 python-pptx。安装：pip install python-pptx")

    src = pathlib.Path(args.input)
    if not src.is_file():
        die(f"输入文件不存在：{src}")
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".md")

    prs = Presentation(str(src))
    slides = list(prs.slides)
    lines = [f"# {src.stem}", ""]
    for i, slide in enumerate(slides, 1):
        title_shape = slide.shapes.title
        title = title_shape.text.strip() if title_shape is not None and title_shape.has_text_frame else ""
        lines.append(f"\n## {title if title else f'第 {i} 页'}\n")
        for shape in slide.shapes:
            if shape == title_shape:
                continue
            if shape.has_table:
                lines += table_to_md(shape)
                lines.append("")
            elif shape.has_text_frame:
                for para in shape.text_frame.paragraphs:
                    text = "".join(run.text for run in para.runs).strip()
                    if text:
                        lines.append(("- " if para.level else "") + text)
                lines.append("")
        if slide.has_notes_slide and slide.notes_slide.notes_text_frame.text.strip():
            lines.append(f"> 备注：{slide.notes_slide.notes_text_frame.text.strip()}")
            lines.append("")

    out.write_text("\n".join(lines).rstrip() + "\n", encoding="utf-8")
    print(f"✓ 已生成 {out}（共 {len(slides)} 页）")

if __name__ == "__main__":
    main()
