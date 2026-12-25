// =====================================================================
// ch02_basic_syntax.cpp
// 来源文档：packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/02.基础语法.md
// 章节标题：第 2 章 C++ 基础语法
// 编译命令：clang++ -std=c++20 -Wall ch02_basic_syntax.cpp -o ch02
// 用法说明：
//   ./ch02        进交互菜单
//   ./ch02 2.3    直接跑指定案例（支持前缀匹配，如 ./ch02 2.6）
// 说明：文档中的多文件案例（2.4.6 / 2.7.5）在单文件里以「局部函数 /
//       前缀类」方式等价复现，编译命令以注释形式保留原文档说明；
//       2.3.4 的交互输入改为硬编码变量（禁止等待 stdin）。
// =====================================================================

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <utility>
#include <typeinfo>
#include <stdexcept>

// ---------------------------------------------------------------
// 案例支撑：模板函数 / 模板类 / 命名空间不能定义在函数内部，
// 故以 ch02_ 前缀放在文件作用域（内部链接，不污染外部）。
// ---------------------------------------------------------------

// 2.1.6 泛型编程：模板函数（文档原名 multiply，避免与 std 冲突加前缀）
template <typename T>
static T ch02Multiply(T a, T b) {
    return a * b;
}

// 2.6.2 定义命名空间（文档原名 MyNamespace，加前缀避免与其他案例冲突）
namespace ch02MyNamespace {
    inline int value = 42;  // 变量
    inline void print() {   // 函数
        std::cout << "Hello from MyNamespace!" << "\n";
    }
}

// 2.6.4 嵌套命名空间
namespace ch02Outer {
    namespace ch02Inner {
        inline void print() {
            std::cout << "Hello from Inner namespace!" << "\n";
        }
    }
}

// 2.6.5 匿名命名空间（仅当前文件内可见，类似 static）
namespace {
    inline int ch02AnonValue = 42;
}

// 2.6.6 命名空间别名
namespace ch02VeryLongNamespaceName {
    inline void print() {
        std::cout << "Hello!" << "\n";
    }
}
namespace ch02VLN = ch02VeryLongNamespaceName;  // 定义别名

// 2.6.8 综合练习题：first_space / second_space / first_sp 嵌套
namespace ch02first_space {
    inline void fun() { std::cout << "Inside first_space" << "\n"; }
}
namespace ch02second_space {
    inline void fun() { std::cout << "Inside second_space" << "\n"; }
}
namespace ch02first_sp {
    inline void funSp() { std::cout << "Inside first_sp，逗比充1" << "\n"; }
    namespace ch02second_sp {
        inline void funSp() { std::cout << "Inside second_sp，逗比充2" << "\n"; }
    }
}

// 2.6.9 综合案例：模拟多模块项目的命名空间管理
namespace ch02Database {
    inline void connect() { std::cout << "[DB] 连接数据库..." << "\n"; }
    inline void query(const std::string& sql) {
        std::cout << "[DB] 执行查询: " << sql << "\n";
    }
    // 嵌套命名空间：数据库工具
    namespace ch02Utils {
        inline std::string escape(const std::string& input) {
            return "'" + input + "'";  // 简化的转义
        }
    }
}
namespace ch02Network {
    inline void connect() {  // 与 Database::connect 同名但不冲突
        std::cout << "[NET] 建立网络连接..." << "\n";
    }
    inline void send(const std::string& data) {
        std::cout << "[NET] 发送数据: " << data << "\n";
    }
}
namespace ch02DB  = ch02Database;
namespace ch02Net = ch02Network;

// 2.7.5 模板类 Config（模板类实现必须在头文件/此处文件作用域完整定义）
template <typename T>
class ch02Config {
public:
    void set(const std::string& key, T value) { data_[key] = value; }
    T get(const std::string& key) const {
        auto it = data_.find(key);
        if (it != data_.end()) return it->second;
        return T{};  // 返回默认值
    }
private:
    std::map<std::string, T> data_;
};

// 2.9.11 template 关键字：模板（文档原名 getMax）
template <typename T>
static T ch02GetMax(T a, T b) {
    return (a > b) ? a : b;
}

