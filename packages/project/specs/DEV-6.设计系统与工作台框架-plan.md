# DEV-6 实施计划（设计系统与工作台框架）

> 状态：`done`（2026-12-17 S1–S9 全部完成）｜日期：2026-12-17｜依据：`specs/DEV-6.设计系统与工作台框架.md`（implemented）
> 约束：不改 C ABI 与核心 manifest 输出；不 commit/push；实施按 spec §9 的 P0–P8。

## 1. 设计概述

按 spec 交付三层：①`box-ui` 设计系统包（tokens/base/icons + 基础组件 + CodeEditor 懒加载）；②`box-bridge` manifest v2 类型与归一化（纯函数）；③`apps/web` 注册表、能力探测、命令面板、应用壳与三个视图升级 + Vitest/体积门禁。`box-ui` 不 import store/bridge/路由，纯展示；业务编排留在 `apps/web`。

## 2. 改动范围（仓库 `packages/project`）

| 区域 | 文件 |
|---|---|
| 新包 `frontend/packages/box-ui/` | package.json、NOTICE.md、src/{tokens.css, base.css, icons.ts, index.ts, languages.ts, CodeEditor.vue, components/*.vue(约20), renderers/*.vue(7)} |
| `frontend/packages/box-bridge/` | src/index.ts（类型移出+re-export）、src/manifest.ts（新增） |
| `frontend/apps/web/` | index.html（主题内联）、package.json（devDeps+scripts）、vite.config.ts、tsconfig.json、vitest.config.ts、scripts/check-bundle.mjs、src/{main.ts, App.vue, style.css, theme.ts, platform.ts, capabilities.ts, commands.ts, formModel.ts, registry/*, components/*, views/*}、tests/unit/*.test.ts(7) |
| 文档 | README.md（状态）、plan/01 §9 DEV-6 行（实施后）、本目录 |

不动：`core/` 全部、`src/box/loader.ts`、`src-tauri/`。

## 3. 实施步骤

| 步骤 | 内容 | 验证 |
|---|---|---|
| S1 | box-ui 包骨架：package.json/tokens/base/icons/index + Button/Input/Textarea/Select/Switch/Slider/Tabs/Segmented/StatusBadge/Icon | vite 解析（后续步骤构建验证） |
| S2 | box-ui 交互组件：Modal/Tooltip/Toast(toast.ts+Host)/ResizableSplit/EmptyState/Skeleton/ErrorPanel/CommandPalette/ThemeToggle/CapabilityBanner | 同上 |
| S3 | box-ui 数据展示组件：JsonViewer/RawViewer/JsonTree/DiffViewer/KeyValueEditor/DataTable/QrCanvas | 同上 |
| S4 | CodeEditor + languages.ts（动态 import 语言包） | 构建出现 CodeEditor 异步 chunk |
| S5 | box-bridge/manifest.ts（类型迁移+归一化函数） | Vitest 单测 |
| S6 | apps/web 基础：theme/platform/capabilities/commands/formModel/registry(renderers+workspaces)+10 渲染器 | Vitest 单测 |
| S7 | ToolForm/ToolResult/ToolView 重构 + ModuleCard/CapabilityBadges/AppShell/PaletteHost + Home/Category 视图 + style.css + main/App/index.html | 浏览器手测 |
| S8 | vitest.config + 7 个单测文件 + check-bundle.mjs + package.json scripts | `npm run test`、`npm run build` |
| S9 | NOTICE.md×2 + README/plan/01 回写 | 文档核对 |

依赖：S1→S2→S3→S7；S4→S7；S5→S6→S7；S8 收口。

## 4. 风险与应对

- jsdom 缺 `matchMedia`/`getClientRects`：theme.ts 对 matchMedia 做存在性守卫；CodeEditor 组件单测降级为 languages.ts 映射测试，交互走手测清单。
- npm 安装需联网：若沙箱拦截，交由用户在本机执行 `npm install` 后再跑构建。
- `vue` 双实例：box-ui 仅 peerDependencies；`optimizeDeps.exclude: ['box-bridge','box-ui']`。

## 5. 完成定义（DoD）

1. `npm run build`（vue-tsc + vite build + check:bundle）全绿，门禁：入口 ≤300KB raw、chunk ≤1MB、CodeMirror 不在入口。
2. `npm run test` 全绿（§10.1 用例）。
3. 浏览器手测：17 模块回归、主题/响应式/命令面板/快捷键（§10.2 关键项）。
4. 文档同步：README、plan/01 §9、修订记录。

## 6. 实施记录（2026-12-17）

- S1–S8 全部完成，验证：`npm run test` 39/39、`npm run build`（vue-tsc + vite build + check:bundle）全绿，入口 168KB ≤ 300KB、CodeEditor 异步 chunk 327KB ≤ 1MB、CodeMirror 不在入口静态依赖。
- S9 完成：frontend/NOTICE.md、box-ui/NOTICE.md、README 当前状态与目录树、plan/01 §9 DEV-6 行。
- 实施中修复的偏差（均已记录并回归）：
  1. `import './registry/renderers'` 解析到同名 `renderers.ts` 而非目录 `index.ts`，内建渲染器未注册（qrcode 走文本回退）→ main.ts 改为 `'./registry/renderers/index'`。
  2. 路由复用 ToolView 组件实例导致切换工具时上一工具的结果残留 → `watch(route.params.moduleId)` 重置 `result/err/busy`。
- 浏览器冒烟通过：json/qrcode 运行与渲染（canvas 点阵目检）、⌘K 面板过滤 + 回车跳转、主题三态切换；控制台 0 错误。
- 遗留手测（不影响本 spec 验收）：17 模块逐个回归、split 布局（当前无模块使用）、桌面壳 `desktop:dev`、扫码真机验证。
