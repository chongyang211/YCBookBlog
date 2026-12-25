// =====================================================================
// ch11_memory_model.cpp
// 来源文档：packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/11.内存模型.md
// 章节标题：第 11 章 C++ 内存模型
// 编译命令：clang++ -std=c++20 -Wall ch11_memory_model.cpp -o ch11
// 用法说明：
//   ./ch11        进交互菜单
//   ./ch11 8.5    直接跑指定案例（支持前缀匹配，如 ./ch11 3）
// 说明：文档中的「故意写错」示例（返回局部引用、use-after-free、
//       double-free、越界、栈溢出等）一律注释掉危险行，运行时打印
//       说明；涉及 a.cpp/b.cpp 双翻译单元的链接性案例只做代码讲解。
// =====================================================================

#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <thread>
#include <sstream>
#include <exception>

// ---------------------------------------------------------------
// 3.2 / 2.3 / 4.4 案例所需的文件作用域变量（各区域各一个，加 ch11_ 前缀）
// ---------------------------------------------------------------
static int         ch11_g_init   = 42;      // .data（已初始化全局变量）
static int         ch11_g_bss;              // .bss（未初始化全局变量，自动 0）
static const char* ch11_g_str    = "hello"; // 字符串字面量在 .rodata
static int         ch11_g_static = 1;       // .data，文件内可见（内部链接）
static int         ch11_g_count  = 0;       // 4.4 组合3：文件作用域+静态存储期+内部链接
static int         ch11_g_total  = 0;       // 4.4 组合4：文件作用域+静态存储期+外部链接

// ---------------------------------------------------------------
// 案例 2.3 全局/静态区（Data + BSS）：验证全局/静态变量的「程序生命期」
// ---------------------------------------------------------------
static void case_11_2_3() {
    using namespace std;
    cout << "\n===== 2.3 全局/静态区（Data + BSS） =====\n";

    // 文档代码：
    //   int  g_initialized = 42;     // .data
    //   int  g_uninitialized;        // .bss（自动 0）
    //   static int g_static = 100;   // .data，文件内可见
    cout << "全局已初始化 ch11_g_init   = " << ch11_g_init
              << "，地址 " << &ch11_g_init << "  -> .data\n";
    cout << "全局未初始化 ch11_g_bss    = " << ch11_g_bss
              << "，地址 " << &ch11_g_bss << "  -> .bss（编译器零初始化）\n";
    cout << "静态全局 ch11_g_static     = " << ch11_g_static
              << "，地址 " << &ch11_g_static << "  -> .data，文件内可见\n";

    // 生命周期验证：局部 static 变量跨函数调用保持值
    auto nextId = []() {
        static int id = 0;  // 静态局部变量：程序启动期初始化，仅初始化一次
        return ++id;
    };
    cout << "静态局部变量跨调用保持: " << nextId() << ", "
              << nextId() << ", " << nextId() << "\n";
    cout << "生命周期：从程序启动到程序结束（不是栈，也无需 delete）。\n";
}

// ---------------------------------------------------------------
// 案例 2.6 常量区（rodata）：字符串字面量 vs 栈上拷贝
// ---------------------------------------------------------------
static void case_11_2_6() {
    using namespace std;
    cout << "\n===== 2.6 常量区（rodata） =====\n";

    const char* s1 = "hello";    // "hello" 在 .rodata
    char        s2[] = "hello";  // 拷贝到栈
    cout << "s1(指向 .rodata) 地址: " << static_cast<const void*>(s1) << "\n";
    cout << "s2(栈上拷贝)     地址: " << static_cast<void*>(s2) << "\n";

    // s1[0] = 'H';  // ❌ 段错误（修改 rodata）——危险行已注释：
    cout << "s1[0] = 'H';  // ❌ 若打开：对只读的 .rodata 写入 -> 段错误(Segfault)\n";
    s2[0] = 'H';    // ✅ 修改栈拷贝，OK
    cout << "s2[0] = 'H';  -> s2 = \"" << s2 << "\"（安全，改的是栈拷贝）\n";
}

