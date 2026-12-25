/*
 * ============================================================================
 * 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/14.异常处理.md
 * 章节标题: 第 14 章 C++ 异常处理
 * 编译命令: clang++ -std=c++20 -Wall ch14_exception_handling.cpp -o ch14
 * 用法说明:
 *   ./ch14          进交互菜单（输入案例编号或序号运行，a 全部运行，q 退出）
 *   ./ch14 14.2     直接跑指定案例（精确匹配 id；也支持前缀匹配，如 14.4
 *                   会依次运行所有以 14.4 开头的案例）
 *
 * 说明:
 *   - 文档中会崩溃的示例（未捕获异常导致 abort、noexcept 违约等）已改为
 *     try-catch 包裹或注释掉危险行，并打印说明，保证可安全运行。
 *   - 文档小节编号从 14.4 直接跳到 14.6（无 14.5），编号与文档保持一致。
 *   - 14.7.2 文件事务案例的临时文件放在系统临时目录下，结束前删除。
 * ============================================================================
 */
#include <iostream>
#include <string>
#include <stdexcept>
#include <exception>
#include <vector>
#include <map>
#include <type_traits>
#include <cstdio>
#include <fstream>
#include <filesystem>

// ============================================================
// 文件级共享类型（模板类无法定义为局部类，故放文件作用域并加前缀）
// ============================================================

// 14.7 训练题1：异常安全的栈
template <typename T>
class Ch14SafeStack {
    T* data_;
    int top_;
    int capacity_;

public:
    class StackEmpty : public std::runtime_error {
    public:
        StackEmpty() : std::runtime_error("栈为空") {}
    };

    class StackFull : public std::runtime_error {
    public:
        StackFull() : std::runtime_error("栈已满") {}
    };

    explicit Ch14SafeStack(int cap = 10)
        : data_(new T[cap]), top_(-1), capacity_(cap) {}

    ~Ch14SafeStack() { delete[] data_; }

    void push(const T& val) {
        if (top_ >= capacity_ - 1) throw StackFull();
        data_[++top_] = val;
    }

    T pop() {
        if (top_ < 0) throw StackEmpty();
        return data_[top_--];
    }

    const T& peek() const {
        if (top_ < 0) throw StackEmpty();
        return data_[top_];
    }

    bool empty() const noexcept { return top_ < 0; }
    int size() const noexcept { return top_ + 1; }
};

// ============================================================
// 案例函数
// ============================================================

// 14.1.2 运行时异常案例（文档原版会崩溃，已安全化：仅演示 at 的异常被捕获）
static void case_14_1_2() {
    std::cout << "\n===== 14.1.2 运行时异常案例 =====\n";
    std::string str = "https://yccoding.com/";
    std::cout << "文档原版（会崩溃，危险行已注释）：" << std::endl;
    // 文档错误版（已注释）：
    // char ch1 = str[100];     // 下标越界，ch1 为垃圾值（[] 不检查越界，是未定义行为）
    // char ch2 = str.at(100);  // 下标越界，抛出异常
    // 未捕获的 at() 异常会触发: libc++abi: terminating due to uncaught exception
    // of type std::out_of_range，程序以 Abort trap: 6 终止。
    std::cout << "  str[100]  —— [] 不检查越界，不抛异常（未定义行为，已注释）" << std::endl;
    std::cout << "  str.at(100) —— 抛出 std::out_of_range；不捕获则程序 abort 崩溃" << std::endl;
    std::cout << "分析：at() 会检查下标越界并抛异常；[] 不检查，照常访问。" << std::endl;
    std::cout << "抛出异常就是报告一个运行时错误，不处理则系统执行默认操作（终止程序）。" << std::endl;

    // 安全演示：用 try-catch 捕获 at() 抛出的异常，避免程序崩溃
    try {
        char ch2 = str.at(100);  // 下标越界，抛出异常
        std::cout << ch2 << std::endl;
    } catch (const std::out_of_range& e) {
        std::cout << "捕获异常(std::out_of_range): " << e.what() << std::endl;
    }
}

