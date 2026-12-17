# 百宝箱 · DEV-8 编码与加解密套件 Spec

> 状态：`implemented`（2026-12-17 实施完成，核心 ctest 136/136 + 前端 67/67 + 冒烟通过，未 commit）｜日期：2026-12-17｜阶段：V2-B｜预估：2 周
> 上游：`plan/01.开发工具设计方案.md`（v2，approved）§4.2 / §7.2 / §9 DEV-8 / §11 已拍板项；`plan/00`（v2.1）§5.3
> 前置：DEV-6（box-ui/工作台注册表/渲染器）已实施；DEV-7（json-lab worker 通道先例）已实施。
> 约束：不改 C ABI；核心 manifest 输出只增不改；不引入网络请求；本地优先三条红线；非对称不把 mbedTLS/BearSSL 编进 wasm。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | codec 扩展（核心新模块 `devtools.codec.v2` 或扩展 `devtools.codec`，见待确认 #1）：Base64URL（标准/URL-safe/无填充）、Base85/Ascii85、HTML 实体、Unicode 转义（`\uXXXX`/`U+XXXX`）、ASCII 码表查看、ROT13 | 每类 ≥3 个核心单测含往返 |
| G2 | hash 模块面补齐：HMAC（key 参数，SHA-1/256/512）、CRC32、SHA-224/384；输出格式 hex/base64 + 大小写切换；MD5 红字提示 | 支撑层函数已有，模块面扩展 + 单测 |
| G3 | AES 扩展（核心 `security.aes`）：GCM（核心自补 GHASH + NIST 向量单测）、ECB（红字提示）、AES-192、无填充选项（raw）、nonce/tag 分离输出 | NIST GCM 向量全过；与 OpenSSL 对拍 |
| G4 | 非对称工作台（宿主 WebCrypto）：RSA-OAEP/RSASSA/PSS、ECDSA P-256/384/521、Ed25519（可用时）的密钥生成/加解密/签名验签 | 浏览器手测 + jsdom 单测（mock subtle） |
| G5 | 密钥与证书：PEM↔DER↔JWK 互转、公私钥指纹（SHA-256）、X.509 证书解析（主题/颁发者/有效期/SAN/序列号/指纹） | 核心单测覆盖 PKCS#1/PKCS#8/SPKI 样例 |
| G6 | JWT 升级：RS256/384/512、ES256 验签（宿主 WebCrypto importKey）；exp/nbf/iat 已有 | 核心解码不动；宿主验签单测 |
| G7 | codec-lab 工作台：多步有序流水线（增删/排序/每步中间结果预览，CyberChef 轻量形态）+ security 工作台挂载 | 浏览器手测 |
| G8 | PBKDF2 模块面暴露（支撑层已有）：口令派生参数化（迭代/盐/长度/输出格式） | 核心单测与 RFC 向量对拍 |

### 1.2 非目标（不在 DEV-8 实现）

- SHA3/BLAKE2（P2，需评估 vendor 体积）
- DES/3DES/RC4（P2，实验室红标分区，随「旧算法」批次一起做）
- scrypt/bcrypt/argon2（P2）
- ECDH 派生共享密钥（P2）
- JWT 生成（P2）与 JWKS 多 key 验签
- 文件哈希流式处理（归 `files` 分类）
- 国密 SM2/SM3/SM4（P2）

---

## 2. 现状与差距（2026-12-17 代码实况）

| 模块/层 | 现状 | DEV-8 动作 |
|---|---|---|
| `devtools.codec` | method：base64/base32/base58/url/hex + encode/decode | 扩展 method（G1），参数加格式选项 |
| `devtools.hash` | algo：md5/sha1/sha256/sha512，单参数 text | 补 hmac（key）/crc32/sha224/sha384/输出格式（G2）；MD5 提示 |
| `security.aes` | AES-128/256 CBC/CTR + CryptoJS 信封（EVP_BytesToKey MD5,1轮）；PBKDF2 在支撑层但未暴露 | 补 GCM/ECB/192/填充选项/nonce-tag 分离（G3）；PBKDF2 模块面（G8） |
| `support/hash` | hmac_sha256_hex 等（HMAC-SHA1/256/512）、CRC32 在支撑层 | 模块面接线为主 |
| JWT（`devtools.jwt`） | HS256 验签（核心）+ base64url 解码 | RS/ES 验签走宿主（G6），核心解码不动 |
| 前端 | CertRenderer/HttpResponseRenderer 渲染器已有；workspaces 注册框架 + json-lab 先例（worker/示例/历史） | codec-lab 与 security 工作台（G4/G7） |
| WebCrypto | platform.ts 已有端检测 | 能力探针注册（`crypto.subtle` 可用性） |

