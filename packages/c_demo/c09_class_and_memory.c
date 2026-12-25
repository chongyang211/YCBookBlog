/*
 * c09_class_and_memory.c —— 《09.类和内存》配套可调试案例合集
 *
 * 来源文档: website/09.CodeX/01.C语言入门精通/01.入门教程/09.类和内存.md
 * 章节标题: 类和内存（C 语言用 struct + 函数指针模拟面向对象，以及动态内存管理）
 *
 * 编译命令: clang -std=c11 -Wall c09_class_and_memory.c -o c09
 * 用法说明:
 *   ./c09        进入交互菜单
 *   ./c09 9.1.5  直接运行指定案例（按文档小节号匹配）
 *
 * 说明: 文档中「故意写错」的教学示例（野指针解引用、双重释放、越界访问等）
 *       已注释掉危险代码，运行时打印说明，保证本文件可安全编译运行。
 *       因多个案例都定义了同名类型（如 Person），文件级类型/函数统一加 c09_ 前缀
 *       并用后缀区分不同案例的版本（如 c09_Person 为普通版、c09_PersonM 为带函数指针版）。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ===================== 案例函数声明 ===================== */
static void case_9_1_1(void);
static void case_9_1_2(void);
static void case_9_1_3(void);
static void case_9_1_4(void);
static void case_9_1_5(void);
static void case_9_2_1(void);
static void case_9_2_2(void);
static void case_9_2_3(void);
static void case_9_2_4(void);
static void case_9_2_6(void);
static void case_9_3_1(void);
static void case_9_3_2(void);
static void case_9_3_3(void);
static void case_9_3_4(void);
static void case_9_3_5(void);
static void case_9_5_1(void);
static void case_9_5_2(void);
static void case_9_5_3(void);
static void case_9_5_4(void);
static void case_9_6_1(void);
static void case_9_6_2(void);

/* ===================== 9.1.1 / 9.1.3 共用的「基类」：结构体模拟类 ===================== */
/* 文档 9.1.1/9.1.3 的 Person：结构体封装数据，类似类中的成员变量 */
typedef struct {
    char name[50];
    int age;
} c09_Person;

/* 构造函数 */
static c09_Person *c09_person_create(const char *name, int age) {
    c09_Person *p = (c09_Person *)malloc(sizeof(c09_Person));
    if (p != NULL) {
        strncpy(p->name, name, sizeof(p->name) - 1);
        p->name[sizeof(p->name) - 1] = '\0';
        p->age = age;
    }
    return p;
}

/* 成员函数 */
static void c09_person_introduce(c09_Person *p) {
    printf("Hello, my name is %s and I am %d years old.\n", p->name, p->age);
}

/* 析构函数 */
static void c09_person_destroy(c09_Person *p) {
    free(p);
}

/* ===================== 9.1.2 带函数指针的「类」 ===================== */
/* 通过将函数指针作为结构体的成员，可以模拟类的成员方法 */
typedef struct c09_PersonM {
    char name[50];
    int age;
    void (*introduce)(struct c09_PersonM *); /* 函数指针 */
} c09_PersonM;

/* 成员函数 */
static void c09_personm_introduce(c09_PersonM *p) {
    printf("Hello, my name is %s and I am %d years old.\n", p->name, p->age);
}

/* 构造函数 */
static c09_PersonM *c09_personm_create(const char *name, int age) {
    c09_PersonM *p = (c09_PersonM *)malloc(sizeof(c09_PersonM));
    if (p != NULL) {
        strncpy(p->name, name, sizeof(p->name) - 1);
        p->name[sizeof(p->name) - 1] = '\0';
        p->age = age;
        p->introduce = c09_personm_introduce; /* 初始化函数指针 */
    }
    return p;
}

/* 析构函数 */
static void c09_personm_destroy(c09_PersonM *p) {
    free(p);
}

/* ===================== 9.1.3 模拟继承：嵌套结构体 ===================== */
/* 派生类：第一个成员是基类结构体，模拟继承 */
typedef struct {
    c09_Person base; /* 继承基类 */
    char job[50];
} c09_Employee;

