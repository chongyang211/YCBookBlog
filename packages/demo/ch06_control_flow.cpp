/*
 * 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/06.流程语句.md
 * 章节标题: 第 6 章 C++ 流程语句
 * 编译命令: clang++ -std=c++20 -Wall ch06_control_flow.cpp -o ch06
 * 用法说明:
 *   ./ch06          进交互菜单（输入案例编号或序号运行，a=全部运行，q=退出）
 *   ./ch06 6.2.7    直接运行指定案例（支持前缀匹配，如 ./ch06 6.3）
 *
 * 说明：
 *   1. 每个文档小节对应一个 case_x_y_z() 函数，编号与文档小节一致；
 *      一个小节内含多个示例/训练题时，在同一函数内用子横幅依次运行。
 *   2. 文档中等待用户输入（cin）的示例一律改为硬编码数据，注释中说明。
 *   3. "故意写错"的危险示例已注释掉并打印说明，所有真正执行的代码都是安全的。
 */

#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <functional>
#include <iomanip>
#include <cmath>
#include <memory>

// ---------------------------------------------------------------------------
// 6.4.4 使用的 goto 错误处理示例。
// 改编说明：文档原样代码在 C++ 中无法编译——goto 不能跳过带初始化的变量声明
// （C 语言允许，Linux 内核是 C 代码）。这里按文档语义改为"先声明后赋值"，
// 保留"向后 goto 做逆序资源清理"的核心模式。
// ---------------------------------------------------------------------------
static int ch06_doSomethingWithGoto() {
    int* buf1 = nullptr;
    int* buf2 = nullptr;
    int* buf3 = nullptr;

    buf1 = new int[100];
    if (buf1 == nullptr) goto fail1;

    buf2 = new int[200];
    if (buf2 == nullptr) goto fail2;

    buf3 = new int[300];
    if (buf3 == nullptr) goto fail3;

    // ... 正常逻辑 ...
    buf1[0] = 1;
    buf2[0] = 2;
    buf3[0] = 3;

    delete[] buf3;
    delete[] buf2;
    delete[] buf1;
    return 0;

fail3:
    delete[] buf2;
fail2:
    delete[] buf1;
fail1:
    return -1;
}

// RAII 现代替代方案：unique_ptr 自动释放，彻底消除手动清理（文档 6.4.4）
static int ch06_doSomethingModern() {
    auto buf1 = std::make_unique<int[]>(100);
    auto buf2 = std::make_unique<int[]>(200);
    auto buf3 = std::make_unique<int[]>(300);
    // 如果任何分配失败，前面的unique_ptr会自动释放
    // 函数结束时，所有资源自动释放
    buf1[0] = 1;
    buf2[0] = 2;
    buf3[0] = 3;
    return 0;
}

// 6.2.9 训练3：两段等价代码，供 clang++ -S -O2 观察汇编差异（文档原文）
static int ch06_classify_if(int x) {
    if (x == 0) return 10;
    else if (x == 1) return 20;
    else if (x == 2) return 30;
    else if (x == 3) return 40;
    else return 50;
}

static int ch06_classify_switch(int x) {
    switch (x) {
        case 0: return 10;
        case 1: return 20;
        case 2: return 30;
        case 3: return 40;
        default: return 50;
    }
}

// ===========================================================================
// 案例函数
// ===========================================================================

// ---------- 6.1.1 综合案例：三种流程结构综合演示 ----------
static void case_6_1_1() {
    std::cout << "\n===== 6.1.1 综合案例：三种流程结构综合演示 =====\n";
    using namespace std;
    // 1. 顺序结构：按顺序执行
    cout << "=== 顺序结构 ===" << endl;
    int a = 10;
    int b = 20;
    int sum = a + b;
    cout << "a + b = " << sum << endl;  // 按顺序：声明->计算->输出

    // 2. 选择结构：根据条件分支
    cout << "\n=== 选择结构 ===" << endl;
    if (sum > 25) {
        cout << "sum大于25" << endl;
    } else {
        cout << "sum不大于25" << endl;
    }

    // 3. 循环结构：重复执行
    cout << "\n=== 循环结构 ===" << endl;
    int total = 0;
    for (int i = 1; i <= 10; ++i) {
        total += i;
    }
    cout << "1到10的和: " << total << endl;

    // 综合：用三种结构实现猜数字（简化版）
    cout << "\n=== 综合应用 ===" << endl;
    int secret = 7;    // 顺序：设定目标
    int guess = 1;
    while (guess <= 10) {       // 循环：逐个尝试
        if (guess == secret) {  // 选择：判断是否猜中
            cout << "猜中了！数字是 " << guess << endl;
            break;
        }
        guess++;
    }

    cout << "\n【思考题】\n"
         << "1. 只用\"顺序\"和\"选择\"就能实现循环（goto或递归），为什么还需要专门的循环结构？\n"
         << "2. 为什么任何程序都可以用这三种基本结构实现（结构化定理）？\n"
         << "3. 函数调用属于三种基本结构中的哪一种？还是一种独立的流程控制方式？\n";
}

// ---------- 6.2.1 if语句（概念说明，文档本节无代码） ----------
static void case_6_2_1() {
    std::cout << "\n===== 6.2.1 if语句 =====\n";
    std::cout << "作用：执行满足条件的语句\n";
    std::cout << "if语句的三种形式：\n";
    std::cout << "  * 单行格式if语句： if(条件){ 条件满足执行的语句 }\n";
    std::cout << "  * 多行格式if语句： if(条件){...}else{...}\n";
    std::cout << "  * 多条件的if语句： if(...){...}else if(...){...}else{...}\n";
    std::cout << "（本节为概念介绍，具体示例见 6.2.2 ~ 6.2.5）\n";
}

