# 百宝箱 · DEV-7 JSON 实验室 Spec

> 状态：`implemented`（2026-12-17 实施完成，未 commit）｜日期：2026-12-17｜阶段：V2-B｜预估：1.5–2 周
> 上游：`plan/01.开发工具设计方案.md`（v2，approved）§4.1 / §7.2 / §7.3 / §9 DEV-7 / §10.2；`plan/00`（v2.1）§5.3
> 前置：DEV-6 已实施（`box-ui`、workspaces/renderers 注册表、CodeEditor、check-bundle 门禁均已就位）。
> 约束：不改 C ABI；核心 manifest 输出仅**新增**模块（不改动既有模块契约）；不引入网络请求；本地优先三条红线。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | `json-lab` 工作台上线：左侧输入（CodeMirror 6）/ 右侧多 tab 结果，顶部操作切换，同一份数据不重复粘贴 | 浏览器手测 + 单测 |
| G2 | 树视图增强：搜索过滤、路径复制、类型徽标、懒展开、虚拟滚动（大文档不卡） | 10MB 级样例可操作 |
| G3 | JSONPath 查询（核心新模块）：`$.a.b[0]`、`$..key`、`[*]` 通配、`[?(@.x>1)]` 基础过滤 | 核心单测覆盖子集语法表 |
| G4 | 格式互转（核心新模块）：JSON ↔ YAML / TOML / XML / CSV / QueryString | 每方向至少 3 个单测含错误提示 |
| G5 | JSON Schema 校验：宿主 Ajv 懒加载，draft 2020-12 常用关键字，错误路径列表 | 懒加载 chunk ≤1MB，不联网 |
| G6 | 大文件处理：>2MB 转 worker 执行 + 加载态，不卡主线程 | 10MB JSON ≤2 秒（桌面参考机，plan §10.2） |
| G7 | 示例与历史：工具栏示例（嵌套/数组/大数字/转义）；最近输入本地存档 | 历史可恢复、可清空 |
| G8 | `devtools.json` stats 补明细（节点/键/数组/深度/字节数分行列出） | 核心单测 |

### 1.2 非目标（不在 DEV-7 实现）

- 代码生成新增 Rust/PHP 目标（P2，plan §4.1）
- 可配置行宽 pretty（P2）
- JSON5 重新支持（已明确下线，只做提示）
- `api-client`/`codec-lab` 等其他工作台（DEV-8/11）
- 核心流式/增量解析（worker 内一次性载入 wasm 即可，10MB 口径下不做 streaming）
- 键序无关的结构对比增强（现有 `devtools.json.diff` 契约不动，仅接 UI）

---

## 2. 现状与差距（2026-12-17 代码实况）

### 2.1 核心（`core/src/modules/devtools/`）

- `json.cpp`：单模块 `devtools.json`，`op` 分派（pretty/minify/validate/escape/unescape/stats），params：`op`/`indent`/`sort_keys`/`text`；nlohmann `ordered_json` 保序；stats 输出已有但明细字段待核
- `json_diff.cpp`：`devtools.json.diff`，响应形态即 diff 渲染契约
- `json_codegen.cpp`：`devtools.json.codegen`（TS/Java/C#/Go/Python）
- 差距：无 JSONPath、无格式互转、无 YAML/TOML/XML 解析库（`core/third_party/` 现仅 nlohmann/qrcodegen/tiny-aes）

### 2.2 前端（`frontend/apps/web/`）

- `registry/workspaces.ts` 已有注册框架但**零注册**，ToolView 对未注册模块回退表单卡片
- `registry/renderers/` 已有 `JsonTreeRenderer`/`DiffRenderer`/`TableRenderer` 等 10 类
- `box-ui` 已有 CodeEditor（JSON 语言懒加载）、JsonTree、DiffViewer、Table、Tabs 等组件
- 差距：无 json-lab 工作台、树视图无搜索/路径复制/虚拟滚动、无 worker 通道、无历史存储、无 Ajv

