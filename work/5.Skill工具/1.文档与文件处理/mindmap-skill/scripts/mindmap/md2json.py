#!/usr/bin/env python3
"""Markdown → 思维导图树 JSON。

--format detail：自研完整格式（level/type/children），适合再加工；
--format markmap：markmap 兼容结构 {content, children}，可直接喂给
markmap-view 等官方生态工具。
"""
import argparse
import json
import pathlib
import sys


def to_detail(node):
    out = {"content": node["content"], "level": node["level"],
           "type": node["type"],
           "children": [to_detail(c) for c in node["children"]]}
    if "checked" in node:
        out["checked"] = node["checked"]
    return out


def to_markmap(node):
    return {"content": node["content"],
            "children": [to_markmap(c) for c in node["children"]]}


def main():
    ap = argparse.ArgumentParser(description="Markdown 转思维导图树 JSON")
    ap.add_argument("input", help="输入 .md 文件")
    ap.add_argument("output", nargs="?", help="输出 .json 路径（默认同名 .json）")
    ap.add_argument("--format", choices=("detail", "markmap"), default="detail",
                    help="输出格式（默认 detail；markmap 为官方兼容结构）")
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
    out = pathlib.Path(args.output) if args.output else src.with_suffix(".json")

    tree = parse_markdown(src.read_text(encoding="utf-8"))
    data = to_markmap(tree) if args.format == "markmap" else to_detail(tree)
    out.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n",
                   encoding="utf-8")
    print(f"✓ 已生成 {out}（format={args.format}）")


if __name__ == "__main__":
    main()
