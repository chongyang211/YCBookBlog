/* ============================================================================
 * 来源文档: packages/website/09.CodeX/01.C语言入门精通/01.入门教程/12.线程和锁.md
 * 章节标题: 12. 线程和锁
 * 编译命令: clang -std=c11 -Wall -pthread c12_threads_and_locks.c -o c12
 * 用法说明: ./c12 进交互菜单；./c12 12.3 直接跑指定案例（支持前缀匹配）；a=全部运行
 * 备注: macOS 没有 C11 <threads.h>，按文档统一使用 POSIX pthread；
 *       所有案例毫秒级演示、所有线程 pthread_join 后退出，全量运行 < 20 秒。
 * ========================================================================== */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>

/* ============================ 文件级辅助（均为 static，c12_ 前缀） ============================ */

/* ---- 12.1.3 创建线程：线程函数 ---- */
static void *c12_thread_function(void *arg) {
    int *value = (int *)arg;
    printf("Thread is running, value = %d\n", *value);
    usleep(20000); /* 文档原为 sleep(2) 模拟线程执行，为快速演示改为 20ms */
    printf("Thread is done\n");
    return NULL;
}

/* ---- 12.1.4 线程的终止：被取消的工作线程 ---- */
static void *c12_cancel_worker(void *arg) {
    (void)arg;
    for (int i = 1; i <= 100; i++) {
        printf("工作线程: 第 %d 次循环\n", i);
        usleep(20000); /* usleep 是取消点，线程通常在这里被取消 */
    }
    printf("工作线程: 正常结束（被取消时一般执行不到这里）\n");
    return NULL;
}

/* ---- 12.1.5 线程分离：分离后自行工作的工作线程 ---- */
static void *c12_detach_worker(void *arg) {
    (void)arg;
    printf("分离线程: 开始工作\n");
    usleep(30000);
    printf("分离线程: 工作完成，退出（资源由系统自动回收）\n");
    return NULL;
}

/* ---- 12.1.6 线程属性：用属性创建的分离线程 ---- */
static void *c12_attr_worker(void *arg) {
    (void)arg;
    printf("属性线程: 以 PTHREAD_CREATE_DETACHED 属性运行\n");
    usleep(30000);
    printf("属性线程: 结束\n");
    return NULL;
}

/* ---- 12.1.7 线程返回值：通过 pthread_exit 返回结果 ---- */
static void *c12_return_thread(void *arg) {
    (void)arg;
    int *result = malloc(sizeof(int));
    if (result == NULL) {
        return NULL; /* 分配失败时只能返回空，由主线程兜底 */
    }
    *result = 42;
    pthread_exit(result); /* 返回结果 */
}

/* ---- 12.1.8 综合案例：线程参数结构体与结果结构体 ---- */
typedef struct {
    int id;
    int start;
    int end;
} c12_TaskParam;

typedef struct {
    int thread_id;
    long sum;
} c12_TaskResult;

/* 线程函数：计算区间和 */
static void *c12_calc_sum(void *arg) {
    c12_TaskParam *param = (c12_TaskParam *)arg;
    c12_TaskResult *result = (c12_TaskResult *)malloc(sizeof(c12_TaskResult));
    if (result == NULL) {
        return NULL;
    }

    result->thread_id = param->id;
    result->sum = 0;
    for (int i = param->start; i <= param->end; i++) {
        result->sum += i;
    }

    printf("线程%d: 计算 %d~%d 的和 = %ld\n",
           param->id, param->start, param->end, result->sum);

    return (void *)result;
}

/* ---- 12.2.1 多线程使用：简单任务线程 ---- */
static void *c12_task(void *arg) {
    int id = *(int *)arg;
    printf("线程 %d 正在执行\n", id);
    return NULL;
}

/* ---- 12.2.2 多线程问题：加锁保护的安全版本 ---- */
static int c12_counter = 0; /* 共享变量 */
static pthread_mutex_t c12_counter_mutex = PTHREAD_MUTEX_INITIALIZER;

static void *c12_safe_increment(void *arg) {
    (void)arg;
    for (int i = 0; i < 100000; i++) {
        pthread_mutex_lock(&c12_counter_mutex); /* 加锁后自增，避免丢失更新 */
        c12_counter++;
        pthread_mutex_unlock(&c12_counter_mutex);
    }
    return NULL;
}

