# 百宝箱 · DEV-26 C++ 媒体热路径扩面 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-21 同日）｜阶段：V4-E（plan/05 Phase 2 第二步）｜预估：3–4 天
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§4.4 L1 扩面 / §8 DEV-26 行（依赖 DEV-25 ✅）/ §9–§10 建议口径。
> 约束：不改主 wasm C ABI；主 wasm 体积零增量（实测 1,500,162 字节不变）；L1 单域 ≤1MB（门禁入脚本）；零第三方 C++ 依赖；零新 npm 依赖；L1 运行期懒加载不进入口。

---

## 1. 目标与非目标

### 1.1 目标（本轮实施范围）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **图片域 L1 内核**：`image_l1.cpp` 提供 `box_media_image_version/_filter/_sharpen`；`_filter` 逐行镜像 `filters.ts` 八步像素链（亮度→色温→对比度→饱和度→色相→灰度→褐色→反相），`_sharpen` 镜像 3×3 反锐化掩模 | 对齐单测 diff≤1（色相三角函数 libm 差异容差），其余链路 diff=0 |
| G2 | **音频域扩面**：`audio_l1.cpp` 增补 `box_media_audio_peaks`，逐行镜像 `waveform.ts` computePeaks（桶数钳制、min/max 初值口径、声道 flat 首尾相接布局） | 对齐单测 diff=0 |
| G3 | **TS 封装扩面**：`session.ts` 增 `writeU8/readU8`；`audio.ts` 增 `l1Peaks`；新增 `image.ts`（`l1Filter`/`l1Sharpen`，负返回码 → OUT_OF_MEMORY/PARAM_INVALID） | 单测覆盖 |
| G4 | **构建脚本域化重构**：`build-media-wasm.sh` 重构为 `build_domain(domain, src, exports)` 按域导出表 | audio 2,044 字节 / image 10,255 字节，≤1MB 门禁通过 |
| G5 | **对齐单测**：`tests/unit/media-l1-image.test.ts` 7 例（滤镜链逐参数、锐化含 alpha 保留、uint8 随机夹具 LCG 覆盖奇数像素数/边界/桶数钳制） | 全部通过 |
| G6 | **工程门禁**：vitest / vue-tsc / build / ctest 全绿；主 wasm 体积不变 | 同左 |

### 1.2 非目标（顺延登记，见 §5.3）

- 确定性缩放、量化/感知指纹、ID3 写回、格式嗅探与 inspect 扩字段、「音频信息/视频信息」工具：全部顺延（建议 DEV-27 前二批或随 DEV-27 拍板）；
- 运行调用面切换：AudioStudio 波形计算、FilterTab 滤镜仍走 TS 路径（L1 切换需 async/Worker 改造，随扩面按基准逐个做）；
- SIMD / 线程化（plan/05 决策 2 明确不用）。

---

## 2. 总体设计

### 2.1 目录（★ 新增 / ✎ 修改）

```text
core/src/modules/media/
├─ image/image_l1.cpp        # ★ _version / _filter（八步像素链）/ _sharpen（3×3 反锐化掩模）
└─ audio/audio_l1.cpp        # ✎ 增补 _peaks（波形分桶 min/max，声道 flat 首尾相接）
scripts/build-media-wasm.sh  # ✎ 重构为 build_domain(domain, src, exports) 按域导出表
frontend/apps/web/
├─ public/wasm/l1/box_media_image.wasm   # ★ 10,255 字节（构建产物入库口径同主 wasm）
├─ public/wasm/l1/box_media_audio.wasm   # ✎ 2,044 字节（增 _peaks 后重建）
├─ src/media/engine/l1/session.ts        # ✎ 增 writeU8/readU8 游标读写
├─ src/media/engine/l1/audio.ts          # ✎ 增 l1Peaks
└─ src/media/engine/l1/image.ts          # ★ l1Filter/l1Sharpen 封装
tests/unit/media-l1-image.test.ts        # ★ 对齐单测 7 例
```

### 2.2 数值口径（两套舍入并存，关键发现）

- **像素写出口径 = ECMA ToUint8Clamp（半位到偶）**：C 侧 `clamped_store` 钳制后按 `fmod(f,2)==0` 分支实现半位到偶，与 TS `Uint8ClampedArray` 赋值语义一致（62.5→62）。若用 floor(c+0.5) 半位向上会实测漂移（62.5→63）。
- **滤镜链中间 clamp255 = Math.round 半位向上**：与 TS `applyFilterPixels` 现行口径一致，注释已标明两套舍入的分工。
- **色相三角函数**：libm 与 JS Math 实现差异允许 ±1 容差，其余链路 diff=0。
- **alpha 保留**：C 侧 `_sharpen` 只写 RGB 三通道不动 alpha；TS 封装 `l1Sharpen` 先把 rgba 拷入 outPtr 再调 C，避免 alloc 新缓冲导致 alpha=0。

