/*
 * c08_arrays_and_containers.c —— 《08.数组和容器》配套可调试案例合集
 *
 * 来源文档: website/09.CodeX/01.C语言入门精通/01.入门教程/08.数组和容器.md
 * 章节标题: 数组和容器
 *
 * 编译命令: clang -std=c11 -Wall c08_arrays_and_containers.c -o c08
 * 用法说明:
 *   ./c08        进入交互菜单
 *   ./c08 8.2.5  直接运行指定案例（按文档小节号匹配）
 *
 * 说明: 文档中「故意写错」的教学示例（索引越界、给数组名赋值等）
 *       已注释掉危险代码，运行时打印说明，保证本文件可安全编译运行。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ===================== 案例函数声明 ===================== */
static void case_8_2_1(void);
static void case_8_2_2(void);
static void case_8_2_3(void);
static void case_8_2_4(void);
static void case_8_2_5(void);
static void case_8_3(void);
static void case_8_4_1(void);
static void case_8_4_2(void);
static void case_8_4_3(void);
static void case_8_5(void);
static void case_8_6(void);
static void case_8_7_1(void);
static void case_8_7_2(void);
static void case_8_7_3(void);
static void case_8_8_1(void);
static void case_8_8_2(void);
static void case_8_9_1(void);
static void case_8_9_2(void);
static void case_8_9_3(void);
static void case_8_9_4(void);

/* ===================== 8.6/8.7 节的文件级辅助函数（文档原样，加 c08_ 前缀） ===================== */

/* 文档 8.6：通过数组指针对成员求和 */
static int c08_sum(int *arr, int len) {
    int i;
    int total = 0;
    /* 假定数组有 len 个成员 */
    for (i = 0; i < len; i++) {
        total += arr[i];
    }
    return total;
}

/* 文档 8.7.1：数组作为函数参数，一般同时传入数组名和数组长度 */
static int c08_sum_array(int a[], int n) {
    int total = 0;
    for (int i = 0; i < n; i++) {
        total += a[i];
    }
    return total;
}

/* 文档 8.7.2：变长数组作为参数，长度 n 必须写在数组参数 a[n] 之前 */
static int c08_sum_array_vla(int n, int a[n]) {
    int total = 0;
    for (int i = 0; i < n; i++) {
        total += a[i];
    }
    return total;
}

/* 文档 8.9.1：查最大值 */
static int c08_find_max(int arr[], int size) {
    int max = arr[0];
    for (int i = 1; i < size; i++) {
        if (arr[i] > max) {
            max = arr[i];
        }
    }
    return max;
}

/* 文档 8.9.2：数组排序（冒泡排序基础版） */
static void c08_bubble_sort_basic(int arr[], int size) {
    for (int i = 0; i < size - 1; i++) {
        for (int j = 0; j < size - i - 1; j++) {
            if (arr[j] > arr[j + 1]) {
                int temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
            }
        }
    }
}

/* 文档 8.9.3：数组遍历（打印二维数组） */
static void c08_print_matrix(int mat[3][3]) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            printf("%d ", mat[i][j]);
        }
        printf("\n");
    }
}

/* 文档 8.9.4 综合案例的辅助函数：冒泡排序（带 swapped 优化） */
static void c08_bubble_sort(int arr[], int n) {
    for (int i = 0; i < n - 1; i++) {
        int swapped = 0;
        for (int j = 0; j < n - 1 - i; j++) {
            if (arr[j] > arr[j + 1]) {
                int temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
                swapped = 1;
            }
        }
        if (!swapped) break; /* 优化：无交换则已有序 */
    }
}

