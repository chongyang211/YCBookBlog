/*
 * 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/08.指针引用.md
 * 章节标题: 第 8 章 C++ 指针引用
 * 编译命令: clang++ -std=c++20 -Wall ch08_pointer_reference.cpp -o ch08
 * 用法说明:
 *   ./ch08          进交互菜单（输入案例编号或序号运行，a=全部运行，q=退出）
 *   ./ch08 8.1.5    直接运行指定案例（支持前缀匹配，如 ./ch08 8.9）
 *
 * 说明：
 *   1. 每个文档小节对应一个 case_x_y_z() 函数，编号与文档小节一致
 *      （文档没有 8.7 小节，照实编排）；纯概念/表格类小节打印要点说明。
 *   2. "故意写错"的危险示例（野指针解引用、空指针解引用、返回局部变量地址/引用、
 *      const_cast 修改常量等）一律注释掉危险行，运行时打印"打开会发生什么"。
 *   3. 文档 8.3.5 / 8.8.3 的自定义 swap 与 std::swap 同名，改名为 mySwap。
 *   4. 所有真正执行的代码都是安全的；案例数据一律硬编码。
 */

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <stdexcept>

// ===========================================================================
// 案例函数
// ===========================================================================

// ---------- 8.1.1 什么是指针（概念说明 + 小演示） ----------
static void case_8_1_1() {
    std::cout << "\n===== 8.1.1 什么是指针 =====\n";
    std::cout << "一句话：指针就是\"地址\"——它记的是\"数据住在哪儿\"，而不是数据本身。\n";
    std::cout << "内存是一栋大楼，每个字节都是一间房，都有门牌号（十六进制，如 0x7ffd4c8e9a1c）。\n";
    std::cout << "  普通变量：房间里装的是数据（比如数字 10）\n";
    std::cout << "  指针变量：房间里记的是别人的门牌号\n";
    std::cout << "拿到地址就能顺着它找到数据，读它、改它——这叫间接访问（解引用）。\n";
    std::cout << "传大对象、动态内存、链表/树等数据结构，全都建立在\"拿到地址隔空操作数据\"之上。\n";

    // 小演示：同一份数据，普通变量装值，指针记地址
    int a = 10;
    int* p = &a;
    std::cout << "\n小演示：a = " << a << "（普通变量装数据），p = " << p
              << "（指针记地址），*p = " << *p << "（解引用取回数据）\n";
}

// ---------- 8.1.2 指针声明（概念说明） ----------
static void case_8_1_2() {
    std::cout << "\n===== 8.1.2 指针声明 =====\n";
    std::cout << "语法只有一句： 数据类型 * 指针变量名;   例如 int* p;\n";
    std::cout << "三个组成部分（以 int* p 为例）：\n";
    std::cout << "  数据类型：指针指向的变量是什么类型 → int，p 记的是某个 int 的地址\n";
    std::cout << "  *        ：星号，标记\"这是个指针变量\"\n";
    std::cout << "  指针变量名：变量名字 → p\n";
    // int* p;
    // int是类型，*是标记为指针，p是指变量名称
}

// ---------- 8.1.3 指针初始化 ----------
static void case_8_1_3() {
    std::cout << "\n===== 8.1.3 指针初始化 =====\n";
    using namespace std;
    // 初始化的几种写法：
    int a = 10;
    int* p1 = &a;        // 推荐：定义的同时就初始化，指向已有变量
    int* p2 = nullptr;   // 暂时不知道指向谁：初始化为空指针（C++11 推荐）
    int* p3 = 0;         // 老写法：0 也表示空指针，但容易和整数 0 混淆
    // int* p4;          // ❌ 危险！未初始化，值是随机的，这就是野指针
    // *p4 = 10;         // 若打开：向随机地址写入 → 大概率 SIGSEGV 崩溃（段错误）
    (void)p2;
    (void)p3;
    cout << "野指针警告：未初始化的指针 p4 指向随机地址，解引用 *p4 会访问未知内存，" << endl;
    cout << "通常直接 SIGSEGV 崩溃，危险代码已注释。" << endl << endl;

    // 文档示例 main 代码
    // 1、指针的定义与初始化（推荐：定义的同时就初始化）
    // 2、打印地址
    cout << "a的地址: " << &a << endl;     // 每次运行可能不同（虚拟地址随机化）
    cout << "p保存的地址: " << p1 << endl; // 与上一行完全相同
    // 3、指针的使用：通过 * 操作指针指向的内存（解引用）
    cout << "*p = " << *p1 << endl;        // 10
    // 4、通过指针修改它所指向的内存
    *p1 = 20;
    cout << "修改后 a = " << a << endl;    // a 被改为 20
    // 注意：只有字面量 0 和 nullptr 能直接赋给指针，int* p = 42; 是编译错误。
}

// ---------- 8.1.4 指针与普通变量 ----------
static void case_8_1_4() {
    std::cout << "\n===== 8.1.4 指针与普通变量 =====\n";
    using namespace std;
    // 对比演示：同一份数据，普通变量装"数据值"，指针变量记"地址"
    int a = 10;
    int* p = &a;
    cout << "对比项一（存放的内容）：" << endl;
    cout << "  普通变量 a 存的是数据值：" << a << endl;
    cout << "  指针变量 p 存的是地址  ：" << p << "（每次运行可能不同）" << endl;
    cout << "  指针 *p 的使用  ：" << *p << "（直接打印指针值）" << endl;

    cout << "\n对比项二（占用空间）：" << endl;
    cout << "  sizeof(int)  = " << sizeof(int) << " 字节（随类型而定）" << endl;
    cout << "  sizeof(int*) = " << sizeof(int*) << " 字节（固定：32 位 4 字节 / 64 位 8 字节）" << endl;
    cout << "  sizeof(a)  = " << sizeof(a) << " 字节（随类型而定）" << endl;
    cout << "  sizeof(p)  = " << sizeof(p) << " 字节（随类型而定）" << endl;
    cout << "  sizeof(p)  = " << sizeof(*p) << " 字节（随类型而定）" << endl;

    cout << "\n对比项三（特有操作）：" << endl;
    cout << "  普通变量：直接读写数据本身，无特有操作" << endl;
    cout << "  指针变量：用 *p 解引用，读写它所指向的那块内存" << endl;
    *p = 20;
    cout << "  演示：执行 *p = 20 后，a = " << a << "（顺着地址隔空改到了 a）" << endl;

    cout << "\n小结：& 取地址 → 指针变量记录地址 → *p 解引用操作那块内存。" << endl;
}

// ---------- 8.1.5 指针占用空间 ----------
static void case_8_1_5() {
    std::cout << "\n===== 8.1.5 指针占用空间 =====\n";
    using namespace std;
    // 改编说明：原文末行 cout << ... << endl;\ 多了一个反斜杠，已修正
    int a = 10;
    int* p;
    p = &a;  // 指针指向数据a的地址

    cout << *p << endl;             // 10
    cout << sizeof(p) << endl;      // 8（64位平台）
    cout << sizeof(char*) << endl;  // 8
    cout << sizeof(float*) << endl; // 8
    cout << sizeof(double*) << endl;// 8
    // 指针大小取决于编译器和操作系统的位数：
    // 32 位系统指针通常 4 字节；64 位系统通常 8 字节。
}

// ---------- 8.1.6 指针宽度跟平台走（概念说明 + 平台演示） ----------
static void case_8_1_6() {
    std::cout << "\n===== 8.1.6 指针宽度跟平台走 =====\n";
    std::cout << "指针变量里存的是地址，本质是一个整数，宽度取决于平台的地址宽度：\n";
    std::cout << "  32 位：地址宽度 32bit，指针 4 字节，可寻址 2^32 = 4GB\n";
    std::cout << "  64 位：地址宽度 64bit，指针 8 字节，理论 2^64，实际常用 48bit（256TB）\n";
    std::cout << "指针只记门牌号，不关心房间里住的是什么，int*/double*/char* 一律一样宽。\n\n";
    std::cout << "常见数据模型：LP64(Linux/macOS 64位: int4 long8 ptr8)、LLP64(Windows 64位: int4 long4 ptr8)、\n";
    std::cout << "ILP32(32位: int4 long4 ptr4)。\n";
    // 当前平台的实测
    std::cout << "当前平台实测: sizeof(int)=" << sizeof(int)
              << ", sizeof(long)=" << sizeof(long)
              << ", sizeof(int*)=" << sizeof(int*)
              << ", sizeof(double)=" << sizeof(double) << "\n";
}

