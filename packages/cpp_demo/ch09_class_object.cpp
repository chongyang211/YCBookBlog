// ============================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/09.类和对象.md
// 章节标题: 第 9 章 C++ 类和对象
// 编译命令: clang++ -std=c++20 -Wall ch09_class_object.cpp -o ch09
// 用法说明:
//   ./ch09          进交互菜单（输入编号运行单个案例，a=全部运行，q=退出）
//   ./ch09 9.3.2    直接跑指定案例（支持 id 前缀匹配，如 ./ch09 9.3 会跑第一个 9.3.x 案例）
// 说明:
//   1. 文档中每个代码案例对应一个 case_9_x_y() 函数，编号与文档小节编号一致。
//   2. 每个案例完全自包含，案例之间互不调用；确需类外定义（静态成员类外初始化、
//      友元类外定义等）的代码放在对应的具名命名空间中（内部链接，不污染全局）。
//   3. 文档中「故意写错」的教学示例已注释掉，并在运行时打印一句话说明打开后果。
//      所有真正执行的代码都是安全的：不会崩溃、不会等待输入。
// ============================================================

#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// ---------- 案例函数前置声明 ----------
static void case_9_1_2();
static void case_9_1_3();
static void case_9_2_1();
static void case_9_2_2();
static void case_9_2_3();
static void case_9_2_4();
static void case_9_2_5();
static void case_9_2_6();
static void case_9_3_1();
static void case_9_3_2();
static void case_9_3_3();
static void case_9_3_4();
static void case_9_3_5();
static void case_9_3_6();
static void case_9_3_7();
static void case_9_4_1();
static void case_9_4_2();
static void case_9_4_3();
static void case_9_4_4();
static void case_9_4_5();
static void case_9_4_7();
static void case_9_4_10();
static void case_9_4_12();
static void case_9_5_1();
static void case_9_5_2();
static void case_9_6_1();
static void case_9_6_2();
static void case_9_6_3();
static void case_9_6_4();
static void case_9_6_5();
static void case_9_7_2();
static void case_9_7_3();
static void case_9_7_4();
static void case_9_7_5();
static void case_9_9_1();
static void case_9_9_2();
static void case_9_10_1();
static void case_9_10_2();
static void case_9_10_3();
static void case_9_10_4();
static void case_9_10_5();
static void case_9_11_1();
static void case_9_11_2();
static void case_9_11_3();

// =====================================================================
// 需要类外定义的案例代码（静态成员类外初始化 / 友元类外定义）。
// 放入具名命名空间保持内部链接，避免与其它编译单元冲突。
// =====================================================================

// 9.2.6 综合案例与思考：BankAccount 含静态成员 nextId（类内声明、类外初始化）
namespace ch09_case_926 {
class BankAccount {
private:
    std::string owner;
    double balance;
    int id;
    static int nextId;  // 静态成员，自动分配ID

public:
    // 构造函数
    BankAccount(const std::string& name, double init = 0.0)
        : owner(name), balance(init), id(nextId++) {}

    // 存款
    void deposit(double amount) {
        if (amount > 0) balance += amount;
    }

    // 查询
    void display() const {
        std::cout << "[ID:" << id << "] " << owner
                  << " 余额: " << balance << "元" << std::endl;
    }

    // 通过指针操作演示
    static void transferViaPointer(BankAccount* from, BankAccount* to, double amount) {
        if (from->balance >= amount) {
            from->balance -= amount;
            to->balance += amount;
            std::cout << from->owner << " -> " << to->owner
                      << " 转账" << amount << "元" << std::endl;
        }
    }
};

// 静态成员必须类外初始化（局部类无法拥有静态数据成员，故放在命名空间中）
int BankAccount::nextId = 1001;
}  // namespace ch09_case_926

// 9.3.1 成员变量：Person 含静态成员 a、b（类内声明、类外初始化）
namespace ch09_case_931 {
class Person {
public:
    static int a;   // 静态成员变量
    int c;          // 普通成员变量
private:
    static int b;   // 静态成员变量也是有访问权限的
};

int Person::a = 10;
int Person::b = 10;
}  // namespace ch09_case_931

// 9.3.2 成员函数：Person 含静态成员函数与静态成员变量
namespace ch09_case_932 {
class Person {
public:
    static int a;
    int b;
    static void func() {
        std::cout << "func调用，可以直接用类调用，也可以用对象调用" << std::endl;
        a = 100;
        // b = 100; // 错误，不可以访问非静态成员变量（静态成员函数没有 this 指针）
    }
    void func3() {
        std::cout << "普通func调用，必须用对象调用" << std::endl;
    }
private:
    // 静态成员函数也是有访问权限的
    static void func2() {
        std::cout << "func2调用" << std::endl;
    }
};
int Person::a = 10;
}  // namespace ch09_case_932

// 9.3.6 static constexpr：三种类内常量写法 + 非整型 static const 的类外定义
namespace ch09_case_936 {
class ServerConfig {
public:
    int timeout_;                                   // ① 普通成员：每对象一份，可修改
    static const int kVersion = 2;                  // ② 静态 const：C++98 风格，整型可类内初始化
    static constexpr int kSoftTimeoutSeconds = 360; // ③ 静态 constexpr：C++11 推荐，类内搞定
};

// 非整型 static const 仍需类外定义（文档注释中的示例，这里真实给出）
class Config {
public:
    static const double kRate;
};
const double Config::kRate = 0.75;
}  // namespace ch09_case_936

// 9.3.7 综合案例与思考：Employee 含静态成员 count / totalSalary
namespace ch09_case_937 {
class Employee {
private:
    std::string name;
    double salary;
    static int count;           // 静态成员：统计员工总数
    static double totalSalary;  // 静态成员：薪资总和

public:
    // explicit 防止隐式转换
    explicit Employee(const std::string& n, double s = 5000.0)
        : name(n), salary(s) {
        count++;
        totalSalary += salary;
    }

    ~Employee() {
        count--;
        totalSalary -= salary;
    }

    // getter（只读接口）
    std::string getName() const { return name; }
    double getSalary() const { return salary; }

    // setter（带校验的写接口）
    void setSalary(double s) {
        if (s >= 0) {
            totalSalary += (s - salary);
            salary = s;
        } else {
            std::cout << "薪资不能为负数！" << std::endl;
        }
    }

    // 静态成员函数：访问静态数据
    static int getCount() { return count; }
    static double getAverageSalary() {
        return count > 0 ? totalSalary / count : 0;
    }

    void display() const {
        std::cout << name << " 薪资:" << salary << std::endl;
    }
};

int Employee::count = 0;
double Employee::totalSalary = 0;
}  // namespace ch09_case_937

// 9.7.2 全局函数做友元：友元全局函数需在类外定义，故放入命名空间
namespace ch09_case_972 {
class Building {
    // 告诉编译器 goodGay全局函数 是 Building类的好朋友，可以访问类中的私有内容
    friend void goodGay(Building* building);
public:
    Building() {
        this->sittingRoom = "客厅";
        this->bedRoom = "卧室";
    }
public:
    std::string sittingRoom;  // 客厅
private:
    std::string bedRoom;      // 卧室
};

// 全局函数做友元（类外定义）
void goodGay(Building* building) {
    std::cout << "好基友正在访问： " << building->sittingRoom << std::endl;
    std::cout << "好基友正在访问： " << building->bedRoom << std::endl;  // 可以访问类中私有成员
}
}  // namespace ch09_case_972

// 9.7.4 成员函数做友元：成员函数做友元必须类外定义，故放入命名空间
namespace ch09_case_974 {
class Building;

class goodGay {
public:
    goodGay();
    void visit();   // 只让 visit 函数作为 Building 的好朋友，可以访问 Building 中私有内容
    void visit2();
    ~goodGay();     // 文档未释放 building，这里补析构防止内存泄漏（改编点）

private:
    Building* building;
};

class Building {
    // 告诉编译器 goodGay类中的 visit 成员函数 是 Building 好朋友，可以访问私有内容
    friend void goodGay::visit();

public:
    Building();

public:
    std::string m_SittingRoom;  // 客厅
private:
    std::string m_BedRoom;      // 卧室
};

Building::Building() {
    this->m_SittingRoom = "客厅";
    this->m_BedRoom = "卧室";
}

goodGay::goodGay() {
    building = new Building;
}

goodGay::~goodGay() {
    delete building;  // 改编点：文档原代码泄漏，这里补上释放
}

void goodGay::visit() {
    std::cout << "好基友正在访问" << building->m_SittingRoom << std::endl;
    std::cout << "好基友正在访问" << building->m_BedRoom << std::endl;
}

void goodGay::visit2() {
    std::cout << "好基友正在访问" << building->m_SittingRoom << std::endl;
    // std::cout << "好基友正在访问" << building->m_BedRoom << std::endl;
    // visit2 不是友元，访问 m_BedRoom 会编译报错
}
}  // namespace ch09_case_974

// 9.7.5 综合案例与思考：友元三种实现，含友元成员函数的类外定义
namespace ch09_case_975 {
class BankAccount;  // 前置声明

// 先声明 TaxOffice 及其成员函数（友元成员函数要求先声明）
class TaxOffice {
public:
    void checkBalance(const BankAccount& acc);  // 只声明，定义放在 BankAccount 之后
};

class BankAccount {
    std::string owner;
    double balance;

    // 1. 全局函数做友元
    friend void auditAccount(const BankAccount& acc);

    // 2. 类做友元
    friend class BankAuditor;

    // 3. 成员函数做友元（前置声明）
    friend void TaxOffice::checkBalance(const BankAccount& acc);

public:
    BankAccount(const std::string& name, double bal)
        : owner(name), balance(bal) {}