/* 文档 8.9.4 综合案例的辅助函数：二分查找（数组必须已排序） */
static int c08_binary_search(int arr[], int n, int target) {
    int low = 0, high = n - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2; /* 防溢出 */
        if (arr[mid] == target) return mid;
        else if (arr[mid] < target) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

/* 文档 8.9.4 综合案例的辅助函数：数组去重（原地，要求已排序） */
static int c08_remove_duplicates(int arr[], int n) {
    if (n <= 1) return n;
    int new_len = 1;
    for (int i = 1; i < n; i++) {
        if (arr[i] != arr[new_len - 1]) {
            arr[new_len++] = arr[i];
        }
    }
    return new_len;
}

/* 文档 8.9.4 综合案例的辅助函数：带标签打印数组 */
static void c08_print_arr(const char *label, int arr[], int n) {
    printf("%s: ", label);
    for (int i = 0; i < n; i++) printf("%d ", arr[i]);
    printf("\n");
}

/* ===================== 案例 8.2.1 数组的声明 ===================== */
static void case_8_2_1(void) {
    printf("\n===== 8.2.1 数组的声明 =====\n");
    /* 数组是一组相同类型的值，按照顺序储存在一起。
     * 声明数组时，必须给出数组的大小。 */
    int arr[5]; /* 声明一个包含 5 个整数的数组 */
    arr[0] = 100;
    arr[4] = 500;
    printf("int arr[5]; 已声明，arr[0]=%d, arr[4]=%d（其余元素未初始化，不要读取）\n",
           arr[0], arr[4]);
}

/* ===================== 案例 8.2.2 数组初始化 ===================== */
static void case_8_2_2(void) {
    printf("\n===== 8.2.2 数组初始化 =====\n");
    /* 完全初始化 */
    int arr[5] = {1, 2, 3, 4, 5};
    /* 部分初始化，未初始化的元素默认为 0 */
    int a[5] = {22, 37, 3490};
    /* 等同于 int a[5] = {22, 37, 3490, 0, 0}; */
    /* 省略数组大小：根据大括号里值的数量自动确定长度 */
    int b[] = {1, 2, 3, 4, 5}; /* 数组大小为 5 */

    printf("完全初始化 arr: ");
    for (int i = 0; i < 5; i++) printf("%d ", arr[i]);
    printf("\n");

    printf("部分初始化 a  : ");
    for (int i = 0; i < 5; i++) printf("%d ", a[i]);
    printf("\n");

    printf("省略大小 b    : ");
    for (int i = 0; i < 5; i++) printf("%d ", b[i]);
    printf("\n");
}

/* ===================== 案例 8.2.3 数组访问 ===================== */
static void case_8_2_3(void) {
    printf("\n===== 8.2.3 数组访问 =====\n");
    /* 通过索引访问数组元素，索引从 0 开始 */
    int arr[5] = {1, 2, 3, 4, 5};
    printf("arr[0] = %d\n", arr[0]); /* 输出 1 */
    arr[2] = 10; /* 修改第三个元素 */
    printf("arr[2] 修改为 10 后: ");
    for (int i = 0; i < 5; i++) printf("%d ", arr[i]);
    printf("\n");
}

/* ===================== 案例 8.2.4 数组复制 ===================== */
static void case_8_2_4(void) {
    printf("\n===== 8.2.4 数组复制 =====\n");
    /* 由于数组名是指针，a = b 只是指针指向同一数组，并不是复制。
     * 复制数组最简单的方法是循环逐个复制，或者用 memcpy() 整段复制。 */
    int b[3] = {1, 2, 3};

    /* 循环复制 */
    int a1[3];
    for (int i = 0; i < 3; i++) {
        a1[i] = b[i];
    }
    /* memcpy 复制：直接把数组所在的那一段内存再复制一份，比循环更快 */
    int a2[3];
    memcpy(a2, b, sizeof(b));

    printf("b : ");
    for (int i = 0; i < 3; i++) printf("%d ", b[i]);
    printf("\n");
    printf("a1(循环复制): ");
    for (int i = 0; i < 3; i++) printf("%d ", a1[i]);
    printf("\n");
    printf("a2(memcpy)  : ");
    for (int i = 0; i < 3; i++) printf("%d ", a2[i]);
    printf("\n");
    printf("说明: int *p = b; 只是让指针指向同一数组，并没有复制元素。\n");
}

/* ===================== 案例 8.2.5 综合案例：数组基本操作大全 ===================== */
static void case_8_2_5(void) {
    printf("\n===== 8.2.5 综合案例：数组基本操作大全 =====\n");
    /* 案例1：数组的各种初始化方式 */
    int a1[5] = {1, 2, 3, 4, 5}; /* 完全初始化 */
    int a2[5] = {1, 2};          /* 部分初始化，其余为0 */
    int a3[] = {10, 20, 30};     /* 自动推断大小 */
    int a4[5] = {0};             /* 全部初始化为0 */
    (void)a1; (void)a3; /* a1/a3 已演示初始化写法，此处避免未使用告警 */

    printf("=== 初始化方式 ===\n");
    printf("a2: "); for (int i = 0; i < 5; i++) printf("%d ", a2[i]); printf("\n");
    printf("a4: "); for (int i = 0; i < 5; i++) printf("%d ", a4[i]); printf("\n");

    /* 案例2：数组复制的两种方式 */
    printf("\n=== 数组复制 ===\n");
    int src[] = {11, 22, 33, 44, 55};
    int dst1[5], dst2[5];

    /* 方式1：循环复制 */
    for (int i = 0; i < 5; i++) dst1[i] = src[i];

    /* 方式2：memcpy */
    memcpy(dst2, src, sizeof(src));

    printf("src:  "); for (int i = 0; i < 5; i++) printf("%d ", src[i]); printf("\n");
    printf("dst1: "); for (int i = 0; i < 5; i++) printf("%d ", dst1[i]); printf("\n");
    printf("dst2: "); for (int i = 0; i < 5; i++) printf("%d ", dst2[i]); printf("\n");

    /* 案例3：数组元素的插入和删除（逻辑操作） */
    printf("\n=== 数组插入与删除 ===\n");
    int arr[10] = {10, 20, 30, 40, 50};
    int len = 5;

    /* 在索引2处插入25：后面的元素从后往前整体后移 */
    for (int i = len; i > 2; i--) arr[i] = arr[i - 1];
    arr[2] = 25;
    len++;
    printf("插入25后: "); for (int i = 0; i < len; i++) printf("%d ", arr[i]); printf("\n");

    /* 删除索引3处的元素：后面的元素从前往后整体前移 */
    for (int i = 3; i < len - 1; i++) arr[i] = arr[i + 1];
    len--;
    printf("删除[3]后: "); for (int i = 0; i < len; i++) printf("%d ", arr[i]); printf("\n");

    /* 思考题（文档原文）：
     * 1. int a[5] = {0} 和 int a[5] = {} 有什么区别？后者在C和C++中是否都合法？
     * 2. memcpy 和 memmove 有什么区别？在什么情况下必须用 memmove？
     * 3. 数组的插入操作为什么要从后往前移动元素？如果从前往后会怎样？ */
}

/* ===================== 案例 8.3 数组长度（sizeof 运算符） ===================== */
static void case_8_3(void) {
    printf("\n===== 8.3 数组长度（sizeof 运算符） =====\n");
    /* sizeof 返回整个数组的字节长度。
     * sizeof(a) / sizeof(a[0]) 就是数组的成员数量。
     * 注意 sizeof 返回值类型是 size_t，printf 占位符要用 %zu。 */
    int a[] = {22, 37, 3490};
    printf("sizeof(a)          = %zu（字节）\n", sizeof(a)); /* 12 */
    printf("sizeof(a[0])       = %zu（字节）\n", sizeof(a[0])); /* 4 */
    printf("成员数量           = %zu\n", sizeof(a) / sizeof(a[0])); /* 3 */

    int x[12];
    printf("sizeof(x)          = %zu\n", sizeof(x));              /* 48 */
    printf("sizeof(int)        = %zu\n", sizeof(int));          /* 4 */
    printf("sizeof(x)/sizeof(int) = %zu\n", sizeof(x) / sizeof(int)); /* 12 */
}

/* ===================== 案例 8.4.1 二维数组 ===================== */
static void case_8_4_1(void) {
    printf("\n===== 8.4.1 二维数组 =====\n");
    /* 有多少个维度，就用多少个方括号 */
    int mat[3][3] = {
        {1, 2, 3},
        {4, 5, 6},
        {7, 8, 9}
    };
    printf("mat[3][3] 内容:\n");
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) printf("%d ", mat[i][j]);
        printf("\n");
    }
}

