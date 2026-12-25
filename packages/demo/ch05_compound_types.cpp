// ============================================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/05.复合类型.md
// 章节标题: 第 5 章 C++ 复合类型
// 编译命令: clang++ -std=c++20 -Wall ch05_compound_types.cpp -o ch05
// 用法说明:
//   ./ch05        进交互菜单，按提示输入案例编号 / 序号 / a(全部) / q(退出)
//   ./ch05 5.4    直接跑指定案例（支持前缀匹配，如 5.5 会命中 5.5.2）
// 说明: 文档中每个带代码的案例对应一个 case_N_N_N() 函数（编号与文档小节一致）；
//       文档 5.8.4 出现两次（map 与 unordered_map 同编号），后者以 id "5.8.4b" 呈现；
//       教学中"故意写错"的危险代码一律注释掉，并在运行时说明其后果。
// ============================================================================

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <list>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

// ===========================================================================
// 5.1.2 综合案例：复合类型概览
// ===========================================================================
static void case_5_1_2() {
    using namespace std;
    cout << "\n===== 5.1.2 综合案例：复合类型概览 =====\n";

    // 枚举：表示颜色（文档中为文件级定义，这里放进函数内保持自包含）
    enum class Color { Red, Green, Blue };

    // 结构体：存储坐标
    struct Point {
        double x, y;
    };

    // 联合体：节省内存
    union Value {
        int intVal;
        float floatVal;
    };

    // 数组：相同类型元素的集合
    array<int, 5> scores = {90, 85, 78, 92, 88};
    cout << "数组 scores[0] = " << scores[0] << endl;

    // 结构体：不同类型组合
    Point p = {3.14, 2.71};
    cout << "坐标: (" << p.x << ", " << p.y << ")" << endl;

    // 枚举：命名常量
    Color c = Color::Green;
    cout << "颜色值: " << static_cast<int>(c) << endl;

    // 联合体：共享内存
    Value v;
    v.intVal = 42;
    cout << "整数值: " << v.intVal << endl;
    v.floatVal = 3.14f;
    cout << "浮点值: " << v.floatVal << endl;
}

// ===========================================================================
// 5.2.2 C风格字符串
// ===========================================================================
static void case_5_2_2() {
    using namespace std;
    cout << "\n===== 5.2.2 C风格字符串 =====\n";

    char str1[] = "hello world";
    cout << str1 << endl;
    // 注意：C风格的字符串要用双引号括起来；sizeof 会把结尾的 '\0' 也算进去
    cout << "sizeof(str1) = " << sizeof(str1) << "（含结尾'\\0'）" << endl;
}

// ===========================================================================
// 5.2.3 C++风格字符串
// ===========================================================================
static void case_5_2_3() {
    using namespace std;
    cout << "\n===== 5.2.3 C++风格字符串 =====\n";

    // 需要加入头文件 #include <string>
    string str = "hello world";
    cout << str << endl;
    cout << "str.length() = " << str.length() << endl;
}

// ===========================================================================
// 5.2.4 综合案例：C风格与C++风格字符串对比
// ===========================================================================
static void case_5_2_4() {
    using namespace std;
    cout << "\n===== 5.2.4 综合案例：C/C++风格字符串对比 =====\n";

    // 1. C风格字符串操作（容易出错）
    cout << "=== C风格字符串 ===" << endl;
    char cstr1[20] = "Hello";
    char cstr2[20] = " World";
    strcat(cstr1, cstr2);  // 拼接（需确保缓冲区足够大）
    cout << "拼接: " << cstr1 << endl;
    cout << "长度: " << strlen(cstr1) << endl;
    cout << "比较: " << strcmp("abc", "abd") << endl;  // 负数

    // 2. C++风格字符串（安全方便）
    cout << "\n=== C++风格字符串 ===" << endl;
    string s1 = "Hello";
    string s2 = " World";
    string s3 = s1 + s2;  // 直接用+拼接，自动管理内存
    cout << "拼接: " << s3 << endl;
    cout << "长度: " << s3.length() << endl;
    cout << "比较: " << (s1 < s2) << endl;  // 直接用运算符

    // 3. 互相转换
    cout << "\n=== 互相转换 ===" << endl;
    const char* fromCpp = s3.c_str();  // C++ -> C
    string fromC = cstr1;              // C -> C++
    cout << "C字符串: " << fromCpp << endl;
    cout << "C++字符串: " << fromC << endl;
}

// ===========================================================================
// 5.3.2 声明和初始化
// ===========================================================================
static void case_5_3_2() {
    using namespace std;
    cout << "\n===== 5.3.2 string 声明和初始化 =====\n";

    string str = "Hello";
    string str2("World");
    cout << "str = " << str << ", str2 = " << str2 << endl;

    // 补充几种常用初始化方式：
    string str3(3, 'x');        // "xxx"：3个重复字符
    string str4 = str + str2;   // 拷贝拼接
    cout << "string str3(3,'x') = " << str3 << ", str4 = " << str4 << endl;
}

