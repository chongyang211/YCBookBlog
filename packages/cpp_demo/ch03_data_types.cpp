// ============================================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/03.数据类型.md
// 章节标题: 第 3 章 C++ 数据类型
// 编译命令: clang++ -std=c++20 -Wall ch03_data_types.cpp -o ch03
// 用法说明:
//   ./ch03        进交互菜单，按提示输入案例编号 / 序号 / a(全部) / q(退出)
//   ./ch03 3.2    直接跑指定案例（支持前缀匹配，如 3.7 会命中 3.7.1）
// 说明: 文档中每个带代码的案例对应一个 case_N_N_N() 函数（编号与文档小节一致）；
//       教学中"故意写错"的危险代码一律注释掉，并在运行时说明其后果。
// ============================================================================

#include <algorithm>
#include <any>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <climits>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// ---------------------------------------------------------------------------
// 3.8.3 案例专用：演示重载决议（文档中的 printValue，加 ch03_ 前缀避免冲突）
// ---------------------------------------------------------------------------
static void ch03_printValue(int num) {
    std::cout << "整数: " << num << "\n";
}
static void ch03_printValue(int* ptr) {
    if (ptr) {
        std::cout << "指针: 指向的值是 " << *ptr << "\n";
    } else {
        std::cout << "指针: 是空指针\n";
    }
}

// ===========================================================================
// 3.1.3 空类型 (void) —— 三种用途
// ===========================================================================
static void case_3_1_3() {
    using namespace std;
    cout << "\n===== 3.1.3 空类型 (void) =====\n";

    // 用途1：函数不返回任何值
    auto printMessage = []() -> void {
        cout << "This function returns nothing." << endl;
        // 无需 return 语句，或使用 return;
    };
    printMessage();

    // 用途2：函数无参数（明确写出 void 表示不接受任何参数）
    auto getValue = [](void) -> int {
        return 42;
    };
    cout << "getValue() = " << getValue() << endl;

    // 用途3：指向未指定类型的指针 void*
    int num = 100;
    void* genericPtr = &num;                                  // 可以指向int
    // cout << *genericPtr << endl;                          // 错误！void* 不能直接解引用
    cout << "（直接解引用 void* 是编译错误，上面这行已注释）" << endl;
    int* intPtr = static_cast<int*>(genericPtr);              // 必须转换
    cout << "转换后解引用: " << *intPtr << endl;               // 正确，输出 100
}

// ===========================================================================
// 3.1.4 综合案例：数据类型信息查询工具
// ===========================================================================
static void case_3_1_4() {
    using namespace std;
    cout << "\n===== 3.1.4 综合案例：数据类型信息查询工具 =====\n";

    // 1. 展示所有基本数据类型的大小和范围
    cout << "=== 基本数据类型信息 ===" << endl;
    cout << "int:    " << sizeof(int) << " 字节, 范围: ["
         << numeric_limits<int>::min() << ", "
         << numeric_limits<int>::max() << "]" << endl;
    cout << "float:  " << sizeof(float) << " 字节, 精度: "
         << numeric_limits<float>::digits10 << " 位" << endl;
    cout << "double: " << sizeof(double) << " 字节, 精度: "
         << numeric_limits<double>::digits10 << " 位" << endl;
    cout << "char:   " << sizeof(char) << " 字节" << endl;
    cout << "bool:   " << sizeof(bool) << " 字节" << endl;

    // 2. 固定宽度类型确保跨平台一致
    cout << "\n=== 固定宽度类型 ===" << endl;
    int32_t fixedInt = 100;
    uint64_t bigNum = 18446744073709551615ULL;
    cout << "int32_t: " << sizeof(fixedInt) << " 字节, 值: " << fixedInt << endl;
    cout << "uint64_t: " << sizeof(bigNum) << " 字节, 值: " << bigNum << endl;

    // 3. void指针的通用性
    cout << "\n=== void指针 ===" << endl;
    int a = 42;
    double b = 3.14;
    void* genericPtr = nullptr;

    genericPtr = &a;
    cout << "指向int: " << *static_cast<int*>(genericPtr) << endl;
    genericPtr = &b;
    cout << "指向double: " << *static_cast<double*>(genericPtr) << endl;
}

// ===========================================================================
// 3.2.3 固定宽度整数类型 示例代码
// ===========================================================================
static void case_3_2_3() {
    using namespace std;
    cout << "\n===== 3.2.3 固定宽度整数类型 =====\n";

    // 固定宽度有符号整数类型
    int8_t i8 = -128;
    int16_t i16 = -32768;
    int32_t i32 = -2147483648;
    int64_t i64 = -9223372036854775807LL;

    // 固定宽度无符号整数类型
    uint8_t u8 = 255;
    uint16_t u16 = 65535;
    uint32_t u32 = 4294967295;
    uint64_t u64 = 18446744073709551615ULL;

    // 输出
    cout << "int8_t: " << sizeof(i8) << " bytes, value: " << (int)i8 << endl;
    cout << "int16_t: " << sizeof(i16) << " bytes, value: " << i16 << endl;
    cout << "int32_t: " << sizeof(i32) << " bytes, value: " << i32 << endl;
    cout << "int64_t: " << sizeof(i64) << " bytes, value: " << i64 << endl;

    cout << "uint8_t: " << sizeof(u8) << " bytes, value: " << (int)u8 << endl;
    cout << "uint16_t: " << sizeof(u16) << " bytes, value: " << u16 << endl;
    cout << "uint32_t: " << sizeof(u32) << " bytes, value: " << u32 << endl;
    cout << "uint64_t: " << sizeof(u64) << " bytes, value: " << u64 << endl;
}

