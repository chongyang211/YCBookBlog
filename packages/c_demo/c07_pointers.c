/*
 * c07_pointers.c
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/07.指针.md
 * 章节标题: 第 7 章 指针
 * 编译命令: clang -std=c11 -Wall c07_pointers.c -o c07
 * 用法说明:
 *   ./c07        进入交互菜单，输入案例编号(如 7.3.2)、序号、a(全部运行)、q(退出)
 *   ./c07 7.9.5  直接运行指定案例
 *
 * 说明: 案例编号与文档小节编号一致；案例需要的辅助函数用 static + c07_ 前缀，
 *       案例之间互不调用；野指针解引用、返回局部变量地址、类型不匹配赋值等
 *       危险代码一律注释掉并打印说明，所有真正执行的代码均安全。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

/* ==================== 7.1.1 通俗的案例 ==================== */
/* 案例标题: 通俗的案例——输出变量的地址 */
static void case_7_1_1(void) {
    printf("\n===== 7.1.1 通俗的案例 =====\n");
    int a = 100;
    char str[20] = "yccoding.com";
    /* 文档原句: printf("%#X, %#X\n", &a, str);
     * 用 %#X 打印指针属于未定义行为(指针应使用 %p)，这行如果打开
     * 编译会有 -Wformat 警告、运行结果不可靠。改为标准写法 %p: */
    printf("a 的地址:   %p\n", (void *)&a);
    printf("str 的地址: %p\n", (void *)str);
    /* a 是变量，取地址要加 &；str 本身就是字符串首地址，不需要加 & */
}

/* ==================== 7.1.4 综合案例与思考 ==================== */
/* 案例标题: 综合案例——指针基础概念的直观理解 */
static void case_7_1_4(void) {
    printf("\n===== 7.1.4 综合案例与思考 =====\n");
    /* 案例1：理解地址与值的关系 */
    int x = 42;
    int *p = &x;

    printf("=== 地址与值 ===\n");
    printf("变量x的值:    %d\n", x);
    printf("变量x的地址:  %p\n", (void *)&x);
    printf("指针p的值:    %p (存储的是x的地址)\n", (void *)p);
    printf("指针p的地址:  %p (p本身也占内存)\n", (void *)&p);
    printf("*p的值:       %d (通过p访问x的值)\n", *p);

    /* 案例2：不同类型变量的地址分布 */
    printf("\n=== 不同类型的内存占用 ===\n");
    char   c = 'A';
    short  s = 100;
    int    i = 200;
    double d = 3.14;

    printf("char   c: 地址=%p, 大小=%zu字节\n", (void *)&c, sizeof(c));
    printf("short  s: 地址=%p, 大小=%zu字节\n", (void *)&s, sizeof(s));
    printf("int    i: 地址=%p, 大小=%zu字节\n", (void *)&i, sizeof(i));
    printf("double d: 地址=%p, 大小=%zu字节\n", (void *)&d, sizeof(d));

    /* 案例3：指针大小与平台关系 */
    printf("\n=== 指针大小 ===\n");
    printf("char*   大小: %zu字节\n", sizeof(char *));
    printf("int*    大小: %zu字节\n", sizeof(int *));
    printf("double* 大小: %zu字节\n", sizeof(double *));
    printf("所有指针大小相同，取决于平台(32位=4字节,64位=8字节)\n");
}

/* ==================== 7.2.1 声明指针 ==================== */
/* 案例标题: 声明指针——* 与类型、一行声明多个指针的写法 */
static void case_7_2_1(void) {
    printf("\n===== 7.2.1 声明指针 =====\n");
    int x = 10;
    /* 文档示例: int *p; 声明一个指向 int 类型的指针 */
    int *p = &x; /* 声明后立即初始化，避免野指针 */
    printf("p 指向的值: %d\n", *p);

    /* 同一行声明两个指针变量的正确与错误写法:
     * 正确: int *foo, *bar;   —— foo、bar 都是指针
     * 错误: int* foo, bar;    —— 只有 foo 是指针，bar 是普通 int */
    int y = 20, z = 30;
    int *foo = &y, *bar = &z;
    printf("正确写法 int *foo, *bar: *foo=%d, *bar=%d\n", *foo, *bar);
}