    void show() const {
        std::cout << owner << " 余额: " << balance << std::endl;
    }
};

// 前置声明的完整实现
void TaxOffice::checkBalance(const BankAccount& acc) {
    // 友元成员函数可以访问私有成员
    std::cout << "[税务] " << acc.owner << " 余额: " << acc.balance << std::endl;
}

// 全局友元函数
void auditAccount(const BankAccount& acc) {
    std::cout << "[审计] " << acc.owner << " 余额: " << acc.balance << std::endl;
}

// 友元类
class BankAuditor {
public:
    void inspect(const BankAccount& acc) {
        std::cout << "[审计员] " << acc.owner << " 余额: " << acc.balance << std::endl;
        if (acc.balance > 100000) {
            std::cout << "  -> 大额账户，需重点关注" << std::endl;
        }
    }
};
}  // namespace ch09_case_975

// 9.11.2 训练题2：对象生命周期跟踪器 Tracker 含静态成员 counter_
namespace ch09_case_9112 {
class Tracker {
    std::string name_;
    static int counter_;

public:
    // 默认构造
    Tracker(const std::string& name = "unnamed")
        : name_(name + "#" + std::to_string(++counter_)) {
        std::cout << "  [构造] " << name_ << std::endl;
    }

    // 拷贝构造
    Tracker(const Tracker& other)
        : name_(other.name_ + "(copy)") {
        std::cout << "  [拷贝构造] " << name_ << std::endl;
    }

    // 移动构造
    Tracker(Tracker&& other) noexcept
        : name_(other.name_ + "(move)") {
        other.name_ = "moved-from";
        std::cout << "  [移动构造] " << name_ << std::endl;
    }

    // 析构
    ~Tracker() {
        std::cout << "  [析构] " << name_ << std::endl;
    }

    std::string getName() const { return name_; }
};

int Tracker::counter_ = 0;

Tracker createTracker(const std::string& name) {
    Tracker t(name);
    return t;  // 可能触发NRVO或移动
}

void passByValue(Tracker t) {
    std::cout << "  函数内: " << t.getName() << std::endl;
}
}  // namespace ch09_case_9112

// =====================================================================
// 案例实现
// =====================================================================

// ---------- 9.1.2 struct和class区别 ----------
static void case_9_1_2() {
    std::cout << "\n===== 9.1.2 struct和class区别 =====\n";
    using namespace std;
    struct Point1 {  // struct: 默认 public
        int x, y;
    };
    class Point2 {   // class: 默认 private
        int x, y;
    public:
        void set(int a, int b) { x = a; y = b; }
        void print() { cout << x << ", " << y << endl; }
    };

    Point1 p1{10, 20};  // 可直接访问
    cout << p1.x << ", " << p1.y << endl;

    Point2 p2;
    p2.set(30, 40);  // 需通过公有方法访问
    p2.print();
}

// ---------- 9.1.3 综合案例与思考 ----------
static void case_9_1_3() {
    std::cout << "\n===== 9.1.3 综合案例与思考 =====\n";
    using namespace std;
    // 用 struct 定义一个简单的数据载体
    struct Point {
        double x, y;  // 默认 public
        void print() {
            cout << "Point(" << x << ", " << y << ")" << endl;
        }
    };
    // 用 class 定义一个封装良好的类
    class Circle {
        double radius;  // 默认 private
    public:
        Circle(double r) : radius(r) {}
        double area() const { return 3.14159 * radius * radius; }
        double perimeter() const { return 2 * 3.14159 * radius; }
        // 友好输出
        void show() const {
            cout << "Circle(radius=" << radius
                 << ", area=" << area()
                 << ", perimeter=" << perimeter() << ")" << endl;
        }
    };

    // struct: 直接访问成员
    Point p{3.0, 4.0};
    p.print();  // Point(3, 4)
    p.x = 10;   // 可以直接修改

    // class: 通过接口访问
    Circle c(5.0);
    c.show();  // 输出面积和周长
    // c.radius = 10;  // 编译错误！private 不可直接访问（故注释掉）

    // 验证类和对象的关系
    cout << "sizeof(Circle) = " << sizeof(Circle) << endl;  // 类对象占内存
    cout << "Circle 只有一个 double 成员，大小 = " << sizeof(double) << endl;

    // 一个类可以创建多个独立对象
    Circle c1(1), c2(2), c3(3);
    c1.show(); c2.show(); c3.show();
}

// ---------- 9.2.1 类的定义 ----------
static void case_9_2_1() {
    std::cout << "\n===== 9.2.1 类的定义 =====\n";
    using namespace std;
    // 文档此节只给出了类定义、没有 main；这里补一个最小使用示例（改编点）
    // 注：文档成员写的是 char* name，为避免 C++20 字符串字面量转换告警，这里改为 const char*
    class Student {
    public:
        // 成员变量
        const char* name;
        int age;
        float score;

        // 成员函数
        void say() {
            cout << name << "的年龄是" << age << "，成绩是" << score << endl;
        }
    };

    Student stu;
    stu.name = "打工充";
    stu.age = 30;
    stu.score = 100;
    stu.say();
    cout << "封装的意义：将属性和行为作为一个整体表现事物，并加以权限控制" << endl;
    cout << "类是模板不占内存，创建对象后成员变量才有存储空间" << endl;
}

// ---------- 9.2.2 创建对象 ----------
static void case_9_2_2() {
    std::cout << "\n===== 9.2.2 创建对象 =====\n";
    using namespace std;
    {
        // 创建对象时 class 关键字可以省略（C++ 兼容 C 风格），但通常直接使用类名
        class Student {
        public:
            const char* name = "默认";
            int age = 0;
        };
        class Student yc1;   // C 风格，合法但不推荐
        Student yc2;         // C++ 惯用写法
        Student yc3[100];    // 创建对象数组
        yc2.age = 30;
        cout << "yc2.age = " << yc2.age
             << "，对象数组 yc3 共 " << sizeof(yc3) / sizeof(Student) << " 个对象，"
             << "sizeof(yc3) = " << sizeof(yc3) << " 字节" << endl;
        (void)yc1;
    }
    {
        // 如果类提供了有参构造函数，则必须在创建对象时传入对应参数
        class Student {
        private:
            string number;
            string name;
        public:
            Student(const string& num, const string& nm)
                : number(num), name(nm) {}  // 初始化列表，效率更高
            void show() const { cout << "学号:" << number << " 姓名:" << name << endl; }
        };
        Student yc("2024001", "打工充");  // 调用有参构造函数
        yc.show();
    }
    cout << "使用初始化列表而非在构造函数体内赋值，可以避免成员变量先默认初始化再被覆盖，"
            "对 const 和引用成员更是唯一可行的初始化方式" << endl;
}

// ---------- 9.2.3 访问类成员 ----------
static void case_9_2_3() {
    std::cout << "\n===== 9.2.3 访问类成员 =====\n";
    using namespace std;
    class Student {
    public:
        const char* name;
        int age;
        float score;
        void say() {
            cout << name << "的年龄是" << age << "，成绩是" << score << endl;
        }
    };

    Student stu;              // stu 在栈上分配内存
    stu.name = "打工充";      // 赋值成员变量
    stu.age = 30;
    stu.score = 100;
    stu.say();                // 调用成员函数

    // 每个对象拥有一份独立的成员变量副本，成员函数代码只有一份（通过隐式 this 区分调用对象）
    Student stu2;
    stu2.name = "另一个人";
    stu2.age = 18;
    stu2.score = 90;
    stu2.say();
    cout << "关键点：. 左侧是对象本身；只能访问 public 成员；成员变量每个对象一份，成员函数共享一份" << endl;
}

// ---------- 9.2.4 对象指针 ----------
static void case_9_2_4() {
    std::cout << "\n===== 9.2.4 对象指针 =====\n";
    using namespace std;
    class Student {
    public:
        const char* name;
        int age;
        float score;
        void say() {
            cout << name << "的年龄是" << age << "，成绩是" << score << endl;
        }
    };

    Student stu;
    Student* pStu = &stu;  // 指向栈上已有的对象

    Student* pStu2 = new Student;  // 在堆上 new 出一个匿名对象
    // 通过指针访问成员时用 -> 代替 .
    pStu2->name = "打工充";
    pStu2->age = 30;
    pStu2->score = 92.5f;
    pStu2->say();
    delete pStu2;  // 释放堆内存（new 和 delete 应成对使用）

    pStu->name = "栈上对象";
    pStu->age = 25;
    pStu->score = 88.0f;
    pStu->say();
    cout << "栈上对象有名字、自动管理生命周期；堆上对象没有名字、必须手动 delete，否则内存泄漏" << endl;
}

// ---------- 9.2.5 案例实践 ----------
static void case_9_2_5() {
    std::cout << "\n===== 9.2.5 案例实践 =====\n";
    using namespace std;
    // 示例1：设计一个圆类，求圆的周长
    // 注：局部类的成员函数只能引用外层的 static 变量，故 PI 声明为 static
    static const double PI = 3.14;
    // class代表设计一个类，后面跟着的是类名
    class Circle {
    public:  // 访问权限  公共的权限
        // 属性
        int r;
        // 行为：获取到圆的周长
        double calculate() {
            return 2 * PI * r;
        }
    };
    // 通过圆类，创建圆的对象
    Circle c1;    // c1就是一个具体的圆
    c1.r = 10;    // 给圆对象的半径 进行赋值操作
    // 2 * pi * 10 = 62.8
    cout << "圆的周长为： " << c1.calculate() << endl;

    // 示例2：设计一个学生类，属性有姓名和学号，可以给姓名和学号赋值，可以显示学生的姓名和学号
    class Student {
    public:
        void setName(string name) {
            m_name = name;
        }
        void setID(int id) {
            m_id = id;
        }
        void showStudent() {
            cout << "name:" << m_name << " ID:" << m_id << endl;
        }
    public:
        string m_name;
        int m_id;
    };
    Student stu;
    stu.setName("德玛西亚");
    stu.setID(250);
    stu.showStudent();
}

