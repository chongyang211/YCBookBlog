#!/usr/bin/env python3
"""mindmap-skill 自动化测试：解析边界 + 三种产物校验 + 错误路径。

用法：python3 tests/run_tests.py [--only md,svg,json] [--keep] [-v]
依赖缺失自动 SKIP；--keep 保留临时产物便于调试。
"""
import argparse
import json
import shutil
import subprocess
import sys
import tempfile
import traceback
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPTS = ROOT / "scripts" / "mindmap"
TMP = None
VERBOSE = False

sys.path.insert(0, str(SCRIPTS))
from _parser import parse_markdown  # noqa: E402

RESULTS = []


def record(mod, name, fn, skip_reason=None):
    if skip_reason:
        RESULTS.append(("SKIP", mod, name, skip_reason))
        print(f"  SKIP  {mod}/{name}: {skip_reason}")
        return
    try:
        detail = fn() or ""
        RESULTS.append(("PASS", mod, name, detail))
        print(f"  PASS  {mod}/{name}" + (f" — {detail}" if VERBOSE else ""))
    except Exception as e:
        RESULTS.append(("FAIL", mod, name, str(e)))
        print(f"  FAIL  {mod}/{name} — {e}")
        if VERBOSE:
            traceback.print_exc()


def run(cmd, check=True):
    rc = subprocess.run(cmd, cwd=SCRIPTS, capture_output=True, text=True)
    out = rc.stdout + rc.stderr
    if check and rc.returncode != 0:
        raise AssertionError(f"exit={rc.returncode}: {out[:400]}")
    return rc.returncode, out


def write(name, text):
    p = TMP / name
    p.write_text(text, encoding="utf-8")
    return p


SAMPLE = """---
title: 项目规划
---

# 项目规划

## 需求

- 登录
  - 手机号
  - 邮箱
- 支付

## 技术

1. 后端：Python
2. 前端：React

```python
# 这里的注释不是标题
```

**注意**：详见 [设计文档](design.md)。
"""


def test_html_basic():
    src = write("sample.md", SAMPLE)
    out = TMP / "sample.html"
    run([sys.executable, "md2html.py", str(src), str(out)])
    page = out.read_text(encoding="utf-8")
    assert "cdn.jsdelivr.net" not in page, "离线模式不应引用 CDN"
    assert "data-markmap-pending" in page, "缺内嵌官方 bundle"
    assert 'class="markmap"' in page and "text/markdown" in page, "缺导图块"
    assert 'data-theme="cards"' in page and "data-toolbar" in page, "默认属性缺失"
    assert "导出 SVG" in page and "导出 PNG" in page, "缺导出按钮"
    return "离线内嵌 bundle、导图块、默认主题/工具栏/导出按钮"


def test_html_cdn_mode():
    src = write("cdn.md", "# T\n\n- a")
    out = TMP / "cdn.html"
    run([sys.executable, "md2html.py", str(src), str(out), "--cdn"])
    page = out.read_text(encoding="utf-8")
    assert "cdn.jsdelivr.net/npm/@markmap/autoloader" in page, "CDN 模式缺 autoloader 引用"
    assert len(page) < 20000, "CDN 模式应轻量（不含内嵌 bundle）"
    return "CDN 轻量模式"


def test_html_math():
    src = write("math.md", "# T\n\n- 公式 $E=mc^2$")
    out = TMP / "math.html"
    run([sys.executable, "md2html.py", str(src), str(out), "--math"])
    page = out.read_text(encoding="utf-8")
    assert ' data-math>' in page, "缺 data-math 属性"
    assert "MathJax" in page, "math bundle 未内嵌"
    base = TMP / "nomath.html"
    run([sys.executable, "md2html.py", str(src), str(base)])
    assert ' data-math>' not in base.read_text(encoding="utf-8"), "默认不应启用 math"
    return "--math 内嵌 MathJax 并写 data-math；默认不启用"


