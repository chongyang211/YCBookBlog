# 百宝箱 · DEV-30 常见加解密算法补全 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-22 同日；用户「继续」＝按 `plan/06` 建议口径 Q1=A、Q2=A）｜阶段：方案落地｜预估：3–4 天
> 上游：`plan/06.安全与隐私设计方案.md` v3（approved）、`plan/01.开发工具设计方案.md` §11 第 7 项（已同步为「并入对称面板并标注不安全」）。
> 约束：不改主 wasm C ABI；manifest 只增模块 id 不改既有默认值（`security.aes`、`devtools.hash` 默认行为不变）；主 wasm ≤2MB 硬门禁（基线 1,500,162 字节）；零第三方依赖（算法核心自研）；不 commit。

---

## 1. 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **算法覆盖**：摘要补 SM3；对称补 DES、3DES、RC4、SM4 | 全部有标准向量测试 |
| G2 | **一个入口**：安全工作台对称面板算法下拉 AES / DES / 3DES / RC4 / SM4；哈希工具算法下拉增 SM3 | 前端可切换并正确路由到模块 |
| G3 | **安全提示**：DES、3DES、RC4 界面与模块结果均标注「不安全，仅用于兼容历史数据」，不隐藏、不限制 | 模块响应带 `warning` |
| G4 | **可验证**：标准向量 + 与 CryptoJS / OpenSSL / Node `crypto` 对拍 | ctest 新增用例全绿 |

## 2. 范围

- 做：SM3、DES、3DES、RC4、SM4 的核心实现、两个新模块、工作台接入、文档同步。
- 不做（用户 2026-12-21 收窄）：SM2、SHA-3/BLAKE、ChaCha20、KDF 扩展、口令/隐私/文件加密工具、Rabbit/XXTEA/Blowfish。

## 3. 功能需求

| # | 需求 | 说明 |
|---|---|---|
| FR-1 | SM3 摘要 | `box::hash::sm3` / `sm3_hex`；`devtools.hash` 的 `algo` 增 `sm3`（默认值仍为 `sha256`），支持 `format` hex/base64 与 `uppercase` |
| FR-2 | DES / 3DES 分组原语 | `box::crypto::des_raw`：ECB / CBC，块长 8。DES 密钥 8 字节；3DES 密钥 24 字节（K1,K2,K3）或 16 字节（按 K1,K2,K1 展开，等价 `des-ede`） |
| FR-3 | RC4 流原语 | `box::crypto::rc4_raw`：密钥 1–256 字节（见偏离 1），无 IV、无填充，加解密同函数 |
| FR-4 | SM4 分组原语 | `box::crypto::sm4_raw`：ECB / CBC，块长 16，密钥 16 字节，IV 16 字节 |
| FR-5 | 口令信封 | `box::crypto::legacy_envelope`：`"Salted__" + 8 字节盐 + 密文`，EVP_BytesToKey(MD5) 派生。DES 派生 8 字节密钥 + 8 字节 IV；3DES 派生 24 + 8；RC4 派生 32 字节密钥、无 IV（与 CryptoJS 默认值一致）；SM4 派生 16 + 16（与 `openssl enc -sm4-cbc -md md5` 一致） |
| FR-6 | 模块 `security.legacy`（与 `security.sm` 同在 `core/src/modules/security/legacy.cpp`） | `algo`=des/3des/rc4；`format`=cryptojs/raw；`op`、`mode`、`padding`、`text`、`key`、`iv`、`salt` 语义同 `security.aes` |
| FR-7 | 模块 `security.sm` | SM4；`format`=raw（默认，hex 密钥与 IV）/ openssl（口令信封）；其余参数同上 |
| FR-8 | 密钥长度校验 | raw 格式按算法校验密钥与 IV 长度，不符时返回中文 `error`，不截断、不补零 |
| FR-9 | 工作台接入 | 对称面板算法下拉；按算法显示/隐藏 位数、模式、填充、combined、tag、AAD、IV、盐；淘汰算法显示不安全标注 |