// 14.1.4 捕获异常
static void case_14_1_4() {
    std::cout << "\n===== 14.1.4 捕获异常 =====\n";
    std::string str = "https://yccoding.com/";
    // 第一个 try：[] 不检查越界、不抛异常，try 检测不到（危险行已注释）
    try {
        // char ch1 = str[100];  // ❌ 未定义行为（垃圾值），如果打开不会抛异常，
        //                          try 检测不到，输出无意义字符
        std::cout << "[提示] str[100] 不抛异常，try 检测不到（此处已注释掉越界访问）" << std::endl;
    } catch (const std::exception& e) {
        std::cout << "exception1 " << e.what() << std::endl;
    }
    // 第二个 try：at() 抛出异常，被 catch 捕获
    try {
        char ch2 = str.at(100);  // 下标越界，抛出异常
        std::cout << "ch2" << ch2 << std::endl;
    } catch (const std::exception& e) {
        std::cout << "exception2 " << e.what() << std::endl;
    }
    std::cout << "结论：异常必须显式抛出，try 才能检测到；抛出点之后的语句不再执行。" << std::endl;
}

// 14.1.5 发生异常位置
static void case_14_1_5() {
    std::cout << "\n===== 14.1.5 发生异常位置 =====\n";
    using namespace std;
    // 文档的三个 test 函数改为 lambda，保持案例自包含

    // 1. try 块中直接发生的异常
    auto test1 = [] {
        try {
            throw "Unknown Exception";  // 抛出异常
            cout << "This statement will not be executed." << endl;
        } catch (const char*& e) {
            cout << e << endl;
        }
    };

    // 2. try 块中调用的某个函数中发生了异常
    auto func = [] {
        throw "Unknown Exception";  // 抛出异常
        // cout << "[1]This statement will not be executed." << endl;  // 不会执行
    };
    auto test2 = [&func] {
        try {
            func();
            cout << "[2]This statement will not be executed." << endl;
        } catch (const char*& e) {
            cout << e << endl;
        }
    };

    // 3. 异常发生在调用链更深处的函数中
    auto func_inner = [] {
        throw "Unknown Exception";  // 抛出异常
        // cout << "[1]This statement will not be executed." << endl;  // 不会执行
    };
    auto func_outer = [&func_inner] {
        func_inner();
        cout << "[2]This statement will not be executed." << endl;  // 不会执行
    };
    auto test3 = [&func_outer] {
        try {
            func_outer();
            cout << "[3]This statement will not be executed." << endl;
        } catch (const char*& e) {
            cout << e << endl;
        }
    };

    test1();
    test2();
    test3();
    cout << "发生异常后，执行流沿函数调用链回退，直到遇见 try 才停止；" << endl;
    cout << "调用链中剩下的代码都被跳过，没有执行机会。" << endl;
}

// 14.1.6 综合案例与思考：安全除法计算器
static void case_14_1_6() {
    std::cout << "\n===== 14.1.6 综合案例与思考：安全除法计算器 =====\n";
    using namespace std;

    // 解析字符串为整数（可能抛出异常）
    auto parseInput = [](const string& input) -> int {
        if (input.empty()) {
            throw string("输入为空");
        }
        // 使用 stoi 转换，可能抛出 invalid_argument 或 out_of_range
        return stoi(input);
    };

    // 安全除法（可能抛出异常）
    auto safeDivide = [](int a, int b) -> double {
        if (b == 0) {
            throw runtime_error("除数不能为零");
        }
        return static_cast<double>(a) / b;
    };

    // 计算入口——异常沿调用链传播
    auto calculate = [&](const string& numStr, const string& denStr) -> double {
        int num = parseInput(numStr);  // 可能抛出 string / invalid_argument / out_of_range
        int den = parseInput(denStr);  // 同上
        return safeDivide(num, den);   // 可能抛出 runtime_error
    };

    // 测试 1：正常计算
    try {
        cout << "10 / 3 = " << calculate("10", "3") << endl;
    } catch (...) {
        cout << "不应到达此处" << endl;
    }

    // 测试 2：除数为零
    try {
        calculate("10", "0");
    } catch (const runtime_error& e) {
        cout << "捕获 runtime_error: " << e.what() << endl;
    }

    // 测试 3：输入无效字符串
    try {
        calculate("abc", "5");
    } catch (const invalid_argument& e) {
        cout << "捕获 invalid_argument: " << e.what() << endl;
    }

    // 测试 4：空字符串——异常从 parseInput 沿调用链传播到这里
    try {
        calculate("", "5");
    } catch (const string& e) {
        cout << "捕获 string 异常: " << e << endl;
    }

    // 测试 5：数值溢出
    try {
        calculate("99999999999999999999", "1");
    } catch (const out_of_range& e) {
        cout << "捕获 out_of_range: " << e.what() << endl;
    }

    cout << "程序正常结束" << endl;
}

