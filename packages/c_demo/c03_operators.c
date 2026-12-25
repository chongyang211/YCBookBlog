/*
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/03.运算符.md
 * 章节标题: 03.运算符（3.1 自增运算符 ~ 3.9 其他运算符）
 * 编译命令: clang -std=c11 -Wall c03_operators.c -o c03
 * 用法说明: ./c03          进交互菜单（输入编号/序号运行案例，a=全部运行，q=退出）
 *           ./c03 3.6.7    直接运行指定案例（支持前缀匹配，如 3.6 匹配 3.6 总览）
 * 说明: 本文件为纯 C11 实现，只用标准库；所有案例不等待用户输入；
 *       文档中的未定义行为示例(同一变量多次++/--、printf参数中修改同一变量)已注释，
 *       并在运行时打印说明。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;

/* ============ 案例函数前置声明 ============ */
static void case_3_1_1(void);
static void case_3_1_2(void);
static void case_3_1_3(void);
static void case_3_1_4(void);
static void case_3_2_1(void);
static void case_3_2_2(void);
static void case_3_2_3(void);
static void case_3_3_1(void);
static void case_3_3_2(void);
static void case_3_4_1(void);
static void case_3_4_2(void);
static void case_3_4_3(void);
static void case_3_4_4(void);
static void case_3_5_2(void);
static void case_3_5_3(void);
static void case_3_6_0(void);
static void case_3_6_1(void);
static void case_3_6_2(void);
static void case_3_6_3(void);
static void case_3_6_4(void);
static void case_3_6_5(void);
static void case_3_6_6(void);
static void case_3_6_7(void);
static void case_3_7(void);
static void case_3_8_2(void);
static void case_3_8_3(void);
static void case_3_8_4(void);
static void case_3_8_6(void);
static void case_3_9(void);

static const CaseItem kCases[] = {
    {"3.1.1", "自增自减运算", case_3_1_1},
    {"3.1.2", "前缀后缀区别", case_3_1_2},
    {"3.1.3", "增减注意事项(UB已注释)", case_3_1_3},
    {"3.1.4", "综合案例：自增自减各种场景", case_3_1_4},
    {"3.2.1", "基本数学运算", case_3_2_1},
    {"3.2.2", "赋值算术运算(复合赋值)", case_3_2_2},
    {"3.2.3", "综合案例：温度转换计算器", case_3_2_3},
    {"3.3.1", "关系运算符：比较表达式", case_3_3_1},
    {"3.3.2", "综合案例：关系运算实际判断", case_3_3_2},
    {"3.4.1", "逻辑运算案例", case_3_4_1},
    {"3.4.2", "短路运算", case_3_4_2},
    {"3.4.3", "短路运算作用", case_3_4_3},
    {"3.4.4", "综合案例：短路避免除零/空指针", case_3_4_4},
    {"3.5.2", "三目运算符基础", case_3_5_2},
    {"3.5.3", "综合案例：三目运算实用场景", case_3_5_3},
    {"3.6",   "位运算符总览示例", case_3_6_0},
    {"3.6.1", "取反运算符~", case_3_6_1},
    {"3.6.2", "与运算符&", case_3_6_2},
    {"3.6.3", "或运算符|", case_3_6_3},
    {"3.6.4", "异或运算符^", case_3_6_4},
    {"3.6.5", "左移运算符<<", case_3_6_5},
    {"3.6.6", "右移运算符>>", case_3_6_6},
    {"3.6.7", "综合案例：位运算实际应用", case_3_6_7},
    {"3.7",   "运算符优先级", case_3_7},
    {"3.8.2", "sizeof获取数据类型大小", case_3_8_2},
    {"3.8.3", "sizeof获取变量/数组/结构体/指针大小", case_3_8_3},
    {"3.8.4", "sizeof注意事项", case_3_8_4},
    {"3.8.6", "综合案例：sizeof安全数组操作", case_3_8_6},
    {"3.9",   "其他运算符(&/*/->)", case_3_9},
};

