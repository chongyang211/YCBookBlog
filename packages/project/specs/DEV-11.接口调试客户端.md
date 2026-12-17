# 百宝箱 · DEV-11 接口调试客户端 Spec

> 状态：`implemented`（2026-12-17，A 批 Web 侧实施完成；B 批桌面原生待 Rust 工具链另行立项）｜日期：2026-12-17｜阶段：V2-F｜预估：1–1.5 周
> 上游：`plan/01.开发工具设计方案.md`（v2，approved）§3.4（hybrid）/ §3.6（api 新分类）/ §4.5（接口调试族）/ §8 V2-F / §9 DEV-11 / §11-2、§11-5、§11-9
> 前置：DEV-6（box-ui/渲染器/工作台框架）、DEV-10-A（`net.http.request` Web 版已就绪 + `registerHostModules` + impl 分派 + 历史与合规提示先例）已实施。
> 约束：不改 C ABI；核心 manifest 只增不改（新增 `api` 分类是授权范围内的「只增」动作）；本地优先三条红线；**不做代理中转**；无 Rust 工具链（桌面壳相关推迟）。

---

## 1. 环境约束与范围切分（先读）

**本机仍无 Rust 工具链**（cargo/rustc 缺失，2026-12-17 状态不变），桌面壳 `src-tauri` 依旧不可编译验证；Web 端 fetch 已由 DEV-10-A 打通（CORS 限制如实提示，plan/01 §11-5 拍板「Web 端仅支持 CORS 允许的 API，桌面端兜底；不做代理」）。据此把 plan/01 的 DEV-11 拆两批：

| 批 | 内容 | 验证方式 | 状态 |
|---|---|---|---|
| **DEV-11-A（本期）** | 核心 `devtools.curl`（parse/gen 纯函数）、`api` 新分类 live、ApiClient 工作台 Web 版（请求构建/响应查看/集合/环境/历史/curl 导入/代码片段/CORS 提示）、`net.http.request` 扩展 body | ctest + vitest + 浏览器冒烟（CORS 友好目标真实请求） | 本期实施 |
| **DEV-11-B（推迟）** | 桌面原生 HTTP（无 CORS/大文件流式）、multipart/binary 文件上传、OAuth2、Postman Collection / OpenAPI 导入、Capacitor HTTP、IndexedDB 迁移 | 需桌面壳可运行 | 待 Rust/桌面壳就绪，另行立项 |

## 2. 目标与非目标

### 2.1 目标（DEV-11-A）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 核心 `devtools.curl`：op=parse（curl 命令行→结构化请求：method/url/query/headers/body/auth）与 op=gen（请求对象→curl / JS fetch / Python requests 三语言代码片段）；纯函数离线可用，错误定位（未知旗标/缺 URL 给中文提示） | ctest（解析/生成/往返向量） |
| G2 | `api` 分类新增 live（k_categories 只增，UI：📡 接口调试），分类内**单工作台**呈现（plan/01 §3.6 口径，不铺多卡片） | manifest 冒烟 |
| G3 | ApiClient 工作台（workspace=api-client）：请求构建（方法 7 种/URL/Query 参数表/Headers 表/Auth：None·Basic·Bearer·API Key/Body：none·raw(JSON/Text/XML/HTML)·x-www-form-urlencoded）+ `{{变量}}` 环境插值 + 响应查看（复用 `http-response` 渲染口径：状态徽标/耗时/大小/头表/体 JSON 树或原文） | vitest + 冒烟 |
| G4 | 集合与环境：请求可命名存档（集合树/列表）、多环境变量组切换、集合+环境 JSON 导出再导入（自有格式，往返一致） | vitest（存储/往返） |
| G5 | 历史：请求历史 ≤50 条可清除（key 独立），脱敏口径见 §4 | vitest + 代码审 |
| G6 | curl 导入：粘贴 curl 命令 → 核心 parse → 回填请求表单；代码片段：当前请求 → 核心 gen 三语言可复制 | 冒烟 |
| G7 | Web CORS 提示常驻（api 工作台 + 分类页），失败错误分类复用 HostCallError（CORS→桌面端引导） | 冒烟 |

### 2.2 非目标（DEV-11-B 或不做）