// ---------- 6.2.2 单行格式if语句 ----------
// 改编说明：原文用 cin 输入分数，这里硬编码 score = 650
static void case_6_2_2() {
    std::cout << "\n===== 6.2.2 单行格式if语句 =====\n";
    using namespace std;
    // 选择结构-单行if语句
    // 输入一个分数，如果分数大于600分，视为考上一本大学，并在屏幕上打印
    cout << "请输入一个分数：（示例硬编码为 650）" << endl;
    int score = 650;
    cout << "您输入的分数为： " << score << endl;
    // if语句
    // 注意事项，在if判断语句后面，不要加分号
    if (score > 600) {
        cout << "我考上了一本大学！！！" << endl;
    }
    // 注意：if条件表达式后不要加分号
}

// ---------- 6.2.3 if-else语句 ----------
// 改编说明：原文用 cin 输入分数，这里硬编码 score = 580
static void case_6_2_3() {
    std::cout << "\n===== 6.2.3 if-else语句 =====\n";
    using namespace std;
    cout << "请输入考试分数：（示例硬编码为 580）" << endl;
    int score = 580;
    if (score > 600) {
        cout << "我考上了一本大学" << endl;
    } else {
        cout << "我未考上一本大学" << endl;
    }
}

// ---------- 6.2.4 多条件的if语句 ----------
// 改编说明：原文用 cin 输入一个分数，这里用多组硬编码分数依次演示各分支
static void case_6_2_4() {
    std::cout << "\n===== 6.2.4 多条件的if语句 =====\n";
    using namespace std;
    int testScores[] = {650, 520, 450, 380};
    for (int score : testScores) {
        cout << "---- score = " << score << " ----" << endl;
        if (score > 600) {
            cout << "我考上了一本大学" << endl;
        } else if (score > 500) {
            cout << "我考上了二本大学" << endl;
        } else if (score > 400) {
            cout << "我考上了三本大学" << endl;
        } else {
            cout << "我未考上本科" << endl;
        }
    }
}

// ---------- 6.2.5 嵌套if语句 ----------
// 改编说明：原文用 cin 输入一个分数，这里用多组硬编码分数依次演示各分支
static void case_6_2_5() {
    std::cout << "\n===== 6.2.5 嵌套if语句 =====\n";
    using namespace std;
    // 一本分数中：大于700考入北大，大于650考入清华，大于600考入人大
    int testScores[] = {720, 660, 620, 520, 450, 380};
    for (int score : testScores) {
        cout << "---- score = " << score << " ----" << endl;
        if (score > 600) {
            cout << "我考上了一本大学" << endl;
            if (score > 700) {
                cout << "我考上了北大" << endl;
            } else if (score > 650) {
                cout << "我考上了清华" << endl;
            } else {
                cout << "我考上了人大" << endl;
            }
        } else if (score > 500) {
            cout << "我考上了二本大学" << endl;
        } else if (score > 400) {
            cout << "我考上了三本大学" << endl;
        } else {
            cout << "我未考上本科" << endl;
        }
    }
}

// ---------- 6.2.6 三目运算符 ----------
static void case_6_2_6() {
    std::cout << "\n===== 6.2.6 三目运算符 =====\n";
    using namespace std;
    int a = 10;
    int b = 20;
    int c = 0;
    c = a > b ? a : b;
    cout << "c = " << c << endl;
    // C++中三目运算符返回的是变量,可以继续赋值
    (a > b ? a : b) = 100;
    cout << "a = " << a << endl;
    cout << "b = " << b << endl;
    cout << "c = " << c << endl;
    // 总结：和if语句比较，三目运算符优点是短小整洁，缺点是如果用嵌套，结构不清晰
}

// ---------- 6.2.7 switch语句 ----------
// 改编说明：原文用 cin 输入评分，这里用多组硬编码评分依次演示各分支
static void case_6_2_7() {
    std::cout << "\n===== 6.2.7 switch语句 =====\n";
    using namespace std;
    // 请给电影评分
    // 10 ~ 9   经典
    // 8 ~ 7    非常好 / 一般
    // 6 ~ 5    一般
    // 5分以下  烂片
    int testScores[] = {10, 8, 6, 3};
    for (int score : testScores) {
        cout << "---- score = " << score << " ----" << endl;
        switch (score) {
            case 10:
            case 9:
                cout << "经典" << endl;
                break;
            case 8:
                cout << "非常好" << endl;
                break;
            case 7:
            case 6:
                cout << "一般" << endl;
                break;
            default:
                cout << "烂片" << endl;
                break;
        }
    }
    // 注意1：switch语句中表达式类型只能是整型或者字符型
    // 注意2：case里如果没有break，那么程序会一直向下执行
    // 总结：与if语句比，switch结构清晰、执行效率高，缺点是不可以判断区间
}

// ---------- 6.2.8 选择结构底层原理（概念说明） ----------
static void case_6_2_8() {
    std::cout << "\n===== 6.2.8 选择结构底层原理 =====\n";
    std::cout << "1. if-else 的汇编翻译：CMP 比较（本质是减法）+ 条件跳转指令（jle 等）。\n";
    std::cout << "   伪码：mov eax,[x]; cmp eax,10; jle ELSE_BRANCH; ...; jmp END_IF\n";
    std::cout << "2. switch 与 if-else：少量分支(2-3个)性能几乎无区别；case 多且值连续时，\n";
    std::cout << "   编译器把 switch 优化为跳转表（Jump Table），查表跳转 O(1)，if-else 链最坏 O(n)。\n";
    std::cout << "3. case 值稀疏（如 1, 100, 10000）时不会生成跳转表，改用二分查找或 if-else 链。\n";
    std::cout << "4. 三目运算符底层与 if-else 等价，但现代 CPU 的条件移动指令 CMOVcc 可以不跳转完成选择，\n";
    std::cout << "   避免分支预测失败惩罚（约10-20个时钟周期），某些性能关键路径更快。\n";
    std::cout << "可用 clang++ -S 生成汇编代码验证。\n";
}