// ---------- 8.1.7 结构体大小跟着变 ----------
static void case_8_1_7() {
    std::cout << "\n===== 8.1.7 结构体大小跟着变 =====\n";
    using namespace std;
    struct Task {
        char name[32];  // 32字节
        double weight;  // 8字节
        int times;      // 4字节
        Task* next;     // 指针成员，64位8字节 / 32位4字节
    };
    Task t{};
    (void)t;        // 故意弃值：消除 unused variable 警告，原理见正文 8.1.8
    cout << "sizeof(Task) = " << sizeof(Task) << endl;          // 56
    cout << "文档说明：64 位平台输出 56（name[32] + weight[8] + times[4] + 填充4 + next[8]），" << endl;
    cout << "          32 位平台输出 48（指针只有 4 字节，对齐要求也降为 4，无需填充）。" << endl;

    // 追问：再增加一个成员，还会是 56 和 48 吗？
    struct TaskWithFlag {
        char name[32];
        double weight;
        int times;
        TaskWithFlag* next;
        int flag;     // 新增成员，这个是4个字节
    };
    cout << "sizeof(TaskWithFlag) = " << sizeof(TaskWithFlag) << endl;          // 64
    cout << "64 位：flag 接在 56-59，总大小凑成 8 的倍数 → 64；" << endl;
    cout << "32 位：flag 接在 48-51，对齐值 4 无需补 → 52（Windows 32 位 double 按 8 对齐则是 56）。" << endl;
    cout << "规律：加成员只会更大不会变小；最终大小向上取整到对齐值的倍数。" << endl;
    cout << "实践建议：跨平台别 memcpy 整个结构体落盘/走网络；用 sizeof 判断；" << endl;
    cout << "二进制协议用定宽类型（int32_t/uint64_t）逐字段序列化；#pragma pack(1) 慎用。" << endl;

    // // 只要结构体里含指针成员，整个结构体的大小就会随平台变化
    // struct Task {
    //     char name[32];  // 32 字节，固定
    //     double weight;  // 8 字节
    //     int times;      // 4 字节
    //     Task* next;     // 指针成员：64 位 8 字节 / 32 位 4 字节
    // };
    // Task t{};
    // (void)t;
    // cout << "sizeof(Task) = " << sizeof(Task) << endl;
    // cout << "文档说明：64 位平台输出 56（name[32] + weight[8] + times[4] + 填充4 + next[8]），" << endl;
    // cout << "          32 位平台输出 48（指针只有 4 字节，对齐要求也降为 4，无需填充）。" << endl;
    //
    // // 追问：再增加一个成员，还会是 56 和 48 吗？
    // struct TaskWithFlag {
    //     char name[32];
    //     double weight;
    //     int times;
    //     TaskWithFlag* next;
    //     int flag;     // 新增成员
    // };
    // TaskWithFlag t2{};
    // (void)t2;
    // cout << "加一个 int flag 后 sizeof = " << sizeof(TaskWithFlag) << endl;
    // cout << "64 位：flag 接在 56-59，总大小凑成 8 的倍数 → 64；" << endl;
    // cout << "32 位：flag 接在 48-51，对齐值 4 无需补 → 52（Windows 32 位 double 按 8 对齐则是 56）。" << endl;
    // cout << "规律：加成员只会更大不会变小；最终大小向上取整到对齐值的倍数。" << endl;
    // cout << "实践建议：跨平台别 memcpy 整个结构体落盘/走网络；用 sizeof 判断；" << endl;
    // cout << "二进制协议用定宽类型（int32_t/uint64_t）逐字段序列化；#pragma pack(1) 慎用。" << endl;
}

// ---------- 8.1.9 综合案例：指针的声明、初始化与基本操作 ----------
static void case_8_1_9() {
    std::cout << "\n===== 8.1.9 综合案例：指针声明初始化与基本操作 =====\n";
    using namespace std;
    // 1.指针初始化
    int a = 42;
    int *p1 = &a;    // 指针变量，p1 存储的是 a 的地址
    int *p2 = nullptr;    // 空指针
    cout << "=== 指针基础 ===" << endl;
    cout << "a的值: " << a << endl;
    cout << "a的地址: " << &a << endl;
    cout << "p1存储的地址: " << p1 << endl;
    cout << "p1指向的值: " << *p1 << endl;
    cout << "p2存储的地址: " << p2 << endl;          // 空指针 这里地址是0
    // cout << "p2指向的值: " << *p2 << endl;       // zsh: segmentation fault

    //2.通过指针修改值

}

// ---------- 8.1.9 综合案例：指针的声明、初始化与基本操作 ----------
void case_8_1_91() {
    std::cout << "\n===== 8.1.9 综合案例：指针声明初始化与基本操作 =====\n";
    using namespace std;
    // 1. 指针的声明和初始化
    int a = 42;        // 普通 int 变量：存的是值
    int* p1 = &a;      // 指针变量：存的是 a 的地址
    int* p2 = nullptr; // 空指针（安全初始化）

    cout << "=== 指针基础 ===" << endl;
    cout << "a的值: " << a << endl;
    cout << "a的地址: " << &a << endl;
    cout << "p1存储的地址: " << p1 << endl;
    cout << "p1指向的值: " << *p1 << endl;

    // 2. 通过指针修改值
    *p1 = 100;
    cout << "\n修改后a的值: " << a << endl;  // 100

    // 3. 指针的大小（与类型无关）
    cout << "\n=== 指针大小 ===" << endl;
    cout << "int*:    " << sizeof(int*) << " 字节" << endl;
    cout << "double*: " << sizeof(double*) << " 字节" << endl;
    cout << "char*:   " << sizeof(char*) << " 字节" << endl;

    // 4. 空指针检查
    cout << "\n=== 空指针检查 ===" << endl;
    if (p2 == nullptr) {
        cout << "p2是空指针，不能解引用" << endl;
    }
    // *p2 = 10;  // 危险！解引用空指针会崩溃（SIGSEGV，段错误）

    // 5. 野指针的危险
    cout << "\n=== 野指针警告 ===" << endl;
    // int* wild;    // 未初始化！指向未知地址（野指针）
    // *wild = 10;   // 极其危险！未定义行为——通常直接 SIGSEGV 崩溃
    cout << "永远不要使用未初始化的指针！（野指针解引用的危险代码已注释）" << endl;
}

// ---------- 8.2.1 取地址运算符& ----------
static void case_8_2_1() {
    std::cout << "\n===== 8.2.1 取地址运算符& =====\n";
    using namespace std;
    int num = 10;
    int* ptr = &num;  // ptr 保存 num 的地址

    cout << "原理：" << endl;
    cout << "  &num 拿到的是 num 的门牌号（首字节地址），必须存进同类型的指针；" << endl;
    cout << "  取地址是编译期算出来的（底层一条 lea 指令，不读内存），所以取地址永远安全；" << endl;
    cout << "  打印出来的十六进制数每次运行可能不同（系统随机化栈起始地址）。" << endl << endl;

    cout << &num << endl;   // 0x7ffd4c8e9a1c（每次运行可能不同）
    cout << ptr << endl;    // 与上一行相同
}

// ---------- 8.2.2 解引用运算符* ----------
static void case_8_2_2() {
    std::cout << "\n===== 8.2.2 解引用运算符* =====\n";
    using namespace std;
    int num = 10;
    int* ptr = &num;
    cout << *ptr << endl;  // 10：顺着地址找到 num，读出它的值
    *ptr = 20;             // 顺着地址写回去，此时 num 也变成 20
    cout << "num = " << num << endl;  // 20

    cout << "原理：" << endl;
    cout << "  *ptr 就是\"按纸条上的门牌号找过去\"，读和写都行——相当于 num 的别名；" << endl;
    cout << "  底层是两次访存：先读出 ptr 里保存的地址，再按这个地址去读写内存（间接寻址）；" << endl;
    cout << "  地址非法就会崩溃（空指针、野指针）——与取地址 & 永远安全恰好相反。" << endl;
}

