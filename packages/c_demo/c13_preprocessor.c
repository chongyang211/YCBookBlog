/* ============================================================================
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/13.预处理器.md
 * 章节标题: 13. 预处理器
 * 编译命令: clang -std=c11 -Wall c13_preprocessor.c -o c13
 * 用法说明: ./c13 进交互菜单；./c13 13.3 直接跑指定案例（支持前缀匹配）；a=全部运行
 * 编号说明: 源文档一级标题为「13.预处理器」，但其内部小节标题误写为 12.x
 *           （如「12.3 define定义宏」）。本文件统一按章号编为 13.x，
 *           每个案例注释中注明对应的原文小节号。
 * 备注: 文档中会触发编译错误/警告的写法（#error/#warning）以及有副作用的
 *       宏用法（SQUARE(a++)）均已注释化，改为打印解释，保证可编译可运行。
 * ========================================================================== */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================ 文件级宏定义（原文档 13.3 / 13.3.1 示例宏） ============================ */

/* 常量宏（原文档 13.3.1 综合案例的定义，13.3 与 13.10 案例复用） */
#define PI 3.14159265358979
#define MAX_SIZE 100

/* 函数宏（注意括号的使用） */
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define ABS(x) ((x) >= 0 ? (x) : -(x))
#define SQUARE(x) ((x) * (x))

/* 字符串化运算符 # */
#define STRINGIFY(x) #x
#define PRINT_VAR(var) printf(#var " = %d\n", var)

/* 连接运算符 ## */
#define CONCAT(a, b) a##b
/* 原文档为 void func_##name()；加 static/(void) 符合本工程 C11 规范，行为不变 */
#define MAKE_FUNC(name) static void func_##name(void) { printf("调用 func_" #name "\n"); }

/* 多行宏 */
#define SWAP(type, a, b) do { \
    type _temp = (a);         \
    (a) = (b);                \
    (b) = _temp;              \
} while(0)

/* 生成函数（供 13.3.1 案例调用） */
MAKE_FUNC(hello)
MAKE_FUNC(world)

/* 多行宏（原文档 13.9 示例） */
#define PRINT_SUM(a, b) \
    printf("%d + %d = %d\n", a, b, (a) + (b))

/* ============================ 条件编译配置（原文档 13.5 / 13.5.1 示例） ============================ */

/* 原文档 13.5.1：编译时定义 gcc -DDEBUG -DPLATFORM=1；
 * 本文件直接定义 DEBUG 以便演示 LOG 宏生效，PLATFORM 由下方 #ifndef 兜底为 0 */
#ifndef PLATFORM
    #define PLATFORM 0  /* 0=通用, 1=Linux, 2=Windows */
#endif

/* 头文件保护（防止重复包含）——原文档 13.5.1 示例结构
 * （原文档在头文件中声明 void my_function(void); 单文件演示无定义体，以注释保留） */
#ifndef MY_HEADER_H
#define MY_HEADER_H
/* 头文件内容... void my_function(void); */
#endif

/* 调试开关：文档原说明为「编译时 -DDEBUG」，本文件直接定义以便演示 */
#define DEBUG 1

/* 原文档 13.5.1：编译日志宏（DEBUG 已定义时输出到 stderr） */
#ifdef DEBUG
    #define LOG(fmt, ...) fprintf(stderr, "[DEBUG %s:%d] " fmt "\n", \
                                  __FILE__, __LINE__, ##__VA_ARGS__)
#else
    #define LOG(fmt, ...)  /* 空定义，Release模式下无开销 */
#endif

/* ============================ 日志/断言宏（原文档 13.10.1 示例） ============================ */

/* 自定义断言宏 */
#define MY_ASSERT(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "断言失败: %s\n  文件: %s\n  行号: %d\n  函数: %s\n", \
                #expr, __FILE__, __LINE__, __func__); \
        abort(); \
    } \
} while(0)