/* ---- 12.3.1 互斥锁 Mutex ---- */
static int c12_shared_value = 0;
static pthread_mutex_t c12_mutex = PTHREAD_MUTEX_INITIALIZER;

static void *c12_mutex_worker(void *arg) {
    (void)arg;
    for (int i = 0; i < 100000; i++) {
        pthread_mutex_lock(&c12_mutex);    /* 加锁 */
        c12_shared_value++;
        pthread_mutex_unlock(&c12_mutex);  /* 解锁 */
    }
    return NULL;
}

/* ---- 12.3.2 条件变量 ---- */
static int c12_cv_ready = 0;
static pthread_mutex_t c12_cv_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t c12_cv_cond = PTHREAD_COND_INITIALIZER;

static void *c12_cv_producer(void *arg) {
    (void)arg;
    pthread_mutex_lock(&c12_cv_mutex);
    c12_cv_ready = 1;
    printf("Producer: Data is ready\n");
    pthread_cond_signal(&c12_cv_cond); /* 通知消费者 */
    pthread_mutex_unlock(&c12_cv_mutex);
    return NULL;
}

static void *c12_cv_consumer(void *arg) {
    (void)arg;
    pthread_mutex_lock(&c12_cv_mutex);
    while (!c12_cv_ready) {
        pthread_cond_wait(&c12_cv_cond, &c12_cv_mutex); /* 等待条件变量 */
    }
    printf("Consumer: Data is consumed\n");
    pthread_mutex_unlock(&c12_cv_mutex);
    return NULL;
}

/* ---- 12.3.3 综合案例：生产者-消费者模型 ----
 * 原文档宏名 BUFFER_SIZE，按工程规范加前缀改为 C12_BUFFER_SIZE */
#define C12_BUFFER_SIZE 5

/* 共享缓冲区（环形） */
static int c12_buffer[C12_BUFFER_SIZE];
static int c12_count = 0;
static int c12_in_idx = 0, c12_out_idx = 0;

static pthread_mutex_t c12_pc_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t c12_not_full = PTHREAD_COND_INITIALIZER;
static pthread_cond_t c12_not_empty = PTHREAD_COND_INITIALIZER;

/* 生产者 */
static void *c12_producer(void *arg) {
    int id = *(int *)arg;
    for (int i = 0; i < 8; i++) {
        int item = id * 100 + i;

        pthread_mutex_lock(&c12_pc_mutex);
        while (c12_count == C12_BUFFER_SIZE) {
            pthread_cond_wait(&c12_not_full, &c12_pc_mutex);  /* 缓冲区满，等待 */
        }

        c12_buffer[c12_in_idx] = item;
        c12_in_idx = (c12_in_idx + 1) % C12_BUFFER_SIZE;
        c12_count++;
        printf("生产者%d: 生产 %d (缓冲区: %d/%d)\n",
               id, item, c12_count, C12_BUFFER_SIZE);

        pthread_cond_signal(&c12_not_empty);  /* 通知消费者 */
        pthread_mutex_unlock(&c12_pc_mutex);

        usleep(100000);  /* 模拟生产耗时 */
    }
    return NULL;
}

/* 消费者 */
static void *c12_consumer(void *arg) {
    int id = *(int *)arg;
    for (int i = 0; i < 8; i++) {
        pthread_mutex_lock(&c12_pc_mutex);
        while (c12_count == 0) {
            pthread_cond_wait(&c12_not_empty, &c12_pc_mutex);  /* 缓冲区空，等待 */
        }

        int item = c12_buffer[c12_out_idx];
        c12_out_idx = (c12_out_idx + 1) % C12_BUFFER_SIZE;
        c12_count--;
        printf("消费者%d: 消费 %d (缓冲区: %d/%d)\n",
               id, item, c12_count, C12_BUFFER_SIZE);

        pthread_cond_signal(&c12_not_full);  /* 通知生产者 */
        pthread_mutex_unlock(&c12_pc_mutex);

        usleep(150000);  /* 模拟消费耗时 */
    }
    return NULL;
}

/* ============================ 案例函数 ============================ */

