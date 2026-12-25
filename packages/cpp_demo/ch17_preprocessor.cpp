// ============================================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/17.预处理器.md
// 章节标题: 第 17 章 C++ 预处理器
// 编译命令: clang++ -std=c++20 -Wall ch17_preprocessor.cpp -o ch17
// 用法说明:
//   ./ch17        进交互菜单（输入案例编号/序号运行，a 全量运行，q 退出）
//   ./ch17 17.2   直接跑指定案例（支持 id 前缀匹配，如 17.2 命中 17.2.2）
//
// 说明：本文档为《17.预处理器.md》的配套可调试案例合集。预处理演示的可编译化
// 处理原则：
//   - 文档中会触发 #error / 编译错误的示例（如"不用头文件保护导致重复定义"、
//     互斥配置同时启用）：改为注释 + 文字说明，保证本文件可编译；
//   - 文档中的 #warning 示例：改为注释说明（避免每次编译都产生警告），
//     #error / static_assert 等能通过的检查保留为真实代码；
//   - 多文件案例（calculator.h/cpp、math_utils.h/shape.h）合并为单文件演示，
//     头文件结构以注释形式保留；
//   - 文档中的宏名若与本文件其他案例冲突（如 PI），加 CH17_ 前缀并在注释说明；
//   - 宏是编译期文本替换，与本文件中哪些案例"被运行"无关——所有 #define 在
//     编译期已展开完毕。
// ============================================================================

#include <cstring>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// ----------------------------------------------------------------------------
// 文件级宏与辅助（供对应案例使用；宏是文件级文本替换，命名加前缀避免冲突）
// ----------------------------------------------------------------------------

// 17.2.6 综合案例：调试工具宏（文档原样保留）
#define VERSION "1.0.0"
#define MAX_BUFFER_SIZE 1024

// 带参宏（注意括号保护）
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP(val, lo, hi) (MIN(MAX((val), (lo)), (hi)))

// 多语句宏（do-while-0 技巧）
#define PRINT_VAR(var) \
    do { \
        std::cout << #var << " = " << (var) << std::endl; \
    } while (0)

// 字符串化和连接
#define STRINGIFY(x) #x
#define CONCAT(a, b) a##b
#define MAKE_UNIQUE_NAME(prefix) CONCAT(prefix, __LINE__)

// 17.4.7 综合案例：利用预定义宏构建诊断信息（文档原样保留）
#define DIAG_INFO() \
    std::cout << "=== 编译诊断信息 ===" << std::endl; \
    std::cout << "文件: " << __FILE__ << std::endl; \
    std::cout << "行号: " << __LINE__ << std::endl; \
    std::cout << "函数: " << __func__ << std::endl; \
    std::cout << "编译日期: " << __DATE__ << " " << __TIME__ << std::endl;

// 17.4.7 自定义断言宏（利用 __FILE__, __LINE__, __func__）
#define MY_ASSERT(expr) \
    do { \
        if (!(expr)) { \
            std::cerr << "断言失败: " #expr << std::endl; \
            std::cerr << "  位置: " << __FILE__ << ":" << __LINE__ << std::endl; \
            std::cerr << "  函数: " << __func__ << std::endl; \
        } \
    } while (0)

// 17.9.1 日志记录宏（文档"优化建议"版本：附带文件与行号，方便定位问题）
#define SUCCESS 0
#define LOG_IF_ERROR(ret, msg) \
    do { \
        if (ret != SUCCESS) { \
            std::cerr << "ERROR: " << msg << " (Code: " << ret << ") at " \
                      << __FILE__ << ":" << __LINE__ << std::endl; \
        } \
    } while (0)

// 17.10.2 宏展开规则：SQUARE 的错误写法与正确写法（文档为同名 SQUARE，
// 为演示两种写法共存拆成两个宏名）
#define SQUARE_BAD(x) x * x          // 文档的错误写法：忘记加括号
#define SQUARE_GOOD(x) ((x) * (x))   // 文档的正确写法：参数和整体都加括号

// 17.10.2 # 和 ## 运算符（文档原样）
#define CH17_STRINGIFY(x) #x
#define CH17_CONCAT(a, b) a##b

