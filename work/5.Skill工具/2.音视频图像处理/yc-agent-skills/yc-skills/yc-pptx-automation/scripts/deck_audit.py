#!/usr/bin/env python3
"""检查 .pptx 包结构与页面登记。仅使用 Python 标准库。"""

import argparse
import re
import sys
import tempfile
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

P_NS = "{http://schemas.openxmlformats.org/presentationml/2006/main}"
REQUIRED = [
    "[Content_Types].xml",
    "ppt/presentation.xml",
    "ppt/_rels/presentation.xml.rels",
]
SLIDE_RE = re.compile(r"ppt/slides/slide(\d+)\.xml$")
HEX8_RE = re.compile(r'srgbClr val="[0-9A-Fa-f]{8}"')
HASH_RE = re.compile(r'srgbClr val="#[0-9A-Fa-f]{6}"')


def audit(path):
    issues = []
    info = {"file": str(path), "slides": 0, "declared_ids": 0, "xml_parts": 0}
    try:
        with zipfile.ZipFile(path) as zf:
            names = zf.namelist()
            for part in REQUIRED:
                if part not in names:
                    issues.append("缺少必需部件：" + part)
            slides = sorted(
                (n for n in names if SLIDE_RE.fullmatch(n)),
                key=lambda n: int(SLIDE_RE.search(n).group(1)),
            )
            info["slides"] = len(slides)
            if not slides:
                issues.append("包内没有任何页面文件")

            for slide in slides:
                rel = slide.replace("ppt/slides/", "ppt/slides/_rels/") + ".rels"
                if rel not in names:
                    issues.append("页面缺少关系文件：" + rel)

            if "ppt/presentation.xml" in names:
                try:
                    root = ET.fromstring(zf.read("ppt/presentation.xml"))
                    ids = root.findall(".//" + P_NS + "sldId")
                    info["declared_ids"] = len(ids)
                    if len(ids) != len(slides):
                        issues.append(
                            "页面登记数不一致：声明 {} 个，实际 {} 个".format(len(ids), len(slides)))
                except ET.ParseError as exc:
                    issues.append("presentation.xml 无法解析：" + str(exc))

            for name in names:
                if not (name.endswith(".xml") or name.endswith(".rels")):
                    continue
                data = zf.read(name)
                info["xml_parts"] += 1
                try:
                    ET.fromstring(data)
                except ET.ParseError as exc:
                    issues.append("XML 解析失败 {}：{}".format(name, exc))
                text = data.decode("utf-8", "ignore")
                if HEX8_RE.search(text) or HASH_RE.search(text):
                    issues.append("发现危险色值写法：" + name)
                if re.search(r"sk-[A-Za-z0-9]{16,}|BEGIN (RSA |)PRIVATE KEY", text):
                    issues.append("疑似密钥残留：" + name)

            if any(n.endswith(".env") or n.endswith("credentials.json") for n in names):
                issues.append("包内含凭据类文件")

    except zipfile.BadZipFile:
        issues.append("不是有效的 zip / pptx 包")
    except OSError as exc:
        issues.append("无法读取文件：" + str(exc))
    return info, issues


def make_fixture(path):
    ct = ('<?xml version="1.0"?>'
          '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
          '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
          '<Default Extension="xml" ContentType="application/xml"/>'
          '<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>'
          '<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>'
          '</Types>')
    pres = ('<?xml version="1.0"?>'
            '<p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
            '<p:sldIdLst><p:sldId id="256" r:id="rId2"/></p:sldIdLst>'
            '</p:presentation>')
    rels = ('<?xml version="1.0"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" '
            'Target="slides/slide1.xml"/></Relationships>')
    slide = ('<?xml version="1.0"?>'
             '<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">'
             '<p:cSld><p:spTree/></p:cSld></p:sld>')
    slide_rels = ('<?xml version="1.0"?>'
                  '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"/>')
    with zipfile.ZipFile(path, "w") as zf:
        zf.writestr("[Content_Types].xml", ct)
        zf.writestr("ppt/presentation.xml", pres)
        zf.writestr("ppt/_rels/presentation.xml.rels", rels)
        zf.writestr("ppt/slides/slide1.xml", slide)
        zf.writestr("ppt/slides/_rels/slide1.xml.rels", slide_rels)


def report(info, issues):
    print("检查文件：" + info["file"])
    print("  页面 {} 个 / 声明登记 {} 个 / XML 部件 {} 个".format(
        info["slides"], info["declared_ids"], info["xml_parts"]))
    if issues:
        print("  未通过，共 {} 项：".format(len(issues)))
        for item in issues:
            print("    - " + item)
        return 1
    print("  通过：包结构与页面登记一致，未发现危险色值与密钥残留")
    return 0


def main():
    ap = argparse.ArgumentParser(description="检查 pptx 包结构与页面登记")
    ap.add_argument("file", nargs="?", help="待检查的 .pptx 文件")
    ap.add_argument("--self-test", action="store_true", help="生成最小样例并自测")
    args = ap.parse_args()
    if args.self_test:
        with tempfile.TemporaryDirectory() as tmp:
            fixture = Path(tmp) / "fixture.pptx"
            make_fixture(fixture)
            info, issues = audit(fixture)
            print("[自测] 已生成最小 pptx 样例")
            return report(info, issues)
    if not args.file:
        ap.error("需要 <file.pptx> 或 --self-test")
    info, issues = audit(Path(args.file))
    return report(info, issues)


if __name__ == "__main__":
    sys.exit(main())