// ===========================================================================
// 5.3.3 常用操作
// ===========================================================================
static void case_5_3_3() {
    using namespace std;
    cout << "\n===== 5.3.3 string 常用操作 =====\n";

    string str1 = "Hello";
    string str2 = "World";

    // 获取字符串长度
    cout << "Length of str1: " << str1.length() << endl;

    // 连接字符串
    string result = str1 + " " + str2;
    cout << "Concatenated string: " << result << endl;

    // 提取子字符串
    string substr = result.substr(6, 5);
    cout << "Substring: " << substr << endl;

    // 查找子字符串
    size_t pos = result.find("World");
    if (pos != string::npos) {
        cout << "Found 'World' at position: " << pos << endl;
    }
}

// ===========================================================================
// 5.3.4 字符串转换（std::string 与 C 风格字符串互转）
// ===========================================================================
static void case_5_3_4() {
    using namespace std;
    cout << "\n===== 5.3.4 字符串转换 =====\n";

    // 1. std::string 转 C 风格字符串 使用 c_str() 方法
    string str = "Hello";
    const char* cstr = str.c_str();
    cout << "C-style string: " << cstr << endl;

    // 2. C 风格字符串转 std::string 直接赋值即可
    const char* cstr2 = "Hello";
    string str2 = cstr2;
    cout << "std::string: " << str2 << endl;
}

// ===========================================================================
// 5.3.5 字符串输入
// 改编说明：文档原代码用 getline(cin, str) 等待键盘输入，为满足"案例不得等待
// 用户输入"的要求，这里用 istringstream 硬编码一行数据模拟输入，读取过程与文档一致。
// ===========================================================================
static void case_5_3_5() {
    using namespace std;
    cout << "\n===== 5.3.5 字符串输入（模拟 getline） =====\n";

    string str;
    cout << "Enter a string: ";
    istringstream input("hello world 42\n");  // 模拟键盘输入的一行
    getline(input, str); // 读取一行输入
    cout << "You entered: " << str << endl;

    cout << "\n（原案例等待键盘输入，这里以硬编码数据流模拟，便于自动运行；" << endl;
    cout << "  getline 能读取含空格的整行，而 cin >> 遇到空格就停止）" << endl;
}

// ===========================================================================
// 5.3.6 字符串输出
// ===========================================================================
static void case_5_3_6() {
    using namespace std;
    cout << "\n===== 5.3.6 字符串输出 =====\n";

    string str = "Hello World";
    cout << "String: " << str << endl;
}

// ===========================================================================
// 5.3.7 综合案例：字符串处理实战——简易文本分析器
// ===========================================================================
static void case_5_3_7() {
    using namespace std;
    cout << "\n===== 5.3.7 综合案例：简易文本分析器 =====\n";

    string text = "  Hello, World! This is a C++ string demo.  ";

    // 1. 去除首尾空格
    size_t start = text.find_first_not_of(' ');
    size_t end = text.find_last_not_of(' ');
    string trimmed = text.substr(start, end - start + 1);
    cout << "去空格: [" << trimmed << "]" << endl;

    // 2. 转小写
    string lower = trimmed;
    transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    cout << "小写: " << lower << endl;

    // 3. 统计单词数（以空格分隔）
    int wordCount = 0;
    bool inWord = false;
    for (char c : trimmed) {
        if (c == ' ') {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            wordCount++;
        }
    }
    cout << "单词数: " << wordCount << endl;

    // 4. 查找和替换
    string replaced = trimmed;
    size_t pos = replaced.find("World");
    if (pos != string::npos) {
        replaced.replace(pos, 5, "C++");
    }
    cout << "替换后: " << replaced << endl;

    // 5. 字符串与数字互转
    int num = 42;
    string numStr = to_string(num);        // int -> string
    int back = stoi(numStr);               // string -> int
    double pi = stod("3.14159");           // string -> double
    cout << "数字转换: " << numStr << " -> " << back << ", pi=" << pi << endl;
}

// ===========================================================================
// 5.4.2 数组的声明
// ===========================================================================
static void case_5_4_2() {
    using namespace std;
    cout << "\n===== 5.4.2 数组的声明 =====\n";

    int arr[5]; // 声明一个包含 5 个整数的数组
    arr[0] = 1; // 先赋两个值避免"未初始化"的未定义读取
    arr[1] = 2;
    cout << "sizeof(arr) = " << sizeof(arr) << " 字节（编译期已知总大小）" << endl;
    cout << "arr[0] = " << arr[0] << ", arr[1] = " << arr[1] << endl;

    cout << "\n不指定大小会怎样？\n";
    // int arr[];              // ❌ 编译报错：不完整类型（已注释）
    // int n; cin >> n; int arr[n]; // ❌ 标准 C++ 报错：n 是变量不是常量（已注释）
    int arrAuto[] = {1, 2, 3};  // ✅ 合法：按初始化列表自动推断大小为 3
    cout << "int arrAuto[] = {1,2,3}; -> 推断大小 " << sizeof(arrAuto) / sizeof(int) << endl;
    cout << "大小要运行时才知道？用 new int[n]（用完 delete[]）或 std::vector<int>。" << endl;
}