/* 案例标题：12.1.3 创建线程 */
static void case_12_1_3(void) {
    printf("\n===== 12.1.3 创建线程 =====\n");
    pthread_t thread;
    int value = 42;

    /* 创建线程 */
    if (pthread_create(&thread, NULL, c12_thread_function, &value) != 0) {
        perror("Failed to create thread");
        return; /* 文档原为 return 1，案例函数改为 void 直接返回 */
    }

    /* 等待线程结束 */
    if (pthread_join(thread, NULL) != 0) {
        perror("Failed to join thread");
        return;
    }

    printf("Main thread is done\n");
}

/* 案例标题：12.1.4 线程的终止（pthread_cancel 受控演示） */
static void case_12_1_4(void) {
    printf("\n===== 12.1.4 线程的终止 =====\n");
    /* 文档说明：线程函数执行完毕后自动终止；也可用 pthread_cancel 强制终止。
     * 这里用受控方式演示：让子线程循环休眠，主线程在 50ms 后取消它，
     * 不会出现无限等待。 */
    pthread_t thread;

    if (pthread_create(&thread, NULL, c12_cancel_worker, NULL) != 0) {
        printf("创建线程失败\n");
        return;
    }

    usleep(50000); /* 让子线程先跑几轮 */

    printf("主线程: 调用 pthread_cancel 取消工作线程\n");
    pthread_cancel(thread);

    void *retval = NULL;
    pthread_join(thread, &retval); /* 取消后也必须 join 回收资源 */
    if (retval == PTHREAD_CANCELED) {
        printf("主线程: 线程已被取消（join 返回 PTHREAD_CANCELED）\n");
    } else {
        printf("主线程: 线程已正常结束（在取消前跑完了循环）\n");
    }
    printf("提示: pthread_cancel 是异步强杀，清理资源要小心，实际开发慎用\n");
}

/* 案例标题：12.1.5 线程分离（pthread_detach） */
static void case_12_1_5(void) {
    printf("\n===== 12.1.5 线程分离 =====\n");
    pthread_t thread;

    if (pthread_create(&thread, NULL, c12_detach_worker, NULL) != 0) {
        printf("创建线程失败\n");
        return;
    }
    pthread_detach(thread); /* 分离后线程结束自动释放资源，不能再 join */

    printf("主线程: 线程已分离，继续做自己的事\n");
    usleep(120000); /* 等分离线程跑完，便于观察输出 */
    printf("主线程: 分离线程的资源由系统自动回收，无需也无法 pthread_join\n");
}

/* 案例标题：12.1.6 线程属性（pthread_attr_t） */
static void case_12_1_6(void) {
    printf("\n===== 12.1.6 线程属性 =====\n");
    pthread_t thread;
    pthread_attr_t attr;

    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED); /* 设置线程为分离状态 */
    if (pthread_create(&thread, &attr, c12_attr_worker, NULL) != 0) {
        printf("创建线程失败\n");
        pthread_attr_destroy(&attr);
        return;
    }
    pthread_attr_destroy(&attr);

    usleep(10000); /* 稍等，确保分离线程已在运行 */
    int rc = pthread_join(thread, NULL);
    printf("对分离线程 pthread_join 返回: %d（非 0 表示不能 join 分离线程）\n", rc);
    usleep(60000); /* 等分离线程自行结束，避免进程退出时线程还在跑 */
}

/* 案例标题：12.1.7 线程返回值 */
static void case_12_1_7(void) {
    printf("\n===== 12.1.7 线程返回值 =====\n");
    pthread_t thread;
    void *retval = NULL;

    pthread_create(&thread, NULL, c12_return_thread, NULL);
    pthread_join(thread, &retval);

    if (retval != NULL) {
        printf("Thread returned: %d\n", *(int *)retval);
        free(retval);
    } else {
        printf("Thread returned: (线程内存分配失败，无返回值)\n");
    }
}