/* 派生类构造函数 */
static c09_Employee *c09_employee_create(const char *name, int age, const char *job) {
    c09_Employee *e = (c09_Employee *)malloc(sizeof(c09_Employee));
    if (e != NULL) {
        strncpy(e->base.name, name, sizeof(e->base.name) - 1);
        e->base.name[sizeof(e->base.name) - 1] = '\0';
        e->base.age = age;
        strncpy(e->job, job, sizeof(e->job) - 1);
        e->job[sizeof(e->job) - 1] = '\0';
    }
    return e;
}

/* 派生类成员函数 */
static void c09_employee_introduce(c09_Employee *e) {
    c09_person_introduce((c09_Person *)e); /* 调用基类方法 */
    printf("I work as a %s.\n", e->job);
}

/* ===================== 9.1.4 模拟多态：函数指针 + 类型转换 ===================== */
/* 基类 */
typedef struct {
    void (*introduce)(void *); /* 函数指针 */
} c09_Animal;

/* 派生类：Dog */
typedef struct {
    c09_Animal base; /* 继承基类 */
    char name[50];
} c09_Dog;

/* 派生类：Cat */
typedef struct {
    c09_Animal base; /* 继承基类 */
    char name[50];
} c09_Cat;

/* Dog 的成员函数 */
static void c09_dog_introduce(void *dog) {
    c09_Dog *d = (c09_Dog *)dog;
    printf("Woof! My name is %s.\n", d->name);
}

/* Cat 的成员函数 */
static void c09_cat_introduce(void *cat) {
    c09_Cat *c = (c09_Cat *)cat;
    printf("Meow! My name is %s.\n", c->name);
}

/* Dog 构造函数 */
static c09_Dog *c09_dog_create(const char *name) {
    c09_Dog *d = (c09_Dog *)malloc(sizeof(c09_Dog));
    if (d != NULL) {
        strncpy(d->name, name, sizeof(d->name) - 1);
        d->name[sizeof(d->name) - 1] = '\0';
        d->base.introduce = c09_dog_introduce; /* 初始化函数指针 */
    }
    return d;
}

/* Cat 构造函数 */
static c09_Cat *c09_cat_create(const char *name) {
    c09_Cat *c = (c09_Cat *)malloc(sizeof(c09_Cat));
    if (c != NULL) {
        strncpy(c->name, name, sizeof(c->name) - 1);
        c->name[sizeof(c->name) - 1] = '\0';
        c->base.introduce = c09_cat_introduce; /* 初始化函数指针 */
    }
    return c;
}

/* 析构函数 */
static void c09_animal_destroy(c09_Animal *a) {
    free(a);
}

/* ===================== 9.1.5 综合案例：面向对象的形状系统 ===================== */
/* "基类"：Shape */
typedef struct c09_Shape {
    const char *type;
    double (*area)(struct c09_Shape *self);
    double (*perimeter)(struct c09_Shape *self);
    void (*print)(struct c09_Shape *self);
} c09_Shape;

/* "派生类"：Circle */
typedef struct {
    c09_Shape base;
    double radius;
} c09_Circle;

/* "派生类"：Rectangle */
typedef struct {
    c09_Shape base;
    double width, height;
} c09_Rectangle;

/* Circle 的方法实现 */
static double c09_circle_area(c09_Shape *self) {
    c09_Circle *c = (c09_Circle *)self;
    return 3.14159 * c->radius * c->radius;
}
static double c09_circle_perimeter(c09_Shape *self) {
    c09_Circle *c = (c09_Circle *)self;
    return 2 * 3.14159 * c->radius;
}
static void c09_circle_print(c09_Shape *self) {
    c09_Circle *c = (c09_Circle *)self;
    printf("圆(半径=%.1f): 面积=%.2f, 周长=%.2f\n",
           c->radius, self->area(self), self->perimeter(self));
}

/* Rectangle 的方法实现 */
static double c09_rect_area(c09_Shape *self) {
    c09_Rectangle *r = (c09_Rectangle *)self;
    return r->width * r->height;
}
static double c09_rect_perimeter(c09_Shape *self) {
    c09_Rectangle *r = (c09_Rectangle *)self;
    return 2 * (r->width + r->height);
}
static void c09_rect_print(c09_Shape *self) {
    c09_Rectangle *r = (c09_Rectangle *)self;
    printf("矩形(%.1f x %.1f): 面积=%.2f, 周长=%.2f\n",
           r->width, r->height, self->area(self), self->perimeter(self));
}

