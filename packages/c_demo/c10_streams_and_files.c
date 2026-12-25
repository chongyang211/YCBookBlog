/*
 * c10_streams_and_files.c —— 《10.流与文件》配套可调试案例合集
 *
 * 来源文档: website/09.CodeX/01.C语言入门精通/01.入门教程/10.流与文件.md
 * 章节标题: 流与文件
 *
 * 编译命令: clang -std=c11 -Wall c10_streams_and_files.c -o c10
 * 用法说明:
 *   ./c10        进入交互菜单
 *   ./c10 10.3.7 直接运行指定案例（按文档小节号匹配）
 *
 * 说明: 本文件所有临时文件都写在 /tmp/c_demo_tmp/ 下，案例结束前 remove 删除；
 *       不等待任何用户输入，可安全用「a」全量运行。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 临时目录与文件名（固定唯一，避免与其他案例冲突） */
#define C10_TMP_DIR "/tmp/c_demo_tmp"
#define C10_DEMO_TXT C10_TMP_DIR "/c10_demo.txt"
#define C10_EXAMPLE_TXT C10_TMP_DIR "/c10_example.txt"
#define C10_DATA_BIN C10_TMP_DIR "/c10_data.bin"

/* ===================== 案例函数声明 ===================== */
static void case_10_1_4(void);
static void case_10_3_1(void);
static void case_10_3_2(void);
static void case_10_3_3(void);
static void case_10_3_4(void);
static void case_10_3_5(void);
static void case_10_3_6(void);
static void case_10_3_7(void);
static void case_10_5_1(void);
static void case_10_5_2(void);

/* ===================== 案例 10.1.4 综合案例：理解流和缓冲机制 ===================== */
static void case_10_1_4(void) {
    printf("\n===== 10.1.4 综合案例：理解流和缓冲机制 =====\n");
    /* 案例1：三种标准流的使用 */
    printf("这是stdout输出\n");         /* 标准输出 */
    fprintf(stderr, "这是stderr输出\n"); /* 标准错误 */

    /* 案例2：输出重定向演示说明 */
    printf("\n=== 重定向说明 ===\n");
    printf("执行: ./program > out.txt 2> err.txt\n");
    printf("stdout的内容会写入out.txt\n");
    printf("stderr的内容会写入err.txt\n");

    /* 案例3：缓冲区的影响 */
    printf("\n=== 缓冲区演示 ===\n");
    printf("行缓冲(带\\n)"); /* 不带\n可能不会立即显示 */
    printf(" -> ");
    printf("已输出\n"); /* \n触发刷新 */

    /* 手动刷新 */
    printf("手动刷新:");
    fflush(stdout); /* 强制刷新 */
    printf(" 完成\n");

    /* 案例4：设置缓冲模式 */
    /* setvbuf(stdout, NULL, _IONBF, 0);  // 无缓冲 */
    /* setvbuf(stdout, NULL, _IOLBF, 0);  // 行缓冲 */
    /* setvbuf(stdout, NULL, _IOFBF, 1024); // 全缓冲(1KB) */
    printf("缓冲模式: _IONBF(无), _IOLBF(行), _IOFBF(全)\n");

    /* 思考题（文档原文）：
     * 1. 为什么 stderr 默认是无缓冲的？
     * 2. printf 在管道中和在终端中的缓冲行为有什么不同？
     * 3. setvbuf 和 setbuf 有什么区别？ */
}

/* ===================== 案例 10.3.1 打开文件 ===================== */
static void case_10_3_1(void) {
    printf("\n===== 10.3.1 打开文件 =====\n");
    /* FILE *fopen(const char *filename, const char *mode);
     * mode 如 "r"(只读)、"w"(只写)、"a"(追加)、"rb"(二进制只读)等。 */

    /* 演示1：打开不存在的文件，fopen 返回 NULL */
    FILE *file = fopen(C10_TMP_DIR "/c10_no_such_file.txt", "r");
    if (file == NULL) {
        perror("Failed to open file"); /* 打印具体错误信息 */
        printf("打开不存在的文件返回 NULL，这就是必须判空的原因。\n");
    }

    /* 演示2：先创建文件再打开，fopen 成功 */
    system("mkdir -p " C10_TMP_DIR); /* 忽略目录创建失败的情况 */
    file = fopen(C10_DEMO_TXT, "w");
    if (file == NULL) {
        perror("Failed to open file");
        return;
    }
    fprintf(file, "Hello\n");
    fclose(file);

    file = fopen(C10_DEMO_TXT, "r");
    if (file == NULL) {
        perror("Failed to open file");
        return;
    }
    printf("成功打开 %s，fp=%p\n", C10_DEMO_TXT, (void *)file);
    fclose(file);
    remove(C10_DEMO_TXT);
}

