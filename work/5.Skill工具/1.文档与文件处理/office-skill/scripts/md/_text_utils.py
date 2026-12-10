# 本技能（office-skill md 模块）自研的解码辅助：
# 在 charset_normalizer 未安装时提供降级链（utf-8 → gb18030 → utf-8 replace），
# 保证 CSV / 纯文本转换器在最小依赖下也能读中文内容。
from typing import Optional

try:
    from charset_normalizer import from_bytes

    _HAS_CHARSET_NORMALIZER = True
except ImportError:  # pragma: no cover
    _HAS_CHARSET_NORMALIZER = False


def decode_best_effort(data: bytes, charset_hint: Optional[str] = None) -> str:
    """Decode bytes to text as best as possible.

    Order of preference:
    1. The explicit charset hint, when given (raises on mismatch so callers can surface it).
    2. charset_normalizer detection, when the package is installed.
    3. A fixed fallback chain: utf-8 -> gb18030 -> utf-8 with replacement characters.
    """
    if charset_hint:
        return data.decode(charset_hint)

    if _HAS_CHARSET_NORMALIZER:
        detected = from_bytes(data).best()
        if detected is not None:
            return str(detected)

    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        pass
    try:
        return data.decode("gb18030")
    except UnicodeDecodeError:
        pass
    return data.decode("utf-8", errors="replace")