/* 构造函数 */
static c09_Circle *c09_circle_new(double radius) {
    c09_Circle *c = (c09_Circle *)malloc(sizeof(c09_Circle));
    if (c != NULL) {
        c->base.type = "Circle";
        c->base.area = c09_circle_area;
        c->base.perimeter = c09_circle_perimeter;
        c->base.print = c09_circle_print;
        c->radius = radius;
    }
    return c;
}

static c09_Rectangle *c09_rect_new(double w, double h) {
    c09_Rectangle *r = (c09_Rectangle *)malloc(sizeof(c09_Rectangle));
    if (r != NULL) {
        r->base.type = "Rectangle";
        r->base.area = c09_rect_area;
        r->base.perimeter = c09_rect_perimeter;
        r->base.print = c09_rect_print;
        r->width = w;
        r->height = h;
    }
    return r;
}

/* ===================== 9.2.6 综合案例用的全局变量（全局/静态区、常量区） ===================== */
static int c09_global_init = 100;    /* 已初始化的全局变量 */
static int c09_global_uninit;        /* 未初始化的全局变量(BSS段) */
static int c09_static_global = 200;
static const char *c09_str_literal = "Hello, Memory!"; /* 常量区 */

/* 综合案例：探索 C 程序的内存布局 */
static void c09_show_memory_layout(void) {
    /* 局部变量 —— 栈 */
    int local_var = 42;
    static int static_local = 300; /* 静态区（非栈） */

    /* 动态分配 —— 堆 */
    int *heap_var = (int *)malloc(sizeof(int));
    if (heap_var == NULL) {
        perror("Failed to allocate memory");
        return;
    }
    *heap_var = 999;

    printf("=== C程序内存布局 ===\n\n");
    printf("代码区(函数地址):\n");
    printf("  main()          = %p\n", (void *)c09_show_memory_layout); /* 文档原为 main，此处改为本函数 */
    printf("  show_memory()   = %p\n\n", (void *)c09_show_memory_layout);

    printf("常量区:\n");
    printf("  字符串字面量    = %p\n\n", (void *)c09_str_literal);

    printf("全局/静态区:\n");
    printf("  global_init     = %p (值=%d)\n", (void *)&c09_global_init, c09_global_init);
    printf("  global_uninit   = %p (值=%d)\n", (void *)&c09_global_uninit, c09_global_uninit);
    printf("  static_global   = %p (值=%d)\n", (void *)&c09_static_global, c09_static_global);
    printf("  static_local    = %p (值=%d)\n\n", (void *)&static_local, static_local);

    printf("栈区(从高地址向低地址增长):\n");
    printf("  local_var       = %p (值=%d)\n", (void *)&local_var, local_var);
    printf("  heap_var(指针)  = %p\n\n", (void *)&heap_var);

    printf("堆区(从低地址向高地址增长):\n");
    printf("  *heap_var       = %p (值=%d)\n", (void *)heap_var, *heap_var);

    free(heap_var);
}

/* ===================== 9.3.5 综合案例：可增长的动态数组 ===================== */
typedef struct {
    int *data;
    int size;     /* 当前元素个数 */
    int capacity; /* 当前容量 */
} c09_DynArray;

/* 创建动态数组 */
static c09_DynArray *c09_dynarray_create(int init_cap) {
    c09_DynArray *arr = (c09_DynArray *)malloc(sizeof(c09_DynArray));
    if (!arr) return NULL;
    arr->data = (int *)calloc((size_t)init_cap, sizeof(int));
    if (!arr->data) { free(arr); return NULL; }
    arr->size = 0;
    arr->capacity = init_cap;
    return arr;
}

/* 添加元素（自动扩容） */
static int c09_dynarray_push(c09_DynArray *arr, int value) {
    if (arr->size >= arr->capacity) {
        int new_cap = arr->capacity * 2;
        int *new_data = (int *)realloc(arr->data, (size_t)new_cap * sizeof(int));
        if (!new_data) return -1;
        arr->data = new_data;
        arr->capacity = new_cap;
        printf("  [扩容: %d -> %d]\n", arr->capacity / 2, new_cap);
    }
    arr->data[arr->size++] = value;
    return 0;
}

