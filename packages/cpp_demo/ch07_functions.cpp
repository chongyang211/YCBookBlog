/*
 * 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/07.函数.md
 * 章节标题: 第 7 章 C++ 函数
 * 编译命令: clang++ -std=c++20 -Wall ch07_functions.cpp -o ch07
 * 用法说明:
 *   ./ch07          进交互菜单（输入案例编号或序号运行，a=全部运行，q=退出）
 *   ./ch07 7.4.1    直接运行指定案例（支持前缀匹配，如 ./ch07 7.5）
 *
 * 说明：
 *   1. 每个文档小节对应一个 case_x_y_z() 函数，编号与文档小节一致；
 *      一个小节内含多个示例/训练题时，在同一函数内用子横幅依次运行。
 *   2. 文档中需要用户输入的示例一律改为硬编码数据，注释中说明。
 *   3. "故意写错"的危险示例（编译错误/未定义行为）已注释掉并打印说明。
 *   4. 文档 7.3 区域内的小节标题误写为「7.7.2 函数占位参数」，
 *      实际归属第 7.3 节，这里按 7.3.2 编排。
 *   5. 需要以真实函数（而非 lambda）演示"声明/定义分离"或"函数重载"时，
 *      使用文件级 static 帮助函数，命名加 ch07_ 前缀以避免与文档原名/std 冲突。
 */

#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <functional>
#include <tuple>
#include <optional>
#include <cmath>
#include <chrono>

// ---------------------------------------------------------------------------
// 7.1.2 / 7.4.1：函数的声明与定义分离 + 重载（文档原名 add，加前缀避免冲突）
// 声明可以多次，定义只能有一次
// ---------------------------------------------------------------------------
static int ch07_add(int a, int b);             // 函数声明
static double ch07_add(double a, double b);    // 重载2：double 版本
static int ch07_add(int a, int b, int c);      // 重载3：三参数版本

// 7.1.5 综合案例使用的函数（文档原名 greet/showMenu/getVersion/power/factorial/printResult）
static void ch07_greet() { std::cout << "欢迎使用计算器!" << std::endl; }             // 无参无返
static void ch07_showMenu(int count) { std::cout << "共有" << count << "个功能" << std::endl; }  // 有参无返
static int ch07_getVersion() { return 1; }                                            // 无参有返
static int ch07_power(int base, int exp) {                                            // 有参有返
    int result = 1;
    for (int i = 0; i < exp; ++i) result *= base;
    return result;
}
static int ch07_factorial(int n) {
    if (n <= 1) return 1;
    return n * ch07_factorial(n - 1);  // 递归
}
static void ch07_printResult(const std::string& label, int value) {
    std::cout << label << " = " << value << std::endl;
}

// 7.4.2 重载注意事项：引用作为重载条件 + 重载碰到默认参数（文档原名 func/func2）
static void ch07_func(int& a) {
    std::cout << "func (int &a) 调用 " << a << std::endl;
}
static void ch07_func(const int& a) {
    std::cout << "func (const int &a) 调用 " << a << std::endl;
}
static void ch07_func2(int a, int b = 10) {
    std::cout << "func2(int a, int b = 10) 调用" << a + b << std::endl;
}
static void ch07_func2(int a) {
    std::cout << "func2(int a) 调用" << a << std::endl;
}

// 7.4.3 综合案例：用函数重载实现通用打印（文档原名 print）
static void ch07_print(int value) {
    std::cout << "[int] " << value << std::endl;
}
static void ch07_print(double value) {
    std::cout << "[double] " << value << std::endl;
}
static void ch07_print(const std::string& value) {
    std::cout << "[string] " << value << std::endl;
}
static void ch07_print(const int arr[], int size) {
    std::cout << "[array] ";
    for (int i = 0; i < size; ++i)
        std::cout << arr[i] << " ";
    std::cout << std::endl;
}
static void ch07_print(const std::vector<int>& vec) {
    std::cout << "[vector] ";
    for (int v : vec) std::cout << v << " ";
    std::cout << std::endl;
}

// 7.5.3 示例1：内联函数基本用法（文档原名 add）
static inline int ch07_addInline(int a, int b) {
    return a + b;
}

// 7.5.8 综合案例：内联函数 vs 宏 vs 普通函数
// 宏定义：简单但有陷阱（宏定义只能放在文件作用域）
#define SQUARE_MACRO(x) ((x) * (x))
static inline int ch07_squareInline(int x) {
    return x * x;
}
static int ch07_squareNormal(int x) {
    return x * x;
}

// 7.6.1 默认参数示例（文档原名 func/func2）
// 1. 如果某个位置参数有默认值，那么从这个位置往后，从左向右，必须都要有默认值
// 2. 如果函数声明有默认值，函数实现的时候就不能有默认参数
static int ch07_funcDefault(int a, int b = 10, int c = 10) {
    return a + b + c;
}
static int ch07_funcDefault2(int a = 10, int b = 10);  // 声明带默认值
static int ch07_funcDefault2(int a, int b) {           // 实现不带默认值
    return a + b;
}

// 7.6.2 默认参数注意点
static void ch07_exampleLegal(int a, int b = 10, int c = 20) {  // 合法：从右向左依次设置
    std::cout << "ch07_exampleLegal(" << a << ") -> a=" << a << " b=" << b << " c=" << c << std::endl;
}
static void ch07_exampleA(int a) {
    std::cout << "ch07_exampleA(int a) 调用, a=" << a << std::endl;
}
static void ch07_exampleA(int a, int b = 10) {  // 与上面重载冲突：exampleA(5) 会产生二义性
    std::cout << "ch07_exampleA(int a, int b = 10) 调用, a=" << a << " b=" << b << std::endl;
}

// 7.9 训练3：递归 vs 迭代斐波那契（性能对比用真实函数实现）
static long long ch07_fibRecursive(int n) {
    if (n <= 1) return n;
    return ch07_fibRecursive(n - 1) + ch07_fibRecursive(n - 2);
}
static long long ch07_fibIterative(int n) {
    if (n <= 1) return n;
    long long a = 0, b = 1;
    for (int i = 2; i <= n; i++) {
        long long temp = a + b;
        a = b;
        b = temp;
    }
    return b;
}

// ===========================================================================
// 案例函数
// ===========================================================================