### 模块参数定稿

| 参数 | `security.legacy` | `security.sm` |
|---|---|---|
| `text` | 必填；cryptojs 加密=明文、解密=base64 信封；raw 加密=明文、解密=hex 密文 | 同左（openssl 对应 cryptojs） |
| `key` | 必填；信封格式=口令；raw=hex 密钥 | 同左 |
| `op` | `encrypt` / `decrypt`，默认 `encrypt` | 同左 |
| `algo` | `des` / `3des` / `rc4`，默认 `des` | 无 |
| `format` | `cryptojs` / `raw`，默认 `cryptojs` | `raw` / `openssl`，默认 `raw` |
| `mode` | `cbc` / `ecb`，默认 `cbc`；RC4 忽略 | `cbc` / `ecb`，默认 `cbc` |
| `padding` | `pkcs7` / `none`，默认 `pkcs7`；RC4 忽略 | 同左 |
| `iv` | CBC 用：DES/3DES 16 个 hex 字符，留空取 `_box_entropy` | CBC 用：32 个 hex 字符 |
| `salt` | 信封加密用：16 个 hex 字符，留空取 `_box_entropy` | 同左 |

响应：`{ok, op, algo?, format, mode, padding, text, iv?, salt?, warning?, error?}`。

## 4. 验收标准

- [x] AC-1 **SM3 标准向量**（GB/T 32905-2016）：`abc` → `66c7f0f4…ba8e0`；64 字节 `abcd` 重复 → `debe9ff9…5732`；空串 → `1ab21d83…aa2b`（与 `openssl dgst -sm3` 一致）
- [x] AC-2 **SM4 标准向量**（GB/T 32907-2016）：单块 `0123456789abcdeffedcba9876543210` → `681edf34d206965e86b3e94f536e4246`；CBC 与 `openssl enc -sm4-cbc` 对拍一致
- [x] AC-3 **DES 向量**：经典向量（密钥 `133457799BBCDFF1`，明文 `0123456789ABCDEF` → `85E813540F0AB405`）；CBC 与 Node `crypto` / CryptoJS 对拍一致
- [x] AC-4 **3DES 向量**：24 字节与 16 字节密钥的 CBC 密文与 OpenSSL `des-ede3-cbc` / `des-ede-cbc` 一致；8 字节密钥结果等于单 DES
- [x] AC-5 **RC4 向量**：与 CryptoJS / Node `crypto` 原始密钥输出一致；密文长度等于明文长度
- [x] AC-6 **信封互通**：DES / 3DES / RC4 固定盐输出与 CryptoJS 逐字节一致，并能解开 CryptoJS 生成的随机盐样例；SM4 信封与 `openssl enc -sm4-cbc -md md5` 一致
- [x] AC-7 **错误处理**：密钥长度不符、IV 长度不符、非法 algo/format/mode、信封格式损坏、错误口令均返回 `ok:false` 与中文 `error`
- [x] AC-8 **`devtools.hash`**：`algo=sm3` 输出正确，hex 与 base64 两种格式均可用；既有算法结果不变
- [x] AC-9 **门禁**：ctest 全绿（基线 229 + 新增）、vitest 421/421、build 入口 ≤300KB、e2e 全绿（新增 6 条后 14/14）、主 wasm ≤2MB

## 5. 实施记录

