# third_party 开源依赖登记

| 目录 | 上游 | 版本 | 许可 | 用途 |
|------|------|------|------|------|
| `yyjson/` | https://github.com/ibireme/yyjson | 0.10.0（2025-02 发布） | MIT（见 `yyjson/LICENSE`） | `devtools.json` / `devtools.json.diff` 的解析与序列化（数字保真、JSON5 宽松读、sorted 输出） |
| `qrcodegen/` | https://github.com/nayuki/QR-Code-generator | 1.8.0 | MIT（许可文本在 `qrcodegen.hpp` 文件头） | `devtools.qrcode` 的二维码矩阵生成 |
| `tiny-aes/` | https://github.com/kokke/tiny-AES-c | 2021-12（commit `a7f2289`） | Unlicense（公有领域，见 `tiny-aes/unlicense.txt`） | `security.aes` 的 AES-128/256 分组运算（CBC/CTR） |

## 本地补丁

- `tiny-aes/aes.h`：`#define AES128 1` 改为 `#ifndef AES128` 包裹——上游是无条件定义，
  导致同一编译单元无法同时编译 AES-128 与 AES-256 两个变体（`support/crypto.cpp`
  用「双命名空间各自 include aes.c」技巧实现双密钥长度，需要能覆盖该宏）。
