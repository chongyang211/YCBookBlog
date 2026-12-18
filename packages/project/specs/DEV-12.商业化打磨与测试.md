# 百宝箱 · DEV-12 商业化打磨与测试 Spec

> 状态：`implemented`（2026-12-18，A 批实施完成；B 批 e2e/桌面兼容待 Playwright 与桌面壳另行立项）｜日期：2026-12-18｜阶段：V2-G｜预估：0.5–1 周
> 上游：`plan/01.开发工具设计方案.md` §5.5（交互与可访问性规范）/ §5.6（首次体验与打磨）/ §8 V2-G / §9 DEV-12 / §10.2（质量与性能指标）/ §11-10、§11-12
> 前置：DEV-6（box-ui/设计系统）、DEV-7..11（全部工作台与宿主模块）均已实施。
> 约束：不改 C ABI（本期不触碰核心）；不引入新外部依赖除非明示拍板（Playwright 等见 §8）；不 commit/push。

---

## 1. 环境约束与范围切分（先读）

DEV-12 是 **V2 的收尾打磨阶段**：不新增核心模块、不新增分类，全部工作在 `frontend/apps/web` 与 `frontend/packages/box-ui`。桌面壳（Tauri）仍无工具链，凡依赖桌面壳验证的项（如 WebView 对比度实测、多端兼容矩阵）只做 Web 侧可验证的部分。

**现状侦察结论（2026-12-18 代码实况，证据为文件:行）**：
- **设置页**：无 `/settings` 路由、无设置视图；`store.ts:8-12` 注释明确留到后续；`CategoryView.vue:65` 「正式版的设置页可开启」是唯一预告文案。
- **数据管理**：localStorage 共 7 个 `tb.*` key（theme / jsonlab.history / qrstudio.history / network.history / api.collections / api.environments / api.history），各自散落读写、无统一封装、无版本/迁移；**无全量导出/清除入口**（仅各工作台局部清历史 + api-client 局部导出导入）。
- **i18n**：完全没有（无 vue-i18n、无 locale 文件）；`index.html:2` 固定 `lang="zh-CN"`，文案硬编码中文。
- **响应式**：仅 4 处 `@media`（AppShell 1199/767、ApiClient 960、base.css reduced-motion）；移动端 burger/底部 Tab 已有，但 **底部 Tab 的「搜索」按钮实际开抽屉而非命令面板**（`AppShell.vue:88`，bug）。
- **可访问性**：aria/role 约 70 处、焦点环与 reduced-motion 已有；缺口=①工作台原生 `<textarea>`/`<select>` 多数无 label 关联（QrStudio/SecurityLab/ApiClient/DnsLab）；②box-ui `Input/Textarea/Select` 单根是 `<label>`，外部 `aria-label` 等属性落到 label 层而非内部控件；③`Button` 无内置 `aria-busy`；④`JsonViewer`/`RawViewer` 的 `<pre>` 无区域标签。
- **性能**：CodeEditor/CodeMirror 懒加载 + 体积门禁已达标；JsonLab/CodecLab >2MB 走 Worker 已有；**`JsonViewer` 对整段文本同步 `highlight()` + v-html，无截断无虚拟化**（`JsonViewer.vue:9`）；`JsonTree` 每层截断 200 但 `buildTree` 整树预构建（`json-tree.ts:31-43`）。
- **快捷键**：`useHotkeys.ts` 有 ⌘K 与 `/`，但 `onBeforeUnmount` 为空、卸载不清理（`useHotkeys.ts:55-57`）；无快捷键帮助面板。
- **测试**：vitest 16 文件 136 例，几乎全为纯逻辑（组件级仅 renderers 3 例）；**无 e2e/冒烟脚本**（scripts 仅 dev/build/test/check:bundle/preview）。