// ===========================================================================
// 5.4.3 数组初始化
// ===========================================================================
static void case_5_4_3() {
    using namespace std;
    cout << "\n===== 5.4.3 数组初始化 =====\n";

    // 1. 声明时初始化
    int arr1[5] = {1, 2, 3, 4, 5}; // 完全初始化
    int arr2[5] = {1, 2};          // 部分初始化，未初始化的元素为 0
    int arr3[] = {1, 2, 3, 4, 5};  // 自动推断数组大小

    cout << "arr1: ";
    for (int v : arr1) cout << v << " ";
    cout << "\narr2（部分初始化，其余补0）: ";
    for (int v : arr2) cout << v << " ";
    cout << "\narr3（自动推断大小）: ";
    for (int v : arr3) cout << v << " ";
    cout << endl;

    // 2. 后续赋值
    int arr[5];
    arr[0] = 10;
    arr[1] = 20;
    cout << "后续赋值: arr[0]=" << arr[0] << ", arr[1]=" << arr[1] << endl;
}

// ===========================================================================
// 5.4.4 访问数组元素
// ===========================================================================
static void case_5_4_4() {
    using namespace std;
    cout << "\n===== 5.4.4 访问数组元素 =====\n";

    int arr[5] = {10, 20, 30, 40, 50};
    cout << "First element: " << arr[0] << endl;
    cout << "Third element: " << arr[2] << endl;
    // arr[5] = 1;  // 越界访问！索引 0~4，越界是未定义行为（已注释）
    cout << "（arr[5] 越界访问已注释：数组索引从 0 开始，最大到 4）" << endl;
}

// ===========================================================================
// 5.4.5 多维数组
// ===========================================================================
static void case_5_4_5() {
    using namespace std;
    cout << "\n===== 5.4.5 多维数组 =====\n";

    int arr[2][3] = {{1, 2, 3}, {4, 5, 6}};

    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 3; j++) {
            cout << "arr[" << i << "][" << j << "] = " << arr[i][j] << endl;
        }
    }
}

// ===========================================================================
// 5.4.6 数组作为函数参数
// ===========================================================================
static void case_5_4_6() {
    using namespace std;
    cout << "\n===== 5.4.6 数组作为函数参数 =====\n";

    // 文档中的 printArray 函数这里改为案例内部 lambda，保持自包含
    auto printArray = [](int arr[], int size) {
        for (int i = 0; i < size; i++) {
            cout << arr[i] << " ";
        }
        cout << endl;
    };

    int arr[5] = {1, 2, 3, 4, 5};
    printArray(arr, 5); // 传递数组和大小
    cout << "（数组作参数时退化为指针，函数内 sizeof 得到的是指针大小，"
            "所以必须把大小一起传进去）" << endl;
}

// ===========================================================================
// 5.4.7 动态数组
// ===========================================================================
static void case_5_4_7() {
    using namespace std;
    cout << "\n===== 5.4.7 动态数组 =====\n";

    int* arr = new int[5]; // 动态分配一个包含 5 个整数的数组
    for (int i = 0; i < 5; i++) {
        arr[i] = i + 1;
    }
    cout << "动态数组内容: ";
    for (int i = 0; i < 5; i++) {
        cout << arr[i] << " ";
    }
    cout << endl;

    delete[] arr; // 释放动态数组（必须与 new[] 配对，漏掉会内存泄漏）
    cout << "已 delete[] 释放。" << endl;
}

// ===========================================================================
// 5.4.9 综合案例：数组的多种操作实战
// ===========================================================================
static void case_5_4_9() {
    using namespace std;
    cout << "\n===== 5.4.9 综合案例：数组的多种操作实战 =====\n";

    // 文档中的 printArray / findElement 函数这里改为案例内部 lambda，保持自包含
    auto printArray = [](const int arr[], int size) {
        for (int i = 0; i < size; ++i)
            cout << arr[i] << " ";
        cout << endl;
    };
    auto findElement = [](const int arr[], int size, int target) -> int {
        for (int i = 0; i < size; ++i) {
            if (arr[i] == target) return i;
        }
        return -1;
    };

    // 1. 一维数组基本操作
    cout << "=== 一维数组 ===" << endl;
    int arr[] = {64, 25, 12, 22, 11};
    int n = sizeof(arr) / sizeof(arr[0]);
    cout << "原数组: "; printArray(arr, n);

    sort(arr, arr + n);  // STL排序
    cout << "排序后: "; printArray(arr, n);

    int idx = findElement(arr, n, 22);
    cout << "22的位置: " << idx << endl;

    // 2. 二维数组：矩阵转置
    cout << "\n=== 矩阵转置 ===" << endl;
    int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int transposed[3][2];
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 3; ++j)
            transposed[j][i] = matrix[i][j];

    cout << "转置后:" << endl;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 2; ++j)
            cout << transposed[i][j] << " ";
        cout << endl;
    }

    // 3. 动态数组
    cout << "\n=== 动态数组 ===" << endl;
    int size = 5;
    int* dynArr = new int[size];
    for (int i = 0; i < size; ++i)
        dynArr[i] = (i + 1) * 10;
    cout << "动态数组: ";
    for (int i = 0; i < size; ++i)
        cout << dynArr[i] << " ";
    cout << endl;
    delete[] dynArr;  // 必须释放！
}

// ===========================================================================
// 5.5.2 联合体定义
// ===========================================================================
static void case_5_5_2() {
    using namespace std;
    cout << "\n===== 5.5.2 联合体定义 =====\n";

    // 定义语法与结构体类似，使用关键字 union
    union MyUnion {
        int i;
        float f;
        char c;
    };

    cout << "sizeof(MyUnion) = " << sizeof(MyUnion) << " 字节" << endl;
    cout << "（联合体所有成员共享内存，大小等于最大成员）" << endl;
}

