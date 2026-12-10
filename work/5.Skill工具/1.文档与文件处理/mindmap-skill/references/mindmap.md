
# Markdown → 思维导图

## 用法速查

| 产物 | 命令 | 说明 |
|---|---|---|
| 交互 HTML | `python scripts/mindmap/md2html.py in.md [-o out.html] [--theme classic\|cards\|minimal] [--layout tree\|two-sided\|org-chart] [--color-scheme light\|dark\|auto] [--no-toolbar] [--no-header] [--title X]` | 浏览器打开即折叠/缩放/拖拽；渲染端为 markmap autoloader（CDN） |
| 静态 SVG | `python scripts/mindmap/md2svg.py in.md [-o out.svg]` | 自研水平树布局，无网络依赖，可直接插入文档/PPT |
| 树 JSON | `python scripts/mindmap/md2json.py in.md [-o out.json] [--format detail\|markmap]` | `detail` 含 level/type；`markmap` 为官方兼容结构 `{content, children}` |

退出码约定：文件不存在 = 1，空大纲（无标题无列表）= 2，其他解析错误 = 3。

## 行为细节

- **标题层级**：`#` 为一级分支，`##` 次级，最深 `######`；同级按出现顺序排列；
- **列表嵌套**：缩进 2 空格为一层（tab 按 4）；有序列表 `1.`/`1)` 与无序 `- * +` 同等对待，序号不入节点文本；
- **段落并入**：标题/列表项下方的普通段落文本并入该节点（空格连接），不单独成节点；
- **代码围栏**：``` 与 ~~~ 围栏内的一切内容不参与解析；
- **frontmatter**：剥离且 `title:` 字段作为整图标题（优先级：`--title` 参数 > frontmatter title > 首个 H1 > 文件名）；
- **内联剥离**：加粗、斜体、删除线、行内代码去标记；`[文字](链接)` 保留"文字"；`![alt](图)` 丢弃；
- **HTML 转义**：Markdown 嵌入 `<script type="text/markdown">` 前转义 `</script` 与 `<!--`，防止提前闭合标签。

## 边界与取舍

- **交互 HTML 需要网络**：autoloader 从 jsdelivr CDN 加载渲染代码，离线环境请改交静态 SVG；
- **静态 SVG 是自绘布局**：视觉与 markmap 官方交互版不同（更朴素），胜在零依赖、可复制进任何文档；
- **表格/引用块/图片**不进导图：解析器只吃标题与列表骨架；
- **深层嵌套**：SVG 每层固定横向步进，6 级以上建议先精简大纲；
- **SVG 颜色**：顶层分支按 8 色板循环取色，子级继承父色，根节点灰色。

## 来源与适配

- 交互渲染采用 markmap 官方文档推荐的 autoloader 集成（block 属性：`data-theme`/`data-layout`/`data-color-scheme`/`data-toolbar` 等），见 markmap-master 仓库 `docs/packages/autoloader.md`；
- markmap 仓库的完整管线（remark → mdast → tree → layout → render）需要 Node 环境，本技能未打包其构建产物；如需公式、代码高亮等完整特性，可在本机 `npm install @markmap/autoloader` 后自托管，或直接用官方 `markmap` CLI；
- 自研解析器输出的树 JSON 与 markmap 生态兼容（`--format markmap`）。
