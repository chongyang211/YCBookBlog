---
name: mindmap-skill
display_name: "思维导图工具"
display_name_en: "Mindmap Toolkit"
description: "生成思维导图时使用：把 Markdown 大纲转成交互式思维导图 HTML（浏览器打开可折叠、缩放、拖拽）、静态 SVG 图（可插入文档/PPT）或 markmap 兼容树 JSON。用户提到思维导图、脑图、mindmap、markmap、大纲转导图、知识结构图、目录结构图，或要求把文档/笔记整理成可视化导图时触发。"
description_zh: "Markdown 大纲转交互式思维导图 HTML、静态 SVG 与 markmap 兼容 JSON"
description_en: "Turn Markdown outlines into interactive mindmap HTML, static SVG, and markmap-compatible JSON"
version: 1.0.0
author: "杨充"
examples_zh:
  - "把这份需求文档转成思维导图，按章节分层，浏览器能折叠的那种"
  - "把这份会议纪要生成一张静态导图 SVG，我要插进 PPT 里"
  - "把这份学习笔记做成思维导图 HTML，卡片主题、带工具栏，暗色模式"
examples_en:
  - "Turn this requirements doc into an interactive mindmap HTML, folded by chapter"
  - "Generate a static SVG mindmap from these meeting notes so I can paste it into slides"
  - "Make a mindmap HTML from my study notes: cards theme, toolbar, dark mode"
---

# 🧠 思维导图工具

把 Markdown 大纲变成**三种形态**的思维导图，渲染基于 [markmap](https://github.com/markmap/markmap)（MIT，官方 autoloader 集成）：交互 HTML 负责探索，静态 SVG 负责插稿，树 JSON 负责再加工。

## 🗺️ 能力地图

| 产物 | 适用场景 | 命令 | 依赖 |
|---|---|---|---|
| 🌐 **交互 HTML** | 阅读、评审、给别人看 | `python scripts/mindmap/md2html.py in.md [-o out.html] --theme cards --layout tree --color-scheme auto [--no-toolbar] [--no-header] [--title]` | 浏览器 + CDN 网络 |
| 🖼️ **静态 SVG** | 插入文档/PPT、离线归档 | `python scripts/mindmap/md2svg.py in.md [-o out.svg]` | 无（纯离线） |
| 🌳 **树 JSON** | 再加工、喂给 markmap 生态 | `python scripts/mindmap/md2json.py in.md [-o out.json] --format detail\|markmap` | 无 |

## 🧭 选型思维图

```text
用户要思维导图
├── 要"能点能折能缩放" ──→ md2html.py（markmap autoloader 渲染）
├── 要"贴进 PPT / 离线可用" ──→ md2svg.py（静态布局）
└── 要"数据再加工" ──→ md2json.py（--format markmap 兼容官方结构）
```

## 📐 解析范围（三个产物共用一套解析器）

- **层级来源**：标题 `#`~`######` 按级别分层；列表项 `- * +` 与 `1.` 按缩进嵌套（2 空格一级，tab 按 4）；
- **普通段落**并入最近的标题/列表项（空格连接），不单独成节点；
- **代码围栏**内不解析（围栏里的 `#` 与列表不会误判）；frontmatter 自动剥离，`title` 字段作图标题；
- **内联标记**剥离为纯文本（链接保留可见文字，图片丢弃）；导图标题取 frontmatter title → 首个 H1 → 文件名。

## 📏 纪律

1. **产物形态跟着用途走**：用户没说清时，交互 HTML 是默认交付；明说要贴图/离线才出 SVG；
2. **HTML 需要网络**（autoloader 走 CDN）：目标环境无网络时改交静态 SVG，并向用户说明原因；
3. **空大纲不硬造**：文档里没有任何标题或列表时明确告知，不要输出空图；
4. **交付前自检**：HTML 用 `grep` 确认含 autoloader 引用与导图块；SVG 用 XML 解析确认合法；JSON 确认树结构与大纲层级一致；
5. **转义红线**：Markdown 内嵌 HTML 模板前必须转义 `</script` 与 `<!--`（脚本已处理，不要绕过）。

## 🧪 自测与打包

- `python3 tests/run_tests.py` 覆盖解析边界（围栏、嵌套、frontmatter、内联剥离）与三种产物校验，缺依赖自动 SKIP；
- 根目录 `./pack.sh` 生成 `mindmap-skill.zip`（压缩目录本身，顶层含 SKILL.md，排除 tests/ 与开发产物）。