// 2.8.8 constexpr 编译时计算（constexpr 函数不能定义在函数内部）
constexpr int ch02MaxAnimals() { return 100; }

// ---------------------------------------------------------------
// 案例 2.1.6 综合案例：探索 C++ 的多范式特性
// ---------------------------------------------------------------
static void case_2_1_6() {
    using namespace std;
    cout << "\n===== 2.1.6 综合案例：探索 C++ 的多范式特性 =====\n";

    // 面向过程：普通函数
    auto add = [](int a, int b) { return a + b; };

    // 面向对象：类封装
    class Calculator {
    public:
        int result = 0;
        void accumulate(int val) { result += val; }
        int getResult() const { return result; }
    };

    // 1. 面向过程
    cout << "3 + 5 = " << add(3, 5) << "\n";

    // 2. 面向对象
    Calculator calc;
    calc.accumulate(10);
    calc.accumulate(20);
    cout << "累加结果: " << calc.getResult() << "\n";

    // 3. 泛型编程（模板见文件头 ch02Multiply）
    cout << "整数乘法: " << ch02Multiply(4, 5) << "\n";
    cout << "浮点乘法: " << ch02Multiply(3.14, 2.0) << "\n";

    // 4. STL 标准库
    vector<int> nums = {5, 2, 8, 1, 9};
    sort(nums.begin(), nums.end());
    cout << "排序后: ";
    for (int n : nums) cout << n << " ";
    cout << "\n";

    // 知识点：面向过程(add) + 面向对象(Calculator) + 泛型(multiply) + STL
}

// ---------------------------------------------------------------
// 案例 2.2.7 综合案例：用编译器信息宏检测当前编译环境
// （文档原例是分别用 gcc/clang 编译同一文件对比，这里直接运行本
//   文件的编译结果，宏会如实反映当前编译器）
// ---------------------------------------------------------------
static void case_2_2_7() {
    using namespace std;
    cout << "\n===== 2.2.7 综合案例：编译器信息宏检测 =====\n";

    // 测试 C++17 特性：结构化绑定
    auto [x, y] = make_pair(10, 20);
    cout << "x = " << x << ", y = " << y << "\n";

    // 测试编译器信息宏
#if defined(__clang__)
    cout << "编译器: Clang " << __clang_major__ << "." << __clang_minor__ << "\n";
#elif defined(__GNUC__)
    cout << "编译器: GCC " << __GNUC__ << "." << __GNUC_MINOR__ << "\n";
#elif defined(_MSC_VER)
    cout << "编译器: MSVC " << _MSC_VER << "\n";
#else
    cout << "编译器: 未知" << "\n";
#endif

    cout << "C++标准版本: " << __cplusplus << "\n";
    cout << "提示：文档原例用 g++/clang++ 分别编译同一 compiler_test.cpp 对比输出。\n";
}

// ---------------------------------------------------------------
// 案例 2.3.1 第一个案例：Hello World
// ---------------------------------------------------------------
static void case_2_3_1() {
    using namespace std;
    cout << "\n===== 2.3.1 第一个案例：Hello World =====\n";

    // main() 是程序开始执行的地方 ——（文档原例的整段 main 在本案例中展开）
    cout << "Hello world" << endl;
    // 对应编译命令：g++ main.cpp -o hello && ./hello
}

// ---------------------------------------------------------------
// 案例 2.3.4 综合案例：一个完整的交互式 Hello World 程序
// 改编说明：文档原例用 cin 等待用户输入姓名；本合集禁止等待 stdin，
//           故将 name 硬编码为 "张三"（输出与文档运行示例一致）。
// ---------------------------------------------------------------
static void case_2_3_4() {
    using namespace std;
    cout << "\n===== 2.3.4 综合案例：交互式 Hello World（输入已硬编码） =====\n";

    // 1. 基本输出
    cout << "=== 欢迎来到C++世界 ===" << endl;

    // 2. 获取用户输入（原例：cin >> name；此处硬编码，便于自动化运行）
    string name = "张三";

    // 3. 格式化输出
    cout << "Hello, " << name << "!" << endl;
    cout << "你是第 " << 1 << " 位学习者" << endl;

    // 4. 多行输出
    cout << "C++学习路线：" << endl
         << "  1. 基础语法" << endl
         << "  2. 面向对象" << endl
         << "  3. STL标准库" << endl
         << "  4. 高级特性" << endl;

    // 5. 返回值：0 表示正常退出
}

