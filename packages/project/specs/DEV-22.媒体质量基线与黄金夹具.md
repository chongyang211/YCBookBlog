# 百宝箱 · DEV-22 媒体质量基线与黄金夹具 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-20 同日）｜阶段：V4-B（plan/05 Phase 0，与 DEV-23 并行）｜预估：2–3 天
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§4.5 商业化质量标准体系 / §5 决策 5（先基准后迁移、基线不设硬门槛）/ §8 DEV-22 行。
> 性质：测试基建 + 度量基建，**不改变任何工具行为**；核心新增一个测试文件（A 档解析零改动）。
> 约束：不改 C ABI；主 wasm ≤2MB（本轮不动 wasm 产物）；入口 JS ≤300KB（基准页懒加载且 DEV-only）；零新 npm 依赖；本地优先红线不变。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **黄金夹具库**：`fixtures/media/` 确定性小样本（正/负向）+ `manifest.json` 期望字段 + 一键再生成脚本 | 脚本重跑输出字节级一致；manifest 与文件一一对应 |
| G2 | **ctest 夹具回归**：C++ 逐夹具跑 `media.image.inspect`，断言 manifest 期望字段；负向夹具 ok=false | 新测试文件全绿，ctest 总数增长 |
| G3 | **vitest 夹具回归**：夹具存在性/magic 一致性；TS 引擎黄金字节快照（WAV） | 新测试文件全绿 |
| G4 | **MediaErrorCode 清单初稿**：12 码 + 「码-中文文案-建议-可重试」映射 + 工厂函数 | `media/core/errors.ts` + 单测（本轮仅建模块，不强制全路径接入——接入在 DEV-27 收敛） |
| G5 | **Node 纯函数基准**：可重复运行的基准脚本，输出 JSON 基线留档 | `npm run bench:media` 产出稳定可对比的 JSON |
| G6 | **浏览器基准页探针**：DEV-only 懒加载页面，跑纯函数 + canvas 编解码探针 | dev 可访问 `/dev/bench`；生产入口体积零增量 |
| G7 | **质量报告模板与阈值草案**：8 维模型→本轮可自动化子集的映射、基线 JSON schema、阈值草案（标注待 DEV-25 回填） | `quality/README.md` 入库 |

### 1.2 非目标

- 输出质量断言（PSNR/SSIM）实测定阈值——须 DEV-25/26 基准后回填，本轮只留模板与草案；
- Playwright e2e（DEV-27）；错误码全路径接入（DEV-27）；「视频信息/音频信息」工具（DEV-26/27）；
- 任何工具行为、C++ A 档实现、wasm 产物改动；真机内核矩阵留档（DEV-27）。

---

## 2. 现状与差距

| 现状 | 证据 | DEV-22 动作 |
|---|---|---|
| 夹具全部内联在测试代码里手工构造，跨语言不可复用 | `media_inspect_test.cpp` 362 行手搓二进制；vitest 用合成对象 | 共享 `fixtures/media/` + manifest |
| 「没测过」而非「没功能」：无基线、无阈值、无报告 | plan/05 §2.4 | 夹具回归 + 基准脚本 + 报告模板 |
| 失败路径文案分散在各工作台，无统一错误码 | 各 Tab 自拼中文报错 | `errors.ts` 12 码初稿 |
| 性能只有零散印象，无数据 | plan/04 G1–G10 未实测 | Node 基准 + 浏览器探针 |

---

## 3. 总体设计

### 3.1 目录结构（★ 新增）

```text
packages/project/
├─ fixtures/media/                  # ★ 共享夹具（入库；生成脚本一键重建）
│  ├─ manifest.json                 #   期望字段清单（C++ 与 vitest 共同消费）
│  ├─ png-8x8-rgba.png / png-4x2-gray.png / png-truncated.png
│  ├─ jpeg-16x16.jpg / jpeg-truncated.jpg
│  ├─ gif-2x2.gif / gif-anim-3f.gif
│  ├─ bmp-3x2-24.bmp / bmp-topdown.bmp
│  ├─ webp-vp8l.webp / webp-vp8x.webp
│  ├─ avif-8x4.avif / tiff-minimal.tiff / garbage.bin
├─ quality/                         # ★ 质量基建文档与基线
│  ├─ README.md                     #   报告模板 + 阈值草案 + JSON schema
│  └─ baseline-node.json            #   Node 基准结果（脚本产出、入库留档）
frontend/apps/web/
├─ scripts/gen-media-fixtures.mjs   # ★ 夹具生成脚本（node 直跑，零依赖）
├─ scripts/bench-media.ts           # ★ Node 纯函数基准（vite-node 运行）
├─ src/media/core/errors.ts         # ★ MediaErrorCode 12 码 + 映射 + 工厂
├─ src/dev/MediaBench.vue           # ★ 浏览器基准页（DEV-only 懒加载）
└─ tests/unit/media-fixtures.test.ts # ★ vitest 夹具/黄金字节/错误码用例
core/tests/media_fixtures_test.cpp  # ★ ctest 夹具回归（+CMakeLists 注册）
```