// ---------- 6.2.9 选择结构训练题（训练1/2/3） ----------
static void case_6_2_9() {
    using namespace std;
    // ---- 训练1：if-else 分数等级转换器（数据硬编码，原文数据不变） ----
    cout << "\n----- 6.2.9 训练1：分数等级转换器 ----" << endl;
    int scores[] = {95, 87, 72, 63, 45, 88, 91, 55, 76, 82};
    int countA = 0, countB = 0, countC = 0, countD = 0, countF = 0;

    for (int score : scores) {
        char grade;
        if (score >= 90) { grade = 'A'; countA++; }
        else if (score >= 80) { grade = 'B'; countB++; }
        else if (score >= 70) { grade = 'C'; countC++; }
        else if (score >= 60) { grade = 'D'; countD++; }
        else { grade = 'F'; countF++; }
        cout << score << " -> " << grade << endl;
    }

    cout << "\n统计: A=" << countA << " B=" << countB
         << " C=" << countC << " D=" << countD << " F=" << countF << endl;
    cout << "思考：如果把 if-else 链改成 switch(score / 10)，代码会更简洁吗？性能会更好吗？" << endl;

    // ---- 训练2：switch 简易计算器（运算数硬编码 num1=10, num2=3） ----
    cout << "\n----- 6.2.9 训练2：简易命令行计算器 ----" << endl;
    double num1 = 10, num2 = 3;
    char ops[] = {'+', '-', '*', '/', '%'};

    for (char op : ops) {
        cout << num1 << " " << op << " " << num2 << " = ";
        switch (op) {
            case '+': cout << num1 + num2; break;
            case '-': cout << num1 - num2; break;
            case '*': cout << num1 * num2; break;
            case '/':
                if (num2 != 0) cout << num1 / num2;
                else cout << "除零错误";
                break;
            case '%':
                cout << static_cast<int>(num1) % static_cast<int>(num2);
                break;
            default: cout << "不支持的运算符";
        }
        cout << endl;
    }
    cout << "思考：如果不写 break，会发生 fall-through。C++17 的 [[fallthrough]] 属性的作用是什么？" << endl;

    // ---- 训练3：比较 if-else 和 switch 的编译结果 ----
    cout << "\n----- 6.2.9 训练3：if-else vs switch ----" << endl;
    int testX[] = {0, 1, 2, 3, 7};
    for (int x : testX) {
        cout << "x=" << x << ": classify_if=" << ch06_classify_if(x)
             << ", classify_switch=" << ch06_classify_switch(x) << endl;
    }
    cout << "观察：用 clang++ -S -O2 生成汇编，编译器是否对两者生成相同的代码？switch是否用了跳转表？" << endl;
}

// ---------- 6.2.10 综合案例：用选择结构实现简易菜单系统 ----------
// 改编说明：原文用 cin 读取菜单选项/学生编号/统计方式，
// 这里硬编码依次模拟选择 1(查成绩)、2(改成绩: 编号0 新分95)、3(统计: 方式1平均分)、4(退出)
static void case_6_2_10() {
    std::cout << "\n===== 6.2.10 综合案例：简易菜单系统 =====\n";
    using namespace std;

    auto runMenu = [](int choice, int id, int newScore, int mode) {
        cout << "\n>>>>> 本次模拟选择: " << choice << " <<<<<" << endl;
        if (choice == 1) {
            cout << "--- 成绩列表 ---" << endl;
            int scores[] = {85, 92, 78, 96};
            string names[] = {"张三", "李四", "王五", "赵六"};
            for (int i = 0; i < 4; ++i) {
                string level;
                // 嵌套if：成绩等级判断
                if (scores[i] >= 90) level = "优秀";
                else if (scores[i] >= 80) level = "良好";
                else if (scores[i] >= 60) level = "及格";
                else level = "不及格";
                cout << names[i] << ": " << scores[i] << " (" << level << ")" << endl;
            }
        } else if (choice == 2) {
            cout << "请输入学生编号和新成绩: （示例硬编码 编号=" << id << " 新成绩=" << newScore << "）" << endl;
            // 三目运算符：快速判断
            string result = (newScore >= 0 && newScore <= 100) ? "修改成功" : "分数无效";
            cout << result << endl;
        } else if (choice == 3) {
            // switch语句：统计方式选择
            cout << "统计方式: 1.平均分 2.最高分 3.最低分（示例硬编码 mode=" << mode << "）" << endl;
            int scores[] = {85, 92, 78, 96};
            switch (mode) {
                case 1: {
                    int sum = 0;
                    for (int s : scores) sum += s;
                    cout << "平均分: " << sum / 4.0 << endl;
                    break;
                }
                case 2:
                    cout << "最高分: 96" << endl;
                    break;
                case 3:
                    cout << "最低分: 78" << endl;
                    break;
                default:
                    cout << "无效选择" << endl;
            }
        } else {
            cout << "退出系统，再见！" << endl;
        }
    };

    cout << "======= 学生管理系统 =======" << endl;
    cout << "1. 查看成绩" << endl;
    cout << "2. 修改成绩" << endl;
    cout << "3. 成绩统计" << endl;
    cout << "4. 退出系统" << endl;

    runMenu(1, 0, 0, 0);    // 查看成绩
    runMenu(2, 0, 95, 0);   // 修改成绩
    runMenu(3, 0, 0, 1);    // 成绩统计（平均分）
    runMenu(4, 0, 0, 0);    // 退出系统

    cout << "\n【思考题】\n"
         << "1. if-else链和switch语句在性能上有差异吗？编译器对switch做了什么优化？\n"
         << "2. C++17 的 if 初始化器（if (int x = getValue(); x > 0)）有什么好处？\n"
         << "3. 分支非常多时，除了 switch 还有什么更好的设计方式？（提示：函数指针表或策略模式）\n";
}

