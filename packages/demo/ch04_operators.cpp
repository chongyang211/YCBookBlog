// ============================================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/04.运算符.md
// 章节标题: 第 4 章 C++ 运算符
// 编译命令: clang++ -std=c++20 -Wall ch04_operators.cpp -o ch04
// 用法说明:
//   ./ch04        进交互菜单，按提示输入案例编号 / 序号 / a(全部) / q(退出)
//   ./ch04 4.2    直接跑指定案例（支持前缀匹配，如 4.8 会命中 4.8.3）
// 说明: 文档中每个带代码的案例对应一个 case_N_N_N() 函数（编号与文档小节一致）；
//       文档末尾「卷一增补」小节编号与正文 4.7 重复，其案例以 id "4.7s" 呈现；
//       教学中"故意写错"的危险代码一律注释掉，并在运行时说明其后果。
// ============================================================================

#include <algorithm>
#include <cmath>
#include <compare>
#include <cctype>
#include <iostream>
#include <limits>
#include <string>
#include <tuple>

// ---------------------------------------------------------------------------
// 4.1.4 案例专用：自定义向量类（文档中的 Vector2D，加 ch04_ 前缀放文件作用域，
// 因为局部类不能定义 friend 函数）
// ---------------------------------------------------------------------------
struct ch04_Vector2D {
    double x, y;

    // 重载 + 运算符（本质是operator+函数）
    ch04_Vector2D operator+(const ch04_Vector2D& other) const {
        return {x + other.x, y + other.y};
    }

    // 重载 == 运算符
    bool operator==(const ch04_Vector2D& other) const {
        return (x == other.x && y == other.y);
    }

    // 重载 << 用于输出
    friend std::ostream& operator<<(std::ostream& os, const ch04_Vector2D& v) {
        os << "(" << v.x << ", " << v.y << ")";
        return os;
    }
};

// ===========================================================================
// 4.1.4 综合案例：运算符重载初体验
// ===========================================================================
static void case_4_1_4() {
    using namespace std;
    cout << "\n===== 4.1.4 综合案例：运算符重载初体验 =====\n";

    // 自定义向量类，演示运算符本质
    //（文档中类名为 Vector2D；因局部类不能定义 friend operator<<，
    //  这里使用文件作用域的同结构类 ch04_Vector2D，成员与文档完全一致）
    using Vector2D = ch04_Vector2D;

    // 1. 内置类型的运算符（编译器内置实现）
    int a = 10, b = 3;
    cout << "内置类型: " << a << " + " << b << " = " << (a + b) << endl;

    // 2. 自定义类型使用重载运算符
    Vector2D v1 = {1.0, 2.0};
    Vector2D v2 = {3.0, 4.0};
    Vector2D v3 = v1 + v2;  // 调用operator+
    cout << "向量加法: " << v1 << " + " << v2 << " = " << v3 << endl;
    cout << "v1 == v2? " << (v1 == v2 ? "是" : "否") << endl;
}

// ===========================================================================
// 4.2.1 加减乘除
// ===========================================================================
static void case_4_2_1() {
    using namespace std;
    cout << "\n===== 4.2.1 加减乘除 =====\n";

    int a1 = 10;
    int b1 = 3;
    cout << a1 + b1 << endl;
    cout << a1 - b1 << endl;
    cout << a1 * b1 << endl;
    cout << a1 / b1 << endl;  // 两个整数相除结果依然是整数

    int a2 = 10;
    int b2 = 20;
    cout << a2 / b2 << endl;

    int a3 = 10;
    int b3 = 0;
    // cout << a3 / b3 << endl; // 报错，除数不可以为0（整数除零是未定义行为，会崩溃）
    cout << "（cout << a3 / b3 已注释：除数 b3 = " << b3
         << "，整数除零会崩溃；a3 = " << a3 << "）" << endl;

    // 两个小数可以相除
    double d1 = 0.5;
    double d2 = 0.25;
    cout << d1 / d2 << endl;
}

// ===========================================================================
// 4.2.2 取模
// ===========================================================================
static void case_4_2_2() {
    using namespace std;
    cout << "\n===== 4.2.2 取模 =====\n";

    int a1 = 10;
    int b1 = 3;
    cout << a1 % b1 << endl;

    int a2 = 10;
    int b2 = 20;
    cout << a2 % b2 << endl;

    int a3 = 10;
    int b3 = 0;
    // cout << a3 % b3 << endl; // 取模运算时，除数也不能为0（整数模零是未定义行为，会崩溃）
    cout << "（cout << a3 % b3 已注释：文档原代码未注释此行，除数 b3 = " << b3
         << " 会崩溃，故安全化处理；a3 = " << a3 << "）" << endl;

    // 两个小数不可以取模
    double d1 = 3.14;
    double d2 = 1.1;
    // cout << d1 % d2 << endl;  // 编译错误：% 只能用于整数
    cout << "（cout << d1 % d2 已注释：浮点数 " << d1 << " 与 " << d2
         << " 取模无法编译）" << endl;
}

