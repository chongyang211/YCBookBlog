/*
 * c06_functions.c
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/06.函数.md
 * 章节标题: 第 6 章 函数
 * 编译命令: clang -std=c11 -Wall c06_functions.c -o c06
 * 用法说明:
 *   ./c06        进入交互菜单，输入案例编号(如 6.1.4)、序号、a(全部运行)、q(退出)
 *   ./c06 6.9.1  直接运行指定案例
 *
 * 说明: 案例编号与文档小节编号一致；案例需要的辅助函数用 static + c06_ 前缀，
 *       案例之间互不调用；文档中的 *_s 安全函数（C11 Annex K）在 Apple clang
 *       上不可用，案例用可移植的等价写法演示并打印说明。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ==================== 6.1.2 函数的定义 ==================== */
/* 案例标题: 函数的定义——返回类型/函数名/参数列表 */
static int c06_add_example(int a, int b) {
    return a + b;
}

static void case_6_1_2(void) {
    printf("\n===== 6.1.2 函数的定义 =====\n");
    /* 文档示例: int add(int a, int b) { return a + b; } */
    int result = c06_add_example(3, 5);
    printf("add(3, 5) = %d\n", result);
}

/* ==================== 6.1.4 综合案例与思考 ==================== */
/* 案例标题: 综合案例——函数定义、声明与使用的完整流程 */
static int c06_factorial(int n);             /* 函数声明（原型） */
static double c06_power(double base, int exp);
static void c06_print_separator(int length);

static void case_6_1_4(void) {
    printf("\n===== 6.1.4 综合案例与思考 =====\n");
    /* 案例1：阶乘函数 */
    for (int i = 0; i <= 10; i++) {
        printf("%2d! = %d\n", i, c06_factorial(i));
    }

    /* 案例2：幂运算 */
    c06_print_separator(30);
    printf("2^10 = %.0f\n", c06_power(2.0, 10));
    printf("3.14^2 = %.4f\n", c06_power(3.14, 2));

    /* 案例3：函数的嵌套调用 */
    c06_print_separator(30);
    /* 组合数 C(n,k) = n! / (k! * (n-k)!) */
    int n = 10, k = 3;
    int combination = c06_factorial(n) / (c06_factorial(k) * c06_factorial(n - k));
    printf("C(%d,%d) = %d\n", n, k, combination);
}

/* 函数定义 */
static int c06_factorial(int n) {
    if (n <= 1) return 1;
    int result = 1;
    for (int i = 2; i <= n; i++) {
        result *= i;
    }
    return result;
}

static double c06_power(double base, int exp) {
    double result = 1.0;
    for (int i = 0; i < exp; i++) {
        result *= base;
    }
    return result;
}

static void c06_print_separator(int length) {
    for (int i = 0; i < length; i++) {
        printf("-");
    }
    printf("\n");
}

/* ==================== 6.2.1 调用函数语法 ==================== */
/* 案例标题: 调用函数语法——函数名(参数列表) */
static void case_6_2_1(void) {
    printf("\n===== 6.2.1 调用函数语法 =====\n");
    /* 文档示例: int result = add(3, 5); 复用 6.1.2 的同名示例函数 */
    int result = c06_add_example(3, 5);
    printf("result = %d\n", result);
}

/* ==================== 6.2.3 综合案例与思考 ==================== */
/* 案例标题: 综合案例——理解函数调用过程和栈帧 */
static void c06_func_c(void) {
    int c = 30;
    printf("  func_c: c的地址 = %p\n", (void *)&c);
    printf("  func_c: 栈帧最深处\n");
}

static void c06_func_b(void) {
    int b = 20;
    printf(" func_b: b的地址 = %p\n", (void *)&b);
    c06_func_c();
    printf(" func_b: func_c返回后继续执行\n");
}

static void c06_func_a(void) {
    int a = 10;
    printf("func_a: a的地址 = %p\n", (void *)&a);
    c06_func_b();
    printf("func_a: func_b返回后继续执行\n");
}

