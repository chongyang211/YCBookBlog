# 百宝箱 · DEV-6 设计系统与工作台框架 Spec

> 状态：`implemented`（2026-12-17 实施完成，未 commit）｜日期：2026-12-17｜阶段：V2-A｜预估：1.5–2 周
> 上游：`plan/01.开发工具设计方案.md`（v2，approved）§5 / §6 / §3.5 / §8.2 V2-A / §9 DEV-6；`plan/00.百宝箱技术设计方案.md`（v2.1）§6.3 / §7
> 定位：所有前端 spec（DEV-7..DEV-12）的前置。**不改 C ABI、不改核心 manifest 输出、不引入网络请求**，旧 manifest 原样可用。
> 依赖：无（本 spec 是依赖链起点）。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 落地设计令牌与主题 | 浅/深两套令牌与 plan/01 §5.2 逐值一致；`auto/light/dark` 可切换、刷新后保持、无首屏闪烁 |
| G2 | 建立 `box-ui` 组件包 | `frontend/packages/box-ui` 可被 `apps/web` 直接消费（同 `box-bridge` 的软链源码方式）；先交付「框架与现有三个页面」需要的组件，不以组件数量为目标 |
| G3 | 结果渲染器注册表 | `text/code/json-tree/diff/keyvalue/table/qrcode/image/cert/http-response` 10 类按 `result.type` 分发；未注册类型回退文本渲染；`json_diff` 旧名兼容 |
| G4 | 工作台注册表 | `ui.layout = workspace` 时按 `ui.workspace` 查注册表；未注册回退通用表单卡片；`ui.layout = split` 走双栏模板；三种 layout 共用同一套表单/结果逻辑 |
| G5 | 命令面板与应用壳 | `⌘/Ctrl+K` 打开；可搜工具（全部 manifest 模块）并直达 `/t/:id`；顶部栏/侧栏/底部 Tab 满足 plan/01 §5.3、§5.5 的响应式断点 |
| G6 | manifest v2 前端适配 | `box-bridge` 类型补 v2 字段；旧核心输出（无 `ui/subtitle/tags/capabilities/platforms/examples/dependsOn/status`）不报错、不丢字段；新增参数类型未知时降级文本输入 |
| G7 | 能力徽标 | 分类页/工具页显示「离线可用 / 需联网 / 仅桌面端」等徽标；当前端不支持时工具页给 `CapabilityBanner` 并禁用运行；能力表提供注册入口（DEV-10 填真实探测） |
| G8 | 首页/分类页/工具页升级 | 三个视图换成 `box-ui` + 新令牌；现有 17 个模块的功能、参数输入与结果输出行为不变（回归通过） |
| G9 | 性能与体积门禁 | 构建产物：入口 JS ≤ 300KB（当前 110KB 实测），懒加载 chunk 各自 ≤ 1MB；wasm 主包不变（仍 ≤ 2MB） |

### 1.2 非目标（不在 DEV-6 实现）

- 任何具体工作台页面（`json-lab / codec-lab / qr-studio / network-dashboard / api-client` 由 DEV-7/8/9/10/11 实现，本 spec 只交付注册表与容器，不建空页面）；
- HostBridge 与 `box_host_call`（DEV-10；本 spec 只定义能力表的本地探测接口，默认全部 `unavailable`）；
- 宿主模块注册 `registerHostModule`（DEV-10；依赖 HostBridge）；
- 设置页、`/settings /history /favorites` 路由、IndexedDB 存储、历史/收藏（DEV-12 与各工作台 spec；本 spec 只用 `localStorage` 存主题偏好）；
- 核心 `k_categories` 调整（`api` 分类、`network` 转 live 属 DEV-10/DEV-11 落代码）；
- 结果渲染器的高级交互：JsonTree 值编辑、KeyValueEditor 拖拽排序、DiffViewer 并排合并冲突解决、QrSvg/样式导出（分别在 DEV-7/DEV-11/DEV-9 等）；
- 响应式打磨/可访问性专项回归/i18n 预留/Vitest 全量冒烟（DEV-12；本 spec 只做够用的基础与注册表相关单测）。

---

## 2. 现状与差距（2026-12-17 代码实况）

### 2.1 前端代码

| 文件 | 现状 | DEV-6 处置 |
|---|---|---|
| `frontend/apps/web/src/main.ts`（6 行） | 挂 App + router + `style.css` | 改为引 `box-ui/tokens.css`、`base.css`，调用主题初始化 |
| `src/router.ts`（15 行） | hash 路由 `/`、`/c/:categoryId`、`/t/:moduleId`、兜底 → `/` | 保留不变（工作台也走 `/t/:moduleId`） |
| `src/store.ts`（20 行） | `reactive({ ready, error, manifest })`，`getBox().then(box => manifest = box.list())` | 保留；可补 `capabilities` 响应式表（放独立 `capabilities.ts`，store 不背业务） |
| `src/App.vue`（6 行） | 只有 `<router-view/>` + footer | 改为应用壳：侧栏/顶栏/主区域 + `ThemeToggle` + `CommandPalette` 宿主 + `ToastHost` |
| `src/views/HomeView.vue`（39 行） | emoji 顶栏 + 分类卡片网格（`hidden` 过滤） | 换 `box-ui` 卡片；显示分类模块数、`coming` 徽标、图标映射（emoji 保留兼容） |
| `src/views/CategoryView.vue`（57 行） | 分类头 + 模块卡片（`coming` 预告页、`hidden` 说明、`live` 列表） | 换 `box-ui`；模块卡片加副标题/标签/`badge`/能力徽标/平台裁剪；按 `ui.group` 分组 |
| `src/views/ToolView.vue`（225 行） | schema 表单（textarea/select/input/slider/checkbox）+ 单结果面板 + `qrcode` 特判 canvas + 复制 | 拆为 `ToolView`（按 layout 分派）+ `ToolForm` + `ToolResult` + `renderers/QrCanvas`；表单逻辑抽 `formModel.ts`（纯函数可测）；去掉 `qrcode` 特判（交给注册表） |
| `src/style.css`（263 行） | 手写轻样式，旧变量 `--bg/--card/--ink/--muted/--line/--accent/--danger/--radius` | 令牌迁移到 `box-ui`；页面级样式仍放 `apps/web/src/style.css`，逐步改用新令牌 |
| `src/box/loader.ts` | 注入 emscripten 工厂 + `WasmBox.load` | 不变 |
| `frontend/packages/box-bridge/src/index.ts`（176 行） | 类型：`BoxCategoryStatus='live'\|'coming'\|'hidden'`、`BoxParamType='string'\|'int'\|'bool'\|'number'`、`BoxResultSpec{type,copyable?}`、`BoxModule{id,category,title,params,result}`、`BoxManifest{abi,categories,modules}`；`WasmBox.invoke` 自动注入 `_box_entropy` | 新增 `src/manifest.ts`：v2 类型 + 归一化函数（见 §5） |

- `apps/web/package.json`：deps `@tauri-apps/api ^2.13.0`、`box-bridge 0.1.0`、`vue ^3.5.13`、`vue-router ^4.5.0`；dev `@tauri-apps/cli ^2.13.1`、`@vitejs/plugin-vue ^5.2.1`、`typescript ~5.7.2`、`vite ^6.0.5`、`vue-tsc ^2.2.0`。**无 Vitest、无 CodeMirror、无 `box-ui`**。
- 工作区根 `frontend/package.json`：`workspaces: ["packages/*","apps/*"]`；`vite.config.ts` 已 `optimizeDeps.exclude: ['box-bridge']`（`box-ui` 同样处理）。
- 目录只有 `packages/box-bridge` 与 `apps/web`；无 `src/workspaces/`、`src/components/`、注册表、`specs/` 目录（本 spec 新建 `specs/`）。