### 2.3 内存与调用口径

- 沿用 DEV-25 bump allocator（`L1_MEMORY_BASE=1MB`，op 级 reset，无 malloc）；锐化 scratch 由 TS 侧分配传入；src 指针传 0 会被 C 判空拒绝（rc=-2），会话基址从 1MB 起无此问题。

## 3. 验收标准（AC）

- [x] AC-1 vitest 全绿 **383/383**（376 + media-l1-image 7 例）
- [x] AC-2 ctest **229/229**（core 重建后；L1 文件不进主 wasm，仅库化编译校验）
- [x] AC-3 主 wasm 体积 **1,500,162 字节不变**；L1 audio **2,044 字节** / image **10,255 字节** ≤1MB 门禁
- [x] AC-4 vue-tsc + build 门禁全绿；入口 297.3KB 不变
- [x] AC-5 对齐单测：滤镜链/锐化 diff≤1（色相容差）、peaks diff=0、alpha 保留断言

## 4. 风险与对策

| 风险 | 对策 |
|---|---|
| 两套舍入口径混用引发后续漂移 | spec §2.2 显式登记分工（像素出口=半位到偶，滤镜中间=半位向上），C/TS 两侧注释同步 |
| 色相 libm 差异随编译器版本变化 | ±1 容差只用于 hue 参数非零用例；hue=0 路径 diff=0 锁定 |
| L1 切换遗漏 | 调用面切换顺延项已登记 §5.3，随 DEV-27 基准逐个做 |

## 5. 拍板结论与实施记录

### 5.1 拍板（2026-12-21，plan/05 §9–§10 建议口径）

见 plan/05。DEV-26 收敛为「L1 扩面两内核 + TS 封装 + 对齐单测」，确定性缩放/指纹/ID3/嗅探/信息工具顺延。

### 5.2 实施记录

| 项 | 结果 |
|---|---|
| image 内核 | `_filter` 八步像素链 + `_sharpen` 3×3 反锐化掩模，逐行镜像 TS；10,255 字节 |
| audio 扩面 | `_peaks` 波形分桶（桶数钳制、min/max 初值、flat 布局）；2,044 字节 |
| TS 封装 | session writeU8/readU8、audio l1Peaks、image l1Filter/l1Sharpen |
| 构建 | build-media-wasm.sh 重构为 build_domain 按域导出表 |
| 测试 | media-l1-image.test.ts 7 例：滤镜链逐参数、锐化含 alpha 保留、LCG uint8 随机夹具（奇数像素数/边界/桶数钳制） |
| 验证 | vitest 383/383、ctest 229/229（重建后）、主 wasm 1,500,162 不变、入口 297.3KB、vue-tsc/build 全绿 |

### 5.3 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | 确定性缩放、量化/感知指纹、ID3 写回、格式嗅探/inspect 扩字段、「音频信息/视频信息」工具未在本轮做 | 🟡 中 | spec-updated：顺延至后续批次。**2026-12-21 修订（DEV-28 起草时核实）**：ID3 写回（`writeId3Tag`）与感知指纹（dHash，SimilarTab）经 grep 实证**已存在**，原清单该两项失实，予以除名；真缺口为格式嗅探与「音频信息/视频信息」工具，已转 DEV-28 实施；确定性缩放与 L1 调用面切换按 DEV-28 §1 暂缓（触发条件已登记） |
| 2 | 运行调用面切换未做（AudioStudio 波形、FilterTab 滤镜仍走 TS） | 🟡 中 | spec-updated：L1 切换需 async/Worker 改造，随扩面按基准逐个做；本轮以对齐单测锁定数值等价。**2026-12-21 补充（DEV-28）**：DEV-22 基准显示 TS 热路径本身 2–6ms，切换收益小，暂缓并登记触发条件（真机性能问题实测） |

## 6. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-21 | 用户 | approved（draft → approved） | 「按照你的建议继续」＝按 plan/05 §9–§10 建议口径拍板（DEV-26 收敛口径） |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-21 | 初始起草（draft），同轮评审通过并实施（扩面两内核口径） | AI 起草/实施 |
| 2026-12-21 | §5.3 偏离 1/2 修订：顺延清单经核实除名两项失实条目（ID3 写回、感知指纹已存在），真缺口转 DEV-28；调用面切换按基准暂缓 | AI（DEV-28 回流） |