### 3.2 夹具口径

- **全部头部级手工构造**（`media.image.inspect` 只做头部解析，不解码像素），脚本零第三方依赖：PNG 用 `node:zlib` 组最小编码；GIF 手写块结构（LZW 数据用合法占位流）；WebP VP8L/VP8X 头部按位拼装；AVIF 用 ftyp+ispe 盒；BMP/TIFF 平凡。
- **负向夹具**：合法头部后截断（png-truncated / jpeg-truncated）与纯垃圾（garbage.bin）——断言 ok=false 且中文报错。
- **确定性**：脚本无随机源、无时间戳注入文件内容；重跑字节级一致（`manifest.json` 记录每文件 sha256，脚本自校验）。
- **不追求真实可解码**：真实解码路径的浏览器级夹具随 DEV-27 e2e 另行补充（可由工坊导出产物再固化）。

### 3.3 MediaErrorCode 口径（plan/05 §4.5 枚举）

12 码：`INPUT_TOO_LARGE / UNSUPPORTED_FORMAT / DECODE_FAILED / ENCODE_FAILED / NO_AUDIO_TRACK / NO_VIDEO_TRACK / NEEDS_REENCODE / PARAM_INVALID / OUT_OF_MEMORY / CANCELLED / WORKER_FAILED / INTERNAL`。每码三件套：默认中文文案、可行动建议、是否可重试。`createMediaError(code, detail?)` 返回 `{code, message, advice, retryable, detail}`；未知 code 回落 INTERNAL。

### 3.4 基准口径

- Node 基准只测**纯函数**（无 DOM/解码依赖）：`resampleLinear`、`computePeaks`、`encodeWavBytes`（16/24-bit）、单遍像素循环（灰度化参考实现）、`normCropRect`、`gifEstimateBytes`、`bitrateForTargetSize`。每组：预热 + N 轮取均值与 ops/s；结果写 `quality/baseline-node.json`（含 node 版本、时间戳、机器口径字段）。
- 浏览器探针页：同组纯函数 + `createImageBitmap` 解码 / canvas 编码 PNG·JPEG·WebP 耗时（仅浏览器可测）；结果页内展示并可复制 JSON；**DEV-only**（`import.meta.env.DEV` 守卫注册路由，懒加载 chunk）。
- 基准不设硬门禁（决策 5）：回归对比靠报告留档人工审阅。

---

## 4. 功能需求（FR）

| # | 需求 | 验收 |
|---|---|---|
| FR-1 | `gen-media-fixtures.mjs` 确定性生成全部夹具 + manifest（含 sha256） | 重跑 diff 为空 |
| FR-2 | ctest 夹具回归：读 manifest 逐项断言 inspect 字段；负向 ok=false | 全绿 |
| FR-3 | vitest：夹具 magic 与 manifest 一致；`encodeWavBytes` 黄金字节；errors 映射 | 全绿 |
| FR-4 | `errors.ts` 12 码三件套 + 工厂 + 未知码回落 | 单测 |
| FR-5 | `bench-media.ts` 输出 JSON 基线；`npm run bench:media` 可重复运行 | 脚本 exit 0 + JSON 入库 |
| FR-6 | `/dev/bench` 页 DEV-only 懒加载；生产构建入口零增量 | build 门禁对比 |

## 5. 测试点

1. 夹具：每正向夹具 format/mime/width/height/bit_depth/has_alpha/animated/frames 与 manifest 一致；负向 ok=false；garbage 中文报错；
2. manifest sha256 与实际文件一致（vitest 侧复验，防夹具被手改漂移）；
3. `encodeWavBytes`：16-bit 与 24-bit 对固定 PCM 的黄金 hex 快照（长度 + 头字段 + 末 8 字节）；
4. errors：每码映射存在、retryable 布尔、未知码回落 INTERNAL、detail 透传；
5. 既有套件零回退。