// ===========================================================================
// 5.5.4 联合体使用
// ===========================================================================
static void case_5_5_4() {
    using namespace std;
    cout << "\n===== 5.5.4 联合体使用 =====\n";

    union MyUnion {
        int i;
        float f;
        char c;
    };

    MyUnion u;
    u.i = 10;
    cout << "u.i = " << u.i << endl; // 10

    u.f = 3.14;
    cout << "u.f = " << u.f << endl; // 3.14
    // 读取 u.i 属于类型双关：输出"不确定的值"（内存被 f 覆盖），不同平台结果可能不同
    cout << "u.i = " << u.i << " （不确定的值：内存被 f 覆盖，仅演示共享内存现象）" << endl;

    u.c = 'A';
    cout << "u.c = " << u.c << endl; // A
    cout << "u.i = " << u.i << " （不确定的值：内存被 c 覆盖）" << endl;

    cout << "（联合体同一时间只能使用一个成员，修改一个会覆盖其他成员）" << endl;
}

// ===========================================================================
// 5.5.6 匿名联合体
// ===========================================================================
static void case_5_5_6() {
    using namespace std;
    cout << "\n===== 5.5.6 匿名联合体 =====\n";

    // 匿名联合体没有名称，其成员可直接访问
    struct MyStruct {
        int type;
        union {
            int i;
            float f;
            char c;
        };
    };

    MyStruct s;
    s.type = 1;
    s.i = 10;
    cout << "s.i = " << s.i << endl;

    s.type = 2;
    s.f = 3.14;
    cout << "s.f = " << s.f << endl;

    cout << "sizeof(MyStruct) = " << sizeof(MyStruct)
         << "（type 与匿名联合体共享... 实际是并列成员，联合体只占最大成员大小）" << endl;
}

// ===========================================================================
// 5.5.9 综合案例：用联合体实现轻量级变体类型
// ===========================================================================
static void case_5_5_9() {
    using namespace std;
    cout << "\n===== 5.5.9 综合案例：联合体实现变体类型 =====\n";

    // 用枚举+联合体实现简单的Variant类型
    enum class ValueType { INT, FLOAT, CHAR };

    struct Variant {
        ValueType type;
        union {
            int intVal;
            float floatVal;
            char charVal;
        };

        void print() const {
            switch (type) {
                case ValueType::INT:
                    cout << "Int: " << intVal << endl; break;
                case ValueType::FLOAT:
                    cout << "Float: " << floatVal << endl; break;
                case ValueType::CHAR:
                    cout << "Char: " << charVal << endl; break;
            }
        }
    };

    // 文档用 {ValueType::INT, {.intVal = 42}} 聚合初始化；匿名联合体的
    // 指派初始化只有部分编译器支持，这里改为逐成员赋值，语义相同：
    Variant v1; v1.type = ValueType::INT;   v1.intVal = 42;
    Variant v2; v2.type = ValueType::FLOAT; v2.floatVal = 3.14f;
    Variant v3; v3.type = ValueType::CHAR;  v3.charVal = 'X';
    v1.print();
    v2.print();
    v3.print();

    // 2. 内存共享验证
    cout << "\n=== 内存共享 ===" << endl;
    union { int i; float f; char bytes[4]; } u;
    u.i = 0x41424344;
    cout << "int: 0x" << hex << u.i << endl;
    cout << "字节（按文档原样以字符输出，可能显示为不可见字符）: ";
    for (int k = 0; k < 4; ++k)
        cout << u.bytes[k] << " ";
    cout << endl;
    cout << "字节（十六进制更直观）: ";
    for (int k = 0; k < 4; ++k)
        cout << hex << (static_cast<int>(u.bytes[k]) & 0xFF) << " ";
    cout << dec << endl;

    // 3. 字节序检测（文档中的 isLittleEndian 函数改为 lambda）
    auto isLittleEndian = []() -> bool {
        union {
            int i;
            char c;
        } test;
        test.i = 1;
        return test.c == 1;  // 小端：低字节在低地址
    };
    cout << "\n=== 字节序 ===" << endl;
    cout << "系统字节序: " << (isLittleEndian() ? "小端" : "大端") << endl;

    // 4. 联合体大小
    cout << "\n=== 大小对比 ===" << endl;
    cout << "Variant大小: " << sizeof(Variant) << " 字节" << endl;
    cout << "union{int,float,char[4]}大小: " << sizeof(u) << " 字节" << endl;
}

// ===========================================================================
// 5.6.1 无作用域枚举
// ===========================================================================
static void case_5_6_1() {
    using namespace std;
    cout << "\n===== 5.6.1 无作用域枚举 =====\n";

    // 枚举常量在全局作用域中可见
    enum Color {
        Red,
        Green,
        Blue
    };

    Color c = Red;
    cout << "c = " << c << endl; // 0
    if (c == Red) {
        cout << "The color is Red!" << endl;
    }

    // 显式指定值
    // 说明：文档中是两个独立示例（同名 enum Color 不能在同一作用域重复定义），
    // 这里把第二个示例改名为 ColorV：
    enum ColorV {
        RedV = 1,
        GreenV = 2,
        BlueV = 4
    };
    cout << "显式指定值: RedV=" << RedV << ", GreenV=" << GreenV << ", BlueV=" << BlueV << endl;

    cout << "（无作用域枚举的常量直接暴露在外层作用域，容易命名冲突，"
            "推荐 C++11 的 enum class）" << endl;
}

