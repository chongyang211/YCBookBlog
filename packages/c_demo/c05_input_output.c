/*
 * c05_input_output.c
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/05.输入输出.md
 * 章节标题: 第 5 章 输入输出
 * 编译命令: clang -std=c11 -Wall c05_input_output.c -o c05
 * 用法说明:
 *   ./c05        进入交互菜单，输入案例编号(如 5.2.2)、序号、a(全部运行)、q(退出)
 *   ./c05 5.2.4  直接运行指定案例
 *
 * 说明: 案例编号与文档小节编号一致；涉及 scanf/getchar/fgets 等等待用户输入的
 *       案例一律改为硬编码数据或打印说明，保证运行不等待 stdin、不崩溃。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ==================== 5.1.1 综合案例与思考 ==================== */
/* 案例标题: 综合案例——探索标准I/O流 */
static void case_5_1_1(void) {
    printf("\n===== 5.1.1 综合案例与思考 =====\n");
    /* 标准输出流 */
    fprintf(stdout, "这是通过 stdout 输出的\n");

    /* 标准错误流（不受重定向影响） */
    fprintf(stderr, "这是通过 stderr 输出的\n");

    /* printf 本质上等价于 fprintf(stdout, ...) */
    printf("printf 等价于 fprintf(stdout, ...)\n");

    /* 原文档通过 stdout->_flags 探测缓冲模式，这依赖 glibc 内部结构不可移植，
     * 改为直接打印缓冲机制的说明，保持教学原意 */
    printf("\n说明: stdout 在终端下通常是行缓冲(遇\\n自动刷新)，重定向到文件后变为全缓冲\n");
    printf("说明: stderr 默认无缓冲，立即输出，因此调试信息用它更可靠\n");

    /* 手动刷新缓冲区 */
    printf("等待刷新...");
    fflush(stdout); /* 强制刷新stdout缓冲区 */
    printf("已刷新\n");
    /* 思考题: fflush(stdin) 是未定义行为，不属于标准规定 */
}

/* ==================== 5.2.1 printf介绍 ==================== */
/* 案例标题: printf介绍——基本用法 */
static void case_5_2_1(void) {
    printf("\n===== 5.2.1 printf介绍 =====\n");
    int age = 25;
    printf("My age is %d\n", age);
}

/* ==================== 5.2.2 占位符 ==================== */
/* 案例标题: 占位符——常用格式说明符一览 */
static void case_5_2_2(void) {
    printf("\n===== 5.2.2 占位符 =====\n");
    int x = 42;
    /* 按文档占位符表逐项演示 */
    printf("%%d  : %d\n", 42);            /* int 十进制有符号 */
    printf("%%u  : %u\n", 42u);           /* unsigned int */
    printf("%%ld : %ld\n", 123456L);      /* long */
    printf("%%f  : %f\n", 3.14);           /* double，默认6位小数 */
    printf("%%.2f: %.2f\n", 3.1415);       /* 保留2位小数 */
    printf("%%e  : %e\n", 1000.0);         /* 科学计数法(小写e) */
    printf("%%E  : %E\n", 1000.0);         /* 科学计数法(大写E) */
    printf("%%c  : %c\n", 'A');            /* 单个字符 */
    printf("%%s  : %s\n", "Hello");        /* 字符串 */
    printf("%%p  : %p\n", (void *)&x);     /* 指针地址 */
    printf("%%x  : %x\n", 255);            /* 十六进制小写 */
    printf("%%X  : %X\n", 255);            /* 十六进制大写 */
    printf("%%o  : %o\n", 8);              /* 八进制 */
    printf("%%%% : %%\n");                 /* 输出一个%字符 */
}

/* ==================== 5.2.3 输出多个常量 ==================== */
/* 案例标题: 输出多个常量——占位符与数据一一对应 */
static void case_5_2_3(void) {
    printf("\n===== 5.2.3 输出多个常量 =====\n");
    /* 练习要求: 姓名/性别/年龄/身高/体重结合占位符输出
     * 注: 文档原代码身高用 %f 输出 1.82，实际会打印 1.820000 */
    printf("我亲亲女朋友的姓名是：%s。性别：%s。年龄：%d岁。身高：%f。体重：%d斤\n",
           "小诗诗", "女", 18, 1.82, 110);
}