| 项 | 结果 |
|---|---|
| 核心算法 | `support/hash.{hpp,cpp}` 增 `sm3` / `sm3_hex`；`support/crypto.{hpp,cpp}` 增 `des_raw`（DES/3DES 共用，8/16/24 字节密钥）、`rc4_raw`、`sm4_raw`、`legacy_envelope`（des/3des/rc4/sm4 四种口令信封）、`pad_pkcs7_n` / `unpad_pkcs7_n`（块长 8）。零第三方依赖 |
| 模块 | 新增 `core/src/modules/security/legacy.cpp`，注册 `security.legacy` 与 `security.sm`（`ui_json` = `{"hidden":true,"workspace":"security-lab"}`，安全分类卡片数保持 1）；`devtools.hash` 的 `algo` 增 `sm3`（默认值不变） |
| 前端 | `registry/workspaces-register.ts`：`security-lab` 改为 `defineAsyncComponent` 懒加载（与媒体工作台同款，偏离 2 的处置）；`SecurityLab.vue` 对称区增算法下拉（AES / DES / 3DES / RC4 / SM4），按算法显示模式、填充、位数、combined、IV；淘汰算法显示「不安全，仅用于兼容历史数据」标注，并展示模块返回的 `warning`；从 `security.legacy` / `security.sm` 直链进入时预选对应算法 |
| 测试 | 新增 `core/tests/legacy_sm_test.cpp`（27 例）：SM3/SM4/DES 标准向量、3DES/RC4/SM4 与 OpenSSL、Node `crypto`、CryptoJS 对拍、信封互通、错误处理、`box_invoke` 模块级用例 |
| 验证 | ctest **256/256**（基线 229 + 27）；vitest 421/421；build 门禁全绿，入口 **280.8KB** / 300KB（`SecurityLab` 懒加载后；懒加载前 299.8KB）；e2e **14/14**（原 8 条 + 本轮新增 6 条：安全工作台 DES / 3DES / RC4 解密冒烟、SM4 raw 加密、哈希工具 SM3 选项、安全工作台 axe 扫描；扫描结果无 critical / serious 违规）；主 wasm **1,539,449 字节**（基线 1,500,162，增量 39,287）；浏览器实测：对称区解开 CryptoJS 生成的 DES/3DES/RC4 样例、SM4 raw 加密与 OpenSSL 一致、AES 口令信封往返正常、哈希工具下拉含 `sm3` |
| 文档 | 本 spec、`plan/06`（§2 现状表 + 修订记录）、`plan/01`（修订记录）、`README.md`（进度、目录结构、spec 树）、`quality/release-checklist.md`（wasm 基线） |

## 6. 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | RC4 密钥下限由 5 字节改为 **1 字节**：经典向量（`Key` / `Plaintext`）使用 3 字节密钥，CryptoJS 也不设下限，5 字节下限会拒绝常见历史数据 | 🟢 小 | accepted-as-is：`rc4_raw`、模块校验、本 spec FR-3 同步为 1–256 字节；上限 256 字节不变 |
| 2 | 入口包 298.1KB → 299.8KB，距 300KB 门禁仅余 0.2KB：`SecurityLab` 位于入口分块，新增的算法下拉与提示文案计入入口 | 🟢 小 | spec-updated：沿用媒体工作台既有做法，`workspaces-register.ts` 把 `security-lab` 改为 `defineAsyncComponent` 懒加载，入口降至 **280.8KB**，`SecurityLab` 独立为约 19KB 分块（进入安全工作台时才加载） |

## 7. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-21 | 用户 | 范围收窄 | 「只需要常见的加解密算法（MD5、DES、3DES、RC、AES、SM 等），其他可以去掉」 |
| 2026-12-22 | 用户 | approved（draft → approved） | 「继续」＝按 plan/06 建议口径实施 |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-22 | 初始起草（draft），同轮评审通过 | AI 起草 |
| 2026-12-22 | 实施完成：状态改 `implemented`；FR-3 RC4 密钥下限 5 → 1 字节（偏离 1）；补实施记录与验证数据 | AI 实施 |
| 2026-12-22 | 偏离 2 处置落地：`SecurityLab` 改为懒加载，入口 299.8 → 280.8KB | AI 实施 |
| 2026-12-22 | 测试补全：`e2e/smoke.spec.ts` 增安全工作台 DES 解密冒烟与哈希工具 SM3 选项 2 条，`e2e/a11y.spec.ts` 增安全工作台 axe 扫描 1 条；随后补 3DES、RC4 解密冒烟与 SM4 raw 加密 3 条；e2e 8 → 14 | AI 实施 |
