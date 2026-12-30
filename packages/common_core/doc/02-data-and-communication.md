# 02 — 数据与通信：kv / cache / network / net / eventbus

本篇覆盖五组"存数据、发请求、传事件"的设施：持久化键值（kv）、两级内存缓存（cache）、两个 HTTP 客户端（network 与 net）、两条事件总线（eventbus）。

- [02 — 数据与通信](#02--数据与通信kvcachenetworkneteventbus)
- [1.kv：追加日志式持久化键值存储](#1kv追加日志式持久化键值存储)
- [2.cache：两级内存缓存（LruTtlCache 与 ByteCache）](#2cache两级内存缓存lruttlcache-与-bytecache)
- [3.network：联网 HTTP 客户端（cpr）](#3network联网-http-客户端cpr)
- [4.net：宿主注入传输层的 HTTP 编排](#4net宿主注入传输层的-http-编排)
- [5.eventbus：两条事件总线（EventBus 与 TopicBus）](#5eventbus两条事件总线eventbus-与-topicbus)

## 1.kv：追加日志式持久化键值存储

代码：`kv/kv_store.h` / `.cpp`（`common::KvStore`）

### 1.1 背景

配置、播放记录、曲库索引这类中小规模数据（建议总量百 MB 以内）需要持久化，但不值得为此引入 SQLite。同时这些数据要跨 C ABI 暴露给宿主，接口必须是 `Status + 字节串` 形态。

### 1.2 设计要点

- 目录下只有一个追加日志文件 `yc_kv.log`，每条记录带 CRC32 校验；全部数据常驻内存索引（`std::map`，按键字节序有序）。
- **损坏自愈**：打开时发现尾部半写/损坏记录，丢弃并截断，记 WARN（tag `yc.kv`）；垃圾数据 >1MB 且超过文件一半时自动 `Compact`。
- 键长 1–1024 字节，值长 ≤64MB；每次写入后 `fflush`，需确保落盘时 `Sync()`（fsync）。
- 同一进程同一目录只能打开一次（重复打开返回 `kState`）；不保证多进程并发安全。
- `ForEach(prefix, visitor)` 按键序遍历快照，visitor 返回 false 提前停止。

### 1.3 调用示意

```cpp
std::unique_ptr<common::KvStore> kv;
common::KvStore::Open("/path/to/dir", &kv);   // 目录不存在则创建
kv->Put("user:1:name", "alice");
std::string out;
kv->Get("user:1:name", &out);                  // kNotFound = 不存在
kv->Sync();                                    // 关键时刻强制落盘
kv->Close();                                   // 幂等
```

### 1.4 典型案例

`examples/kv_example.cpp`：Open/重复打开、读写与覆盖、前缀遍历、键长上限、Compact/Sync/Close。

## 2.cache：两级内存缓存（LruTtlCache 与 ByteCache）

代码：`cache/lru_cache.h`（header-only 模板）与 `cache/byte_cache.h` / `.cpp`

### 2.1 背景

接口结果、封面缩略图、解析结果都需要"容量有限 + 自动过期"的内存缓存。C++ 业务要强类型缓存；跨语言（C ABI / Electron）要字节缓存且存盘必须防损坏。

### 2.2 设计要点

- **`cache::LruTtlCache<K,V>`（legacy）**：`std::list` + `unordered_map` 经典 O(1) LRU，命中 splice 到队头；条目可带 TTL；JSON 文件落盘恢复；依赖 nlohmann/json。
- **`common::ByteCache`（新增）**：键字符串、值字节串；`max_entries` 与 `max_bytes`（键长+值长）**双重上限**，任一超限按 LRU 淘汰；TTL 三态（`kTtlDefault` 用默认 / `kTtlNever` 永不过期 / 正数毫秒），过期惰性清除或 `PurgeExpired()` 主动清；淘汰回调在锁外调用，回调内可再操作缓存；`Save/Load` 是带 CRC32 的二进制（临时文件 + 原子替换），损坏返回 `kFormat` 且不改动当前内容。
- 选型：值是结构体 → `LruTtlCache`；值是字节串、存盘要防损坏、要过 C ABI → `ByteCache`。

### 2.3 调用示意

```cpp
std::unique_ptr<common::ByteCache> c;
common::ByteCache::Options o; o.max_entries = 100; o.default_ttl_ms = 60'000;
common::ByteCache::Create(o, &c);
c->Put("cover:1", jpeg_bytes);                  // 字节串
std::string out;
c->Get("cover:1", &out);                        // 命中刷新 LRU；过期/未命中 kNotFound
c->Save("/path/dump.bin");                      // CRC32 + 原子替换
```

### 2.4 典型案例

`examples/cache_example.cpp`（LruTtlCache：LRU 顺序、TTL、JSON 落盘）与 `examples/byte_cache_example.cpp`（双限淘汰、TTL 三态、Save/Load 往返、损坏文件）。

## 3.network：联网 HTTP 客户端（cpr）

代码：`network/`（`common::HttpClient` / `ApiClient` / 拦截器 / 内置测试服务器）

### 3.1 背景

C++ 侧直接调第三方接口的场景：需要链式构造、可插拔拦截器（日志/重试/鉴权/签名）、`Response<T>` 泛型直出，还要一个能在单测里起本地服务的测试服务器。

### 3.2 设计要点

- 请求链路：`RequestBuilder`（requests/axios 风格链式）→ `HttpClient::Execute` → `Chain` 拦截器责任链（OkHttp 风格）→ cpr/curl 真实发送（跨请求复用 DNS/SSL 会话/TCP 连接）→ Response 沿链回溯。
- 配置两级：client 级（拦截器/超时/日志全实例共享）+ request 级（链式覆盖）。
- 同步 + 异步（回调 + `std::future`）；依赖 cpr 与 nlohmann/json（`COMMON_WITH_NETWORK` 开关）。

### 3.3 调用示意

```cpp
common::HttpClient client;
client.Get("/v1/items").Query("page", "1").Header("X-App", "demo").Send();
```

### 3.4 典型案例

`examples/network_example.cpp`（需要网络依赖的 preset，如 `full`）。

## 4.net：宿主注入传输层的 HTTP 编排

代码：`net/http_client.h` / `.cpp`（`common::net::HttpClient`）

### 4.1 背景

跨平台应用里"重试 / 超时 / 鉴权"策略应全平台一致，但网络栈最好交给宿主（Chromium、Android 平台 API、libcurl 或测试 mock）。库内不做 DNS、不做 TLS、零网络 I/O，才能被 C ABI（`yc_http_*`）与任何宿主复用。

### 4.2 设计要点

- 宿主实现 `Transport::Send(req, complete)`（任意线程回调**恰好一次**）与 `Transport::Cancel`；`Options.transport` 必填，为空 `Create` 返回 `kInvalidArg`。
- 客户端负责：`base_url` 拼接（绝对地址透传）、默认头合并（`SetHeader` / `SetBearer`）、总超时、失败重试（指数退避 + 等分抖动，**只重试幂等方法**，条件为传输层报错/超时/5xx 且 `retry_on_5xx`）、取消（done 以 `kCancelled` 收尾）。
- done 对每个请求**恰好调用一次**；未指定 `callback_executor` 时在传输层回调线程上调用。请求上下文按引用计数持有，客户端先于请求结束销毁也安全。
- 重试等待与超时定时器由内部串行执行器承担（无线程构建下用宿主的 callback_executor，都没有则不超时、重试立即发起）。

### 4.3 调用示意

```cpp
class MyTransport : public common::net::Transport { /* 包一层 libcurl */ };
MyTransport transport;
common::net::Options o; o.base_url = "https://api.example.com"; o.transport = &transport;
std::unique_ptr<common::net::HttpClient> client;
common::net::HttpClient::Create(o, &client);
client->SetBearer("token");
common::net::Request req; req.url = "/v1/items";   // 相对路径 → 拼上 base_url
client->Send(req, [](const common::net::Response& r) { /* 恰好一次 */ });
```

### 4.4 典型案例

`examples/net_example.cpp`：MockTransport 演示 base_url 拼接、默认头、POST 透传不重试、GET 5xx 重试到成功、Cancel、边界（无 transport / 相对路径无 base_url / 关停后 kState）。

## 5.eventbus：两条事件总线（EventBus 与 TopicBus）

代码：`eventbus/event_bus.h` / `.cpp`（legacy）与 `eventbus/topic_bus.h` / `.cpp`（新增）

### 5.1 背景

模块间解耦通信的观察者模式：网络层发事件，UI 层自己订阅，双方互不依赖。C++ 业务用 JSON 载荷最方便；跨语言回调需要不透明字节载荷与更精确的通配。

### 5.2 设计要点

- **`event::EventBus`（legacy）**：主题字符串 + `"sensor.*"` 前缀通配；载荷 `nlohmann::json`；同步派发与异步队列；依赖 json。
- **`common::TopicBus`（新增）**：主题以 `.` 分段，订阅模式三级——精确匹配、`*`（恰好一段）、`#`（零段或多段），`#` 兜底匹配全部；载荷是不透明字节（约定 UTF-8 文本，不解析）。
  - `Publish` 同步：调用线程依次调用匹配订阅者，返回时已全部调完，`out_count` 给命中数；
  - `Post` 异步：拷贝载荷，在投递执行器（缺省内部串行线程）上按序调用；
  - 非法模式（空、空段、通配符不是整段）返回 `kInvalidArg`；发布主题含通配符同样被拒；
  - `Unsubscribe` 后回调不再执行（回调在其他线程执行中会等其结束）；订阅者抛异常被捕获记日志（tag `yc.bus`），不影响其他订阅者。

### 5.3 调用示意

```cpp
std::unique_ptr<common::TopicBus> bus;
common::TopicBus::Create(nullptr, &bus);            // nullptr：内部建串行投递线程
bus->Subscribe("media.*", [](const common::TopicBus::Event& e) { /* ... */ });
int hit = 0;
bus->Publish("media.play", payload.data(), payload.size(), &hit);  // 同步，hit=命中数
```

### 5.4 典型案例

`examples/eventbus_example.cpp`（EventBus：前缀通配、同步/异步）与 `examples/topic_bus_example.cpp`（三级通配矩阵、seq、异步 Post、非法模式边界、Unsubscribe）。
