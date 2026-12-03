#!/usr/bin/env python3
"""slide_dup：复制一页幻灯片（自动完成包内登记）。

用法（解包目录模式）：
    python3 slide_dup.py unpacked/ slide2.xml [--after slide5.xml]

用法（文件模式，直接产出新 pptx）：
    python3 slide_dup.py deck.pptx slide2.xml -o out.pptx [--after slide5.xml]

不做的事：复制页仍*引用*源页的图表/SmartArt/嵌入对象（不是克隆），
改其中一页的图表会连带另一页——需要独立图表时先在源页上改，再复制。
"""
import argparse
import os
import re
import shutil
import sys
import tempfile
import zipfile

import defusedxml.minidom as safeminidom

NS_P = "http://schemas.openxmlformats.org/presentationml/2006/main"
NS_R = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
NS_REL = "http://schemas.openxmlformats.org/package/2006/relationships"
NS_CT = "http://schemas.openxmlformats.org/package/2006/content-types"


def _next_slide_no(names):
    nums = [int(re.search(r"slide(\d+)\.xml$", n).group(1))
            for n in names if re.match(r"^ppt/slides/slide\d+\.xml$", n)]
    return max(nums) + 1 if nums else 1


def dup_in_dir(root, src_name, after_name=None):
    slides_dir = os.path.join(root, "ppt", "slides")
    src_name = os.path.basename(src_name)
    src_path = os.path.join(slides_dir, src_name)
    if not os.path.exists(src_path):
        print("源页不存在：%s" % src_path, file=sys.stderr)
        return None, None
    n = _next_slide_no(_walk(root))
    dst_name = "slide%d.xml" % n

    # 1) 页面 XML 与其 rels 原样复制（rels 里的相对目标 ../media 等仍然有效）
    shutil.copy2(src_path, os.path.join(slides_dir, dst_name))
    src_rels = os.path.join(slides_dir, "_rels", src_name + ".rels")
    if os.path.exists(src_rels):
        os.makedirs(os.path.join(slides_dir, "_rels"), exist_ok=True)
        shutil.copy2(src_rels, os.path.join(slides_dir, "_rels", dst_name + ".rels"))

    # 2) [Content_Types].xml 补 Override
    ct_path = os.path.join(root, "[Content_Types].xml")
    ct = safeminidom.parse(ct_path)
    part = "/ppt/slides/" + dst_name
    if not any(o.getAttribute("PartName") == part
               for o in ct.getElementsByTagNameNS(NS_CT, "Override")):
        ov = ct.createElementNS(NS_CT, "Override")
        ov.setAttribute("PartName", part)
        ov.setAttribute("ContentType",
                        "application/vnd.openxmlformats-officedocument.presentationml.slide+xml")
        ct.documentElement.appendChild(ov)
        with open(ct_path, "wb") as f:
            f.write(ct.toxml(encoding="UTF-8"))

    # 3) presentation.xml.rels 登记关系
    prels_path = os.path.join(root, "ppt", "_rels", "presentation.xml.rels")
    prels = safeminidom.parse(prels_path)
    rids = [int(r.getAttribute("Id")[3:]) for r in prels.getElementsByTagName("Relationship")
            if r.getAttribute("Id").startswith("rId")]
    new_rid = "rId%d" % (max(rids) + 1 if rids else 1)
    rel = prels.createElementNS(NS_REL, "Relationship")
    rel.setAttribute("Id", new_rid)
    rel.setAttribute("Type", "http://schemas.openxmlformats.org/officeDocument/2006/"
                             "relationships/slide")
    rel.setAttribute("Target", "slides/" + dst_name)
    prels.documentElement.appendChild(rel)
    with open(prels_path, "wb") as f:
        f.write(prels.toxml(encoding="UTF-8"))

    # 4) presentation.xml 的 sldIdLst 插入（默认追加到末尾）
    pres_path = os.path.join(root, "ppt", "presentation.xml")
    pres = safeminidom.parse(pres_path)
    lst = pres.getElementsByTagNameNS(NS_P, "sldIdLst")[0]
    # 建 目标页->rId 反查表
    tgt2rid = {}
    for r in prels.getElementsByTagName("Relationship"):
        tgt2rid[r.getAttribute("Target")] = r.getAttribute("Id")
    sld_ids = [int(s.getAttribute("id")) for s in lst.getElementsByTagNameNS(NS_P, "sldId")]
    sld = pres.createElementNS(NS_P, "p:sldId")
    sld.setAttribute("id", str((max(sld_ids) + 1) if sld_ids else 256))
    sld.setAttributeNS(NS_R, "r:id", new_rid)
    inserted = False
    if after_name:
        rid_after = tgt2rid.get("slides/" + os.path.basename(after_name))
        if rid_after:
            for node in lst.getElementsByTagNameNS(NS_P, "sldId"):
                if node.getAttributeNS(NS_R, "id") or node.getAttribute("r:id") == rid_after:
                    nxt = node.nextSibling
                    while nxt is not None and nxt.nodeType != 1:
                        nxt = nxt.nextSibling
                    lst.insertBefore(sld, nxt)
                    inserted = True
                    break
    if not inserted:
        lst.appendChild(sld)
    with open(pres_path, "wb") as f:
        f.write(pres.toxml(encoding="UTF-8"))

    dst_rel = "ppt/slides/" + dst_name
    print("Created %s from %s（rId=%s）" % (dst_rel, src_name, new_rid))
    return dst_rel, new_rid


def _walk(root):
    out = []
    for base, _, files in os.walk(root):
        for fn in files:
            out.append(os.path.relpath(os.path.join(base, fn), root).replace(os.sep, "/"))
    return out


def repack(root, out_path):
    if os.path.exists(out_path):
        os.remove(out_path)
    with zipfile.ZipFile(out_path, "w", zipfile.ZIP_DEFLATED) as z:
        for rel in _walk(root):
            z.write(os.path.join(root, rel), rel)


def main():
    ap = argparse.ArgumentParser(description="复制一页幻灯片并完成包内登记")
    ap.add_argument("target")
    ap.add_argument("src_slide")
    ap.add_argument("--after", help="插到该页之后（默认追加到末尾）")
    ap.add_argument("-o", "--out", help="文件模式输出；缺省为解包目录模式")
    a = ap.parse_args()
    if a.out:
        tmp = tempfile.mkdtemp()
        with zipfile.ZipFile(a.target) as z:
            z.extractall(tmp)
        dup_in_dir(tmp, a.src_slide, a.after)
        repack(tmp, a.out)
        shutil.rmtree(tmp)
        print("已输出 %s" % a.out)
    else:
        if not os.path.isdir(a.target):
            print("目录模式需要解包目录：%s" % a.target, file=sys.stderr)
            sys.exit(2)
        dup_in_dir(a.target, a.src_slide, a.after)


if __name__ == "__main__":
    main()