/* ------------------------------------------------------------------ */
/* 3.1.1 自增自减运算 */
static void case_3_1_1(void) {
    printf("\n===== 3.1.1 自增自减运算 =====\n");
    /* i++ 等同于 i = i + 1; i-- 等同于 i = i - 1 */
    int i = 42;
    int j;

    j = (i++ + 10); /* 后缀: 先取 i 的旧值参与运算, i 再自增 */
    printf("j = (i++ + 10) 之后: i = %d, j = %d\n", i, j); /* i:43, j:52 */

    j = (++i + 10); /* 前缀: i 先自增, 再用新值参与运算 */
    printf("j = (++i + 10) 之后: i = %d, j = %d\n", i, j); /* i:44, j:54 */
}

/* ------------------------------------------------------------------ */
/* 3.1.2 前缀后缀区别 */
static void case_3_1_2(void) {
    printf("\n===== 3.1.2 前缀后缀区别 =====\n");
    /* 放在变量前: 先 +1/-1 再取值使用(先加再用) */
    int a = 10;
    int res = ++a;
    printf("++a: res = %d, a = %d\n", res, a);

    /* 放在变量后: 先取值用, 再 +1/-1(先用再减) */
    int b = 10;
    int res2 = b--;
    printf("b--: res2 = %d, b = %d\n", res2, b);
}

/* ------------------------------------------------------------------ */
/* 3.1.3 增减注意事项 */
static void case_3_1_3(void) {
    printf("\n===== 3.1.3 增减注意事项 =====\n");
    /* 1. 不能用于常量:
     * printf("%d\n", 10++); // 编译错误 (这行如果打开会编译失败) */
    printf("10++ 是编译错误: 自增只能作用于可修改的左值\n");

    /* 2. 不能用于表达式:
     * (a - 1)++;  ++(-a); // 编译错误 (这行如果打开会编译失败) */
    printf("(a-1)++ / ++(-a) 是编译错误: 表达式结果不是左值\n");

    /* 3. 自增自减优先级高于算术运算符 */
    int a = 10;
    /* int b = ++a * 3;  // 前缀写法 */
    int b = a-- * 3;      /* 后缀: 先用 a 的旧值 10 相乘, a 再减为 9 */
    printf("b = a-- * 3 -> b = %d, a = %d\n", b, a);

    /* 4. 不要在一个表达式中对同一变量多次 ++/--, 可读性差且不同编译系统结果不同:
     * int i = 10; int j = 5;
     * int res = i++ + ++i - --j - ++j + 3 + i--;
     * 这是未定义行为(同一表达式中对同一变量多次修改且无序列点),
     * gcc 可能得 26 或 28 等不同结果。这行如果打开会得到不可预期的值。 */
    printf("i++ + ++i - --j - ++j + 3 + i-- 是未定义行为, 已注释, 请勿这样写\n");
}

/* ------------------------------------------------------------------ */
/* 3.1.4 综合案例：自增自减运算的各种场景 */
static void case_3_1_4(void) {
    printf("\n===== 3.1.4 自增自减各种场景 =====\n");
    /* 场景1: 循环中的自增 */
    printf("for循环中的i++:\n");
    for (int i = 0; i < 5; i++) {
        printf("%d ", i);
    }
    printf("\n");

    /* 场景2: 前缀和后缀在赋值中的区别 */
    int a = 10, b = 10;
    int x = a++;  /* x=10, a=11（先用再加） */
    int y = ++b;  /* y=11, b=11（先加再用） */
    printf("后缀: x=%d, a=%d\n", x, a);
    printf("前缀: y=%d, b=%d\n", y, b);

    /* 场景3: 在printf中使用
     * printf("n=%d, n++=%d, 之后n=%d\n", n, n++, n);
     * 上面这行的行为是未定义的! 参数求值顺序不确定, 同一调用中 n 被修改又被读取。
     * 这行如果打开会得到不可预期的输出。 */
    int n = 5;
    printf("(printf参数中混用n++是未定义行为, 已注释)\n");
    /* 正确做法: 分开写 */
    printf("当前n=%d\n", n);
    n++;
    printf("自增后n=%d\n", n);
}