// ---------------------------------------------------------------
// 案例 3.1 用 nm / objdump 查看变量所在段（单文件内无法真正执行 nm，
//          打印文档代码与命令，说明输出含义；并给出本案例对应的
//          文件作用域变量地址供对照）
// ---------------------------------------------------------------
static void case_11_3_1() {
    using namespace std;
    cout << "\n===== 3.1 用 nm / objdump 查看变量所在段 =====\n";

    cout << "文档示例 memmap.cpp（各变量分属不同段）：\n";
    cout << "  int   g_init = 42;       // .data\n";
    cout << "  int   g_bss;             // .bss\n";
    cout << "  const char* g_ro = \"hi\"; // 字符串在 .rodata\n";
    cout << "  static int g_static = 1; // .data\n";
    cout << "  int main() { int local = 5; static int s_local = 7;\n";
    cout << "               int* heap = new int(9); delete heap; return 0; }\n";

    cout << "\n验证命令：\n";
    cout << "  g++ -g -c memmap.cpp -o memmap.o\n";
    cout << "  nm memmap.o | sort\n";

    cout << "\n预期输出（节选）：\n";
    cout << "  0000000000000000 D g_init        # D = .data\n";
    cout << "  0000000000000004 d g_static      # d = .data, 内部链接\n";
    cout << "  0000000000000000 B g_bss         # B = .bss\n";
    cout << "  0000000000000000 R g_ro          # R = .rodata\n";
    cout << "  0000000000000000 T main          # T = .text\n";

    cout << "\n本文件里的对应变量（运行时实际地址）：\n";
    cout << "  ch11_g_init   -> " << static_cast<void*>(&ch11_g_init) << " (D/data)\n";
    cout << "  ch11_g_bss    -> " << static_cast<void*>(&ch11_g_bss) << " (B/bss)\n";
    cout << "  ch11_g_static -> " << static_cast<void*>(&ch11_g_static) << " (d/data,内部链接)\n";
    cout << "  \"hello\"       -> " << static_cast<const void*>(ch11_g_str) << " (R/rodata)\n";
}

// ---------------------------------------------------------------
// 案例 3.2 用一段代码打印各类变量地址（文档原例，全局变量见文件头）
// ---------------------------------------------------------------
static void case_11_3_2() {
    using namespace std;
    cout << "\n===== 3.2 打印各类变量地址（五区位置一目了然） =====\n";

    cout << "代码  &case_11_3_2   : " << reinterpret_cast<void*>(&case_11_3_2) << "\n";
    cout << "全局  ch11_g_init    : " << &ch11_g_init << "\n";
    cout << "全局  ch11_g_bss     : " << &ch11_g_bss << "\n";
    cout << "常量  \"hello\"        : " << static_cast<const void*>(ch11_g_str) << "\n";

    int      local  = 5;
    static int s_local = 7;
    int*     heap   = new int(9);
    cout << "栈    local          : " << &local << "\n";
    cout << "全局  s_local        : " << &s_local << "\n";
    cout << "堆    *heap          : " << heap << "\n";
    delete heap;

    cout << "\n读法（对照文档典型输出）：代码区最低，往上依次是 .rodata / .data /\n"
              ".bss；堆地址在中间；栈地址最高得多（0x7ff... 开头）。\n";
}

// ---------------------------------------------------------------
// 案例 4.3 链接性（Linkage）：a.cpp / b.cpp 双翻译单元示例
// 单文件无法演示跨翻译单元链接，此处打印代码与说明。
// ---------------------------------------------------------------
static void case_11_4_3() {
    using namespace std;
    cout << "\n===== 4.3 链接性：内部 / 外部 / 无链接 =====\n";

    cout << "文档示例（a.cpp）：\n";
    cout << "  int g_x = 10;          // 外部链接\n";
    cout << "  static int g_y = 20;   // 内部链接：仅 a.cpp 可见\n";
    cout << "  namespace { int g_z = 30; }  // 内部链接（匿名命名空间）\n";
    cout << "文档示例（b.cpp）：\n";
    cout << "  extern int g_x;  // ✅ OK\n";
    cout << "  extern int g_y;  // ❌ 链接错误：g_y 是内部链接\n";

    cout << "\n三种链接性：\n";
    cout << "  无链接   -> 函数内局部变量\n";
    cout << "  内部链接 -> static 全局 / 匿名命名空间（本文件 ch11_g_static 即是）\n";
    cout << "  外部链接 -> 普通全局变量 / 函数\n";

    cout << "\n本文件对照：ch11_g_static = " << ch11_g_static
              << "（static -> 内部链接），地址 " << &ch11_g_static << "\n";
}