// ---------- 6.3.1 while循环语句 ----------
static void case_6_3_1() {
    std::cout << "\n===== 6.3.1 while循环语句 =====\n";
    using namespace std;
    // 局部变量声明
    int a = 10;
    // while 循环执行
    while (a < 20) {
        cout << "a 的值：" << a << endl;
        a++;
    }
    // 注意：在执行循环语句时候，程序必须提供跳出循环的出口，否则出现死循环
}

// ---------- 6.3.2 do...while循环语句 ----------
static void case_6_3_2() {
    std::cout << "\n===== 6.3.2 do...while循环语句 =====\n";
    using namespace std;
    // 局部变量声明
    int a = 10;
    // do 循环执行
    do {
        cout << "a 的值：" << a << endl;
        a = a + 1;
    } while (a < 20);
    // 总结：与while循环区别在于，do...while先执行一次循环语句，再判断循环条件
}

// ---------- 6.3.3 for循环语句 ----------
static void case_6_3_3() {
    std::cout << "\n===== 6.3.3 for循环语句 =====\n";
    using namespace std;
    // for 循环执行
    for (int a = 10; a < 20; a = a + 1) {
        cout << "a 的值：" << a << endl;
    }
    // 注意：for循环中的表达式，要用分号进行分隔
    // 总结：while/do...while/for都是常用循环语句，for结构比较清晰，比较常用
}

// ---------- 6.3.4 嵌套循环 ----------
static void case_6_3_4() {
    std::cout << "\n===== 6.3.4 嵌套循环 =====\n";
    using namespace std;
    // 外层循环执行1次，内层循环执行1轮
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 10; j++) {
            cout << "*" << " ";
        }
        cout << endl;
    }
}

// ---------- 6.3.5 循环结构底层原理（循环优化的可运行演示） ----------
static void case_6_3_5() {
    std::cout << "\n===== 6.3.5 循环结构底层原理 =====\n";
    using namespace std;
    cout << "所有循环在底层都是 条件跳转 + 无条件跳转 的组合，CPU 没有\"循环\"的概念。\n";
    cout << "while/for 底层完全等价；do-while 把条件判断放在循环末尾，少一条跳转指令。\n\n";

    // 1. 循环展开（Loop Unrolling）：文档示例的可运行版本
    cout << "=== 循环展开（普通版 vs 手写展开版，结果应一致）===" << endl;
    const int n = 100;
    int arr1[n];
    int arr2[n];
    for (int i = 0; i < n; ++i) arr1[i] = arr2[i] = i;
    // 原始代码
    for (int i = 0; i < n; i++) {
        arr1[i] = arr1[i] * 2;
    }
    // 编译器展开后（伪代码→可运行版）
    for (int i = 0; i < n; i += 4) {
        arr2[i]     = arr2[i]     * 2;
        arr2[i + 1] = arr2[i + 1] * 2;
        arr2[i + 2] = arr2[i + 2] * 2;
        arr2[i + 3] = arr2[i + 3] * 2;
    }
    bool same = true;
    for (int i = 0; i < n; ++i) if (arr1[i] != arr2[i]) { same = false; break; }
    cout << "两种写法结果一致: " << boolalpha << same << endl;

    // 2. 强度削减（Strength Reduction）：乘法替换为加法
    cout << "\n=== 强度削减（乘法下标 vs 累加偏移，结果应一致）===" << endl;
    int m = 10;
    int a1[40] = {0};
    int a2[40] = {0};
    // 原始代码
    for (int i = 0; i < m; i++) {
        a1[i * 4] = 0;  // 每次乘法
    }
    // 优化后
    int offset = 0;
    for (int i = 0; i < m; i++) {
        a2[offset] = 0;  // 加法替代乘法
        offset += 4;
    }
    same = true;
    for (int i = 0; i < 40; ++i) if (a1[i] != a2[i]) { same = false; break; }
    cout << "两种写法结果一致: " << boolalpha << same << endl;

    cout << "\n其他优化：循环不变量外提（Loop-Invariant Code Motion）、自动向量化（SIMD）。\n";
    cout << "可用 clang++ -O2 -Rpass=loop-vectorize 查看向量化报告，编译器优化后的代码甚至可能比手写汇编更快。\n";
}