### 2.2 核心 manifest 实况（DEV-6 不得改动，只据此适配）

- `core/src/abi/box_api.cpp`：`k_categories` 11 个（games/devtools/files/media/text/calc/security/network(coming)/system(coming)/edu(coming)/lab(hidden)）；`build_manifest()` 每模块只输出 `id/category/title/params/result` 五个字段。
- 17 个注册模块（`BOX_REGISTER_MODULE` 计数实查）：`devtools.hello`、`devtools.json`、`devtools.json.diff`、`devtools.json.codegen`、`devtools.hash`、`devtools.codec`、`devtools.uuid`、`devtools.timestamp`、`devtools.qrcode`、`devtools.jwt`、`devtools.regex`、`devtools.cron`、`security.aes`、`calc.radix`、`calc.unit`、`text.wordcount`、`text.passgen`。
- 现有 `result.type` 取值：`string`、`qrcode`、`json_diff`、`jwt`、`cron`、`regex`（后四者已在用旧类型名）；现有参数类型只有 `string/int/number/bool`，`options` 只出现在 `string` 上（`"type":"string","options":[...]`）。
- `devtools.json.diff` 响应形态（diff 渲染器直接对齐它）：`{ ok, valid, same, counts:{added,removed,changed}, changes:[{path,kind:"added"|"removed"|"changed",from,to}] }`；非法输入 `{ valid:false, error }`。
- `devtools.qrcode` 响应：`{ modules:"01…" 长度 size*size, size, version, ecc }`。
- 构建产物现状（`dist/`，2026-12-17 上午）：入口 `index-*.js` 110KB、CSS 3.4KB、wasm 胶水 10KB、wasm 648KB。

---

## 3. 总体设计

### 3.1 目标目录结构（新增/改动标 ★）

```text
frontend/
├─ packages/
│  ├─ box-bridge/
│  │  └─ src/
│  │     ├─ index.ts            # 原样保留导出；re-export manifest v2 类型
│  │     └─ manifest.ts         ★ v2 类型 + 归一化（纯函数）
│  ├─ box-ui/                   ★ 设计系统（软链源码包，无构建步骤）
│  │  ├─ package.json
│  │  ├─ NOTICE.md              ★ 内联图标来源与许可（Lucide，ISC）
│  │  └─ src/
│  │     ├─ index.ts            # 组件/类型导出（不含 CodeEditor）
│  │     ├─ tokens.css          ★ 浅/深设计令牌
│  │     ├─ base.css            ★ 基础 reset、字体、focus-visible、动效降级
│  │     ├─ icons.ts            ★ 内联 SVG 图标表（name → path）
│  │     ├─ components/         # 基础组件（§3.4 表）含 ToastHost + useToast
│  │     ├─ renderers/          # JsonTree、DiffViewer、KeyValueEditor、DataTable、JsonViewer、RawViewer、QrCanvas
│  │     └─ CodeEditor.vue      # 单独子路径导出 box-ui/CodeEditor（延迟加载 CM6）
│  └─ (无其他新包)
└─ apps/web/
   ├─ index.html                ★ 头部内联主题初始化脚本（防闪烁）
   ├─ package.json              ★ 增 devDeps；scripts 增 test / check:bundle
   ├─ vite.config.ts             ★ optimizeDeps.exclude 加 box-ui；build.manifest: true
   ├─ vitest.config.ts           ★ environment: 'jsdom'，include: ['tests/**/*.test.ts']
   ├─ tests/unit/*.test.ts       ★ 单测（§10.1）
   ├─ scripts/check-bundle.mjs   ★ 体积门禁（见 §7）
   └─ src/
      ├─ main.ts                ★ 引 tokens.css、base 样式
      ├─ App.vue                ★ 应用壳
      ├─ style.css              ★ 页面级样式，改用新令牌
      ├─ platform.ts            ★ detectPlatform()
      ├─ capabilities.ts        ★ 能力探测注册表 + 响应式可用性（§8）
      ├─ commands.ts            ★ 命令清单构造（纯函数）
      ├─ theme.ts               ★ 主题偏好读写与监听
      ├─ registry/
      │  ├─ renderers.ts        ★ registerRenderer / resolveRenderer
      │  ├─ workspaces.ts       ★ registerWorkspace / resolveWorkspace
      │  └─ renderers/          # 内置渲染器自注册：TextRenderer、CodeRenderer、JsonTreeRenderer、
      │                          # DiffRenderer、KeyValueRenderer、TableRenderer、QrCanvas、
      │                          # ImageRenderer、CertRenderer、HttpResponseRenderer
      ├─ components/            # 应用级：AppShell（Sidebar/TopBar/BottomTabs）、PaletteHost、
      │                          # ToolForm、ToolResult、CapabilityBadges、ModuleCard
      ├─ composables/           # useCapabilities、useHotkeys
      ├─ workspaces/            # 约定目录（DEV-6 为空或仅 README 说明注册方式）
      └─ views/                 # HomeView、CategoryView、ToolView（升级）
```

> 关键取舍：`box-ui` 是「展示组件 + 令牌」，**不 import `store`、不调 `box-bridge.invoke`、不做路由跳转**；应用壳与业务组件留在 `apps/web`，`box-ui` 通过 props/events/slots 对接。保证游戏盒等未来独立包可直接复用 `box-ui`。

### 3.2 `box-ui` 包约定

- `package.json`：`name: "box-ui"`、`version: "0.1.0"`、`private: true`、`type: "module"`、`main/types: src/index.ts`；`exports`：`"."` → `./src/index.ts`、`"./tokens.css"` → `./src/tokens.css`、`"./base.css"` → `./src/base.css`、`"./CodeEditor"` → `./src/CodeEditor.vue`；`peerDependencies: { "vue": "^3.5.0" }`（不把 vue 放 dependencies，避免双实例）。
- CodeMirror 6 依赖放在 `box-ui` 的 `dependencies`（MIT）：`@codemirror/state`、`@codemirror/view`、`@codemirror/language`、`@codemirror/commands`、`@codemirror/search`（**不引 `@codemirror/lint`**，错误行标记用行装饰实现，见 §6）；语言包按 plan/01 §5.4：`@codemirror/lang-json`、`@codemirror/lang-xml`、`@codemirror/lang-yaml`、`@codemirror/lang-javascript`、`@codemirror/lang-python`，均为 `^6`。不引其他语言包。
- `apps/web/vite.config.ts`：`optimizeDeps.exclude` 增加 `'box-ui'`；`tsconfig.json` 的 `include` 增加 `../../packages/box-ui/src/**/*`。样式导入沿用 `import 'box-ui/tokens.css'`。
- 依赖登记：新增 `frontend/NOTICE.md`（CodeMirror 各包 MIT、Lucide 摘录图标 ISC），格式参考 `core/third_party/NOTICE.md`。

### 3.3 令牌与主题