// ---------------------------------------------------------------
// 案例 4.4 三者的组合关系矩阵：六种组合逐个演示
// ---------------------------------------------------------------
static void case_11_4_4() {
    using namespace std;
    cout << "\n===== 4.4 作用域 / 存储期 / 链接性 组合矩阵 =====\n";

    // 1. 块作用域 + 自动存储期 + 无链接（最常见）
    {
        int x = 1;
        cout << "组合1 块+自动+无链接      : int x = " << x << "，地址 " << &x << "（栈）\n";
    }

    // 2. 块作用域 + 静态存储期 + 无链接
    {
        static int counter = 0;
        ++counter;
        cout << "组合2 块+静态存储期       : counter = " << counter
                  << "，地址 " << &counter << "（全局区，跨调用保持）\n";
    }

    // 3. 文件作用域 + 静态存储期 + 内部链接
    ++ch11_g_count;
    cout << "组合3 文件+静态+内部链接  : ch11_g_count = " << ch11_g_count << "\n";

    // 4. 文件作用域 + 静态存储期 + 外部链接
    ++ch11_g_total;
    cout << "组合4 文件+静态+外部链接  : ch11_g_total = " << ch11_g_total << "\n";

    // 5. 块作用域 + 线程存储期 + 无链接
    {
        thread_local int tls = 0;
        ++tls;
        cout << "组合5 块+线程存储期       : tls = " << tls
                  << "（TLS，每线程一份；主线程内值 " << tls << "）\n";
    }

    // 6. 块作用域 + 动态存储期 + 无链接
    {
        int* p = new int(42);
        cout << "组合6 块+动态存储期       : *p = " << *p << "，地址 " << p << "（堆）\n";
        delete p;
    }
}

// ---------------------------------------------------------------
// 案例 5 栈帧机制：函数调用如何利用栈
// ---------------------------------------------------------------
static void case_11_5() {
    using namespace std;
    cout << "\n===== 5 栈帧机制：函数调用如何利用栈 =====\n";

    // 文档原例：int add(int a, int b) { int sum = a + b; return sum; }
    int a = 3, b = 4;
    auto add = [](int a, int b) {
        int sum = a + b;
        cout << "  [add 内部] &a = " << static_cast<const void*>(&a)
                  << ", &b = " << static_cast<const void*>(&b)
                  << ", &sum = " << static_cast<const void*>(&sum) << "\n";
        return sum;
    };
    int x = add(a, b);
    cout << "调用 add(3, 4) -> x = " << x << "\n";
    cout << "  [外层] &a = " << static_cast<const void*>(&a)
              << ", &b = " << static_cast<const void*>(&b) << "\n";
    cout << "观察：add 内参数/局部变量的地址与外层不同 -> 每次调用建立独立栈帧。\n";

    // 栈向下生长验证：有界递归（安全，深度 5，不会栈溢出）
    cout << "\n栈向下生长验证（有界递归，深度 5，不是文档的无限递归）：\n";
    int depth = 0;
    auto rec = [&](auto&& self, int d) -> void {
        int pad = 0;
        cout << "  深度 " << d << " 的局部变量地址: " << &pad << "\n";
        if (d < 5) self(self, d + 1);
        (void)depth;
    };
    rec(rec, 1);
    cout << "地址随深度递减 -> 栈向低地址生长。\n";

    // 栈溢出示例（文档：void rec() { rec(); } 与 int huge[10'000'000];）
    cout << "\n⚠ 文档的危险示例已注释，勿在本程序中执行：\n";
    // void rec() { rec(); }                  // 无限递归 -> 栈溢出
    // void f() { int huge[10'000'000]; }     // 40 MB > 8 MB -> 栈溢出
    cout << "  // void rec() { rec(); }               // 无限递归 -> 栈溢出\n";
    cout << "  // void f() { int huge[10'000'000]; }   // 40MB > 8MB -> 栈溢出\n";
    cout << "正确做法：超大数据放堆（new / std::vector）。\n";
}