据此范围切两批：
- **A 批（本期，Web 可全验证）**：设置页与数据导出清除、a11y 补齐、响应式修补、性能护栏、快捷键修复、组件级测试 + 手动冒烟。
- **B 批（不做，另行立项或 P2）**：Playwright e2e 自动化（新依赖）、紧凑密度模式（plan P2）、自定义主题色（plan/01 §11-10 P2）、IndexedDB 迁移、i18n 文案集中化（见 §8-1）、桌面壳兼容矩阵。

## 2. 目标与非目标

### 2.1 目标（DEV-12-A）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 设置页：`/settings` 路由 + AppShell 桌面/移动入口；主题切换（复用 ThemePreference）；「数据只存在本机」隐私说明 | vitest + 冒烟 |
| G2 | 数据导出与清除：全量导出（7 个 `tb.*` key 合并为单一 JSON，`version 1`，含各工作台历史/集合/环境/主题）；全量清除（Modal 二次确认）；导出含敏感项（api 集合 auth、环境变量）时明示警告 | vitest（往返/合并）+ 冒烟 |
| G3 | 可访问性补齐：box-ui 表单控件支持外部属性直达内部控件；工作台原生 textarea/select 补 label 关联；Button 补 `aria-busy`；JsonViewer/RawViewer `<pre>` 补区域语义；tokens 对比度审计（AA ≥ 4.5:1） | vitest（mount 断言属性落点）+ 审计记录 |
| G4 | 响应式修补：底部 Tab「搜索」指向命令面板（修 `AppShell.vue:88`）；七个工作台 <768px 小屏通查（布局不溢出、核心流程可走通） | 冒烟（浏览器缩窗） |
| G5 | 性能护栏：`JsonViewer` 大文本阈值降级（超过阈值不做正则高亮、提示已降级）；`JsonTree` 预构建节点数上限保护；既有 2MB Worker 阈值回归确认 | vitest（阈值分支）+ 大文本冒烟 |
| G6 | 快捷键修复与帮助：`useHotkeys` 卸载清理实现；`?`（非输入态）打开快捷键帮助 Modal（列出 ⌘K、/、Esc、Mod-Enter 等） | vitest + 冒烟 |
| G7 | i18n 预留（最小口径）：不引入 i18n 框架、不做文案集中化；仅确认 `html lang` 动态正确、日期/数字走 `toLocale*`，在 spec 记录「后续若做多语言的技术入口」（见 §8-1 拍板） | 代码审 |
| G8 | 测试补齐：box-ui 关键组件 mount 级测试（Button/Input/Modal/Tabs/Switch/EmptyState/ErrorPanel）；设置页数据管理 store 单测；全量 vitest + build 门禁全绿 | vitest + build |

### 2.2 非目标（B 批/P2/不做）

- Playwright / Cypress e2e 自动化（新依赖，见 §8-3）
- 紧凑密度模式、自定义品牌主题色（plan P2）
- i18n 文案集中化与多语言切换（本轮只留入口，见 §8-1）
- IndexedDB 迁移、`navigator.storage.persist()`（P2）
- 桌面壳（Tauri）设置同步、多端兼容矩阵实测（待 Rust 工具链）
- 收集遥测/账号体系（**不做**，plan §10.3）

## 3. 现状与差距（2026-12-18 代码实况）

| 层 | 现状 | DEV-12-A 动作 |
|---|---|---|
| 路由 | `/`、`/c/:id`、`/t/:id`、兜底 redirect | 增 `/settings` |
| 设置存储 | 仅 `tb.theme`（theme.ts 自管） | 增统一 `settings.ts`（`tb.settings`，version 1；theme 读写继续走 theme.ts，设置页只调它） |
| 数据 key | 7 个 `tb.*` 散落，各自 try/catch | 全量导出/清除按 key 清单枚举（`DATA_KEYS` 常量集中登记），不改各工作台内部读写 |
| box-ui 表单控件 | Input/Textarea/Select 单根 `<label>`，外部 attrs 落 label 层 | attrs 透传修正（见 §4.2） |
| Button | disabled + spinner aria-hidden；无 aria-busy | 补 `aria-busy` |
| useHotkeys | bindings 模块级、卸载不清理 | 改为实例级注册/注销；`?` 帮助 |
| JsonViewer | 无截断全量高亮 | 阈值降级（见 §4.3） |
| 测试 | 136 it 纯逻辑为主 | 组件 mount 测试 + 设置 store 测试 |

