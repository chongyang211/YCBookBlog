#!/usr/bin/env python3
"""发布前自检：对照《01.WorkBuddy发布Skill操作指南》第六节清单逐项核验技能包。

用法：
    python3 tests/preflight.py [技能目录，默认 ../pptx-automation]
退出码 0 全通过，1 有失败项。
"""
import io
import json
import os
import re
import sys
import zipfile

ROOT = sys.argv[1] if len(sys.argv) > 1 else "../pptx-automation"
ROOT = os.path.abspath(ROOT)
NAME = os.path.basename(ROOT)
REQUIRED = ["name", "display_name", "display_name_en", "description",
            "description_zh", "description_en", "version", "author"]
TRIGGERS = ["PPT", "幻灯片", "演示", "汇报", "答辩", "路演", ".pptx", ".potx",
            "deck", "slides", "presentation"]
FORBIDDEN = re.compile(
    r"(sk-[A-Za-z0-9]{16,}|AKIA[0-9A-Z]{12,}|-----BEGIN|Bearer\s+[A-Za-z0-9._-]{20,}|"
    r"password\s*=|token\s*=\s*[\"'][^\"']{8,}|"
    r"\b(?:10|192\.168|172\.(?:1[6-9]|2\d|3[01]))\.\d+\.\d+\.\d+|/Users/[A-Za-z]|/home/[a-z])",
    re.I)
BAD_FILES = ("__pycache__", "node_modules", ".DS_Store", ".git")
# bundled/ 是第三方参考副本，物理上在技能包目录内，但不属于发布集合
PUBLISH_EXCLUDE = ("bundled",)

passed, failed = [], []


def check(label, ok, detail=""):
    (passed if ok else failed).append(label)
    print("  [%s] %-38s %s" % ("PASS" if ok else "FAIL", label, detail))


def text_files():
    for base, dirs, files in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in BAD_FILES and d not in PUBLISH_EXCLUDE]
        for fn in files:
            if fn.rsplit(".", 1)[-1] in ("md", "py", "json", "txt", "gitignore"):
                yield os.path.join(base, fn)


