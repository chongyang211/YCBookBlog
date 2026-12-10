#!/usr/bin/env python3
"""office-skill 自动化测试（模拟多场景，依赖缺失自动跳过）。

用法：
    python3 tests/run_tests.py                 # 全量跑
    python3 tests/run_tests.py --only md,pdf   # 只跑指定模块
    python3 tests/run_tests.py --keep          # 保留临时目录便于调试
    python3 tests/run_tests.py --verbose       # 打印子进程输出

结果：PASS / SKIP（缺依赖，附原因）/ FAIL；全部通过退出码 0，有失败退出码 1。

设计说明：
- 不依赖仓库内置样本文件，所有 fixture 在临时目录运行时生成，跑完即清（--keep 除外）；
- 每个测试独立 try/except，一个失败不影响后续；
- 依赖探测一次完成，缺什么在汇总里写清楚怎么补。
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPTS = ROOT / "scripts"
TMP = None
VERBOSE = False

RESULTS = []  # (module, name, status, detail)


# ---------- 基础设施 ----------

def probe(module_name):
    try:
        __import__(module_name)
        return True, None
    except Exception:
        return False, module_name


def which(name):
    from shutil import which as _w
    return _w(name) is not None


def run(cmd, cwd=None, check=True, timeout=120):
    """跑子进程，返回 (returncode, stdout+stderr)。check=True 时非零抛 AssertionError。"""
    if VERBOSE:
        print(f"    $ {' '.join(str(c) for c in cmd)}")
    p = subprocess.run([str(c) for c in cmd], cwd=cwd, timeout=timeout,
                       capture_output=True, text=True, errors="replace")
    if check and p.returncode != 0:
        raise AssertionError(f"exit={p.returncode}\n{p.stdout}\n{p.stderr}")
    return p.returncode, p.stdout + p.stderr


def record(module, name, fn, skip_reason=None):
    """执行单个测试并记录结果。skip_reason 给出则直接 SKIP。"""
    if skip_reason:
        RESULTS.append((module, name, "SKIP", skip_reason))
        print(f"  SKIP  {module}/{name}: {skip_reason}")
        return
    try:
        detail = fn() or ""
        RESULTS.append((module, name, "PASS", detail))
        print(f"  PASS  {module}/{name} {detail}")
    except Exception as e:
        msg = str(e).strip().splitlines()
        RESULTS.append((module, name, "FAIL", " | ".join(msg[:4])))
        print(f"  FAIL  {module}/{name}: {' | '.join(msg[:4])}")


def unpack(src, dst):
    with zipfile.ZipFile(src) as z:
        z.extractall(dst)
    return Path(dst)


def rezip(unpacked_dir, out_path):
    out = Path(out_path)
    if out.exists():
        out.unlink()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(Path(unpacked_dir).rglob("*")):
            if f.is_file():
                z.write(f, f.relative_to(unpacked_dir).as_posix())
    return out


# ---------- fixture 生成器 ----------

def make_minimal_docx(path):
    """纯 stdlib 构造最小可用 docx（足够 merge_runs / comment / validate 流程）。"""
    W = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
    document = f"""<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:document xmlns:w="{W}">
  <w:body>
    <w:p><w:r><w:t>Hello Office Skill</w:t></w:r></w:p>
    <w:p><w:r><w:t>Second paragraph for testing.</w:t></w:r></w:p>
    <w:sectPr/>
  </w:body>
</w:document>"""
    content_types = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>
</Types>"""
    rels = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>