/* 案例标题：12.1.8 综合案例——线程的创建、参数传递与返回值（多线程并行求和） */
static void case_12_1_8(void) {
    printf("\n===== 12.1.8 综合案例: 多线程并行求和 =====\n");
    /* 将1~1000的求和任务分配给4个线程 */
    int num_threads = 4;
    int total = 1000;
    int chunk = total / num_threads;

    pthread_t threads[4];
    c12_TaskParam params[4];

    printf("=== 多线程并行计算 ===\n");
    for (int i = 0; i < num_threads; i++) {
        params[i].id = i + 1;
        params[i].start = i * chunk + 1;
        params[i].end = (i == num_threads - 1) ? total : (i + 1) * chunk;
        pthread_create(&threads[i], NULL, c12_calc_sum, &params[i]);
    }

    /* 收集结果 */
    long total_sum = 0;
    for (int i = 0; i < num_threads; i++) {
        c12_TaskResult *result = NULL;
        pthread_join(threads[i], (void **)&result);
        if (result != NULL) {
            total_sum += result->sum;
            free(result);
        }
    }

    printf("\n总和: %ld (验证: %d)\n", total_sum, total * (total + 1) / 2);

    /* 思考题提示（详见文档 12.1.8） */
    printf("\n思考题提示:\n");
    printf("  1) 循环中传 &i：所有线程共享同一个 i，读到的是循环结束后的值（数据竞争）\n");
    printf("  2) 既不 join 也不 detach：线程资源（描述符、栈）会一直泄漏\n");
    printf("  3) printf 单次调用是线程安全的（输出不交叉损坏），但多线程输出顺序会交错\n");
}

/* 案例标题：12.2.1 多线程使用 */
static void case_12_2_1(void) {
    printf("\n===== 12.2.1 多线程使用 =====\n");
    /* 常见场景：并行计算 / I/O 密集型任务 / GUI 程序（见文档说明） */
    pthread_t threads[3];
    int ids[] = {1, 2, 3};

    for (int i = 0; i < 3; i++) {
        pthread_create(&threads[i], NULL, c12_task, &ids[i]);
    }
    for (int i = 0; i < 3; i++) {
        pthread_join(threads[i], NULL);
    }
}