// ---------- 9.2.6 综合案例与思考（BankAccount）----------
static void case_9_2_6() {
    std::cout << "\n===== 9.2.6 综合案例与思考（银行账户）=====\n";
    using namespace std;
    using ch09_case_926::BankAccount;

    // 栈上创建对象 —— 用.访问
    BankAccount acc1("张三", 5000);
    BankAccount acc2("李四", 3000);
    acc1.display();
    acc2.display();

    // 堆上创建对象 —— 用->访问
    BankAccount* pAcc = new BankAccount("王五", 10000);
    pAcc->display();
    pAcc->deposit(2000);
    pAcc->display();

    // 对象指针操作
    BankAccount::transferViaPointer(&acc1, &acc2, 1500);
    acc1.display();
    acc2.display();

    // 对象数组
    BankAccount accounts[] = {
        BankAccount("用户A", 100),
        BankAccount("用户B", 200),
        BankAccount("用户C", 300)
    };
    for (const auto& acc : accounts) acc.display();

    delete pAcc;
    // 思考题提示：nextId 为 static 使所有对象共享一个自增计数器；display() 后的 const 保证查询不改对象
}

// ---------- 9.3.1 成员变量 ----------
static void case_9_3_1() {
    std::cout << "\n===== 9.3.1 成员变量 =====\n";
    using namespace std;
    using ch09_case_931::Person;

    // 1、通过对象
    Person p1;
    p1.a = 100;
    cout << "p1.a = " << p1.a << endl;

    Person p2;
    p2.a = 200;
    p2.c = 300;
    cout << "p1.a = " << p1.a << endl;  // 共享同一份数据
    cout << "p2.a = " << p2.a << endl;
    cout << "p1.c = " << p1.c << endl;
    cout << "p2.c = " << p2.c << endl;

    // 2、通过类名
    cout << "a = " << Person::a << endl;

    // cout << "b = " << Person::b << endl;  // 私有权限访问不到（故注释掉）
    cout << "（b 是 private 静态成员，类外通过 Person::b 访问会编译报错）" << endl;
    cout << "静态成员：所有对象共享同一份数据，编译阶段分配内存，类内声明类外初始化" << endl;
}

// ---------- 9.3.2 成员函数 ----------
static void case_9_3_2() {
    std::cout << "\n===== 9.3.2 成员函数 =====\n";
    using namespace std;
    using ch09_case_932::Person;

    // 1、通过对象
    Person p1;
    p1.func();
    p1.func3();

    // 2、通过类名
    Person::func();
    // Person::func2();  // 私有权限访问不到（故注释掉）
    cout << "（func2 是 private 静态成员函数，类外通过 Person::func2() 调用会编译报错）" << endl;
    cout << "静态成员函数：所有对象共享同一个函数，只能访问静态成员变量" << endl;
}

// ---------- 9.3.3 访问权限 ----------
static void case_9_3_3() {
    std::cout << "\n===== 9.3.3 访问权限 =====\n";
    using namespace std;
    // 三种权限
    // 公共权限  public     类内可以访问  类外可以访问
    // 保护权限  protected  类内可以访问  类外不可以访问
    // 私有权限  private    类内可以访问  类外不可以访问
    class Person {
        // 公共权限
    public:
        string name;
        // 保护权限
    protected:
        string car;
        // 私有权限
    private:
        int password;
    public:
        void func() {
            name = "打工充";
            car = "雅阁";
            password = 123456;
        }
        // 仅供演示：类内三种权限都可以访问
        void showAll() const {
            cout << "类内访问：name=" << name << " car=" << car << " password=" << password << endl;
        }
    };

    Person p;
    p.name = "逗比";
    // p.car = "奔驰";     // 保护权限类外访问不到（编译错误，故注释掉）
    // p.password = 123;   // 私有权限类外访问不到（编译错误，故注释掉）
    cout << "p.name = " << p.name << endl;
    cout << "（p.car 是 protected、p.password 是 private，类外访问都会编译报错）" << endl;
    p.func();      // 类内可以访问全部成员
    p.showAll();
}

// ---------- 9.3.4 成员设置私有 ----------
static void case_9_3_4() {
    std::cout << "\n===== 9.3.4 成员设置私有 =====\n";
    using namespace std;
    class Person {
    private:
        string name;   // 可读可写  姓名
        int age;       // 只读  年龄
        string lover;  // 只写  情人
    public:
        string getName() {
            return name;
        }
        void setName(string name) {
            Person::name = name;
        }
        int getAge() {
            return age;
        }
        void setAge(int age) {
            Person::age = age;
        }
        void setLover(string lover) {
            this->lover = lover;
        }
    };

    Person p;
    // 姓名设置
    p.setName("张三");
    cout << "姓名： " << p.getName() << endl;
    // 年龄设置
    p.setAge(50);
    cout << "年龄： " << p.getAge() << endl;
    // 情人设置
    p.setLover("逗比");
    // cout << "情人： " << p.lover << endl;  // 只写属性，不可以读取（编译错误，故注释掉）
    cout << "（lover 是只写属性，外部没有 getter，直接访问 p.lover 会编译报错）" << endl;
    cout << "优点1：自己控制读写权限；优点2：写权限可检测数据有效性" << endl;
}

// ---------- 9.3.5 explicit ----------
static void case_9_3_5() {
    std::cout << "\n===== 9.3.5 explicit =====\n";
    using namespace std;
    class MyClass1 {
    public:
        MyClass1(int value) : value_(value) {}
        int get() const { return value_; }
    private:
        int value_;
    };
    class MyClass2 {
    public:
        explicit MyClass2(int value) : value_(value) {}
        int get() const { return value_; }
    private:
        int value_;
    };
    // 文档中是两个普通函数，案例内不能定义自由函数，这里改用 lambda（行为等价）
    auto func1 = [](const MyClass1& obj) { (void)obj; };
    auto func2 = [](const MyClass2& obj) { (void)obj; };

    MyClass1 obj11(10);   // 正确：显式调用构造函数
    MyClass1 obj12 = 20;  // 正确：可以隐式转换
    func1(30);            // 正确：可以隐式转换
    cout << "obj11.get() = " << obj11.get() << ", obj12.get() = " << obj12.get() << endl;

    MyClass2 obj21(10);   // 正确：显式调用构造函数
    func2(MyClass2(30));  // 正确：显式构造后传参
    // MyClass2 obj22 = 20;  // 错误：explicit 禁止隐式转换（编译错误，故注释掉）
    // func2(30);            // 错误：explicit 禁止隐式转换（编译错误，故注释掉）
    cout << "MyClass1（无 explicit）：MyClass1 obj12 = 20; 和 func1(30); 都能隐式转换，编译通过" << endl;
    cout << "MyClass2（explicit）：MyClass2 obj22 = 20; 和 func2(30); 会编译报错，必须显式调用构造函数" << endl;
}

// ---------- 9.3.6 static constexpr ----------
static void case_9_3_6() {
    std::cout << "\n===== 9.3.6 static constexpr =====\n";
    using namespace std;
    using ch09_case_936::Config;
    using ch09_case_936::ServerConfig;

    ServerConfig cfg;
    cfg.timeout_ = 30;  // ① 普通成员：每对象一份，可修改
    cout << "① 普通成员    timeout_ = " << cfg.timeout_
         << "（每对象一份，可修改，编译期不可用）" << endl;
    cout << "② 静态 const  kVersion = " << ServerConfig::kVersion
         << "（全局一份，整型可类内初始化，C++98 风格）" << endl;
    cout << "③ 静态 constexpr kSoftTimeoutSeconds = " << ServerConfig::kSoftTimeoutSeconds
         << "（全局一份，编译期可用，C++11+ 首选）" << endl;

    // static constexpr 可用作数组大小、模板参数（编译期 100% 可用）
    int arr[ServerConfig::kSoftTimeoutSeconds];
    cout << "kSoftTimeoutSeconds 作数组大小：sizeof(arr)/4 = "
         << sizeof(arr) / sizeof(int) << endl;
    (void)arr;

    // 非整型 static const 仍需类外定义（见命名空间中 Config::kRate 的定义）
    cout << "非整型 static const：Config::kRate = " << Config::kRate
         << "（必须类外定义）" << endl;
    cout << "选择建议：能用 C++11 就一律用 static constexpr，省去类外定义、语义最清晰" << endl;
}

// ---------- 9.3.7 综合案例与思考（Employee）----------
static void case_9_3_7() {
    std::cout << "\n===== 9.3.7 综合案例与思考（Employee）=====\n";
    using namespace std;
    using ch09_case_937::Employee;

    // explicit 测试
    // Employee e1 = "张三";  // 编译错误！explicit 禁止隐式转换（故注释掉）
    cout << "（Employee e1 = \"张三\" 因 explicit 会编译报错，必须显式构造）" << endl;
    Employee e1("张三", 8000);
    Employee e2("李四", 12000);
    Employee e3("王五");  // 使用默认薪资 5000

    e1.display();
    e2.display();
    e3.display();

    // 通过 setter 修改（带校验）
    e3.setSalary(7000);
    e3.setSalary(-100);  // 校验失败

    // 静态成员函数 —— 通过类名调用
    cout << "员工总数: " << Employee::getCount() << endl;
    cout << "平均薪资: " << Employee::getAverageSalary() << endl;
    // 思考题提示：静态成员函数没有 this 指针，所以不能访问非静态成员
}