// ===========================================================================
// 4.2.3 递增
// ===========================================================================
static void case_4_2_3() {
    using namespace std;
    cout << "\n===== 4.2.3 递增 =====\n";

    // 后置递增
    int a = 10;
    a++; // 等价于a = a + 1
    cout << a << endl; // 11

    // 前置递增
    int b = 10;
    ++b;
    cout << b << endl; // 11

    // 区别
    // 前置递增先对变量进行++，再计算表达式
    int a2 = 10;
    int b2 = ++a2 * 10;
    cout << "b2 = " << b2 << "（先++再乘）" << endl;

    // 后置递增先计算表达式，后对变量进行++
    int a3 = 10;
    int b3 = a3++ * 10;
    cout << "b3 = " << b3 << "（先乘再++）, a3 = " << a3 << endl;
}

// ===========================================================================
// 4.2.5 综合案例：简单计算器与算术运算陷阱
// ===========================================================================
static void case_4_2_5() {
    using namespace std;
    cout << "\n===== 4.2.5 综合案例：简单计算器与算术运算陷阱 =====\n";

    // 1. 整数除法 vs 浮点除法
    cout << "=== 除法陷阱 ===" << endl;
    int a = 7, b = 2;
    cout << "7 / 2 (整数) = " << a / b << endl;          // 3，截断小数
    cout << "7 / 2 (浮点) = " << 7.0 / 2 << endl;        // 3.5
    cout << "7 % 2 (取模) = " << a % b << endl;           // 1

    // 2. 前置++和后置++在复合表达式中的区别
    cout << "\n=== 递增陷阱 ===" << endl;
    int x = 5;
    // int y = x++ + ++x;  // 未定义行为！不要这样写（同一表达式中对 x 两次修改，无序列点）
    cout << "警告：x++ + ++x 是未定义行为，结果不可预测（该行已注释，打开可能得到任意值）" << endl;

    // 正确用法：分开写
    x = 5;
    ++x;           // x = 6
    int z = x + x; // z = 12
    cout << "分开写：x=" << x << ", z=" << z << endl;

    // 3. 溢出问题
    cout << "\n=== 整数溢出 ===" << endl;
    int maxInt = numeric_limits<int>::max();
    cout << "INT_MAX = " << maxInt << endl;
    // maxInt + 1 是未定义行为（有符号溢出），已注释
    cout << "（maxInt + 1 是有符号溢出，未定义行为，已注释）" << endl;
    // 安全的做法：先检查再运算
    if (maxInt > numeric_limits<int>::max() - 1) {
        cout << "加1会溢出，拒绝操作" << endl;
    }

    // 4. 负数取模
    cout << "\n=== 负数取模 ===" << endl;
    cout << " 7 %  3 = " << (7 % 3) << endl;    //  1
    cout << "-7 %  3 = " << (-7 % 3) << endl;   // -1
    cout << " 7 % -3 = " << (7 % -3) << endl;   //  1
    cout << "-7 % -3 = " << (-7 % -3) << endl;  // -1

    // 5. 完整计算器
    cout << "\n=== 简单计算器 ===" << endl;
    double num1 = 15, num2 = 4;
    cout << num1 << " + " << num2 << " = " << (num1 + num2) << endl;
    cout << num1 << " - " << num2 << " = " << (num1 - num2) << endl;
    cout << num1 << " * " << num2 << " = " << (num1 * num2) << endl;
    cout << num1 << " / " << num2 << " = " << (num1 / num2) << endl;
}

// ===========================================================================
// 4.3.1 赋值案例
// ===========================================================================
static void case_4_3_1() {
    using namespace std;
    cout << "\n===== 4.3.1 赋值案例 =====\n";

    // =
    int a = 10;
    a = 100;
    cout << "a = " << a << endl;

    // +=
    a = 10;
    a += 2; // a = a + 2;
    cout << "a = " << a << endl;

    // -=
    a = 10;
    a -= 2; // a = a - 2
    cout << "a = " << a << endl;

    // *=
    a = 10;
    a *= 2; // a = a * 2
    cout << "a = " << a << endl;

    // /=
    a = 10;
    a /= 2;  // a = a / 2;
    cout << "a = " << a << endl;

    // %=
    a = 10;
    a %= 2;  // a = a % 2;
    cout << "a = " << a << endl;
}

