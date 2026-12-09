> **模块：Markdown ↔ Office 转换（convert，自研）**
> 本模块为本技能原创（© 2026 杨充），不来自上游 anthropics/skills；其余模块脚本位于 `scripts/<上游模块名>/`。

# Markdown 与 Office 互转

六个脚本，覆盖 Markdown 与 Word、PPT、Excel 的双向转换，以及 PPT 讲稿提取。**转换是"保内容"不是"保排版"**：样式复杂的文件转换后需要人工整理。

## 用法速查

| 任务 | 命令 | 依赖 |
|---|---|---|
| .md → .docx | `python scripts/convert/md2docx.py in.md [-o out.docx] [--toc] [--reference-doc 样式.docx]` | pandoc |
| .docx → .md | `python scripts/convert/docx2md.py in.docx [-o out.md] [--extract-media 目录]` | pandoc |
| .md → .pptx | `python scripts/convert/md2pptx.py in.md [-o out.pptx] [--reference-doc 模板.pptx]` | pandoc |
| .pptx → .md | `python scripts/convert/pptx2md.py in.pptx [-o out.md]` | python-pptx |
| .md → .xlsx | `python scripts/convert/md2xlsx.py in.md [-o out.xlsx]` | openpyxl |
| .xlsx → .md | `python scripts/convert/xlsx2md.py in.xlsx [-o out.md]` | openpyxl |

## 行为细节与边界

- **md2docx / md2pptx / docx2md**：底层是 pandoc。`--reference-doc` 传入样式模板可控制字体与版式；docx→md 用 `--extract-media` 导出文档内图片，反向转换时相对路径图片会自动嵌入。
- **md2pptx** 产出 pandoc 基础版式：`##` 为页标题、`---` 分页。中文汇报的精细排版（场景模板、主题色、交付前质检）不要用它，改走 pptx 模块的工程法（`references/pptx.md`）。
- **pptx2md**：逐页提取标题（`##`）、正文（列表项带 `- `）、表格（转 Markdown 管道表）与演讲备注（`> 备注：`）；无标题的页用「第 N 页」占位。
- **md2xlsx**：只识别 Markdown 管道表格，每张表写一个 sheet（取表格前最近的标题做 sheet 名，超长与非法字符自动处理，重名加序号），首行加粗；正文段落不会进入 Excel。
- **xlsx2md**：每个非空 sheet 输出 `## sheet 名` 章节与管道表格；`data_only` 模式取公式的**计算值**而非公式本身，需先经 Excel/LibreOffice 保存过才有缓存值。
- **.md → .pdf 不在速查表内**：先 `md2docx` 再 `soffice --headless --convert-to pdf out.docx`，或按 pdf 模块（`references/pdf.md`）生成。

## 典型组合

- 旧 `.doc` 手稿转 Markdown：先 `soffice --headless --convert-to docx`，再 `docx2md`；
- PPT 讲稿整理成文章：`pptx2md` 后人工改写；
- 多张表格在文档与 Excel 之间往返：`xlsx2md` 贴入文档 → 修改 → `md2xlsx` 回填。