// ===========================================================================
// 3.2.4 综合案例：整数类型的边界与溢出实验
// ===========================================================================
static void case_3_2_4() {
    using namespace std;
    cout << "\n===== 3.2.4 综合案例：整数类型的边界与溢出实验 =====\n";

    // 1. 有符号整数的范围
    cout << "=== 有符号整数范围 ===" << endl;
    cout << "short:     [" << SHRT_MIN << ", " << SHRT_MAX << "]" << endl;
    cout << "int:       [" << INT_MIN << ", " << INT_MAX << "]" << endl;
    cout << "long long: [" << LLONG_MIN << ", " << LLONG_MAX << "]" << endl;

    // 2. 无符号整数特点：范围更大但只能表示非负数
    cout << "\n=== 无符号整数 ===" << endl;
    unsigned int ua = 0;
    unsigned int ub = ua - 1;  // 无符号溢出是定义良好的
    cout << "unsigned 0 - 1 = " << ub << " (模2^32运算)" << endl;
    cout << "UINT_MAX = " << UINT_MAX << endl;

    // 3. 有符号与无符号混合运算的陷阱
    cout << "\n=== 混合运算陷阱 ===" << endl;
    int signedVal = -1;
    unsigned int unsignedVal = 1;
    cout << "-1 转成 unsigned 后 = " << static_cast<unsigned int>(signedVal) << endl;
    // 文档直接写 if (signedVal < unsignedVal)：比较时 signed 会被隐式转换为 unsigned。
    // 直接这样写会触发 -Wall 的 -Wsign-compare 警告（这正是该陷阱的危险信号），
    // 这里用显式转换复现同样的求值结果：
    if (static_cast<unsigned int>(signedVal) < unsignedVal) {
        cout << " static_cast<unsigned>(-1) < 1 (预期)" << endl;
    } else {
        cout << " static_cast<unsigned>(-1) >= 1 (意外！因为-1转为unsigned变成了很大的数)" << endl;
    }

    // 4. 固定宽度类型用于网络编程
    cout << "\n=== 固定宽度类型应用 ===" << endl;
    // 模拟网络数据包头
    struct PacketHeader {
        uint16_t type;     // 2字节，包类型
        uint32_t length;   // 4字节，数据长度
        uint64_t timestamp; // 8字节，时间戳
    };
    cout << "PacketHeader大小: " << sizeof(PacketHeader) << " 字节" << endl;

    // 5. 安全的整数范围检查
    cout << "\n=== 安全范围检查 ===" << endl;
    long long bigValue = 3000000000LL;  // 30亿
    if (bigValue > numeric_limits<int>::max()) {
        cout << bigValue << " 超出int范围，不能安全转换" << endl;
    }
}

// ===========================================================================
// 3.3.1 字符类型列表 示例（char 与 ASCII）
// ===========================================================================
static void case_3_3_1() {
    using namespace std;
    cout << "\n===== 3.3.1 字符类型示例 =====\n";

    char ch = 'a';
    cout << ch << endl;
    cout << sizeof(char) << endl;
    // ch = "abcde";  // 错误，不可以用双引号
    // ch = 'abcde';  // 错误，单引号内只能引用一个字符
    cout << "（上面两行错误写法已注释，取消注释会编译失败）" << endl;
    cout << (int)ch << endl;  // 查看字符a对应的ASCII码
    ch = 97;                  // 可以直接用ASCII给字符型变量赋值
    cout << ch << endl;
    // 文档预期输出: a / 1 / 97 / a
}

// ===========================================================================
// 3.3.5 综合案例：字符处理工具集
// ===========================================================================
static void case_3_3_5() {
    using namespace std;
    cout << "\n===== 3.3.5 综合案例：字符处理工具集 =====\n";

    // 1. 字符与ASCII码的转换
    cout << "=== 字符与ASCII ===" << endl;
    for (char c = 'A'; c <= 'Z'; ++c) {
        cout << c << "=" << (int)c << " ";
    }
    cout << endl;

    // 2. 大小写转换（利用ASCII差值）
    cout << "\n=== 大小写转换 ===" << endl;
    char upper = 'H';
    char lower = static_cast<char>(upper + 32);  // 大写转小写：+32
    cout << upper << " -> " << lower << endl;
    // 推荐方式：使用标准库函数
    cout << (char)toupper('a') << " " << (char)tolower('Z') << endl;

    // 3. 字符分类判断
    cout << "\n=== 字符分类 ===" << endl;
    string testStr = "Hello 123!";
    for (char c : testStr) {
        cout << "'" << c << "': ";
        if (isalpha(static_cast<unsigned char>(c))) cout << "字母 ";
        if (isdigit(static_cast<unsigned char>(c))) cout << "数字 ";
        if (isspace(static_cast<unsigned char>(c))) cout << "空格 ";
        if (ispunct(static_cast<unsigned char>(c))) cout << "标点 ";
        cout << endl;
    }

    // 4. 宽字符处理中文
    cout << "\n=== 宽字符 ===" << endl;
    wchar_t wc = L'中';
    char16_t c16 = u'国';
    char32_t c32 = U'人';
    cout << "wchar_t大小: " << sizeof(wc) << " 字节" << endl;
    cout << "char16_t大小: " << sizeof(c16) << " 字节" << endl;
    cout << "char32_t大小: " << sizeof(c32) << " 字节" << endl;

    // 5. unsigned char用于字节操作
    cout << "\n=== 字节操作 ===" << endl;
    unsigned char byte = 0xFF;  // 255
    cout << "byte值: " << (int)byte << endl;
    cout << "高4位: " << ((byte >> 4) & 0x0F) << endl;
    cout << "低4位: " << (byte & 0x0F) << endl;
}

// ===========================================================================
// 3.4.5 浮点数特殊值（INFINITY 与 NaN）
// ===========================================================================
static void case_3_4_5() {
    using namespace std;
    cout << "\n===== 3.4.5 浮点数特殊值 =====\n";

    double inf = INFINITY;
    double nanVal = NAN;  // 文档变量名为 nan，为避免与 std::nan 函数重名改为 nanVal
    cout << "Infinity: " << inf << endl;
    cout << "NaN: " << nanVal << endl;
    // 文档预期输出:
    //   Infinity: inf
    //   NaN: nan
}