// ---------- 9.4.1 构造和析构函数 ----------
static void case_9_4_1() {
    std::cout << "\n===== 9.4.1 构造和析构函数 =====\n";
    using namespace std;
    class Person {
    public:
        Person() {
            cout << "Person的构造函数调用" << endl;
        }
        ~Person() {
            cout << "Person的析构函数调用" << endl;
        }
    };

    Person p;
    cout << "main" << endl;
    // 文档预期输出：
    // Person的构造函数调用
    // main
    // Person的析构函数调用
    // 如果我们不提供构造和析构，编译器会提供（空实现）
}

// ---------- 9.4.2 构造函数分类 ----------
static void case_9_4_2() {
    std::cout << "\n===== 9.4.2 构造函数分类 =====\n";
    using namespace std;
    class Person {
    public:
        int age;
        // 无参（默认）构造函数
        Person() {
            cout << "无参构造函数!" << endl;
        }
        // 有参构造函数
        Person(int a) {
            age = a;
            cout << "有参构造函数!" << endl;
        }
        // 拷贝构造函数
        Person(const Person& p) {
            age = p.age;
            cout << "拷贝构造函数!" << endl;
        }
        // 析构函数
        ~Person() {
            cout << "析构函数!" << endl;
        }
    };

    // 调用无参构造函数（对应文档 test01）
    cout << "-- test01 --" << endl;
    {
        Person p;  // 调用无参构造函数
    }
    // 调用有参的构造函数（对应文档 test02）
    cout << "-- test02 --" << endl;
    {
        // 1.括号法，常用
        Person p1(10);
        // 注意1：调用无参构造函数不能加括号，如果加了编译器认为这是一个函数声明
        // Person p2();

        // 2.显式法（注：C++17 起编译器会做拷贝消除，临时对象可能不再额外构造/析构）
        Person p2 = Person(10);
        Person p3 = Person(p2);
        // Person(10) 单独写就是匿名对象；文档说明中当前行结束之后马上析构
        // （在新编译器下被拷贝消除，实际不会看到额外的构造/析构打印）

        // 3.隐式转换法
        Person p4 = 10;  // Person p4 = Person(10);
        Person p5 = p4;  // Person p5 = Person(p4);

        // 注意2：不能利用拷贝构造函数初始化匿名对象，编译器认为是对象声明
        // Person p6(p5);  // 这其实是合法的对象声明，文档指「Person p5(p4) 被当作函数声明」的历史问题
    }
}

// ---------- 9.4.3 拷贝构造函数 ----------
static void case_9_4_3() {
    std::cout << "\n===== 9.4.3 拷贝构造函数 =====\n";
    using namespace std;
    class Person {
    public:
        int age;
        Person() {
            cout << "无参构造函数!" << endl;
            age = 0;
        }
        Person(int age) {
            // 文档原文是 age = age（自己给自己赋值的笔误），这里改为 this->age = age（改编点）
            this->age = age;
            cout << "有参构造函数!" << endl;
        }
        Person(const Person& p) {
            cout << "拷贝构造函数!" << endl;
            age = p.age;
        }
        // 析构函数在释放内存之前调用
        ~Person() {
            cout << "析构函数!" << endl;
        }
    };

    // 1. 使用一个已经创建完毕的对象来初始化一个新对象
    cout << "-- test1 --" << endl;
    {
        Person man(80);            // p对象已经创建完毕
        Person newman1(man);       // 调用拷贝构造函数
        Person newman2 = man;      // 拷贝构造
        Person newman3;
        newman3 = man;             // 不是调用拷贝构造函数，赋值操作
    }
    // 2. 值传递的方式给函数参数传值（相当于 Person p1 = p;）
    //    文档中是普通函数，案例内用 lambda 等价实现（值传参同样触发拷贝构造）
    cout << "-- test2 --" << endl;
    {
        auto doWork = [](Person p) {
            cout << "给函数参数传值 " << &p << endl;
        };
        Person p;    // 无参构造函数
        doWork(p);
    }
    // 3. 以值方式返回局部对象（现代编译器会做 NRVO 拷贝消除）
    cout << "-- test3 --" << endl;
    {
        auto doWork2 = []() -> Person {
            Person p1;
            cout << (int*)&p1 << endl;
            return p1;
        };
        Person p = doWork2();
        cout << (int*)&p << endl;
        cout << "（开启 NRVO 时两个地址相同：返回值优化直接在 p 的位置构造）" << endl;
    }
}

// ---------- 9.4.4 构造调用规则 ----------
static void case_9_4_4() {
    std::cout << "\n===== 9.4.4 构造调用规则 =====\n";
    using namespace std;
    class Person {
    public:
        int age;
        Person() {
            cout << "无参构造函数!" << endl;
        }
        Person(int a) {
            age = a;
            cout << "有参构造函数!" << a << endl;
        }
        Person(Person& p) {
            age = p.age;
            cout << "拷贝构造函数!" << &p << endl;
        }
        ~Person() {
            cout << "析构函数" << endl;
        }
    };

    cout << "-- test1 --" << endl;
    {
        Person p1(10);
        // 如果不写拷贝构造，编译器会自动添加拷贝构造，并且做浅拷贝操作
        Person p2(p1);
        cout << "p2的年龄为： " << p2.age << endl;
    }
    cout << "-- test2 --" << endl;
    {
        // 如果用户提供有参构造，编译器不会提供默认构造，会提供拷贝构造
        Person p1;     // 本例自己提供了默认构造，因此不会出错
        Person p2(10); // 用户提供的有参
        Person p3(p2); // 此时如果用户没有提供拷贝构造，编译器会提供
        // 如果用户提供拷贝构造，编译器不会提供其他构造函数
        Person p4;     // 本例自己提供了默认构造
        Person p5(10); // 本例自己提供了有参
        Person p6(p5); // 用户自己提供拷贝构造
    }
    cout << "规则：用户定义有参构造则不再提供默认无参构造（但提供默认拷贝构造）；"
            "用户定义拷贝构造则不再提供其他构造函数" << endl;
}

// ---------- 9.4.5 初始化列表 ----------
static void case_9_4_5() {
    std::cout << "\n===== 9.4.5 初始化列表 =====\n";
    using namespace std;
    class Person {
    private:
        int a;
        int b;
        int c;
    public:
        // 传统方式（函数体内赋值）：
        // Person(int a, int b, int c) {
        //     this->a = a;
        //     this->b = b;
        //     this->c = c;
        // }
        // 初始化列表方式
        Person(int a, int b, int c) : a(a), b(b), c(c) {
            cout << "有参构造函数!" << endl;
        }
        void printPerson() {
            cout << "a:" << a << endl;
            cout << "b:" << b << endl;
            cout << "b:" << c << endl;  // 保留文档原文（此处文档笔误，应为 c:）
        }
    };

    Person p(1, 2, 3);
    p.printPerson();
    cout << "语法：构造函数()：属性1(值1),属性2(值2)... {}" << endl;
}

// ---------- 9.4.7 委托构造函数 ----------
// 注：文档该小节正文为空（只有标题），这里补充一个最小委托构造示例，
//     完整的委托构造用法见 9.4.12 综合案例中的 MyString。
static void case_9_4_7() {
    std::cout << "\n===== 9.4.7 委托构造函数 =====\n";
    using namespace std;
    class Widget {
        int value_;
        string tag_;
    public:
        // 主构造函数
        Widget(int value, const string& tag) : value_(value), tag_(tag) {
            cout << "主构造: value=" << value_ << " tag=" << tag_ << endl;
        }
        // 委托构造函数：把工作委托给主构造函数，避免重复初始化代码
        explicit Widget(int value) : Widget(value, "默认标签") {
            cout << "委托构造完成（附加逻辑写在这里，不会重复初始化代码）" << endl;
        }
    };

    Widget w1(10, "自定义");
    Widget w2(20);
    (void)w1;
    (void)w2;
    cout << "委托构造语法：构造函数(...) : 其他构造函数(参数) {}" << endl;
}

// ---------- 9.4.10 深拷贝与浅拷贝 ----------
static void case_9_4_10() {
    std::cout << "\n===== 9.4.10 深拷贝与浅拷贝 =====\n";
    using namespace std;
    // 浅拷贝：简单的赋值拷贝操作（多个对象共享同一块内存）
    class ShallowCopy {
    public:
        int* data;
        ShallowCopy(int value) {
            data = new int(value);
        }
        ~ShallowCopy() {
            delete data;
        }
    };
    // 深拷贝：在堆区重新申请空间，进行拷贝操作
    class DeepCopy {
    public:
        int* data;
        DeepCopy(int value) {
            data = new int(value);
        }
        // 深拷贝构造函数
        DeepCopy(const DeepCopy& other) {
            data = new int(*other.data);  // 分配新内存并复制数据
        }
        ~DeepCopy() {
            delete data;
        }
    };

    cout << "-- 浅拷贝问题 --" << endl;
    // 安全化改造说明：文档原代码 ShallowCopy obj2 = obj1; 后两个对象析构会
    // 对同一块内存 delete 两次（double-free 直接崩溃）。这里把 obj1 放到堆上
    // 并故意不释放它，避免崩溃；真实项目中浅拷贝就是崩溃的根源。
    ShallowCopy* obj1 = new ShallowCopy(10);   // 故意泄漏，规避 double-free（安全化改造）
    {
        ShallowCopy obj2 = *obj1;  // 默认拷贝构造函数（浅拷贝）
        *obj2.data = 20;           // 修改 obj2 的数据
        cout << *obj1->data << endl;  // 输出 20，obj1 的数据也被修改（数据不一致）
    }
    cout << "（obj2 析构时 delete 了共享内存；若 obj1 也析构，就会重复释放导致崩溃——这正是浅拷贝的坑）" << endl;
    cout << "-- 深拷贝 --" << endl;
    {
        DeepCopy obj1(10);
        DeepCopy obj2 = obj1;  // 调用深拷贝构造函数
        *obj2.data = 20;       // 修改 obj2 的数据
        cout << *obj1.data << endl;  // 输出 10，obj1 的数据不受影响
    }
    cout << "深拷贝为新对象分配独立内存，避免重复释放和数据不一致" << endl;
}