/* ===================== 案例 8.4.2 访问多维数组 ===================== */
static void case_8_4_2(void) {
    printf("\n===== 8.4.2 访问多维数组 =====\n");
    int mat[3][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    printf("mat[1][2] = %d\n", mat[1][2]); /* 输出 6 */
}

/* ===================== 案例 8.4.3 综合案例：二维数组的实际应用 ===================== */
static void case_8_4_3(void) {
    printf("\n===== 8.4.3 综合案例：二维数组的实际应用 =====\n");
    /* 案例1：矩阵转置 */
    int mat[3][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    int trans[3][3];

    printf("=== 矩阵转置 ===\n");
    printf("原矩阵:\n");
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            trans[j][i] = mat[i][j];
            printf("%2d ", mat[i][j]);
        }
        printf("\n");
    }
    printf("转置后:\n");
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) printf("%2d ", trans[i][j]);
        printf("\n");
    }

    /* 案例2：矩阵加法 */
    printf("\n=== 矩阵加法 ===\n");
    int a[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int b[2][3] = {{7, 8, 9}, {10, 11, 12}};
    int c[2][3];
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 3; j++)
            c[i][j] = a[i][j] + b[i][j];

    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 3; j++) printf("%3d ", c[i][j]);
        printf("\n");
    }

    /* 案例3：在二维数组中查找鞍点 */
    printf("\n=== 查找鞍点 ===\n");
    int m[3][3] = {{1, 2, 3}, {8, 5, 6}, {4, 7, 9}};
    for (int i = 0; i < 3; i++) {
        /* 找第i行最大值 */
        int max_j = 0;
        for (int j = 1; j < 3; j++)
            if (m[i][j] > m[i][max_j]) max_j = j;

        /* 检查该元素是否为所在列最小值 */
        int is_saddle = 1;
        for (int k = 0; k < 3; k++)
            if (m[k][max_j] < m[i][max_j]) { is_saddle = 0; break; }

        if (is_saddle)
            printf("鞍点: m[%d][%d] = %d\n", i, max_j, m[i][max_j]);
    }

    /* 思考题（文档原文）：
     * 1. 二维数组在内存中是按行存储还是按列存储？Fortran语言呢？
     * 2. int a[3][4] 能否用 int *p = (int *)a 来访问？p[5] 对应原数组的哪个元素？
     * 3. 如何用一维数组模拟二维数组？这种做法有什么优势？ */
}