// ---------------------------------------------------------------
// 案例 6 堆分配：new/malloc 究竟在做什么（含栈 vs 堆耗时量级对比）
// ---------------------------------------------------------------
static void case_11_6() {
    using namespace std;
    cout << "\n===== 6 堆分配：new 在做什么 + 栈/堆耗时量级 =====\n";

    // 文档描述的一次 new Foo(1,2)：operator new 找空闲块 -> 分裂 ->
    // 以返回地址作为 this 调用构造函数 -> 赋给 p。
    struct Foo {
        int a, b;
        Foo(int a_, int b_) : a(a_), b(b_) {}
    };
    Foo* p = new Foo(1, 2);
    cout << "new Foo(1,2) 完成：a=" << p->a << ", b=" << p->b << "，地址 " << p << "\n";
    delete p;  // 先析构 Foo::~Foo()，再把内存归还自由列表
    cout << "delete p 完成：析构 + operator delete 归还自由列表（可能合并相邻空闲块）\n";

    // 关键差距实测（量级演示，具体数值因机器而异）
    constexpr int kN = 100000;
    volatile int sink = 0;

    auto t0 = chrono::steady_clock::now();
    for (int i = 0; i < kN; ++i) {
        int local = i;          // 栈对象：移动栈指针即可
        sink = sink + local;
    }
    auto t1 = chrono::steady_clock::now();
    for (int i = 0; i < kN; ++i) {
        int* q = new int(i);    // 堆对象：找块 + (锁) + 构造
        sink = sink + *q;
        delete q;
    }
    auto t2 = chrono::steady_clock::now();

    auto stackNs = chrono::duration_cast<chrono::nanoseconds>(t1 - t0).count() / kN;
    auto heapNs  = chrono::duration_cast<chrono::nanoseconds>(t2 - t1).count() / kN;
    cout << "实测均耗时（量级参考）：栈对象 ~" << stackNs << " ns/次，"
              << "new+delete ~" << heapNs << " ns/次\n";
    cout << "文档参考量级：栈 ~1ns；一次 new ~50-200ns；一次系统调用 ~1-10us。\n";
    cout << "结论：性能敏感的循环里绝不要 new。\n";
    (void)sink;
}

// ---------------------------------------------------------------
// 案例 7.1 局部对象：随作用域结束而析构
// ---------------------------------------------------------------
static void case_11_7_1() {
    using namespace std;
    cout << "\n===== 7.1 局部对象：随作用域结束而析构 =====\n";

    struct Tracer {
        string name;
        explicit Tracer(string n) : name(std::move(n)) {
            cout << "  构造 " << name << "（栈对象）\n";
        }
        ~Tracer() { cout << "  析构 " << name << "（离开作用域自动调用）\n"; }
    };

    cout << "进入外层作用域\n";
    {
        string s = "hello";  // 构造在栈
        Tracer t("s 的哨兵");
        cout << "  string s = \"" << s << "\" 已构造\n";
    }  // ← 离开作用域 -> s.~string() 自动调
    cout << "离开外层作用域：析构顺序与构造相反（t 先于 s 的哨兵顺序体现 RAII）\n";
}

// ---------------------------------------------------------------
// 案例 7.2 静态对象：贯穿程序生命（单例 Logger）
// ---------------------------------------------------------------
static void case_11_7_2() {
    using namespace std;
    cout << "\n===== 7.2 静态对象：贯穿程序生命（单例模式） =====\n";

    struct Ch11Logger {
        Ch11Logger()  { cout << "  [Logger] 构造（仅第一次调用时执行）\n"; }
        ~Ch11Logger() { cout << "  [Logger] 析构（程序退出时调用）\n"; }
        void write(const string& msg) { cout << "  [Logger] " << msg << "\n"; }
    };

    auto logger = []() -> Ch11Logger& {
        static Ch11Logger inst;  // 首次进入函数时构造（C++11 起线程安全）
        return inst;
    };

    logger().write("第一次调用 -> 触发构造");
    logger().write("第二次调用 -> 复用同一实例");
    logger().write("第三次调用 -> 仍是同一实例");
    cout << "静态局部对象地址: " << &logger()
              << "（全局区；析构发生在 main 结束之后，输出会出现在程序最后）\n";
}

