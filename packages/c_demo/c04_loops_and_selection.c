/*
 * c04_loops_and_selection.c
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/04.循环和选择.md
 * 章节标题: 第 4 章 循环和选择
 * 编译命令: clang -std=c11 -Wall c04_loops_and_selection.c -o c04
 * 用法说明:
 *   ./c04        进入交互菜单，输入案例编号(如 4.2.1)、序号、a(全部运行)、q(退出)
 *   ./c04 4.2.1  直接运行指定案例
 *
 * 说明: 案例编号与文档小节编号一致；需要用户输入的案例一律改为硬编码数据，
 *       保证运行过程不等待 stdin、不崩溃。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==================== 4.2.1 if语句 ==================== */
/* 案例标题: if语句——条件为真时执行代码块 */
static void case_4_2_1(void) {
    printf("\n===== 4.2.1 if语句 =====\n");
    int age = 18;
    if (age >= 18) {
        printf("You are an adult.\n");
    }
}

/* ==================== 4.2.2 if-else语句 ==================== */
/* 案例标题: if-else语句——二选一分支 */
static void case_4_2_2(void) {
    printf("\n===== 4.2.2 if-else语句 =====\n");
    int age = 16;
    if (age >= 18) {
        printf("You are an adult.\n");
    } else {
        printf("You are a minor.\n");
    }
}

/* ==================== 4.2.3 多条件语句 ==================== */
/* 案例标题: if-else if-else 多条件分支（成绩等级） */
static void case_4_2_3(void) {
    printf("\n===== 4.2.3 多条件语句 =====\n");
    int score = 85;
    if (score >= 90) {
        printf("Grade: A\n");
    } else if (score >= 80) {
        printf("Grade: B\n");
    } else if (score >= 70) {
        printf("Grade: C\n");
    } else {
        printf("Grade: F\n");
    }
}

/* ==================== 4.2.4 switch语句 ==================== */
/* 案例标题: switch语句——离散值匹配（星期几） */
static void case_4_2_4(void) {
    printf("\n===== 4.2.4 switch语句 =====\n");
    int day = 3;
    switch (day) {
        case 1:
            printf("Monday\n");
            break;
        case 2:
            printf("Tuesday\n");
            break;
        case 3:
            printf("Wednesday\n");
            break;
        default:
            printf("Invalid day\n");
    }
    /* 文档注意事项: 忘写 break 会"贯穿"到下一个 case，default 可选 */
}

/* ==================== 4.2.5 嵌套选择结构 ==================== */
/* 案例标题: 嵌套选择结构——年龄与性别的组合判断 */
static void case_4_2_5(void) {
    printf("\n===== 4.2.5 嵌套选择结构 =====\n");
    int age = 20;
    char gender = 'M';

    if (age >= 18) {
        if (gender == 'M') {
            printf("Adult male\n");
        } else {
            printf("Adult female\n");
        }
    } else {
        printf("Minor\n");
    }
}

/* ==================== 4.2.6 三元运算符 ==================== */
/* 案例标题: 三元运算符——简化的选择结构 */
static void case_4_2_6(void) {
    printf("\n===== 4.2.6 三元运算符 =====\n");
    int age = 20;
    char *status = (age >= 18) ? "Adult" : "Minor";
    printf("%s\n", status);
}

/* ==================== 4.2.8 综合示例 ==================== */
/* 案例标题: 综合示例——成绩等级(if-else 与 switch 双实现) */
static void case_4_2_8(void) {
    printf("\n===== 4.2.8 综合示例 =====\n");
    int score = 85; /* 原文档用 scanf 读取，案例合集禁止等待输入，改为硬编码 */
    printf("Enter your score: (硬编码为 %d)\n", score);

    if (score >= 90) {
        printf("Grade: A\n");
    } else if (score >= 80) {
        printf("Grade: B\n");
    } else if (score >= 70) {
        printf("Grade: C\n");
    } else if (score >= 60) {
        printf("Grade: D\n");
    } else {
        printf("Grade: F\n");
    }

    char grade;
    switch (score / 10) {
        case 10:
        case 9:
            grade = 'A';
            break;
        case 8:
            grade = 'B';
            break;
        case 7:
            grade = 'C';
            break;
        case 6:
            grade = 'D';
            break;
        default:
            grade = 'F';
    }
    printf("Grade: %c\n", grade);
}