// ---------------------------------------------------------------
// 案例 2.4.6 综合案例：多文件编译与不同优化级别对比
// 改编说明：文档原例拆成 math_utils.h/.cpp/main.cpp 三个文件；单文件
//           合集中将 factorial/power 以 lambda 等价复现，编译命令以
//           注释保留原文档的三种编译方式。
// ---------------------------------------------------------------
static void case_2_4_6() {
    using namespace std;
    cout << "\n===== 2.4.6 综合案例：多文件编译与优化级别对比 =====\n";

    // math_utils.cpp 的等价实现（局部 lambda 形式）
    auto factorial = [](int n) -> int {
        // if (n <= 1) return 1; return n * factorial(n - 1);  // 文档原为递归
        int r = 1;
        for (int i = 2; i <= n; ++i) r *= i;  // 迭代等价实现
        return r;
    };
    auto power = [](double base, int exp) -> double {
        double result = 1.0;
        for (int i = 0; i < exp; ++i) result *= base;
        return result;
    };

    // main.cpp 的输出（与文档一致）
    cout << "5! = " << factorial(5) << "\n";
    cout << "2^10 = " << power(2.0, 10) << "\n";

    // 原文档编译命令（多文件时按此操作）：
    //   方式1 一步编译:    g++ -std=c++17 main.cpp math_utils.cpp -o calc
    //   方式2 分步编译:    g++ -std=c++17 -c math_utils.cpp -o math_utils.o
    //                      g++ -std=c++17 -c main.cpp -o main.o
    //                      g++ main.o math_utils.o -o calc
    //   方式3 优化级别对比: g++ -O0/-O2/-O3 ...
    //   调试信息:          g++ -g -std=c++17 main.cpp math_utils.cpp -o calc_gdb
    cout << "编译方式与 -O0/-O2/-O3 优化级别差异见上方注释（-O2 为发布推荐）。\n";
}

// ---------------------------------------------------------------
// 案例 2.5.4 综合案例：规范注释的完整示例（学生平均分）
// ---------------------------------------------------------------
static void case_2_5_4() {
    using namespace std;
    cout << "\n===== 2.5.4 综合案例：规范注释的完整示例 =====\n";

    /**
     * @brief 学生结构体
     * @details 用于存储学生的基本信息，包括姓名和成绩
     */
    struct Student {
        string name;    // 学生姓名
        int score;      // 考试成绩（0-100）
    };

    /**
     * @brief 计算平均分
     * @param students 学生列表
     * @return 平均分数（double类型）
     * @note 如果列表为空，返回0.0
     */
    auto calcAverage = [](const vector<Student>& students) -> double {
        if (students.empty()) return 0.0;  // 边界检查

        int total = 0;
        for (const auto& s : students) {
            total += s.score;
        }
        return static_cast<double>(total) / students.size();
    };

    // 初始化学生数据
    vector<Student> students = {
        {"张三", 85},
        {"李四", 92},
        {"王五", 78}
    };

    // 计算平均分
    double avg = calcAverage(students);
    cout << "平均分: " << avg << endl;  // 文档注释：输出约 85
    // 注释类型小结：单行 // / 多行 /* */ / 文档注释 /** @brief ... */
}