// 14.2.1 多级catch使用
static void case_14_2_1() {
    std::cout << "\n===== 14.2.1 多级catch使用 =====\n";
    using namespace std;
    class Base {
    };
    class Derived : public Base {
    };

    try {
        throw Derived();  // 抛出自己的异常类型，实际上是创建一个 Derived 类型的匿名对象
        cout << "This statement will not be executed." << endl;
    } catch (int) {
        cout << "Exception type: int" << endl;
    } catch (char*) {
        cout << "Exception type: char *" << endl;
    } catch (Base) {  // 匹配成功（向上转型）
        cout << "Exception type: Base" << endl;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wexceptions"
    } catch (Derived) {  // 文档原样保留：永远不可达（Base 已先行匹配），仅作教学展示
        cout << "Exception type: Derived" << endl;
#pragma clang diagnostic pop
    }
    // 说明：异常按 catch 从上到下逐个匹配，一旦找到就停止检索；
    // Derived 抛出后先命中 catch(Base)（向上转型），后面的 catch(Derived) 不会执行。
    // 文档输出 "cahr *" 为笔误，且本例不会到达该分支。
}

// 14.2.2 匹配中类型转换
static void case_14_2_2() {
    std::cout << "\n===== 14.2.2 匹配中类型转换 =====\n";
    using namespace std;
    // catch 匹配仅允许：向上转型、const 转换、数组或函数指针转换
    int nums[] = {1, 2, 3};
    try {
        throw nums;  // 数组名转换为指针，再 const 转换
        cout << "This statement will not be executed." << endl;
    } catch (const int*) {
        cout << "Exception type: const int *" << endl;
    }
    cout << "catch 匹配只允许向上转型/const 转换/数组或函数指针转换，" << endl;
    cout << "其他（如 int→double 的算术转换）不能应用于 catch。" << endl;
}

// 14.2.3 综合案例与思考：文件解析器
static void case_14_2_3() {
    std::cout << "\n===== 14.2.3 综合案例与思考：文件解析器 =====\n";
    using namespace std;

    // 异常层次结构
    class ParseError : public runtime_error {
    public:
        explicit ParseError(const string& msg) : runtime_error(msg) {}
    };

    class SyntaxError : public ParseError {
    public:
        int line;
        SyntaxError(const string& msg, int ln)
            : ParseError(msg), line(ln) {}
    };

    class SemanticError : public ParseError {
    public:
        explicit SemanticError(const string& msg) : ParseError(msg) {}
    };

    // 模拟文件解析，根据 mode 抛出不同类型的异常
    auto parseFile = [](int mode) {
        switch (mode) {
            case 1: throw SyntaxError("缺少分号", 42);
            case 2: throw SemanticError("变量未定义");
            case 3: throw runtime_error("文件损坏");
            case 4: throw 404;         // 抛出 int 类型
            case 5: throw "未知格式";   // 抛出 const char*
            default: cout << "解析成功" << endl;
        }
    };

    auto testMultiCatch = [&](int mode) {
        cout << "\n--- 测试 mode=" << mode << " ---" << endl;
        try {
            parseFile(mode);
        }
        // 注意：派生类 catch 必须放在基类前面，否则永远不会被匹配
        catch (const SyntaxError& e) {
            cout << "[SyntaxError] 第" << e.line << "行: " << e.what() << endl;
        } catch (const SemanticError& e) {
            cout << "[SemanticError] " << e.what() << endl;
        } catch (const ParseError& e) {
            // 不会匹配到 SyntaxError/SemanticError，因为它们已被前面的 catch 捕获
            cout << "[ParseError] " << e.what() << endl;
        } catch (const runtime_error& e) {
            cout << "[runtime_error] " << e.what() << endl;
        } catch (int code) {
            cout << "[int] 错误码: " << code << endl;
        } catch (const char* msg) {
            // const 转换：const char* 匹配 const char*
            cout << "[const char*] " << msg << endl;
        } catch (...) {
            // catch-all：捕获所有未匹配的异常
            cout << "[...] 未知异常类型" << endl;
        }
    };

    for (int i = 0; i <= 5; ++i) {
        testMultiCatch(i);
    }
}