// ===========================================================================
// 3.4.6 综合案例：浮点数精度陷阱与正确比较
// ===========================================================================
static void case_3_4_6() {
    using namespace std;
    cout << "\n===== 3.4.6 综合案例：浮点数精度陷阱与正确比较 =====\n";

    // 1. 经典精度问题
    cout << "=== 精度陷阱 ===" << endl;
    double a = 0.1 + 0.2;
    cout << fixed << setprecision(20);
    cout << "0.1 + 0.2 = " << a << endl;   // 不等于0.3！
    cout << "0.3       = " << 0.3 << endl;
    cout << "相等吗？" << (a == 0.3 ? "是" : "否") << endl;  // 否！

    // 2. 正确的浮点数比较方式
    cout << "\n=== 正确比较方式 ===" << endl;
    double epsilon = 1e-9;  // 误差范围
    if (fabs(a - 0.3) < epsilon) {
        cout << "使用epsilon比较：0.1+0.2 ≈ 0.3 (正确)" << endl;
    }

    // 3. float vs double精度对比
    cout << "\n=== 精度对比 ===" << endl;
    float  fVal = 1.0f / 3.0f;
    double dVal = 1.0 / 3.0;
    cout << "float  1/3 = " << fVal << endl;
    cout << "double 1/3 = " << dVal << endl;

    // 4. 大数精度丢失
    cout << "\n=== 大数精度丢失 ===" << endl;
    float bigFloat = 16777216.0f;  // 2^24
    cout << "bigFloat     = " << bigFloat << endl;
    cout << "bigFloat + 1 = " << (bigFloat + 1.0f) << endl;  // 仍然等于16777216！
    cout << "相等吗？" << (bigFloat == bigFloat + 1.0f ? "是" : "否") << endl;

    // 5. 特殊值处理
    cout << "\n=== 特殊值 ===" << endl;
    // 文档写 1.0/0.0、0.0/0.0（编译期常量除法，部分编译器会告警），
    // 这里改为运行期变量参与除法，结果完全相同：浮点除零得到 inf/NaN，不会崩溃
    double zero = 0.0;
    double inf = 1.0 / zero;   // 正无穷
    double nanVal = zero / zero; // NaN（变量改名原因见 3.4.5）
    cout << "1/0 = " << inf << endl;
    cout << "0/0 = " << nanVal << endl;
    cout << "NaN == NaN? " << (nanVal == nanVal ? "是" : "否") << endl;  // 否！NaN不等于自身
    cout << "isnan(nan)? " << (isnan(nanVal) ? "是" : "否") << endl;

    // 恢复流格式状态，避免影响后续案例的输出
    cout.unsetf(ios::fixed);
    cout << defaultfloat << setprecision(6);
}

// ===========================================================================
// 3.5.1 布尔类型使用
// ===========================================================================
static void case_3_5_1() {
    using namespace std;
    cout << "\n===== 3.5.1 布尔类型使用 =====\n";

    bool isCppFun = true;
    bool isFishWet = false;
    int x = 10, y = 20;

    bool isEqual = (x == y); // 比较运算的结果是bool类型
    bool isGreater = (x > y);

    cout << "isCppFun: " << isCppFun << endl;    // 输出 1
    cout << "isFishWet: " << isFishWet << endl;  // 输出 0

    // 使用 boolalpha 操纵符以文本形式输出 true/false
    cout << boolalpha;
    cout << "isEqual: " << isEqual << endl;     // 输出 false
    cout << "isGreater: " << isGreater << endl; // 输出 false

    // 任何非零值都可以隐式转换为true，零值转换为false
    if (x) {
        cout << "x is non-zero, which is true." << endl;
    }

    // 恢复流格式状态，避免影响后续案例的输出
    cout << noboolalpha;
}

// ===========================================================================
// 3.5.3 综合案例：布尔类型在实际编程中的应用
// ===========================================================================
static void case_3_5_3() {
    using namespace std;
    cout << "\n===== 3.5.3 综合案例：布尔类型应用 =====\n";

    // 文档中的三个辅助函数这里改为函数内部 lambda，保持案例自包含
    auto login = [](const string& user, const string& pass) -> bool {
        return (user == "admin" && pass == "123456");
    };
    auto isEven = [](int n) -> bool { return n % 2 == 0; };
    auto isPrime = [](int n) -> bool {
        if (n < 2) return false;
        for (int i = 2; i * i <= n; ++i) {
            if (n % i == 0) return false;
        }
        return true;
    };

    // 1. bool与条件判断
    cout << "=== 登录验证 ===" << endl;
    bool success = login("admin", "123456");
    cout << boolalpha;  // 输出true/false而非1/0
    cout << "登录结果: " << success << endl;

    // 2. bool的隐式转换
    cout << "\n=== 隐式转换 ===" << endl;
    int zero = 0, nonZero = 42;
    string empty = "", nonEmpty = "hello";
    void* nullPtr = nullptr;
    cout << "0 -> bool: " << (bool)zero << endl;            // false
    cout << "42 -> bool: " << (bool)nonZero << endl;        // true
    cout << "nullptr -> bool: " << (bool)nullPtr << endl;   // false
    // 文档变量 empty / nonEmpty 用于说明"空字符串"语义，bool 转换只看指针非空
    cout << "非空字符串地址非空 -> bool: " << (bool)(!nonEmpty.empty()) << endl;

    // 3. bool参与算术运算（会提升为int）
    cout << "\n=== bool算术运算 ===" << endl;
    bool a = true, b = true;
    int sum = a + b;  // true(1) + true(1) = 2
    cout << "true + true = " << sum << endl;

    // 4. 统计满足条件的元素
    cout << "\n=== 条件统计 ===" << endl;
    vector<int> numbers = {2, 3, 4, 5, 6, 7, 8, 9, 10};
    int evenCount = 0, primeCount = 0;
    for (int n : numbers) {
        evenCount += isEven(n);   // bool转int：true为1
        primeCount += isPrime(n);
    }
    cout << "偶数个数: " << evenCount << endl;
    cout << "质数个数: " << primeCount << endl;

    // 恢复流格式状态
    cout << noboolalpha;
}

// ===========================================================================
// 3.6.1 变量的定义
// ===========================================================================
static void case_3_6_1() {
    using namespace std;
    cout << "\n===== 3.6.1 变量 =====\n";

    // 变量的定义
    // 语法：数据类型 变量名 = 初始值
    int a = 10;
    cout << "a = " << a << endl;
    cout << "（注意：C++创建变量时必须给初始值，否则多数编译器会报错/产生未定义读取）" << endl;
}

// ===========================================================================
// 3.6.2 常量（#define 宏常量 与 const 常量）
// ===========================================================================
static void case_3_6_2() {
    using namespace std;
    cout << "\n===== 3.6.2 常量 =====\n";

    // 1. 宏常量：文档示例 #define day = 7;
    //    这本身是"故意写错"的示范：宏定义不应带 = 和 ;（day 会被替换成 "= 7;"），
    //    取消下一行注释并使用 day 会导致编译错误，因此这里不真正定义宏：
    // #define day = 7;
    cout << "（宏常量 #define day = 7; 是错误示范：不应带 = 和 ;，已注释说明）" << endl;
    // day = 8;  // 报错，宏常量不可以修改

    // 2. const修饰变量
    const int month = 12;
    cout << "一年里总共有 " << month << " 个月份" << endl;
    // month = 24; // 报错，常量是不可以修改的
}

