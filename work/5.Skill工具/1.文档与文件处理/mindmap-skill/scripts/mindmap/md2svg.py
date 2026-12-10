#!/usr/bin/env python3
"""Markdown → 静态思维导图 SVG（自研树布局，零网络依赖）。

自绘水平树布局：深度决定列、叶子均分行高、圆角矩形节点 + 贝塞尔连线，
颜色按顶层分支取自色板并向子级淡化。适合插入文档/PPT 或离线兜底。
"""
import argparse
import math
import pathlib
import sys

PALETTE = ["#4C78A8", "#F58518", "#E45756", "#72B7B2", "#54A24B",
           "#EECA3B", "#B279A2", "#FF9DA6"]

FONT_SIZE = 14
CHAR_W_CN = FONT_SIZE        # 中文字宽 ≈ 字号
CHAR_W_ASCII = FONT_SIZE * 0.6
PAD_X, PAD_Y = 14, 9
ROW_GAP = 12                 # 叶子间纵向间距
COL_GAP = 70                 # 层级间横向间距
NODE_H = FONT_SIZE + 2 * PAD_Y


def text_width(s):
    return sum(CHAR_W_CN if ord(c) > 0x2E80 else CHAR_W_ASCII for c in s)


# 行内样式 → tspan 属性；done/todo 为任务列表前缀色
SEG_STYLES = {
    "plain":  "",
    "bold":   'font-weight="600"',
    "italic": 'font-style="italic"',
    "code":   'font-family="ui-monospace, Menlo, Consolas, monospace" fill="#0f766e"',
    "del":    'fill="#999999" text-decoration="line-through"',
    "link":   'fill="#2563eb" text-decoration="underline"',
    "done":   'fill="#2e7d32"',
    "todo":   'fill="#888888"',
}

CHECK_EXTRA_W = FONT_SIZE * 1.6  # ☐/☑ 前缀占宽


def escape(s):
    return (s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
             .replace('"', "&quot;"))


def node_prefix(node):
    """任务列表前缀：checked=True → ☑，False → ☐。"""
    if node.get("checked") is True:
        return "\u2611 ", "done"
    if node.get("checked") is False:
        return "\u2610 ", "todo"
    return "", None


def render_node_text(node):
    """节点文本 → tspan 序列（富文本：bold/italic/code/del/link/任务前缀）。"""
    parts = []
    prefix, pstyle = node_prefix(node)
    if prefix:
        parts.append((prefix, pstyle))
    segs = node.get("segments") or [(node["content"], "plain")]
    parts.extend(segs)
    out = []
    for t, s in parts:
        style = SEG_STYLES.get(s, "")
        attr = f" {style}" if style else ""
        out.append(f'<tspan{attr}>{escape(t)}</tspan>')
    return "".join(out)


def node_text_width(node):
    prefix, _ = node_prefix(node)
    extra = CHECK_EXTRA_W if prefix else 0
    return text_width(node["content"]) + extra + 2 * PAD_X


def layout(node, depth, color, positions, x0=40):
    """后序布局：返回子树总高；把 (x, y_center, w, color) 写进 positions。"""
    w = node_text_width(node)
    if node["children"]:
        child_h = 0
        for i, c in enumerate(node["children"]):
            c_color = color if depth >= 1 else PALETTE[i % len(PALETTE)]
            child_h += layout(c, depth + 1, c_color, positions, x0)
            child_h += ROW_GAP
        child_h -= ROW_GAP
        h = max(NODE_H, child_h)
        cy = positions["_cursor"][0] + h / 2
        positions["_cursor"][0] += h + ROW_GAP
    else:
        h = NODE_H
        cy = positions["_cursor"][0] + h / 2
        positions["_cursor"][0] += h + ROW_GAP
    positions[id(node)] = [x0 + depth * (COL_GAP + 120), cy, w, color]
    node["_h"] = h
    return h


def collect(node, positions, out):
    out.append((node, positions[id(node)]))
    for c in node["children"]:
        collect(c, positions, out)


def render_svg(root):
    positions = {"_cursor": [0]}
    layout(root, 0, "#555555", positions)
    nodes = []
    collect(root, positions, nodes)

    max_x = max(x + w for _, (x, _, w, _) in nodes)
    max_y = max(y for _, (_, y, _, _) in nodes)
    W, H = int(max_x + 40), int(max_y + 40)
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" '
             f'viewBox="0 0 {W} {H}">',
             '<rect width="100%" height="100%" fill="white"/>']

    # 连线（贝塞尔）先画，节点覆盖其上
    index = {id(n): (n, p) for n, p in nodes}
    for node, (x, cy, w, color) in nodes:
        for c in node["children"]:
            cx, ccy, cw, c_color = positions[id(c)]
            x1, y1 = x + w, cy
            x2, y2 = cx, ccy
            mid = (x2 - x1) / 2
            parts.append(
                f'<path d="M {x1:.0f} {y1:.0f} C {x1 + mid:.0f} {y1:.0f}, '
                f'{x2 - mid:.0f} {y2:.0f}, {x2:.0f} {y2:.0f}" fill="none" '
                f'stroke="{c_color}" stroke-opacity="0.55" stroke-width="1.6"/>')

    for node, (x, cy, w, color) in nodes:
        h = NODE_H
        y = cy - h / 2
        parts.append(
            f'<rect x="{x:.0f}" y="{y:.0f}" width="{w:.0f}" height="{h}" '
            f'rx="8" fill="{color}" fill-opacity="0.12" stroke="{color}" '
            f'stroke-width="1.4"/>')
        parts.append(
            f'<text x="{x + PAD_X:.0f}" y="{cy + FONT_SIZE * 0.36:.0f}" '
            f'font-family="system-ui, sans-serif" font-size="{FONT_SIZE}" '
            f'fill="#222">{render_node_text(node)}</text>')

    parts.append("</svg>")
    return "\n".join(parts), W, H


def main():
    ap = argparse.ArgumentParser(description="Markdown 转静态思维导图 SVG（离线可用）")
    ap.add_argument("input", help="输入 .md 文件")
    ap.add_argument("output", nargs="?", help="输出 .svg 路径（默认同名 .svg）")
    args = ap.parse_args()

    try:
        from _parser import parse_markdown  # noqa: F401
    except ImportError:
        sys.path.insert(0, str(pathlib.Path(__file__).parent))
        from _parser import parse_markdown

    src = pathlib.Path(args.input)
    if not src.is_file():
        print(f"输入文件不存在：{src}", file=sys.stderr)
        sys.exit(1)
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".svg")

    tree = parse_markdown(src.read_text(encoding="utf-8"))
    if not tree["children"]:
        print("文档里没有标题或列表，无法生成导图（需要至少一个 # 标题或 - 列表项）",
              file=sys.stderr)
        sys.exit(2)
    svg, w, h = render_svg(tree)
    out.write_text(svg, encoding="utf-8")
    print(f"✓ 已生成 {out}（{w}×{h}，静态图，无需网络与浏览器）")


if __name__ == "__main__":
    main()