// ===========================================================================
// 5.6.2 有作用域枚举
// ===========================================================================
static void case_5_6_2() {
    using namespace std;
    cout << "\n===== 5.6.2 有作用域枚举 =====\n";

    // C++11 引入 enum class，枚举常量在枚举的作用域内可见，避免命名冲突
    enum class Color {
        Red,
        Green,
        Blue
    };

    Color c = Color::Red;
    cout << "c = " << static_cast<int>(c) << endl; // 0

    if (c == Color::Red) {
        cout << "The color is Red!" << endl;
    }
    cout << "（enum class 不能隐式转 int，必须 static_cast 显式转换）" << endl;
}

// ===========================================================================
// 5.6.3 枚举底层类型
// ===========================================================================
static void case_5_6_3() {
    using namespace std;
    cout << "\n===== 5.6.3 枚举底层类型 =====\n";

    // 默认底层类型是 int，但可以显式指定其他整数类型
    enum class Color : char {
        Red = 'R',
        Green = 'G',
        Blue = 'B'
    };

    Color c = Color::Red;
    cout << "c = " << static_cast<char>(c) << endl; // R
    cout << "sizeof(Color) = " << sizeof(Color) << " 字节（底层类型指定为 char，节省内存）" << endl;
}

// ===========================================================================
// 5.6.7 综合案例：用枚举实现状态机
// ===========================================================================
static void case_5_6_7() {
    using namespace std;
    cout << "\n===== 5.6.7 综合案例：枚举状态机 =====\n";

    // 有作用域枚举：交通灯状态
    enum class TrafficLight : int { Red = 0, Yellow = 1, Green = 2 };

    // 枚举转字符串（文档函数改为 lambda）
    auto toString = [](TrafficLight light) -> string {
        switch (light) {
            case TrafficLight::Red:    return "红灯(停)";
            case TrafficLight::Yellow: return "黄灯(注意)";
            case TrafficLight::Green:  return "绿灯(行)";
        }
        return "未知";
    };

    // 状态转换
    auto nextState = [](TrafficLight current) -> TrafficLight {
        int next = (static_cast<int>(current) + 1) % 3;
        return static_cast<TrafficLight>(next);
    };

    // 无作用域枚举的命名冲突演示：
    // 文档用 namespace Direction { enum Dir {...}; } 包裹来避免冲突，
    // 但函数内部无法定义 namespace，这里用 enum class 达成同样的隔离效果：
    enum class Dir { Up, Down, Left, Right };
    // 有作用域枚举不会冲突：
    enum class Color { Red, Green, Blue };
    // TrafficLight::Red 和 Color::Red 不冲突！

    // 1. 状态机模拟
    cout << "=== 交通灯状态机 ===" << endl;
    TrafficLight light = TrafficLight::Red;
    for (int i = 0; i < 6; ++i) {
        cout << "当前: " << toString(light) << endl;
        light = nextState(light);
    }

    // 2. 类型安全演示
    cout << "\n=== 类型安全 ===" << endl;
    Color c = Color::Red;
    // if (c == TrafficLight::Red) {}  // 编译错误！不同枚举类型不能比较（已注释）
    // int n = c;                      // 编译错误！不能隐式转int（已注释）
    int n = static_cast<int>(c);       // 必须显式转换
    cout << "Color::Red = " << n << endl;
    cout << "Dir 有 " << sizeof(Dir) << " 字节（示例，未参与比较）" << endl;

    // 3. 指定底层类型节省内存
    cout << "\n=== 底层类型 ===" << endl;
    cout << "TrafficLight大小: " << sizeof(TrafficLight) << " 字节" << endl;
}

// ===========================================================================
// 5.7.2 结构体创建
// ===========================================================================
static void case_5_7_2() {
    using namespace std;
    cout << "\n===== 5.7.2 结构体创建 =====\n";

    // 结构体定义 + 定义结构体时顺便创建变量（创建方式3）
    struct student {
        // 成员列表
        string name;  // 姓名
        int age;      // 年龄
        int score;    // 分数
    } stu3; // 结构体变量创建方式3

    // 结构体变量创建方式1
    struct student stu1; // struct 关键字可以省略
    stu1.name = "张三";
    stu1.age = 18;
    stu1.score = 100;
    cout << "姓名：" << stu1.name << " 年龄：" << stu1.age << " 分数：" << stu1.score << endl;

    // 结构体变量创建方式2
    struct student stu2 = { "李四", 19, 60 };
    cout << "姓名：" << stu2.name << " 年龄：" << stu2.age << " 分数：" << stu2.score << endl;

    // 结构体变量创建方式3
    stu3.name = "王五";
    stu3.age = 18;
    stu3.score = 80;
    cout << "姓名：" << stu3.name << " 年龄：" << stu3.age << " 分数：" << stu3.score << endl;
}

