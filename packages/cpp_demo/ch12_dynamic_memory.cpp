/*
 * ============================================================================
 * 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/12.动态内存.md
 * 章节标题: 第 12 章 C++ 动态内存
 * 编译命令: clang++ -std=c++20 -Wall ch12_dynamic_memory.cpp -o ch12
 * 用法说明:
 *   ./ch12          进交互菜单（输入案例编号或序号运行，a 全部运行，q 退出）
 *   ./ch12 12.3     直接跑指定案例（精确匹配 id；也支持前缀匹配，如 12.4
 *                   会依次运行所有以 12.4 开头的案例）
 *
 * 说明: 文档中"故意写错"的教学示例（double free / 内存泄漏 / 悬空指针等）
 *       已注释掉危险行，并在运行时打印说明，保证本文件可安全编译与运行。
 * ============================================================================
 */
#include <iostream>
#include <memory>
#include <vector>
#include <string>
#include <cstdlib>
#include <cstddef>
#include <chrono>
#include <thread>
#include <cstdio>
#include <filesystem>
#include <algorithm>
#include <type_traits>

// ============================================================
// 文件级共享类型（模板不能定义在函数内部，故放文件作用域并加前缀）
// ============================================================

// 12.6.6 简化版对象池（模板类无法定义为局部类）
template <typename T>
class Ch12ObjectPool {
    std::vector<T*> pool;
    std::vector<T*> available;
public:
    explicit Ch12ObjectPool(size_t initialSize) {
        for (size_t i = 0; i < initialSize; i++) {
            T* obj = new T();
            pool.push_back(obj);
            available.push_back(obj);
        }
        std::cout << "对象池创建，预分配 " << initialSize << " 个对象" << std::endl;
    }

    T* acquire() {
        if (available.empty()) {
            T* obj = new T();  // 池耗尽则新建
            pool.push_back(obj);
            return obj;
        }
        T* obj = available.back();
        available.pop_back();
        return obj;
    }

    void release(T* obj) {
        available.push_back(obj);  // 归还到池中
    }

    ~Ch12ObjectPool() {
        for (T* obj : pool) delete obj;
        std::cout << "对象池销毁，共管理 " << pool.size() << " 个对象" << std::endl;
    }
};

// 12.6.6 游戏子弹对象
struct Ch12Bullet {
    float x = 0, y = 0;
    bool active = false;
};

// 12.7.1 异步任务类（正确版：继承 enable_shared_from_this）
// 文档同时给了错误版（shared_ptr<AsyncTask>(this) 造成双重释放），已注释说明
class Ch12AsyncTask : public std::enable_shared_from_this<Ch12AsyncTask> {
public:
    static std::shared_ptr<Ch12AsyncTask> Create(std::string name) {
        return std::shared_ptr<Ch12AsyncTask>(new Ch12AsyncTask(std::move(name)));
    }
    void Start() {
        // ❌ 错误写法（文档原样，会创建独立控制块导致双重释放，已注释）：
        // auto self = std::shared_ptr<Ch12AsyncTask>(this);
        // 如果打开上面这行，线程拿到的是另一个独立控制块，外部 shared_ptr
        // 析构后对象已被销毁，线程再访问 name_ 就是悬空访问；
        // 且线程结束时还会再 delete 一次 —— 双重释放，程序崩溃(SIGTRAP/abort)。
        std::cout << "[提示] 若用 shared_ptr<AsyncTask>(this) 包装 this，"
                     "会创建独立控制块导致双重释放而崩溃（此处已注释）\n";
        auto self = shared_from_this();  // ✅ 同一个控制块
        worker_ = std::thread([self] {
            std::cout << "[" << self->name_ << "] working...\n";
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            std::cout << "[" << self->name_ << "] done\n";
        });
        // 文档用 .detach()，为便于自检稳定改为持有线程并在析构前 join
    }
    void Join() { if (worker_.joinable()) worker_.join(); }
    ~Ch12AsyncTask() { std::cout << "[" << name_ << "] destroyed\n"; }
private:
    explicit Ch12AsyncTask(std::string name) : name_(std::move(name)) {}
    std::string name_;
    std::thread worker_;
};

// 12.7.3 循环引用演示结构体（需要互相前置引用，只能放文件作用域）
struct Ch12LoopA {
    std::shared_ptr<struct Ch12LoopB> b_ptr;
    ~Ch12LoopA() { std::cout << "A 被销毁\n"; }
};
struct Ch12LoopB {
    // ❌ 文档错误版：std::shared_ptr<Ch12LoopA> a_ptr; 会造成循环引用泄漏（已注释）
    // 如果打开上面这行：a 持 b、b 持 a，引用计数永不归零，
    // 离开作用域后 A、B 的析构函数都不会被调用 —— 内存泄漏。
    std::weak_ptr<Ch12LoopA> a_ptr;  // ✅ 不增加引用计数，打破循环
    void doSomething() {
        if (auto a = a_ptr.lock()) {  // 使用前先尝试提升
            std::cout << "安全使用 a（对象仍存活）\n";
            (void)a;
        } else {
            std::cout << "A 已销毁\n";
        }
    }
    ~Ch12LoopB() { std::cout << "B 被销毁\n"; }
};

// 12.9.1 训练题2：手写 unique_ptr（模板类，放文件作用域）
template <typename T>
class Ch12MyUniquePtr {
    T* ptr_;
public:
    explicit Ch12MyUniquePtr(T* p = nullptr) : ptr_(p) {}
    ~Ch12MyUniquePtr() { delete ptr_; }

    // 禁止拷贝
    Ch12MyUniquePtr(const Ch12MyUniquePtr&) = delete;
    Ch12MyUniquePtr& operator=(const Ch12MyUniquePtr&) = delete;

