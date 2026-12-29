// media/lrc.cpp —— LRC 歌词解析
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "media/media_internal.h"

namespace common {
namespace media {
namespace {

// 解析 "[mm:ss.xx]"：成功返回 ']' 之后的位置，失败返回 0
size_t ParseTimestamp(std::string_view line, int64_t* ms) {
  if (line.size() < 9 || line[0] != '[') return 0;
  size_t p = 1;
  int64_t minutes = 0;
  size_t digits = 0;
  while (p < line.size() && std::isdigit(static_cast<unsigned char>(line[p]))) {
    minutes = std::min<int64_t>(minutes * 10 + (line[p] - '0'), 100000);
    ++p;
    ++digits;
  }
  if (digits == 0 || p >= line.size() || line[p] != ':') return 0;
  ++p;
  int64_t seconds = 0;
  digits = 0;
  while (p < line.size() && std::isdigit(static_cast<unsigned char>(line[p]))) {
    seconds = std::min<int64_t>(seconds * 10 + (line[p] - '0'), 100000);
    ++p;
    ++digits;
  }
  if (digits == 0) return 0;
  int64_t fraction = 0;  // 毫秒
  if (p < line.size() && (line[p] == '.' || line[p] == ':')) {
    ++p;
    int64_t scale = 100;
    for (int n = 0; p < line.size() && n < 3 && std::isdigit(static_cast<unsigned char>(line[p])); ++n) {
      fraction += (line[p] - '0') * scale;
      scale /= 10;
      ++p;
    }
  }
  if (p >= line.size() || line[p] != ']') return 0;
  *ms = minutes * 60000 + seconds * 1000 + fraction;
  return p + 1;
}

std::string Lower(std::string_view s) {
  std::string out(s);
  for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

}  // namespace

Status Lrc::Parse(std::string_view text, Lrc* out) {
  if (!out) return Status(Errc::kInvalidArg, "lrc: out is NULL");
  *out = Lrc();
  std::vector<Line> lines;
  int64_t offset_ms = 0;
  size_t pos = 0;
  while (pos <= text.size()) {
    size_t end = text.find('\n', pos);
    if (end == std::string_view::npos) end = text.size();
    std::string_view line = text.substr(pos, end - pos);
    pos = end + 1;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

    // 行首的方括号标签：时间戳或元信息
    std::vector<int64_t> stamps;
    size_t p = 0;
    while (p < line.size() && line[p] == '[') {
      int64_t ms = 0;
      const size_t next = ParseTimestamp(line.substr(p), &ms);
      if (next) {
        stamps.push_back(ms);
        p += next;
        continue;
      }
      const size_t close = line.find(']', p);
      if (close == std::string_view::npos) break;
      const std::string_view inner = line.substr(p + 1, close - p - 1);
      const size_t colon = inner.find(':');
      if (stamps.empty() && colon != std::string_view::npos && colon > 0) {
        std::string name = Lower(inner.substr(0, colon));
        std::string value(inner.substr(colon + 1));
        detail::Trim(&value);
        if (name == "offset") {
          const bool negative = !value.empty() && value.front() == '-';
          offset_ms = detail::ParseNumber(value.substr(value.find_first_of("0123456789")));
          if (negative) offset_ms = -offset_ms;
        } else if (!value.empty()) {
          out->tags_[name] = value;
        }
      }
      p = close + 1;
    }
    if (stamps.empty()) continue;
    std::string txt(line.substr(p));
    detail::Trim(&txt);
    for (int64_t ms : stamps) {
      Line item;
      item.time_ms = ms - offset_ms;  // 正值表示整体提前
      item.text = txt;
      if (item.time_ms < 0) item.time_ms = 0;
      lines.push_back(std::move(item));
    }
  }
  std::stable_sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.time_ms < b.time_ms; });
  // 同一时间戳的连续行合并为“原文 + 译文”
  for (size_t i = 0; i < lines.size();) {
    size_t j = i + 1;
    while (j < lines.size() && lines[j].time_ms == lines[i].time_ms) {
      if (lines[i].translation.empty() && !lines[j].text.empty()) lines[i].translation = lines[j].text;
      ++j;
    }
    if (!lines[i].text.empty() || !lines[i].translation.empty()) out->lines_.push_back(std::move(lines[i]));
    i = j;
  }
  if (out->lines_.empty()) return Status(Errc::kFormat, "lrc: no timed lines");
  return Status::Ok();
}

int Lrc::IndexAt(int64_t position_ms) const {
  if (lines_.empty()) return -1;
  size_t lo = 0, hi = lines_.size();  // 第一个 time_ms > position 的行
  while (lo < hi) {
    const size_t mid = lo + (hi - lo) / 2;
    if (lines_[mid].time_ms <= position_ms) lo = mid + 1;
    else hi = mid;
  }
  return lo == 0 ? -1 : static_cast<int>(lo - 1);
}

const std::string* Lrc::tag(std::string_view name) const {
  auto it = tags_.find(Lower(name));
  return it == tags_.end() ? nullptr : &it->second;
}

}  // namespace media
}  // namespace common
