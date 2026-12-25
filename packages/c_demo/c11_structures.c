/*
 * c11_structures.c —— 《11.结构体》配套可调试案例合集
 *
 * 来源文档: website/09.CodeX/01.C语言入门精通/01.入门教程/11.结构体.md
 * 章节标题: 结构体
 *
 * 编译命令: clang -std=c11 -Wall c11_structures.c -o c11
 * 用法说明:
 *   ./c11        进入交互菜单
 *   ./c11 11.3.7 直接运行指定案例（按文档小节号匹配）
 *
 * 说明: 多个案例都定义了同名结构体（如 Student/Point），文件级类型与函数
 *       统一加 c11_ 前缀区分（如 c11_StudentFull 对应文档 11.3.7 的 Student），
 *       案例之间互不调用；文档中 %lu 打印 sizeof 的地方按规范改为 %zu。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ===================== 文件级结构体定义（对应文档 11.2.2 的 struct Student） ===================== */
struct c11_Student {
    int id;
    char name[50];
    float score;
};

/* 文档 11.2.3 的三种定义方式（原文为 tagStudentA/B/C，加 c11_ 前缀防重名）：
 * 写法一：只定义类型，不定义变量 */
struct c11_tagStudentA {
    char name[20];
};

/* 写法二：定义类型的同时定义一个全局变量 */
struct c11_tagStudentB {
    char name[20];
} c11_StudentB;

/* 写法三：typedef 起别名，之后可直接用别名声明变量 */
typedef struct c11_tagStudentC {
    char name[20];
} c11_StudentC;

/* 文档 11.3.6 的 struct Date / struct Employee */
struct c11_Date {
    int year;
    int month;
    int day;
};

struct c11_Employee {
    int id;
    char name[50];
    struct c11_Date hireDate;
};

/* 文档 11.3.7 的 Date / Student（typedef 版本，因与其他案例的 Student 重名而改名） */
typedef struct c11_Date c11_Date; /* 给 struct c11_Date 起别名，对应文档的 typedef Date */

typedef struct {
    int id;
    char name[50];
    float scores[3]; /* 语文、数学、英语 */
    c11_Date birthday;
} c11_StudentFull;

/* 文档 11.6 / 11.7 的 struct Point */
struct c11_Point {
    int x;
    int y;
};

/* 文档 11.8 的 struct Packed（1 字节对齐） */
#pragma pack(push, 1) /* #pragma pack(1) 1 字节对齐 */
struct c11_Packed {
    char a;
    int b;
};
#pragma pack(pop) /* #pragma pack() 恢复默认对齐 */

/* 文档 11.9 的 typedef struct {...} Student（别名演示，因重名改为 c11_StudentT） */
typedef struct {
    int id;
    char name[50];
    float score;
} c11_StudentT;

/* 文档 11.10.1 的链表节点（自引用结构） */
typedef struct c11_Node {
    int data;
    struct c11_Node *next;
} c11_Node;

/* ===================== 文件级辅助函数（均加 c11_ 前缀） ===================== */

/* 文档 11.3.7：计算平均分 */
static float c11_calc_avg(c11_StudentFull *s) {
    float sum = 0;
    for (int i = 0; i < 3; i++) sum += s->scores[i];
    return sum / 3;
}

/* 文档 11.3.7：打印学生信息 */
static void c11_print_student(c11_StudentFull *s) {
    printf("ID:%d 姓名:%-6s 生日:%d-%02d-%02d "
           "成绩:[%.0f,%.0f,%.0f] 平均:%.1f\n",
           s->id, s->name,
           s->birthday.year, s->birthday.month, s->birthday.day,
           s->scores[0], s->scores[1], s->scores[2],
           c11_calc_avg(s));
}

/* 文档 11.3.7：按平均分排序（冒泡） */
static void c11_sort_by_avg(c11_StudentFull arr[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - 1 - i; j++) {
            if (c11_calc_avg(&arr[j]) < c11_calc_avg(&arr[j + 1])) {
                c11_StudentFull temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
            }
        }
    }
}

/* 文档 11.6.1：结构体作为函数参数（值传递，函数内修改不影响调用方） */
static void c11_print_point(struct c11_Point p) {
    printf("(%d, %d)\n", p.x, p.y);
}

