// media_fixtures.h —— 测试夹具：在内存里拼出各格式的最小合法文件
//
// 不往仓库放二进制文件：每个夹具都是一小段拼装代码，字段值一眼可查，
// 也方便按长度截断做边界测试。
#ifndef YC_MEDIA_FIXTURES_H
#define YC_MEDIA_FIXTURES_H

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace fixture {

inline void U8(std::string* s, uint8_t v) { s->push_back(static_cast<char>(v)); }
inline void Be16(std::string* s, uint32_t v) {
  U8(s, static_cast<uint8_t>(v >> 8));
  U8(s, static_cast<uint8_t>(v));
}
inline void Be24(std::string* s, uint32_t v) {
  U8(s, static_cast<uint8_t>(v >> 16));
  Be16(s, v);
}
inline void Be32(std::string* s, uint32_t v) {
  U8(s, static_cast<uint8_t>(v >> 24));
  Be24(s, v);
}
inline void Be64(std::string* s, uint64_t v) {
  Be32(s, static_cast<uint32_t>(v >> 32));
  Be32(s, static_cast<uint32_t>(v));
}
inline void Le16(std::string* s, uint32_t v) {
  U8(s, static_cast<uint8_t>(v));
  U8(s, static_cast<uint8_t>(v >> 8));
}
inline void Le32(std::string* s, uint32_t v) {
  Le16(s, v);
  Le16(s, v >> 16);
}
inline void Le64(std::string* s, uint64_t v) {
  Le32(s, static_cast<uint32_t>(v));
  Le32(s, static_cast<uint32_t>(v >> 32));
}
inline void Str(std::string* s, const char* text) { s->append(text); }
inline void Raw(std::string* s, const std::string& b) { *s += b; }

// UTF-16LE 文本（不含 BOM）
inline std::string Utf16Le(const char* ascii) {
  std::string out;
  for (const char* p = ascii; *p; ++p) Le16(&out, static_cast<uint8_t>(*p));
  return out;
}

// 四字节标识（如 "ftyp"）
inline std::string Tag(const char* four) { return std::string(four, 4); }

// ---- MP3 ----

// MP3 帧头：MPEG-1 Layer III，128kbps，44100Hz，立体声
inline std::string Mp3FrameHeader() {
  std::string s;
  U8(&s, 0xFF);
  U8(&s, 0xFB);
  U8(&s, 0x90);
  U8(&s, 0x00);
  return s;
}

// 带 Xing 头的一帧（帧长 417 字节），frames 为帧数
inline std::string Mp3FrameWithXing(uint32_t frames, uint32_t bytes) {
  std::string s = Mp3FrameHeader();
  s.resize(4 + 32);
  Str(&s, "Xing");
  Be32(&s, 3);  // 标志：有帧数、有字节数
  Be32(&s, frames);
  Be32(&s, bytes);
  s.resize(417);
  return s;
}

// 1000 帧、128kbps 的 MP3：时长 26122ms
inline std::string Mp3Audio() {
  std::string s = Mp3FrameWithXing(1000, 417 * 1000);
  Raw(&s, Mp3FrameHeader());  // 第二帧头，供首帧校验
  return s;
}

// ID3v2.3 帧
inline std::string Id3Frame(const char* id, const std::string& body) {
  std::string s = Tag(id);
  Be32(&s, static_cast<uint32_t>(body.size()));
  Be16(&s, 0);
  Raw(&s, body);
  return s;
}

// ID3v2.2 帧（三字节 ID、三字节长度）
inline std::string Id3v22Frame(const char* id, const std::string& body) {
  std::string s = std::string(id, 3);
  Be24(&s, static_cast<uint32_t>(body.size()));
  Raw(&s, body);
  return s;
}

// ID3v2 标签头：version 为 2/3/4，flags 为标签级标志
inline std::string Id3Header(int version, const std::string& body, uint8_t flags = 0) {
  std::string s = "ID3";
  U8(&s, static_cast<uint8_t>(version));
  U8(&s, 0);
  U8(&s, flags);
  // synchsafe 长度
  const uint32_t n = static_cast<uint32_t>(body.size());
  U8(&s, static_cast<uint8_t>((n >> 21) & 0x7F));
  U8(&s, static_cast<uint8_t>((n >> 14) & 0x7F));
  U8(&s, static_cast<uint8_t>((n >> 7) & 0x7F));
  U8(&s, static_cast<uint8_t>(n & 0x7F));
  Raw(&s, body);
  return s;
}

inline std::string JpegBytes() {
  std::string s;
  U8(&s, 0xFF);
  U8(&s, 0xD8);
  U8(&s, 0xFF);
  U8(&s, 0xE0);
  Str(&s, "jpeg-data");
  return s;
}

// ID3v2.3：UTF-16 标题、Latin-1 歌手、封面、歌词、曲目与流派
inline std::string Id3v23Tag() {
  std::string body;
  std::string title = "\x01";  // UTF-16 带 BOM
  Raw(&title, "\xFF\xFE");
  Raw(&title, Utf16Le("Title V2"));
  Raw(&body, Id3Frame("TIT2", title));
  Raw(&body, Id3Frame("TPE1", std::string(1, '\0') + "Artist V2"));
  Raw(&body, Id3Frame("TALB", std::string(1, '\0') + "Album V2"));
  Raw(&body, Id3Frame("TPE2", std::string(1, '\0') + "AA V2"));
  Raw(&body, Id3Frame("TYER", std::string(1, '\0') + "2021"));
  Raw(&body, Id3Frame("TRCK", std::string(1, '\0') + "3/12"));
  Raw(&body, Id3Frame("TPOS", std::string(1, '\0') + "2/2"));
  Raw(&body, Id3Frame("TCON", std::string(1, '\0') + "(17)Rock"));
  Raw(&body, Id3Frame("USLT", std::string(1, '\0') + "eng" + std::string(1, '\0') + "Line one\nLine two"));
  Raw(&body, Id3Frame("APIC", std::string(1, '\0') + "image/jpeg" + std::string(1, '\0') + std::string(1, 3) + std::string(1, '\0') + JpegBytes()));
  return Id3Header(3, body);
}

// ID3v2.4：synchsafe 帧长度、TDRC、UTF-8 文本
inline std::string Id3v24Tag() {
  std::string body;
  Raw(&body, Id3Frame("TIT2", std::string("\x03") + "Title V4"));
  Raw(&body, Id3Frame("TDRC", std::string("\x03") + "2024-05-06"));
  Raw(&body, Id3Frame("TPE1", std::string("\x03") + "Artist V4"));
  return Id3Header(4, body);
}

// ID3v2.2：三字节帧 ID、PIC 封面
inline std::string Id3v22Tag() {
  std::string body;
  Raw(&body, Id3v22Frame("TT2", std::string(1, '\0') + "Title V22"));
  Raw(&body, Id3v22Frame("TP1", std::string(1, '\0') + "Artist V22"));
  Raw(&body, Id3v22Frame("TYE", std::string(1, '\0') + "1999"));
  Raw(&body, Id3v22Frame("PIC", std::string(1, '\0') + "JPG" + std::string(1, 3) + std::string(1, '\0') + JpegBytes()));
  return Id3Header(2, body);
}

// 文件尾部的 ID3v1（128 字节）
inline std::string Id3v1Tag() {
  std::string s = "TAG";
  auto field = [&](const char* text, size_t n) {
    std::string v(text);
    v.resize(n, '\0');
    Raw(&s, v);
  };
  field("V1 Title", 30);
  field("V1 Artist", 30);
  field("V1 Album", 30);
  field("2001", 4);
  field("", 28);
  U8(&s, 0);
  U8(&s, 7);  // 曲目
  U8(&s, 17);  // 流派 Rock
  return s;
}

inline std::string Mp3V23() { return Id3v23Tag() + Mp3Audio(); }
inline std::string Mp3V24() { return Id3v24Tag() + Mp3Audio(); }
inline std::string Mp3V22() { return Id3v22Tag() + Mp3Audio(); }
inline std::string Mp3V1Only() { return Mp3Audio() + Id3v1Tag(); }

// ---- FLAC ----

// STREAMINFO：44100Hz、双声道、88200 个采样（2000ms）
inline std::string FlacStreamInfo() {
  std::string s;
  Be16(&s, 4096);  // 最小块
  Be16(&s, 4096);  // 最大块
  Be24(&s, 0);     // 最小帧
  Be24(&s, 0);     // 最大帧
  // 采样率 20 位、声道 3 位、位深 5 位、总采样 36 位
  U8(&s, 0x0A);  // 44100 >> 12
  U8(&s, 0xC4);  // 44100 低 8 位
  U8(&s, 0x42);  // 声道 - 1 = 1，位深 - 1 = 16 >> 1
  U8(&s, 0x70);  // 位深低 4 位 + 总采样高 4 位
  Be32(&s, 88200 & 0xFFFFFFFFu);
  return s;
}

inline std::string FlacBlock(int type, bool last, const std::string& body) {
  std::string s;
  U8(&s, static_cast<uint8_t>((last ? 0x80 : 0) | type));
  Be24(&s, static_cast<uint32_t>(body.size()));
  Raw(&s, body);
  return s;
}

inline std::string VorbisComment(const std::vector<std::string>& entries) {
  std::string s;
  Le32(&s, 5);
  Str(&s, "xine ");
  Le32(&s, static_cast<uint32_t>(entries.size()));
  for (const std::string& e : entries) {
    Le32(&s, static_cast<uint32_t>(e.size()));
    Str(&s, e.c_str());
  }
  return s;
}

inline std::string FlacPicture() {
  std::string s;
  Be32(&s, 3);  // 图片类型：前封面
  Be32(&s, 10);
  Str(&s, "image/jpeg");
  Be32(&s, 0);  // 描述
  Be32(&s, 0);
  Be32(&s, 0);
  Be32(&s, 0);
  Be32(&s, 0);
  std::string jpeg = JpegBytes();
  Be32(&s, static_cast<uint32_t>(jpeg.size()));
  Raw(&s, jpeg);
  return s;
}

inline std::string FlacFile() {
  std::string s = "fLaC";
  Raw(&s, FlacBlock(0, false, FlacStreamInfo()));
  Raw(&s, FlacBlock(4, false, VorbisComment({"TITLE=Flac Title", "ARTIST=Flac Artist", "ALBUM=Flac Album",
                                             "TRACKNUMBER=4", "DATE=2019-01-02", "GENRE=Jazz", "LYRICS=la la la"})));
  Raw(&s, FlacBlock(6, true, FlacPicture()));
  return s;
}

// ---- MP4 ----

inline std::string Box(const char* type, const std::string& body) {
  std::string s;
  Be32(&s, static_cast<uint32_t>(8 + body.size()));
  Str(&s, type);
  Raw(&s, body);
  return s;
}

inline std::string DataBox(uint32_t flags, const std::string& payload) {
  std::string body;
  Be32(&body, flags);
  Be32(&body, 0);  // locale
  Raw(&body, payload);
  return Box("data", body);
}

inline std::string Mvhd(uint32_t timescale, uint32_t duration) {
  std::string body;
  Be32(&body, 0);  // 版本与标志
  Be32(&body, 0);  // 创建时间
  Be32(&body, 0);  // 修改时间
  Be32(&body, timescale);
  Be32(&body, duration);
  return Box("mvhd", body);
}

inline std::string Mp4File() {
  std::string ilst;
  Raw(&ilst, Box("\251nam", DataBox(1, "Mp4 Title")));
  Raw(&ilst, Box("\251ART", DataBox(1, "Mp4 Artist")));
  Raw(&ilst, Box("\251alb", DataBox(1, "Mp4 Album")));
  Raw(&ilst, Box("\251day", DataBox(1, "2022-03-04")));
  Raw(&ilst, Box("\xA9gen", DataBox(1, "Pop")));
  std::string trkn;
  Be16(&trkn, 0);
  Be16(&trkn, 5);
  Be16(&trkn, 10);
  Be16(&trkn, 0);
  Raw(&ilst, Box("trkn", DataBox(0, trkn)));
  std::string png = "\x89PNG\r\n\x1a\n";
  png += "png-data";
  Raw(&ilst, Box("covr", DataBox(14, png)));
  std::string meta = std::string("\0\0\0\0", 4) + Box("ilst", ilst);
  std::string moov = Mvhd(1000, 5000) + Box("udta", Box("meta", meta));
  std::string ftyp;
  Be32(&ftyp, 16);
  Str(&ftyp, "ftypisom");
  Be32(&ftyp, 0);
  return ftyp + Box("moov", moov);
}

// ---- Ogg ----

inline std::string OggPage(uint64_t granule, uint32_t seq, bool eos, const std::vector<std::string>& packets) {
  std::string body;
  std::string table;
  for (const std::string& p : packets) {
    size_t n = p.size();
    while (n >= 255) {
      U8(&table, 255);
      n -= 255;
    }
    U8(&table, static_cast<uint8_t>(n));
    Raw(&body, p);
  }
  std::string s = "OggS";
  U8(&s, 0);
  U8(&s, eos ? 4 : 0);  // header type
  Le64(&s, granule);
  Le32(&s, 0x12345678);  // serial
  Le32(&s, seq);
  Le32(&s, 0);  // crc（解析器不校验）
  U8(&s, static_cast<uint8_t>(table.size()));
  Raw(&s, table);
  Raw(&s, body);
  return s;
}

inline std::string VorbisId() {
  std::string s = "\x01vorbis";
  Le32(&s, 0);
  U8(&s, 2);  // 声道
  Le32(&s, 44100);
  Le32(&s, 0);
  Le32(&s, 0);
  Le32(&s, 0);
  return s;
}

inline std::string VorbisCommentPacket(const std::vector<std::string>& entries) {
  std::string s = "\x03vorbis";
  Raw(&s, VorbisComment(entries));
  Str(&s, "\x05vorbis");  // setup 头（内容不重要）
  return s;
}

inline std::string OggVorbisFile() {
  std::string audio(100, '\0');
  return OggPage(0, 0, false, {VorbisId()}) +
         OggPage(0, 1, false, {VorbisCommentPacket({"TITLE=Ogg Title", "ARTIST=Ogg Artist", "TRACKNUMBER=9"})}) +
         OggPage(0, 2, false, {std::string("\x05vorbis") + audio}) +
         OggPage(88200, 3, true, {audio});  // 88200 个采样 = 2000ms
}

inline std::string OpusHead() {
  std::string s = "OpusHead";
  U8(&s, 1);
  U8(&s, 2);  // 声道
  Le16(&s, 312);  // pre-skip
  Le32(&s, 48000);
  Le16(&s, 0);
  U8(&s, 0);
  return s;
}

inline std::string OpusFile() {
  std::string tags = "OpusTags" + VorbisComment({"TITLE=Opus Title", "ALBUM=Opus Album"});
  return OggPage(0, 0, false, {OpusHead()}) + OggPage(0, 1, false, {tags}) +
         OggPage(96000, 2, true, {std::string(50, '\0')});  // 48000Hz × 2s
}

// ---- WAV ----

// 44100Hz、双声道、16 位；data 176400 字节 = 1000ms
inline std::string WavFile() {
  std::string fmt;
  Le16(&fmt, 1);  // PCM
  Le16(&fmt, 2);
  Le32(&fmt, 44100);
  Le32(&fmt, 176400);
  Le16(&fmt, 4);
  Le16(&fmt, 16);
  std::string info;
  auto sub = [&](const char* id, const char* text) {
    Str(&info, id);
    Le32(&info, static_cast<uint32_t>(std::strlen(text)));
    Str(&info, text);
  };
  sub("INAM", "Wav Title");
  sub("IART", "Wav Artist");
  sub("IPRD", "Wav Album");
  std::string data(176400, '\0');
  // RIFF 块的长度字段只含数据本身（不含 8 字节块头），与 MP4 原子的约定相反
  auto riff_chunk = [](const char* id, const std::string& payload) {
    std::string c = Tag(id);
    Le32(&c, static_cast<uint32_t>(payload.size()));
    Raw(&c, payload);
    return c;
  };
  std::string riff = "WAVE" + riff_chunk("fmt ", fmt) + riff_chunk("LIST", "INFO" + info) + riff_chunk("data", data);
  std::string s = "RIFF";
  Le32(&s, static_cast<uint32_t>(4 + riff.size()));
  return s + riff;
}

// ---- ADTS AAC ----

inline std::string AacFrame(uint32_t len, int sri = 4 /*44100*/, int ch = 2) {
  std::string s;
  U8(&s, 0xFF);
  U8(&s, 0xF1);
  U8(&s, static_cast<uint8_t>(0x10 | (sri << 2) | ((ch >> 2) & 1)));  // AAC LC + 采样率索引 + 声道高位
  U8(&s, static_cast<uint8_t>(((ch & 3) << 6) | ((len >> 11) & 3)));
  U8(&s, static_cast<uint8_t>((len >> 3) & 0xFF));
  U8(&s, static_cast<uint8_t>(((len & 7) << 5) | 0x1F));
  U8(&s, 0xFC);
  s.resize(len);
  return s;
}

inline std::string AacFile(int frames = 10) {
  std::string s;
  for (int i = 0; i < frames; ++i) Raw(&s, AacFrame(100));
  return s;
}

}  // namespace fixture

#endif  // YC_MEDIA_FIXTURES_H