// 17.11.1 训练题1：平台检测（文档原样）
#if defined(_WIN32) || defined(_WIN64)
#define PLATFORM "Windows"
#define PATH_SEP '\\'
#elif defined(__APPLE__)
#define PLATFORM "macOS"
#define PATH_SEP '/'
#elif defined(__linux__)
#define PLATFORM "Linux"
#define PATH_SEP '/'
#else
#define PLATFORM "Unknown"
#define PATH_SEP '/'
#endif

// 17.11.1 调试宏（Release 版自动消除；本文件未定义 NDEBUG，故 DEBUG_LOG 生效）
#ifdef NDEBUG
#define DEBUG_LOG(msg) ((void)0)
#else
#define DEBUG_LOG(msg) \
    std::cout << "[DEBUG " << __FILE__ << ":" << __LINE__ << "] " << msg \
              << std::endl
#endif

// 17.11.1 编译期断言（C++11 之前的做法；C++11 后直接用 static_assert，
// 本示例仅展示宏定义，不做实际使用）
#define STATIC_ASSERT(cond, msg) \
    typedef char static_assert_##msg[(cond) ? 1 : -1]

// 17.11.1 安全的 MIN 宏（GNU 语句表达式扩展，clang/gcc 支持；每次参数只求值一次）
#define SAFE_MIN(a, b)                    \
    ({                                    \
        auto _a = (a);                    \
        auto _b = (b);                    \
        _a < _b ? _a : _b;                \
    })

// 17.11.1 数组长度宏
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

// 17.2.6 对比：inline 函数替代宏（文档原样；模板须在文件作用域定义）
template <typename T>
inline T safeMax(const T& a, const T& b) {
    return (a > b) ? a : b;
}

// 17.4.7 检测 C++ 标准版本（文档原样，函数名加前缀避免冲突）
static std::string ch17GetCppVersion() {
#if __cplusplus >= 202002L
    return "C++20";
#elif __cplusplus >= 201703L
    return "C++17";
#elif __cplusplus >= 201402L
    return "C++14";
#elif __cplusplus >= 201103L
    return "C++11";
#else
    return "C++03 或更早";
#endif
}

// 17.4.7 检测编译器
static std::string ch17GetCompiler() {
#if defined(__clang__)
    return "Clang " + std::to_string(__clang_major__) + "." +
           std::to_string(__clang_minor__);
#elif defined(__GNUC__)
    return "GCC " + std::to_string(__GNUC__) + "." +
           std::to_string(__GNUC_MINOR__);
#elif defined(_MSC_VER)
    return "MSVC " + std::to_string(_MSC_VER);
#else
    return "未知编译器";
#endif
}

// 17.4.7 检测操作系统
static std::string ch17GetOS() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#elif defined(__ANDROID__)
    return "Android";
#else
    return "未知操作系统";
#endif
}

// 17.4.7 诊断演示函数（文档为 testFunction；__func__ 在其中展开为函数名）
static void ch17TestFunction() {
    DIAG_INFO();
    std::cout << "\nC++标准: " << ch17GetCppVersion() << std::endl;
    std::cout << "编译器: " << ch17GetCompiler() << std::endl;
    std::cout << "操作系统: " << ch17GetOS() << std::endl;

    // 断言测试
    int value = 42;
    MY_ASSERT(value == 42);   // 通过
    MY_ASSERT(value > 100);   // 失败，输出诊断信息（仅打印，不终止程序）
}

// ----------------------------------------------------------------------------
// 案例函数（每个案例自包含，互不调用）
// ----------------------------------------------------------------------------

