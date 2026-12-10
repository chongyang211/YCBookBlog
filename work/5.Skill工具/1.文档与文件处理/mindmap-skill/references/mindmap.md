
# Markdown → 思维导图

## 用法速查

| 产物 | 命令 | 说明 |
|---|---|---|
| 交互 HTML | `python scripts/mindmap/md2html.py in.md [-o out.html] [--theme classic\|cards\|minimal] [--layout tree\|two-sided\|org-chart] [--color-scheme light\|dark\|auto] [--renderer svg\|canvas] [--math] [--cdn] [--no-toolbar] [--no-export] [--no-header] [--title X]` | **默认离线**：内嵌官方 bundle，双击即折叠/缩放/拖拽；`--math` 支持公式；`--cdn` 切轻量网络模式 |
| 静态 SVG | `python scripts/mindmap/md2svg.py in.md [-o out.svg]` | 自研水平树布局 + 行内富文本，零依赖，可直接插入文档/PPT |
| 树 JSON | `python scripts/mindmap/md2json.py in.md [-o out.json] [--format detail\|markmap]` | `detail` 含 level/type/checked；`markmap` 为官方兼容结构 `{content, children}` |

退出码约定：文件不存在 = 1，空大纲（无标题无列表）= 2，其他解析错误 = 3。

## HTML 模式选择

| 模式 | 触发 | 文件大小 | 网络 | 适用 |
|---|---|---|---|---|
| 离线（默认） | 无参数 | ~580KB | 不需要 | 常规交付；发给任何人双击即用 |
| 离线 + 公式 | `--math` | ~3.5MB | 不需要 | 大纲含 `$...$` / `$$...$$` TeX 公式 |
| CDN | `--cdn` | ~4KB | 需要 | 追求极小文件且确认收件方能联网 |

- 导出按钮：页面右上「导出 SVG / 导出 PNG」一键下载（`--no-export` 隐藏）；
- 工具栏：右下缩放/适配/折叠层级控件（`--no-toolbar` 隐藏）；
- `--renderer canvas`：节点极多（>2000）时可换 canvas 渲染器，交互更流畅。

## 行为细节

- **标题层级**：`#` 为一级分支，`##` 次级，最深 `######`；同级按出现顺序排列；
- **列表嵌套**：缩进 2 空格为一层（tab 按 4）；有序列表 `1.`/`1)` 与无序 `- * +` 同等对待，序号不入节点文本；
- **任务列表**：`- [ ]` / `- [x]` 解析为 checked 状态，SVG 渲染 ☐/☑ 前缀（绿/灰），JSON detail 输出 `checked` 字段；
- **表格**：管道表（`\|` 转义可嵌）转为「表头节点 + 数据行子节点」，单元格以 ` · ` 连接；
- **段落并入**：标题/列表项下方的普通段落文本并入该节点（空格连接），不单独成节点；
- **代码围栏**：``` 与 ~~~ 围栏内的一切内容不参与解析；
- **frontmatter**：剥离且 `title:` 字段作为整图标题（优先级：`--title` 参数 > frontmatter title > 首个 H1 > 文件名）；
- **行内富文本**：`**粗**`、`*斜*`、`` `码` ``、`~~删~~`、`[文字](链接)` 解析为带样式片段；SVG 按 tspan 分样式渲染；`![图](x)` 丢弃；
- **HTML 转义**：Markdown 嵌入 `<script type="text/markdown">` 前转义 `</script` 与 `<!--`，防止提前闭合标签。

## 边界与取舍

- **交互 HTML 默认离线**：官方 bundle（@markmap/autoloader 1.1.2 重打包）内嵌进 HTML，`file://` 双击可用，无需网络；
- **公式体积代价**：`--math` 会让 HTML 增加约 2.9MB（MathJax）；无公式需求不要加；
- **静态 SVG 是自绘布局**：视觉与 markmap 官方交互版不同（更朴素），胜在零依赖、可复制进任何文档；
- **引用块不进导图**：解析器吃标题/列表/表格骨架；引用块文本并入最近节点；
- **深层嵌套**：SVG 每层固定横向步进，6 级以上建议先精简大纲；
- **SVG 颜色**：顶层分支按 8 色板循环取色，子级继承父色，根节点灰色。

## 来源与适配

- **离线 bundle**：由 npm 发布版 `@markmap/autoloader@1.1.2`（含 view/render/element/toolbar）与 `@markmap/plugin-math@1.1.2`（MathJax）经 esbuild 重打包为自包含 IIFE，存于 `scripts/mindmap/assets/`；数学公式懒加载钩子 `globalThis.__markmapMath` 由打包时替换 stub 实现，重建方法见 `doc/06.自测发布指南.md`；
- **CDN 模式**：与官方 autoloader 集成一致（block 属性：`data-theme`/`data-layout`/`data-color-scheme`/`data-renderer`/`data-toolbar`/`data-math`），见 markmap-master 仓库 `docs/packages/autoloader.md`；
- 自研解析器输出的树 JSON 与 markmap 生态兼容（`--format markmap`）。