/* ==================== 7.2.2 初始化指针 ==================== */
/* 案例标题: 初始化指针——先指向合法地址再读写，未用先置 NULL */
static void case_7_2_2(void) {
    printf("\n===== 7.2.2 初始化指针 =====\n");
    /* 文档中的错误示例:
     * int *p = 1; // 错误：p 指向随机地址，向这个随机地址写入 1 会导致意想不到的结果
     * 这行如果打开，编译会告警，运行时向任意地址写值可能直接崩溃。 */
    printf("int *p = 1; 这行如果打开，会向一个随机的内存地址写入 1，程序可能立即崩溃。\n");

    /* 正确做法：先指向分配好的地址，再读写 */
    int x = 10;
    int *p = &x; /* 将 p 初始化为 x 的地址 */
    printf("p 初始化为 &x 后: *p = %d\n", *p);

    /* 养成习惯：暂不使用的指针置为 NULL，读写 NULL 地址会报错而不是悄悄破坏内存 */
    int *q = NULL;
    printf("未使用的指针 q = %p (NULL)\n", (void *)q);
    if (q == NULL) {
        printf("q 是空指针，使用前必须检查\n");
    }
}

/* ==================== 7.2.3 访问指针的值 ==================== */
/* 案例标题: 访问指针的值——解引用操作符 * */
static void case_7_2_3(void) {
    printf("\n===== 7.2.3 访问指针的值 =====\n");
    int x = 10;       /* 定义一个整型变量 x */
    int *p = &x;      /* 定义一个指针 p，存储变量 x 的地址 */

    printf("Value of x: %d\n", x);            /* 输出 x 的值 */
    printf("Address of x: %p\n", (void *)&x); /* 输出 x 的地址 */
    printf("Value of p: %p\n", (void *)p);    /* 输出指针 p 的值（即 x 的地址） */
    printf("Value pointed by p: %d\n", *p);   /* 通过指针访问 x 的值 */
}

/* ==================== 7.3.1 基本指针操作 ==================== */
/* 案例标题: 基本指针操作——通过 *p 读取和修改所指变量 */
static void case_7_3_1(void) {
    printf("\n===== 7.3.1 基本指针操作 =====\n");
    int x = 10;
    int *p = &x;

    printf("Address of x: %p\n", (void *)p);
    printf("Value of x: %d\n", *p); /* 用于访问指针指向的地址中的值 */

    *p = 20; /* 通过指针修改 x 的值 */
    printf("New value of x: %d\n", x);
}

/* ==================== 7.3.2 指针与数组 ==================== */
/* 案例标题: 指针与数组——数组名是首元素地址，*(p+i) 遍历 */
static void case_7_3_2(void) {
    printf("\n===== 7.3.2 指针与数组 =====\n");
    int arr[] = {1, 2, 3, 4, 5};
    int *p = arr; /* 数组名是数组首元素的地址 */

    for (int i = 0; i < 5; i++) {
        printf("arr[%d] = %d\n", i, *(p + i));
    }
}

/* ==================== 7.3.3 指针与函数 ==================== */
/* 案例标题: 指针与函数——指针作参数交换两数、函数返回指针 */
/* (1) 指针作为函数参数（文档的 swap 改名 c07_swap 避免与库重名） */
static void c07_swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

/* (2) 函数返回指针（返回堆内存，不能返回局部数组地址） */
static int *c07_create_array(int size) {
    int *arr = (int *)malloc(size * sizeof(int));
    return arr;
}

static void case_7_3_3(void) {
    printf("\n===== 7.3.3 指针与函数 =====\n");
    /* 指针作为函数参数 */
    int x = 10, y = 20;
    printf("Before swap: x = %d, y = %d\n", x, y);
    c07_swap(&x, &y);
    printf("After swap: x = %d, y = %d\n", x, y);

    /* 函数返回指针 */
    int *arr = c07_create_array(5);
    if (arr != NULL) {
        for (int i = 0; i < 5; i++) arr[i] = i + 1;
        printf("createArray(5): %d %d %d %d %d\n", arr[0], arr[1], arr[2], arr[3], arr[4]);
        free(arr); /* 堆内存用完必须 free */
    }
}