// 14.3.2 throw 抛异常用法（文档原版抛 const char* 却用 catch(exception) 接，
//                     类型不匹配导致程序终止；已安全化演示）
static void case_14_3_2() {
    std::cout << "\n===== 14.3.2 throw 抛异常用法 =====\n";
    using namespace std;
    // 文档原示例（已注释）：func 从键盘读入 num，num==0 时 throw "抛出异常"；
    // 而 main 里 catch(exception) 无法匹配 const char*，
    // 异常无人处理 → libc++abi: terminating due to uncaught exception of type
    // char const* → Abort trap: 6（程序终止）。
    // 案例要求不等待 stdin，这里硬编码 num = 0 复现同样的问题并安全化处理。
    int num = 0;  // 文档测试输入为 0
    auto func = [&num]() -> const char* {
        cout << "请输入整型变量：(文档中由键盘输入，此处硬编码)" << endl;
        cout << num << endl;
        if (num == 0) {
            throw "抛出异常";  // 抛出 const char* 类型的异常
        }
        return "";
    };

    // 文档原版（危险，已注释）：catch(exception e) 匹配不了 const char*，
    // 如果打开这个 try-catch 组合并运行，程序会因未捕获异常而终止。
    // try {
    //     func();
    //     cout << "看看这段代码是否执行" << endl;
    // } catch (exception e) {
    //     cout << "异常：" << e.what() << endl;
    // }

    // 安全演示：用类型匹配的 catch 捕获
    try {
        func();
        cout << "看看这段代码是否执行" << endl;
    } catch (const char* e) {
        cout << "异常：" << e << endl;
    }
    cout << "结论：throw 的类型必须能被某个 catch 匹配，否则程序被终止。" << endl;
}

// 14.3.3 throw 异常规范（C++20 已移除动态异常规范，仅文字说明）
static void case_14_3_3() {
    std::cout << "\n===== 14.3.3 throw 异常规范 =====\n";
    std::cout << "文档介绍了旧的动态异常规范 throw(int) / throw() 的规则：" << std::endl;
    std::cout << "  1. 派生类虚函数的异常规范必须与基类一样严格或更严格；" << std::endl;
    std::cout << "  2. 异常规范在函数声明和定义中必须同时指明且严格一致。" << std::endl;
    std::cout << "注意：动态异常规范(throw(...))在 C++20 中已被移除，" << std::endl;
    std::cout << "现代 C++ 使用 noexcept 取代（见 14.4.4）；" << std::endl;
    std::cout << "因此本案例不编译文档中的 throw(int) 示例代码，仅作知识说明。" << std::endl;
}

// 14.3.4 综合案例与思考：配置加载器
static void case_14_3_4() {
    std::cout << "\n===== 14.3.4 综合案例与思考：配置加载器 =====\n";
    using namespace std;

    // 自定义配置异常
    class ConfigError : public runtime_error {
        string key_;
    public:
        ConfigError(const string& key, const string& msg)
            : runtime_error("配置项[" + key + "]: " + msg), key_(key) {}
        const string& getKey() const { return key_; }
    };

    class ConfigLoader {
        map<string, string> config_;
    public:
        // 加载配置（模拟）
        void load(const string& filename) {
            if (filename.empty()) {
                throw invalid_argument("文件名不能为空");  // 抛出标准异常
            }
            // 模拟加载一些配置
            config_["port"] = "8080";
            config_["host"] = "localhost";
            config_["timeout"] = "-5";    // 故意设置无效值
            config_["max_conn"] = "abc";  // 故意设置无效值
            cout << "配置文件 [" << filename << "] 加载完成" << endl;
        }

        // 获取整数配置值
        int getInt(const string& key) {
            auto it = config_.find(key);
            if (it == config_.end()) {
                throw ConfigError(key, "配置项不存在");  // 抛出自定义异常
            }
            int value = 0;
            try {
                value = stoi(it->second);
            } catch (const invalid_argument&) {
                // 捕获后重新抛出更有意义的异常（异常转译）
                throw ConfigError(key, "值 '" + it->second + "' 不是有效整数");
            }
            if (value < 0) {
                throw ConfigError(key, "值不能为负数: " + to_string(value));
            }
            return value;
        }

        // 验证所有配置——捕获并记录后重新抛出
        void validate() {
            try {
                int port = getInt("port");
                cout << "port = " << port << " ✓" << endl;

                int timeout = getInt("timeout");
                cout << "timeout = " << timeout << " ✓" << endl;
            } catch (const ConfigError& e) {
                cerr << "验证失败: " << e.what() << endl;
                throw;  // 重新抛出当前异常，保留原始类型
            }
        }
    };

    ConfigLoader loader;

    // 测试 1：空文件名
    try {
        loader.load("");
    } catch (const invalid_argument& e) {
        cout << "捕获: " << e.what() << endl;
    }

    // 测试 2：正常加载 + 验证失败（timeout 为负数）
    try {
        loader.load("app.conf");
        loader.validate();
    } catch (const ConfigError& e) {
        cout << "外层捕获: " << e.what() << endl;
        cout << "问题配置项: " << e.getKey() << endl;
    }

    // 测试 3：获取不存在的配置
    try {
        loader.getInt("database_port");
    } catch (const ConfigError& e) {
        cout << "捕获: " << e.what() << endl;
    }

    // 测试 4：获取非法字符串配置
    try {
        loader.getInt("max_conn");
    } catch (const ConfigError& e) {
        cout << "捕获: " << e.what() << endl;
    }

    cout << "程序正常结束" << endl;
}