// ===========================================================================
// 5.7.3 结构体与函数
// ===========================================================================
static void case_5_7_3() {
    using namespace std;
    cout << "\n===== 5.7.3 结构体与函数 =====\n";

    struct Student {
        string name;
        int age;
        int score;
    };

    // 文档中的三个函数这里改为案例内部 lambda，保持自包含
    // 1. 值传递：拷贝一份，不修改原数据
    auto printStudent = [](Student stu) {
        cout << "姓名：" << stu.name << " 年龄：" << stu.age << " 分数：" << stu.score << endl;
    };
    // 2. 引用传递：直接操作原数据，避免拷贝开销
    auto birthday = [](Student& stu) {
        stu.age += 1;
    };
    // 3. 地址传递：通过指针修改原数据
    auto changeScore = [](Student* stu, int newScore) {
        stu->score = newScore;
    };

    Student stu = {"张三", 18, 95};
    printStudent(stu);         // 值传递
    birthday(stu);             // 引用传递：stu.age 变为 19
    changeScore(&stu, 90);     // 地址传递：stu.score 变为 90
    printStudent(stu);

    cout << "\n传递方式对照：值传递(拷贝,不改原数据) / 引用传递(改原数据,无拷贝) / "
            "地址传递(指针改原数据) / const引用(只读且高效)" << endl;
}

// ===========================================================================
// 5.7.4 结构体数组
// ===========================================================================
static void case_5_7_4() {
    using namespace std;
    cout << "\n===== 5.7.4 结构体数组 =====\n";

    struct Student {
        string name;
        int score;
    };

    Student students[3] = {
        {"Alice", 90},
        {"Bob", 85},
        {"Charlie", 95}
    };

    for (int i = 0; i < 3; i++) {
        cout << "Name: " << students[i].name << ", Score: " << students[i].score << endl;
    }
}

// ===========================================================================
// 5.7.5 结构体嵌套
// ===========================================================================
static void case_5_7_5() {
    using namespace std;
    cout << "\n===== 5.7.5 结构体嵌套 =====\n";

    // 学生结构体定义
    struct student {
        // 成员列表
        string name;  // 姓名
        int age;      // 年龄
        int score;    // 分数
    };

    // 教师结构体定义（内嵌学生结构体）
    struct teacher {
        // 成员列表
        int id;        // 职工编号
        string name;   // 教师姓名
        int age;       // 教师年龄
        struct student stu; // 子结构体 学生
    };

    struct teacher t1;
    t1.id = 10000;
    t1.name = "老王";
    t1.age = 40;
    t1.stu.name = "张三";
    t1.stu.age = 18;
    t1.stu.score = 100;
    cout << "教师 职工编号： " << t1.id << " 姓名： " << t1.name << " 年龄： " << t1.age << endl;
    cout << "辅导学员 姓名： " << t1.stu.name << " 年龄：" << t1.stu.age
         << " 考试分数： " << t1.stu.score << endl;
}

// ===========================================================================
// 5.7.6 结构体案例：老师带学生
// ===========================================================================
static void case_5_7_6() {
    using namespace std;
    cout << "\n===== 5.7.6 结构体案例：老师带学生 =====\n";

    struct Student {
        string name;
        int score;
    };
    struct Teacher {
        string name;
        Student sArray[5];
    };

    // 文档中的函数这里改为案例内部 lambda，保持自包含
    auto allocateSpace = [](Teacher tArray[], int len) {
        string nameSeed = "ABCDE";
        for (int i = 0; i < len; i++) {
            tArray[i].name = "教师" + string(1, nameSeed[i]);
            for (int j = 0; j < 5; j++) {
                tArray[i].sArray[j].name = "学生" + string(1, nameSeed[j]);
                tArray[i].sArray[j].score = rand() % 61 + 40;
            }
        }
    };

    auto printTeachers = [](Teacher tArray[], int len) {
        for (int i = 0; i < len; i++) {
            cout << tArray[i].name << endl;
            for (int j = 0; j < 5; j++) {
                cout << "\t姓名：" << tArray[i].sArray[j].name
                     << " 分数：" << tArray[i].sArray[j].score << endl;
            }
        }
    };

    srand(static_cast<unsigned int>(time(nullptr)));  // 随机种子
    Teacher tArray[3];
    int len = sizeof(tArray) / sizeof(Teacher);
    allocateSpace(tArray, len);
    printTeachers(tArray, len);
}

// ===========================================================================
// 5.7.7 综合案例：用结构体构建通讯录系统
// ===========================================================================
static void case_5_7_7() {
    using namespace std;
    cout << "\n===== 5.7.7 综合案例：通讯录系统 =====\n";

    const int MAX_CONTACTS = 100;

    struct Contact {
        string name;
        string phone;
        int age;
    };

    struct AddressBook {
        Contact contacts[MAX_CONTACTS];
        int count = 0;

        // 添加联系人
        bool add(const string& name, const string& phone, int age) {
            if (count >= MAX_CONTACTS) return false;
            contacts[count++] = {name, phone, age};
            return true;
        }

        // 查找联系人
        int find(const string& name) const {
            for (int i = 0; i < count; ++i) {
                if (contacts[i].name == name) return i;
            }
            return -1;
        }

        // 删除联系人
        bool remove(const string& name) {
            int idx = find(name);
            if (idx == -1) return false;
            contacts[idx] = contacts[--count];  // 用最后一个填充
            return true;
        }

        // 打印所有联系人
        void printAll() const {
            cout << "--- 通讯录 (" << count << "人) ---" << endl;
            for (int i = 0; i < count; ++i) {
                cout << "  " << contacts[i].name
                     << " | " << contacts[i].phone
                     << " | " << contacts[i].age << "岁" << endl;
            }
        }
    };

    AddressBook book;
    book.add("张三", "13800000001", 25);
    book.add("李四", "13800000002", 30);
    book.add("王五", "13800000003", 28);
    book.printAll();

    cout << "\n查找李四: ";
    int idx = book.find("李四");
    if (idx >= 0)
        cout << "找到！电话: " << book.contacts[idx].phone << endl;

    cout << "\n删除李四后:" << endl;
    book.remove("李四");
    book.printAll();
}

