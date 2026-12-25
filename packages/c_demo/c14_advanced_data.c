/* ============================================================================
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/14.高级数据.md
 * 章节标题: 14. 高级数据
 * 编译命令: clang -std=c11 -Wall c14_advanced_data.c -o c14
 * 用法说明: ./c14 进交互菜单；./c14 14.0 直接跑指定案例；a=全部运行
 * 说明: 源文档当前为占位章节——仅有标题与元信息（frontmatter），无正文、
 *       无代码案例。按约定提供一个说明型占位案例 case_14_0，
 *       后续文档补充内容后，可按「case_14_小节号」格式追加对应案例。
 * ========================================================================== */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================ 案例函数 ============================ */

/* 案例标题：14.0 本章要点说明（占位章） */
static void case_14_0(void) {
    printf("\n===== 14.0 本章要点说明 =====\n");
    printf("《14. 高级数据》当前为占位章节：源文档只有标题与元信息，\n");
    printf("暂无正文内容与代码案例，因此本章仅提供本说明。\n");
    printf("待文档补充内容后，可在本文件按 case_14_小节号 的命名规则追加对应案例。\n");
}

/* ============================ 菜单骨架 ============================ */

typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"14.0", "本章要点说明(占位章)", case_14_0},
};

static void print_menu(void) {
    printf("\n========== 第 14 章 高级数据 案例菜单 ==========\n");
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