// ---------------------------------------------------------------
// 案例 2.6 命名空间基础演示（对应 2.6.1-2.6.7 各小节示例的整合运行）
// ---------------------------------------------------------------
static void case_2_6() {
    using namespace std;
    cout << "\n===== 2.6 命名空间基础（定义/访问/嵌套/匿名/别名/std） =====\n";

    // 2.6.3 访问命名空间成员：使用完全限定名
    cout << "-- 完全限定名 --\n";
    cout << ch02MyNamespace::value << "\n";  // 访问变量
    ch02MyNamespace::print();                // 调用函数

    // 2.6.3 使用 using namespace 引用整个空间
    cout << "-- using namespace 整体引入 --\n";
    {
        using namespace ch02MyNamespace;
        cout << value << "\n";  // 直接访问变量
        print();                // 直接调用函数
    }

    // 2.6.3 使用 using 引入特定成员
    cout << "-- using 引入特定成员 --\n";
    {
        using ch02MyNamespace::value;
        cout << value << "\n";           // 直接访问变量
        ch02MyNamespace::print();        // 仍需使用命名空间访问函数
    }

    // 2.6.4 嵌套命名空间
    cout << "-- 嵌套命名空间 --\n";
    ch02Outer::ch02Inner::print();

    // 2.6.5 匿名命名空间
    cout << "-- 匿名命名空间（文件内可见） --\n";
    cout << ch02AnonValue << "\n";

    // 2.6.6 命名空间别名
    cout << "-- 命名空间别名 --\n";
    ch02VLN::print();

    // 2.6.7 标准命名空间
    cout << "-- 标准命名空间 --\n";
    std::cout << "Hello, World!" << std::endl;  // 使用 std:: 访问（推荐写法）
}

// ---------------------------------------------------------------
// 案例 2.6.8 综合练习题：多个命名空间与嵌套命名空间的调用
// ---------------------------------------------------------------
static void case_2_6_8() {
    using namespace std;
    cout << "\n===== 2.6.8 综合练习题：命名空间定义/using 指令/嵌套 =====\n";

    // test1：定义命名空间，用完全限定名调用
    cout << "定义命名空间" << "\n";
    ch02first_space::fun();    // 调用第一个命名空间中的函数
    ch02second_space::fun();   // 调用第二个命名空间中的函数

    // test2：using 指令（引入后名称遵循正常范围规则）
    cout << "using 指令" << "\n";
    {
        using namespace ch02first_space;
        fun();  // using 指令引入的名称在此范围内可见
    }

    // test3：嵌套的命名空间
    cout << "嵌套的命名空间" << "\n";
    {
        using namespace ch02first_sp::ch02second_sp;
        funSp();  // 调用第二个命名空间中的函数
    }
}

// ---------------------------------------------------------------
// 案例 2.6.9 综合案例：模拟多模块项目的命名空间管理
// ---------------------------------------------------------------
static void case_2_6_9() {
    using namespace std;
    cout << "\n===== 2.6.9 综合案例：多模块项目的命名空间管理 =====\n";

    // 模块3：日志系统（匿名命名空间，仅文件内可见）
    int logLevel = 1;
    auto log = [&](const string& msg) {
        if (logLevel > 0)
            cout << "[LOG] " << msg << "\n";
    };

    // 使用完全限定名（推荐方式）
    ch02Database::connect();
    ch02Network::connect();

    // 使用别名简化
    ch02DB::query("SELECT * FROM users");
    ch02Net::send("Hello Server");

    // 使用嵌套命名空间
    string safe = ch02Database::ch02Utils::escape("user_input");
    cout << "转义结果: " << safe << "\n";

    // 局部 using 声明（比 using namespace 更安全）
    {
        using ch02Network::send;
        send("局部引入后直接调用");
    }

    // 匿名命名空间中的函数可直接调用（此处以 lambda 模拟文件私有 log）
    log("程序执行完毕");
}