// ===========================================================================
// 3.6.3 综合案例：变量和常量在配置管理中的应用
// ===========================================================================
static void case_3_6_3() {
    using namespace std;
    cout << "\n===== 3.6.3 综合案例：变量和常量与配置管理 =====\n";

    // 文档中用 #define 定义宏常量（APP_VERSION / MAX_RETRY）。宏是全局文本替换，
    // 会污染整个文件作用域、影响其他案例，这里改用 constexpr 等价实现，语义相同：
    //   #define APP_VERSION "1.0.0"
    //   #define MAX_RETRY 3
    constexpr const char* APP_VERSION = "1.0.0";   // 宏常量：编译前的文本替换
    constexpr int MAX_RETRY = 3;

    // const常量：类型安全
    const string APP_NAME = "MyApp";
    const int DEFAULT_PORT = 8080;

    // constexpr常量：编译时计算（C++11）
    constexpr int BUFFER_SIZE = 1024 * 4;  // 4KB
    constexpr double PI = 3.14159265358979;

    // 1. 变量的声明和初始化
    cout << "=== 变量初始化方式 ===" << endl;
    int a = 10;          // C风格初始化
    int b(20);           // 构造函数风格
    int c{30};           // 统一初始化（C++11，推荐）
    int d = {40};        // 赋值+列表初始化
    auto e = 50;         // 自动类型推导
    cout << a << " " << b << " " << c << " " << d << " " << e << endl;

    // 2. 常量的使用
    cout << "\n=== 常量使用 ===" << endl;
    cout << "应用: " << APP_NAME << " v" << APP_VERSION << endl;
    cout << "端口: " << DEFAULT_PORT << endl;
    cout << "缓冲区: " << BUFFER_SIZE << " 字节" << endl;
    cout << "最大重试: " << MAX_RETRY << ", PI: " << PI << endl;

    // 3. const vs #define 的区别
    cout << "\n=== const vs #define ===" << endl;
    // const有类型检查
    const int maxUsers = 100;
    // maxUsers = 200;  // 编译错误！不能修改const
    cout << "最大用户数: " << maxUsers << endl;
    cout << "maxUsers大小: " << sizeof(maxUsers) << " 字节" << endl;
    // #define没有类型，sizeof无法直接使用

    // 4. 变量的作用域
    cout << "\n=== 变量作用域 ===" << endl;
    int x = 100;  // 外层作用域
    {
        int x = 200;  // 内层作用域（遮蔽外层x）
        cout << "内层 x = " << x << endl;  // 200
    }
    cout << "外层 x = " << x << endl;  // 100

    // 5. constexpr在编译时计算
    constexpr int arraySize = BUFFER_SIZE / sizeof(int);
    int buffer[arraySize];  // 编译时确定数组大小
    cout << "\n数组大小: " << arraySize << " 个int, 共占 " << sizeof(buffer) << " 字节" << endl;
    buffer[0] = arraySize;  // 简单使用一下避免"未使用变量"
    cout << "buffer[0] = " << buffer[0] << endl;
}

// ===========================================================================
// 3.7.1 隐式类型转换
// ===========================================================================
static void case_3_7_1() {
    using namespace std;
    cout << "\n===== 3.7.1 隐式类型转换 =====\n";

    // 注：int i = 3.14 正是本节要演示的"隐式窄化"，-Wliteral-conversion 警告
    // 本身就是编译器对该陷阱的提示，这里局部关闭警告以保留文档原代码：
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wliteral-conversion"
    int i = 3.14;    // double 被隐式转换为 int，i 的值为 3（截断小数部分）
#pragma clang diagnostic pop
    double d = i;    // int 被隐式转换为 double，d 的值为 3.0
    bool b = d;      // double 被隐式转换为 bool，任何非零值为 true
    // 文档示例未打印，这里补充输出便于观察转换结果：
    cout << "int i = 3.14;    -> i = " << i << "（小数被截断）" << endl;
    cout << "double d = i;    -> d = " << d << endl;
    cout << "bool b = d;      -> b = " << b << "（非零为true）" << endl;
}

// ===========================================================================
// 3.7.2.1 static_cast
// ===========================================================================
static void case_3_7_2_1() {
    using namespace std;
    cout << "\n===== 3.7.2.1 static_cast =====\n";

    // 用于基本数据类型之间的转换
    double f = 3.14;
    int g = static_cast<int>(f); // 显式将 double 转换为 int
    cout << "static_cast<int>(3.14) = " << g << endl;

    // 用于具有继承关系的类之间的转换（向下转型）
    class Base {};
    class Derived : public Base {};
    Base* basePtr = new Derived;
    Derived* derivedPtr = static_cast<Derived*>(basePtr); // 向下转型
    cout << "向下转型得到的指针: " << derivedPtr
         << "（static_cast不做运行时检查，转换错误是未定义行为）" << endl;
    delete basePtr;  // 文档片段未释放内存，这里补上
}

// ===========================================================================
// 3.7.2.2 dynamic_cast
// ===========================================================================
static void case_3_7_2_2() {
    using namespace std;
    cout << "\n===== 3.7.2.2 dynamic_cast =====\n";

    // 用于具有多态性的类之间的转换（通常用于向下转型），转换失败时返回 nullptr。
    // 说明：文档片段没有虚析构函数，直接 delete 会有未定义行为，这里补充虚析构。
    class Base {
    public:
        virtual ~Base() = default;
        virtual void foo() {}
    };
    class Derived : public Base {};

    Base* basePtr = new Derived;
    Derived* derivedPtr = dynamic_cast<Derived*>(basePtr); // 向下转型
    if (derivedPtr) {
        cout << "转换成功" << endl;
    } else {
        cout << "转换失败" << endl;
    }
    delete basePtr;  // 文档片段未释放内存，这里补上
}

// ===========================================================================
// 3.7.2.3 const_cast
// ===========================================================================
static void case_3_7_2_3() {
    using namespace std;
    cout << "\n===== 3.7.2.3 const_cast =====\n";

    // 用于移除或添加 const 或 volatile 修饰符
    const int h = 10;
    int* i = const_cast<int*>(&h); // 移除 const 修饰符
    // *i = 20; // 修改值（未定义行为，不推荐！）
    // 上面这行如果打开：h 是真正的 const 对象，通过 const_cast 修改它属于
    // 未定义行为——编译器可能已把 h 优化成常量 10，写入可能被静默忽略，
    // 也可能触发运行时崩溃，因此这里保持注释，仅演示"能取到指针"：
    cout << "已取得去除 const 的指针 i（不写入）" << endl;
    cout << "h = " << h << ", *i = " << *i << endl;
    cout << "（文档中 *i = 20 是未定义行为，已注释）" << endl;
}

