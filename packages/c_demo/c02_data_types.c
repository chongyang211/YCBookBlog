/*
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/02.数据类型.md
 * 章节标题: 02.数据类型（2.1 基本数据 ~ 2.7 数据溢出）
 * 编译命令: clang -std=c11 -Wall c02_data_types.c -o c02
 * 用法说明: ./c02          进交互菜单（输入编号/序号运行案例，a=全部运行，q=退出）
 *           ./c02 2.7.1    直接运行指定案例（支持前缀匹配，如 2.5 匹配 2.5.2）
 * 说明: 本文件为纯 C11 实现，只用标准库；所有案例不等待用户输入；
 *       文档中声明但未使用的变量被显式打印或 (void) 消费以满足 -Wall 零告警。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <float.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <ctype.h>

typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;

/* ============ 案例函数前置声明 ============ */
static void case_2_1_2(void);
static void case_2_1_3_1(void);
static void case_2_1_3_2(void);
static void case_2_1_3_3(void);
static void case_2_1_3_4(void);
static void case_2_1_3_5(void);
static void case_2_1_4_2(void);
static void case_2_1_4_3(void);
static void case_2_1_4_4(void);
static void case_2_1_4_5(void);
static void case_2_1_5(void);
static void case_2_1_6(void);
static void case_2_2_4(void);
static void case_2_2_5(void);
static void case_2_3_1(void);
static void case_2_3_2(void);
static void case_2_3_3(void);
static void case_2_4_1(void);
static void case_2_4_2(void);
static void case_2_4_3(void);
static void case_2_4_4(void);
static void case_2_5_2(void);
static void case_2_5_3(void);
static void case_2_5_4(void);
static void case_2_5_6(void);
static void case_2_5_7(void);
static void case_2_5_8(void);
static void case_2_5_9(void);
static void case_2_5_10(void);
static void case_2_5_11(void);
static void case_2_5_12(void);
static void case_2_7_1(void);
static void case_2_7_2(void);

static const CaseItem kCases[] = {
    {"2.1.2",   "字符类型char", case_2_1_2},
    {"2.1.3.1", "signed和unsigned", case_2_1_3_1},
    {"2.1.3.2", "整数的子类型", case_2_1_3_2},
    {"2.1.3.3", "整数类型极限值(limits.h)", case_2_1_3_3},
    {"2.1.3.4", "整数的进制", case_2_1_3_4},
    {"2.1.3.5", "固定宽度整数(stdint.h)", case_2_1_3_5},
    {"2.1.4.2", "浮点型声明和初始化", case_2_1_4_2},
    {"2.1.4.3", "浮点精度丢失问题", case_2_1_4_3},
    {"2.1.4.4", "科学计数法", case_2_1_4_4},
    {"2.1.4.5", "浮点注意事项(比较/格式符)", case_2_1_4_5},
    {"2.1.5",   "布尔类型", case_2_1_5},
    {"2.1.6",   "综合案例：类型大小和范围检测", case_2_1_6},
    {"2.2.4",   "变量的作用域", case_2_2_4},
    {"2.2.5",   "综合案例：声明赋值与作用域", case_2_2_5},
    {"2.3.1",   "const常量", case_2_3_1},
    {"2.3.2",   "static常量", case_2_3_2},
    {"2.3.3",   "综合案例：const和static对比", case_2_3_3},
    {"2.4.1",   "枚举定义", case_2_4_1},
    {"2.4.2",   "枚举别名(typedef)", case_2_4_2},
    {"2.4.3",   "枚举常量与自动编号", case_2_4_3},
    {"2.4.4",   "综合案例：枚举状态机(交通灯)", case_2_4_4},
    {"2.5.2",   "字符串声明", case_2_5_2},
    {"2.5.3",   "字符串长度", case_2_5_3},
    {"2.5.4",   "字符串复制", case_2_5_4},
    {"2.5.6",   "字符串连接", case_2_5_6},
    {"2.5.7",   "字符串比较", case_2_5_7},
    {"2.5.8",   "字符串输入(安全化演示)", case_2_5_8},
    {"2.5.9",   "字符串查找", case_2_5_9},
    {"2.5.10",  "字符串转整数", case_2_5_10},
    {"2.5.11",  "字符串转浮点数", case_2_5_11},
    {"2.5.12",  "综合案例：字符串工具库", case_2_5_12},
    {"2.7.1",   "整数溢出", case_2_7_1},
    {"2.7.2",   "综合案例：溢出与类型转换", case_2_7_2},
};