// 14.4.3 定义新的异常
static void case_14_4_3() {
    std::cout << "\n===== 14.4.3 定义新的异常 =====\n";
    using namespace std;
    // 文档原示例用 const throw() 异常规格说明；C++20 中写法为 noexcept（语义等价）
    struct MyException : public std::exception {
        // noexcept 表示 what 函数不抛出异常（文档 const throw() 的现代写法）
        const char* what() const noexcept override {
            return "custom c++ exception";
        }
    };

    // 通过继承和重载 exception 类来定义新的异常
    auto test = [] {
        try {
            throw MyException();
        } catch (MyException& e) {
            cout << "MyException caught" << endl;
            cout << e.what() << endl;
        } catch (std::exception& e) {
            cout << "其他的错误" << endl;
        }
    };
    test();
}

// 14.4.4 noexcept关键字
static void case_14_4_4() {
    std::cout << "\n===== 14.4.4 noexcept关键字 =====\n";
    // noexcept 用于指示函数不会抛出异常。
    // ❌ 危险示例（已注释）：noexcept 函数若真的抛出异常，
    //    程序会直接调用 std::terminate() 终止（不做栈展开），例如：
    // void badFunction() noexcept { throw std::runtime_error("boom"); }  // → terminate
    auto safeFunction = []() noexcept {
        std::cout << "This function is safe!\n";
    };

    safeFunction();
    std::cout << "noexcept(safeFunction()) = "
              << (noexcept(safeFunction()) ? "true" : "false") << std::endl;
    std::cout << "结论：noexcept 函数抛异常 → std::terminate，不要在 noexcept 中抛异常。" << std::endl;
}