// ---------- 7.1.1 函数概念（文档本节无代码，打印要点） ----------
static void case_7_1_1() {
    std::cout << "\n===== 7.1.1 函数概念 =====\n";
    std::cout << "函数是一段可重用的代码块，用于执行特定的任务，提高模块化、可读性和可维护性。\n";
    std::cout << "一个函数通常包括以下部分：\n";
    std::cout << "  1. 返回类型：函数返回值的类型（如 int、void 等）\n";
    std::cout << "  2. 函数名：函数的名称，用于调用函数\n";
    std::cout << "  3. 参数列表：函数接受的输入参数（可选）\n";
    std::cout << "  4. 函数体：函数的具体实现代码\n";
}

// ---------- 7.1.2 函数声明和定义 ----------
static void case_7_1_2() {
    std::cout << "\n===== 7.1.2 函数声明和定义 =====\n";
    // 函数定义在文件末尾（见 ch07_add），这里只做调用——演示"先声明后使用"
    int result = ch07_add(3, 5);  // 函数调用
    std::cout << "Result: " << result << std::endl;  // 8
    // 注意：函数的声明可以多次，但是函数的定义只能有一次。
    std::cout << "（函数定义见文件末尾 ch07_add：先声明后定义）\n";
}

// ---------- 7.1.3 函数分类：四种样式 ----------
static void case_7_1_3() {
    std::cout << "\n===== 7.1.3 函数分类 =====\n";
    using namespace std;
    // 1、无参无返：只做动作——打印系统横幅
    auto printBanner = []() {
        cout << "====== 订单系统 v1.0 ======" << endl;
    };
    // 2、有参无返：处理数据不回传——按单价和数量打印账单
    auto printBill = [](double price, int count) {
        cout << "账单：" << price << " x " << count
             << " = " << price * count << " 元" << endl;
    };
    // 3、无参有返：自己取数算完交出——生成 6 位随机验证码
    auto makeCode = []() -> int {
        return rand() % 900000 + 100000;   // 100000 ~ 999999
    };
    // 4、有参有返：吃进数据吐出结果——计算折扣价
    auto discount = [](double price, double rate) -> double {
        return price * rate;
    };

    printBanner();                                     // 无参无返：直接调用
    printBill(9.9, 3);                                 // 有参无返：只传参数，不接结果
    cout << "验证码：" << makeCode() << endl;           // 无参有返：只接结果，不传参数
    cout << "折后价：" << discount(100, 0.8) << endl;   // 有参有返：又传又接
    // 注：原文未播种 rand，验证码输出与文档示例值可能不同（逻辑一致）
    cout << "\n怎么选样式？问自己两个问题：\n"
         << "  1. 函数需要外部提供数据吗？需要→加参数；数据写死→不加。\n"
         << "  2. 调用方需要执行结果吗？需要→有返回值；只是执行动作→返回void。\n"
         << "新手提醒：该 void 就 void，无意义的返回值是噪音。\n";
}

// ---------- 7.1.4 Lambda函数 ----------
static void case_7_1_4() {
    std::cout << "\n===== 7.1.4 Lambda函数 =====\n";
    using namespace std;
    auto add = [](int a, int b) -> int {
        return a + b;
    };
    cout << "add(3, 5): " << add(3, 5) << endl;  // 8
}

// ---------- 7.1.5 综合案例：函数的声明、定义与Lambda综合运用 ----------
static void case_7_1_5() {
    std::cout << "\n===== 7.1.5 综合案例：声明定义与Lambda综合 =====\n";
    using namespace std;
    // 函数声明（放在前面）——真实函数定义见文件头/文件末尾，文档原名加 ch07_ 前缀

    // 1. 普通函数调用
    ch07_greet();
    ch07_showMenu(3);
    ch07_getVersion();  // 无参有返（文档中定义了该函数，这里补充调用以便观察效果）
    ch07_printResult("2^10", ch07_power(2, 10));
    ch07_printResult("5!", ch07_factorial(5));

    // 2. Lambda函数：作为排序的自定义比较器
    vector<int> nums = {5, 2, 8, 1, 9, 3};
    sort(nums.begin(), nums.end(), [](int a, int b) {
        return a > b;  // 降序排序
    });
    cout << "降序排序: ";
    for (int n : nums) cout << n << " ";
    cout << endl;

    // 3. Lambda捕获外部变量
    int threshold = 5;
    auto filter = [threshold](int x) { return x > threshold; };
    cout << "大于" << threshold << "的数: ";
    for (int n : nums) {
        if (filter(n)) cout << n << " ";
    }
    cout << endl;

    // 4. 用std::function存储不同类型的可调用对象
    function<int(int, int)> op;
    op = [](int a, int b) { return a + b; };
    cout << "Lambda加法: " << op(3, 5) << endl;
    op = ch07_power;  // 也能存储普通函数（通过包装）
    cout << "普通函数赋给std::function: " << op(2, 10) << endl;
    // 注意：power有两个参数但语义不同，这里仅作演示

    cout << "\n【思考题】\n"
         << "1. 函数声明和定义为什么要分离？什么情况下必须先声明后使用？\n"
         << "2. Lambda捕获列表 [=]、[&]、[this] 分别是什么含义？值捕获和引用捕获各有什么风险？\n"
         << "3. 递归函数的栈空间有限制吗？递归太深会怎样？如何用迭代替代递归？\n";
}

// ---------- 7.2.1 值传递 ----------
static void case_7_2_1() {
    std::cout << "\n===== 7.2.1 值传递 =====\n";
    using namespace std;
    auto increment = [](int x) {
        x++;
        cout << "Inside function: " << x << endl;  // 11
    };

    int a = 10;
    increment(a);
    cout << "Outside function: " << a << endl;  // 10
    // 总结：值传递时，形参是修饰不了实参的。
    // 值传递的要点：形参是实参的副本；有拷贝开销；无法修改原始对象；大对象/高频调用有性能问题。
}

// ---------- 7.2.2 引用传递 ----------
static void case_7_2_2() {
    std::cout << "\n===== 7.2.2 引用传递 =====\n";
    using namespace std;
    auto increment = [](int& x) {
        x++;
        cout << "Inside function: " << x << endl;  // 11
    };

    int a = 10;
    increment(a);
    cout << "Outside function: " << a << endl;  // 11

    // 文档第二段示例：const 引用（原文代码 x++ 实际无法编译——const 引用不能修改，
    // 这里注释掉危险行并说明，这正是 const 的编译期保护作用）
    cout << "\n--- const 引用版本（原文示例的安全化改造）---" << endl;
    auto incrementConst = [](const int& x) {
        // x++;  // ❌ 编译错误：不能通过 const 引用修改对象
        cout << "const 版本不能执行 x++（编译报错：read-only），否则无法保证不修改原始对象" << endl;
        cout << "Inside function(const): " << x << endl;  // 10（未被修改）
    };
    int b = 10;
    incrementConst(b);
    cout << "Outside function: " << b << endl;  // 10（const 引用保证不被修改）
    cout << "为什么用 const + & ？& 避免拷贝开销提高性能，const 确保函数不会修改原始对象。" << endl;
}