/* 日志级别 */
#define LOG_LEVEL_ERROR 0
#define LOG_LEVEL_WARN  1
#define LOG_LEVEL_INFO  2
#define LOG_LEVEL_DEBUG 3

#ifndef LOG_LEVEL
    #define LOG_LEVEL LOG_LEVEL_INFO
#endif

/* 日志宏 */
#define LOG_ERROR(fmt, ...) do { \
    if (LOG_LEVEL >= LOG_LEVEL_ERROR) \
        fprintf(stderr, "[ERROR] " fmt "\n", ##__VA_ARGS__); \
} while(0)

#define LOG_WARN(fmt, ...) do { \
    if (LOG_LEVEL >= LOG_LEVEL_WARN) \
        fprintf(stderr, "[WARN]  " fmt "\n", ##__VA_ARGS__); \
} while(0)

#define LOG_INFO(fmt, ...) do { \
    if (LOG_LEVEL >= LOG_LEVEL_INFO) \
        printf("[INFO]  " fmt "\n", ##__VA_ARGS__); \
} while(0)

#define LOG_DEBUG(fmt, ...) do { \
    if (LOG_LEVEL >= LOG_LEVEL_DEBUG) \
        printf("[DEBUG] " fmt "\n", ##__VA_ARGS__); \
} while(0)

/* 数组大小宏（类型安全） */
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

/* 位操作宏 */
#define BIT_SET(x, bit)    ((x) |= (1 << (bit)))
#define BIT_CLEAR(x, bit)  ((x) &= ~(1 << (bit)))
#define BIT_CHECK(x, bit)  (((x) >> (bit)) & 1)
#define BIT_TOGGLE(x, bit) ((x) ^= (1 << (bit)))

/* ============================ 案例函数 ============================ */

/* 案例标题：13.2 include头文件（对应原文小节 12.2，语法说明型案例） */
static void case_13_2(void) {
    printf("\n===== 13.2 include头文件 =====\n");
    printf("#include 有两种形式：\n");
    printf("  #include <stdio.h>   // 尖括号: 在系统头文件目录中查找\n");
    printf("  #include \"myheader.h\" // 双引号: 先在当前目录查找，再找系统目录\n");
    printf("预处理器会把 #include 的文件内容原样插入到当前文件中。\n");
    printf("本文件已通过 #include <stdio.h> 等系统头文件演示了尖括号用法。\n");
}

/* 案例标题：13.3 define定义宏（对应原文小节 12.3，宏已在文件级定义） */
static void case_13_3(void) {
    printf("\n===== 13.3 define定义宏 =====\n");
    printf("宏是编译前的简单文本替换，不做类型检查。\n");
    printf("语法: #define MACRO_NAME value（宏定义已在文件级给出）\n");
    printf("PI = %.10f\n", PI);
    printf("SQUARE(6) = %d\n", SQUARE(6));
    printf("注意事项: 用括号包住参数与整体，避免宏展开时的优先级问题。\n");
}

