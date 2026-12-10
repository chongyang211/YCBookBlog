#!/usr/bin/env python3
"""Markdown → 思维导图树（自研解析器，供 md2svg / md2json 共用）。

解析范围：frontmatter 剥离、标题 #~######、无序/有序列表嵌套（缩进敏感）、
代码围栏内不解析、普通段落文本并入当前节点。内联标记剥离为纯文本。
"""
import re

HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
LIST_ITEM = re.compile(r"^(\s*)([-*+]|\d+[.)])\s+(.*)$")
FENCE = re.compile(r"^(```+|~~~+)")
INLINE_MARKS = re.compile(r"!\[([^\]]*)\]\([^)]*\)|\[([^\]]*)\]\([^)]*\)|\*\*|__|`|\*|~~")
FRONTMATTER = re.compile(r"^---\s*\n(.*?)\n---\s*\n?", re.S)


def strip_inline(text):
    """剥离加粗/斜体/删除线/行内代码标记；链接保留可见文本，图片丢弃。"""
    text = INLINE_MARKS.sub(lambda m: m.group(1) or m.group(2) or "", text)
    return text.strip()


def get_title(text):
    """文档标题：frontmatter title → 首个 H1 → 默认。"""
    m = FRONTMATTER.match(text)
    body = text[m.end():] if m else text
    if m and (t := re.search(r"^title:\s*(.+)$", m.group(1), re.M)):
        return t.group(1).strip().strip("\"'")
    for line in body.splitlines():
        h = HEADING.match(line)
        if h and len(h.group(1)) == 1:
            return strip_inline(h.group(2))
    return "Mindmap"


def parse_markdown(text):
    """解析为树：{content, level, type, children}。level 0 为根。"""
    m = FRONTMATTER.match(text)
    body = text[m.end():] if m else text
    root = {"content": get_title(text), "level": 0, "type": "root", "children": []}

    # 节点栈：栈底永远是 root；heading 按 level 降栈，列表按缩进升栈
    stack = [root]
    in_fence = False
    fence_marker = ""
    current = root  # 最近一个可见节点（普通文本并入它）

    for raw in body.splitlines():
        line = raw.rstrip()
        if FENCE.match(line.strip()) and not HEADING.match(line.strip()):
            marker = line.strip()
            if not in_fence:
                in_fence, fence_marker = True, marker[:3]
            elif marker.startswith(fence_marker):
                in_fence = False
            continue
        if in_fence:
            continue

        h = HEADING.match(line)
        if h:
            level = len(h.group(1))
            node = {"content": strip_inline(h.group(2)), "level": level,
                    "type": "heading", "children": []}
            while len(stack) > 1 and stack[-1]["level"] >= level:
                stack.pop()
            stack[-1]["children"].append(node)
            stack.append(node)
            current = node
            continue

        li = LIST_ITEM.match(line)
        if li:
            indent = len(li.group(1).expandtabs(4))
            # 弹掉缩进 >= 当前的列表项（同级或更深），挂在更浅的容器下
            while len(stack) > 1 and stack[-1]["type"] == "listItem" \
                    and stack[-1]["indent"] >= indent:
                stack.pop()
            node = {"content": strip_inline(li.group(3)), "level": 0,
                    "type": "listItem", "indent": indent, "children": []}
            node["level"] = stack[-1]["level"] + 1
            stack[-1]["children"].append(node)
            stack.append(node)
            current = node
            continue

        stripped = line.strip()
        if stripped and current is not root:
            extra = strip_inline(stripped)
            if extra and current["content"]:
                current["content"] += " " + extra
            elif extra:
                current["content"] = extra

    # 首个 H1 与图标题同名时并入根，避免"根 → 同名 H1"双层
    if root["children"]:
        first = root["children"][0]
        if first["type"] == "heading" and first["level"] == 1 \
                and first["content"] == root["content"]:
            root["children"] = first["children"]
    return root


def count_nodes(node):
    return 1 + sum(count_nodes(c) for c in node["children"])