// ===========================================================================
// 4.3.3 综合案例：赋值运算符的链式调用与自赋值
// ===========================================================================
static void case_4_3_3() {
    using namespace std;
    cout << "\n===== 4.3.3 综合案例：链式赋值与复合赋值 =====\n";

    // 1. 链式赋值
    cout << "=== 链式赋值 ===" << endl;
    int a, b, c;
    a = b = c = 10;  // 从右到左赋值
    cout << "a=" << a << ", b=" << b << ", c=" << c << endl;

    // 2. 复合赋值简化代码
    cout << "\n=== 复合赋值运算 ===" << endl;
    int score = 100;
    score += 10;   // 加分
    cout << "加分后: " << score << endl;
    score -= 5;    // 扣分
    cout << "扣分后: " << score << endl;
    score *= 2;    // 翻倍
    cout << "翻倍后: " << score << endl;
    score /= 3;    // 除以3
    cout << "除3后: " << score << endl;
    score %= 7;    // 取模
    cout << "模7后: " << score << endl;

    // 3. 赋值与初始化的区别
    cout << "\n=== 赋值 vs 初始化 ===" << endl;
    int x = 42;    // 初始化（构造时赋值）
    int y;
    y = 42;        // 赋值（先默认构造，再赋值）
    cout << "效果相同但过程不同: x=" << x << ", y=" << y << endl;

    // 4. 位运算赋值
    cout << "\n=== 位运算赋值 ===" << endl;
    int flags = 0b1010;   // 二进制 1010
    flags |= 0b0101;      // 设置位: 1111
    cout << "设置位后: " << flags << endl;  // 15
    flags &= 0b1100;      // 清除位: 1100
    cout << "清除位后: " << flags << endl;  // 12
    flags ^= 0b1111;      // 翻转位: 0011
    cout << "翻转位后: " << flags << endl;  // 3
}

// ===========================================================================
// 4.4.1 比较案例
// ===========================================================================
static void case_4_4_1() {
    using namespace std;
    cout << "\n===== 4.4.1 比较案例 =====\n";

    int a = 10;
    int b = 20;
    cout << (a == b) << endl; // 0
    cout << (a != b) << endl; // 1
    cout << (a > b) << endl;  // 0
    cout << (a < b) << endl;  // 1
    cout << (a >= b) << endl; // 0
    cout << (a <= b) << endl; // 1
    cout << "（注意：比较结果\"真\"用 1 表示，\"假\"用 0 表示）" << endl;
}

// ===========================================================================
// 4.4.3 综合案例：比较运算符的常见陷阱
// ===========================================================================
static void case_4_4_3() {
    using namespace std;
    cout << "\n===== 4.4.3 综合案例：比较运算符常见陷阱 =====\n";

    // 1. 基本比较
    cout << "=== 基本比较 ===" << endl;
    int age = 18;
    cout << "age >= 18: " << (age >= 18) << endl;  // 1 (true)
    cout << "age == 18: " << (age == 18) << endl;   // 1 (true)

    // 2. 常见错误：= 和 == 混淆
    cout << "\n=== 赋值与比较混淆 ===" << endl;
    int x = 5;
    // if (x = 0)   // 危险！这是赋值，不是比较，x变为0，条件为false
    if (x == 0) {
        cout << "x等于0" << endl;
    } else {
        cout << "x不等于0，x=" << x << endl;
    }
    // 防御性写法：把常量放左边
    if (0 == x) { cout << "0 == x 命中（Yoda写法）" << endl; }
    else { cout << "0 == x 未命中" << endl; }  // 如果误写成 0 = x 会编译报错

    // 3. 浮点数比较问题
    cout << "\n=== 浮点数比较 ===" << endl;
    double a = 0.1 + 0.2;
    double b = 0.3;
    cout << "0.1+0.2 == 0.3? " << (a == b) << endl;  // 0 (false)!
    // 正确做法
    cout << "近似相等? " << (fabs(a - b) < 1e-9) << endl;  // 1 (true)

    // 4. 字符串比较
    cout << "\n=== 字符串比较 ===" << endl;
    string s1 = "apple", s2 = "banana";
    cout << "apple < banana? " << (s1 < s2) << endl;   // 按字典序比较
    cout << "apple == apple? " << (s1 == "apple") << endl;

    // 5. 指针比较
    cout << "\n=== 指针比较 ===" << endl;
    int val = 42;
    int* p1 = &val;
    int* p2 = &val;
    int* p3 = nullptr;
    cout << "p1 == p2? " << (p1 == p2) << endl;   // 比较地址
    cout << "p3 == nullptr? " << (p3 == nullptr) << endl;
}

// ===========================================================================
// 4.5.1 逻辑非
// ===========================================================================
static void case_4_5_1() {
    using namespace std;
    cout << "\n===== 4.5.1 逻辑非 =====\n";

    int a = 10;
    cout << !a << endl;  // 0
    cout << !!a << endl; // 1
    cout << "（总结：真变假，假变真）" << endl;
}

// ===========================================================================
// 4.5.2 逻辑与
// ===========================================================================
static void case_4_5_2() {
    using namespace std;
    cout << "\n===== 4.5.2 逻辑与 =====\n";

    int a = 10;
    int b = 10;
    cout << (a && b) << endl;// 1
    a = 10;
    b = 0;
    cout << (a && b) << endl;// 0
    a = 0;
    b = 0;
    cout << (a && b) << endl;// 0
    cout << "（总结：同真为真，其余为假）" << endl;
}

// ===========================================================================
// 4.5.3 逻辑或
// ===========================================================================
static void case_4_5_3() {
    using namespace std;
    cout << "\n===== 4.5.3 逻辑或 =====\n";

    int a = 10;
    int b = 10;
    cout << (a || b) << endl;// 1
    a = 10;
    b = 0;
    cout << (a || b) << endl;// 1
    a = 0;
    b = 0;
    cout << (a || b) << endl;// 0
    cout << "（总结：同假为假，其余为真）" << endl;
}

