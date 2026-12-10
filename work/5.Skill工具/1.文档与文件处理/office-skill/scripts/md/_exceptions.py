# 适配自 Microsoft markitdown（MIT License）的 _exceptions.py，
# 原文见 packages/markitdown/src/markitdown/_exceptions.py；
# 适配改动：MissingDependencyException 的提示文案改为本技能的依赖安装口径（不再引用 markitdown 安装命令）。
from typing import Optional, List, Any

MISSING_DEPENDENCY_MESSAGE = """{converter} recognized the input as a potential {extension} file, but the dependencies needed to read {extension} files have not been installed. To resolve this error, install the optional dependency [{feature}] of this toolkit's md module. For example:

* pip install 'beautifulsoup4' 'markdownify'          # HTML / EPUB / RSS
* pip install 'charset_normalizer'                    # better charset detection for CSV / plain text
* pip install 'defusedxml'                            # RSS / EPUB (XML parsing)
* pip install 'beautifulsoup4' 'markdownify' 'defusedxml' 'charset_normalizer'   # all"""


class MdConvertException(Exception):
    """
    Base exception class for the md module.
    """

    pass


class ResourceLimitExceeded(MdConvertException):
    """A conversion resource limit was violated; no fallback is allowed."""

    pass


class ArchiveLimitExceeded(ResourceLimitExceeded):
    """Archive compression policy or resource limit violated; no fallback allowed."""

    pass


class MissingDependencyException(MdConvertException):
    """
    Converters shipped with this module may depend on optional
    dependencies. This exception is thrown when a converter's
    convert() method is called, but the required dependency is not
    installed. This is not necessarily a fatal error, as the converter
    will simply be skipped (an error will bubble up only if no other
    suitable converter is found).

    Error messages should clearly indicate which dependency is missing.
    """

    pass


class UnsupportedFormatException(MdConvertException):
    """
    Thrown when no suitable converter was found for the given file.
    """

    pass


class FailedConversionAttempt(object):
    """
    Represents a single attempt to convert a file.
    """

    def __init__(self, converter: Any, exc_info: Optional[tuple] = None):
        self.converter = converter
        self.exc_info = exc_info


class FileConversionException(MdConvertException):
    """
    Thrown when a suitable converter was found, but the conversion
    process fails for any reason.
    """

    def __init__(
        self,
        message: Optional[str] = None,
        attempts: Optional[List[FailedConversionAttempt]] = None,
    ):
        self.attempts = attempts

        if message is None:
            if attempts is None:
                message = "File conversion failed."
            else:
                message = f"File conversion failed after {len(attempts)} attempts:\n"
                for attempt in attempts:
                    if attempt.exc_info is None:
                        message += f" -  {type(attempt.converter).__name__} provided no execution info."
                    else:
                        message += f" - {type(attempt.converter).__name__} threw {attempt.exc_info[0].__name__} with message: {attempt.exc_info[1]}\n"

                        if isinstance(attempt.exc_info[1], UnicodeDecodeError):
                            message += (
                                "The charset may have been automatically guessed incorrectly. "
                                "If you didn't specify the charset, please retry with an explicitly defined one.\n"
                            )

        super().__init__(message)