/* ------------------------------------------------------------------ */
/* 3.2.1 基本数学运算 */
static void case_3_2_1(void) {
    printf("\n===== 3.2.1 基本数学运算 =====\n");
    int a = 10, b = 3;
    printf("%d + %d = %d\n", a, b, a + b);
    printf("%d %% %d = %d\n", a, b, a % b);

    /* 两个整数相除, 得到的还是一个整数(整除, 丢弃小数部分) */
    float x = 6 / 4;
    printf("6 / 4 = %f (整数除法得1, 结果为 1.000000)\n", x);

    /* 至少一个运算数是浮点数, 才会进行浮点除法 */
    float y = 6.0f / 4; /* 或者写成 6 / 4.0 */
    printf("6.0 / 4 = %f\n", y);
}

/* ------------------------------------------------------------------ */
/* 3.2.2 赋值算术运算 */
static void case_3_2_2(void) {
    printf("\n===== 3.2.2 赋值算术运算 =====\n");
    /* = 赋值符, 自右向左结合 */
    int a = 2, b = 1, c = 0;

    a = a + b;
    printf("a = a + b -> a = %d\n", a);
    b = a < c; /* 关系表达式的值(0或1)赋给b */
    printf("b = a < c -> b = %d (a=%d, c=%d)\n", b, a, c);
    a = b = c = 8; /* 连续赋值, 自右向左 */
    printf("a = b = c = 8 -> a = %d, b = %d, c = %d\n", a, b, c);

    /* += -= 复合赋值符。需求: 微信钱包有 15.8 元, 发 2.9 元红包, 收 13.6 元红包 */
    double money;
    money = 15.8;
    money += 2.9; /* 等价于: money = money + 2.9; */
    printf("money = %lf\n", money);

    /* 收红包(原文注释为"发红包") */
    money -= 13.6; /* 等价于: money = money - 13.6; */
    printf("money = %lf\n", money);

    /* 其他复合赋值符 */
    int i, j;
    i = 10, j = 5;
    /* i *= j; // 等价于: i = i * j;
     * i /= j; // 等价于: i = i / j;
     * i %= j; // 等价于: i = i % j; */
    printf("i = %d\n", i);

    /* 思考: %= 右侧看做一个整体 */
    i %= j - 2; /* 等价于 i = i % (j - 2); 即 10 % 3 */
    printf("i %%= j - 2 -> i = %d\n", i);

    /* 注意: 赋值符左侧必须可修改
     * 3 += 2; // 编译错误: 赋值左操作数不是变量 (这行如果打开会编译失败) */
    printf("3 += 2 是编译错误: 赋值符左侧必须是可修改的变量\n");
}

/* ------------------------------------------------------------------ */
/* 3.2.3 综合案例：用算术运算实现温度转换计算器 */
static void case_3_2_3(void) {
    printf("\n===== 3.2.3 温度转换计算器 =====\n");
    double celsius = 36.5;

    /* 摄氏度转华氏度: F = C * 9/5 + 32 */
    double fahrenheit = celsius * 9.0 / 5.0 + 32.0;
    printf("%.1f°C = %.1f°F\n", celsius, fahrenheit);

    /* 注意整数除法的陷阱
     * 说明: 由于 celsius 是 double, celsius*9 已是浮点运算, 下面两行结果其实相同;
     * 真正的陷阱是两个 int 相除(如 9/5 得 1), 见 case_3_2_1。此处保留文档原代码。 */
    double wrong = celsius * 9 / 5 + 32;     /* 文档标注"整数除法陷阱" */
    double right = celsius * 9.0 / 5.0 + 32; /* 全浮点写法 */
    printf("错误(整数除法): %.1f°F\n", wrong);
    printf("正确(浮点除法): %.1f°F\n", right);

    /* 取模运算的应用: 判断奇偶 */
    for (int i = 1; i <= 10; i++) {
        printf("%d是%s数 ", i, (i % 2 == 0) ? "偶" : "奇");
    }
    printf("\n");

    /* 复合赋值运算 */
    int score = 60;
    score += 10;  /* 加分 */
    score -= 5;   /* 扣分 */
    score *= 2;   /* 翻倍 */
    printf("最终分数: %d\n", score);
}

