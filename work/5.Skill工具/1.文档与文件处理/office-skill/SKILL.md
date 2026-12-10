---
name: office-skill
display_name: "Office 文档工具箱"
display_name_en: "Office Suite Toolkit"
description: "处理 Word、Excel、PPT、PDF 四类 Office 文件以及 Markdown 与它们互转时使用，也用于方案、技术文档、决策文档等结构化协作写作。覆盖：创建与编辑 .docx/.dotx、.xlsx/.xlsm/.xltx/.csv/.tsv、.pptx/.potx；PDF 读取、合并拆分、旋转、水印、表单填写、加解密、OCR；Markdown 转 Word/PPT/Excel 表格及反向提取；网页 HTML、CSV、EPUB、RSS/Atom、Jupyter notebook 转为 Markdown；从这些文件提取文字、表格、图表数据与备注。用户提到 Word、Excel、PPT、幻灯片、表格、文档、PDF、Markdown、网页/EPUB/订阅转换或给出上述扩展名文件时触发，无论后续拿这些内容做什么。"
description_zh: "Word、Excel、PPT、PDF 四类 Office 文件的创建、读取、编辑与 PDF 表单填写，附结构化文档协作写作流程"
description_en: "Create, read and edit Word, Excel, PowerPoint and PDF files, fill PDF forms, and co-author structured documents"
version: 1.0.0
author: "杨充"
examples_zh:
  - "把这份季度数据整理成 Excel 表格并加上图表"
  - "读取这份 PDF 合同，把里面的表单字段填好"
  - "按这份 Word 模板生成会议纪要，保留页眉页脚和样式"
examples_en:
  - "Turn this quarterly data into an Excel sheet with charts"
  - "Read this PDF contract and fill in its form fields"
  - "Generate meeting minutes from this Word template keeping styles"
---

# Office 文档工具箱

处理 Word、Excel、PowerPoint、PDF 四类 Office 文件的一体化技能，附 Markdown 互转与结构化文档协作写作流程。docx、xlsx、pptx、pdf、doc-coauthoring 五个模块的脚本与参考文档迁移自 Anthropic 官方 [skills](https://github.com/anthropics/skills) 仓库（Apache-2.0，原文未改动），convert 模块为本技能自研；整体按「**定任务 → 读参考 → 用脚本执行 → 交付前校验**」推进。

## 什么时候用哪个模块

| 用户任务 | 参考文档（先读再动手） | 模块脚本 |
|---|---|---|
| Word：创建/读取/编辑 `.docx`/`.dotx`，目录、页眉页脚、批注、修订、图文替换 | `references/docx.md` | `scripts/docx/` |
| Excel：打开/编辑 `.xlsx`/`.xlsm`/`.xltx`/`.csv`/`.tsv`，公式、格式、图表、数据清洗 | `references/xlsx.md` | `scripts/xlsx/` |
| PPT：创建/读取/编辑 `.pptx`/`.potx`，幻灯片增删、版式、备注、合并拆分 | `references/pptx.md` | `scripts/pptx/` |
| PDF：读取/提取、合并/拆分、旋转、水印、加解密、OCR | `references/pdf.md` 与 `references/pdf-reference.md` | `scripts/pdf/` |
| PDF 表单：识别可填字段并填写 | `references/pdf-forms.md` | `scripts/pdf/` |
| 协作写作：方案、技术 spec、决策文档等结构化长文 | `references/doc-coauthoring.md` | 无（纯方法论） |
| Markdown ↔ Office：.md 与 .docx/.pptx 互转、md 表格与 .xlsx 互转、PPT 讲稿提取 | `references/convert.md` | `scripts/convert/`（自研） |
| 通用格式 → Markdown：网页 .html/.htm、CSV、EPUB、RSS/Atom、.ipynb、纯文本/JSON 提取为 Markdown | `references/md.md` | `scripts/md/`（迁移自 Microsoft markitdown） |

**触发判定**：用户提到 Word/Excel/PPT/PDF/幻灯片/表格/文档，或给出上述扩展名的文件，一律走本技能；一个任务涉及多类文件时，分别读对应参考文档。反向排除：以 Word/HTML/独立脚本为主要交付物时不要套用表格模块。

## 通用纪律（五个模块都适用）

1. **先读后写**：修改现有文件前，先用该模块的提取/读取命令看清结构，不要凭想象改；
2. **创建走库、修改走解包**：新建文件用生成库（各参考文档开头有精确清单）；修改现有文件走「解包、改 XML、回包」，改完必跑该模块的校验脚本；
3. **路径口径**：参考文档中提到的 `scripts/` 均指本技能的 `scripts/<模块名>/`，`references/` 内容已内联为对应的 references 文档；
4. **依赖先装后跑**：各参考文档列有所需 pip/npm 依赖，缺失先装再继续，装不上就明确告诉用户哪一步做不了，不静默降级；
5. **交付前校验**：生成或修改的文件先用模块自带校验脚本过一遍，确认能正常打开再交付；
6. **不编造**：文件里没有的内容不要脑补，数据缺失时向用户确认。

## 模块速查

- **docx**：`scripts/docx/` 下 `comment.py`（批注）、`accept_changes.py`（修订）、`merge_runs.py`（文本 run 合并），附共享 OOXML 校验库 `office/`（含 ISO 29500 schema）与批注模板 `templates/`；
- **xlsx**：`scripts/xlsx/recalc.py`（公式重算，需 LibreOffice）+ 共享校验库 `office/validate.py` 及 validators；
- **pptx**：`scripts/pptx/` 下 `add_slide.py`、`clean.py`、`thumbnail.py`、`slide_text.py`、`apply_theme.js`（需 Node.js）+ 共享校验库 `office/`；
- **pdf**：`scripts/pdf/` 下 8 个脚本，覆盖表单字段提取/填写、边界与结构检查、PDF 转逐页图片；
- **convert（自研）**：`scripts/convert/` 下 6 个脚本，md↔docx、md→pptx、pptx→md、md↔xlsx；pandoc 系三个脚本缺 pandoc 时会给中文安装提示。
- **md（迁移自 Microsoft markitdown，MIT）**：统一入口 `scripts/md/md_convert.py`，覆盖网页/CSV/EPUB/RSS/Atom/ipynb/纯文本 → Markdown；缺依赖时报错并给中文安装提示，细节见 `references/md.md`。

以上是速记，**细节与命令用法以 references/ 对应文档为准**，不要凭本节猜参数。

## 依赖总览

Python 3 与各模块参考文档列出的 pip 包（python-docx、openpyxl、python-pptx、pypdf 等）；md 模块需 beautifulsoup4、markdownify、defusedxml（charset_normalizer 可选，缺失时字符集探测自动降级）；LibreOffice（公式重算与文件转图）；Node.js（pptx 主题脚本）。云端或受限环境先跑一轮小样验证依赖齐全，再接正式任务。

## 出处与许可

docx、xlsx、pptx、pdf、doc-coauthoring 五个模块的脚本与参考文档来自 [anthropics/skills](https://github.com/anthropics/skills)（Apache License 2.0），原文未改动；md 模块的转换器迁移自 [Microsoft markitdown](https://github.com/microsoft/markitdown)（MIT License，适配改写点见 `references/md.md`），许可全文见 `references/licenses/markitdown-LICENSE`。convert 模块、md 模块统一 CLI 入口与中文组织说明为本技能原创，© 2026 杨充。