- `tokens.css` 以 `:root` 定义浅色、`html[data-theme='dark']` 覆盖深色，值**逐字**取 plan/01 §5.2：`--bg #F7F8FA/#0F1115`、`--surface #FFFFFF/#171A21`、`--surface-2 #F1F3F6/#1F2430`、`--border #E4E7EC/#2A3140`、`--text #101828/#E8EBF0`、`--text-muted #667085/#98A2B3`、`--accent #4F46E5/#818CF8`、`--accent-soft #EEF2FF/#1E1B4B`、`--success #12B76A/#32D583`、`--warning #F79009/#FDB022`、`--danger #F04438/#F97066`、`--code-bg #0B1020`（两主题同值）。
- **补充派生令牌**（不改上表语义，只是在其上派生）：`--accent-fg`（主色上的文字：浅色主题白字、深色主题深字 #0B1020）、`--code-fg #E6EDF3`（深色代码底上的文字，两主题同）、`--focus-ring`（= `--accent`，2px 外描）、圆角 `--radius-sm 6px / --radius 10px / --radius-lg 14px`、间距 `--space-1..6 = 4/8/12/16/24/32px`、动效 `--dur-fast 120ms / --dur 180ms`、`--ease ease-out`、字体栈 `--font-ui`（`-apple-system, "Segoe UI", "PingFang SC", "Microsoft YaHei", sans-serif`）与 `--font-mono`（`ui-monospace, "SF Mono", "JetBrains Mono", Menlo, Consolas, monospace`）。
- 动效：统一由 `@media (prefers-reduced-motion: reduce)` 把时长归零；不在组件内各写一份。
- 主题偏好：`localStorage['tb.theme'] ∈ 'auto' | 'light' | 'dark'`（缺省 `auto`）；`auto` 跟随 `matchMedia('(prefers-color-scheme: dark)')` 并在系统切换时实时更新；解析结果写到 `document.documentElement.dataset.theme = 'light' | 'dark'` 并设 `color-scheme`。`index.html` 头部内联同逻辑的 6 行脚本（读取失败按 auto 处理），保证首屏无浅→深闪烁。`ThemeToggle` 是受控三态分段（`v-model: ThemePreference`，跟随系统/浅色/深色），由应用层用 `theme.ts` 读写偏好并传入，组件本身不碰 `localStorage`。
- 旧变量迁移映射（仅用于清理 `style.css`）：`--card → --surface`、`--ink → --text`、`--muted → --text-muted`、`--line → --border`；旧 `--accent #3b82f6` 不再保留，统一新主色。

### 3.4 组件清单与交付边界

`box-ui` 提供（props/events 遵循 Vue 3 惯例，`v-model` 用于输入类；全部接受 `class` 透传并由外层定位）：

| 组件 | 本次交付范围 |
|---|---|
| `Button` / `IconButton` | 变体 primary/secondary/ghost/danger；尺寸 sm/md；`loading`、`disabled`；`IconButton` 必须传 `label`（转 `aria-label`） |
| `Input` / `Textarea` / `Select` / `Switch` / `Slider` | label + hint + error 三件套；`id` 由组件生成或外部传入；错误态 `aria-invalid` + `aria-describedby`；`Select` 选项 `{value,label}[]` |
| `Tabs` / `Segmented` | 受控 `v-model`，`role="tablist"`，左右方向键切换 |
| `ResizableSplit` | 横向/纵向；默认 50/50、最小 320px（横向）/160px（纵向）；拖拽手柄 + 键盘（聚焦手柄后方向键步进 16px）；`v-model:ratio` |
| `StatusBadge` | 语义 tone：neutral/info/success/warning/danger；用于状态码/健康/能力徽标 |
| `Toast` / `ToastHost` + `useToast` | 队列、1.5s 自动消失（错误不弹全局 toast，按 plan/01 §5.5）；`role="status"` |
| `Modal` | 焦点陷阱（Tab 循环）、`Esc` 关闭、关闭后焦点归还触发元素、`aria-modal` |
| `Tooltip` | hover/focus 均可出现，`aria-describedby`；不用于关键信息唯一载体 |
| `JsonViewer` / `RawViewer` | 只读代码高亮（轻量 token 着色，不引 CM6）/ 纯文本 `<pre>`；复制 slot |
| `JsonTree` | 树渲染：展开/折叠、类型徽标（object/array/string/number/boolean/null）、路径复制（`$.a[0].b`）；单层子项超过 200 项时折叠为「还有 N 项」（不做虚拟滚动）；不做搜索、不做编辑（DEV-7） |
| `DiffViewer` | 统一视图 listing 变更路径（`path`、`kind` 徽标 added/removed/changed、`from → to`）；不做并排合并（DEV-7 增强） |
| `KeyValueEditor` | 只读表格 + 可编辑模式（增删行、启用/禁用开关）；拖拽排序不交付 |
| `DataTable` | 列定义 `{key,label,align?}`、行数组、复制单元格；不做虚拟滚动（结果 <500 行可用，注明） |
| `QrCanvas` | props `modules`（点阵串）/`size`/`scale?`/`quietZone?`；白底黑块，最小 4px 模块；版本/纠错等级作为说明文字由外层展示；导出 PNG 留 DEV-9 |
| `Icon` | 按 `name` 渲染内联 SVG（默认 16px，`currentColor`）；图标集本次收录：菜单/搜索/命令/主题（sun/moon/monitor）/关闭/复制/下载/播放/重试/外链/箭头/文件夹/分类常用（`braces`、`hash`、`key`、`qr`、`clock`、`regex`、`calendar`、`lock`、`calculator`、`text`、`grid`、`globe`、`file`、`image`、`terminal`、`sparkles`） |
| `EmptyState` / `Skeleton` / `ErrorPanel` | `EmptyState` 带可选操作 slot（示例按钮）；`ErrorPanel` 含标题（人话）、可展开详情、重试/帮助 slot |
| `CommandPalette` | 受控列表组件（输入框 + 分组结果列表 + 键盘上下/回车/Esc）；命令数据由应用层注入（`PaletteHost` 组装） |
| `ThemeToggle` | 受控三态分段 `v-model: 'auto' \| 'light' \| 'dark'`；持久化由 `apps/web/src/theme.ts` 负责 |
| `CapabilityBanner` | 入参 `capability` + 当前端；展示「仅桌面端 / 需联网 / 浏览器跨域限制」类文案 |

**推后到后续 spec**（不在 DEV-6）：`Popover`（首个消费者出现时再加）、`HistoryList`（DEV-7/9/11）、`CodeEditor` 内查找替换用 CM6 自带面板；`Skeleton` 只做矩形/文本两形态。

### 3.5 结果渲染器注册表

```ts
// apps/web/src/registry/renderers.ts
export interface RendererProps { module: BoxModule; result: unknown; spec?: BoxResultSpec }
export const registerRenderer: (type: string, component: Component) => void
export const resolveRenderer: (type: string | undefined) => Component // 未注册返回 TextRenderer
export const listRenderers: () => string[]
```

- 注册表是模块级 `Map`，重复注册同 `type` 覆盖（开发态 `console.warn` 一次）；内置渲染器在 `registry/renderers/index.ts` 自注册（仅 import 即生效），`main.ts` 引一次。
- 分发键：`module.result?.type ?? 'string'`；类型别名归一：`json_diff → diff`、`string/text → text`、`jwt → json-tree`、`cron → json-tree`、`regex → json-tree`（后三者保留模块原 `result.type` 不动，只在前端别名表映射，确保 v1 模块零改动就有树视图；若 `renderer` 未在别名表则按原名查）。**别名表集中在 `manifest.ts` 的 `normalizeResultType()`**。
- 未知类型：回退 `TextRenderer`（显示 `result.text` 或 `JSON.stringify(result, null, 2)`），不抛错、不空白。
- **业务失败态**：核心业务错误以 `{ valid:false, error }` 或 `{ ok:false, error }` 返回（`devtools.json.diff`、`jwt`、`cron`、`json` 校验）。`ToolResult` 统一先检测：`valid === false || ok === false` 且 `typeof error === 'string'` → 直接渲染 `ErrorPanel`（标题「校验未通过」/「处理失败」，详情 `error`），**不交给具体渲染器**。
- 各渲染器数据契约（前端约定；生产方在后续 spec 按此输出，缺字段时优雅降级）：