// ---------------------------------------------------------------
// 案例 2.7.5 综合案例：规范的多文件项目结构（头文件/实现分离）
// 改编说明：文档原例拆成 logger.h/logger.cpp/config.h/main.cpp；
//           单文件合集把 Logger 类局部定义（实现内联）、Config 模板
//           类放文件头（模板必须完整定义），编译命令见注释。
// ---------------------------------------------------------------
static void case_2_7_5() {
    using namespace std;
    cout << "\n===== 2.7.5 综合案例：头文件/实现分离规范（单文件等价复现） =====\n";

    // 日志级别枚举（原 logger.h）
    enum class LogLevel { DEBUG, INFO, WARN, ERROR };

    // Logger 类声明 + 实现（原应分离到 logger.h / logger.cpp）
    class Logger {
    public:
        Logger(const std::string& tag) : tag_(tag) {}
        void log(LogLevel level, const std::string& message) {
            std::cout << "[" << levelToString(level) << "] "
                      << "[" << tag_ << "] " << message << "\n";
        }
        static std::string levelToString(LogLevel level) {
            switch (level) {
                case LogLevel::DEBUG: return "DEBUG";
                case LogLevel::INFO:  return "INFO";
                case LogLevel::WARN:  return "WARN";
                case LogLevel::ERROR: return "ERROR";
                default: return "UNKNOWN";
            }
        }
    private:
        std::string tag_;
    };

    // main.cpp 的用法（Config 模板类见文件头 ch02Config）
    Logger logger("App");
    logger.log(LogLevel::INFO, "应用启动");

    ch02Config<int> config;
    config.set("port", 8080);
    logger.log(LogLevel::DEBUG, "端口: " + to_string(config.get("port")));

    logger.log(LogLevel::INFO, "应用退出");

    // 原文档编译命令：
    //   g++ -std=c++17 -c logger.cpp -o logger.o
    //   g++ -std=c++17 -c main.cpp -o main.o
    //   g++ logger.o main.o -o app && ./app
}

// ---------------------------------------------------------------
// 案例 2.8.8 综合案例：修饰符在类设计中的综合运用
// ---------------------------------------------------------------
static void case_2_8_8() {
    using namespace std;
    cout << "\n===== 2.8.8 综合案例：修饰符在类设计中的综合运用 =====\n";

    // 基类：使用多种修饰符
    class Animal {
    public:     // 访问控制修饰符：公有
        explicit Animal(const string& name) : name_(name) {}  // explicit 防止隐式转换
        virtual ~Animal() = default;                          // virtual 虚析构

        virtual void speak() const = 0;       // 纯虚函数（抽象类）
        const string& getName() const { return name_; }  // const 成员函数

    protected:  // 访问控制修饰符：受保护
        string name_;

    private:    // 访问控制修饰符：私有
        // static int count_;  // 文档原例有 static 静态成员并在类外定义
        // int Animal::count_ = 0; —— 局部类不允许静态成员，此处仅保留注释
    };

    // 派生类：使用 override 和 final
    class Dog final : public Animal {  // final 禁止继续继承
    public:
        Dog(const string& name, const string& breed)
            : Animal(name), breed_(breed) {}

        void speak() const override {  // override 明确重写
            ++speakCount_;  // mutable 成员：在 const 成员函数中也可修改
            cout << name_ << "(" << breed_ << "): 汪汪!" << endl;
        }

        // 文档原例用 friend 友元函数 showBreed 访问私有成员；
        // 局部类的友元无法在类外定义，这里改为公有成员函数等价演示。
        void showBreed() const {
            cout << name_ << " 的品种是 " << breed_ << "\n";
        }

    private:
        string breed_;
        mutable int speakCount_ = 0;  // mutable: 在 const 函数中也可修改
    };

    // inline 内联函数
    auto isValidName = [](const string& name) {
        return !name.empty() && name.length() < 50;
    };

    // noexcept 承诺不抛异常
    auto safeFunction = []() noexcept {
        cout << "这个函数不会抛出异常" << "\n";
    };

    // explicit 阻止隐式转换
    // Animal a = "test";  // ❌ 错误！explicit 阻止了这种隐式转换（文档原注释）
    Dog dog("旺财", "金毛");
    dog.speak();
    dog.showBreed();  // 友元/成员访问私有成员

    // constexpr 在编译时求值（constexpr 函数不能定义在函数内部，
    // 移到文件作用域 ch02MaxAnimals，见文件头）
    constexpr int limit = ch02MaxAnimals();
    cout << "最大动物数: " << limit << "\n";
    cout << "isValidName(\"旺财\") = " << isValidName("旺财") << "\n";

    // volatile 示例（通常用于硬件编程）
    volatile int sensorValue = 42;  // 告诉编译器不要优化此变量
    (void)sensorValue;

    safeFunction();
}

