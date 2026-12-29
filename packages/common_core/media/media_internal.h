// ============================================================================
// media/media_internal.h — media 模块内部工具（不对外）
//
// FileReader：按偏移读取文件片段，文件尺寸由构造时确定
// 字节序、文本解码、整数解析等辅助函数
// ============================================================================
#ifndef COMMON_MEDIA_INTERNAL_H_
#define COMMON_MEDIA_INTERNAL_H_

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "media/media.h"
#include "base/platform.h"

namespace common {
namespace media {
namespace detail {

class FileReader {
 public:
  explicit FileReader(const std::string& path) {
    fp_ = platform::fopen_utf8(path, "rb");
    if (!fp_) return;
    std::error_code ec;
    size_ = static_cast<int64_t>(std::filesystem::file_size(platform::to_path(path), ec));
    if (ec) size_ = -1;
  }
  ~FileReader() {
    if (fp_) std::fclose(fp_);
  }
  FileReader(const FileReader&) = delete;
  FileReader& operator=(const FileReader&) = delete;

  bool ok() const { return fp_ != nullptr && size_ >= 0; }
  int64_t size() const { return size_; }

  // 从 offset 读最多 max_bytes 字节；越过文件末尾的部分不返回。offset 越界返回空。
  std::vector<uint8_t> Read(int64_t offset, size_t max_bytes) {
    std::vector<uint8_t> out;
    if (!ok() || offset < 0 || offset >= size_) return out;
    const int64_t avail = size_ - offset;
    size_t n = static_cast<size_t>(avail < static_cast<int64_t>(max_bytes) ? avail : static_cast<int64_t>(max_bytes));
    out.resize(n);
    if (!Seek(offset)) {
      out.clear();
      return out;
    }
    const size_t got = std::fread(out.data(), 1, n, fp_);
    if (got != n) out.resize(got);
    return out;
  }

 private:
  bool Seek(int64_t offset) {
#if defined(_WIN32)
    return _fseeki64(fp_, offset, SEEK_SET) == 0;
#else
    return fseeko(fp_, static_cast<off_t>(offset), SEEK_SET) == 0;
#endif
  }