// 14.4.5 综合案例与思考：银行转账系统
static void case_14_4_5() {
    std::cout << "\n===== 14.4.5 综合案例与思考：银行转账系统 =====\n";
    using namespace std;

    // 自定义异常层次——继承自 runtime_error（exception 的派生类）
    class BankException : public runtime_error {
    public:
        explicit BankException(const string& msg) : runtime_error(msg) {}
    };

    class InsufficientFundsError : public BankException {
        double shortage_;
    public:
        explicit InsufficientFundsError(double shortage)
            : BankException("余额不足，差额: " + to_string(shortage)),
              shortage_(shortage) {}
        double getShortage() const noexcept { return shortage_; }
    };

    class AccountNotFoundError : public BankException {
        string accountId_;
    public:
        explicit AccountNotFoundError(const string& id)
            : BankException("账户不存在: " + id), accountId_(id) {}
        const string& getAccountId() const noexcept { return accountId_; }
    };

    class InvalidAmountError : public BankException {
    public:
        explicit InvalidAmountError(double amount)
            : BankException("无效金额: " + to_string(amount)) {}
    };

    // 银行账户
    class Account {
        string id_;
        double balance_;
    public:
        Account(const string& id, double balance) : id_(id), balance_(balance) {}

        const string& getId() const noexcept { return id_; }
        double getBalance() const noexcept { return balance_; }  // noexcept：保证不抛异常

        void deposit(double amount) {
            if (amount <= 0) throw InvalidAmountError(amount);
            balance_ += amount;
        }

        void withdraw(double amount) {
            if (amount <= 0) throw InvalidAmountError(amount);
            if (amount > balance_) throw InsufficientFundsError(amount - balance_);
            balance_ -= amount;
        }
    };

    // 银行系统
    class Bank {
        vector<Account> accounts_;
    public:
        void addAccount(const string& id, double balance) {
            accounts_.emplace_back(id, balance);
        }

        Account& findAccount(const string& id) {
            for (auto& acc : accounts_) {
                if (acc.getId() == id) return acc;
            }
            throw AccountNotFoundError(id);
        }

        // 转账操作
        void transfer(const string& fromId, const string& toId, double amount) {
            Account& from = findAccount(fromId);
            Account& to = findAccount(toId);
            from.withdraw(amount);  // 可能抛出 InsufficientFundsError 或 InvalidAmountError
            to.deposit(amount);
        }
    };

    Bank bank;
    // 文档中 addAccount 标记为 noexcept，但 emplace_back 可能抛 bad_alloc；
    // noexcept 承诺不抛异常，此处去掉以保证安全（改编点已在注释说明）。

    // 辅助函数：打印账户信息
    auto printBalance = [&](Bank& bankRef, const string& id) noexcept {
        try {
            Account& acc = bankRef.findAccount(id);
            cout << "  账户[" << id << "] 余额: " << acc.getBalance() << endl;
        } catch (const AccountNotFoundError& e) {
            cout << "  " << e.what() << endl;
        }
    };

    bank.addAccount("A001", 1000.0);
    bank.addAccount("A002", 500.0);

    cout << "=== 初始状态 ===" << endl;
    printBalance(bank, "A001");
    printBalance(bank, "A002");

    // 测试 1：正常转账
    cout << "\n=== 转账 200 从 A001 到 A002 ===" << endl;
    try {
        bank.transfer("A001", "A002", 200);
        cout << "转账成功" << endl;
    } catch (const BankException& e) {
        cout << "转账失败: " << e.what() << endl;
    }
    printBalance(bank, "A001");
    printBalance(bank, "A002");

    // 测试 2：余额不足
    cout << "\n=== 转账 5000 从 A001 到 A002 ===" << endl;
    try {
        bank.transfer("A001", "A002", 5000);
    } catch (const InsufficientFundsError& e) {
        cout << "转账失败: " << e.what() << endl;
        cout << "差额: " << e.getShortage() << endl;
    }

    // 测试 3：账户不存在
    cout << "\n=== 转账到不存在的账户 ===" << endl;
    try {
        bank.transfer("A001", "A999", 100);
    } catch (const AccountNotFoundError& e) {
        cout << "转账失败: " << e.what() << endl;
    }

    // 测试 4：无效金额
    cout << "\n=== 转账负数金额 ===" << endl;
    try {
        bank.transfer("A001", "A002", -50);
    } catch (const InvalidAmountError& e) {
        cout << "转账失败: " << e.what() << endl;
    }

    // 测试 5：用基类 exception 捕获所有异常
    cout << "\n=== 使用 exception 基类捕获 ===" << endl;
    try {
        bank.transfer("A001", "A002", 9999);
    } catch (const exception& e) {
        cout << "捕获到异常: " << e.what() << endl;
    }

    cout << "\n=== 最终状态 ===" << endl;
    printBalance(bank, "A001");
    printBalance(bank, "A002");
}

// 14.6.2 栈展开的过程
static void case_14_6_2() {
    std::cout << "\n===== 14.6.2 栈展开的过程 =====\n";
    using namespace std;
    // 文档的 c/b/a 函数改为 lambda，并加上析构/调用顺序的打印以观察栈展开
    auto c = [] {
        cout << "  进入 c()" << endl;
        throw runtime_error("error");  // c() 中执行 throw
    };
    auto b = [&c] {
        string s = "hello";  // s 需要被析构
        cout << "  进入 b()（持有局部 string s）" << endl;
        c();
        // 不会执行：cout << "b 剩余语句"
    };
    auto a = [&b] {
        try {
            cout << "  进入 a() 的 try 块" << endl;
            b();
        } catch (exception& e) {
            cout << "  a() 捕获: " << e.what() << endl;
        }
    };

    cout << "执行流程（throw → 查异常表 → 逐层析构局部对象 → 找到 catch）:" << endl;
    a();
    cout << "关键点：栈展开过程中，所有已构造的局部对象都会被正确析构——" << endl;
    cout << "这就是 RAII 在异常安全中的核心价值：即使发生异常，资源也不会泄漏。" << endl;
}