| result.type | 期望形态 | 降级 |
|---|---|---|
| `string` / `text` | `{ text: string }`；无 `text` 字符串字段时整体 `JSON.stringify(result, null, 2)`（与原 `ToolView` 行为一致，`devtools.hello` 仍显示整段 JSON） | 整体 JSON |
| `code` | `{ text: string, language?: 'json'\|'xml'\|'yaml'\|'js'\|'python'\|… }`（`language` 可来自 `result.language` 或 `module.result.language`） | 无 language 按纯文本着色 |
| `json-tree` | 任意 JSON 值（对象/数组/标量）；`JWT` 结果 `{header,payload,signature,alg,…}` 直接用整棵树 | — |
| `diff` | `{ changes: Array<{path, kind:'added'\|'removed'\|'changed', from?, to?}>, counts?, same? }`（`devtools.json.diff` 现状即此） | `changes` 缺失 → 整体 JSON |
| `keyvalue` | `{ entries: Array<{key, value?, secret?, enabled?}> }` 或普通对象（转 `entries`） | 整体 JSON |
| `table` | `{ columns: Array<{key,label?,align?}>, rows: Array<Record<string,unknown>> }`；或 `columns` 为字符串数组 | 整体 JSON |
| `qrcode` | `{ modules: string, size: number, version?, ecc? }` | 缺 `modules` → 整体 JSON |
| `image` | `{ dataUrl: string, alt?, width?, height? }` 或 `{ url: string }`（仅 `data:`/`blob:` 允许直接 `<img src>`；`http(s)` 仅作链接按钮，不自动加载，符合「无我方网络请求」） | 链接文本 |
| `cert` | `{ subject, issuer, validFrom, validTo, serialNumber?, fingerprint?, signatureAlgorithm?, publicKey?, san?: string[], protocol? }`（时间字符串 ISO 或可 `Date` 解析） | 缺字段省略该项，全缺 → JSON 树 |
| `http-response` | `{ status: number, statusText?, headers: Record<string,string> \| Array<[k,v]>, body?: string, bodyType?: 'json'\|'text'\|'base64', size?, timeMs? }`（本 spec 只做基础：状态徽标 + headers 表 + body（JSON 走 json-tree）；Cookies/时间线 DEV-11） | 整体 JSON |

- 内置渲染器实现依赖 `box-ui`：`TextRenderer → RawViewer`、`CodeRenderer → JsonViewer`、`JsonTreeRenderer → JsonTree`、`DiffRenderer → DiffViewer`、`KeyValueRenderer → KeyValueEditor(只读)`、`TableRenderer → DataTable`、`QrCanvas → QrCanvas`、`ImageRenderer → <img>`、`CertRenderer → 定义列表 + 有效期状态`、`HttpResponseRenderer → StatusBadge + DataTable + JsonTree/JsonViewer`。
- 结果头部统一由 `ToolResult` 渲染：标题「结果」；`模块.result.copyable !== false` 且有可复制文本时显示「复制」；`module.result.download === true` 且为文本类结果显示「下载」（`Blob` + `<a download>`，文件名 `module.id` + 扩展名 `.json`/`.xml`/`.yaml`/`.txt`）；复制文本优先级：`result.text` → `result.output` → 渲染器提供的 `copyText`（qrcode 为 `JSON.stringify`）→ `JSON.stringify(result, null, 2)`；复制成功 1.5s toast「已复制」。

### 3.6 工作台注册表与页面模板分派

```ts
// apps/web/src/registry/workspaces.ts
export interface WorkspaceProps { module: BoxModule }
export const registerWorkspace: (id: string, component: Component) => void
export const resolveWorkspace: (id: string | undefined) => Component | null
```

- `ToolView` 分派顺序（以 `moduleLayout(module)` 结果为准）：① 结果为 `workspace(id)` 且 `resolveWorkspace(id)` 非空 → 渲染该工作台组件（props `{ module }`，数据经 `getBox().invoke` 或后续 HostBridge 自行获取）；② 结果为 `workspace(id)` 但未注册 / 任一未知 layout → 回退单栏表单卡片，开发态 `console.warn` 一次，不弹错、不崩；③ `split` → 双栏模板（左 `ToolForm`，右 `ToolResult`，`ResizableSplit`）；④ `form` → 单栏表单卡片（现有布局升级样式）。
- `ToolForm` 逻辑抽为纯函数 `formModel.ts`：`initialValues(module): Record<string, unknown>`（按 params 的 default / options[0] / 类型零值；新类型 `code→''`、`select→第一项 value`、`kv→[]`、`file→null`、`secret→''`、`multiselect→[]`）、`collectRequest(module, values): { request, missing: string[] }`（必填校验、`dependsOn` 不可见的参数**不校验也不发送**、空值非必填不发送、`int/number` 强转）、`isParamVisible(param, values)`（`dependsOn: Record<string, string | string[]>`，全部键匹配才可见，值按 `String()` 比较）。
- `ToolResult` 只负责：空态（未运行时不占版面或显示示例引导）、错误态（ErrorPanel）、结果头部（§3.5）、放入 `resolveRenderer(normalizeResultType(...))` 的组件。

### 3.7 命令面板

- `commands.ts` 纯函数：
  - `buildModuleCommands(manifest): PaletteItem[]` — 每个 `status !== 'hidden'` 的模块一条：`{ id: 'tool:'+m.id, group: '工具', title: m.title, keywords: [m.id, m.category, ...tags], hint: categoryTitle, run: () => router.push('/t/'+m.id) }`；
  - `buildStaticCommands(): PaletteItem[]` — `{ id:'nav:home', title:'回首页', group:'导航' }`、`{ id:'theme:cycle', title:'切换主题（跟随/浅/深）', group:'外观' }`、`{ id:'theme:light'/'theme:dark' }`；
  - `filterCommands(items, query): PaletteItem[]` — 大小写不敏感子串匹配 title/keywords，空查询返回全部（分组展示，组内按 manifest 顺序）。
- 打开：`⌘/Ctrl+K` 任意页面可用（输入框聚焦时也生效，阻止默认）；`Esc` 关闭；上下键选择、回车执行、点击执行。执行后关闭并清空输入。
- `CommandPalette` 组件在 `box-ui`（纯展示），`apps/web/src/components/PaletteHost.vue` 负责组装命令、监听快捷键、调 `run()`。

### 3.8 应用壳、页面与响应式

- **应用壳**（`App.vue` 重构）：
  - `≥1200px`：左侧窄栏 220px（Logo/首页、分类列表（live+coming，hidden 不列）、底部：主题/设置占位禁用）；顶栏（面包屑：首页 / 分类 / 工具、搜索按钮（打开命令面板）、ThemeToggle）；主区域。
  - `768–1199px`：侧栏收起为顶栏左侧抽屉按钮，点开为抽屉（Modal 同款焦点陷阱）；其余同上。
  - `<768px`：底部 Tab（DEV-6 先给 首页/分类/主题三项；plan/01 §5.3 的 收藏/历史/设置 待对应页面落地后补入）+ 顶栏搜索图标；内容单栏堆叠。
  - 全局 `/` 快捷键：非输入态按 `/` 打开命令面板（同 ⌘K），仅作便利，不替代。
  - 快捷键统一在 `useHotkeys` 里注册/卸载（`onMounted/onUnmounted`），组件内不再散写 `addEventListener`；`⌘/Ctrl+Enter` 运行：`ToolForm` 内监听表单（当前活跃表单）触发 `run()`。
