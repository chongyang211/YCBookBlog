# office-skill 工具梳理文档

本目录是给人读的「导读」：每个模块一篇，讲清**背景（为什么有它）、设计（怎么实现的）、功能（能做什么）、使用（怎么上手）**。面向 AI 执行的完整操作细节在 `../references/` 各模块参考文档里，本目录只做梳理，不重复参数细节。

## 一句话定位

office-skill 是一个 Office 文件处理一体化技能：**Word、Excel、PPT、PDF 四类文件的创建、读取、编辑与校验**，外加**通用格式转 Markdown**。六个模块，每个模块 = 一份参考文档 + 一组脚本。

## 模块地图

| 模块 | 一句话 | 梳理文档 | 执行细节（references） |
|---|---|---|---|
| docx | Word 文件的生成与外科手术 | [01.Word工具](./01.Word工具.md) | `references/docx.md` |
| pptx | 结构化 PPT 的生成与 QA | [02.PPT演示文稿](./02.PPT演示文稿.md) | `references/pptx.md` |
| md | 通用格式 → Markdown | [03.通用格式转换](./03.通用格式转换.md) | `references/md.md` |
| xlsx | Excel 表格与财务模型 | [04.Excel工具](./04.Excel工具.md) | `references/xlsx.md` |
| pdf | PDF 的读取、合并、表单与校验 | [05.PDF处理工具](./05.PDF处理工具.md) | `references/pdf.md`、`pdf-forms.md`、`pdf-reference.md` |
| doc-coauthoring | 文档协作写作方法论（无脚本） | 见下方"方法论" | `references/doc-coauthoring.md` |
| 自测与发布 | 本地调试 / 自动化测试 / 打包上架 | [06.自测发布指南](./06.自测发布指南.md) | `tests/run_tests.py`、`../pack.sh` |

## 统一工作流

所有模块共用一条纪律链：**定任务 → 读参考 → 用脚本执行 → 交付前校验**。

- 新建文件走生成库（python-docx / openpyxl / pptxgenjs / reportlab）；
- 修改现有文件走「解包 → 改 XML → 回包」（docx / pptx 共享这套方法论，xlsx 用 openpyxl 直改）；
- 交付前必跑各模块的校验脚本（`scripts/office/validate.py`、`recalc.py`、QA 渲染）——**校验通过不等于内容正确，但校验不通过一定不能交付**。

## 本地调试与自动化测试

改完本技能后，先跑 `python3 tests/run_tests.py`（22 个场景，覆盖正常路径、错误路径、编码边界；依赖缺失自动 SKIP 并给原因），再按 [06.自测发布指南](./06.自测发布指南.md) 走「本地调试 → 打包 → 发布」。各模块梳理文档末尾都有「本地调试」小节，写明该模块的测试子集与依赖。

## 技术来源

- docx / xlsx / pptx / pdf / doc-coauthoring：迁移自 Anthropic 官方 [skills](https://github.com/anthropics/skills) 仓库（Apache-2.0），references 各文档为中文译本（命令与代码未改动）；
- md：迁移自 Microsoft [markitdown](https://github.com/microsoft/markitdown)（MIT），统一 CLI 入口为本技能自研；
- 许可声明见 `../references/licenses/NOTICE.md`。

## 方法论：文档协作写作（doc-coauthoring）

无脚本、纯方法论，解决"与人协作写一篇结构化文档"的问题：三阶段（背景收集 → 逐节打磨 → 读者测试），核心洞察是**用无上下文的新 AI 实例当"读者"来测文档盲点**。适合 PRD、技术 spec、决策文档、RFC 类任务，详见 `references/doc-coauthoring.md`。

## 依赖总览

| 依赖 | 谁在用 |
|---|---|
| Python 3 + openpyxl、python-pptx、pypdf、pdfplumber、reportlab 等 | 全部脚本 |
| beautifulsoup4、markdownify、defusedxml | md 模块 html/epub/rss 转换器 |
| LibreOffice | xlsx 公式重算、docx/pptx 转 PDF 做视觉 QA |
| Node.js | pptx 的 pptxgenjs / apply_theme.js |
