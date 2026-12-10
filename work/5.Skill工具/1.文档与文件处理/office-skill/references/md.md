> **模块：通用格式 → Markdown（md，迁移自 Microsoft markitdown）**
> 本模块的转换器框架与六个转换器迁移自 [Microsoft markitdown](https://github.com/microsoft/markitdown)（MIT License，`references/licenses/markitdown-LICENSE`），适配改写点见文末「来源与适配」；统一 CLI 入口为本技能自研。本模块不依赖 markitdown 安装，脚本即拷即用。

# 通用格式转 Markdown

覆盖 Office 之外的常见输入：网页 HTML、CSV、EPUB 电子书、RSS/Atom 订阅、Jupyter notebook、纯文本/JSON。统一入口一个脚本，按扩展名与内容嗅探派发。

本模块只管「其他格式 → Markdown」这一侧；`.docx/.xlsx/.pptx/.pdf` 的内容读取与编辑见对应模块的参考文档（docx/xlsx/pptx/pdf）。

## 用法速查

| 输入 | 命令 | 依赖 |
|---|---|---|
| .html/.htm 网页 | `python scripts/md/md_convert.py in.html [-o out.md] [--strict]` | beautifulsoup4、markdownify |
| .csv 表格 | `python scripts/md/md_convert.py in.csv [-o out.md] [--encoding gb18030]` | （charset_normalizer 可选） |
| .epub 电子书 | `python scripts/md/md_convert.py in.epub [-o out.md]` | defusedxml、beautifulsoup4、markdownify |
| .rss/.atom/.xml 订阅 | `python scripts/md/md_convert.py in.rss [-o out.md]` | defusedxml、beautifulsoup4、markdownify |
| .ipynb 笔记本 | `python scripts/md/md_convert.py in.ipynb [-o out.md]` | 无（纯标准库） |
| .txt/.md/.json/.jsonl 纯文本 | `python scripts/md/md_convert.py in.txt [-o out.md]` | 无 |

一次安装全部依赖：

```bash
pip install 'beautifulsoup4' 'markdownify' 'defusedxml' 'charset_normalizer'
```

## 各转换器行为细节

- **HTML**：剔除 `script`/`style`，正文取 `<body>`（无 body 则全文）；标题转 `#`/`##`，链接与图片 URI 做百分号转义，`javascript:` 链接丢弃，`data:` 图片截断为类型占位（避免巨型 base64 混进正文）；懒加载图片优先取 `data-src`；输出标题取 `<title>`。
- **CSV**：输出 Markdown 管道表格；单元格中的 `|` 转义为 `\|`、换行折叠为空格；行数按最宽行补齐；自动剥离 BOM；字符集探测优先 `--encoding`，其次 charset_normalizer，缺失时降级 utf-8 → gb18030 链（Excel 导出的中文 CSV 常见 gb18030）。
- **EPUB**：按 OPF spine 顺序逐章转换，章节间以空行衔接；元数据（书名、作者、语言等）以 `**Key:** value` 形式置于文首；ZIP 解压有膨胀倍率与总量的资源上限（防恶意压缩包），格式异常直接报错不降级。
- **RSS/Atom**：RSS 2.0 与 Atom 均支持；条目标题为 `##`、发布时间为行文；`content:encoded` 与 Atom `xhtml`/`html` 内容经 HTML→Markdown 管线，`xml:base` 与相对链接正确解析；`.xml` 扩展名先嗅探根元素，非 feed 降级为纯文本并提示。
- **ipynb**：markdown 单元原样保留，code 单元包进 ```python 围栏，raw 单元进无语言围栏；标题优先取元数据 title，其次首个 `# ` 标题；自动剥离 BOM。
- **纯文本**：原样透传；`.md/.markdown` 输入等于一次「读入再写出」，可用于规范化换行与编码。

## 边界与排错

- 深层嵌套文档默认**降级为纯文本提取**（stderr 有警告）；要硬失败加 `--strict`。
- `-o` 未指定时输出到标准输出；`-o` 指定时目录不存在会自动创建，文件以 UTF-8 写出。
- 二进制或无扩展名的未知文件报错退出（exit=3），并列出支持列表；文件不存在 exit=1，缺依赖 exit=2。
- EPUB 内嵌字体/图片不导出，只取文本；图片位置以 `![alt](...)` 占位。
- `.docx/.xlsx/.pptx/.pdf → Markdown` 不走本模块：docx 用 `pandoc`，xlsx 用 `markitdown file.xlsx`，pptx 用 `scripts/pptx/slide_text.py`，pdf 用 `pdfplumber`/`pypdf`（详见对应模块参考文档）。

## Python 调用

脚本为扁平模块布局，把 `scripts/md/` 加入 `sys.path` 后直接导入：

```python
import sys; sys.path.insert(0, "scripts/md")
from _html_converter import HtmlConverter
from _stream_info import StreamInfo

with open("page.html", "rb") as f:
    result = HtmlConverter().convert(f, StreamInfo(extension=".html", charset="utf-8"))
print(result.markdown)  # result.title 为文档标题
```

## 来源与适配

- 迁移自 Microsoft markitdown `packages/markitdown/src/markitdown/`（MIT License）：`_base_converter.py`、`_stream_info.py`、`_archive.py`、`_exceptions.py`、`converters/_markdownify.py` 及 html/csv/plain_text/ipynb/rss/epub 六个转换器；许可全文见 `references/licenses/markitdown-LICENSE`。
- 适配改写（不影响行为语义）：
  1. 包内相对导入改为本目录扁平导入，脱离 markitdown 安装即可运行；
  2. `_exceptions.py` 的缺依赖提示改为本技能的 pip 安装口径；
  3. 字符集探测抽取为 `_text_utils.decode_best_effort`，charset_normalizer 变为可选依赖，缺失时降级 utf-8 → gb18030 链（照顾中文 CSV）；
  4. 未迁移上游的 magika 嗅探与需要外部服务的转换器（图片描述、语音、YouTube、Azure Document Intelligence 等）。
- 统一 CLI 入口 `md_convert.py` 为本技能自研，© 2026 杨充。