---

## 3. 总体设计

### 3.1 核心改动（新增/改动标 ★）

```text
core/src/support/
├─ crypto.cpp        # ★ 增 AES-GCM（GHASH 约 120 行，tiny-AES-c 之上）+ ECB 封装 + AES-192
└─ crypto.hpp        # ★ 接口声明
core/src/modules/devtools/
├─ codec.cpp         # ★ 扩展 method：base64url/base85/html_entity/unicode/ascii/rot13 + 格式选项
└─ hash.cpp          # ★ 补 hmac(key)/crc32/sha224/sha384 + 输出格式/大小写
core/src/modules/security/
├─ aes.cpp           # ★ mode 增 gcm/ecb；bits 增 192；padding 增 none；gcm 输出 nonce/tag 分离
└─ kdf.cpp           # ★ 新模块 security.kdf（PBKDF2 参数化）
core/src/support/asn1.cpp   # ★ 新增（若待确认 #2 拍核心）：DER/PEM 解析 + X.509 字段提取
core/src/modules/security/keyinfo.cpp  # ★ 新模块 security.key.info（PEM/DER→结构化信息+指纹）
core/tests/
├─ codec_v2_test.cpp # ★
├─ aes_gcm_test.cpp  # ★（NIST 向量）
└─ keyinfo_test.cpp  # ★
```

### 3.2 codec 扩展口径（G1）

| method | 说明 | 选项 |
|---|---|---|
| base64url | 标准/URL-safe 字母表、填充可选 | `urlsafe`(bool)、`padding`(bool) |
| base85 | Ascii85（Adobe 风格 `<~ ~>` 包裹可选）、z 压缩缩写不支持 | `wrapper`(bool) |
| html_entity | 命名实体（&amp; &lt; &gt; 等）+ 数字实体 `&#xNN;` | — |
| unicode | `\uXXXX` ↔ 文本（含代理对）；`U+XXXX` 列表视图 | `style`: escape/list |
| ascii | 文本 → 码点码表（十进制/十六进制/字符三列），非 ASCII 显示 Unicode 码点 | — |
| rot13 | 仅 [A-Za-z] 旋转，其余原样 | — |

### 3.3 AES-GCM（G3）

- tiny-AES-c 提供 CTR 底层，GCM = CTR + GHASH 认证（自补约 120 行，NIST SP 800-38D 向量单测）。
- 请求/响应契约：`nonce` 12B、`tag` 16B、`aad` 可选；输出默认 `{nonce, ciphertext, tag}` 分离字段（均 base64），`combined: true` 时输出 `nonce||ciphertext||tag` 单串（与常见工具互操作）。
- 解密校验失败 → 业务失败 `{valid:false, error:"GCM 认证失败（密文或数据被篡改）"}`。
- ECB：仅兼容模式，响应固定带 `warning:"ECB 模式不安全，仅用于兼容历史数据"`。
- AES-192：tiny-AES-c 仅 128/256 → 192 走「密钥填充到 256」方案不可行，**改为评估三条路**：①核心补 192 轮钥扩展（tiny-AES 变体，约 40 行）；②不支持 AES-192 明确报错。倾向 ①（见待确认 #3）。

### 3.4 非对称与证书（宿主 WebCrypto，G4/G5/G6）

- 全部走 `crypto.subtle`；能力探针注册（`crypto.subtle` 不可用端显示不可用徽标）。
- 密钥生成：RSA 2048/3072/4096（OAEP / RSASSA-PKCS1-v1_5 / RSA-PSS）、ECDSA P-256/384/521、Ed25519（探测支持，失败提示）。
- 导入导出：PEM（PKCS#1/PKCS#8/SPKI）↔ DER ↔ JWK；指纹 = SHA-256(DER) hex。
- 证书解析：DER/PEM → X.509 字段（版本/序列号/签名算法/颁发者/主题/有效期/SAN/公钥参数）；过期高亮。实现位置见待确认 #2（建议核心 ASN.1 解析 + 前端仅展示）。
- JWT：核心负责 base64url 解码 + claims 可读化（已有）；RS/ES 验签前端用 WebCrypto importKey(PEM/DER/JWK) → verify。核心不改。
- 私钥只存内存，刷新即清（界面注明）。

### 3.5 前端工作台（G4/G7）