// ===========================================================================
// 3.7.2.4 reinterpret_cast
//（注：文档目录把它编号为 3.7.3.4，正文标题也是 3.7.3.4，属编号笔误，按 3.7.2.4 处理）
// ===========================================================================
static void case_3_7_2_4() {
    using namespace std;
    cout << "\n===== 3.7.2.4 reinterpret_cast =====\n";

    // 用于低级别的类型转换，通常用于指针或整数之间的转换
    int j = 42;
    int* ptr = &j;
    long k = reinterpret_cast<long>(ptr); // 将指针转换为整数
    cout << "指针 ptr 的地址值(long) = " << k << endl;
    cout << "（把指针转成整数再转回来属于低级技巧，跨平台不可移植，慎用）" << endl;
}

// ===========================================================================
// 3.7.5 综合案例：类型转换的实际应用与陷阱
// ===========================================================================
static void case_3_7_5() {
    using namespace std;
    cout << "\n===== 3.7.5 综合案例：类型转换的实际应用与陷阱 =====\n";

    // 文档中的 Animal/Dog/Cat 类改为案例函数内部定义，保持自包含
    class Animal {
    public:
        virtual ~Animal() = default;
        virtual string speak() const { return "..."; }
    };
    class Dog : public Animal {
    public:
        string speak() const override { return "汪汪!"; }
        void fetch() const { cout << "捡球!" << endl; }
    };
    class Cat : public Animal {
    public:
        string speak() const override { return "喵喵~"; }
    };

    // 1. 隐式转换的数据丢失
    cout << "=== 隐式转换陷阱 ===" << endl;
    int bigNum = 1000000;
    short smallNum = static_cast<short>(bigNum);  // 数据截断！
    cout << "int: " << bigNum << " -> short: " << smallNum << endl;

    double precise = 3.99;
    int truncated = precise;  // 小数部分丢失
    cout << "double: " << precise << " -> int: " << truncated << endl;

    // 2. static_cast：安全的数值转换
    cout << "\n=== static_cast ===" << endl;
    int total = 17, count = 5;
    // 错误做法：整数除法丢失小数
    cout << "整数除: " << total / count << endl;
    // 正确做法：先转为double再除
    cout << "浮点除: " << static_cast<double>(total) / count << endl;

    // 3. dynamic_cast：安全的多态转换
    cout << "\n=== dynamic_cast ===" << endl;
    Animal* animals[] = { new Dog(), new Cat(), new Dog() };
    for (int i = 0; i < 3; ++i) {
        cout << "动物" << i << " 说: " << animals[i]->speak() << endl;
        // 安全地尝试转为Dog
        Dog* dog = dynamic_cast<Dog*>(animals[i]);
        if (dog) {
            cout << "  这是一只狗: ";
            dog->fetch();
        } else {
            cout << "  这不是狗，跳过fetch()" << endl;
        }
    }

    // 4. const_cast：移除const（谨慎使用）
    cout << "\n=== const_cast ===" << endl;
    const string greeting = "Hello";
    // 当需要传给不接受const参数的旧API时
    string& ref = const_cast<string&>(greeting);
    cout << "const_cast结果: " << ref << endl;
    // 注意：修改原本的const对象是未定义行为！（ref只读使用）

    // 释放内存
    for (auto* a : animals) delete a;
}

// ===========================================================================
// 3.8.1 练习题：类型转换案例
// ===========================================================================
static void case_3_8_1() {
    using namespace std;
    cout << "\n===== 3.8.1 练习题：类型转换案例 =====\n";

    class Base {
    public:
        virtual ~Base() = default;  // 文档缺少虚析构，delete 时需要，这里补充
        virtual void foo() { cout << "Base::foo" << endl; }
    };
    class Derived : public Base {
    public:
        void foo() override { cout << "Derived::foo" << endl; }
    };

    // 隐式转换
    int a = 10;
    double b = a;
    cout << "b = " << b << endl;

    // C 风格转换
    double c = 3.14;
    int d = (int)c;
    cout << "d = " << d << endl;

    // C++ 风格转换
    double e = 3.14;
    int f = static_cast<int>(e);
    cout << "f = " << f << endl;

    // dynamic_cast
    Base* basePtr = new Derived;
    Derived* derivedPtr = dynamic_cast<Derived*>(basePtr);
    if (derivedPtr) {
        cout << "dynamic_cast 成功" << endl;
    } else {
        cout << "dynamic_cast 失败" << endl;
    }
    derivedPtr->foo();

    // const_cast
    const int g = 10;
    int* h = const_cast<int*>(&g);
    // *h = 20;   // 文档原代码直接写入，但 g 是真正的 const 对象，这属于未定义行为！
    //            // （编译器可能已把 g 折叠成常量，写入会被忽略或导致崩溃）
    cout << "（*h = 20 已注释：对真正的 const 对象写入是未定义行为）" << endl;
    cout << "g = " << g << ", *h = " << *h << endl;

    // reinterpret_cast
    int i = 42;
    int* ptr = &i;
    long j = reinterpret_cast<long>(ptr);
    cout << "j = " << j << endl;

    delete basePtr;
}

// ===========================================================================
// 3.8.2 练习题：键盘数据输入
// 改编说明：文档原代码用 cin 等待键盘输入，为满足"案例不得等待用户输入"的
// 要求，这里用 istringstream 硬编码一组数据来模拟 cin 的读取过程，输出流程与文档一致。
// ===========================================================================
static void case_3_8_2() {
    using namespace std;
    cout << "\n===== 3.8.2 键盘数据输入（模拟 cin） =====\n";

    istringstream input("42\n3.14\nA\nhello\n1\n");

    // 整型输入
    int a = 0;
    cout << "请输入整型变量：" << endl;
    input >> a;
    cout << a << endl;

    // 浮点型输入
    double d = 0;
    cout << "请输入浮点型变量：" << endl;
    input >> d;
    cout << d << endl;

    // 字符型输入
    char ch = 0;
    cout << "请输入字符型变量：" << endl;
    input >> ch;
    cout << ch << endl;

    // 字符串型输入
    string str;
    cout << "请输入字符串型变量：" << endl;
    input >> str;
    cout << str << endl;

    // 布尔类型输入
    bool flag = true;
    cout << "请输入布尔型变量：" << endl;
    input >> flag;   // 读入 "1" -> true
    cout << boolalpha << flag << noboolalpha << endl;
    cout << "（原案例等待键盘输入，这里以硬编码数据流模拟，便于自动运行）" << endl;
}