/* 案例标题：13.3.1 综合案例——宏定义的常见用法与陷阱（对应原文小节 12.3.1） */
static void case_13_3_1(void) {
    printf("\n===== 13.3.1 综合案例: 宏定义的常见用法与陷阱 =====\n");
    /* 常量宏 */
    printf("PI = %.10f\n", PI);

    /* 函数宏 */
    int x = 10, y = 20;
    printf("MAX(%d, %d) = %d\n", x, y, MAX(x, y));
    printf("ABS(-42) = %d\n", ABS(-42));

    /* 宏的陷阱：副作用（文档原写法有未定义行为，已注释并改为打印解释） */
    int a = 5;
    printf("\n=== 宏的陷阱 ===\n");
    printf("SQUARE(a++) 前 a=%d\n", a);
    /* 文档原写法（已注释）：
     * int result = SQUARE(a++);
     * SQUARE(a++) 展开为 ((a++) * (a++))，a 被递增两次！
     * 若真的执行，通常得到 result=25、a=7 这类难以预料的结果（求值顺序未定义） */
    printf("SQUARE(a++) 展开为 ((a++)*(a++)): 若执行，result=25 且 a 从 5 变成 7（被递增2次！）\n");
    printf("正确做法: 不要给宏传带副作用的表达式，改用普通变量或 inline 函数\n");

    /* 字符串化 */
    printf("\n=== 字符串化 ===\n");
    int count = 42;
    PRINT_VAR(count);  /* 展开为 printf("count" " = %d\n", count); */
    printf("STRINGIFY(hello) = %s\n", STRINGIFY(hello));

    /* 连接运算符 */
    printf("\n=== 连接运算符 ===\n");
    int CONCAT(my, var) = 100;  /* 展开为 int myvar = 100; */
    printf("myvar = %d\n", myvar);
    func_hello();
    func_world();

    /* SWAP宏 */
    printf("\n=== SWAP宏 ===\n");
    int p = 10, q = 20;
    printf("交换前: p=%d, q=%d\n", p, q);
    SWAP(int, p, q);
    printf("交换后: p=%d, q=%d\n", p, q);

    /* 思考题提示（详见文档 13.3.1） */
    printf("\n思考题提示:\n");
    printf("  1) #define SQUARE(x) x * x 不加括号: SQUARE(2+3) 展开为 2+3*2+3 = 11，而非 25\n");
    printf("  2) # 把参数变成字符串，## 把两个标记拼接成一个标记，常用于生成代码\n");
    printf("  3) _Generic 可按表达式类型选择分支，弥补宏没有类型检查的缺陷\n");
}

/* 案例标题：13.4 undef取消定义宏（对应原文小节 12.4） */
static void case_13_4(void) {
    printf("\n===== 13.4 undef取消定义宏 =====\n");
    /* #undef 取消已定义的宏，之后可以重新定义。
     * 为不影响其他案例，演示完会把 PI 恢复为文件级定义值。 */
#undef PI
#define PI 3.14159 /* 文档示例值：先取消再重新定义 */
    printf("重新定义后的 PI = %.5f\n", PI);
#undef PI
#define PI 3.14159265358979 /* 恢复文件级定义，避免影响后续案例 */
    printf("已 #undef 并恢复文件级 PI，验证: PI = %.10f\n", PI);
}

/* 案例标题：13.5 条件编译（对应原文小节 12.5） */
static void case_13_5(void) {
    printf("\n===== 13.5 条件编译 =====\n");
    /* 文档示例中的 #define DEBUG 1 已提升到文件级定义，此处直接使用 */
#if DEBUG
    printf("Debug mode is on.\n");
#else
    printf("Debug mode is off.\n");
#endif
    printf("未选中的分支在编译阶段就被丢弃，完全不会生成机器码。\n");
}

/* 13.5.1 综合案例的辅助函数（原文档函数名 print_platform，按工程规范加前缀） */
static void c13_print_platform(void) {
#if PLATFORM == 1
    printf("平台: Linux\n");
#elif PLATFORM == 2
    printf("平台: Windows\n");
#else
    printf("平台: 通用\n");
#endif
}

/* 原文档函数名 check_compiler。
 * 改编说明：原文先检查 __GNUC__，但 clang 为兼容 GCC 也定义了 __GNUC__，
 * 在 macOS/clang 下会误报为 GCC，因此这里把 __clang__ 检查提前 */
static void c13_check_compiler(void) {
#if defined(__clang__)
    printf("编译器: Clang %d.%d\n", __clang_major__, __clang_minor__);
#elif defined(__GNUC__)
    printf("编译器: GCC %d.%d\n", __GNUC__, __GNUC_MINOR__);
#elif defined(_MSC_VER)
    printf("编译器: MSVC %d\n", _MSC_VER);
#else
    printf("编译器: 未知\n");
#endif
}