## 4. 总体设计

### 4.1 设置页与数据管理（G1/G2）

```text
frontend/apps/web/src/views/SettingsView.vue      # ★ 设置页
frontend/apps/web/src/settings/data-keys.ts       # ★ DATA_KEYS 常量 + 全量导出/清除/导入
frontend/apps/web/src/settings/README 不需要——逻辑薄，测试入 tests/unit/settings.test.ts
```

- 路由 `{ path: '/settings', name: 'settings', component: SettingsView }`；AppShell 左栏与移动 Tab 增「设置」入口（对齐 plan/01 §5.3 信息架构：桌面左栏 Logo/分类/收藏/历史/设置，移动底部 Tab）。
- 页面分区：①外观（ThemeToggle 复用）②数据（导出全部 / 导入 / 清除全部 + 各 key 单项清除与条目计数）③关于（版本、模块数、隐私说明「数据只存在本机，无账号无云端无遥测」）。
- 导出格式：`{version: 1, exported_at: ISO, data: { "<tb.xxx>": <原值> }}`；导入合并语义=按 key 整体覆盖（§8-2 拍板：导出文件即本机整包快照）。
- 清除：Modal 二次确认（列出将删除的 key 与条目数）；`tb.theme` 清除后回默认 auto。
- 敏感警告：导出前若 `tb.api.collections`/`tb.api.environments` 非空，提示「包含接口集合与环境变量（可能含令牌/密钥），请妥善保管导出文件」。

### 4.2 box-ui 表单控件 a11y 透传（G3）

- `Input/Textarea/Select`：组件根是 `<label>`，外部 `class`/`data-*` 保留落 label，**交互属性**（`aria-label`、`aria-describedby`、`title`、`name`、`placeholder` 之外的 a11y attrs）需直达内部控件。实现：显式声明常用 a11y props 或 `useAttrs()` 拆分转发（实现细节 plan 阶段定，spec 只约束行为：**外部 aria-* 必须出现在内部控件元素上**）。
- `Button`：`loading` 时输出 `aria-busy="true"`。
- `JsonViewer/RawViewer`：`<pre>` 包一层带 `role="region"` + `aria-label`（取 prop `label`，默认「结果」）。
- 工作台原生控件补齐：各工作台 `<textarea>`/`<select>` 加 `aria-label`（或包进 `<label>` 文本）；`QrStudio/SecurityLab/ApiClient/DnsLab` 四处。
- 对比度审计：对 tokens.css 全部 文字/底色 组合跑对比度脚本（node 一次性脚本即可，不进构建），产出审计记录（低于 4.5:1 的组合列出并调整令牌）；深色缺省 `--code-bg/--code-fg` 覆盖补齐。

### 4.3 性能护栏（G5）

- `JsonViewer` 增阈值（§8-4 拍板 `512KB`）：超过则跳过 `highlight()` 直接 `textContent` 渲染 + 顶部提示「文本过大，已关闭高亮」；阈值常量导出便于测试。
- `JsonTree` `buildTree` 增总节点上限（建议 20000，超限停止展开深层并标记 truncated）；上限常量导出。
- 回归确认：>2MB 输入在 JsonLab/CodecLab 走 Worker 不阻塞（已有，列入冒烟）。

### 4.4 快捷键（G6）