/* 递归演示栈帧增长 */
static void c06_recursive(int depth) {
    int local_var = depth;
    printf("递归深度 %d: local_var地址 = %p\n", depth, (void *)&local_var);
    if (depth < 5) {
        c06_recursive(depth + 1);
    }
}

static void case_6_2_3(void) {
    printf("\n===== 6.2.3 综合案例与思考 =====\n");
    printf("=== 函数调用链演示 ===\n");
    int m = 0;
    printf("main: m的地址 = %p\n\n", (void *)&m);
    c06_func_a();

    printf("\n=== 递归栈帧演示 ===\n");
    c06_recursive(1);
    /* 观察地址：每深入一层，地址向低地址方向增长（栈向下生长） */
}

/* ==================== 6.3.1 参数 ==================== */
/* 案例标题: 参数——形式参数与实际参数 */
static int c06_param_add(int a, int b) { /* a 和 b 是形式参数 */
    return a + b;
}

static void case_6_3_1(void) {
    printf("\n===== 6.3.1 参数 =====\n");
    int result = c06_param_add(3, 5); /* 3 和 5 是实际参数 */
    printf("add(3, 5) = %d\n", result);
}

/* ==================== 6.3.2 默认参数 ==================== */
/* 案例标题: 默认参数——C不支持，用宏或特殊值模拟 */
static void c06_print_msg(const char *msg, int times) {
    for (int i = 0; i < times; i++) {
        printf("%s\n", msg);
    }
}

/* 方法1：使用宏定义模拟默认参数 */
#define c06_PRINT_MSG(msg, times)       c06_print_msg(msg, times)
#define c06_PRINT_MSG_DEFAULT(msg)      c06_print_msg(msg, 1)

/* 方法2：使用特殊值标记默认值 */
static void c06_draw_circle(int x, int y, int radius) {
    if (radius <= 0) radius = 10; /* 默认半径为10 */
    printf("画圆: (%d,%d) 半径=%d\n", x, y, radius);
}

static void case_6_3_2(void) {
    printf("\n===== 6.3.2 默认参数 =====\n");
    printf("方法1：宏定义模拟默认参数\n");
    c06_PRINT_MSG("hello", 3);
    c06_PRINT_MSG_DEFAULT("hello-default");

    printf("方法2：特殊值标记默认值\n");
    c06_draw_circle(1, 2, 5);
    c06_draw_circle(1, 2, 0); /* radius<=0 时使用默认值10 */
}

/* ==================== 6.3.3 传值和传址 ==================== */
/* 案例标题: 传值和传址——值传递不影响原值，指针才能修改 */
static void c06_try_modify(int x) {
    x = 100; /* 只修改了副本 */
    printf("函数内 x = %d\n", x);
}

static void c06_swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

static void case_6_3_3(void) {
    printf("\n===== 6.3.3 传值和传址 =====\n");
    /* 值传递示例 */
    int a = 10;
    c06_try_modify(a);
    printf("函数外 a = %d\n", a); /* a仍然是10 */

    /* 传址（指针）示例（文档的 swap 改名 c06_swap 避免与库重名） */
    int x = 10, y = 20;
    c06_swap(&x, &y);
    printf("x=%d, y=%d\n", x, y); /* x=20, y=10 */
}

/* ==================== 6.3.4 综合案例与思考 ==================== */
/* 案例标题: 综合案例——传值与传址的深入理解 */
/* 值传递：无法修改外部指针（此处 malloc 的 4 字节按教学原意故意泄漏，仅一次调用） */
static void c06_bad_alloc(int *p) {
    p = (int *)malloc(sizeof(int)); /* 只修改了指针的副本！ */
    if (p) *p = 42;
}

/* 传址：通过二级指针修改指针本身 */
static void c06_good_alloc(int **pp) {
    *pp = (int *)malloc(sizeof(int));
    if (*pp) **pp = 42;
}

