#!/usr/bin/env python3
"""Markdown → 自包含交互思维导图 HTML（markmap 官方渲染）。

默认离线模式：内嵌官方 bundle（@markmap/autoloader 1.1.2 重打包的 IIFE），
双击文件即可交互（折叠、缩放、拖拽、工具栏），完全不依赖网络。
--math 追加内嵌数学公式渲染（MathJax，文件约 +2.9MB）。
--cdn 切换轻量模式：从 CDN 加载官方 autoloader（需联网）。
"""
import argparse
import html
import json
import pathlib
import sys

ASSETS_DIR = pathlib.Path(__file__).parent / "assets"
BASE_BUNDLE = ASSETS_DIR / "markmap-base.iife.js"
MATH_BUNDLE = ASSETS_DIR / "markmap-math.iife.js"
CDN_URL = "https://cdn.jsdelivr.net/npm/@markmap/autoloader@1.1.2/+esm"

THEMES = ("classic", "cards", "minimal")
LAYOUTS = ("tree", "two-sided", "org-chart")
SCHEMES = ("light", "dark", "auto")
RENDERERS = ("svg", "canvas")

TEMPLATE = """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title>
<style>
  html, body {{ margin: 0; height: 100%; }}
  body {{ display: flex; flex-direction: column; font-family: system-ui, sans-serif; }}
  header {{ padding: 10px 18px; font-size: 15px; color: #555; border-bottom: 1px solid #eee;
            display: flex; align-items: center; gap: 12px; }}
  header .mm-title {{ flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }}
  .mm-export button {{ font-size: 12px; padding: 4px 10px; cursor: pointer;
                       border: 1px solid #ccc; border-radius: 6px; background: #fff; color: #444; }}
  .mm-export button:disabled {{ opacity: .4; cursor: default; }}
  .mm-export button:not(:disabled):hover {{ background: #f0f4ff; border-color: #88f; }}
  .markmap {{ flex: 1; min-height: 0; }}
</style>
</head>
<body data-mm-title={title_json}>
{header_block}<div class="markmap" data-theme="{theme}" data-layout="{layout}" data-color-scheme="{scheme}" data-renderer="{renderer}"{toolbar}{math_attr}>
<script type="text/markdown">
{markdown}
</script>
</div>
{loader_block}
<script>
(function () {{
  var NAME = document.body.getAttribute('data-mm-title') || 'mindmap';
  var btns = document.querySelectorAll('.mm-export button');
  function getSvg() {{
    var host = document.querySelector('markmap-view');
    var svg = host && host.shadowRoot && host.shadowRoot.querySelector('svg');
    return svg && svg.getClientRects().length ? svg : null;
  }}
  var poll = setInterval(function () {{
    if (getSvg()) {{ clearInterval(poll); btns.forEach(function (b) {{ b.disabled = false; }}); }}
  }}, 400);
  setTimeout(function () {{ clearInterval(poll); }}, 30000);
  function download(blob, name) {{
    var a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = name;
    a.click();
    setTimeout(function () {{ URL.revokeObjectURL(a.href); }}, 1000);
  }}
  function svgText() {{
    var svg = getSvg();
    var clone = svg.cloneNode(true);
    clone.setAttribute('xmlns', 'http://www.w3.org/2000/svg');
    return '<?xml version="1.0" encoding="UTF-8"?>\\n' +
      new XMLSerializer().serializeToString(clone);
  }}
  btns[0].addEventListener('click', function () {{
    download(new Blob([svgText()], {{ type: 'image/svg+xml' }}), NAME + '.svg');
  }});
  btns[1].addEventListener('click', function () {{
    var svg = getSvg();
    var vb = svg.viewBox.baseVal;
    var rect = svg.getBoundingClientRect();
    var w = Math.max(vb.width || 0, rect.width, 800);
    var h = Math.max(vb.height || 0, rect.height, 600);
    var img = new Image();
    img.onload = function () {{
      var scale = 2;
      var canvas = document.createElement('canvas');
      canvas.width = Math.round(w * scale);
      canvas.height = Math.round(h * scale);
      var ctx = canvas.getContext('2d');
      var host = document.querySelector('markmap-view');
      ctx.fillStyle = getComputedStyle(host).backgroundColor || '#ffffff';
      ctx.fillRect(0, 0, canvas.width, canvas.height);
      ctx.drawImage(img, 0, 0, canvas.width, canvas.height);
      canvas.toBlob(function (b) {{ download(b, NAME + '.png'); }}, 'image/png');
    }};
    img.src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svgText());
  }});
}})();
</script>
</body>
</html>
"""