def main():
    print("=== 发布前自检：%s ===" % NAME)
    skill_md = os.path.join(ROOT, "SKILL.md")
    check("顶层有 SKILL.md", os.path.isfile(skill_md))

    txt = io.open(skill_md, encoding="utf-8").read()
    fm = txt.split("---")[1]
    try:
        import yaml
        d = yaml.safe_load(fm)
        ok = True
    except Exception as e:
        d, ok = {}, False
        print("    YAML 解析失败：%s" % e)
    check("YAML 语法合法", ok)
    check("8 个必填字段齐全", all(k in d for k in REQUIRED),
          "" if ok else "缺：" + str([k for k in REQUIRED if k not in d]))
    check("name 与目录名一致", d.get("name") == NAME, "name=%s" % d.get("name"))
    check("version 合规", bool(re.match(r"^\d+\.\d+\.\d+$", str(d.get("version", "")))),
          "v%s" % d.get("version"))
    check("examples_zh ≤ 3 条", len(d.get("examples_zh", [])) <= 3,
          "%d 条" % len(d.get("examples_zh", [])))
    hits = [t for t in TRIGGERS if t.lower() in d.get("description", "").lower()]
    check("description 含触发词", len(hits) >= 5, "%d 个：%s" % (len(hits), "/".join(hits[:5])))

    refs = set(re.findall(r"scripts/([a-z_]+\.py)", txt))
    missing = [r for r in refs if not os.path.isfile(os.path.join(ROOT, "scripts", r))]
    check("SKILL.md 引用的脚本都存在", not missing, "缺：" + str(missing) if missing else "%d 个" % len(refs))

    scenes = os.path.join(ROOT, "templates", "scenes")
    scene_files = [f for f in os.listdir(scenes) if f.endswith(".json")] if os.path.isdir(scenes) else []
    scene_ok = True
    for f in scene_files:
        try:
            j = json.load(io.open(os.path.join(scenes, f), encoding="utf-8"))
            scene_ok &= bool(j.get("scene") and j.get("structure") and j.get("theme", {}).get("colors"))
        except Exception as e:
            print("    场景 %s 解析失败：%s" % (f, e))
            scene_ok = False
    check("场景模板均可解析", scene_ok and len(scene_files) >= 3, "%d 个" % len(scene_files))
    check("中文设计系统存在", os.path.isfile(os.path.join(ROOT, "references", "design-system.md")))

    bad_artifacts = []
    for base, dirs, files in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in PUBLISH_EXCLUDE]
        for x in dirs + files:
            if (x in BAD_FILES or any(b in x for b in ("__pycache__", "node_modules"))
                    or x.endswith((".pyc", ".log", ".pptx", ".zip", ".jpg", ".png"))):
                bad_artifacts.append(x)
    check("无 node_modules/日志/截图/测试产物", not bad_artifacts, str(bad_artifacts[:3]))

    leaks = []
    for f in text_files():
        body = io.open(f, encoding="utf-8", errors="replace").read()
        m = FORBIDDEN.search(body)
        if m:
            leaks.append((os.path.relpath(f, ROOT), m.group(0)[:20]))
    check("无密钥/内网地址/个人绝对路径", not leaks, str(leaks[:3]))

    readme = io.open(os.path.join(ROOT, "README.md"), encoding="utf-8").read()
    check("声明自有版权", "保留所有权利" in readme and "©" in readme)
    check("未携带上游 Apache LICENSE", not os.path.exists(os.path.join(ROOT, "LICENSE.txt")))

    sizes = [(os.path.relpath(os.path.join(b, f), ROOT), os.path.getsize(os.path.join(b, f)))
             for b, _, fs in os.walk(ROOT) for f in fs
             if "bundled" not in os.path.relpath(b, ROOT).split(os.sep)]
    total = sum(s for _, s in sizes)
    check("发布集合体积合理（< 2MB）", total < 2 * 1024 * 1024, "%.1f KB / %d 文件"
          % (total / 1024, len(sizes)))

    # bundled/ 参考副本：完整、带许可证、且确实没混进发布 zip
    bundle = os.path.join(ROOT, "bundled")
    check("bundled 迁移清单完整",
          all(os.path.isfile(os.path.join(bundle, x)) for x in
              ("manifest.json", "README.md", "THIRD_PARTY_NOTICES.md", "UPSTREAM-README.md")))
    try:
        mj = json.load(io.open(os.path.join(bundle, "manifest.json"), encoding="utf-8"))
        lic_count = sum(1 for b, _, fs in os.walk(os.path.join(bundle, "skills"))
                        for f in fs if f == "LICENSE.txt")
        check("bundled 技能数与许可证", mj["skill_count"] == 19 and lic_count >= 18,
              "%d 技能 / %d 个 LICENSE.txt" % (mj["skill_count"], lic_count))
    except Exception as e:
        check("bundled 技能数与许可证", False, str(e))
    dist_zip = os.path.join(os.path.dirname(ROOT), "dist", "pptx-automation-v2.0.0.zip")
    if os.path.isfile(dist_zip):
        znames = zipfile.ZipFile(dist_zip).namelist()
        check("发布 zip 排除 bundled/",
              "pptx-automation/SKILL.md" in znames
              and not any(n.startswith("pptx-automation/bundled/") for n in znames),
              "%d 个成员" % len(znames))
    else:
        check("发布 zip 排除 bundled/", False, "dist zip 不存在，先构建")

    print("--- 结果：%d 通过 / %d 失败 ---" % (len(passed), len(failed)))
    for f in failed:
        print("  失败项：%s" % f)
    return 0 if not failed else 1


if __name__ == "__main__":
    sys.exit(main())