</Relationships>"""
    with zipfile.ZipFile(path, "w") as z:
        z.writestr("[Content_Types].xml", content_types)
        z.writestr("_rels/.rels", rels)
        z.writestr("word/document.xml", document)


def make_sample_xlsx(path):
    """openpyxl 生成带公式的双 sheet 工作簿。"""
    import openpyxl
    wb = openpyxl.Workbook()
    ws = wb.active
    ws.title = "数据"
    ws["A1"], ws["A2"], ws["A3"] = 10, 20, 30
    ws["B1"] = "=SUM(A1:A3)"
    ws["B2"] = '=INDEX(A1:A3,MATCH(20,A1:A3,0))'
    ws2 = wb.create_sheet("汇总")
    ws2["A1"] = "=数据!B1*2"
    wb.save(path)


def make_sample_pptx(path):
    """python-pptx 生成两页演示文稿（含标题与备注）。"""
    from pptx import Presentation
    prs = Presentation()
    s1 = prs.slides.add_slide(prs.slide_layouts[0])
    s1.shapes.title.text = "Office Skill 测试"
    s1.placeholders[1].text = "自动化测试首页"
    s1.notes_slide.notes_text_frame.text = "第一页备注"
    s2 = prs.slides.add_slide(prs.slide_layouts[5])
    s2.shapes.title.text = "第二页"
    s2.notes_slide.notes_text_frame.text = "第二页备注"
    prs.save(path)


def make_blank_pdfs(dirpath, count=2):
    """pypdf 生成空白页 PDF，返回路径列表。"""
    from pypdf import PdfWriter
    paths = []
    for i in range(count):
        p = Path(dirpath) / f"blank{i + 1}.pdf"
        w = PdfWriter()
        w.add_blank_page(width=595, height=842)  # A4 pt
        with open(p, "wb") as f:
            w.write(f)
        paths.append(p)
    return paths


# ---------- md 模块测试 ----------

def test_md_html():
    src = TMP / "page.html"
    src.write_text("""<html><head><title>测试页面</title>
<script>alert('x')</script><style>body{}</style></head>
<body><h1>标题一</h1><p>段落<b>加粗</b>内容</p>
<img src="lazy.gif" data-src="real.png"><a href="javascript:evil()">坏链接</a></body></html>""", encoding="utf-8")
    rc, out = run([sys.executable, "md_convert.py", src, "-o", TMP / "page.md"], cwd=SCRIPTS / "md")
    text = (TMP / "page.md").read_text(encoding="utf-8")
    assert "标题一" in text, text
    assert "alert" not in text, "script 未剔除"
    assert "javascript:" not in text, "javascript: 链接未丢弃"
    return "script/style 剔除、标题与正文保留"


def test_md_csv():
    src = TMP / "data.csv"
    src.write_text('名称,数量,备注\n产品A,3,"含逗号, 竖线|"\n产品B,5,普通\n', encoding="utf-8-sig")
    rc, out = run([sys.executable, "md_convert.py", src, "-o", TMP / "data.md"], cwd=SCRIPTS / "md")
    text = (TMP / "data.md").read_text(encoding="utf-8")
    assert "| 名称 | 数量 | 备注 |" in text, text
    assert "\\|" in text, "竖线未转义"
    assert "产品A" in text
    return "BOM 剥离、竖线转义"


def test_md_csv_gb18030():
    src = TMP / "gb.csv"
    src.write_text("名称,数量\n中文产品,7\n", encoding="gb18030")
    rc, out = run([sys.executable, "md_convert.py", src, "--encoding", "gb18030"], cwd=SCRIPTS / "md")
    assert "中文产品" in out, out
    return "gb18030 显式编码"


def test_md_plain_and_json():
    src = TMP / "note.txt"
    src.write_text("纯文本第一行\n第二行\n", encoding="utf-8")
    rc, out = run([sys.executable, "md_convert.py", src], cwd=SCRIPTS / "md")
    assert "纯文本第一行" in out
    src2 = TMP / "cfg.json"
    src2.write_text(json.dumps({"key": "值", "n": 1}, ensure_ascii=False), encoding="utf-8")
    rc, out = run([sys.executable, "md_convert.py", src2], cwd=SCRIPTS / "md")
    assert "值" in out, out
    return "txt/json 透传"


def test_md_ipynb():
    nb = {"cells": [
        {"cell_type": "markdown", "metadata": {}, "source": "# 笔记本标题"},
        {"cell_type": "code", "execution_count": 1, "metadata": {}, "outputs": [], "source": "print(1)"},
    ], "metadata": {}, "nbformat": 4, "nbformat_minor": 5}
    src = TMP / "book.ipynb"
    src.write_text(json.dumps(nb, ensure_ascii=False), encoding="utf-8")
    rc, out = run([sys.executable, "md_convert.py", src], cwd=SCRIPTS / "md")
    assert "笔记本标题" in out, out
    assert "```python" in out and "print(1)" in out, out
    return "markdown/code 单元转换"


def test_md_rss():
    src = TMP / "feed.xml"
    src.write_text("""<?xml version="1.0" encoding="UTF-8"?>