- **HomeView**：hero（标题「百宝箱」+ 计数「N 个分类 · M 个模块在线」）+ 分类卡片网格（图标/标题/副标题/模块数角标/`coming`「即将上线」徽标）；加载中 `Skeleton`；加载失败 `ErrorPanel`（附 `./scripts/build-wasm.sh` 提示，保留现有指引）。
- **CategoryView**：分类头（icon + 标题 + 副标题）；`coming` 用 `EmptyState` + 计划列表；`hidden` 说明不变；`live`：按 `ui.group` 分组（无 group 归「全部」；只有一组时不显示组头），组内卡片：图标/标题/副标题（缺省显示 `id` 等宽字）/标签（最多 3 个）/`badge`（NEW/BETA/实验室，各配色）/能力徽标（§8）/平台不支持置灰并标注「当前端不可用」；卡片整卡可点直达 `/t/:id`。
- **ToolView**：面包屑（首页 / 分类 / 标题）；标题行（icon/标题/`id` 等宽/`badge`/能力徽标）；`CapabilityBanner`（有不可用能力时置顶，并禁用运行按钮且解释原因）；主体按 §3.6 分派；不再显示 emoji 🧩 前缀（图标走 `Icon`）。
- **能力徽标**：卡片与工具页的徽标统一由 §8.1 的 `computeModuleBadges(module, platform)` 产出，页面不自算规则。

---

## 4. 功能需求

| 编号 | 需求 | 说明 |
|---|---|---|
| FR-1 | 设计令牌与主题 | 按 §3.3 实现 `tokens.css`、`theme.ts`、`index.html` 内联初始化、`ThemeToggle`；三态切换写 `localStorage['tb.theme']`；`auto` 跟随系统变化 |
| FR-2 | `box-ui` 包与导出 | 按 §3.2 建包，`box-ui`、`box-ui/tokens.css`、`box-ui/base.css`、`box-ui/CodeEditor` 四个入口可被 vite 解析并打包 |
| FR-3 | 基础组件 | 按 §3.4 交付（不含 CodeEditor，CodeEditor 见 FR-8） |
| FR-4 | 结果渲染器注册表 | 按 §3.5：10 个内置渲染器 + 别名 + 未知回退 + 业务失败态拦截 + 结果头部复制/下载 |
| FR-5 | 工作台注册表与 layout 分派 | 按 §3.6：`registerWorkspace/resolveWorkspace`；`workspace(已注册) → split → form` 分派；未注册 workspace 回退 form |
| FR-6 | 命令面板 | 按 §3.7：⌘K、工具直达、静态命令、过滤、键盘操作 |
| FR-7 | manifest v2 前端适配（`box-bridge/src/manifest.ts`） | 按 §5：类型 + 归一化 + 别名 + `dependsOn` + `options` 双形态 + `ui.group/examples/badge/platforms/capabilities/status/subtitle/tags/icon`；旧输出零改动可读；`examples` 在 `ToolForm` 提供「填入示例」按钮（只填表单不自动运行；大文本/网络类留给工作台自己用） |
| FR-8 | `CodeEditor` 封装（`box-ui/CodeEditor`） | 按 §6：`v-model`、`language`（json/xml/yaml/js/python/text，未知→纯文本）、行号、折叠、括号匹配、搜索面板（CM6 自带）、`readonly`、`errorLine` 行标记（`setDiagnostics` 装饰）、`indentSize`、`placeholder`；语言包按需 `import()` |
| FR-9 | 三个页面升级与回归 | 按 §3.8 重做 Home/Category/ToolView；现有 17 个模块逐个可运行且结果与升级前一致（`string` 类走文本、`qrcode` 走 QrCanvas、`json_diff` 走 DiffViewer、`jwt/cron/regex` 走 JsonTree） |
| FR-10 | 能力表与徽标 | 按 §8：`capabilities.ts` 探测注册点；`platform.ts`；徽标渲染；不支持时禁用运行 |
| FR-11 | 测试与门禁 | 引入 Vitest（`apps/web` devDeps：`vitest`、`@vue/test-utils`、`jsdom`）；单元测试覆盖 §10；`apps/web/scripts/check-bundle.mjs` 体积门禁；`npm run build`、`npm run test` 通过 |

---

## 5. manifest v2 前端适配（`box-bridge`）

`src/manifest.ts` 新增（`index.ts` 中旧的 `BoxModule`/`BoxParam`/`BoxParamType`/`BoxResultSpec` 定义移到 `manifest.ts` 后从 `index.ts` re-export，现有 `import type { BoxModule } from 'box-bridge'` 用法不变；旧字段全部保留，v2 字段**只增不改**）：

```ts
export type BoxParamType = 'string' | 'int' | 'number' | 'bool' | 'options'
  | 'multiline' | 'code' | 'select' | 'kv' | 'file' | 'secret' | 'multiselect' | (string & {})

export interface BoxParamOption { value: string; label: string }

export interface BoxParam {
  name: string
  type: BoxParamType
  label?: string
  hint?: string
  required?: boolean
  multiline?: boolean           // 旧写法：type=string + multiline
  options?: Array<string | BoxParamOption>   // 旧写法 string[] 兼容
  language?: string             // type=code
  rows?: number
  placeholder?: string
  accept?: string               // type=file
  min?: number; max?: number; step?: number
  default?: string | number | boolean | null
  dependsOn?: Record<string, string | string[]>   // 参数显隐
}

export interface BoxResultSpec {
  type: string
  copyable?: boolean
  download?: boolean
  language?: string
  [extra: string]: unknown      // 结果类型特有字段透传（如 http-response 的选项）
}

export interface BoxExample { label: string; request: Record<string, unknown> }

export interface BoxUi {
  layout?: 'form' | 'split' | 'workspace' | (string & {})
  workspace?: string
  group?: string
  examples?: BoxExample[]
}

export type BoxImpl = 'core' | 'host' | 'hybrid'
export type BoxPlatform = 'web' | 'desktop' | 'mobile'

export interface BoxModule {
  id: string; category: string; title: string
  params: BoxParam[]
  result: BoxResultSpec
  subtitle?: string; icon?: string; tags?: string[]; badge?: string
  status?: BoxCategoryStatus; impl?: BoxImpl
  capabilities?: string[]; platforms?: BoxPlatform[]
  version?: number; ui?: BoxUi
}
```

> 组织方式：把现有 `BoxCategoryStatus/BoxCategory/BoxManifest` 连同上面的 v2 类型一并放进 `manifest.ts`，`index.ts` 顶层 `export * from './manifest'` 并只保留 `WasmBox`、熵注入与 `BOX_ABI_VERSION`；外部 `import { WasmBox, type BoxModule } from 'box-bridge'` 写法不变，且无循环引用。

归一化与判定函数（全部纯函数，无 Vue 依赖，直接单测）：