```text
frontend/apps/web/src/workspaces/
├─ CodecLab.vue          # ★ codec-lab：左侧输入 + 步骤流水线 + 右侧结果链
└─ SecurityLab.vue       # ★ security 域工作台（命名见待确认 #4）：
                         #   对称（aes 参数化）/ KDF / 非对称 / 密钥与证书 / JWT
frontend/apps/web/src/workspaces/codec-lab/
└─ pipeline.ts           # ★ 步骤模型（纯函数，Vitest 直测）
frontend/apps/web/src/workspaces/security-lab/
├─ subtle.ts             # ★ WebCrypto 封装（生成/导入导出/签名验签，jsdom 可测）
└─ jwt.host.ts           # ★ RS/ES 验签
```

- codec-lab 流水线：步骤 = codec 的一个 method+op+选项；增删/上移下移；每步展示中间结果（截断预览 + 展开）；一键「作为下一步输入」。单步仍走核心 invoke。
- 复用 json-lab 先例：worker（大文本）、示例、历史（`tb.codeclab.history` / `tb.securitylab.keys` 仅非对称公钥缓存）。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | codec 全部新 method 双向往返；base64url 三形态；base85 带/不带包裹 | G1 |
| FR-2 | hash：key 参数进 HMAC；输出 hex/base64 与大小写切换；MD5 红字 | G2 |
| FR-3 | AES-GCM 加解密 + AAD + combined 输出；认证失败明确报错 | G3 |
| FR-4 | ECB 红字提示；raw 无填充选项解不开时报错不静默 | G3 |
| FR-5 | PBKDF2：pass/salt/iterations/dkLen/format 参数化 | G8 |
| FR-6 | WebCrypto 密钥生成与导入导出（PEM/DER/JWK），指纹展示 | G4/G5 |
| FR-7 | 证书解析字段齐全、过期高亮、非法输入报错 | G5 |
| FR-8 | JWT RS256/ES256 验签，过期提示沿用 | G6 |
| FR-9 | codec-lab 流水线增删排序 + 中间结果预览 | G7 |
| FR-10 | 全部新核心代码有单测（GCM 用 NIST 向量；codec 往返；ASN.1 样例）；前端 jsdom 测试覆盖 pipeline/subtle 映射 | — |

---

## 5. 测试点

### 5.1 核心单测（GoogleTest）

- `codec_v2_test`：每 method 编解码往返（含中文/空串/边界字节 0x00）；base64url 三形态对照 RFC 4648 向量；base85 对照 Python base64.a85encode 样例；unicode 代理对（😀 = \ud83d\ude00）
- `aes_gcm_test`：NIST GCM 规定向量（AES-128/256，含 AAD 与失败篡改用例）；与 OpenSSL `enc` 对拍 CBC/ECB/CTR/GCM 固定向量
- `keyinfo_test`：PKCS#1/PKCS#8/SPKI PEM 样例解析、指纹对拍 `openssl pkey -pubin -outform DER | sha256sum`；证书样例字段断言（可用 openssl 生成测试证书入 fixtures）
- `kdf_test`：PBKDF2-HMAC-SHA256 RFC 7914/官方向量；hash 模块 hmac/crc32/sha224/384 断言

### 5.2 前端单测（Vitest）

- `pipeline.test.ts`：步骤增删排序、请求组装、中间结果串联
- `subtle.test.ts`：算法参数映射表（如 RSA-OAEP hash 选 sha256）、PEM 解析函数（jsdom 无 subtle 时 mock）
- `jwt.host.test.ts`：RS256 样例 token + 已知公钥验签（node 侧用 node:crypto 生成 fixture，jsdom mock）

### 5.3 手测