/* 案例标题：13.5.1 综合案例——条件编译的实际应用（对应原文小节 12.5.1） */
static void case_13_5_1(void) {
    printf("\n===== 13.5.1 综合案例: 条件编译的实际应用 =====\n");
    /* PLATFORM 未定义时由文件级 #ifndef PLATFORM 兜底为 0（通用） */
    c13_print_platform();
    c13_check_compiler();

    LOG("程序启动");
    LOG("变量值: x=%d, y=%d", 10, 20);

    /* C标准版本检测 */
#if __STDC_VERSION__ >= 201112L
    printf("C标准: C11或更高\n");
#elif __STDC_VERSION__ >= 199901L
    printf("C标准: C99\n");
#else
    printf("C标准: C89/C90\n");
#endif

    /* 思考题提示（详见文档 13.5.1） */
    printf("\n思考题提示:\n");
    printf("  1) #ifdef DEBUG 只看是否定义；#if DEBUG 还看值——#define DEBUG 0 时\n");
    printf("     前者成立、后者不成立\n");
    printf("  2) #pragma once 简洁不会重定义冲突，但非标准；#ifndef 兼容性最好\n");
    printf("  3) 跨平台 sleep 可用 #if defined(_WIN32) 包 Sleep，#else 包 usleep\n");
}

/* 案例标题：13.6 pragma特定功能（对应原文小节 12.6，含 12.6.1~12.6.9 说明） */
static void case_13_6(void) {
    printf("\n===== 13.6 pragma特定功能 =====\n");
    /* #pragma 是编译器特定指令。多数子项（#pragma warning/region/comment/omp）
     * 在 macOS clang 下不可运行或需额外环境，这里用可移植的
     * #pragma pack 做可运行演示（原文 12.6.4），其余以打印说明呈现。 */
#pragma pack(push, 1)  /* 1字节对齐 */
    struct c13_TightStruct {
        char a;
        int b;
    };
#pragma pack(pop)      /* 恢复默认对齐 */
    struct c13_NormalStruct {
        char a;
        int b;
    };

    printf("默认对齐:   sizeof(struct c13_NormalStruct) = %zu\n", sizeof(struct c13_NormalStruct));
    printf("pack(1)后:  sizeof(struct c13_TightStruct) = %zu\n", sizeof(struct c13_TightStruct));

    printf("\n其他常见 #pragma（说明）：\n");
    printf("  #pragma once                  - 头文件只被编译一次（非标准但广泛支持）\n");
    printf("  #pragma message(\"...\")        - 编译时输出消息\n");
    printf("  #pragma warning(disable:4996) - MSVC 禁用特定警告\n");
    printf("  #pragma region / endregion    - MSVC 可折叠代码区域\n");
    printf("  #pragma omp parallel for      - OpenMP 并行计算（需开启 -fopenmp）\n");
    printf("  #pragma comment(lib, \"...\")   - Windows 链接库\n");
    printf("注意: #pragma 可移植性差，尽量用标准替代方案（如 #ifndef 头文件保护）\n");
}

/* 案例标题：13.7 错误或警告信息（对应原文小节 12.7，安全化改编） */
static void case_13_7(void) {
    printf("\n===== 13.7 错误或警告信息 =====\n");
    /* 文档原写法（编译期就会触发，故仅注释展示，不保留 #warning）：
     *   #ifndef VERSION
     *       #error "VERSION is not defined!"
     *   #endif
     *   #ifndef DEBUG
     *       #warning "DEBUG is not defined!"
     *   #endif
     * 下面写成「条件满足时无事发生」的可编译形式演示同样的检查逻辑。 */
#ifndef C13_VERSION_DEMO
#define C13_VERSION_DEMO 100
#endif
#if C13_VERSION_DEMO < 1
#error "C13_VERSION_DEMO 必须至少为 1"
#endif
    printf("VERSION 检查通过（C13_VERSION_DEMO=%d），#error 未触发\n", C13_VERSION_DEMO);

    /* C11 编译期断言 _Static_assert：条件不满足时编译直接报错 */
    _Static_assert(sizeof(int) >= 4, "int 至少应为 4 字节");
    printf("_Static_assert(sizeof(int) >= 4) 检查通过\n");
    printf("要点: #error/#warning 都在预处理阶段报错，常用于配置检查与平台限制\n");
}