// ===========================================================================
// 3.8.3 nullptr和NULL
// ===========================================================================
static void case_3_8_3() {
    using namespace std;
    cout << "\n===== 3.8.3 nullptr 和 NULL =====\n";

    cout << "=== nullptr 和 NULL 简单对比 ===" << endl << endl;

    int number = 100;
    int* ptr1 = NULL;      // 传统方式
    int* ptr2 = nullptr;   // 现代方式

    // 1. 基本使用对比
    cout << "1. 基本使用:" << endl;
    if (ptr1 == NULL) {
        cout << "ptr1 是空指针" << endl;
    }

    if (ptr2 == nullptr) {
        cout << "ptr2 是空指针" << endl;
    }

    // 2. 赋值非空值
    cout << endl << "2. 指针赋值:" << endl;
    ptr1 = &number;
    cout << "ptr1 指向: " << *ptr1 << endl;

    // 3. 重置为空
    cout << endl << "3. 重置指针:" << endl;
    ptr1 = nullptr;  // 推荐用 nullptr
    if (!ptr1) {  // 检查是否为空
        cout << "ptr1 已被重置为空" << endl;
    }

    // 4. 重载问题演示（主要区别！）
    cout << endl << "4. 重载问题（主要区别）:" << endl;
    ch03_printValue(0);        // 调用整数版本
    ch03_printValue(&number);  // 调用指针版本
    // ch03_printValue(NULL);  // 有歧义！NULL 在部分编译器里是整数 0，可能报错
    cout << "（printValue(NULL) 存在重载歧义，已注释）" << endl;
    ch03_printValue(nullptr);  // 明确调用指针版本

    cout << "\n关键区别: nullptr 类型是 std::nullptr_t，类型安全、重载明确；"
            "NULL 通常是 int/long，可能被当成整数 0 使用。" << endl;
}

// ===========================================================================
// 3.9.1 自动类型推导（auto 与 decltype）
// ===========================================================================
static void case_3_9_1() {
    using namespace std;
    cout << "\n===== 3.9.1 自动类型推导 =====\n";

    // C++03 写法（文档示例）：
    // std::map<std::string, std::vector<int>>::const_iterator it = m.begin();
    // C++11 起可以写：
    map<string, vector<int>> m = {{"alice", {90, 85}}, {"bob", {70, 60}}};
    auto it = m.begin();                  // 类型推导

    auto expensive_call = [&m]() -> const vector<int>& {
        return m.begin()->second;
    };
    const auto& ref = expensive_call();   // 必须保留 const/&

    int x = 1, y = 2;
    decltype(x + y) z = x + y;            // 取表达式类型

    cout << "auto it = m.begin(): 第一个键 = " << it->first << endl;
    cout << "const auto& ref: 首元素 = " << ref[0] << endl;
    cout << "decltype(x + y) z = x + y = " << z << endl;

    // 注意三处坑：
    cout << "\n三个坑：\n";
    cout << "1. auto 默认丢掉引用和 const，需要时显式写 const auto& / auto&&" << endl;
    // auto lst = {1, 2, 3}; // 坑2：推导成 std::initializer_list<int>，不是 vector
    cout << "2. auto x = {1,2,3}; 推导成 initializer_list<int>（演示代码已注释）" << endl;
    cout << "3. 函数返回值用 auto 时，多个 return 的类型必须一致，否则编译失败" << endl;
}

// ===========================================================================
// 3.9.2 现代裸字节类型 std::byte（C++17）
// ===========================================================================
static void case_3_9_2() {
    using namespace std;
    cout << "\n===== 3.9.2 现代裸字节类型 std::byte =====\n";

    std::byte buf[1024];                  // 明确：这是字节缓冲区，不是字符串
    buf[0] = std::byte{0xAB};
    int v = std::to_integer<int>(buf[0]);
    cout << "buf[0] = 0xAB, to_integer<int> = " << hex << v << dec
         << "（十进制 " << std::to_integer<int>(buf[0]) << "）" << endl;

    // std::byte 只支持位运算、比较、to_integer<T>，不支持算术运算——
    // 从类型层面阻止"把字节当数字加减"的常见错误。
    // buf[0] + buf[1];   // 编译错误！std::byte 没有operator+（已注释）
    cout << "（buf[0] + buf[1] 无法编译：std::byte 故意不支持算术运算，已注释）" << endl;
    cout << "处理网络协议、二进制文件、内存拷贝时一律用 std::byte。" << endl;
}

// ===========================================================================
// 3.9.3 现代可选值类型 std::optional（C++17）—— 条件装填
// ===========================================================================
static void case_3_9_3() {
    using namespace std;
    cout << "\n===== 3.9.3 现代可选值类型 std::optional =====\n";

    // ---- 最小版本：「值是 0」≠「没发生过」 ----
    int retry_count = 0;  // 本次操作重试了几次

    // 核心：0 = 没重试过 -> 不装（键整个省略），而不是装 0
    optional<int> field =
        retry_count > 0 ? optional<int>{retry_count} : nullopt;

    // 消费方视角：有没有这个键，含义完全不同
    if (field) cout << "发生过重试, 次数=" << *field << "\n";
    else       cout << "键不存在 => 没重试过\n";

    // ---- 真实场景：客户端上报打点事件的条件装填 ----
    // 事件字段设计原则：
    //   nullopt -> 上报时【整个键不出现】（语义：不适用 / 没发生过）
    //   有值    -> 上报时【键存在且带值】
    //   绝不用 0 冒充「没发生」，否则后台无法区分两种情况
    struct Event {
        string                 name;
        optional<int>          retry_count;      // 重试过才有
        optional<int32_t>      server_code;      // 有错误码才有
    };

    auto make_event = [](string name, int32_t server_code, int retry_count) -> Event {
        Event e{std::move(name)};
        // server_code == 0 -> nullopt（不装，后台按缺键分诊）
        e.server_code = server_code != 0 ? optional<int32_t>{server_code}
                                         : nullopt;
        // retry_count == 0 -> nullopt（未重试不装，重试率才能算对）
        e.retry_count = retry_count > 0 ? optional<int>{retry_count}
                                        : nullopt;
        return e;
    };

    Event e1 = make_event("page_view", 0, 0);      // 成功且未重试
    Event e2 = make_event("login", 500, 2);        // 有错误码且重试过

    auto show = [](const Event& e) {
        cout << "事件 " << e.name << ": ";
        if (e.server_code) cout << "server_code=" << *e.server_code << " ";
        else               cout << "server_code=<缺键> ";
        if (e.retry_count) cout << "retry_count=" << *e.retry_count;
        else               cout << "retry_count=<缺键>";
        cout << "\n";
    };
    show(e1);
    show(e2);

    cout << "\n为什么必须这样设计？统计重试率 = 带 retry_count 键的事件数 / 事件总数，\n"
            "若「未重试」也上报 0，后台就无法区分「没重试」和「字段采集失败」。\n"
            "一句话：optional 让「字段缺席」本身携带语义。" << endl;
}