| 函数 | 规则 |
|---|---|
| `normalizeParam(p): ParamControl` | 判定顺序：`'kv'→kv`、`'file'→file`、`'secret'→secret`、`'multiselect'→multiselect`、`'code'→code`、`'select'→select`、(`type==='string'` 或 `'options'`) 且 `options?.length` → `select`、(`type==='string'` 或 `'multiline'`) 且 `multiline` → `textarea`（若 `language==='json'` 升级为 `code`）、`'bool'→switch`、`'int'` 且同时有 `min` 和 `max` → `slider`，否则 `int`、`'number'→number`、其余（含 `'string'` 与未知类型）→ `string`（文本输入） |
| `normalizeOptions(options)` | `string` → `{value: s, label: s}`；对象取 `{value,label}`，缺 label 用 value |
| `isParamVisible(param, values)` | 无 `dependsOn` → true；否则每个键都存在且相等；数组值表示「属于其一」；`values[key]` 先 `String()` 比较 |
| `moduleStatus(m)` | `m.status ?? 'live'` |
| `moduleLayout(m)` | `m.ui?.workspace` 存在 → `{ kind: 'workspace', id }`；`m.ui?.layout === 'split'` → `split`；其余（含未知 layout）→ `form` |
| `isPlatformSupported(m, platform)` | `platforms` 缺省/空 → true；否则 `platforms.includes(platform)` |
| `normalizeResultType(type)` | 别名表：`json_diff→diff`、`jwt/cron/regex→json-tree`、`string→text`；其余原样 |
| `emptyResultSpec()` | `result` 缺失时给 `{ type: 'string' }` 兜底 |

- 兼容要求：旧核心输出（无任何 v2 字段）经上述函数全部得到与原逻辑一致的行为（17 个模块的 `params/result` 解析逐项对照现有 `ToolView`）。
- `examples`：`module.ui.examples[0]` 作为「填入示例」按钮；点击把 `request` 中对应参数名写入表单（类型按 param 归一；不存在于 `params` 的键忽略）；只在 `examples?.length > 0` 时显示。
- `icon`：`module.icon` 或 `category.icon` 若命中 `icons.ts` 的名字则渲染 `Icon`，否则当 emoji 文本渲染（旧数据兼容）。

---

## 6. `CodeEditor` 封装（`box-ui/CodeEditor.vue`）

- props：`modelValue: string`、`language?: string`（默认 `text`）、`readonly?: boolean`、`placeholder?: string`、`rows?: number`（默认 12，控制最小高度）、`errorLine?: number`（1 起，0/undefined 不标）、`errorMessage?: string`、`indentSize?: number`（默认 2）、`ariaLabel?: string`。
- emits：`update:modelValue`、`run`（`Mod-Enter`）、`focus`、`blur`。
- expose：`focus()`、`goToLine(line, col?)`、`setError(line | null, message?)`、`getSelectionText()`。
- 实现要点：
  - 仅 `EditorView`/`EditorState` 核心包静态引用；语言支持放 `languages.ts`，`loadLanguage(id): Promise<Extension | null>` 用动态 `import()` 映射：`json → @codemirror/lang-json`、`xml → @codemirror/lang-xml`、`yaml → @codemirror/lang-yaml`、`js/javascript/typescript → @codemirror/lang-javascript`、`python → @codemirror/lang-python`；未知/`text` 返回 `null`（纯文本）；语言包切换时通过 `Compartment` 重配。
  - 扩展：`lineNumbers()`、`history()`、`drawSelection()`、`highlightActiveLine()`、`bracketMatching()`、`foldGutter()`、`search({ top: true })`（CM6 自带 `⌘F`/`⌘H`）、`indentOnInput()`、`highlightSpecialChars()`、`keymap`（默认 + `Mod-Enter → emit('run')`）、`EditorView.updateListener` 同步 `update:modelValue`（外部值与内部值相同不重派发，避免光标跳）。
  - `errorLine`/`errorMessage` 用行装饰（`Decoration.line` + `.cm-error-line`：`--danger` 左侧 3px 边 + 行号变色），不依赖 `@codemirror/lint` 的 `setDiagnostics`（避免与 CM6 lint 面板耦合）；`errorMessage` 由外层 `ToolForm` 在其下方文本区展示（`aria-describedby` 关联）。
  - 主题：`EditorView.theme` 基于令牌变量（透明底继承页面、`--code-bg` 用于只读代码块场景另说）；跟随 `data-theme` 无需重建（全部用 CSS 变量）。
  - 尺寸/无障碍：外层 `role` 与 `aria-label` 透传到 `contentDOM`；`readonly` 用 `EditorState.readOnly` + `EditorView.editable.of(false)`。
- 消费：`ToolForm` 的 `code` 类型参数懒加载 `defineAsyncComponent(() => import('box-ui/CodeEditor'))`，加载期间用 `Skeleton` 占位；`ToolResult` 的 `code` 渲染器用 `JsonViewer`（CM6 只读亦可，本 spec 先 `JsonViewer`，避免为只读结果额外拉 CM6）。
- jsdom 下若 `EditorView` 构造不可用（如 `getClientRects` 缺失）：测试降级为「语言映射/扩展构造」纯函数单测 + 真实浏览器手测清单（§10.2），不在单测里硬造 DOM 假象。

---

## 7. 性能与构建门禁

| 项 | 指标 | 验证方式 |
|---|---|---|
| 入口 JS（含 Vue/router/box-ui 组件） | ≤ 300KB raw（当前基线 110KB） | `vite build` 开启 `build.manifest: true`；`apps/web/scripts/check-bundle.mjs`（`npm run check:bundle`）读 `dist/.vite/manifest.json` 的 `index.html` entry，断言 raw 体积 ≤ 307200 字节 |
| 懒加载 chunk | 每个 ≤ 1MB raw（plan/01 §10.2） | 同一脚本遍历所有 chunk 断言 |
| CodeMirror 不在入口 | entry 的静态 `imports` 不含任何 `CodeEditor`/`@codemirror` chunk；存在 `CodeEditor-*.js` 异步 chunk | 脚本断言存在且 entry 不静态依赖 |
| 首屏 | wasm 加载 + 首页可交互 ≤ 2 秒（桌面参考机，沿用 §10.2 口径，实施首阶段实测校准） | 手测：Chrome DevTools Performance（冷缓存/暖缓存各 1 次），记录结果进变更摘要 |
| wasm 主包 | 不变（648KB，≤ 2MB 门禁） | 本 spec 不改核心，`build-wasm.sh` 重跑体积应一致 |
| 无网络请求 | 页面加载与工具运行不发我方请求 | DevTools Network 面板：仅本地静态资源；代码中无 `fetch/XHR/WebSocket` 新增（`rg "fetch\(|XMLHttpRequest|WebSocket" apps/web/src packages/box-ui/src` 应为 0 命中） |
| 图标记账 | `box-ui/NOTICE.md` 含 Lucide（ISC）来源/版本/摘录范围；`frontend/NOTICE.md` 含 CodeMirror 各包（MIT）与版本（取自 lockfile） | 文档检查 |

---

## 8. 能力探测与徽标（DEV-6 的本地实现）

### 8.1 接口（`apps/web/src/capabilities.ts`）

```ts
export type CapabilityState = 'available' | 'limited' | 'unavailable'
export type CapabilityProbe = () => CapabilityState
export function registerCapabilityProbe(name: string, probe: CapabilityProbe): void
export function getCapabilityState(name: string): CapabilityState   // 未注册探针 → 'unavailable'
export function useCapabilityStates(names: string[]): ComputedRef<Record<string, CapabilityState>>
export function isModuleRunnable(m: BoxModule, platform: BoxPlatform): boolean
export interface ModuleBadge { text: string; tone: 'neutral' | 'info' | 'warning' | 'danger' }
export function computeModuleBadges(m: BoxModule, platform: BoxPlatform): ModuleBadge[]
```

