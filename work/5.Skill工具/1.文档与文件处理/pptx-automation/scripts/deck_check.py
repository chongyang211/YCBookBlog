#!/usr/bin/env python3
"""deck_check：演示文稿结构与常见损坏模式检查（无 XSD，纯结构规则）。

用法：
    python3 deck_check.py deck.pptx [--original src.pptx]

--original：模板衍生的文稿用它声明模板来源。模板自身的历史问题会被
基线过滤（比对两份文稿的同名规则命中），只报告"你引入的问题"。
输出每条「错误/警告」附修复建议；全部通过打印「通过」并以 0 退出。
"""
import argparse
import re
import sys
import zipfile

import defusedxml.minidom as safeminidom

NS_P = "http://schemas.openxmlformats.org/presentationml/2006/main"
NS_R = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
RELS = "http://schemas.openxmlformats.org/package/2006/relationships"


class Report:
    def __init__(self):
        self.items = []  # (level, part, msg, fix)

    def error(self, part, msg, fix):
        self.items.append(("错误", part, msg, fix))

    def warn(self, part, msg, fix):
        self.items.append(("警告", part, msg, fix))

    def dump(self, baseline_parts=None):
        items = self.items
        if baseline_parts:
            base_set = {(l, p, m) for (l, p, m, _) in baseline_parts}
            items = [it for it in items if (it[0], it[1], it[2]) not in base_set]
        if not items:
            print("通过：未发现结构或内容问题。")
            return 0
        for level, part, msg, fix in items:
            print("[%s] %s\n  问题：%s\n  修复：%s" % (level, part, msg, fix))
        errs = sum(1 for it in items if it[0] == "错误")
        print("共 %d 错误 / %d 警告" % (errs, len(items) - errs))
        return 1


def _parse(zf, name):
    return safeminidom.parseString(zf.read(name))


def _rels_map(zf, rels_name):
    """返回 {rId: target}；rels 文件不存在返回 None。"""
    try:
        doc = _parse(zf, rels_name)
    except KeyError:
        return None
    out = {}
    for rel in doc.getElementsByTagName("Relationship"):
        out[rel.getAttribute("Id")] = rel.getAttribute("Target")
    return out


def _iter_parts(zf):
    for n in zf.namelist():
        if n.endswith((".xml", ".rels")):
            yield n


def check_zip(zf, rep):
    bad = zf.testzip()
    if bad is not None:
        rep.error("(zip)", "成员 %s CRC 校验失败" % bad, "文件传输损坏，重新获取或重新生成")


def check_wellformed(zf, rep):
    for name in _iter_parts(zf):
        try:
            safeminidom.parseString(zf.read(name))
        except Exception as e:
            rep.error(name, "XML 解析失败：%s" % e,
                      "该部件已损坏。若为生成产物，修生成器后重建；不要手改打包后的 XML")


def check_content_types(zf, rep):
    try:
        doc = _parse(zf, "[Content_Types].xml")
    except KeyError:
        rep.error("[Content_Types].xml", "缺少内容类型声明", "重建包，确保第一部件为 [Content_Types].xml")
        return
    overrides = {o.getAttribute("PartName") for o in doc.getElementsByTagName("Override")}
    for name in zf.namelist():
        if re.match(r"^ppt/slides/slide\d+\.xml$", name) and ("/" + name) not in overrides:
            rep.error("[Content_Types].xml", "页面 %s 未声明内容类型" % name,
                      "补 Override 或用打包脚本重建")


def check_presentation(zf, rep):
    names = zf.namelist()
    try:
        pres = _parse(zf, "ppt/presentation.xml")
    except KeyError:
        rep.error("ppt/presentation.xml", "缺少 presentation.xml", "这不是有效的 pptx 包结构，重建")
        return
    rels = _rels_map(zf, "ppt/_rels/presentation.xml.rels") or {}

    sld_lst = pres.getElementsByTagNameNS(NS_P, "sldIdLst")
    slides = sorted([n for n in names if re.match(r"^ppt/slides/slide\d+\.xml$", n)],
                    key=lambda s: int(re.search(r"(\d+)", s).group(1)))
    if not sld_lst:
        rep.error("ppt/presentation.xml", "缺少 sldIdLst", "重建；不要手写 presentation.xml")
        return
    ids = [c for c in sld_lst[0].childNodes if c.nodeType == 1]
    if len(ids) != len(slides):
        rep.error("ppt/presentation.xml",
                  "sldIdLst 有 %d 项，但包内有 %d 个页面部件" % (len(ids), len(slides)),
                  "增删页必须同时改 sldIdLst、presentation.xml.rels 与 [Content_Types].xml；"
                  "用 slide_dup/slide_clean 脚本保持三方一致")
    for c in ids:
        rid = c.getAttributeNS(NS_R, "id") or c.getAttribute("r:id")
        tgt = rels.get(rid)
        if tgt is None:
            rep.error("ppt/presentation.xml", "sldId 引用的 %s 在 rels 中不存在" % rid,
                      "rels 被删改过，重新登记该关系")
            continue
        norm = "ppt/" + tgt.lstrip("/") if not tgt.startswith("slides") else "ppt/" + tgt
        norm = norm.replace("ppt/../", "")
        if norm not in names:
            rep.error("ppt/_rels/presentation.xml.rels",
                      "rId %s 指向不存在的 %s" % (rid, tgt), "清理悬空关系或补回缺失部件")

    # pptxgenjs 特有约定：notesMasterIdLst 紧跟 sldIdLst，重排会整包打不开
    order = [c.tagName for c in pres.documentElement.childNodes if c.nodeType == 1]
    if "p:notesMasterIdLst" in order and "p:sldIdLst" in order:
        if order.index("p:notesMasterIdLst") < order.index("p:sldIdLst"):
            rep.error("ppt/presentation.xml",
                      "notesMasterIdLst 出现在 sldIdLst 之前",
                      "绝不动 <p:presentation> 的子元素顺序；恢复生成器输出的原始顺序")

    # 每页必须有版式关系
    for s in slides:
        rels_name = "ppt/slides/_rels/%s.rels" % s.split("/")[-1]
        sm = _rels_map(zf, rels_name)
        if sm is None:
            rep.error(rels_name, "页面缺 rels 文件", "每页必须有指向 slideLayout 的关系，用打包脚本重建")
        elif not any("slideLayout" in t for t in sm.values()):
            rep.error(rels_name, "页面没有指向版式的关系", "补一条 slideLayout 关系")


