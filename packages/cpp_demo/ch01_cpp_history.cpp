// =====================================================================
// ch01_cpp_history.cpp
// 来源文档：packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/01.Cpp简史.md
// 章节标题：第 1 章 C++ 简史与版本演进
// 编译命令：clang++ -std=c++20 -Wall ch01_cpp_history.cpp -o ch01
// 用法说明：
//   ./ch01        进交互菜单
//   ./ch01 1.1    直接跑指定案例（支持前缀匹配，如 ./ch01 1）
// 说明：本章以史话为主、代码少；纯历史叙述小节（02 诞生 / 04 停滞十年 /
//       08 C++23/26 展望 / 09 版本选择 / 12 推荐阅读）无代码或仅表格，
//       按「有代码才做案例」的原则跳过；6.1/6.2 为特性表格，此处补充
//       一个可运行的特性演示（已在注释中说明）。
// =====================================================================

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <optional>
#include <variant>
#include <string_view>
#include <thread>
#include <atomic>
#include <typeinfo>
#include <algorithm>

// 陷阱 4 的模板别名演示需要位于命名空间作用域（模板不能定义在函数内部）
template <typename T>
using Ch01VecOf = std::vector<T>;

// ---------------------------------------------------------------
// 案例 1.1 「三套写法」对比：1985 / 2003 / 2017 三代 C++ 如何动态分配字符串
// ---------------------------------------------------------------
static void case_1()
{
    using namespace std;
    cout << "\n===== 1.1 三套写法对比：同一个问题，三种时代的答案 =====\n";
    char name[] = "C++";
}

static void case_1_1() {
    using namespace std;
    cout << "\n===== 1.1 三套写法对比：同一个问题，三种时代的答案 =====\n";

    // 写法 A：1985 年的 C++（"C with Classes"风格）
    {
        char* name = (char*)malloc(64);
        if (name != nullptr) {
            strcpy(name, "C++");  // C 风格字符串操作（macOS 上 strcpy 可用）
            cout << "写法 A (malloc/free)   : " << name << "\n";
            free(name);
        }
    }

    // 写法 B：2003 年的 C++（"Effective C++ 1st"风格）
    {
        string* name = new string("C++");
        // ... 必须记得 delete，否则内存泄漏
        cout << "写法 B (new/delete)    : " << *name << "\n";
        delete name;
    }

    // 写法 C：2017 年以后的现代 C++
    {
        string name = "C++";  // 栈对象，自动释放，零负担
        cout << "写法 C (栈对象 RAII)   : " << name << "\n";
    }

    cout << "三套写法至今都能编译过、都能跑通——本书教你选「正确而现代」的那一种。\n";
}

// ---------------------------------------------------------------
// 案例 3.3 C++98/03 时代的典型写法（没有 auto / nullptr / 智能指针）
// ---------------------------------------------------------------
static void case_3_3() {
    using namespace std;
    cout << "\n===== 3.3 C++98/03 时代的写法长什么样 =====\n";

    vector<string> names;
    names.push_back("Alice");
    names.push_back("Bob");

    // 没有 auto，迭代器类型必须写全
    for (vector<string>::iterator it = names.begin(); it != names.end(); ++it) {
        cout << *it << "\n";
    }

    // 没有 nullptr，只能用 0 或 NULL
    int* p = NULL;
    (void)p;
    cout << "int* p = NULL;  (p == " << (p == NULL ? "NULL" : "非空") << ")\n";

    // 没有 std::shared_ptr / std::unique_ptr（除非用 boost::）
    int* arr = new int[100];
    arr[0] = 42;
    cout << "new int[100] 分配成功, arr[0] = " << arr[0] << "\n";
    delete[] arr;  // 一定要记得，否则泄漏

    cout << "每一行都「能用、能跑」，但每一行都比 C++17 啰嗦 2-3 倍。\n";
}

