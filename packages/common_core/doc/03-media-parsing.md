# 03 — 数据编解码与媒体解析：media / codec / digest

本篇覆盖三组"纯函数式"的数据处理设施：媒体文件解析（media）、文本编解码（codec）、摘要算法（digest）。三者共同点：无全局状态、线程安全、对畸形输入做边界检查而不是崩溃。

- [03 — 数据编解码与媒体解析](#03--数据编解码与媒体解析mediacodecdigest)
- [1.media：格式嗅探、标签与 LRC 歌词](#1media格式嗅探标签与-lrc-歌词)
- [2.codec：base64 / hex / percent 与 UTF-8 校验](#2codecbase64--hex--percent-与-utf-8-校验)
- [3.digest：CRC32 / MD5 / SHA-1 / SHA-256](#3digestcrc32--md5--sha-1--sha-256)

## 1.media：格式嗅探、标签与 LRC 歌词

代码：`media/media.h`（实现拆分在 `media_probe / media_info / lrc / id3 / flac / mp4 / ogg / wav` 等 .cpp）

### 1.1 背景

播放器扫描曲库时要读标题 / 歌手 / 封面 / 时长，按播放进度定位歌词行。第三方库 TagLib 体积大且 license 需评估，而实际需要的只是"只读元数据，不解码音频"。

### 1.2 设计要点

- **按文件头嗅探格式**，比扩展名可靠；覆盖 ID3v1 / ID3v2.2–2.4（含 APIC 封面、USLT 歌词、UTF-16 文本）、FLAC Vorbis Comment + PICTURE、MP4 ilst（含 covr）、Ogg Vorbis/Opus Comment、WAV LIST/INFO。
- **LRC 歌词**：多时间戳、`[offset]` 补偿、同时间戳双语行；按播放进度毫秒数定位当前行。
- **只读需要的片段**（文件头、标签区、Ogg 末页），不整文件进内存；对截断、超长字段、畸形长度做边界检查，单个字段解析失败留空而不是整体失败。
- 路径与字符串字段全部 UTF-8；不做音频解码（播放由宿主平台能力承担）；无第三方依赖（`COMMON_WITH_MEDIA` 开关控制）。

### 1.3 调用示意

```cpp
common::media::MediaInfo info;
common::media::Probe("/path/song.flac", &info);   // 嗅探 + 标签 + 时长
// info.title / artist / duration_ms / cover_bytes ...
common::media::Lrc lyrics;
common::media::ParseLrc(lrc_text, &lyrics);
// lyrics.At(73'500) → 当前行（含双语）
```

### 1.4 典型案例

`examples/media_example.cpp`（格式嗅探、标签与时长、LRC 解析）。

## 2.codec：base64 / hex / percent 与 UTF-8 校验

代码：`codec/codec.h` / `.cpp`（命名空间 `common::codec`）

### 2.1 背景

URL 参数拼装、摘要转十六进制、PEM/JWT 片段解码、外部输入的 UTF-8 合法性校验——一组处处要用的小编解码。要点是**编码永不失败**（只可能 bad_alloc）、**解码失败返回 `kFormat`**（不抛异常），且解码端要宽容（同时接受标准与 url-safe 字母表、忽略空白）。

### 2.2 设计要点

- `Base64Encode(data, len, url_safe=false, pad=true)` / `Base64Decode`：url-safe 用 `-_` 字母表；解码同时接受两套字母表，填充可省略，忽略空白字符（便于解析 PEM）。
- `HexEncode(..., upper=false)` / `HexDecode`：大小写均可；奇数长度或非 hex 字符返回 `kFormat`。
- `PercentEncode(text, form=false)`：保留 `A-Za-z0-9 - . _ ~`，其余按 `%XX` 大写编码；`form=true` 按 `application/x-www-form-urlencoded`（空格编为 `+`，解码时 `+` 还原为空格）。
- `ValidateUtf8(text, &error_offset)`：严格校验（拒绝过长编码、代理区、超出 U+10FFFF），非法时 `kFormat` 且 offset 指向首个非法字节，合法时置 0。

### 2.3 调用示意

```cpp
namespace cc = common::codec;
std::string b64 = cc::Base64Encode(data, len);       // 永不失败
std::string raw;
if (cc::Base64Decode(b64, &raw).ok()) { /* ... */ }  // kFormat = 非法输入
size_t off = 0;
cc::ValidateUtf8(external_text, &off);               // 失败时 off 指向坏字节
```

### 2.4 典型案例

`examples/codec_example.cpp`：三种编解码的往返、非法输入 `kFormat`、UTF-8 错误偏移。

## 3.digest：CRC32 / MD5 / SHA-1 / SHA-256

代码：`digest/digest.h` / `.cpp`（命名空间 `common::digest`）

### 3.1 背景

文件完整性校验、缓存键、下载分片校验、接口签名的兼容摘要。要求纯 C++ 实现、零外部依赖，且算法编号要与 C ABI（`YC_HASH_*`）对齐，供宿主按整数选择算法。

### 3.2 设计要点

- `Algorithm`：`kCrc32=1 / kMd5=2 / kSha1=3 / kSha256=4`；`IsKnown(int32_t)` 用于校验来自 C 侧的取值；`DigestSize` 给摘要字节数（4/16/20/32）。
- 两种用法：一次性 `Compute / ComputeHex`（返回原始字节 / 小写十六进制），流式 `Hasher`（`Update → Final → Reset`，不可多线程同时用）。
- CRC32 为 IEEE 802.3 多项式，按大端序输出 4 字节；标准测试向量 `"123456789" → cbf43926`。
- MD5 / SHA-1 仅用于校验与兼容场景，**不要用于安全用途**。

### 3.3 调用示意

```cpp
namespace dg = common::digest;
std::string hex = dg::ComputeHex(dg::Algorithm::kSha256, data, len);
dg::Hasher h(dg::Algorithm::kSha256);    // 分片下载：边收边算
h.Update(chunk1, n1); h.Update(chunk2, n2);
uint8_t digest[32]; h.Final(digest);
```

### 3.4 典型案例

`examples/digest_example.cpp`：已知答案校验（`"abc"` 的 MD5/SHA1/SHA256、CRC32 测试向量、空输入 SHA-256）、流式与一次性结果一致性、`IsKnown` 边界。
