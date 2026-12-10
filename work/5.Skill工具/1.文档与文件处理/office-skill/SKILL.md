---
name: office-skill
display_name: "Office 文档工具箱"
display_name_en: "Office Suite Toolkit"
description: "处理 Word、Excel、PPT、PDF 四类 Office 文件时使用：创建、读取、编辑、批注与修订、填 PDF 表单、公式重算、生成图表幻灯片、加水印加解密，也用于把网页、CSV、EPUB、RSS、Jupyter 笔记本转成 Markdown，以及协作起草 PRD、技术 spec、决策文档。覆盖 .docx/.dotx、.xlsx/.xlsm/.xltx/.csv/.tsv、.pptx/.potx、.pdf。用户提到 Word、Excel、PPT、幻灯片、表格、文档、PDF、表单、格式转换或给出上述扩展名文件时触发，无论后续拿这些内容做什么。"
description_zh: "Word、Excel、PPT、PDF 四类 Office 文件的创建、读取、编辑与 PDF 表单填写，附格式转换与文档协作写作"
description_en: "Create, read and edit Word, Excel, PowerPoint and PDF files, fill PDF forms, and co-author structured documents"
version: 1.2.0
author: "杨充"
examples_zh:
  - "把这份 PDF 合同的表单填好：姓名张三、金额 1000，填完转图片检查位置再给我"
  - "这份 Excel 财务模型 Q4 列还是空的，把公式补全、重算一遍，公式错误清零后再交付"
  - "按这份 Word 模板生成会议纪要，保留页眉页脚和样式，把上次遗留的两条批注答复掉"
examples_en:
  - "Fill in this PDF contract form: name Zhang San, amount 1000; render it to images to check placement before handing back"
  - "This Excel financial model has an empty Q4 column: complete the formulas, recalc, and deliver with zero formula errors"
  - "Generate meeting minutes from this Word template keeping styles, and reply to the two pending comments"
---

# 🧰 Office 文档工具箱

给 AI 装上 Office 全家桶：**新建、修改、读取、校验**四类文件一条龙，交付的不是碰运气的输出，而是**校验过、渲染看过、能正常打开**的文件。六个模块各管一摊，共用一条纪律链：**定任务 → 读参考 → 用脚本执行 → 交付前校验**。

## 🗺️ 能力地图

| 模块 | 能做什么 | 脚本 | 执行细节 |
|---|---|---|---|
| 📄 **Word** | 新建文档、改 XML、**批注**、**修订（tracked changes）**、合并碎 run、XSD 校验 | `scripts/docx/` | `references/docx.md` |
| 📊 **Excel** | 公式与格式、**重算闭环（公式错误清零）**、财务模型规范、数据清洗 | `scripts/xlsx/` | `references/xlsx.md` |
| 🎞️ **PPT** | 结构化生成（主题+版式+占位符）、增删调序页、模板填充、**三道 QA** | `scripts/pptx/` | `references/pptx.md` |
| 📕 **PDF** | 读取/合并/拆分/旋转/水印/加解密/OCR、**表单识别与填写（含扫描件）** | `scripts/pdf/` | `references/pdf.md`、`pdf-forms.md` |
| 🔄 **转 Markdown** | 网页、CSV、EPUB、RSS/Atom、Jupyter 笔记本、纯文本 → Markdown | `scripts/md/` | `references/md.md` |
| ✍️ **协作写作** | PRD / 技术spec / 决策文档三阶段方法论（背景收集→逐节打磨→读者测试） | 无脚本 | `references/doc-coauthoring.md` |

## 🧭 路径思维图

```text
用户任务
├── 🆕 新建文件 ──→ 生成库（docx-js / openpyxl / pptxgenjs / reportlab）
├── ✏️ 修改文件 ──→ 解包 → 改 XML → 回包（docx / pptx）或 openpyxl 直改（xlsx）
└── 👀 读取内容 ──→ pandoc / markitdown / slide_text.py / pdfplumber
                          ↓ 三条路殊途同归
              ✅ 交付前校验（任一不过就不交付）
              ├─ schema 校验（scripts/office/validate.py，ISO 29500）
              ├─ 公式重算（recalc.py，错误清零）
              └─ 转图目检（soffice → pdftoppm，逐页看）
```

**触发判定**：用户提到 Word/Excel/PPT/PDF/幻灯片/表格/文档/表单，或给出上述扩展名的文件，一律走本技能；一个任务涉及多类文件时，分别读对应参考文档。反向排除：以 Word/HTML/独立脚本为主要交付物时不要套用表格模块。

## 📋 典型场景

- 「把这份 PDF 合同的表单填好」→ 有可填字段走提取→填写→回读验证，扫描件走结构提取+坐标校验（📕 pdf-forms）；
- 「Excel 打开一堆 #REF!」→ `recalc.py` 重算拿 `error_summary`，逐格修复到清零（📊 xlsx）；
- 「给这条条款加批注，标记法律风险」→ `comment.py` 自动登记 6 个交叉关联部件（📄 docx）；
- 「把付款周期 30 天改成 45 天，要留修订记录」→ `<w:ins>`/`<w:del>` 包裹 + `--author` 校验修订完整性（📄 docx）；
- 「这份 30 页 PPT 删到 10 页，别留垃圾」→ `<p:sldIdLst>` 定稿后 `clean.py` 清孤儿资源 + validate（🎞️ pptx）；
- 「这个网页/这本电子书转成 Markdown 存档」→ `md_convert.py` 按扩展名派发（🔄 md）；
- 「帮我起草一份架构决策文档」→ 三阶段协作写作，最后用无上下文的"读者"测盲点（✍️ doc-coauthoring）。

## 📏 通用纪律（六个模块都适用）

1. **先读后写**：修改现有文件前，先用该模块的提取/读取命令看清结构，不要凭想象改；
2. **创建走库、修改走解包**：新建文件用生成库（各参考文档开头有精确清单）；修改现有文件走「解包、改 XML、回包」，改完必跑校验；
3. **路径口径**：参考文档中提到的 `scripts/` 均指本技能的 `scripts/<模块名>/`；
4. **依赖先装后跑**：缺依赖先装再继续，装不上就明确告诉用户哪一步做不了，不静默降级；
5. **交付前校验**：校验通过 ≠ 内容正确，但校验不过一定不能交付；
6. **不编造**：文件里没有的内容不要脑补，数据缺失时向用户确认。

## 🧪 自测与打包

- **自动化测试**：`python3 tests/run_tests.py` 覆盖五个模块 22 个场景（正常路径、错误路径、编码边界、坐标拦截），缺依赖自动 SKIP 并给原因；`--only md,docx` 单跑模块。交付某模块前先单跑它的测试。
- **打包发布**：根目录 `./pack.sh` 生成 `office-skill.zip`（压缩目录本身、顶层含 SKILL.md，自动排除 tests/ 与开发产物）。三条发布路线（本地自用 / SkillHub 社区 / 开放平台市场）与自检清单见 `doc/06.自测发布指南.md`。
- **发布前必查**：`name` 与目录名一致、frontmatter 冒号后有空格、`description` 含触发词、包内引用文件齐全、无硬编码密钥与个人路径。