// 14.6.3 noexcept的优化意义
static void case_14_6_3() {
    std::cout << "\n===== 14.6.3 noexcept的优化意义 =====\n";
    using namespace std;
    // noexcept 带来的优化（文档要点）：
    // 1. 不生成异常处理表，减少二进制大小
    // 2. 编译器可以做更激进的优化
    // 3. STL 容器扩容时，若移动构造是 noexcept 的则用移动，否则退回拷贝
    struct WithNoexceptMove {
        WithNoexceptMove() = default;
        WithNoexceptMove(WithNoexceptMove&&) noexcept {}
    };
    struct WithoutNoexceptMove {
        WithoutNoexceptMove() = default;
        WithoutNoexceptMove(WithoutNoexceptMove&&) {}  // 未标 noexcept
    };

    cout << "vector 扩容的决策逻辑（伪代码见文档）：" << endl;
    cout << "WithNoexceptMove    is_nothrow_move_constructible = "
         << boolalpha << std::is_nothrow_move_constructible_v<WithNoexceptMove>
         << "  → 移动元素（快）" << endl;
    cout << "WithoutNoexceptMove is_nothrow_move_constructible = "
         << std::is_nothrow_move_constructible_v<WithoutNoexceptMove>
         << "  → 拷贝元素（慢，但异常安全）" << endl;
    cout << "noexcept 违约的后果：程序立即调用 std::terminate()，不进行栈展开。" << endl;
}

// 14.7 训练题1：构建异常安全的栈
static void case_14_7_1() {
    std::cout << "\n===== 14.7 训练题1：异常安全的栈 =====\n";
    using namespace std;
    Ch14SafeStack<int> stack(3);

    try {
        stack.push(10);
        stack.push(20);
        stack.push(30);
        cout << "栈顶: " << stack.peek() << endl;

        stack.push(40);  // 触发 StackFull
    } catch (const Ch14SafeStack<int>::StackFull& e) {
        cout << "捕获异常: " << e.what() << endl;
    }

    try {
        while (!stack.empty()) {
            cout << "弹出: " << stack.pop() << endl;
        }
        stack.pop();  // 触发 StackEmpty
    } catch (const Ch14SafeStack<int>::StackEmpty& e) {
        cout << "捕获异常: " << e.what() << endl;
    }
    cout << "练习重点：自定义异常类继承runtime_error、RAII管理内存、noexcept标记不抛异常的函数" << endl;
}

// 14.7 训练题2：异常安全的文件事务
static void case_14_7_2() {
    std::cout << "\n===== 14.7 训练题2：异常安全的文件事务 =====\n";
    using namespace std;
    // 文档操作当前目录 "data.txt"；这里改到系统临时目录，结束前清理
    std::filesystem::path dir = std::filesystem::temp_directory_path() / "ch14_demo_14_7_2";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    std::filesystem::path dataPath = dir / "data.txt";

    class FileTransaction {
        string path_;
        string tempPath_;
        string backup_;
        bool committed_;

    public:
        explicit FileTransaction(const string& path)
            : path_(path), tempPath_(path + ".tmp"),
              backup_(path + ".bak"), committed_(false) {}

        ~FileTransaction() {
            if (!committed_) {
                // 回滚：删除临时文件
                remove(tempPath_.c_str());
                cout << "[回滚] 临时文件已清理" << endl;
            }
        }

        ofstream begin() {
            // 备份原文件
            ifstream src(path_);
            if (src.good()) {
                ofstream bak(backup_);
                bak << src.rdbuf();
            }
            return ofstream(tempPath_);
        }

        void commit() {
            // 原子性替换：先删原文件，再重命名临时文件
            remove(path_.c_str());
            if (rename(tempPath_.c_str(), path_.c_str()) != 0) {
                // 恢复备份
                rename(backup_.c_str(), path_.c_str());
                throw runtime_error("提交失败，已恢复备份");
            }
            remove(backup_.c_str());
            committed_ = true;
            cout << "[提交] 文件更新成功" << endl;
        }
    };

    try {
        // 成功的事务
        {
            FileTransaction tx(dataPath.string());
            auto out = tx.begin();
            out << "新的文件内容" << endl;
            out << "第二行数据" << endl;
            out.close();
            tx.commit();
        }
    } catch (const exception& e) {
        cout << "错误: " << e.what() << endl;
    }

    try {
        // 模拟失败的事务（析构时自动回滚）
        {
            FileTransaction tx(dataPath.string());
            auto out = tx.begin();
            out << "这次修改会被回滚" << endl;
            out.close();
            throw runtime_error("模拟写入失败");
            // tx.commit() 不会被调用
        }
        // tx 析构 → 自动回滚
    } catch (const exception& e) {
        cout << "错误: " << e.what() << endl;
    }

    // 读回验证（补充）
    ifstream check(dataPath, ios::in);
    string line;
    cout << "--- 事务后的文件内容 ---" << endl;
    while (getline(check, line)) {
        cout << line << endl;
    }
    check.close();
    cout << "练习重点：RAII实现自动回滚、异常安全的事务模式、析构函数做清理工作" << endl;

    std::filesystem::remove_all(dir, ec);  // 清理临时目录
}