// ---------- 6.3.6 循环结构训练题（训练1/2/3） ----------
static void case_6_3_6() {
    using namespace std;
    // ---- 训练1：三种循环计算斐波那契数列前20项 ----
    cout << "\n----- 6.3.6 训练1：三种循环写斐波那契 ----" << endl;
    // while版本
    cout << "=== while ===" << endl;
    int a = 0, b = 1, count = 0;
    while (count < 20) {
        cout << a << " ";
        int temp = a + b;
        a = b;
        b = temp;
        count++;
    }
    cout << endl;

    // for版本
    cout << "=== for ===" << endl;
    a = 0; b = 1;
    for (int i = 0; i < 20; i++) {
        cout << a << " ";
        int temp = a + b;
        a = b;
        b = temp;
    }
    cout << endl;

    // do-while版本
    cout << "=== do-while ===" << endl;
    a = 0; b = 1; count = 0;
    do {
        cout << a << " ";
        int temp = a + b;
        a = b;
        b = temp;
        count++;
    } while (count < 20);
    cout << endl;
    cout << "思考：三种写法产生完全相同的输出，但哪种最适合这个场景？为什么？" << endl;

    // ---- 训练2：嵌套循环打印杨辉三角前10行 ----
    cout << "\n----- 6.3.6 训练2：杨辉三角 ----" << endl;
    const int rows = 10;
    int triangle[rows][rows] = {};

    for (int i = 0; i < rows; i++) {
        triangle[i][0] = 1;  // 每行第一个元素为1
        triangle[i][i] = 1;  // 每行最后一个元素为1
        for (int j = 1; j < i; j++) {
            triangle[i][j] = triangle[i - 1][j - 1] + triangle[i - 1][j];
        }
    }

    // 格式化输出
    for (int i = 0; i < rows; i++) {
        cout << string((rows - i) * 2, ' ');  // 前导空格
        for (int j = 0; j <= i; j++) {
            cout << setw(4) << triangle[i][j];
        }
        cout << endl;
    }
    cout << "思考：这段代码的时间复杂度是多少？如果只需要第n行的值，能否不用二维数组？" << endl;

    // ---- 训练3：判断素数并找出1-1000内的所有素数 ----
    cout << "\n----- 6.3.6 训练3：素数筛选 ----" << endl;
    auto isPrime = [](int n) -> bool {
        if (n < 2) return false;
        if (n < 4) return true;
        if (n % 2 == 0 || n % 3 == 0) return false;
        // 优化：只检查 6k±1 形式的因子
        for (int i = 5; i <= sqrt(n); i += 6) {
            if (n % i == 0 || n % (i + 2) == 0)
                return false;
        }
        return true;
    };

    int primeCount = 0;
    for (int i = 2; i <= 1000; i++) {
        if (isPrime(i)) {
            cout << i << " ";
            primeCount++;
        }
    }
    cout << "\n共 " << primeCount << " 个素数" << endl;
    cout << "思考：isPrime 中为什么只需要检查到 sqrt(n)？6k±1 优化的原理是什么？" << endl;
}

// ---------- 6.3.7 综合案例：用循环解决实际问题集 ----------
// 改编说明：原文的输入验证和菜单循环使用 cin，这里用硬编码的输入队列模拟：
// 输入验证依次"输入"150(非法)→75(合法)；菜单依次选择 1→2→0(退出)
static void case_6_3_7() {
    std::cout << "\n===== 6.3.7 综合案例：循环解决实际问题集 =====\n";
    using namespace std;

    // 1. while循环：输入验证（至少执行到输入合法）
    cout << "=== while: 输入验证 ===" << endl;
    int inputs[] = {150, 75};   // 模拟用户输入：先输入非法值，再输入合法值
    int inIdx = 0;
    auto nextInput = [&inputs, &inIdx]() { return inputs[inIdx++]; };

    cout << "请输入1-100的数字: ";
    int input = nextInput();
    while (input < 1 || input > 100) {
        cout << "输入无效，请重新输入: ";
        input = nextInput();
    }
    cout << "你输入了: " << input << endl;

    // 2. do-while循环：至少执行一次的菜单
    cout << "\n=== do-while: 菜单循环 ===" << endl;
    int choices[] = {1, 2, 0};  // 模拟用户依次选择 计算→查询→退出
    int chIdx = 0;
    auto nextChoice = [&choices, &chIdx]() { return choices[chIdx++]; };
    int choice;
    do {
        cout << "1.计算 2.查询 0.退出 >> ";
        choice = nextChoice();
        cout << choice << endl;
        if (choice == 1) cout << "执行计算..." << endl;
        else if (choice == 2) cout << "执行查询..." << endl;
    } while (choice != 0);
    cout << "已退出" << endl;

    // 3. for循环：经典数学问题
    cout << "\n=== for: 求阶乘 ===" << endl;
    int n = 10;
    long long factorial = 1;
    for (int i = 1; i <= n; ++i) {
        factorial *= i;
    }
    cout << n << "! = " << factorial << endl;

    // 4. 范围for循环（C++11）
    cout << "\n=== 范围for ===" << endl;
    int arr[] = {3, 1, 4, 1, 5, 9};
    int maxVal = arr[0];
    for (int val : arr) {
        if (val > maxVal) maxVal = val;
    }
    cout << "最大值: " << maxVal << endl;

    // 5. 嵌套循环：九九乘法表
    cout << "\n=== 嵌套循环: 乘法表 ===" << endl;
    for (int i = 1; i <= 9; ++i) {
        for (int j = 1; j <= i; ++j) {
            cout << j << "x" << i << "=" << i * j << "\t";
        }
        cout << endl;
    }

    cout << "\n【思考题】\n"
         << "1. while(true)+break vs do-while(condition)，你更倾向哪种？各有什么优缺点？\n"
         << "2. 范围for循环和传统for循环相比有什么优势？什么场景下不能使用范围for？\n"
         << "3. 编译器的-O2优化能自动做到循环不变量外提吗？\n";
}