// ---------- 7.2.3 指针传递 ----------
static void case_7_2_3() {
    std::cout << "\n===== 7.2.3 指针传递 =====\n";
    using namespace std;
    auto increment = [](int* x) {
        (*x)++;
        cout << "Inside function: " << *x << endl;  // 11
    };

    int a = 10;
    increment(&a);
    cout << "Outside function: " << a << endl;  // 11
}

// ---------- 7.2.4 综合案例：三种参数传递方式对比 ----------
static void case_7_2_4() {
    std::cout << "\n===== 7.2.4 综合案例：三种参数传递方式对比 =====\n";
    using namespace std;
    struct BigData {
        int arr[1000];
        string name;
    };

    // 值传递：拷贝整个对象，不影响原对象
    auto modifyByValue = [](BigData data) {
        data.name = "修改后(值传递)";
        data.arr[0] = 999;
    };
    // 引用传递：直接操作原对象，零拷贝
    auto modifyByRef = [](BigData& data) {
        data.name = "修改后(引用传递)";
        data.arr[0] = 999;
    };
    // const引用传递：只读访问，零拷贝+安全
    auto readByConstRef = [](const BigData& data) {
        cout << "名称: " << data.name << ", arr[0]=" << data.arr[0] << endl;
        // data.name = "不能修改";  // 编译错误！
    };
    // 指针传递：可以传nullptr，灵活但需手动解引用
    auto modifyByPointer = [](BigData* data) {
        if (data == nullptr) {
            cout << "空指针，跳过" << endl;
            return;
        }
        data->name = "修改后(指针传递)";
        data->arr[0] = 888;
    };

    BigData original;
    original.name = "原始数据";
    original.arr[0] = 100;

    // 1. 值传递：不影响原对象
    modifyByValue(original);
    cout << "值传递后: " << original.name << endl;  // 仍是"原始数据"

    // 2. 引用传递：修改原对象
    modifyByRef(original);
    cout << "引用传递后: " << original.name << endl;  // "修改后(引用传递)"

    // 3. const引用：只读
    readByConstRef(original);

    // 4. 指针传递：可传nullptr
    modifyByPointer(&original);
    cout << "指针传递后: " << original.name << endl;
    modifyByPointer(nullptr);  // 安全处理空指针

    cout << "\n【思考题】\n"
         << "1. 大对象的值传递性能开销有多大？什么场景下值传递反而更合适？\n"
         << "2. const T& 和 T 作为参数的选择标准？基本类型（如int）推荐哪种？\n"
         << "3. 右值引用 T&& 和移动语义提供了第四种传递方式，它解决了什么问题？\n";
}

// ---------- 7.3 函数返回值（引言示例） ----------
static void case_7_3() {
    std::cout << "\n===== 7.3 函数返回值（引言示例） =====\n";
    using namespace std;
    auto square = [](int x) -> int {
        return x * x;
    };
    auto printMessage = []() {
        cout << "This function has no return value." << endl;
    };

    int result = square(5);
    cout << "Square: " << result << endl;  // 25
    printMessage();
}

// ---------- 7.3.1 综合案例：函数返回值的多种方式 ----------
static void case_7_3_1() {
    std::cout << "\n===== 7.3.1 综合案例：函数返回值的多种方式 =====\n";
    using namespace std;
    // 1. 返回基本类型
    auto add = [](int a, int b) -> int { return a + b; };

    // 2. 返回结构体（多值返回）
    struct DivResult {
        int quotient;
        int remainder;
    };
    auto divide = [](int a, int b) -> DivResult {
        return {a / b, a % b};
    };

    // 3. 用tuple返回多个值（C++11）
    auto getMinMax = [](double arr[], int n) -> tuple<double, double> {
        double minVal = arr[0], maxVal = arr[0];
        for (int i = 1; i < n; ++i) {
            if (arr[i] < minVal) minVal = arr[i];
            if (arr[i] > maxVal) maxVal = arr[i];
        }
        return {minVal, maxVal};
    };

    // 4. 返回引用（允许左值使用）
    // 改编说明：原文用文件级全局数组 data，这里用函数内 static 数组保持等价语义
    //（返回的引用在整个案例运行期间有效，安全）
    static int data[5] = {10, 20, 30, 40, 50};
    auto getElement = [](int index) -> int& {
        return data[index];
    };

    // 基本返回
    cout << "3 + 5 = " << add(3, 5) << endl;

    // 结构体返回
    auto [q, r] = divide(17, 5);  // C++17结构化绑定
    cout << "17/5 = " << q << " 余 " << r << endl;

    // tuple返回
    double arr[] = {3.14, 1.41, 2.71, 0.57};
    auto [minV, maxV] = getMinMax(arr, 4);
    cout << "最小: " << minV << ", 最大: " << maxV << endl;

    // 引用返回（可作为左值）
    getElement(2) = 99;  // 修改data[2]
    cout << "data[2] = " << data[2] << endl;  // 99

    cout << "\n【思考题】\n"
         << "1. 返回局部变量时编译器会做 RVO/NRVO 返回值优化，如何避免不必要的拷贝？\n"
         << "2. 返回 tuple 和返回结构体，哪种方式更好？\n"
         << "3. 为什么返回局部变量的引用是危险的？编译器能检测到这个错误吗？\n";
}

// ---------- 7.3.2 函数占位参数（文档中该小节标题误写为「7.7.2 函数占位参数」） ----------
static void case_7_3_2() {
    std::cout << "\n===== 7.3.2 函数占位参数 =====\n";
    using namespace std;
    // 函数占位参数，占位参数也可以有默认参数
    // 语法：返回值类型 函数名(数据类型){}——占位参数只有类型没有名字
    auto func = [](int a, int) {
        cout << "this is func" << endl;
    };

    func(10, 10);  // 占位参数必须填补
    // 注：占位参数现阶段存在意义不大，后面的课程（如运算符重载）中会用到该技术
}

// ---------- 7.4.1 函数重载案例 ----------
static void case_7_4_1() {
    std::cout << "\n===== 7.4.1 函数重载案例 =====\n";
    // 函数名相同、参数列表不同（类型/个数/顺序）；返回类型不是重载的依据
    int result1 = ch07_add(3, 5);       // 调用第一个add函数(int,int)
    double result2 = ch07_add(2.5, 3.7);  // 调用第二个add函数(double,double)
    int result3 = ch07_add(1, 2, 3);    // 调用第三个add函数(int,int,int)
    std::cout << "result1 = " << result1 << ", result2 = " << result2
              << ", result3 = " << result3 << std::endl;
    // 函数重载使得代码更加灵活，可以用相同的函数名实现不同的功能。
    // 函数定义见文件头/末尾（ch07_add 三个重载）
}

