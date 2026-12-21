# 百宝箱 · DEV-29 可访问性自动化与文档实况对齐 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-21 同日）｜阶段：V4-F 收尾回访｜预估：0.5 天
> 上游：`quality/a11y-audit.md` 建议项 2/3（DEV-27 登记）、`quality/kernel-matrix.md` e2e 口径、README「P1 剩余」过时项核实。
> 约束：零第三方 C++ 依赖；`@axe-core/playwright` 为唯一新增 npm 依赖（devDependency，axe-core MPL-2.0 文件级隔离，NOTICE 已登记）；入口 ≤300KB、主 wasm 零增量。

---

## 1. 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **axe-core 自动扫描接入 e2e**：`e2e/a11y.spec.ts` 三页扫描（首页/设置页/媒体工作台新壳），断言 critical=0，serious 输出供 `a11y-audit.md` 留档复核 | `npm run e2e` 全绿且无 serious 残留 |
| G2 | **屏幕阅读器播报**：`FileSlot` 增 `aria-live="polite"` + `role="status"` 播报「已添加 N 个文件」/拒绝原因（建议项 3 落地，sr-only 样式） | 代码走查 + axe 无新增违规 |
| G3 | **扫描发现项修复**：axe `label-content-name-mismatch`（serious）——`.drop` 的 `aria-label` 与可见文本不匹配，去除后由内容自然命名 | 复扫清零 |
| G4 | **README 实况对齐**：「P1 剩余」两条经核实已过时——格式互转随 DEV-7 落地（yaml-cpp/toml++/pugixml 已入库，`devtools.json.convert` 五格式含 CSV/QueryString）、二维码识别随 DEV-9 落地（BarcodeDetector + jsQR 兜底）；壳里程碑行改为实况（Tauri 壳工程与 `box_host_call` 桥 v2.1 起已就位，Capacitor 属后续） | 修正后与代码/文档一致 |

## 2. 验收标准（AC）

- [x] AC-1 vitest 全绿 **421/421** 不回退
- [x] AC-2 ctest 229/229 不回退；主 wasm 1,500,162 字节不变（纯前端轮）
- [x] AC-3 build 门禁全绿；入口 **298.1KB** / 300KB
- [x] AC-4 `npm run e2e` **8/8**（smoke 5 + a11y 3），三页 axe 扫描 critical=0 且 serious 清零
- [x] AC-5 a11y-audit / kernel-matrix / release-checklist 留档同步；NOTICE 登记 @axe-core/playwright

## 3. 实施记录

| 项 | 结果 |
|---|---|
| axe 接入 | `@axe-core/playwright` devDependency；`e2e/a11y.spec.ts` 3 条（critical=0 断言 + serious console 输出） |
| 播报 | FileSlot `announce` ref + sr-only live region |
| 修复 | `.drop` 去除 aria-label（内容命名）；修复 FileSlot 缺 `ref` 导入的编译错 |
| 文档 | README 实况修正（P1 剩余两条落地实况 + Tauri 壳就位）；a11y-audit 建议项 2/3 划线落地；kernel-matrix/release-checklist e2e 口径同步 |
| 验证 | vitest 421/421、ctest 229/229、e2e 8/8、入口 298.1KB、主 wasm 不变 |

## 4. 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | 视频信息 e2e 用例未加（无离线 MP4 夹具，录屏依赖 MediaRecorder 在 headless 下不稳） | 🟢 小 | accepted-as-is：probeVideoFile 为既有函数且队列信息卡在用；随 e2e 扩面 |

## 5. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-21 | 用户 | approved（draft → approved） | 「按照你的建议继续」＝落地 DEV-27 登记的 a11y 建议项与文档实况对齐 |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-21 | 初始起草（draft），同轮评审通过并实施 | AI 起草/实施 |
