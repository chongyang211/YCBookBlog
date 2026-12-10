> **模块：Excel 表格处理（xlsx）**
> 来源：[anthropics/skills](https://github.com/anthropics/skills)（Apache-2.0），本文件为中文译本，命令、代码与脚本原文未改动。
> 路径适配：原文中的 `scripts/` 在本技能中位于 `scripts/xlsx/`；原文中的 `references/` 内联于 references 各文档。

# XLSX 创建、编辑与分析

| 任务 | 做法 |
|---|---|
| **创建**或**编辑**（含公式/格式） | `openpyxl`——见下方翻车点 |
| **批量数据**导入导出 | `pandas`（`read_excel`、`to_excel`） |
| **快速查看**工作表 | `markitdown file.xlsx`——每个 sheet 一节 `## SheetName`；也能读 `.xlsm`。没有单元格坐标，别基于它规划编辑 |
| **读取**模型（公式*与*数值都要） | 两次 `load_workbook`——见翻车点 |

> `openpyxl`、`pandas`、`markitdown` 已预装——不要先跑 `pip install`；直接写脚本 import。仅当 import 失败（或 `markitdown` 命令缺失）时才 `pip install` 缺的包。

> 下文脚本路径均相对本技能目录。

## 对每一份产出的要求

- **专业字体**（Arial、Times New Roman）贯穿全表，除非用户另有要求。
- **公式零错误。**`recalc.py` 报 `errors_found` 就不许交付；唯一例外见下文 `not_computed`。如果你认为错误在你接手前就存在，先证明：用 `data_only=True` 加载*原始*文件看那个单元格。你引入的错误与你继承的错误长得一模一样。
- **用公式，绝不硬编码结果。**写 `sheet['B10'] = '=SUM(B2:B9)'`，而不是 Python 算好的总数。输入变了工作表必须能重算。
- **严格照用户的规格执行。**精确的 sheet 名、精确的列头、用户明确写出的公式。重新设计成"算别的东西"再优雅也是失败。
- **把每条假设与硬编码数字写在读者看得见的地方**——单元格批注，或表格末尾的相邻单元格。有真实来源就引用（`Source: Company 10-K, FY2024, Page 45, Revenue Note, [SEC EDGAR URL]`）；数字来自用户就直说。
- **你新建、交给别人填的工作表**需要一段简短图例，说明哪些单元格要编辑，并给一行真实感示例数据展示期望格式。绝不要给"被要求编辑"的文件加这种行。
- **编辑现有文件：完全遵循它的既有约定。**它们优先于本指南所有条目。先找出它指定的输入单元格（通常用特殊字体色、填充色或底纹标出），只往那里写，已有公式一律不碰。

## 重算（文件含公式时必须执行）

openpyxl 把公式写成**没有缓存值**的字符串。重算之前，所有读取缓存值的工具——`pandas`、`load_workbook(data_only=True)` 和大多数预览器——读到的公式单元格都是 `None`。

```bash
python scripts/recalc.py output.xlsx [timeout_seconds]   # 默认 30
```

LibreOffice **在副本上**计算公式，只把值写回你的文件，并返回 JSON：`status`（`success` | `errors_found`）、`total_formulas`、`total_errors`，以及按错误类型列出至多 100 个单元格的 `error_summary`（`locations_truncated` 说明截断了多少——信 `total_errors`，别信列表长度）。修它点名的单元格，再跑一遍。**返回 JSON 里的键是 `error` 而不是 `status`，说明什么都没重算**——只有这种情况才非零退出；`errors_found` 是 0 退出，所以别把"干净退出"当成"干净的工作簿"。

**重算通过只证明公式*能算*，不证明算得*对*。**范围差一格或引用错行，产出的文件干净无错但数字是错的。先写 2-3 个公式、确认取到的值符合预期，再铺满整张表。

**`not_computed` 列出 LibreOffice 算不了的公式，即使 `success` 也会出现**：它不认识的函数（`_xlfn.XLOOKUP`、`_xlfn.LET`…）或指向其他工作簿的链接（`='[1]Returns Analysis'!$B$2`）。它们保持原样：openpyxl 保存后是空值，直到 Excel 打开。想早点拿到数字：用 `data_only=True` 读原始文件；公式本身保留。依赖这些公式（直接或间接）的正确公式也会报 `#NAME?`：留着并告诉用户。用 `IFERROR(B1,0)` 兜底的单元格会拿到 LibreOffice 的回退值，保留的值可能过时：要说清楚。编辑 sheet XML 后，把每个被改公式的 `<v>` 删掉：一个"错得保留旧值"的公式会被列进 not_computed，而不是报错。

## 选能通过校验的公式

LibreOffice 实现的函数比 Excel 少，它算不了的公式在 Excel 打开前没有值。

- **优先用 Excel-2007 时代的函数**——`SUMIFS`、`INDEX`、`MATCH`、`IFERROR`、`SUMPRODUCT`——无需前缀。
- **六个 2007 后函数可用，但必须带 `_xlfn.` 前缀**，因为 openpyxl 把公式原样写进 XML，而 Excel 内部存储 2007 后函数名就带前缀（UI 会隐藏）：`_xlfn.TEXTJOIN`、`_xlfn.CONCAT`、`_xlfn.IFS`、`_xlfn.SWITCH`、`_xlfn.MAXIFS`、`_xlfn.MINIFS`。裸写必得 `#NAME?`。
- **绝不用 `XLOOKUP`、`XMATCH`、`SORT`、`FILTER`、`UNIQUE`、`SEQUENCE`。**沙箱里的 LibreOffice 算不了它们，就算能算，openpyxl 写的文件也没有溢出元数据，结果只填进左上角一个单元格。查找用 `INDEX`/`MATCH`，排序、筛选、去重在 Python 里做完再写单元格。
- 缺右括号会报 `unbalanced brackets`；参数太少（`=ROUND(A1)`）不会报——LibreOffice 返回一个值，Excel 则可能提示修复文件。

## openpyxl 翻车点

- **读模型要加载两次。**`data_only=True` 给缓存值但公式没了；默认加载给公式字符串但没有值。一次拿不到两者。
- **`data_only=True` 加载后保存是破坏性的。**那个工作簿已没有公式，保存会把每个公式替换成字面值——永久丢失。
- **对 openpyxl 刚写的文件用 `data_only=True` 读到全是 `None`**——先跑 `recalc.py`。（结果为 `""` 的公式读回来也是 `None`。）
- **合并单元格：只写左上角锚点。**范围内其他单元格都是 `MergedCell`，`.value` 只读。
- **`.xlsm` 不传 `keep_vba=True` 给 `load_workbook` 会丢宏。**
- **sheet 名带空格时跨表引用必须加引号**：`='Assumptions Inputs'!$B$5`。不加引号算出 `#VALUE!`。
- **保存上传来的文件会丢文本框、形状和切片器。**先在 `xl/drawings/` 里搜 `<xdr:sp `（带空格），并查有无 `xl/slicers/` 部件；有就告诉用户，或直接改 sheet XML。
- **坏的工作簿没得修**：数字格式里未闭合的引号（`'0.00 "USD'`）、以 `=` 开头的定义名称、重复或空的表格列头，都会原样保存，Excel 可能提示修复。
- **单元格内部分加粗/斜体会被拍平**，除非 `load_workbook(rich_text=True)`；此时 `.value` 是 `CellRichText` 而非 `str`。
- **每个新公式都要配自己的 `number_format`**（日期、百分比、货币）：没有东西替你推断，日期会显示成 `45337`，30% 显示成 `0.3`。
- **每个新图表都要设 `chart.roundedCorners = False`，给图例和你设过的每个标题加 `.overlay = False`（`chart.legend`、`chart.title`、`chart.x_axis.title`…），有坐标轴的（饼图/环形图除外）再加 `chart.x_axis.delete = False` 和 `chart.y_axis.delete = False`**，否则 Excel 可能把标题或图例画到绘图区上、把边框画圆、或者不画坐标轴。
- **用 `DateAxis` 时要设 `chart.y_axis.crossAx = 500`**，否则 Excel 可能提示修复文件。

## 财务模型

除非用户另有要求，或现有文件已有自己的约定。

**颜色**：蓝色文字（`0,0,255`）标硬编码输入与情景开关 · 黑色标公式 ·
绿色（`0,128,0`）标跨 sheet 链接 · 红色（`255,0,0`）标跨文件链接 ·
黄色填充（`255,255,0`）标关键假设与需要用户填写的单元格。

**数字**：货币 `$#,##0`，单位写进列头（`Revenue ($mm)`）· 零渲染为 `-`，百分比同理（`$#,##0;($#,##0);-`）· 负数加括号 ·
百分比 `0.0%`，**按小数存储**（`0.15` 渲染成 `15.0%`；存 `15` 会渲染成 `1500.0%`）· 估值倍数 `0.0x` · 年份存文本（`"2024"`，绝不存成 `2,024`）。

**结构**：每条假设放在独立的有标签单元格里，公式引用它（`=B5*(1+$B$6)`，绝不 `=B5*1.05`）· 各预测期的公式保持一致，因为"整行公式里单独改了一个格"是最常见的静默错误 · 给可能为零的分母加保护。

## 依赖

`openpyxl`、`pandas`、`markitdown`（pip，已预装——仅当 import 失败或命令缺失才安装）· LibreOffice（`soffice`，沙箱环境经 `scripts/office/soffice.py` 自动配置）