// ===========================================================================
// 5.8.1 vector
// ===========================================================================
static void case_5_8_1() {
    using namespace std;
    cout << "\n===== 5.8.1 vector =====\n";

    // 动态数组，支持随机访问
    vector<int> vec = {1, 2, 3, 4, 5};
    vec.push_back(6); // 添加元素
    for (int i : vec) {
        cout << i << " "; // 输出: 1 2 3 4 5 6
    }
    cout << endl;
}

// ===========================================================================
// 5.8.2 list
// ===========================================================================
static void case_5_8_2() {
    using namespace std;
    cout << "\n===== 5.8.2 list =====\n";

    // 双向链表，支持高效插入和删除
    list<int> lst = {1, 2, 3, 4, 5};
    lst.push_front(0); // 在头部添加元素
    for (int i : lst) {
        cout << i << " "; // 输出: 0 1 2 3 4 5
    }
    cout << endl;
}

// ===========================================================================
// 5.8.4 map
// ===========================================================================
static void case_5_8_4() {
    using namespace std;
    cout << "\n===== 5.8.4 map =====\n";

    // 键值对容器，基于红黑树实现，按键排序
    map<string, int> ageMap;

    // 插入元素
    ageMap["Alice"] = 25;
    ageMap["Bob"] = 30;
    ageMap.insert(make_pair("Charlie", 35));

    // 访问元素
    cout << "Alice's age: " << ageMap["Alice"] << endl;
    cout << "Bob's age: " << ageMap.at("Bob") << endl;

    // 查找元素
    auto it = ageMap.find("Charlie");
    if (it != ageMap.end()) {
        cout << "Charlie's age: " << it->second << endl;
    } else {
        cout << "Charlie not found" << endl;
    }

    // 删除元素
    ageMap.erase("Bob");

    // 遍历 map（按键自动升序排列）
    for (const auto& pair : ageMap) {
        cout << "Key: " << pair.first << ", Value: " << pair.second << endl;
    }
}

// ===========================================================================
// 5.8.4b unordered_map
//（文档目录与正文把 map 和 unordered_map 都编号为 5.8.4，为避免菜单 id 冲突，
//  unordered_map 的案例以 id "5.8.4b" 呈现）
// ===========================================================================
static void case_5_8_4b() {
    using namespace std;
    cout << "\n===== 5.8.4b unordered_map =====\n";

    // 基于哈希表的键值对容器，查找效率高（遍历顺序不确定）
    unordered_map<string, int> um;
    um["Alice"] = 25;
    um["Bob"] = 30;
    for (const auto& pair : um) {
        cout << pair.first << ": " << pair.second << endl;
    }
}

// ===========================================================================
// 5.8.5 array
// ===========================================================================
static void case_5_8_5() {
    using namespace std;
    cout << "\n===== 5.8.5 array =====\n";

    array<int, 5> arr = {1, 2, 3, 4, 5};

    // 文档用 int i 与 arr.size() 比较，会触发有符号/无符号比较告警，
    // 这里改为 size_t，语义相同：
    for (size_t i = 0; i < arr.size(); i++) {
        cout << arr[i] << " ";
    }
    cout << endl;
}

// ===========================================================================
// 5.8.6 综合案例：用STL容器实现学生成绩管理
// ===========================================================================
static void case_5_8_6() {
    using namespace std;
    cout << "\n===== 5.8.6 综合案例：STL容器与学生成绩管理 =====\n";

    // 1. vector：动态数组存储成绩
    cout << "=== vector ===" << endl;
    vector<int> scores = {85, 92, 78, 96, 88};
    scores.push_back(90);  // 添加
    sort(scores.begin(), scores.end());
    for (int s : scores) cout << s << " ";
    cout << endl;

    // 2. map：姓名->成绩的映射
    cout << "\n=== map ===" << endl;
    map<string, int> gradeBook;
    gradeBook["张三"] = 92;
    gradeBook["李四"] = 85;
    gradeBook["王五"] = 96;
    for (const auto& [name, score] : gradeBook) {
        cout << name << ": " << score << endl;
    }

    // 3. list：频繁插入删除
    cout << "\n=== list ===" << endl;
    list<string> waitlist = {"学生A", "学生B", "学生C"};
    waitlist.push_front("学生VIP");  // 头部插入O(1)
    auto it = find(waitlist.begin(), waitlist.end(), "学生B");
    waitlist.insert(it, "学生插队");  // 中间插入O(1)
    for (const auto& s : waitlist) cout << s << " -> ";
    cout << "end" << endl;

    // 4. array：固定大小数组
    cout << "\n=== array ===" << endl;
    array<int, 5> fixed = {10, 20, 30, 40, 50};
    cout << "大小: " << fixed.size() << ", 首元素: " << fixed.front() << endl;

    // 5. 容器选择建议
    cout << "\n=== 容器选择 ===" << endl;
    cout << "随机访问多 -> vector" << endl;
    cout << "频繁插删   -> list" << endl;
    cout << "键值查找   -> map/unordered_map" << endl;
    cout << "固定大小   -> array" << endl;
}