/* ===================== 案例 10.3.2 关闭文件 ===================== */
static void case_10_3_2(void) {
    printf("\n===== 10.3.2 关闭文件 =====\n");
    /* int fclose(FILE *stream);
     * fclose 会刷新缓冲区并释放资源，忘记 fclose 会导致数据丢失和描述符泄漏。 */
    system("mkdir -p " C10_TMP_DIR);
    FILE *file = fopen(C10_DEMO_TXT, "w");
    if (file == NULL) {
        perror("Failed to open file");
        return;
    }
    fprintf(file, " fclose 前写入的数据\n");
    int ret = fclose(file); /* 关闭文件（此时缓冲区数据才真正落盘） */
    file = NULL;
    printf("fclose 返回 %d（0 表示成功）\n", ret);

    /* 重新读回验证内容确实写入 */
    file = fopen(C10_DEMO_TXT, "r");
    if (file != NULL) {
        char buf[128];
        while (fgets(buf, sizeof(buf), file) != NULL) {
            printf("读回:%s", buf);
        }
        fclose(file);
    }
    remove(C10_DEMO_TXT);
}

/* ===================== 案例 10.3.3 读取文件 ===================== */
static void case_10_3_3(void) {
    printf("\n===== 10.3.3 读取文件 =====\n");
    /* 字符读取 fgetc、行读取 fgets、格式化读取 fscanf */
    system("mkdir -p " C10_TMP_DIR);

    /* 先准备一个示例文件 */
    FILE *file = fopen(C10_DEMO_TXT, "w");
    if (file == NULL) { perror("Failed to open file"); return; }
    fprintf(file, "C语言 100 95.5\n流与文件 200 88.0\n");
    fclose(file);

    printf("--- fgetc 逐字符读取 ---\n");
    file = fopen(C10_DEMO_TXT, "r");
    if (file == NULL) { perror("Failed to open file"); return; }
    int ch;
    int count = 0;
    while ((ch = fgetc(file)) != EOF && count < 10) {
        putchar(ch);
        count++;
    }
    printf("...(仅演示前10个字符)\n");
    fclose(file);

    printf("--- fgets 按行读取 ---\n");
    file = fopen(C10_DEMO_TXT, "r");
    if (file == NULL) { perror("Failed to open file"); return; }
    char buffer[100];
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        printf("%s", buffer);
    }
    fclose(file);

    printf("--- fscanf 格式化读取 ---\n");
    file = fopen(C10_DEMO_TXT, "r");
    if (file == NULL) { perror("Failed to open file"); return; }
    char name[32];
    int num;
    float score;
    while (fscanf(file, "%31s %d %f", name, &num, &score) == 3) {
        printf("name=%s num=%d score=%.1f\n", name, num, score);
    }
    fclose(file);

    remove(C10_DEMO_TXT);
}

/* ===================== 案例 10.3.4 写入文件 ===================== */
static void case_10_3_4(void) {
    printf("\n===== 10.3.4 写入文件 =====\n");
    /* 字符写入 fputc、行写入 fputs、格式化写入 fprintf */
    system("mkdir -p " C10_TMP_DIR);
    FILE *file = fopen(C10_DEMO_TXT, "w");
    if (file == NULL) { perror("Failed to open file"); return; }

    /* fputc：逐字符写入 "ABC" */
    fputc('A', file);
    fputc('B', file);
    fputc('C', file);
    fputc('\n', file);

    /* fputs：写入一行 */
    fputs("这行由 fputs 写入\n", file);

    /* fprintf：格式化写入 */
    fprintf(file, "Hello, World!\n");
    fprintf(file, "分数: %d\n", 95);

    fclose(file);

    /* 读回验证 */
    file = fopen(C10_DEMO_TXT, "r");
    if (file == NULL) { perror("Failed to open file"); return; }
    char buffer[100];
    printf("读回文件内容:\n");
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        printf("  %s", buffer);
    }
    fclose(file);

    remove(C10_DEMO_TXT);
}

