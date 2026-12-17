# DEV-10-A 实施计划（网络工具与宿主能力桥 · Web 批）

> 状态：`done`（2026-12-17 A 批完成）｜日期：2026-12-17｜依据：`specs/DEV-10.网络工具与宿主能力桥.md`（approved，§8 八项按建议口径拍板；A 批范围见 spec §1）
> 约束：不改 C ABI；核心 manifest 只增不改（分类 status 转正为授权动作）；不 commit/push；B 批（Tauri Rust）另行立项。

## 1. 设计概述

- **核心**：新目录 `core/src/modules/network/`：`network.ip`（op=info/cidr/convert；IPv4/IPv6 解析含 `::` 压缩与 `::ffff:` 映射；RFC1918/127/169.254/224 与 IPv6 ::1/fc00::/7/fe80::/10/ff00::/8 类型判断；CIDR 网络/广播/掩码/范围/主机数，/31、/32 按 RFC3021 特例；IP↔int 仅 IPv4，IPv6 给 hex）与 `network.url`（scheme//userinfo@host:port/path?query#fragment 手写拆解，无 scheme 补 https，query 键值数组保留顺序并解码）。`k_categories` network `coming`→`live`，plan 预告收敛为「端口扫描（桌面）/ping（桌面）」。
- **box-bridge**：`host-bridge.ts`（`HostCallError` 七码 + `HostBridge` 契约 + `createWebHostBridge(handlers)`：net.http.request=fetch（AbortSignal 超时/取消、10MB 上限、CORS 分类）、net.dns.resolve=DoH JSON API 并发多解析器、net.rdap.lookup=rdap.org 引导）；`manifest.ts` 增 `registerHostModules(manifest, defs)` 纯函数（追加 impl:'host' 模块）。
- **apps/web**：`host/registry.ts` 定义四个宿主模块（network.dns/rdap/http.inspect/domain）+ handler；`store.ts` 合并宿主模块进 manifest；`ToolView.run()` 按 `impl` 分派；`DnsLab.vue`（解析+多解析器对比表）与 `DomainLab.vue`（体检三卡片+总览）工作台；capabilities 注册 `net.dns.resolve`/`net.rdap.lookup`/`net.http.request` 探针（available，CORS 运行时分类）；合规提示常驻；网络历史 ≤50 条脱敏。

## 2. 改动范围

| 文件 | 动作 |
|---|---|
| core/src/modules/network/ip.cpp / url.cpp | ★ 新增 |
| core/tests/network_ip_test.cpp / network_url_test.cpp | ★ 新增 |
| core/src/abi/box_api.cpp | ★ k_categories network→live |
| core/CMakeLists.txt | ★ 接线 |
| frontend/packages/box-bridge/src/host-bridge.ts | ★ 新增 |
| frontend/packages/box-bridge/src/manifest.ts | ★ registerHostModules |
| frontend/packages/box-bridge/src/index.ts | ★ re-export |
| frontend/apps/web/src/host/registry.ts | ★ 四宿主模块 |
| frontend/apps/web/src/store.ts | ★ 合并宿主模块 |
| frontend/apps/web/src/views/ToolView.vue | ★ impl 分派 |
| frontend/apps/web/src/workspaces/DnsLab.vue / DomainLab.vue | ★ 新增 |
| frontend/apps/web/src/workspaces/qr-studio/history.ts | 参考（新历史模块仿其模式） |
| frontend/apps/web/src/capabilities.ts | ★ 探针 |
| frontend/apps/web/src/registry/workspaces-register.ts | ★ 注册 |
| frontend/apps/web/tests/unit/{host-bridge,host-registry}.test.ts | ★ 新增 |
| src-tauri / C ABI | 无改动（B 批另行立项） |

## 3. 实施步骤

| 步骤 | 内容 | 验证 |
|---|---|---|
| C1 | network.ip（IPv4/IPv6 解析与类型表）+ network.url | ctest（边界向量） |
| C2 | k_categories 转正 + CMake + wasm 重建 | ctest 全绿 + 体积记录 |
| F1 | box-bridge：host-bridge.ts + registerHostModules + re-export | vitest |
| F2 | host/registry.ts 四模块 + store 合并 + ToolView 分派 + capabilities 探针 | vitest |
| F3 | DnsLab/DomainLab 工作台 + 注册 + 合规提示 + 历史脱敏 | vitest |
| F4 | npm test + build 门禁全绿 | 输出记录 |
| V | 浏览器冒烟（真实网络）+ 文档回写 + 记忆 + 摘要 | — |