// ---------- 7.4.2 重载注意事项 ----------
static void case_7_4_2() {
    std::cout << "\n===== 7.4.2 重载注意事项 =====\n";
    using namespace std;
    int a = 10;
    ch07_func(a);   // 调用无const版本（int&）
    ch07_func(10);  // 调用有const版本（字面量只能绑定 const int&）
    ch07_func2(10, 20);  // 显式传两个参数：只能匹配 func2(int, int = 10)
    // ch07_func2(10); // 碰到默认参数产生歧义，需要避免（编译错误：二义性调用）
    cout << "// ch07_func2(10) 被注释：func2(int,int=10) 与 func2(int) 对单参数调用产生二义性" << endl;
    // 取单参数重载的地址，仅用于展示该重载确实存在（不能直接调用，见上）
    void (*func2Single)(int) = ch07_func2;
    (void)func2Single;
}

// ---------- 7.4.3 综合案例：用函数重载实现通用打印功能 ----------
static void case_7_4_3() {
    std::cout << "\n===== 7.4.3 综合案例：通用打印功能 =====\n";
    using namespace std;
    ch07_print(42);               // 调用重载1 [int]
    ch07_print(3.14);             // 调用重载2 [double]
    ch07_print(string("Hello"));  // 调用重载3 [string]
    int arr[] = {1, 2, 3};
    ch07_print(arr, 3);           // 调用重载4 [array]
    ch07_print(vector<int>{4, 5, 6});  // 调用重载5 [vector]

    cout << "\n【思考题】\n"
         << "1. print(42.0f) 会匹配到哪个重载？float 在 int 和 double 之间如何选择？\n"
         << "2. 为什么C++不允许仅通过返回类型区分重载？（提示：名称修饰与调用方视角）\n"
         << "3. extern \"C\" 为什么能禁止名称修饰？这对与C语言库交互有什么影响？\n";
}

// ---------- 7.5.1 内联函数是什么（文档本节无代码，打印要点） ----------
static void case_7_5_1() {
    std::cout << "\n===== 7.5.1 内联函数是什么 =====\n";
    std::cout << "内联函数（Inline Function）是一种优化技术，用于减少函数调用的开销。\n";
    std::cout << "通过将函数体直接插入到调用处，避免函数调用的额外开销\n";
    std::cout << "（如栈帧的创建和销毁），从而提高程序的执行效率。\n";
}

// ---------- 7.5.2 核心原理（文档本节无完整可运行代码，打印要点） ----------
static void case_7_5_2() {
    std::cout << "\n===== 7.5.2 内联函数核心原理 =====\n";
    std::cout << "本质：内联是\"编译期抄代码\"——把函数体直接复制到每个调用处，用代码体积换掉调用开销。\n";
    std::cout << "  源码: inline int add(int a, int b) { return a + b; }  int r = add(3, 5);\n";
    std::cout << "  内联后 ≈ int r = 3 + 5;\n";
    std::cout << "省掉了什么：call 跳转、返回地址压栈、参数传递、栈帧的创建与销毁。\n";
    std::cout << "代价是什么：调用 N 次就复制 N 份函数体，代码膨胀挤占 i-cache，反而可能变慢。\n";
    std::cout << "inline 只是建议：函数体过大、递归、虚函数都可能被编译器拒绝；\n";
    std::cout << "inline 真正的硬作用：让函数定义可以写进头文件而不违反 ODR（单一定义规则）。\n";
}

// ---------- 7.5.3 内联函数定义（示例1/2/3） ----------
static void case_7_5_3() {
    std::cout << "\n===== 7.5.3 内联函数定义 =====\n";
    using namespace std;

    // 示例1：基本用法（inline int ch07_addInline 定义在文件头）
    cout << "--- 示例1：基本用法 ---" << endl;
    int result = ch07_addInline(3, 5);  // 调用内联函数
    cout << "Result: " << result << endl;
    // 输出：
    // Result: 8
    // 说明：编译器会将 add(3, 5) 替换为 3 + 5，从而避免函数调用。

    // 示例2：类中的内联函数（在类中定义的成员函数默认是内联的）
    cout << "--- 示例2：类中的内联函数 ---" << endl;
    class Math {
    public:
        // 内联成员函数
        inline int multiply(int a, int b) {
            return a * b;
        }
    };
    Math math;
    int result2 = math.multiply(4, 5);  // 调用内联函数
    cout << "Result: " << result2 << endl;
    // Result: 20

    // 示例3：类中的静态内联函数（来自工程实践片段，依赖外部 Threads 类，仅作展示）
    cout << "--- 示例3：类中的静态内联函数（文档片段，不可独立编译，仅展示写法） ---" << endl;
    cout << "// static inline Thread *HeartBeatThread() { return GlobalThread(kHeartBeatThread); }\n"
         << "// 主要是周期上报使用，避免阻塞\n";
}

// ---------- 7.5.4 内联函数特点（文档本节无代码，打印要点） ----------
static void case_7_5_4() {
    std::cout << "\n===== 7.5.4 内联函数特点 =====\n";
    std::cout << "1. 减少函数调用开销：将函数体直接插入到调用处。\n";
    std::cout << "2. 适用于小型函数：过大的函数会导致代码膨胀。\n";
    std::cout << "3. 由编译器决定：inline 关键字只是建议，编译器可以选择忽略内联请求。\n";
}

// ---------- 7.5.5 注意事项（文档本节无代码，打印要点） ----------
static void case_7_5_5() {
    std::cout << "\n===== 7.5.5 内联函数注意事项 =====\n";
    std::cout << "1. 代码膨胀：函数体较大时内联反而降低性能。\n";
    std::cout << "2. 递归函数不能内联：递归无法完全展开。\n";
    std::cout << "3. 虚函数不能内联：虚函数调用需要运行时确定。\n";
    std::cout << "4. 编译器决定：inline 只是建议，编译器可能忽略。\n";
}

// ---------- 7.5.6 内联函数 vs 宏（文档本节无代码，打印要点） ----------
static void case_7_5_6() {
    std::cout << "\n===== 7.5.6 内联函数 vs 宏 =====\n";
    std::cout << "内联函数是 C++ 对 C 语言宏（#define）的改进：\n";
    std::cout << "1. 类型安全：内联函数有类型检查，宏没有。\n";
    std::cout << "2. 调试方便：内联函数可以调试，宏在预处理阶段被替换，无法调试。\n";
    std::cout << "3. 作用域规则：内联函数遵循作用域规则，宏是全局的。\n";
}