/* 文档 11.6.2：结构体指针作为函数参数（可修改调用方的结构体） */
static void c11_move_point(struct c11_Point *p, int dx, int dy) {
    p->x += dx;
    p->y += dy;
}

/* 文档 11.7：结构体可以作为函数的参数或返回值 */
static struct c11_Point c11_add_points(struct c11_Point p1, struct c11_Point p2) {
    struct c11_Point result;
    result.x = p1.x + p2.x;
    result.y = p1.y + p2.y;
    return result;
}

/* 文档 11.10.1：创建新节点 */
static c11_Node *c11_node_new(int data) {
    c11_Node *n = (c11_Node *)malloc(sizeof(c11_Node));
    if (n) { n->data = data; n->next = NULL; }
    return n;
}

/* 文档 11.10.1：头插法 */
static void c11_list_push_front(c11_Node **head, int data) {
    c11_Node *n = c11_node_new(data);
    if (n == NULL) return;
    n->next = *head;
    *head = n;
}

/* 文档 11.10.1：尾插法 */
static void c11_list_push_back(c11_Node **head, int data) {
    c11_Node *n = c11_node_new(data);
    if (n == NULL) return;
    if (*head == NULL) { *head = n; return; }
    c11_Node *cur = *head;
    while (cur->next) cur = cur->next;
    cur->next = n;
}

/* 文档 11.10.1：打印链表 */
static void c11_list_print(c11_Node *head) {
    printf("链表: ");
    while (head) {
        printf("%d -> ", head->data);
        head = head->next;
    }
    printf("NULL\n");
}

/* 文档 11.10.1：链表长度 */
static int c11_list_length(c11_Node *head) {
    int count = 0;
    while (head) { count++; head = head->next; }
    return count;
}

/* 文档 11.10.1：释放链表 */
static void c11_list_free(c11_Node **head) {
    while (*head) {
        c11_Node *temp = *head;
        *head = (*head)->next;
        free(temp);
    }
}

/* ===================== 案例 11.2.1 结构体语法 ===================== */
static void case_11_2_1(void) {
    printf("\n===== 11.2.1 结构体语法 =====\n");
    /* 文档语法：
     * struct 结构体名 {
     *     数据类型 成员1;
     *     数据类型 成员2;
     * };
     * 使用 struct 关键字定义结构体。 */
    struct c11_Student {
        int id;
        char name[50];
        float score;
    }; /* 演示定义语法（局部定义与文档一致） */
    struct c11_Student demo = {1, "Tom", 90.0f};
    printf("struct 关键字定义结构体成功: id=%d name=%s score=%.1f\n",
           demo.id, demo.name, demo.score);
}

/* ===================== 案例 11.2.2 结构体示例 ===================== */
static void case_11_2_2(void) {
    printf("\n===== 11.2.2 结构体示例 =====\n");
    /* struct Student { int id; char name[50]; float score; };
     * （本文件已定义为 struct c11_Student，成员与文档一致） */
    struct c11_Student stu;
    stu.id = 1;
    strncpy(stu.name, "Alice", sizeof(stu.name) - 1);
    stu.name[sizeof(stu.name) - 1] = '\0';
    stu.score = 95.5f;
    printf("Student: id=%d, name=%s, score=%.1f\n", stu.id, stu.name, stu.score);
}

/* ===================== 案例 11.2.3 案例分析（三种定义方式的区别） ===================== */
static void case_11_2_3(void) {
    printf("\n===== 11.2.3 案例分析：三种定义方式的区别 =====\n");
    /* 文档给出的三种写法（本文件加 c11_ 前缀防止与其他案例重名）：
     * 1) struct tagStudentA { char name[20]; };
     *    —— 只定义了结构体类型，没有定义变量，之后要用 struct tagStudentA x; 声明。
     * 2) struct tagStudentB { char name[20]; } StudentB;
     *    —— 定义类型的同时定义了一个全局变量 StudentB。
     * 3) typedef struct tagStudentC { char name[20]; } StudentC;
     *    —— 给类型起了别名 StudentC，之后可以直接 StudentC x; 不用写 struct。 */
    struct c11_tagStudentA a;
    strncpy(a.name, "A型", sizeof(a.name) - 1);
    a.name[sizeof(a.name) - 1] = '\0';

    strncpy(c11_StudentB.name, "B型(全局变量)", sizeof(c11_StudentB.name) - 1);
    c11_StudentB.name[sizeof(c11_StudentB.name) - 1] = '\0';

    c11_StudentC c;
    strncpy(c.name, "C型(typedef)", sizeof(c.name) - 1);
    c.name[sizeof(c.name) - 1] = '\0';

    printf("tagStudentA : %s（仅类型，需 struct xxx 声明变量）\n", a.name);
    printf("StudentB    : %s（定义类型时顺带定义了全局变量）\n", c11_StudentB.name);
    printf("StudentC    : %s（typedef 别名，可直接当类型名用）\n", c.name);
}