// ---------- 9.4.12 综合案例与思考（MyString）----------
static void case_9_4_12() {
    std::cout << "\n===== 9.4.12 综合案例与思考（MyString）=====\n";
    using namespace std;
    class MyString {
    private:
        char* data;
        int len;

    public:
        // 默认构造函数
        MyString() : data(nullptr), len(0) {
            cout << "默认构造" << endl;
        }

        // 有参构造函数
        MyString(const char* str) : len((int)strlen(str)) {
            cout << "有参构造: " << str << endl;
            data = new char[len + 1];
            strcpy(data, str);
        }

        // 拷贝构造函数（深拷贝）
        MyString(const MyString& other) : len(other.len) {
            cout << "拷贝构造(深拷贝)" << endl;
            data = new char[len + 1];  // 重新分配内存
            strcpy(data, other.data);
        }

        // 委托构造函数
        MyString(const char* str, int repeat) : MyString(str) {
            cout << "委托构造: 重复" << repeat << "次" << endl;
            // 简化：只存一份，记录重复次数
        }

        // 初始化列表 + 析构函数
        ~MyString() {
            cout << "析构: " << (data ? data : "null") << endl;
            delete[] data;
            data = nullptr;
        }

        void print() const {
            cout << (data ? data : "(empty)") << " [len=" << len << "]" << endl;
        }
    };

    // 值传递触发拷贝构造
    auto passByValue = [](MyString s) {
        cout << "  函数内: ";
        s.print();
    };

    cout << "=== 1. 构造函数分类 ===" << endl;
    MyString s1;                 // 默认构造
    MyString s2("Hello");        // 有参构造
    MyString s3(s2);             // 拷贝构造（深拷贝）
    MyString s4("World", 3);     // 委托构造

    cout << "\n=== 2. 深拷贝验证 ===" << endl;
    s2.print();
    s3.print();  // s3 是 s2 的独立副本

    cout << "\n=== 3. 拷贝构造触发场景 ===" << endl;
    passByValue(s2);  // 值传递触发拷贝构造

    cout << "\n=== 4. 对象生命周期 ===" << endl;
    {
        MyString temp("临时对象");
        temp.print();
    }  // temp 在此处析构
    cout << "temp 已销毁\n" << endl;

    cout << "=== 5. main结束，逆序析构 ===" << endl;
}

// ---------- 9.5.1 类对象作为类成员 ----------
static void case_9_5_1() {
    std::cout << "\n===== 9.5.1 类对象作为类成员 =====\n";
    using namespace std;
    class Phone {
    public:
        string phoneName;
        Phone(string name) {
            cout << "Phone构造" << endl;
            phoneName = name;
        }
        ~Phone() {
            cout << "Phone析构" << endl;
        }
    };

    class Person {
    public:
        string name;
        Phone phone;
        // 当类中成员是其他类对象时，我们称该成员为 对象成员
        // 构造的顺序是：先调用对象成员的构造，再调用本类构造
        // 析构顺序与构造相反
        Person(string userName, string phoneName) : name(userName), phone(phoneName) {
            cout << "Person构造" << endl;
        }
        ~Person() {
            cout << "Person析构" << endl;
        }
        void playGame() {
            cout << name << " 使用" << phone.phoneName << " 牌手机! " << endl;
        }
    };

    Person p("打工充", "苹果X");
    p.playGame();
    // 预期输出：Phone构造 → Person构造 → 打工充 使用苹果X 牌手机! → Person析构 → Phone析构
}

// ---------- 9.5.2 综合案例与思考（Car）----------
static void case_9_5_2() {
    std::cout << "\n===== 9.5.2 综合案例与思考（Car）=====\n";
    using namespace std;
    class Engine {
        string type;
        int horsepower;
    public:
        Engine(const string& t, int hp) : type(t), horsepower(hp) {
            cout << "Engine构造: " << type << endl;
        }
        ~Engine() { cout << "Engine析构: " << type << endl; }
        string getInfo() const {
            return type + " " + to_string(horsepower) + "马力";
        }
    };

    class Tire {
        string brand;
        int size;
    public:
        Tire(const string& b, int s) : brand(b), size(s) {
            cout << "Tire构造: " << brand << endl;
        }
        ~Tire() { cout << "Tire析构: " << brand << endl; }
        string getInfo() const {
            return brand + " R" + to_string(size);
        }
    };

    class Car {
        string name;
        Engine engine;  // 对象成员1
        Tire tire;      // 对象成员2
    public:
        // 通过初始化列表构造对象成员
        Car(const string& n, const string& engineType, int hp,
            const string& tireBrand, int tireSize)
            : name(n), engine(engineType, hp), tire(tireBrand, tireSize) {
            cout << "Car构造: " << name << endl;
        }
        ~Car() { cout << "Car析构: " << name << endl; }
        void show() const {
            cout << name << " | 发动机: " << engine.getInfo()
                 << " | 轮胎: " << tire.getInfo() << endl;
        }
    };

    cout << "=== 创建汽车 ===" << endl;
    Car car("特斯拉Model3", "电动机", 283, "米其林", 18);
    car.show();
    cout << "\n=== 程序结束 ===" << endl;
    cout << "对象成员构造顺序由声明顺序决定（先成员后自身），析构顺序与构造相反" << endl;
}

// ---------- 9.6.1 变量和函数存储 ----------
static void case_9_6_1() {
    std::cout << "\n===== 9.6.1 变量和函数存储 =====\n";
    using namespace std;
    class Person {
    public:
        // 非静态成员变量占对象空间
        int a;
        // 静态成员变量不占对象空间
        // static int b;  // （局部类不能有静态数据成员，此处仅以注释示意）
    public:
        Person() {
            a = 0;
        }
        // 函数也不占对象空间，所有函数共享一个函数实例
        void func() {
            cout << "a:" << this->a << endl;
        }
        // 静态成员函数也不占对象空间
        static void sfunc() {
            cout << "静态成员函数也不占对象空间" << endl;
        }
    };

    cout << sizeof(Person) << endl;    // 4：只有非静态成员变量 a 占对象空间
    Person p;
    cout << sizeof(p) << endl;         // 4
    Person* p2 = new Person();
    cout << sizeof(&p2) << endl;       // 8（指针本身的大小，64位系统）
    cout << sizeof(int) << endl;       // 4
    p.func();
    Person::sfunc();
    delete p2;  // 文档未释放，这里补 delete 防止内存泄漏（改编点）
    cout << "结论：只有非静态成员变量才属于类的对象上" << endl;
}

// ---------- 9.6.2 this指针概念 ----------
static void case_9_6_2() {
    std::cout << "\n===== 9.6.2 this指针概念 =====\n";
    using namespace std;
    class Person {
    public:
        int age;
        Person(int age) {
            // 当形参和成员变量同名时，可用this指针来区分
            this->age = age;
        }
        Person& addPerson(Person person) {
            this->age += person.age;
            // 返回对象本身
            return *this;
        }
    };

    Person p1(10);
    cout << "p1.age = " << p1.age << endl;  // p1.age = 10
    Person p2(20);
    p2.addPerson(p1).addPerson(p1);         // 链式调用：返回 *this
    cout << "p2.age = " << p2.age << endl;  // p2.age = 40
}

// ---------- 9.6.3 空指针访问成员函数 ----------
// 注：this == nullptr 的判空写法在良定义 C++ 中恒为假，clang 会告警；
// 文档此处是在演示「运行期判空防护」，故局部屏蔽该告警。
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-undefined-compare"
static void case_9_6_3() {
    std::cout << "\n===== 9.6.3 空指针访问成员函数 =====\n";
    using namespace std;
    // 空指针访问成员函数
    class Person {
    public:
        int age;
        void showClassName() {
            cout << "我是Person类!" << endl;
        }
        void showPerson() {
            cout << this->age << endl;  // 用到了 this 指针
        }
        // 安全化改造：加判空的健壮版本
        void safeShow() {
            if (this == nullptr) {
                cout << "空指针，无法访问成员" << endl;
                return;
            }
            showPerson();
        }
    };

    Person* p = nullptr;
    cout << "已创建空指针 p = nullptr" << endl;
    // 安全化改造说明（文档原代码）：
    // p->showClassName();  // 空指针调用未用到 this 的成员函数——多数平台能跑，但这是未定义行为
    // p->showPerson();     // 成员函数用到了 this->age，必然崩溃
    // 为避免崩溃，这两行被注释掉；真实项目中必须先判空再调用：
    cout << "p->showClassName()：未用到 this，多数平台碰巧能跑，但属于未定义行为" << endl;
    cout << "p->showPerson()：用到 this->age，直接崩溃" << endl;
    cout << "正确做法：调用前判断 if (p != nullptr)（文档 9.6.5 的 safeShow 就是这种写法）" << endl;
    (void)p;
}
#pragma clang diagnostic pop