// 17.1.4 综合案例与思考：模块化计算器
// 改编说明：文档原案例是 calculator.h / calculator.cpp / main.cpp 三个文件，
// 单文件演示时把三个"文件"的内容顺序放进本案例（文件边界用注释标出），
// 头文件保护 #ifndef/#define/#endif 以注释形式保留原貌。
static void case_17_1_4() {
    std::cout << "\n===== 17.1.4 综合案例与思考：模块化计算器 =====\n";
    using namespace std;

    // ===== calculator.h =====（原文件内容，#ifndef CALCULATOR_H 保护）
    // #ifndef CALCULATOR_H
    // #define CALCULATOR_H
    // #include <string>
    // class Logger;              // 前置声明（避免不必要的头文件包含）
    // class Calculator { ... };  // 只有声明
    // #endif // CALCULATOR_H

    // ===== calculator.cpp =====（实现部分合并到本文件）
    class Calculator {
    public:
        double add(double a, double b) {
            double result = a + b;
            history_ += to_string(a) + "+" + to_string(b) + "=" +
                        to_string(result) + "\n";
            return result;
        }
        double subtract(double a, double b) {
            double result = a - b;
            history_ += to_string(a) + "-" + to_string(b) + "=" +
                        to_string(result) + "\n";
            return result;
        }
        double multiply(double a, double b) {
            double result = a * b;
            history_ += to_string(a) + "*" + to_string(b) + "=" +
                        to_string(result) + "\n";
            return result;
        }
        double divide(double a, double b) {
            if (b == 0) throw invalid_argument("除数不能为零");
            double result = a / b;
            history_ += to_string(a) + "/" + to_string(b) + "=" +
                        to_string(result) + "\n";
            return result;
        }
        string getHistory() const { return history_; }

    private:
        string history_;
    };

    // ===== main.cpp =====（使用部分）
    Calculator calc;
    cout << "3 + 5 = " << calc.add(3, 5) << endl;
    cout << "10 / 3 = " << calc.divide(10, 3) << endl;
    cout << "历史记录:\n" << calc.getHistory();

    cout << "\n要点: 头文件只放声明、.cpp 放实现；<> 包含标准库、\"\" 包含\n";
    cout << "用户头文件；前置声明减少编译依赖。除零异常路径见下方演示：\n";
    try {
        (void)calc.divide(1, 0);
    } catch (const invalid_argument& e) {
        cout << "捕获异常: " << e.what() << endl;
    }
}

// 17.2.2 宏的基本用法（对象宏/常量宏）
static void case_17_2_2() {
    std::cout << "\n===== 17.2.2 宏的基本用法 =====\n";
    using namespace std;
    // 文档原文为 #define PI 3.14159；因 17.2.4 案例也要演示 PI 的作用域，
    // 此处改用 CH17_PI 避免同文件重复定义冲突（语义相同）
#define CH17_PI 3.14159
    double radius = 2.0;
    double area = CH17_PI * radius * radius;  // 预处理器展开为 3.14159 * ...
    cout << "半径 " << radius << " 的面积 = " << area << endl;
#undef CH17_PI  // 用完即取消，恢复干净状态（演示宏的文件级作用域）

    cout << "宏的本质是纯文本替换：不做类型检查、不参与语法分析。\n";
    cout << "对象宏（常量宏）如 PI；函数宏（带参宏）如 SQUARE(x) ((x)*(x))。\n";
}

// 17.2.3 带参宏与陷阱
// 安全化改造：文档中 SQUARE(i++) 的副作用示例是未定义行为，不实际执行，
// 改为注释 + 文字说明；只实际运行"正确写法"与"优先级错误"的对比（无副作用参数）。
static void case_17_2_3() {
    std::cout << "\n===== 17.2.3 带参宏与陷阱 =====\n";
    using namespace std;

    // 错误写法：#define SQUARE(x) x * x  → 展开为 1 + 2 * 1 + 2 = 5
    cout << "SQUARE_BAD(1 + 2) = " << SQUARE_BAD(1 + 2)
         << " （错误写法，期望 9）" << endl;
    // 正确写法：每个参数和整体都加括号 → 展开为 ((1 + 2) * (1 + 2)) = 9
    cout << "SQUARE_GOOD(1 + 2) = " << SQUARE_GOOD(1 + 2)
         << " （正确写法）" << endl;

    cout << "\n副作用陷阱（文档原代码，注释掉以免未定义行为）:\n";
    // int i = 3;
    // SQUARE_GOOD(i++);  // 展开为 ((i++) * (i++))，i 被自增两次，结果未定义
    cout << "  SQUARE(i++) 展开为 ((i++) * (i++))，i 被自增两次，结果未定义。\n";
    cout << "  因此带参宏的参数应避免传入 ++、--、函数调用等有副作用的表达式。\n";
}