/* ===================== 案例 11.3.1 结构体声明 ===================== */
static void case_11_3_1(void) {
    printf("\n===== 11.3.1 结构体声明 =====\n");
    /* 语法: struct 结构体名 变量名; */
    struct c11_Student stu; /* 声明一个结构体变量（成员未初始化，值未定义） */
    stu.id = 1; /* 先赋值再使用 */
    printf("已声明 struct Student stu，赋值 id=%d\n", stu.id);
}

/* ===================== 案例 11.3.2 结构体访问 ===================== */
static void case_11_3_2(void) {
    printf("\n===== 11.3.2 结构体访问 =====\n");
    /* 语法: 结构体变量名.成员名; 使用点运算符 . 访问成员 */
    struct c11_Student stu;
    stu.id = 1;
    strncpy(stu.name, "Alice", sizeof(stu.name) - 1);
    stu.name[sizeof(stu.name) - 1] = '\0';
    stu.score = 95.5f;
    printf("stu.id=%d stu.name=%s stu.score=%.1f\n", stu.id, stu.name, stu.score);
}

/* ===================== 案例 11.3.3 结构体初始化 ===================== */
static void case_11_3_3(void) {
    printf("\n===== 11.3.3 结构体初始化 =====\n");
    /* 语法: struct 结构体名 变量名 = {值1, 值2, ...};
     * 可以在声明结构体变量时初始化。 */
    struct c11_Student stu2 = {2, "Bob", 88.5f};
    printf("stu2: id=%d, name=%s, score=%.1f\n", stu2.id, stu2.name, stu2.score);
}

/* ===================== 案例 11.3.5 结构体大小 ===================== */
static void case_11_3_5(void) {
    printf("\n===== 11.3.5 结构体大小 =====\n");
    /* 使用 sizeof 运算符可以获取结构体的大小。
     * 注意：sizeof 返回 size_t，printf 占位符用 %zu（文档示例用 %lu）。 */
    printf("Size of Student: %zu bytes\n", sizeof(struct c11_Student));
    /* 本机(int 4 + char[50] + 补齐2 + float 4) = 60 字节，与文档输出一致 */
    printf("成员大小之和 = 4 + 50 + 4 = 58，实际 %zu 字节，多出的是对齐填充\n",
           sizeof(struct c11_Student));
}

/* ===================== 案例 11.3.6 结构体嵌套 ===================== */
static void case_11_3_6(void) {
    printf("\n===== 11.3.6 结构体嵌套 =====\n");
    /* 结构体可以包含其他结构体作为成员，用两层大括号初始化内层结构体 */
    struct c11_Employee emp1 = {1, "Alice", {2020, 1, 1}};
    printf("emp1: id=%d, name=%s, 入职日期=%d-%02d-%02d\n",
           emp1.id, emp1.name,
           emp1.hireDate.year, emp1.hireDate.month, emp1.hireDate.day);
    printf("嵌套访问: emp1.hireDate.year = %d\n", emp1.hireDate.year);
}