// ===========================================================================
// 4.5.4 综合案例：逻辑运算符与短路求值
// ===========================================================================
static void case_4_5_4() {
    using namespace std;
    cout << "\n===== 4.5.4 综合案例：逻辑运算符与短路求值 =====\n";

    // 文档中的两个辅助函数这里改为案例函数内部 lambda，保持自包含
    auto checkAge = [](int age) -> bool {
        cout << "  [检查年龄: " << age << "]" << endl;
        return age >= 18;
    };
    auto checkScore = [](int score) -> bool {
        cout << "  [检查分数: " << score << "]" << endl;
        return score >= 60;
    };

    // 1. 短路求值演示
    cout << "=== 短路求值(&&) ===" << endl;
    cout << "条件：年龄>=18 且 分数>=60" << endl;
    // 第一个条件为false时，第二个不会执行
    bool result1 = checkAge(16) && checkScore(80);
    cout << "结果: " << result1 << " (注意checkScore没被调用)" << endl;

    cout << "\n=== 短路求值(||) ===" << endl;
    cout << "条件：年龄>=18 或 分数>=60" << endl;
    // 第一个条件为true时，第二个不会执行
    bool result2 = checkAge(20) || checkScore(30);
    cout << "结果: " << result2 << " (注意checkScore没被调用)" << endl;

    // 2. 短路求值的实际应用：安全检查
    cout << "\n=== 安全检查 ===" << endl;
    int* ptr = nullptr;
    // 短路求值保护：先检查指针非空，再解引用
    if (ptr != nullptr && *ptr > 0) {
        cout << "值: " << *ptr << endl;
    } else {
        cout << "指针为空，安全跳过解引用" << endl;
    }

    // 3. 复合逻辑条件
    cout << "\n=== 复合条件判断 ===" << endl;
    int age = 25;
    bool hasLicense = true;
    bool isInsured = false;
    // 能否开车：年满18 且 (有驾照 且 有保险)
    bool canDrive = (age >= 18) && hasLicense && isInsured;
    cout << "能否开车: " << (canDrive ? "能" : "不能") << endl;
    // 使用逻辑非取反
    cout << "缺少保险: " << (!isInsured ? "是" : "否") << endl;
}

// ===========================================================================
// 4.6 位运算符示例（文档 4.6 节开头的示例代码，无子编号）
// ===========================================================================
static void case_4_6() {
    using namespace std;
    cout << "\n===== 4.6 位运算符示例 =====\n";

    int m = 5, n = 3; // 5: 0101, 3: 0011
    cout << "m & n: " << (m & n) << endl; // 1 (0001)
    cout << "m | n: " << (m | n) << endl; // 7 (0111)
    cout << "m ^ n: " << (m ^ n) << endl; // 6 (0110)
    cout << "~m: " << ~m << endl;         // -6 (补码表示)
    cout << "m << 1: " << (m << 1) << endl; // 10 (1010)
    cout << "m >> 1: " << (m >> 1) << endl; // 2 (0010)
}

// ===========================================================================
// 4.6.1 综合案例：位运算在权限管理中的应用
// ===========================================================================
static void case_4_6_1() {
    using namespace std;
    cout << "\n===== 4.6.1 综合案例：位运算与权限管理 =====\n";

    // 文档中的常量与 showPermissions 函数这里改为案例内部 lambda / 常量，保持自包含
    constexpr int PERM_READ    = 0b0001;  // 1: 读权限
    constexpr int PERM_WRITE   = 0b0010;  // 2: 写权限
    constexpr int PERM_EXECUTE = 0b0100;  // 4: 执行权限
    constexpr int PERM_ADMIN   = 0b1000;  // 8: 管理员权限

    auto showPermissions = [&](int perms) {
        cout << "权限: ";
        if (perms & PERM_READ)    cout << "读 ";
        if (perms & PERM_WRITE)   cout << "写 ";
        if (perms & PERM_EXECUTE) cout << "执行 ";
        if (perms & PERM_ADMIN)   cout << "管理员 ";
        cout << "(二进制: ";
        for (int i = 3; i >= 0; --i)
            cout << ((perms >> i) & 1);
        cout << ")" << endl;
    };

    // 1. 设置权限（按位或 |）
    cout << "=== 设置权限 ===" << endl;
    int userPerms = 0;
    userPerms |= PERM_READ;                      // 添加读权限
    userPerms |= PERM_WRITE;                     // 添加写权限
    showPermissions(userPerms);

    // 2. 检查权限（按位与 &）
    cout << "\n=== 检查权限 ===" << endl;
    cout << "有读权限? " << ((userPerms & PERM_READ) ? "是" : "否") << endl;
    cout << "有执行权限? " << ((userPerms & PERM_EXECUTE) ? "是" : "否") << endl;

    // 3. 移除权限（按位与取反 &~）
    cout << "\n=== 移除权限 ===" << endl;
    userPerms &= ~PERM_WRITE;  // 移除写权限
    showPermissions(userPerms);

    // 4. 切换权限（按位异或 ^）
    cout << "\n=== 切换权限 ===" << endl;
    userPerms ^= PERM_EXECUTE;  // 切换执行权限（无则加，有则去）
    showPermissions(userPerms);
    userPerms ^= PERM_EXECUTE;  // 再次切换
    showPermissions(userPerms);

    // 5. 左移右移：快速乘除2
    cout << "\n=== 移位运算 ===" << endl;
    int val = 5;
    cout << val << " << 1 = " << (val << 1) << " (等于 " << val << "*2)" << endl;
    cout << val << " << 3 = " << (val << 3) << " (等于 " << val << "*8)" << endl;
    cout << 20 << " >> 2 = " << (20 >> 2) << " (等于 20/4)" << endl;
}