/* ------------------------------------------------------------------ */
/* 2.1.2 字符类型char */
static void case_2_1_2(void) {
    printf("\n===== 2.1.2 字符类型char =====\n");
    /* 声明变量c是字符类型，赋值为字母B(ASCII码) */
    char c = 'B';
    printf("char c = 'B': %c (ASCII码=%d)\n", c, c);

    /* char a = '你'; 这种是错误的——中文字符是多字节编码，char 只能存单字节 */
    printf("注意: char a = '你' 是错误的，char 只能存单个字节(ASCII)\n");

    /* 整数与字符互换: char c = 66 等同于 char c = 'B' */
    char c66 = 66;
    printf("char c = 66 与 'B' 等价: %c\n", c66);

    /* 字符变量可以数学运算 */
    char a = 'B'; /* 等同于 66 */
    char b = 'C'; /* 等同于 67 */
    printf("a + b = %d (字符视同整数相加)\n", a + b);

    /* 单引号本身需要转义 */
    char t = '\'';
    printf("转义的单引号字符: [%c]\n", t);

    /* 同一个字符的四种等价写法 */
    char x1 = 'B';
    char x2 = 66;
    char x3 = '\102'; /* 八进制 */
    char x4 = '\x42'; /* 十六进制 */
    printf("四种等价写法: %c %c %c %c\n", x1, x2, x3, x4);
}

/* ------------------------------------------------------------------ */
/* 2.1.3.1 signed和unsigned */
/* 改编说明: 原文档只有变量声明(signed int a; unsigned int a;)，
 * 这里补充打印大小与取值范围，体现"无符号正数范围扩大一倍"的结论。 */
static void case_2_1_3_1(void) {
    printf("\n===== 2.1.3.1 signed和unsigned =====\n");
    signed int a = -5;   /* 等同于 int a = -5; signed 一般省略 */
    unsigned int u = 4000000000u;
    printf("signed int a = %d\n", a);
    printf("unsigned int u = %u (超出signed int上限也能表示)\n", u);
    printf("16位示例: signed short 最大 %d, unsigned short 最大 %d\n",
           SHRT_MAX, USHRT_MAX);
    printf("signed int 最大 %d, unsigned int 最大 %u (正数范围扩大一倍)\n",
           INT_MAX, UINT_MAX);
}

/* ------------------------------------------------------------------ */
/* 2.1.3.2 整数的子类型 */
/* 改编说明: 原文档只有声明(short int a; long int b; long long int c;)，
 * 这里补充打印各子类型的字节数与范围。 */
static void case_2_1_3_2(void) {
    printf("\n===== 2.1.3.2 整数的子类型 =====\n");
    short int a;
    long int b;
    long long int c;
    a = -32768;
    b = 2147483647L;
    c = 9223372036854775807LL;
    printf("short      : %zu 字节, 示例值 %d\n", sizeof(short), a);
    printf("long       : %zu 字节, 示例值 %ld\n", sizeof(long), b);
    printf("long long  : %zu 字节, 示例值 %lld\n", sizeof(long long), c);
}

/* ------------------------------------------------------------------ */
/* 2.1.3.3 整数类型极限值 */
/* 改编说明: 原文档以文本列出 limits.h 中的常量名，这里逐个打印实际值。 */
static void case_2_1_3_3(void) {
    printf("\n===== 2.1.3.3 整数类型极限值 =====\n");
    printf("SCHAR_MIN=%d, SCHAR_MAX=%d\n", SCHAR_MIN, SCHAR_MAX);
    printf("SHRT_MIN=%d, SHRT_MAX=%d\n", SHRT_MIN, SHRT_MAX);
    printf("INT_MIN=%d, INT_MAX=%d\n", INT_MIN, INT_MAX);
    printf("LONG_MIN=%ld, LONG_MAX=%ld\n", LONG_MIN, LONG_MAX);
    printf("LLONG_MIN=%lld, LLONG_MAX=%lld\n", LLONG_MIN, LLONG_MAX);
    printf("UCHAR_MAX=%u\n", UCHAR_MAX);
    printf("USHRT_MAX=%u\n", USHRT_MAX);
    printf("UINT_MAX=%u\n", UINT_MAX);
    printf("ULONG_MAX=%lu\n", ULONG_MAX);
    printf("ULLONG_MAX=%llu\n", ULLONG_MAX);
}