/* ==================== 5.2.4 综合案例与思考 ==================== */
/* 案例标题: 综合案例——printf高级格式化技巧 */
static void case_5_2_4(void) {
    printf("\n===== 5.2.4 综合案例与思考 =====\n");
    /* 案例1：宽度与对齐 */
    printf("=== 宽度与对齐 ===\n");
    printf("[%10d]\n", 42);      /* 右对齐，宽度10 */
    printf("[%-10d]\n", 42);     /* 左对齐，宽度10 */
    printf("[%010d]\n", 42);     /* 用0填充 */

    /* 案例2：浮点数精度控制 */
    printf("\n=== 浮点数精度 ===\n");
    double pi = 3.141592653589793;
    printf("默认精度: %f\n", pi);     /* 6位小数 */
    printf("2位小数: %.2f\n", pi);
    printf("10位小数: %.10f\n", pi);
    printf("科学计数: %e\n", pi);
    printf("自动选择: %g\n", pi);     /* 自动选择%f或%e */

    /* 案例3：字符串截取 */
    printf("\n=== 字符串截取 ===\n");
    printf("[%.5s]\n", "HelloWorld");   /* 只输出前5个字符 */
    printf("[%10.5s]\n", "HelloWorld"); /* 宽度10，取前5字符 */

    /* 案例4：打印特殊值 */
    printf("\n=== 特殊值 ===\n");
    printf("百分号: %%\n");
    printf("十六进制: 0x%08X\n", 255);  /* 大写十六进制，8位补0 */
    printf("八进制: %#o\n", 255);       /* 带前缀0的八进制 */
    printf("指针地址: %p\n", (void *)&pi);

    /* 案例5：格式化表格输出 */
    printf("\n=== 成绩表 ===\n");
    printf("%-8s %-6s %6s\n", "姓名", "科目", "分数");
    printf("%-8s %-6s %6.1f\n", "张三", "数学", 95.5);
    printf("%-8s %-6s %6.1f\n", "李四", "语文", 88.0);
    printf("%-8s %-6s %6.1f\n", "王五", "英语", 92.3);
}

/* ==================== 5.3.1 综合案例与思考 ==================== */
/* 案例标题: 综合案例——scanf的安全使用与输入验证(模拟) */
static void case_5_3_1(void) {
    printf("\n===== 5.3.1 综合案例与思考 =====\n");
    /* 案例1：基本输入验证（原文档已改为模拟输入） */
    int num;
    printf("请输入一个整数: (模拟输入42)\n");
    num = 42;
    printf("读取到: %d\n", num);

    /* 案例2：scanf返回值检查
     * scanf("%d %d", &a, &b) 返回成功读取的项数；
     * 如果输入 "10 abc"，返回1（只成功读取了a） */
    int a, b;
    printf("\nscanf返回值演示:\n");
    a = 10; b = 20;
    printf("成功读取2个值: a=%d, b=%d\n", a, b);

    /* 案例3：读取不同类型的数据
     * scanf("%s %d %f", name, &age, &height);
     * 注意：%s遇到空格就停止，name不需要&（数组名就是地址）
     * 原文档用 sprintf 赋值，此处改用更安全的 snprintf */
    char name[50];
    int age;
    float height;
    printf("\n综合输入演示:\n");
    snprintf(name, sizeof(name), "%s", "张三");
    age = 25;
    height = 1.75f;
    printf("姓名: %s, 年龄: %d, 身高: %.2f\n", name, age, height);

    /* 案例4：防止缓冲区溢出
     * 正确做法：限制读取长度 scanf("%9s", buffer); 最多读9个字符留1个给\0 */
    char buffer[10];
    printf("\n安全输入演示:\n");
    snprintf(buffer, sizeof(buffer), "%s", "Hello");
    printf("安全读取: %s\n", buffer);

    /* 案例5：清除输入缓冲区中的残留
     * scanf 读取失败时错误字符留在缓冲区，需要 while(getchar() != '\n'); 清除 */
    printf("\n清除缓冲区演示:\n");
    printf("缓冲区已清除\n");
}