- 桌面原生 HTTP / 绕过 CORS / 大文件流式（DEV-11-B）
- multipart/form-data 文件上传、binary body（DEV-11-B，Web 端 FormData 复杂度高且测试目标难寻）
- OAuth2 授权码流程（DEV-11-B）
- Postman Collection v2.1 / OpenAPI 3.0 导入（P1/P2，plan/01 §11-9）
- 代理中转、批量压测（**不做**，违反合规与 local-first）
- IndexedDB 迁移（A 批 localStorage 起步，见 §8-2）

---

## 3. 现状与差距（2026-12-17 代码实况）

| 层 | 现状 | DEV-11-A 动作 |
|---|---|---|
| 核心分类表 | k_categories 无 `api` 分类 | 新增 `api`（📡 接口调试，live，plan 空或留桌面项） |
| 核心 curl 模块 | 无 | 新增 `devtools.curl`（op=parse/gen） |
| `net.http.request` | 支持 url/method(GET·HEAD)/headers/mode(cors·probe)/timeout_ms；**无 body** | payload 扩展 `body`（string；GET/HEAD 拒绝带体并报 INVALID） |
| `http-response` 渲染器 | **已存在且已注册**（HttpResponseRenderer：status/statusText/timeMs/size/headers/body） | 直接复用；字段名对齐（工作台内组装） |
| ToolForm 参数控件 | `code`（language/rows）、`kv`、`select`、`secret` 齐备 | 请求体编辑用 code(JSON) |
| 工作台注册表 | json-lab / codec-lab / security-lab / qr-studio / network-dns / network-domain | 新增 `api-client` |
| 存储 | qr-studio `tb.qrstudio.history` ≤20、network `tb.network.history` ≤50 先例 | 集合/环境/历史三个独立 key |
| impl 分派 | ToolView 按 `mod.impl==='host'` 分派已通 | `api.request` 宿主模块直接复用 |

## 4. 总体设计

### 4.1 核心（纯 wasm，离线可用）

```text
core/src/modules/devtools/curl.cpp    # ★ devtools.curl：op=parse | gen
core/tests/curl_test.cpp              # ★ 解析/生成/往返/错误向量
```

- `op=parse`：`{text: "curl -X POST 'https://a.b/p' -H 'K: V' -d '{...}'"}` → `{ok, request: {method, url(拆 scheme/host/port/path/query), headers: [[k,v]], query: [[k,v]], body, auth: {type, user?, pass?, token?}}}`。旗标：`-X/--request`、`-H/--header`、`-d/--data/--data-raw/--data-binary/--data-urlencode`（urlencode 变体标注）、`-u/--user`（Basic）、`-I/--head`、`-L/--location`（follow 标记）、`-A/--user-agent`、`-e/--referer`、`--compressed`（忽略）、多 `-d` 拼接、单引号/双引号/无引号 token 切分；未知 `-` 旗标报错并列出（不静默吞）。GET 带 `-d` 时按 curl 真实行为不自动改 POST（curl 5 起不会；如实标注口径：`-d` 即 POST，显式 -X 覆盖）。
- `op=gen`：`{request: {...}, lang: "curl" | "fetch" | "python"}` → `{ok, code}`。单引号 shell 转义（curl）、模板字符串转义（fetch）、三引号转义（python）；auth 还原为 `-u`/Authorization 头。
- curl 解析是**尽力而为的常用子集**：目标是把「从浏览器 DevTools/文档复制来的 curl」可靠转成表单，不是完整 shell 解析器（`$(...)`/管道/多命令不支持，报错）。

### 4.2 宿主能力（box-bridge / host）

- `net.http.request` payload 扩展：`body?: string`（cors 模式生效；GET/HEAD + body → INVALID；`mode:"probe"` 忽略 body）。响应结构不变。
- 宿主模块 `api.request`（impl:host，category:api，capabilities: `net.http.request`，ui.workspace: `api-client`）：invoke 把表单态（method/url/query 表/headers 表/auth/body/环境插值后）交给 bridge；响应原样返回（工作台内组装 `http-response` 口径展示）。工具元数据（耗时/大小）来自 bridge 返回。
- 环境插值 `{{var}}` 在工作台层做（JS `replace`，正则 `/\{\{\s*([\w.-]+)\s*\}\}/g`），未定义变量**高亮提示但不阻塞发送**（按原样发出，状态栏列出未解析变量清单）。

### 4.3 工作台 `api-client`（三区）

```text
frontend/apps/web/src/workspaces/ApiClient.vue        # ★ 三区工作台
frontend/apps/web/src/workspaces/api-client/
├─ store.ts        # 集合/环境/历史存取（localStorage 三 key）+ 导出导入
├─ interpolate.ts  # {{var}} 插值 + 未定义变量收集
└─ snippet.ts      # 调核心 gen（经 box_invoke，同步）
```

