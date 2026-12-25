// =====================================================================
// ch18_feature_map.cpp
// 来源文档：packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/18.特性图谱.md
// 章节标题：第 18 章 C++ 关键特性速览
// 编译命令：clang++ -std=c++20 -Wall ch18_feature_map.cpp -o ch18
// 用法说明：
//   ./ch18        进交互菜单
//   ./ch18 5      直接跑指定案例（支持前缀匹配，如 ./ch18 1）
// 说明：本章多为特性矩阵表格（01/03/07/08/09 节无代码，跳过）；
//       02/04/05/06 各有一个「最小示例」，10 为新手陷阱，11 为思考题。
//       06 节的 std::expected / std::println 需要 GCC14 或更新的 libc++，
//       本机 Apple clang 的 libc++ 暂不支持，案例中用最小 Result 结构
//       等价模拟，并在注释中说明。
// =====================================================================

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <optional>
#include <memory>
#include <algorithm>
#include <ranges>
#include <concepts>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <variant>

// ---------------------------------------------------------------
// 案例 5 的 Concepts（模板与 concept 必须位于命名空间作用域）
// 文档原例：concept Numeric = std::integral<T> || std::floating_point<T>;
// ---------------------------------------------------------------
template <typename T>
concept Ch18Numeric = std::integral<T> || std::floating_point<T>;

template <Ch18Numeric T>
static auto ch18Square(T x) { return x * x; }

// ---------------------------------------------------------------
// 案例 6 的 std::expected 等价模拟
// 说明：std::expected<int, std::string>（C++23）在 Apple clang 的
//       libc++ 中尚未提供，这里用最小 Result<T, E> 结构复现文档中
//       expected 的使用方式与语义（有值 / 有错误二选一）。
// ---------------------------------------------------------------
template <typename T, typename E>
class Ch18Result {
public:
    static Ch18Result Ok(T v)  { Ch18Result r; r.ok_ = true; r.val_ = std::move(v); return r; }
    static Ch18Result Err(E e) { Ch18Result r; r.ok_ = false; r.err_ = std::move(e); return r; }

    explicit operator bool() const { return ok_; }   // 相当于 expected 的 if (r)
    const T& value() const { return val_; }          // 相当于 *r
    const E& error() const { return err_; }          // 相当于 r.error()

private:
    Ch18Result() = default;
    bool ok_ = false;
    T val_{};
    E err_{};
};

// 文档原例：std::expected<int, std::string> parse_int(const std::string& s)
static Ch18Result<int, std::string> ch18ParseInt(const std::string& s) {
    try {
        return Ch18Result<int, std::string>::Ok(std::stoi(s));
    } catch (...) {
        return Ch18Result<int, std::string>::Err("invalid number: " + s);
    }
}

// ---------------------------------------------------------------
// 案例 2 C++11 重要特性：移动语义最小代码
// ---------------------------------------------------------------
static void case_18_2() {
    using namespace std;
    cout << "\n===== 2 C++11 重要特性：移动语义最小代码 =====\n";

    string a = "hello";
    cout << "移动前: a = \"" << a << "\"\n";
    string b = std::move(a);  // 把 a 的内部缓冲"移给" b，避免拷贝
    // 此时 a 处于"已被移动"状态，可析构、可重新赋值，不可读
    cout << "移动后: b = \"" << b << "\", a.size() = " << a.size()
              << "（a 的缓冲已被移走）\n";

    // 补充演示 unique_ptr 的移动（只能移动不能拷贝）
    auto p1 = make_unique<int>(42);
    auto p2 = std::move(p1);  // unique_ptr 所有权只能 move
    cout << "unique_ptr move: *p2 = " << *p2
              << ", p1 == nullptr ? " << (p1 == nullptr) << "\n";
}

