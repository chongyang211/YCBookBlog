/*
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/01.基础语法.md
 * 章节标题: 01.基础语法（1.1 C语言标准 ~ 1.5 修饰符和标识符）
 * 编译命令: clang -std=c11 -Wall c01_basic_syntax.c -o c01
 * 用法说明: ./c01          进交互菜单（输入编号/序号运行案例，a=全部运行，q=退出）
 *           ./c01 1.3.1    直接运行指定案例（支持前缀匹配，如 1.3 匹配 1.3.1）
 * 说明: 本文件为纯 C11 实现，只用标准库；所有案例不等待用户输入。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;

/* ============ 案例函数前置声明 ============ */
static void case_1_1_7(void);
static void case_1_2_4(void);
static void case_1_3_1(void);
static void case_1_3_4(void);
static void case_1_4_6(void);
static void case_1_5_1(void);
static void case_1_5_4(void);

static const CaseItem kCases[] = {
    {"1.1.7", "综合案例：查看编译器支持的C标准版本", case_1_1_7},
    {"1.2.4", "综合案例：GCC编译四阶段流程(shell演示)", case_1_2_4},
    {"1.3.1", "Hello案例", case_1_3_1},
    {"1.3.4", "综合案例：多文件程序的编译(改编)", case_1_3_4},
    {"1.4.6", "综合案例：基本语法要素", case_1_4_6},
    {"1.5.1", "修饰符演示(const/static)", case_1_5_1},
    {"1.5.4", "综合案例：修饰符和标识符综合使用", case_1_5_4},
};

/* ------------------------------------------------------------------ */
/* 1.1.7 综合案例：查看当前编译器支持的C标准版本 */
static void case_1_1_7(void) {
    printf("\n===== 1.1.7 查看当前编译器支持的C标准版本 =====\n");
    /* __STDC_VERSION__ 宏定义了当前支持的C标准版本 */
#if defined(__STDC_VERSION__)
    printf("C Standard Version: %ld\n", (long)__STDC_VERSION__);
#if __STDC_VERSION__ >= 201112L
    printf("支持 C11 或更高版本\n");
#elif __STDC_VERSION__ >= 199901L
    printf("支持 C99\n");
#else
    printf("支持 C89/C90\n");
#endif
#else
    printf("编译器可能仅支持 C89\n");
#endif
    printf("编译日期: %s\n", __DATE__);
    printf("编译时间: %s\n", __TIME__);
    /* 原理说明: __STDC_VERSION__ 是预定义宏, C99=199901L, C11=201112L, C17=201710L */
}

/* ------------------------------------------------------------------ */
/* 1.2.4 综合案例：使用GCC从源码到可执行文件的完整流程 */
/* 改编说明: 原文档案例是 shell 命令(gcc -E/-S/-c 等)，无法在单个 C 文件内真正执行，
 * 这里打印完整命令序列与各阶段说明，便于对照学习。 */
static void case_1_2_4(void) {
    printf("\n===== 1.2.4 GCC编译四阶段流程(shell命令演示) =====\n");
    printf("原文档命令序列(在终端中执行):\n");
    printf("  # 1. 预处理: 展开宏、头文件, 生成 .i 文件\n");
    printf("  $ gcc -E hello.c -o hello.i\n");
    printf("  # 2. 编译: 预处理代码转汇编代码, 生成 .s 文件\n");
    printf("  $ gcc -S hello.i -o hello.s\n");
    printf("  # 3. 汇编: 汇编代码转目标文件(机器码), 生成 .o 文件\n");
    printf("  $ gcc -c hello.s -o hello.o\n");
    printf("  # 4. 链接: 目标文件与库文件链接, 生成可执行文件\n");
    printf("  $ gcc hello.o -o hello\n");
    printf("  # 也可以一步完成所有步骤\n");
    printf("  $ gcc -o hello hello.c\n");
    printf("原理: 预处理(处理#指令) -> 编译(翻译为汇编) -> 汇编(翻译为机器码) -> 链接(合并标准库)\n");
}

/* ------------------------------------------------------------------ */
/* 1.3.1 Hello案例 */
static void case_1_3_1(void) {
    printf("\n===== 1.3.1 Hello案例 =====\n");
    /* 头文件，包含标准输入输出函数; main是程序入口 */
    printf("Hello, World!\n");  /* 输出语句 */
    /* return 0 表示程序正常结束(案例函数中不退出进程, 仅演示输出) */
}