// 17.2.4 宏的作用域
static void case_17_2_4() {
    std::cout << "\n===== 17.2.4 宏的作用域 =====\n";
    using namespace std;
    // 文档演示用 PI；此处用专属宏名演示 #define → 使用 → #undef 的完整生命周期
#define CH17_TMP_VALUE 100
    cout << "#undef 前: CH17_TMP_VALUE = " << CH17_TMP_VALUE << endl;
#undef CH17_TMP_VALUE
#ifdef CH17_TMP_VALUE
    cout << "#undef 后: 仍可见（不应出现）" << endl;
#else
    cout << "#undef 后: CH17_TMP_VALUE 已被取消，不可再使用" << endl;
#endif
    cout << "宏没有作用域：从定义处起、到文件结束或 #undef 之前全局有效。\n";
}

// 17.2.6 综合案例与思考：调试工具宏
// 注：文档中「连接生成唯一变量名」示例的第二次 MAKE_UNIQUE_NAME(temp_) 位于
// 另一行，会展开成不同行号的变量名（未定义标识符，编译不过）。这里把两次
// 使用放在同一行，保证展开出同一个名字，其余保持文档原意。
static void case_17_2_6() {
    std::cout << "\n===== 17.2.6 综合案例与思考：调试工具宏 =====\n";
    using namespace std;

    cout << "版本: " << VERSION << endl;
    cout << "缓冲区大小: " << MAX_BUFFER_SIZE << endl;

    // 带参宏使用
    int x = 15, y = 8;
    PRINT_VAR(x);
    PRINT_VAR(y);
    cout << "MAX(x,y) = " << MAX(x, y) << endl;
    cout << "CLAMP(20, 0, 10) = " << CLAMP(20, 0, 10) << endl;

    cout << "\n宏的陷阱：副作用（文档原代码 MAX(a++, 3) 会两次自增 a，\n";
    cout << "属未定义行为，注释掉不实际执行，仅与 safeMax 对比说明）:\n";
    // int a = 5;
    // int result = MAX(a++, 3);  // a 可能被递增两次！（未定义行为，勿执行）
    // inline 函数无副作用：参数只求值一次
    int b = 5;
    int safeResult = safeMax(b++, 3);  // b 只递增一次
    cout << "safeMax(b++, 3) 后 b=" << b << ", result=" << safeResult << endl;

    // 字符串化
    cout << "\nSTRINGIFY(Hello World) = " << STRINGIFY(Hello World) << endl;

    // 连接生成唯一变量名（两次使用放在同一行，展开为同一个 temp_<行号>）
    int MAKE_UNIQUE_NAME(temp_) = 42; cout << "连接宏生成的变量值: " << MAKE_UNIQUE_NAME(temp_) << endl;

    // 取消宏定义
#undef MAX_BUFFER_SIZE
    // cout << MAX_BUFFER_SIZE;  // 编译错误：宏已被 #undef（文档注释掉的错误写法）
    cout << "\nMAX_BUFFER_SIZE 已被 #undef，后续不可再使用（编译期生效）。\n";
}

// 17.3.8 综合案例与思考：多文件项目与头文件保护
// 改编说明：文档原案例是 math_utils.h / shape.h / main.cpp 三个文件。单文件
// 演示时合并内容；真实项目中 math_utils.h 会带 #ifndef MATH_UTILS_H 保护，
// 这样 main.cpp 直接包含它、shape.h 内部再包含它时 Point 也不会重复定义。
static void case_17_3_8() {
    std::cout << "\n===== 17.3.8 综合案例与思考：多文件项目 =====\n";
    using namespace std;

    // ===== math_utils.h =====（#ifndef MATH_UTILS_H / #define / #endif 保护）
    // 文档原样包含 inline double square(double x) { return x * x; }；
    // 由于局部类不能引用外层 lambda，square 被移入 Circle 的静态成员（见下），
    // 这里保留文档原貌的注释说明。
    struct Point {
        double x, y;
    };

    // ===== shape.h =====（#ifndef SHAPE_H 保护；内部 include 了 math_utils.h）
    class Shape {
    public:
        virtual double area() const = 0;
        virtual ~Shape() = default;
    };
    class Circle : public Shape {
    public:
        Circle(Point c, double r) : center_(c), radius_(r) {}
        double area() const override {
            // 文档原为调用 math_utils.h 中的 inline square()；
            // 局部类不能引用外层 lambda，故把 square 实现为成员静态函数
            return 3.14159 * square(radius_);
        }
        Point getCenter() const { return center_; }

    private:
        static double square(double x) { return x * x; }
        Point center_;
        double radius_;
    };

    // ===== main.cpp =====（distance 的实现在原案例的 main.cpp 中）
    auto distance = [](const Point& a, const Point& b) {
        return std::sqrt((a.x - b.x) * (a.x - b.x) +
                         (a.y - b.y) * (a.y - b.y));
    };

    Point p1{0, 0}, p2{3, 4};
    cout << "距离: " << distance(p1, p2) << endl;

    Circle c({1, 2}, 5.0);
    cout << "面积: " << c.area() << endl;
    cout << "圆心: (" << c.getCenter().x << ", " << c.getCenter().y << ")"
         << endl;

    cout << "\n要点: 若 math_utils.h 没有头文件保护，main.cpp 与 shape.h 各\n";
    cout << "包含一次就会导致 Point 重复定义（编译错误，文档 17.3.4 演示）；\n";
    cout << "保护宏第一次包含时未定义→编译内容，第二次已定义→整体跳过。\n";
}

