# 百宝箱 · DEV-10 网络工具与宿主能力桥 Spec

> 状态：`implemented`（2026-12-17，A 批实施完成；B 批待 Rust 工具链另行立项）｜日期：2026-12-17｜阶段：V2-E｜预估：1 周
> 上游：`plan/01.开发工具设计方案.md`（v2，approved）§3.3（HostBridge）/ §3.4（impl）/ §4.4（网络工具族）/ §9 DEV-10
> 前置：DEV-6（box-ui/渲染器/工作台/能力徽标）已实施；DEV-8/9（WebCrypto 与 qr.decode 探针先例、宿主能力不占 wasm 的模式）已实施。
> 约束：不改 C ABI；核心 manifest 输出只增不改；本地优先三条红线；无网络请求的模块离线可用；**不做代理中转**。

---

## 1. 环境约束与范围切分（先读）

**本机当前无 Rust 工具链**（cargo/rustc 缺失，2026-12-17 实测），`src-tauri` 壳已生成但无法编译验证。据此把 plan/01 的 DEV-10 拆为两批：

| 批 | 内容 | 验证方式 | 状态 |
|---|---|---|---|
| **DEV-10-A（本期）** | HostBridge TS 契约 + Web 实现、宿主模块注册机制（`impl:"host"`）、核心 IP/CIDR 与 URL 解析（纯 wasm）、DNS（DoH）/RDAP/HTTP 可达性（宿主）、域名体检 Web 版、network 分类转正、合规提示 | ctest + vitest + 浏览器冒烟（真实网络） | 本期实施 |
| **DEV-10-B（推迟）** | Tauri 单命令 `box_host_call`（reqwest/hickory-resolver/rustls/tokio TcpStream/WHOIS 43 端口）、`network.tls`/`network.ports` 模块完整版、HTTP 安全头完整检查（Web CORS 不可读）、WHOIS | 需 Rust 工具链 + 桌面壳可运行 | 待 Rust 环境就绪，另行立项 |

DEV-11（api 客户端）依赖的 `net.http.request` 由本期 Web fetch 版先行提供，不被 B 阻塞。

---

## 2. 目标与非目标

### 2.1 目标（DEV-10-A）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | HostBridge TS 契约（box-bridge）：`has(capability)` / `call(capability, payload, opts)`、`HostCallError` 错误码（NO_CAPABILITY/CORS/TIMEOUT/NETWORK/INVALID/CANCELLED/UNKNOWN）、统一响应包络 | vitest 单测 |
| G2 | Web 实现：`net.http.request`（fetch，超时/取消/响应上限/CORS 错误分类）、`net.dns.resolve`（DoH JSON API）、`net.rdap.lookup`（fetch RDAP） | vitest（fetch mock）+ 冒烟 |
| G3 | 宿主模块注册：box-bridge `registerHostModule(manifest, {id, category, title, params, result, ui, invoke})` 合并进 manifest（与核心模块同构展示），`BoxModule.impl` 标 `host`；调用层按 `impl` 分派（core 同步 wasm / host 异步 HostBridge） | vitest + 冒烟 |
| G4 | 核心纯函数模块：`network.ip`（IPv4/IPv6 校验规范化、CIDR→网络/广播/掩码/范围/主机数、IP↔整数、私网/回环/链路本地判断）与 `network.url`（协议/host/port/path/query 键值表/hash 拆解） | ctest（含边界向量） |
| G5 | 宿主模块：`network.dns`（多解析器对比：Google/Cloudflare/AliDNS/自定义 DoH；A/AAAA/CNAME/MX/TXT/NS/SOA/SRV/CAA/PTR；TTL/耗时/NXDOMAIN 提示）、`network.rdap`（注册商/创建/到期/状态/NS + 倒计时）、`network.http.inspect`（Web 版：CORS 允许时读状态/头；否则 no-cors 可达性探测）、`network.domain`（体检 Web 版：DNS 概览 + RDAP + 可达性并行卡片） | 冒烟（真实网络） |
| G6 | `network` 分类转正：核心 `k_categories` network `coming`→`live`（plan 预告保留桌面端未做项） | manifest 冒烟 |
| G7 | 错误与合规：CORS/超时/网络错误人类可读提示（含「请使用桌面端」引导）；网络结果带耗时/时间/请求目标元数据；合规提示常驻（仅限授权目标，不做批量扫描）；请求历史可清除、不落敏感头 | 冒烟 + 代码审 |