- `useHotkeys` 重构：`register(binding, handler)` 返回注销函数；组件 `onBeforeUnmount` 成对注销（修现 bug）；全局仍保留 ⌘K 与 `/`。
- 新增 `?`（shift+/，非输入态）打开快捷键帮助 Modal；帮助内容=静态清单（⌘K 命令面板、/ 搜索、? 帮助、Esc 关闭弹层、Mod-Enter 运行/发送、方向键调整分栏）。

### 4.5 i18n 预留最小口径（G7）

- 本轮动作：`index.html` lang 保持 zh-CN；检查 `toLocaleString`/`toLocaleTimeString` 使用处一致；spec 记录技术入口=「若后续做多语言，引入 vue-i18n + 以 `src/locales/` 为根，本期不做文案抽取」。零代码改动的可能性大，主要是把口径写死，防止后续误以为有 i18n 基建。

## 5. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | `/settings` 路由 + AppShell 桌面/移动入口；外观/数据/关于三分区 | G1 |
| FR-2 | 全量导出（version 1 单 JSON，7 key 合并）+ 导入 + 敏感项警告 | G2 |
| FR-3 | 全量清除（二次确认，列出 key 与条目数）+ 单项清除 | G2 |
| FR-4 | 隐私说明常驻设置页（数据只存本机/无遥测/无账号） | G1 |
| FR-5 | box-ui Input/Textarea/Select 外部 aria 属性直达内部控件；Button aria-busy | G3 |
| FR-6 | JsonViewer/RawViewer 区域语义 + 工作台原生控件 label 补齐 | G3 |
| FR-7 | tokens 对比度 AA 审计并修复不达标组合；深色补 --code-bg/--code-fg 覆盖 | G3 |
| FR-8 | 底部 Tab 搜索按钮指向命令面板；七工作台 <768px 通查修补 | G4 |
| FR-9 | JsonViewer 高亮阈值降级 + JsonTree 预构建上限 | G5 |
| FR-10 | useHotkeys 注册/注销配对；`?` 帮助 Modal | G6 |
| FR-11 | box-ui 组件 mount 测试 + settings/data-keys 单测 + 全量测试与门禁全绿 | G8 |

## 6. 测试点

### 6.1 前端单测（Vitest）

- `settings/data-keys`：导出格式（version/7 key 合法 JSON）、导入合并（覆盖 or 合并按拍板）、清除（key 清单逐个清、theme 回默认）、敏感警告触发条件
- box-ui mount：Button aria-busy、Input 外部 aria-label 落内部控件、Modal 焦点陷阱回归、Switch role、Tabs aria-selected、EmptyState/ErrorPanel 渲染
- JsonViewer 阈值：阈值上下分支（大文本跳过高亮）；JsonTree 上限截断标记
- useHotkeys：注册/注销配对（多次 mount/unmount 无残留监听）、`?` 触发、输入态不触发

### 6.2 冒烟（手动清单）

- 设置页：主题切换生效并持久化；导出→清空→导入→各工作台数据恢复；清除全部二次确认
- 移动缩窗（~400px 宽）：首页/分类/工具页/设置页布局不溢出；底部 Tab 搜索打开命令面板
- a11y 抽查：Tab 键走通 json-lab 核心流程（输入→运行→复制）；Modal Esc 关闭与焦点回归
- 大文本：>512KB JSON 粘贴进 JsonLab 结果区降级提示；10MB 格式化走 Worker 不卡输入（plan §11-12 口径实测记录）

## 7. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | `npm run test` 全绿（含新增组件/设置测试）；`npm run build` 门禁全绿（入口不回涨、CodeMirror 不进入口） | G8 |
| AC-2 | 设置页冒烟：导出→清除→导入往返一致；主题持久化；隐私说明可见 | G1/G2 |
| AC-3 | 对比度审计记录在案（AA 达标或逐项修复说明） | G3 |
| AC-4 | Tab 键可完成 json-lab 与 api-client 核心流程（输入→发送→复制） | G3 |
| AC-5 | 底部 Tab 搜索打开命令面板；<768px 七工作台无布局溢出 | G4 |
| AC-6 | 大文本降级提示生效；既有 2MB Worker 路径回归通过 | G5 |
| AC-7 | 文档同步：README、plan/01 §9 DEV-12 行、spec 修订记录、全局记忆 | — |