// ---------------------------------------------------------------
// 案例 5.2 C++11 十大革命性特性逐个演示
// ---------------------------------------------------------------
static void case_5_2() {
    using namespace std;
    cout << "\n===== 5.2 C++11 十大革命性特性演示 =====\n";

    // 1) auto 类型推导：告别冗长的迭代器类型
    vector<int> v{1, 2, 3};
    for (auto it = v.begin(); it != v.end(); ++it) cout << *it << " ";
    cout << " <- 1) auto 推导迭代器\n";

    // 2) nullptr
    int* p = nullptr;
    cout << "2) nullptr: p == nullptr ? " << (p == nullptr) << "\n";

    // 3) 范围 for
    cout << "3) 范围 for: ";
    for (int x : v) cout << x << " ";
    cout << "\n";

    // 4) Lambda 表达式
    auto square = [](int x) { return x * x; };
    cout << "4) lambda: square(5) = " << square(5) << "\n";

    // 5) 右值引用 + 移动语义
    string s1 = "hello world, a long string to avoid SSO";
    string s2 = std::move(s1);  // 把 s1 的内部缓冲“移给” s2，避免拷贝
    cout << "5) 移动语义: s2 = \"" << s2 << "\", s1 已被移空(长度=" << s1.size() << ")\n";

    // 6) 智能指针
    auto up = make_unique<int>(42);
    cout << "6) 智能指针: *unique_ptr = " << *up << "（离开作用域自动释放）\n";

    // 7) std::thread / atomic（线程必须 join，保证安全）
    atomic<int> counter{0};
    thread t([&counter] {
        for (int i = 0; i < 1000; ++i) ++counter;
    });
    t.join();
    cout << "7) 线程 + atomic: counter = " << counter << "\n";

    // 8) 统一初始化 {}
    vector<int> v2{7, 8, 9};
    cout << "8) 统一初始化: v2 = {" << v2[0] << "," << v2[1] << "," << v2[2] << "}\n";

    // 9) 强类型枚举 enum class
    enum class Color { Red, Green, Blue };
    Color c = Color::Green;
    // int n = c;  // ❌ 不能隐式转 int（这正是它的价值）
    cout << "9) enum class: c == Color::Green ? " << (c == Color::Green) << "\n";

    // 10) constexpr 编译期计算
    constexpr int factorial5 = []() constexpr {
        int r = 1;
        for (int i = 2; i <= 5; ++i) r *= i;
        return r;
    }();
    cout << "10) constexpr: 5! = " << factorial5 << "（编译期已算好）\n";
}

// ---------------------------------------------------------------
// 案例 5.3 老 C++ 与现代 C++ 的写法对比（文档原样两段代码）
// ---------------------------------------------------------------
static void case_5_3() {
    using namespace std;
    cout << "\n===== 5.3 老 C++ 与现代 C++ 的写法对比 =====\n";

    cout << "-- ❌ C++98/03 写法 --\n";
    {
        vector<string> v;
        v.push_back("Alice");
        for (vector<string>::iterator it = v.begin(); it != v.end(); ++it) {
            cout << *it << "\n";
        }
    }

    cout << "-- ✅ C++11+ 写法 --\n";
    {
        vector<string> v{"Alice", "Bob", "Carol"};
        for (const auto& name : v) {
            cout << name << '\n';
        }
    }
    cout << "代码量减半，可读性翻倍——而且性能更好（移动语义）。\n";
}