    // 允许移动
    Ch12MyUniquePtr(Ch12MyUniquePtr&& other) noexcept : ptr_(other.ptr_) {
        other.ptr_ = nullptr;
    }
    Ch12MyUniquePtr& operator=(Ch12MyUniquePtr&& other) noexcept {
        if (this != &other) {
            delete ptr_;
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    T& operator*() const { return *ptr_; }
    T* operator->() const { return ptr_; }
    T* get() const { return ptr_; }
    explicit operator bool() const { return ptr_ != nullptr; }

    T* release() {
        T* tmp = ptr_;
        ptr_ = nullptr;
        return tmp;
    }

    void reset(T* p = nullptr) {
        delete ptr_;
        ptr_ = p;
    }
};

// ============================================================
// 案例函数
// ============================================================

// 12.1.3 综合案例与思考：内存区域对比
static void case_12_1_3() {
    std::cout << "\n===== 12.1.3 综合案例与思考：内存区域对比 =====\n";
    using namespace std;
    // 文档中 globalVar 是全局变量；案例要求自包含，这里用 static 局部变量
    // 模拟（同样位于静态存储期，地址特征一致）
    static int globalVar = 10;   // 全局/静态区（静态存储期）
    int stackVar = 20;           // 栈区（自动存储期）
    static int staticVar = 30;   // 静态区（静态存储期）
    int* heapVar = new int(40);  // 堆区（动态存储期）

    cout << "=== 内存区域对比 ===" << endl;
    cout << "全局变量地址: " << &globalVar << " 值: " << globalVar << endl;
    cout << "栈变量地址:   " << &stackVar << " 值: " << stackVar << endl;
    cout << "静态变量地址: " << &staticVar << " 值: " << staticVar << endl;
    cout << "堆变量地址:   " << heapVar << " 值: " << *heapVar << endl;

    // 动态数组 —— 运行时决定大小
    // 文档原示例用 cin >> size 读取用户输入，这里硬编码为 5 以便自动运行
    int size = 5;
    cout << "\n数组大小(文档中由用户输入, 此处硬编码): " << size << endl;
    int* dynamicArr = new int[size];
    for (int i = 0; i < size; i++) dynamicArr[i] = i * 10;
    for (int i = 0; i < size; i++) cout << dynamicArr[i] << " ";
    cout << endl;

    // 必须手动释放
    delete heapVar;
    delete[] dynamicArr;
    heapVar = nullptr;
    dynamicArr = nullptr;

    cout << "动态内存已释放" << endl;
}

// 12.2.1 new 分配内存
static void case_12_2_1() {
    std::cout << "\n===== 12.2.1 new 分配内存 =====\n";
    using namespace std;
    // 文档原示例的 MyClass 类，改为定义在函数内部以保持案例自包含
    class MyClass {
    public:
        MyClass() {
            cout << "MyClass constructor called" << endl;
        }
        MyClass(int age, string name) {
            this->age = age;
            this->name = name;
            cout << "MyClass constructor " << this->age << " , " << this->name << endl;
        }
        ~MyClass() {
            cout << "MyClass destructor called" << endl;
        }
    private:
        int age = 0;
        string name;
    };

    // 使用new运算符创建MyClass对象
    MyClass* obj = new MyClass();
    // 使用对象指针调用对象的成员函数
    // ...
    // 释放动态分配的内存
    delete obj;
    MyClass* obj2 = new MyClass(30, "yc");
    delete obj2;
}

// 12.2.2 delete 释放内存（三条核心规则）
static void case_12_2_2() {
    std::cout << "\n===== 12.2.2 delete 释放内存 =====\n";
    using namespace std;

    cout << "--- 规则1: new 配 delete，new[] 配 delete[] ---" << endl;
    int* arr = new int[3]{1, 2, 3};
    // delete arr;  // ❌ 危险！如果打开这行：只析构第一个元素（对 int 无析构但
    //                 分配/释放方式不匹配仍是未定义行为），正确做法是 delete[]
    delete[] arr;  // ✅ 正确：逐个析构每个元素，再释放整块内存
    arr = nullptr;
    cout << "new[] 已用 delete[] 正确释放" << endl;

    cout << "--- 规则2: delete nullptr 安全，二次 delete 同一指针是 UB ---" << endl;
    int* p = new int(42);
    delete p;
    // delete p;   // ❌ 危险！如果打开这行：二次 delete 同一指针是未定义行为，
    //                通常导致堆损坏或程序崩溃(double free)
    p = nullptr;
    delete p;      // ✅ delete nullptr 是安全的（空操作）
    cout << "置空后 delete nullptr 是安全的" << endl;

    cout << "--- 规则3: 释放后置 nullptr 防止野指针 ---" << endl;
    int* q = new int(7);
    cout << "释放前 *q = " << *q << endl;
    delete q;
    q = nullptr;   // 切断悬挂指针
    if (q != nullptr) {
        cout << *q << endl;  // 不会执行
    } else {
        cout << "指针已置空，防止后续误用" << endl;
    }
}

// 12.3.1 内存泄漏及修复
static void case_12_3_1() {
    std::cout << "\n===== 12.3.1 内存泄漏 =====\n";
    using namespace std;

    cout << "--- 错误示范（已注释，避免真实泄漏）---" << endl;
    cout << "文档原代码在 createMemoryLeak 中 new int(42) 后忘记 delete，" << endl;
    cout << "并被循环调用 1000000 次，每次泄漏 4 字节；长期运行会逐渐耗尽内存，" << endl;
    cout << "最终可能导致程序或系统崩溃。此处注释掉危险行：" << endl;
    // 文档错误版（已注释）：
    // auto createMemoryLeak = []() {
    //     int* ptr = new int(42);  // 动态分配内存
    //     cout << "Value: " << *ptr << endl;
    //     // 忘记释放内存 → 每次调用泄漏一块内存
    // };
    // for (int i = 0; i < 1000000; i++) createMemoryLeak();

    cout << "\n--- 修复后的代码：确保每次 new 都有对应的 delete ---" << endl;
    auto noMemoryLeak = []() {
        int* ptr = new int(42);  // 动态分配内存
        cout << "Value: " << *ptr << endl;
        delete ptr;      // 释放内存
        ptr = nullptr;   // 避免野指针
    };
    // 文档循环 1000000 次，这里缩小为 3 次以保持输出简洁（原因相同）
    for (int i = 0; i < 3; i++) {
        noMemoryLeak();
    }
    cout << "Program finished." << endl;
}

// 12.3.2 野指针：返回局部变量的地址
static void case_12_3_2() {
    std::cout << "\n===== 12.3.2 野指针 =====\n";
    using namespace std;

    cout << "--- 错误示范（已注释，避免未定义行为）---" << endl;
    cout << "文档原代码 createInt 返回局部变量 value 的地址：" << endl;
    cout << "函数返回后 value 的栈内存被释放，ptr 成为野指针，" << endl;
    cout << "解引用 *ptr 是未定义行为（可能崩溃、输出垃圾值或表现异常）。" << endl;
    // 文档错误版（已注释）：
    // auto createIntBad = []() -> int* {
    //     int value = 42;
    //     return &value;  // 返回局部变量的地址 → 野指针
    // };
    // int* badPtr = createIntBad();
    // cout << "Value: " << *badPtr << endl;  // 未定义行为！

    cout << "\n--- 修复后的代码：返回动态分配的内存地址 ---" << endl;
    auto createInt = []() -> int* {
        int* value = new int(42);  // 动态分配内存
        return value;              // 返回动态分配的内存地址
    };
    int* ptr = createInt();  // ptr 指向有效内存
    cout << "Value: " << *ptr << endl;  // 安全访问
    delete ptr;      // 释放内存
    ptr = nullptr;   // 避免野指针
}

// 12.3.3 悬空指针：delete 后访问
static void case_12_3_3() {
    std::cout << "\n===== 12.3.3 悬空指针问题 =====\n";
    using namespace std;

    cout << "--- 错误示范（已注释，避免未定义行为）---" << endl;
    cout << "文档原代码在 delete ptr 之后又访问 *ptr：" << endl;
    cout << "此时 ptr 仍存着旧地址，但内存已释放，访问是未定义行为" << endl;
    cout << "（可能崩溃或输出错误值）。" << endl;
    // 文档错误版（已注释）：
    // int* ptr = new int(42);
    // cout << "Value: " << *ptr << endl;        // 输出 42
    // delete ptr;                               // 释放内存
    // cout << "Value after delete: " << *ptr << endl;  // ❌ 未定义行为！

    cout << "\n--- 修复后的代码：释放后置 nullptr，访问前判空 ---" << endl;
    int* ptr = new int(42);  // 动态分配内存
    cout << "Value: " << *ptr << endl;  // 输出 42
    delete ptr;      // 释放内存
    ptr = nullptr;   // 将指针置为 nullptr
    if (ptr != nullptr) {
        cout << "Value after delete: " << *ptr << endl;  // 不会执行
    } else {
        cout << "Pointer is null, memory is freed." << endl;  // 安全处理
    }
}

// 12.3.5 空指针
static void case_12_3_5() {
    std::cout << "\n===== 12.3.5 空指针 =====\n";
    using namespace std;

    cout << "空指针用于初始化指针变量，表示不指向任何有效内存。" << endl;
    cout << "文档原代码（危险部分已注释）：" << endl;
    // 文档错误版（已注释）：
    // int* p = NULL;      // 指针变量 p 指向内存地址编号为 0 的空间
    // cout << *p << endl; // ❌ 访问空指针报错！内存编号 0~255 为系统占用，
    //                        不允许用户访问，解引用空指针会导致程序崩溃
    cout << "  int* p = NULL;      // 指向内存地址编号为 0 的空间" << endl;
    cout << "  cout << *p;         // 如果打开会直接崩溃：0~255 为系统占用内存" << endl;

    cout << "\n--- 正确用法：初始化后先判空再解引用 ---" << endl;
    int* p = nullptr;
    if (p != nullptr) {
        cout << *p << endl;  // 不会执行
    } else {
        cout << "p 是空指针，不能访问（已安全跳过）" << endl;
    }
    int value = 88;
    p = &value;  // 让指针指向有效内存
    if (p != nullptr) {
        cout << "p 现在指向有效内存, *p = " << *p << endl;
    }
}

// 12.3.6 综合案例与思考：错误示范集合 + 修复
static void case_12_3_6() {
    std::cout << "\n===== 12.3.6 综合案例与思考 =====\n";
    using namespace std;

    // 问题1: 内存泄漏
    cout << "=== 1. 内存泄漏 ===" << endl;
    {
        int* leak = new int(42);
        cout << "分配了内存但忘记释放: " << *leak << endl;
        // 文档原版先注释 delete 演示泄漏，随即给出修复；这里直接修复：
        delete leak;  // 修复后
        leak = nullptr;
    }

    // 问题2: 悬空指针
    cout << "\n=== 2. 悬空指针 ===" << endl;
    {
        int* p = new int(100);
        cout << "释放前: " << *p << endl;
        delete p;
        // cout << *p;  // ❌ 危险！悬空指针（如果打开会访问已释放内存）
        p = nullptr;    // 修复：置空
        if (p) cout << *p;
        else cout << "指针已置空，安全" << endl;
    }

    // 问题3: 重复释放
    cout << "\n=== 3. 重复释放 ===" << endl;
    {
        int* p = new int(200);
        delete p;
        // delete p;    // ❌ 危险！如果打开这行：二次释放是未定义行为（double free）
        p = nullptr;    // 修复：置空后 delete nullptr 是安全的
        delete p;       // delete nullptr 不会崩溃
        cout << "delete nullptr 是安全的" << endl;
    }

    // 问题4: 数组与非数组混淆
    cout << "\n=== 4. new[]/delete[] 匹配 ===" << endl;
    {
        int* arr = new int[5]{10, 20, 30, 40, 50};
        // delete arr;   // ❌ 错误！如果打开这行：new[] 必须配 delete[]，
        //                  否则只析构第一个元素，属于未定义行为
        delete[] arr;    // 正确
        cout << "new[] 必须配 delete[]" << endl;
    }

    cout << "\n结论: 优先使用智能指针，避免手动管理内存！" << endl;
}

// 12.4.1 unique_ptr
static void case_12_4_1() {
    std::cout << "\n===== 12.4.1 unique_ptr =====\n";
    using namespace std;
    class MyClass {
    public:
        explicit MyClass(int value) : value_(value) {
            cout << "MyClass constructed with value: " << value_ << endl;
        }
        ~MyClass() {
            cout << "MyClass destroyed with value: " << value_ << endl;
        }
        void printValue() const {
            cout << "Value: " << value_ << endl;
        }
    private:
        int value_;
    };

    // 创建一个 std::unique_ptr，管理 MyClass 对象
    unique_ptr<MyClass> ptr = make_unique<MyClass>(42);
    // 使用指针访问对象成员函数
    ptr->printValue();
    // 转移所有权到另一个 std::unique_ptr
    // auto ptrCopy = ptr;  // ❌ 编译错误！unique_ptr 不能复制（文档原注释）
    unique_ptr<MyClass> ptr2 = std::move(ptr);
    if (!ptr) {
        cout << "ptr is now nullptr, ownership transferred to ptr2." << endl;
    }
    // 使用新的指针访问对象成员函数
    ptr2->printValue();
    // ptr2 超出作用域，自动释放内存
}

// 12.4.2 shared_ptr
static void case_12_4_2() {
    std::cout << "\n===== 12.4.2 shared_ptr =====\n";
    using namespace std;
    class MyClass {
    public:
        explicit MyClass(int value) : value_(value) {
            cout << "MyClass constructed with value: " << value_ << endl;
        }
        ~MyClass() {
            cout << "MyClass destroyed with value: " << value_ << endl;
        }
        void printValue() const {
            cout << "Value: " << value_ << endl;
        }
    private:
        int value_;
    };

    // 创建一个 std::shared_ptr，管理 MyClass 对象
    shared_ptr<MyClass> ptr1 = make_shared<MyClass>(42);
    // 使用指针访问对象成员函数
    ptr1->printValue();
    // 创建另一个 std::shared_ptr，共享所有权
    shared_ptr<MyClass> ptr2 = ptr1;
    // 输出引用计数
    cout << "Reference count after ptr2 creation: " << ptr1.use_count() << endl;
    // 使用新的指针访问对象成员函数
    ptr2->printValue();
    // ptr3 创建，引用计数加 1
    {
        shared_ptr<MyClass> ptr3 = ptr1;
        cout << "Reference count after ptr3 creation: " << ptr1.use_count() << endl;
    }
    // ptr3 超出作用域，引用计数减 1
    cout << "Reference count after ptr3 destruction: " << ptr1.use_count() << endl;
    // ptr2 超出作用域，引用计数减 1，对象被释放
}

// 12.4.3 weak_ptr
static void case_12_4_3() {
    std::cout << "\n===== 12.4.3 weak_ptr =====\n";
    using namespace std;
    class MyClass {
    public:
        explicit MyClass(int value) : value_(value) {
            cout << "MyClass constructed with value: " << value_ << endl;
        }
        ~MyClass() {
            cout << "MyClass destroyed with value: " << value_ << endl;
        }
        void setSharedPtr(shared_ptr<MyClass> ptr) { sharedPtr_ = ptr; }
        // 文档用 setSharedPtr(weakPtrA.lock()) 演示"弱引用"，但 lock() 返回的
        // 仍是 shared_ptr（强引用）。为保留文档原意并真正打破循环，
        // 这里增加一个接收 weak_ptr 的接口（改编点已在注释说明）。
        void setWeakPtr(weak_ptr<MyClass> ptr) { weakPtr_ = ptr; }
        void printValue() const {
            cout << "Value: " << value_ << endl;
        }
    private:
        int value_;
        shared_ptr<MyClass> sharedPtr_;  // 用于演示循环引用
        weak_ptr<MyClass> weakPtr_;      // 真正的弱引用（改编新增）
    };

    // 创建两个 std::shared_ptr，管理 MyClass 对象
    shared_ptr<MyClass> ptr1 = make_shared<MyClass>(42);
    shared_ptr<MyClass> ptr2 = make_shared<MyClass>(100);

    // 使用 std::weak_ptr 观察 ptr1
    weak_ptr<MyClass> weakPtr = ptr1;

    // 检查 weakPtr 是否有效
    if (auto sharedPtr = weakPtr.lock()) {
        cout << "weakPtr is valid. Value: ";
        sharedPtr->printValue();
    } else {
        cout << "weakPtr is expired." << endl;
    }

    // 释放 ptr1
    ptr1.reset();

    // 再次检查 weakPtr 是否有效
    if (auto sharedPtr = weakPtr.lock()) {
        cout << "weakPtr is valid. Value: ";
        sharedPtr->printValue();
    } else {
        cout << "weakPtr is expired." << endl;
    }

    // 演示循环引用问题（危险版已注释，避免真实内存泄漏）
    {
        shared_ptr<MyClass> ptrA = make_shared<MyClass>(10);
        shared_ptr<MyClass> ptrB = make_shared<MyClass>(20);
        ptrA->setSharedPtr(ptrB);  // ptrA 持有 ptrB
        // ptrB->setSharedPtr(ptrA);  // ❌ 如果打开这行：ptrA/ptrB 互相持有
        //    shared_ptr，引用计数无法归零，离开作用域后两个对象都不会被
        //    析构 —— 内存泄漏（此处注释掉以安全演示）
        cout << "[提示] 若 ptrB->setSharedPtr(ptrA) 打开，会形成循环引用导致泄漏" << endl;
    }

    // 使用 std::weak_ptr 解决循环引用问题
    {
        shared_ptr<MyClass> ptrA = make_shared<MyClass>(10);
        shared_ptr<MyClass> ptrB = make_shared<MyClass>(20);

        weak_ptr<MyClass> weakPtrA = ptrA;
        weak_ptr<MyClass> weakPtrB = ptrB;

        ptrA->setSharedPtr(ptrB);       // ptrA 持有 ptrB
        ptrB->setWeakPtr(weakPtrA);     // ptrB 只持有 ptrA 的弱引用（不增加计数）
        // 此时 ptrA 和 ptrB 的引用计数可以正常归零，避免内存泄漏
    }
    cout << "(weak 版本正常析构，无泄漏)" << endl;
}

// 12.4.4 综合案例与思考：三种智能指针
static void case_12_4_4() {
    std::cout << "\n===== 12.4.4 综合案例与思考 =====\n";
    using namespace std;
    class Resource {
        string name;
    public:
        explicit Resource(const string& n) : name(n) { cout << "创建: " << name << endl; }
        ~Resource() { cout << "销毁: " << name << endl; }
        void use() const { cout << "使用: " << name << endl; }
    };

    // 1. unique_ptr：独占所有权
    cout << "=== unique_ptr ===" << endl;
    {
        auto p1 = make_unique<Resource>("独占资源A");
        p1->use();
        // auto p2 = p1;  // 编译错误！不能复制
        auto p2 = std::move(p1);  // 转移所有权
        if (!p1) cout << "p1 已为空" << endl;
        p2->use();
    }  // p2 离开作用域自动释放

    // 2. shared_ptr：共享所有权
    cout << "\n=== shared_ptr ===" << endl;
    {
        auto sp1 = make_shared<Resource>("共享资源B");
        cout << "引用计数: " << sp1.use_count() << endl;
        {
            auto sp2 = sp1;  // 共享
            cout << "引用计数: " << sp1.use_count() << endl;
            sp2->use();
        }  // sp2 离开，引用计数减1
        cout << "引用计数: " << sp1.use_count() << endl;
    }  // sp1 离开，引用计数归0，释放

    // 3. weak_ptr：打破循环引用
    cout << "\n=== weak_ptr ===" << endl;
    weak_ptr<Resource> wp;
    {
        auto sp = make_shared<Resource>("弱引用资源C");
        wp = sp;  // 弱引用不增加计数
        cout << "引用计数: " << sp.use_count() << endl;
        if (auto locked = wp.lock()) {
            locked->use();
        }
    }  // sp 销毁
    if (wp.expired()) {
        cout << "资源已过期，weak_ptr 检测到" << endl;
    }

    // 4. 智能指针选择指南
    cout << "\n=== 选择指南 ===" << endl;
    cout << "独占所有权 -> unique_ptr (最常用，零开销)" << endl;
    cout << "共享所有权 -> shared_ptr (有引用计数开销)" << endl;
    cout << "观察不拥有 -> weak_ptr  (解决循环引用)" << endl;
}

// 12.5.1 malloc 和 free
static void case_12_5_1() {
    std::cout << "\n===== 12.5.1 malloc 和 free =====\n";
    int* p = static_cast<int*>(malloc(sizeof(int)));  // 分配内存（文档用 C 风格强转）
    if (p != nullptr) {
        *p = 10;
        std::cout << *p << std::endl;  // 输出: 10
        free(p);                       // 释放内存
        p = nullptr;
    }
}

// 12.5.2 calloc
static void case_12_5_2() {
    std::cout << "\n===== 12.5.2 calloc =====\n";
    int* arr = static_cast<int*>(calloc(10, sizeof(int)));  // 分配并初始化 10 个 int 的内存
    if (arr != nullptr) {
        // 使用内存（打印初始值验证全为 0）
        std::cout << "calloc 分配的 10 个 int 初始值: ";
        for (int i = 0; i < 10; i++) std::cout << arr[i] << " ";
        std::cout << std::endl;
        free(arr);  // 释放内存
    }
}

// 12.5.3 realloc
static void case_12_5_3() {
    std::cout << "\n===== 12.5.3 realloc =====\n";
    int* arr = static_cast<int*>(malloc(10 * sizeof(int)));  // 分配 10 个 int 的内存
    if (arr != nullptr) {
        for (int i = 0; i < 10; i++) arr[i] = i;  // 填充初始数据便于观察
        // 注意：文档直接写 arr = realloc(arr, ...)；若 realloc 失败会返回 NULL
        // 且原指针仍有效，直接覆盖会导致原内存泄漏（见 12.5.4 思考题）。
        // 这里用临时指针接收，属安全化改编。
        int* resized = static_cast<int*>(realloc(arr, 20 * sizeof(int)));  // 调整大小为 20 个 int
        if (resized != nullptr) {
            arr = resized;
            for (int i = 10; i < 20; i++) arr[i] = i;
            std::cout << "扩展后 20 个 int: ";
            for (int i = 0; i < 20; i++) std::cout << arr[i] << " ";
            std::cout << std::endl;
        }
        free(arr);  // 释放内存
    }
}

// 12.5.4 综合案例与思考
static void case_12_5_4() {
    std::cout << "\n===== 12.5.4 综合案例与思考 =====\n";
    using namespace std;

    // 1. malloc: 分配未初始化内存
    cout << "=== malloc ===" << endl;
    int* p1 = static_cast<int*>(malloc(5 * sizeof(int)));
    if (p1) {
        for (int i = 0; i < 5; i++) p1[i] = i * 10;
        for (int i = 0; i < 5; i++) cout << p1[i] << " ";
        cout << endl;
    }

    // 2. calloc: 分配并零初始化
    cout << "\n=== calloc ===" << endl;
    int* p2 = static_cast<int*>(calloc(5, sizeof(int)));
    if (p2) {
        cout << "calloc 初始值: ";
        for (int i = 0; i < 5; i++) cout << p2[i] << " ";  // 全为0
        cout << endl;
    }

    // 3. realloc: 调整大小
    cout << "\n=== realloc ===" << endl;
    int* p1Resized = static_cast<int*>(realloc(p1, 10 * sizeof(int)));
    if (p1Resized) {
        p1 = p1Resized;
        for (int i = 5; i < 10; i++) p1[i] = i * 10;
        cout << "扩展后: ";
        for (int i = 0; i < 10; i++) cout << p1[i] << " ";
        cout << endl;
    }

    // 4. 释放
    free(p1);
    free(p2);

    // 对比：C++ 的 new vs C 的 malloc
    cout << "\n=== new vs malloc 对比 ===" << endl;
    cout << "new  : 调用构造函数, 类型安全, 可抛异常" << endl;
    cout << "malloc: 不调用构造函数, 返回void*, 返回NULL" << endl;
    cout << "C++ 中优先使用 new/delete 或智能指针!" << endl;
}

// 12.6.4 内存池的实现
static void case_12_6_4() {
    std::cout << "\n===== 12.6.4 内存池的实现 =====\n";
    using namespace std;
    // 文档原示例的 MemoryPool 类，改为定义在函数内部以保持案例自包含
    class MemoryPool {
    public:
        // 构造函数：初始化内存池
        MemoryPool(size_t blockSize, size_t blockCount)
            : blockSize_(blockSize), blockCount_(blockCount) {
            // 分配一大块内存
            pool_.resize(blockSize_ * blockCount_);
            // 初始化空闲块列表
            freeBlocks_.reserve(blockCount_);
            for (size_t i = 0; i < blockCount_; ++i) {
                freeBlocks_.push_back(&pool_[i * blockSize_]);
            }
        }

        // 分配一块内存
        void* allocate() {
            if (freeBlocks_.empty()) {
                throw std::bad_alloc();  // 如果没有空闲块，抛出异常
            }
            void* block = freeBlocks_.back();  // 从空闲块列表中获取一块内存
            freeBlocks_.pop_back();            // 从列表中移除
            return block;
        }

        // 释放一块内存
        void deallocate(void* block) {
            freeBlocks_.push_back(static_cast<char*>(block));  // 归还到空闲块列表
        }

        // 获取空闲块数量
        size_t getFreeBlockCount() const {
            return freeBlocks_.size();
        }

    private:
        size_t blockSize_;           // 每个内存块的大小
        size_t blockCount_;          // 内存块的总数
        std::vector<char> pool_;     // 内存池
        std::vector<void*> freeBlocks_;  // 空闲块列表
    };

    try {
        // 创建一个内存池，每个块大小为 sizeof(int)，共 10 个块
        MemoryPool pool(sizeof(int), 10);

        // 分配一块内存
        int* p1 = static_cast<int*>(pool.allocate());
        *p1 = 42;
        cout << "Allocated value: " << *p1 << endl;

        // 分配另一块内存
        int* p2 = static_cast<int*>(pool.allocate());
        *p2 = 100;
        cout << "Allocated value: " << *p2 << endl;

        // 释放内存
        pool.deallocate(p1);
        pool.deallocate(p2);

        // 打印空闲块数量
        cout << "Free blocks after deallocation: " << pool.getFreeBlockCount() << endl;
    } catch (const std::bad_alloc& e) {
        cout << "捕获 bad_alloc: " << e.what() << endl;
    }
}

// 12.6.6 综合案例与思考：对象池性能对比
static void case_12_6_6() {
    std::cout << "\n===== 12.6.6 综合案例与思考：对象池性能对比 =====\n";
    using namespace std;
    const int COUNT = 100000;

    // 对比：直接 new/delete vs 对象池
    cout << "=== new/delete 性能 ===" << endl;
    auto t1 = chrono::high_resolution_clock::now();
    for (int i = 0; i < COUNT; i++) {
        Ch12Bullet* b = new Ch12Bullet();
        b->active = true;
        delete b;
    }
    auto t2 = chrono::high_resolution_clock::now();
    cout << "耗时: " << chrono::duration_cast<chrono::microseconds>(t2 - t1).count() << "us" << endl;

    cout << "\n=== 对象池性能 ===" << endl;
    Ch12ObjectPool<Ch12Bullet> pool(100);
    t1 = chrono::high_resolution_clock::now();
    for (int i = 0; i < COUNT; i++) {
        Ch12Bullet* b = pool.acquire();
        b->active = true;
        pool.release(b);
    }
    t2 = chrono::high_resolution_clock::now();
    cout << "耗时: " << chrono::duration_cast<chrono::microseconds>(t2 - t1).count() << "us" << endl;
}

// 12.7.1 enable_shared_from_this
static void case_12_7_1() {
    std::cout << "\n===== 12.7.1 enable_shared_from_this =====\n";
    // 文档先给错误版（shared_ptr(this) 双重释放崩溃），危险行已注释在类内；
    // 文档用 detach + sleep 等待，这里改为 join，保证案例结束前线程安全收尾。
    {
        auto task = Ch12AsyncTask::Create("MyTask");
        task->Start();
        task->Join();
    }  // 外部 shared_ptr 销毁，但线程中的 self 已保活并结束，对象安全析构
    std::cout << "outer gone\n";
    std::cout << "(若用 shared_ptr<AsyncTask>(this) 创建独立控制块，同一内存会被释放两次而崩溃)\n";
}

// 12.7.2 自定义删除器
static void case_12_7_2() {
    std::cout << "\n===== 12.7.2 自定义删除器 =====\n";
    namespace fs = std::filesystem;
    // 文档原示例使用 "data.txt"/"log.txt"，这里放到系统临时目录，避免污染工程目录
    fs::path dir = fs::temp_directory_path() / "ch12_demo_12_7_2";
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::path dataFile = dir / "data.txt";
    fs::path logFile = dir / "log.txt";

    try {
        // 场景：用智能指针自动关闭文件
        {
            FILE* f = fopen(dataFile.string().c_str(), "w");
            if (f != nullptr) {
                std::fputs("hello custom deleter", f);
                std::shared_ptr<FILE> filePtr(f, [](FILE* p) {
                    std::printf("自动关闭文件\n");
                    std::fclose(p);
                });
                // 离开作用域时自动调用 fclose，不会忘记
            } else {
                std::cout << "文件打开失败，跳过 shared_ptr 演示" << std::endl;
            }
        }

        // unique_ptr 的自定义删除器需要传递删除器类型
        {
            auto deleter = [](FILE* p) {
                if (p != nullptr) std::fclose(p);
            };
            FILE* f = fopen(logFile.string().c_str(), "w");
            if (f != nullptr) {
                std::unique_ptr<FILE, decltype(deleter)> filePtr(f, deleter);
                std::fputs("log line", filePtr.get());
            }
        }
        std::cout << "unique_ptr 自定义删除器演示完成" << std::endl;

        // 经典场景：数据库连接池（文档示意代码，此处用可运行的等价演示）
        class DBConn {
        public:
            void disconnect() { std::cout << "归还到连接池（不 delete）\n"; }
        };
        std::shared_ptr<DBConn> conn(new DBConn, [](DBConn* c) {
            c->disconnect();  // 不 delete，而是归还连接池
        });
        (void)conn;
    } catch (const std::exception& e) {
        std::cout << "捕获异常: " << e.what() << std::endl;
    }

    fs::remove_all(dir, ec);  // 清理临时目录
}

// 12.7.3 weak_ptr 打破循环引用
static void case_12_7_3() {
    std::cout << "\n===== 12.7.3 weak_ptr 打破循环引用 =====\n";
    // 文档错误版（a->b_ptr = b; b->a_ptr = a; 双方都用 shared_ptr）：
    // 引用计数永不归零，离开作用域后 A、B 的析构函数都不会被调用——内存泄漏。
    // 为避免真实泄漏，错误版的互相赋值已注释，只打印说明：
    std::cout << "[提示] 若 A、B 互相持有 shared_ptr，引用计数永不归零，"
                 "离开作用域后析构函数不会被调用（内存泄漏）——已注释危险行\n";

    // 解决方案：将其中一个改为 std::weak_ptr（见文件顶部 Ch12LoopB 定义）
    {
        auto a = std::make_shared<Ch12LoopA>();
        auto b = std::make_shared<Ch12LoopB>();
        a->b_ptr = b;      // A 持有 B（强引用）
        b->a_ptr = a;      // B 只观察 A（弱引用，不增加计数）
        b->doSomething();  // 使用前先 lock() 提升
    }
    std::cout << "离开作用域后 A、B 均被正常销毁（见上方析构输出）\n";

    std::cout << "\nweak_ptr 三个核心操作: lock() 提升为 shared_ptr / "
                 "expired() 检查是否销毁 / use_count() 查看计数" << std::endl;
}

// 12.7.4 make_shared 的优势
static void case_12_7_4() {
    std::cout << "\n===== 12.7.4 make_shared 的优势 =====\n";
    using namespace std;
    class Widget {
    public:
        explicit Widget(int v) : v_(v) {}
        int v_;
    };

    // 方式一：两次内存分配（对象 + 控制块分开）
    std::shared_ptr<Widget> p1(new Widget(42));
    // 方式二：一次内存分配（对象和控制块紧邻分配）
    auto p2 = std::make_shared<Widget>(42);  // ✅ 推荐
    std::cout << "p1->v_ = " << p1->v_ << ", p2->v_ = " << p2->v_ << std::endl;

    // 异常风险场景（危险版已注释，只运行安全版）
    auto computePriority = []() { return 5; };
    auto process = [](shared_ptr<Widget> p, int priority) {
        cout << "process: value=" << (p ? p->v_ : -1) << " priority=" << priority << endl;
    };
    // ❌ 危险写法（已注释）：编译器可能先执行 new、再执行 computePriority()、
    //    再构造 shared_ptr；如果 computePriority() 抛异常，new 出来的内存就泄漏了
    // process(shared_ptr<Widget>(new Widget), computePriority());
    // ✅ make_shared 保证原子性
    process(std::make_shared<Widget>(42), computePriority());

    cout << "核心优势: 性能更好(一次分配) / 异常安全 / 代码更简洁" << endl;
    cout << "注意: make_shared 的内存要等所有 weak_ptr 都销毁后才释放" << endl;
}

// 12.8.2 new/delete 的底层过程
static void case_12_8_2() {
    std::cout << "\n===== 12.8.2 new/delete 的底层过程 =====\n";
    using namespace std;
    // new 表达式的三步操作（伪代码见文档）：
    // 1. operator new 分配内存  2. placement new 调用构造函数  3. 类型转换
    // operator new 默认实现就是 malloc；可以被类内重载：
    class Pool {
    public:
        // 自定义内存分配
        static void* operator new(size_t size) {
            cout << "自定义new: " << size << "字节" << endl;
            return malloc(size);
        }
        static void operator delete(void* p) {
            cout << "自定义delete" << endl;
            free(p);
        }
    };

    Pool* p = new Pool();  // 触发自定义 operator new
    delete p;              // 触发自定义 operator delete

    cout << "\nnew[] 与 delete[] 的区别：" << endl;
    int* arr = new int[10];
    // 底层：operator new[](10 * sizeof(int) + 额外字节)
    // 额外字节用于记录数组元素个数，delete[] 需要知道调用多少次析构函数
    delete[] arr;
    // 底层：根据隐藏的计数器调用10次析构函数，然后 operator delete[]()
    cout << "new[] 额外记录元素个数，delete[] 据此逐个析构" << endl;
}

// 12.8.3 智能指针的底层实现（大小验证）
static void case_12_8_3() {
    std::cout << "\n===== 12.8.3 智能指针的底层实现 =====\n";
    // unique_ptr —— 零开销抽象：只有一个裸指针成员，sizeof 与 T* 相同
    std::cout << "sizeof(int*)                = " << sizeof(int*) << std::endl;
    std::cout << "sizeof(std::unique_ptr<int>)= " << sizeof(std::unique_ptr<int>) << std::endl;
    // shared_ptr —— 引用计数：ptr_ + control_ 两个指针，sizeof 为 16（64 位平台）
    // 控制块内含 atomic<int> strong_count / weak_count 等（简化模型见文档）
    std::cout << "sizeof(std::shared_ptr<int>)= " << sizeof(std::shared_ptr<int>) << std::endl;
    std::cout << "拷贝时 strong_count++ (原子递增)；析构时 --，归 0 则 delete 对象" << std::endl;
    std::cout << "make_shared 在一次分配中同时创建对象和控制块" << std::endl;
}

// 12.9.1 训练题：简易内存池 + 手写 unique_ptr
static void case_12_9_1() {
    std::cout << "\n===== 12.9.1 训练题：简易内存池 =====\n";
    using namespace std;
    // 训练题1：实现简易内存池
    class SimplePool {
        struct Block {
            Block* next;
        };
        Block* freeList_;
        vector<void*> chunks_;
        size_t blockSize_;
        size_t chunkSize_;

    public:
        SimplePool(size_t blockSize, size_t blocksPerChunk = 32)
            : freeList_(nullptr),
              blockSize_(std::max(blockSize, sizeof(Block))),  // 文档用 max，此处加 std:: 限定
              chunkSize_(blocksPerChunk) {}

        ~SimplePool() {
            for (void* chunk : chunks_) ::operator delete(chunk);
        }

        void* allocate() {
            if (freeList_ == nullptr) expandPool();
            Block* block = freeList_;
            freeList_ = freeList_->next;
            return block;
        }

        void deallocate(void* p) {
            Block* block = static_cast<Block*>(p);
            block->next = freeList_;
            freeList_ = block;
        }

    private:
        void expandPool() {
            char* chunk = static_cast<char*>(::operator new(blockSize_ * chunkSize_));
            chunks_.push_back(chunk);
            for (size_t i = 0; i < chunkSize_; ++i) {
                Block* block = reinterpret_cast<Block*>(chunk + i * blockSize_);
                block->next = freeList_;
                freeList_ = block;
            }
        }
    };
    struct Point {
        double x, y, z;
    };

    SimplePool pool(sizeof(Point));

    // 分配
    vector<Point*> points;
    for (int i = 0; i < 100; ++i) {
        Point* p = static_cast<Point*>(pool.allocate());
        p->x = i;
        p->y = i * 2;
        p->z = i * 3;
        points.push_back(p);
    }

    cout << "分配了" << points.size() << "个Point对象" << endl;
    cout << "Point[50] = (" << points[50]->x << ", " << points[50]->y << ")" << endl;

    // 释放
    for (Point* p : points) pool.deallocate(p);
    cout << "全部释放完毕" << endl;
    cout << "练习重点：空闲链表的分配/回收机制、批量预分配减少系统调用、内存池避免碎片" << endl;

    cout << "\n===== 12.9.1 训练题：手写 unique_ptr =====\n";
    Ch12MyUniquePtr<int> p1(new int(42));
    cout << "*p1 = " << *p1 << endl;

    // Ch12MyUniquePtr<int> p2 = p1;  // 编译错误！禁止拷贝（文档原注释）
    Ch12MyUniquePtr<int> p2 = std::move(p1);  // 移动语义
    cout << "p1 is null? " << (!p1 ? "yes" : "no") << endl;
    cout << "*p2 = " << *p2 << endl;

    p2.reset(new int(100));
    cout << "*p2 = " << *p2 << endl;
    cout << "练习重点：移动语义实现所有权转移、禁止拷贝的语法、RAII资源管理" << endl;
}

// 12.9.2 不同类型对比
static void case_12_9_2() {
    std::cout << "\n===== 12.9.2 不同类型对比 =====\n";
    int i1 = 10;            // 整型变量，初始化为 10
    int* i2 = &i1;          // 整型指针，指向 i1
    int* i3 = new int(10);  // 动态分配的整型指针，初始化为 10
    int& i4 = i1;           // i4 是 i1 的引用

    std::cout << "i1: " << i1 << std::endl;    // 输出 10
    std::cout << "*i2: " << *i2 << std::endl;  // 输出 10
    std::cout << "*i3: " << *i3 << std::endl;  // 输出 10
    std::cout << "i4: " << i4 << std::endl;    // 输出 10

    i1 = 20;  // 修改 i1 的值
    std::cout << "After modifying i1:" << std::endl;
    std::cout << "i1: " << i1 << std::endl;    // 输出 20
    std::cout << "*i2: " << *i2 << std::endl;  // 输出 20
    std::cout << "i4: " << i4 << std::endl;    // 输出 20

    *i3 = 30;  // 修改 i3 指向的值
    std::cout << "After modifying *i3:" << std::endl;
    std::cout << "*i3: " << *i3 << std::endl;  // 输出 30

    delete i3;  // 释放堆内存
    i3 = nullptr;

    std::cout << "\n区别总结（详见文档表格）: 栈变量 / 指针 / 堆指针 / 引用 "
                 "在内存分配、生命周期、可空性上的差异" << std::endl;
}

// ============================================================
// main：菜单骨架
// ============================================================
struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"12.1.3", "综合案例：内存区域对比与动态数组", case_12_1_3},
    {"12.2.1", "new 分配内存（单个对象）", case_12_2_1},
    {"12.2.2", "delete 释放内存三条核心规则", case_12_2_2},
    {"12.3.1", "内存泄漏及修复", case_12_3_1},
    {"12.3.2", "野指针：返回局部变量地址", case_12_3_2},
    {"12.3.3", "悬空指针：delete 后访问", case_12_3_3},
    {"12.3.5", "空指针", case_12_3_5},
    {"12.3.6", "综合案例：内存问题集合与修复", case_12_3_6},
    {"12.4.1", "unique_ptr 独占所有权", case_12_4_1},
    {"12.4.2", "shared_ptr 共享所有权与引用计数", case_12_4_2},
    {"12.4.3", "weak_ptr 弱引用与循环引用", case_12_4_3},
    {"12.4.4", "综合案例：三种智能指针对比", case_12_4_4},
    {"12.5.1", "malloc 和 free", case_12_5_1},
    {"12.5.2", "calloc 零初始化分配", case_12_5_2},
    {"12.5.3", "realloc 调整已分配内存大小", case_12_5_3},
    {"12.5.4", "综合案例：malloc/calloc/realloc 对比", case_12_5_4},
    {"12.6.4", "内存池的实现", case_12_6_4},
    {"12.6.6", "综合案例：对象池性能对比", case_12_6_6},
    {"12.7.1", "enable_shared_from_this 异步保活", case_12_7_1},
    {"12.7.2", "自定义删除器（FILE/连接池）", case_12_7_2},
    {"12.7.3", "weak_ptr 打破循环引用", case_12_7_3},
    {"12.7.4", "make_shared 的优势", case_12_7_4},
    {"12.8.2", "new/delete 底层过程与 operator new 重载", case_12_8_2},
    {"12.8.3", "智能指针的底层实现（大小验证）", case_12_8_3},
    {"12.9.1", "训练题：简易内存池 + 手写 unique_ptr", case_12_9_1},
    {"12.9.2", "不同类型对比：值/指针/动态内存/引用", case_12_9_2},
};