/* 通过返回值传递结果 */
static int *c06_return_alloc(void) {
    int *p = (int *)malloc(sizeof(int));
    if (p) *p = 42;
    return p;
}

/* 数组作为参数：天然是传址 */
static void c06_double_array(int arr[], int size) {
    for (int i = 0; i < size; i++) {
        arr[i] *= 2; /* 直接修改原数组 */
    }
}

static void case_6_3_4(void) {
    printf("\n===== 6.3.4 综合案例与思考 =====\n");
    /* 案例1：错误的动态分配 */
    int *p1 = NULL;
    c06_bad_alloc(p1);
    printf("bad_alloc后: p1 = %p (仍为NULL!)\n", (void *)p1);

    /* 案例2：正确的动态分配 */
    int *p2 = NULL;
    c06_good_alloc(&p2);
    printf("good_alloc后: p2 = %p, *p2 = %d\n", (void *)p2, *p2);
    free(p2);

    /* 案例3：通过返回值 */
    int *p3 = c06_return_alloc();
    printf("return_alloc后: *p3 = %d\n", *p3);
    free(p3);

    /* 案例4：数组天然传址 */
    int arr[] = {1, 2, 3, 4, 5};
    printf("\n原数组: ");
    for (int i = 0; i < 5; i++) printf("%d ", arr[i]);
    c06_double_array(arr, 5);
    printf("\n翻倍后: ");
    for (int i = 0; i < 5; i++) printf("%d ", arr[i]);
    printf("\n");
}

/* ==================== 6.4.1 void返回 ==================== */
/* 案例标题: void返回——无返回值函数 */
static void c06_print_hello(void) {
    printf("Hello, World!\n");
}

static void case_6_4_1(void) {
    printf("\n===== 6.4.1 void返回 =====\n");
    c06_print_hello();
}

/* ==================== 6.4.2 return返回 ==================== */
/* 案例标题: return返回——返回函数结果 */
static int c06_add_ret(int a, int b) {
    return a + b;
}

static void case_6_4_2(void) {
    printf("\n===== 6.4.2 return返回 =====\n");
    printf("add(2, 3) = %d\n", c06_add_ret(2, 3));
}

/* ==================== 6.5 函数分类 ==================== */
/* 案例标题: 函数分类——按参数与返回值分四类 */
static void c06_print_hello65(void) {          /* (1) 无参数无返回值 */
    printf("Hello, World!\n");
}

static void c06_print_sum(int a, int b) {      /* (2) 有参数无返回值 */
    printf("Sum: %d\n", a + b);
}

static int c06_get_random_number(void) {       /* (3) 无参数有返回值 */
    return rand(); /* 未调用 srand 播种，每次运行输出相同，保证可复现 */
}

static int c06_add_nums(int a, int b) {        /* (4) 有参数有返回值 */
    return a + b;
}

static void case_6_5(void) {
    printf("\n===== 6.5 函数分类 =====\n");
    printf("(1) 无参数无返回值: ");
    c06_print_hello65();
    printf("(2) 有参数无返回值: ");
    c06_print_sum(3, 4);
    printf("(3) 无参数有返回值: rand() = %d\n", c06_get_random_number());
    printf("(4) 有参数有返回值: add(2, 8) = %d\n", c06_add_nums(2, 8));
}

/* ==================== 6.6.1 数组作为函数参数 ==================== */
/* 案例标题: 数组作为函数参数——传递的是首地址 */
static void c06_print_array(int arr[], int size) {
    for (int i = 0; i < size; i++) {
        printf("%d ", arr[i]);
    }
    printf("\n");
}

static void case_6_6_1(void) {
    printf("\n===== 6.6.1 数组作为函数参数 =====\n");
    int arr[5] = {1, 2, 3, 4, 5};
    c06_print_array(arr, 5);
}