// ============================================================
// main：菜单骨架
// ============================================================
struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"14.1.2", "运行时异常案例([ ] vs at)", case_14_1_2},
    {"14.1.4", "捕获异常", case_14_1_4},
    {"14.1.5", "发生异常位置(调用链)", case_14_1_5},
    {"14.1.6", "综合案例：安全除法计算器", case_14_1_6},
    {"14.2.1", "多级catch使用", case_14_2_1},
    {"14.2.2", "匹配中类型转换", case_14_2_2},
    {"14.2.3", "综合案例：文件解析器", case_14_2_3},
    {"14.3.2", "throw抛异常用法", case_14_3_2},
    {"14.3.3", "throw异常规范(已废弃，仅说明)", case_14_3_3},
    {"14.3.4", "综合案例：配置加载器", case_14_3_4},
    {"14.4.3", "定义新的异常", case_14_4_3},
    {"14.4.4", "noexcept关键字", case_14_4_4},
    {"14.4.5", "综合案例：银行转账系统", case_14_4_5},
    {"14.6.2", "栈展开的过程", case_14_6_2},
    {"14.6.3", "noexcept的优化意义", case_14_6_3},
    {"14.7.1", "训练题1：异常安全的栈", case_14_7_1},
    {"14.7.2", "训练题2：异常安全的文件事务", case_14_7_2},
};

static constexpr int kCaseCount = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

static void printMenu() {
    std::cout << "\n========== 案例菜单 ==========\n";
    for (int i = 0; i < kCaseCount; i++) {
        std::cout << kCases[i].id << "  " << kCases[i].title << "\n";
    }
    std::cout << "请输入案例编号或序号运行；a=全部运行；q=退出\n";
    std::cout << "==============================\n";
}

static void runCase(const CaseItem& item, bool withBanner) {
    if (withBanner) {
        std::cout << "\n---------- 案例 " << item.id << " " << item.title << " ----------\n";
    }
    try {
        item.fn();
    } catch (const std::exception& e) {
        std::cout << "[案例 " << item.id << " 捕获异常] " << e.what() << "\n";
    } catch (...) {
        std::cout << "[案例 " << item.id << " 捕获未知异常]\n";
    }
}

int main(int argc, char** argv) {
    // 1) 有命令行参数：与 kCases[].id 做前缀匹配，命中即运行后退出
    if (argc > 1) {
        std::string arg = argv[1];
        bool matched = false;
        for (int i = 0; i < kCaseCount; i++) {
            std::string id = kCases[i].id;
            if (arg == id || id.rfind(arg, 0) == 0) {
                runCase(kCases[i], false);
                matched = true;
            }
        }
        if (!matched) {
            std::cout << "未找到案例: " << arg << "\n";
            printMenu();
        }
        return 0;
    }

    // 2) 无参数：交互菜单
    printMenu();
    std::string line;
    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) break;  // EOF → 退出
        if (line == "q") break;
        if (line == "a") {
            for (int i = 0; i < kCaseCount; i++) {
                runCase(kCases[i], true);
            }
            continue;
        }
        // 匹配 id 或序号
        int index = -1;
        for (int i = 0; i < kCaseCount; i++) {
            if (line == kCases[i].id || line == std::to_string(i + 1)) {
                index = i;
                break;
            }
        }
        if (index >= 0) {
            runCase(kCases[index], false);
        } else {
            std::cout << "无效输入: " << line << "\n";
            printMenu();
        }
    }
    std::cout << "bye\n";
    return 0;
}
