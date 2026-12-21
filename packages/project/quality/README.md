# 质量基线与报告（plan/05 §4.5 落地，DEV-22 起建）

本目录承载百宝箱媒体能力的**质量基线留档**：黄金夹具（`../fixtures/media/`）、Node 纯函数基准（`baseline-node.json`）与报告模板。口径遵循 `plan/05.多媒体处理改造设计方案.md` §4.5 的 8 维质量模型与决策 5——**基线不设硬门禁，回归对比靠报告留档人工审阅**。

## 目录内容

| 文件/目录 | 说明 | 再生成方式 |
|---|---|---|
| `baseline-node.json` | Node 纯函数基准结果（含 env 口径行） | `cd frontend/apps/web && npm run bench:media` |
| `../fixtures/media/` | 黄金夹具 + `manifest.json`（期望字段 + sha256） | `cd frontend/apps/web && npm run gen:fixtures` |
| 浏览器探针 | `#/dev/bench` 页（DEV-only），Canvas 编解码路径 | `npm run dev` 后访问 |

## 基线报告模板（每次留档复制填写）

```markdown
### 媒体质量基线报告 · <YYYY-MM-DD>

- 环境：<node 版本 / 机器 / 浏览器内核（浏览器路径必填 userAgent）>
- 代码基点：<commit 或「未提交工作树 @ <spec>」>

#### 1 功能正确性（夹具回归）
- ctest：N/N（含 media_fixtures 夹具 X 项）
- vitest：N/N（含 media-fixtures 6 项）

#### 2 输出质量（阈值口径，DEV-27 定稿）
| 路径 | 指标 | 阈值 | 实测 |
|---|---|---|---|
| L1 对齐（音频 resample/gain/fades） | C++ vs TS 逐样本 | diff=0 | ✅（media-l1 单测，diff=0） |
| L1 对齐（图片滤镜链/锐化） | C++ vs TS 逐像素 | diff≤1（色相 libm 容差） | ✅（media-l1-image 单测） |
| L1 对齐（波形分桶） | C++ vs TS 桶值 | diff=0 | ✅（media-l1-image 单测） |
| 音频 WAV 导出 | 逐样本一致 | 完全一致 | ✅（黄金字节快照） |
| 图片重编码 | 体积偏差 | 记录基线，回归告警 ±15% | 草案：随浏览器基准留档回填 |
| 图片滤镜链 | PSNR | ≥ 30dB（滤镜档位而定） | 草案：随浏览器基准留档回填 |
| 音频裁剪 | 时长误差 | ≤ 50ms | 草案：随浏览器基准留档回填 |
| 视频转封装/重编码 | 时长/音画同步 | ±1 帧 | 草案：随浏览器基准留档回填 |

#### 3 性能（基线对比）
- Node：见 `baseline-node.json`（与本文件历史版本 diff）
- 浏览器：#/dev/bench 输出（贴 JSON）

#### 4–8 维度
体验可靠（DEV-24 UI + 队列重试 ✅）/ 隐私与数据（设置页声明 ✅）/ 兼容与降级（`kernel-matrix.md` ✅）/ 可访问性（`a11y-audit.md` ✅）/ 合规与发布（`release-checklist.md` + 设置页许可呈现 ✅）。
```

## 阈值口径说明（DEV-27 定稿）

- **对齐类阈值已实测定稿**：L1 三内核（resample/gain/fades、滤镜链/锐化、peaks）与 WAV 黄金快照，由单测持续守护，属硬断言。
- **浏览器侧输出质量阈值（体积偏差/PSNR/时长误差/音画同步）仍为草案**：实测依赖浏览器解码路径的留档记录（`#/dev/bench` + 人工记录），继续按 plan/05 决策 5「留档人工审阅、不设硬门禁」执行；首次实测后替换本表「草案」行。

## 黄金夹具口径（摘要，详见 fixtures/media/manifest.json 与生成脚本头注）

- 夹具为**头部级结构正确**的确定性小样本，供 `media.image.inspect`（C++）与格式识别回归使用；LZW/熵编码数据为合法占位流。
- `manifest.json` 的 `expect` 键名与 inspect 输出字段一致；`negative: true` 的夹具断言解析失败且有中文报错。
- 真实可解码样本（浏览器解码/e2e 用）随 DEV-27 另行固化。
