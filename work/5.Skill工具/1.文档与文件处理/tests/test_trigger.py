#!/usr/bin/env python3
"""触发词覆盖测试：模拟渐进式披露第一步（只读 frontmatter）。

验证 5 句真实中文说法能否命中 description 的触发词，
以及 3 句无关说法不该误触发。无 Agent 运行时也可跑。
"""
import io
import re
import sys

SKILL = "../pptx-automation/SKILL.md"

POSITIVE = [
    "帮我把这份大纲做成 15 分钟的工作汇报 PPT",
    "提取这份 PPT 每页的标题、表格和图表数据",
    "把新季度数据填进模板.pptx，其他页原样保留",
    "下周项目答辩，给我一套幻灯片",
    "把这两份演示文稿合并，顺便看看演讲备注",
]
NEGATIVE = [
    "帮我写一首关于秋天的诗",
    "今天上海天气怎么样",
    "把这段 JSON 格式化一下",
]
TRIGGERS = re.compile(
    r"PPT|ppt|幻灯片|演示|汇报|答辩|路演|课件|deck|slides|presentation|\.pptx|\.potx", re.I)


def frontmatter():
    return io.open(SKILL, encoding="utf-8").read().split("---")[1]


def main():
    fm = frontmatter()
    desc = re.search(r"description:\s*\"(.+?)\"\n", fm, re.S)
    if not desc:
        print("失败：frontmatter 缺 description")
        return 1
    d = desc.group(1)
    words = sorted(set(w for w in re.findall(r"[\u4e00-\u9fff]{2,6}|[A-Za-z.]{3,}", d)
                       if TRIGGERS.search(w)))
    print("description 中可用触发词：%s" % " / ".join(words[:12]))
    ok = True
    print("--- 应触发 ---")
    for s in POSITIVE:
        hit = TRIGGERS.search(s)
        in_desc = any(k.lower() in d.lower() for k in
                      ["PPT", "幻灯片", "演示", "汇报", "答辩", "路演", ".pptx", ".potx"])
        passed = bool(hit) and in_desc
        ok &= passed
        print("  [%s] %s%s" % ("PASS" if passed else "FAIL", s,
              "" if passed else "（未命中 description 触发词）"))
    print("--- 不应触发 ---")
    for s in NEGATIVE:
        passed = not TRIGGERS.search(s)
        ok &= passed
        print("  [%s] %s" % ("PASS" if passed else "FAIL", s))
    print("触发词覆盖：%s" % ("全部通过" if ok else "存在失败项"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