### 2.3 缺口归 DEV-7 的映射

| plan §4.1 功能行 | 现状 | DEV-7 动作 |
|---|---|---|
| 解析/格式化/压缩/校验/转义/统计 | 已有 | stats 补明细（G8）；错误行列高亮接 CodeEditor |
| 树视图 | 渲染器有雏形 | 增强（G2），编辑能力见待确认 #5 |
| 结构对比 | 核心+渲染器已有 | lab 内接 UI（转发 invoke） |
| 格式互转 | 无 | 核心新模块 + vendor（G4） |
| JSONPath | 无 | 核心新模块（G3） |
| Schema 校验 | 无 | 宿主 Ajv 懒加载（G5） |
| 类型生成 | 已有 | lab 内接 UI（转发 invoke） |
| JSON→QueryString/Form | 无 | 并入 convert 模块（G4） |
| 示例与历史 | 无 | 前端（G7） |
| 大文件 worker | 无 | 前端 worker（G6） |

---

## 3. 总体设计

### 3.1 目标目录结构（新增/改动标 ★）

```text
core/
├─ third_party/                 # ★ 新增 yaml-cpp / toml++ / pugixml（LICENSE 核实 + NOTICE.md 登记）
├─ src/modules/devtools/
│  ├─ json.cpp                  # ★ stats 明细扩展（既有 op 契约不动）
│  ├─ json_path.cpp             # ★ 新模块 devtools.json.path
│  └─ json_convert.cpp          # ★ 新模块 devtools.json.convert
└─ tests/                       # ★ json_path_test / json_convert_test / json_stats_test

frontend/apps/web/src/
├─ registry/workspaces.ts       # （框架已有）★ 注册 json-lab → JsonLab.vue
├─ workspaces/JsonLab.vue       # ★ 工作台页面
├─ workspaces/json-lab/         # ★ 操作面板/结果 tabs/树面板/worker 通道/历史
├─ capabilities.ts              # ★ 新增 schema 校验能力探针（ajv 可用性）
└─ components/HistoryMenu.vue   # ★（box-ui 若通用则进 box-ui）

frontend/apps/web/src/wasm/     # ★ worker 入口（wasm 在 worker 内实例化）
```

### 3.2 工作台挂载（待确认 #1）

- 前端注册表按 module id 注册 workspace：`registerWorkspace('json-lab', JsonLab)`；核心 manifest 给 `devtools.json` 增加 `ui.workspace: "json-lab"` 字段（manifest v2 只增字段，向前兼容，见待确认 #2）。
- lab 内操作 tab 与模块路由：

| 操作 tab | invoke 目标 | 说明 |
|---|---|---|
| 格式化 / 压缩 / 校验 / 统计 | `devtools.json`（op） | 同一输入不重复粘贴 |
| 转义 / 反转义 | `devtools.json`（op） | 输入可为任意文本 |
| 对比 | `devtools.json.diff` | 左右双输入（右侧记忆上一次提交） |
| JSONPath | `devtools.json.path` | 查询 + 结果列表 |
| 互转 | `devtools.json.convert` | 方向选择 + 目标格式选项 |
| Schema 校验 | 宿主 Ajv（不经核心） | schema + 数据双输入 |
| 类型生成 | `devtools.json.codegen` | 目标语言选择 |

- 结果区 tab：文本（高亮/复制/下载）/ 树 / 对比 / 统计；操作与结果 tab 的映射在 lab 内局部维护。

### 3.3 核心新模块契约

**`devtools.json.path`**

```jsonc
// request
{ "text": "<json>", "path": "$..items[?(@.qty>1)].name", "limit": 200 }
// response
{ "ok": true, "matches": [ { "path": "$.items[2].name", "value": "..." } ], "count": 3, "truncated": false }
```