/* ==================== 6.6.2 多维数组作为函数参数 ==================== */
/* 案例标题: 多维数组作为函数参数 */
static void c06_print_matrix(int mat[3][3], int rows, int cols) {
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            printf("%d ", mat[i][j]);
        }
        printf("\n");
    }
}

static void case_6_6_2(void) {
    printf("\n===== 6.6.2 多维数组作为函数参数 =====\n");
    int mat[3][3] = {
        {1, 2, 3},
        {4, 5, 6},
        {7, 8, 9}
    };
    c06_print_matrix(mat, 3, 3);
}

/* ==================== 6.6.3 综合案例与思考 ==================== */
/* 案例标题: 综合案例——函数与数组的综合运用(求和/均值/最值/反转) */
/* 数组求和 */
static int c06_array_sum(int arr[], int size) {
    int sum = 0;
    for (int i = 0; i < size; i++) {
        sum += arr[i];
    }
    return sum;
}

/* 数组求平均值 */
static double c06_array_avg(int arr[], int size) {
    return (double)c06_array_sum(arr, size) / size;
}

/* 查找最大值及其索引 */
static int c06_array_max_index(int arr[], int size) {
    int max_idx = 0;
    for (int i = 1; i < size; i++) {
        if (arr[i] > arr[max_idx]) {
            max_idx = i;
        }
    }
    return max_idx;
}

/* 数组反转（原地操作） */
static void c06_array_reverse(int arr[], int size) {
    for (int i = 0; i < size / 2; i++) {
        int temp = arr[i];
        arr[i] = arr[size - 1 - i];
        arr[size - 1 - i] = temp;
    }
}

/* 打印数组 */
static void c06_array_print(const char *label, int arr[], int size) {
    printf("%s: ", label);
    for (int i = 0; i < size; i++) {
        printf("%d ", arr[i]);
    }
    printf("\n");
}

static void case_6_6_3(void) {
    printf("\n===== 6.6.3 综合案例与思考 =====\n");
    int scores[] = {85, 92, 78, 96, 88, 73, 91};
    int n = sizeof(scores) / sizeof(scores[0]);

    c06_array_print("成绩", scores, n);
    printf("总分: %d\n", c06_array_sum(scores, n));
    printf("平均分: %.1f\n", c06_array_avg(scores, n));

    int max_i = c06_array_max_index(scores, n);
    printf("最高分: %d (索引=%d)\n", scores[max_i], max_i);

    c06_array_reverse(scores, n);
    c06_array_print("反转后", scores, n);
}

/* ==================== 6.7.1 字符串安全函数 ==================== */
/* 案例标题: 字符串安全函数——strcpy_s/strcat_s/strncpy_s */
static void case_6_7_1(void) {
    printf("\n===== 6.7.1 字符串安全函数 =====\n");
    /* 文档介绍的 strcpy_s/strcat_s/strncpy_s 属于 C11 Annex K（边界检查接口），
     * Apple clang/macOS 并未提供这些函数，直接调用会编译失败。
     * 这行如果打开:
     *   strcpy_s(dest, sizeof(dest), "Hello");
     * 会报 implicit declaration of 'strcpy_s' 编译错误。
     * 以下用可移植的等价写法演示同样的"安全复制"思想。 */
    printf("说明: *_s 系列是 C11 Annex K 接口，macOS/clang 未提供，用等价安全写法演示。\n\n");

    /* strcpy_s 等价写法：snprintf 保证写入不超过缓冲区 */
    char dest[10];
    snprintf(dest, sizeof(dest), "%s", "Hello");
    printf("strcpy_s 等价(snprintf): dest = \"%s\"\n", dest);

    /* strcat_s 等价写法：先求长度，再往剩余空间拼接。
     * 注意文档示例 dest[10]="Hello" 再拼 "World" 需要 11 字节，
     * 真 strcat_s 会返回错误；snprintf 等价写法会安全截断 */
    size_t len = strlen(dest);
    snprintf(dest + len, sizeof(dest) - len, "%s", "World");
    printf("strcat_s 等价(snprintf): dest = \"%s\" (空间不足被安全截断，真strcat_s会报错)\n", dest);

    /* strncpy_s(dest, sizeof(dest), "HelloWorld", 5) 等价写法：
     * strncpy 复制后手动补 '\0'（strncpy 不保证补 '\0'） */
    char dest2[10];
    strncpy(dest2, "HelloWorld", 5);
    dest2[5] = '\0';
    printf("strncpy_s 等价(strncpy+补0): dest2 = \"%s\"\n", dest2);
}