// ---------------------------------------------------------------
// 案例 7.3 堆对象：必须手动释放（或交给智能指针）
// ---------------------------------------------------------------
static void case_11_7_3() {
    using namespace std;
    cout << "\n===== 7.3 堆对象：手动释放 vs 智能指针（RAII） =====\n";

    struct Foo {
        explicit Foo(int v) : v(v) { cout << "  Foo(" << v << ") 构造\n"; }
        ~Foo() { cout << "  Foo(" << v << ") 析构\n"; }
        int v;
    };

    cout << "-- ❌ 老 C++ 风格：容易漏 delete --\n";
    {
        Foo* p = new Foo(1);
        // ... 中间 throw 异常或 return 都会泄漏（文档原注释）
        cout << "  正常路径 delete p：\n";
        delete p;
        // 若在 delete 之前 return / throw，则泄漏 —— 这就是风险
    }

    cout << "-- ✅ 现代 C++：智能指针自动释放 --\n";
    {
        auto p = std::make_unique<Foo>(2);
        cout << "  unique_ptr 持有 Foo(" << p->v << ")\n";
        // 不论怎么走（return / throw），离开作用域 unique_ptr 析构自动 delete
        try {
            cout << "  模拟中途抛异常...\n";
            throw runtime_error("boom");
        } catch (const exception& e) {
            cout << "  捕获异常: " << e.what()
                      << " —— unique_ptr 仍会自动释放（见下方 Foo 析构输出）\n";
        }
    }
    cout << "RAII：把「资源生命周期」绑定到「栈对象的生命周期」。\n";
}

// ---------------------------------------------------------------
// 案例 8.1 经典内存错误①：返回局部变量的指针/引用
// ---------------------------------------------------------------
static void case_11_8_1() {
    using namespace std;
    cout << "\n===== 8.1 返回局部变量的指针/引用（未定义行为） =====\n";
    // 文档原例：
    //   int& bad() { int x = 42; return x; }   // ❌ 函数返回后 x 已析构
    //   int main() { int& r = bad(); cout << r; }  // ❌ 未定义行为
    cout << "  // int& bad() { int x = 42; return x; }  // ❌ x 出函数即销毁，引用悬空\n";
    cout << "  // int& r = bad(); cout << r;            // ❌ 未定义行为\n";
    cout << "这行如果打开：读到已销毁栈帧里的垃圾值，或直接段错误。\n";
    cout << "安全替代：返回值（拷贝/RVO）、static 变量、或由调用方传入的引用。\n";
    {
        int x = 42;                       // ✅ 正确示范：返回值的拷贝
        auto good = [](int v) { return v; };
        cout << "安全写法 good(x) = " << good(x) << "（按值返回，无悬空）\n";
    }
}

// ---------------------------------------------------------------
// 案例 8.2 经典内存错误②：use-after-free（释放后使用）
// ---------------------------------------------------------------
static void case_11_8_2() {
    using namespace std;
    cout << "\n===== 8.2 use-after-free（释放后使用） =====\n";
    // 文档原例：
    //   int* p = new int(1);
    //   delete p;
    //   *p = 2;   // ❌ p 已悬空
    cout << "  // int* p = new int(1);\n";
    cout << "  // delete p;\n";
    cout << "  // *p = 2;   // ❌ p 已悬空\n";
    cout << "这行如果打开：写入已归还分配器的内存，可能破坏堆元数据或写坏其他对象\n";
    cout << "（可能当时不崩溃，但埋下随机崩溃的雷）。\n";
    {
        int* p = new int(1);
        int snapshot = *p;  // ✅ 释放前把值取出来
        delete p;
        p = nullptr;        // ✅ 释放后立刻置空，杜绝误用
        cout << "安全姿势：delete 后置空指针（p = nullptr），释放前快照值 = "
                  << snapshot << "\n";
    }
}