- 支持子集：`$` 根、`.`/`[]` 子级、`*` 通配、`..` 递归下降、`[n]`/`[n,m]` 索引、`[?(@.k>v)]` 数值与字符串比较过滤、`[?(...&&...)]` 简单与组合。不支持的语法明确报错（含位置），不做脚本扩展。
- `limit` 截断保护（默认 200，同 regex 模块惯例）。

**`devtools.json.convert`**

```jsonc
// request
{ "text": "<json 或目标格式文本>", "from": "json|yaml|toml|xml|csv|querystring", "to": "json|yaml|toml|xml|csv|querystring",
  "options": { "csvDelimiter": ",", "csvHeader": true, "xmlRoot": "root", "xmlAttrPrefix": "@" } }
// response
{ "ok": true, "text": "<转换结果>", "warnings": ["TOML 不支持 null，已跳过 $.x"] }
```

- 解析侧：yaml-cpp（YAML）、toml++（TOML）、pugixml（XML）、自写 CSV（引号/换行/分隔符转义）、自写 QueryString（`a=1&b=2`，URL 编码）。
- 已知不可表达转换**不静默**：进 `warnings` 数组（如 TOML 无 null、XML 属性 vs 子节点映射口径），错误（语法）走 `{valid:false, error}` 失败态。
- 方向矩阵：JSON 与五种格式互转为主；YAML↔TOML 等格式间互转经 JSON 中转，本期不做（见待确认 #3）。

**`devtools.json` stats 明细（扩展）**

- 现有 stats 结果补：`objects`/`arrays`/`keys`/`maxDepth`/`bytes`/`nodes` 分字段输出；字段名与前端统计 tab 对齐（三件套同步核验）。

### 3.4 树视图增强（`JsonTreeRenderer` + `box-ui/JsonTree`）

- 搜索过滤：按键/值子串过滤，命中高亮 + 计数；过滤期间保持树结构。
- 路径复制：每个节点悬浮出 `$.a.b[0]` 复制按钮（口径同 JSONPath 子集语法）。
- 懒展开：数组/对象子节点 >阈值（建议 100）时折叠 + 「展开 N 项」按钮。
- 虚拟滚动：长列表（建议 500+ 可见节点）用窗口化渲染；实现优先复用现有递归组件 + `content-visibility`（成本最低），不够再上虚拟列表（见待确认 #6）。
- 编辑能力（改值/删键/加键回写文本）→ 待确认 #5，默认 P1 推后。

### 3.5 大文件 worker（G6）

- 阈值：输入 >2MB（plan §10.2 worker 阈值 2MB）转 Web Worker。
- worker 内独立实例化 box_core wasm + box-bridge invoke（不共享主线程 Runtime）；完成后以 `Transferable` 回传结果字符串。
- 主线程只保留加载态（Skeleton + 可取消提示）；worker 内超时（建议 10s）报错不挂死。
- Ajv 校验本身在主线程懒加载 chunk 执行（schema 场景大文本少见，不做 worker 化，见待确认 #7）。

### 3.6 示例与历史（G7）

- 示例：4 组内置样例（嵌套对象/大数组/大数字与浮点/转义文本），一键填入。
- 历史：最近 N=20 次提交的输入文本 + 操作 + 时间，本地存储（选型见待确认 #8）；lab 工具栏「历史」下拉可恢复/单删/清空。不与 api-client 的集合/环境共享存储模型（那是 DEV-11 的 IndexedDB 封装）。

### 3.7 Schema 校验（G5，宿主 Ajv）