## 6. 验收标准（AC）

- [x] AC-1 ctest 全绿 **229/229**（227 + 新增 media_fixtures 2 例：manifest 回归 + dump 基线）
- [x] AC-2 vitest 全绿 **355/355**（349 + 新增 media-fixtures 6 例）
- [x] AC-3 vue-tsc + build 门禁全绿；入口 **297.2KB** 与 DEV-21 后持平（MediaBench 经 `import.meta.env.DEV` 守卫完全剔除出生产构建，dist 无该 chunk）
- [x] AC-4 `npm run gen:fixtures` 重跑 sha256 diff 为空（实测）；`npm run bench:media` exit 0 且 `quality/baseline-node.json` 入库

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| 手工构造夹具字节错误导致解析偏差 | 以 `media.image.inspect` 实际输出回填 manifest 期望值（先跑通再固化），不做臆造 |
| GIF LZW 占位流不合规范 | 仅头部/块结构对 inspect 生效即可（本夹具口径 §3.2 已声明），真实解码夹具留 DEV-27 |
| 基准波动 | 固定轮数 + 预热 + 均值；报告标注机器口径；不设硬门禁 |
| dev 路由污染生产包 | `import.meta.env.DEV` 守卫 + defineAsyncComponent 懒加载 + build 后对比入口体积 |

## 8. 拍板结论与实施记录

### 8.1 拍板（2026-12-20，plan/05 §10 Q1–Q8 建议口径，含 Q3「先基准后迁移」）

见 plan/05 §10。本 spec 落地其中的度量基建部分；阈值全部标注「待基准回填」。

### 8.2 实施记录（2026-12-20）

| 项 | 结果 |
|---|---|
| 夹具 | `fixtures/media/` 14 文件 + manifest（每文件 bytes/sha256，正向含 expect 期望字段、负向 negative:true）；生成脚本 `gen-media-fixtures.mjs` 零依赖、重跑 sha256 一致 |
| expect 回填方式 | 按本 spec §7 对策：先以 dump 用例跑出 `media.image.inspect` 实际输出再回填，未做臆造 |
| 夹具修正记录 | ①GIF GCT 大小位须与实际字节数一致（N=0→6 字节）；②GIF 占位 LZW 子块「声明长度=实际长度」，否则块走查失步丢帧；③AVIF 的 ispe 扫描要求 ispe 起点后仍有 20 字节（尾部补 free 盒）；④截断 PNG 须截进 IHDR 内（仅截 IDAT 仍可解析） |
| ctest | 新增 `core/tests/media_fixtures_test.cpp`（manifest 驱动逐项断言 + dump 基线用例）；CMakeLists 注册测试源与 `BOX_MEDIA_FIXTURE_DIR` 编译宏；**229/229** |
| vitest | 新增 `tests/unit/media-fixtures.test.ts` 6 例：manifest sha256 复验 / magic×format / `encodeWavBytes` 16·24-bit 黄金字节 / 错误码映射与回落；**355/355** |
| errors.ts | `media/core/errors.ts`：12 码三件套 + `createMediaError`（未知码回落 INTERNAL）；本轮仅建模块，全路径接入留 DEV-27 |
| 基准 | `scripts/bench-media.ts`（`npm run bench:media`，vite-node）→ `quality/baseline-node.json`；样例：resampleLinear 60s 立体声 2.19ms、computePeaks 5.75ms、WAV 封装 47.6ms、1080p 灰度单遍 3.75ms |
| 浏览器探针 | `src/dev/MediaBench.vue` + `#/dev/bench`（DEV-only 懒加载路由，`import.meta.env.DEV` 守卫）；含 createImageBitmap 解码与 PNG/JPEG/WebP 编码探针；真机留冒烟 |
| 质量报告 | `quality/README.md`：报告模板 + 阈值草案表（全部标注待 DEV-25/26 回填） |
| package.json | 增 `gen:fixtures` / `bench:media` 两个脚本；零新依赖 |

### 8.3 偏离记录

（无则填「无」。）

---

## 9. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-20 | 用户 | approved（draft → approved） | 「继续」＝按 plan/05 §9 Q1–Q8 建议口径拍板（本 spec 对应 Q3/Q5 口径） |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-20 | 初始起草（draft），同轮评审通过并实施 | AI 起草/实施 |