/* ===================== 案例 10.3.5 二进制文件操作 ===================== */
static void case_10_3_5(void) {
    printf("\n===== 10.3.5 二进制文件操作 =====\n");
    /* 读取二进制数据 fread、写入二进制数据 fwrite */
    system("mkdir -p " C10_TMP_DIR);
    FILE *file = fopen(C10_DATA_BIN, "wb");
    if (file == NULL) { perror("Failed to open file"); return; }

    int data[5] = {10, 20, 30, 40, 50};
    size_t written = fwrite(data, sizeof(int), 5, file);
    printf("fwrite 写入 %zu 个 int\n", written);
    fclose(file);

    file = fopen(C10_DATA_BIN, "rb");
    if (file == NULL) { perror("Failed to open file"); return; }
    int read_data[5];
    size_t got = fread(read_data, sizeof(int), 5, file);
    printf("fread 读回 %zu 个 int: ", got);
    for (size_t i = 0; i < got; i++) printf("%d ", read_data[i]);
    printf("\n");
    fclose(file);

    remove(C10_DATA_BIN);
}

/* ===================== 案例 10.3.6 文件定位 ===================== */
static void case_10_3_6(void) {
    printf("\n===== 10.3.6 文件定位 =====\n");
    /* ftell 获取当前位置、fseek 移动文件指针、rewind 重置到开头 */
    system("mkdir -p " C10_TMP_DIR);

    FILE *file = fopen(C10_DEMO_TXT, "w");
    if (file == NULL) { perror("Failed to open file"); return; }
    fprintf(file, "0123456789\n");
    fclose(file);

    file = fopen(C10_DEMO_TXT, "r");
    if (file == NULL) { perror("Failed to open file"); return; }

    /* 示例：移动到文件末尾获取文件大小，再重置到开头 */
    fseek(file, 0, SEEK_END); /* 移动到文件末尾 */
    long size = ftell(file);  /* 获取文件大小 */
    printf("文件大小: %ld 字节\n", size);
    rewind(file);             /* 重置文件指针到开头 */

    /* 演示 SEEK_CUR：从当前位置向后跳 3 字节 */
    fseek(file, 3, SEEK_CUR);
    long pos = ftell(file);
    printf("跳过3字节后位置: %ld，此处字符: %c\n", pos, fgetc(file));

    fclose(file);
    remove(C10_DEMO_TXT);
}

/* ===================== 案例 10.3.7 综合案例：文件操作函数的综合应用 ===================== */
static void case_10_3_7(void) {
    printf("\n===== 10.3.7 综合案例：文件操作函数的综合应用 =====\n");
    /* 文档原案例使用 demo.txt，这里改写到 /tmp/c_demo_tmp/c10_demo.txt */
    const char *filename = C10_DEMO_TXT;
    system("mkdir -p " C10_TMP_DIR);

    /* 案例1：写入文件 */
    printf("=== 写入文件 ===\n");
    FILE *fp = fopen(filename, "w");
    if (!fp) { perror("打开失败"); return; }

    fprintf(fp, "姓名: 张三\n");
    fprintf(fp, "年龄: 25\n");
    fprintf(fp, "成绩: 95.5\n");
    fputs("备注: C语言学习中\n", fp);
    fclose(fp);
    printf("写入完成\n");

    /* 案例2：逐行读取 */
    printf("\n=== 逐行读取 ===\n");
    fp = fopen(filename, "r");
    if (!fp) { perror("打开失败"); return; }

    char line[256];
    int line_num = 0;
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\n")] = '\0'; /* 去掉换行符 */
        printf("第%d行: %s\n", ++line_num, line);
    }

    /* 案例3：获取文件大小 */
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    printf("\n文件大小: %ld 字节\n", size);

    /* 案例4：定位到特定位置读取 */
    rewind(fp);              /* 回到开头 */
    fseek(fp, 4, SEEK_SET);  /* 跳过前4个字节 */
    char buf[20];
    if (fgets(buf, sizeof(buf), fp) != NULL) {
        buf[strcspn(buf, "\n")] = '\0';
        printf("从第5字节开始读: %s\n", buf);
    }

    fclose(fp);

    /* 案例5：追加写入 */
    printf("\n=== 追加写入 ===\n");
    fp = fopen(filename, "a");
    if (!fp) { perror("打开失败"); return; }
    fprintf(fp, "追加: 学习进度100%%\n");
    fclose(fp);

    /* 验证追加结果 */
    fp = fopen(filename, "r");
    if (!fp) { perror("打开失败"); return; }
    printf("追加后的完整内容:\n");
    while (fgets(line, sizeof(line), fp)) {
        printf("  %s", line);
    }
    fclose(fp);

    /* 清理测试文件 */
    remove(filename);

    /* 思考题（文档原文）：
     * 1. fopen 返回 NULL 的常见原因有哪些？
     * 2. 文本模式 "r" 和二进制模式 "rb" 在 Windows 和 Linux 上有什么区别？
     * 3. 如何安全地实现“读取文件、修改内容、写回文件”？ */
}

