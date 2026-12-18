# 百宝箱 · DEV-15 工具收敛与新增 Spec

> 状态：`implemented`（收敛批 + P0 四项 + P1 四项均已实施，2026-12-18；P1 第 7 项 media.image2base64 取消）｜日期：2026-12-18｜阶段：V2-G 后优化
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

### P1（已拍板 2026-12-18，四项实施 + 一项取消）

| # | 模块 | 分类 | 说明 | 处置 |
|---|---|---|---|---|
| 5 | `text.clean` 文本批量清洗 | text | 去重/去空行/排序/trim/正则删除行，组合开关 | 已实施 |
| 6 | `network.status` HTTP 状态码速查 | network | 静态数据 + 搜索 + 类别徽标 | 已实施 |
| 7 | `media.image2base64` | media | 图片 → data URL | **取消**：与 DEV-13 已实施的 `media.image.base64`（图片 Base64，Data URL 互转，路由图片工坊）功能重复——两 spec 同日平行起草所致，不再新增重复卡片 |
| 8 | `calc.datecalc` 日期计算 | calc | 两日期差 / 加减天数 / 工作日口径 | 已实施 |
| 9 | `devtools.lorem` mock 数据生成 | devtools | 按 JSON 示例推断结构生成随机数据 | 已实施（自含推断，未复用 codegen 内部） |

### 暂缓（依赖重或收益低）

SQL 格式化（解析库重）、bcrypt/argon2（依赖重，plan P2）、Markdown 预览（渲染面大）、i18n 相关。

## 3. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿 | 收敛批按用户明确指令实施完成（§1 implemented 口径）；新增工具候选 §2 待拍板（P0 四项建议口径） |
| 2026-12-18 | P0 拍板 | 用户「继续」拍板 P0 四项（text.case/text.diff/calc.color/timestamp 反向解析），status → approved，进入实施 |
| 2026-12-18 | P0 实施完成 | §2 P0 四项全部实施：`text.case`（五风格互转+多行批量+源风格识别）、`text.diff`（行级 LCS，json_diff 同构复用 DiffRenderer，格子上限 400 万）、`calc.color`（HEX 3/4/6/8 位+rgb/rgba/hsl、WCAG 对比度+黑白底建议）、`devtools.timestamp` 增 `text` 反向解析（ISO 8601/常见日期文本，UTC 口径，days_from_civil 手写换算）。前端零改动（下拉参数与 string/json_diff/keyvalue 渲染器均为既有能力）。验证：ctest 197/197（新增 19 例）、vitest 159/159、wasm 1.3MB ≤2MB、build 门禁全绿、wasm 端到端冒烟全过。status → implemented |
| 2026-12-18 | P1 拍板 + 实施完成 | 用户「继续」拍板 P1 五项；实施四项 + 一项取消：①`text.clean`（`core/src/modules/text/clean.cpp`：固定管线 拆行→trim→正则删行→去空行→去重保序→排序 none/asc/desc/length_asc/length_desc，std::regex 非法正则 ok=false 中文报错）；②`network.status`（`network/status.cpp`：RFC 9110/9111 + 常见扩展 55 条中文速查表，code 精确查/query 关键词搜/category 过滤，无参输出摘要，未知码回退区间归类）；③`calc.datecalc`（`calc/datecalc.cpp`：diff（天数+周天换算，周数向下取整余数恒 0-6）/add（Hinnant civil_from_days 反推，闰年/跨月正确）/workdays（周一至五口径，不含法定节假日已标注，反向区间自动交换）；2026-01-01=周四等期望值手算核对）；④`devtools.lorem`（`devtools/lorem.cpp`：JSON 示例结构递归生成，键名启发式（name/email/phone/city/date/id/price/age/port 等中文拟真数据），嵌套数组按模板 2-3 元素，LCG seed 可复现，顶层限对象/非空数组）；⑤`media.image2base64` 取消（与 DEV-13 `media.image.base64` 重复，两 spec 同日平行起草所致）。前端零改动（bool→switch/select/int slider 渲染器既有）。验证：ctest **227/227**（+21 P1 例）、wasm 1.4MB ≤2MB、build 门禁全绿、wasm node 冒烟 11/11（四模块端到端 + manifest 收录）。踩坑：①`Value` 无 uint64_t 构造器（int64_t 二义编译错，计数统一 int64_t）；②模式相关参数缺失（add 缺 days）须 ok=false JSON 而非 set_error+BOX_ERR_ARGS（box_invoke 返 nullptr，DEV-15 教训①复发）；③wasm 胶水 HEAPU8 不挂 Module（读 C 串用 Module.UTF8ToString，stringToNewUTF8 的 _free 未导出冒烟泄漏可忽略） |