// ---------- 8.2.3 综合案例：指针运算与地址算术 ----------
static void case_8_2_3() {
    std::cout << "\n===== 8.2.3 综合案例：指针运算与地址算术 =====\n";
    using namespace std;
    int arr[] = {10, 20, 30, 40, 50};
    int* p = arr;

    // 1. 指针算术：p+1不是加1字节，而是加一个元素大小
    cout << "=== 指针算术 ===" << endl;
    for (int i = 0; i < 5; ++i) {
        cout << "*(p+" << i << ") = " << *(p + i)
             << "  地址: " << (p + i) << endl;
    }
    // 两个相邻元素的地址差 = sizeof(int) = 4字节
    cout << "地址差: " << (long)((p + 1)) - (long)(p) << " 字节" << endl;

    // 2. 指针比较
    cout << "\n=== 指针比较 ===" << endl;
    int* begin = arr;
    int* end = arr + 5;  // 指向数组尾后位置
    cout << "数组范围: [" << begin << ", " << end << ")" << endl;
    cout << "begin < end? " << (begin < end) << endl;

    // 3. 指针递增遍历
    cout << "\n=== 指针遍历 ===" << endl;
    for (int* it = begin; it != end; ++it) {
        cout << *it << " ";
    }
    cout << endl;

    cout << "\n【思考题】\n"
         << "1. p+1 增加的是 sizeof(int) 字节，这种\"类型感知\"如何实现？void* 能做算术吗？\n"
         << "2. arr+n（尾后指针）合法，但解引用它是未定义行为，为什么允许创建它？\n"
         << "3. 指向不同数组的两个指针可以比较大小吗？C++标准对此怎么说？\n";
}

// ---------- 8.3.1 指针和数组 ----------
static void case_8_3_1() {
    std::cout << "\n===== 8.3.1 指针和数组 =====\n";
    using namespace std;
    int arr[3] = {10, 20, 30};
    int* ptr = arr;  // 等价于 int* ptr = &arr[0]
    for (int i = 0; i < 3; i++) {
        cout << "Element " << i << ": " << *(ptr + i) << endl;
    }

    cout << "\n三种写法完全等价（编译器眼里没有区别）：" << endl;
    cout << "  arr[i]      下标访问，最常用" << endl;
    cout << "  *(arr + i)  首地址 + 偏移，再解引用" << endl;
    cout << "  *(ptr + i)  同上，只是把首地址存进了指针变量" << endl;

    cout << "\n数组名 ≠ 指针（两处验证）：" << endl;
    cout << "  sizeof(arr) = " << sizeof(arr) << "（整个数组 12 字节）" << endl;
    cout << "  sizeof(ptr) = " << sizeof(ptr) << "（只有 8 字节）" << endl;
    // arr = ptr;  // ❌ 非法：数组名不能被赋值（编译报错，已注释）
    cout << "  arr = ptr; ← 非法（数组名不能被赋值，编译报错，已注释）" << endl;
}

// ---------- 8.3.2 指针和函数 ----------
static void case_8_3_2() {
    std::cout << "\n===== 8.3.2 指针和函数 =====\n";
    using namespace std;

    // 1、指针作为函数参数
    cout << "--- 1、指针作为函数参数 ---" << endl;
    auto increment = [](int* ptr) {
        (*ptr)++;  // 修改指针指向的值
    };

    int num = 10;
    increment(&num);  // 传递 num 的地址
    cout << "Incremented value: " << num << endl;  // 11
    cout << "原理：值传递拿到的是副本，改完就丢；传指针是把地址交进去，改的就是外面那个 num 本身。" << endl;
    cout << "⚠️ (*ptr)++ 的括号不能省：++ 优先级高于 *，写成 *ptr++ 会让指针自己往后挪一格。" << endl;

    // 2、指针作为函数返回值
    cout << "\n--- 2、指针作为函数返回值 ---" << endl;
    auto getMax = [](int* a, int* b) -> int* {
        return (*a > *b) ? a : b;
    };

    int x = 10, y = 20;
    int* maxPtr = getMax(&x, &y);
    cout << "Max value: " << *maxPtr << endl;  // 20
    cout << "原理：返回的是地址，调用方要 * 才能取出数据；本例安全，因为返回的是 main 里" << endl;
    cout << "x/y 的地址，生命周期比函数长。" << endl;

    // 3、绝不能返回局部变量的地址
    cout << "\n--- 3、绝不能返回局部变量的地址（危险示例已注释） ---" << endl;
    // auto badFunc = []() -> int* {
    //     int x = 10;
    //     return &x;   // ❌ x 在函数（lambda）结束时就被销毁
    // };
    // int* dangling = badFunc();
    // cout << *dangling;  // 若打开：悬挂指针解引用 → 未定义行为（读到垃圾值或 SIGSEGV 崩溃）
    cout << "// int* badFunc() { int x = 10; return &x; } ← 危险已注释：" << endl;
    cout << "// x 是栈上局部变量，函数一返回内存即被回收，拿到的是悬挂指针，" << endl;
    cout << "// 解引用属未定义行为（读到垃圾值或 SIGSEGV 崩溃）。" << endl;
    cout << "// 需要新数据时用 new（记得 delete）或直接返回值/引用。" << endl;
}

// ---------- 8.3.3 指针与常量 ----------
static void case_8_3_3() {
    std::cout << "\n===== 8.3.3 指针与常量 =====\n";
    using namespace std;
    cout << "const 与指针结合，区别只在于锁住了什么：\n";
    cout << "  const int* p        指向常量的指针：改指向✅  改值❌\n";
    cout << "  int* const p        常量指针：      改指向❌  改值✅\n";
    cout << "  const int* const p  二者都锁：      改指向❌  改值❌\n\n";

    // 经典案例1：字符串字面量（最常遇到）
    cout << "--- 经典案例1：字符串字面量 ---" << endl;
    const char* s = "hello";   // 字符串字面量是常量，必须用 const char*
    s = "world";               // 可以改变指向
    cout << "s = " << s << endl;
    // s[0] = 'H';  // ❌ 编译报错：不能修改常量（已注释）
    cout << "// s[0] = 'H'; ← 编译报错：不能修改常量（字符串字面量在只读区，强行修改是未定义行为）" << endl;
    // 注意：C++11 起标准不允许 char* s = "hello";（编译器告警 ISO C++11 does not allow ...）

    // 经典案例2：三种写法一次看清
    cout << "\n--- 经典案例2：三种写法一次看清 ---" << endl;
    int a = 10, b = 20;

    const int* p1 = &a;        // 锁"值"
    p1 = &b;                   // 指向可以改
    // *p1 = 100;              // ❌ 值不能改（编译报错）
    cout << "p1 指向 b: *p1 = " << *p1 << "（指向可以改，值不能改）" << endl;

    int* const p2 = &a;        // 锁"指针"（必须初始化）
    // p2 = &b;                // ❌ 指向不能改（编译报错）
    *p2 = 100;                 // 值可以改
    cout << "p2 锁在 a: *p2 = 100 后 a = " << a << endl;

    const int* const p3 = &a;  // 两个都锁
    // p3 = &b;                // ❌
    // *p3 = 100;              // ❌（编译报错，已注释）
    cout << "p3 两个都锁: *p3 = " << *p3 << endl;

    cout << "\n原理：const 是编译期约束——违反即编译报错，通过后无任何开销；" << endl;
    cout << "它锁的是\"能否通过这条路径改\"，不是\"内存只读\"（a 非 const 时 a = 100 依然合法）。" << endl;
    cout << "记忆：看 const 右侧跟什么——跟 * 锁指针，跟类型锁值。建议：参数不修改就加 const。" << endl;
}

// ---------- 8.3.4 指针和结构体 ----------
static void case_8_3_4() {
    std::cout << "\n===== 8.3.4 指针和结构体 =====\n";
    using namespace std;
    // 结构体定义
    struct student4 {
        string name;  // 姓名
        int age;      // 年龄
        int score;    // 分数
    };

    struct student4 stu = {"张三", 18, 100};
    struct student4* p = &stu;
    p->score = 80;  // 指针通过 -> 操作符可以访问成员
    cout << "姓名：" << p->name << " 年龄：" << p->age << " 分数：" << p->score << endl;

    cout << "\n原理：" << endl;
    cout << "  -> 是 (*p). 的简写：. 的优先级高于 *，*p.name 会解析成 *(p.name) 而报错；" << endl;
    cout << "  底层是\"首地址 + 成员偏移量\"，偏移量在编译期就已确定；" << endl;
    cout << "  传结构体指针只拷贝 8 字节地址，既省拷贝，又能改到外面的原对象。" << endl;
}