// ---------- 6.4.1 break语句（示例1/2/3） ----------
static void case_6_4_1() {
    using namespace std;
    // ---- 示例1：在switch语句中使用break ----
    // 改编说明：原文用 cin 输入难度编号，这里硬编码 num = 2
    cout << "\n----- 6.4.1 示例1：switch中的break ----" << endl;
    cout << "请选择您挑战副本的难度：" << endl;
    cout << "1、普通" << endl;
    cout << "2、中等" << endl;
    cout << "3、困难" << endl;
    int num = 2;  // 硬编码选择
    cout << "（示例硬编码选择 " << num << "）" << endl;
    switch (num) {
        case 1:
            cout << "您选择的是普通难度" << endl;
            break;
        case 2:
            cout << "您选择的是中等难度" << endl;
            break;
        case 3:
            cout << "您选择的是困难难度" << endl;
            break;
    }

    // ---- 示例2：在循环语句中用break ----
    cout << "\n----- 6.4.1 示例2：循环中的break ----" << endl;
    for (int i = 0; i < 10; i++) {
        if (i == 5) {
            break;  // 跳出循环语句
        }
        cout << i << endl;
    }

    // ---- 示例3：在嵌套循环语句中使用break，退出内层循环 ----
    cout << "\n----- 6.4.1 示例3：嵌套循环中的break ----" << endl;
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 10; j++) {
            if (j == 5) {
                break;
            }
            cout << "*" << " ";
        }
        cout << endl;
    }
}

// ---------- 6.4.2 continue语句 ----------
static void case_6_4_2() {
    std::cout << "\n===== 6.4.2 continue语句 =====\n";
    using namespace std;
    for (int i = 0; i < 100; i++) {
        if (i % 2 == 0) {
            continue;
        }
        cout << i << endl;
    }
    // 注意：continue并没有使整个循环终止，而break会跳出循环
}

// ---------- 6.4.3 goto语句 ----------
static void case_6_4_3() {
    std::cout << "\n===== 6.4.3 goto语句 =====\n";
    using namespace std;
    cout << "1" << endl;
    goto FLAG;
    cout << "2" << endl;
    cout << "3" << endl;
    cout << "4" << endl;
FLAG:
    cout << "5" << endl;
    // 输出：1 5
    // 注意：在程序中不建议使用goto语句，以免造成程序流程混乱
}

// ---------- 6.4.4 跳转语句底层原理（goto错误处理 + RAII） ----------
static void case_6_4_4() {
    std::cout << "\n===== 6.4.4 跳转语句底层原理 =====\n";
    using namespace std;
    cout << "break 翻译为无条件跳转 jmp（跳到循环结束后）；continue 也是 jmp（跳到条件判断/步进处）。\n";
    cout << "goto 直接对应一条 jmp 指令，没有任何附加逻辑。\n\n";

    cout << "=== Linux 内核式的 goto 错误处理（见文件头部 ch06_doSomethingWithGoto）===" << endl;
    int ret = ch06_doSomethingWithGoto();
    cout << "doSomething() 返回 " << ret << "（0=成功；goto 不能跳过带初始化的声明，故示例改为先声明后赋值）" << endl;
    cout << "这种\"向后 goto\"模式清晰表达了资源释放的逆序关系，避免了深层嵌套的 if-else。\n";

    cout << "\n=== C++ 中更好的替代方案：RAII ===" << endl;
    ret = ch06_doSomethingModern();
    cout << "doSomethingModern() 返回 " << ret << "，unique_ptr 在函数结束时自动释放所有资源。" << endl;
    cout << "在现代 C++ 中用 RAII/智能指针替代 goto 清理；但 C 语言和内核编程中，goto 错误处理仍是最佳实践。\n";
}

// ---------- 6.4.5 跳转语句训练题（训练1/2/3） ----------
static void case_6_4_5() {
    using namespace std;
    // ---- 训练1：break 提前退出的文本搜索 ----
    cout << "\n----- 6.4.5 训练1：文本搜索 ----" << endl;
    string words[] = {"apple", "banana", "cherry", "date", "elderberry",
                      "fig", "grape", "honeydew", "kiwi", "lemon"};
    int size = sizeof(words) / sizeof(words[0]);
    string target = "fig";

    int foundIndex = -1;
    int comparisons = 0;
    for (int i = 0; i < size; i++) {
        comparisons++;
        if (words[i] == target) {
            foundIndex = i;
            break;  // 找到后立即退出
        }
    }

    if (foundIndex >= 0)
        cout << "找到 \"" << target << "\" 在位置 " << foundIndex
             << "，比较了 " << comparisons << " 次" << endl;
    else
        cout << "未找到，比较了 " << comparisons << " 次" << endl;
    cout << "思考：如果不用 break，而是用标志变量控制循环退出，代码会怎样？哪种方式更清晰？" << endl;

    // ---- 训练2：continue 数据清洗 ----
    cout << "\n----- 6.4.5 训练2：数据清洗 ----" << endl;
    // 原始数据中混有无效值（负数和超大值）
    vector<int> rawData = {23, -1, 45, 67, -5, 89, 999, 12, -3, 56, 78, 1000, 34};

    vector<int> cleanData;
    int skipped = 0;

    for (int val : rawData) {
        // 跳过无效数据
        if (val < 0 || val > 100) {
            skipped++;
            continue;
        }
        cleanData.push_back(val);
    }

    cout << "原始数据: " << rawData.size() << " 个" << endl;
    cout << "有效数据: " << cleanData.size() << " 个" << endl;
    cout << "跳过: " << skipped << " 个" << endl;

    double sum = 0;
    for (int val : cleanData) sum += val;
    cout << "有效数据平均值: " << sum / cleanData.size() << endl;
    cout << "思考：continue 适合在什么场景使用？过滤条件很复杂时用 continue 还是 if-else 包裹更好？" << endl;

    // ---- 训练3：不用 goto 跳出多层嵌套循环 ----
    cout << "\n----- 6.4.5 训练3：跳出多层循环 ----" << endl;
    // 在二维数组中搜索目标值
    int matrix[5][5] = {
        {1,  2,  3,  4,  5},
        {6,  7,  8,  9,  10},
        {11, 12, 13, 14, 15},
        {16, 17, 18, 19, 20},
        {21, 22, 23, 24, 25}
    };
    int target2 = 18;

    // 方法1：标志变量
    bool found = false;
    for (int i = 0; i < 5 && !found; i++) {
        for (int j = 0; j < 5 && !found; j++) {
            if (matrix[i][j] == target2) {
                cout << "方法1: 找到 " << target2 << " 在 [" << i << "][" << j << "]" << endl;
                found = true;
            }
        }
    }

    // 方法2：封装成函数，用return跳出（文档留作练习，这里补全为lambda）
    auto findInMatrix = [matrix, target2]() -> bool {
        for (int i = 0; i < 5; i++) {
            for (int j = 0; j < 5; j++) {
                if (matrix[i][j] == target2) {
                    cout << "方法2: 找到 " << target2 << " 在 [" << i << "][" << j << "]" << endl;
                    return true;  // 从函数返回，等效于跳出所有循环
                }
            }
        }
        return false;
    };
    findInMatrix();

    // 方法3：C++11 lambda + return
    [&]() {
        for (int i = 0; i < 5; i++) {
            for (int j = 0; j < 5; j++) {
                if (matrix[i][j] == target2) {
                    cout << "方法3: 找到 " << target2 << " 在 [" << i << "][" << j << "]" << endl;
                    return;  // 从lambda返回，等效于跳出所有循环
                }
            }
        }
    }();

    cout << "思考：三种跳出多层循环的方式（标志变量、封装函数、lambda+return）各有什么优缺点？" << endl;
}