// ===========================================================================
// 4.7.3 综合案例：优先级导致的经典bug
//（4.7.2「优先级案例」在文档中只有标题没有代码，故无对应案例）
// ===========================================================================
static void case_4_7_3() {
    using namespace std;
    cout << "\n===== 4.7.3 综合案例：优先级导致的经典bug =====\n";

    // 1. 位运算与比较运算的优先级陷阱
    cout << "=== 优先级陷阱1: & 与 == ===" << endl;
    int x = 5, y = 3;
    // 错误：== 优先级高于 &，x & y == 1 实际是 x & (y == 1)
    // 直接写 (x & y == 1) 会触发 -Wall 的 -Wparentheses 警告（这正说明写法有歧义），
    // 这里按实际求值顺序显式写出，结果与文档一致：
    cout << "x & y == 1 结果（实际是 x & (y == 1)）: " << (x & (y == 1)) << endl;  // 5 & 0 = 0
    // 正确：加括号
    cout << "(x & y) == 1 结果: " << ((x & y) == 1) << endl;  // (5 & 3) == 1 = 1

    // 2. 逻辑运算与赋值的优先级
    cout << "\n=== 优先级陷阱2: || 与 = ===" << endl;
    bool a = false, b = true;
    bool result;
    result = a || b;  // = 优先级最低，所以先算 a||b
    cout << "a || b = " << result << endl;

    // 3. 三目运算符的嵌套
    cout << "\n=== 优先级陷阱3: 三目运算符 ===" << endl;
    int score = 75;
    // 不推荐：嵌套三目运算符
    string grade = score >= 90 ? "优秀" : score >= 60 ? "及格" : "不及格";
    cout << "成绩: " << grade << endl;

    // 4. 最佳实践：用括号明确优先级
    cout << "\n=== 最佳实践 ===" << endl;
    int val = 10;
    // 不清晰的写法
    int r1 = 2 + 3 * 4;          // 14
    // 清晰的写法
    int r2 = 2 + (3 * 4);        // 14，意图明确
    int r3 = (2 + 3) * 4;        // 20，不同含义
    cout << "2 + 3 * 4 = " << r1 << endl;
    cout << "2 + (3 * 4) = " << r2 << "（与上一行等价，只是意图更明确）" << endl;
    cout << "(2 + 3) * 4 = " << r3 << endl;
    cout << "（两种加括号方式含义不同，val = " << val << " 未参与运算）" << endl;
}

// ===========================================================================
// 4.8.3 sizeof与数组
// ===========================================================================
static void case_4_8_3() {
    using namespace std;
    cout << "\n===== 4.8.3 sizeof与数组 =====\n";

    int arr[5] = {1, 2, 3, 4, 5};
    cout << "sizeof(arr): " << sizeof(arr) << " bytes" << endl; // 数组总大小
    cout << "sizeof(arr[0]): " << sizeof(arr[0]) << " bytes" << endl; // 单个元素大小
    cout << "Number of elements in arr: " << sizeof(arr) / sizeof(arr[0]) << endl; // 数组元素个数
    // 文档预期: 20 / 4 / 5
}

// ===========================================================================
// 4.8.4 sizeof与结构体
// ===========================================================================
static void case_4_8_4() {
    using namespace std;
    cout << "\n===== 4.8.4 sizeof与结构体 =====\n";

    struct Point {
        int x;
        int y;
    };

    struct PackedPoint {
        int x;
        int y;
    } __attribute__((packed)); // 取消内存对齐（仅在某些编译器中有效）

    cout << "sizeof(Point): " << sizeof(Point) << " bytes" << endl;
    cout << "sizeof(PackedPoint): " << sizeof(PackedPoint) << " bytes" << endl;
    // 文档预期都是 8；本例两个 int 本来就不需要填充，packed 的差异要在
    // 含 char 等小成员的结构体上才体现（见 4.8.9 案例）
}