## 4. 关键实现口径

- **IPv4 解析**：严格四段 0-255；前导零拒绝（`01` 非法，防八进制歧义）。IPv6：`::` 至多一次、每组 1-4 位 hex、组数 ≤8、`::` 补零；嵌入 IPv4 尾段支持（`::ffff:1.2.3.4`）。
- **类型判断**（info）：IPv4 private=RFC1918（10/8、172.16/12、192.168/16）、loopback=127/8、linklocal=169.254/16、multicast=224/4、reserved=0/8、100.64/10、192.0.2/24、198.51.100/24、203.0.113/24、240/4、255.255.255.255；IPv6 loopback=::1、unspecified=::、uniquelocal=fc00::/7、linklocal=fe80::/10、multicast=ff00::/8、v4mapped=::ffff:0/96（type 标 v4mapped 并复用 IPv4 判断）。
- **CIDR**：prefix 0-32（v4）/0-128（v6）；v4 主机数 count = 2^(32-p)，p≤1 时 = 2^x（无网络/广播扣除口径：p=0 → 2^32，p=31 → 2，p=32 → 1，其余 −2）；v6 count 用字符串 `2^x` 大数（JSON number 超 2^53 失真 → v6 主机数给 `count` 精确值仅在 ≤2^53 时数字，否则 `count_str`）。
- **URL**：仅拆解不校验域名合法性；`host` 含端口时拆 `host`/`port`（默认端口按 scheme：http 80/https 443，`port_defaulted` 标记）；query 保留原始顺序，`+`→空格、`%XX` 解码；无值键 `""`。
- **DoH**：GET `https://dns.google/resolve`、`https://cloudflare-dns.com/dns-query`（Accept: application/dns-json）、`https://dns.alidns.com/resolve`；参数 `name`/`type`；响应取 `Status/Answer[{name,type,ttl,data}]`；type 参数用数字（1/28/5/15/16/2/6/33/257/12）；并发三解析器 `Promise.allSettled`，单个失败不影响其余。
- **HTTP 检查**：默认 `mode:"cors"` 读状态+可读头；`mode:"probe"` 用 `no-cors` 只报可达性（opaque status=0 → 「可达（细节受 CORS 限制）」）；超时默认 15s。
- **RDAP**：`https://rdap.org/domain/{domain}`；事件取 registration/expiration/last changed；实体取 registrar 角色名；nameservers 数组；到期倒计时 `days_to_expiry`（负数=已过期）。
- **错误分类**：fetch AbortError→TIMEOUT（调用方主动 abort→CANCELLED）、TypeError（fetch failed）→NETWORK、响应体超限→INVALID+文案；CORS 判定：TypeError 且为跨域 GET → CORS（文案含「请使用桌面端」）。
- **体检 domain**：三卡片并行（DNS：默认解析器查 A/AAAA/MX/NS 汇总；RDAP；可达性）；总览 `{ok_count, total, notes[]}`；每卡片独立失败不影响其余（allSettled）。
- **历史**：`tb.network.history`，`{ts, method, host, status, elapsed_ms}`，≤50 条，可清空（仅 http.inspect 写入）。

## 5. 风险与应对

- DoH/RDAP CORS 差异（alidns/rdap.org 未证实允许）：运行时 catch → 该解析器标记失败（其余不受影响）；冒烟时如实记录可用性。
- IPv6 CIDR 主机数大数：`count_str` 兜底。
- URL 解析器与 WHATWG 差异：只拆「结构组成」，不做 URL 等价判断（单测锁定口径）。
- 网络不可用冒烟环境：错误分类与提示文案也是验收项（断网场景手测）。

## 6. 完成定义（DoD）

1. ctest 全绿（network_ip/url + 既有 151 例不回归）；wasm 重建体积记录。
2. `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨）。
3. 浏览器冒烟（真实网络）：DoH 多解析器、RDAP、http.inspect 两模式、domain 体检三卡片、network.ip/url 离线、错误提示、合规提示。
4. 文档同步：README、plan/01 §9 DEV-10 行（标注 A 完成/B 待 Rust）、spec §9、全局记忆。