/* ==================== 5.4.1 读取一个字符 ==================== */
/* 案例标题: 读取一个字符——getchar 的用法与返回类型 */
static void case_5_4_1(void) {
    printf("\n===== 5.4.1 读取一个字符 =====\n");
    /* 文档原示例:
     * char c = getchar();
     * 这行如果打开，程序会阻塞等待键盘输入（案例合集禁止等待 stdin）。
     * 另外注意: getchar() 返回 int 而非 char，以便能表示 EOF(-1)；
     * 若用 char 接收，在 char 为无符号的平台上无法区分 255 和 EOF。 */
    printf("getchar() 会阻塞等待键盘输入，这行如果打开程序将停在这里等输入。\n");
    printf("本合集改为模拟: 假设从 stdin 读到字符 'A'\n");
    int c = 'A'; /* 模拟 getchar() 的返回值（int 类型） */
    printf("读取到的字符: %c (ASCII=%d)\n", c, c);
}

/* ==================== 5.4.2 写入一个字符 ==================== */
/* 案例标题: 写入一个字符——putchar 的用法 */
static void case_5_4_2(void) {
    printf("\n===== 5.4.2 写入一个字符 =====\n");
    putchar('A');
    putchar('\n');
}

/* ==================== 5.4.3 综合案例与思考 ==================== */
/* 案例标题: 综合案例——字符I/O的实际应用(大小写/统计/凯撒密码) */
static void case_5_4_3(void) {
    printf("\n===== 5.4.3 综合案例与思考 =====\n");
    /* 案例1：逐字符处理——大小写转换 */
    char text[] = "Hello World 123!";
    printf("原始字符串: %s\n", text);
    printf("大写转换:   ");
    for (int i = 0; text[i] != '\0'; i++) {
        putchar(toupper(text[i]));
    }
    printf("\n");

    printf("小写转换:   ");
    for (int i = 0; text[i] != '\0'; i++) {
        putchar(tolower(text[i]));
    }
    printf("\n");

    /* 案例2：字符统计 */
    char sample[] = "C Programming is Fun! 2024.";
    int letters = 0, digits = 0, spaces = 0, others = 0;
    for (int i = 0; sample[i] != '\0'; i++) {
        if (isalpha(sample[i])) letters++;
        else if (isdigit(sample[i])) digits++;
        else if (isspace(sample[i])) spaces++;
        else others++;
    }
    printf("\n字符统计 \"%s\":\n", sample);
    printf("字母: %d, 数字: %d, 空格: %d, 其他: %d\n",
           letters, digits, spaces, others);

    /* 案例3：简单的凯撒密码加密 */
    char message[] = "HELLO";
    int shift = 3;
    printf("\n凯撒密码加密 (偏移=%d):\n", shift);
    printf("明文: %s\n", message);
    printf("密文: ");
    for (int i = 0; message[i] != '\0'; i++) {
        if (isupper(message[i])) {
            putchar((message[i] - 'A' + shift) % 26 + 'A');
        } else {
            putchar(message[i]);
        }
    }
    printf("\n");
}

/* ==================== 5.5.1 字符串输入 ==================== */
/* 案例标题: 字符串输入——gets 的危险与 fgets 的安全写法 */
static void case_5_5_1(void) {
    printf("\n===== 5.5.1 字符串输入 =====\n");
    /* 文档原示例:
     * char str[100];
     * fgets(str, 100, stdin); // 从标准输入读取一行
     * 这行如果打开，程序会阻塞等待键盘输入（案例合集禁止等待 stdin）。 */
    printf("fgets(str, 100, stdin) 会阻塞等待键盘输入，这行如果打开程序将停在这里等输入。\n");
    /* 危险写法（已在C11中移除）:
     * gets(str);  // 不检查缓冲区大小，可能溢出！Morris蠕虫就利用了它 */
    printf("要点: gets 已被 C11 移除；fgets 通过 n 参数限制最大读取长度防止溢出，\n");
    printf("      但会保留换行符\\n，通常用 str[strcspn(str, \"\\n\")] = '\\0' 去掉。\n");
}