- 内部用 `reactive(new Map())` + 版本号 `ref`，`registerCapabilityProbe` 时重算，组件响应式刷新；`registerCapabilityProbe` 同名覆盖。
- DEV-6 内置探针：`core → 'available'`（wasm 就绪后）；其余一律默认 `'unavailable'`，**不实现任何 HostBridge 调用**；DEV-10 在启动入口调用 `registerCapabilityProbe` 覆盖真实探测（`crypto.subtle` 是否存在、`BarcodeDetector` 是否可用等属各能力 spec，本 spec 只预留入口）。
- `platform.ts`：`detectPlatform(): 'desktop' | 'mobile' | 'web'` —— `'__TAURI_INTERNALS__' in window || '__TAURI__' in window` → desktop；`(window as any).Capacitor?.isNativePlatform?.()` → mobile；否则 web。
- 平台不支持矩阵（用于徽标与 `CapabilityBanner` 文案，与 plan/01 §3.2 一致）：`net.whois.lookup`、`net.tls.inspect`、`net.tcp.probe` 仅 desktop；`net.http.request` 在 web 为 `limited`（CORS）；`net.dns.resolve`、`net.rdap.lookup` 在 web 为 `limited`；`qr.decode`、`crypto.subtle` 三端 `available`（探测后）。本表作为 `capabilities.ts` 的常量 `CAPABILITY_NOTES`（`web: 'limited' | 'unavailable'` 示意值，最终以 dev10 探测为准）。
- `computeModuleBadges` 规则：`capabilities` 为空/缺省 → `[{ text: '离线可用', tone: 'neutral' }]`；否则按能力逐项：`net.*` → 「需联网」(info)，在 `CAPABILITY_NOTES` 标为 `limited` 的 Web 能力追加 `{ text: '浏览器跨域限制', tone: 'warning' }`，标为 `unavailable` 或平台矩阵仅 desktop/mobile 而当前端不在其中 → 「仅桌面端」/「仅移动端」(warning)；`crypto.subtle` → 「WebCrypto」；`qr.decode` → 「扫码识别」；未知能力名 → 原名 (neutral)；`platforms` 不含当前端时徽标首位加 `{ text: '当前端不可用', tone: 'danger' }`。
- 徽标只为「展示」，运行禁用判定：`isModuleRunnable = isPlatformSupported(m, platform) && (m.capabilities ?? []).every(c => getCapabilityState(c) !== 'unavailable')`；在 DEV-10 接入前，声明了 `capabilities` 的模块在本 spec 的环境中因探针缺失而为不可运行（当前 17 个模块 `capabilities` 均缺省 → 全部可运行，回归不受影响）。

---

## 9. 任务拆分（供后续 plan/tasks 使用）

| 阶段 | 任务 | 产出 |
|---|---|---|
| P0 | 建 `box-ui` 包骨架 + `tokens.css` + `theme.ts` + 内联初始化 + `ThemeToggle` | FR-1/FR-2 可独立验收 |
| P1 | `box-ui` 基础组件（Button…CapabilityBanner，按 §3.4） | 组件单测就位 |
| P2 | `CodeEditor` 封装与语言懒加载 | FR-8；构建产物出现异步语言 chunk |
| P3 | `box-bridge/src/manifest.ts` v2 类型 + 归一化 + 单测 | FR-7 |
| P4 | 注册表（renderers/workspaces）+ 10 个内置渲染器 + `ToolForm/ToolResult/formModel` | FR-4/FR-5 |
| P5 | 应用壳（侧栏/顶栏/底部 Tab/抽屉）+ `HomeView`/`CategoryView`/`ToolView` 升级 + 命令面板 | FR-6/FR-9 |
| P6 | `capabilities.ts` + `platform.ts` + 徽标 + `CapabilityBanner` | FR-10 |
| P7 | Vitest 接入 + 单测 + `check-bundle.mjs` + 浏览器手测回归 | FR-11、§7、§10 |
| P8 | 文档同步：README 状态与目录树、`plan/01` §9 DEV-6 状态、`plan/00` §7 目录（若与实现有出入） | 变更摘要 |

依赖：P1→P4→P5；P2 独立（P5 用到）；P3 独立（P4 用到）；P6 依赖 P1；P7 随各阶段补。P1–P4 完成前 `ToolView` 不动，P5 一次性切换。

---

## 10. 测试点

### 10.1 单元测试（Vitest，`frontend/apps/web/tests/unit/*.test.ts`；`npm run test` = `vitest run`）

| 模块 | 用例 |
|---|---|
| `manifest.ts` | 旧 manifest（17 模块原文）归一化不改变既有表单形态；`normalizeParam`：旧 `string+options → select`、旧 `string+multiline → textarea`、`string+multiline+language=json → code`、未知 type → string（文本输入）、`select` 对象选项、`multiselect`、`kv`、`file`、`secret`；`isParamVisible`：无依赖 / 命中 / 未命中 / 数组 / 值类型比较；`moduleLayout`：form 缺省 / split / workspace / 未知 layout→form / 未知 workspace 仍返回 id（由 ToolView 回退）；`isPlatformSupported`；`normalizeResultType` 全部别名；`moduleStatus` 缺省 live |
| `formModel.ts` | `initialValues` 各参数类型默认值；`collectRequest`：必填缺失、可选空值省略、整数强转、`dependsOn` 隐藏参数不校验不发送、示例回填只填已知参数 |
| `commands.ts` | `buildModuleCommands` 过滤 hidden；keywords 含 id/tags；`filterCommands` 大小写不敏感、空查询返回全部、无命中返回空 |
| `registry/renderers.ts` | 注册/解析/覆盖/未知回退 text；`json_diff→diff`、`jwt→json-tree` 映射 |
| `registry/workspaces.ts` | 注册/解析/未知返回 null |
| `capabilities.ts` | 未注册 → unavailable；注册后覆盖；`isModuleRunnable` 平台不支持 / 能力 unavailable / 空 capabilities 可运行；`computeModuleBadges`：空 capabilities → 离线可用；`net.http.request` + web → 需联网 + 浏览器跨域限制；`net.tls.inspect` + web → 仅桌面端；`platforms:['desktop']` 在 web → 当前端不可用；未知能力 → 原名 |
| `theme.ts` | 读取非法值回落 auto；`resolveTheme('auto')` 依赖 `matchMedia` mock；写偏好后重新读取一致 |
| `renderers/*` | `DiffRenderer` 对 `devtools.json.diff` 真实响应（added/removed/changed）渲染出路径与徽标；`QrCanvas` 凭 `modules/size` 画布尺寸 ≥ `size*4`；`CertRenderer` 缺字段不崩；业务失败态由 `ToolResult` 拦截（`valid:false` 渲染 ErrorPanel 而非 DiffRenderer） |
| `CodeEditor` | `loadLanguage` 映射表（json/xml/yaml/js/python/text/未知）；`CodeEditor` 若 jsdom 可构造则测 `v-model` 同步与 readonly |

### 10.2 手测/回归清单（浏览器 `npm run dev`，桌面壳 `npm run desktop:dev` 各做一遍关键项）