// ===========================================================================
// 3.9.4 类型安全联合体 std::variant（C++17）
// ===========================================================================
static void case_3_9_4() {
    using namespace std;
    cout << "\n===== 3.9.4 类型安全联合体 std::variant =====\n";

    variant<int, double, string> v;
    v = 3.14;
    cout << "当前持有: ";
    // 访问方式 1：std::visit + lambda
    visit([](auto&& arg) { cout << arg; }, v);
    cout << "（visit + lambda）" << endl;

    v = string{"hello"};
    // 访问方式 2：std::get_if（不抛异常）
    if (auto* p = get_if<string>(&v)) {
        cout << "get_if<string> 命中: " << *p << endl;
    } else {
        cout << "get_if<string> 未命中" << endl;
    }

    v = 42;
    cout << "再赋值为 int，get_if<double> ";
    if (get_if<double>(&v) == nullptr) cout << "安全返回 nullptr（不抛异常）" << endl;

    cout << "variant 替代传统 union + enum tag 的「手写代数数据类型」组合。" << endl;
}

// ===========================================================================
// 3.9.5 任意类型容器 std::any（C++17）
// ===========================================================================
static void case_3_9_5() {
    using namespace std;
    cout << "\n===== 3.9.5 任意类型容器 std::any =====\n";

    any a = 42;
    cout << "any 里装 int: " << any_cast<int>(a) << endl;
    a = string{"hello"};
    cout << "any 里装 string: " << any_cast<string>(a) << endl;

    // 取错类型会抛 bad_any_cast —— 必须 catch
    try {
        any_cast<int>(a);  // 装的是 string，取 int 会抛异常
    } catch (const bad_any_cast& e) {
        cout << "any_cast<int> 取错类型，捕获 bad_any_cast: " << e.what() << endl;
    }

    cout << "any 用于跨 API 边界传未知类型（如插件系统）；日常业务优先用 variant，"
            "因为 any 失去了静态类型检查。" << endl;
}

// ===========================================================================
// 3.9.6 零拷贝字符串视图 std::string_view（C++17）
// ===========================================================================
static void case_3_9_6() {
    using namespace std;
    cout << "\n===== 3.9.6 零拷贝字符串视图 std::string_view =====\n";

    // 文档中的 log 函数这里改为案例内部 lambda，并改名 log_msg 避免 std::log 重名
    auto log_msg = [](string_view sv) {
        cout << "[log] 长度=" << sv.size() << " 内容=" << sv << "\n"; // 不拷贝、不分配
    };
    log_msg("literal");               // OK
    log_msg(string{"hello"});         // OK
    char arr[] = "char_array";
    log_msg(arr);                     // OK

    cout << "形参传「只读字符串」时，统一用 string_view 替代 const string&——\n"
            "既省一次构造，又能兼容 C 字符串字面量。" << endl;

    // 生命周期警告：string_view 不持有数据，不要让它指向已销毁的临时 string
    // string_view bad = string{"temporary"};  // 危险！临时 string 立即销毁，bad 悬空
    cout << "（让 string_view 指向临时 string 会悬空，示例已注释）" << endl;
}

// ===========================================================================
// 3.9.7 固定宽度整数 <cstdint>
// ===========================================================================
static void case_3_9_7() {
    using namespace std;
    cout << "\n===== 3.9.7 固定宽度整数 =====\n";

    int32_t  count = 42;      // 任何平台都恰好 32 位
    uint64_t size = 1'000'000; // 任何平台都恰好 64 位
    int_fast16_t  i = 7;      // 至少 16 位，本平台最快的整数

    cout << "sizeof(int32_t)     = " << sizeof(count) << " 字节" << endl;
    cout << "sizeof(uint64_t)    = " << sizeof(size) << " 字节" << endl;
    cout << "sizeof(int_fast16_t)= " << sizeof(i) << " 字节（至少16位，取本平台最快实现）" << endl;

    cout << "写文件格式、网络协议、跨平台代码时，禁止用 int/long，\n"
            "统一使用 int32_t/int64_t 等，避免 Windows/Linux/嵌入式位宽不一致的诡异 bug。" << endl;
}