// ---------- 9.6.4 const修饰成员函数 ----------
static void case_9_6_4() {
    std::cout << "\n===== 9.6.4 const修饰成员函数 =====\n";
    using namespace std;
    // const修饰成员函数
    class Person {
    public:
        int a;
        mutable int b;  // 可修改 可变的
        Person() {
            a = 0;
            b = 0;
        }
        // 文档原文写作 void const showPerson()（非常规写法，语义上是普通成员函数）：
        // 它没有 const 限定 this，因此可以修改成员
        void showPerson() {
            this->a = 100;  // this指针指向的对象的数据是可以修改的
            this->b = 100;
        }
        // 常函数：const 修饰成员函数，表示指针指向的内存空间的数据不能修改（mutable 除外）
        void myFunc() const {
            // a = 10000;        // 常函数内不能修改普通成员（编译错误，故注释掉）
            // this->a = 10000;  // 同上
        }
    };

    // const修饰对象  常对象
    const Person person;  // 常量对象
    // person.a = 100;  // 常对象不能修改成员变量的值,但是可以访问（编译错误，故注释掉）
    cout << "person.a = " << person.a << endl;
    person.b = 200;  // 但是常对象可以修改mutable修饰成员变量
    cout << "person.b = " << person.b << endl;
    person.myFunc();  // 常对象可以调用常函数
    cout << "常函数内不可修改成员属性（mutable 除外）；常对象只能调用常函数" << endl;
    Person p2;
    p2.showPerson();
    cout << "p2.showPerson() 后 a=" << p2.a << " b=" << p2.b << endl;
}

// ---------- 9.6.5 综合案例与思考（Builder）----------
// 同 9.6.3：safeShow 中的 this == nullptr 判空会触发告警，局部屏蔽
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-undefined-compare"
static void case_9_6_5() {
    std::cout << "\n===== 9.6.5 综合案例与思考（Builder）=====\n";
    using namespace std;
    class Builder {
        string name;
        int floors;
        bool hasGarage;
        mutable int queryCount;  // mutable: 常函数中也可修改

    public:
        Builder(const string& n) : name(n), floors(1), hasGarage(false), queryCount(0) {}

        // 链式调用：返回 *this 引用
        Builder& setFloors(int f) {
            this->floors = f;  // this 区分成员和参数
            return *this;
        }

        Builder& addGarage() {
            hasGarage = true;
            return *this;
        }

        // 常函数：不修改对象（mutable 除外）
        string describe() const {
            queryCount++;  // mutable 允许在 const 函数中修改
            return name + " " + to_string(floors) + "层"
                   + (hasGarage ? " 带车库" : "");
        }

        int getQueryCount() const { return queryCount; }

        // 验证空指针安全
        void safeShow() {
            if (this == nullptr) {
                cout << "空指针，无法访问" << endl;
                return;
            }
            cout << describe() << endl;
        }
    };

    // 链式调用演示（返回 *this）
    Builder house("豪华别墅");
    house.setFloors(3).addGarage();
    cout << house.describe() << endl;

    // const 对象只能调用常函数
    const Builder apartment("公寓");
    cout << apartment.describe() << endl;
    // apartment.setFloors(10);  // 编译错误！const对象不能调用非const函数（故注释掉）
    cout << "（apartment.setFloors(10) 会编译报错：const 对象只能调用常函数）" << endl;

    // mutable 演示
    cout << "查询次数: " << apartment.getQueryCount() << endl;
    apartment.describe();  // 再次查询
    cout << "查询次数: " << apartment.getQueryCount() << endl;

    // 验证对象内存模型
    cout << "\nsizeof(Builder) = " << sizeof(Builder) << endl;
    cout << "只有非静态成员变量占对象空间" << endl;
}
#pragma clang diagnostic pop

// ---------- 9.7.2 全局函数做友元 ----------
static void case_9_7_2() {
    std::cout << "\n===== 9.7.2 全局函数做友元 =====\n";
    using namespace std;
    using ch09_case_972::Building;
    using ch09_case_972::goodGay;

    Building b;
    goodGay(&b);  // 友元全局函数可以访问私有成员 bedRoom
    cout << "友元的目的：让一个函数或者类，可以访问另一个类中私有成员（关键字 friend）" << endl;
}

// ---------- 9.7.3 类做友元 ----------
static void case_9_7_3() {
    std::cout << "\n===== 9.7.3 类做友元 =====\n";
    using namespace std;
    // 文档中构造/visit 定义在类外；为保持案例自包含，这里改为类内 inline 定义（行为一致，改编点）
    // 注：先前置声明局部类 goodGay，friend class goodGay 才能指向这个局部类而不是全局的
    class goodGay;
    class Building {
        // 告诉编译器 goodGay类是Building类的好朋友，可以访问到Building类中私有内容
        friend class goodGay;
    public:
        Building() {
            this->sittingRoom = "客厅";
            this->bedRoom = "卧室";
        }
        string sittingRoom;  // 客厅
    private:
        string bedRoom;      // 卧室
    };

    class goodGay {
    public:
        goodGay() : building(new Building) {}
        ~goodGay() { delete building; }  // 文档未释放，这里补析构防止内存泄漏（改编点）
        void visit() {
            cout << "好基友正在访问" << building->sittingRoom << endl;
            cout << "好基友正在访问" << building->bedRoom << endl;  // 友元类可访问私有成员
        }
    private:
        Building* building;
    };

    goodGay gg;
    gg.visit();
}

// ---------- 9.7.4 成员函数做友元 ----------
static void case_9_7_4() {
    std::cout << "\n===== 9.7.4 成员函数做友元 =====\n";
    using namespace std;
    using ch09_case_974::Building;
    using ch09_case_974::goodGay;

    goodGay gg;
    gg.visit();    // visit 是友元成员函数，可以访问 Building 的私有成员
    gg.visit2();   // visit2 不是友元，只能访问公有成员
    cout << "成员函数做友元：只有被声明为友元的那个成员函数能访问私有内容" << endl;
}

// ---------- 9.7.5 综合案例与思考（友元三种实现）----------
static void case_9_7_5() {
    std::cout << "\n===== 9.7.5 综合案例与思考（友元三种实现）=====\n";
    using namespace std;
    using ch09_case_975::auditAccount;
    using ch09_case_975::BankAccount;
    using ch09_case_975::BankAuditor;
    using ch09_case_975::TaxOffice;

    BankAccount acc("张三", 150000);
    acc.show();

    // 全局函数友元
    auditAccount(acc);

    // 类友元
    BankAuditor auditor;
    auditor.inspect(acc);

    // 成员函数友元
    TaxOffice tax;
    tax.checkBalance(acc);

    cout << "\n友元破坏了封装性，应谨慎使用！" << endl;
}

// ---------- 9.9.1 指针VS对象 ----------
static void case_9_9_1() {
    std::cout << "\n===== 9.9.1 指针VS对象 =====\n";
    // 文档使用 std:: 全限定风格，这里保持一致
    // 定义地址簿类
    class AddressBooks {
    public:
        // 构造函数
        AddressBooks() : size(0) {
            std::cout << "AddressBooks 对象已创建" << std::endl;
        }
        // 添加联系人
        void addContact(const std::string& name) {
            contacts.push_back(name);
            size = contacts.size();  // 更新大小
            std::cout << "添加联系人: " << name << std::endl;
        }
        // 显示所有联系人
        void displayContacts() const {
            std::cout << "\n联系人列表 (" << size << " 人):" << std::endl;
            for (const auto& contact : contacts) {
                std::cout << "- " << contact << std::endl;
            }
        }
        // 公有成员变量（通常不推荐，仅用于演示）
        int size;
    private:
        std::vector<std::string> contacts;
    };

    // 1. 创建对象
    AddressBooks books;

    // 2. 创建指针并指向对象
    AddressBooks* abs;
    abs = &books;

    std::cout << "\n=== 通过对象访问成员 ===" << std::endl;
    // 3. 通过对象访问成员变量
    books.size = 0;  // 直接访问成员变量
    std::cout << "初始大小: " << books.size << std::endl;
    // 4. 通过对象调用成员方法
    books.addContact("张三");
    books.addContact("李四");

    std::cout << "\n=== 通过指针访问成员 ===" << std::endl;
    // 5. 通过指针访问成员变量
    abs->size = 2;  // 使用箭头运算符访问成员变量
    std::cout << "设置后的大小: " << abs->size << std::endl;
    // 6. 通过指针调用成员方法
    abs->addContact("王五");
    abs->addContact("赵六");

    // 7. 显示最终结果
    std::cout << "\n=== 最终结果 ===" << std::endl;
    books.displayContacts();
    std::cout << "对比：对象用 . 静态绑定更安全；指针用 -> 支持多态但需要检查空指针" << std::endl;
}