/* ------------------------------------------------------------------ */
/* 3.3.1 比较表达式 */
static void case_3_3_1(void) {
    printf("\n===== 3.3.1 比较表达式 =====\n");
    int a = 12, b = 20;
    printf("a > b = %d (0表示假)\n", a > b);
    printf("a != b = %d (1表示真)\n", a != b);
    printf("20 > 12 = %d, 12 > 20 = %d\n", 20 > 12, 12 > 20);
    printf("a <= b = %d, a == 12 = %d\n", a <= b, a == 12);
}

/* ------------------------------------------------------------------ */
/* 3.3.2 综合案例：关系运算在实际判断中的应用 */
static void case_3_3_2(void) {
    printf("\n===== 3.3.2 关系运算实际判断 =====\n");
    int age = 20;
    int score = 85;

    /* 基本比较 */
    printf("age >= 18: %d\n", age >= 18);       /* 1 (真) */
    printf("score == 100: %d\n", score == 100); /* 0 (假) */

    /* 常见错误: == 写成 =
     * if (x = 3) // 这是赋值! 不是比较! 永远为真 (这行如果打开会静默引入bug,
     *            // clang 在 -Wall 下会警告 suggest parentheses) */
    int x = 5;
    if (x == 3) {
        printf("x等于3\n");
    }

    /* 浮点数比较的陷阱 */
    double a = 0.1 + 0.2;
    double b = 0.3;
    printf("0.1+0.2 == 0.3? %d\n", a == b);        /* 0 (假! 因为精度问题) */
    printf("正确比较: %d\n", fabs(a - b) < 1e-9);  /* 1 (真) */
}

/* ------------------------------------------------------------------ */
/* 3.4.1 逻辑运算案例 */
static void case_3_4_1(void) {
    printf("\n===== 3.4.1 逻辑运算案例 =====\n");
    int a = 1, b = 0;
    printf("a && b = %d (假)\n", a && b);
    printf("a || b = %d (真)\n", a || b);
    printf("!a = %d (假)\n", !a);
    printf("!b = %d (真)\n", !b);
}

/* ------------------------------------------------------------------ */
/* 3.4.2 短路运算 */
/* 安全化说明: 原文档片段中的 number 未定义，这里硬编码为 6 与 0 两个取值，
 * 分别演示右侧表达式是否被执行(除零被短路保护)。 */
static void case_3_4_2(void) {
    printf("\n===== 3.4.2 短路运算 =====\n");
    /* if (number != 0 && 12/number == 2)
     * 当左侧 number != 0 为伪时, 右侧 12/number 不会执行, 避免除零 */
    int number = 6;
    if (number != 0 && 12 / number == 2) {
        printf("number=%d: 12/number == 2 成立\n", number);
    }
    number = 0;
    if (number != 0 && 12 / number == 2) { /* 左侧为假, 右侧被短路, 不会除零 */
        printf("number=%d: 成立\n", number);
    } else {
        printf("number=%d: 左侧为假, 右侧 12/number 未执行(短路避免了除零)\n", number);
    }
}

/* ------------------------------------------------------------------ */
/* 3.4.3 短路运算作用 */
/* 改编说明: 原文档代码片段缺少分号(int c = ... 后无 ;)，这里已补上，
 * 其余逻辑与文档一致。 */
static void case_3_4_3(void) {
    printf("\n===== 3.4.3 短路运算作用 =====\n");
    int a = 5, b = 28;
    /* || 左边 a>3 很容易判断为真, 右侧 b 相关的复杂表达式不需要计算 */
    int c = (a > 3) || ((b / 7) * 4 % 2 != 0);
    printf("c = %d\n", c);

    /* 小知识: && 建议把易假的值放左边; || 建议把易真的值放左边 */
    printf("经验: && 表达式把易假的放左边, || 表达式把易真的放左边, 可提高执行效率\n");
}

