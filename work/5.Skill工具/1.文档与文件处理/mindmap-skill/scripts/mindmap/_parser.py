#!/usr/bin/env python3
"""Markdown → 思维导图树（自研解析器，供 md2svg / md2json 共用）。

解析范围：frontmatter 剥离、标题 #~######、无序/有序列表嵌套（缩进敏感）、
任务列表 [ ]/[x]、表格（表头+数据行转节点）、代码围栏内不解析、
普通段落文本并入当前节点。行内标记解析为富文本段（parse_inline），
并保留纯文本视图（strip_inline）。
"""
import re

HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
LIST_ITEM = re.compile(r"^(\s*)([-*+]|\d+[.)])\s+(.*)$")
FENCE = re.compile(r"^(```+|~~~+)")
TABLE_ROW = re.compile(r"^\s*\|(.+)\|\s*$")
TABLE_SEP = re.compile(r"^\s*\|[\s:\-|]+\|\s*$")
CHECKBOX = re.compile(r"^\[([ xX])\]\s+(.*)$")
FRONTMATTER = re.compile(r"^---\s*\n(.*?)\n---\s*\n?", re.S)

# 行内富文本：图片（丢弃）/链接/行内代码/加粗/删除线/斜体
SEG_PATTERN = re.compile(
    r"!\[[^\]]*\]\([^)]*\)"
    r"|\[[^\]]*\]\([^)]*\)"
    r"|`[^`\n]+`"
    r"|\*\*[^*\n]+\*\*|__[^_\n]+__"
    r"|~~[^~\n]+~~"
    r"|\*[^*\n]+\*|_[^_\n]+_"
)


def parse_inline(text):
    """行内解析为 [(文本, 样式)]；样式 ∈ plain/bold/italic/code/del/link。

    图片标记丢弃；链接保留可见文本并标记 link；相邻同样式段合并。
    """
    segs = []
    pos = 0
    for m in SEG_PATTERN.finditer(text):
        if m.start() > pos:
            segs.append((text[pos:m.start()], "plain"))
        t = m.group(0)
        if t.startswith("!["):
            pass  # 图片：丢弃
        elif t.startswith("["):
            inner = re.match(r"\[([^\]]*)\]", t)
            segs.append((inner.group(1) if inner else t[1:-1], "link"))
        elif t.startswith("`"):
            segs.append((t[1:-1], "code"))
        elif t.startswith("**") or t.startswith("__"):
            segs.append((t[2:-2], "bold"))
        elif t.startswith("~~"):
            segs.append((t[2:-2], "del"))
        else:
            segs.append((t[1:-1], "italic"))
        pos = m.end()
    if pos < len(text):
        segs.append((text[pos:], "plain"))

    merged = []
    for t, s in segs:
        if not t:
            continue
        if merged and merged[-1][1] == s:
            merged[-1] = (merged[-1][0] + t, s)
        else:
            merged.append((t, s))
    return merged or [(text, "plain")]


def strip_inline(text):
    """纯文本视图：剥离全部行内标记；链接保留可见文本，图片丢弃。"""
    return "".join(t for t, _ in parse_inline(text)).strip()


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


def split_table_row(line):
    """表格行 → 单元格列表（处理 \\| 转义）。"""
    inner = line.strip().strip("|").replace("\\|", "\x00")
    return [c.strip().replace("\x00", "|") for c in inner.split("|")]


def parse_markdown(text):
    """解析为树：{content, level, type, children[, segments, checked]}。level 0 为根。"""
    m = FRONTMATTER.match(text)
    body = text[m.end():] if m else text
    root = {"content": get_title(text), "level": 0, "type": "root", "children": [],
            "segments": parse_inline(get_title(text))}

    # 节点栈：栈底永远是 root；heading 按 level 降栈，列表按缩进升栈
    stack = [root]
    in_fence = False
    fence_marker = ""

    def new_node(content, ntype, level=None, **extra):
        node = {"content": content, "level": level if level is not None else 0,
                "type": ntype, "children": [], "segments": parse_inline(content)}
        node.update(extra)
        return node

    lines = body.splitlines()
    i = 0
    while i < len(lines):
        line = lines[i].rstrip()
        stripped_f = line.strip()
        if FENCE.match(stripped_f) and not HEADING.match(stripped_f):
            marker = stripped_f
            if not in_fence:
                in_fence, fence_marker = True, marker[:3]
            elif marker.startswith(fence_marker):
                in_fence = False
            i += 1
            continue
        if in_fence:
            i += 1
            continue

        h = HEADING.match(line)
        if h:
            level = len(h.group(1))
            node = new_node(strip_inline(h.group(2)), "heading", level=level)
            while len(stack) > 1 and stack[-1]["level"] >= level:
                stack.pop()
            stack[-1]["children"].append(node)
            stack.append(node)
            i += 1
            continue

        li = LIST_ITEM.match(line)
        if li:
            indent = len(li.group(1).expandtabs(4))
            # 弹掉缩进 >= 当前的列表项（同级或更深），挂在更浅的容器下
            while len(stack) > 1 and stack[-1]["type"] == "listItem" \
                    and stack[-1]["indent"] >= indent:
                stack.pop()
            item_text = li.group(3)
            extra = {}
            cb = CHECKBOX.match(item_text)
            if cb:
                extra["checked"] = cb.group(1).lower() == "x"
                item_text = cb.group(2)
            node = new_node(strip_inline(item_text), "listItem", indent=indent, **extra)
            node["level"] = stack[-1]["level"] + 1
            stack[-1]["children"].append(node)
            stack.append(node)
            i += 1
            continue

        tr = TABLE_ROW.match(line)
        if tr and not TABLE_SEP.match(line):
            # 收集连续表格行（跳过分隔行）
            block = []
            while i < len(lines):
                row = TABLE_ROW.match(lines[i].rstrip())
                if not row:
                    break
                if not TABLE_SEP.match(lines[i]):
                    block.append(split_table_row(lines[i]))
                i += 1
            if not block:
                continue
            header = [" · ".join(strip_inline(c) for c in cells) or " " for cells in block[:1]]
            rows = block[1:] if len(block) > 1 else []
            node = new_node(header[0], "table")
            node["segments"] = parse_inline(node["content"])
            current = stack[-1]
            current["children"].append(node)
            for cells in rows:
                row_text = " · ".join(strip_inline(c) for c in cells) or " "
                row_node = new_node(row_text, "tableRow")
                row_node["level"] = node["level"] + 1
                node["children"].append(row_node)
            continue

        stripped = line.strip()
        if stripped and stack[-1] is not root:
            extra = strip_inline(stripped)
            current = stack[-1]
            if extra and current["content"]:
                current["content"] += " " + extra
                current["segments"] = parse_inline(current["content"])
            elif extra:
                current["content"] = extra
                current["segments"] = parse_inline(extra)
        i += 1

    # 首个 H1 与图标题同名时并入根，避免"根 → 同名 H1"双层
    if root["children"]:
        first = root["children"][0]
        if first["type"] == "heading" and first["level"] == 1 \
                and first["content"] == root["content"]:
            root["children"] = first["children"]
    return root


def count_nodes(node):
    return 1 + sum(count_nodes(c) for c in node["children"])
