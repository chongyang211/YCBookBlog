// ============================================================================
// cache/lru_cache.h — common::cache 数据缓存（header-only 模板）
//
// 功能：线程安全的 LRU + TTL 缓存：容量满时淘汰"最久未使用"的条目，
//       每个条目可带存活时间，到点自动失效；支持 JSON 文件落盘与恢复
// 使用场景：接口结果缓存、热点数据缓存等需要"自动淘汰 + 自动过期"的场合
// 关系：无实现文件（模板只能放头文件）；持久化用 nlohmann/json；
//       示例见 examples/cache_example.cpp
//
// 核心原理（LRU 的 O(1) 实现，经典面试题手法）：
//   std::list 维护条目顺序，队头 = 最近使用，队尾 = 最久未用；
//   std::unordered_map 存 key 到 list 迭代器的映射，实现 O(1) 定位；
//   命中时把节点 splice（链表内搬移，不重新分配内存）到队头；
//   淘汰时直接删队尾。两者配合，读写全是 O(1)。
// ============================================================================

#ifndef COMMON_CACHE_LRU_CACHE_H_
#define COMMON_CACHE_LRU_CACHE_H_

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>

// 落盘/恢复用的 JSON 库（common 工程统一依赖）
#include "nlohmann/json.hpp"

namespace cache {

// LRU + TTL 缓存模板
// 模板参数：K 键类型（需可做 unordered_map 的键、可转 JSON）；V 值类型（需可转 JSON）
template <typename K, typename V>
class LruTtlCache {
public:
    // 淘汰/过期通知回调：key 与被移除的值；容量淘汰与覆盖旧值时触发
    using EvictCallback = std::function<void(const K&, const V&)>;

    // 统计快照：命中率排查全靠它
    struct Stats {
        std::uint64_t hits = 0;       // 命中次数
        std::uint64_t misses = 0;     // 未命中次数（含已过期）
        std::uint64_t evicted = 0;    // 因容量满被淘汰的次数
        std::uint64_t expired = 0;    // 因 TTL 到期被清除的次数
    };

    // max_size：最大条目数，0 会被钳制成 1（缓存总得有个容量）
    explicit LruTtlCache(std::size_t max_size)
        : max_size_(max_size == 0 ? 1 : max_size) {}

    // 写入/更新一条缓存
    // ttl：存活时长；传默认值（0）表示永不过期
    // 覆盖已有 key 时：值与 TTL 都被刷新，并把节点提为"最近使用"
    void Put(const K& key, V value,
             std::chrono::milliseconds ttl = std::chrono::milliseconds::zero()) {
        std::lock_guard<std::mutex> lock(mtx_);   // 所有操作全程持锁：粒度就是整条缓存操作
        auto now = Clock::now();
        auto it = index_.find(key);
        if (it != index_.end()) {                 // 已存在：原位更新（不是淘汰再插）
            auto node = it->second;               // list 迭代器指向该节点
            if (evict_cb_) {                      // 旧值即将被覆盖，交给回调处理（写回磁盘等）
                evict_cb_(key, node->value);
            }
            node->value  = std::move(value);      // 刷新值
            node->expire = Expiry(now, ttl);      // 刷新到期时间
            items_.splice(items_.begin(), items_, node);  // O(1) 提到队头 = 最近使用
            return;
        }
        // 新条目插到队头
        items_.push_front(Node{key, std::move(value), Expiry(now, ttl)});
        index_[key] = items_.begin();             // 建立哈希索引
        EvictOverLocked();                        // 可能超容，顺手检查淘汰
    }

    // 读取缓存：命中返回值并刷新"最近使用"；未命中或已过期返回空
    std::optional<V> Get(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) {                 // 根本没有这个 key
            stats_.misses++;
            return std::nullopt;
        }
        auto node = it->second;
        if (IsExpiredLocked(*node, Clock::now())) {  // 有但已过期：清掉并计一次 miss
            stats_.expired++;
            stats_.misses++;
            RemoveLocked(it);
            return std::nullopt;
        }
        items_.splice(items_.begin(), items_, node);  // 命中：提到队头（LRU 的"使用"）
        stats_.hits++;
        return node->value;                       // 拷贝一份返回，缓存内部状态不受外部修改影响
    }