// ---------------------------------------------------------------
// 案例 6.2 C++14 / C++17 特性演示
// 说明：文档 6.1 / 6.2 为特性表格，未给完整代码；此处按表格逐条
//       补充最小可运行演示，变量名与表格条目对应。
// ---------------------------------------------------------------
static void case_6_2() {
    using namespace std;
    cout << "\n===== 6.2 C++14 / C++17 特性演示（对应文档表格） =====\n";

    // ---- C++14 ----
    // auto 用作函数返回类型推导（C++11 只能尾置语法）
    auto add = [](int a, int b) -> int { return a + b; };
    cout << "[C++14] 返回类型推导: add(1,2) = " << add(1, 2) << "\n";

    // 泛型 Lambda：[](auto x) { ... }
    auto genericSquare = [](auto x) { return x * x; };
    cout << "[C++14] 泛型 lambda: square(3) = " << genericSquare(3)
              << ", square(2.5) = " << genericSquare(2.5) << "\n";

    // std::make_unique<T>(...)（C++11 漏写了！）
    auto p = make_unique<string>("make_unique");
    cout << "[C++14] make_unique: " << *p << "\n";

    // 二进制字面量 0b1010 + 数字分隔符 1'000'000
    cout << "[C++14] 0b1010 = " << 0b1010 << ", 1'000'000 = " << 1'000'000 << "\n";

    // ---- C++17 ----
    // 结构化绑定 auto [a, b] = pair;
    auto pr = pair<int, string>{42, "答案"};
    auto [num, word] = pr;
    cout << "[C++17] 结构化绑定: num=" << num << ", word=" << word << "\n";

    // if / switch 初始化语句
    if (int x = 7; x > 5) {
        cout << "[C++17] if-init: x = " << x << " > 5\n";
    }

    // if constexpr（模板里的编译期分支）
    auto describe = [](auto val) {
        if constexpr (is_integral_v<decltype(val)>) return "整数"s;
        else return "非整数"s;
    };
    cout << "[C++17] if constexpr: describe(1) = " << describe(1)
              << ", describe(1.5) = " << describe(1.5) << "\n";

    // std::optional<T>：「可能没有值」的标准表达
    auto findAge = [](const map<string, int>& m, string_view name) -> optional<int> {
        auto it = m.find(string(name));
        if (it != m.end()) return it->second;
        return nullopt;
    };
    map<string, int> ages{{"Alice", 30}};
    auto a = findAge(ages, "Alice");
    auto b = findAge(ages, "Bob");
    cout << "[C++17] optional: Alice 的年龄 = " << (a ? to_string(*a) : "无")
              << ", Bob 的年龄 = " << (b ? to_string(*b) : "无") << "\n";

    // std::variant<T1, T2,...>：类型安全的 union
    variant<int, string> vv = 100;
    cout << "[C++17] variant: 当前是 int? " << holds_alternative<int>(vv)
              << ", 值 = " << get<int>(vv) << "\n";

    // std::string_view：零拷贝字符串视图
    string_view sv = "hello, string_view";
    cout << "[C++17] string_view: 前 5 字符 = \"" << sv.substr(0, 5) << "\"（零拷贝）\n";

    // 折叠表达式 (args + ...)
    auto sumAll = [](auto... args) { return (args + ...); };
    cout << "[C++17] 折叠表达式: (1+2+3+4) = " << sumAll(1, 2, 3, 4) << "\n";

    // 嵌套命名空间 namespace a::b::c {} 在本文件无法函数内演示，
    // 参见 ch02 案例文件中的命名空间案例。
    cout << "[C++17] 嵌套命名空间 / filesystem / CTAD 等参见对应章节案例。\n";
}

// ---------------------------------------------------------------
// 案例 7.2 太空船运算符 <=> 与 std::format（C++20）
// ---------------------------------------------------------------
static void case_7_2() {
    using namespace std;
    cout << "\n===== 7.2 太空船运算符 <=> 与 std::format =====\n";

    // C++20 之前：要让一个类支持比较，要写 6 个运算符
    // bool operator==(const A&) const;  operator!=  operator<
    // operator<=  operator>  operator>=   —— 共 6 个！
    //
    // C++20 之后：一个 <=> 全搞定
    struct Version {
        int major;
        int minor;
        auto operator<=>(const Version&) const = default;  // 默认按字段顺序比较
    };

    Version v1{1, 9};
    Version v2{2, 0};
    cout << "struct A { auto operator<=>(const A&) const = default; };\n";
    cout << "v1{1,9} <  v2{2,0} : " << (v1 < v2) << "\n";
    cout << "v1{1,9} <= v2{2,0} : " << (v1 <= v2) << "\n";
    cout << "v1{1,9} == v1{1,9} : " << (v1 == Version{1, 9}) << "\n";
    cout << "一个 <=> 自动生成全部 6 个比较运算符。\n";

    // std::format：Python 风格格式化
    string name = "C++";
    int age = 40;
    cout << format("std::format: Hello, {}! You are {} years old.\n", name, age);
}