- Ajv（MIT）经 npm 依赖 + 动态 `import()` 懒加载，独立 chunk ≤1MB（门禁脚本追加该 chunk 条目）。
- draft 2020-12 常用关键字：type/required/properties/items/enum/minimum/maximum/pattern/format（format 基础集）/additionalProperties；不支持的关键字给「关键字未支持」提示而非静默通过。
- 错误输出：路径列表（`instancePath` + `message`），前端列表渲染；schema 自身不合法时区分展示。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | lab 输入区变更后切换操作 tab，输入文本保持不丢 | G1 |
| FR-2 | 格式化/压缩/校验结果支持复制与下载；校验失败时 CodeEditor 在错误行列打标（复用 StateField 通道） | G1 |
| FR-3 | JSONPath 查询返回路径+值列表，单条可复制 | G3 |
| FR-4 | 互转方向选择含合法性约束（如 from=to 禁止）；不可表达项出 warnings 不静默 | G4 |
| FR-5 | Schema 校验双输入（数据/schema），错误按路径列出；Ajv chunk 懒加载且离线可用 | G5 |
| FR-6 | >2MB 输入自动转 worker，期间显示加载态；超时明确报错；主线程可操作（不冻结） | G6 |
| FR-7 | 示例一键填入；历史可恢复/单删/清空，上限 20 条 | G7 |
| FR-8 | stats 明细分字段展示在统计 tab | G8 |
| FR-9 | 树视图搜索过滤、路径复制、懒展开 | G2 |
| FR-10 | 新核心模块与 stats 扩展均有核心单测；前端 lab 有 Vitest 组件测试（tab 分派/历史存储/convert 参数组装） | — |

---

## 5. 测试点

### 5.1 核心单测（`core/tests/`，GoogleTest）

- `json_path_test`：子集语法表逐条（根/子级/通配/递归/索引/过滤/组合）、limit 截断、非法 path 报错定位、空结果
- `json_convert_test`：每方向 ≥3 例（含嵌套/数组/Unicode）、CSV 引号换行转义、QueryString URL 编码、TOML null warning、XML 属性口径、非法源文本 `{valid:false,error}`
- `json_stats_test`：stats 明细字段与手算对账；既有 op 回归（pretty/minify/validate/escape 不受影响）
- 数字口径回归：≤uint64 精确、浮点最短往返在 convert 往返后不丢（JSON→YAML→JSON 对账）

### 5.2 前端单测（Vitest，`tests/unit/`）

- `jsonlab.test.ts`：tab 分派→正确 invoke 目标与参数组装；输入跨 tab 保持；worker 阈值分派（mock）
- `history.test.ts`：存档/恢复/上限淘汰/清空（localStorage mock）
- `ajv.test.ts`：懒加载模块导出、错误路径映射（Ajv 以 devDependency + 动态 import 测试）

### 5.3 手测清单

- 10MB 样例：worker 路径、耗时 ≤2 秒（桌面参考机）、主线程不冻结
- 树视图：10 万节点样例滚动不卡、搜索/路径复制
- 每个互转方向往返示例；错误样例提示定位
- 命令面板可达 lab；体积门禁 `npm run build` 全绿（入口不回涨、Ajv/worker chunk ≤1MB）

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | `npm run test`（核心 77+新增、前端 39+新增）全绿 | 全部 |
| AC-2 | `npm run build` 全绿；check-bundle 追加 Ajv chunk ≤1MB、worker chunk ≤1MB 门禁条目 | G5/G6 |
| AC-3 | 10MB JSON 格式化在 worker 路径 ≤2 秒（桌面参考机，记录实测值） | G6 |
| AC-4 | JSONPath 子集语法表全过；不支持语法报错不静默 | G3 |
| AC-5 | 5 种格式与 JSON 互转方向矩阵可用；warnings 机制生效（TOML null 案例） | G4 |
| AC-6 | Schema 校验常用关键字用例过；错误路径列表正确；断网可用 | G5 |
| AC-7 | lab 内切换操作/结果 tab 输入不丢；示例与历史功能可用 | G1/G7 |
| AC-8 | 文档同步：README 当前状态、plan/01 §9 DEV-7 行、修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| vendor 三库（yaml-cpp/toml++/pugixml）wasm 编译体积与构建脚本工作量 | 先做体积实测（各库 wasm 增量估算后定裁剪宏）；LICENSE 核实登记 NOTICE；若某库增量超预算，该格式转 P1 尾批（见待确认 #3） |
| worker 内二次实例化 wasm 内存翻倍 | worker 单例复用（模块级懒加载）；10MB 口径单实例可承受 |
| Ajv 体积超 1MB | 只引 `ajv` 核心 + `ajv-formats` 基础集，不放 full bundle；实测超限再裁 |
| 虚拟滚动改造 JsonTree 递归组件成本高 | 先 `content-visibility` + 懒展开方案达标即收（AC 以 10 万节点不卡为准） |
| convert 转换语义分歧（XML 映射/CSV 表头） | options 显式参数化 + warnings；默认口径写死并在 spec 记录（§3.3） |