// ---------------------------------------------------------------
// 案例 8.3 经典内存错误③：double-free（重复释放）
// ---------------------------------------------------------------
static void case_11_8_3() {
    using namespace std;
    cout << "\n===== 8.3 double-free（重复释放） =====\n";
    // 文档原例：
    //   int* p = new int(1);
    //   delete p;
    //   delete p;   // ❌ 段错误或堆破坏
    cout << "  // int* p = new int(1);\n";
    cout << "  // delete p;\n";
    cout << "  // delete p;   // ❌ 段错误或堆破坏\n";
    cout << "这行如果打开：同一块内存归还两次 -> 分配器元数据被破坏，\n";
    cout << "轻则 abort(\"malloc: double free\")，重则后续任意分配随机崩溃。\n";
    {
        int* p = new int(1);
        delete p;
        p = nullptr;
        delete p;  // ✅ delete nullptr 是安全的（标准明确规定为无操作）
        cout << "安全姿势：delete 后 p = nullptr，第二次 delete nullptr 无害。\n";
    }
}

// ---------------------------------------------------------------
// 案例 8.4 经典内存错误④：内存泄漏（Memory Leak）
// ---------------------------------------------------------------
static void case_11_8_4() {
    using namespace std;
    cout << "\n===== 8.4 内存泄漏（Memory Leak） =====\n";
    // 文档原例：
    //   void f() {
    //       int* p = new int(1);
    //       if (some_error) return;  // ❌ 漏 delete，每次调用泄漏 4 字节
    //       delete p;
    //   }
    cout << "  // int* p = new int(1);\n";
    cout << "  // if (some_error) return;  // ❌ 提前 return 漏 delete\n";
    cout << "  // delete p;\n";
    cout << "这行如果打开：每次走错误分支泄漏 4 字节；长时服务累计 -> OOM。\n";
    cout << "验证方法（文档）：valgrind --tool=memcheck ./a.out\n";

    // 安全演示：用 RAII 保证所有分支都不泄漏（等价正确写法）
    auto f = [](bool some_error) {
        auto p = std::make_unique<int>(1);      // ✅ RAII：任何分支都会释放
        if (some_error) {
            cout << "  错误分支 return（unique_ptr 自动释放，无泄漏）\n";
            return -1;
        }
        cout << "  正常分支使用 *p = " << *p << " 后自动释放\n";
        return *p;
    };
    f(true);
    f(false);
}

// ---------------------------------------------------------------
// 案例 8.5 经典内存错误⑤：数组越界（Buffer Overflow）
// ---------------------------------------------------------------
static void case_11_8_5() {
    using namespace std;
    cout << "\n===== 8.5 数组越界（Buffer Overflow） =====\n";
    // 文档原例：
    //   int arr[5] = {1,2,3,4,5};
    //   arr[5] = 10;    // ❌ 越界一格
    //   arr[100] = 99;  // ❌ 越界很多 -> 可能写坏栈帧 / 返回地址
    cout << "  // int arr[5] = {1,2,3,4,5};\n";
    cout << "  // arr[5] = 10;    // ❌ 越界一格\n";
    cout << "  // arr[100] = 99;  // ❌ 越界很多 -> 可能写坏栈帧 / 返回地址\n";
    cout << "这行如果打开：裸数组不做边界检查，轻则数据损坏，重则被利用做安全攻击。\n";

    // 安全对照：std::vector::at() 会做边界检查并抛异常（可捕获）
    vector<int> arr{1, 2, 3, 4, 5};
    try {
        cout << "  vector 版 arr.at(5) -> ";
        cout << arr.at(5) << "\n";  // 抛出 std::out_of_range
    } catch (const out_of_range& e) {
        cout << "捕获 std::out_of_range: " << e.what() << "\n";
    }
}

