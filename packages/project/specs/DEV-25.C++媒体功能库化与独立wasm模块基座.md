# 百宝箱 · DEV-25 C++ 媒体功能库化与独立 wasm 模块基座 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-20 同日；图片滤镜试点顺延 DEV-26，见 §8.3）｜阶段：V4-E（plan/05 Phase 2 第一步）｜预估：4–5 天
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§4.4 C++ 功能库与模块分层设计 / §5 决策 2·4（双层 + 先基准后迁移）/ §8 DEV-25 行（依赖 DEV-22 ✅）。
> 约束：不改主 wasm C ABI；主 wasm 体积零增量（实测 1,500,162 字节不变）；L1 单域 ≤1MB（门禁入脚本）；零第三方 C++ 依赖；零新 npm 依赖；L1 运行期懒加载不进入口。

---

## 1. 目标与非目标

### 1.1 目标（本轮实施范围）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **功能库分层**：`core/src/modules/media/{common,image,audio}` 三域目录落地；A 档 `image_inspect.cpp` 移入 image 域，主 wasm 注册与行为零变化 | ctest 229/229；主 wasm 重建体积不变 |
| G2 | **L1 基座（音频域试点）**：`audio_l1.cpp` 指针式 C 接口（resample/gain/fades，数值口径逐行镜像 `pcm.ts`）；`build-media-wasm.sh` STANDALONE_WASM 构建 + 单域 ≤1MB 门禁 | 产物 1,538 字节；导出面验证 |
| G3 | **TS 加载器**：`media/engine/l1/session.ts`（实例化 + TS 侧 bump allocator：1MB 基址高区、op 级 reset 无持久分配）+ `audio.ts` 类型化封装（负返回码 → MediaErrorCode） | 单测 |
| G4 | **Worker 托管与取消**：`worker.ts`（域内常驻会话）+ `client.ts`（单飞行 op；cancel = terminate + 重建，未决请求拒绝为 `CANCELLED`） | 代码走查 + 真机冒烟 |
| G5 | **数值对齐单测**：四种率变换 resample / gain 钳制 / fades 端点，C++ vs TS 逐样本一致（同为 IEEE double 中间运算，期望 diff=0） | 全部 diff=0 实测 |
| G6 | **工程门禁**：vitest / vue-tsc / build 全绿；主 wasm 脚本排除 `*_l1.cpp` | 同左 |

### 1.2 非目标

- 图片滤镜 L1 试点（顺延 DEV-26 扩面，见 §8.3）；
- 运行调用面切换（引擎 `resampleLinear` 等仍走 TS 路径；L1 切换随 DEV-26 扩面按基准逐个做）；
- SIMD / 线程化（plan/05 决策 2 明确不用）；SIMD-128 与 bulk-memory 由 emscripten 默认目标决定，未显式启用。

---

## 2. 总体设计

### 2.1 目录（★ 新增 / ✎ 修改）

```text
core/src/modules/media/
├─ common/media_l1.h        # ★ L1 接口约定（指针式 C 接口 / 纯函数 / 命名 box_media_<domain>_<op>）
├─ image/image_inspect.cpp  # ✎ 自 ./image_inspect.cpp 移入（主 wasm 注册不变）
└─ audio/audio_l1.cpp       # ★ L1 音频域：_version / _resample / _gain / _fades（extern "C"）
scripts/build-wasm.sh       # ✎ find 排除 *_l1.cpp（L1 不进主 wasm）
scripts/build-media-wasm.sh # ★ L1 构建脚本（STANDALONE_WASM + --no-entry + 单域 ≤1MB 门禁）
frontend/apps/web/
├─ public/wasm/l1/box_media_audio.wasm   # ★ 1,538 字节（构建产物，随仓库分发口径与主 wasm 一致）
├─ src/media/engine/l1/session.ts        # ★ 会话 + bump allocator（L1_MEMORY_BASE=1MB）
├─ src/media/engine/l1/audio.ts          # ★ resample/gain/fades 封装（负返回 → OUT_OF_MEMORY/PARAM_INVALID）
├─ src/media/engine/l1/worker.ts         # ★ Worker 入口（域内常驻会话）
└─ src/media/engine/l1/client.ts         # ★ 每域 Worker + 单飞行 + terminate 取消
tests/unit/media-l1.test.ts             # ★ 对齐单测 7 例
```

