# DEV-8 实施计划（编码与加解密套件）

> 状态：`done`（2026-12-17 全部步骤完成）｜日期：2026-12-17｜依据：`specs/DEV-8.编码与加解密套件.md`（approved → implemented，§8 九项按建议口径拍板）
> 约束：不改 C ABI；manifest 只增不改；不 commit/push。

## 1. 设计概述

- **支撑层**：`hash` 增 sha224/sha384（SHA-256/512 变 IV + 截断，约 40 行）与 HMAC 通用化（sha1/512 专用函数，结构同既有 hmac_sha256_hex）；`crypto` 增 AES-192 第三命名空间变体（tiny-aes 原生 `AES192` 宏，本地补丁模式零改造）、ECB 编译开关（ECB 0→1）、AES-GCM（自写 GHASH ≈150 行，复用三变体 CTR/块加密）。
- **模块层**：`devtools.codec` 扩展 method（base64url/base85/html_entity/unicode/ascii/rot13 + 选项参数）；`devtools.hash` 增 algo/key/format/uppercase；`security.aes` 增 mode gcm/ecb、bits 192、padding none、aad、combined；新模块 `security.kdf`（PBKDF2 参数化）与 `security.key.info`（PEM/DER→结构化信息+指纹，基于新 `support/asn1`）。
- **前端**：公共 worker 抽取；`CodecLab.vue`（步骤流水线）挂 `devtools.codec`；`SecurityLab.vue`（对称/KDF/非对称/证书/JWT 五区）挂 `security.aes` 与 `devtools.jwt`；WebCrypto 封装 `subtle.ts`（依赖注入可测）+ `jwt.host.ts`。

## 2. 改动范围

| 文件 | 动作 |
|---|---|
| core/src/support/hash.hpp/.cpp | ★ sha224/384 + HMAC 通用化 |
| core/src/support/crypto.hpp/.cpp | ★ AES-192 变体 + ECB + GCM/GHASH + aes_raw 扩展 |
| core/src/support/asn1.hpp/.cpp | ★ 新增：DER/PEM/X.509/PKCS 解析 |
| core/src/modules/devtools/codec.cpp / hash.cpp | ★ 扩展 |
| core/src/modules/security/aes.cpp | ★ 扩展 |
| core/src/modules/security/kdf.cpp / keyinfo.cpp | ★ 新模块 |
| core/tests/{codec_v2,aes_gcm,keyinfo,kdf}_test.cpp | ★ |
| core/CMakeLists.txt + scripts/build-wasm.sh + NOTICE（无新 vendor，不改） | ★ 接线 |
| frontend/apps/web/src/workers/box.worker.ts | ★ 公共化（自 json-lab 迁移） |
| frontend/apps/web/src/workspaces/CodecLab.vue + codec-lab/pipeline.ts | ★ |
| frontend/apps/web/src/workspaces/SecurityLab.vue + security-lab/{subtle,jwt.host}.ts | ★ |
| frontend/apps/web/src/registry/workspaces-register.ts + capabilities.ts | ★ |
| frontend/apps/web/tests/unit/{pipeline,subtle,jwt-host}.test.ts | ★ |
| frontend/packages/box-bridge（无改动） | — |

## 3. 实施步骤

| 步骤 | 内容 | 验证 |
|---|---|---|
| C1 | hash：sha224/384 + hmac 通用化；hash.cpp 模块面 | ctest |
| C2 | crypto：AES-192/ECB/GCM；aes.cpp 模块面（NIST 向量） | ctest + openssl 对拍 |
| C3 | asn1 + keyinfo（PKCS#1/8/SPKI/X.509 + 指纹） | ctest（openssl 生成 fixtures） |
| C4 | kdf 模块（RFC 向量） | ctest |
| C5 | codec 扩展（往返 + RFC 4648 向量） | ctest |
| C6 | CMake/build-wasm 接线 + modules_test 清单 + wasm 重建 | ctest 全绿 + 体积记录 |
| F1 | 公共 worker 抽取，json-lab 切换 | vitest |
| F2 | CodecLab + pipeline + ui_json(devtools.codec→codec-lab) | vitest |
| F3 | SecurityLab + subtle + jwt.host + 探针 + ui_json(security.aes/devtools.jwt→security-lab) | vitest |
| F4 | npm test + build 门禁全绿 | 输出记录 |
| V/D | 浏览器冒烟 + 文档回写 + 记忆 + 摘要 | — |

## 4. 关键实现口径（spec 已拍板的落地细化）