/* ------------------------------------------------------------------ */
/* 2.1.3.4 整数的进制 */
static void case_2_1_3_4(void) {
    printf("\n===== 2.1.3.4 整数的进制 =====\n");
    int a = 012;     /* 八进制, 相当于十进制的10 */
    printf("012 八进制 = %d 十进制\n", a);
    int h = 0x1A2B;  /* 十六进制, 相当于十进制的6699 */
    printf("0x1A2B 十六进制 = %d 十进制\n", h);
    /* int x = 0b101010; 有些编译器(GCC/Clang扩展)支持0b前缀, 但不是C标准 */

    /* 不同进制只是书写方法, 可混合使用 */
    printf("10 + 015 + 0x20 = %d\n", 10 + 015 + 0x20);

    /* printf 的进制占位符 */
    int x = 100;
    printf("dec = %d\n", x);
    printf("octal = %o\n", x);
    printf("hex = %x\n", x);
    printf("octal = %#o\n", x);
    printf("hex = %#x\n", x);
    printf("hex = %#X\n", x);
}

/* ------------------------------------------------------------------ */
/* 2.1.3.5 固定宽度整数 */
/* 改编说明: 原文档只有声明，这里补充赋值、打印与字节数。 */
static void case_2_1_3_5(void) {
    printf("\n===== 2.1.3.5 固定宽度整数 =====\n");
    int8_t a = -128;                    /* 8位有符号整数 */
    uint16_t b = 65535u;                /* 16位无符号整数 */
    int32_t c = 2147483647;             /* 32位有符号整数 */
    uint64_t d = 18446744073709551615ULL; /* 64位无符号整数 */
    printf("int8_t   a = %d,  %zu 字节\n", a, sizeof(a));
    printf("uint16_t b = %u,  %zu 字节\n", b, sizeof(b));
    printf("int32_t  c = %d,  %zu 字节\n", c, sizeof(c));
    printf("uint64_t d = %llu, %zu 字节\n", (unsigned long long)d, sizeof(d));
}

/* ------------------------------------------------------------------ */
/* 2.1.4.2 声明和初始化浮点变量 */
/* 改编说明: 原文档只有声明，这里补充初始化与打印。 */
static void case_2_1_4_2(void) {
    printf("\n===== 2.1.4.2 浮点型声明和初始化 =====\n");
    float f = 3.14f;                 /* f 后缀表示 float 类型 */
    double d = 3.14159;              /* 默认浮点类型是 double */
    long double ld = 3.1415926535L;  /* L 后缀表示 long double 类型 */
    printf("float  f  = %f\n", f);
    printf("double d  = %f\n", d);
    printf("long double ld = %Lf\n", ld);
    printf("大小: float=%zu, double=%zu, long double=%zu 字节\n",
           sizeof(float), sizeof(double), sizeof(long double));
}

/* ------------------------------------------------------------------ */
/* 2.1.4.3 精度丢失问题 */
static void case_2_1_4_3(void) {
    printf("\n===== 2.1.4.3 浮点精度丢失问题 =====\n");
    float f = 0.1f;
    double d = 0.1;
    printf("float: %.20f\n", f);   /* 显示 20 位小数 */
    printf("double: %.20lf\n", d);
    printf("说明: 浮点数以二进制存储, 0.1 无法精确表示; double 精度高于 float\n");
}

/* ------------------------------------------------------------------ */
/* 2.1.4.4 科学计数法 */
static void case_2_1_4_4(void) {
    printf("\n===== 2.1.4.4 科学计数法 =====\n");
    double d = 1.23e4; /* 1.23 × 10^4 */
    printf("Scientific notation: %e\n", d);
    printf("按普通小数打印: %f\n", d);
}

/* ------------------------------------------------------------------ */
/* 2.1.4.5 浮点注意事项 */
static void case_2_1_4_5(void) {
    printf("\n===== 2.1.4.5 浮点注意事项 =====\n");
    /* 直接比较可能不准确 */
    double a = 0.1 + 0.2;
    double b = 0.3;
    printf("0.1+0.2 == 0.3 ? %d (直接 == 比较不可靠)\n", a == b);
    /* 通常使用一个很小的误差范围(如 1e-9)进行比较 */
    if (fabs(a - b) < 1e-9) {
        printf("fabs(a-b) < 1e-9: a and b are equal\n");
    }
    /* 格式说明符: %f/%lf 用于 double, %Lf 用于 long double, %e 科学计数法, %g 自动选择 */
    printf("%%g 自动选择: %g, %%e: %e\n", 123456.789, 123456.789);
}

/* ------------------------------------------------------------------ */
/* 2.1.5 布尔类型 */
static void case_2_1_5(void) {
    printf("\n===== 2.1.5 布尔类型 =====\n");
    /* C 语言传统上用整数0表示假, 所有非零值表示真 */
    int x = 1;
    if (x) {
        printf("x is true!\n");
    }

    /* C99 添加了 _Bool 类型, 0表示假, 1表示真 */
    _Bool isNormal;
    isNormal = 1;
    if (isNormal)
        printf("Everything is OK.\n");

    /* stdbool.h 定义了 bool/true/false 别名 */
    bool flag = true;
    bool flag2 = false;
    printf("bool: flag=%d, flag2=%d, 大小 %zu 字节\n", flag, flag2, sizeof(bool));
}