/* ==================== 6.7.2 内存操作安全函数 ==================== */
/* 案例标题: 内存操作安全函数——memcpy_s/memset_s */
static void case_6_7_2(void) {
    printf("\n===== 6.7.2 内存操作安全函数 =====\n");
    /* memcpy_s/memset_s 同样是 C11 Annex K 接口，Apple clang 未提供。
     * 这行如果打开:
     *   memcpy_s(dest, sizeof(dest), src, sizeof(src));
     * 会报 implicit declaration of 'memcpy_s' 编译错误。
     * 用 memcpy/memset + 显式边界检查演示等价思想。 */
    char dest[10];
    char src[] = "Hello";
    if (sizeof(src) <= sizeof(dest)) { /* 等价于 memcpy_s 的边界检查 */
        memcpy(dest, src, sizeof(src));
        printf("memcpy_s 等价(带边界检查): dest = \"%s\"\n", dest);
    } else {
        printf("源数据过大，拒绝复制(等价于 memcpy_s 返回错误)\n");
    }

    char buffer[10];
    memset(buffer, 0, sizeof(buffer)); /* memset_s 等价：长度就是缓冲区大小 */
    printf("memset_s 等价: buffer 已清零，buffer[0]=%d\n", buffer[0]);
}

/* ==================== 6.7.3 文件操作安全函数 ==================== */
/* 案例标题: 文件操作安全函数——fopen_s */
static void case_6_7_3(void) {
    printf("\n===== 6.7.3 文件操作安全函数 =====\n");
    /* fopen_s 同样是 C11 Annex K 接口，Apple clang 未提供。
     * 这行如果打开:
     *   FILE *file; fopen_s(&file, "test.txt", "r");
     * 会报 implicit declaration of 'fopen_s' 编译错误。
     * 用 fopen + 判空演示等价的安全打开流程。 */
    FILE *file = fopen("test.txt", "r");
    if (file == NULL) {
        printf("打开失败(返回NULL)，fopen_s 在此会返回非0错误码\n");
    } else {
        printf("打开成功\n");
        fclose(file);
    }
}

/* ==================== 6.7.4 输入输出安全函数 ==================== */
/* 案例标题: 输入输出安全函数——gets_s/scanf_s */
static void case_6_7_4(void) {
    printf("\n===== 6.7.4 输入输出安全函数 =====\n");
    /* 文档示例:
     *   char buffer[10];
     *   gets_s(buffer, sizeof(buffer));
     *   scanf_s("%9s", buffer, sizeof(buffer));
     * 这两行如果打开：gets_s/scanf_s 同为 C11 Annex K 接口，Apple clang 未提供，
     * 会编译失败；且都会阻塞等待键盘输入（案例合集禁止等待 stdin）。
     * 安全替代: 用 fgets(buffer, sizeof(buffer), stdin) 读一行，
     * 或 fgets + sscanf 解析，配合 %9s 之类的宽度限制防溢出。 */
    printf("gets_s/scanf_s 是 C11 Annex K 接口，macOS/clang 未提供，这行如果打开会编译失败；\n");
    printf("它们也会阻塞等待键盘输入，本合集不执行。\n");
    printf("安全替代方案: fgets 限长读取 + sscanf 解析硬编码缓冲区。\n");
}