// ---------------------------------------------------------------
// 案例 4 C++17 重要特性：optional + if-init + 结构化绑定
// ---------------------------------------------------------------
static void case_18_4() {
    using namespace std;
    cout << "\n===== 4 C++17 重要特性：示例「C++17 让代码瞬间舒服」 =====\n";

    auto find_score = [](const map<string, int>& m,
                         const string& name) -> optional<int> {
        if (auto it = m.find(name); it != m.end()) {  // ① if-init + ② structured bindings
            auto& [key, val] = *it;
            (void)key;
            return val;
        }
        return nullopt;
    };

    map<string, int> scores{{"Alice", 90}, {"Bob", 85}};
    if (auto s = find_score(scores, "Alice"); s) {
        cout << "Alice: " << *s << "\n";
    }
    if (auto s = find_score(scores, "Carol"); s) {
        cout << "Carol: " << *s << "\n";
    } else {
        cout << "Carol: 未找到（optional 为空）\n";
    }
}

// ---------------------------------------------------------------
// 案例 5 C++20 重要特性：Concepts + Ranges 组合
// ---------------------------------------------------------------
static void case_18_5() {
    using namespace std;
    cout << "\n===== 5 C++20 重要特性：Concepts + Ranges 组合 =====\n";

    // concept/template 见文件头：Ch18Numeric / ch18Square
    cout << "square(4)  = " << ch18Square(4) << "\n";
    cout << "square(2.5) = " << ch18Square(2.5) << "\n";

    vector v{1, 2, 3, 4, 5};
    cout << "Ranges 管道: ";
    for (auto x : v | std::views::filter([](int n) { return n % 2; })
                    | std::views::transform([](int n) { return ch18Square(n); })) {
        cout << x << " ";   // 1 9 25
    }
    cout << "\n";

    // 违反 concept 的错误信息演示（编译错误，注释保留）：
    // ch18Square("hi");  // ❌ 约束失败：std::string 不满足 Ch18Numeric
    cout << "// ch18Square(\"hi\");  // ❌ Concepts 让报错从 1000 行降到 5 行\n";
}

// ---------------------------------------------------------------
// 案例 6 C++23 重要特性：std::expected 替代异常
// 说明：Apple clang 的 libc++ 暂无 <expected>，用文件头的
//       Ch18Result<T,E> 等价模拟（接口与 expected 对应）。
// ---------------------------------------------------------------
static void case_18_6() {
    using namespace std;
    cout << "\n===== 6 C++23 重要特性：std::expected 替代异常 =====\n";

    cout << "（本机 libc++ 暂不支持 std::expected/std::println，"
              "以下用 Result<T,E> 模拟，接口一一对应）\n";

    auto r = ch18ParseInt("abc");
    if (r) cout << "got " << r.value() << "\n";
    else   cout << "error: " << r.error() << "\n";

    auto r2 = ch18ParseInt("42");
    if (r2) cout << "got " << r2.value() << "\n";
    else    cout << "error: " << r2.error() << "\n";

    cout << "语义：成功时携带 int，失败时携带 string 错误信息——"
              "比异常更轻量的错误处理。\n";
}