### 2.2 内存与生命周期口径

- **无 `__heap_base` 导出**（实测 standalone 导出面）：TS 加载器以 **1MB 高区基址**（高于静态数据 + 默认 64KB 栈）做 bump 分配，`memory.grow` 按页扩容；op 结束 `reset()` 归零——无持久分配、无 malloc、无泄漏面。
- **取消语义**：Worker terminate 即销毁 wasm 实例（计算随实例终止），客户端重建 Worker；未决请求以 `createMediaError('CANCELLED')` 拒绝，与 DEV-22 错误码口径接轨。
- **数据安全**：跨 `memory.grow` 的读出一律 `.slice()` 拷贝（buffer 脱离失效）；输入写入前 `slice()` 隔离调用方数据（gain/fades 原地语义改为返回新数组）。

### 2.3 数值对齐口径

C++ 实现逐行镜像 TS：resample 的 `outLen=max(1,round(len*dst/src))`、`step=src/dst`、端点钳制；gain 的 ±1 钳制；fades 的 `i/inN` 与尾样本归零。中间运算统一 double，两端逐样本 **diff=0**（实测四种率变换 + 钳制 + 端点全零）。

## 3. 验收标准（AC）

- [x] AC-1 vitest 全绿 **376/376**（369 + media-l1 7 例）
- [x] AC-2 ctest **229/229**（image_inspect 移路径后零回退）
- [x] AC-3 主 wasm 重建体积 **1,500,162 字节不变**（A 档零增量）；L1 audio **1,538 字节** ≤1MB 门禁
- [x] AC-4 vue-tsc + build 门禁全绿；入口 297.3KB 不变
- [x] AC-5 对齐单测四种率变换/钳制/端点 diff=0

## 4. 风险与对策

| 风险 | 对策 |
|---|---|
| standalone 导出面不稳定 | 导出面已在构建后实测锁定（memory + 4 函数 + 初始化符号）；测试直接消费产物 |
| 1MB 基址假设被小内存环境破坏 | 基址为常量 `L1_MEMORY_BASE`，必要时可在加载器内下调；当前桌面/移动内存充足 |
| `*_l1.cpp` 误入主 wasm | build-wasm.sh find 显式排除 + 主 wasm 体积对照（不变即证） |

## 5. 拍板结论与实施记录

### 5.1 拍板（2026-12-20，plan/05 §10 Q2/Q3 口径）

见 plan/05 §10。本 spec 落地「双层」的 L1 基座与音频试点；滤镜试点顺延。

### 5.2 实施记录

| 项 | 结果 |
|---|---|
| 分层 | media/{common,image,audio} 落地；image_inspect 移入 image/；CMake 路径更新 |
| L1 audio | resample/gain/fades 三 op + version=1；构建 1,538 字节 |
| 加载器 | session（bump allocator）/ audio 封装 / worker / client（terminate 取消 → CANCELLED） |
| 测试 | media-l1.test.ts 7 例：version、四率变换 diff=0、同率短路与极短输入、gain 钳制、fades 端点、容量不足负返回、游标复用 |
| 验证 | vitest 376/376、ctest 229/229、主 wasm 1,500,162 不变、入口 297.3KB、vue-tsc/build 全绿 |

### 5.3 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | 图片滤镜 L1 试点未在本轮做，顺延至 DEV-26 扩面 | 🟡 中 | spec-updated：plan §8 DEV-25 行含两试点；先打通基座/对齐机制再迁滤镜，避免一次改两面。DEV-26 落地滤镜内核时同步切换实际调用面（resample 等的 L1 切换一并做） |
| 2 | 运行调用面未切换（引擎仍走 TS） | 🟡 中 | spec-updated：同上，切换随 DEV-26 按基准逐个做，本轮以对齐单测锁定数值等价 |

## 6. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-20 | 用户 | approved（draft → approved） | 「继续」＝按 plan/05 §9 建议口径拍板（Q2 双层 / Q3 先基准后迁移） |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-20 | 初始起草（draft），同轮评审通过并实施（音频试点口径） | AI 起草/实施 |