/* 打印 */
static void c09_dynarray_print(c09_DynArray *arr) {
    printf("数组(size=%d, cap=%d): ", arr->size, arr->capacity);
    for (int i = 0; i < arr->size; i++) printf("%d ", arr->data[i]);
    printf("\n");
}

/* 销毁 */
static void c09_dynarray_destroy(c09_DynArray *arr) {
    if (arr) {
        free(arr->data);
        arr->data = NULL;
        free(arr);
    }
}

/* ===================== 案例 9.1.1 结构体模拟类 ===================== */
static void case_9_1_1(void) {
    printf("\n===== 9.1.1 结构体模拟类 =====\n");
    /* C 语言没有类的概念，用结构体封装数据（成员变量），
     * 配上构造/成员/析构函数，模拟一个最简单的“类”。 */
    /* 创建对象 */
    c09_Person *person = c09_person_create("Alice", 25);
    if (person == NULL) { printf("创建对象失败\n"); return; }
    /* 调用成员函数 */
    c09_person_introduce(person);
    /* 销毁对象 */
    c09_person_destroy(person);
}

/* ===================== 案例 9.1.2 模拟成员方法 ===================== */
static void case_9_1_2(void) {
    printf("\n===== 9.1.2 模拟成员方法 =====\n");
    /* 将函数指针作为结构体成员，可以模拟类的成员方法，
     * 调用方式就像 person->introduce(person)。 */
    /* 创建对象 */
    c09_PersonM *person = c09_personm_create("Bob", 30);
    if (person == NULL) { printf("创建对象失败\n"); return; }
    /* 调用成员函数（通过函数指针） */
    person->introduce(person);
    /* 销毁对象 */
    c09_personm_destroy(person);
}

/* ===================== 案例 9.1.3 模拟继承 ===================== */
static void case_9_1_3(void) {
    printf("\n===== 9.1.3 模拟继承 =====\n");
    /* 通过嵌套结构体模拟继承：派生类 Employee 的第一个成员是基类 Person。
     * 利用内存布局兼容性，Employee* 可以转换为 Person* 使用基类方法。 */
    /* 创建派生类对象 */
    c09_Employee *employee = c09_employee_create("Charlie", 35, "Engineer");
    if (employee == NULL) { printf("创建对象失败\n"); return; }

    /* 调用派生类成员函数 */
    c09_employee_introduce(employee);

    /* 销毁对象 */
    c09_person_destroy((c09_Person *)employee);
}

/* ===================== 案例 9.1.4 模拟多态 ===================== */
static void case_9_1_4(void) {
    printf("\n===== 9.1.4 模拟多态 =====\n");
    /* 通过函数指针和类型转换模拟多态：
     * 基类指针数组里可以放 Dog 和 Cat，调用同一接口得到不同行为。 */
    /* 创建对象 */
    c09_Dog *dog = c09_dog_create("Buddy");
    c09_Cat *cat = c09_cat_create("Whiskers");
    if (dog == NULL || cat == NULL) {
        c09_animal_destroy((c09_Animal *)dog);
        c09_animal_destroy((c09_Animal *)cat);
        printf("创建对象失败\n");
        return;
    }

    /* 调用多态方法 */
    c09_Animal *animals[2];
    animals[0] = (c09_Animal *)dog;
    animals[1] = (c09_Animal *)cat;
    for (int i = 0; i < 2; i++) {
        animals[i]->introduce(animals[i]);
    }

    /* 销毁对象 */
    c09_animal_destroy((c09_Animal *)dog);
    c09_animal_destroy((c09_Animal *)cat);
}