def test_html_renderer():
    src = write("r.md", "# T\n\n- a")
    out = TMP / "canvas.html"
    run([sys.executable, "md2html.py", str(src), str(out), "--renderer", "canvas"])
    assert 'data-renderer="canvas"' in out.read_text(encoding="utf-8"), "缺 renderer 属性"
    return "--renderer canvas"


def test_parser_inline_segments():
    from _parser import parse_inline, strip_inline
    segs = parse_inline("A **粗** `码` ~~删~~ *斜* [文](u) ![图](x)")
    styles = [s for _, s in segs]
    assert styles == ["plain", "bold", "plain", "code", "plain", "del",
                      "plain", "italic", "plain", "link", "plain"], styles
    assert strip_inline("![图](x.png) 去 [留](u)") == "去 留", "图片/链接剥离错误"
    return "行内六种样式段 + 图片丢弃 + 链接取文本"


def test_parser_checkbox():
    tree = parse_markdown("# 任务\n\n## 清单\n\n- [ ] 待办\n- [x] 完成\n- 普通")
    items = tree["children"][0]["children"]
    assert [i.get("checked") for i in items] == [False, True, None], items
    assert items[0]["content"] == "待办" and items[1]["content"] == "完成"
    return "任务列表 checked 解析"


def test_parser_table():
    tree = parse_markdown(
        "# T\n\n| a | b |\n| --- | --- |\n| 1 | 2 |\n| 3 \\| x | 4 |")
    head = tree["children"][0]
    assert head["type"] == "table" and head["content"] == "a · b", head
    rows = head["children"]
    assert [r["content"] for r in rows] == ["1 · 2", "3 | x · 4"], rows
    assert all(r["type"] == "tableRow" for r in rows)
    return "表格转节点（含 \\| 转义、分隔行跳过）"


def test_html_escape():
    src = write("evil.md", "# X\n\n正文含 </script> 与 <!-- 注释 -->")
    out = TMP / "evil.html"
    run([sys.executable, "md2html.py", str(src), str(out)])
    page = out.read_text(encoding="utf-8")
    assert "<\\/script" in page or "<\\!" in page, "未转义 </script 或 <!--"
    assert page.count('<script type="text/markdown">') == 1, "markdown 块被提前闭合"
    return "</script 与 <!-- 已转义"


def test_html_options():
    src = write("opt.md", "# T\n\n- a")
    out = TMP / "opt.html"
    run([sys.executable, "md2html.py", str(src), str(out),
         "--theme", "minimal", "--layout", "org-chart",
         "--color-scheme", "dark", "--no-toolbar", "--no-header"])
    page = out.read_text(encoding="utf-8")
    assert "minimal" in page and "org-chart" in page and "dark" in page
    assert "data-toolbar" not in page and "<header>" not in page
    return "主题/布局/明暗/工具栏/标题栏选项"


def test_json_levels():
    src = write("sample.md", SAMPLE)
    out = TMP / "sample.json"
    run([sys.executable, "md2json.py", str(src), str(out)])
    tree = json.loads(out.read_text(encoding="utf-8"))
    assert tree["content"] == "项目规划" and tree["level"] == 0, tree["content"]
    tops = tree["children"]
    assert [c["content"] for c in tops] == ["需求", "技术"], tops
    assert tops[0]["children"][0]["children"][0]["content"] == "手机号", "列表二级嵌套缺失"
    return "标题分层 + 列表二级嵌套"


def test_json_fences():
    tree = parse_markdown(SAMPLE)
    texts = json.dumps(tree, ensure_ascii=False)
    assert "这里的注释不是标题" not in texts, "代码围栏内容漏进了导图"
    return "代码围栏内不解析"


def test_json_frontmatter_inline():
    tree = parse_markdown(SAMPLE)
    texts = json.dumps(tree, ensure_ascii=False)
    assert "title:" not in texts, "frontmatter 泄漏"
    assert "注意：详见 设计文档。" in texts, "段落并入失败"
    assert "design.md" not in texts, "内联标记未剥离干净"
    return "frontmatter 剥离、段落并入、内联剥离"


