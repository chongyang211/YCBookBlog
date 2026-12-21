# 百宝箱 · DEV-27 商业化发布门禁 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-21 同日）｜阶段：V4-F（plan/05 Phase 3）｜预估：2–3 天
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§4.5 8 维质量模型 / §5 决策 5 / §6 维度表 6·8（§297/§299 行）/ §8 DEV-27 行（依赖 DEV-22 ✅ DEV-24 ✅）/ §9 Q6 拍板。
> 约束：不改主 wasm C ABI；零第三方 C++ 依赖；`@playwright/test` 为本轮唯一新增 npm 依赖（devDependency，Q6 已拍板；浏览器走系统 Chrome `channel:'chrome'`，不下载 Playwright 自带二进制）；NOTICE 同步登记；入口 297.3KB / 主 wasm 1,500,162 字节不得回退。

---

## 1. 目标与非目标

### 1.1 目标（本轮实施范围）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **MediaErrorCode 全路径落地**：`errors.ts` 增 `toMediaError(e)` 归一器（MediaError 直通 / Error message 关键词映射 / 兜底 INTERNAL）；媒体三族引擎 ops 失败语义对齐 12 码；媒体 Tab catch 统一经归一器展示「文案+建议（+可重试提示）」 | 全部媒体 Tab 错误路径经统一码；vitest 单测覆盖归一器 |
| G2 | **内核矩阵留档**：`quality/kernel-matrix.md`——Chromium/Safari/Firefox/WebView 逐能力项（Canvas 编解码、OffscreenCanvas、WebCodecs、BarcodeDetector、AudioContext、wasm SIMD、File System Access）标「支持/降级/禁用」+ 禁用项替代说明；Chromium 项由本轮 e2e 佐证，无环境项标「待实测」 | 留档成文，逐项有口径来源 |
| G3 | **Playwright(Chromium) 最小 e2e**：`e2e/` 目录 + `playwright.config.ts`（`channel:'chrome'`，baseURL 指向 `vite preview`）；最小冒烟 4 条：首页加载、媒体工作台进入、图片压缩处理夹具出结果、设置页关于/许可可见 | `npm run e2e` 本机通过；不进入 vitest/ctest 门禁 |
| G4 | **可访问性审计回归**：静态审计清单（键盘可达/焦点可见/aria 命名/对比度）覆盖媒体新壳关键流程，修复发现的增量并留档结果 | 审计结果入 `quality/kernel-matrix.md` 同目录 `a11y-audit.md` |
| G5 | **开源许可/关于呈现**：设置页「关于」节补「开源许可」列表（与 `frontend/NOTICE.md` 条目同步：依赖/许可/用途）；无遥测声明已具，校验留存 | 界面可见且与 NOTICE 一致；e2e 断言覆盖 |
| G6 | **发布检查清单与质量报告定稿**：`quality/README.md` 阈值表回填 DEV-25/26 实测；新增 `quality/release-checklist.md` 发布前逐项清单（门禁四项/矩阵/审计/许可/版本变更记录） | 清单成文且首行可勾选执行 |

### 1.2 非目标

- Safari/Firefox/Android WebView 真机实测（矩阵中标「待实测」，需用户配合设备时另行安排）；
- e2e 扩展到 Safari/Firefox 内核或视觉回归（Q6 口径=Chromium 最小 e2e）；
- 性能阈值升格为硬门禁（plan/05 决策 5：基线留档人工审阅，不设硬门禁）；
- DEV-26 顺延项（确定性缩放/指纹/ID3 写回/嗅探/信息工具）与调用面 L1 切换（随后续扩面）。

---

## 2. 总体设计

### 2.1 改动面

```text
frontend/apps/web/
├─ package.json / package-lock.json   # ✎ +@playwright/test 1.66.1（devDependencies）
├─ playwright.config.ts               # ★ channel:'chrome' + vite preview webServer
├─ e2e/smoke.spec.ts                  # ★ 最小冒烟 4 条
├─ src/media/core/errors.ts           # ✎ +toMediaError 归一器
├─ src/workspaces/{audio,image,video}-studio/tabs/*.vue   # ✎ catch 归一 + 错误展示含建议
└─ src/views/SettingsView.vue         # ✎ 关于节补开源许可列表
quality/
├─ kernel-matrix.md                   # ★ 内核矩阵留档
├─ a11y-audit.md                      # ★ 可访问性审计留档
└─ release-checklist.md               # ★ 发布检查清单
quality/README.md                     # ✎ 阈值回填 DEV-25/26 实测
frontend/NOTICE.md                    # ✎ +@playwright/test 登记（devDependency）
packages/project/specs/DEV-27.*.md    # ★ 本 spec
plan/05 §8/§11、README.md             # ✎ 同步
```

### 2.2 错误归一口径

- `toMediaError(e)`：入参已是 `MediaError` 形态则直通；否则按 `Error.message` 关键词映射（decode/codec 失败→DECODE_FAILED、encode→ENCODE_FAILED、大小/limit→INPUT_TOO_LARGE、格式→UNSUPPORTED_FORMAT、内存/alloc→OUT_OF_MEMORY、取消/abort→CANCELLED、worker→WORKER_FAILED），兜底 `INTERNAL` 并保留原 message 进 `detail`。
- Tab 展示层：`message` 为主文案，`advice` 次行展示；`retryable` 项提示可重试（复用 DEV-24 队列逐项重试接线）。
- 存量 `new Error('...')` 的引擎文案本轮**不批量重写**（最小改动）：归一器按关键词映射承接，逐步换码随调用面 L1 切移一并做。

