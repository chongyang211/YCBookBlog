# DEV-7 实施计划（JSON 实验室）

> 状态：`in-progress`｜日期：2026-12-17｜依据：`specs/DEV-7.JSON实验室.md`（approved，§8 九项按建议口径拍板）
> 约束：不改 C ABI；核心 manifest 输出只增不改；不 commit/push。

## 1. 设计概述

- 核心：`box::Module` 增可选 `ui_json`（聚合默认 nullptr，manifest 组装时 emit `ui` 字段）；`devtools.json` 声明 `ui.workspace = "json-lab"` 并补 stats `nodes` 总节点数；新增 `devtools.json.path`（JSONPath 子集）与 `devtools.json.convert`（YAML/TOML/XML/CSV/QueryString 互转，warnings 机制）。
- vendor：toml++ v3.4.0（单头）、pugixml v1.15（src+头）、yaml-cpp 0.8.0（include+src）已入库 `core/third_party/`；构建接线 CMakeLists.txt 与 scripts/build-wasm.sh。
- 前端：ToolView 补 workspace 分派分支（`resolveWorkspace`）；新增 `workspaces/JsonLab.vue`（操作 tab 分派 / 结果 tab / 示例 / 历史 / worker / Ajv）；注册表挂 `json-lab`；Ajv 经 npm 动态 import 懒加载；check-bundle 门禁已全局 ≤1MB 无需改。

## 2. 改动范围（仓库 `packages/project`）

| 文件 | 动作 |
|---|---|
| core/third_party/{tomlplusplus,pugixml,yaml-cpp} | ★ 新增（已入库） |
| core/third_party/NOTICE.md | 登记 3 库来源/版本/许可 |
| core/src/abi/registry.hpp | `Module` 增 `ui_json` 字段 |
| core/src/abi/box_api.cpp | build_manifest emit `ui` |
| core/src/modules/devtools/json.cpp | ui_json + stats `nodes` |
| core/src/modules/devtools/json_path.cpp | ★ 新模块 |
| core/src/modules/devtools/json_convert.cpp | ★ 新模块 |
| core/CMakeLists.txt | 3 库源码 + 2 模块 + 2 测试 TU |
| scripts/build-wasm.sh | SOURCES 增 pugixml.cpp + yaml-cpp src/*.cpp |
| core/tests/json_path_test.cpp / json_convert_test.cpp | ★ |
| core/tests/json_test.cpp | stats nodes 断言 |
| frontend/apps/web/src/views/ToolView.vue | workspace 分派分支 |
| frontend/apps/web/src/workspaces/JsonLab.vue + json-lab/* | ★ 工作台 |
| frontend/apps/web/src/registry/index.ts（renderers 注册处） | 挂 json-lab |
| frontend/apps/web/tests/unit/jsonlab*.test.ts | ★ |
| frontend/apps/web/package.json | + ajv / ajv-formats |

## 3. 实施步骤

| 步骤 | 内容 | 验证 |
|---|---|---|
| C1 | NOTICE.md 登记三库 | 目视 |
| C2 | registry.hpp/box_api.cpp ui_json；json.cpp ui+nodes | 编译 |
| C3 | json_path.cpp（tokenizer+match） | box_tests |
| C4 | json_convert.cpp（五格式+warnings） | box_tests |
| C5 | CMakeLists/build-wasm.sh 接线 + 测试 TU | `cmake -S core -B core/build && cmake --build core/build && ctest` |
| C6 | wasm 重建（scripts/build-wasm.sh） | 脚本 OK + 体积记录 |
| F1 | ToolView workspace 分派 + json-lab 注册 | vitest/build |
| F2 | JsonLab.vue（tab 分派/示例/历史/CodeEditor） | vitest |
| F3 | worker（>2MB，worker 内 wasm 实例）+ Ajv 懒加载 | vitest/build 门禁 |
| F4 | npm i ajv ajv-formats；Vitest 用例 | `npm run test` |
| V | `npm run test` / `npm run build` 全绿 | 门禁输出 |
| D | README/plan01 §9/spec §9/plan done/记忆 | 文档核对 |

依赖：C1→C5；C2→C5；C3/C4→C5→C6；F1→F2→F3/F4→V；D 收口。

## 4. 关键实现口径（spec §3.3/§8 已拍板的落地细化）

- JSONPath 子集：`$`、`.k`/`['k']`、`*`、`..k`、`[n]`/`[n,m]`/`[*]`、`[?(@.k>v)]` 数值/字符串比较与 `&&` 组合、单独 `@.k` 存在性判断；不支持语法报错含偏移；limit 默认 200（1–1000 钳制）。
- 互转：null→TOML 跳过+warning；混合类型数组→TOML 跳过+warning；XML 属性 `@k`/文本 `#text`/同名子元素成数组；CSV 单元格嵌套值 JSON 字符串化（warning 一次）；CSV 单元格推断 number/bool/null；QS 数组重复键、嵌套对象 JSON 字符串化；日期时间标量→字符串；数字整数/浮点分型保真。
- YAML 读写走 yaml-cpp Node（保插入序）；标量推断 try int→double→bool→null→string。
- worker：`new Worker(new URL('./json-lab/box.worker.ts', import.meta.url), {type:'module'})`，worker 内 `WasmBox.load(factory, BASE_URL+'wasm/')` 单例；>2MB 文本经 worker，10s 超时报错。
- Ajv：`import('ajv/dist/2020')` + `import('ajv-formats')`，draft 2020-12 常用关键字；不支持关键字提示。

## 5. 风险与应对

- yaml-cpp/toml++ 编译告警或 wasm 体积增量：构建脚本对 vendor 不开 -Wextra（wasm 侧本无）；体积实测记录，超预算按 spec §8.3 顺序砍。
- pugixml 异常：-fexceptions 已全局开启，无需额外宏。
- worker 内 BASE_URL：vite 对 worker 模块同样注入 import.meta.env；wasm 定位与 loader.ts 同式。
- vitest worker 代码路径：worker 模块仅做动态 import 边界，单测 mock 分派阈值，不真开 worker。

## 6. 完成定义（DoD）

1. 核心 ctest 全绿（含新增 2 TU）；wasm 重建成功并记录体积。
2. `npm run test` 全绿；`npm run build` 全绿（入口不回涨，Ajv/worker chunk ≤1MB 自动被门禁覆盖）。
3. 浏览器手测：lab 十类操作抽样、示例/历史、worker 10MB 样例。
4. 文档同步：README、plan/01 §9 DEV-7 行、spec §9 修订记录、全局记忆。
