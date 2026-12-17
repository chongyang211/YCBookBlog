# DEV-11-A 实施计划（接口调试客户端 · Web 批）

> 状态：`done`（A 批 2026-12-17 完成；B 批待桌面壳就绪另行立项）｜日期：2026-12-17｜依据：`specs/DEV-11.接口调试客户端.md`（§8 八项按建议口径拍板；A 批范围见 spec §1）
> 约束：不改 C ABI；核心 manifest 只增（新增 `api` 分类与 `devtools.curl` 模块）；不 commit/push；B 批（桌面原生 HTTP/multipart/OAuth2/Postman·OpenAPI/Capacitor）待桌面壳就绪另行立项。

## 1. 设计概述

- **核心**：`core/src/modules/devtools/curl.cpp`——`devtools.curl`（op=parse：curl 常用旗标子集（-X/-H/-d 系列/-u/-I/-L/-A/-e/--compressed）+ 引号切分 + 多 `-d` 拼接 + auth 识别 + 未知旗标中文报错；op=gen：curl/JS fetch/Python requests 三语言片段，转义正确）。k_categories 新增 `api` 分类 live（plan 预告「multipart 上传（桌面）/OAuth2（桌面）」）。
- **box-bridge**：`net.http.request` payload 增 `body`（cors 模式生效；GET/HEAD 带体 → INVALID；probe 忽略）。
- **apps/web**：`host/registry.ts` 追加宿主模块 `api.request`（impl:host，capabilities: net.http.request，ui.workspace: api-client）+ `hostInvoke` 分派（表单态→请求对象）；`workspaces/api-client/{store,interpolate,snippet}.ts`（localStorage 三 key + `{{var}}` 插值 + 核心 gen 调用）；`ApiClient.vue` 三区工作台（集合/历史侧栏 │ 请求构建 │ 响应区，复用 http-response 口径）；workspaces-register 注册；api 分类页合规/CORS 提示常驻。

## 2. 改动范围

| 文件 | 动作 |
|---|---|
| core/src/modules/devtools/curl.cpp | ★ 新增 |
| core/tests/curl_test.cpp | ★ 新增 |
| core/src/abi/box_api.cpp | ★ k_categories 增 `api` 分类 |
| core/CMakeLists.txt | ★ 接线 |
| core/tests/abi_test.cpp | ★ 分类数 11→12 |
| frontend/packages/box-bridge/src/host-bridge.ts | ★ net.http.request 增 body |
| frontend/apps/web/tests/unit/host-bridge.test.ts | ★ body 用例 |
| frontend/apps/web/src/host/registry.ts | ★ api.request 模块 + 分派 |
| frontend/apps/web/src/workspaces/api-client/{store,interpolate,snippet}.ts | ★ 新增 |
| frontend/apps/web/src/workspaces/ApiClient.vue | ★ 新增 |
| frontend/apps/web/src/registry/workspaces-register.ts | ★ 注册 api-client |
| frontend/apps/web/tests/unit/{api-client,host-registry}.test.ts | ★ 新增/更新 |
| src-tauri / C ABI | 无改动（B 批另行立项） |

## 3. 实施步骤

| 步骤 | 内容 | 验证 |
|---|---|---|
| C1 | devtools.curl（parse/gen/往返）+ k_categories api + CMake + abi_test 同步 | ctest（边界向量） |
| C2 | ctest 全绿 + wasm 重建 | ctest 全绿 + 体积记录 |
| F1 | host-bridge body 扩展 + 测试 | vitest |
| F2 | api.request 宿主模块 + api-client {store,interpolate,snippet} + vitest | vitest |
| F3 | ApiClient.vue 三区工作台 + 注册 + 合规/CORS 提示 | vitest |
| F4 | npm test + build 门禁全绿 | 输出记录 |
| V | 浏览器冒烟（真实网络）+ 文档回写 + 记忆 + 摘要 | — |

## 4. 关键实现口径

- **curl parse**：token 切分支持单引号（POSIX 无转义）、双引号（`\"` 转义）、无引号；`$(`、反引号、管道 → 报错；`--flag=value` 分离；`-d/--data/--data-raw/--data-binary` 多段按 curl 语义 `&` 拼接且隐含 POST（显式 -X 覆盖）；`--data-urlencode` 值做 percent 编码后同规则拼接；`-u user:pass` → auth{type:basic}（pass 可空）；`-I` → HEAD；`-A/-e` 转 headers；`--compressed` 忽略并记 notes；多 URL 报错；query 从 URL 拆出为键值数组（%XX 解码）。Authorization 头原样保留在 headers，`-u` 不重复生成该头。
- **curl gen**：单引号 shell 转义（`'` → `'\''`）；fetch 模板转义（`\ " ` ${ `）；python 三引号转义；auth basic 还原为 `-u` / `Authorization: Basic base64(user:pass)`（核心内实现 mini base64）；query 合并回 URL（无 query 时原样）。
- **net.http.request body**：仅 cors 模式读取；GET/HEAD + body → INVALID「GET/HEAD 请求不能携带请求体」；fetch init `body` 直传（字符串）。
- **表单 → 请求对象**：Query 表（启用/禁用行）与 URL query 合成；Auth Basic → `Authorization: Basic base64(u:p)`（前端 btoa）、Bearer → `Authorization: Bearer <token>`、API Key → header 名或 query 参数；raw JSON 自动补 `Content-Type: application/json`（用户显式声明则不覆盖）；form-urlencoded → body `k=v&...`（encodeURIComponent）+ `Content-Type: application/x-www-form-urlencoded`。
- **环境插值**：正则 `/\{\{\s*([\w.-]+)\s*\}\}/g`，作用于 URL/query 表/headers 值/auth/body；未定义变量收集提示不阻塞。
- **存储**：`tb.api.collections`（≤200 请求）、`tb.api.environments`（多环境组 + 激活 id）、`tb.api.history`（≤50，仅 {ts,method,url,status,elapsed_ms}，不含 headers/body，可清空/单删）；导出 JSON 前警告含令牌。
- **响应区**：组装 `{status, statusText, timeMs, size, headers(数组), body}` 复用 http-response 渲染口径；错误（HostCallError）红条展示 message+hint。
- **合规提示**：api 分类页与工作台常驻轻提示（仅限自有或已授权目标；Web 端受 CORS 限制）。

## 5. 风险与应对

- 核心无 base64：curl.cpp 内实现 mini base64（约 25 行，static），避免跨模块依赖。
- fetch 不允许 GET/HEAD 带 body：bridge 层前置校验报 INVALID，工作台侧 UI 禁用体编辑（GET/HEAD 时）。
- httpbin.org 偶发限流：冒烟备选 jsonplaceholder / postman-echo.com；错误提示如实。
- localStorage 容量：集合上限 200 请求 + 超限拒绝并提示；历史/环境量小。

## 6. 完成定义（DoD）

1. ctest 全绿（curl_test + 既有 164 例不回归）；wasm 重建体积记录。
2. `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨）。
3. 浏览器冒烟（真实网络）：GET/POST + Auth + 环境变量请求、curl 导入回填发送、代码片段三语言、集合/环境导出导入往返、CORS 错误提示、历史脱敏。
4. 文档同步：README、plan/01 §9 DEV-11 行（标注 A 完成/B 待桌面壳）、spec §9、全局记忆。