// ---------------------------------------------------------------
// 案例 8.6 经典内存错误⑥：栈溢出（Stack Overflow）
// ---------------------------------------------------------------
static void case_11_8_6() {
    using namespace std;
    cout << "\n===== 8.6 栈溢出（Stack Overflow） =====\n";
    // 文档原例：
    //   void f() { int huge[10'000'000]; }   // 40 MB > 默认 8 MB 栈 -> 溢出
    cout << "  // void f() { int huge[10'000'000]; }  // 40MB > 8MB 栈上限\n";
    cout << "这行如果打开：进程收到 SIGSEGV（段错误）直接崩溃。\n";
    cout << "查看栈上限命令：ulimit -s（Linux 默认 8 MB）。\n";

    // 正确做法（文档 10 章陷阱 4 的正解）：超大数据放堆
    vector<int> img(1024 * 1024);  // 4 MB，vector 内部用堆，栈无压力
    img[0] = 42;
    cout << "正确做法：std::vector<int> img(1024*1024)（堆上），img[0] = "
              << img[0] << "\n";
}

// ---------------------------------------------------------------
// 案例 10 本章新手陷阱 Top 5
// ---------------------------------------------------------------
static void case_11_10() {
    using namespace std;
    cout << "\n===== 10 本章新手陷阱 Top 5 =====\n";

    // ---- 陷阱 1：以为 static 局部变量在「栈」上 ----
    cout << "[陷阱1] static 局部变量不在栈，在 .data 全局区：\n";
    {
        static int x = 0;   // ❌ 认知错误示例：不在栈，在 .data 全局区
        int local = 0;
        ++x;
        cout << "  static x  地址: " << &x << "（全局区）\n";
        cout << "  local     地址: " << &local << "（栈，0x7ff...）\n";
        cout << "  ++x 后 x = " << x << "（跨调用保持值）\n";
    }

    // ---- 陷阱 2：返回局部变量的指针 ----
    cout << "[陷阱2] 返回局部变量的指针（文档 msg() 示例，危险行注释）：\n";
    //   const char* msg() {
    //       char buf[32];
    //       sprintf(buf, "hi");
    //       return buf;   // ❌ buf 出函数即销毁
    //   }
    cout << "  // const char* msg() { char buf[32]; sprintf(buf,\"hi\");\n";
    cout << "  //                      return buf; }  // ❌ buf 出函数即销毁\n";
    cout << "这行如果打开：返回悬空指针，调用方读到垃圾数据（未定义行为）。\n";
    {
        // 安全替代：返回 std::string
        auto msg = []() { return string("hi"); };
        cout << "  安全替代: return std::string(\"hi\") -> \"" << msg() << "\"\n";
    }

    // ---- 陷阱 3：以为字符串字面量可改 ----
    cout << "[陷阱3] 字符串字面量在 .rodata，不可改：\n";
    //   char* s = "hello";   // C++11 后甚至编译警告
    //   s[0] = 'H';          // ❌ 段错误（写 .rodata）
    cout << "  // char* s = \"hello\"; s[0] = 'H';  // ❌ 段错误（写 .rodata）\n";
    cout << "这行如果打开：向只读段写入 -> SIGSEGV。\n";

    // ---- 陷阱 4：在栈上放超大数组 ----
    cout << "[陷阱4] 栈上放超大数组 -> 栈溢出；正解是 std::vector（内部用堆）：\n";
    //   void f() { int img[1024 * 1024 * 4]; }   // 16 MB -> 栈溢出
    vector<int> img(1024 * 1024 * 4);  // ✅ 正解：vector，内部用堆
    img.back() = 1;
    cout << "  vector<int> img(1024*1024*4) 成功，img.back() = " << img.back() << "\n";

    // ---- 陷阱 5：忘记每个 new[] 配 delete[] ----
    cout << "[陷阱5] new[] 必须配 delete[]：\n";
    //   int* arr = new int[100];
    //   delete arr;     // ❌ 必须 delete[]，否则只析构第一个 + 错误的释放
    //   delete[] arr;   // ✅
    cout << "  // int* arr = new int[100];\n";
    cout << "  // delete arr;    // ❌ 未定义行为：只析构第一个 + 错误的释放方式\n";
    cout << "  // delete[] arr;  // ✅\n";
    cout << "这行如果打开：对 new[] 的内存用标量 delete -> 未定义行为（堆破坏/崩溃）。\n";
    {
        int* arr = new int[100]{};  // ✅ 正确配对演示
        arr[0] = 7;
        delete[] arr;
        cout << "  正确配对演示：new int[100] + delete[] 通过，arr[0] 曾为 7\n";
    }
}

