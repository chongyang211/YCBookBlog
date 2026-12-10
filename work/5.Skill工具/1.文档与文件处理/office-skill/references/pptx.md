> **模块：PowerPoint 演示文稿处理（pptx）**
> 来源：[anthropics/skills](https://github.com/anthropics/skills)（Apache-2.0），本文件为中文译本，命令、代码与脚本原文未改动。
> 路径适配：原文中的 `scripts/` 在本技能中位于 `scripts/pptx/`；原文中的 `references/` 内联于 references 各文档。

# PPTX 创建、编辑与分析

一个 `.pptx` 就是一组 XML 打成的 ZIP 包。按任务选路径：

| 任务 | 做法 |
|---|---|
| **新建**演示文稿 | 写 `pptxgenjs` 脚本——见下方翻车点——并按[结构化演示文稿](#结构化演示文稿)搭建，除非用户只要一个快速随手稿 |
| **编辑**现有演示文稿，或基于模板构建 | 解包 → 改 `ppt/slides/slideN.xml` → 回包 |
| **读取**内容 | `python scripts/slide_text.py deck.pptx`（每页幻灯片输出一个块，以 `<!-- Slide number: N -->` 为标记）；可视化网格：`python scripts/thumbnail.py deck.pptx` |

## 脚本

路径均相对本技能目录。其余都是普通 Python、`node` 或 shell。

| 脚本 | 功能 |
|---|---|
| `scripts/slide_text.py deck.pptx` | 输出每页幻灯片的标题、文本、表格、图表数据（散点与气泡图只给系列名）、图片替代文本与演讲备注，Markdown 格式。也支持 `.potx` |
| `scripts/thumbnail.py deck.pptx [prefix]` | 生成每页幻灯片的带标签网格图，用于挑选模板版式。仅支持 `.pptx`。要传 `prefix`——默认 `thumbnails`，会覆盖同目录里其他演示文稿的同名网格 |
| `scripts/add_slide.py unpacked/ slide2.xml [--after slideN.xml]` | 复制一页幻灯片（或 `slideLayoutN.xml`），包登记全部自动完成。也可直接对 `.pptx` 操作：加 `-o out.pptx` |
| `scripts/clean.py unpacked/` | 删除不再被引用的幻灯片、媒体与关系文件。在 `<p:sldIdLst>` 定稿**之后**运行 |
| `scripts/apply_theme.js` | Node 模块：`const { applyTheme } = require("<本技能目录>/scripts/apply_theme.js")`。在 `pres.writeFile()` 之后执行 `await applyTheme("deck.pptx", THEME)`，把 `THEME` 的颜色与名称（已做 XML 转义）写进演示文稿主题，用于[结构化演示文稿](#结构化演示文稿)。也有 CLI：`node scripts/apply_theme.js deck.pptx theme.json` |
| `scripts/office/validate.py deck.pptx [--original src.pptx]` | schema、关系、内容类型、图表与幻灯片检查；每个失败都给出修复方法。凡模板衍生的演示文稿都传 `--original`——它把模板自身的 XSD 错误设为基线，避免读作你的问题 |
| `scripts/office/soffice.py --headless --convert-to pdf deck.pptx` | LibreOffice 包装——沙箱里裸 `soffice` 会挂起 |

## 用 pptxgenjs 创建——翻车点

`pptxgenjs` 已预装——不要先跑 `npm install`；直接写脚本 `require('pptxgenjs')`。仅当 require 失败再 `npm install pptxgenjs`。模型熟悉 API，坑在下面：

- **加幻灯片前先设 `pres.layout`。**默认画布 `LAYOUT_16x9` = **10" × 5.625"**，不是 13.3" 宽。越界坐标会照写不裁——形状直接不在画布上。（`LAYOUT_WIDE` 是 13.3" × 7.5"。）
- **十六进制色：不加 `#`、不给 8 位。**`color: "FF0000"`。`"#FF0000"` 和把 alpha 揉进十六进制（`"00000020"`）都会**损坏文件**。半透明：填充与图片用 `transparency: 0-100`，阴影用 `opacity: 0.0-1.0`——用在对方身上会被静默忽略。
- **pptxgenjs 会原地改写选项对象**（首次使用时把值转成 EMU）。绝不在两个 `add*` 调用间共用一个 `shadow`/选项对象——每次新建。
- **阴影 `offset` 必须 ≥ 0**——负值损坏文件。要向上投影用 `angle: 270` 配正偏移。
- **`letterSpacing` 被静默忽略**——真选项叫 `charSpacing`。
- **列表**：每项设 `bullet: true`，绝不手打 `•`（会渲染成双项目符号）。除最后一项外每个数组项都设 `breakLine: true`。项目符号段落间距用 `paraSpaceAfter`，不用 `lineSpacing`（间距巨大）。
- **每个输出文件一个 `new pptxgen()`**——绝不复用实例。
- **`rectRadius` 只对 `ROUNDED_RECTANGLE` 生效**，`RECTANGLE` 无效。
- **不支持渐变填充**——用渐变图片当背景。
- **每个不带 `placeholder` 的 `addText` 都要 `isTextBox: true`**——否则形状缺 `txBox="1"`，读屏器会把文字播报成"图形"而不是文本框。视觉上无差别。
- **文本框自带内边距**——文字要与形状、线条或图标对齐到同一 x 时，设 `margin: 0`。
- **演讲备注走 `slide.addNotes("...")`**（纯文本，每页一次），绝不放在幻灯片上的文本框里。
- **图表保持原生。**PowerPoint 能画的都走 `addChart()`（组合图传 `{type, data, options}` 数组）。库没暴露的原生特性（趋势线、误差线）就自己算出补充系列，或对生成的 OOXML 做后处理——不要退化成贴图。只有 PowerPoint 没有原生形式的图（桑基图、网络图、弦图）才用图片。
- **默认图表渲染得很秃**——无标题、无数据标签、配色老气。设 `showTitle` + `title`、`showValue: true` + `dataLabelPosition`、从你的色板取 `chartColors: [...]`，并调静边框（`catAxisLabelColor`/`valAxisLabelColor`、`valGridLine: { color, size }`、`catGridLine: { style: "none" }`、单系列设 `showLegend: false`）。
- **堆叠柱/条形图上 `dataLabelPosition` 只能是 `ctr`、`inEnd`、`inBase`。**`outEnd` 会**损坏文件**。
- **使用 `secondaryValAxis`/`secondaryCatAxis` 的组合图系列，图表选项必须同时给 `valAxes` 和 `catAxes` 各两项。**缺了它们 pptxgenjs 会写出从未声明的轴 *id*，PowerPoint **丢弃那张图**并报文件损坏。只给 `valAxes` 不够。
- **`writeFile()` 之后跑 `python scripts/office/validate.py deck.pptx`。**它能查出 PowerPoint 拒开或自动修复的大量图表与幻灯片 XML 缺陷（含上面两条），且每个失败都给修复方法。在生成器里修，不要手改打包后的 XML。
- **绝不重排 `<p:presentation>` 的子元素。**pptxgenjs 把 `<p:notesMasterIdLst>` 写在 `<p:sldIdLst>` 之后，并让两个母版共用一个主题部件。PowerPoint 照读不误——挪动该元素后，同一份文件就打不开了。
- **图标：**把 `react-icons` 渲染成 SVG（`ReactDOMServer.renderToStaticMarkup`），用 `sharp` 栅格化到 ≥256px，经 `addImage({ data: "image/png;base64," + buf.toString("base64") })` 插入——`image/png;base64,` 前缀必须带（`react-icons`、`react`、`react-dom`、`sharp` 已预装——仅当 require 失败才 `npm install react-icons react react-dom sharp`）。
- **`defineSlideMaster()` 创建的是版式（layout），不是母版**——每次调用产出一个 `slideLayoutN.xml`，都挂在一个改不了的母版下。跟用户交流时请称"版式"。
- **`pres.company` 与 `defineSlideMaster()` 的 `title` 会未转义地写进 XML**——任一处出现 `&`（`"Harrow & Sons"`）都会让 `docProps/app.xml` 或版式无法解析，`validate.py` 失败。在那里写 `&amp;`，对应的 `masterName` 也是。`title`、`subject`、`author`、节标题、`objectName`、备注与幻灯片文本已自动转义。

### 结构化演示文稿

建立在主题、版式、占位符与分节之上的演示文稿，改风格只需改一处，在 PowerPoint 里编辑也不打架。除非用户只要快速随手稿，每个新文稿都这么搭。

1. **主题先行：**`const THEME = { name, headFontFace, bodyFontFace, colors: { dk1, lt1, dk2, lt2, accent1 … accent6, hlink, folHlink } }`，颜色用十六进制。`pres.theme` 只收两个字体。此后不再点名任何字体——标题自动用标题字体，其余文字用正文字体——例外是图表文字被硬编码为 Arial：给它的 `*FontFace` 选项传 `"+mn-lt"`（主题正文字体；`"+mj-lt"` 是标题字体）。
2. **所有颜色走 `const C = pres.SchemeColor`**——`C.text1`/`C.text2` 对应 `dk1`/`dk2`，`C.background1`/`C.background2` 对应 `lt1`/`lt2`。下列选项只收十六进制色、必须从 `THEME` 读：`valGridLine.color`、`catGridLine.color`、`shadow.color`，以及单系列柱状图的 `invertedColors` 或多于一个的 `chartColors`。在这些位置传主题色会静默写成 `<a:srgbClr val="bg2"/>`，而它们是十六进制，后续改主题不会跟着变。
3. **分节：**在该节第一页幻灯片前 `pres.addSection({ title })`，之后每个 `addSlide` 带 `sectionTitle`。没带的一页——或者全部小节前置声明时，表格自动分页产生的续页——会落进游离的"Default-N"节。
4. **一种页面框架一个版式**（`defineSlideMaster()`）：标题页、分节页、仅标题、图表+点评、表格；设计有明暗交替就各做一版。文本区域是带位置、尺寸、字重与 `color` 的命名占位符——图表、图片与表格占位符也要给 `color`，否则提示文本与 run 数组会硬编码成 `000000`。页脚、logo 与 `slideNumber` 放在版式上，绝不放幻灯片上。
5. **按名填充：**`addSlide({ masterName, sectionTitle })`，然后 `addText("…", { placeholder: "title" })`，不传位置、尺寸与颜色——占位符自身的选项优先，它没设的（斜体、`align`、`fontFace`）依然生效；要给单个 run 加样式用 `[{ text, options }]`。`placeholder` 或 `masterName` 拼错会静默失败（一个落在 (0,0) 的游离文本框；或整页空白版式）。只有 `title`、`body`、`chart` 占位符能仅凭名字填充：`addImage({ placeholder })` 只取占位符的 x、y 不取尺寸（变成 1" × 1"）——请同时传 `w`/`h`。`addTable({ placeholder })` 只取 x、y——务必传 `w`；表格自动分页时会无视占位符直接冲出画布，所以还要传 `x`、`y`、`autoPageSlideStartY`（与 `y` 相同，否则续页从上边距开始排版），给版式配一个底部让开页脚的 `margin`，并经 `slide.newAutoPagedSlides` 给续页填标题。
6. **版式是页面框架，不是 Design Ideas 说的那种"版式"。**卡片、图标、数据大字与图片仍要逐页在其上组合，用主题色，并各自带 `objectName`——每条设计要点依然适用，多数内容页就落在仅标题版式上。
7. **写完再套主题：**`await pres.writeFile({ fileName: "deck.pptx" })`，然后 `await applyTheme("deck.pptx", THEME)`。pptxgenjs 写不了主题色：这一步跑之前，主题色会解析成 Office 出厂色板。它在"只收十六进制的选项里出现主题色"时抛错且不改动——修它点名的地方再重建。

## 编辑现有演示文稿与模板

先挑版式：`python scripts/thumbnail.py template.pptx template-thumbs` 生成每页幻灯片的带标签网格并打印产出的文件名——12 页以上拆成 `template-thumbs-N.jpg`。**务必传第二个参数、以该文稿命名。**默认 `thumbnails`，同一目录里给两个文稿截图会静默互相覆盖网格——先截的那个直接消失（只用于模板分析——视觉 QA 需要[转图片](#转图片)的全分辨率渲染；该脚本只收 `.pptx`，`.potx` 先复制成 `.pptx` 文件名）。配合 `slide_text.py` 把每段内容映射到模板页，并变换版式——别把每段内容都塞进同一个"标题+项目符号"页。

```bash
python3 -c "import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall('unpacked')" deck.pptx
python scripts/add_slide.py unpacked/ slide2.xml --after slide2.xml   # 复制一页（或 slideLayoutN.xml）；打印新页路径
# 调序 / 删页 = 编辑 ppt/presentation.xml 里的 <p:sldIdLst>
python scripts/clean.py unpacked/                                     # 删页之后：清掉孤儿幻灯片、媒体与关系
# 在 ppt/slides/slideN.xml 里编辑内容
(cd unpacked && rm -f ../out.pptx && zip -XrDy ../out.pptx .)         # 在目录内部打包；先 rm，否则已删除的部件会残留
python scripts/office/validate.py out.pptx --original deck.pptx
```

- **所有结构调整——加、删、调序——都要在编辑任何幻灯片内容之前完成。**`add_slide.py` 原样复制幻灯片文件，编辑后再复制会把已改内容克隆进去；`clean.py` 会删除 `<p:sldIdLst>` 里没有的幻灯片，包括你刚写的那页。
- **绝不手动复制幻灯片文件**——新幻灯片需要的登记 `add_slide.py` 全部代劳并报告产出（`Created ppt/slides/slide17.xml from slide2.xml`）。它也能直接操作文件：`add_slide.py deck.pptx slide2.xml -o out.pptx`——**必须传 `-o`，否则原地改写输入文稿。**复制出的幻灯片仍然*引用*源页的图表/SmartArt/内嵌对象部件而非克隆它们，所以改一页的图表会改到另一页。
- **如果用 `python-pptx`**，它有三件事做不到：复制幻灯片（唯一入口是 `add_slide(layout)`）、`text_frame.text = "..."` 保持格式（会把段落塌缩成单个无样式 run——改用给 `run.text` 赋值）、读取大多数模板美术用的 SVG/EMF（`add_picture` 抛 `UnidentifiedImageError`）。
- 旧版 `.ppt` 必须先转格式：`python scripts/office/soffice.py --headless --convert-to pptx file.ppt`。`.potx` 模板解包回包方式相同——输出保留 `.potx` 扩展名。
- 要复用模板里的图标或图片，复制一份已经包含它的幻灯片或版式。

往模板里填内容时：

- 写 XML 变换脚本请用 `defusedxml.minidom` 解析——OOXML 经 `xml.etree.ElementTree` 往返会重写命名空间前缀并损坏演示文稿。
- **模板槽位 ≠ 内容条目数。**模板展示 4 个团队成员而你只有 3 个时，删除第 4 人的整个组合（图片 + 文本框），不是只删文字——然后在 QA 里查残留的孤儿视觉元素。
- 每个列表项一个 `<a:p>`——绝不把多项拼进一个段落。复制同级的 `<a:pPr>` 保持间距；标题、小节头与行内标签（`Status:`、`Owner:`）的 `<a:rPr>` 加 `b="1"`。
- 项目符号从版式继承；只有要覆盖时才加 `<a:buChar>`、`<a:buAutoNum>`（编号）或 `<a:buNone>`——绝不在文本里手打 `•`。
- 首尾带空格的文本要在 `<a:t>` 上加 `xml:space="preserve"`。

## 内容与叙事流

- **一页一个信息。**演示文稿按主题推进、按信息推进。
- **常见结构是金字塔**：先给主信息，摘要预览各节，然后是各节本体，最后结论，通常附基于发现的下一步行动。
- **结构匹配体量。**短篇可以不要引言与结论；长篇可能需要话题分隔页。
- **向演示文稿的目的收束**：一个决策、一次共识、一场庆祝、化解分歧，或开启讨论。
- **按使用方式设计**。现场演讲的文稿要配讲述，可能还有讨论；预读文档必须自己扛住全部叙事。现场会议的高管听众需要少文字、强视觉。细节多、文字密的页面对领域专家或离线阅读才合适。分析型报告靠图表与表格撑。
- **现场演讲的页数配时长**：每页约 1.5-2 分钟，留出问答时间（如果有）。

## 设计要点

**别做无聊的幻灯片。**白底纯项目符号页打动不了任何人。每页从下面找想法。

### 动手前

- **选一套大胆、贴合内容的配色**：色板要让人觉得"就是为这个主题设计的"。把你的配色换到另一份完全不同的演示文稿里还"能用"，说明选得不够具体。
- **主次分明，不是平分秋色**：一个主色占主导（60-70% 视觉权重），1-2 个辅助色，一个锐利的强调色。绝不平均分配。
- **明暗对比**：标题页 + 结论页用深色，内容页用浅色（"三明治"结构）。或全程深色走高级感。
- **坚持一个视觉母题**：选一个有辨识度的元素并贯穿全篇——圆角图片框、彩色圆底图标。**不要拿色条或装饰条当母题**（见"避免"清单）。

### 配色方案

选贴合主题的颜色——别默认蓝。以下供参考：

| 主题 | 主色 | 辅色 | 强调色 |
|-------|---------|-----------|--------|
| **午夜高管** | `1E2761`（藏青） | `CADCFC`（冰蓝） | `FFFFFF`（白） |
| **森林苔藓** | `2C5F2D`（森绿） | `97BC62`（苔绿） | `F5F5F5`（米白） |
| **珊瑚活力** | `F96167`（珊瑚） | `F9E795`（金黄） | `2F3C7E`（藏青） |
| **暖陶土** | `B85042`（陶土） | `E7E8D1`（沙色） | `A7BEAE`（鼠尾草绿） |
| **海洋渐层** | `065A82`（深蓝） | `1C7293`（青蓝） | `21295C`（午夜蓝） |
| **炭黑极简** | `36454F`（炭灰） | `F2F2F2`（灰白） | `212121`（黑） |
| **青碧信赖** | `028090`（青碧） | `00A896`（海沫绿） | `02C39A`（薄荷绿） |
| **莓果奶油** | `6D2E46`（莓红） | `A26769`（灰玫） | `ECE2D0`（奶油白） |
| **鼠尾草安宁** | `84B59F`（鼠尾草） | `69A297`（桉叶绿） | `50808E`（板岩蓝） |
| **樱桃醒目** | `990011`（樱桃红） | `FCF6F5`（灰白） | `2F3C7E`（藏青） |

### 每一页

**每页都要有视觉元素**——图片、图表、图标或形状。纯文字页留不住记忆。

**布局选项：**
- 双栏（左文字、右配图）
- 图标 + 文本行（彩色圆底图标、加粗小标题、下方说明）
- 2×2 或 2×3 网格（一侧图片、另一侧内容块）
- 半出血图片（占满左或右半边）叠内容

**数据呈现：**
- 大数字标注（60-72pt 大数字，下方小标签）
- 对比栏（前后、优劣、并排选项）
- 时间线或流程图（编号步骤、箭头）

**视觉润饰：**
- 小节标题旁配彩色圆底小图标
- 关键数字或口号用斜体强调

### 字体排印

**你写进 .pptx 的字体名由用户的 PowerPoint 渲染，不是本环境。**你的视觉 QA 经 LibreOffice 渲染，缺的字体会被替换——部分替换字体宽度不同，QA 预览可能出现真实文件里没有的溢出（或塞得下）。让 QA 可信的办法：

- **安全字体**（QA 宽度保真*且*Office 自带）：**Arial、Calibri、Cambria、Times New Roman、Courier New、Bookman Old Style、Century Schoolbook**。正文与一切"必须放得下"的内容用这些。
- **零 QA 风险的个性化标题**：安全清单里的衬线标题（Cambria、Bookman Old Style、Century Schoolbook）配安全清单无衬线正文（Calibri 或 Arial）。视觉有对比，溢出检查依然可靠。
- **用户点名安全清单之外的字体**（如 Georgia、Trebuchet MS）：用户要求处照用，但容器尺寸留 ~10% 余量，且不要相信这些元素的 QA 文字适排——预览只是近似。用户未指定时，正文优先安全清单。
- **QA 不可信字体**（替换字体宽度不同——溢出检查可能出错）：Georgia、Trebuchet MS、Impact、Arial Black、Garamond、Consolas、Palatino Linotype。Calibri Light 的替换因环境而异，同样按不可信处理。配余量当标题/强调色可用；别信它们的 QA 适排。
- **绝不默认 Aptos**——Office 2023 后的默认字体既没有度量兼容的替换字体，旧版 Office 也不带，两头都不可靠。

| 元素 | 字号 |
|---------|------|
| 页标题 | 36-44pt 加粗 |
| 小节标题 | 20-24pt 加粗 |
| 正文 | 14-16pt |
| 说明文字 | 10-12pt 弱化 |

### 间距

- 边距至少 0.5"
- 内容块之间 0.3-0.5"
- 留呼吸感——别填满每一寸

### 避免（常见错误）

- **不要重复同一版式**——跨页变换栏式、卡片与标注
- **页标题不要以句号结尾**
- **同类型页面的标题位置不要漂移**——标题在顶部的内容页，每一页的位置、字体、字号与对齐都一致；不同类型的页（标题居中的分节页）可以另设
- **图表标签的样式不要图表各异**——轴标签与数据标签在全篇每张图上同色、同字体、同字号；只有图确实需要时才变（第二坐标轴、强调系列、落在深色柱上的标签）
- **正文不要居中**——段落与列表左对齐；只有标题可居中
- **字号对比别吝啬**——标题要 36pt+ 才压得住 14-16pt 正文
- **别默认蓝色**——选反映具体主题的颜色
- **间距不要随意混搭**——0.3" 或 0.5" 选一个贯穿全篇
- **不要只做一页精美其余平淡**——要么全套到位，要么全篇从简
- **不要做纯文字页**——加图片、图标、图表或视觉元素；避免纯"标题+项目符号"
- **别忘文本框内边距**——线条或形状要与文字边缘对齐时，给文本框设 `margin: 0`，或给形状偏移留出内边距
- **不要低对比元素**——图标和文字都要与背景强对比；避免浅色字配浅背景、深色字配深背景
- **绝不给标题下加装饰线**——这是 AI 生成幻灯片的标志性痕迹；改用留白或背景色
- **绝不加装饰色条**——包括：横贯整页的页眉/页脚色条、页边缘的竖向侧栏条纹、卡片或内容块边缘的细装饰条、矩形的"单边描边"。这些读起来就是 AI 填充物。想让卡片突出，用淡背景色、投影或图标——不是边缘条纹
- **别默认米黄/米色背景**——未指定背景时用白（`FFFFFF`）或用户品牌色；避免 `F5F5DC`、`FAF0E6`、`FAEBD7`、`FFF8E1` 这类暖中性默认色
- **不要交付溢出的文字**——放不下就减字号、拆页或放大容器；绝不留被截断或越界的内容。**自制文稿不要缩到字体表下限以下**（正文 14pt、说明 10pt）——到下限就删字、放大容器或拆页；编辑现有文稿或模板时随它的字号

## QA（必做）

第一次渲染通常都有几个真实问题——重叠、溢出、错位。找出并修复，只重渲染改过的页，然后停止。

### 内容 QA（必做）

```bash
python scripts/slide_text.py output.pptx
```

查缺内容、错别字、顺序错误。

**用模板时查残留占位文本：**

```bash
python scripts/slide_text.py output.pptx | grep -iE "\bx{3,}\b|lorem|ipsum|\bTODO|\[insert|this.*(page|slide).*layout"
```

grep 有结果就修掉，再宣布完成。

### 文件 QA（必做）

```bash
python scripts/office/validate.py output.pptx                      # 从零构建
python scripts/office/validate.py output.pptx --original src.pptx  # 基于模板构建
```

**凡模板衍生的文稿一律传 `--original`。**模板自身可能就带 XSD 拒收的部件，裸跑会报出一堆不是你造成的失败——而真正的回归又会藏在其间。`--original` 把 schema 与幻灯片检查以模板为基线，压掉它本来就有错误。结构类检查——关系、内容类型、图表——不受 `--original` 影响，模板遗留的问题照样报，需单独研判。

pptxgenjs 会产出 PowerPoint 拒开、其他工具全都放行的图表 XML：python-pptx 打得开，LibreOffice 渲得了染，XSD 也放行。每个失败都写明修复方法，在生成器里修完重建。

**通过不等于文件有效**：`validate.py` 查不出 PowerPoint 会自动修复的所有问题（图表元素超限重复也能通过）；从模板页删除带动画的形状时，连幻灯片的 `<p:timing>` 一起删（动画随之消失），否则 PowerPoint 会提示修复。

### 视觉 QA（必做）

把幻灯片转成图片（见[转图片](#转图片)）逐张检查。盯着生成代码久了容易看见"预期"而非"渲染结果"，要用新鲜眼光看图（有子代理的话交给子代理正合适）。要抓的用户可见缺陷：

- **文字溢出或在文本框/页面边界被截断——最先查。**最常见且必然用户可见。（字体排印里标记为预览不可信的字体，预览只是近似：信你留的 ~10% 余量，别信它表面上放得下。）
- 元素重叠（文字穿过形状、线条压字、元素堆叠）
- 来源标注或页脚与上方内容相撞
- 元素过近（< 0.3"）或卡片/分区几乎贴上
- 间距不均（一处大片空白、另一处拥挤）
- 页边距不足（< 0.5"）
- 栏式或同类元素对齐不一致
- 低对比文字（如奶油底上浅灰字）
- 换文本后模板装饰错位——如标题下划线按一行定位，替换后的标题折成两行
- 低对比图标（如深底深色图标又没有对比色圆底）
- 文本框过窄导致过度折行
- 同类型页面标题高度不一，或图表标签各图样式不一——把同类页互相对比，不只跟自己比
- 单词或数字被拆成两行——词中断行，或数字与单位分离（上一行"26"、下一行"M"）
- 残留占位内容

## 转图片

把演示文稿转成逐页图片做视觉检查：

```bash
python scripts/office/soffice.py --headless --convert-to pdf output.pptx
rm -f slide-*.jpg
pdftoppm -jpeg -r 150 output.pdf slide
ls -1 "$PWD"/slide-*.jpg
```

**把上面打印出的绝对路径直接交给看图工具。**`rm` 清掉上一轮的旧图。`pdftoppm` 按页数补零：10 页以内 `slide-1.jpg`，10-99 页 `slide-01.jpg`，100+ 页 `slide-001.jpg`。

**修复之后重跑上面全部四条命令**——必须先从改过的 `.pptx` 重新生成 PDF，`pdftoppm` 才能反映你的修改。

## 依赖

`pptxgenjs`（npm，已预装——仅当 `require('pptxgenjs')` 失败才安装）· `python-pptx`、`Pillow`、`defusedxml`、`lxml`（pip——slide_text、thumbnail、clean、validate 使用）· LibreOffice（`soffice`，沙箱环境经 `scripts/office/soffice.py` 自动配置）· `pdftoppm`（Poppler）