/* ===================== 案例 9.1.5 综合案例：用 C 语言实现面向对象的形状系统 ===================== */
static void case_9_1_5(void) {
    printf("\n===== 9.1.5 综合案例：面向对象的形状系统 =====\n");
    /* 封装（数据+函数指针）、继承（基类为第一个成员）、多态（函数指针表），
     * 这正是 GTK、Linux 内核等大型 C 项目的编程模式。 */
    /* 多态：用基类指针数组存储不同类型 */
    c09_Shape *shapes[3];
    shapes[0] = (c09_Shape *)c09_circle_new(5.0);
    shapes[1] = (c09_Shape *)c09_rect_new(4.0, 6.0);
    shapes[2] = (c09_Shape *)c09_circle_new(3.0);

    printf("=== 多态调用 ===\n");
    double total_area = 0;
    for (int i = 0; i < 3; i++) {
        if (shapes[i] == NULL) continue;
        shapes[i]->print(shapes[i]);
        total_area += shapes[i]->area(shapes[i]);
    }
    printf("总面积: %.2f\n", total_area);

    /* 释放内存 */
    for (int i = 0; i < 3; i++) free(shapes[i]);

    /* 思考题（文档原文）：
     * 1. 为什么派生结构体的“基类”必须是第一个成员？
     * 2. 手动实现的多态与 C++ 的虚函数有什么异同？
     * 3. 如何为形状系统添加“析构函数”机制？ */
}

/* ===================== 案例 9.2.1 栈（Stack） ===================== */
static void case_9_2_1(void) {
    printf("\n===== 9.2.1 栈（Stack） =====\n");
    /* 栈用于存储局部变量、函数参数和函数调用上下文：
     * 由编译器自动分配释放，大小有限（通常几 MB），访问速度快。 */
    int x = 10; /* x 存储在栈中 */
    printf("局部变量 x = %d 存储在栈中，地址=%p（栈地址从高向低增长）\n",
           x, (void *)&x);
    printf("函数返回后，栈上的 x 自动被回收，无需手动释放。\n");
}

/* ===================== 案例 9.2.2 堆（Heap） ===================== */
static void case_9_2_2(void) {
    printf("\n===== 9.2.2 堆（Heap） =====\n");
    /* 堆用于动态内存分配：由程序员手动管理（malloc/calloc/realloc/free），
     * 大小受系统内存限制，访问速度较栈慢。 */
    int *p = (int *)malloc(sizeof(int)); /* 在堆中分配内存 */
    if (p == NULL) { perror("Failed to allocate memory"); return; }
    *p = 10;
    printf("堆上分配的 int：地址=%p，值=%d\n", (void *)p, *p);
    free(p); /* 释放内存 */
    p = NULL; /* 最佳实践：释放后置 NULL，避免野指针 */
}

/* ===================== 案例 9.2.3 全局/静态区 ===================== */
static void case_9_2_3(void) {
    printf("\n===== 9.2.3 全局/静态区 =====\n");
    /* 全局变量和静态变量存储在全局/静态区：
     * 程序启动时分配，程序结束时释放，分已初始化(.data)和未初始化(.bss)两部分。 */
    static int static_var = 20; /* 静态变量，存储在全局区 */
    printf("本文件的 c09_global_init=%d（.data 段），地址=%p\n",
           c09_global_init, (void *)&c09_global_init);
    printf("本文件的 c09_global_uninit=%d（.bss 段，自动为0），地址=%p\n",
           c09_global_uninit, (void *)&c09_global_uninit);
    printf("static 局部变量 static_var=%d 也存储在全局区，地址=%p\n",
           static_var, (void *)&static_var);
}

/* ===================== 案例 9.2.4 常量区 ===================== */
static void case_9_2_4(void) {
    printf("\n===== 9.2.4 常量区 =====\n");
    /* 常量区存储字符串常量和 const 变量：编译器分配，只读，程序结束时释放。 */
    const char *str = "Hello, World!"; /* 字符串常量，存储在常量区 */
    printf("字符串常量 \"%s\" 的地址=%p（通常位于只读段，地址与栈/堆明显不同）\n",
           str, (void *)str);
    /* 注意：不要尝试修改 *str，常量区是只读的，修改会导致崩溃。 */
}

/* ===================== 案例 9.2.6 综合案例：探索 C 程序的内存布局 ===================== */
static void case_9_2_6(void) {
    printf("\n===== 9.2.6 综合案例：探索 C 程序的内存布局 =====\n");
    /* 运行后可观察各区域地址的相对高低，验证内存布局顺序 */
    c09_show_memory_layout();
    /* 思考题（文档原文）：
     * 1. 观察各区域地址，能否验证内存布局从低到高的顺序？
     * 2. 栈和堆相向增长，是否可能碰撞？这种情况叫什么？
     * 3. static 局部变量和全局变量在内存位置上有什么区别？ */
}