/* ===================== 案例 11.3.7 综合案例：学生管理系统 ===================== */
static void case_11_3_7(void) {
    printf("\n===== 11.3.7 综合案例：学生管理系统 =====\n");
    /* 结构体变量可以直接赋值（编译器生成逐字节拷贝代码），
     * 结构体数组结合函数操作是 C 语言中“数据+操作”的基本模式。 */
    c11_StudentFull students[] = {
        {1, "张三", {85, 92, 78}, {2000, 3, 15}},
        {2, "李四", {95, 88, 91}, {2001, 7, 20}},
        {3, "王五", {72, 96, 85}, {2000, 11, 5}},
        {4, "赵六", {90, 85, 93}, {2001, 1, 30}},
    };
    int n = (int)(sizeof(students) / sizeof(students[0]));

    printf("=== 学生信息（原始） ===\n");
    for (int i = 0; i < n; i++) c11_print_student(&students[i]);

    c11_sort_by_avg(students, n);

    printf("\n=== 按平均分排序（降序） ===\n");
    for (int i = 0; i < n; i++) c11_print_student(&students[i]);

    /* 结构体大小分析 */
    printf("\n=== 结构体大小 ===\n");
    printf("Date大小: %zu字节\n", sizeof(c11_Date));
    printf("Student大小: %zu字节\n", sizeof(c11_StudentFull));
    printf("注意: 实际大小可能因内存对齐而大于成员大小之和\n");

    /* 思考题（文档原文）：
     * 1. 结构体赋值 s2 = s1 是浅拷贝还是深拷贝？成员中有指针会怎样？
     * 2. 结构体能否用 == 比较？如何正确比较两个结构体是否相等？
     * 3. 成员声明顺序会影响结构体大小吗？如何减少内存占用？ */
}

/* ===================== 案例 11.4 结构体数组 ===================== */
static void case_11_4(void) {
    printf("\n===== 11.4 结构体数组 =====\n");
    /* 可以定义结构体数组来存储多个结构体变量 */
    struct c11_Student stuArray[3] = {
        {1, "Alice", 95.5f},
        {2, "Bob", 88.5f},
        {3, "Charlie", 92.0f}
    };
    int n = (int)(sizeof(stuArray) / sizeof(stuArray[0]));
    for (int i = 0; i < n; i++) {
        printf("stuArray[%d]: id=%d, name=%s, score=%.1f\n",
               i, stuArray[i].id, stuArray[i].name, stuArray[i].score);
    }
}

/* ===================== 案例 11.5 结构体指针 ===================== */
static void case_11_5(void) {
    printf("\n===== 11.5 结构体指针 =====\n");
    /* 语法: struct 结构体名 *指针名; 指针名->成员名; 通过指针访问成员 */
    struct c11_Student stu1 = {1, "Alice", 95.5f};
    struct c11_Student *pStu = &stu1;
    pStu->id = 3;
    strncpy(pStu->name, "David", sizeof(pStu->name) - 1);
    pStu->name[sizeof(pStu->name) - 1] = '\0';
    pStu->score = 90.0f;
    printf("通过指针修改后: id=%d, name=%s, score=%.1f\n",
           stu1.id, stu1.name, stu1.score);
    printf("pStu->id 等价于 (*pStu).id = %d\n", (*pStu).id);
}

/* ===================== 案例 11.6.1 结构体作为函数参数 ===================== */
static void case_11_6_1(void) {
    printf("\n===== 11.6.1 结构体作为函数参数 =====\n");
    /* 值传递：函数内拿到的是结构体的副本，修改副本不影响原变量 */
    struct c11_Point p = {1, 2};
    printf("p 的值: ");
    c11_print_point(p); /* printPoint(struct Point p) 按值打印 */
    /* 文档本节只演示传值打印；对比 11.6.2 的指针传参可以修改原变量。 */
    printf("值传递不会改变调用方的 p: (%d, %d)\n", p.x, p.y);
}

/* ===================== 案例 11.6.2 结构体指针作为函数参数 ===================== */
static void case_11_6_2(void) {
    printf("\n===== 11.6.2 结构体指针作为函数参数 =====\n");
    /* 指针传递：函数通过指针直接修改调用方的结构体，也避免了整块拷贝 */
    struct c11_Point p = {1, 2};
    printf("移动前: (%d, %d)\n", p.x, p.y);
    c11_move_point(&p, 3, 4); /* movePoint(struct Point *p, int dx, int dy) */
    printf("移动后: (%d, %d)\n", p.x, p.y);
}