<rss version="2.0"><channel><title>测试订阅</title>
<item><title>文章一</title><description><p>正文<b>摘要</b></p></description></item>
</channel></rss>""", encoding="utf-8")
    rc, out = run([sys.executable, "md_convert.py", src], cwd=SCRIPTS / "md")
    assert "文章一" in out and "摘要" in out, out
    return "RSS 2.0 条目与正文"


def test_md_err_missing():
    rc, out = run([sys.executable, "md_convert.py", TMP / "不存在.md"], cwd=SCRIPTS / "md", check=False)
    assert rc == 1, f"期望退出码 1，得到 {rc}"
    return "缺文件 exit=1"


def test_md_err_unknown():
    src = TMP / "weird.xyz"
    src.write_bytes(bytes([0x00, 0x01, 0xFF, 0xFE, 0x00] * 20))
    rc, out = run([sys.executable, "md_convert.py", src], cwd=SCRIPTS / "md", check=False)
    assert rc == 3, f"期望退出码 3，得到 {rc}：{out[:200]}"
    return "未知格式 exit=3"


# ---------- docx 模块测试 ----------

def test_docx_merge_runs():
    make_minimal_docx(TMP / "in.docx")
    unpacked = unpack(TMP / "in.docx", TMP / "unpacked_docx")
    rc, out = run([sys.executable, "merge_runs.py", unpacked], cwd=SCRIPTS / "docx")
    assert (unpacked / "word" / "document.xml").exists()
    return "解包目录处理"


def test_docx_validate_pass():
    out = rezip(TMP / "unpacked_docx", TMP / "in_resaved.docx")
    rc, out_text = run([sys.executable, "office/validate.py", out, "--original", TMP / "in.docx"], cwd=SCRIPTS / "docx", check=False)
    assert rc == 0, f"validate 失败：{out_text[:500]}"
    return "schema 校验通过"


def test_docx_comment():
    rc, out = run([sys.executable, "comment.py", TMP / "in_resaved.docx", "测试批注内容", "-o", TMP / "annotated.docx"], cwd=SCRIPTS / "docx", check=False)
    assert rc == 0, out[:500]
    with zipfile.ZipFile(TMP / "annotated.docx") as z:
        names = z.namelist()
    assert any("comments.xml" in n for n in names), names
    return "批注部件已登记"


def test_docx_validate_fail_on_corrupt():
    bad = TMP / "bad.docx"
    bad.write_bytes(b"not a zip file")
    rc, out = run([sys.executable, "office/validate.py", bad], cwd=SCRIPTS / "docx", check=False)
    assert rc != 0, "损坏文件应当校验失败"
    return "损坏文件拒绝 exit!=0"


# ---------- xlsx 模块测试 ----------

def test_xlsx_create_and_validate():
    make_sample_xlsx(TMP / "model.xlsx")
    rc, out = run([sys.executable, "office/validate.py", TMP / "model.xlsx"], cwd=SCRIPTS / "xlsx", check=False)
    assert rc == 0, out[:500]
    return "openpyxl 生成 + schema 校验通过"


def test_xlsx_recalc():
    rc, out = run([sys.executable, "recalc.py", TMP / "model.xlsx"], cwd=SCRIPTS / "xlsx", check=False, timeout=300)
    assert rc == 0, out[:800]
    report = json.loads(out[out.index("{"):out.rindex("}") + 1])
    assert report.get("total_errors", 1) == 0, report
    assert report.get("total_formulas", 0) >= 3, report
    return f"公式重算 total_formulas={report.get('total_formulas')} errors=0"


# ---------- pptx 模块测试 ----------

def test_pptx_slide_text():
    make_sample_pptx(TMP / "deck.pptx")
    rc, out = run([sys.executable, "slide_text.py", TMP / "deck.pptx"], cwd=SCRIPTS / "pptx", check=False)
    assert rc == 0, out[:500]
    assert "Office Skill 测试" in out and "第二页" in out, out[:300]
    assert "备注" in out, "备注未提取"
    return "文本与备注提取"


def test_pptx_validate():
    rc, out = run([sys.executable, "office/validate.py", TMP / "deck.pptx"], cwd=SCRIPTS / "pptx", check=False)
    assert rc == 0, out[:500]
    return "python-pptx 产物 schema 校验通过"


def test_pptx_add_slide():
    unpacked = unpack(TMP / "deck.pptx", TMP / "unpacked_pptx")
    slides = sorted((unpacked / "ppt" / "slides").glob("slide*.xml"))
    assert slides, "fixture 无 slide"
    rc, out = run([sys.executable, "add_slide.py", unpacked, slides[0].name, "--after", slides[0].name], cwd=SCRIPTS / "pptx", check=False)
    assert rc == 0, out[:600]
    out_pptx = rezip(unpacked, TMP / "deck_added.pptx")
    rc, out2 = run([sys.executable, "office/validate.py", out_pptx, "--original", TMP / "deck.pptx"], cwd=SCRIPTS / "pptx", check=False)
    assert rc == 0, out2[:600]
    return f"复制 {slides[0].name} 并回包校验通过"


# ---------- pdf 模块测试 ----------

def test_pdf_fillable_none():
    make_blank_pdfs(TMP)
    rc, out = run([sys.executable, "check_fillable_fields.py", TMP / "blank1.pdf"], cwd=SCRIPTS / "pdf", check=False)
    assert rc == 0, out[:500]
    return "空白 PDF 无可填字段"


def _fields_json(path, fields):
    path.write_text(json.dumps({"form_fields": fields}, ensure_ascii=False), encoding="utf-8")
    return path


def test_pdf_bounding_boxes_ok():
    # 坐标格式 [x1,y1,x2,y2]，与 extract_form_structure.py 输出一致
    fields = [
        {"description": "姓名", "page_number": 0,
         "label_bounding_box": [60, 700, 100, 720], "entry_bounding_box": [110, 700, 310, 720]},
        {"description": "金额", "page_number": 0,
         "label_bounding_box": [60, 650, 100, 670], "entry_bounding_box": [110, 650, 310, 670]},
    ]
    p = _fields_json(TMP / "fields_ok.json", fields)
    rc, out = run([sys.executable, "check_bounding_boxes.py", p], cwd=SCRIPTS / "pdf", check=False)
    assert rc == 0 and "SUCCESS" in out, out[:500]
    return "合法坐标 JSON 通过"


def test_pdf_bounding_boxes_overlap():
    # entry 与另一字段的 entry 相交
    fields = [
        {"description": "字段一", "page_number": 0,
         "label_bounding_box": [60, 700, 100, 720], "entry_bounding_box": [110, 700, 310, 740]},
        {"description": "字段二", "page_number": 0,
         "label_bounding_box": [60, 650, 100, 670], "entry_bounding_box": [110, 710, 310, 730]},
    ]
    p = _fields_json(TMP / "fields_bad.json", fields)
    rc, out = run([sys.executable, "check_bounding_boxes.py", p], cwd=SCRIPTS / "pdf", check=False)
    assert "FAILURE" in out, out[:500]
    return "坐标重叠被拦截"


def test_pdf_bounding_boxes_too_short():
    # entry 高度小于字号
    fields = [
        {"description": "窄字段", "page_number": 0, "entry_text": {"font_size": 14},
         "label_bounding_box": [60, 700, 100, 720], "entry_bounding_box": [110, 700, 310, 710]},
    ]
    p = _fields_json(TMP / "fields_short.json", fields)
    rc, out = run([sys.executable, "check_bounding_boxes.py", p], cwd=SCRIPTS / "pdf", check=False)
    assert "too short" in out, out[:500]
    return "entry 高度不足被拦截"


def test_pdf_form_fill_fillable():
    """需要能生成 AcroForm 的库（reportlab）；缺失则跳过。"""
    from reportlab.pdfgen import canvas
    from reportlab.pdfbase.acroform import AcroForm
    src = TMP / "form.pdf"
    c = canvas.Canvas(str(src))
    c.acroForm.textfield(name="name", x=100, y=700, width=200, height=20)
    c.acroForm.textfield(name="amount", x=100, y=650, width=200, height=20)
    c.showPage()  # reportlab 5.x：纯 AcroForm 页面必须显式结束，否则 save 报 forward reference
    c.save()
    rc, out = run([sys.executable, "check_fillable_fields.py", src], cwd=SCRIPTS / "pdf", check=False)
    assert rc == 0 and ("2" in out or "fillable" in out.lower()), out[:400]
    info = TMP / "field_info.json"
    rc, out = run([sys.executable, "extract_form_field_info.py", src, info], cwd=SCRIPTS / "pdf", check=False)
    assert rc == 0, out[:400]
    data = json.loads(info.read_text(encoding="utf-8"))
    fields = data if isinstance(data, list) else data.get("fields", [])
    ids = [f.get("id") or f.get("field_id") or f.get("name") for f in fields]
    assert any("name" in str(i) for i in ids), data
    vals = TMP / "values.json"
    vals.write_text(json.dumps([
        {"field_id": "name", "page": 1, "value": "张三"},
        {"field_id": "amount", "page": 1, "value": "1000"},
    ], ensure_ascii=False), encoding="utf-8")
    rc, out = run([sys.executable, "fill_fillable_fields.py", src, vals, TMP / "filled.pdf"], cwd=SCRIPTS / "pdf", check=False)
    assert rc == 0, out[:600]
    from pypdf import PdfReader
    r = PdfReader(str(TMP / "filled.pdf"))
    filled = r.get_fields() or {}
    assert filled.get("name", {}).get("/V") == "张三", filled
    return "可填字段提取→填写→回读验证"


# ---------- 汇总 ----------

def main():
    global TMP, VERBOSE
    ap = argparse.ArgumentParser(description="office-skill 自动化测试")
    ap.add_argument("--only", default="", help="只跑指定模块，逗号分隔（md,docx,xlsx,pptx,pdf）")
    ap.add_argument("--keep", action="store_true", help="保留临时目录")
    ap.add_argument("--verbose", "-v", action="store_true")
    args = ap.parse_args()
    VERBOSE = args.verbose
    only = {m.strip() for m in args.only.split(",") if m.strip()}

    TMP = Path(tempfile.mkdtemp(prefix="office-skill-tests-"))
    print(f"SKILL 根目录：{ROOT}")
    print(f"临时目录：{TMP}\n")

    # 依赖探测
    missing = {}
    for m in ["openpyxl", "pptx", "pypdf", "reportlab", "pdfplumber", "defusedxml", "bs4", "markdownify"]:
        ok, name = probe(m)
        if not ok:
            missing[m] = name
    ext = {"soffice": which("soffice") or which("libreoffice"), "pandoc": which("pandoc"), "node": which("node")}
    if missing or not all(ext.values()):
        print("依赖探测：")
        for m in missing:
            print(f"  - {m} 缺失")
        for k, v in ext.items():
            if not v:
                print(f"  - {k} 命令缺失")
        print("  （缺失的依赖对应测试会自动 SKIP；安装方式见 doc/06.自测发布指南.md）\n")

    # ---- md ----
    if not only or "md" in only:
        print("[md 模块]")
        record("md", "html转md", test_md_html)
        record("md", "csv转md", test_md_csv)
        record("md", "csv_gb18030", test_md_csv_gb18030)
        record("md", "纯文本与json", test_md_plain_and_json)
        record("md", "ipynb转md", test_md_ipynb)
        record("md", "rss转md", test_md_rss)
        record("md", "错误_文件不存在", test_md_err_missing)
        record("md", "错误_未知格式", test_md_err_unknown)

    # ---- docx ----
    if not only or "docx" in only:
        print("[docx 模块]")
        ok = probe("defusedxml")[0]
        record("docx", "merge_runs", test_docx_merge_runs, None if ok else "defusedxml 缺失")
        record("docx", "validate通过", test_docx_validate_pass, None if ok else "defusedxml 缺失")
        record("docx", "comment加批注", test_docx_comment, None if ok else "defusedxml 缺失")
        record("docx", "validate拒绝损坏文件", test_docx_validate_fail_on_corrupt, None if ok else "defusedxml 缺失")

    # ---- xlsx ----
    if not only or "xlsx" in only:
        print("[xlsx 模块]")
        record("xlsx", "生成与校验", test_xlsx_create_and_validate, None if probe("openpyxl")[0] else "openpyxl 缺失")
        record("xlsx", "公式重算", test_xlsx_recalc,
               None if ext["soffice"] else "LibreOffice(soffice) 缺失，无法重算")

    # ---- pptx ----
    if not only or "pptx" in only:
        print("[pptx 模块]")
        record("pptx", "slide_text提取", test_pptx_slide_text, None if probe("pptx")[0] else "python-pptx 缺失")
        record("pptx", "validate校验", test_pptx_validate, None if probe("pptx")[0] else "python-pptx 缺失")
        record("pptx", "add_slide复制", test_pptx_add_slide, None if probe("pptx")[0] else "python-pptx 缺失")

    # ---- pdf ----
    if not only or "pdf" in only:
        print("[pdf 模块]")
        ok = probe("pypdf")[0]
        record("pdf", "无可填字段检查", test_pdf_fillable_none, None if ok else "pypdf 缺失")
        record("pdf", "坐标校验_合法", test_pdf_bounding_boxes_ok)
        record("pdf", "坐标校验_重叠拒绝", test_pdf_bounding_boxes_overlap)
        record("pdf", "坐标校验_高度不足", test_pdf_bounding_boxes_too_short)
        record("pdf", "可填字段全流程", test_pdf_form_fill_fillable, None if probe("reportlab")[0] else "reportlab 缺失（无法生成带 AcroForm 的样本）")

    # ---- 汇总 ----
    print("\n" + "=" * 60)
    n_pass = sum(1 for r in RESULTS if r[2] == "PASS")
    n_fail = sum(1 for r in RESULTS if r[2] == "FAIL")
    n_skip = sum(1 for r in RESULTS if r[2] == "SKIP")
    for module, name, status, detail in RESULTS:
        print(f"  [{status}] {module}/{name}" + (f" — {detail}" if status != "PASS" else f" — {detail}"))
    print("=" * 60)
    print(f"总计 {len(RESULTS)}：PASS {n_pass} / SKIP {n_skip} / FAIL {n_fail}")

    if args.keep:
        print(f"临时目录已保留：{TMP}")
    else:
        shutil.rmtree(TMP, ignore_errors=True)
    sys.exit(1 if n_fail else 0)


if __name__ == "__main__":
    main()