// ---------- 7.5.7 内联函数场景（文档本节无代码，打印要点） ----------
static void case_7_5_7() {
    std::cout << "\n===== 7.5.7 内联函数场景 =====\n";
    std::cout << "1. 小型函数：函数体较小且频繁调用时，使用内联函数提高性能。\n";
    std::cout << "2. 性能关键代码：性能关键路径上减少函数调用开销。\n";
    std::cout << "3. 替代宏：需要类型安全和调试支持的场景中，用内联函数替代宏。\n";
}

// ---------- 7.5.8 综合案例：内联函数 vs 宏 vs 普通函数 ----------
// 改编说明：文档用 SQUARE_MACRO(b++) 展示宏的"参数多次求值"陷阱，但 ((b++)*(b++))
// 对同一变量修改两次属于未定义行为，不能实际运行。这里改为用带副作用的函数调用
// f() 演示"宏把参数展开两次→函数被调用两次"，效果可观测且完全确定。
static void case_7_5_8() {
    std::cout << "\n===== 7.5.8 综合案例：内联 vs 宏 vs 普通函数 =====\n";
    using namespace std;
    int a = 5;

    // 1. 三种方式对比
    cout << "=== 基本对比 ===" << endl;
    cout << "宏:     " << SQUARE_MACRO(a) << endl;
    cout << "内联:   " << ch07_squareInline(a) << endl;
    cout << "普通:   " << ch07_squareNormal(a) << endl;

    // 2. 宏的经典陷阱：参数多次求值
    cout << "\n=== 宏的陷阱（参数被展开两次）===" << endl;
    // 原文档写法：SQUARE_MACRO(b++) 展开为 ((b++) * (b++))，b被递增两次——这是未定义行为！
    // 安全化改造：用带副作用的 f() 展示宏对参数求值两次
    int callCount = 0;
    auto f = [&callCount]() -> int {
        ++callCount;
        cout << "  (f 被调用一次)";
        return 3;
    };
    cout << "SQUARE_MACRO(f()): " << SQUARE_MACRO(f()) << "，f 实际被调用了 "
         << callCount << " 次！" << endl;

    // 内联函数不会有这个问题
    callCount = 0;
    auto g = [&callCount](int x) -> int {
        ++callCount;
        cout << "  (g 被调用一次)";
        return x * x;
    };
    cout << "squareInline(g(3)): " << g(3) << "，g 实际被调用了 "
         << callCount << " 次（只求值一次）" << endl;

    // 3. 类中默认内联
    cout << "\n=== 类中内联 ===" << endl;
    struct Point {
        int x, y;
        // 类内定义的函数默认是内联的
        int distSquared() const { return x * x + y * y; }
    };
    Point p = {3, 4};
    cout << "距离²: " << p.distSquared() << endl;

    cout << "\n【思考题】\n"
         << "1. 什么条件下编译器会拒绝内联？\n"
         << "2. 现代 -O2 编译器会自动内联小函数，inline 关键字还有什么实际作用？（提示：链接/ODR）\n"
         << "3. 为什么虚函数不能内联？如果编译器能确定具体对象，是否可以内联（去虚化）？\n";
}

// ---------- 7.6.1 默认参数示例 ----------
static void case_7_6_1() {
    std::cout << "\n===== 7.6.1 默认参数示例 =====\n";
    using namespace std;
    // 语法：返回值类型 函数名(参数=默认值){}
    cout << "ret = " << ch07_funcDefault(20, 20) << endl;  // 20+20+10 = 50
    cout << "ret = " << ch07_funcDefault(100) << endl;     // 100+10+10 = 120
    cout << "ret = " << ch07_funcDefault2(10, 20) << endl;  // 30
    cout << "ret = " << ch07_funcDefault2(10) << endl;      // 20
    // 调用行为：没提供参数用默认值；提供了则覆盖默认值。
    // 注意：声明有默认值，实现就不能再写默认参数（见文件头 ch07_funcDefault2 的声明/定义）
}

// ---------- 7.6.2 默认参数注意点 ----------
static void case_7_6_2() {
    std::cout << "\n===== 7.6.2 默认参数注意点 =====\n";
    using namespace std;
    // 1. 默认参数必须从右到左依次设置，不能跳过：
    //    void example(int a, int b = 10, int c = 20);   // 合法
    //    void example(int a = 10, int b, int c = 20);   // ❌ 不合法（编译错误）
    cout << "合法声明: void example(int a, int b = 10, int c = 20);" << endl;
    cout << "// void example(int a = 10, int b, int c = 20);  ← 不合法，已注释（编译错误）" << endl;
    ch07_exampleLegal(5);  // 运行合法版本：a=5, b=10, c=20

    // 2. 默认参数与函数重载的冲突：
    //    void example(int a);
    //    void example(int a, int b = 10);
    //    example(5);  // ❌ 编译器无法确定调用哪个函数（二义性）
    cout << "\n二义性演示（只能显式传两个参数避开）：" << endl;
    ch07_exampleA(5, 2);   // 显式传参，无歧义
    // ch07_exampleA(5);   // ← 二义性调用，已注释：既可匹配 exampleA(int) 也匹配 exampleA(int, int=10)
    cout << "// ch07_exampleA(5); ← 二义性调用，已注释" << endl;
    // 取单参数重载的地址，仅用于展示该重载确实存在（不能直接调用，见上）
    void (*exampleASingle)(int) = ch07_exampleA;
    (void)exampleASingle;
}