def safe_embed(text):
    """嵌入 <script type="text/markdown"> 前转义结束序列，防止提前闭合。"""
    return text.replace("</script", "<\\/script").replace("<!--", "<\\!--")


def load_bundle(path, label):
    if not path.is_file():
        print(f"警告：{label} 缺失（{path}），回退 CDN 模式", file=sys.stderr)
        return None
    return path.read_text(encoding="utf-8")


def build_loader_block(offline, with_math):
    """按模式拼接脚本块：离线内嵌 bundle / CDN 模块脚本。"""
    base = load_bundle(BASE_BUNDLE, "基础 bundle") if offline else None
    if offline and base is not None:
        parts = [f"<script>{base}</script>"]
        if with_math:
            math = load_bundle(MATH_BUNDLE, "math bundle")
            if math is not None:
                parts.append(f"<script>{math}</script>")
        return "\n".join(parts)
    if with_math:
        print("警告：math 仅在离线模式支持（--math 依赖内嵌 bundle），已忽略", file=sys.stderr)
    return f'<script type="module" src="{CDN_URL}"></script>'


def main():
    ap = argparse.ArgumentParser(description="Markdown 转交互式思维导图 HTML（markmap 官方渲染，默认离线）")
    ap.add_argument("input", help="输入 .md 文件")
    ap.add_argument("output", nargs="?", help="输出 .html 路径（默认同名 .html）")
    ap.add_argument("--title", help="页面标题（默认取 frontmatter title / 首个 H1 / 文件名）")
    ap.add_argument("--theme", choices=THEMES, default="cards", help="主题（默认 cards）")
    ap.add_argument("--layout", choices=LAYOUTS, default="tree", help="布局（默认 tree）")
    ap.add_argument("--color-scheme", choices=SCHEMES, default="auto", help="明暗（默认 auto）")
    ap.add_argument("--renderer", choices=RENDERERS, default="svg", help="渲染器（默认 svg）")
    ap.add_argument("--math", action="store_true", help="支持数学公式（$...$ / $$...$$，内嵌 MathJax，文件约 +2.9MB）")
    ap.add_argument("--cdn", action="store_true", help="轻量模式：CDN 加载渲染器（需联网，文件极小）")
    ap.add_argument("--no-toolbar", action="store_true", help="隐藏工具栏")
    ap.add_argument("--no-export", action="store_true", help="隐藏导出 SVG/PNG 按钮")
    ap.add_argument("--no-header", action="store_true", help="不显示顶部标题栏")
    args = ap.parse_args()

    try:
        from _parser import get_title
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
    export_block = (
        '<div class="mm-export">'
        '<button disabled>导出 SVG</button>'
        '<button disabled>导出 PNG</button>'
        "</div>"
    )
    header_block = "" if args.no_header else (
        f'<header><span class="mm-title">{html.escape(title)}</span>{export_block}</header>\n'
    )
    page = TEMPLATE.format(
        title=html.escape(title),
        title_json=json.dumps(title, ensure_ascii=False),
        header_block=header_block,
        theme=args.theme,
        layout=args.layout,
        scheme=args.color_scheme,
        renderer=args.renderer,
        toolbar="" if args.no_toolbar else " data-toolbar",
        math_attr=" data-math" if args.math else "",
        markdown=safe_embed(text),
        loader_block=build_loader_block(not args.cdn, args.math),
    )
    out.write_text(page, encoding="utf-8")
    mode = "CDN" if args.cdn else "离线"
    size_kb = out.stat().st_size / 1024
    print(f"✓ 已生成 {out}（{mode}模式 theme={args.theme} layout={args.layout}，{size_kb:.0f}KB）")


if __name__ == "__main__":
    main()