/* 案例标题：12.2.2 多线程问题（竞态条件，危险写法已注释） */
static void case_12_2_2(void) {
    printf("\n===== 12.2.2 多线程问题 =====\n");
    printf("多线程三大问题: 竞态条件(Race Condition)、死锁(Deadlock)、数据竞争(Data Race)\n");

    /* 文档原危险写法（无锁自增，存在数据竞争，已注释不执行）：
     * static int counter = 0;
     * void *increment(void *arg) {
     *     for (int i = 0; i < 100000; i++) {
     *         counter++;  // 非原子操作！可能丢失更新
     *     }
     *     return NULL;
     * }
     * 两个线程各自增 100000 次，期望 200000，实际结果可能小于 200000。
     * counter++ 展开为「读-改-写」三步，两个线程交错执行时会互相覆盖更新。 */
    printf("危险写法（无锁 counter++）已注释: 两个线程各自增 100000 次，\n");
    printf("  由于「读-改-写」交错，结果常小于 200000；死锁反例同理不真实演示（避免挂死）。\n");

    /* 受控安全呈现：同样的 2 线程各 100000 次，加互斥锁后结果恒为 200000 */
    pthread_t t1, t2;
    c12_counter = 0;
    pthread_create(&t1, NULL, c12_safe_increment, NULL);
    pthread_create(&t2, NULL, c12_safe_increment, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    printf("加互斥锁后的正确写法: counter = %d（期望 200000）\n", c12_counter);
}

/* 案例标题：12.2.3 思考和疑惑（问答整理） */
static void case_12_2_3(void) {
    printf("\n===== 12.2.3 思考和疑惑 =====\n");
    printf("Q1: 线程越多越好吗？\n");
    printf("A1: 不是。线程数超过 CPU 核心数后，频繁的上下文切换反而降低性能。\n");
    printf("    通常线程数设为 CPU 核心数或核心数 + 1。\n\n");
    printf("Q2: 线程和进程的区别？\n");
    printf("A2: 进程有独立的地址空间，线程共享进程地址空间。\n");
    printf("    线程创建和切换的开销比进程小得多。\n\n");
    printf("Q3: 如何避免竞态条件？\n");
    printf("A3: 使用互斥锁、原子操作、读写锁等同步机制保护共享数据。\n");
}

/* 案例标题：12.3.1 互斥锁 Mutex */
static void case_12_3_1(void) {
    printf("\n===== 12.3.1 互斥锁 Mutex =====\n");
    /* 互斥锁保证同一时间只有一个线程访问共享资源：
     * 两个线程各自增 100000 次，加锁后结果一定是 200000 */
    pthread_t thread1, thread2;

    c12_shared_value = 0;
    pthread_create(&thread1, NULL, c12_mutex_worker, NULL);
    pthread_create(&thread2, NULL, c12_mutex_worker, NULL);

    pthread_join(thread1, NULL);
    pthread_join(thread2, NULL);

    printf("Shared value = %d\n", c12_shared_value);
}

/* 案例标题：12.3.2 条件变量 */
static void case_12_3_2(void) {
    printf("\n===== 12.3.2 条件变量 =====\n");
    /* 条件变量用于线程间通信，通常与互斥锁一起使用。
     * 即使生产者先执行完，消费者在锁内检查 ready 也不会漏掉通知。 */
    pthread_t thread1, thread2;

    c12_cv_ready = 0;
    pthread_create(&thread1, NULL, c12_cv_consumer, NULL);
    pthread_create(&thread2, NULL, c12_cv_producer, NULL);

    pthread_join(thread1, NULL);
    pthread_join(thread2, NULL);
}

/* 案例标题：12.3.3 综合案例——生产者-消费者模型 */
static void case_12_3_3(void) {
    printf("\n===== 12.3.3 综合案例: 生产者-消费者模型 =====\n");
    pthread_t prod_threads[2], cons_threads[2];
    int prod_ids[] = {1, 2};
    int cons_ids[] = {1, 2};

    printf("=== 生产者-消费者模型 ===\n");

    /* 创建2个生产者和2个消费者 */
    for (int i = 0; i < 2; i++) {
        pthread_create(&prod_threads[i], NULL, c12_producer, &prod_ids[i]);
        pthread_create(&cons_threads[i], NULL, c12_consumer, &cons_ids[i]);
    }

    for (int i = 0; i < 2; i++) {
        pthread_join(prod_threads[i], NULL);
        pthread_join(cons_threads[i], NULL);
    }

    /* 销毁同步原语 */
    pthread_mutex_destroy(&c12_pc_mutex);
    pthread_cond_destroy(&c12_not_full);
    pthread_cond_destroy(&c12_not_empty);

    printf("\n所有线程完成\n");

    /* 思考题提示（详见文档 12.3.3） */
    printf("\n思考题提示:\n");
    printf("  1) wait 放在 while 中: 防止虚假唤醒(spurious wakeup)——被唤醒时条件未必成立\n");
    printf("  2) signal 只唤醒一个等待者，broadcast 唤醒全部；多消费者争抢同一资源时宜用 signal\n");
    printf("  3) 其他同步机制: 信号量、读写锁、原子操作等；信号量有计数，互斥锁只有 0/1 两态\n");
}

/* ============================ 菜单骨架 ============================ */

typedef struct CaseItem { const char* id; const char* title; void (*fn)(void); } CaseItem;
static const CaseItem kCases[] = {
    {"12.1.3", "创建线程 pthread_create", case_12_1_3},
    {"12.1.4", "线程的终止 pthread_cancel", case_12_1_4},
    {"12.1.5", "线程分离 pthread_detach", case_12_1_5},
    {"12.1.6", "线程属性 pthread_attr_t", case_12_1_6},
    {"12.1.7", "线程返回值 pthread_exit", case_12_1_7},
    {"12.1.8", "综合案例: 多线程并行求和", case_12_1_8},
    {"12.2.1", "多线程使用", case_12_2_1},
    {"12.2.2", "多线程问题: 竞态条件", case_12_2_2},
    {"12.2.3", "思考和疑惑(问答)", case_12_2_3},
    {"12.3.1", "互斥锁 Mutex", case_12_3_1},
    {"12.3.2", "条件变量", case_12_3_2},
    {"12.3.3", "综合案例: 生产者-消费者", case_12_3_3},
};

static void print_menu(void) {
    printf("\n========== 第 12 章 线程和锁 案例菜单 ==========\n");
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