/* ===================== 案例 8.5 变长数组（VLA） ===================== */
static void case_8_5(void) {
    printf("\n===== 8.5 变长数组（VLA） =====\n");
    /* 数组长度除了使用常量，也可以使用变量，这叫变长数组（VLA）。
     * 长度只有运行时才能确定，程序可以在运行时为数组分配精确的长度。 */
    int n = 5; /* 相当于文档示例中的 int n = x + y; */
    int arr[n]; /* 变长数组 */

    for (int i = 0; i < n; i++) arr[i] = i * 11;
    printf("int arr[n]，n=%d，内容: ", n);
    for (int i = 0; i < n; i++) printf("%d ", arr[i]);
    printf("\n");

    /* 变长数组也可以用于多维数组 */
    int m = 2, k = 3;
    int c[m][k];
    for (int i = 0; i < m; i++)
        for (int j = 0; j < k; j++)
            c[i][j] = i * k + j;
    printf("二维变长数组 c[2][3]:\n");
    for (int i = 0; i < m; i++) {
        for (int j = 0; j < k; j++) printf("%d ", c[i][j]);
        printf("\n");
    }
}

/* ===================== 案例 8.6 数组和指针 / 数组地址 ===================== */
/* 文档中「8.6 数组和指针」与「8.6 数组地址」编号重复，合并为一个案例。 */
static void case_8_6(void) {
    printf("\n===== 8.6 数组和指针 / 数组地址 =====\n");
    /* 数组名可以进行加减运算，等同于在数组成员之间前后移动 */
    int a[5] = {11, 22, 33, 44, 55};

    printf("--- 数组和指针 ---\n");
    for (int i = 0; i < 5; i++) {
        printf("*(a + %d) = %d\n", i, *(a + i));
    }

    /* 数组名是数组首元素的地址 */
    int arr[5] = {1, 2, 3, 4, 5};
    int *p = arr; /* p 指向 arr[0] */
    printf("*p       = %d（输出 1）\n", *p);
    printf("*(p + 2) = %d（输出 3，指针算术）\n", *(p + 2));

    printf("--- 数组地址 ---\n");
    /* &a[0] 就是数组的起始地址，数组名 a 等同于 &a[0] */
    int *q = &a[0];
    /* 等同于 int *q = a; */
    printf("&a[0] 解引用 *q = %d\n", *q);

    /* 数组名传入函数，等同于传入一个指针变量 */
    printf("c08_sum(a, 5) = %d\n", c08_sum(a, 5));

    /* * 和 & 运算符也可以用于多维数组：*(a2d[0]) 等同于 **a2d，取出 a2d[0][0] */
    int a2d[4][2] = {{10, 11}, {20, 21}, {30, 31}, {40, 41}};
    printf("*(a2d[0]) = **a2d = %d\n", **a2d);

    /* 文档中的报错示例（数组名指向的地址不能更改），已注释掉危险代码：
     * int ints[100];
     * ints = NULL;        // 报错：数组名地址不可更改
     * int b[5] = a;       // 报错：不能用数组名初始化另一个数组
     * int b2[5]; b2 = a;  // 报错：不能给数组名赋值
     * 这行如果打开会发生什么：编译报错“数组类型不可赋值”，因为数组名
     * 与编译器分配的内存地址绑定，不是可修改的左值。 */
    printf("提示: 给数组名赋值（ints = NULL; b = a;）会直接编译报错，此处不执行。\n");
}

