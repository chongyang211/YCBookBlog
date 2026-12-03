#!/usr/bin/env python3
"""deck_theme：把自研主题（配色 + 字体）写进演示文稿主题部件。

用法：
    python3 deck_theme.py deck.pptx theme.json [-o out.pptx]

theme.json 格式：
    {
      "name": "中式商务",
      "fonts": {"major": "微软雅黑", "minor": "微软雅黑"},
      "colors": {"dk1": "212121", "lt1": "FFFFFF", "dk2": "36454F",
                 "lt2": "F2F2F2", "accent1": "1E2761", ... "folHlink": "8496B0"}
    }

不带 -o 时原地改写输入文件。改写后建议跑 deck_check 复核。
"""
import argparse
import json
import shutil
import sys
import zipfile

import defusedxml.minidom as safeminidom

A_NS = "http://schemas.openxmlformats.org/drawingml/2006/main"
SCHEME_ORDER = ["dk1", "lt1", "dk2", "lt2", "accent1", "accent2", "accent3",
                "accent4", "accent5", "accent6", "hlink", "folHlink"]


def _patch_theme(doc, theme):
    applied = []
    for scheme in doc.getElementsByTagNameNS(A_NS, "clrScheme"):
        name = scheme.getAttribute("name")
        for key in SCHEME_ORDER:
            if key not in theme["colors"]:
                continue
            nodes = scheme.getElementsByTagNameNS(A_NS, key)
            if not nodes:
                continue
            node = nodes[0]
            # 清掉 sysClr/srgbClr 旧值，统一写成 srgbClr
            for child in list(node.childNodes):
                if child.nodeType == 1:
                    node.removeChild(child)
            srgb = doc.createElementNS(A_NS, "a:srgbClr")
            srgb.setAttribute("val", theme["colors"][key])
            node.appendChild(srgb)
            applied.append(key)
        if name is not None:
            scheme.setAttribute("name", theme.get("name", name))
    for tag, font_key in (("majorFont", "major"), ("minorFont", "minor")):
        fonts = theme.get("fonts", {})
        if font_key not in fonts:
            continue
        for parent in doc.getElementsByTagNameNS(A_NS, tag):
            latins = parent.getElementsByTagNameNS(A_NS, "latin")
            if latins:
                latins[0].setAttribute("typeface", fonts[font_key])
    return applied


def rewrite(src, theme_path, dst=None):
    dst = dst or src
    with open(theme_path, encoding="utf-8") as f:
        theme = json.load(f)
    # 允许直接传场景 JSON（templates/scenes/*.json），自动取其中的 theme 节点
    if "theme" in theme:
        theme = theme["theme"]
    if "colors" not in theme:
        print("JSON 缺 colors 字段（若传的是场景 JSON，应含 theme.colors）", file=sys.stderr)
        return 2
    with zipfile.ZipFile(src) as zin:
        theme_parts = [n for n in zin.namelist()
                       if n.startswith("ppt/theme/theme") and n.endswith(".xml")]
        if not theme_parts:
            print("包内没有主题部件（ppt/theme/themeN.xml）", file=sys.stderr)
            return 2
        patched = {}
        for name in theme_parts:
            doc = safeminidom.parseString(zin.read(name))
            applied = _patch_theme(doc, theme)
            patched[name] = doc.toxml()
        tmp = dst + ".tmp"
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as zout:
            for item in zin.infolist():
                data = patched[item.filename].encode("utf-8") \
                    if item.filename in patched else zin.read(item.filename)
                zout.writestr(item, data)
    shutil.move(tmp, dst)
    print("已写入主题「%s」到 %s（覆盖 %d 个主题部件，颜色项：%s）"
          % (theme.get("name", "?"), dst, len(patched), ", ".join(applied)))
    return 0


def main():
    ap = argparse.ArgumentParser(description="把主题 JSON 写进 pptx 主题部件")
    ap.add_argument("deck")
    ap.add_argument("theme_json")
    ap.add_argument("-o", "--out", help="输出文件（默认原地改写）")
    a = ap.parse_args()
    try:
        sys.exit(rewrite(a.deck, a.theme_json, a.out))
    except zipfile.BadZipFile:
        print("错误：%s 不是有效的 pptx" % a.deck, file=sys.stderr)
        sys.exit(2)


if __name__ == "__main__":
    main()