- 布局：左栏（集合/历史 tab，可折叠）│ 中栏请求构建（方法下拉 + URL + Query/Headers/Auth/Body 分节 tab）│ 下/右栏响应（状态摘要 + 头表 + 体）。移动端上下堆叠（复用 box-ui 响应式令牌）。
- 存储（A 批 localStorage，key 均可清空）：
  - `tb.api.collections`：`[{id, name, created_at, requests: [{id, name, method, url, query, headers, auth, body}]}]` ≤200 条请求
  - `tb.api.environments`：`[{id, name, vars: {k:v}}, …]` + 当前激活环境 id
  - `tb.api.history`：≤50 条，仅 `{ts, method, url, status, elapsed_ms}`（**不含 headers/body**，Authorization/token 永不落盘；完整 URL 可存于本地但提供清空与单条删除——plan/01 §4.4 口径「本地历史可存，提供清除」）
- 敏感处理：Auth 输入用 `secret` 控件（掩码可切换）；导出 JSON 前警告「包含令牌/密钥，请妥善保管」。
- 合规/CORS 提示常驻（沿 DEV-10 `p.compliance` 轻提示样式）。

### 4.4 manifest 与分类

- k_categories 新增：`{"api", "接口调试", "📡", "HTTP 请求调试与代码生成", "live", {"multipart 上传（桌面）", "OAuth2（桌面）"}}`
- 宿主模块 `api.request` 经 `registerHostModules` 合并（DEF 在 apps/web `host/registry.ts` 追加），分类页单卡片入口。
- 核心 curl 模块走 devtools 分类？**不**——`devtools.curl` 作为独立核心模块上 manifest（category `devtools`，供单独使用 curl 解析/生成），`api` 分类只有工作台入口。两处互不依赖：工作台可直接调核心 parse/gen。

## 5. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | `devtools.curl` parse：常用旗标子集、引号切分、多 `-d` 拼接、auth 识别、未知旗标中文报错 | G1 |
| FR-2 | `devtools.curl` gen：curl/fetch/python 三语言，转义正确，与 parse 往返（parse→gen→parse 等价） | G1 |
| FR-3 | `api` 分类 live；`api.request` 宿主模块 + `api-client` 工作台注册；impl 分派复用 | G2 |
| FR-4 | `net.http.request` 增 body（GET/HEAD 拒绝体）；工作台 Body 三形态（none/raw 多语言/form-urlencoded） | G3 |
| FR-5 | Query/Headers 参数表启用/禁用行；Query 与 URL 双向同步 | G3 |
| FR-6 | Auth：None/Basic（`Authorization: Basic base64(u:p)`）/Bearer/API Key（header 或 query 指定） | G3 |
| FR-7 | 环境变量 `{{var}}` 插值 + 多环境组切换 + 未定义变量清单提示 | G3/G4 |
| FR-8 | 集合存档/加载/删除/重命名 + 环境 CRUD + 集合与环境 JSON 导出导入往返 | G4 |
| FR-9 | 历史 ≤50 条脱敏可清除；`tb.api.history` 独立 key | G5 |
| FR-10 | curl 导入回填表单；代码片段三语言复制 | G6 |
| FR-11 | CORS 提示常驻 + HostCallError 错误分类展示（含桌面端引导） | G7 |
| FR-12 | 全部新核心代码有单测；前端 vitest 覆盖 parse/gen 调用、插值、存储往返、表单→请求对象组装 | — |

## 6. 测试点

### 6.1 核心单测（GoogleTest，curl_test.cpp）

- parse：GET 简单；POST `-d` 多段拼接；单/双引号与转义；`-H` 多头；`-u user:pass` → Basic；`-I` → HEAD；URL 带 query；`--data-urlencode` 标注；未知旗标 `--bogus` 报错；缺 URL 报错；`$`/反引号拒收
- gen：三语言快照断言（关键转义：URL 含空格/单引号、body 含换行与引号）；auth 还原；gen→parse 往返等价（method/url/headers/body 一致）
- 边界：空输入、非 curl 开头、URL 非法

### 6.2 前端单测（Vitest）