/* ===================== 案例 8.7.1 声明参数数组 ===================== */
static void case_8_7_1(void) {
    printf("\n===== 8.7.1 声明参数数组 =====\n");
    /* 数组作为函数参数，一般会同时传入数组名和数组长度。
     * 因为只传数组名，函数只知道开始地址，不知道结束地址。 */
    int a[] = {3, 5, 7, 3};
    int sum = c08_sum_array(a, 4);
    printf("sum_array({3,5,7,3}, 4) = %d\n", sum);
}

/* ===================== 案例 8.7.2 变长数组作为参数 ===================== */
static void case_8_7_2(void) {
    printf("\n===== 8.7.2 变长数组作为参数 =====\n");
    /* 变长数组作为参数时，长度变量 n 必须写在数组参数 a[n] 前面，
     * 这样运行时才能确定数组 a[n] 的长度。
     * 原型也可写成 int sum_array(int, int [*]); 或 int sum_array(int, int []); */
    int a[] = {3, 5, 7, 3};
    int sum = c08_sum_array_vla(4, a);
    printf("sum_array_vla(4, {3,5,7,3}) = %d\n", sum);
}

/* ===================== 案例 8.7.3 数组字面量参数 ===================== */
static void case_8_7_3(void) {
    printf("\n===== 8.7.3 数组字面量参数 =====\n");
    /* 数组变量作为参数 */
    int a[] = {2, 3, 4, 5};
    int sum1 = c08_sum_array(a, 4);

    /* 数组字面量作为参数：{2,3,4,5} 是数组值的字面量，
     * (int []) 类似于强制类型转换，告诉编译器怎么理解这组值。两种写法等价。 */
    int sum2 = c08_sum_array((int[]){2, 3, 4, 5}, 4);

    printf("数组变量作为参数: sum = %d\n", sum1);
    printf("数组字面量作为参数: sum = %d\n", sum2);
}

