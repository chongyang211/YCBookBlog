> **模块：Word 文档处理（docx）**
> 来源：[anthropics/skills](https://github.com/anthropics/skills)（Apache-2.0），本文件为中文译本，命令、代码与脚本原文未改动。
> 路径适配：原文中的 `scripts/` 在本技能中位于 `scripts/docx/`；原文中的 `references/` 内联于 references 各文档。

# DOCX 创建、编辑与分析

`.docx` 本质是一组 XML 打成的 ZIP 包。按任务选路径：

| 任务 | 做法 |
|---|---|
| **新建**文档 | 写 `docx`（npm）脚本——见下方翻车点 |
| **编辑**现有文档 | 解包 → 改 `word/document.xml` → `zip` 回包（docx-js 打不开已有文件） |
| **读取**内容 | `pandoc -t markdown file.docx` |

> 下文脚本路径均相对本技能目录。

## 用 docx-js 新建——翻车点

`docx` 已预装，不要先跑 `npm install`；直接写脚本 `require('docx')`。仅当 require 失败时再 `npm install docx`。模型熟悉 API，坑在下面：

- **页面尺寸默认 A4**。要 US Letter 就设 `page: { size: { width: 12240, height: 15840 } }`（DXA 单位；1440 = 1 英寸）。
- **横向页面**：传纵向尺寸并加 `orientation: PageOrientation.LANDSCAPE`——docx-js 内部自行交换宽高。
- **表格要双份宽度**：表格设 `columnWidths`，同时每个单元格设 `width`，都用 `WidthType.DXA`（PERCENTAGE 在 Google Docs 里会坏）。各列宽之和必须等于表宽。
- **表格底纹**：用 `ShadingType.CLEAR`，绝不用 `SOLID`（会渲染成黑块）。
- **列表**：绝不手打 `•`，用 `numbering` 配置 + `LevelFormat.BULLET`。
- **`ImageRun` 必须给 `type:`**（`"png"`、`"jpg"` 等）。
- **`PageBreak` 必须放在 `Paragraph` 里**。
- **绝不使用 `\n`**——用多个独立的 `Paragraph` 元素。
- **标题**：在 `styles.default` 里把用到的每一级都设样式（`title`、`heading1`、`heading2`…）：`heading1: { run: { font: "Arial", size: 32, bold: true }, paragraph: { spacing: { before: 240, after: 120 }, keepNext: true } }`。每级都要自己的字体（即使有文档默认值）、`before` 与 `after`（即使为 0）和 `keepNext`：内建样式这些都没设。
- **目录（TOC）**：标题必须用内建 `HeadingLevel.*`；自定义标题样式要设 `outlineLevel`，否则进不了目录。
- **不要拿表格当水平分隔线**——用段落底边框。
- **点线引导 / 同行右对齐**：在 `TextRun` 里用 `PositionalTab`（`alignment: PositionalTabAlignment.RIGHT`、`leader: PositionalTabLeader.DOT`），不要用字面 `.` 或空格填充。

## 校验产出

写出 `.docx` 后要渲染出来亲眼检查：

```bash
zip -d output.docx '*/' >/dev/null || true   # 去掉 ZIP 里的目录条目：经云端协同编辑打开时 Word 曾因此拒收文件
python scripts/office/soffice.py --headless --convert-to pdf output.docx
pdftoppm -jpeg -r 100 output.pdf page
ls page-*.jpg   # 然后逐张查看
```

`pdftoppm` 会按总页数宽度给页号补零（`page-01.jpg`…`page-12.jpg`）。

## 编辑现有文档

旧 `.doc` 必须先转格式：`python scripts/office/soffice.py --headless --convert-to docx file.doc`。

```bash
python3 -c "import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall('unpacked')" doc.docx   # 不要用 unzip，它会恢复符号链接——外部来的 docx 不可信
python scripts/merge_runs.py unpacked/   # 合并碎片化 run，让文本可以被找到
# 就地编辑 unpacked/word/document.xml —— 不要重新排版或美化打印
(cd unpacked && rm -f ../out.docx && zip -XrDy ../out.docx .)
python scripts/office/validate.py out.docx --original doc.docx   # XSD 校验；--auto-repair 可修常见问题
# 做修订（redlining）？加 --author "<你的修订署名>" 检查每处修改是否都被跟踪
```

Word 会把文本拆散到许多 `<w:r>` run 里（修订 ID、拼写检查标记），所以文档里看得见的短语在 XML 里往往不是连续字符串。`merge_runs.py` 把 `word/document.xml` 中相邻且格式相同的 run 合并，不改变内容与渲染；它也接受 `.docx` 直接输入（`python scripts/merge_runs.py doc.docx -o merged.docx`）。

**修订（tracked changes）**：做修订时用 `--author "<你的修订署名>"` 校验（需配 `--original`）——它会报告你改了却没包 `<w:ins>`/`<w:del>` 的文本，这种遗漏很容易发生且在接受视图里不可见。包裹 run 时要带 `w:id`、`w:author`、`w:date` 属性的 `<w:ins>`/`<w:del>`。`<w:del>` 内部的文本元素是 `<w:delText>` 而不是 `<w:t>`。删除段落标记（`<w:pPr><w:rPr><w:del w:id=".." w:author=".." w:date=".."/></w:rPr></w:pPr>`）表示"本段并入下一段"——因此删掉一整段等于做这件事再给每个 run 包上 `<w:del>`。`<w:del/>` 必须位于 rPr 其他子元素之前，顺序是 schema 强制的。

生成一份接受全部修订的干净副本：`python scripts/accept_changes.py in.docx out.docx`。

接受"已删除的段落标记"本应把该段并入下一段，runs 全部被删的段落会随之消失。Word 自己会这么做；`accept_changes.py` 和 `pandoc --track-changes=accept` 不总是。两者失败方式相同——删掉文本却留下空段落，若是自动编号列表就会读起来像一个多余空项目符号：

- `pandoc --track-changes=accept` 从不合并段落；
- `accept_changes.py`（走 LibreOffice）合并正确，但被删段落后面紧跟空隔段时例外。

任一视图里的空项目符号都是该视图的呈现伪影，不是文档缺陷。段落删除请在 XML 层面核对。

## 批注（Comments）

批注需要六个交叉关联的文件。用助手脚本——目录模式适合你还要编辑 `document.xml` 的场景（省一次解包/回包），其余用 `.docx` 直改模式：

```bash
# 对已解包目录操作（还要放置锚点标记时首选）
python scripts/comment.py unpacked/ "Fees & expenses cap is too low"
python scripts/comment.py unpacked/ "Agreed" --parent 0

# 对 .docx 直接操作
python scripts/comment.py contract.docx "This cap is too low" -o annotated.docx
```

脚本会写 `comments.xml`、`commentsExtended.xml`、`commentsIds.xml`、`commentsExtensible.xml`、关系文件与 content-type 覆盖项，批注 ID 自动分配。随后它会打印需要加进 `word/document.xml` 的 `<w:commentRangeStart>`/`<w:commentRangeEnd>`/`<w:commentReference>` 片段，让批注锚定到具体文本——没放这些标记前，批注存在但不可见。

## 依赖

`docx`（npm，已预装——仅当 `require('docx')` 失败才安装）· `pandoc` · LibreOffice（`soffice`）· `pdftoppm`（Poppler）