// ---------- 7.6.3 综合案例：默认参数在实际开发中的应用 ----------
static void case_7_6_3() {
    std::cout << "\n===== 7.6.3 综合案例：默认参数应用 =====\n";
    using namespace std;
    // 日志函数：level和tag有默认值（文档原名 log，这里用 lambda 避免与 std::log 同名）
    auto logFn = [](const string& message, const string& level = "INFO", const string& tag = "APP") {
        cout << "[" << level << "][" << tag << "] " << message << endl;
    };

    // 创建窗口：宽高有默认值
    struct Window {
        string title;
        int width, height;
        bool fullscreen;
    };
    auto createWindow = [](const string& title, int width = 800, int height = 600, bool fullscreen = false) -> Window {
        return {title, width, height, fullscreen};
    };

    // 1. 使用全部默认参数
    logFn("程序启动");

    // 2. 覆盖部分默认参数
    logFn("连接失败", "ERROR");
    logFn("网络请求", "DEBUG", "NET");

    // 3. 窗口创建
    auto w1 = createWindow("游戏");                    // 800x600, 窗口模式
    auto w2 = createWindow("编辑器", 1920, 1080);      // 自定义分辨率
    auto w3 = createWindow("全屏", 1920, 1080, true);  // 全屏

    cout << w1.title << ": " << w1.width << "x" << w1.height << endl;
    cout << w2.title << ": " << w2.width << "x" << w2.height << endl;
    cout << w3.title << ": " << w3.width << "x" << w3.height
         << (w3.fullscreen ? " 全屏" : " 窗口") << endl;

    cout << "\n【思考题】\n"
         << "1. 默认参数必须从右到左设置，如何只覆盖最后一个参数（跳过中间的）？\n"
         << "2. 默认参数写在声明还是定义？两处都写会怎样？\n"
         << "3. 重载和默认参数都能\"少传参数\"，适用场景有何不同？如何避免歧义？\n";
}

// ---------- 7.7.1 结构体做参数 ----------
static void case_7_7_1() {
    std::cout << "\n===== 7.7.1 结构体做参数 =====\n";
    using namespace std;
    // 学生结构体定义
    struct student {
        string name;  // 姓名
        int age;      // 年龄
        int score;    // 分数
    };

    // 值传递
    auto printStudent = [](student stu) {
        stu.age = 28;
        cout << "子函数中 姓名：" << stu.name << " 年龄： " << stu.age << " 分数：" << stu.score << endl;
    };
    // 地址传递
    auto printStudent2 = [](student* stu) {
        stu->age = 28;
        cout << "子函数中 姓名：" << stu->name << " 年龄： " << stu->age << " 分数：" << stu->score << endl;
    };

    student stu = {"张三", 18, 100};
    // 值传递
    printStudent(stu);
    cout << "主函数中 姓名：" << stu.name << " 年龄： " << stu.age << " 分数：" << stu.score << endl;
    cout << endl;
    // 地址传递
    printStudent2(&stu);
    cout << "主函数中 姓名：" << stu.name << " 年龄： " << stu.age << " 分数：" << stu.score << endl;
    // 总结：如果不想修改主函数中的数据，用值传递，反之用地址传递
}

// ---------- 7.7.2 结构体做返回值 ----------
static void case_7_7_2() {
    std::cout << "\n===== 7.7.2 结构体做返回值 =====\n";
    using namespace std;
    struct Person {
        string name;
        int age;
        double height;
    };

    // 创建一个结构体并返回
    auto createPerson = [](string name, int age, double height) -> Person {
        Person p;
        p.name = name;
        p.age = age;
        p.height = height;
        return p;
    };

    Person person = createPerson("Bob", 30, 1.75);
    cout << "Name: " << person.name << endl;
    cout << "Age: " << person.age << endl;
    cout << "Height: " << person.height << endl;
}

// ---------- 7.7.3 结构体const场景 ----------
static void case_7_7_3() {
    std::cout << "\n===== 7.7.3 结构体const场景 =====\n";
    using namespace std;
    // 学生结构体定义
    struct student {
        string name;  // 姓名
        int age;      // 年龄
        int score;    // 分数
    };

    // const使用场景：加const防止函数体中的误操作
    auto printStudent = [](const student* stu) {
        // stu->age = 100;  // 操作失败，因为加了const修饰（编译报错）
        cout << "姓名：" << stu->name << " 年龄：" << stu->age << " 分数：" << stu->score << endl;
    };

    student stu = {"张三", 18, 100};
    printStudent(&stu);
}

// ---------- 7.7.4 综合案例：结构体与函数的综合运用——员工管理 ----------
static void case_7_7_4() {
    std::cout << "\n===== 7.7.4 综合案例：员工管理 =====\n";
    using namespace std;
    struct Employee {
        string name;
        int age;
        double salary;
    };

    // 值传递：创建新员工（返回结构体）
    auto createEmployee = [](const string& name, int age, double salary) -> Employee {
        return {name, age, salary};
    };
    // const引用传递：只读打印
    auto printEmployee = [](const Employee& emp) {
        cout << emp.name << " | " << emp.age << "岁 | 薪资: " << emp.salary << endl;
    };
    // 引用传递：修改员工信息
    auto raiseSalary = [](Employee& emp, double percent) {
        emp.salary *= (1.0 + percent / 100.0);
    };
    // 指针传递：可能为空的场景
    auto findEmployee = [](const vector<Employee>& list, const string& name, Employee* result) -> bool {
        for (const auto& emp : list) {
            if (emp.name == name) {
                if (result) *result = emp;
                return true;
            }
        }
        return false;
    };

    vector<Employee> team;
    team.push_back(createEmployee("张三", 28, 15000));
    team.push_back(createEmployee("李四", 32, 20000));
    team.push_back(createEmployee("王五", 25, 12000));

    cout << "=== 员工列表 ===" << endl;
    for (const auto& emp : team) printEmployee(emp);

    cout << "\n=== 加薪10% ===" << endl;
    for (auto& emp : team) raiseSalary(emp, 10);
    for (const auto& emp : team) printEmployee(emp);

    cout << "\n=== 查找员工 ===" << endl;
    Employee found;
    if (findEmployee(team, "李四", &found)) {
        cout << "找到: ";
        printEmployee(found);
    }

    cout << "\n【思考题】\n"
         << "1. 返回大结构体时 RVO 优化后还需要担心性能吗？\n"
         << "2. const Employee& 和 const Employee* 语义上如何选择？\n"
         << "3. 如果 Employee 有复杂的构造/析构函数，传递方式的选择会有什么变化？\n";
}

// ---------- 7.8.1 函数调用的栈帧机制（文档本节为汇编讲解，打印要点） ----------
static void case_7_8_1() {
    std::cout << "\n===== 7.8.1 函数调用的栈帧机制 =====\n";
    std::cout << "每次函数调用，CPU 在栈上创建一个栈帧（Stack Frame），包含返回地址、参数、局部变量。\n";
    std::cout << "函数返回时栈帧被销毁。x86-64 汇编伪码要点：\n";
    std::cout << "  mov edi,3; mov esi,5   → 参数放寄存器\n";
    std::cout << "  call add               → push 返回地址 + 跳转\n";
    std::cout << "  push rbp; mov rbp,rsp  → 创建栈帧\n";
    std::cout << "  lea eax,[edi+esi]      → 执行函数体\n";
    std::cout << "  pop rbp; ret           → 销毁栈帧并返回\n";
    std::cout << "栈帧结构（高地址→低地址）：调用者栈帧 | 返回地址 | 旧rbp | 局部变量... | rsp\n";
    std::cout << "一次函数调用约 5-10 个时钟周期，日常场景可忽略；游戏引擎每帧百万次的小函数\n";
    std::cout << "才需要内联消除栈帧开销。编译器 -O2 以上会自动内联小函数。\n";
}