/* ===================== 案例 11.7 结构体和函数 ===================== */
static void case_11_7(void) {
    printf("\n===== 11.7 结构体和函数 =====\n");
    /* 结构体可以作为函数的参数或返回值 */
    struct c11_Point p1 = {1, 2};
    struct c11_Point p2 = {3, 4};
    struct c11_Point p3 = c11_add_points(p1, p2);

    printf("Result: (%d, %d)\n", p3.x, p3.y); /* 输出 Result: (4, 6) */
}

/* ===================== 案例 11.8 结构体对齐 ===================== */
static void case_11_8(void) {
    printf("\n===== 11.8 结构体对齐 =====\n");
    /* 结构体成员在内存中可能对齐以提高访问效率，
     * 可以用 #pragma pack 控制对齐方式（本文件已用 pack(1)/pack() 包住 Packed）。 */
    printf("Size of Packed: %zu bytes\n", sizeof(struct c11_Packed)); /* 1字节对齐: 5 */
    struct c11_Normal { char a; int b; }; /* 默认对齐的对照组 */
    printf("默认对齐时同成员结构体大小: %zu bytes（char+int 会被填充到 8）\n",
           sizeof(struct c11_Normal));
}

/* ===================== 案例 11.9 结构体typedef ===================== */
static void case_11_9(void) {
    printf("\n===== 11.9 结构体typedef =====\n");
    /* typedef struct {...} 别名; 可以为结构体定义别名，简化代码，
     * 之后不用每次都写 struct 关键字。 */
    c11_StudentT stu1 = {1, "Alice", 95.5f}; /* 文档原名 Student */
    printf("typedef 别名用法: id=%d, name=%s, score=%.1f\n",
           stu1.id, stu1.name, stu1.score);
}

/* ===================== 案例 11.10.1 综合案例：结构体实现链表 ===================== */
static void case_11_10_1(void) {
    printf("\n===== 11.10.1 综合案例：结构体实现链表 =====\n");
    /* 结构体中包含指向自身类型的指针（自引用结构），构成链表。
     * 插入/删除需要传递 Node **head（二级指针），因为可能要修改头指针本身。 */
    c11_Node *list = NULL;

    /* 尾插法构建链表 */
    for (int i = 1; i <= 5; i++) {
        c11_list_push_back(&list, i * 10);
    }
    c11_list_print(list);
    printf("长度: %d\n", c11_list_length(list));

    /* 头插法添加元素 */
    c11_list_push_front(&list, 5);
    printf("\n头插5后:\n");
    c11_list_print(list);

    /* 释放 */
    c11_list_free(&list);
    printf("\n释放后 head = %p\n", (void *)list);

    /* 思考题（文档原文）：
     * 1. 链表操作为什么要传 Node **head 而不是 Node *head？
     * 2. 如何实现链表反转（O(n) 时间、O(1) 空间）？
     * 3. 单向链表和双向链表各有什么优缺点？ */
}

/* ===================== 菜单骨架 ===================== */
typedef struct CaseItem { const char *id; const char *title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"11.2.1", "结构体语法", case_11_2_1},
    {"11.2.2", "结构体示例", case_11_2_2},
    {"11.2.3", "案例分析：三种定义方式", case_11_2_3},
    {"11.3.1", "结构体声明", case_11_3_1},
    {"11.3.2", "结构体访问", case_11_3_2},
    {"11.3.3", "结构体初始化", case_11_3_3},
    {"11.3.5", "结构体大小", case_11_3_5},
    {"11.3.6", "结构体嵌套", case_11_3_6},
    {"11.3.7", "综合案例：学生管理系统", case_11_3_7},
    {"11.4", "结构体数组", case_11_4},
    {"11.5", "结构体指针", case_11_5},
    {"11.6.1", "结构体作为函数参数", case_11_6_1},
    {"11.6.2", "结构体指针作为函数参数", case_11_6_2},
    {"11.7", "结构体和函数", case_11_7},
    {"11.8", "结构体对齐", case_11_8},
    {"11.9", "结构体typedef", case_11_9},
    {"11.10.1", "综合案例：结构体实现链表", case_11_10_1},
};

static void print_menu(void) {
    printf("\n========== 第 11 章 结构体 案例菜单 ==========\n");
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