// 17.4.6 预定义宏案例
static void case_17_4_6() {
    std::cout << "\n===== 17.4.6 预定义宏案例 =====\n";
    using namespace std;
    cout << "C++ version: " << __cplusplus << endl;
    cout << "Compilation date: " << __DATE__ << endl;
    cout << "Compilation time: " << __TIME__ << endl;
    cout << "Current file: " << __FILE__ << endl;
    cout << "Current line: " << __LINE__ << endl;
    cout << "Current function: " << __func__ << endl;

#ifdef __GNUC__
    cout << "GCC version: " << __GNUC__ << "." << __GNUC_MINOR__ << "."
         << __GNUC_PATCHLEVEL__ << endl;
#endif

#ifdef _MSC_VER
    cout << "MSVC version: " << _MSC_VER << endl;
#endif

#ifdef __linux__
    cout << "Running on Linux" << endl;
#elif _WIN32
    cout << "Running on Windows" << endl;
#elif __APPLE__
    cout << "Running on macOS" << endl;
#endif
}

// 17.4.7 综合案例与思考：跨平台诊断工具
static void case_17_4_7() {
    std::cout << "\n===== 17.4.7 综合案例与思考：跨平台诊断工具 =====\n";
    ch17TestFunction();
    std::cout << "\n要点: __FILE__/__LINE__/__func__ 精确定位；__DATE__/__TIME__\n";
    std::cout << "记录编译时间；__cplusplus 检测标准版本；编译器/OS 宏做跨平台。\n";
}

// 17.5.3 示例代码案例（示例 1：平台选择；示例 2：调试开关）
static void case_17_5_3() {
    std::cout << "\n===== 17.5.3 示例代码案例 =====\n";
    using namespace std;

    // 示例 1：根据平台选择代码（编译期决定，运行时只会走其中一个分支）
    cout << "--- 示例 1：根据平台选择代码 ---" << endl;
#ifdef _WIN32
    cout << "Running on Windows" << endl;
#elif __linux__
    cout << "Running on Linux" << endl;
#elif __APPLE__
    cout << "Running on macOS" << endl;
#else
    cout << "Unknown platform" << endl;
#endif

    // 示例 2：启用或禁用调试信息
    cout << "--- 示例 2：启用或禁用调试信息 ---" << endl;
#define DEBUG
#ifdef DEBUG
    cout << "Debug mode is enabled" << endl;
#else
    cout << "Debug mode is disabled" << endl;
#endif
#undef DEBUG  // 用完取消，避免影响本文件其他案例（如 17.6.5 的 #ifdef DEBUG）
    cout << "（DEBUG 宏已 #undef，宏开关是编译期行为，运行时无法切换）" << endl;
}