## 8. 已确认事项（2026-12-18，按建议口径）

| # | 事项 | 拍板结果 |
|---|---|---|
| 1 | i18n 本轮口径 | **不引入 vue-i18n、不做文案集中化**，仅写死技术入口与 lang 纪律（§4.5） |
| 2 | 导入合并语义 | **按 key 整体覆盖**（导出文件即本机整包快照，避免与 api-client 局部导入的合并语义混淆） |
| 3 | Playwright e2e | **本轮不引入**（新依赖+浏览器二进制，手动冒烟清单先顶），列为 B 批 |
| 4 | JsonViewer 高亮阈值 | **512KB** |
| 5 | 快捷键帮助面板 | **做**（轻量 Modal + 静态清单） |
| 6 | 紧凑密度/自定义主题色 | 不做（plan P2） |
| 7 | 对比度脚本是否入库 | **一次性脚本不入库**，审计结果写入 spec 修订记录 |

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿（draft） | 依据 plan/01 §8 V2-G / §5.5-5.6 / §10.2 与 2026-12-18 代码侦察（现状证据见 §1）起草；范围切分 A/B 两批；§8 七项待拍板 |
| 2026-12-18 | §8 七项确认，状态 → approved | 用户「继续」按建议口径拍板（i18n 最小口径/导入整体覆盖/Playwright 不引入/阈值 512KB/帮助面板做/紧凑密度不做/审计脚本不入库）；进入 plan 与实施（A 批） |
| 2026-12-18 | 状态 → implemented（A 批） | A 批实施完成：①设置页 `/settings`（外观/数据/关于三分区）+ `settings/data-keys.ts`（7 key 登记、整包导出 version 1、按 key 整体覆盖导入、二次确认清除、敏感导出警告）+ AppShell 左栏/抽屉/底部 Tab 设置入口；②a11y：Input/Textarea/Select 增 ariaLabel 直达内部控件、Button aria-busy、JsonViewer/RawViewer region 语义、QrStudio/ApiClient 12 处原生控件补 aria-label（JsonLab/CodecLab/SecurityLab/DnsLab 复核已在 label 包裹内无需改）；③对比度审计：11 项低于 AA——浅色 `--text-muted` #667085→**#5E6A7E**（on surface-2 4.48→4.92），新增浅色语义文字变体 `--success-text:#067647`/`--warning-text:#B54708`/`--danger-text:#B42318`（深色沿用亮色），21 处文字前景换用 text 变体（border 场景保留原色），dark accentFg 按真实令牌 #0B1020 复核 6.35 PASS（审计脚本曾误填 #FFFFFF）；复跑 ALL PASS；④性能：JsonViewer 高亮阈值 512KB 降级（HIGHLIGHT_LIMIT 导出）、JsonTree 预构建上限 20000（NODE_LIMIT 导出，超限层 truncated=条目数）；⑤快捷键：useHotkeys 重构注册/注销配对（修卸载不清理）、`?` 帮助 Modal（HelpHost）；⑥响应式：底部 Tab「搜索」修为打开命令面板（palette.ts 总线）；⑦测试：vitest 159/159（+23：settings 10/a11y 13），build 门禁入口 282.9KB ≤300KB。教训：①SFC script setup 不能 export 常量（thresholds.ts 抽出）；②深度优先构建下链式结构超限时深层已建完省不掉节点，NODE_LIMIT 测试须用「宽根+子数组」结构（且注意根层 CHILD_LIMIT=200 先截断）；③VTU 下 expose 的对象经 w.vm 取不到，测试用闭包注入；④Modal 无 footer slot，确认按钮放默认 slot |
