#!/usr/bin/env python3
"""deck_extract：把演示文稿读成结构化 Markdown。

用法：
    python3 deck_extract.py deck.pptx [--out out.md]

输出约定（每页一块）：
    ## 第 N 页
    ### 标题 / ### 正文 / ### 表格 / ### 图表 / ### 图片 / ### 备注
"""
import argparse
import sys

from pptx import Presentation
from pptx.util import Emu


def _shape_alt(shape):
    try:
        el = shape._element
        for tag in ("p:cNvPr", "pic:cNvPr"):
            found = el.findall(".//{%s}%s" % (
                "http://schemas.openxmlformats.org/presentationml/2006/main" if tag.startswith("p:")
                else "http://schemas.openxmlformats.org/drawingml/2006/picture", tag.split(":")[1]))
            if found:
                d = found[0].get("descr")
                if d:
                    return d
    except Exception:
        pass
    return None


def _walk_text_frame(tf):
    lines = []
    for para in tf.paragraphs:
        text = "".join(run.text for run in para.runs)
        if text.strip():
            lines.append(("- " if para._pPr is not None and para._pPr.find(
                "{http://schemas.openxmlformats.org/drawingml/2006/main}buChar") is not None else "") + text)
    return lines


def _table_md(table):
    rows = []
    for i, row in enumerate(table.rows):
        cells = [c.text.replace("\n", " ").strip() for c in row.cells]
        rows.append("| " + " | ".join(cells) + " |")
        if i == 0:
            rows.append("|" + "---|" * len(cells))
    return rows


def _chart_md(chart):
    out = []
    try:
        if chart.has_title and chart.chart_title.text_frame.text.strip():
            out.append("图表标题：%s" % chart.chart_title.text_frame.text.strip())
    except Exception:
        pass
    try:
        plots = chart.plots
        cats = [str(c) for c in plots[0].categories]
        out.append("类别：%s" % ", ".join(cats))
        for series in plots[0].series:
            vals = ", ".join(str(v) for v in series.values)
            out.append("系列「%s」：%s" % (series.name, vals))
    except Exception:
        out.append("（该图表类型仅能读取系列名）")
        try:
            out[-1] = "系列名：" + ", ".join(s.name for s in chart.series)
        except Exception:
            pass
    return out


def _is_title(shape):
    if not shape.is_placeholder or not shape.has_text_frame:
        return False
    pf = shape.placeholder_format
    # PP_PLACEHOLDER: CENTER_TITLE=13, TITLE=1；部分生成器只给 idx=0
    return pf.idx == 0 or pf.type in (13, 1)


def extract(path):
    prs = Presentation(path)
    blocks = []
    for idx, slide in enumerate(prs.slides, 1):
        b = ["## 第 %d 页" % idx]
        shapes = list(slide.shapes)
        title_shape = next((s for s in shapes if _is_title(s) and s.text_frame.text.strip()), None)
        # 按 XML 元素去重：python-pptx 每次迭代生成新代理对象，不能比对象身份
        title_el = getattr(title_shape, "_element", None)
        for shape in shapes:
            if title_el is not None and getattr(shape, "_element", None) is title_el:
                b.append("### 标题\n%s" % title_shape.text_frame.text.strip())
                continue
            if shape.has_text_frame:
                lines = _walk_text_frame(shape.text_frame)
                if lines:
                    b.append("### 正文\n" + "\n".join(lines))
            elif getattr(shape, "has_table", False) and shape.has_table:
                rows = _table_md(shape.table)
                if rows:
                    b.append("### 表格\n" + "\n".join(rows))
            elif getattr(shape, "has_chart", False) and shape.has_chart:
                lines = _chart_md(shape.chart)
                if lines:
                    b.append("### 图表\n" + "\n".join(lines))
            elif shape.shape_type == 13:  # PICTURE
                alt = _shape_alt(shape)
                b.append("### 图片\n%s" % (alt if alt else "（无替代文本）"))
        if slide.has_notes_slide:
            notes = slide.notes_slide.notes_text_frame.text.strip()
            if notes:
                b.append("### 备注\n%s" % notes)
        blocks.append("\n".join(b))
    return "\n\n".join(blocks) + "\n"


def main():
    ap = argparse.ArgumentParser(description="把 .pptx 读成结构化 Markdown")
    ap.add_argument("deck")
    ap.add_argument("--out", help="写入文件（默认打印到 stdout）")
    a = ap.parse_args()
    try:
        md = extract(a.deck)
    except Exception as e:
        print("读取失败：%s" % e, file=sys.stderr)
        sys.exit(2)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write(md)
        print("已写入 %s" % a.out)
    else:
        sys.stdout.write(md)


if __name__ == "__main__":
    main()
