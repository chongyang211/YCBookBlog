# 百宝箱 · DEV-15 工具收敛与新增 Spec

> 状态：`implemented`（收敛批已实施；P0 四项已实施，2026-12-18）｜日期：2026-12-18｜阶段：V2-G 后优化
> 背景：用户要求「对照 JSON 工具箱收敛重复工具卡片，并思考新增工具」。
> 约束：不改 C ABI（manifest JSON 只增 ui 内字段）；不 commit/push。

## 1. 收敛批（已实施，2026-12-18）

**口径**：分类页与命令面板不铺「能力已收敛进工作台」的模块卡片（`ui.hidden`），直链 `/t/<id>` 仍可访问，核心能力与 C ABI 不动。

| 模块 | 收敛去向 |
|---|---|
| devtools.json.path | JSON 工具箱「JSONPath」操作 |
| devtools.json.diff | JSON 工具箱「对比」操作 |
| devtools.json.convert | JSON 工具箱「互转」操作 |
| devtools.json.codegen | JSON 工具箱「类型生成」操作 |
| security.kdf | 安全工作台「派生」分区 |
| security.key.info | 安全工作台「密钥/证书」分区 |

实施：①六个模块 `Module.ui_json` 增 `{"hidden":true}`（registry.hpp ui_json 既有机制）；②box-bridge `BoxUi` 增 `hidden?: boolean`；③前端三处过滤：CategoryView 卡片、commands.ts 命令面板、HomeView 分类计数（`visibleModules`）。效果：devtools 分类卡片 16→11 张，security 分类 3→1 张（security-lab）。

验证：wasm 重建（1.2MB）、ctest 178/178、vitest 159/159（commands.test 补 ui.hidden 过滤断言）、build 门禁入口 283.1KB ≤300KB。

## 2. 新增工具候选（待拍板）

### P0（已拍板 2026-12-18，本轮实施）

| # | 模块 | 分类 | 说明 | 预估 |
|---|---|---|---|---|
| 1 | `text.case` 命名风格转换 | text | camelCase/snake_case/kebab-case/PascalCase/CONSTANT 互转，支持多行批量（每行一个标识符），自动识别源风格 | 核心 ~200 行 + 测试，前端 ToolForm |
| 2 | `text.diff` 文本对比 | text | 行级 LCS diff（增/删/同），复用 DiffViewer 渲染器；与 json.diff 互补为通用对比 | 核心 ~300 行 + 测试 |
| 3 | `calc.color` 颜色工具 | calc | HEX/RGB/HSL 互转、WCAG 对比度计算（呼应分类预告「颜色」） | 核心 ~300 行 + 测试 |
| 4 | timestamp 增强 | devtools | ISO 8601/常见日期文本 → 时间戳的反向解析（现仅支持 ts 数字） | 小改 ~80 行 |

### P1（二期）

| # | 模块 | 分类 | 说明 |
|---|---|---|---|
| 5 | `text.clean` 文本批量清洗 | text | 去重/去空行/排序/trim/正则删除行，组合开关 |
| 6 | `network.status` HTTP 状态码速查 | network | 静态数据 + 搜索 + 类别徽标 |
| 7 | `media.image2base64` | media | 图片 → data URL（宿主 FileReader 实现，files/media 分类首个模块） |
| 8 | `calc.datecalc` 日期计算 | calc | 两日期差 / 加减天数 / 工作日口径 |
| 9 | `devtools.lorem` mock 数据生成 | devtools | 按 JSON 示例推断结构生成随机数据（复用 codegen 推断） |

### 暂缓（依赖重或收益低）

SQL 格式化（解析库重）、bcrypt/argon2（依赖重，plan P2）、Markdown 预览（渲染面大）、i18n 相关。

## 3. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿 | 收敛批按用户明确指令实施完成（§1 implemented 口径）；新增工具候选 §2 待拍板（P0 四项建议口径） |
| 2026-12-18 | P0 拍板 | 用户「继续」拍板 P0 四项（text.case/text.diff/calc.color/timestamp 反向解析），status → approved，进入实施 |
| 2026-12-18 | P0 实施完成 | §2 P0 四项全部实施：`text.case`（五风格互转+多行批量+源风格识别）、`text.diff`（行级 LCS，json_diff 同构复用 DiffRenderer，格子上限 400 万）、`calc.color`（HEX 3/4/6/8 位+rgb/rgba/hsl、WCAG 对比度+黑白底建议）、`devtools.timestamp` 增 `text` 反向解析（ISO 8601/常见日期文本，UTC 口径，days_from_civil 手写换算）。前端零改动（下拉参数与 string/json_diff/keyvalue 渲染器均为既有能力）。验证：ctest 197/197（新增 19 例）、vitest 159/159、wasm 1.3MB ≤2MB、build 门禁全绿、wasm 端到端冒烟全过。status → implemented |