    // 主动删除一条：存在返回 true；Erase/Clear 不触发淘汰回调（调用方自己删的不算"淘汰"）
    bool Erase(const K& key) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = index_.find(key);
        if (it == index_.end()) {
            return false;
        }
        RemoveLocked(it);
        return true;
    }

    // 当前条目数（自动清理过期项后统计）
    std::size_t Size() {
        std::lock_guard<std::mutex> lock(mtx_);
        SweepExpiredLocked(Clock::now());         // 顺手清过期，让 Size 更接近真实可用量
        return items_.size();
    }

    // 清空全部缓存（含未过期条目）
    void Clear() {
        std::lock_guard<std::mutex> lock(mtx_);
        items_.clear();                           // list 清空，析构所有值
        index_.clear();                           // 索引同步清空
    }

    // 设置淘汰回调（可随时更换；传 nullptr 取消）
    void SetEvictCallback(EvictCallback cb) {
        std::lock_guard<std::mutex> lock(mtx_);
        evict_cb_ = std::move(cb);
    }

    // 取统计快照（线程安全）
    Stats GetStats() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return stats_;
    }

    // -----------------------------------------------------------------------
    // 持久化：整表落盘为 JSON 文件 / 从 JSON 文件恢复
    // 要求 K、V 都能被 nlohmann::json 隐式转换（字符串、数值、json、容器等均可）
    // -----------------------------------------------------------------------

    // 落盘：把所有未过期条目写到 path（原子性：先写临时文件再改名，写一半崩溃不毁旧档）
    bool Dump(const std::string& path) const {
        std::lock_guard<std::mutex> lock(mtx_);
        auto now = Clock::now();
        nlohmann::json arr = nlohmann::json::array();   // 用数组存条目，key 无需当 JSON 对象键
        for (const auto& node : items_) {
            if (IsExpiredLocked(node, now)) {     // 已过期的条目没必要存
                continue;
            }
            nlohmann::json e;
            e["key"] = node.key;                  // K 转 JSON
            e["value"] = node.value;              // V 转 JSON
            // 到期时间存"距纪元的毫秒数"；0 表示永不过期
            e["expire_ms"] = node.expire.time_since_epoch().count() == 0
                                 ? 0
                                 : std::chrono::duration_cast<std::chrono::milliseconds>(
                                       node.expire.time_since_epoch()).count();
            arr.push_back(std::move(e));
        }
        // 先写临时文件再 rename：rename 在 POSIX 上原子，断电也不会留下半截文件
        std::string tmp = path + ".tmp";
        {
            std::ofstream out(tmp);               // 覆盖写临时文件
            if (!out.is_open()) {
                return false;
            }
            out << arr.dump();                    // 序列化整个数组
            if (!out.good()) {                    // 磁盘满等写失败
                return false;
            }
        }
        std::error_code ec;
        std::filesystem::rename(tmp, path, ec);   // 原子改名成正式文件
        return !ec;
    }

    // 恢复：读回 Dump 写的文件；剩余 TTL 按落盘时的绝对到期时间换算
    bool Load(const std::string& path) {
        std::ifstream in(path);                   // 读文件
        if (!in.is_open()) {
            return false;
        }
        nlohmann::json arr;
        try {
            in >> arr;                            // JSON 语法错误会抛异常，接住返回 false
        } catch (const nlohmann::json::exception&) {
            return false;
        }
        if (!arr.is_array()) {                    // 格式不对拒收
            return false;
        }
        auto now = Clock::now();
        std::lock_guard<std::mutex> lock(mtx_);
        items_.clear();                           // 先清空再恢复，语义是"整表替换"
        index_.clear();
        // 注意：这里不能调用公开的 Put/Clear（它们内部也加锁，std::mutex 不可重入会死锁），
        // 所以直接操作内部结构。
        // 倒序遍历 + 队头插入：使重建后的 LRU 新旧顺序与落盘时一致（数组首元素 = 最近使用）
        for (auto it = arr.rbegin(); it != arr.rend(); ++it) {
            const auto& e = *it;
            K key = e.at("key").get<K>();         // JSON 转回 K
            V value = e.at("value").get<V>();     // JSON 转回 V
            auto expire_ms = e.value("expire_ms", 0LL);   // 老文件没有该字段视为永不过期
            TimePoint expire{};                   // 默认 = 永不过期（epoch 零值）
            if (expire_ms > 0) {                  // 带 TTL 的条目：直接还原绝对到期时刻
                if (std::chrono::milliseconds(expire_ms) <= now.time_since_epoch()) {
                    continue;                     // 落盘期间已过期：直接丢
                }
                expire = TimePoint(std::chrono::milliseconds(expire_ms));
            }
            items_.push_front(Node{key, std::move(value), expire});  // 重建链表节点
            index_[key] = items_.begin();         // 重建索引
        }
        return true;
    }