/* ===================== 案例 9.3.1 malloc ===================== */
static void case_9_3_1(void) {
    printf("\n===== 9.3.1 malloc =====\n");
    /* malloc 分配指定大小的内存块，返回指向分配内存的指针，内容未初始化。 */
    int *p = (int *)malloc(sizeof(int)); /* 分配 4 字节内存 */
    if (p == NULL) {
        perror("Failed to allocate memory");
        return;
    }
    *p = 10;
    printf("malloc(sizeof(int)) 得到地址=%p，赋值后 *p=%d（内容未初始化，必须自己赋值）\n",
           (void *)p, *p);
    free(p); /* 释放内存 */
    p = NULL;
}

/* ===================== 案例 9.3.2 calloc ===================== */
static void case_9_3_2(void) {
    printf("\n===== 9.3.2 calloc =====\n");
    /* calloc 分配指定数量和大小的内存块，并且初始化为 0。 */
    int *p = (int *)calloc(5, sizeof(int)); /* 分配 5 个 int 大小的内存 */
    if (p == NULL) {
        perror("Failed to allocate memory");
        return;
    }
    printf("calloc(5, sizeof(int)) 分配的 5 个元素初始值: ");
    for (int i = 0; i < 5; i++) printf("%d ", p[i]);
    printf("\n");
    free(p); /* 释放内存 */
    p = NULL;
}

/* ===================== 案例 9.3.3 realloc ===================== */
static void case_9_3_3(void) {
    printf("\n===== 9.3.3 realloc =====\n");
    /* realloc 调整已分配内存块的大小；新增部分未初始化。
     * 文档提醒：不要直接写 p = realloc(p, ...)，
     * 失败时返回 NULL，原地址会丢失造成内存泄漏，应先用临时变量接收。 */
    int *p = (int *)malloc(5 * sizeof(int)); /* 分配 5 个 int 大小的内存 */
    if (p == NULL) { perror("Failed to allocate memory"); return; }
    for (int i = 0; i < 5; i++) p[i] = i + 1;

    /* 安全写法：用临时指针接收 realloc 的返回值 */
    int *tmp = (int *)realloc(p, 10 * sizeof(int)); /* 调整为 10 个 int 大小 */
    if (tmp == NULL) {
        perror("Failed to reallocate memory");
        free(p); /* realloc 失败时原内存仍然有效，需要释放 */
        return;
    }
    p = tmp;
    printf("realloc 后前 5 个元素保留: ");
    for (int i = 0; i < 5; i++) printf("%d ", p[i]);
    printf("\n新增的 5 个元素未初始化，需自行赋值。\n");
    free(p); /* 释放内存 */
    p = NULL;
}

/* ===================== 案例 9.3.4 free ===================== */
static void case_9_3_4(void) {
    printf("\n===== 9.3.4 free =====\n");
    /* free 释放动态分配的内存，只能释放 malloc/calloc/realloc 分配的内存，
     * 且每块内存只能释放一次（重复释放是未定义行为）。 */
    int *p = (int *)malloc(sizeof(int));
    if (p == NULL) { perror("Failed to allocate memory"); return; }
    *p = 7;
    printf("释放前 *p=%d，地址=%p\n", *p, (void *)p);
    free(p); /* 释放内存 */
    p = NULL; /* 最佳实践：置 NULL，之后 free(NULL) 是安全的空操作 */
    free(p); /* free(NULL) 安全，不做任何事 */
    printf("free 后已置 NULL，再次 free(NULL) 是安全的。\n");
}