/* ==================== 4.2.9 综合案例与思考 ==================== */
/* 案例标题: 综合案例——用选择结构实现一个简单的计算器 */
static void case_4_2_9(void) {
    printf("\n===== 4.2.9 综合案例与思考 =====\n");
    /* 原文档用 scanf 读取表达式，此处改为对硬编码字符串用 sscanf 解析 */
    const char *exprs[] = { "3.5 + 2.1", "10 - 4.2", "6 * 7", "8 / 0", "5 % 2" };
    for (int e = 0; e < 5; e++) {
        double num1, num2;
        char operator;
        printf("输入表达式 (如 3.5 + 2.1): %s\n", exprs[e]);
        if (sscanf(exprs[e], "%lf %c %lf", &num1, &operator, &num2) != 3) {
            printf("解析失败\n");
            continue;
        }
        switch (operator) {
            case '+':
                printf("%.2f + %.2f = %.2f\n", num1, num2, num1 + num2);
                break;
            case '-':
                printf("%.2f - %.2f = %.2f\n", num1, num2, num1 - num2);
                break;
            case '*':
                printf("%.2f * %.2f = %.2f\n", num1, num2, num1 * num2);
                break;
            case '/':
                if (num2 != 0) {
                    printf("%.2f / %.2f = %.2f\n", num1, num2, num1 / num2);
                } else {
                    printf("错误: 除数不能为0!\n");
                }
                break;
            default:
                printf("不支持的运算符: %c\n", operator);
        }
    }
    /* 思考题: switch 忘写 break 会贯穿；if-else 适合范围判断，switch 适合离散值；
       switch 表达式必须为整型/字符型，浮点与字符串无法构造跳转表 */
}

/* ==================== 4.3.1 for循环 ==================== */
/* 案例标题: for循环——已知次数的重复执行 */
static void case_4_3_1(void) {
    printf("\n===== 4.3.1 for循环 =====\n");
    for (int i = 0; i < 5; i++) {
        printf("%d ", i);
    }
    printf("\n"); /* 输出: 0 1 2 3 4 */
}

/* ==================== 4.3.2 while循环 ==================== */
/* 案例标题: while循环——条件驱动的重复执行 */
static void case_4_3_2(void) {
    printf("\n===== 4.3.2 while循环 =====\n");
    int i = 0;
    while (i < 5) {
        printf("%d ", i);
        i++;
    }
    printf("\n"); /* 输出: 0 1 2 3 4 */
}

/* ==================== 4.3.3 do-while循环 ==================== */
/* 案例标题: do-while循环——至少执行一次 */
static void case_4_3_3(void) {
    printf("\n===== 4.3.3 do-while循环 =====\n");
    int i = 0;
    do {
        printf("%d ", i);
        i++;
    } while (i < 5);
    printf("\n"); /* 输出: 0 1 2 3 4 */
}

/* ==================== 4.3.4 嵌套循环 ==================== */
/* 案例标题: 嵌套循环——双重循环打印坐标 */
static void case_4_3_4(void) {
    printf("\n===== 4.3.4 嵌套循环 =====\n");
    for (int i = 1; i <= 3; i++) {
        for (int j = 1; j <= 3; j++) {
            printf("(%d, %d) ", i, j);
        }
        printf("\n");
    }
}