// ---------------------------------------------------------------
// 案例 2.9.11 综合案例：通过一个小程序认识常用关键字
// ---------------------------------------------------------------
static void case_2_9_11() {
    using namespace std;
    cout << "\n===== 2.9.11 综合案例：常用关键字巡礼 =====\n";

    // enum 关键字：定义枚举类型
    enum class Season { SPRING, SUMMER, AUTUMN, WINTER };
    (void)Season::SPRING;

    // struct 关键字：定义结构体
    struct Point {
        double x, y;
    };
    Point p{1.0, 2.0};
    (void)p;

    // class 关键字：定义类（Shape/Circle 见下）
    class Shape {
    public:
        virtual ~Shape() = default;
        virtual double area() const = 0;  // virtual + const 关键字
        virtual string type() const = 0;
    };

    // 继承相关关键字：class, public, override
    class Circle : public Shape {
    public:
        explicit Circle(double r) : radius_(r) {}
        double area() const override { return 3.14159 * radius_ * radius_; }
        string type() const override { return "Circle"; }
    private:
        double radius_;
    };

    // auto 关键字：自动类型推导
    auto num = 42;
    auto pi = 3.14;
    auto name = string("C++");

    // decltype 关键字：推导表达式类型
    decltype(num) another = 100;
    (void)another;

    // new/delete 关键字：动态内存
    Circle* circle = new Circle(5.0);
    cout << circle->type() << " 面积: " << circle->area() << "\n";
    delete circle;

    // static_cast 关键字：类型转换
    int intVal = static_cast<int>(pi);
    cout << "static_cast<int>(3.14) = " << intVal << "\n";

    // sizeof 关键字：获取大小
    cout << "int大小: " << sizeof(int) << " 字节" << "\n";

    // typeid 关键字：获取类型信息
    cout << "num的类型: " << typeid(num).name() << "\n";

    // for/if/else/switch 关键字：控制流
    vector<int> scores = {85, 92, 78, 96, 88};
    for (const auto& s : scores) {
        if (s >= 90) {
            cout << s << " -> 优秀" << "\n";
        } else {
            cout << s << " -> 良好" << "\n";
        }
    }

    // try/catch/throw 关键字：异常处理
    try {
        if (scores.empty()) throw runtime_error("空列表");
        cout << "最高分: " << ch02GetMax(scores[0], scores[1]) << "\n";
    } catch (const exception& e) {
        cout << "异常: " << e.what() << "\n";
    }

    // constexpr 关键字：编译时常量
    constexpr int MAX_SIZE = 1024;
    (void)MAX_SIZE;

    // nullptr 关键字：空指针
    int* ptr = nullptr;
    if (ptr == nullptr) {
        cout << "指针为空" << "\n";
    }

    // static_assert 关键字：编译时断言
    static_assert(sizeof(int) >= 4, "int必须至少4字节");
    cout << "static_assert(sizeof(int) >= 4) 通过\n";
    (void)num; (void)name; (void)pi;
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
    {"2.1.6", "综合案例：多范式特性", case_2_1_6},
    {"2.2.7", "综合案例：编译器信息宏检测", case_2_2_7},
    {"2.3.1", "第一个案例：Hello World", case_2_3_1},
    {"2.3.4", "综合案例：交互式 Hello World", case_2_3_4},
    {"2.4.6", "综合案例：多文件编译与优化级别", case_2_4_6},
    {"2.5.4", "综合案例：规范注释的完整示例", case_2_5_4},
    {"2.6",   "命名空间基础演示（2.6.1-2.6.7 整合）", case_2_6},
    {"2.6.8", "综合练习题：命名空间", case_2_6_8},
    {"2.6.9", "综合案例：多模块命名空间管理", case_2_6_9},
    {"2.7.5", "综合案例：头文件/实现分离规范", case_2_7_5},
    {"2.8.8", "综合案例：修饰符综合运用", case_2_8_8},
    {"2.9.11","综合案例：常用关键字巡礼", case_2_9_11},
};

static void printMenu() {
    std::cout << "\n========== ch02_basic_syntax 案例菜单 ==========\n";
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