  std::FILE* fp_ = nullptr;
  int64_t size_ = 0;
};

// ---- 字节序 ----
inline uint32_t Be32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | p[3];
}
inline uint32_t Be24(const uint8_t* p) { return (static_cast<uint32_t>(p[0]) << 16) | (p[1] << 8) | p[2]; }
inline uint16_t Be16(const uint8_t* p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }
inline uint64_t Be64(const uint8_t* p) { return (static_cast<uint64_t>(Be32(p)) << 32) | Be32(p + 4); }
inline uint32_t Le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
inline uint16_t Le16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
inline uint64_t Le64(const uint8_t* p) { return Le32(p) | (static_cast<uint64_t>(Le32(p + 4)) << 32); }

inline bool HasPrefix(const uint8_t* p, size_t n, const char* magic, size_t m) {
  return n >= m && std::memcmp(p, magic, m) == 0;
}
inline bool HasTag(const uint8_t* p, const char* tag) { return std::memcmp(p, tag, 4) == 0; }

// ---- 文本 ----
inline bool IsUtf8(const uint8_t* p, size_t n) {
  size_t i = 0;
  while (i < n) {
    const uint8_t c = p[i];
    size_t len = 0;
    if (c < 0x80) len = 1;
    else if ((c & 0xE0) == 0xC0) len = 2;
    else if ((c & 0xF0) == 0xE0) len = 3;
    else if ((c & 0xF8) == 0xF0) len = 4;
    else return false;
    if (i + len > n) return false;
    for (size_t k = 1; k < len; ++k) {
      if ((p[i + k] & 0xC0) != 0x80) return false;
    }
    i += len;
  }
  return true;
}

inline void AppendUtf8(std::string* out, uint32_t cp) {
  if (cp >= 0xD800 && cp <= 0xDFFF) cp = 0xFFFD;  // 孤立代理项
  if (cp < 0x80) {
    out->push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out->push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out->push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out->push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out->push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out->push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out->push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out->push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out->push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out->push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

// Latin-1（ISO-8859-1）→ UTF-8
inline std::string Latin1ToUtf8(const uint8_t* p, size_t n) {
  std::string out;
  out.reserve(n);
  for (size_t i = 0; i < n; ++i) AppendUtf8(&out, p[i]);
  return out;
}

// UTF-16 → UTF-8。big_endian 为 false 表示小端。遇到不成对的代理项按替代字符处理。
inline std::string Utf16ToUtf8(const uint8_t* p, size_t n, bool big_endian) {
  std::string out;
  out.reserve(n);
  for (size_t i = 0; i + 1 < n; i += 2) {
    uint32_t u = big_endian ? static_cast<uint32_t>((p[i] << 8) | p[i + 1]) : Le16(p + i);
    if (u >= 0xD800 && u <= 0xDBFF && i + 3 < n) {
      const uint32_t lo = big_endian ? static_cast<uint32_t>((p[i + 2] << 8) | p[i + 3]) : Le16(p + i + 2);
      if (lo >= 0xDC00 && lo <= 0xDFFF) {
        u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
        i += 2;
      }
    }
    AppendUtf8(&out, u);
  }
  return out;
}

// ID3 文本编码（0 Latin-1、1 UTF-16 带 BOM、2 UTF-16BE、3 UTF-8）→ UTF-8，去掉首尾 NUL
inline std::string DecodeId3Text(int encoding, const uint8_t* p, size_t n) {
  if (!p || n == 0) return {};
  switch (encoding) {
    case 1:
      if (n >= 2 && p[0] == 0xFF && p[1] == 0xFE) return Utf16ToUtf8(p + 2, n - 2, false);
      if (n >= 2 && p[0] == 0xFE && p[1] == 0xFF) return Utf16ToUtf8(p + 2, n - 2, true);
      return Utf16ToUtf8(p, n, false);
    case 2:
      return Utf16ToUtf8(p, n, true);
    case 3:
      return std::string(reinterpret_cast<const char*>(p), n);
    default:
      // 2.4 规范中 0 表示 UTF-8，但大量写入器仍写 Latin-1
      return IsUtf8(p, n) ? std::string(reinterpret_cast<const char*>(p), n) : Latin1ToUtf8(p, n);
  }
}

// 去掉首尾空白与 NUL，再截断到第一个 NUL
inline void Trim(std::string* s) {
  const size_t z = s->find('\0');
  if (z != std::string::npos) s->erase(z);
  const auto not_space = [](unsigned char c) { return c != ' ' && c != '\t' && c != '\r' && c != '\n'; };
  size_t b = 0, e = s->size();
  while (b < e && !not_space(static_cast<unsigned char>((*s)[b]))) ++b;
  while (e > b && !not_space(static_cast<unsigned char>((*s)[e - 1]))) --e;
  *s = s->substr(b, e - b);
}

// 取出首个 4 位十进制数作为年份（如 "2020-05-01"），没有返回 0
inline int32_t ParseYear(const std::string& s) {
  for (size_t i = 0; i + 4 <= s.size(); ++i) {
    bool digits = true;
    for (size_t k = 0; k < 4; ++k) {
      if (s[i + k] < '0' || s[i + k] > '9') digits = false;
    }
    if (digits) return static_cast<int32_t>((s[i] - '0') * 1000 + (s[i + 1] - '0') * 100 + (s[i + 2] - '0') * 10 + (s[i + 3] - '0'));
  }
  return 0;
}

// "3/12" → 3；没有返回 0
inline int32_t ParseNumber(const std::string& s) {
  int32_t v = 0;
  size_t i = 0;
  for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) {
    v = v * 10 + (s[i] - '0');
    if (v > 1000000) return 1000000;
  }
  return i == 0 ? 0 : v;
}

// 目标为空时才补上来源（优先级靠调用顺序保证：先读的来源优先）
inline void SetIfNotEmpty(std::string* dst, const std::string& src) {
  if (dst->empty()) *dst = src;
}

// 标准流派（ID3v1 / MP4 gnre 共用），序号 0–191
const char* StandardGenre(int index);

// 形如 "(17)"、"(17)Rock" 的 ID3v1 流派字段 → "Rock"；无法识别时原样返回
std::string NormalizeGenre(const std::string& raw);

// ---- 各格式的标签 / 时长读取（实现见同名 .cpp）----
// reader 必须已打开；只填充能读出的字段，不整体失败。
Status ReadMp3(FileReader& reader, MediaInfo* out, bool with_cover);
Status ReadFlac(FileReader& reader, MediaInfo* out, bool with_cover);
Status ReadMp4(FileReader& reader, MediaInfo* out, bool with_cover);
Status ReadOgg(FileReader& reader, MediaInfo* out);
Status ReadWav(FileReader& reader, MediaInfo* out);
Status ReadAac(FileReader& reader, MediaInfo* out);

}  // namespace detail
}  // namespace media
}  // namespace common

#endif  // COMMON_MEDIA_INTERNAL_H_