/* 案例标题：13.8 预定义宏（对应原文小节 12.8） */
static void case_13_8(void) {
    printf("\n===== 13.8 预定义宏 =====\n");
    printf("Date: %s\n", __DATE__);
    printf("Time: %s\n", __TIME__);
    printf("File: %s\n", __FILE__);
    printf("Line: %d\n", __LINE__);
    printf("STDC: %d\n", __STDC__);
}

/* 案例标题：13.9 宏的注意事项（对应原文小节 12.9） */
static void case_13_9(void) {
    printf("\n===== 13.9 宏的注意事项 =====\n");
    /* 1. 宏的副作用：文档原写法已注释（与 13.3.1 陷阱相同）
     *    #define SQUARE(x) ((x) * (x))
     *    int a = 5;
     *    int b = SQUARE(a++);  // 展开为 ((a++) * (a++))，a 被递增两次 */
    printf("1) 宏的副作用: SQUARE(a++) 会把 a 递增两次（详见案例 13.3.1），已注释\n");

    /* 2. 多行宏：用 \ 续行 */
    printf("2) 多行宏 PRINT_SUM 演示:\n");
    PRINT_SUM(3, 4);

    /* 3. 宏与函数的区别 */
    printf("3) 宏与函数的区别: 宏是文本替换、无类型检查、零调用开销；\n");
    printf("   函数有类型检查和调用开销，调试更友好\n");
}

/* 案例标题：13.10 综合示例（对应原文小节 12.10） */
static void case_13_10(void) {
    printf("\n===== 13.10 综合示例 =====\n");
    /* 文档示例中的 #define PI / #define SQUARE / #define DEBUG 已提升到
     * 文件级定义（PI 取 13.3.1 的高精度值，面积输出与文档一致） */
#ifdef DEBUG
    printf("Debug mode is on.\n");
#endif

    double radius = 5.0;
    double area = PI * SQUARE(radius);
    printf("Area of circle: %.2f\n", area);

    printf("Compiled on %s at %s\n", __DATE__, __TIME__);
}

/* 案例标题：13.10.1 综合案例——预处理器的高级应用：断言和日志系统（对应原文小节 12.10.1） */
static void case_13_10_1(void) {
    printf("\n===== 13.10.1 综合案例: 断言和日志系统 =====\n");
    /* 日志系统演示（LOG_LEVEL 默认 INFO，DEBUG 级别不会输出） */
    LOG_ERROR("这是错误信息");
    LOG_WARN("这是警告信息");
    LOG_INFO("这是普通信息");
    LOG_DEBUG("这是调试信息 (LOG_LEVEL=%d)", LOG_LEVEL);

    /* 编译信息 */
    printf("\n=== 编译信息 ===\n");
    printf("编译日期: %s\n", __DATE__);
    printf("编译时间: %s\n", __TIME__);
    printf("源文件: %s\n", __FILE__);
    printf("当前行: %d\n", __LINE__);

    /* 断言演示 */
    printf("\n=== 断言演示 ===\n");
    int x = 10;
    MY_ASSERT(x > 0);   /* 通过 */
    printf("断言通过: x > 0\n");

    /* ARRAY_SIZE */
    int arr[] = {1, 2, 3, 4, 5};
    printf("\n数组大小: %zu\n", ARRAY_SIZE(arr));

    /* 位操作宏 */
    printf("\n=== 位操作 ===\n");
    unsigned int flags = 0;
    BIT_SET(flags, 0);   /* 设置第0位 */
    BIT_SET(flags, 3);   /* 设置第3位 */
    printf("设置位0和3后: 0x%X (二进制: %d%d%d%d)\n", flags,
           BIT_CHECK(flags, 3), BIT_CHECK(flags, 2),
           BIT_CHECK(flags, 1), BIT_CHECK(flags, 0));

    BIT_TOGGLE(flags, 0);
    printf("翻转位0后: 0x%X\n", flags);

    /* 思考题提示（详见文档 13.10.1） */
    printf("\n思考题提示:\n");
    printf("  1) ARRAY_SIZE 传指针会得到错误结果；C11 可用 _Static_assert 配合\n");
    printf("     类型检查（或数组参数技巧）在编译期拦截\n");
    printf("  2) ##__VA_ARGS__ 用于可变参数为空时吃掉前面的逗号，是 GCC/Clang 扩展，非标准 C\n");
    printf("  3) 自定义断言可保留文件/行号/函数名、可控日志级别，且不受 NDEBUG 影响\n");
}