/* ------------------------------------------------------------------ */
/* 2.1.6 综合案例：各种基本数据类型的大小和范围检测 */
static void case_2_1_6(void) {
    printf("\n===== 2.1.6 类型大小和范围检测 =====\n");
    /* 整数类型大小和范围 */
    printf("=== 整数类型 ===\n");
    printf("char:      %zu字节, 范围[%d, %d]\n", sizeof(char), CHAR_MIN, CHAR_MAX);
    printf("short:     %zu字节, 范围[%d, %d]\n", sizeof(short), SHRT_MIN, SHRT_MAX);
    printf("int:       %zu字节, 范围[%d, %d]\n", sizeof(int), INT_MIN, INT_MAX);
    printf("long:      %zu字节, 范围[%ld, %ld]\n", sizeof(long), LONG_MIN, LONG_MAX);
    printf("long long: %zu字节, 范围[%lld, %lld]\n", sizeof(long long), LLONG_MIN, LLONG_MAX);

    /* 浮点类型 */
    printf("\n=== 浮点类型 ===\n");
    printf("float:       %zu字节, 精度%d位, 范围[%e, %e]\n", sizeof(float), FLT_DIG, FLT_MIN, FLT_MAX);
    printf("double:      %zu字节, 精度%d位, 范围[%e, %e]\n", sizeof(double), DBL_DIG, DBL_MIN, DBL_MAX);

    /* 布尔类型 */
    printf("\n=== 布尔类型 ===\n");
    bool flag = true;
    printf("bool大小: %zu字节, true=%d, false=%d, flag=%d\n", sizeof(bool), true, false, flag);

    /* 字符与整数互换 */
    printf("\n=== 字符与整数 ===\n");
    char ch = 'A';
    printf("字符'%c'的ASCII码: %d\n", ch, ch);
    printf("ASCII码65对应字符: %c\n", 65);
}

/* ------------------------------------------------------------------ */
/* 2.2.4 变量的作用域 */
/* 改编说明: 原文档把文件作用域变量写在文件顶层，这里改为 static 文件级变量(加 c02_ 前缀)。 */
static int c02_scope_x = 1; /* 文件作用域: 从声明位置到文件结束都有效 */

static void case_2_2_4(void) {
    printf("\n===== 2.2.4 变量的作用域 =====\n");
    /* 文件作用域变量在 main(或任何函数)内部都可以读取 */
    printf("%i\n", c02_scope_x);

    /* 块作用域: 大括号组成的代码块形成单独作用域 */
    int a = 12;
    if (a == 12) {
        int b = 99;
        printf("%d %d\n", a, b);  /* 12 99 */
    }
    printf("%d\n", a);  /* 12 */
    /* printf("%d\n", b);  // 出错: b 在块外不可见(这行如果打开会编译失败) */
    printf("若在块外访问 b 会编译报错: 'b' undeclared\n");
}

/* ------------------------------------------------------------------ */
/* 2.2.5 综合案例：变量的声明、赋值和作用域演示 */
/* 原文档的 global_var 为文件级全局变量，这里按规范改为 static + c02_ 前缀 */
static int c02_global_var = 100;

/* 原文档的 testScope 函数，加前缀改为 static */
static void c02_testScope(void) {
    int local_var = 50;  /* 局部变量: 仅在函数内可见 */
    printf("函数内 - global_var=%d, local_var=%d\n", c02_global_var, local_var);

    /* 块作用域 */
    {
        int block_var = 25;
        int local_var = 999;  /* 同名局部变量会遮蔽外层变量 */
        printf("块内 - block_var=%d, local_var=%d(被遮蔽)\n", block_var, local_var);
    }
    /* printf("%d", block_var);  // 编译错误: block_var不可见 */
    printf("块外 - local_var恢复为%d\n", local_var);
}

static void case_2_2_5(void) {
    printf("\n===== 2.2.5 声明赋值与作用域 =====\n");
    /* 声明并初始化 */
    int x = 10, y = 20;

    /* 交换两个变量的值 */
    int temp = x;
    x = y;
    y = temp;
    printf("交换后: x=%d, y=%d\n", x, y);

    c02_testScope();
}