### 2.2 非目标（DEV-10-B 或不做）

- Tauri `box_host_call` 命令与全部 Rust 网络栈（DEV-10-B）
- `network.tls`/`network.ports`/WHOIS（DEV-10-B，桌面）
- HTTP 安全头完整检查（Web CORS 读不到，归 B）
- IDN Punycode（P1 观察）；MAC OUI 离线表（P2）
- 代理中转、批量/全网扫描（**不做**，违反合规与 local-first）
- 移动端 Capacitor HTTP（M 后续）

---

## 3. 现状与差距（2026-12-17 代码实况）

| 层 | 现状 | DEV-10-A 动作 |
|---|---|---|
| 核心分类表 | `box_api.cpp` k_categories：network `coming` + plan 预告（URL 解析/IP 归属/端口扫描/ping） | 转 `live`（plan 预告收敛为桌面端未做项） |
| 核心 network 模块 | 无 | 新增 `network.ip` / `network.url`（纯函数） |
| box-bridge manifest | `BoxImpl = 'core'|'host'|'hybrid'` 类型已有；无宿主模块合并 | `registerHostModule` + 调用分派 |
| capabilities.ts | `net.*` 静态表 web 多为 limited/unavailable；探针机制现成（core/webcrypto/qr.decode 先例） | `net.dns.resolve`/`net.rdap.lookup`/`net.http.request` Web 探针改为运行时探测（在线状态） |
| 前端调用层 | `ToolView`/工作台统一 `getBox().invoke()`（同步 wasm） | 按 `impl` 分派：host 模块走异步 HostBridge |
| network 工作台 | 无 | `network-dns`（DNS 解析 + 多解析器对比）、`network-domain`（体检卡片）两个工作台；rdap/http.inspect/ip/url 用通用表单卡片（单步功能） |

---

## 4. 总体设计

### 4.1 核心（纯 wasm，离线可用）

```text
core/src/modules/network/
├─ ip.cpp    # ★ network.ip：{op: info|cidr|convert, ...} 见下
└─ url.cpp   # ★ network.url：{text} → {protocol,host,port,path,query:[[k,v]],hash}
core/tests/
├─ network_ip_test.cpp   # ★ IPv4/IPv6 边界（0.0.0.0/255.255.255.255/::/::1/压缩展开/私网段表）
└─ network_url_test.cpp  # ★ 无协议补 https、端口默认、query 编解码、hash
```

- `network.ip` 契约：`{op:"info", ip}` → `{valid, version, canonical, type: private|public|loopback|linklocal|multicast|reserved}`；`{op:"cidr", cidr}` → `{network, broadcast, mask, first, last, count, version}`；`{op:"convert", ip, to: int|hex}` 双向。IPv6 解析含 `::` 压缩、`::ffff:a.b.c.d` 映射。
- `network.url` 契约：`{text}` → 各组成部分；query 为键值对数组（保留顺序、URL 解码）；无 scheme 补 `https://`；非法输入报业务错。
- 分类表：network → live（plan 预告保留「端口扫描（桌面）」「ping（桌面）」）。

### 4.2 box-bridge（宿主能力桥与模块注册）

```text
frontend/packages/box-bridge/src/
├─ host-bridge.ts     # ★ HostBridge 接口 + createWebHostBridge()（fetch/DoH/RDAP 实现 + 错误分类）
└─ manifest.ts        # ★ registerHostModule(mods: HostModuleDef[])：合并进 manifest 模块数组（impl:"host"）
```

- `createWebHostBridge()`：
  - `net.http.request`：`{url, method?, headers?, timeout_ms?}` → fetch（AbortSignal 超时/取消；响应体上限 10MB；CORS 失败分类为 `CORS` 并附「请使用桌面端」提示）；返回 `{status, headers(可读子集), body_text, elapsed_ms, url_final}`。
  - `net.dns.resolve`：`{name, type?, resolvers?}` → 对每个 DoH 端点 `GET {endpoint}?name=&type=`（JSON API），返回 `[{resolver, answers:[{name,type,ttl,data}], elapsed_ms}]`；NXDOMAIN → rcode 透传。
  - `net.rdap.lookup`：`{domain}` → 先 `https://rdap.org/domain/{domain}`（302 引导到权威服务器，fetch follow）→ 结构化事件提取（注册商/日期/状态/NS）。