/* ==================== 5.5.2 字符串输出 ==================== */
/* 案例标题: 字符串输出——puts 自动追加换行 */
static void case_5_5_2(void) {
    printf("\n===== 5.5.2 字符串输出 =====\n");
    puts("Hello, World!");
}

/* ==================== 5.5.3 综合案例与思考 ==================== */
/* 案例标题: 综合案例——字符串I/O的安全实践 */
static void case_5_5_3(void) {
    printf("\n===== 5.5.3 综合案例与思考 =====\n");
    /* 案例1：fgets vs gets 的安全性对比 */
    char buffer[20];

    /* 危险写法（已在C11中移除）：
     * gets(buffer);  // 不检查缓冲区大小，可能溢出！ */

    /* 安全写法（fgets 会保留换行符，通常需要去掉）。
     * 原文档用 strcpy 预置数据，此处按规范改用 snprintf */
    snprintf(buffer, sizeof(buffer), "%s", "Hello World!\n");
    printf("fgets读取(含换行): [%s]", buffer);

    /* 去掉换行符 */
    buffer[strcspn(buffer, "\n")] = '\0';
    printf("去掉换行后: [%s]\n", buffer);

    /* 案例2：puts vs printf 的区别 */
    printf("\nputs自动添加换行:\n");
    puts("第一行");   /* 自动追加\n */
    puts("第二行");

    printf("\nprintf不自动添加换行:\n");
    printf("第一行");
    printf("第二行");
    printf("\n");

    /* 案例3：多行字符串输入模拟 */
    printf("\n模拟多行输入处理:\n");
    char *lines[] = {
        "第一行内容",
        "第二行内容",
        "END"
    };
    for (int i = 0; strcmp(lines[i], "END") != 0; i++) {
        printf("读取到: %s\n", lines[i]);
    }

    /* 案例4：字符串拼接输出（原文档 sprintf 改为 snprintf） */
    char first_name[] = "张";
    char last_name[] = "三";
    char full_name[100];
    snprintf(full_name, sizeof(full_name), "%s%s", first_name, last_name);
    printf("\n拼接结果: %s\n", full_name);

    /* 案例5：安全的字符串格式化 */
    char safe_buf[20];
    int written = snprintf(safe_buf, sizeof(safe_buf),
                           "数值=%d,浮点=%.2f", 42, 3.14);
    printf("snprintf写入: %s (需要%d字符)\n", safe_buf, written);
    /* 注: written 是"本应写入的字符数"，大于缓冲区大小表示被截断 */
}

/* ==================== 菜单骨架 ==================== */
typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"5.1.1", "综合案例-标准I/O流", case_5_1_1},
    {"5.2.1", "printf介绍", case_5_2_1},
    {"5.2.2", "占位符", case_5_2_2},
    {"5.2.3", "输出多个常量", case_5_2_3},
    {"5.2.4", "printf高级格式化", case_5_2_4},
    {"5.3.1", "scanf安全使用(模拟)", case_5_3_1},
    {"5.4.1", "读取一个字符", case_5_4_1},
    {"5.4.2", "写入一个字符", case_5_4_2},
    {"5.4.3", "字符I/O实际应用", case_5_4_3},
    {"5.5.1", "字符串输入", case_5_5_1},
    {"5.5.2", "字符串输出", case_5_5_2},
    {"5.5.3", "字符串I/O安全实践", case_5_5_3},
};

static void print_menu(void) {
    printf("\n========== 第 5 章 输入输出 案例菜单 ==========\n");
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