// ---------- 9.9.2 创建对象方式 ----------
static void case_9_9_2() {
    std::cout << "\n===== 9.9.2 创建对象方式 =====\n";
    using namespace std;
    class Account {
    public:
        string accNumber;
        string accName;
        double balance;
        Account(const string& num, const string& name, double bal)
            : accNumber(num), accName(name), balance(bal) {}
        void show() const {
            cout << "账户 " << accNumber << " " << accName << " 余额 " << balance << endl;
        }
    };

    // 方法1：栈上创建临时对象
    // 1.1 直接初始化（文档 createAccount 当前使用的方式）。优点：语法简洁，自动管理内存；缺点：会发生复制
    cout << "-- 1.1 直接初始化 --" << endl;
    Account newAccount("2024001", "打工充", 100.0);
    newAccount.show();

    // 1.2 拷贝初始化。可能触发额外的复制构造函数调用
    cout << "-- 1.2 拷贝初始化 --" << endl;
    Account newAccount2 = Account("2024002", "打工充2", 200.0);
    newAccount2.show();

    // 1.3 列表初始化（C++11）。现代C++推荐方式，更安全
    cout << "-- 1.3 列表初始化 --" << endl;
    Account newAccount3{"2024003", "打工充3", 300.0};
    newAccount3.show();

    // 方法2：直接在容器中构建（推荐）
    // 优势：零复制、性能更好、减少内存分配次数
    cout << "-- 2. emplace_back 直接在容器中构造 --" << endl;
    vector<Account> accounts;
    accounts.emplace_back("2024004", "打工充4", 400.0);
    accounts.back().show();

    // 方法3：动态内存分配
    // 3.1 传统 new 方式。需要手动管理内存，容易内存泄漏
    cout << "-- 3.1 new + delete --" << endl;
    Account* newAccount4 = new Account("2024005", "打工充5", 500.0);
    accounts.push_back(*newAccount4);  // 解引用后复制
    delete newAccount4;                // 手动释放内存
    accounts.back().show();

    // 3.2 智能指针方式（如果 accounts 是 vector<unique_ptr<Account>>）
    cout << "-- 3.2 unique_ptr --" << endl;
    vector<unique_ptr<Account>> ptrAccounts;
    auto newAccount5 = make_unique<Account>("2024006", "打工充6", 600.0);
    ptrAccounts.push_back(std::move(newAccount5));
    ptrAccounts.back()->show();
    cout << "五种创建方式演示完毕，各自适用场景见文档" << endl;
}

// ---------- 9.10.1 对象内存布局 ----------
static void case_9_10_1() {
    std::cout << "\n===== 9.10.1 对象内存布局 =====\n";
    using namespace std;
    // C++对象在内存中只存储非静态成员变量，成员函数存储在代码段，所有对象共享同一份函数代码
    class A {
    public:
        char c;   // 1字节
        int i;    // 4字节
        short s;  // 2字节
    };
    // sizeof(A) 不是 1+4+2=7，而是 12（4字节对齐 + 尾部填充）
    // 内存布局：c(1)+padding(3) | i(4) | s(2)+padding(2) = 12

    class B {  // 优化技巧——按大小排列成员
    public:
        int i;    // 4字节
        short s;  // 2字节
        char c;   // 1字节
    };
    // sizeof(B) = 8（减少了4字节！）

    class Empty {};
    // sizeof(Empty) = 1（不是0！）：C++标准要求每个对象必须有唯一的地址

    class WithVirtual {
    public:
        int x;
        virtual void foo() {}
    };
    // sizeof(WithVirtual) = 16（64位系统）：8字节vptr + 4字节x + 4字节padding

    cout << "sizeof(A) = " << sizeof(A) << "（成员顺序 char/int/short，对齐+填充）" << endl;
    cout << "sizeof(B) = " << sizeof(B) << "（成员顺序 int/short/char，减少填充）" << endl;
    cout << "sizeof(Empty) = " << sizeof(Empty) << "（空类也要有唯一地址）" << endl;
    cout << "sizeof(WithVirtual) = " << sizeof(WithVirtual) << "（vptr 8 + int 4 + padding 4）" << endl;
    cout << "对齐原因：CPU 按字长读取内存，对齐可避免跨边界两次访问" << endl;
}

// ---------- 9.10.2 构造函数与析构函数的调用机制 ----------
static void case_9_10_2() {
    std::cout << "\n===== 9.10.2 构造函数与析构函数的调用机制 =====\n";
    using namespace std;
    class Foo {
    public:
        int x;
        Foo(int v) : x(v) {}
    };
    class Bar {  // 方式1：初始化列表（推荐）—— 直接构造，只执行一步
    public:
        string name;
        Bar(const string& n) : name(n) {}
    };
    class Bar2 {  // 方式2：函数体赋值 —— 先默认构造空字符串，再赋值（两步）
    public:
        string name;
        Bar2(const string& n) { name = n; }
    };

    Foo f(42);
    cout << "栈上构造 Foo f(42)：底层等价于 Foo::Foo(&f, 42)，this 指针作为隐含第一参数" << endl;
    cout << "f.x = " << f.x << endl;

    Foo* p = new Foo(42);
    // new 实际是两步操作：先 operator new 分配内存（底层 malloc），再调用构造函数初始化
    // delete 则是先调用析构函数，再 operator delete 释放内存（底层 free）
    cout << "new Foo(42)：第1步 operator new 分配内存，第2步调用构造函数；p->x = " << p->x << endl;
    delete p;

    Bar b("初始化列表");
    Bar2 b2("函数体赋值");
    cout << "Bar.name  = " << b.name << "（一步：直接拷贝构造）" << endl;
    cout << "Bar2.name = " << b2.name << "（两步：默认构造 + 赋值，复杂类型效率更低）" << endl;
}

// ---------- 9.10.3 this指针的底层实现 ----------
static void case_9_10_3() {
    std::cout << "\n===== 9.10.3 this指针的底层实现 =====\n";
    using namespace std;
    class Counter {
    public:
        int count;
        void increment() { count++; }
    };

    Counter c;
    c.count = 0;
    c.increment();
    c.increment();
    cout << "c.count = " << c.count << endl;
    cout << "编译器将成员函数转换为：void Counter_increment(Counter* const this) { this->count++; }" << endl;
    cout << "c.increment() 等价于 Counter_increment(&c)；x86-64 ABI 中 this 通过 rdi 寄存器传递" << endl;
    cout << "static 成员函数不能访问非静态成员：因为它没有 this 参数，就是普通全局函数" << endl;
}

// ---------- 9.10.4 访问控制的编译期本质 ----------
static void case_9_10_4() {
    std::cout << "\n===== 9.10.4 访问控制的编译期本质 =====\n";
    using namespace std;
    class Secret {
    private:
        int hidden = 42;
        // 仅供编译器知晓该字段被引用（类内可见，外部依然无法访问）
        int hiddenInClass() const { return hidden; }
    public:
        int visible = 100;
    };

    Secret s;
    cout << "运行时内存中 hidden 和 visible 紧挨着存放，没有任何屏障" << endl;
    // 文档原代码：int* p = reinterpret_cast<int*>(&s); cout << *p;
    // 安全化改造：reinterpret_cast 解引用属于未定义行为，这里改用 memcpy（对可平凡复制的
    // 标准布局类型是良定义的），效果相同——绕过编译期访问控制读到 private 成员
    int first = 0;
    memcpy(&first, &s, sizeof(int));
    cout << "绕过编译器读到 hidden = " << first << "（直接读到了 private 成员！）" << endl;
    cout << "访问控制是编译期检查、程序员之间的约定，防误用不防攻击；友元同样零运行时开销" << endl;
}

// ---------- 9.10.5 std::move 到底做了什么 ----------
static void case_9_10_5() {
    std::cout << "\n===== 9.10.5 std::move 到底做了什么 =====\n";
    using namespace std;
    string a = "hello world this is a long string";

    string b = a;              // 拷贝：a 内容原样保留，两份内存
    string c = std::move(a);   // 转移：a 变成空壳，资源转给 c

    cout << "a: [" << a << "]\n";  // 空
    cout << "b: [" << b << "]\n";  // hello...
    cout << "c: [" << c << "]\n";  // hello...

    // 为什么函数里按值传参要加 std::move：fn 已是拷贝，gate_ = std::move(fn) 直接转移内部资源，
    // 避免再次深拷贝（std::function 内部可能持有大量捕获变量）
    using Gate = std::function<void()>;
    class Caller {
    public:
        Gate gate_;
        void SetGate(Gate fn) {
            gate_ = std::move(fn);  // 转移而不是再拷贝一次
        }
        void Run() const { if (gate_) gate_(); }
    };
    Caller caller;
    string name = "资源持有者";
    caller.SetGate([name]() { cout << "回调执行，捕获了: " << name << endl; });
    caller.Run();
    cout << "一句话：std::move 是\"权限转换申请\"，真正移动资源的是移动构造函数（或移动赋值运算符）" << endl;
}

// ---------- 9.11 训练题1：资源管理类（Rule of Three）----------
static void case_9_11_1() {
    std::cout << "\n===== 9.11.1 训练题1：资源管理类（Rule of Three）=====\n";
    using namespace std;
    class IntBuffer {
        int* data_;
        int size_;

    public:
        // 构造函数
        explicit IntBuffer(int size) : size_(size) {
            data_ = new int[size_]();  // 零初始化
            cout << "构造: 分配" << size_ << "个int" << endl;
        }

        // 析构函数
        ~IntBuffer() {
            cout << "析构: 释放" << size_ << "个int" << endl;
            delete[] data_;
        }

        // 拷贝构造函数（深拷贝）
        IntBuffer(const IntBuffer& other) : size_(other.size_) {
            cout << "拷贝构造(深拷贝)" << endl;
            data_ = new int[size_];
            memcpy(data_, other.data_, (size_t)size_ * sizeof(int));
        }

        // 拷贝赋值运算符（copy-and-swap惯用法）
        IntBuffer& operator=(IntBuffer other) {  // 注意：按值传递
            cout << "拷贝赋值(copy-and-swap)" << endl;
            std::swap(data_, other.data_);
            std::swap(size_, other.size_);
            return *this;
        }  // other析构，释放旧数据

        int& operator[](int i) { return data_[i]; }
        const int& operator[](int i) const { return data_[i]; }
        int getSize() const { return size_; }

        void print() const {
            cout << "[";
            for (int i = 0; i < size_; ++i) {
                if (i > 0) cout << ", ";
                cout << data_[i];
            }
            cout << "]" << endl;
        }
    };

    IntBuffer a(5);
    for (int i = 0; i < 5; ++i) a[i] = (i + 1) * 10;
    a.print();  // [10, 20, 30, 40, 50]

    // 深拷贝测试
    IntBuffer b = a;  // 拷贝构造
    b[0] = 999;
    cout << "a: "; a.print();  // [10, 20, 30, 40, 50]（不受影响）
    cout << "b: "; b.print();  // [999, 20, 30, 40, 50]

    // 赋值测试
    IntBuffer c(3);
    c = a;  // 拷贝赋值
    cout << "c: "; c.print();  // [10, 20, 30, 40, 50]
    cout << "练习重点：三法则、深拷贝避免double-free、copy-and-swap实现异常安全赋值" << endl;
}