/* ------------------------------------------------------------------ */
/* 3.4.4 综合案例：利用短路运算安全地进行除法和数组访问 */
static void case_3_4_4(void) {
    printf("\n===== 3.4.4 短路运算综合案例 =====\n");
    /* 短路运算避免除零错误 */
    int divisor = 0;
    int dividend = 10;
    /* 如果divisor为0, &&右边不会执行, 避免了除零 */
    if (divisor != 0 && dividend / divisor > 2) {
        printf("商大于2\n");
    } else {
        printf("除数为0或商不大于2\n");
    }

    /* 短路运算避免空指针访问 */
    int *ptr = NULL;
    if (ptr != NULL && *ptr > 0) { /* ptr为NULL时右侧被短路, 不会解引用空指针 */
        printf("值为正数\n");
    } else {
        printf("指针为空或值非正\n");
    }

    /* 逻辑运算综合: 判断闰年 */
    int year = 2024;
    /* 闰年: 能被4整除但不能被100整除, 或者能被400整除 */
    int isLeap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    printf("%d年%s闰年\n", year, isLeap ? "是" : "不是");
}

/* ------------------------------------------------------------------ */
/* 3.5.2 三目运算符 */
static void case_3_5_2(void) {
    printf("\n===== 3.5.2 三目运算符 =====\n");
    /* 语法: 表达式1 ? 表达式2 : 表达式3; 表达式2和表达式3只能有一个执行 */
    int a = 10, b = 20;
    int max = (a > b) ? a : b;
    printf("max = %d\n", max); /* 输出 20 */
}

/* ------------------------------------------------------------------ */
/* 3.5.3 综合案例：三目运算符的实用场景 */
static void case_3_5_3(void) {
    printf("\n===== 3.5.3 三目运算实用场景 =====\n");
    int a = 15, b = 28, c = 9;

    /* 求三个数中的最大值 */
    int max = (a > b) ? ((a > c) ? a : c) : ((b > c) ? b : c);
    printf("最大值: %d\n", max);

    /* 求绝对值 */
    int num = -42;
    int abs_val = (num >= 0) ? num : -num;
    printf("|%d| = %d\n", num, abs_val);

    /* 判断奇偶 */
    for (int i = 1; i <= 5; i++) {
        printf("%d是%s数\n", i, (i % 2 == 0) ? "偶" : "奇");
    }
}

/* ------------------------------------------------------------------ */
/* 3.6 位运算符总览示例(文档 3.6 章节开头的示例) */
static void case_3_6_0(void) {
    printf("\n===== 3.6 位运算符总览 =====\n");
    int a = 5, b = 3; /* 5: 0101, 3: 0011 */
    printf("a & b = %d (0001)\n", a & b);
    printf("a | b = %d (0111)\n", a | b);
    printf("a ^ b = %d (0110)\n", a ^ b);
    printf("a << 1 = %d (1010)\n", a << 1);
    printf("a >> 1 = %d (0010)\n", a >> 1);
}

/* ------------------------------------------------------------------ */
/* 3.6.1 取反运算符~ */
/* 改编说明: 原文档示例用 8 位二进制书写(10010011 -> 01101100)。
 * C 标准没有二进制字面量，~ 作用于 int 时会按 32 位取反得到负数，
 * 这里用 unsigned char 存值、按位与 0xFF 截取低 8 位，展示与文档相同的 8 位结果。 */
static void case_3_6_1(void) {
    printf("\n===== 3.6.1 取反运算符~ =====\n");
    unsigned char v = 0x93; /* 二进制 10010011 */
    unsigned char r = (unsigned char)(~v & 0xFF); /* 01101100 */
    printf("~10010011 = ");
    for (int bit = 7; bit >= 0; --bit)
        printf("%d", (r >> bit) & 1);
    printf(" (0x%02X)\n", r);
    /* ~运算符不会改变变量的值, 只是返回一个新的值 */
    printf("取反后原变量 v 仍为 0x%02X\n", v);
}