/* ------------------------------------------------------------------ */
/* 2.3.1 const常量 */
static void case_2_3_1(void) {
    printf("\n===== 2.3.1 const常量 =====\n");
    /* const表示变量只读，不得被修改 */
    const double PI = 3.14159;
    printf("const double PI = %.5f\n", PI);
    /* PI = 3; // 报错: assignment of read-only variable (这行如果打开会编译失败) */

    /* const数组: 数组成员不能修改 */
    const int arr[] = {1, 2, 3, 4};
    printf("const数组 arr[0] = %d\n", arr[0]);
    /* arr[0] = 5; // 报错: read-only (这行如果打开会编译失败) */

    /* const在*前面: 指针指向的值不可修改 */
    int p = 1;
    const int* x = &p;
    printf("const int* x -> *x = %d\n", *x);
    /* (*x)++; // 报错: 不能通过x修改指向的值 (这行如果打开会编译失败) */
    x = &p; /* 指针本身可以改指向 */

    /* const在*后面: 指针包含的地址不可修改 */
    int* const y = &p;
    *y = 2; /* 指向的值可以修改 */
    printf("int* const y -> p 被修改为 %d\n", p);
    /* y++; // 报错: 不能修改指针本身的地址 (这行如果打开会编译失败) */

    /* const的用途: 防止函数体内修改参数, 如 void find(const int* arr, int n); */
    printf("参数保护示例: void find(const int* arr, int n); 承诺函数内不修改数组\n");
}

/* ------------------------------------------------------------------ */
/* 2.3.2 static常量 */
static void case_2_3_2(void) {
    printf("\n===== 2.3.2 static常量 =====\n");
    /* 1) static用于局部变量: 值在函数每次执行后保留, 类似函数私有的全局变量 */
    static int kept = 0;
    kept++;
    printf("static局部变量第%d次进入本案例, 值被保留\n", kept);

    /* 2) static用于全局变量: 只在当前文件可见, 不会被链接(本文件中大量使用) */

    /* static修饰的变量初始化必须是常量, 不能等于变量:
     * int n = 10;
     * static int m = n; // 报错: initializer element is not a compile-time constant
     */
    printf("注意: static 变量初始化值必须是编译期常量, 'static m = n' 会报错\n");

    /* 只在当前文件使用的函数也可以声明为static, 如 static int g(int i); */
    printf("本文件的案例函数与辅助函数都声明为 static, 只在当前文件可见\n");
}

/* ------------------------------------------------------------------ */
/* 2.3.3 综合案例：const和static的使用对比 */
/* 原文档的 MAX_SIZE 为 const 全局常量，这里按规范改为 static + c02_ 前缀 */
static const int c02_MAX_SIZE = 100;

/* 原文档的 counter 函数，加前缀改为 static */
static void c02_counter(void) {
    static int count = 0;  /* static局部变量: 值在调用间保留 */
    count++;
    printf("第%d次调用counter()\n", count);
}

static void case_2_3_3(void) {
    printf("\n===== 2.3.3 const和static对比 =====\n");
    printf("MAX_SIZE = %d\n", c02_MAX_SIZE);
    /* const不可修改 */
    /* c02_MAX_SIZE = 200;  // 编译错误 (这行如果打开会编译失败) */

    /* const指针的两种用法 */
    int a = 10, b = 20;
    const int *p1 = &a;   /* 指向的值不可变 */
    int * const p2 = &a;  /* 指针本身不可变 */

    /* *p1 = 30;  // 错误: 不能通过p1修改值 */
    p1 = &b;     /* 正确: 可以改变p1指向的地址 */

    *p2 = 30;    /* 正确: 可以通过p2修改值 */
    /* p2 = &b;  // 错误: 不能改变p2指向的地址 */
    printf("*p1(指向b)=%d, *p2(指向a)=%d\n", *p1, *p2);

    /* static演示 */
    for (int i = 0; i < 3; i++) {
        c02_counter();
    }
}

/* ------------------------------------------------------------------ */
/* 2.4.1 枚举定义 */
static void case_2_4_1(void) {
    printf("\n===== 2.4.1 枚举定义 =====\n");
    /* 枚举常量自动从0开始编号 */
    enum colors {RED, GREEN, BLUE};
    printf("%d\n", RED);   /* 0 */
    printf("%d\n", GREEN); /* 1 */
    printf("%d\n", BLUE);  /* 2 */
    printf("RED比0的可读性好许多\n");
}

/* ------------------------------------------------------------------ */
/* 2.4.2 枚举别名 */
static void case_2_4_2(void) {
    printf("\n===== 2.4.2 枚举别名 =====\n");
    /* typedef 命令可以为 Enum 类型起别名 */
    typedef enum {
        SHEEP,
        WHEAT,
        WOOD,
        BRICK,
        ORE
    } RESOURCE;

    RESOURCE r = WOOD;
    printf("RESOURCE r = WOOD, 值 = %d\n", r);
}

