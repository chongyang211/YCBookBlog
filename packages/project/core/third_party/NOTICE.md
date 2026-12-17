# third_party 开源依赖登记

| 目录 | 上游 | 版本 | 许可 | 用途 |
|------|------|------|------|------|
| `nlohmann/` | https://github.com/nlohmann/json | 3.12.0（单头文件） | MIT（见 `nlohmann/LICENSE.MIT`） | `devtools.json` / `json.diff` / `json.codegen` 的解析与序列化（ordered_json 保序；整数精确、浮点最短往返；无 JSON5 宽松读） |
| `qrcodegen/` | https://github.com/nayuki/QR-Code-generator | 1.8.0 | MIT（许可文本在 `qrcodegen.hpp` 文件头） | `devtools.qrcode` 的二维码矩阵生成 |
| `tiny-aes/` | https://github.com/kokke/tiny-AES-c | 2021-12（commit `a7f2289`） | Unlicense（公有领域，见 `tiny-aes/unlicense.txt`） | `security.aes` 的 AES-128/256 分组运算（CBC/CTR） |
| `tomlplusplus/` | https://github.com/marzer/tomlplusplus | v3.4.0（单头文件 `toml.hpp`） | MIT（许可文本在 `toml.hpp` 文件头） | `devtools.json.convert` 的 TOML 解析与生成 |
| `pugixml/` | https://github.com/zeux/pugixml | v1.15（`pugixml.hpp` + `pugixml.cpp`） | MIT（见 `pugixml/LICENSE.MIT`） | `devtools.json.convert` 的 XML 解析与生成 |
| `yaml-cpp/` | https://github.com/jbeder/yaml-cpp | 0.8.0（`yaml-cpp/` 头目录 + `src/` 源码） | MIT（见 `yaml-cpp/LICENSE`） | `devtools.json.convert` 的 YAML 解析（yaml-cpp Node 保插入序）与生成（Emitter） |

> 历史：P0 批曾 vendor yyjson 0.10.0，2026-12-17 按用户拍板（方案 D2 修订）切换为
> nlohmann/json 并移除 yyjson。取舍：nlohmann 生态成熟、`ordered_json` 默认保序；
> 代价是超大整数（超 uint64）不再保留原文文本、无 JSON5 宽松读（`lenient` 参数
> 降级为明确报错）。wasm 构建需 `-fexceptions`（parse_error 传播）。

## 本地补丁

- `tiny-aes/aes.h`：`#define AES128 1` 改为 `#ifndef AES128` 包裹——上游是无条件定义，
  导致同一编译单元无法同时编译 AES-128 与 AES-256 两个变体（`support/crypto.cpp`
  用「双命名空间各自 include aes.c」技巧实现双密钥长度，需要能覆盖该宏）。