/* ===================== 案例 8.8.1 索引越界（安全化改造） ===================== */
static void case_8_8_1(void) {
    printf("\n===== 8.8.1 索引越界 =====\n");
    int arr[5] = {1, 2, 3, 4, 5};
    /* 文档示例（危险，已注释）：
     * printf("%d\n", arr[5]); // 错误：索引越界
     * 这行如果打开会发生什么：读取 arr[5] 超出数组边界，属于未定义行为，
     * 可能读到相邻内存的垃圾值，也可能碰巧“看起来正常”，编译器不报错但后患无穷。 */
    printf("文档示例 arr[5] 越界读取已注释掉，避免未定义行为。\n");

    /* 安全做法：访问前先检查索引范围 */
    int idx = 5;
    if (idx >= 0 && idx < 5)
        printf("arr[%d] = %d\n", idx, arr[idx]);
    else
        printf("索引 %d 越界（合法范围 0~4），拒绝访问。\n", idx);
}

/* ===================== 案例 8.8.2 声明时赋值（安全化改造） ===================== */
static void case_8_8_2(void) {
    printf("\n===== 8.8.2 声明时赋值 / 数组名是常量指针 =====\n");
    /* 文档示例1（编译报错，已注释）：
     * int a[5];
     * a = {22, 37, 3490, 18, 95}; // 报错：大括号赋值只能在声明时进行
     * 这行如果打开会发生什么：编译报错“数组类型不可赋值”。数组一旦声明，
     * 地址就与数组名绑定，不能再整体赋值；想修改要用 memcpy 或逐元素赋值。 */
    int a[5] = {22, 37, 3490, 18, 95}; /* 正确写法：声明时初始化 */
    printf("正确写法: 声明时初始化 int a[5] = {22, 37, 3490, 18, 95}; -> ");
    for (int i = 0; i < 5; i++) printf("%d ", a[i]);
    printf("\n");

    /* 文档示例2（编译报错，已注释）：
     * int arr[5] = {1, 2, 3, 4, 5};
     * arr++; // 错误：数组名是常量指针，不能修改其指向的地址
     * 这行如果打开会发生什么：编译报错“不可修改的左值”。数组名不是普通指针变量。 */
    printf("提示: arr++ 与 a = {…} 一样都会编译报错，此处不执行。\n");

    /* 文档补充说明（编译报错示例，已注释）：
     * int size = 5; int arr2[size]; // C89 不支持变量作为数组大小（C99 起是变长数组 VLA）
     * 未初始化的局部数组元素值是未定义的（垃圾值）。 */
}

/* ===================== 案例 8.9.1 查最大值 ===================== */
static void case_8_9_1(void) {
    printf("\n===== 8.9.1 查最大值 =====\n");
    int arr[] = {3, 17, 8, 42, 25, 9};
    int n = (int)(sizeof(arr) / sizeof(arr[0]));
    printf("数组: ");
    for (int i = 0; i < n; i++) printf("%d ", arr[i]);
    printf("\n最大值 = %d\n", c08_find_max(arr, n));
}

/* ===================== 案例 8.9.2 数组排序 ===================== */
static void case_8_9_2(void) {
    printf("\n===== 8.9.2 数组排序（冒泡排序基础版） =====\n");
    int arr[] = {64, 34, 25, 12, 22, 11, 90};
    int n = (int)(sizeof(arr) / sizeof(arr[0]));
    printf("排序前: ");
    for (int i = 0; i < n; i++) printf("%d ", arr[i]);
    printf("\n");
    c08_bubble_sort_basic(arr, n);
    printf("排序后: ");
    for (int i = 0; i < n; i++) printf("%d ", arr[i]);
    printf("\n");
}