private:
    // 到期时间统一用 system_clock：落盘要存"墙上时间"的绝对值，steady_clock 不行
    using Clock = std::chrono::system_clock;
    using TimePoint = Clock::time_point;

    // 一个缓存条目（list 节点）
    struct Node {
        K key;                       // 冗余存 key：淘汰回调时要用，map 里取反而绕
        V value;                     // 缓存的值
        TimePoint expire;            // 到期时刻；epoch（count==0）表示永不过期
    };

    // 由 now 和 ttl 算出到期时刻；ttl<=0 表示永不过期（存 epoch 零值）
    static TimePoint Expiry(TimePoint now, std::chrono::milliseconds ttl) {
        if (ttl <= std::chrono::milliseconds::zero()) {
            return TimePoint{};      // epoch 零值 = "无 TTL" 的哨兵
        }
        return now + ttl;
    }

    // 条目是否已到期
    static bool IsExpiredLocked(const Node& node, TimePoint now) {
        return node.expire.time_since_epoch().count() != 0 && node.expire <= now;
    }

    // 删除一个条目（it 是 index_ 里的位置）：先回调，再摘链表、删索引
    void RemoveLocked(typename std::unordered_map<K,
                          typename std::list<Node>::iterator>::iterator it) {
        auto node = it->second;
        items_.erase(node);       // 从链表摘除（析构值）
        index_.erase(it);         // 从索引删除
    }

    // 容量淘汰：超容就从队尾（最久未用）开始删
    void EvictOverLocked() {
        while (items_.size() > max_size_) {
            auto& oldest = items_.back();      // 队尾 = 最久未使用
            if (evict_cb_) {
                evict_cb_(oldest.key, oldest.value);  // 先让回调处理（可能要写回磁盘等）
            }
            index_.erase(oldest.key);          // 摘索引
            items_.pop_back();                 // 摘链表
            stats_.evicted++;                  // 计一次容量淘汰
        }
    }

    // 全表扫描清过期项（Size 用；Get 是单点检查不需要全扫）
    void SweepExpiredLocked(TimePoint now) {
        auto it = items_.begin();
        while (it != items_.end()) {
            if (IsExpiredLocked(*it, now)) {
                stats_.expired++;
                index_.erase(it->key);         // 先删索引（key 还在手里）
                it = items_.erase(it);         // erase 返回下一个位置，避免迭代器失效
            } else {
                ++it;
            }
        }
    }

    // ---- 成员 ----
    mutable std::mutex mtx_;    // 全部状态的总锁：缓存操作不是热点路径，简单压倒精巧
    std::size_t max_size_;      // 容量上限
    std::list<Node> items_;     // LRU 双向链表：队头 = 最近使用，队尾 = 最久未用
    std::unordered_map<K, typename std::list<Node>::iterator> index_;  // key 到链表节点的 O(1) 索引
    EvictCallback evict_cb_;    // 淘汰/覆盖回调（可空）
    Stats stats_;               // 命中/未命中/淘汰/过期计数
};

}  // namespace cache

#endif  // COMMON_CACHE_LRU_CACHE_H_