/* ===================== 案例 9.3.5 综合案例：动态内存管理实战——可增长的动态数组 ===================== */
static void case_9_3_5(void) {
    printf("\n===== 9.3.5 综合案例：可增长的动态数组 =====\n");
    /* 倍增扩容（capacity * 2）保证 n 次插入均摊 O(1)。
     * 注意 realloc 失败时不要覆盖原指针，否则内存泄漏。 */
    c09_DynArray *arr = c09_dynarray_create(4);
    if (arr == NULL) { printf("创建动态数组失败\n"); return; }

    printf("=== 动态数组演示 ===\n");
    for (int i = 1; i <= 10; i++) {
        if (c09_dynarray_push(arr, i * 10) != 0) {
            printf("扩容失败\n");
            break;
        }
    }
    c09_dynarray_print(arr);

    c09_dynarray_destroy(arr);
    printf("内存已释放\n");

    /* 思考题（文档原文）：
     * 1. realloc 什么时候会返回与原指针不同的地址？
     * 2. 为什么扩容通常选择 2 倍而不是每次 +1？
     * 3. malloc(0) 返回什么？realloc(NULL, size) 等价于什么？realloc(p, 0) 呢？ */
}

/* ===================== 案例 9.5.1 内存泄漏（安全化改造） ===================== */
static void case_9_5_1(void) {
    printf("\n===== 9.5.1 内存泄漏 =====\n");
    /* 文档示例（泄漏写法，已改造）：
     * void func() {
     *     int *p = (int *)malloc(sizeof(int));
     *     // 忘记调用 free(p);   <- 这行如果打开（即真的不 free），函数返回后
     *     //                         这块内存再也无法回收，程序占用内存不断增加。
     * }
     * 为了让本案例可安全反复运行，这里演示后再补上 free。 */
    int *p = (int *)malloc(sizeof(int));
    if (p == NULL) { perror("Failed to allocate memory"); return; }
    *p = 1;
    printf("分配了一块内存（地址=%p）。若忘记 free，就会内存泄漏。\n", (void *)p);
    free(p); /* 正确做法：用完必须释放 */
    p = NULL;
    printf("已补上 free(p)，避免泄漏。检查清单：每个 malloc/calloc/realloc 都要有对应 free。\n");
}

/* ===================== 案例 9.5.2 野指针（安全化改造） ===================== */
static void case_9_5_2(void) {
    printf("\n===== 9.5.2 野指针 =====\n");
    /* 文档示例（危险，已注释）：
     * int *p = (int *)malloc(sizeof(int));
     * free(p);
     * *p = 10; // 野指针访问
     * 这行如果打开会发生什么：访问已释放的内存（野指针），属于未定义行为，
     * 轻则读到垃圾值，重则直接崩溃；被 free 的内存可能已被系统回收或复用。 */
    int *p = (int *)malloc(sizeof(int));
    if (p == NULL) { perror("Failed to allocate memory"); return; }
    *p = 10;      /* 释放前正常使用 */
    printf("释放前 *p=%d\n", *p);
    free(p);
    /* *p = 10;    <- 野指针访问，已注释：free 后内存不可再访问 */
    p = NULL;     /* 最佳实践：释放后立刻置 NULL */
    printf("free 后已把 p 置为 NULL（p=%p），从此不会误用野指针。\n", (void *)p);
}

/* ===================== 案例 9.5.3 双重释放（安全化改造） ===================== */
static void case_9_5_3(void) {
    printf("\n===== 9.5.3 双重释放 =====\n");
    /* 文档示例（危险，已注释）：
     * int *p = (int *)malloc(sizeof(int));
     * free(p);
     * free(p); // 双重释放
     * 这行如果打开会发生什么：对同一块内存释放两次，堆管理器的元数据被破坏，
     * 通常直接 abort 崩溃，也可能造成难以排查的隐性损坏。 */
    int *p = (int *)malloc(sizeof(int));
    if (p == NULL) { perror("Failed to allocate memory"); return; }
    free(p);
    /* free(p);    <- 双重释放，已注释 */
    p = NULL;
    free(p); /* free(NULL) 是安全的空操作，因此释放后置 NULL 能防双重释放 */
    printf("第二次 free 已注释。正确做法：free 后立即 p = NULL，free(NULL) 无害。\n");
}