// ---------- 6.4.6 综合案例：跳转语句在实际场景中的应用 ----------
static void case_6_4_6() {
    std::cout << "\n===== 6.4.6 综合案例：跳转语句的应用 =====\n";
    using namespace std;

    // 1. break：在查找到目标后立即退出
    cout << "=== break: 查找元素 ===" << endl;
    vector<int> data = {15, 23, 7, 42, 8, 56, 31};
    int target = 42;
    bool found = false;
    for (int i = 0; i < static_cast<int>(data.size()); ++i) {
        if (data[i] == target) {
            cout << "找到 " << target << " 在位置 " << i << endl;
            found = true;
            break;  // 找到后不需要继续遍历
        }
    }
    if (!found) cout << "未找到" << endl;

    // 2. continue：跳过不满足条件的元素
    cout << "\n=== continue: 过滤处理 ===" << endl;
    cout << "偶数: ";
    for (int i = 1; i <= 20; ++i) {
        if (i % 2 != 0) continue;  // 跳过奇数
        cout << i << " ";
    }
    cout << endl;

    // 3. break跳出嵌套循环（只跳一层）
    cout << "\n=== break在嵌套循环中 ===" << endl;
    for (int i = 0; i < 5; ++i) {
        for (int j = 0; j < 5; ++j) {
            if (j == 3) break;  // 只跳出内层循环
            cout << "(" << i << "," << j << ") ";
        }
        cout << endl;
    }

    // 4. 用标志变量跳出多层循环（替代goto）
    cout << "\n=== 跳出多层循环 ===" << endl;
    bool shouldBreak = false;
    for (int i = 0; i < 10 && !shouldBreak; ++i) {
        for (int j = 0; j < 10 && !shouldBreak; ++j) {
            if (i * 10 + j == 25) {
                cout << "在i=" << i << ",j=" << j << "处退出" << endl;
                shouldBreak = true;
            }
        }
    }

    cout << "\n【思考题】\n"
         << "1. break只能跳出最内层循环，跳出多层还有什么方法？（提示：封装成函数）\n"
         << "2. goto在C++中被认为是不好的实践，但Linux内核大量使用goto做错误处理，如何看待？\n"
         << "3. 复杂循环中continue/break使用不当会导致逻辑混乱，有什么最佳实践？\n";
}

// ---------- 6.5 综合案例：猜数字游戏 ----------
// 改编说明：原文用 rand() 生成随机数、cin 读入猜测。为了可重复调试，
// 这里固定 secret=67，并用硬编码的猜测序列模拟整局游戏，其余逻辑与文档一致。
static void case_6_5() {
    std::cout << "\n===== 6.5 综合案例：猜数字游戏 =====\n";
    using namespace std;

    int secret = 67;                       // 固定答案（原文为 rand()%100+1）
    int guesses[] = {50, 80, 65, 70, 68, 67};  // 模拟玩家的猜测序列
    int guessIdx = 0;
    int guess = 0, attempts = 0;
    const int maxAttempts = 7;

    cout << "=== 猜数字游戏 ===" << endl;
    cout << "我想了一个1-100之间的数字，你有" << maxAttempts << "次机会猜。" << endl;

    do {
        cout << "\n第 " << (attempts + 1) << " 次猜测: ";
        guess = guesses[guessIdx++];  // 原文为 cin >> guess
        cout << guess << endl;
        attempts++;

        if (guess < 1 || guess > 100) {
            cout << "请输入1-100之间的数字！" << endl;
            continue;  // 无效输入不计入次数? 这里依然计入了
        }

        if (guess == secret) {
            cout << "恭喜你猜对了！用了 " << attempts << " 次。" << endl;
            // 评价
            switch (attempts) {
                case 1: cout << "评价：天才！一次就中！" << endl; break;
                case 2: case 3: cout << "评价：优秀！" << endl; break;
                case 4: case 5: cout << "评价：不错！" << endl; break;
                default: cout << "评价：再接再厉！" << endl;
            }
            break;
        } else if (guess < secret) {
            cout << "太小了！";
        } else {
            cout << "太大了！";
        }
        cout << "还剩 " << (maxAttempts - attempts) << " 次机会。" << endl;

    } while (attempts < maxAttempts);

    if (guess != secret) {
        cout << "\n很遗憾，次数用尽！答案是 " << secret << endl;
    }
}