/* ------------------------------------------------------------------ */
/* 1.3.4 综合案例：编写一个多文件程序并编译 */
/* 改编说明: 原文档为 main.c + math_utils.c 两个源文件,
 * 编译命令: gcc -o program main.c math_utils.c
 * 单文件演示时把 math_utils 的实现内联为 static 函数, 行为与原文一致。 */
static int c01_add(int a, int b) { return a + b; }
static int c01_multiply(int a, int b) { return a * b; }

static void case_1_3_4(void) {
    printf("\n===== 1.3.4 多文件程序编译(单文件改编) =====\n");
    printf("原文档结构: main.c 调用 math_utils.c 中的 add/multiply, 用 #ifndef 头文件保护\n");
    int x = 10, y = 20;
    printf("加法: %d + %d = %d\n", x, y, c01_add(x, y));
    printf("乘法: %d * %d = %d\n", x, y, c01_multiply(x, y));
}

/* ------------------------------------------------------------------ */
/* 1.4.6 综合案例：展示C语言基本语法要素 */
static void case_1_4_6(void) {
    printf("\n===== 1.4.6 基本语法要素 =====\n");
    /* 语句: 每条语句以分号结尾 */
    int radius = 5;

    /* 语句块: 用大括号包围的多条语句, 块内变量块外不可见 */
    {
        double pi = 3.14159;
        double area = pi * radius * radius;
        printf("圆的半径: %d\n", radius);
        printf("圆的面积: %.2f\n", area);  /* %.2f 保留两位小数 */
    }

    /* 多个语句可以写在一行(但不推荐) */
    int a = 10; int b = 20; int sum = a + b;
    printf("求和: %d + %d = %d\n", a, b, sum);
}

/* ------------------------------------------------------------------ */
/* 1.5.1 修饰符演示 */
static void case_1_5_1(void) {
    printf("\n===== 1.5.1 修饰符演示 =====\n");
    const int MAX_VALUE = 100;  /* const修饰符声明常量 */
    static int count = 0;       /* static修饰符声明静态变量 */
    printf("MAX_VALUE: %d\n", MAX_VALUE);
    printf("count: %d\n", count);
}

/* 1.5.4 的辅助函数: 演示各类修饰符(文档中的 demonstrate_modifiers) */
static void c01_demonstrate_modifiers(void) {
    /* auto变量(默认, 通常省略): 函数结束后销毁(C11 中 auto 是合法存储类说明符) */
    auto int local_var = 100;

    /* static局部变量: 函数结束后值保留 */
    static int call_count = 0;
    call_count++;

    /* volatile变量: 告诉编译器不要优化, 每次都从内存读取 */
    volatile int sensor_value = 0;

    /* register变量: 建议编译器放入寄存器(现代编译器通常自动优化) */
    register int loop_var = 0;

    /* sensor_value/loop_var 原文档仅声明未使用, 这里显式消费避免 -Wall 告警 */
    (void)sensor_value;
    (void)loop_var;
    printf("第 %d 次调用，local_var = %d\n", call_count, local_var);
}

/* 1.5.4 综合案例：修饰符和标识符的综合使用 */
/* 改编说明: 原文档的 file_counter/GRAVITY 是文件级变量, 按规范加 c01_ 前缀并 static 化 */
static int c01_file_counter = 0;      /* static全局变量: 只在当前文件可见 */
static const double c01_GRAVITY = 9.8; /* const常量: 值不可修改 */

static void case_1_5_4(void) {
    printf("\n===== 1.5.4 修饰符和标识符综合使用 =====\n");

    /* 合法标识符 */
    int myVariable = 10;
    int _count = 20;
    int student_age = 18;
    printf("合法标识符: myVariable=%d, _count=%d, student_age=%d\n",
           myVariable, _count, student_age);

    /* 非法标识符(取消注释会报错):
     * int 2name = 0;   // 不能以数字开头
     * int my-var = 0;  // 不能包含连字符
     * int int = 0;     // 不能使用关键字 */

    printf("文件级: GRAVITY = %.1f, file_counter = %d\n", c01_GRAVITY, c01_file_counter);
    c01_file_counter++;  /* 证明 static 全局变量可被本文件修改 */

    c01_demonstrate_modifiers();  /* 输出: 第 1 次调用 */
    c01_demonstrate_modifiers();  /* 输出: 第 2 次调用（static变量保留） */
    c01_demonstrate_modifiers();  /* 输出: 第 3 次调用 */
}

/* ------------------------------------------------------------------ */
/* main() 菜单骨架 */
static void print_menu(void) {
    printf("\n========== 第 1 章 基础语法 案例菜单 ==========\n");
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