// ---------------------------------------------------------------
// 案例 10 本章新手陷阱 Top 5
// ---------------------------------------------------------------
static void case_18_10() {
    using namespace std;
    cout << "\n===== 10 本章新手陷阱 Top 5 =====\n";

    // ---- 陷阱 1：以为「我会 C++17 = 我会现代 C++」 ----
    cout << "[陷阱1] C++17 只是基线，至少要能说出 Concepts/Ranges/协程"
              "「解决了什么问题」。\n";

    // ---- 陷阱 2：把 C++20 写出 C++03 的样子 ----
    cout << "[陷阱2] 形似 C++03 vs 真正的 C++20：\n";
    {
        vector<int> v{-1, 2, -3, 4, 5};
        cout << "  ❌ C++03 风格: ";
        for (vector<int>::iterator it = v.begin(); it != v.end(); ++it) {
            if (*it > 0) cout << *it << " ";
        }
        cout << "\n";
        cout << "  ✅ C++20 风格: ";
        for (auto x : v | std::views::filter([](int n) { return n > 0; })) {
            cout << x << " ";
        }
        cout << "\n";
    }

    // ---- 陷阱 3：用了智能指针仍然写出循环引用 ----
    cout << "[陷阱3] 循环引用：\n";
    // 文档原例（❌ 互相 shared_ptr，永不释放）：
    //   struct Node {
    //       std::shared_ptr<Node> next;
    //       std::shared_ptr<Node> prev;   // ❌ 循环引用，永不释放
    //   };
    // 正解：其中一方用 std::weak_ptr。下面给出安全演示：
    {
        struct Node {
            std::shared_ptr<Node> next;
            std::weak_ptr<Node>   prev;   // ✅ weak_ptr 打破循环
            string name;
            explicit Node(string n) : name(std::move(n)) {}
            ~Node() { cout << "  ~Node(" << name << ") 被释放了\n"; }
        };
        auto a = make_shared<Node>("A");
        auto b = make_shared<Node>("B");
        a->next = b;
        b->prev = a;  // weak 引用，不增加引用计数
        // 让 b 只剩 a->next 一个强引用，再观察引用计数
        auto holder = b;   // holder 也持有 b（演示用）
        b.reset();
        cout << "  a->next.use_count() = " << a->next.use_count()
                  << "（a->next 与 holder 各 1 个强引用，prev 是 weak 不计数）\n";
        holder.reset();
        cout << "  holder 释放后 a->next.use_count() = " << a->next.use_count()
                  << "（只剩 a->next）\n";
        a.reset();
        cout << "  a 释放 -> 链条断开，两个 Node 均正常析构（无泄漏）\n";
    }

    // ---- 陷阱 4：在头文件用 std::optional 但忘记 <optional> ----
    cout << "[陷阱4] 用什么类型就 include 什么头文件（optional/variant/span...）。\n";

    // ---- 陷阱 5：以为 auto 永远是好事 ----
    cout << "[陷阱5] auto 的无符号陷阱（可安全演示）：\n";
    {
        vector<int> vec = {1, 2, 3};
        auto x = vec.size();   // x 是 size_t（无符号）
        cout << "  auto x = vec.size(); -> x = " << x << " (size_t)\n";
        // if (x - 5 < 0)  // ❌ 永远 false（无符号下溢回绕成巨大正数）
        cout << "  x - 5 = " << (x - 5)
                  << " —— 无符号溢出回绕，\"x-5 < 0\" 永远 false！\n";
        if (x < 5) {
            cout << "  正确写法: if (x < 5) 提前 return/跳过\n";
        }
    }
}

// ---------------------------------------------------------------
// 案例 11 思考题 Q3/Q4：同一任务的 C++17 写法 vs C++20 Ranges 写法
// 「读文件、按行解析整数、过滤大于 0 的、求和」
// 文件读写放在临时目录并在结束前删除。
// ---------------------------------------------------------------
static void case_18_11() {
    using namespace std;
    namespace fs = std::filesystem;
    cout << "\n===== 11 思考题 Q3/Q4：C++17 vs C++20 Ranges 实战对比 =====\n";

    // 准备临时数据文件（结束前删除）
    fs::path tmp = fs::temp_directory_path() / "ch18_ranges_demo.txt";
    {
        ofstream out(tmp);
        out << "1\n-2\n3\nabc\n4\n-5\n10\n";
    }

    // ---- Q3：只用 C++17 实现 ----
    cout << "-- C++17 写法 --\n";
    {
        ifstream in(tmp);
        long long sum = 0;
        string line;
        while (std::getline(in, line)) {          // 读文件
            try {
                int n = std::stoi(line);           // 按行解析整数
                if (n > 0) sum += n;               // 过滤大于 0 的并求和
            } catch (const std::invalid_argument&) {
                // 跳过非数字行
            } catch (const std::out_of_range&) {
                // 跳过超范围行
            }
        }
        cout << "  sum = " << sum << "\n";
    }

    // ---- Q4：用 C++20 Ranges 重写 ----
    cout << "-- C++20 Ranges 写法 --\n";
    {
        ifstream in(tmp);
        string content((std::istreambuf_iterator<char>(in)),
                        std::istreambuf_iterator<char>());
        auto toInt = [](const std::string& s) -> int {
            try { return std::stoi(s); } catch (...) { return 0; }  // 非数字按 0（将被过滤）
        };
        auto lines = content | std::views::split('\n')
                             | std::views::transform([](auto&& r) {
                                   std::string s;
                                   for (char c : r) s.push_back(c);
                                   return s;
                               })
                             | std::views::filter([](const std::string& s) {
                                   return !s.empty();
                               })
                             | std::views::transform(toInt)
                             | std::views::filter([](int n) { return n > 0; });
        long long sum = 0;
        for (int n : lines) sum += n;
        cout << "  sum = " << sum << "（管道式：读 -> 解析 -> 过滤 -> 累加）\n";
    }

    cout << "对比：C++17 是命令式循环；C++20 Ranges 把每一步意图显式表达为\n"
              "管道阶段，可读性更高（代价是熟悉 view 组合的学习成本）。\n";

    // 清理临时文件
    std::error_code ec;
    fs::remove(tmp, ec);
    if (ec) cout << "（临时文件删除失败: " << ec.message() << "）\n";
    else    cout << "临时文件已删除: " << tmp << "\n";
}