// ---------- 6.6 思考题（文档本节无代码，打印题目供思考） ----------
static void case_6_6() {
    std::cout << "\n===== 6.6 思考题 =====\n";
    std::cout << "1. 编译器优化与流程控制：GCC 的 __builtin_expect（内核 likely()/unlikely()）\n"
              << "   做分支预测提示。什么场景下值得手动添加分支预测提示？\n";
    std::cout << "2. 结构化编程的边界：Dijkstra《Go To Statement Considered Harmful》推动了结构化编程，\n"
              << "   但 C++ 至今保留 goto。结合 RAII、异常处理，现代 C++ 中还有 goto 的合理场景吗？\n";
    std::cout << "3. 循环 vs 递归：循环通常比递归性能好（栈帧开销），但树遍历、分治等场景递归更自然。\n"
              << "   什么时候应该用递归而不是循环？\n";
    std::cout << "4. C++20 协程：可以\"暂停\"和\"恢复\"函数执行，打破传统函数执行模型。\n"
              << "   协程能解决什么问题？它和传统的循环/条件分支有什么根本区别？\n";
}

// ===========================================================================
// main：菜单骨架
// ===========================================================================
struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"6.1.1", "综合案例：三种流程结构综合演示", case_6_1_1},
    {"6.2.1", "if语句（概念）", case_6_2_1},
    {"6.2.2", "单行格式if语句", case_6_2_2},
    {"6.2.3", "if-else语句", case_6_2_3},
    {"6.2.4", "多条件的if语句", case_6_2_4},
    {"6.2.5", "嵌套if语句", case_6_2_5},
    {"6.2.6", "三目运算符", case_6_2_6},
    {"6.2.7", "switch语句", case_6_2_7},
    {"6.2.8", "选择结构底层原理", case_6_2_8},
    {"6.2.9", "选择结构训练题", case_6_2_9},
    {"6.2.10", "综合案例：简易菜单系统", case_6_2_10},
    {"6.3.1", "while循环语句", case_6_3_1},
    {"6.3.2", "do...while循环语句", case_6_3_2},
    {"6.3.3", "for循环语句", case_6_3_3},
    {"6.3.4", "嵌套循环", case_6_3_4},
    {"6.3.5", "循环结构底层原理", case_6_3_5},
    {"6.3.6", "循环结构训练题", case_6_3_6},
    {"6.3.7", "综合案例：循环解决实际问题集", case_6_3_7},
    {"6.4.1", "break语句", case_6_4_1},
    {"6.4.2", "continue语句", case_6_4_2},
    {"6.4.3", "goto语句", case_6_4_3},
    {"6.4.4", "跳转语句底层原理", case_6_4_4},
    {"6.4.5", "跳转语句训练题", case_6_4_5},
    {"6.4.6", "综合案例：跳转语句应用", case_6_4_6},
    {"6.5", "综合案例：猜数字游戏", case_6_5},
    {"6.6", "思考题", case_6_6},
};

static void ch06_printMenu(int caseCount) {
    std::cout << "\n===== 案例菜单（第6章 流程语句，共 " << caseCount << " 个）=====\n";
    for (int i = 0; i < caseCount; ++i) {
        std::cout << "  [" << (i + 1) << "] " << kCases[i].id
                  << "  " << kCases[i].title << "\n";
    }
    std::cout << "  输入案例编号或序号运行；a=全部运行；q=退出\n";
}

int main(int argc, char** argv) {
    const int caseCount = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

    // 1) 有命令行参数：与 kCases[].id 做前缀匹配，命中即运行该案例
    if (argc > 1) {
        const std::string arg = argv[1];
        // 先精确匹配
        for (int i = 0; i < caseCount; ++i) {
            if (arg == kCases[i].id) {
                kCases[i].fn();
                return 0;
            }
        }
        // 再前缀匹配
        for (int i = 0; i < caseCount; ++i) {
            const std::string id = kCases[i].id;
            if (id.rfind(arg, 0) == 0) {
                kCases[i].fn();
                return 0;
            }
        }
        std::cout << "未找到案例: " << arg << "\n";
        ch06_printMenu(caseCount);
        return 1;
    }

    // 2) 无参数：交互菜单
    ch06_printMenu(caseCount);
    std::string line;
    while (true) {
        std::cout << "\n请输入案例编号/序号(a=全部运行, q=退出): " << std::flush;
        if (!std::getline(std::cin, line)) break;  // 读到 EOF → 退出
        if (line == "q") break;
        if (line == "a") {
            for (int i = 0; i < caseCount; ++i) {
                std::cout << "\n---------- 案例 " << kCases[i].id << " "
                          << kCases[i].title << " ----------\n";
                kCases[i].fn();
            }
            continue;
        }
        // 匹配序号（1-based）
        bool matched = false;
        {
            bool allDigits = !line.empty();
            for (char c : line) if (c < '0' || c > '9') { allDigits = false; break; }
            if (allDigits) {
                int idx = std::stoi(line);
                if (idx >= 1 && idx <= caseCount) {
                    kCases[idx - 1].fn();
                    matched = true;
                }
            }
        }
        // 匹配 id（精确或前缀）
        if (!matched) {
            for (int i = 0; i < caseCount && !matched; ++i) {
                if (line == kCases[i].id) { kCases[i].fn(); matched = true; }
            }
        }
        if (!matched) {
            for (int i = 0; i < caseCount && !matched; ++i) {
                const std::string id = kCases[i].id;
                if (id.rfind(line, 0) == 0) { kCases[i].fn(); matched = true; }
            }
        }
        if (!matched) {
            std::cout << "无效输入: " << line << "\n";
            ch06_printMenu(caseCount);
        }
    }
    std::cout << "再见！\n";
    return 0;
}