- `curl` 调用与回填：parse 结果 → 表单态映射
- `interpolate`：基本替换、嵌套花括号不误伤、未定义变量收集
- `store`：集合/环境/历史 CRUD、≤上限截断、导出导入往返一致
- 请求组装：query 表+URL 合成、auth → headers 转换、body 形态选择（raw JSON 时自动带 Content-Type）
- host-bridge body：GET+body INVALID、POST body 到 fetch init（mock）

### 6.3 冒烟（真实网络，CORS 友好目标）

- `https://httpbin.org/get`（或 jsonplaceholder）GET 带 query/headers → 响应渲染
- POST raw JSON / form-urlencoded → httpbin 回显验证 body 与 Content-Type
- Basic/Bearer → httpbin /basic-auth、/bearer 回显 200
- curl 导入：复制一段真实 curl → 回填 → 发送
- 代码片段三语言生成与复制
- 断网/超时/CORS（对无 CORS 头站点）错误提示

## 7. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | 核心 ctest 全绿（curl parse/gen/往返向量；既有 164 例不回归）；wasm 体积门禁不破 | G1 |
| AC-2 | `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨） | G3/G4 |
| AC-3 | ApiClient 冒烟：GET/POST + Auth + 环境变量真实请求成功，响应区状态/耗时/头/体正确渲染 | G3 |
| AC-4 | curl 导入 → 回填 → 发送全链路；代码片段三语言与实际请求一致 | G6 |
| AC-5 | 集合/环境导出导入往返一致；历史 ≤50 且不含 Authorization/body | G4/G5 |
| AC-6 | CORS/超时/网络错误人类可读提示（含桌面端引导）；合规提示常驻 | G7 |
| AC-7 | 文档同步：README、plan/01 §9 DEV-11 行、spec 修订记录、全局记忆 | — |

## 8. 已确认事项（2026-12-17，按建议口径）

| # | 事项 | 拍板结果 |
|---|---|---|
| 1 | A/B 切分 | 本期只做 A（Web 可全验证）；B（桌面原生 HTTP/multipart/OAuth2/Postman·OpenAPI 导入/Capacitor）待桌面壳就绪另行立项 |
| 2 | 存储选型 | A 批 localStorage 三 key（集合 ≤200 请求/环境/历史 ≤50），可清空可导出；IndexedDB 迁移留 B 批 |
| 3 | 模块形态 | `api` 分类单工作台入口（`api.request` host 模块 + workspace api-client）；核心 `devtools.curl` 上 devtools 分类独立可用；两处复用同一核心模块 |
| 4 | Body 范围（A 批） | none / raw（JSON·Text·XML·HTML）/ x-www-form-urlencoded；multipart·binary 留 B |
| 5 | Auth 范围（A 批） | None / Basic / Bearer / API Key（header·query）；OAuth2 留 B |
| 6 | curl 子集 | 常用旗标（-X -H -d 系列 -u -I -L -A -e --compressed）+ 三语言 gen（curl/fetch/python）；解析不是完整 shell 语法，`$()`/管道报错 |
| 7 | 历史脱敏口径 | 存完整 URL（调试需要）但**不含 headers/body**，≤50 条可清空/单删；Auth 永不落历史 |
| 8 | 环境变量 | 工作台层插值（不进核心）；未定义变量提示不阻塞；环境组可导出导入 |

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 plan/01 v2 §4.5/§3.6/§8 V2-F/§11 起草；代码实况核对自 2026-12-17 工作区（k_categories 无 api、核心无 curl、net.http.request 无 body、HttpResponseRenderer 已注册可用、impl 分派与历史先例已通） |
| 2026-12-17 | §8 八项确认，状态 → approved | 用户「继续」按建议口径拍板（A/B 切分/localStorage/单工作台+devtools.curl 双落点/Body 三形态/Auth 四式/curl 常用子集/历史脱敏/工作台层插值）；进入 plan 与实施（A 批） |
| 2026-12-17 | 状态 → implemented（A 批） | A 批实施完成：核心 `devtools.curl`（op=parse/gen，14 例）+ `api` 分类 live；bridge `net.http.request` 增 body；apps/web 宿主模块 `api.request` + ApiClient 三区工作台（集合/历史/环境侧栏 │ 请求构建 Query/Headers/Auth/Body │ 响应区复用 http-response 口径）+ curl 导入回填 + 三语言代码片段 + 导出导入 + GET/HEAD 禁 body。ctest 178/178、vitest 136/136、build 门禁入口 273.5KB ≤300KB、wasm 1.2MB ≤2MB。真机浏览器冒烟因沙箱拦截 GUI 未跑，留用户手测；B 批待桌面壳 |