### 2.3 e2e 口径

- `webServer`：`vite preview`（构建产物，贴近真实分发形态）；`channel:'chrome'` 用系统 Chrome，规避 ~120MB 浏览器二进制下载与离线环境限制。
- 断言保持最小：可达、可进入、可出结果、许可可见；不做像素级/性能断言（属基准页职责）。

## 3. 验收标准（AC）

- [x] AC-1 vitest 全绿 **403/403**（383 + media-errors 归一器 20 例）
- [x] AC-2 ctest **229/229** 不回退；主 wasm 1,500,162 字节不变（本轮零 C++ 改动）
- [x] AC-3 build 门禁全绿；入口 **297.8KB** / 300KB（归一器进主包 +0.5KB，仍低于硬门禁）
- [x] AC-4 `npm run e2e` 4 条冒烟本机 Chrome 通过（含 hash 路由与 `/t/media.image.studio?wb=1` 口径）
- [x] AC-5 内核矩阵/审计/发布清单三份留档成文；设置页许可呈现与 NOTICE 一致（e2e 第 4 条断言）
- [x] AC-6 quality/README.md 阈值表回填（对齐类定稿、浏览器侧留草案口径）

## 4. 风险与对策

| 风险 | 对策 |
|---|---|
| 系统 Chrome 缺失/版本不兼容 e2e | 探测已确认本机 Chrome 存在；config 用 `channel:'chrome'` 并在 README 写明替代（`npx playwright install chromium` 需网络） |
| 关键词映射误判（错误语义漂移） | 映射表集中单测覆盖；兜底 INTERNAL 不吞原 message（进 detail） |
| Tab 数量多、逐个改动引入回归 | 只改 catch 与展示两处，不动业务逻辑；vitest 全量回归把关 |
| 矩阵留档未经真机即过期 | 无环境项显式标「待实测」并写复核触发条件（发布前重跑） |

## 5. 拍板结论与实施记录

### 5.1 拍板（2026-12-21，plan/05 §297/§299 与 Q6 建议口径）

用户「按照你的建议继续」= 按 plan 建议口径拍板：①e2e 走 Playwright + 系统 Chrome；②矩阵/审计以留档为准，真机实测待环境；③错误码走归一器承接存量文案，引擎文案批量重写不做；④许可呈现落设置页。

### 5.2 实施记录

| 项 | 结果 |
|---|---|
| G1 错误归一 | `errors.ts` +`toMediaError`/`formatMediaError`（12 条关键词映射，特异→宽泛）；批量脚本归一 26 文件 46 处 catch（三族 tabs + VideoStudio + ResultList/PresetBar；非媒体工具 ApiClient/JsonLab/QrStudio/SecurityLab 不在范围）；media-errors.test.ts 20 例 |
| G3 e2e | `@playwright/test 1.66.1` devDependency；`channel:'chrome'` 系统 Chrome（免下载浏览器二进制）；webServer=vite preview（需先 build）；`e2e/smoke.spec.ts` 4 条全过（3.5s，复用 preview） |
| G4 审计 | `quality/a11y-audit.md`：达标 7 项 + 增量修复 2 项（MediaWorkbench aria-label、FileSlot 键盘触发）+ 建议 4 项登记 |
| G5 许可呈现 | 设置页「关于」节补「开源许可」列表（NOTICE 为单一事实来源）；NOTICE 登记 @playwright/test |
| G2/G6 留档 | `quality/kernel-matrix.md`（Chromium e2e 佐证 + 四替代说明 + 待实测清单）、`quality/release-checklist.md`（6 节清单 + 首次签核记录）；quality/README.md 阈值表定稿（对齐类实测、浏览器侧留草案） |
| 验证 | vitest 403/403、ctest 229/229、build 全绿入口 297.8KB、e2e 4/4、主 wasm 1,500,162 不变 |

### 5.3 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | 入口 297.3KB → 297.8KB（归一器进主包） | 🟢 小 | accepted-as-is：仍低于 300KB 硬门禁；后续如需回收可把 errors.ts 归一部分移入懒加载 |
| 2 | 应用为 hash 路由，e2e URL 需 `/#/t/...` 形态 | 🟢 小 | accepted-as-is：spec §2.3 与冒烟用例已按实测口径落定 |
| 3 | Safari/Firefox/WebView 真机实测未做 | 🟡 中 | spec-updated：矩阵标「待实测」+ 复核触发条件，见 kernel-matrix.md；需用户配合设备时另行安排 |
| 4 | 浏览器侧输出质量阈值（PSNR/体积偏差等）仍留草案 | 🟡 中 | spec-updated：实测依赖浏览器基准留档，继续按决策 5「留档人工审阅」执行 |

## 6. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-21 | 用户 | approved（draft → approved） | 「按照你的建议继续」＝按 plan/05 §297/§299/Q6 建议口径拍板（本 §5.1 四条） |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-21 | 初始起草（draft），同轮评审通过（e2e/矩阵/错误归一/许可呈现口径） | AI 起草 |
| 2026-12-21 | 实施完成转 implemented：错误归一 26 文件 46 处、e2e 4/4、三份留档、许可呈现、阈值定稿；偏离 4 条登记 | AI 实施 |