// 17.6.5 综合案例与思考：编译期安全检查框架
// 安全化改造：文档中三处 #warning（APP_VERSION 默认值提示、弃用 API 提醒、
// 调试模式提醒）会每次编译都产生警告，改为注释保留原意；#error 与
// static_assert 等能通过的检查保留为真实代码。USE_OLD_API / USE_OPENGL /
// USE_VULKAN 均未定义，相关分支不会触发。
static void case_17_6_5() {
    std::cout << "\n===== 17.6.5 综合案例与思考：编译期安全检查框架 =====\n";
    using namespace std;

    // ===== 以下编译期检查在文件编译时已全部执行 =====
    // 1. 强制要求 C++11 或以上（本文件用 C++20 编译，检查通过）
#if __cplusplus < 201103L
#error "本项目要求 C++11 或更高版本，请使用 -std=c++11 编译"
#endif

    // 2. 强制要求目标平台为受支持的操作系统（macOS/Linux/Windows 均可通过）
#if !defined(_WIN32) && !defined(__linux__) && !defined(__APPLE__)
#error "未检测到支持的操作系统，请在 Windows/Linux/macOS 上编译"
#endif

    // 3. 检查必要的配置宏（文档原代码含 #warning，此处改为注释）
#ifndef APP_VERSION
#define APP_VERSION "0.0.0-dev"
// #warning "APP_VERSION 未定义，使用默认值 0.0.0-dev"  // 文档原为 #warning
#endif

    // 4. 弃用功能警告（USE_OLD_API 未定义，不触发；文档原为 #warning）
// #ifdef USE_OLD_API
// #warning "USE_OLD_API 已弃用，请迁移到新 API。将在 2.0 版本移除。"
// #endif

    // 5. 调试模式提醒（DEBUG 已在 17.5.3 中 #undef，不触发；文档原为 #warning）
// #ifdef DEBUG
// #warning "调试模式已开启，请勿在生产环境使用此构建"
// #endif

    // 6. 编译期静态检查（C++11 static_assert 配合）
    static_assert(sizeof(int) >= 4, "本程序要求 int 至少为 4 字节");
    static_assert(sizeof(void*) == 8 || sizeof(void*) == 4,
                  "仅支持 32 位或 64 位平台");

    // 7. 条件编译 + 错误指令：互斥配置检查（两者均未定义，不触发）
#if defined(USE_OPENGL) && defined(USE_VULKAN)
#error "不能同时启用 OpenGL 和 Vulkan，请只选择一个渲染后端"
#endif

    cout << "编译通过！所有安全检查已通过。" << endl;
    cout << "APP_VERSION: " << APP_VERSION << endl;
    cout << "指针大小: " << sizeof(void*) << " 字节 ("
         << (sizeof(void*) == 8 ? "64位" : "32位") << ")" << endl;

#ifdef _WIN32
    cout << "平台: Windows" << endl;
#elif __APPLE__
    cout << "平台: macOS" << endl;
#elif __linux__
    cout << "平台: Linux" << endl;
#endif

    cout << "\n要点: #error 在预处理阶段硬性终止编译；#warning 软性提醒\n";
    cout << "（MSVC 不支持）；static_assert 在编译阶段工作且支持类型检查。\n";
}

// 17.9.1 日志记录宏
static void case_17_9_1() {
    std::cout << "\n===== 17.9.1 日志记录宏 =====\n";
    using namespace std;

    auto SomeFunction = []() -> int {
        // 模拟一个可能失败的操作
        return -1;  // 返回错误码
    };

    int ret = SomeFunction();
    LOG_IF_ERROR(ret, "SomeFunction failed");
    cout << "（LOG_IF_ERROR 展开为 do { if (ret != 0) { ... } } while(0)，\n";
    cout << " do-while-0 让多语句宏在 if-else 中也安全；宏已带 __FILE__:__LINE__）\n";

    // 成功路径：不打印任何东西
    int ok = SUCCESS;
    LOG_IF_ERROR(ok, "不应打印这行");
    cout << "成功路径（ret==SUCCESS）不输出错误日志。" << endl;
}

// 17.10.2 宏展开的规则
static void case_17_10_2() {
    std::cout << "\n===== 17.10.2 宏展开的规则 =====\n";
    using namespace std;

    cout << "--- 纯文本替换与优先级陷阱 ---" << endl;
    cout << "SQUARE_BAD(3) = " << SQUARE_BAD(3) << "（展开为 3 * 3 = 9）" << endl;
    cout << "SQUARE_BAD(1 + 2) = " << SQUARE_BAD(1 + 2)
         << "（展开为 1 + 2 * 1 + 2 = 5，期望 9）" << endl;
    cout << "SQUARE_GOOD(1 + 2) = " << SQUARE_GOOD(1 + 2)
         << "（展开为 ((1 + 2) * (1 + 2)) = 9）" << endl;

    cout << "\n--- # 和 ## 运算符 ---" << endl;
    cout << "CH17_STRINGIFY(hello) = " << CH17_STRINGIFY(hello)
         << "（展开为 \"hello\"）" << endl;
    int CH17_CONCAT(var, 1) = 42;  // 展开为 int var1 = 42;
    cout << "CH17_CONCAT(var, 1) 生成的变量值 = " << var1 << endl;

    cout << "\n要点: 宏展开是纯文本替换，不理解类型/作用域/语法；预处理器\n";
    cout << "会重复扫描直到没有宏可展开，但宏不能递归展开自身。\n";
}