1. 17 个模块逐个：打开 → 填参 → 运行 → 结果渲染类型符合 §3.5（`devtools.qrcode` 出二维码；`devtools.json.diff` 出变更列表；`jwt/cron/regex` 出树）；`devtools.json` 非法 JSON 出业务失败 `ErrorPanel`；复制按钮出现且 toast 1.5s。
2. 主题：`auto` 下切换系统深色 → 页面跟随；切 `light`/`dark` 刷新保持；首屏无闪烁；`prefers-reduced-motion` 下无过渡动画。
3. 响应式：1200/900/600px 三档：三栏/抽屉/底部 Tab；无横向滚动条。
4. 键盘：Tab 遍历全部可交互元素有可见焦点；`⌘K` 开合、上下键选择、回车跳工具；`Esc` 关弹层；Modal 焦点陷阱；`⌘Enter` 触发表单运行。
5. 注册表：由单测覆盖「注册生效 / 未注册回退」；手测时临时在 `registry/index.ts` 注册一个演示组件验证后还原（不把 demo 留在最终代码）。
6. 性能：DevTools Performance 记录首页可交互时间；Network 面板确认无任何外部请求；`npm run build && npm run check:bundle` 输出体积表并全项通过。
7. 桌面壳（Tauri）：`desktop:dev` 下首页/工具页/命令面板可用；`detectPlatform()` 返回 desktop（可在控制台确认徽标文案）。

---

## 11. 验收标准（AC）

| # | 验收标准 | 关联 |
|---|---|---|
| AC-1 | `tokens.css` 的全部颜色值与 plan/01 §5.2 表逐项一致（评审逐行对照）；派生令牌符合 §3.3 | FR-1 |
| AC-2 | 主题三态可切换、刷新保持、`auto` 跟随系统、首屏无闪烁 | FR-1 / G1 |
| AC-3 | `box-ui` 包被 `apps/web` 正常解析，`npm run build` 通过（`vue-tsc --noEmit` 零错误） | FR-2 / G2 |
| AC-4 | §3.4 表内全部组件可用，props/events 符合约定；`Modal` 焦点陷阱与 `Esc` 关闭手测通过 | FR-3 / G2 |
| AC-5 | 10 类 `result.type` 分发正确；`json_diff` 别名生效；未知类型回退文本不崩；`{valid:false}`/`{ok:false}` 走 `ErrorPanel` | FR-4 / G3 |
| AC-6 | `registerWorkspace/resolveWorkspace` 生效；`workspace` 未注册回退表单卡片；`split` 走双栏 | FR-5 / G4 |
| AC-7 | `⌘K` 打开命令面板，输入工具名/模块 id/标签可命中的模块均可直达 `/t/:id`；`Esc` 关闭 | FR-6 / G5 |
| AC-8 | 旧核心 manifest（17 模块）零改动可读，表单控件与升级前等价；v2 字段（`subtitle/tags/badge/ui.group/examples/dependsOn/status/platforms/capabilities`）在分类页/工具页生效；未知参数类型降级文本 | FR-7 / G6 |
| AC-9 | `CodeEditor` 作为 `box-ui/CodeEditor` 子路径懒加载；构建产物存在 `CodeEditor` 异步 chunk 且入口不静态依赖 CodeMirror；`text/json/xml/yaml/js/python` 语言映射有单测 | FR-8 / G9 |
| AC-10 | Home/Category/Tool 三页视觉切换到新令牌；`hidden` 分类不出现、`coming` 预告保留、`live` 按 group 分组；17 模块回归清单全过 | FR-9 / G8 |
| AC-11 | 能力徽标在模块卡片与工具页正确显示；`platforms` 不含当前端时置灰并标注；不可运行时工具页出现 `CapabilityBanner` 且禁用运行 | FR-10 / G7 |
| AC-12 | 单元测试全绿（`npm run test`）；`check-bundle` 全项通过（入口 ≤ 300KB、chunk ≤ 1MB、CM 不在入口）；新增代码无 `fetch/XHR/WebSocket` | FR-11 / G9 |
| AC-13 | 许可登记：`box-ui/NOTICE.md` 与 `frontend/NOTICE.md` 存在且信息齐全；`plan/01` §9 DEV-6 状态与 README 同步 | G2 / 文档 |

---

## 12. 风险与对策

| 风险 | 影响 | 对策 |
|---|---|---|
| jsdom 无法构造 CodeMirror（`Range.getClientRects` 等缺失） | `CodeEditor` 组件单测受限 | 单测聚焦 `loadLanguage` 映射与可抽纯函数；交互走浏览器手测清单；不为此引 Playwright（DEV-12 再定） |
| CM6 语言包被打进入口 chunk | 入口超 300KB | `box-ui/CodeEditor` 子路径 + 动态 import；`check-bundle.mjs` 门禁；必要时 `manualChunks` 归组 codemirror |
| `vue` 双实例（`box-ui` 自带 vue 导致 provide/inject 失效） | 组件异常 | `box-ui` 仅 `peerDependencies` 声明 vue；不装自己的 vue；`optimizeDeps.exclude` |
| 组件 API 在 DEV-7/8/9 反复改动 | 返工 | props 保持最小集合（受控 + 插槽）；后续 spec 只加不改语义 |
| manifest v2 类型与核心实际输出不一致 | 前端字段永远为空 | 本 spec 不改核心；类型与归一化按 §5 视为**前端契约草案**，DEV-7 起首个修改核心 manifest 的 spec 负责补齐输出并与本草案对齐（偏离记录） |
| 工作区目录 `src/workspaces/` 暂为空 | 无功能影响 | 保留约定目录即可，首个工作台 spec（DEV-7）填充 |
| 旧 `style.css` 类名与新组件样式冲突 | 页面走样 | 旧类名随三个视图重写逐步删除；令牌 `--bg/--accent/--radius` 同名但值更新，重写时以新组件为准 |

---

## 13. 已确认事项（2026-12-17，按建议口径）

> 用户确认按建议口径执行；实施中偏离按「偏离与回流」记录。

| # | 事项 | 拍板结果 |
|---|---|---|
| 1 | spec 文件位置与命名 | 新建 `packages/project/specs/`，文件名 `DEV-6.设计系统与工作台框架.md`；后续 DEV-7..12 同目录同名式 |
| 2 | `jwt/cron/regex` 旧 `result.type` 是否前端映射为 `json-tree` | 映射（不改核心）；如希望核心直接改用新类型名，宜并入首个改 manifest 的 spec 统一做 |
| 3 | `--accent-fg`、`--code-fg` 两个派生令牌 | 接受（原表未列，为实现可读性所必需） |
| 4 | 入口 JS 门禁 300KB raw | 接受；当前基线 110KB，预留 box-ui + 壳的增长 |
| 5 | `box-ui` 先交付 §3.4 首批组件、`Popover/HistoryList` 推后 | 接受（首个消费者出现时加） |

---

## 14. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 plan/01 v2 §9 DEV-6 起草；代码实况核对自 2026-12-17 工作区（17 模块/11 分类/入口 JS 110KB） |
| 2026-12-17 | §13 五项确认，状态 → approved | 用户「按照你的建议继续」；进入 plan 与实施 |
| 2026-12-17 | 状态 → implemented | S1–S9 实施完成：`box-ui` 包 + web 三页重写 + manifest v2 适配；单测 39/39、构建+体积门禁全绿；浏览器冒烟（json/qrcode 运行、⌘K 面板搜索与跳转、主题三态、切工具结果清空）通过；遗留手测：17 模块逐个回归、split 布局（暂无消费者）、桌面壳 |
