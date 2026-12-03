#!/usr/bin/env python3
"""slide_clean：清理解包目录里的孤儿页面与无引用媒体。

用法：
    python3 slide_clean.py unpacked/

规则：
    1. 以 ppt/presentation.xml 的 sldIdLst 为准，删除未登记的 slideN.xml
       （含其 rels、[Content_Types] Override、presentation.xml.rels 条目）；
    2. 第二遍扫描其余 rels 引用，删除没有任何 rels 指向的媒体/图表/嵌入部件。
"""
import argparse
import os
import re
import sys

import defusedxml.minidom as safeminidom

NS_P = "http://schemas.openxmlformats.org/presentationml/2006/main"
NS_R = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
NS_REL = "http://schemas.openxmlformats.org/package/2006/relationships"
NS_CT = "http://schemas.openxmlformats.org/package/2006/content-types"


def _walk(root):
    out = []
    for base, _, files in os.walk(root):
        for fn in files:
            out.append(os.path.relpath(os.path.join(base, fn), root).replace(os.sep, "/"))
    return out


def _xml_remove(doc, tag, attr, value, ns=None):
    for el in doc.getElementsByTagNameNS(ns, tag) if ns else doc.getElementsByTagName(tag):
        if el.getAttribute(attr) == value:
            el.parentNode.removeChild(el)
            return True
    return False


def clean(root):
    parts = _walk(root)
    removed = []

    pres_path = os.path.join(root, "ppt", "presentation.xml")
    pres = safeminidom.parse(pres_path)
    keep_rids = set()
    lst = pres.getElementsByTagNameNS(NS_P, "sldIdLst")
    if lst:
        for s in lst[0].getElementsByTagNameNS(NS_P, "sldId"):
            keep_rids.add(s.getAttributeNS(NS_R, "id") or s.getAttribute("r:id"))
    else:
        print("警告：presentation.xml 缺 sldIdLst，跳过页面清理", file=sys.stderr)
        keep_rids = None

    prels_path = os.path.join(root, "ppt", "_rels", "presentation.xml.rels")
    prels = safeminidom.parse(prels_path)
    slide_rid2tgt = {}
    for r in prels.getElementsByTagName("Relationship"):
        if r.getAttribute("Type").endswith("/slide"):
            slide_rid2tgt[r.getAttribute("Id")] = r.getAttribute("Target")

    # 1) 页面级清理
    if keep_rids is not None:
        for rid, tgt in list(slide_rid2tgt.items()):
            if rid in keep_rids:
                continue
            part = "ppt/" + tgt
            if part in parts:
                os.remove(os.path.join(root, part))
                removed.append(part)
                rels = os.path.join(root, "ppt", "slides", "_rels", os.path.basename(part) + ".rels")
                if os.path.exists(rels):
                    os.remove(rels)
                    removed.append(rels)
                ct_path = os.path.join(root, "[Content_Types].xml")
                ct = safeminidom.parse(ct_path)
                _xml_remove(ct, "Override", "PartName", "/" + part, NS_CT)
                with open(ct_path, "wb") as f:
                    f.write(ct.toxml(encoding="UTF-8"))
            _xml_remove(prels, "Relationship", "Id", rid)
    with open(prels_path, "wb") as f:
        f.write(prels.toxml(encoding="UTF-8"))

    # 2) 媒体/图表级清理：收集所有存留 rels 指向的部件
    referenced = set()
    for name in _walk(root):
        if not name.endswith(".rels"):
            continue
        doc = safeminidom.parse(os.path.join(root, name))
        base_dir = os.path.dirname(os.path.dirname(name))  # xxx/_rels -> xxx
        for r in doc.getElementsByTagName("Relationship"):
            if r.getAttribute("TargetMode") == "External":
                continue
            tgt = r.getAttribute("Target")
            full = os.path.normpath(os.path.join(root, base_dir, tgt)).replace(os.sep, "/")
            referenced.add(os.path.relpath(full, root).replace(os.sep, "/"))
    deletable_dirs = ("ppt/media/", "ppt/charts/", "ppt/embeddings/")
    # rels 文件按「部件名 + .rels」约定寻址，不出现在任何关系目标里，一律保留
    for name in _walk(root):
        if (name.endswith(".rels") or not name.startswith(deletable_dirs)
                or name in referenced):
            continue
        os.remove(os.path.join(root, name))
        removed.append(name)

    for r in removed:
        print("Removed %s" % r)
    if not removed:
        print("没有需要清理的孤儿部件。")
    return 0


def main():
    ap = argparse.ArgumentParser(description="清理解包目录中的孤儿页面与无引用媒体")
    ap.add_argument("unpacked_dir")
    a = ap.parse_args()
    if not os.path.isdir(a.unpacked_dir):
        print("不是目录：%s" % a.unpacked_dir, file=sys.stderr)
        sys.exit(2)
    sys.exit(clean(a.unpacked_dir))


if __name__ == "__main__":
    main()