// 17.11.1 训练题1：实现跨平台兼容的实用宏
// 注：SAFE_MIN 使用 GNU 语句表达式扩展（({...})），clang/gcc 支持，
// 优点是每个参数只求值一次；MSVC 不支持，跨平台项目建议改用 inline 函数。
static void case_17_11_1() {
    std::cout << "\n===== 17.11.1 训练题1：跨平台兼容的实用宏 =====\n";
    using namespace std;

    cout << "平台: " << PLATFORM << endl;
    cout << "路径分隔符: " << PATH_SEP << endl;

    DEBUG_LOG("程序启动");
    DEBUG_LOG("编译器版本: " << __cplusplus);

    int arr[] = {1, 2, 3, 4, 5};
    cout << "数组大小: " << ARRAY_SIZE(arr) << endl;
    cout << "SAFE_MIN(7, 3) = " << SAFE_MIN(7, 3) << "（参数只求值一次）"
         << endl;

    // C++11 直接用 static_assert（文档原样）
    static_assert(sizeof(int) >= 4, "int必须至少4字节");

    cout << "编译日期: " << __DATE__ << " " << __TIME__ << endl;
    cout << "\n要点: 条件编译实现跨平台；定义 NDEBUG 后 DEBUG_LOG 变为 ((void)0)，\n";
    cout << "Release 版零开销；STATIC_ASSERT 宏是 C++11 之前的编译期断言技巧。\n";
}

// 17.11.2 训练题2：用宏实现简易单元测试框架
// 说明：文档包含一个"故意失败"的测试用例 should_fail（断言 1+1==3），
// 这只在运行时打印 FAIL 并计数，不会崩溃；保留以展示框架的失败报告能力。
// 测试框架的宏与全局状态必须在文件作用域（见文件顶部下方定义区）。
// ----------------------------------------------------------------------------
// 17.11.2 测试框架宏与全局状态（文档原样）
static std::vector<std::pair<std::string, std::function<void()>>> ch17_tests;
static int ch17_passed = 0, ch17_failed = 0;

#define TEST(name)                                         \
    void test_##name();                                    \
    static bool _reg_##name = ([] {                        \
        ch17_tests.push_back({#name, test_##name});        \
        return true;                                       \
    })();                                                  \
    void test_##name()

#define ASSERT_EQ(a, b)                                              \
    do {                                                             \
        auto _va = (a);                                              \
        auto _vb = (b);                                              \
        if (_va != _vb) {                                            \
            std::cout << "  FAIL: " << #a << " == " << #b << " ("    \
                      << _va << " != " << _vb << ") at " << __FILE__ \
                      << ":" << __LINE__ << std::endl;               \
            ++ch17_failed;                                           \
            return;                                                  \
        }                                                            \
    } while (0)

#define ASSERT_TRUE(cond)                                            \
    do {                                                             \
        if (!(cond)) {                                               \
            std::cout << "  FAIL: " << #cond << " at " << __FILE__   \
                      << ":" << __LINE__ << std::endl;               \
            ++ch17_failed;                                           \
            return;                                                  \
        }                                                            \
    } while (0)

#define RUN_ALL_TESTS()                                                  \
    do {                                                                 \
        for (auto& [name, func] : ch17_tests) {                          \
            std::cout << "运行 " << name << "... ";                      \
            int before = ch17_failed;                                    \
            func();                                                      \
            if (ch17_failed == before) {                                 \
                ++ch17_passed;                                           \
                std::cout << "OK" << std::endl;                          \
            }                                                            \
        }                                                                \
        std::cout << "\n结果: " << ch17_passed << " 通过, " << ch17_failed \
                  << " 失败" << std::endl;                               \
    } while (0)