/* ==================== 7.3.4 *和&运算符 ==================== */
/* 案例标题: *和&运算符——互为逆运算 */
static void case_7_3_4(void) {
    printf("\n===== 7.3.4 *和&运算符 =====\n");
    /* & 取变量地址；* 取出指针所指向地址里的值，两者互为逆运算 */
    int i = 5;
    printf("i = %d\n", i);
    printf("&i = %p (取地址)\n", (void *)&i);
    printf("*(&i) = %d (对地址解引用)\n", *(&i));
    if (i == *(&i)) {
        /* 文档断言: i == *(&i) 总是成立 */
        printf("i == *(&i) 成立，* 和 & 互为逆运算\n");
    }
}

/* ==================== 7.3.5 综合案例与思考 ==================== */
/* 案例标题: 综合案例——指针的核心操作综合演练 */
/* 通过指针交换两个变量 */
static void c07_swap2(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

/* 通过指针返回多个值 */
static void c07_min_max(int arr[], int size, int *min, int *max) {
    *min = *max = arr[0];
    for (int i = 1; i < size; i++) {
        if (arr[i] < *min) *min = arr[i];
        if (arr[i] > *max) *max = arr[i];
    }
}

/* 指针遍历数组 */
static void c07_print_array_ptr(int *begin, int *end) {
    printf("[");
    for (int *p = begin; p < end; p++) {
        if (p != begin) printf(", ");
        printf("%d", *p);
    }
    printf("]\n");
}

static void case_7_3_5(void) {
    printf("\n===== 7.3.5 综合案例与思考 =====\n");
    /* 案例1：交换操作 */
    int a = 10, b = 20;
    printf("交换前: a=%d, b=%d\n", a, b);
    c07_swap2(&a, &b);
    printf("交换后: a=%d, b=%d\n", a, b);

    /* 案例2：函数通过指针返回多个值 */
    int arr[] = {34, 12, 67, 5, 89, 23, 45};
    int n = sizeof(arr) / sizeof(arr[0]);
    int min, max;
    c07_min_max(arr, n, &min, &max);
    printf("\n数组: ");
    c07_print_array_ptr(arr, arr + n);
    printf("最小值: %d, 最大值: %d\n", min, max);

    /* 案例3：指针与数组的等价关系 */
    printf("\n数组下标 vs 指针算术:\n");
    int *p = arr;
    for (int i = 0; i < n; i++) {
        printf("arr[%d]=%d, *(arr+%d)=%d, *(p+%d)=%d\n",
               i, arr[i], i, *(arr + i), i, *(p + i));
    }
}

/* ==================== 7.4.2 指针类型转换 ==================== */
/* 案例标题: 指针类型转换——强制转换合法但解引用可能未定义 */
static void case_7_4_2(void) {
    printf("\n===== 7.4.2 指针类型转换 =====\n");
    int x = 10;
    int *p = &x;
    float *q = (float *)p; /* 将 int * 转换为 float * */
    /* 转换本身合法，但类型不匹配时解引用是未定义行为。
     * 这行如果打开:
     *   printf("%f\n", *q);
     * 会把整数 10 的位模式当成 float 解释，输出毫无意义的浮点数(如 1.4e-44)。 */
    printf("q = %p (转换成功，未解引用)\n", (void *)q);
    printf("提示: 对 *q 解引用是未定义行为，int 10 的位模式会被当成 float 解释\n");
    /* 注意：指针类型转换可能导致未定义行为，需谨慎使用 */
}

/* ==================== 7.4.3 泛型指针 ==================== */
/* 案例标题: 泛型指针——void* 可指向任何类型，使用时必须强转 */
static void c07_print_value(void *ptr, char type) {
    switch (type) {
        case 'i':
            printf("Integer value: %d\n", *(int *)ptr);
            break;
        case 'f':
            printf("Float value: %f\n", *(float *)ptr);
            break;
        case 'c':
            printf("Character value: %c\n", *(char *)ptr);
            break;
        default:
            printf("Unknown type\n");
    }
}

static void case_7_4_3(void) {
    printf("\n===== 7.4.3 泛型指针 =====\n");
    int int_value = 10;
    float float_value = 3.14f;
    char char_value = 'A';

    c07_print_value(&int_value, 'i');
    c07_print_value(&float_value, 'f');
    c07_print_value(&char_value, 'c');
}

/* ==================== 7.5.1 指针加减整数 ==================== */
/* 案例标题: 指针加减整数——移动单位是所指向类型的大小 */
static void case_7_5_1(void) {
    printf("\n===== 7.5.1 指针加减整数 =====\n");
    /* 真实数组演示 */
    int arr[] = {1, 2, 3, 4, 5};
    int *p = arr;

    p++;    /* p 指向 arr[1] */
    printf("p++ 后指向 arr[1]: %d\n", *p);
    p += 2; /* p 指向 arr[3] */
    printf("p += 2 后指向 arr[3]: %d\n", *p);

    /* 文档教学示例: short* j = (short*)0x1234; j+1 应得 0x1236。
     * 仅做指针运算并打印结果，不解引用（解引用非法地址会崩溃） */
    short *j = (short *)0x1234;
    printf("(short*)0x1234 + 1 = %p (short占2字节，移动2字节；仅打印，未解引用)\n",
           (void *)(j + 1));
}

/* ==================== 7.5.2 指针相减 ==================== */
/* 案例标题: 指针相减——结果是 ptrdiff_t，单位是元素个数 */
static void case_7_5_2(void) {
    printf("\n===== 7.5.2 指针相减 =====\n");
    /* 真实数组演示 */
    int arr[] = {1, 2, 3, 4, 5};
    int *p1 = &arr[1];
    int *p2 = &arr[4];
    int diff = (int)(p2 - p1); /* diff = 3 */
    printf("p2 - p1 = %d (相隔3个元素)\n", diff);
    printf("p1 - p2 = %d (低位减高位得负值)\n", (int)(p1 - p2));

    /* 文档示例用 ptrdiff_t 接收指针差，单位是元素个数。
     * 原文档用 (short*)0x1234 这类伪造地址，这里改用真实 short 数组，
     * 既能演示又能安全打印 */
    short sarr[3] = {0, 0, 0};
    short *j1 = &sarr[0];
    short *j2 = &sarr[1];
    ptrdiff_t dist = j2 - j1;
    printf("short* j2 - j1 = %td (相邻 short 元素相差1个单位/2字节)\n", dist);
}

/* ==================== 7.5.3 指针比较运算 ==================== */
/* 案例标题: 指针比较运算——比较所指地址的大小关系 */
static void case_7_5_3(void) {
    printf("\n===== 7.5.3 指针比较运算 =====\n");
    int arr[] = {10, 20, 30, 40};
    int *ptr1 = &arr[0];
    int *ptr2 = &arr[2];
    int *ptr3 = &arr[0];

    if (ptr1 == ptr2) {
        printf("ptr1 and ptr2 point to the same location\n");
    } else {
        printf("ptr1 and ptr2 point to different locations\n");
    }

    if (ptr1 < ptr2) {
        printf("ptr1 points to a lower memory address than ptr2\n");
    } else {
        printf("ptr1 points to a higher memory address than ptr2\n");
    }

    if (ptr1 == ptr3) {
        printf("ptr1 and ptr3 point to the same location\n");
    }
}

/* ==================== 7.5.4 综合案例与思考 ==================== */
/* 案例标题: 综合案例——指针算术运算的实际应用 */
static void case_7_5_4(void) {
    printf("\n===== 7.5.4 综合案例与思考 =====\n");
    /* 案例1：用指针算术遍历数组 */
    int arr[] = {10, 20, 30, 40, 50};
    int n = sizeof(arr) / sizeof(arr[0]);

    printf("=== 指针算术遍历 ===\n");
    int *p = arr;
    while (p < arr + n) {
        printf("地址: %p, 值: %d, 偏移: %td\n",
               (void *)p, *p, p - arr);
        p++;
    }

    /* 案例2：指针相减计算距离 */
    printf("\n=== 指针相减 ===\n");
    int *first = &arr[0];
    int *last = &arr[4];
    printf("首尾指针差: %td 个元素\n", last - first);
    printf("首尾字节差: %td 字节\n", (char *)last - (char *)first);

    /* 案例3：用指针实现字符串长度 */
    char str[] = "Hello, C Pointer!";
    char *s = str;
    while (*s != '\0') s++;
    printf("\n=== 指针实现strlen ===\n");
    printf("字符串: \"%s\"\n", str);
    printf("长度: %td (指针相减)\n", s - str);
    printf("验证: %zu (strlen)\n", strlen(str));

    /* 案例4：不同类型指针的步长差异。
     * 原文档把 0x1000 强转为各类指针再 +1，只做运算与打印、不解引用，安全保留 */
    printf("\n=== 指针步长 ===\n");
    char   *pc = (char *)0x1000;
    short  *ps = (short *)0x1000;
    int    *pi = (int *)0x1000;
    double *pd = (double *)0x1000;
    printf("char*   + 1 = %p (步长%zu)\n", (void *)(pc + 1), sizeof(char));
    printf("short*  + 1 = %p (步长%zu)\n", (void *)(ps + 1), sizeof(short));
    printf("int*    + 1 = %p (步长%zu)\n", (void *)(pi + 1), sizeof(int));
    printf("double* + 1 = %p (步长%zu)\n", (void *)(pd + 1), sizeof(double));
}

/* ==================== 7.6 指针与字符串 ==================== */
/* 案例标题: 指针与字符串——字符数组与字符指针两种表示 */
static void case_7_6(void) {
    printf("\n===== 7.6 指针与字符串 =====\n");
    char str[] = "Hello";
    char *p = str;
    char *ptr = "Hello";

    printf("String: %s\n", p);            /* 输出：String: Hello */
    printf("First character: %c\n", *p); /* 输出：First character: H */
    printf("%c\n", *ptr);                /* 输出 'H' */
    printf("%s\n", ptr);                 /* 输出整个字符串 "Hello" */
}

/* ==================== 7.7 指针和数组 ==================== */
/* 案例标题: 指针和数组——下标访问与指针访问等价 */
static void case_7_7(void) {
    printf("\n===== 7.7 指针和数组 =====\n");
    int arr[] = {1, 2, 3, 4, 5};
    int *p = arr;

    printf("arr[2] = %d\n", arr[2]);
    printf("*(p + 2) = %d\n", *(p + 2));
}

/* ==================== 7.7.1 指针数组 ==================== */
/* 案例标题: 指针数组——数组的每个元素都是指针 */
static void case_7_7_1(void) {
    printf("\n===== 7.7.1 指针数组 =====\n");
    int *arr[3]; /* 指针数组 */
    int a = 1, b = 2, c = 3;
    arr[0] = &a;
    arr[1] = &b;
    arr[2] = &c;

    /* 文档示例只做赋值，这里补充打印验证 */
    for (int i = 0; i < 3; i++) {
        printf("arr[%d] -> %d\n", i, *arr[i]);
    }
}

/* ==================== 7.7.2 数组指针 ==================== */
/* 案例标题: 数组指针——指向整个数组的指针 */
static void case_7_7_2(void) {
    printf("\n===== 7.7.2 数组指针 =====\n");
    int arr[3] = {1, 2, 3};
    int (*p)[3] = &arr; /* 数组指针：指向含3个int的整个数组 */

    /* 文档示例只做赋值，这里补充打印验证 */
    printf("(*p)[0]=%d, (*p)[1]=%d, (*p)[2]=%d\n", (*p)[0], (*p)[1], (*p)[2]);
    printf("sizeof(*p) = %zu (整个数组的大小，区别于普通指针)\n", sizeof(*p));
}

/* ==================== 7.8 多级指针 ==================== */
/* 案例标题: 多级指针——指针的指针 */
static void case_7_8(void) {
    printf("\n===== 7.8 多级指针 =====\n");
    int num = 10;
    int *ptr1 = &num;  /* 一级指针，指向整型变量 */
    int **ptr2 = &ptr1; /* 二级指针，指向指针 ptr1 */

    printf("Value of num: %d\n", num);
    printf("Value of num using ptr1: %d\n", *ptr1);
    printf("Value of num using ptr2: %d\n", **ptr2);
}

/* ==================== 7.9.1 空指针 ==================== */
/* 案例标题: 空指针——未初始化的指针先置 NULL */
static void case_7_9_1(void) {
    printf("\n===== 7.9.1 空指针 =====\n");
    int *p = NULL;
    printf("p = %p (NULL)\n", (void *)p);
    /* 这行如果打开:
     *   *p = 100;
     * 会解引用空指针，程序立即崩溃(Segmentation fault)。 */
    printf("*p = 100; 这行如果打开，解引用 NULL 会立即崩溃。\n");
    /* 使用前必须检查 */
    if (p == NULL) {
        printf("p 为空，跳过使用\n");
    }
}

/* ==================== 7.9.2 野指针 ==================== */
/* 案例标题: 野指针——free 之后未置 NULL 的悬空指针 */
static void case_7_9_2(void) {
    printf("\n===== 7.9.2 野指针 =====\n");
    int *p = (int *)malloc(sizeof(int));
    if (p != NULL) {
        *p = 10;
        printf("释放前: *p = %d\n", *p);
    }
    free(p);
    /* p 现在是野指针。
     * 这行如果打开:
     *   printf("%d\n", *p);
     * 解引用已释放的内存是未定义行为，可能输出垃圾值、崩溃或看似正常。 */
    printf("*p 这行如果打开，是解引用已释放内存(野指针)，属于未定义行为。\n");

    /* 最佳实践：free 后立即置 NULL */
    p = NULL;
    printf("free 后已将 p 置为 NULL，后续使用前检查即可避免野指针\n");
}

/* ==================== 7.9.3 指针类型匹配 ==================== */
/* 案例标题: 指针类型匹配——int* 不能隐式赋给 float* */
static void case_7_9_3(void) {
    printf("\n===== 7.9.3 指针类型匹配 =====\n");
    int x = 10;
    /* 文档错误示例:
     * float *p = &x; // 错误：类型不匹配
     * 这行如果打开，clang 直接报编译错误:
     *   "incompatible pointer types initializing 'float *' with 'int *'" */
    printf("float *p = &x; 这行如果打开，编译器会报 incompatible pointer types 错误。\n");
    printf("正确做法: 类型必须匹配，或显式转换并清楚后果（见案例 7.4.2）。\n");
    int *p = &x;
    printf("匹配的写法: int *p = &x; *p = %d\n", *p);
}

/* ==================== 7.9.4 指针算术运算 ==================== */
/* 案例标题: 指针算术运算——基于所指向类型的大小移动 */
static void case_7_9_4(void) {
    printf("\n===== 7.9.4 指针算术运算 =====\n");
    int arr[5] = {0, 1, 2, 3, 4};
    int *p = arr;
    p++; /* p 指向 arr[1] */
    printf("p++ 后指向 arr[1]: %d (地址移动了 %zu 字节)\n", *p, sizeof(int));
    printf("p 当前地址: %p, arr[1] 地址: %p\n", (void *)p, (void *)&arr[1]);
}

/* ==================== 7.9.5 综合案例与思考 ==================== */
/* 案例标题: 综合案例——指针安全使用的最佳实践 */
/* 安全的内存分配封装 */
static int *c07_safe_malloc(size_t count) {
    int *p = (int *)malloc(count * sizeof(int));
    if (p == NULL) {
        fprintf(stderr, "内存分配失败!\n");
        return NULL;
    }
    memset(p, 0, count * sizeof(int)); /* 初始化为0 */
    return p;
}

/* 安全释放宏（释放后置NULL） */
#define c07_SAFE_FREE(p) do { free(p); (p) = NULL; } while(0)

static void case_7_9_5(void) {
    printf("\n===== 7.9.5 综合案例与思考 =====\n");
    /* 案例1：避免野指针 */
    printf("=== 避免野指针 ===\n");
    int *p = c07_safe_malloc(5);
    if (p == NULL) {
        printf("内存分配失败，案例无法继续\n");
        return;
    }

    for (int i = 0; i < 5; i++) p[i] = (i + 1) * 10;
    for (int i = 0; i < 5; i++) printf("%d ", p[i]);
    printf("\n");

    c07_SAFE_FREE(p); /* 释放并置NULL */
    printf("释放后 p = %p\n", (void *)p); /* 输出 (nil) */

    /* 案例2：检查空指针 */
    printf("\n=== 空指针检查 ===\n");
    if (p == NULL) {
        printf("p已经是NULL，安全!\n");
    }

    /* 案例3：避免返回局部变量的地址（改用动态内存） */
    printf("\n=== 正确返回动态内存 ===\n");
    int *data = c07_safe_malloc(3);
    if (data) {
        data[0] = 100; data[1] = 200; data[2] = 300;
        printf("动态数组: %d, %d, %d\n", data[0], data[1], data[2]);
        c07_SAFE_FREE(data);
    }
    /* 反面教材（这行如果打开）:
     *   int *bad(void) { int local[3] = {1,2,3}; return local; }
     * 返回局部数组地址，函数返回后栈帧被回收，指针立刻变成野指针。 */

    /* 案例4：const指针防止误修改 */
    printf("\n=== const保护 ===\n");
    int value = 42;
    const int *cp = &value; /* 不能通过cp修改value */
    /* *cp = 100;  // 编译错误！ */
    printf("*cp = 100; 这行如果打开，编译器直接报错: read-only variable is not assignable\n");
    printf("const指针保护的值: %d\n", *cp);
}

/* ==================== 菜单骨架 ==================== */
typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"7.1.1", "通俗的案例-输出地址", case_7_1_1},
    {"7.1.4", "综合案例-指针基础概念", case_7_1_4},
    {"7.2.1", "声明指针", case_7_2_1},
    {"7.2.2", "初始化指针", case_7_2_2},
    {"7.2.3", "访问指针的值", case_7_2_3},
    {"7.3.1", "基本指针操作", case_7_3_1},
    {"7.3.2", "指针与数组", case_7_3_2},
    {"7.3.3", "指针与函数", case_7_3_3},
    {"7.3.4", "*和&运算符", case_7_3_4},
    {"7.3.5", "综合案例-指针核心操作", case_7_3_5},
    {"7.4.2", "指针类型转换", case_7_4_2},
    {"7.4.3", "泛型指针", case_7_4_3},
    {"7.5.1", "指针加减整数", case_7_5_1},
    {"7.5.2", "指针相减", case_7_5_2},
    {"7.5.3", "指针比较运算", case_7_5_3},
    {"7.5.4", "综合案例-指针算术", case_7_5_4},
    {"7.6",   "指针与字符串", case_7_6},
    {"7.7",   "指针和数组", case_7_7},
    {"7.7.1", "指针数组", case_7_7_1},
    {"7.7.2", "数组指针", case_7_7_2},
    {"7.8",   "多级指针", case_7_8},
    {"7.9.1", "空指针", case_7_9_1},
    {"7.9.2", "野指针", case_7_9_2},
    {"7.9.3", "指针类型匹配", case_7_9_3},
    {"7.9.4", "指针算术运算", case_7_9_4},
    {"7.9.5", "综合案例-指针安全实践", case_7_9_5},
};

static void print_menu(void) {
    printf("\n========== 第 7 章 指针 案例菜单 ==========\n");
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
