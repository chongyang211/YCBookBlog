# frontend NOTICE —— 前端第三方依赖许可登记

## npm 依赖（版本以 frontend/package-lock.json 实锁为准）

| 依赖 | 许可 | 用途 | 引入位置 |
|---|---|---|---|
| vue / vue-router | MIT | 应用框架与路由 | apps/web |
| @tauri-apps/api / @tauri-apps/cli | MIT / Apache-2.0 | 桌面壳桥接 | apps/web |
| CodeMirror 6 系列（@codemirror/*） | MIT | 代码编辑器 | packages/box-ui（详见 box-ui/NOTICE.md） |
| vitest / @vue/test-utils / jsdom | MIT | 前端单测 | apps/web（devDependencies） |

## 图标

- Lucide 风格内联 SVG（ISC），手工近似摘录，见 `packages/box-ui/NOTICE.md`

## 懒加载约定

- CodeMirror 语言包只经 `box-ui/CodeEditor` 子路径动态 `import()`，不进入口 chunk；
  体积门禁见 `apps/web/scripts/check-bundle.mjs`。