// =====================================================================
// main：统一菜单骨架（与本目录其他 chNN 文件保持一致）
// =====================================================================
struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"2",  "C++11：移动语义最小代码", case_18_2},
    {"4",  "C++17：optional/if-init/结构化绑定", case_18_4},
    {"5",  "C++20：Concepts + Ranges", case_18_5},
    {"6",  "C++23：expected 替代异常（模拟）", case_18_6},
    {"10", "本章新手陷阱 Top 5", case_18_10},
    {"11", "思考题 Q3/Q4：C++17 vs Ranges 实战", case_18_11},
};

static void printMenu() {
    std::cout << "\n========== ch18_feature_map 案例菜单 ==========\n";
    for (std::size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
        std::cout << "  [" << kCases[i].id << "] " << kCases[i].title << "\n";
    }
    std::cout << "  输入案例编号或序号运行；a=全部运行；q=退出\n";
    std::cout << "===============================================\n";
}

int main(int argc, char** argv) {
    const std::size_t n = sizeof(kCases) / sizeof(kCases[0]);

    // 1) 有命令行参数：与 kCases[].id 做前缀匹配，命中即运行后返回
    if (argc > 1) {
        std::string arg = argv[1];
        bool matched = false;
        for (std::size_t i = 0; i < n; ++i) {
            std::string id = kCases[i].id;
            if (arg == id || (arg.size() >= 1 && id.compare(0, arg.size(), arg) == 0) ||
                (arg.size() >= 1 && arg[0] >= '1' && arg[0] <= '9' &&
                 std::to_string(i + 1) == arg)) {
                std::cout << "---------- 案例 " << kCases[i].id << " "
                          << kCases[i].title << " ----------\n";
                kCases[i].fn();
                matched = true;
                break;
            }
        }
        if (!matched) {
            std::cout << "未找到案例 \"" << arg << "\"，可用案例：\n";
            printMenu();
        }
        return 0;
    }

    // 2) 无参数：交互菜单
    printMenu();
    std::string line;
    while (true) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) break;  // EOF -> 退出
        if (line == "q" || line == "Q") break;
        if (line == "a" || line == "A") {
            for (std::size_t i = 0; i < n; ++i) {
                std::cout << "---------- 案例 " << kCases[i].id << " "
                          << kCases[i].title << " ----------\n";
                kCases[i].fn();
            }
            continue;
        }
        // 序号匹配
        bool ran = false;
        for (std::size_t i = 0; i < n; ++i) {
            if (std::to_string(i + 1) == line) {
                std::cout << "---------- 案例 " << kCases[i].id << " "
                          << kCases[i].title << " ----------\n";
                kCases[i].fn();
                ran = true;
                break;
            }
        }
        // id 前缀匹配
        if (!ran) {
            for (std::size_t i = 0; i < n; ++i) {
                std::string id = kCases[i].id;
                if (line == id || (line.size() >= 1 && id.compare(0, line.size(), line) == 0)) {
                    std::cout << "---------- 案例 " << kCases[i].id << " "
                              << kCases[i].title << " ----------\n";
                    kCases[i].fn();
                    ran = true;
                    break;
                }
            }
        }
        if (!ran) printMenu();
    }
    return 0;
}
