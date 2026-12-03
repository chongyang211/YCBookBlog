---
name: pptx-automation
display_name: "演示文稿自动化"
display_name_en: "PPTX Automation"
description: "制作、读取、修改 PowerPoint 演示文稿时使用。覆盖：从大纲或主题生成汇报 PPT、答辩 PPT、路演 PPT、教学课件；提取 .pptx/.potx 里的文字、表格、图表数据、演讲备注；按现有模板填充新内容、增删调序页面、合并拆分文稿；交付前自动过内容、结构、视觉三道检查。用户提到 PPT、幻灯片、演示、汇报、答辩、路演、deck、slides、presentation 或给出 .pptx/.potx 文件名时触发，无论后续拿这些内容做什么。"
description_zh: "从大纲生成中文场景演示文稿（汇报/答辩/路演），提取与编辑 .pptx/.potx 内容，交付前自动跑内容、结构、视觉三道质检"
description_en: "Generate scene-based decks from outlines, extract and edit .pptx/.potx content, and run content, structure and visual QA before delivery"
version: 2.0.0
author: "杨充"
examples_zh:
  - "把这份大纲做成 15 分钟的工作汇报 PPT"
  - "提取这份 PPT 每页的标题、表格和图表数据"
  - "把新季度数据填进模板，其他页原样保留"
  - "给这 20 页 PPT 做一遍交付前检查"
examples_en:
  - "Turn this outline into a 15-minute business review deck"
  - "Extract titles, tables and chart data from this PPT"
  - "Fill new quarterly numbers into this template"
---

# 演示文稿自动化

一套面向中文办公场景的 PPT 工程方法与自研工具链：**定盘 → 生成 → 验收**三段推进，每段有硬性产出，不允许跳段。

`.pptx` 文件本质是一组 XML 部件打成的 ZIP 包：创建走生成库，修改走「解包、改 XML、回包」，读取与验收走本技能的 `scripts/` 工具。

## 什么时候走哪条路

| 任务 | 路径 |
|---|---|
| 从大纲/主题新建 | 生成路径：写 pptxgenjs 脚本（见「生成：新建」），产结构化文稿 |
| 改现有文稿 / 填模板 | 编辑路径：解包修改（见「生成：编辑与模板」），用 slide_dup / slide_clean |
| 读内容 | `python scripts/deck_extract.py 文件.pptx` |
| 交付前检查 | 三道关（见「验收」），全过才算完成 |

## 第一步：定盘（不问清不动手）

动第一行代码之前，把四件事确认或合理假设（假设要明说）：

1. **场景**：工作汇报 / 答辩 / 路演 / 教学 / 自由？场景决定模板（`templates/scenes/`）与结构；
2. **时长与页数**：现场讲按每页 1.5~2 分钟倒推页数；发出去读的按信息密度配页；
3. **听众与用途**：决策、共识、评审、教学？现场讲要留提问时间，发出去读的要自洽；
4. **素材清单**：数据、图表、品牌色、logo、必须出现的结论。缺什么追问，不编造。

**中文汇报骨架（默认）**：结论先行 → 分主题推进（一页一结论）→ 风险与求助 → 行动收尾。
场景化骨架见 `templates/scenes/*.json`：每个文件含页序、每页要点、场景规则和配套主题色，直接读 JSON 照办。

## 第二步：生成

### 新建：pptxgenjs 工程法

写 Node 脚本生成（`pptxgenjs` 已预装；`require` 失败才 `npm install pptxgenjs`）。结构化文稿的构建次序：

1. **定主题对象**（字体两种 + `dk1/lt1/dk2/lt2/accent1..6/hlink/folHlink` 十二色，六位十六进制不带 `#`）。配色从场景模板取，不自造；
2. **画布先设 `pres.layout`**：默认 `LAYOUT_16x9` 是 10×5.625 英寸，不是宽屏 13.3×7.5（`LAYOUT_WIDE`）。超界坐标会被照写不报错，形状直接消失在页外；
3. **每种页面框架做一个版式**（`defineSlideMaster()`，产出的是 slideLayout 不是母版）：封面、结论页、双栏、数据页、收尾各一套；页脚、logo、页码放版式，永不放页面上；
4. **按名字填内容**：`addSlide({ masterName })` 后 `addText("…", { placeholder: "标题名" })`，位置尺寸颜色由占位符说了算。拼写错静默失败（内容落在 0,0）——生成的每页都要过视觉检查兜底；
5. **写入后套主题**：`writeFile()` 之后再跑 `python scripts/deck_theme.py 文件.pptx templates/scenes/weekly-report.json`（工具自动取场景里的 `theme` 节点），不跑这步主题色不生效（pptxgenjs 写不了主题色）。

**高频翻车点（每条都造成过实际损坏，不是风格建议）：**