- `registerHostModule`：manifest 归一化后把宿主模块追加进 modules 数组；`moduleStatus`/`isModuleRunnable`/徽标逻辑复用（host 模块 capabilities 引用 `net.*`）。

### 4.3 前端调用分派与工作台

```text
frontend/apps/web/src/
├─ host/registry.ts       # ★ 宿主模块定义（network.dns/rdap/http.inspect/domain 四个 host 模块 + invoke 实现）
├─ workspaces/DnsLab.vue  # ★ DNS 解析 + 多解析器对比（表格）
├─ workspaces/DomainLab.vue # ★ 域名体检（并行卡片 + 评分/需关注列表 Web 版）
└─ views/ToolView.ts      # ★ 调用分派：impl==='host' → hostBridge.call（异步），否则 wasm
```

- 通用表单卡片模块（rdap/http.inspect/ip/url）复用现有渲染器（json-tree/表格/文本）；dns/domain 挂工作台。
- 历史与敏感信息：network 请求历史仅存 method/host/状态/耗时（不含完整 URL query 与 Authorization），上限 50 条，可清除。
- 合规提示：network 分类页与 dns/domain 工作台顶部常驻轻提示（「仅限自有或已获授权的目标；不做批量/全网扫描」）。

---

## 5. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | HostBridge 契约与错误码；超时/取消/响应上限；错误脱敏 | G1 |
| FR-2 | Web 宿主实现：fetch HTTP / DoH DNS / RDAP；CORS/超时/网络错误分类提示 | G2 |
| FR-3 | 宿主模块注册合并 manifest；调用层按 impl 分派；host 模块徽标/可运行判定接通 | G3 |
| FR-4 | 核心 `network.ip` 三操作全边界（IPv4/IPv6/映射地址/私网段表）；`network.url` 拆解 | G4 |
| FR-5 | DNS 多解析器对比（≥3 默认 DoH + 自定义）；记录类型 ≥8 种；NXDOMAIN/SERVFAIL 提示 | G5 |
| FR-6 | RDAP 字段（注册商/创建/到期/状态/NS）+ 到期倒计时 | G5 |
| FR-7 | 域名体检并行卡片（DNS/RDAP/可达性）+ Web 降级如实标注 | G5 |
| FR-8 | network 分类转正；全部网络结果带耗时/时间/目标元数据 | G6 |
| FR-9 | 历史脱敏可清除；合规提示常驻 | G7 |
| FR-10 | 全部新核心代码有单测；前端 vitest 覆盖 bridge 错误分类/宿主模块合并/调用分派 | — |

---

## 6. 测试点

### 6.1 核心单测（GoogleTest）

- `network_ip_test`：IPv4 规范化/非法（256.1.1.1/1.2.3/负数）；IPv6 全压缩形态（`::`/`1::`/`a::b:c`/`::ffff:1.2.3.4`）；CIDR（/0 /32 /31 边界、IPv6 /128、主机数 2^(32-n) 溢出口径）；类型判断（RFC1918/127/169.254/224/::1/fc00::/7/fe80::/10）；IP↔整数往返
- `network_url_test`：标准 URL、无协议补全、带端口/默认端口、query 键值解码（+/%20）、hash、非法输入

### 6.2 前端单测（Vitest）

- `host-bridge.test.ts`：fetch mock——成功包络、HTTP 4xx/5xx 不抛错（透传状态）、AbortError→TIMEOUT/CANCELLED、TypeError→NETWORK/CORS 分类、响应超限报错
- `host-registry.test.ts`：registerHostModule 合并后 manifest 模块数/impl/category 正确；isModuleRunnable 按能力探针
- `dispatch.test.ts`：调用分派 core 同步 / host 异步

### 6.3 冒烟（真实网络）

- DoH 解析 example.com（A/AAAA/MX/TXT）多解析器并列；NXDOMAIN 提示
- RDAP example.com / google.com 字段渲染 + 倒计时
- http.inspect 对 CORS 友好目标（如 https://api.github.com）读头；对普通站点走可达性 + CORS 提示
- 域名体检 example.com 卡片并行；network.ip/url 离线功能
- 断网/超时场景提示文案