// ---------- 8.3.5 综合案例：指针在数组、函数和结构体中的综合应用 ----------
// 改编说明：文档中自定义 swap(int*, int*) 与 std::swap 同名，为避免冲突改名为 mySwap。
static void case_8_3_5() {
    std::cout << "\n===== 8.3.5 综合案例：指针综合应用 =====\n";
    using namespace std;
    struct Student {
        string name;
        int scores[3];
    };

    // 用const指针保护数据不被修改
    auto printStudent = [](const Student* s) {
        cout << s->name << ": ";
        for (int i = 0; i < 3; ++i)
            cout << s->scores[i] << " ";
        cout << endl;
    };

    // 指针遍历数组找最大值
    auto findMax = [](const int* arr, int size) -> int {
        const int* maxPtr = arr;
        for (int i = 1; i < size; ++i) {
            if (*(arr + i) > *maxPtr)
                maxPtr = arr + i;
        }
        return *maxPtr;
    };

    // 用指针实现swap（文档原名 swap，改名 mySwap 避免与 std::swap 冲突）
    auto mySwap = [](int* a, int* b) {
        int temp = *a;
        *a = *b;
        *b = temp;
    };

    // 1. 指针与数组
    int arr[] = {15, 42, 8, 23, 51};
    cout << "最大值: " << findMax(arr, 5) << endl;

    // 2. 指针与函数（swap）
    int x = 10, y = 20;
    mySwap(&x, &y);
    cout << "交换后: x=" << x << ", y=" << y << endl;

    // 3. 指针与const
    const int* cp = arr;    // 指向常量的指针
    // *cp = 100;           // 错误！不能通过cp修改值（编译报错，已注释）
    cp = arr + 2;           // 可以改变指向
    cout << "cp指向: " << *cp << endl;

    int* const pc = arr;    // 常量指针
    *pc = 100;              // 可以修改值
    // pc = arr + 2;        // 错误！不能改变指向（编译报错，已注释）
    cout << "pc指向 arr[0]，*pc = 100 后 arr[0] = " << arr[0] << endl;

    // 4. 指针与结构体
    Student s = {"张三", {90, 85, 92}};
    Student* sp = &s;
    sp->scores[1] = 95;  // 通过指针修改
    printStudent(sp);

    cout << "\n【思考题】\n"
         << "1. const int* 和 int* const 的区别？记忆技巧：const在*左是底层const，在*右是顶层const。\n"
         << "2. 数组传参退化为指针丢失长度信息，如何保留？（提示：模板或 std::array）\n"
         << "3. 指针版 swap 和引用版 swap 有什么区别？std::swap 用的是哪种？\n";
}

// ---------- 8.4.1 指针的指针 ----------
static void case_8_4_1() {
    std::cout << "\n===== 8.4.1 指针的指针 =====\n";
    using namespace std;
    int num = 10;
    int* ptr = &num;
    int** ptr2 = &ptr;  // ptr2 指向 ptr

    cout << "num  = " << num << endl;
    cout << "*ptr = " << *ptr << endl;
    cout << "**ptr2 = " << **ptr2 << endl;
    cout << "ptr2（存 ptr 的地址）= " << ptr2 << endl;
    cout << "*ptr2（即 ptr，存 num 的地址）= " << *ptr2 << endl;
}

// ---------- 8.4.2 函数指针 ----------
static void case_8_4_2() {
    std::cout << "\n===== 8.4.2 函数指针 =====\n";
    using namespace std;
    // 函数指针是指向函数的指针变量，可以用于动态调用函数
    auto add = [](int a, int b) -> int {
        return a + b;
    };

    // 声明函数指针
    int (*funcPtr)(int, int) = add;

    // 使用函数指针调用函数
    int result = funcPtr(3, 5);
    cout << "Sum: " << result << endl;  // 8
}

// ---------- 8.4.3 综合案例：函数指针实现简易计算器 ----------
static void case_8_4_3() {
    std::cout << "\n===== 8.4.3 综合案例：函数指针计算器 =====\n";
    using namespace std;
    // 四则运算函数
    auto add = [](int a, int b) -> int { return a + b; };
    auto sub = [](int a, int b) -> int { return a - b; };
    auto mul = [](int a, int b) -> int { return a * b; };
    auto divOp = [](int a, int b) -> int { return b != 0 ? a / b : 0; };

    // 函数指针类型别名
    using Operation = int (*)(int, int);

    // 用函数指针数组实现计算器
    auto calculate = [](int a, int b, Operation op, const string& name) {
        cout << a << " " << name << " " << b << " = " << op(a, b) << endl;
    };

    // 1. 基本函数指针
    cout << "=== 函数指针 ===" << endl;
    int (*funcPtr)(int, int) = add;
    cout << "通过函数指针调用: " << funcPtr(3, 5) << endl;

    // 2. 函数指针数组（跳转表）
    cout << "\n=== 函数指针数组 ===" << endl;
    Operation ops[] = {add, sub, mul, divOp};
    string names[] = {"+", "-", "*", "/"};
    for (int i = 0; i < 4; ++i) {
        calculate(10, 3, ops[i], names[i]);
    }

    // 3. 指针的指针
    cout << "\n=== 指针的指针 ===" << endl;
    int val = 42;
    int* p = &val;
    int** pp = &p;
    cout << "val = " << val << endl;
    cout << "*p = " << *p << endl;
    cout << "**pp = " << **pp << endl;
    **pp = 100;
    cout << "修改后val = " << val << endl;

    cout << "\n【思考题】\n"
         << "1. 函数指针数组（跳转表）比 switch 有什么优势？游戏引擎/解释器为何常用？\n"
         << "2. std::function 和函数指针相比有什么优势？能存储哪些函数指针不能存的对象？\n"
         << "3. 二级指针的实际应用场景？为什么 C 函数有时需要 char** 参数？\n";
}

// ---------- 8.5.1 什么是引用（概念说明） ----------
static void case_8_5_1() {
    std::cout << "\n===== 8.5.1 什么是引用 =====\n";
    std::cout << "引用是一种别名机制：为已存在的变量提供一个新名称。\n";
    std::cout << "引用与指针类似，但更安全且易于使用：\n";
    std::cout << "  - 引用必须在声明时初始化；\n";
    std::cout << "  - 一旦绑定到一个变量后，就不能再绑定到其他变量。\n";
}

// ---------- 8.5.2 引用声明 ----------
static void case_8_5_2() {
    std::cout << "\n===== 8.5.2 引用声明 =====\n";
    using namespace std;
    // 语法：数据类型 &引用名 = 变量名;
    auto test1 = []() {
        int a = 10;
        int& b = a;   // b 是 a 的引用
        cout << "a = " << a << endl;
        cout << "b = " << b << endl;
        b = 100;      // 修改 b 等同于修改 a
        cout << "a = " << a << endl;
        cout << "b = " << b << endl;
    };
    test1();
    // 预期输出：a=10, b=10, a=100, b=100
}

// ---------- 8.5.3 引用必须初始化 ----------
static void case_8_5_3() {
    std::cout << "\n===== 8.5.3 引用必须初始化 =====\n";
    using namespace std;
    // int num = 10;
    // int &ref2;    // ❌ 错误：引用必须初始化（编译报错，已注释）
    cout << "// int &ref2; ← 编译错误：引用必须初始化（declared as reference but not initialized）" << endl << endl;

    // 引用一旦绑定就不能重新绑定，"再赋值"只是普通赋值操作
    int num1 = 10, num2 = 20;
    int& ref = num1;
    ref = num2;  // 这是赋值操作，不是重新绑定！num1 变成 20
    cout << "int num1 = 10, num2 = 20; int& ref = num1; ref = num2;" << endl;
    cout << "赋值后 num1 = " << num1 << "（被赋值为 num2 的值，ref 仍绑定 num1）" << endl;
}

// ---------- 8.5.4 引用访问数据 ----------
static void case_8_5_4() {
    std::cout << "\n===== 8.5.4 引用访问数据 =====\n";
    using namespace std;
    int num = 10;
    int& ref = num;
    ref = 20;          // 修改 ref 的值
    cout << "ref = 20 后 num = " << num << endl;  // 输出 20
}