- 十六进制色写 `#` 前缀或 8 位（透明度烘进色值）会产出 PowerPoint 拒收的文件；透明用 `transparency`（填充/图片）与 `opacity`（阴影），两者不通用；
- 阴影 `offset` 必须非负；朝上的影子用 `angle: 270`；
- 列表每项设 `bullet: true` + 除末项外 `breakLine: true`；段距用 `paraSpaceAfter`；不手打「•」；
- option 对象被库原地改写（数值转 EMU），不要在两次调用间共享同一个阴影/样式对象；
- 图表一律原生 `addChart()`：堆叠图的标签位只能 `ctr/inEnd/inBase`（`outEnd` 损坏文件）；双轴组合图必须同时给 `valAxes` 与 `catAxes` 各两项，缺了 PowerPoint 整图丢弃。单图表里多写一个未使用的 `axId` 是 pptxgenjs 的正常输出，**不要手改它**，`deck_check` 只在组合图里才把未声明的轴判为损坏；
- 图表文字不走主题：给图表字体选项传 `"+mn-lt"`（正文字体引用）；
- 一个文件一个 `new pptxgen()` 实例；`pres.company` 与版式 `title` 不做 XML 转义，含 `&` 要自己写 `&amp;`；
- 无占位符的 `addText` 要 `isTextBox: true`（否则读屏器当图形朗读）；与形状对齐的文本框设 `margin: 0`（自带内边距）；
- 图标：`react-icons` 转 SVG、`sharp` 栅格化 ≥256px、以 `image/png;base64,` 前缀插入（四个 npm 包已预装）；
- 写完必跑 `python scripts/deck_check.py 文件.pptx`，每条报错都附修法，修在生成器里再重建。

**页面质量**按 `references/design-system.md` 执行：字号层级、中文排版细则（行首标点、数字单位不拆行、中英空格）、版式六件套、双重禁忌清单。每页至少一个视觉元素，纯文字页不出厂。

### 编辑与模板

先看再动：`python scripts/deck_thumbs.py 模板.pptx --prefix 按文稿命名` 出标注网格挑版式；`deck_extract.py` 出全稿文本对照内容映射。**前缀必传**，同目录多稿会互相覆盖网格。

```bash
python3 -c "import zipfile; zipfile.ZipFile('稿.pptx').extractall('unpacked')"
python scripts/slide_dup.py unpacked/ slide2.xml --after slide2.xml  # 复制页，自动登记
# 删页/调序：改 ppt/presentation.xml 的 sldIdLst
python scripts/slide_clean.py unpacked/                              # 清孤儿页与无引用媒体
# 改内容：直接编辑 ppt/slides/slideN.xml
(cd unpacked && zip -XrDy ../新稿.pptx .)                            # 目录内打包；先 rm 旧产物
python scripts/deck_check.py 新稿.pptx --original 稿.pptx
```

纪律：

- **结构活（增删调序）全部做完再改内容**——复制页是原样拷贝，后复制会把改动一起带走；clean 会删掉 sldIdLst 里没有的页，包括刚写完的；
- 复制页**引用**源页的图表/嵌入对象而非克隆：改一份图表两页同变，需要独立就先改后复制；
- 填模板时「槽位数 ≠ 内容数」：三个人的团队删掉第四个人的整组（图+文），不是只删字；每个列表项一个 `<a:p>`，标题类文本 `<a:rPr>` 加 `b="1"`；首尾空格文本加 `xml:space="preserve"`；XML 解析用 `defusedxml`，标准库 ElementTree 会改写命名空间前缀导致文件损坏；
- 旧 `.ppt` 先转格式：`soffice --headless --convert-to pptx`；`.potx` 同法解包回包，扩展名保持；
- 改完跑 `deck_check.py --original 模板.pptx`：模板自带的历史瑕疵会被基线过滤，报出来的才是你引入的。

## 第三步：验收（三道关，全过才算完成）

1. **内容关**：`python scripts/deck_extract.py 成品.pptx` 通读——缺内容、错别字、页序错、残留占位文本（搜 `lorem`、`TODO`、`XX`）就地修；
2. **结构关**：`python scripts/deck_check.py 成品.pptx [--original 模板.pptx]`——零错误才放行；
3. **视觉关**：`python scripts/deck_thumbs.py 成品.pptx --prefix 成品名` 逐页看图，抓：文字溢出（最高发）、元素重叠、页脚相撞、间距不匀、低对比、同类页标题漂移、数字单位被拆行、占位残留。**修过的页重渲染再看，两轮仍有问题升级处理，不无限打磨。**

依赖缺失时 `deck_convert/deck_thumbs` 会给中文安装提示（macOS `brew install libreoffice poppler`）；只有视觉关跑不了时，交付物要注明「未做视觉复核」。

## 工具速查（scripts/，全部自研）

| 工具 | 干什么 |
|---|---|
| `deck_extract.py` | 全稿读成结构化 Markdown（标题/正文/表格/图表数据/图片说明/备注） |
| `deck_check.py` | 结构与损坏模式检查：zip、XML、页面登记、危险色值、堆叠图标签位、双轴声明、重复关系 |
| `deck_theme.py` | 把场景主题 JSON（12 色 + 字体）写进文稿主题部件 |
| `slide_dup.py` | 复制页并自动完成内容类型、关系、sldIdLst 三方登记（支持目录与文件两种模式） |
| `slide_clean.py` | 清理孤儿页面与无引用媒体/图表/嵌入件 |
| `deck_convert.py` | pptx→pdf→逐页图片（soffice/pdftoppm 包装，缺依赖给中文提示） |
| `deck_thumbs.py` | 逐页缩略图 + 标号拼贴网格（Pillow），挑版式与视觉 QA 用 |
| `doctor.py` | 环境依赖探针：核心/生成/视觉三档能力位，缺什么给中文安装提示（`--json` 供云端收集） |

## 依赖

pptxgenjs（npm）、react-icons/react/react-dom/sharp（npm，仅图标用）· python-pptx、Pillow、defusedxml（pip）· LibreOffice + Poppler（仅视觉 QA 需要，缺失自动降级）。

> **出处说明**：本技能的文本、工作流与 scripts/ 工具链均为原创实现；构建方法在起草时参考了公开的 OOXML 规范与社区通行的 pptxgenjs 使用经验，未复制任何第三方代码或文档文本。