// ---------- 9.11 训练题2：对象生命周期跟踪器 ----------
static void case_9_11_2() {
    std::cout << "\n===== 9.11.2 训练题2：对象生命周期跟踪器 =====\n";
    using namespace std;
    using ch09_case_9112::Tracker;

    cout << "=== 1. 直接构造 ===" << endl;
    Tracker a("Alpha");

    cout << "\n=== 2. 拷贝构造 ===" << endl;
    Tracker b = a;

    cout << "\n=== 3. 移动构造 ===" << endl;
    Tracker c = std::move(a);

    cout << "\n=== 4. 函数返回值(NRVO) ===" << endl;
    Tracker d = ch09_case_9112::createTracker("Delta");

    cout << "\n=== 5. 值传递参数 ===" << endl;
    ch09_case_9112::passByValue(b);

    cout << "\n=== 6. vector扩容 ===" << endl;
    vector<Tracker> vec;
    vec.reserve(1);  // 只预留1个
    vec.emplace_back("Vec1");
    cout << "-- push第2个(触发扩容) --" << endl;
    vec.emplace_back("Vec2");  // 扩容时移动/拷贝已有元素

    cout << "\n=== 7. 全部析构 ===" << endl;
    cout << "练习重点：构造/拷贝/移动/析构的触发时机、NRVO、值传递拷贝开销、vector扩容迁移" << endl;
}

// ---------- 9.11 训练题3：构建器模式（Builder Pattern）----------
static void case_9_11_3() {
    std::cout << "\n===== 9.11.3 训练题3：构建器模式 =====\n";
    using namespace std;
    // 注：先前置声明局部类 PizzaBuilder，friend class PizzaBuilder 才能指向这个局部类
    class PizzaBuilder;
    class Pizza {
        string dough_;
        string sauce_;
        string topping_;
        int size_;

        // 私有构造，只能通过Builder创建
        Pizza() : size_(9) {}
        friend class PizzaBuilder;

    public:
        void show() const {
            cout << size_ << "寸披萨: "
                 << dough_ << " + " << sauce_ << " + " << topping_ << endl;
        }
    };

    class PizzaBuilder {
        Pizza pizza_;

    public:
        PizzaBuilder& setDough(const string& d) {
            pizza_.dough_ = d;
            return *this;  // 返回 *this 实现链式调用
        }
        PizzaBuilder& setSauce(const string& s) {
            pizza_.sauce_ = s;
            return *this;
        }
        PizzaBuilder& setTopping(const string& t) {
            pizza_.topping_ = t;
            return *this;
        }
        PizzaBuilder& setSize(int s) {
            if (s >= 6 && s <= 18) pizza_.size_ = s;
            return *this;
        }
        Pizza build() {
            // 校验必填项
            if (pizza_.dough_.empty()) pizza_.dough_ = "经典饼底";
            if (pizza_.sauce_.empty()) pizza_.sauce_ = "番茄酱";
            if (pizza_.topping_.empty()) pizza_.topping_ = "芝士";
            return pizza_;
        }
    };

    // 链式调用构建
    Pizza p1 = PizzaBuilder()
                   .setDough("薄饼底")
                   .setSauce("奶油酱")
                   .setTopping("培根+蘑菇")
                   .setSize(12)
                   .build();
    p1.show();

    // 使用默认值
    Pizza p2 = PizzaBuilder().setSize(9).build();
    p2.show();
    cout << "练习重点：this指针返回*this链式调用、友元类访问私有构造函数、构建器模式" << endl;
}

// =====================================================================
// main：菜单骨架
// =====================================================================
struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"9.1.2", "struct和class区别", case_9_1_2},
    {"9.1.3", "综合案例与思考（Point/Circle）", case_9_1_3},
    {"9.2.1", "类的定义", case_9_2_1},
    {"9.2.2", "创建对象", case_9_2_2},
    {"9.2.3", "访问类成员", case_9_2_3},
    {"9.2.4", "对象指针", case_9_2_4},
    {"9.2.5", "案例实践（圆周长/学生类）", case_9_2_5},
    {"9.2.6", "综合案例与思考（银行账户）", case_9_2_6},
    {"9.3.1", "成员变量（普通vs静态）", case_9_3_1},
    {"9.3.2", "成员函数（普通vs静态）", case_9_3_2},
    {"9.3.3", "访问权限", case_9_3_3},
    {"9.3.4", "成员设置私有", case_9_3_4},
    {"9.3.5", "explicit", case_9_3_5},
    {"9.3.6", "static constexpr", case_9_3_6},
    {"9.3.7", "综合案例与思考（Employee）", case_9_3_7},
    {"9.4.1", "构造和析构函数", case_9_4_1},
    {"9.4.2", "构造函数分类", case_9_4_2},
    {"9.4.3", "拷贝构造函数", case_9_4_3},
    {"9.4.4", "构造调用规则", case_9_4_4},
    {"9.4.5", "初始化列表", case_9_4_5},
    {"9.4.7", "委托构造函数", case_9_4_7},
    {"9.4.10", "深拷贝与浅拷贝", case_9_4_10},
    {"9.4.12", "综合案例与思考（MyString）", case_9_4_12},
    {"9.5.1", "类对象作为类成员", case_9_5_1},
    {"9.5.2", "综合案例与思考（Car）", case_9_5_2},
    {"9.6.1", "变量和函数存储", case_9_6_1},
    {"9.6.2", "this指针概念", case_9_6_2},
    {"9.6.3", "空指针访问成员函数", case_9_6_3},
    {"9.6.4", "const修饰成员函数", case_9_6_4},
    {"9.6.5", "综合案例与思考（Builder）", case_9_6_5},
    {"9.7.2", "全局函数做友元", case_9_7_2},
    {"9.7.3", "类做友元", case_9_7_3},
    {"9.7.4", "成员函数做友元", case_9_7_4},
    {"9.7.5", "综合案例与思考（友元三种实现）", case_9_7_5},
    {"9.9.1", "综合案例练习：指针VS对象", case_9_9_1},
    {"9.9.2", "综合案例练习：创建对象方式", case_9_9_2},
    {"9.10.1", "底层原理：对象内存布局", case_9_10_1},
    {"9.10.2", "底层原理：构造/析构调用机制", case_9_10_2},
    {"9.10.3", "底层原理：this指针底层实现", case_9_10_3},
    {"9.10.4", "底层原理：访问控制的编译期本质", case_9_10_4},
    {"9.10.5", "底层原理：std::move到底做了什么", case_9_10_5},
    {"9.11.1", "训练题1：资源管理类（Rule of Three）", case_9_11_1},
    {"9.11.2", "训练题2：对象生命周期跟踪器", case_9_11_2},
    {"9.11.3", "训练题3：构建器模式", case_9_11_3},
};

// id 前缀匹配：输入 arg 等于 id，或是 id 的前缀（如输入 9.3 命中第一个 9.3.x）
static bool idMatch(const std::string& arg, const std::string& id) {
    return arg == id || (arg.size() < id.size() && id.compare(0, arg.size(), arg) == 0);
}

int main(int argc, char** argv) {
    const int n = static_cast<int>(sizeof(kCases) / sizeof(kCases[0]));

    // 1) 有命令行参数：前缀匹配命中即运行该案例
    if (argc > 1) {
        std::string arg = argv[1];
        for (int i = 0; i < n; ++i) {
            if (idMatch(arg, kCases[i].id)) {
                kCases[i].fn();
                return 0;
            }
        }
        std::cout << "未找到匹配 \"" << arg << "\" 的案例。可用案例：" << std::endl;
        for (int i = 0; i < n; ++i) {
            std::cout << "  " << kCases[i].id << "  " << kCases[i].title << std::endl;
        }
        return 1;
    }

    // 2) 无参数：交互菜单
    while (true) {
        std::cout << "\n========== 第 9 章 类和对象 · 案例菜单 ==========" << std::endl;
        for (int i = 0; i < n; ++i) {
            std::cout << "  " << kCases[i].id << "  " << kCases[i].title << std::endl;
        }
        std::cout << "输入小节编号（或序号 1-" << n << "）运行案例；a=全部运行；q=退出" << std::endl;
        std::cout << "> " << std::flush;

        std::string line;
        if (!std::getline(std::cin, line)) break;  // EOF 退出
        if (line == "q") break;
        if (line == "a") {
            for (int i = 0; i < n; ++i) {
                std::cout << "\n---------- 案例 " << kCases[i].id << " "
                          << kCases[i].title << " ----------" << std::endl;
                kCases[i].fn();
            }
            continue;
        }
        bool matched = false;
        // 按序号匹配
        if (!line.empty() && line.size() <= 9 &&
            line.find_first_not_of("0123456789") == std::string::npos) {
            int idx = std::stoi(line);
            if (idx >= 1 && idx <= n) {
                kCases[idx - 1].fn();
                matched = true;
            }
        }
        // 按 id（含前缀）匹配
        if (!matched) {
            for (int i = 0; i < n; ++i) {
                if (idMatch(line, kCases[i].id)) {
                    kCases[i].fn();
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            std::cout << "无效输入：" << line << "（返回菜单）" << std::endl;
        }
    }
    return 0;
}