// ===========================================================================
// 4.8.5 sizeof与类
// ===========================================================================
static void case_4_8_5() {
    using namespace std;
    cout << "\n===== 4.8.5 sizeof与类 =====\n";

    // 成员仅用于 sizeof 演示（不会被读写），局部关闭"未使用的私有字段"告警以保留文档原代码
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-private-field"
    class MyClass {
        int a;
        double b;
    };

    class MyClassWithVirtual {
        int a;
        double b;
        virtual void foo() {}
    };
#pragma clang diagnostic pop

    cout << "sizeof(MyClass): " << sizeof(MyClass) << " bytes" << endl;
    cout << "sizeof(MyClassWithVirtual): " << sizeof(MyClassWithVirtual) << " bytes" << endl;

    cout << "普通类: int(4) + 对齐填充(4) + double(8) = 16 字节" << endl;
    cout << "带虚函数的类: vptr(8) + int(4) + 填充(4) + double(8) = 24 字节" << endl;
    cout << "虚函数本身不占对象内存，但会添加一个虚函数表指针 vptr。" << endl;
}

// ===========================================================================
// 4.8.6 sizeof与指针
// ===========================================================================
static void case_4_8_6() {
    using namespace std;
    cout << "\n===== 4.8.6 sizeof与指针 =====\n";

    // 成员仅用于 sizeof 演示（不会被读写），局部关闭"未使用的私有字段"告警以保留文档原代码
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-private-field"
    class MyClass {
        int a;
        double b;
        char c[100];  // 大数组
    };
#pragma clang diagnostic pop

    // 1. 基本数据类型和指针
    int value = 42;
    int* ptr = &value;

    cout << "=== 基本类型 vs 指针 ===" << endl;
    cout << "sizeof(int): " << sizeof(int) << " bytes" << endl;
    cout << "sizeof(ptr): " << sizeof(ptr) << " bytes" << endl;
    cout << "sizeof(*ptr): " << sizeof(*ptr) << " bytes" << endl;

    // 2. 数组和指针
    int arr[100];
    int* arr_ptr = arr;

    cout << "\n=== 数组 vs 指针 ===" << endl;
    cout << "sizeof(arr): " << sizeof(arr) << " bytes" << endl;
    cout << "sizeof(arr_ptr): " << sizeof(arr_ptr) << " bytes" << endl;

    // 3. 类对象和指针
    MyClass obj;
    MyClass* obj_ptr = &obj;

    cout << "\n=== 类对象 vs 指针 ===" << endl;
    cout << "sizeof(MyClass): " << sizeof(MyClass) << " bytes" << endl;
    cout << "sizeof(obj): " << sizeof(obj) << " bytes" << endl;
    cout << "sizeof(obj_ptr): " << sizeof(obj_ptr) << " bytes" << endl;
    cout << "sizeof(*obj_ptr): " << sizeof(*obj_ptr) << " bytes" << endl;

    // 4. 不同类型的指针大小都相同
    double* double_ptr = nullptr;
    char* char_ptr = nullptr;
    void* void_ptr = nullptr;

    cout << "\n=== 不同类型指针的大小 ===" << endl;
    cout << "sizeof(int*): " << sizeof(int*) << " bytes" << endl;
    cout << "sizeof(double_ptr): " << sizeof(double_ptr) << " bytes" << endl;
    cout << "sizeof(char_ptr): " << sizeof(char_ptr) << " bytes" << endl;
    cout << "sizeof(void_ptr): " << sizeof(void_ptr) << " bytes" << endl;
    cout << "sizeof(MyClass*): " << sizeof(MyClass*) << " bytes" << endl;
    cout << "（int*/double*/char*/void* 大小都相同 = 指针本身的大小）" << endl;
}

// ===========================================================================
// 4.8.7 sizeof与字符串
// ===========================================================================
static void case_4_8_7() {
    using namespace std;
    cout << "\n===== 4.8.7 sizeof与字符串 =====\n";

    char str[] = "Hello";
    cout << "sizeof(str): " << sizeof(str) << " bytes" << endl; // 包括 '\0'
    cout << "strlen(str): " << strlen(str) << " characters" << endl; // 不包括 '\0'
}

// ===========================================================================
// 4.8.8 sizeof动态内存
// ===========================================================================
static void case_4_8_8() {
    using namespace std;
    cout << "\n===== 4.8.8 sizeof动态内存 =====\n";

    // sizeof 只能计算编译时已知的类型或变量的大小，无法算出动态分配内存的大小
    int* arr = new int[10];
    cout << "sizeof(arr): " << sizeof(arr) << " bytes" << endl; // 指针大小，不是数组大小
    cout << "（实际分配的是 10 个 int = " << 10 * sizeof(int) << " 字节，sizeof 只给出指针大小）" << endl;
    delete[] arr;
}