// ---------- 7.8.2 参数传递的底层差异（文档本节为汇编讲解，打印要点） ----------
static void case_7_8_2() {
    std::cout << "\n===== 7.8.2 参数传递的底层差异 =====\n";
    std::cout << "值传递：将实参的值复制到栈上（小类型用寄存器），函数操作的是副本。\n";
    std::cout << "引用传递：传递的是地址——和指针传递生成的机器码完全相同！引用只是语法糖。\n";
    std::cout << "引用 vs 指针的语义差异：\n";
    std::cout << "  能否为空：引用不能（必须绑定对象） | 指针可以为 nullptr\n";
    std::cout << "  能否重新绑定：引用不能（绑定后固定） | 指针可以随时指向其他对象\n";
    std::cout << "  语法：引用透明，像使用原对象 | 指针需要 * 和 ->\n";
    std::cout << "  安全性：引用更高（不会空悬） | 指针更低（可能空指针）\n";
    std::cout << "Core Guidelines 建议：不可能为空用引用，可能为空或需重新绑定时用指针；\n";
    std::cout << "const T& 是只读传大对象的首选方式。\n";
}

// ---------- 7.8.3 名称修饰与函数重载（文档本节为概念讲解，打印要点） ----------
static void case_7_8_3() {
    std::cout << "\n===== 7.8.3 名称修饰与函数重载 =====\n";
    std::cout << "名称修饰（Name Mangling）：编译器把函数名和参数类型编码成唯一符号名：\n";
    std::cout << "  int add(int, int);          → _Z3addii\n";
    std::cout << "  double add(double, double); → _Z3adddd\n";
    std::cout << "  int add(int, int, int);     → _Z3addiii\n";
    std::cout << "返回类型不参与名称修饰编码，所以仅靠返回类型不能区分重载。\n";
    std::cout << "extern \"C\" 禁用名称修饰，生成与 C 兼容的符号名（编译后符号就是 add），\n";
    std::cout << "这是 C++ 调用 C 语言库（如系统 API）的必要手段。\n";
}

// ---------- 7.9 函数训练题（训练1/2/3） ----------
static void case_7_9() {
    using namespace std;
    // ---- 训练1：数学工具函数（重载 + 默认参数） ----
    cout << "\n----- 7.9 训练1：数学工具函数 ----" << endl;
    auto myAbs = [](auto x) -> auto { return x >= 0 ? x : -x; };
    auto myMax2 = [](auto a, auto b) -> auto { return a > b ? a : b; };
    auto myMax3 = [&myMax2](int a, int b, int c) -> int { return myMax2(myMax2(a, b), c); };
    auto roundTo = [](double value, int decimals = 2) -> double {
        double factor = pow(10, decimals);
        return round(value * factor) / factor;
    };

    cout << "myAbs(-5) = " << myAbs(-5) << endl;
    cout << "myAbs(-3.14) = " << myAbs(-3.14) << endl;
    cout << "myMax(3, 7) = " << myMax2(3, 7) << endl;
    cout << "myMax(3, 7, 5) = " << myMax3(3, 7, 5) << endl;
    cout << "roundTo(3.14159) = " << roundTo(3.14159) << endl;
    cout << "roundTo(3.14159, 4) = " << roundTo(3.14159, 4) << endl;
    cout << "思考：标准库已有 std::abs 和 std::max，为什么还要自己实现？" << endl;

    // ---- 训练2：Lambda 和 std::function 实现回调机制 ----
    cout << "\n----- 7.9 训练2：回调机制 ----" << endl;
    // 事件处理器：接受回调函数
    auto processData = [](const vector<int>& data, function<void(int)> callback) {
        for (int val : data) {
            callback(val);
        }
    };

    vector<int> numbers = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

    // 回调1：打印所有元素
    cout << "所有元素: ";
    processData(numbers, [](int x) { cout << x << " "; });
    cout << endl;

    // 回调2：只打印偶数
    cout << "偶数: ";
    processData(numbers, [](int x) { if (x % 2 == 0) cout << x << " "; });
    cout << endl;

    // 回调3：带状态的回调（捕获外部变量）
    int sum = 0;
    processData(numbers, [&sum](int x) { sum += x; });
    cout << "总和: " << sum << endl;

    // 回调4：使用普通函数
    processData(numbers, [](int x) {
        if (x > 5) cout << x << " 大于5" << endl;
    });
    cout << "思考：std::function 有运行时开销（类型擦除），性能关键路径用模板参数是否更好？" << endl;

    // ---- 训练3：递归 vs 迭代性能对比 ----
    cout << "\n----- 7.9 训练3：递归 vs 迭代 ----" << endl;
    int n = 40;

    auto start = chrono::high_resolution_clock::now();
    long long r1 = ch07_fibRecursive(n);
    auto end = chrono::high_resolution_clock::now();
    auto dur1 = chrono::duration_cast<chrono::milliseconds>(end - start).count();
    cout << "递归 fib(" << n << ") = " << r1 << "，耗时 " << dur1 << " ms" << endl;

    start = chrono::high_resolution_clock::now();
    long long r2 = ch07_fibIterative(n);
    end = chrono::high_resolution_clock::now();
    auto dur2 = chrono::duration_cast<chrono::milliseconds>(end - start).count();
    cout << "迭代 fib(" << n << ") = " << r2 << "，耗时 " << dur2 << " ms" << endl;
    cout << "思考：递归版本慢在哪里？如何用记忆化搜索优化？尾递归优化在 C++ 中可靠吗？" << endl;
}

// ---------- 7.10 综合思考题（文档本节无代码，打印题目） ----------
static void case_7_10() {
    std::cout << "\n===== 7.10 综合思考题 =====\n";
    std::cout << "1. 函数指针 vs Lambda vs std::function：三种可调用对象的取舍？\n"
              << "   （函数指针最轻量不能捕获状态；Lambda可捕获但类型唯一；std::function灵活但有开销）\n";
    std::cout << "2. 调用约定：Windows x64 用 rcx,rdx,r8,r9 传前4个参数，Linux x64 用 rdi,rsi,rdx,rcx,r8,r9\n"
              << "   传前6个。这种差异对跨平台编程有什么影响？\n";
    std::cout << "3. constexpr 函数可以在编译时求值（如 constexpr 阶乘）。constexpr 函数和普通函数的边界在哪里？\n";
    std::cout << "4. C++20 Concepts 对模板参数类型进行约束，它和函数重载的\"参数类型不同\"有什么区别？\n";
}