---

## 8. 已确认事项（2026-12-17，按建议口径）

| # | 事项 | 拍板结果 |
|---|---|---|
| 1 | `json-lab` 挂载方式 | 前端按 module id 注册 workspace；`devtools.json` manifest 增加 `ui.workspace` 字段（manifest v2 只增字段） |
| 2 | 新功能模块拆分 | `devtools.json.path` / `devtools.json.convert` 独立模块 id（不并入 devtools.json 的 op，保持单 op 模块契约清晰）；stats 明细走既有模块扩展 |
| 3 | vendor 三库批次与互转方向矩阵 | 三库一次入库做全 5 格式；若体积超预算，按 YAML→TOML→XML 顺序砍（CSV/QueryString 自写不受影响）；格式间互转经 JSON 中转本期不做 |
| 4 | XML 映射默认口径 | 无属性命名空间简化口径：属性 `@name`、文本 `#text`、数组同名子元素；options 可调 |
| 5 | 树视图编辑（改值/删键/加键） | 本期推后（首个消费者出现时再加，同 DEV-6 §13.5 先例）；只读增强先行 |
| 6 | 虚拟滚动实现 | 先 `content-visibility` + 懒展开，10 万节点不卡即达标；不预付虚拟列表成本 |
| 7 | Schema 校验是否 worker 化 | 不做，主线程懒加载（schema 场景文本小）；超 2MB 数据给提示建议先用核心 validate |
| 8 | 历史存储 | localStorage（轻量、上限 20 条、随 lab 生命周期）；IndexedDB 统一封装留给 DEV-11 |
| 9 | devtools.json.diff 交互增强（与上一次输入对比） | lab 内右侧输入默认记忆上一次提交（前端行为，不改核心契约） |

---

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 plan/01 v2 §4.1/§9 DEV-7 起草；代码实况核对自 2026-12-17 工作区（devtools.json op 分派契约、workspaces 注册表空置、renderers 10 类、third_party 三库未入库） |
| 2026-12-17 | §8 九项确认，状态 → approved | 用户「继续」按建议口径拍板；进入 plan 与实施 |
| 2026-12-17 | 状态 → implemented | 核心与前端全部落地：vendor 三库入库（wasm 662KB→1.0MB ≤ 2MB）、`devtools.json.path`/`devtools.json.convert` 新模块、`Module.ui_json` 增量字段、json-lab 工作台 11 操作、宿主 Ajv 懒加载、>2MB worker、示例/历史；核心单测 107/107（新增 30）、前端 50/50（新增 11）、入口 184KB ≤ 300KB。浏览器冒烟：格式化/树/JSONPath 过滤/YAML 互转/Schema 校验全过，控制台 0 错误。实施偏差：YAML 输出弃用 yaml-cpp Emitter（不给歧义字符串加引号，往返丢类型）改自写输出器；stats 明细 v1 已有大部分字段，仅补 `nodes`；能力探针未新增（Ajv 随 bundle 恒可用）。遗留手测：其余格式互转方向浏览器逐个回归、10MB worker 实测耗时、桌面壳 |