static constexpr int kCaseCount = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

static void printMenu() {
    std::cout << "\n========== 案例菜单 ==========\n";
    for (int i = 0; i < kCaseCount; i++) {
        std::cout << kCases[i].id << "  " << kCases[i].title << "\n";
    }
    std::cout << "请输入案例编号或序号运行；a=全部运行；q=退出\n";
    std::cout << "==============================\n";
}

static void runCase(const CaseItem& item, bool withBanner) {
    if (withBanner) {
        std::cout << "\n---------- 案例 " << item.id << " " << item.title << " ----------\n";
    }
    try {
        item.fn();
    } catch (const std::exception& e) {
        std::cout << "[案例 " << item.id << " 捕获异常] " << e.what() << "\n";
    } catch (...) {
        std::cout << "[案例 " << item.id << " 捕获未知异常]\n";
    }
}

int main(int argc, char** argv) {
    // 1) 有命令行参数：与 kCases[].id 做前缀匹配，命中即运行后退出
    if (argc > 1) {
        std::string arg = argv[1];
        bool matched = false;
        for (int i = 0; i < kCaseCount; i++) {
            std::string id = kCases[i].id;
            if (arg == id || id.rfind(arg, 0) == 0) {
                runCase(kCases[i], false);
                matched = true;
            }
        }
        if (!matched) {
            std::cout << "未找到案例: " << arg << "\n";
            printMenu();
        }
        return 0;
    }

    // 2) 无参数：交互菜单
    printMenu();
    std::string line;
    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) break;  // EOF → 退出
        if (line == "q") break;
        if (line == "a") {
            for (int i = 0; i < kCaseCount; i++) {
                runCase(kCases[i], true);
            }
            continue;
        }
        // 匹配 id 或序号
        int index = -1;
        for (int i = 0; i < kCaseCount; i++) {
            if (line == kCases[i].id || line == std::to_string(i + 1)) {
                index = i;
                break;
            }
        }
        if (index >= 0) {
            runCase(kCases[index], false);
        } else {
            std::cout << "无效输入: " << line << "\n";
            printMenu();
        }
    }
    std::cout << "bye\n";
    return 0;
}