// ---------- 7.11 新手陷阱 Top 5（文档本节为表格，打印要点） ----------
static void case_7_11() {
    std::cout << "\n===== 7.11 新手陷阱 Top 5 =====\n";
    std::cout << "1. Lambda 引用捕获悬挂：[&] 捕获局部变量却让 lambda 跨作用域使用。\n";
    std::cout << "2. 不写返回类型导致重载错误：auto 推导有歧义时编译失败；显式标返回类型。\n";
    std::cout << "3. 默认参数写在定义而非声明：客户端看不到默认值；统一写在声明处。\n";
    std::cout << "4. 重载与默认参数冲突：调用 f() 既可匹配无参重载也可匹配有默认参数版本。\n";
    std::cout << "5. 形参用 T&& 但其实想要值：万能引用要配 std::forward 才正确转发。\n";
}

// ===========================================================================
// main：菜单骨架
// ===========================================================================
struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"7.1.1", "函数概念", case_7_1_1},
    {"7.1.2", "函数声明和定义", case_7_1_2},
    {"7.1.3", "函数分类（四种样式）", case_7_1_3},
    {"7.1.4", "Lambda函数", case_7_1_4},
    {"7.1.5", "综合案例：声明定义与Lambda综合", case_7_1_5},
    {"7.2.1", "值传递", case_7_2_1},
    {"7.2.2", "引用传递", case_7_2_2},
    {"7.2.3", "指针传递", case_7_2_3},
    {"7.2.4", "综合案例：三种参数传递对比", case_7_2_4},
    {"7.3", "函数返回值（引言示例）", case_7_3},
    {"7.3.1", "综合案例：函数返回值的多种方式", case_7_3_1},
    {"7.3.2", "函数占位参数", case_7_3_2},
    {"7.4.1", "函数重载案例", case_7_4_1},
    {"7.4.2", "重载注意事项", case_7_4_2},
    {"7.4.3", "综合案例：通用打印功能", case_7_4_3},
    {"7.5.1", "内联函数是什么", case_7_5_1},
    {"7.5.2", "内联函数核心原理", case_7_5_2},
    {"7.5.3", "内联函数定义", case_7_5_3},
    {"7.5.4", "内联函数特点", case_7_5_4},
    {"7.5.5", "内联函数注意事项", case_7_5_5},
    {"7.5.6", "内联函数 vs 宏", case_7_5_6},
    {"7.5.7", "内联函数场景", case_7_5_7},
    {"7.5.8", "综合案例：内联 vs 宏 vs 普通函数", case_7_5_8},
    {"7.6.1", "默认参数示例", case_7_6_1},
    {"7.6.2", "默认参数注意点", case_7_6_2},
    {"7.6.3", "综合案例：默认参数应用", case_7_6_3},
    {"7.7.1", "结构体做参数", case_7_7_1},
    {"7.7.2", "结构体做返回值", case_7_7_2},
    {"7.7.3", "结构体const场景", case_7_7_3},
    {"7.7.4", "综合案例：员工管理", case_7_7_4},
    {"7.8.1", "函数调用的栈帧机制", case_7_8_1},
    {"7.8.2", "参数传递的底层差异", case_7_8_2},
    {"7.8.3", "名称修饰与函数重载", case_7_8_3},
    {"7.9", "函数训练题", case_7_9},
    {"7.10", "综合思考题", case_7_10},
    {"7.11", "新手陷阱 Top 5", case_7_11},
};

static void ch07_printMenu(int caseCount) {
    std::cout << "\n===== 案例菜单（第7章 函数，共 " << caseCount << " 个）=====\n";
    for (int i = 0; i < caseCount; ++i) {
        std::cout << "  [" << (i + 1) << "] " << kCases[i].id
                  << "  " << kCases[i].title << "\n";
    }
    std::cout << "  输入案例编号或序号运行；a=全部运行；q=退出\n";
}

// ch07_add 的函数定义（放在后面，与 7.1.2 的声明对应；7.4.1 增加两个重载）
static int ch07_add(int a, int b) {
    return a + b;
}
static double ch07_add(double a, double b) {
    return a + b;
}
static int ch07_add(int a, int b, int c) {
    return a + b + c;
}

int main(int argc, char** argv) {
    const int caseCount = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

    // 1) 有命令行参数：与 kCases[].id 做前缀匹配，命中即运行该案例
    if (argc > 1) {
        const std::string arg = argv[1];
        for (int i = 0; i < caseCount; ++i) {
            if (arg == kCases[i].id) {
                kCases[i].fn();
                return 0;
            }
        }
        for (int i = 0; i < caseCount; ++i) {
            const std::string id = kCases[i].id;
            if (id.rfind(arg, 0) == 0) {
                kCases[i].fn();
                return 0;
            }
        }
        std::cout << "未找到案例: " << arg << "\n";
        ch07_printMenu(caseCount);
        return 1;
    }

    // 2) 无参数：交互菜单
    ch07_printMenu(caseCount);
    std::string line;
    while (true) {
        std::cout << "\n请输入案例编号/序号(a=全部运行, q=退出): " << std::flush;
        if (!std::getline(std::cin, line)) break;  // 读到 EOF → 退出
        if (line == "q") break;
        if (line == "a") {
            for (int i = 0; i < caseCount; ++i) {
                std::cout << "\n---------- 案例 " << kCases[i].id << " "
                          << kCases[i].title << " ----------\n";
                kCases[i].fn();
            }
            continue;
        }
        bool matched = false;
        {
            bool allDigits = !line.empty();
            for (char c : line) if (c < '0' || c > '9') { allDigits = false; break; }
            if (allDigits) {
                int idx = std::stoi(line);
                if (idx >= 1 && idx <= caseCount) {
                    kCases[idx - 1].fn();
                    matched = true;
                }
            }
        }
        if (!matched) {
            for (int i = 0; i < caseCount && !matched; ++i) {
                if (line == kCases[i].id) { kCases[i].fn(); matched = true; }
            }
        }
        if (!matched) {
            for (int i = 0; i < caseCount && !matched; ++i) {
                const std::string id = kCases[i].id;
                if (id.rfind(line, 0) == 0) { kCases[i].fn(); matched = true; }
            }
        }
        if (!matched) {
            std::cout << "无效输入: " << line << "\n";
            ch07_printMenu(caseCount);
        }
    }
    std::cout << "再见！\n";
    return 0;
}