/* ------------------------------------------------------------------ */
/* 2.4.3 枚举常量 */
static void case_2_4_3(void) {
    printf("\n===== 2.4.3 枚举常量 =====\n");
    /* 声明Enum类型时, 同一行里为变量赋值 */
    enum {
        SHEEP,
        WHEAT,
        WOOD,
        BRICK,
        ORE
    } r = BRICK, s = WOOD;
    printf("r = %d, s = %d\n", r, s);

    /* 用enum声明一组常量 */
    {
        enum { ONE, TWO };
        printf("%d %d\n", ONE, TWO);  /* 0 1 */
    }
    /* 也可以指定值 */
    {
        enum { ONE1 = 1, TWO1 = 2 };
        printf("%d %d\n", ONE1, TWO1);  /* 1 2 */
    }
    /* 未指定值的常量从上一个指定值的常量开始自动递增 */
    {
        enum {
            A,     /* 0 */
            B,     /* 1 */
            C = 4, /* 4 */
            D,     /* 5 */
            E,     /* 6 */
            F = 3, /* 3 */
            G,     /* 4 */
            H      /* 5 */
        };
        printf("A=%d B=%d C=%d D=%d E=%d F=%d G=%d H=%d\n",
               A, B, C, D, E, F, G, H);
    }
}

/* ------------------------------------------------------------------ */
/* 2.4.4 综合案例：用枚举实现简单的状态机(交通灯) */
/* 改编说明: 原文档的 TrafficLight/getLightName/nextLight 定义在案例文件顶层，
 * 本文件含多个案例，为避免枚举常量名冲突，将枚举常量加 c02_ 前缀，逻辑与文档一致。 */
typedef enum {
    c02_RED = 0,
    c02_YELLOW = 1,
    c02_GREEN = 2
} c02_TrafficLight;

static const char* c02_getLightName(c02_TrafficLight light) {
    switch (light) {
        case c02_RED:    return "红灯";
        case c02_YELLOW: return "黄灯";
        case c02_GREEN:  return "绿灯";
        default:         return "未知";
    }
}

static c02_TrafficLight c02_nextLight(c02_TrafficLight current) {
    return (c02_TrafficLight)((current + 1) % 3);  /* 循环切换: 红->黄->绿->红 */
}

static void case_2_4_4(void) {
    printf("\n===== 2.4.4 枚举状态机(交通灯) =====\n");
    c02_TrafficLight light = c02_RED;
    for (int i = 0; i < 6; i++) {
        printf("当前: %s (值=%d)\n", c02_getLightName(light), (int)light);
        light = c02_nextLight(light);
    }
}

/* ------------------------------------------------------------------ */
/* 2.5.2 字符串声明 */
static void case_2_5_2(void) {
    printf("\n===== 2.5.2 字符串声明 =====\n");
    /* 字符数组: 最后一个元素必须是 '\0' */
    char str[] = "Hello, World!";
    /* 等价于: char str[] = {'H','e','l','l','o',',',' ','W','o','r','l','d','!','\0'}; */
    printf("字符数组: %s (sizeof=%zu, 含末尾\\0)\n", str, sizeof(str));

    /* 字符数组是栈上的拷贝, 可以修改内容 */
    str[0] = 'J';
    printf("修改首字符后: %s\n", str);

    /* 字符指针: 指向字符串字面量(只读, 不要通过它修改内容) */
    const char *ptr = "Hello, World!";
    printf("字符指针: %s\n", ptr);
}

/* ------------------------------------------------------------------ */
/* 2.5.3 字符串长度 */
static void case_2_5_3(void) {
    printf("\n===== 2.5.3 字符串长度 =====\n");
    char str[] = "Hello";
    size_t len = strlen(str); /* len = 5, 不包括 '\0' */
    printf("strlen(\"%s\") = %zu\n", str, len);
    printf("sizeof(str) = %zu (包含 '\\0')\n", sizeof(str));
}

/* ------------------------------------------------------------------ */
/* 2.5.4 字符串复制 */
static void case_2_5_4(void) {
    printf("\n===== 2.5.4 字符串复制 =====\n");
    char dest[20];
    strcpy(dest, "Hello"); /* 复制整个字符串, dest = "Hello" */
    printf("strcpy后: %s\n", dest);

    /* strncpy 只复制前 n 个字符: "Hello" 的前3个字符被 "Wor" 覆盖 -> "Worlo" */
    strncpy(dest, "World", 3); /* dest = "Worlo" */
    printf("strncpy(dest,\"World\",3)后: %s\n", dest);
    printf("注意: strncpy 不保证补 '\\0'，目标串尾部保留了原内容 'lo'\n");

    /* 安全写法: 手动补 '\0' 或使用 snprintf */
    char safe[20];
    snprintf(safe, sizeof(safe), "%s", "World");
    printf("snprintf安全复制: %s\n", safe);
}

