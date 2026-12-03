#!/usr/bin/env python3
"""doctor：环境依赖探针。发布到云端或用户装完技能后先跑它。

用法：
    python3 scripts/doctor.py [--json]

输出三档能力位：核心（提取/编辑/检查）、生成（pptxgenjs）、视觉 QA（LibreOffice + Poppler）。
缺什么给中文安装提示；退出码恒为 0（诊断工具，不阻断流程）。
"""
import argparse
import importlib.util
import json
import os
import shutil
import subprocess

SOFFICE_CANDIDATES = [
    shutil.which("soffice"),
    "/Applications/LibreOffice.app/Contents/MacOS/soffice",
    "/usr/bin/soffice",
    "/usr/local/bin/soffice",
]


def _py(mod):
    return importlib.util.find_spec(mod) is not None


def _node(mod):
    here = os.path.dirname(os.path.abspath(__file__))
    paths = [here, os.path.join(os.path.dirname(here), "node_modules")]
    paths += [p for p in os.environ.get("NODE_PATH", "").split(os.pathsep) if p]
    js_paths = json.dumps(paths)
    r = subprocess.run(["node", "-e",
                        "try{require.resolve('%s',{paths:%s});console.log('ok')}"
                        "catch(e){process.exit(1)}" % (mod, js_paths)],
                       capture_output=True, text=True)
    return r.returncode == 0


def main():
    ap = argparse.ArgumentParser(description="技能运行环境探针")
    ap.add_argument("--json", action="store_true", help="输出 JSON（供 CI/云端收集）")
    a = ap.parse_args()

    checks = {
        "python-pptx": _py("pptx"),
        "defusedxml": _py("defusedxml"),
        "Pillow": _py("PIL"),
        "pptxgenjs": _node("pptxgenjs"),
        "soffice": any(c and os.path.exists(c) for c in SOFFICE_CANDIDATES),
        "pdftoppm": shutil.which("pdftoppm") is not None,
    }
    tiers = {
        "核心能力（提取/编辑/检查）": all(checks[k] for k in ["python-pptx", "defusedxml"]),
        "生成能力（新建文稿）": checks["pptxgenjs"],
        "视觉 QA（转图）": checks["soffice"] and checks["pdftoppm"] and checks["Pillow"],
    }
    hints = {
        "python-pptx": "pip3 install python-pptx",
        "defusedxml": "pip3 install defusedxml",
        "Pillow": "pip3 install Pillow",
        "pptxgenjs": "npm install pptxgenjs（技能目录或全局）",
        "soffice": "macOS: brew install --cask libreoffice / Ubuntu: sudo apt install libreoffice",
        "pdftoppm": "macOS: brew install poppler / Ubuntu: sudo apt install poppler-utils",
    }
    if a.json:
        print(json.dumps({"checks": checks, "tiers": tiers}, ensure_ascii=False, indent=2))
        return
    print("=== 演示文稿自动化 · 环境探针 ===")
    for k, ok in checks.items():
        print("  [%s] %-12s %s" % ("OK" if ok else "缺失", k, "" if ok else "→ " + hints[k]))
    print("--- 能力位 ---")
    for t, ok in tiers.items():
        print("  [%s] %s" % ("可用" if ok else "不可用", t))
    if not tiers["视觉 QA（转图）"]:
        print("提示：视觉 QA 不可用时，交付物要注明「未做视觉复核」，或用 deck_check 兜底结构检查。")
    print("提示：云端付费资产上架前，务必在目标环境跑一次本探针。")


if __name__ == "__main__":
    main()