/* ==================== 4.3.5 无限循环 ==================== */
/* 案例标题: 无限循环——while(1) 的写法与安全演示 */
static void case_4_3_5(void) {
    printf("\n===== 4.3.5 无限循环 =====\n");
    /* 文档原示例:
     * while (1) {
     *     printf("This is an infinite loop.\n");
     * }
     * 这行如果直接打开，程序会永远打印下去无法停止(死循环)。
     * 此处改为受限次数演示，用 break 结束，保证程序可正常返回。 */
    printf("文档原例 while(1) 会无限打印，这行如果打开程序将永远循环无法退出。\n");
    int count = 0;
    while (1) {
        count++;
        printf("This is an infinite loop. (第%d次)\n", count);
        if (count >= 3) {
            printf("演示结束，用 break 提前退出死循环。\n");
            break;
        }
    }
}

/* ==================== 4.3.7 综合案例与思考 ==================== */
/* 案例标题: 综合案例——用循环实现经典算法(求和/猜数字/乘法表/do-while) */
static void case_4_3_7(void) {
    printf("\n===== 4.3.7 综合案例与思考 =====\n");
    /* 案例1：求1~100的和（for循环） */
    int sum = 0;
    for (int i = 1; i <= 100; i++) {
        sum += i;
    }
    printf("1~100的和: %d\n", sum); /* 5050 */

    /* 案例2：猜数字游戏（while循环），原文档即用硬编码数组模拟猜测过程 */
    int secret = 42;
    int guess = 0;
    int attempts = 0;
    printf("\n猜数字游戏(1-100)，答案是42:\n");
    int guesses[] = {50, 25, 40, 45, 42};
    int idx = 0;
    while (guess != secret && idx < 5) {
        guess = guesses[idx++];
        attempts++;
        if (guess > secret) {
            printf("猜 %d - 太大了!\n", guess);
        } else if (guess < secret) {
            printf("猜 %d - 太小了!\n", guess);
        } else {
            printf("猜 %d - 恭喜，猜对了! 用了%d次\n", guess, attempts);
        }
    }

    /* 案例3：打印九九乘法表（嵌套循环） */
    printf("\n九九乘法表:\n");
    for (int i = 1; i <= 9; i++) {
        for (int j = 1; j <= i; j++) {
            printf("%d*%d=%-4d", j, i, i * j);
        }
        printf("\n");
    }

    /* 案例4：do-while确保至少执行一次（原文档已用硬编码模拟输入） */
    int input;
    do {
        input = 3; /* 模拟输入 */
        printf("\n输入的值: %d (do-while至少执行一次)\n", input);
    } while (input < 0);
}

/* ==================== 4.4.1 break语句 ==================== */
/* 案例标题: break语句——立即退出循环 */
static void case_4_4_1(void) {
    printf("\n===== 4.4.1 break语句 =====\n");
    for (int i = 0; i < 10; i++) {
        if (i == 5) {
            break;
        }
        printf("%d ", i);
    }
    printf("\n"); /* 输出: 0 1 2 3 4 */
}

/* ==================== 4.4.2 continue语句 ==================== */
/* 案例标题: continue语句——跳过本次循环剩余部分 */
static void case_4_4_2(void) {
    printf("\n===== 4.4.2 continue语句 =====\n");
    for (int i = 0; i < 5; i++) {
        if (i == 2) {
            continue;
        }
        printf("%d ", i);
    }
    printf("\n"); /* 输出: 0 1 3 4 */
}

/* ==================== 4.4.3 goto语句 ==================== */
/* 案例标题: goto语句——跳出多层嵌套循环与错误清理 */
static void case_4_4_3(void) {
    printf("\n===== 4.4.3 goto语句 =====\n");
    /* 示例1：跳出多层嵌套循环（与文档一致） */
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            if (i == 2 && j == 3) {
                goto end_loops;
            }
            printf("(%d,%d) ", i, j);
        }
        printf("\n");
    }
end_loops:
    printf("\n跳出多层循环，在i=2,j=3处退出\n");

    /* 示例2：错误处理中的资源清理（与文档一致，fopen 失败会走 cleanup 路径） */
    FILE *file = fopen("test.txt", "r");
    if (file == NULL) goto cleanup;

    int *buffer = (int *)malloc(100 * sizeof(int));
    if (buffer == NULL) {
        fclose(file);
        goto cleanup_file;
    }

    /* 正常处理逻辑... */
    printf("资源分配成功\n");

    free(buffer);
    fclose(file);
    return;