def test_json_markmap_format():
    src = write("sample.md", SAMPLE)
    out = TMP / "mm.json"
    run([sys.executable, "md2json.py", str(src), str(out), "--format", "markmap"])
    tree = json.loads(out.read_text(encoding="utf-8"))
    assert set(tree.keys()) == {"content", "children"}, tree.keys()
    return "markmap 兼容结构（仅 content/children）"


def test_svg_valid():
    src = write("sample.md", SAMPLE)
    out = TMP / "sample.svg"
    run([sys.executable, "md2svg.py", str(src), str(out)])
    root = ET.parse(out).getroot()
    assert root.tag.endswith("svg"), "非 SVG 根"
    ns = {"s": "http://www.w3.org/2000/svg"}
    rects = root.findall(".//s:rect", ns)
    texts = root.findall(".//s:text", ns)
    assert len(rects) >= 7 and len(texts) >= 7, f"节点数异常 rect={len(rects)}"
    return f"SVG 合法，{len(rects)} 节点"


def test_errors():
    rc, out = run([sys.executable, "md2svg.py", str(TMP / "nope.md")], check=False)
    assert rc == 1, f"缺文件应 exit=1，得 {rc}"
    empty = write("empty.md", "只有一段普通文字，没有标题和列表。")
    rc, out = run([sys.executable, "md2svg.py", str(empty)], check=False)
    assert rc == 2, f"空大纲应 exit=2，得 {rc}"
    return "缺文件 exit=1、空大纲 exit=2"


def main():
    global TMP, VERBOSE
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="", help="只跑指定模块，逗号分隔（html,json,svg）")
    ap.add_argument("--keep", action="store_true", help="保留临时目录")
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()
    VERBOSE = args.verbose

    print(f"SKILL 根目录：{ROOT}")
    TMP = Path(tempfile.mkdtemp(prefix="mindmap-skill-tests-"))
    if not args.keep:
        import atexit
        atexit.register(lambda: shutil.rmtree(TMP, ignore_errors=True))
    print(f"临时目录：{TMP}")

    tests_all = [
        ("md", "html离线", test_html_basic),
        ("md", "html_cdn模式", test_html_cdn_mode),
        ("md", "html_math", test_html_math),
        ("md", "html渲染器", test_html_renderer),
        ("md", "转义_脚本标签", test_html_escape),
        ("md", "html选项", test_html_options),
        ("md", "json层级", test_json_levels),
        ("md", "json围栏", test_json_fences),
        ("md", "json_frontmatter与内联", test_json_frontmatter_inline),
        ("md", "json_markmap格式", test_json_markmap_format),
        ("md", "svg合法", test_svg_valid),
        ("md", "解析_行内富文本", test_parser_inline_segments),
        ("md", "解析_任务列表", test_parser_checkbox),
        ("md", "解析_表格", test_parser_table),
        ("md", "错误路径", test_errors),
    ]
    only = {m.strip() for m in args.only.split(",") if m.strip()}
    selected = tests_all if not only else [t for t in tests_all if t[0] in only]

    print("\n[mindmap 测试]")
    for mod, name, fn in selected:
        record(mod, name, fn)

    print("\n" + "=" * 60)
    n_pass = sum(1 for r in RESULTS if r[0] == "PASS")
    n_skip = sum(1 for r in RESULTS if r[0] == "SKIP")
    n_fail = sum(1 for r in RESULTS if r[0] == "FAIL")
    for status, mod, name, detail in RESULTS:
        mark = {"PASS": "[PASS]", "SKIP": "[SKIP]", "FAIL": "[FAIL]"}[status]
        print(f"  {mark} {mod}/{name}" + (f" — {detail}" if detail else ""))
    print("=" * 60)
    print(f"总计 {len(RESULTS)}：PASS {n_pass} / SKIP {n_skip} / FAIL {n_fail}")
    sys.exit(1 if n_fail else 0)


if __name__ == "__main__":
    main()