// ---------------------------------------------------------------
// 案例 10 本章新手陷阱 Top 5（含 NULL/nullptr 歧义、typedef vs using、
//         vector<bool>「怪物」等文档提到的对比演示）
// ---------------------------------------------------------------
static void case_10() {
    using namespace std;
    cout << "\n===== 10 本章新手陷阱 Top 5 =====\n";

    // ---- 陷阱 1：简历写「精通 C++」却说不出 C++17 特性 ----
    cout << "[陷阱1] 正确姿势：写「熟悉 C++17」，并能脱口说出结构化绑定、"
              "if-init、std::optional、std::filesystem……\n";

    // ---- 陷阱 2：把 using namespace std; 写在头文件里 ----
    // 错误示范（不能在头文件里这样做）：
    //   // my_header.h
    //   #include <iostream>
    //   using namespace std;   // ❌ 任何包含此头文件的源文件都被污染
    cout << "[陷阱2] using namespace std; 只能在 .cpp / 函数内部使用，"
              "头文件中永不使用。\n";

    // ---- 陷阱 3：用 NULL 而不是 nullptr ----
    cout << "[陷阱3] NULL 在重载场景的歧义：\n";
    {
        // 文档原例：
        //   void f(int);
        //   void f(char*);
        //   f(NULL);   // ❌ 调用 f(int)，因为 NULL 实际上是 0
        auto fInt   = [](int)   { return "f(int)"; };
        auto fCharP = [](char*) { return "f(char*)"; };
        // 下面用 lambda 模拟重载决议结果；NULL 实参传给重载集时
        // 编译器会给出 -Wnull-conversion 警告并选中 f(int)，这正是
        // 文档要演示的教学点，故局部压制该警告以复现原始行为。
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnull-conversion"
        cout << "  f(NULL)   实际调用 -> " << fInt(NULL) << "  （NULL 本质是 0！）\n";
#pragma clang diagnostic pop
        cout << "  f(nullptr)实际调用 -> " << fCharP(nullptr)
                  << " （C++11 起统一用 nullptr，类型 std::nullptr_t）\n";
    }

    // ---- 陷阱 4：还在用 typedef 而不是 using ----
    cout << "[陷阱4] typedef vs using：\n";
    {
        // ❌ typedef 写得反人类：
        // typedef map<string, vector<int>>::iterator iter;
        // ✅ using 更清晰，且同时支持模板别名：
        using iter = map<string, vector<int>>::iterator;
        using IntPair = pair<int, int>;              // 普通别名两者都行
        // 模板别名（只有 using 能做），定义见文件头 Ch01VecOf：
        Ch01VecOf<int> v{1, 2, 3};
        cout << "  using iter = map<string,vector<int>>::iterator; （等价 typedef）\n";
        cout << "  模板别名 VecOf<int> 长度 = " << v.size()
                  << "，IntPair = (" << IntPair{1, 2}.first << ")\n";
        (void)sizeof(iter);
    }

    // ---- 陷阱 5：以为「C++ = C 加上类」----
    cout << "[陷阱5] 现代不是把 malloc/printf 当主流：值语义、RAII、容器、"
              "智能指针、<< 流——把 C++ 当新语言重学。\n";

    // ---- 附：1.2 节提到的 vector<bool>「怪物」 ----
    // 文档原文：「为什么 std::vector<bool> 是个特殊的怪物 → C++98 的优化设计失误」
    cout << "[附] vector<bool> 是个特殊的怪物（C++98 位压缩优化导致行为怪异）：\n";
    {
        vector<bool> flags{true, false, true};
        cout << "  sizeof(普通 vector 元素引用) 存在，但 vector<bool> 的"
                  " operator[] 返回的是代理对象（std::_Bit_reference），\n";
        cout << "  flags[0] = " << boolalpha << flags[0] << ", flags[1] = " << flags[1] << "\n";
        // 经典坑：auto x = v[0]; 得到的不是 bool&，而是代理对象，
        // 在某些写法（如并行修改）下会产生意外行为。
        auto x = flags[0];  // x 的类型是「代理」，不是 bool&
        cout << "  auto x = flags[0];  // x 不是 bool&，是位压缩代理对象, x = " << x << "\n";
        // 需要真正的 bool 时：bool y = flags[0]; 或用 std::vector<char>/bitset
        bool y = flags[0];
        cout << "  bool y = flags[0];  // 显式取值才是真 bool, y = " << y << "\n";
    }

    // ---- 附：1.2 节提到的三种空指针（0 / NULL / nullptr）----
    cout << "[附] 0 / NULL / nullptr 三种空指针（历史包袱）：\n";
    {
        int* pz = 0;
        int* pN = NULL;
        int* pnp = nullptr;
        cout << "  三者作空指针都能用，但 nullptr 是类型安全的唯一推荐。\n";
        (void)pz; (void)pN; (void)pnp;
    }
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
    {"1.1", "三套写法对比（1985/2003/2017）", case_1_1},
    {"3.3", "C++98/03 时代的写法", case_3_3},
    {"5.2", "C++11 十大革命性特性演示", case_5_2},
    {"5.3", "老 C++ 与现代 C++ 写法对比", case_5_3},
    {"6.2", "C++14/17 特性演示（表格补充）", case_6_2},
    {"7.2", "太空船运算符 <=> 与 std::format", case_7_2},
    {"10",  "新手陷阱 Top 5（NULL/typedef/vector<bool>）", case_10},
};

static void printMenu() {
    std::cout << "\n========== ch01_cpp_history 案例菜单 ==========\n";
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
            if (arg == id || id.compare(0, arg.size(), arg) == 0 ||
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
                if (line == id || id.compare(0, line.size(), line) == 0) {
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