/* ==================== 6.8 标准库函数 ==================== */
/* 案例标题: 标准库函数——stdio/string/math/stdlib 常用函数 */
static void case_6_8(void) {
    printf("\n===== 6.8 标准库函数 =====\n");
    /* 原文档用 strcpy 复制，按规范改用 snprintf（缓冲区足够时行为一致） */
    char str[50];
    snprintf(str, sizeof(str), "%s", "Hello, World!");
    printf("%s\n", str);

    double result = sqrt(16.0);
    printf("Square root: %f\n", result);
}

/* ==================== 6.9.1 综合案例与思考 ==================== */
/* 案例标题: 综合案例——函数的综合应用：函数指针实现简易计算器 */
static double c06_calc_add(double a, double b) { return a + b; }
static double c06_calc_subtract(double a, double b) { return a - b; }
static double c06_calc_multiply(double a, double b) { return a * b; }
static double c06_calc_divide(double a, double b) {
    if (b == 0) {
        printf("错误: 除数不能为0!\n");
        return 0;
    }
    return a / b;
}

/* 函数指针类型定义 */
typedef double (*c06_operation)(double, double);

/* 获取操作函数 */
static c06_operation c06_get_operation(char op) {
    switch (op) {
        case '+': return c06_calc_add;
        case '-': return c06_calc_subtract;
        case '*': return c06_calc_multiply;
        case '/': return c06_calc_divide;
        default: return NULL;
    }
}

static void case_6_9_1(void) {
    printf("\n===== 6.9.1 综合案例与思考 =====\n");
    /* 测试数据 */
    double a = 10.0, b = 3.0;
    char operators[] = {'+', '-', '*', '/'};

    printf("=== 简易计算器 ===\n");
    for (int i = 0; i < 4; i++) {
        c06_operation op = c06_get_operation(operators[i]);
        if (op) {
            printf("%.1f %c %.1f = %.2f\n", a, operators[i], b, op(a, b));
        }
    }

    /* 函数指针数组 */
    printf("\n=== 使用函数指针数组 ===\n");
    c06_operation ops[] = {c06_calc_add, c06_calc_subtract, c06_calc_multiply, c06_calc_divide};
    const char *names[] = {"加法", "减法", "乘法", "除法"};
    for (int i = 0; i < 4; i++) {
        printf("%s: %.2f\n", names[i], ops[i](a, b));
    }
}

/* ==================== 菜单骨架 ==================== */
typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"6.1.2", "函数的定义", case_6_1_2},
    {"6.1.4", "综合案例-声明与使用", case_6_1_4},
    {"6.2.1", "调用函数语法", case_6_2_1},
    {"6.2.3", "综合案例-栈帧", case_6_2_3},
    {"6.3.1", "形参与实参", case_6_3_1},
    {"6.3.2", "默认参数模拟", case_6_3_2},
    {"6.3.3", "传值和传址", case_6_3_3},
    {"6.3.4", "综合案例-传值传址深入", case_6_3_4},
    {"6.4.1", "void返回", case_6_4_1},
    {"6.4.2", "return返回", case_6_4_2},
    {"6.5",   "函数分类", case_6_5},
    {"6.6.1", "数组作为函数参数", case_6_6_1},
    {"6.6.2", "多维数组作为函数参数", case_6_6_2},
    {"6.6.3", "综合案例-函数与数组", case_6_6_3},
    {"6.7.1", "字符串安全函数", case_6_7_1},
    {"6.7.2", "内存操作安全函数", case_6_7_2},
    {"6.7.3", "文件操作安全函数", case_6_7_3},
    {"6.7.4", "输入输出安全函数", case_6_7_4},
    {"6.8",   "标准库函数", case_6_8},
    {"6.9.1", "综合案例-函数指针计算器", case_6_9_1},
};

static void print_menu(void) {
    printf("\n========== 第 6 章 函数 案例菜单 ==========\n");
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