// ===========================================================================
// 5.9.1 练习题：数组冒泡排序
// ===========================================================================
static void case_5_9_1() {
    using namespace std;
    cout << "\n===== 5.9.1 数组冒泡排序 =====\n";

    // 将数组 { 4,2,8,0,5,7,1,3,9 } 进行升序排序
    int arr[9] = {4, 2, 8, 0, 5, 7, 1, 3, 9};
    for (int i = 0; i < 9 - 1; i++) {
        for (int j = 0; j < 9 - 1 - i; j++) {
            if (arr[j] > arr[j + 1]) {
                int temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
            }
        }
    }
    cout << "排序结果: ";
    for (int i = 0; i < 9; i++) {
        cout << arr[i] << " ";
    }
    cout << endl;
}

// ===========================================================================
// 5.9.2 练习题：数组成绩统计
// ===========================================================================
static void case_5_9_2() {
    using namespace std;
    cout << "\n===== 5.9.2 数组成绩统计 =====\n";

    // 三名同学（张三，李四，王五）的语文/数学/英语成绩，分别输出总成绩
    int scores[3][3] =
        {
            {100, 100, 100},
            {90,  50,  100},
            {60,  70,  80},
        };
    string names[3] = {"张三", "李四", "王五"};
    for (int i = 0; i < 3; i++) {
        int sum = 0;
        for (int j = 0; j < 3; j++) {
            sum += scores[i][j];
        }
        cout << names[i] << "同学总成绩为： " << sum << endl;
    }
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
    {"5.1.2",  "综合案例：复合类型概览",              case_5_1_2},
    {"5.2.2",  "C风格字符串",                        case_5_2_2},
    {"5.2.3",  "C++风格字符串",                      case_5_2_3},
    {"5.2.4",  "综合案例：C/C++风格字符串对比",       case_5_2_4},
    {"5.3.2",  "string 声明和初始化",                case_5_3_2},
    {"5.3.3",  "string 常用操作",                    case_5_3_3},
    {"5.3.4",  "字符串转换",                          case_5_3_4},
    {"5.3.5",  "字符串输入（模拟getline）",           case_5_3_5},
    {"5.3.6",  "字符串输出",                          case_5_3_6},
    {"5.3.7",  "综合案例：简易文本分析器",            case_5_3_7},
    {"5.4.2",  "数组的声明",                          case_5_4_2},
    {"5.4.3",  "数组初始化",                          case_5_4_3},
    {"5.4.4",  "访问数组元素",                        case_5_4_4},
    {"5.4.5",  "多维数组",                            case_5_4_5},
    {"5.4.6",  "数组作为函数参数",                    case_5_4_6},
    {"5.4.7",  "动态数组",                            case_5_4_7},
    {"5.4.9",  "综合案例：数组的多种操作实战",         case_5_4_9},
    {"5.5.2",  "联合体定义",                          case_5_5_2},
    {"5.5.4",  "联合体使用",                          case_5_5_4},
    {"5.5.6",  "匿名联合体",                          case_5_5_6},
    {"5.5.9",  "综合案例：联合体实现变体类型",         case_5_5_9},
    {"5.6.1",  "无作用域枚举",                        case_5_6_1},
    {"5.6.2",  "有作用域枚举",                        case_5_6_2},
    {"5.6.3",  "枚举底层类型",                        case_5_6_3},
    {"5.6.7",  "综合案例：枚举状态机",                case_5_6_7},
    {"5.7.2",  "结构体创建",                          case_5_7_2},
    {"5.7.3",  "结构体与函数",                        case_5_7_3},
    {"5.7.4",  "结构体数组",                          case_5_7_4},
    {"5.7.5",  "结构体嵌套",                          case_5_7_5},
    {"5.7.6",  "结构体案例：老师带学生",              case_5_7_6},
    {"5.7.7",  "综合案例：通讯录系统",                case_5_7_7},
    {"5.8.1",  "vector",                              case_5_8_1},
    {"5.8.2",  "list",                                case_5_8_2},
    {"5.8.4",  "map",                                 case_5_8_4},
    {"5.8.4b", "unordered_map（文档编号重复，加b）",   case_5_8_4b},
    {"5.8.5",  "array",                               case_5_8_5},
    {"5.8.6",  "综合案例：STL容器与学生成绩管理",      case_5_8_6},
    {"5.9.1",  "练习题：数组冒泡排序",                case_5_9_1},
    {"5.9.2",  "练习题：数组成绩统计",                case_5_9_2},
};

static const int kCaseCount = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

static void printMenu() {
    std::cout << "\n===== 第 5 章 复合类型 · 案例菜单 =====\n";
    for (int i = 0; i < kCaseCount; ++i) {
        std::cout << "  [" << (i + 1) << "] " << kCases[i].id
                  << "  " << kCases[i].title << "\n";
    }
    std::cout << "请输入案例编号(如 5.4)、序号、a(全部运行)、q(退出): ";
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
    // 2) 前缀匹配 id（如输入 5.5 命中第一个以 5.5 开头的案例）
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