/* ===================== 案例 8.9.3 数组遍历 ===================== */
static void case_8_9_3(void) {
    printf("\n===== 8.9.3 数组遍历（打印二维数组） =====\n");
    int mat[3][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    c08_print_matrix(mat);
}

/* ===================== 案例 8.9.4 综合案例：数组算法综合实战 ===================== */
static void case_8_9_4(void) {
    printf("\n===== 8.9.4 综合案例：数组算法综合实战 =====\n");
    int arr[] = {64, 34, 25, 12, 22, 11, 90, 34, 25};
    int n = (int)(sizeof(arr) / sizeof(arr[0]));

    c08_print_arr("原始数组", arr, n);

    /* 排序 */
    c08_bubble_sort(arr, n);
    c08_print_arr("排序后  ", arr, n);

    /* 二分查找 */
    int target = 34;
    int idx = c08_binary_search(arr, n, target);
    printf("查找 %d: %s (索引=%d)\n", target, idx >= 0 ? "找到" : "未找到", idx);

    /* 去重 */
    int new_len = c08_remove_duplicates(arr, n);
    c08_print_arr("去重后  ", arr, new_len);

    /* 思考题（文档原文）：
     * 1. 冒泡/选择/插入排序都是 O(n^2)，实际性能有什么差异？哪个在“几乎有序”的数组上最快？
     * 2. 二分查找中 mid = (low + high) / 2 在什么情况下会溢出？
     * 3. C标准库的 qsort 和 bsearch 怎么用？与手写版本相比有什么优势？ */
}

/* ===================== 菜单骨架 ===================== */
typedef struct CaseItem { const char *id; const char *title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"8.2.1", "数组的声明", case_8_2_1},
    {"8.2.2", "数组初始化", case_8_2_2},
    {"8.2.3", "数组访问", case_8_2_3},
    {"8.2.4", "数组复制", case_8_2_4},
    {"8.2.5", "综合案例：数组基本操作大全", case_8_2_5},
    {"8.3", "数组长度（sizeof）", case_8_3},
    {"8.4.1", "二维数组", case_8_4_1},
    {"8.4.2", "访问多维数组", case_8_4_2},
    {"8.4.3", "综合案例：二维数组的实际应用", case_8_4_3},
    {"8.5", "变长数组（VLA）", case_8_5},
    {"8.6", "数组和指针/数组地址", case_8_6},
    {"8.7.1", "声明参数数组", case_8_7_1},
    {"8.7.2", "变长数组作为参数", case_8_7_2},
    {"8.7.3", "数组字面量参数", case_8_7_3},
    {"8.8.1", "索引越界（安全化）", case_8_8_1},
    {"8.8.2", "声明时赋值/常量指针（安全化）", case_8_8_2},
    {"8.9.1", "查最大值", case_8_9_1},
    {"8.9.2", "数组排序", case_8_9_2},
    {"8.9.3", "数组遍历", case_8_9_3},
    {"8.9.4", "综合案例：数组算法综合实战", case_8_9_4},
};

static void print_menu(void) {
    printf("\n========== 第 8 章 数组和容器 案例菜单 ==========\n");
    for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i)
        printf("  [%zu] %-8s %s\n", i + 1, kCases[i].id, kCases[i].title);
    printf("输入编号/序号运行案例，a=全部运行，q=退出: \n");
}

int main(int argc, char **argv) {
    if (argc > 1) {
        for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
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
            for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
                printf("\n---------- 案例 %s %s ----------\n", kCases[i].id, kCases[i].title);
                kCases[i].fn();
            }
            printf("\n全部案例运行完毕。\n");
            print_menu();
            continue;
        }
        int hit = -1;
        for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i)
            if (strcmp(line, kCases[i].id) == 0) { hit = (int)i; break; }
        if (hit < 0) {
            char *end = NULL;
            long n = strtol(line, &end, 10);
            if (end != line && n >= 1 && n <= (long)(sizeof(kCases) / sizeof(kCases[0])))
                hit = (int)(n - 1);
        }
        if (hit >= 0) kCases[hit].fn();
        else if (line[0] != '\0') printf("无效输入。\n");
        print_menu();
    }
    printf("> 再见。\n");
    return 0;
}