def check_slide_xml(zf, rep):
    for name in [n for n in zf.namelist() if re.match(r"^ppt/(slides|slideLayouts|slideMasters)/[^/]+\.xml$", n)]:
        xml = zf.read(name).decode("utf-8", "replace")
        for m in re.finditer(r'<a:srgbClr val="#', xml):
            rep.error(name, "颜色值带 #（%d 处）" % xml.count('val="#'),
                      "OOXML 色值是不带 # 的 6 位十六进制；修生成器颜色写法")
            break
        for m in re.finditer(r'<a:srgbClr val="([0-9A-Fa-f]{8})"', xml):
            rep.error(name, "8 位十六进制色值 %s" % m.group(1),
                      "透明度不能烘进色值：填充/图片用 transparency，阴影用 opacity")


C_NS = "http://schemas.openxmlformats.org/drawingml/2006/chart"


def check_charts(zf, rep):
    for name in [n for n in zf.namelist() if re.match(r"^ppt/charts/chart\d+\.xml$", n)]:
        xml = zf.read(name).decode("utf-8", "replace")
        if (re.search(r'<c:grouping val="stacked"', xml)
                and re.search(r'<c:dLblPos val="outEnd"', xml)):
            rep.error(name, "堆叠图使用了 outEnd 标签位",
                      "堆叠柱/条形图 dataLabelPosition 只能是 ctr/inEnd/inBase")
        # 轴 id 规则：pptxgenjs 单图表会多写一个未使用的第三 axId（PowerPoint 容忍），
        # 不能一见到「引用了未声明的 id」就报错。真正的损坏只发生在组合图：
        # 第二个图表组引用了从未声明的轴（漏给 valAxes/catAxes）。
        try:
            doc = safeminidom.parseString(zf.read(name))
        except Exception:
            continue
        declared, referenced = set(), set()
        groups = []
        for ax in doc.getElementsByTagNameNS(C_NS, "axId"):
            parent = getattr(ax.parentNode, "localName", "")
            if parent in ("catAx", "valAx", "dateAx", "serAx"):
                declared.add(ax.getAttribute("val"))
            else:
                referenced.add(ax.getAttribute("val"))
                if parent.endswith("Chart") and parent not in groups:
                    groups.append(parent)
        undeclared = referenced - declared
        if len(declared) < 2:
            rep.error(name, "图表缺少 catAx/valAx 轴声明", "重建图表，检查生成器是否完整写出坐标轴")
        elif len(groups) > 1 and undeclared:
            rep.error(name, "组合图引用了未声明的轴 id：%s" % ", ".join(sorted(undeclared)),
                      "双轴组合图需在图表选项同时给 valAxes 与 catAxes（各两项），"
                      "否则 PowerPoint 丢弃该图表并报文件损坏")


def check_rels_dup(zf, rep):
    for name in [n for n in zf.namelist() if n.endswith(".rels")]:
        doc = _parse(zf, name)
        ids = [r.getAttribute("Id") for r in doc.getElementsByTagName("Relationship")]
        dup = {i for i in ids if ids.count(i) > 1}
        if dup:
            rep.error(name, "关系 Id 重复：%s" % ", ".join(sorted(dup)), "合并重复关系，删除多余条目")


def run(path, original=None):
    rep = Report()
    base_report = None
    if original:
        with zipfile.ZipFile(original) as bz:
            base_rep = Report()
            _all_checks(bz, base_rep)
            base_report = base_rep.items
    with zipfile.ZipFile(path) as zf:
        _all_checks(zf, rep)
    return rep.dump(base_report)


def _all_checks(zf, rep):
    check_zip(zf, rep)
    check_wellformed(zf, rep)
    check_content_types(zf, rep)
    check_presentation(zf, rep)
    check_slide_xml(zf, rep)
    check_charts(zf, rep)
    check_rels_dup(zf, rep)


def main():
    ap = argparse.ArgumentParser(description="pptx 结构与损坏模式检查")
    ap.add_argument("deck")
    ap.add_argument("--original", help="模板源文件：过滤模板自带的历史问题")
    a = ap.parse_args()
    try:
        sys.exit(run(a.deck, a.original))
    except zipfile.BadZipFile:
        print("错误：%s 不是有效的 zip（pptx 本质是 zip）" % a.deck, file=sys.stderr)
        sys.exit(2)


if __name__ == "__main__":
    main()