/* ------------------------------------------------------------------ */
/* 3.6.2 与运算符& */
static void case_3_6_2(void) {
    printf("\n===== 3.6.2 与运算符& =====\n");
    /* 两个位都为1才返回1 */
    unsigned char x = 0x93; /* 10010011 */
    unsigned char y = 0x3D; /* 00111101 */
    unsigned char r = (unsigned char)(x & y); /* 00010001 */
    printf("10010011 & 00111101 = 0x%02X (00010001)\n", r);

    /* & 可以与赋值运算符=结合, 简写成&= */
    int val = 3;
    val &= 0377; /* 等价于 val = val & 0377; 0377是八进制255 */
    printf("val = 3; val &= 0377 -> val = %d\n", val);
}

/* ------------------------------------------------------------------ */
/* 3.6.3 或运算符| */
static void case_3_6_3(void) {
    printf("\n===== 3.6.3 或运算符| =====\n");
    /* 只要有一个位为1就返回1 */
    unsigned char x = 0x93; /* 10010011 */
    unsigned char y = 0x3D; /* 00111101 */
    unsigned char r = (unsigned char)(x | y); /* 10111111 */
    printf("10010011 | 00111101 = 0x%02X (10111111)\n", r);

    /* | 可以与赋值运算符=结合, 简写成|= */
    int val = 3;
    val |= 0377; /* 等价于 val = val | 0377 */
    printf("val = 3; val |= 0377 -> val = %d\n", val);
}

/* ------------------------------------------------------------------ */
/* 3.6.4 异或运算符^ */
static void case_3_6_4(void) {
    printf("\n===== 3.6.4 异或运算符^ =====\n");
    /* 有且仅有一个位为1就返回1 */
    unsigned char x = 0x93; /* 10010011 */
    unsigned char y = 0x3D; /* 00111101 */
    unsigned char r = (unsigned char)(x ^ y); /* 10101110 */
    printf("10010011 ^ 00111101 = 0x%02X (10101110)\n", r);

    /* ^ 可以与赋值运算符=结合, 简写成^= */
    int val = 3;
    val ^= 0377; /* 等价于 val = val ^ 0377 */
    printf("val = 3; val ^= 0377 -> val = %d\n", val);
}

/* ------------------------------------------------------------------ */
/* 3.6.5 左移运算符<< */
/* 改编说明: 原文档以 8 位二进制展示 10001010 << 2 = 1000101000(超出8位)。
 * 这里把值提升为 unsigned int 再左移，并打印二进制，结果与文档位型一致。 */
static void case_3_6_5(void) {
    printf("\n===== 3.6.5 左移运算符<< =====\n");
    unsigned int v = 0x8A; /* 10001010 */
    unsigned int r = v << 2;
    printf("10001010 << 2 = ");
    for (int bit = 9; bit >= 0; --bit)
        printf("%d", (r >> bit) & 1);
    printf(" (%u, 十位二进制)\n", r);
    /* 左移 n 位相当于乘以 2 的 n 次方 */
    printf("0x8A << 2 = %u (等于 %u * 4)\n", r, v);

    /* << 可以与赋值运算符=结合, 简写成<<= */
    int val = 1;
    val <<= 2; /* 等价于 val = val << 2 */
    printf("val = 1; val <<= 2 -> val = %d\n", val);
}

/* ------------------------------------------------------------------ */
/* 3.6.6 右移运算符>> */
/* 改编说明: 右移建议只用于无符号整数(负数右移的实现定义行为)，这里用无符号值演示。 */
static void case_3_6_6(void) {
    printf("\n===== 3.6.6 右移运算符>> =====\n");
    unsigned char v = 0x8A; /* 10001010 */
    unsigned char r = (unsigned char)(v >> 2); /* 00100010 */
    printf("10001010 >> 2 = 0x%02X (00100010), 最低两位10被丢弃, 高位补0\n", r);
    /* 右移 n 位相当于除以 2 的 n 次方 */
    printf("0x8A >> 2 = %u (等于 %u / 4)\n", (unsigned)r, (unsigned)v);

    /* 注意: 右移最好只用于无符号整数, 负数右移结果依赖实现 */
    printf("提示: 负数右移(算术/逻辑移位)因系统而异, 避免对有符号负数右移\n");

    /* >> 可以与赋值运算符=结合, 简写成>>= */
    int val = 1;
    val >>= 2; /* 等价于 val = val >> 2 */
    printf("val = 1; val >>= 2 -> val = %d\n", val);
}