/* ------------------------------------------------------------------ */
/* 2.5.6 字符串连接 */
static void case_2_5_6(void) {
    printf("\n===== 2.5.6 字符串连接 =====\n");
    char dest[20] = "Hello";
    strcat(dest, " World"); /* 连接整个字符串, dest = "Hello World" */
    printf("strcat后: %s\n", dest);
    strncat(dest, "!!!", 2); /* 连接前 n 个字符, dest = "Hello World!!" */
    printf("strncat后: %s\n", dest);
}

/* ------------------------------------------------------------------ */
/* 2.5.7 字符串比较 */
static void case_2_5_7(void) {
    printf("\n===== 2.5.7 字符串比较 =====\n");
    int result = strcmp("apple", "banana"); /* result < 0 */
    printf("strcmp(\"apple\",\"banana\") = %d (<0 表示小于)\n", result);
    printf("strcmp(\"apple\",\"apple\") = %d (=0 表示相等)\n", strcmp("apple", "apple"));
    printf("strcmp(\"banana\",\"apple\") = %d (>0 表示大于)\n", strcmp("banana", "apple"));
    printf("strncmp(\"apple\",\"apricot\",2) = %d (前2个字符相同则为0)\n",
           strncmp("apple", "apricot", 2));
}

/* ------------------------------------------------------------------ */
/* 2.5.8 字符串输入 */
/* 安全化说明: 原文档演示 scanf("%s", str) / gets(str) / fgets(str, n, stdin) 从标准输入
 * 读取字符串。为满足"案例不等待用户输入"的要求，这里不真正读 stdin，
 * 而是用硬编码缓冲区 + sscanf/fgets 等价逻辑演示同样的解析方式；
 * gets 因存在缓冲区溢出隐患已在 C11 中被移除，绝不使用。 */
static void case_2_5_8(void) {
    printf("\n===== 2.5.8 字符串输入(安全化演示) =====\n");
    printf("原文档写法: scanf(\"%%s\", str) 遇空格停止; gets(str) 不检查缓冲区大小(已从C11移除);\n");
    printf("推荐写法:   fgets(str, sizeof(str), stdin) 安全读取一行。\n");

    /* 用硬编码缓冲区模拟 fgets 读到的一行(含换行符)，再按文档语义解析 */
    char raw[] = "hello world\n";
    char word[32];
    printf("模拟 fgets 读到一行: [%s]\n", raw);
    /* 去掉行尾换行符(使用 fgets 的常规做法) */
    raw[strcspn(raw, "\r\n")] = '\0';
    printf("去换行后: [%s]\n", raw);

    /* 用 sscanf 演示 scanf("%s") 的"遇空格停止"语义 */
    if (sscanf(raw, "%31s", word) == 1) {
        printf("sscanf 取第一个单词: [%s]\n", word);
    }
}

/* ------------------------------------------------------------------ */
/* 2.5.9 字符串查找 */
static void case_2_5_9(void) {
    printf("\n===== 2.5.9 字符串查找 =====\n");
    char *p = strchr("Hello", 'e'); /* p 指向 'e' */
    if (p != NULL)
        printf("strchr(\"Hello\",'e') 找到, 偏移=%d, 后缀=[%s]\n",
               (int)(p - "Hello"), p);
    char *q = strstr("Hello, World!", "World"); /* q 指向 "World" */
    if (q != NULL)
        printf("strstr(\"Hello, World!\",\"World\") 找到, 后缀=[%s]\n", q);
    char *miss = strchr("Hello", 'z');
    printf("查找不存在的字符返回: %s\n", miss == NULL ? "NULL" : "非NULL");
}

/* ------------------------------------------------------------------ */
/* 2.5.10 字符串转整数 */
static void case_2_5_10(void) {
    printf("\n===== 2.5.10 字符串转整数 =====\n");
    int num = atoi("123"); /* num = 123 */
    printf("atoi(\"123\") = %d\n", num);

    /* strtol 可以检测解析结束位置并支持进制 */
    char buf[] = "123abc";
    char *end = NULL;
    long v = strtol(buf, &end, 10);
    printf("strtol(\"123abc\") = %ld, 剩余未解析部分: [%s]\n", v, end);
}

