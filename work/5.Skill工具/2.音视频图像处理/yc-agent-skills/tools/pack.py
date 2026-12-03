#!/usr/bin/env python3
"""把 yc-skills 逐技能打成可上传 zip。仅使用 Python 标准库。"""

import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "yc-skills"
DIST = ROOT / "dist"
EXCLUDE_PARTS = {"__pycache__", ".DS_Store", ".git", ".env", "dist", ".claude"}
EXCLUDE_SUFFIX = {".pyc", ".tmp", ".log"}


def collect(base, prefix):
    result = []
    for path in sorted(base.rglob("*")):
        if not path.is_file():
            continue
        if any(part in EXCLUDE_PARTS for part in path.relative_to(base).parts):
            continue
        if path.suffix in EXCLUDE_SUFFIX:
            continue
        arc = prefix / path.relative_to(base)
        result.append((path, arc.as_posix()))
    return result


def write_zip(target, entries):
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as zf:
        for path, arc in entries:
            zf.write(path, arc)
    with zipfile.ZipFile(target) as zf:
        return zf.namelist()


def main():
    DIST.mkdir(exist_ok=True)
    dirs = sorted(d for d in SRC.iterdir()
                  if d.is_dir() and (d / "SKILL.md").is_file())
    if not dirs:
        print("yc-skills 下没有可打包的技能")
        return 1
    print("逐技能打包：{} 个，输出目录 {}".format(len(dirs), DIST))
    print("-" * 68)
    failures = 0
    for directory in dirs:
        entries = collect(directory, Path(directory.name))
        target = DIST / (directory.name + ".zip")
        names = write_zip(target, entries)
        first = directory.name + "/SKILL.md"
        ok = first in names
        if not ok:
            failures += 1
        print("{}  {:<28} {:>3} 个文件 / {:>7} 字节 / 首层 {}".format(
            "OK  " if ok else "FAIL",
            directory.name, len(names), target.stat().st_size,
            first if ok else "结构错误"))

    all_entries = []
    for directory in dirs:
        all_entries.extend(collect(directory, Path("yc-skills") / directory.name))
    bundle = DIST / "yc-agent-skills-all-1.0.1.zip"
    write_zip(bundle, all_entries)
    print("-" * 68)
    print("整包：{}（{} 个文件，仅用于本地分发，不用于平台上架）".format(
        bundle.name, len(all_entries)))
    if failures:
        print("结论：{} 个技能打包结构有误".format(failures))
        return 1
    print("结论：通过。每个 zip 首层均为技能目录，可直接看到 SKILL.md。")
    return 0


if __name__ == "__main__":
    sys.exit(main())