- **GCM**（NIST SP 800-38D）：J0 = nonce||0x00000001；H=E_K(0¹²⁸)；CB1=inc32(J0)；tag = GHASH(A,C) ⊕ E_K(J0)。实现用函数指针接三变体的块加密。解密认证失败 → `{ok:false,valid:false,error:"GCM 认证失败…"}`。ECB 响应固定带 warning。
- **hash 模块契约**：`algo` 增 sha224/sha384/crc32（hmac 由 `key` 参数非空触发，algo 限 sha1/sha256/sha512）；`format: hex|base64`、`uppercase: bool` 默认 hex/小写（兼容现状）。
- **AES 模块契约**：`bits: 128|192|256`（默认 128）、`mode: cbc|ctr|ecb|gcm`（默认 cbc）、`padding: pkcs7|none`（仅 CBC/ECB 有效）、`aad`（仅 GCM）、`combined`（仅 GCM）；gcm 响应 `{nonce,ciphertext,tag}` 各自 base64。
- **ASN.1 范围**：DER TLV 递归 + PEM 封装提取；X.509 取 version/serial/sigAlg/issuer/validity/subject/SAN(dNSName,IpAddress,RFC822,URI)/公钥参数；PKCS#1/PKCS#8/SPKI 取算法/曲线/位长；OID 短名表覆盖 RSA 家族/EC/常用曲线/SHA 家族，未知 OID 原样展示。security.key.info 请求 `{text}`，响应 `{kind, ...字段, fingerprint}`。
- **codec 契约**：method 增 base64url（urlsafe/padding 选项）、base85（wrapper 选项，Adobe 风格）、html_entity、unicode（style escape/list）、ascii（三列码表）、rot13；响应 text；ascii/unicode list 响应 `{"type":"table"}`。
- **前端**：公共 worker `src/workers/box.worker.ts`（协议不变，json-lab 同步切换）；codec-lab 步骤上限 10、超 2MB 提示转 worker；SecurityLab 私钥只存内存不落盘；`capabilities.ts` 注册 `webcrypto` 探针（`typeof crypto !== 'undefined' && !!crypto.subtle`）。

## 5. 风险与应对

- GHASH 正确性：NIST 全向量 + OpenSSL 对拍（cbc/ctr/ecb/gcm 各一固定向量）。
- sha512 IV 变体与截断顺序：sha384 = IV384 + 截前 48 字节（实现顺序：先按 IV384 计算完整 64B 输出，取前 48）。
- ASN.1 未知结构：所有解析失败给出 `error: "无法解析…（偏移 N）"`，不静默。
- jsdom 无 WebCrypto：subtle.ts/JWT host 依赖注入 node:crypto 实现做 fixture 验签（真实向量），浏览器路径只做参数映射单测。

## 6. 完成定义（DoD）

1. ctest 全绿（含 NIST GCM、RFC PBKDF2、RFC 4648 codec、ASN.1 fixtures）；wasm 重建体积记录。
2. `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨）。
3. 浏览器冒烟：codec-lab 三步流水线、AES-GCM 加解密回环、证书解析、JWT RS 验签。
4. 文档同步：README、plan/01 §9 DEV-8 行、spec §9、全局记忆。

## 7. 偏离记录与 DoD 结果（2026-12-17 收尾）

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | codec `ascii`/`unicode list` 响应用预格式化文本呈现，未按本计划 §4 的 `{"type":"table"}`（前端渲染器为静态类型，无通用表格渲染器） | 🟢 | 记录为偏离，接受现状；spec §9 修订记录已登记 |

DoD 核验：① ctest **136/136** 全绿（NIST GCM 128/192/256 + AAD + 篡改、RFC 4231 HMAC、RFC 4648 base32、PBKDF2 向量、ASN.1 openssl fixtures）；wasm 重建 **1.1MB ≤ 2MB**。② `npm run test` **67/67**；`npm run build` 门禁全绿（入口 209KB ≤ 300KB，CodeEditor chunk 327KB ≤ 1MB）。③ 冒烟全过：codec-lab 三步流水线（url→hex→rot13 逐字节正确）、security-lab GCM 回环（密文与 python cryptography 逐字节一致）+ 篡改拒绝（`ok:false, valid:false`）、keyinfo 证书解析（指纹与 `openssl x509 -fingerprint -sha256` 一致，SAN 4 项）、JWT RS256 宿主 WebCrypto 验签 + 篡改 payload 拒绝。④ 文档已同步（README、plan/01 §9、spec §9、全局记忆）；全程未 commit。