// ---------- 8.5.5 引用和函数 ----------
static void case_8_5_5() {
    std::cout << "\n===== 8.5.5 引用和函数 =====\n";
    using namespace std;

    // 1. 引用作为函数参数
    cout << "--- 1、引用作为函数参数 ---" << endl;
    auto increment = [](int& num) {
        num++;
    };

    int a = 10;
    increment(a);           // 传递引用
    cout << "a = " << a << endl;  // 输出 11

    // 2. 引用作为函数返回值
    cout << "\n--- 2、引用作为函数返回值 ---" << endl;
    auto getMax = [](int& a, int& b) -> int& {
        return (a > b) ? a : b;
    };

    int x = 10, y = 20;
    cout << "y = " << getMax(x, y) << endl;  // 输出 20
    getMax(x, y) = 30;  // 修改较大的值（返回引用可作左值）
    cout << "执行 getMax(x, y) = 30 后 y = " << y << endl;  // 输出 30
    cout << "注意：函数可以返回引用，但必须确保返回的引用指向的变量在函数调用结束后仍然有效。" << endl;
}

// ---------- 8.5.6 常量引用 ----------
static void case_8_5_6() {
    std::cout << "\n===== 8.5.6 常量引用 =====\n";
    using namespace std;
    // 常量引用用于防止通过引用修改原变量，同时避免拷贝开销。
    // 引用使用的场景，通常用来修饰形参
    auto showValue = [](const int& v) {
        // v += 10;  // 常量不能做新的赋值，会直接编译报错（已注释）
        cout << v << endl;
    };

    // int& ref = 10;  // ❌ 引用本身需要一个合法的内存空间，因此这行错误（已注释）
    // 加入const就可以了：编译器优化代码，int temp = 10; const int& ref = temp;
    const int& ref = 10;
    // ref = 100;  // 加入const后不可以修改变量（编译报错，已注释）
    cout << "const int& ref = 10; → ref = " << ref << endl;

    // 函数中利用常量引用防止误操作修改实参
    int a = 10;
    showValue(a);
}

// ---------- 8.5.7 避免返回局部变量引用 ----------
static void case_8_5_7() {
    std::cout << "\n===== 8.5.7 避免返回局部变量引用 =====\n";
    std::cout << "局部变量在函数结束后会被销毁，返回其引用会导致未定义行为。\n\n";
    std::cout << "// int& badFunction() {" << std::endl;
    std::cout << "//     int a = 10;" << std::endl;
    std::cout << "//     return a;  // ❌ 错误：返回局部变量的引用（危险代码已注释）" << std::endl;
    std::cout << "// }" << std::endl;
    std::cout << "// 若打开：函数返回后栈上 a 已销毁，返回的引用是悬挂引用，" << std::endl;
    std::cout << "// 使用它（读或写）属于未定义行为——可能读到垃圾值，也可能 SIGSEGV 崩溃。" << std::endl;
    std::cout << "\n正确做法：返回值本身、返回引用参数之一、或返回 static/堆上对象。" << std::endl;
}

// ---------- 8.5.8 综合案例：引用在实际编程中的最佳实践 ----------
static void case_8_5_8() {
    std::cout << "\n===== 8.5.8 综合案例：引用最佳实践 =====\n";
    using namespace std;
    // 1. const引用做参数（最常用的函数参数方式）
    auto average = [](const vector<int>& scores) -> double {
        double sum = 0;
        for (int s : scores) sum += s;
        return sum / scores.size();
    };

    // 2. 引用做返回值（允许链式调用）
    class StringBuilder {
        string data_;
    public:
        StringBuilder& append(const string& s) {
            data_ += s;
            return *this;  // 返回自身引用
        }
        const string& str() const { return data_; }
    };

    // 3. 引用 vs 拷贝的性能差异
    auto processByValue = [](string s) { (void)s; /* 拷贝 */ };
    auto processByRef = [](const string& s) { (void)s; /* 零拷贝 */ };

    // const引用做参数
    vector<int> scores = {85, 92, 78, 96, 88};
    cout << "平均分: " << average(scores) << endl;

    // 引用返回实现链式调用
    StringBuilder sb;
    sb.append("Hello").append(", ").append("World!");
    cout << sb.str() << endl;

    // 常量引用绑定临时对象
    const int& ref = 42;  // 合法！const引用延长临时对象生命周期
    cout << "const引用绑定字面量: " << ref << endl;

    // 引用必须初始化且不能重新绑定
    int a = 10, b = 20;
    int& r = a;
    r = b;  // 这是赋值，不是重新绑定！a变成了20
    cout << "a = " << a << " (被赋值为b的值)" << endl;

    // 调用性能对比函数（文档中定义未调用，这里补充调用）
    processByValue("hello");
    processByRef("hello");
    cout << "processByValue 拷贝整个 string；processByRef 只传 8 字节地址，零拷贝。" << endl;

    cout << "\n【思考题】\n"
         << "1. const int& ref = 42 合法，编译器在背后做了什么？为什么非const引用不能绑定字面量？\n"
         << "2. 引用底层用指针实现，为什么说\"引用不占额外内存\"？是否矛盾？\n"
         << "3. 右值引用（int&&）和左值引用（int&）有什么区别？为什么需要右值引用？\n";
}

// ---------- 8.6.1 指针VS引用：两者对比（文档本节为表格，打印要点） ----------
static void case_8_6_1() {
    std::cout << "\n===== 8.6.1 指针VS引用：两者对比 =====\n";
    std::cout << "特性对比：\n";
    std::cout << "  语法：    引用 类型& 引用名（int& ref） | 指针 数据类型* 变量名（int* ref）\n";
    std::cout << "  初始化：  引用必须初始化               | 指针可以不初始化（但危险！）\n";
    std::cout << "  重新绑定：引用不能重新绑定             | 指针可以重新指向其他变量\n";
    std::cout << "  空值：    引用不能为空                 | 指针可以为 nullptr\n";
    std::cout << "  内存占用：引用不占用额外内存           | 指针占用额外内存（存储地址）\n";
    std::cout << "  使用：    引用更简洁（直接用变量名）   | 指针需要解引用（* 操作符）\n";
}

// ---------- 8.6.2 两者转换 ----------
static void case_8_6_2() {
    std::cout << "\n===== 8.6.2 两者转换 =====\n";
    using namespace std;
    // 指针可以隐式转换为引用：
    int a = 10;
    int* p = &a;
    int& r = *p;  // 将指针解引用为引用
    cout << "指针 → 引用：int& r = *p;  r = " << r << endl;

    // 引用不能直接转换为指针，但可以获取引用的地址：
    int& r2 = a;
    int* p2 = &r2;  // 获取引用的地址
    cout << "引用 → 指针：int* p2 = &r2;  *p2 = " << *p2 << endl;
    cout << "（&r2 与 &a 相同：" << &r2 << " == " << &a << "）" << endl;
}

// ---------- 8.6.3 综合案例：指针与引用的选择策略 ----------
static void case_8_6_3() {
    std::cout << "\n===== 8.6.3 综合案例：指针与引用的选择策略 =====\n";
    using namespace std;
    struct Node {
        int value;
        Node* next;  // 链表必须用指针（可能为nullptr）
    };

    // 场景1：必须用指针（可能为空）
    auto findNode = [](Node* head, int target) -> Node* {
        while (head != nullptr) {
            if (head->value == target) return head;
            head = head->next;
        }
        return nullptr;  // 没找到返回空
    };

    // 场景2：优先用引用（一定存在）
    auto doubleValue = [](int& val) {
        val *= 2;
    };

    // 场景3：只读大对象用const引用
    auto printInfo = [](const string& info) {
        cout << info << endl;
    };

    // 指针场景：链表操作
    Node n3 = {30, nullptr};
    Node n2 = {20, &n3};
    Node n1 = {10, &n2};

    Node* found = findNode(&n1, 20);
    if (found) cout << "找到: " << found->value << endl;
    found = findNode(&n1, 99);
    if (!found) cout << "未找到99" << endl;

    // 引用场景：修改变量
    int x = 5;
    doubleValue(x);
    cout << "翻倍后: " << x << endl;

    // 只读大对象
    printInfo("只读大对象 -> 用const引用");

    // 选择建议总结
    cout << "\n=== 选择策略 ===" << endl;
    cout << "1. 可能为空 -> 用指针" << endl;
    cout << "2. 一定存在且不重新绑定 -> 用引用" << endl;
    cout << "3. 只读大对象 -> 用const引用" << endl;
    cout << "4. 需要重新指向 -> 用指针" << endl;
    cout << "5. 动态内存管理 -> 用智能指针" << endl;
}