// 使用测试框架（文档原样）
TEST(addition) {
    ASSERT_EQ(1 + 1, 2);
    ASSERT_EQ(10 + 20, 30);
}

TEST(string_length) {
    std::string s = "hello";
    ASSERT_EQ(s.size(), 5u);
    ASSERT_TRUE(s.find("ell") != std::string::npos);
}

TEST(should_fail) {
    ASSERT_EQ(1 + 1, 3);  // 故意失败
}

static void case_17_11_2() {
    std::cout << "\n===== 17.11.2 训练题2：宏实现的简易单元测试框架 =====\n";
    RUN_ALL_TESTS();
    std::cout << "\n要点: # 字符串化生成测试名、## 拼接生成注册变量与函数名、\n";
    std::cout << "静态 bool 初始化触发 Lambda 自动注册、do-while-0 保证宏安全。\n";
    // 重置计数，避免影响同一进程内重复运行本案例时的统计
    ch17_passed = 0;
    ch17_failed = 0;
}

// ----------------------------------------------------------------------------
// main：交互菜单
// ----------------------------------------------------------------------------

struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"17.1.4", "综合案例：模块化计算器（单文件改编）", case_17_1_4},
    {"17.2.2", "宏的基本用法（对象宏）", case_17_2_2},
    {"17.2.3", "带参宏与陷阱（安全演示）", case_17_2_3},
    {"17.2.4", "宏的作用域 #define/#undef", case_17_2_4},
    {"17.2.6", "综合案例：调试工具宏", case_17_2_6},
    {"17.3.8", "综合案例：多文件项目与头文件保护（单文件改编）", case_17_3_8},
    {"17.4.6", "预定义宏案例", case_17_4_6},
    {"17.4.7", "综合案例：跨平台诊断工具", case_17_4_7},
    {"17.5.3", "条件编译示例（平台/调试开关）", case_17_5_3},
    {"17.6.5", "综合案例：编译期安全检查框架", case_17_6_5},
    {"17.9.1", "日志记录宏 LOG_IF_ERROR", case_17_9_1},
    {"17.10.2", "宏展开的规则", case_17_10_2},
    {"17.11.1", "训练题1：跨平台兼容的实用宏", case_17_11_1},
    {"17.11.2", "训练题2：宏实现的简易单元测试框架", case_17_11_2},
};

static void printMenu() {
    std::cout << "\n========== 第 17 章 预处理器 案例菜单 ==========\n";
    for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
        std::cout << "  [" << i + 1 << "] " << kCases[i].id << "  "
                  << kCases[i].title << "\n";
    }
    std::cout << "输入编号/序号运行案例，a=全部运行, q=退出: \n";
}

int main(int argc, char** argv) {
    // 1) 有命令行参数：把 argv[1] 与 kCases[].id 做前缀匹配，命中即运行该案例
    if (argc > 1) {
        std::string arg = argv[1];
        for (const auto& c : kCases) {
            if (arg == c.id ||
                (arg.size() >= 1 && std::string(c.id).rfind(arg, 0) == 0)) {
                std::cout << "---------- 案例 " << c.id << " " << c.title
                          << " ----------\n";
                c.fn();
                return 0;
            }
        }
        std::cout << "未找到匹配 \"" << arg << "\" 的案例。可用案例:\n";
        printMenu();
        return 1;
    }

    // 2) 无参数：交互菜单
    printMenu();
    std::string line;
    while (std::cout << "> ", std::getline(std::cin, line)) {
        if (line == "q") break;
        if (line == "a") {
            for (const auto& c : kCases) {
                std::cout << "---------- 案例 " << c.id << " " << c.title
                          << " ----------\n";
                c.fn();
            }
            std::cout << "全部案例运行完毕。\n";
            printMenu();
            continue;
        }
        bool matched = false;
        if (!line.empty()) {
            // 支持序号或 id（含前缀）匹配
            for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
                std::string idx = std::to_string(i + 1);
                if (line == idx || line == kCases[i].id ||
                    std::string(kCases[i].id).rfind(line, 0) == 0) {
                    std::cout << "---------- 案例 " << kCases[i].id << " "
                              << kCases[i].title << " ----------\n";
                    kCases[i].fn();
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            std::cout << "无效输入。\n";
            printMenu();
        }
    }
    std::cout << "再见。\n";
    return 0;
}