cleanup_file:
cleanup:
    printf("资源分配失败，已清理\n");
}

/* ==================== 4.4.4 综合案例与思考 ==================== */
/* 案例标题: 综合案例——break/continue/goto 的综合运用 */
static void case_4_4_4(void) {
    printf("\n===== 4.4.4 综合案例与思考 =====\n");
    /* 案例1：break跳出循环 - 查找第一个能被7整除的数 */
    printf("案例1：查找1~100中第一个能被7整除的数\n");
    for (int i = 1; i <= 100; i++) {
        if (i % 7 == 0) {
            printf("找到: %d\n", i);
            break;
        }
    }

    /* 案例2：continue跳过 - 打印1~20中的奇数 */
    printf("\n案例2：1~20中的奇数: ");
    for (int i = 1; i <= 20; i++) {
        if (i % 2 == 0) {
            continue;
        }
        printf("%d ", i);
    }
    printf("\n");

    /* 案例3：break跳出内层循环 - 查找素数 */
    printf("\n案例3：2~50中的素数: ");
    for (int i = 2; i <= 50; i++) {
        int is_prime = 1;
        for (int j = 2; j * j <= i; j++) {
            if (i % j == 0) {
                is_prime = 0;
                break; /* 只跳出内层循环 */
            }
        }
        if (is_prime) {
            printf("%d ", i);
        }
    }
    printf("\n");

    /* 案例4：goto跳出多层嵌套 - 在二维数组中查找目标值 */
    printf("\n案例4：在矩阵中查找目标值25\n");
    int matrix[5][5];
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 5; j++)
            matrix[i][j] = i * 10 + j * 3;

    int target = 25;
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            if (matrix[i][j] == target) {
                printf("找到 %d 在位置 [%d][%d]\n", target, i, j);
                goto found;
            }
        }
    }
    printf("未找到 %d\n", target);
found:

    /* 案例5：综合运用 - 模拟密码验证（最多3次机会，硬编码模拟输入） */
    printf("\n案例5：密码验证（模拟）\n");
    int correct_pin = 1234;
    int pins[] = {1111, 5678, 1234}; /* 模拟输入 */
    int max_attempts = 3;
    for (int i = 0; i < max_attempts; i++) {
        printf("第%d次尝试: %d ", i + 1, pins[i]);
        if (pins[i] == correct_pin) {
            printf("- 验证成功!\n");
            break;
        }
        printf("- 密码错误\n");
        if (i == max_attempts - 1) {
            printf("已达最大尝试次数，账户锁定!\n");
        }
    }
}

/* ==================== 菜单骨架 ==================== */
typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"4.2.1", "if语句", case_4_2_1},
    {"4.2.2", "if-else语句", case_4_2_2},
    {"4.2.3", "多条件语句", case_4_2_3},
    {"4.2.4", "switch语句", case_4_2_4},
    {"4.2.5", "嵌套选择结构", case_4_2_5},
    {"4.2.6", "三元运算符", case_4_2_6},
    {"4.2.8", "综合示例-成绩等级", case_4_2_8},
    {"4.2.9", "综合案例-简单计算器", case_4_2_9},
    {"4.3.1", "for循环", case_4_3_1},
    {"4.3.2", "while循环", case_4_3_2},
    {"4.3.3", "do-while循环", case_4_3_3},
    {"4.3.4", "嵌套循环", case_4_3_4},
    {"4.3.5", "无限循环", case_4_3_5},
    {"4.3.7", "综合案例-经典算法", case_4_3_7},
    {"4.4.1", "break语句", case_4_4_1},
    {"4.4.2", "continue语句", case_4_4_2},
    {"4.4.3", "goto语句", case_4_4_3},
    {"4.4.4", "综合案例-流程控制", case_4_4_4},
};

static void print_menu(void) {
    printf("\n========== 第 4 章 循环和选择 案例菜单 ==========\n");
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