/* ============================ 菜单骨架 ============================ */

typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"13.2", "include头文件", case_13_2},
    {"13.3", "define定义宏", case_13_3},
    {"13.3.1", "综合案例: 宏的用法与陷阱", case_13_3_1},
    {"13.4", "undef取消定义宏", case_13_4},
    {"13.5", "条件编译", case_13_5},
    {"13.5.1", "综合案例: 条件编译应用", case_13_5_1},
    {"13.6", "pragma特定功能", case_13_6},
    {"13.7", "错误或警告信息", case_13_7},
    {"13.8", "预定义宏", case_13_8},
    {"13.9", "宏的注意事项", case_13_9},
    {"13.10", "综合示例", case_13_10},
    {"13.10.1", "综合案例: 断言和日志系统", case_13_10_1},
};

static void print_menu(void) {
    printf("\n========== 第 13 章 预处理器 案例菜单 ==========\n");
    for (size_t i = 0; i < sizeof(kCases)/sizeof(kCases[0]); ++i)
        printf("  [%zu] %-8s %s\n", i + 1, kCases[i].id, kCases[i].title);
    printf("输入编号/序号运行案例，a=全部运行，q=退出: \n");
}

int main(int argc, char** argv) {
    if (argc > 1) {
        for (size_t i = 0; i < sizeof(kCases)/sizeof(kCases[0]); ++i) {
            if (strncmp(argv[1], kCases[i].id, strlen(argv[1])) == 0) {
                kCases[i].fn();
                return 0;
            }
        }
        printf("未找到案例 \"%s\"，可用案例：\n", argv[1]);
        print_menu();
        return 1;
    }
    print_menu();
    char line[64];
    while (fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == 'q') { printf("> 再见。\n"); return 0; }
        if (line[0] == 'a') {
            for (size_t i = 0; i < sizeof(kCases)/sizeof(kCases[0]); ++i) {
                printf("\n---------- 案例 %s %s ----------\n", kCases[i].id, kCases[i].title);
                kCases[i].fn();
            }
            printf("\n全部案例运行完毕。\n");
            print_menu();
            continue;
        }
        int hit = -1;
        for (size_t i = 0; i < sizeof(kCases)/sizeof(kCases[0]); ++i)
            if (strcmp(line, kCases[i].id) == 0) { hit = (int)i; break; }
        if (hit < 0) {
            char* end = NULL;
            long n = strtol(line, &end, 10);
            if (end != line && n >= 1 && n <= (long)(sizeof(kCases)/sizeof(kCases[0])))
                hit = (int)(n - 1);
        }
        if (hit >= 0) kCases[hit].fn();
        else if (line[0] != '\0') printf("无效输入。\n");
        print_menu();
    }
    printf("> 再见。\n");
    return 0;
}