// ---------- 8.8.1 遍历数组案例 ----------
static void case_8_8_1() {
    std::cout << "\n===== 8.8.1 遍历数组案例 =====\n";
    using namespace std;
    // 作用：利用指针访问数组中元素。数组名会被隐式转换为指向首元素的指针。
    int arr[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    int* p = arr;  // 指向数组的指针
    cout << "第一个元素： " << arr[0] << endl;
    cout << "指针访问第一个元素： " << *p << endl;  // 指向数组第一个元素的指针
    for (int i = 0; i < 10; i++) {
        // 利用指针遍历数组
        cout << *p << endl;
        p++;
    }
    cout << "要点：数组名可隐式转换为指向首元素的指针；指针算术可遍历数组；" << endl;
    cout << "     传数组给函数时，实际传递的是数组首元素的地址。" << endl;
}

// ---------- 8.8.2 指针vs普通对象（值语义 vs 指针语义） ----------
static void case_8_8_2() {
    std::cout << "\n===== 8.8.2 指针vs普通对象 =====\n";
    using namespace std;
    // 值语义 vs 指针语义
    class Account {
    public:
        string accountNumber = "A1001";  // ~24字节（小字符串优化）
        string name = "杨充";             // ~24字节
        double balance = 100.0;          // 8字节
        // 总计：约56字节

        void deposit(double amount) { balance += amount; }
    };

    Account original;

    // 值语义：操作副本
    Account copy = original;    // 创建副本
    copy.deposit(100);          // 修改副本，原对象不变

    // 指针语义：操作原对象
    Account* ptr = &original;   // 指向原对象
    ptr->deposit(100);          // 修改原对象

    cout << "值语义：copy.balance = " << copy.balance << "（副本被修改，原对象不变）" << endl;
    cout << "指针语义：original.balance = " << original.balance << "（原对象被修改）" << endl;

    cout << "\n性能影响分析，内存使用对比：" << endl;
    cout << "  Account对象大小估算：约 56 字节（两个 string 各 ~24 字节 + double 8 字节）" << endl;
    cout << "  使用指针：8 字节（64位系统）" << endl;
    cout << "  使用对象：56 字节 + 复制开销" << endl;
    cout << "时间复杂度对比：指针方式 O(1) 赋值；对象方式 O(n) 复制（n 为对象大小）。" << endl;
    cout << "实测：sizeof(Account) = " << sizeof(Account)
         << " 字节，sizeof(Account*) = " << sizeof(Account*) << " 字节" << endl;
}

// ---------- 8.8.3 交换两个变量值 ----------
// 改编说明：文档自定义函数名 swap 与 std::swap 同名（using namespace std 时有冲突风险），
// 按要求改名为 mySwap，逻辑与文档完全一致。
static void case_8_8_3() {
    std::cout << "\n===== 8.8.3 交换两个变量值 =====\n";
    using namespace std;
    auto mySwap = [](int& a, int& b) {
        int temp = a;
        a = b;
        b = temp;
    };

    int x = 10, y = 20;
    mySwap(x, y);  // 传递引用
    cout << x << " " << y << endl;  // 输出 20 10
}

// ---------- 8.9.1 指针的内存模型与寻址 ----------
static void case_8_9_1() {
    std::cout << "\n===== 8.9.1 指针的内存模型与寻址 =====\n";
    using namespace std;
    cout << "指针变量本质上就是一个存储内存地址的整数（x86-64 占 8 字节）。\n";
    cout << "内存布局（假设 a 在 0x7ffd1234，p 在 0x7ffd1240）：\n";
    cout << "  0x7ffd1234  2A 00 00 00      a 的值 42（小端序）\n";
    cout << "  0x7ffd1240  (a的地址,8字节)  p 的值（存的是 a 的地址，小端序）\n\n";

    cout << "取地址与解引用对应的汇编（GCC -O0）：\n";
    cout << "  int a = 42;    → mov  DWORD PTR [rbp-12], 42\n";
    cout << "  int* p = &a;   → lea  rax, [rbp-12]; mov QWORD PTR [rbp-8], rax\n";
    cout << "  int b = *p;    → mov  rax, [rbp-8]; mov eax, DWORD PTR [rax]\n";
    cout << "关键指令：LEA 计算地址但不访问内存（取地址）；MOV reg,[reg] 间接寻址（解引用）。\n";
    cout << "取地址是编译期计算，解引用是运行期的内存访问。\n\n";

    // 可运行的等价代码
    int a = 42;
    int* p = &a;
    int b = *p;
    cout << "运行验证：a = " << a << ", p = " << p << ", b = *p = " << b << endl;

    cout << "\n空指针的底层（危险示例已注释）：" << endl;
    int* np = nullptr;  // 等价于 p = 0
    (void)np;
    // *np = 10;  // 若打开：段错误（Segmentation Fault / SIGSEGV），程序崩溃
    cout << "  // int* p = nullptr; *p = 10; ← 段错误（SIGSEGV）" << endl;
    cout << "nullptr 在底层就是地址 0x0。操作系统把虚拟地址第 0 页标记为不可访问，" << endl;
    cout << "任何对地址 0 的读写都会触发页错误（Page Fault），内核向进程发送 SIGSEGV——" << endl;
    cout << "这是一种硬件级别的保护机制。" << endl;
}

// ---------- 8.9.2 普通变量与指针变量的底层对比 ----------
static void case_8_9_2() {
    std::cout << "\n===== 8.9.2 普通变量与指针变量的底层对比 =====\n";
    using namespace std;
    // 两行都写了 0，但底层含义完全不同
    int a = 0;    // 普通 int 变量
    int* b = 0;   // int 指针变量（空指针）
    (void)b;

    cout << "1、内存层面——存的都是 0，区别只在\"字节数\"：" << endl;
    cout << "   int a  → 4 字节，内容 0x00000000" << endl;
    cout << "   int* b → 8 字节，内容 0x0000000000000000（64位）" << endl;
    cout << "   关键洞察：内存里存的都是二进制 0。区别不在\"存了什么\"，而在编译器如何解释这串 bit。" << endl;

    cout << "\n2、汇编层面——同样一条 mov，宽度不同：" << endl;
    cout << "   mov DWORD PTR [rbp-4], 0   ; int a = 0;  写 4 字节\n";
    cout << "   mov QWORD PTR [rbp-8], 0   ; int* b = 0; 写 8 字节\n";

    cout << "\n3、本质区别——后续使用生成的指令完全不同：" << endl;
    cout << "   a = 42;    → mov DWORD PTR [rbp-4], 42      （直接寻址，1次访存）" << endl;
    cout << "   *b = 42;   → mov rax,[rbp-8]; mov [rax],42  （间接寻址，2次访存）" << endl;
    cout << "   指针的全部\"魔法\"：解引用 = 二次访存。" << endl;

    cout << "\n4、= 0 的语义天差地别：" << endl;
    cout << "   int a = 0：数值零；a+1 = 1（算术加1）；*a 非法（编译报错）" << endl;
    cout << "   int* b = 0：空指针；b+1 = 地址+4 = 0x4；*b 合法但运行时必崩（访问地址0 → SIGSEGV）" << endl;
    cout << "   （b+1 与 *b 均为危险操作，已注释不执行）" << endl;

    cout << "\n5、类型在底层的真正作用——编译之后类型信息完全消失，类型只决定：" << endl;
    cout << "   1) 分配多少字节（4 vs 8）" << endl;
    cout << "   2) 生成什么指令（直接 mov vs 间接寻址 [reg]）" << endl;
    cout << "   3) 允许哪些操作（*、->、指针算术）" << endl;
    cout << "   CPU 根本不知道什么是\"指针\"，它只知道\"从这个地址读/写 N 个字节\"。" << endl;

    cout << "\n运行验证：sizeof(a) = " << sizeof(a) << ", sizeof(b) = " << sizeof(b) << endl;
}

// ---------- 8.9.3 指针运算的汇编实现 ----------
static void case_8_9_3() {
    std::cout << "\n===== 8.9.3 指针运算的汇编实现 =====\n";
    using namespace std;
    // 指针算术的本质——类型感知的地址计算
    int arr[5] = {10, 20, 30, 40, 50};
    int* p = arr;
    int val = *(p + 2);  // 访问arr[2]
    cout << "*(p + 2) = " << val << "（编译器翻译为 地址 + 2*sizeof(int) = 地址+8）" << endl;
    cout << "汇编：mov eax, DWORD PTR [rax+8]  ← 直接地址+8字节偏移" << endl;

    cout << "\n数组下标 vs 指针偏移（完全等价）：" << endl;
    cout << "  arr[2]   = " << arr[2] << endl;
    cout << "  *(arr+2) = " << *(arr + 2) << endl;
    cout << "  p[2]     = " << p[2] << endl;
    cout << "  2[arr]   = " << 2[arr] << "  （标准定义 a[b] ≡ *(a+b)，所以 2[arr] 也合法）" << endl;

    cout << "\nvoid* 为什么不能做指针运算：" << endl;
    void* vp = arr;
    (void)vp;
    // vp + 1;  // 错误！编译器不知道 sizeof(void) 是多少（编译报错，已注释）
    cout << "  // void* vp = arr; vp + 1; ← 编译错误（已注释）" << endl;
    cout << "  指针运算需要知道元素大小，void* 没有类型信息，编译器无法计算偏移量。" << endl;
    cout << "  GNU 扩展把 sizeof(void) 视为 1，但这不是标准行为。" << endl;
}

// ---------- 8.9.4 引用的底层本质 ----------
static void case_8_9_4() {
    std::cout << "\n===== 8.9.4 引用的底层本质 =====\n";
    using namespace std;
    cout << "引用在汇编层面等价于 const 指针：int& ref = a 与 int* const p = &a 生成完全相同的代码：" << endl;
    cout << "  lea rax, [rbp-12]; mov QWORD PTR [rbp-8], rax" << endl;
    cout << "结论：引用在底层就是一个自动解引用的 const 指针。\n\n";

    // 引用"不占内存"的说法辨析
    struct RefHolder {
        int& ref;  // sizeof = 8，确实占用内存
        explicit RefHolder(int& r) : ref(r) {}
    };
    struct PtrHolder {
        int* ptr;
        explicit PtrHolder(int* p) : ptr(p) {}
    };

    int a = 42;
    RefHolder rh{a};
    PtrHolder ph{&a};
    cout << "sizeof(RefHolder) = " << sizeof(RefHolder) << "（作为类成员，引用占 8 字节）" << endl;
    cout << "sizeof(PtrHolder) = " << sizeof(PtrHolder) << "（两者大小相同，引用底层就是指针）" << endl;
    cout << "作为局部变量时编译器可能把引用优化掉，直接用原变量地址——所以\"局部引用可能不占内存\"。" << endl;

    cout << "\n引用传参 vs 值传参的汇编对比：" << endl;
    cout << "  byValue: 参数拷贝到栈上，修改的是副本\n";
    cout << "  byRef:   mov DWORD PTR [rdi], 100 （rdi 就是原变量地址，直接写入）\n";
    cout << "  byPtr:   mov DWORD PTR [rdi], 100 （和 byRef 完全一样）\n";
    auto byValue = [](int x) { x = 100; };
    auto byRef = [](int& x) { x = 100; };
    auto byPtr = [](int* x) { *x = 100; };
    int v1 = 1, v2 = 2, v3 = 3;
    byValue(v1);
    byRef(v2);
    byPtr(&v3);
    cout << "运行验证：byValue后 v1=" << v1 << "（不变），byRef后 v2=" << v2
         << "，byPtr后 v3=" << v3 << "（都被改成100）" << endl;
}

// ---------- 8.9.5 const指针与const引用的编译器处理 ----------
static void case_8_9_5() {
    std::cout << "\n===== 8.9.5 const指针与const引用的编译器处理 =====\n";
    using namespace std;
    int a = 42;
    const int* p1 = &a;     // 底层const：不能通过p1修改a
    int* const p2 = &a;     // 顶层const：不能修改p2本身
    const int& r = a;       // const引用：不能通过r修改a
    (void)p1;
    (void)p2;
    (void)r;
    cout << "这三种 const 修饰在汇编层面没有任何区别——和非 const 版本生成相同的机器码。" << endl;
    cout << "const 是纯粹的编译期约束：编译器检查违规写操作，通过后 const 信息就被丢弃了。" << endl;

    cout << "\nconst_cast 的危险（危险示例已注释）：" << endl;
    // const int a = 42;
    // const int& r = a;
    // int& evil = const_cast<int&>(r);
    // evil = 100;  // 若打开：未定义行为！
    cout << "  // int& evil = const_cast<int&>(r); evil = 100; ← 未定义行为！" << endl;
    cout << "  因为编译器可能把 const int a = 42 优化为编译期常量，直接在使用处替换为 42，" << endl;
    cout << "  修改 evil 实际修改的是一个已经不被读取的内存位置。" << endl;

    cout << "\n常量引用绑定临时对象的底层：" << endl;
    const int& r2 = 42;  // 合法
    cout << "  const int& r = 42; → ref = " << r2 << endl;
    cout << "  编译器生成：int __temp = 42; const int& r = __temp;" << endl;
    cout << "  匿名临时变量的生命周期被延长（lifetime extension）到引用的生命周期，这是 C++ 标准的特殊规定。" << endl;
}

// ---------- 8.10 指针与引用训练题（训练题1/2/3） ----------
static void case_8_10() {
    using namespace std;
    // ---- 训练题1：实现安全的动态数组 ----
    cout << "\n----- 8.10 训练题1：IntArray 动态数组 ----" << endl;
    class IntArray {
        int* data_;       // 指向堆上数组的指针
        int size_;        // 当前元素个数
        int capacity_;    // 当前容量

    public:
        IntArray() : data_(nullptr), size_(0), capacity_(0) {}

        ~IntArray() {
            delete[] data_;   // 释放堆内存
            data_ = nullptr;
        }

        void push_back(int val) {
            if (size_ >= capacity_) {
                int newCap = (capacity_ == 0) ? 4 : capacity_ * 2;
                int* newData = new int[newCap];
                if (data_) {
                    memcpy(newData, data_, size_ * sizeof(int));
                    delete[] data_;
                }
                data_ = newData;
                capacity_ = newCap;
            }
            data_[size_++] = val;
        }

        // 返回引用，支持读写
        int& operator[](int index) {
            if (index < 0 || index >= size_) {
                throw out_of_range("Index out of range");
            }
            return data_[index];  // 返回引用
        }

        // const版本，只读
        const int& operator[](int index) const {
            if (index < 0 || index >= size_) {
                throw out_of_range("Index out of range");
            }
            return data_[index];
        }

        int getSize() const { return size_; }

        // 用指针实现迭代
        int* begin() { return data_; }
        int* end() { return data_ + size_; }
    };

    {
        IntArray arr;
        for (int i = 0; i < 10; ++i) {
            arr.push_back(i * 10);
        }

        // 下标访问（通过引用修改）
        arr[3] = 999;

        // 指针迭代
        cout << "数组内容: ";
        for (int* p = arr.begin(); p != arr.end(); ++p) {
            cout << *p << " ";
        }
        cout << endl;
        // 输出: 0 10 20 999 40 50 60 70 80 90

        cout << "大小: " << arr.getSize() << endl;
    }
    cout << "练习重点：指针管理堆内存、operator[]返回引用、指针迭代器模式、扩容策略（2倍增长）。" << endl;

    // ---- 训练题2：用指针实现链表基本操作 ----
    cout << "\n----- 8.10 训练题2：LinkedList 链表 ----" << endl;
    struct Node {
        int data;
        Node* next;
        explicit Node(int val) : data(val), next(nullptr) {}
    };

    class LinkedList {
        Node* head_;

    public:
        LinkedList() : head_(nullptr) {}

        ~LinkedList() {
            Node* curr = head_;
            while (curr) {
                Node* temp = curr;
                curr = curr->next;
                delete temp;
            }
        }

        // 头插法
        void pushFront(int val) {
            Node* newNode = new Node(val);
            newNode->next = head_;
            head_ = newNode;
        }

        // 尾插法（需要遍历到末尾）
        void pushBack(int val) {
            Node* newNode = new Node(val);
            if (!head_) {
                head_ = newNode;
                return;
            }
            Node* curr = head_;
            while (curr->next) {
                curr = curr->next;
            }
            curr->next = newNode;
        }

        // 查找：返回指针（可能为nullptr）
        Node* find(int val) {
            Node* curr = head_;
            while (curr) {
                if (curr->data == val) return curr;
                curr = curr->next;
            }
            return nullptr;
        }

        // 删除：使用指向指针的指针（二级指针思维）
        bool remove(int val) {
            Node** pp = &head_;  // 指向"指向当前节点的指针"
            while (*pp) {
                if ((*pp)->data == val) {
                    Node* toDelete = *pp;
                    *pp = (*pp)->next;  // 修改前驱的next指针
                    delete toDelete;
                    return true;
                }
                pp = &((*pp)->next);
            }
            return false;
        }

        void print() const {
            for (Node* p = head_; p; p = p->next) {
                cout << p->data;
                if (p->next) cout << " -> ";
            }
            cout << " -> NULL" << endl;
        }
    };

    {
        LinkedList list;
        list.pushBack(10);
        list.pushBack(20);
        list.pushBack(30);
        list.pushFront(5);

        cout << "初始链表: ";
        list.print();  // 5 -> 10 -> 20 -> 30 -> NULL

        Node* found = list.find(20);
        if (found) cout << "找到: " << found->data << endl;

        list.remove(20);
        cout << "删除20后: ";
        list.print();  // 5 -> 10 -> 30 -> NULL
    }
    cout << "练习重点：指针链接节点、二级指针简化删除逻辑（Linus推荐的技巧）、动态内存管理。" << endl;

    // ---- 训练题3：探究引用与指针的汇编等价性 ----
    cout << "\n----- 8.10 训练题3：引用与指针的汇编等价性 ----" << endl;
    auto swapByPtr = [](int* a, int* b) {
        int temp = *a;
        *a = *b;
        *b = temp;
    };
    auto swapByRef = [](int& a, int& b) {
        int temp = a;
        a = b;
        b = temp;
    };

    int x = 10, y = 20;

    // 对比两种swap
    swapByPtr(&x, &y);
    cout << "指针swap后: x=" << x << ", y=" << y << endl;

    swapByRef(x, y);
    cout << "引用swap后: x=" << x << ", y=" << y << endl;

    // 验证引用在结构体中的大小
    struct RefHolder {
        int& ref;
        explicit RefHolder(int& r) : ref(r) {}
    };
    struct PtrHolder {
        int* ptr;
        explicit PtrHolder(int* p) : ptr(p) {}
    };
    cout << "sizeof(RefHolder) = " << sizeof(RefHolder) << endl;  // 8
    cout << "sizeof(PtrHolder) = " << sizeof(PtrHolder) << endl;  // 8
    cout << "两者大小相同！引用底层就是指针" << endl;

    // 验证引用的地址
    int a = 42;
    int& r = a;
    cout << "&a = " << &a << endl;
    cout << "&r = " << &r << endl;  // 和&a完全相同！
    cout << "引用没有自己的地址，&r就是&a" << endl;
    cout << "（可用 clang++ -S -O0 生成汇编，观察 swapByPtr 和 swapByRef 的函数体完全相同）" << endl;
}

// ---------- 8.11 综合思考题（文档本节无代码，打印题目） ----------
static void case_8_11() {
    std::cout << "\n===== 8.11 综合思考题 =====\n";
    std::cout << "1. 指针与虚拟内存：指针存的是虚拟地址。两个进程中相同的指针值指向相同数据吗？\n"
              << "   操作系统如何通过页表（Page Table）实现虚拟地址到物理地址的映射？\n";
    std::cout << "2. 智能指针的底层实现：unique_ptr 通常 8 字节，shared_ptr 却是 16 字节。\n"
              << "   多出的 8 字节存了什么？引用计数如何做到线程安全（原子操作）？\n";
    std::cout << "3. 指针别名（Pointer Aliasing）：指针别名为什么阻碍编译器优化？\n"
              << "   restrict/__restrict 如何帮助编译器生成更高效的代码？\n";
    std::cout << "4. 移动语义与指针：std::move 本质是转移资源的所有权。vector 的移动构造做了什么？\n"
              << "   为什么移动比拷贝快？移动后源对象的指针变成了什么状态？\n";
}

// ---------- 8.12 新手陷阱 Top 5（文档本节为表格，打印要点） ----------
static void case_8_12() {
    std::cout << "\n===== 8.12 新手陷阱 Top 5 =====\n";
    std::cout << "1. 悬挂指针/悬挂引用：指向已销毁对象；一律 RAII + 智能指针。\n";
    std::cout << "2. 把同一裸指针交给两个 shared_ptr：双重 free；只通过 make_shared 获取。\n";
    std::cout << "3. unique_ptr 按值传递：触发所有权转移，调用方不持有；按 & 或 T* 传。\n";
    std::cout << "4. 用 delete 释放 new[]：UB；规则：方括号配方括号。\n";
    std::cout << "5. 函数返回局部变量引用/指针：栈对象已销毁；返回值或 unique_ptr。\n";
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
    {"8.1.1", "什么是指针", case_8_1_1},
    {"8.1.2", "指针声明", case_8_1_2},
    {"8.1.3", "指针初始化", case_8_1_3},
    {"8.1.4", "指针与普通变量", case_8_1_4},
    {"8.1.5", "指针占用空间", case_8_1_5},
    {"8.1.6", "指针宽度跟平台走", case_8_1_6},
    {"8.1.7", "结构体大小跟着变", case_8_1_7},
    {"8.1.9", "综合案例：指针声明初始化与基本操作", case_8_1_9},
    {"8.2.1", "取地址运算符&", case_8_2_1},
    {"8.2.2", "解引用运算符*", case_8_2_2},
    {"8.2.3", "综合案例：指针运算与地址算术", case_8_2_3},
    {"8.3.1", "指针和数组", case_8_3_1},
    {"8.3.2", "指针和函数", case_8_3_2},
    {"8.3.3", "指针与常量", case_8_3_3},
    {"8.3.4", "指针和结构体", case_8_3_4},
    {"8.3.5", "综合案例：指针综合应用", case_8_3_5},
    {"8.4.1", "指针的指针", case_8_4_1},
    {"8.4.2", "函数指针", case_8_4_2},
    {"8.4.3", "综合案例：函数指针计算器", case_8_4_3},
    {"8.5.1", "什么是引用", case_8_5_1},
    {"8.5.2", "引用声明", case_8_5_2},
    {"8.5.3", "引用必须初始化", case_8_5_3},
    {"8.5.4", "引用访问数据", case_8_5_4},
    {"8.5.5", "引用和函数", case_8_5_5},
    {"8.5.6", "常量引用", case_8_5_6},
    {"8.5.7", "避免返回局部变量引用", case_8_5_7},
    {"8.5.8", "综合案例：引用最佳实践", case_8_5_8},
    {"8.6.1", "指针VS引用对比", case_8_6_1},
    {"8.6.2", "两者转换", case_8_6_2},
    {"8.6.3", "综合案例：选择策略", case_8_6_3},
    {"8.8.1", "遍历数组案例", case_8_8_1},
    {"8.8.2", "指针vs普通对象", case_8_8_2},
    {"8.8.3", "交换两个变量值", case_8_8_3},
    {"8.9.1", "指针的内存模型与寻址", case_8_9_1},
    {"8.9.2", "普通变量与指针变量的底层对比", case_8_9_2},
    {"8.9.3", "指针运算的汇编实现", case_8_9_3},
    {"8.9.4", "引用的底层本质", case_8_9_4},
    {"8.9.5", "const指针与const引用的编译器处理", case_8_9_5},
    {"8.10", "指针与引用训练题（训练1/2/3）", case_8_10},
    {"8.11", "综合思考题", case_8_11},
    {"8.12", "新手陷阱 Top 5", case_8_12},
};

static void ch08_printMenu(int caseCount) {
    std::cout << "\n===== 案例菜单（第8章 指针引用，共 " << caseCount << " 个）=====\n";
    for (int i = 0; i < caseCount; ++i) {
        std::cout << "  [" << (i + 1) << "] " << kCases[i].id
                  << "  " << kCases[i].title << "\n";
    }
    std::cout << "  输入案例编号或序号运行；a=全部运行；q=退出\n";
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
        ch08_printMenu(caseCount);
        return 1;
    }

    // 2) 无参数：交互菜单
    ch08_printMenu(caseCount);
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
            ch08_printMenu(caseCount);
        }
    }
    std::cout << "再见！\n";
    return 0;
}