// ===========================================================================
// 4.8.9 综合案例：用sizeof分析内存布局
// ===========================================================================
static void case_4_8_9() {
    using namespace std;
    cout << "\n===== 4.8.9 综合案例：用sizeof分析内存布局 =====\n";

    // 结构体内存对齐示例（文档中为文件级定义，这里放进函数内保持自包含）
    struct A { char c; };             // 1字节
    struct B { char c; int i; };      // 8字节（有填充）
    struct C { int i; char c; };      // 8字节（有填充）
    struct D { char c; int i; char c2; };  // 12字节
    struct E { char c; char c2; int i; };  // 8字节（调整顺序减少填充）

    // 空类
    class Empty {};

    // 含虚函数的类
    class WithVirtual {
        virtual void f() {}
    };

    // 1. 基本类型大小
    cout << "=== 基本类型 ===" << endl;
    cout << "char: " << sizeof(char) << ", short: " << sizeof(short)
         << ", int: " << sizeof(int) << ", long: " << sizeof(long)
         << ", long long: " << sizeof(long long) << endl;
    cout << "float: " << sizeof(float) << ", double: " << sizeof(double) << endl;
    cout << "bool: " << sizeof(bool) << ", 指针: " << sizeof(void*) << endl;

    // 2. 结构体内存对齐
    cout << "\n=== 结构体对齐 ===" << endl;
    cout << "A{char}: " << sizeof(A) << endl;        // 1
    cout << "B{char,int}: " << sizeof(B) << endl;    // 8 (3字节填充)
    cout << "C{int,char}: " << sizeof(C) << endl;    // 8 (3字节填充)
    cout << "D{char,int,char}: " << sizeof(D) << endl; // 12
    cout << "E{char,char,int}: " << sizeof(E) << endl; // 8 (调整顺序更紧凑)

    // 3. 数组元素计数技巧
    cout << "\n=== 数组计数 ===" << endl;
    int arr[] = {10, 20, 30, 40, 50};
    constexpr int len = sizeof(arr) / sizeof(arr[0]);
    cout << "数组长度: " << len << endl;

    // 4. 空类和虚函数类
    cout << "\n=== 特殊类 ===" << endl;
    cout << "空类: " << sizeof(Empty) << " 字节" << endl;           // 1
    cout << "虚函数类: " << sizeof(WithVirtual) << " 字节" << endl; // 8 (vptr)

    // 5. sizeof不求值表达式
    cout << "\n=== sizeof不求值 ===" << endl;
    int x = 10;
    // sizeof 在编译期计算、不对表达式求值（x++ 不会执行）；
    // 编译器会对此给出 -Wunevaluated-expression 提示，这里局部关闭以保留文档原代码：
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunevaluated-expression"
    cout << "sizeof(x++): " << sizeof(x++) << endl;
#pragma clang diagnostic pop
    cout << "x仍为: " << x << " (++没有执行)" << endl;
}

// ===========================================================================
// 4.9.5 练习题：计算数据内存大小
// ===========================================================================
static void case_4_9_5() {
    using namespace std;
    cout << "\n===== 4.9.5 练习题：计算数据内存大小 =====\n";

    cout << "short 类型所占内存空间为： " << sizeof(short) << endl;
    cout << "int 类型所占内存空间为： " << sizeof(int) << endl;
    cout << "long 类型所占内存空间为： " << sizeof(long) << endl;
    cout << "long long 类型所占内存空间为： " << sizeof(long long) << endl;
    // 文档结论: short < int <= long <= long long
    cout << "（整型结论：short < int <= long <= long long）" << endl;
}