/* ===================== 案例 10.5.1 文本文件读写 ===================== */
static void case_10_5_1(void) {
    printf("\n===== 10.5.1 文本文件读写 =====\n");
    /* 文档原案例使用 example.txt，这里改写到 /tmp/c_demo_tmp/c10_example.txt */
    system("mkdir -p " C10_TMP_DIR);

    FILE *file = fopen(C10_EXAMPLE_TXT, "w");
    if (file == NULL) {
        perror("Failed to open file");
        return;
    }

    fprintf(file, "Hello, World!\n");
    fclose(file);

    file = fopen(C10_EXAMPLE_TXT, "r");
    if (file == NULL) {
        perror("Failed to open file");
        return;
    }

    char buffer[100];
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        printf("%s", buffer);
    }

    fclose(file);
    remove(C10_EXAMPLE_TXT);
}

/* ===================== 案例 10.5.2 二进制文件读写 ===================== */
static void case_10_5_2(void) {
    printf("\n===== 10.5.2 二进制文件读写 =====\n");
    /* 文档原案例使用 data.bin，这里改写到 /tmp/c_demo_tmp/c10_data.bin */
    system("mkdir -p " C10_TMP_DIR);
    int data[5] = {1, 2, 3, 4, 5};

    FILE *file = fopen(C10_DATA_BIN, "wb");
    if (file == NULL) {
        perror("Failed to open file");
        return;
    }

    fwrite(data, sizeof(int), 5, file);
    fclose(file);

    file = fopen(C10_DATA_BIN, "rb");
    if (file == NULL) {
        perror("Failed to open file");
        return;
    }

    int read_data[5];
    size_t got = fread(read_data, sizeof(int), 5, file);
    printf("读回 %zu 个 int: ", got);
    for (size_t i = 0; i < got; i++) {
        printf("%d ", read_data[i]);
    }
    printf("\n");

    fclose(file);
    remove(C10_DATA_BIN);
}

/* ===================== 菜单骨架 ===================== */
typedef struct CaseItem { const char *id; const char *title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"10.1.4", "综合案例：流和缓冲机制", case_10_1_4},
    {"10.3.1", "打开文件", case_10_3_1},
    {"10.3.2", "关闭文件", case_10_3_2},
    {"10.3.3", "读取文件", case_10_3_3},
    {"10.3.4", "写入文件", case_10_3_4},
    {"10.3.5", "二进制文件操作", case_10_3_5},
    {"10.3.6", "文件定位", case_10_3_6},
    {"10.3.7", "综合案例：文件操作综合应用", case_10_3_7},
    {"10.5.1", "文本文件读写", case_10_5_1},
    {"10.5.2", "二进制文件读写", case_10_5_2},
};

static void print_menu(void) {
    printf("\n========== 第 10 章 流与文件 案例菜单 ==========\n");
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
