#!/usr/bin/env python3
"""校验 yc-skills 是否符合国内平台发布标准。仅使用 Python 标准库。"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SKILLS = ROOT / "yc-skills"
MARKETPLACE = ROOT / ".claude-plugin" / "marketplace.json"

REQUIRED = [
    "name", "display_name", "display_name_en", "description",
    "description_zh", "description_en", "version", "author",
]
NAME_RE = re.compile(r"^yc-[a-z0-9]+(?:-[a-z0-9]+)*$")
BRAND_RE = re.compile(r"baoyu|jimliu|Jim Liu|anthropic", re.I)
SECRET_PATTERNS = [
    re.compile(r"sk-[A-Za-z0-9]{16,}"),
    re.compile(r"BEGIN (?:RSA )?PRIVATE KEY"),
    re.compile(r"AKIA[0-9A-Z]{16}"),
    re.compile(r"\b(?:10|192\.168|172\.(?:1[6-9]|2\d|3[01]))\.\d+\.\d+\.\d+\b"),
    re.compile(r"/Users/[A-Za-z0-9._-]+/"),
]
REF_RE = re.compile(r"@(references/[A-Za-z0-9_./-]+)")
SCRIPT_RE = re.compile(r"`(scripts/[A-Za-z0-9_./-]+\.py)`")


def parse_frontmatter(text):
    match = re.match(r"^---\s*\n(.*?)\n---\s*\n", text, re.S)
    if not match:
        return None
    fields = {}
    current = None
    for line in match.group(1).splitlines():
        item = re.match(r"^\s*-\s+(.*)$", line)
        if item and current:
            fields.setdefault(current + "_list", []).append(
                item.group(1).strip().strip('"').strip("'"))
            continue
        kv = re.match(r"^([A-Za-z_][A-Za-z0-9_-]*):\s*(.*)$", line)
        if kv:
            current = kv.group(1)
            fields[current] = kv.group(2).strip().strip('"').strip("'")
    return fields


def check_skill(directory):
    problems = []
    skill_md = directory / "SKILL.md"
    text = skill_md.read_text(encoding="utf-8")
    fields = parse_frontmatter(text)
    if fields is None:
        return ["SKILL.md 缺少 YAML frontmatter"], {"examples": 0}

    for key in REQUIRED:
        if not fields.get(key):
            problems.append("缺少必填字段：" + key)
    name = fields.get("name", "")
    if name != directory.name:
        problems.append("name 与目录名不一致：{} != {}".format(name, directory.name))
    if not NAME_RE.fullmatch(name):
        problems.append("name 格式不合规（应为 yc- 前缀 + 小写连字符）")
    desc = fields.get("description", "")
    if "触发词" not in desc:
        problems.append("description 未写触发场景")
    if len(re.findall(r"[\u4e00-\u9fff]", desc)) < 10:
        problems.append("description 中文信息不足")
    examples = len(fields.get("examples_zh_list", []))
    if examples > 3:
        problems.append("examples_zh 超过 3 条")
    if not re.fullmatch(r"\d+\.\d+\.\d+", fields.get("version", "")):
        problems.append("version 不是三段式版本号")

    for ref in REF_RE.findall(text) + SCRIPT_RE.findall(text):
        if not (directory / ref).is_file():
            problems.append("引用文件不存在：" + ref)

    for path in sorted(directory.rglob("*")):
        if not path.is_file() or path.suffix in {".png", ".jpg", ".pptx"}:
            continue
        content = path.read_text(encoding="utf-8", errors="ignore")
        if BRAND_RE.search(content):
            problems.append("残留上游品牌词：" + str(path.relative_to(SKILLS)))
        for pattern in SECRET_PATTERNS:
            if pattern.search(content):
                problems.append("疑似敏感信息：" + str(path.relative_to(SKILLS)))
                break
    return problems, {"examples": examples}


def check_marketplace(dirs):
    problems = []
    if not MARKETPLACE.is_file():
        return ["缺少 .claude-plugin/marketplace.json"]
    data = json.loads(MARKETPLACE.read_text(encoding="utf-8"))
    registered = set()
    for plugin in data.get("plugins", []):
        for entry in plugin.get("skills", []):
            registered.add(Path(entry).name)
    missing = set(dirs) - registered
    extra = registered - set(dirs)
    if missing:
        problems.append("未注册进 marketplace：" + ", ".join(sorted(missing)))
    if extra:
        problems.append("marketplace 指向不存在的目录：" + ", ".join(sorted(extra)))
    return problems


def main():
    if not SKILLS.is_dir():
        print("找不到 yc-skills 目录")
        return 1
    dirs = sorted(d.name for d in SKILLS.iterdir()
                  if d.is_dir() and (d / "SKILL.md").is_file())
    total_issues = 0
    print("校验 {} 个技能，目录：{}".format(len(dirs), SKILLS))
    print("-" * 68)
    for name in dirs:
        problems, info = check_skill(SKILLS / name)
        total_issues += len(problems)
        if problems:
            print("FAIL  {:<28} 问题 {} 项".format(name, len(problems)))
            for p in problems:
                print("        - " + p)
        else:
            print("OK    {:<28} 8 字段齐全 / 示例 {} 条".format(name, info["examples"]))
    print("-" * 68)
    for problem in check_marketplace(dirs):
        total_issues += 1
        print("FAIL  marketplace：" + problem)
    if total_issues:
        print("结论：未通过，共 {} 项问题".format(total_issues))
        return 1
    print("结论：通过。{} 个技能均符合字段、命名、引用与敏感信息口径，注册清单一致。".format(len(dirs)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
