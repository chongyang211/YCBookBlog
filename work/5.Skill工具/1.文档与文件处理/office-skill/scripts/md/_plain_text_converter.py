# 适配自 Microsoft markitdown（MIT License）的 _plain_text_converter.py，
# 原文见 packages/markitdown/src/markitdown/converters/_plain_text_converter.py；
# 适配改动：包内相对导入改为本目录扁平导入；字符集探测改走 _text_utils.decode_best_effort
#（charset_normalizer 可选，未安装时降级为 utf-8 → gb18030 链），逻辑未动。
from typing import BinaryIO, Any

from _base_converter import DocumentConverter, DocumentConverterResult
from _stream_info import StreamInfo
from _text_utils import decode_best_effort

ACCEPTED_MIME_TYPE_PREFIXES = [
    "text/",
    "application/json",
    "application/markdown",
]

ACCEPTED_FILE_EXTENSIONS = [
    ".txt",
    ".text",
    ".md",
    ".markdown",
    ".json",
    ".jsonl",
]


class PlainTextConverter(DocumentConverter):
    """Anything with content type text/plain"""

    def accepts(
        self,
        file_stream: BinaryIO,
        stream_info: StreamInfo,
        **kwargs: Any,  # Options to pass to the converter
    ) -> bool:
        mimetype = (stream_info.mimetype or "").lower()
        extension = (stream_info.extension or "").lower()

        # If we have a charset, we can safely assume it's text
        # With Magika in the earlier stages, this handles most cases
        if stream_info.charset is not None:
            return True

        # Otherwise, check the mimetype and extension
        if extension in ACCEPTED_FILE_EXTENSIONS:
            return True

        for prefix in ACCEPTED_MIME_TYPE_PREFIXES:
            if mimetype.startswith(prefix):
                return True

        return False

    def convert(
        self,
        file_stream: BinaryIO,
        stream_info: StreamInfo,
        **kwargs: Any,  # Options to pass to the converter
    ) -> DocumentConverterResult:
        text_content = decode_best_effort(file_stream.read(), charset_hint=stream_info.charset)
        return DocumentConverterResult(markdown=text_content)