/* ------------------------------------------------------------------ */
/* 3.6.7 综合案例：位运算的实际应用 */
/* 原文档的三个工具函数，加 c03_ 前缀改为 static */
static void c03_swapXOR(int *a, int *b) {
    *a ^= *b;  /* a = a ^ b */
    *b ^= *a;  /* b = b ^ (a ^ b) = a */
    *a ^= *b;  /* a = (a ^ b) ^ a = b */
}

static int c03_isPowerOfTwo(int n) {
    return n > 0 && (n & (n - 1)) == 0;
}

static int c03_countBits(int n) {
    int count = 0;
    while (n) {
        count += n & 1;
        n >>= 1;
    }
    return count;
}

static void case_3_6_7(void) {
    printf("\n===== 3.6.7 位运算实际应用 =====\n");
    /* 用位运算交换(不需要临时变量) */
    int a = 10, b = 20;
    printf("交换前: a=%d, b=%d\n", a, b);
    c03_swapXOR(&a, &b);
    printf("交换后: a=%d, b=%d\n", a, b);

    /* 判断2的幂 */
    for (int i = 1; i <= 16; i++) {
        printf("%d %s 2的幂\n", i, c03_isPowerOfTwo(i) ? "是" : "不是");
    }

    /* 统计二进制1的个数 */
    int num = 255;
    printf("%d 的二进制有 %d 个1\n", num, c03_countBits(num));

    /* 用左移实现乘法(效率高于普通乘法) */
    int x = 5;
    printf("%d << 3 = %d (等于 %d * 8)\n", x, x << 3, x * 8);
}

/* ------------------------------------------------------------------ */
/* 3.7 运算符优先级 */
static void case_3_7(void) {
    printf("\n===== 3.7 运算符优先级 =====\n");
    int a = 10, b = 20, c = 30;
    int result = a + b * c; /* 先计算 b * c, 再计算 a + (b * c) */
    printf("a + b * c = %d\n", result); /* 输出 610 */
    printf("优先级从高到低: () > ++/-- > * / %% > + - > << >> > 关系 > 相等 > 位 > && || > ?: > 赋值\n");
}

/* ------------------------------------------------------------------ */
/* 3.8.2 获取数据类型大小 */
static void case_3_8_2(void) {
    printf("\n===== 3.8.2 sizeof获取数据类型大小 =====\n");
    printf("Size of int: %zu bytes\n", sizeof(int));
    printf("Size of float: %zu bytes\n", sizeof(float));
    printf("Size of char: %zu bytes\n", sizeof(char));
    printf("Size of double: %zu bytes\n", sizeof(double));
}

/* ------------------------------------------------------------------ */
/* 3.8.3 获取变量大小(变量/数组/结构体/指针, 原文档4个程序合并展示) */
static void case_3_8_3(void) {
    printf("\n===== 3.8.3 sizeof获取变量大小 =====\n");
    /* 基本类型变量 */
    int a = 10;
    double b = 3.14;
    char c = 'A';
    printf("Size of a: %zu bytes\n", sizeof(a));
    printf("Size of b: %zu bytes\n", sizeof(b));
    printf("Size of c: %zu bytes\n", sizeof(c));

    /* 数组 */
    int arr[10];
    printf("Size of arr: %zu bytes\n", sizeof(arr));                        /* 数组总大小 */
    printf("Size of arr[0]: %zu bytes\n", sizeof(arr[0]));                  /* 单个元素大小 */
    printf("Number of elements in arr: %zu\n", sizeof(arr) / sizeof(arr[0])); /* 元素个数 */

    /* 结构体 */
    struct Student {
        int id;
        char name[20];
        float score;
    };
    struct Student s;
    printf("Size of struct Student: %zu bytes\n", sizeof(s));

    /* 指针 */
    int *ptr;
    printf("Size of ptr: %zu bytes\n", sizeof(ptr)); /* 指针的大小 */
}