// ---------------------------------------------------------------
// 案例 11 思考题（挑可运行题给出演示，其余打印题目与思路）
// ---------------------------------------------------------------
static void case_11_11() {
    using namespace std;
    cout << "\n===== 11 思考题（附演示） =====\n";

    cout << "Q1  打印全局/静态局部/堆/栈变量地址并画出相对位置：\n";
    {
        static int s_local = 0;
        int local = 0;
        int* heap = new int(0);
        cout << "  全局     : " << &ch11_g_init << "\n";
        cout << "  静态局部 : " << &s_local << "\n";
        cout << "  堆       : " << heap << "\n";
        cout << "  栈       : " << &local << "\n";
        delete heap;
        cout << "  相对位置：代码/常量/全局区(低) < 堆(中) < 栈(高 0x7ff...)\n";
    }

    cout << "Q2  static 在 C 中 2 种含义（文件内可见 / 静态存储期）；"
              "在 C++ 中更多（静态成员、静态局部变量等）。\n";
    cout << "Q3  5 种「无链接」场景：函数内局部变量、函数参数、"
              "静态局部变量、类非静态成员、thread_local 局部变量。\n";
    cout << "Q4  递归过深 -> 栈耗尽 -> 触碰栈保护页 -> 内核发 SIGSEGV，"
              "是瞬间的段错误而非「慢死」。\n";
    cout << "Q5  delete p（缺 []）对 new int[5] 是未定义行为：不会正确析构/释放，\n"
              "堆元数据可能被破坏 -> 后续随机崩溃。\n";
    cout << "Q6  64 位理论地址空间 2^48 级别（256TB），实际受 RAM+swap+overcommit 限制；\n"
              "new 到进程 OOM 或系统拒绝分配为止。\n";
    cout << "Q7  故意制造泄漏并用 valgrind 验证：new int[100] 不 delete，\n"
              "valgrind --tool=memcheck ./a.out 会报 \"definitely lost: 400 bytes\"。\n";
    cout << "Q8  栈比堆快的三条理由：①只移动栈指针，无搜索；②无锁；③栈内存\n"
              "热在缓存，且分配释放天然配对（编译期算好偏移）。\n";
    cout << "Q9  thread_local：每线程一份实例（TLS 段），线程创建/销毁时分配释放；\n"
              "static：整个程序一份，程序启动/结束时初始化/释放。\n";
    cout << "Q10 实时函数避免 new/malloc：预分配内存池/对象池、栈上缓冲、\n"
              "std::pmr::monotonic_buffer_resource、禁止隐式分配（string/vector 预留）。\n";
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
    {"2.3",   "全局/静态区（Data + BSS）", case_11_2_3},
    {"2.6",   "常量区（rodata）", case_11_2_6},
    {"3.1",   "用 nm / objdump 查看变量所在段", case_11_3_1},
    {"3.2",   "打印各类变量地址", case_11_3_2},
    {"4.3",   "链接性（Linkage）", case_11_4_3},
    {"4.4",   "三大属性组合矩阵", case_11_4_4},
    {"5",     "栈帧机制", case_11_5},
    {"6",     "堆分配：new/malloc 究竟在做什么", case_11_6},
    {"7.1",   "局部对象：随作用域结束而析构", case_11_7_1},
    {"7.2",   "静态对象：贯穿程序生命", case_11_7_2},
    {"7.3",   "堆对象：必须手动释放（RAII）", case_11_7_3},
    {"8.1",   "经典内存错误①返回局部引用", case_11_8_1},
    {"8.2",   "经典内存错误②use-after-free", case_11_8_2},
    {"8.3",   "经典内存错误③double-free", case_11_8_3},
    {"8.4",   "经典内存错误④内存泄漏", case_11_8_4},
    {"8.5",   "经典内存错误⑤数组越界", case_11_8_5},
    {"8.6",   "经典内存错误⑥栈溢出", case_11_8_6},
    {"10",    "本章新手陷阱 Top 5", case_11_10},
    {"11",    "思考题（附演示）", case_11_11},
};

static void printMenu() {
    std::cout << "\n========== ch11_memory_model 案例菜单 ==========\n";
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