- 与在线工具/CyberChef 对拍 base64url/base85/html 实体
- OpenSSL/CryptoJS 加密数据在 UI 解开（CBC/CTR/GCM/信封）
- 生成密钥→导出 PEM→重新导入→指纹一致；证书解析（可用 python cryptography 生成样例）
- codec-lab 三步流水线实操

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | 核心 ctest 全绿（含 NIST GCM 向量、RFC PBKDF2 向量、codec 往返） | G1/G2/G3/G8 |
| AC-2 | `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨，新工作台 chunk ≤1MB） | 全部 |
| AC-3 | OpenSSL 加密样例在 UI 可解开；UI 加密样例可被 OpenSSL 解开（CBC/CTR/GCM/信封） | G3 |
| AC-4 | 密钥生成→导出→导入→指纹一致；证书解析字段与 openssl x509 -text 对拍一致 | G5 |
| AC-5 | JWT RS256/ES256 样例验签通过/篡改拒绝 | G6 |
| AC-6 | codec-lab 流水线三步实操可用；security 工作台全部功能手测过 | G7 |
| AC-7 | 文档同步：README、plan/01 §9 DEV-8 行、修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| GHASH 实现正确性 | NIST 全向量 + OpenSSL 对拍；实现限制在 120 行内便于审阅 |
| WebCrypto 端差异（Ed25519/老 WebView） | 能力探针 + 不可用提示；Ed25519 失败不影响 RSA/ECDSA 主路径 |
| ASN.1/X.509 解析复杂度 | 只解析常用字段（不做全量 OID 表）；OID 查表覆盖常用算法/曲线；未知 OID 原样展示 |
| jsdom 无 WebCrypto | subtle.ts 依赖注入（node:crypto 注入真实实现测试；浏览器运行时用全局） |
| codec method 数量膨胀 params schema | method 用扁平 options；格式选项仅对该 method 出现时显示（dependsOn 不支持 OR → 前端 lab 内自行控制显隐，不经 manifest） |

---

## 8. 已确认事项（2026-12-17，按建议口径）

| # | 事项 | 拍板结果 |
|---|---|---|
| 1 | codec 扩展方式 | 扩展现有 `devtools.codec`（method 增量 + 新选项参数），不拆新模块 id——codec 是单入口多方法形态，与 devtools.json 一致 |
| 2 | PEM/DER/X.509 解析位置 | **核心**（`support/asn1.cpp` + `security.key.info` 模块）：离线单测好写、OpenSSL 对拍方便、wasm 增量小（纯解析无密码学）；前端只做展示与 JWK 转换 |
| 3 | AES-192 支持 | 支持（核心补 192 轮钥扩展变体，约 40 行 + 向量）；若实测 tiny-AES 改造成本超预期则降级为「明确报错不支持 192」并记入偏离记录 |
| 4 | security 工作台命名 | `security-lab`（与 codec-lab/json-lab 命名族一致）；manifest `ui.workspace` 挂到 `security.aes` 与 `devtools.jwt` |
| 5 | GCM 输出格式默认值 | 分离字段（nonce/ciphertext/tag 各自 base64），`combined:true` 可选单串；界面复制按钮两种都给 |
| 6 | hash 输出格式参数 | `format: hex|base64` + `uppercase: bool`，默认 hex 小写（现状兼容） |
| 7 | worker 复用方式 | 把 json-lab 的 worker 抽到 `src/workers/box.worker.ts` 公共模块，json-lab/codec-lab 共用（阈值同为 2MB） |
| 8 | 编码流水线上限 | 步数上限 10；单步输入超 2MB 提示转 worker（与 G7 一致） |
| 9 | `codec-lab` 挂载模块 | `devtools.codec`（ui.workspace）+ `devtools.hash` 保持表单卡片（单步功能简单，不值得工作台化；MD5 红字在表单提示行实现） |

---

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 plan/01 v2 §4.2/§9 DEV-8 起草；代码实况核对自 2026-12-17 工作区（codec 5 方法、hash 4 算法无 HMAC/CRC32 暴露、AES 仅 128/256 CBC/CTR、JWT 仅 HS256、CertRenderer 已就位） |
| 2026-12-17 | §8 九项确认，状态 → approved | 用户「继续」按建议口径拍板；进入 plan 与实施 |
| 2026-12-17 | 状态 → implemented | C1–C6 + F1–F4 全部落地：codec 六方法扩展、hash 模块面（algo/key/format/uppercase/MD5 warning）、AES GCM/ECB/192/padding/aad/combined（自写 GHASH，NIST + OpenSSL/python cryptography 向量对拍）、新模块 security.kdf 与 security.key.info（新增 `support/asn1`）、codec-lab 流水线、security-lab 五区、公共 worker。验证：ctest 136/136；npm test 67/67；build 门禁入口 209KB ≤ 300KB、wasm 1.1MB ≤ 2MB。冒烟：codec-lab 三步流水线、GCM 加解密回环（与 python cryptography 逐字节一致）+ 篡改拒绝、证书解析（指纹与 openssl x509 一致）、JWT RS256 宿主验签 + 篡改拒绝。AC-1..7 全部达成。🟢 偏离：codec `ascii`/`unicode list` 响应用预格式化文本而非 plan §4 的 `{"type":"table"}`（前端渲染器为静态类型）；其余无偏离 |