/* ===================== 案例 9.5.4 越界访问（安全化改造） ===================== */
static void case_9_5_4(void) {
    printf("\n===== 9.5.4 越界访问 =====\n");
    /* 文档示例（危险，已注释）：
     * int *p = (int *)malloc(5 * sizeof(int));
     * p[5] = 10; // 越界访问
     * free(p);
     * 这行如果打开会发生什么：写入超出分配范围的内存，破坏堆管理器元数据
     * 或相邻数据，可能在 free 时才崩溃，属于最难排查的内存问题之一。 */
    int *p = (int *)malloc(5 * sizeof(int));
    if (p == NULL) { perror("Failed to allocate memory"); return; }
    /* p[5] = 10;  <- 越界访问，已注释：合法下标是 0~4 */
    for (int i = 0; i < 5; i++) p[i] = i; /* 正确写法：只在 [0, 5) 范围内访问 */
    printf("合法范围写入完成: ");
    for (int i = 0; i < 5; i++) printf("%d ", p[i]);
    printf("\n");
    free(p);
    p = NULL;
}

/* ===================== 案例 9.6.1 综合案例实践：动态数组 ===================== */
static void case_9_6_1(void) {
    printf("\n===== 9.6.1 综合案例实践：动态数组 =====\n");
    int n = 5;
    int *arr = (int *)malloc(n * sizeof(int));
    if (arr == NULL) {
        perror("Failed to allocate memory");
        return;
    }

    for (int i = 0; i < n; i++) {
        arr[i] = i + 1;
    }

    for (int i = 0; i < n; i++) {
        printf("%d ", arr[i]);
    }
    printf("\n");

    free(arr);
    arr = NULL;
}

/* ===================== 案例 9.6.2 综合案例实践：二维动态数组 ===================== */
static void case_9_6_2(void) {
    printf("\n===== 9.6.2 综合案例实践：二维动态数组 =====\n");
    int rows = 3, cols = 4;
    int **arr = (int **)malloc((size_t)rows * sizeof(int *));
    if (arr == NULL) {
        perror("Failed to allocate memory");
        return;
    }

    int failed = 0;
    for (int i = 0; i < rows; i++) {
        arr[i] = (int *)malloc((size_t)cols * sizeof(int));
        if (arr[i] == NULL) {
            perror("Failed to allocate memory");
            failed = 1;
            break;
        }
    }

    if (!failed) {
        for (int i = 0; i < rows; i++) {
            for (int j = 0; j < cols; j++) {
                arr[i][j] = i * cols + j + 1;
            }
        }

        for (int i = 0; i < rows; i++) {
            for (int j = 0; j < cols; j++) {
                printf("%d ", arr[i][j]);
            }
            printf("\n");
        }
    }

    /* 无论是否失败，都要把已分配的内存全部释放 */
    for (int i = 0; i < rows; i++) {
        free(arr[i]); /* free(NULL) 安全，未分配的行也能传 NULL */
        arr[i] = NULL;
    }
    free(arr);
    arr = NULL;
}

/* ===================== 菜单骨架 ===================== */
typedef struct CaseItem { const char *id; const char *title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"9.1.1", "结构体模拟类", case_9_1_1},
    {"9.1.2", "模拟成员方法", case_9_1_2},
    {"9.1.3", "模拟继承", case_9_1_3},
    {"9.1.4", "模拟多态", case_9_1_4},
    {"9.1.5", "综合案例：形状系统", case_9_1_5},
    {"9.2.1", "栈（Stack）", case_9_2_1},
    {"9.2.2", "堆（Heap）", case_9_2_2},
    {"9.2.3", "全局/静态区", case_9_2_3},
    {"9.2.4", "常量区", case_9_2_4},
    {"9.2.6", "综合案例：内存布局", case_9_2_6},
    {"9.3.1", "malloc", case_9_3_1},
    {"9.3.2", "calloc", case_9_3_2},
    {"9.3.3", "realloc", case_9_3_3},
    {"9.3.4", "free", case_9_3_4},
    {"9.3.5", "综合案例：动态数组", case_9_3_5},
    {"9.5.1", "内存泄漏（安全化）", case_9_5_1},
    {"9.5.2", "野指针（安全化）", case_9_5_2},
    {"9.5.3", "双重释放（安全化）", case_9_5_3},
    {"9.5.4", "越界访问（安全化）", case_9_5_4},
    {"9.6.1", "综合案例：动态数组", case_9_6_1},
    {"9.6.2", "综合案例：二维动态数组", case_9_6_2},
};

static void print_menu(void) {
    printf("\n========== 第 9 章 类和内存 案例菜单 ==========\n");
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