/* ------------------------------------------------------------------ */
/* 3.8.4 sizeof注意事项 */
static void case_3_8_4(void) {
    printf("\n===== 3.8.4 sizeof注意事项 =====\n");
    /* 1. sizeof 是编译时运算符, sizeof(int) 在编译时就已确定 */
    printf("sizeof(int) = %zu (编译时确定)\n", sizeof(int));

    /* 2. sizeof 与动态分配的数组: 得到的是指针大小, 不是数组大小 */
    int *arr = malloc(10 * sizeof(int));
    if (arr != NULL) {
        printf("malloc后 sizeof(arr) = %zu (是指针大小, 不是 10*4=%zu)\n",
               sizeof(arr), 10 * sizeof(int));
        free(arr);
    }

    /* 3. 结构体大小可能包含填充字节(Padding) */
    struct Padded { char c; int i; };
    printf("struct {char;int} 成员共 %zu 字节, sizeof = %zu (含填充)\n",
           sizeof(char) + sizeof(int), sizeof(struct Padded));

    /* 4. sizeof 与字符串: 得到数组大小而非字符串长度 */
    char str[] = "Hello";
    printf("sizeof(str) = %zu (包括 '\\0')\n", sizeof(str));
    printf("strlen(str) = %zu (不包括 '\\0')\n", strlen(str));
}

/* 3.8.6 综合案例使用的宏(原文档为 ARRAY_SIZE, 按规范加 C03_ 前缀) */
#define C03_ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

/* 3.8.6 综合案例：用sizeof实现安全的数组操作 */
static void case_3_8_6(void) {
    printf("\n===== 3.8.6 sizeof安全数组操作 =====\n");
    int numbers[] = {10, 20, 30, 40, 50, 60};
    int len = (int)C03_ARRAY_SIZE(numbers);

    printf("数组元素个数: %d\n", len);
    printf("数组总大小: %zu 字节\n", sizeof(numbers));
    printf("单个元素大小: %zu 字节\n", sizeof(numbers[0]));

    /* 安全遍历 */
    for (int i = 0; i < len; i++) {
        printf("numbers[%d] = %d\n", i, numbers[i]);
    }

    /* sizeof与字符串 */
    char str[] = "Hello";
    printf("\nsizeof(str) = %zu (包含'\\0')\n", sizeof(str)); /* 6 */
    printf("strlen(str) = %zu (不包含'\\0')\n", strlen(str)); /* 5 */

    /* sizeof与指针 */
    int *p = numbers;
    printf("\nsizeof(p) = %zu (指针大小，不是数组大小!)\n", sizeof(p));
    printf("sizeof(numbers) = %zu (数组大小)\n", sizeof(numbers));
}

/* ------------------------------------------------------------------ */
/* 3.9 其他运算符 */
static void case_3_9(void) {
    printf("\n===== 3.9 其他运算符(&取地址/*解引用/->成员访问) =====\n");
    int a = 10;
    int *ptr = &a; /* & 取地址 */
    printf("*ptr = %d\n", *ptr); /* * 解引用, 输出 10 */
    printf("&a = %p, ptr = %p (同一地址)\n", (void*)&a, (void*)ptr);

    /* -> 用于结构体指针成员访问, 例如: ptr->member */
    struct Point { int x; int y; } pt = {3, 4};
    struct Point *pp = &pt;
    printf("pp->x = %d, pp->y = %d\n", pp->x, pp->y);
}

/* ------------------------------------------------------------------ */
/* main() 菜单骨架 */
static void print_menu(void) {
    printf("\n========== 第 3 章 运算符 案例菜单 ==========\n");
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