/* ------------------------------------------------------------------ */
/* 2.5.11 字符串转浮点数 */
static void case_2_5_11(void) {
    printf("\n===== 2.5.11 字符串转浮点数 =====\n");
    double num = atof("3.14"); /* num = 3.14 */
    printf("atof(\"3.14\") = %f\n", num);

    /* strtod 可以检测解析结束位置 */
    char buf[] = "3.14159xyz";
    char *end = NULL;
    double v = strtod(buf, &end);
    printf("strtod(\"3.14159xyz\") = %f, 剩余未解析部分: [%s]\n", v, end);
}

/* ------------------------------------------------------------------ */
/* 2.5.12 综合案例：实现一个简单的字符串工具库 */
/* 原文档的三个工具函数，加 c02_ 前缀改为 static */
static void c02_toUpperCase(char *str) {
    for (int i = 0; str[i] != '\0'; i++) {
        str[i] = (char)toupper((unsigned char)str[i]);
    }
}

static int c02_countChar(const char *str, char target) {
    int count = 0;
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] == target) count++;
    }
    return count;
}

static void c02_reverseString(char *str) {
    size_t len = strlen(str);
    for (size_t i = 0; i < len / 2; i++) {
        char temp = str[i];
        str[i] = str[len - 1 - i];
        str[len - 1 - i] = temp;
    }
}

static void case_2_5_12(void) {
    printf("\n===== 2.5.12 字符串工具库 =====\n");
    char str[100] = "Hello, World!";
    printf("原始: %s, 长度: %zu\n", str, strlen(str));

    printf("'l'出现次数: %d\n", c02_countChar(str, 'l'));

    c02_reverseString(str);
    printf("反转: %s\n", str);

    c02_reverseString(str);  /* 恢复 */
    c02_toUpperCase(str);
    printf("大写: %s\n", str);

    /* 字符串转数字 */
    int num = atoi("12345");
    double pi = atof("3.14159");
    printf("字符串转整数: %d, 转浮点: %f\n", num, pi);
}

/* ------------------------------------------------------------------ */
/* 2.7.1 整数溢出 */
/* 安全化说明: 有符号整数溢出在标准 C 中是未定义行为。
 * 文档原意是展示补码回绕现象(INT_MAX+1 -> INT_MIN)，这里用无符号运算模拟
 * 同样的补码回绕(无符号回绕是明确定义的)，再把位模式按 int 解释打印，
 * 输出与文档一致(-2147483648)，但不再依赖未定义行为。 */
static void case_2_7_1(void) {
    printf("\n===== 2.7.1 整数溢出 =====\n");
    int a = 2147483647; /* int 的最大值 */
    /* a = a + 1; // 有符号溢出是未定义行为, 若直接打开在不同编译器下结果不可靠 */
    unsigned int wrapped = (unsigned int)a + 1u; /* 无符号回绕: 明确定义 */
    printf("Overflowed value: %d\n", (int)wrapped);
    printf("说明: 补码回绕后 0x7FFFFFFF+1 -> 0x80000000, 即 -2147483648\n");
}

/* ------------------------------------------------------------------ */
/* 2.7.2 综合案例：演示各种数据溢出和类型转换问题 */
/* 安全化说明: 与 2.7.1 相同，INT_MAX+1 用无符号运算模拟补码回绕；
 * 其余(无符号下溢、隐式转换、整数除法)均为明确定义的行为，保留原文写法。 */
static void case_2_7_2(void) {
    printf("\n===== 2.7.2 溢出与类型转换 =====\n");
    /* 整数溢出 */
    int max_int = INT_MAX;
    printf("INT_MAX = %d\n", max_int);
    /* printf("INT_MAX + 1 = %d", max_int + 1); 直接写有符号溢出是未定义行为 */
    unsigned int wrapped = (unsigned int)max_int + 1u;
    printf("INT_MAX + 1 = %d (溢出!)\n", (int)wrapped);

    /* 无符号整数下溢(无符号回绕是明确定义的) */
    unsigned int u = 0;
    printf("unsigned 0 - 1 = %u (下溢!)\n", u - 1);

    /* 隐式类型转换陷阱 */
    int a = -1;
    unsigned int b = 1;
    if (a < b) {
        printf("-1 < 1: 正确\n");
    } else {
        printf("-1 >= 1: 因为隐式转换为unsigned，-1变成了%u\n", (unsigned int)a);
    }

    /* 整数除法精度丢失 */
    int x = 7, y = 2;
    printf("7 / 2 = %d (整数除法截断)\n", x / y);
    printf("7.0 / 2 = %f (浮点除法)\n", 7.0 / 2);
}

/* ------------------------------------------------------------------ */
/* main() 菜单骨架 */
static void print_menu(void) {
    printf("\n========== 第 2 章 数据类型 案例菜单 ==========\n");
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
