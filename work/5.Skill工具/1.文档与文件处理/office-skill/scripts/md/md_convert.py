#!/usr/bin/env python3
# office-skill md 模块统一 CLI 入口（本技能自研），
# 各转换器适配自 Microsoft markitdown（MIT License），见 scripts/md/ 各文件头部注释。
"""把网页 / CSV / EPUB / RSS / Jupyter notebook / 纯文本文件转换为 Markdown。

用法：
    python scripts/md/md_convert.py <输入文件> [-o 输出.md] [--encoding 编码] [--strict]

示例：
    python scripts/md/md_convert.py page.html -o page.md
    python scripts/md/md_convert.py data.csv            # 输出到标准输出
    python scripts/md/md_convert.py book.epub -o book.md
"""
import argparse
import os
import sys

# 扁平模块布局：把本目录加入 sys.path 后按模块名导入
_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _DIR)

from _stream_info import StreamInfo
from _exceptions import (
    MdConvertException,
    MissingDependencyException,
    UnsupportedFormatException,
)
from _plain_text_converter import PlainTextConverter

# 各转换器的可选依赖与安装提示；缺依赖的转换器跳过，全部不可用时给出安装指引
_CONVERTER_SPECS = [
    ("_csv_converter", "CsvConverter", "charset_normalizer（可选）"),
    ("_rss_converter", "RssConverter", "defusedxml、beautifulsoup4、markdownify"),
    ("_epub_converter", "EpubConverter", "defusedxml、beautifulsoup4、markdownify"),
    ("_ipynb_converter", "IpynbConverter", None),
    ("_html_converter", "HtmlConverter", "beautifulsoup4、markdownify"),
]
_PLAIN_DEP_NOTE = "无"
_ALL_DEPS_HINT = (
    "缺少依赖，请先安装：\n"
    "  pip install 'beautifulsoup4' 'markdownify' 'defusedxml' 'charset_normalizer'\n"
    "（HTML/EPUB/RSS 需要 beautifulsoup4、markdownify、defusedxml；"
    "charset_normalizer 可选，用于字符集探测，缺失时自动降级）"
)


def _load_converters():
    """按派发顺序加载转换器；缺可选依赖的跳过并记录，返回 (转换器列表, 缺依赖映射)。"""
    converters = [PlainTextConverter()]
    missing = {}
    for module_name, class_name, deps in _CONVERTER_SPECS:
        try:
            module = __import__(module_name)
            converters.insert(0, getattr(module, class_name)())
        except ImportError as exc:
            missing[class_name] = (deps or _PLAIN_DEP_NOTE, str(exc))
    return converters, missing


def _guess_feed_xml(path: str) -> bool:
    """对 .xml 扩展名做 RSS/Atom 嗅探，避免把普通 XML 误当 feed。"""
    try:
        converters, _ = _load_converters()
        rss = next(c for c in converters if type(c).__name__ == "RssConverter")
    except StopIteration:
        return False
    try:
        with open(path, "rb") as f:
            return rss._check_xml(f)
    except OSError:
        return False


def build_stream_info(path: str, encoding: str | None) -> StreamInfo:
    filename = os.path.basename(path)
    extension = os.path.splitext(filename)[1].lower()
    return StreamInfo(
        extension=extension,
        filename=filename,
        charset=encoding,
        local_path=path,
    )


def convert_file(path: str, encoding: str | None = None, strict: bool = False):
    """转换本地文件，返回 DocumentConverterResult；无法识别时抛 UnsupportedFormatException。"""
    if not os.path.isfile(path):
        raise FileNotFoundError(f"文件不存在：{path}")

    converters, missing = _load_converters()
    if len(converters) == 1 and missing:
        # 除纯文本兜底外全部加载失败，视为环境缺依赖
        raise MissingDependencyException(_ALL_DEPS_HINT)

    info = build_stream_info(path, encoding)
    ext = (info.extension or "").lower()

    if ext == ".xml" and not _guess_feed_xml(path):
        # 普通 XML 不是 feed，交给纯文本兜底并提示
        print("提示：该 XML 不是 RSS/Atom feed，按纯文本输出。", file=sys.stderr)
        info = info.copy_and_update(extension=".txt")

    last_error = None
    for converter in converters:
        with open(path, "rb") as f:
            try:
                if not converter.accepts(f, info, strict=strict):
                    continue
            except MissingDependencyException as exc:
                last_error = exc
                continue
        with open(path, "rb") as f:
            try:
                return converter.convert(f, info, strict=strict)
            except MissingDependencyException as exc:
                last_error = exc
                continue

    if last_error is not None:
        raise last_error
    raise UnsupportedFormatException(
        f"不支持的文件类型：{ext or '(无扩展名)'}；md 模块支持："
        ".html .htm .csv .epub .rss .atom .xml .ipynb .txt .text .md .markdown .json .jsonl"
    )


def main() -> int:
    parser = argparse.ArgumentParser(
        description="把网页/CSV/EPUB/RSS/Jupyter notebook/纯文本转换为 Markdown（office-skill md 模块）"
    )
    parser.add_argument("input", help="输入文件路径")
    parser.add_argument("-o", "--output", help="输出 .md 路径；缺省打印到标准输出")
    parser.add_argument(
        "--encoding", default=None, help="显式指定输入编码（如 utf-8、gb18030）；缺省自动探测"
    )
    parser.add_argument(
        "--strict",
        action="store_true",
        help="深度超限时直接报错，而不是降级为纯文本提取",
    )
    args = parser.parse_args()

    try:
        result = convert_file(args.input, encoding=args.encoding, strict=args.strict)
    except FileNotFoundError as exc:
        print(f"错误：{exc}", file=sys.stderr)
        return 1
    except MissingDependencyException as exc:
        msg = str(exc) if str(exc) != _ALL_DEPS_HINT else _ALL_DEPS_HINT
        print(f"错误：{msg}", file=sys.stderr)
        return 2
    except MdConvertException as exc:
        print(f"错误：转换失败：{exc}", file=sys.stderr)
        return 3
    except Exception as exc:  # noqa: BLE001
        print(f"错误：转换失败：{type(exc).__name__}: {exc}", file=sys.stderr)
        return 3

    if args.output:
        out_dir = os.path.dirname(os.path.abspath(args.output))
        os.makedirs(out_dir, exist_ok=True)
        with open(args.output, "w", encoding="utf-8") as f:
            f.write(result.markdown)
            if not result.markdown.endswith("\n"):
                f.write("\n")
        print(f"已写出：{args.output}")
    else:
        sys.stdout.write(result.markdown)
        if not result.markdown.endswith("\n"):
            sys.stdout.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