// ===========================================================================
// 3.10 新手陷阱 Top 5（文档为表格形式，这里把 5 个陷阱做成可运行的对照演示）
// ===========================================================================
static void case_3_10() {
    using namespace std;
    cout << "\n===== 3.10 新手陷阱 Top 5 =====\n";

    // 陷阱1：隐式窄化
    cout << "--- 陷阱1 隐式窄化 ---" << endl;
    // -Wliteral-conversion 正是该陷阱的信号，局部关闭以保留文档原代码：
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wliteral-conversion"
    int i = 3.14;       // 默默截断，i = 3
#pragma clang diagnostic pop
    // int j{3.14};     // C++11 起用花括号初始化会编译报错（取消注释无法编译，故注释）
    cout << "int i = 3.14 -> " << i << "；int j{3.14} 会直接编译报错（已注释）" << endl;

    // 陷阱2：有符号 / 无符号比较（详见 3.2.4 案例）
    cout << "--- 陷阱2 有符号/无符号比较 ---" << endl;
    int n = -1;
    vector<int> vec{1, 2, 3};
    cout << "n = " << n << ", vec.size() = " << vec.size() << endl;
    cout << "if (n < vec.size()) 会触发 -Wsign-compare 警告；"
            "n 应改用 size_t 或用 std::ssize" << endl;

    // 陷阱3：char 当数字用（符号性平台相关）
    cout << "--- 陷阱3 char 当数字用 ---" << endl;
    char c = static_cast<char>(200);
    cout << "(int)char(200) = " << (int)c
         << "，(int)(unsigned char)200 = " << (int)(unsigned char)200
         << "；需要明确符号性时用 int8_t / uint8_t" << endl;

    // 陷阱4：float 比较相等
    cout << "--- 陷阱4 float 比较相等 ---" << endl;
    float fa = 0.1f + 0.2f;
    cout << "(0.1f+0.2f) == 0.3f ? " << (fa == 0.3f ? "是" : "否")
         << "；应使用 std::abs(a-b) < eps" << endl;

    // 陷阱5：auto 丢掉引用
    cout << "--- 陷阱5 auto 丢掉引用 ---" << endl;
    auto x = vec[0];    // 触发拷贝
    auto& r = vec[0];   // 引用
    x = 99;
    cout << "auto  x = vec[0]; x=99 后 vec[0] = " << vec[0]
         << "（未变，因为拷贝），x 本身 = " << x << endl;
    r = 88;
    cout << "auto& r = vec[0]; r=88 后 vec[0] = " << vec[0] << "（变了，因为是引用）" << endl;
    vec[0] = 1;  // 恢复原值，避免影响对 vec 的后续理解
}

// ===========================================================================
// 菜单骨架
// ===========================================================================
struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"3.1.3",   "空类型(void)的三种用途",                 case_3_1_3},
    {"3.1.4",   "综合案例：数据类型信息查询工具",          case_3_1_4},
    {"3.2.3",   "固定宽度整数类型示例",                    case_3_2_3},
    {"3.2.4",   "综合案例：整数边界与溢出实验",            case_3_2_4},
    {"3.3.1",   "字符类型示例（char与ASCII）",             case_3_3_1},
    {"3.3.5",   "综合案例：字符处理工具集",                case_3_3_5},
    {"3.4.5",   "浮点数特殊值（INFINITY与NaN）",           case_3_4_5},
    {"3.4.6",   "综合案例：浮点数精度陷阱与正确比较",       case_3_4_6},
    {"3.5.1",   "布尔类型使用",                            case_3_5_1},
    {"3.5.3",   "综合案例：布尔类型应用",                  case_3_5_3},
    {"3.6.1",   "变量的定义",                              case_3_6_1},
    {"3.6.2",   "常量（宏常量与const）",                   case_3_6_2},
    {"3.6.3",   "综合案例：变量和常量与配置管理",          case_3_6_3},
    {"3.7.1",   "隐式类型转换",                            case_3_7_1},
    {"3.7.2.1", "static_cast",                             case_3_7_2_1},
    {"3.7.2.2", "dynamic_cast",                            case_3_7_2_2},
    {"3.7.2.3", "const_cast",                              case_3_7_2_3},
    {"3.7.2.4", "reinterpret_cast",                        case_3_7_2_4},
    {"3.7.5",   "综合案例：类型转换的实际应用与陷阱",       case_3_7_5},
    {"3.8.1",   "练习题：类型转换案例",                    case_3_8_1},
    {"3.8.2",   "练习题：键盘数据输入（模拟cin）",         case_3_8_2},
    {"3.8.3",   "nullptr和NULL",                           case_3_8_3},
    {"3.9.1",   "自动类型推导 auto/decltype",              case_3_9_1},
    {"3.9.2",   "现代裸字节类型 std::byte",                case_3_9_2},
    {"3.9.3",   "现代可选值类型 std::optional",            case_3_9_3},
    {"3.9.4",   "类型安全联合体 std::variant",             case_3_9_4},
    {"3.9.5",   "任意类型容器 std::any",                   case_3_9_5},
    {"3.9.6",   "零拷贝字符串视图 std::string_view",       case_3_9_6},
    {"3.9.7",   "固定宽度整数 <cstdint>",                  case_3_9_7},
    {"3.10",    "新手陷阱 Top 5 演示",                     case_3_10},
};

static const int kCaseCount = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

static void printMenu() {
    std::cout << "\n===== 第 3 章 数据类型 · 案例菜单 =====\n";
    for (int i = 0; i < kCaseCount; ++i) {
        std::cout << "  [" << (i + 1) << "] " << kCases[i].id
                  << "  " << kCases[i].title << "\n";
    }
    std::cout << "请输入案例编号(如 3.2)、序号、a(全部运行)、q(退出): ";
    std::cout.flush();
}

// 按 id 或序号查找案例；找不到返回 nullptr
static const CaseItem* findCase(const std::string& key) {
    // 1) 精确匹配 id 或序号
    for (int i = 0; i < kCaseCount; ++i) {
        if (key == kCases[i].id || key == std::to_string(i + 1)) {
            return &kCases[i];
        }
    }
    // 2) 前缀匹配 id（如输入 3.7 命中第一个以 3.7 开头的案例）
    for (int i = 0; i < kCaseCount; ++i) {
        std::string id = kCases[i].id;
        if (id.rfind(key, 0) == 0) {
            return &kCases[i];
        }
    }
    return nullptr;
}

int main(int argc, char** argv) {
    // 1) 有命令行参数：与 kCases[].id 做前缀匹配，命中即运行该案例
    if (argc > 1) {
        std::string arg = argv[1];
        const CaseItem* c = findCase(arg);
        if (c) {
            c->fn();
            return 0;
        }
        std::cout << "未找到案例: \"" << arg << "\"\n";
        printMenu();
        return 0;
    }

    // 2) 无参数：交互菜单
    printMenu();
    std::string line;
    while (std::cout.flush(), std::getline(std::cin, line)) {
        if (line == "q") break;
        if (line == "a") {
            for (int i = 0; i < kCaseCount; ++i) {
                std::cout << "\n---------- 案例 " << kCases[i].id
                          << " " << kCases[i].title << " ----------\n";
                kCases[i].fn();
            }
            std::cout << "\n全部案例运行完毕。";
            printMenu();
            continue;
        }
        const CaseItem* c = line.empty() ? nullptr : findCase(line);
        if (c) {
            c->fn();
        } else {
            std::cout << "无效输入: \"" << line << "\"\n";
        }
        printMenu();
    }
    std::cout << "\n再见！\n";
    return 0;
}