// ===========================================================================
// 4.7s 增补：C++20 三路比较运算符 <=>（飞船运算符）
//（文档末尾「卷一改造增补」的小节编号与正文 4.7 重复，为避免菜单 id 冲突，
//  这里统一以 "4.7s" 呈现，内容覆盖增补的 4.7.1~4.7.4）
// ===========================================================================
static void case_4_7_s() {
    using namespace std;
    cout << "\n===== 4.7s 增补：C++20 三路比较运算符 <=> =====\n";

    // ---- 4.7.1 痛点：C++17 之前要写 6 个比较函数 ----
    struct Point17 {
        int x, y;
    };
    // C++17 之前：要手写 6 个！
    auto eq17 = [](const Point17& a, const Point17& b) {
        return a.x == b.x && a.y == b.y;
    };
    auto ne17 = [&](const Point17& a, const Point17& b) { return !eq17(a, b); };
    auto lt17 = [](const Point17& a, const Point17& b) {
        return std::tie(a.x, a.y) < std::tie(b.x, b.y);
    };
    auto le17 = [&](const Point17& a, const Point17& b) { return !lt17(b, a); };
    auto gt17 = [&](const Point17& a, const Point17& b) { return lt17(b, a); };
    auto ge17 = [&](const Point17& a, const Point17& b) { return !lt17(a, b); };
    // operator!= / <= / > / >= 都要基于 == 和 < 拼出来，任何一处写错
    // 都会导致比较语义不一致（如 a<b && b<a 同时为真）
    cout << "--- C++17 之前：手写 6 个比较函数 ---" << endl;
    Point17 p17a{1, 2}, p17b{1, 3};
    cout << "a == b: " << eq17(p17a, p17b) << ", a != b: " << ne17(p17a, p17b)
         << ", a < b: " << lt17(p17a, p17b) << ", a <= b: " << le17(p17a, p17b)
         << ", a > b: " << gt17(p17a, p17b) << ", a >= b: " << ge17(p17a, p17b) << endl;

    // ---- 4.7.2 C++20 解法：一行 default 搞定 ----
    struct Point {
        int x, y;
        auto operator<=>(const Point&) const = default;   // 一行代替六行
    };

    Point a{1, 2}, b{1, 3};
    bool r1 = (a < b);           // OK
    bool r2 = (a == b);          // OK，编译器同时合成 ==
    bool r3 = (a <=> b) < 0;     // OK，飞船运算符直接返回比较结果
    cout << "Point a{1,2}, b{1,3}: a < b = " << r1
         << ", a == b = " << r2
         << ", (a <=> b) < 0 = " << r3 << endl;
    cout << "编译器按成员声明顺序逐字段比较（字典序），并自动合成六个比较运算符。" << endl;

    // ---- 4.7.3 三种比较类别 ----
    // std::strong_ordering：强序（整数、字符串）
    // std::weak_ordering  ：弱序（如忽略大小写比较）
    // std::partial_ordering：偏序（浮点数，NaN 不可比较）
    cout << "\n--- 三种比较类别 ---" << endl;
    double nanVal = std::nan("");
    auto r = 1.0 <=> nanVal;     // partial_ordering::unordered
    cout << "1.0 <=> NaN: unordered? " << (r == std::partial_ordering::unordered ? "是" : "否") << endl;

    // ---- 4.7.4 实战：自定义比较（忽略大小写） ----
    struct CaseInsensitive {
        std::string s;
        std::weak_ordering operator<=>(const CaseInsensitive& o) const {
            // 自定义比较：忽略大小写
            for (size_t i = 0; i < std::min(s.size(), o.s.size()); ++i) {
                auto ca = std::tolower(static_cast<unsigned char>(s[i]));
                auto cb = std::tolower(static_cast<unsigned char>(o.s[i]));
                if (ca != cb) return ca <=> cb;
            }
            return s.size() <=> o.s.size();
        }
        bool operator==(const CaseInsensitive&) const = default;
    };

    CaseInsensitive c1{"Hello"}, c2{"HELLO"}, c3{"Hell"};
    cout << "\n--- 自定义比较：忽略大小写 ---" << endl;
    cout << "Hello == HELLO? " << (c1 == c2 ? "是" : "否") << endl;
    cout << "Hello < HELLO? " << ((c1 <=> c2) < 0 ? "是" : "否") << endl;
    cout << "Hell < Hello? " << ((c3 <=> c1) < 0 ? "是" : "否") << endl;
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
    {"4.1.4",  "综合案例：运算符重载初体验",          case_4_1_4},
    {"4.2.1",  "加减乘除",                            case_4_2_1},
    {"4.2.2",  "取模",                                case_4_2_2},
    {"4.2.3",  "递增",                                case_4_2_3},
    {"4.2.5",  "综合案例：计算器与算术运算陷阱",       case_4_2_5},
    {"4.3.1",  "赋值案例",                            case_4_3_1},
    {"4.3.3",  "综合案例：链式赋值与复合赋值",         case_4_3_3},
    {"4.4.1",  "比较案例",                            case_4_4_1},
    {"4.4.3",  "综合案例：比较运算符常见陷阱",         case_4_4_3},
    {"4.5.1",  "逻辑非",                              case_4_5_1},
    {"4.5.2",  "逻辑与",                              case_4_5_2},
    {"4.5.3",  "逻辑或",                              case_4_5_3},
    {"4.5.4",  "综合案例：逻辑运算符与短路求值",       case_4_5_4},
    {"4.6",    "位运算符示例",                        case_4_6},
    {"4.6.1",  "综合案例：位运算与权限管理",           case_4_6_1},
    {"4.7.3",  "综合案例：优先级导致的经典bug",        case_4_7_3},
    {"4.7s",   "增补：C++20 三路比较运算符 <=>",       case_4_7_s},
    {"4.8.3",  "sizeof与数组",                        case_4_8_3},
    {"4.8.4",  "sizeof与结构体",                      case_4_8_4},
    {"4.8.5",  "sizeof与类",                          case_4_8_5},
    {"4.8.6",  "sizeof与指针",                        case_4_8_6},
    {"4.8.7",  "sizeof与字符串",                      case_4_8_7},
    {"4.8.8",  "sizeof动态内存",                      case_4_8_8},
    {"4.8.9",  "综合案例：用sizeof分析内存布局",       case_4_8_9},
    {"4.9.5",  "练习题：计算数据内存大小",             case_4_9_5},
};

static const int kCaseCount = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

static void printMenu() {
    std::cout << "\n===== 第 4 章 运算符 · 案例菜单 =====\n";
    for (int i = 0; i < kCaseCount; ++i) {
        std::cout << "  [" << (i + 1) << "] " << kCases[i].id
                  << "  " << kCases[i].title << "\n";
    }
    std::cout << "请输入案例编号(如 4.2)、序号、a(全部运行)、q(退出): ";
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
    // 2) 前缀匹配 id（如输入 4.8 命中第一个以 4.8 开头的案例）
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
