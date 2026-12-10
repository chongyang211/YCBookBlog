#!/usr/bin/env python3
"""Markdown → 自包含交互思维导图 HTML（markmap autoloader 渲染）。

渲染端为 markmap 官方 @markmap/autoloader（CDN 加载），浏览器打开即可
折叠、缩放、拖拽；支持主题 / 布局 / 明暗 / 工具栏选项。
"""
import argparse
import html
import pathlib
import sys

AUTOLOADER_URL = "https://cdn.jsdelivr.net/npm/@markmap/autoloader@1/+esm"

THEMES = ("classic", "cards", "minimal")
LAYOUTS = ("tree", "two-sided", "org-chart")
SCHEMES = ("light", "dark", "auto")

TEMPLATE = """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title>
<style>
  html, body {{ margin: 0; height: 100%; }}
  body {{ display: flex; flex-direction: column; font-family: system-ui, sans-serif; }}
  header {{ padding: 10px 18px; font-size: 15px; color: #555; border-bottom: 1px solid #eee; }}
  .markmap {{ flex: 1; min-height: 0; }}
</style>
</head>
<body>
{header_block}
<div class="markmap" data-theme="{theme}" data-layout="{layout}" data-color-scheme="{scheme}"{toolbar}>
<script type="text/markdown">
{markdown}
</script>
</div>
<script type="module" src="{autoloader}"></script>
</body>
</html>
"""


def safe_embed(text):
    """嵌入 <script type="text/markdown"> 前转义结束序列，防止提前闭合。"""
    return text.replace("</script", "<\\/script").replace("<!--", "<\\!--")


def main():
    ap = argparse.ArgumentParser(description="Markdown 转交互式思维导图 HTML（markmap 渲染）")
    ap.add_argument("input", help="输入 .md 文件")
    ap.add_argument("output", nargs="?", help="输出 .html 路径（默认同名 .html）")
    ap.add_argument("--title", help="页面标题（默认取 frontmatter title / 首个 H1 / 文件名）")
    ap.add_argument("--theme", choices=THEMES, default="cards", help="主题（默认 cards）")
    ap.add_argument("--layout", choices=LAYOUTS, default="tree", help="布局（默认 tree）")
    ap.add_argument("--color-scheme", choices=SCHEMES, default="auto", help="明暗（默认 auto）")
    ap.add_argument("--no-toolbar", action="store_true", help="隐藏工具栏")
    ap.add_argument("--no-header", action="store_true", help="不显示顶部标题栏")
    args = ap.parse_args()

    try:
        from _parser import get_title  # noqa: F401
    except ImportError:
        sys.path.insert(0, str(pathlib.Path(__file__).parent))
        from _parser import get_title

    src = pathlib.Path(args.input)
    if not src.is_file():
        print(f"输入文件不存在：{src}", file=sys.stderr)
        sys.exit(1)
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".html")

    text = src.read_text(encoding="utf-8")
    title = args.title or get_title(text) or src.stem
    header_block = "" if args.no_header else f"<header>{html.escape(title)}</header>\n"
    page = TEMPLATE.format(
        title=html.escape(title),
        header_block=header_block,
        theme=args.theme,
        layout=args.layout,
        scheme=args.color_scheme,
        toolbar="" if args.no_toolbar else " data-toolbar",
        markdown=safe_embed(text),
        autoloader=AUTOLOADER_URL,
    )
    out.write_text(page, encoding="utf-8")
    print(f"✓ 已生成 {out}（theme={args.theme} layout={args.layout}，浏览器打开即交互）")


if __name__ == "__main__":
    main()