---

## 7. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | 核心 ctest 全绿（network_ip/url 边界向量；既有 151 例不回归） | G4 |
| AC-2 | `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨） | G1/G3 |
| AC-3 | DoH/RDAP/HTTP 宿主模块冒烟可用，错误分类与降级提示如实 | G2/G5 |
| AC-4 | network 分类首页转 live；network.ip/url 离线可用（断 wasm 网络不影响） | G4/G6 |
| AC-5 | 域名体检 Web 版三卡片并行出结果 | G5 |
| AC-6 | 合规提示常驻；历史脱敏可清除；错误信息不含敏感头 | G7 |
| AC-7 | 文档同步：README、plan/01 §9 DEV-10 行（标注 A 完成/B 待 Rust）、spec 修订记录 | — |

---

## 8. 已确认事项（2026-12-17，按建议口径）

| # | 事项 | 拍板结果 |
|---|---|---|
| 1 | A/B 切分 | 本期只做 A（Web 可全验证）；B（Tauri Rust box_host_call + tls/ports/whois + 安全头完整检查）待本机 Rust 工具链就绪另行立项 |
| 2 | 模块 id 命名 | 核心 `network.ip`/`network.url`，宿主 `network.dns`/`network.rdap`/`network.http.inspect`/`network.domain` |
| 3 | network 分类转正方式 | 核心 k_categories status→live（plan 预告保留「端口扫描（桌面）/ping（桌面）」） |
| 4 | 宿主模块调用架构 | ToolView 调用层按 `impl` 分派（core 同步 wasm / host 异步 HostBridge）；渲染器/表单体系复用 |
| 5 | DoH 默认解析器 | Google（dns.google）、Cloudflare（cloudflare-dns.com）、AliDNS（dns.alidns.com）+ 自定义端点输入 |
| 6 | DNS 记录类型范围 | A/AAAA/CNAME/MX/TXT/NS/SOA/SRV/CAA/PTR 十种下拉 |
| 7 | 域名体检 Web 版组成 | DNS 概览 + RDAP + HTTP 可达性三卡片 + 总览计数；安全头/TLS/端口卡片留 B（UI 占位「桌面端提供」） |
| 8 | 网络历史与脱敏 | localStorage ≤50 条，仅存 method/host/状态/耗时/时间，可清空 |

---

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 plan/01 v2 §3.3/§4.4/§9 DEV-10 起草；代码实况核对自 2026-12-17 工作区（network 分类 coming 无模块、box-bridge 无宿主合并、src-tauri 壳极薄无网络栈、本机无 cargo/rustc、capabilities net.* 静态表待接探针） |
| 2026-12-17 | §8 八项确认，状态 → approved | 用户「继续」按建议口径拍板；进入 plan 与实施（A 批） |
| 2026-12-17 | A 批实施完成，状态 → implemented | 核心 `network.ip`（info/cidr/convert）/`network.url` + 单测 14 例；k_categories network → live（plan 预告收敛为「端口扫描（桌面）/ping（桌面）」）；box-bridge `host-bridge.ts`（HostCallError 七码 + createWebHostBridge：net.http.request 含 cors/probe 双模式、net.dns.resolve DoH 三家 allSettled、net.rdap.lookup）+ `registerHostModules`；apps/web 四宿主模块 + DnsLab/DomainLab 工作台 + ToolView 按 impl 分派 + net.* 运行时探针 + 历史 ≤50 条脱敏 + 合规提示常驻。验证：ctest 164/164、vitest 120/120、入口 251.8KB≤300KB、wasm 1.2MB；真实网络冒烟全过（DoH 三家 NOERROR、RDAP rdap.org→verisign 引导、http.inspect cors 403 透传 + probe 可达、domain 3/3 卡片、CORS 分类含桌面端引导）。实施偏离记录：①IPv6 0000::/8 分类口径按 RFC 4291/python ipaddress 收敛为 reserved（::1/::/v4mapped 特判豁免），初稿测试期望 `1::`/`1:2:3:4:5:6:7:8` 为 public 有误已修正；②/0 first/last 口径 = 全空间（不扣网络/广播地址）。B 批（Tauri box_host_call、network.tls/ports、WHOIS、安全头完整检查）待 Rust 工具链就绪另行立项 |
