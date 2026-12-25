// ============================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/10.继承多态.md
// 章节标题: 第 10 章 C++ 继承多态
// 编译命令: clang++ -std=c++20 -Wall ch10_inheritance_polymorphism.cpp -o ch10
// 用法说明:
//   ./ch10          进交互菜单（输入编号运行单个案例，a=全部运行，q=退出）
//   ./ch10 10.3.3   直接跑指定案例（支持 id 前缀匹配，如 ./ch10 10.3 会跑第一个 10.3.x 案例）
// 说明:
//   1. 文档中每个代码案例对应一个 case_10_x_y() 函数，编号与文档小节编号一致。
//   2. 每个案例完全自包含，案例之间互不调用；确需类外定义（静态成员类外初始化、
//      纯虚析构类外实现等）的代码放在对应的具名命名空间中（内部链接，不污染全局）。
//   3. 文档中「故意写错」的教学示例已注释掉，并在运行时打印一句话说明打开后果。
//      所有真正执行的代码都是安全的：不会崩溃、不会等待输入。
// ============================================================

#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// ---------- 案例函数前置声明 ----------
static void case_10_1_2();
static void case_10_1_4();
static void case_10_1_5();
static void case_10_1_6();
static void case_10_1_7();
static void case_10_1_8();
static void case_10_2_2();
static void case_10_2_3();
static void case_10_2_4();
static void case_10_2_5();
static void case_10_2_6();
static void case_10_2_7();
static void case_10_2_9();
static void case_10_3_2();
static void case_10_3_3();
static void case_10_3_4();
static void case_10_3_5();
static void case_10_3_6();
static void case_10_4_2();
static void case_10_4_4();
static void case_10_4_5();
static void case_10_4_6();
static void case_10_4_7();
static void case_10_4_8();
static void case_10_4_9();
static void case_10_4_10();
static void case_10_4_11();
static void case_10_5_1();
static void case_10_5_2();
static void case_10_5_3();
static void case_10_6_1();
static void case_10_6_4();
static void case_10_7_1();
static void case_10_7_2();
static void case_10_7_3();

// =====================================================================
// 需要类外定义的案例代码（静态成员类外初始化 / 纯虚析构类外实现）。
// 放入具名命名空间保持内部链接，避免与其它编译单元冲突。
// =====================================================================

// 10.1.7 继承同名静态成员处理：Base/Son 含静态成员（类内声明、类外初始化）
namespace ch10_case_1017 {
class Base {
public:
    static void func() { std::cout << "Base - func()" << a << std::endl; }
    static void func(int) { std::cout << "Base - func(int)" << std::endl; }
    static int a;
};
int Base::a = 100;

class Son : public Base {
public:
    static void func() { std::cout << "Son - func()" << a << std::endl; }
    static int a;
};
int Son::a = 200;
}  // namespace ch10_case_1017

// 10.1.8 综合案例与思考：Base/Derived 含同名静态成员 count
namespace ch10_case_1018 {
class Base {
public:
    static int count;
    static void showCount() { std::cout << "Base::count = " << count << std::endl; }
};
int Base::count = 100;

class Derived : public Base {
public:
    static int count;  // 同名静态成员
    static void showCount() { std::cout << "Derived::count = " << count << std::endl; }
};
int Derived::count = 200;
}  // namespace ch10_case_1018

// 10.4.9 看个案例：纯虚析构函数必须在类外提供实现（否则链接错误），
//        局部类无法类外定义成员函数，故此部分放在命名空间中
namespace ch10_case_1049 {
// 写法2 / 写法3：virtual ~IPollStrategy(); 等价于 virtual ~IPollStrategy() = 0;
class IPollStrategy {
public:
    virtual ~IPollStrategy() = 0;  // 纯虚析构函数：使类成为抽象类，不能实例化
};

// 在类外提供纯虚析构函数的实现（必须！否则链接错误）
IPollStrategy::~IPollStrategy() {}

class Derived : public IPollStrategy {
public:
    ~Derived() override {
        // 必须实现析构函数
    }
};
}  // namespace ch10_case_1049

// =====================================================================
// 案例实现
// =====================================================================

// ---------- 10.1.2 继承语法 ----------
static void case_10_1_2() {
    std::cout << "\n===== 10.1.2 继承语法 =====\n";
    using namespace std;
    // 文档此节仅给出语法骨架（空类），能编译通过即说明继承语法正确
    class BaseClass {
        // 基类成员
    };
    class DerivedClass : public BaseClass {
        // 派生类成员
    };

    DerivedClass d;
    cout << "sizeof(BaseClass) = " << sizeof(BaseClass) << endl;
    cout << "sizeof(DerivedClass) = " << sizeof(DerivedClass) << endl;
    (void)d;
    cout << "语法：class 派生类名 : 访问修饰符(public/protected/private) 基类名 {};" << endl;
}

// ---------- 10.1.4 继承中对象模型 ----------
// 注：Base 的私有成员 c 按文档原样保留（「被隐藏但仍被继承」正是本节教学点），
// 没有任何代码使用它，clang 会报 unused-private-field，这里局部屏蔽。
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-private-field"
static void case_10_1_4() {
    std::cout << "\n===== 10.1.4 继承中对象模型 =====\n";
    using namespace std;
    class Base {
    public:
        int a;
    protected:
        int b;
    private:
        int c;  // 私有成员只是被隐藏了，但是还是会继承下去
    };
    // 公共继承
    class Son : public Base {
    public:
        int d;
    };

    cout << "sizeof int = " << sizeof(int) << endl;
    cout << "sizeof Son = " << sizeof(Son) << endl;
    cout << "结论：单继承中，派生类对象包含基类部分和派生类部分（父类的 private 成员也会被继承，只是不可访问）" << endl;
}
#pragma clang diagnostic pop

// ---------- 10.1.5 继承中构造和析构顺序 ----------
static void case_10_1_5() {
    std::cout << "\n===== 10.1.5 继承中构造和析构顺序 =====\n";
    using namespace std;
    class Base {
    public:
        Base() { cout << "Base构造!" << endl; }
        ~Base() { cout << "Base析构!" << endl; }
    };
    class Son : public Base {
    public:
        Son() { cout << "Son构造!" << endl; }
        ~Son() { cout << "Son析构!" << endl; }
    };

    Son s;  // 先父后子构造，析构相反
    (void)s;
    cout << "总结：先调用父类构造函数，再调用子类构造函数，析构顺序与构造相反" << endl;
}

// ---------- 10.1.6 继承同名成员处理方式 ----------
static void case_10_1_6() {
    std::cout << "\n===== 10.1.6 继承同名成员处理方式 =====\n";
    using namespace std;
    class Base {
    public:
        Base() { a = 100; }
        void func() { std::cout << "Base - func()调用" << a << std::endl; }
        void func(int a) { std::cout << "Base - func(int)调用" << a << std::endl; }
        int a;
    };
    class Son : public Base {
    public:
        Son() { a = 200; }
        // 子类同名函数会隐藏父类所有重载版本，加作用域可访问被隐藏者
        void func() { std::cout << "Son - func()调用" << a << std::endl; }
        int a;
    };

    Son s;
    cout << "Son下的a = " << s.a << endl;
    cout << "Base下的a = " << s.Base::a << endl;
    s.func();
    s.Base::func();
    s.Base::func(10);
    cout << "总结：子类对象直接访问到的是子类同名成员；加作用域 Base:: 可访问父类同名成员；"
            "子类同名函数会隐藏父类所有重载版本（名字隐藏而非重载）" << endl;
}

// ---------- 10.1.7 继承同名静态成员处理 ----------
static void case_10_1_7() {
    std::cout << "\n===== 10.1.7 继承同名静态成员处理 =====\n";
    using namespace std;
    using ch10_case_1017::Base;
    using ch10_case_1017::Son;

    Son s;
    // 属性：对象访问
    cout << "Son 下 a = " << s.a << endl;
    cout << "Base 下 a = " << s.Base::a << endl;
    // 属性：类名访问
    cout << "Son 下 a = " << Son::a << endl;
    cout << "Base 下 a = " << Son::Base::a << endl;

    // 函数：对象 / 类名访问
    s.func();
    s.Base::func();
    Son::func();
    Son::Base::func();
    Son::Base::func(100);  // 同名函数被隐藏，需加作用域
    cout << "静态成员与非静态成员出现同名时处理方式一致：访问子类直接访问，访问父类加作用域" << endl;
}

// ---------- 10.1.8 综合案例与思考 ----------
static void case_10_1_8() {
    std::cout << "\n===== 10.1.8 综合案例与思考 =====\n";
    using namespace std;
    using ch10_case_1018::Base;
    using ch10_case_1018::Derived;

    class Person {
    public:
        string name;
        int age;
        Person(const string& n, int a) : name(n), age(a) {
            cout << "Person构造: " << name << endl;
        }
        ~Person() { cout << "Person析构: " << name << endl; }

        void introduce() { cout << "我是" << name << ", " << age << "岁" << endl; }
        void introduce(const string& title) {
            cout << title << name << ", " << age << "岁" << endl;
        }
    protected:
        string idCard = "身份证号保护中";
    private:
        string password = "密码私有";
    };

    class Student : public Person {
    public:
        string school;
        int grade;

        Student(const string& n, int a, const string& s, int g)
            : Person(n, a), school(s), grade(g) {
            cout << "Student构造: " << name << endl;
        }
        ~Student() { cout << "Student析构: " << name << endl; }

        // 同名成员函数，隐藏了父类的 introduce
        void introduce() {
            cout << school << grade << "年级学生 " << name << endl;
            // 访问 protected 成员
            cout << "  [保护信息] " << idCard << endl;
            // cout << password << endl;  // 错误！private 不可访问（故注释掉）
        }

        void callParentIntroduce() {
            Person::introduce();          // 访问父类同名函数
            Person::introduce("同学: ");  // 访问父类重载版本
        }
    };

    cout << "=== 构造析构顺序 ===" << endl;
    Student stu("张三", 15, "清华附中", 9);

    cout << "\n=== 继承中对象模型 ===" << endl;
    cout << "sizeof(Person) = " << sizeof(Person) << endl;
    cout << "sizeof(Student) = " << sizeof(Student) << endl;

    cout << "\n=== 同名成员处理 ===" << endl;
    stu.introduce();            // 子类版本
    stu.callParentIntroduce();  // 通过作用域访问父类版本

    cout << "\n=== 同名静态成员 ===" << endl;
    Derived::showCount();        // Derived的
    Derived::Base::showCount();  // 通过作用域访问Base的

    cout << "\n=== 析构顺序（与构造相反）===" << endl;
}

// ---------- 10.2.2 多重继承语法 ----------
static void case_10_2_2() {
    std::cout << "\n===== 10.2.2 多重继承语法 =====\n";
    using namespace std;
    // 文档此节仅给出语法骨架，能编译通过即说明多重继承语法正确
    class BaseClass1 {};
    class BaseClass2 {};
    class DerivedClass : public BaseClass1, public BaseClass2 {
        // 派生类的成员
    };

    DerivedClass d;
    cout << "sizeof(DerivedClass) = " << sizeof(DerivedClass) << endl;
    (void)d;
    cout << "语法：class 派生类名 : 访问修饰符 基类1, 访问修饰符 基类2 ... {};" << endl;
    cout << "注意：多继承可能引发父类同名成员冲突，需要加作用域区分" << endl;
}

// ---------- 10.2.3 多重继承示例 ----------
static void case_10_2_3() {
    std::cout << "\n===== 10.2.3 多重继承示例 =====\n";
    // 基类1
    class Animal {
    public:
        void eat() {
            std::cout << "Animal is eating." << std::endl;
        }
    };
    // 基类2
    class Mammal {
    public:
        void breathe() {
            std::cout << "Mammal is breathing." << std::endl;
        }
    };
    // 派生类，继承自 Animal 和 Mammal
    class Dog : public Animal, public Mammal {
    public:
        void bark() {
            std::cout << "Dog is barking." << std::endl;
        }
    };

    Dog dog;
    dog.eat();      // 继承自 Animal
    dog.breathe();  // 继承自 Mammal
    dog.bark();     // 派生类自己的方法
    std::cout << "多重继承特点：组合多个类的功能；基类构造按继承顺序调用，析构相反" << std::endl;
}

// ---------- 10.2.4 多重继承二义性 ----------
static void case_10_2_4() {
    std::cout << "\n===== 10.2.4 多重继承二义性 =====\n";
    class Base1 {
    public:
        void display() {
            std::cout << "Base1 display()" << std::endl;
        }
        Base1() {
            std::cout << "Base1 constructor" << std::endl;
        }
    };
    class Base2 {
    public:
        void display() {
            std::cout << "Base2 display()" << std::endl;
        }
        Base2() {
            std::cout << "Base2 constructor" << std::endl;
        }
    };
    class DerivedYc : public Base1, public Base2 {
    public:
        // 注：文档注释说 d.display() 是「编译错误，二义性调用」；
        // 实际上由于派生类自己定义了 display()，它隐藏了两个基类的版本，可以直接调用。
        // 真正的二义性发生在派生类没有定义同名函数时（见 10.2.5 菱形继承的 st.age）。
        void display() {
            std::cout << "Derived display()" << std::endl;
        }
        DerivedYc() {
            std::cout << "Derived constructor" << std::endl;
        }
    };

    DerivedYc d;
    d.display();           // 派生类自己的 display()（文档标注为二义性，实际可调用）
    d.Base1::display();    // 使用作用域解析运算符调用 Base1 类中的 display() 函数
    d.Base2::display();    // 使用作用域解析运算符调用 Base2 类中的 display() 函数
    std::cout << "若派生类未定义 display()，直接调用 d.display() 会因二义性编译报错，"
                 "必须用 Base1:: / Base2:: 指明" << std::endl;
}

// ---------- 10.2.5 菱形继承 ----------
static void case_10_2_5() {
    std::cout << "\n===== 10.2.5 菱形继承 =====\n";
    using namespace std;
    class Animal {
    public:
        int age;
    };
    class Sheep : public Animal {};
    class Tuo : public Animal {};
    // 两个派生类继承同一个基类，又有某个类同时继承这两个派生类 → 菱形继承
    class SheepTuo : public Sheep, public Tuo {};

    SheepTuo st;
    st.Sheep::age = 100;
    st.Tuo::age = 200;

    cout << "st.Sheep::age = " << st.Sheep::age << endl;
    cout << "st.Tuo::age = " << st.Tuo::age << endl;
    // 安全化说明（文档原注释）：
    // cout << "st.age = " << st.age << endl;
    // Animal 的数据被继承了两份，编译器不知道选用哪一个，直接访问 st.age 是二义性编译错误
    cout << "（st.age 直接访问会编译报错：Sheep 和 Tuo 各有一份 age，产生二义性，故注释掉）" << endl;
    cout << "总结：菱形继承导致子类继承两份相同数据——资源浪费 + 调用二义性" << endl;
}

// ---------- 10.2.6 虚继承 ----------
static void case_10_2_6() {
    std::cout << "\n===== 10.2.6 虚继承 =====\n";
    using namespace std;
    class Animal {
    public:
        int age;
    };
    // 继承前加 virtual 关键字后，变为虚继承
    // 此时公共的父类 Animal 称为虚基类
    class Sheep : virtual public Animal {};
    class Tuo : virtual public Animal {};
    class SheepTuo : public Sheep, public Tuo {};

    SheepTuo st;
    st.Sheep::age = 100;
    st.Tuo::age = 200;  // 同一份内存，覆盖前面的 100

    cout << "st.Sheep::age = " << st.Sheep::age << endl;
    cout << "st.Tuo::age = " << st.Tuo::age << endl;
    cout << "st.age = " << st.age << endl;  // 只有一份 Animal，无二义性
    cout << "虚继承只保留一份共同基类实例，避免了多个拷贝和二义性" << endl;
}

// ---------- 10.2.7 注意事项（命名冲突）----------
static void case_10_2_7() {
    std::cout << "\n===== 10.2.7 注意事项（命名冲突）=====\n";
    class Base1 {
    public:
        void print() { std::cout << "Base1" << std::endl; }
    };
    class Base2 {
    public:
        void print() { std::cout << "Base2" << std::endl; }
    };
    class Derived : public Base1, public Base2 {
    public:
        void show() {
            Base1::print();  // 调用 Base1 的 print
            Base2::print();  // 调用 Base2 的 print
        }
    };

    Derived d;
    d.show();
    std::cout << "多个基类有同名成员时，派生类内部用 作用域::成员 指定访问哪一个" << std::endl;
    std::cout << "其它注意事项：多重继承增加设计复杂性，谨慎使用；优先考虑组合代替继承" << std::endl;
}

// ---------- 10.2.9 综合案例与思考（多功能设备）----------
static void case_10_2_9() {
    std::cout << "\n===== 10.2.9 综合案例与思考（多功能设备）=====\n";
    using namespace std;
    // 虚基类
    class Device {
    public:
        int id;
        Device(int i) : id(i) { cout << "Device构造 id=" << id << endl; }
        virtual ~Device() { cout << "Device析构" << endl; }
        void powerOn() { cout << "设备" << id << "开机" << endl; }
    };
    // 虚继承 —— 解决菱形继承
    class Printer : virtual public Device {
    public:
        Printer(int i) : Device(i) { cout << "Printer构造" << endl; }
        void print() { cout << "打印文档" << endl; }
    };
    class Scanner : virtual public Device {
    public:
        Scanner(int i) : Device(i) { cout << "Scanner构造" << endl; }
        void scan() { cout << "扫描文档" << endl; }
    };
    // 多重继承 + 虚继承
    class MultiFunctionDevice : public Printer, public Scanner {
    public:
        // 虚继承时，最终派生类负责初始化虚基类
        MultiFunctionDevice(int i) : Device(i), Printer(i), Scanner(i) {
            cout << "MultiFunctionDevice构造" << endl;
        }
        void copy() {
            scan();
            print();
            cout << "复印完成" << endl;
        }
    };

    cout << "=== 创建多功能设备 ===" << endl;
    MultiFunctionDevice mfd(1001);

    cout << "\n=== 使用功能 ===" << endl;
    mfd.powerOn();  // 只有一份 Device，无二义性
    mfd.print();
    mfd.scan();
    mfd.copy();

    cout << "\n=== 验证只有一份基类数据 ===" << endl;
    mfd.Printer::id = 100;
    cout << "通过Scanner访问id: " << mfd.Scanner::id << endl;  // 同一个id
    cout << "直接访问id: " << mfd.id << endl;

    cout << "\n=== 析构 ===" << endl;
}

// ---------- 10.3.2 多态语法 ----------
static void case_10_3_2() {
    std::cout << "\n===== 10.3.2 多态语法 =====\n";
    using namespace std;
    // 文档此节仅给出语法骨架，这里补一个最小可运行示例（改编点）
    class BaseClass {
    public:
        virtual void function() {
            // 基类实现
            cout << "BaseClass::function（基类实现）" << endl;
        }
    };
    class DerivedClass : public BaseClass {
    public:
        void function() override {
            // 派生类实现
            cout << "DerivedClass::function（派生类实现）" << endl;
        }
    };

    DerivedClass d;
    BaseClass* p = &d;
    p->function();  // 通过基类指针调用派生类的重写函数
    cout << "虚函数在基类中声明为 virtual，允许派生类重写（Override）" << endl;
}

// ---------- 10.3.3 多态案例 ----------
static void case_10_3_3() {
    std::cout << "\n===== 10.3.3 多态案例 =====\n";
    using namespace std;
    class Animal {
    public:
        void eat() {
            cout << "动物在吃东西" << endl;
        }
        // Speak函数就是虚函数
        // 函数前面加上virtual关键字，变成虚函数，那么编译器在编译的时候就不能确定函数调用了。
        virtual void speak() {
            cout << "动物在说话" << endl;
        }
    };
    class Cat : public Animal {
    public:
        void eat() {
            cout << "小猫吃鱼" << endl;
        }
        void speak() {
            cout << "小猫在说话" << endl;
        }
    };
    class Dog : public Animal {
    public:
        void eat() {
            cout << "小狗吃屎" << endl;
        }
        void speak() {
            cout << "小狗在说话" << endl;
        }
    };

    // 我们希望传入什么对象，那么就调用什么对象的函数
    // 如果函数地址在编译阶段就能确定，那么静态联编
    // 如果函数地址在运行阶段才能确定，就是动态联编
    // （文档中是普通函数 DoSpeak，案例内不能定义自由函数，改用 lambda 等价实现）
    auto DoSpeak = [](Animal& animal) {
        animal.eat();
        animal.speak();
    };

    Cat cat;
    DoSpeak(cat);

    Dog dog;
    DoSpeak(dog);
    cout << "多态满足条件：1.有继承关系；2.子类重写父类中的虚函数；"
            "使用条件：父类指针或引用指向子类对象" << endl;
}

// ---------- 10.3.4 多态的分类 ----------
static void case_10_3_4() {
    std::cout << "\n===== 10.3.4 多态的分类 =====\n";
    using namespace std;
    class Base {
    public:
        // 普通函数 - 静态绑定
        void normalFunc() {
            cout << "Base::normalFunc()" << endl;
        }
        // 虚函数 - 动态绑定
        virtual void virtualFunc() {
            cout << "Base::virtualFunc()" << endl;
        }
    };
    class Derived : public Base {
    public:
        void normalFunc() {
            cout << "Derived::normalFunc()" << endl;
        }
        void virtualFunc() override {
            cout << "Derived::virtualFunc()" << endl;
        }
    };

    // 对应文档 demonstrateBinding()
    cout << "=== 绑定机制演示 ===" << endl;
    Derived derived;
    Base* basePtr = &derived;

    // 静态绑定 - 编译时确定
    cout << "静态绑定结果: ";
    basePtr->normalFunc();  // 输出: Base::normalFunc()

    // 动态绑定 - 运行时确定
    cout << "动态绑定结果: ";
    basePtr->virtualFunc();  // 输出: Derived::virtualFunc()

    cout << "\n=== 对象直接调用 ===" << endl;
    derived.normalFunc();   // 输出: Derived::normalFunc()
    derived.virtualFunc();  // 输出: Derived::virtualFunc()
    cout << "静态多态：函数地址早绑定（重载/模板）；动态多态：晚绑定（虚函数+继承）" << endl;
}

// ---------- 10.3.5 多态和虚函数 ----------
// 注：文档的 Animal 没有虚析构，通过基类指针 delete 派生类对象属于未定义行为
//（10.Y 陷阱1）。本例派生类无资源、实际不会崩溃，为保持文档原样，局部屏蔽 clang 告警。
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdelete-non-abstract-non-virtual-dtor"
static void case_10_3_5() {
    std::cout << "\n===== 10.3.5 多态和虚函数 =====\n";
    class Animal {
    public:
        virtual void speak() {
            std::cout << "Animal speaks." << std::endl;
        }
        // 注：文档 Animal 没有虚析构函数。本例派生类没有需要释放的资源，
        // 通过基类指针 delete 实际不会崩溃，但这正是 10.Y 陷阱1（基类析构非 virtual），
        // 真实项目中多态基类必须提供虚析构。
    };
    class Dog : public Animal {
    public:
        void speak() override {
            std::cout << "Dog barks." << std::endl;
        }
    };
    class Cat : public Animal {
    public:
        void speak() override {
            std::cout << "Cat meows." << std::endl;
        }
    };

    Animal* animal1 = new Dog();
    Animal* animal2 = new Cat();

    animal1->speak();  // 输出: Dog barks.
    animal2->speak();  // 输出: Cat meows.

    delete animal1;
    delete animal2;
    std::cout << "虚函数：基类提供默认实现，派生类选择性地重写（override）" << std::endl;
}
#pragma clang diagnostic pop

// ---------- 10.3.6 综合案例与思考（图形系统）----------
static void case_10_3_6() {
    std::cout << "\n===== 10.3.6 综合案例与思考（图形系统）=====\n";
    using namespace std;
    // 基类：图形
    class Shape {
    public:
        virtual double area() const = 0;  // 纯虚函数
        virtual string name() const = 0;
        virtual void draw() const {
            cout << "绘制 " << name() << " 面积=" << area() << endl;
        }
        // 虚析构函数（多态基类必须）
        // 安全化改造说明：文档原析构是 cout << name() << " 析构" —— 在析构函数里调用
        // 纯虚函数 name()，此时对象已退化为 Shape，会触发 "pure virtual method called" 崩溃
        // （这正是 10.Y 陷阱2「析构里调用虚函数」）。这里改为打印固定文案，保证安全运行。
        virtual ~Shape() {
            cout << "Shape 析构（析构函数中不应调用虚函数/纯虚函数）" << endl;
        }
    };
    class Circle : public Shape {
        double radius;
    public:
        Circle(double r) : radius(r) {}
        double area() const override { return 3.14159 * radius * radius; }
        string name() const override { return "圆"; }
    };
    class Rectangle : public Shape {
        double w, h;
    public:
        Rectangle(double w, double h) : w(w), h(h) {}
        double area() const override { return w * h; }
        string name() const override { return "矩形"; }
    };
    class Triangle : public Shape {
        double base, height;
    public:
        Triangle(double b, double h) : base(b), height(h) {}
        double area() const override { return 0.5 * base * height; }
        string name() const override { return "三角形"; }
    };

    // 多态调用：统一接口，不同行为
    auto printShapeInfo = [](const Shape& shape) {
        shape.draw();  // 运行时决定调用哪个版本
    };

    // 使用基类指针管理不同派生类
    vector<unique_ptr<Shape>> shapes;
    shapes.push_back(make_unique<Circle>(5.0));
    shapes.push_back(make_unique<Rectangle>(4.0, 6.0));
    shapes.push_back(make_unique<Triangle>(3.0, 8.0));

    cout << "=== 多态遍历 ===" << endl;
    double totalArea = 0;
    for (const auto& shape : shapes) {
        printShapeInfo(*shape);
        totalArea += shape->area();
    }
    cout << "总面积: " << totalArea << endl;

    // 验证静态绑定 vs 动态绑定
    cout << "\n=== 绑定方式对比 ===" << endl;
    Circle c(10);
    Shape* ptr = &c;
    Shape& ref = c;
    ptr->draw();  // 动态绑定 -> Circle::draw()
    ref.draw();   // 动态绑定 -> Circle::draw()

    cout << "\n=== 虚析构演示 ===" << endl;
    Shape* p = new Circle(1);
    delete p;  // 虚析构确保正确调用 Circle 的析构函数

    cout << "\n=== shapes 容器销毁 ===" << endl;
}

// ---------- 10.4.2 抽象类定义 ----------
static void case_10_4_2() {
    std::cout << "\n===== 10.4.2 抽象类定义 =====\n";
    using namespace std;
    // 文档给出的是抽象类骨架，这里补一个派生类使案例可运行（改编点）
    class AbstractClass {
    public:
        // 纯虚函数
        virtual void pureVirtualFunction() = 0;

        // 普通成员函数
        void normalFunction() {
            std::cout << "This is a normal function." << std::endl;
        }
        virtual ~AbstractClass() = default;  // 多态基类需要虚析构（改编补充）
    };
    class ConcreteClass : public AbstractClass {
    public:
        void pureVirtualFunction() override {
            std::cout << "ConcreteClass 实现了纯虚函数" << std::endl;
        }
    };

    // AbstractClass obj;  // 错误：无法实例化抽象类（编译错误，故注释掉）
    cout << "（AbstractClass obj; 会编译报错：抽象类不能实例化，故注释掉）" << endl;
    ConcreteClass obj;
    obj.normalFunction();         // 抽象类可以包含普通成员函数
    obj.pureVirtualFunction();    // 派生类必须实现所有纯虚函数
}

// ---------- 10.4.4 纯虚函数 ----------
static void case_10_4_4() {
    std::cout << "\n===== 10.4.4 纯虚函数 =====\n";
    using namespace std;
    // 纯虚函数语法：virtual 返回类型 函数名(参数列表) = 0;
    class Shape {
    public:
        // 纯虚函数
        virtual void draw() = 0;
        virtual ~Shape() = default;  // 虚析构（改编补充，保证安全 delete）
    };
    class Circle : public Shape {
    public:
        void draw() override {
            std::cout << "Drawing a circle." << std::endl;
        }
    };

    // Shape s;  // 错误：含纯虚函数的类是抽象类，不能创建对象（故注释掉）
    cout << "（Shape s; 会编译报错：抽象类不能实例化，故注释掉）" << endl;
    Circle c;
    c.draw();
    cout << "虚函数是\"可以重写\"的函数（有默认实现），"
            "纯虚函数是\"必须重写\"的函数（无实现，定义接口规范）" << endl;
}

// ---------- 10.4.5 派生类实现抽象类 ----------
static void case_10_4_5() {
    std::cout << "\n===== 10.4.5 派生类实现抽象类 =====\n";
    using namespace std;
    class Shape {
    public:
        virtual void draw() = 0;
        virtual ~Shape() = default;  // 虚析构（改编补充）
    };
    // 派生类必须实现抽象类中的所有纯虚函数，否则派生类也会成为抽象类
    class Circle : public Shape {
    public:
        void draw() override {
            std::cout << "Drawing a circle." << std::endl;
        }
    };
    class Square : public Shape {
    public:
        void draw() override {
            std::cout << "Drawing a square." << std::endl;
        }
    };

    Circle circle;
    Square square;
    circle.draw();
    square.draw();
    cout << "若派生类没有实现全部纯虚函数，它自己也是抽象类，同样不能实例化" << endl;
}

// ---------- 10.4.6 使用抽象类 ----------
static void case_10_4_6() {
    std::cout << "\n===== 10.4.6 使用抽象类 =====\n";
    using namespace std;
    class Shape {
    public:
        virtual void draw() = 0;
        // 注：文档此例的 Shape 没有虚析构；派生类无资源，实际 delete 不崩溃，
        // 但多态基类应提供虚析构（见 10.3.6 / 10.Y 陷阱1）
        virtual ~Shape() = default;  // 改编补充：保证通过基类指针 delete 安全
    };
    class Circle : public Shape {
    public:
        void draw() override {
            std::cout << "Drawing a circle." << std::endl;
        }
    };
    class Square : public Shape {
    public:
        void draw() override {
            std::cout << "Drawing a square." << std::endl;
        }
    };

    // 抽象类通常用于多态场景，通过基类指针或引用调用派生类的实现
    Shape* shape1 = new Circle();
    Shape* shape2 = new Square();

    shape1->draw();  // 输出: Drawing a circle.
    shape2->draw();  // 输出: Drawing a square.

    delete shape1;
    delete shape2;
}

// ---------- 10.4.7 抽象类与接口 ----------
static void case_10_4_7() {
    std::cout << "\n===== 10.4.7 抽象类与接口 =====\n";
    using namespace std;
    // C++ 没有专门的 interface 关键字，用只包含纯虚函数的抽象类模拟接口
    class IPrintable {
    public:
        virtual void print() = 0;
        virtual ~IPrintable() = default;  // 虚析构函数
    };
    class Report : public IPrintable {
    public:
        void print() override {
            cout << "打印报表内容..." << endl;
        }
    };

    Report r;
    IPrintable* p = &r;  // 面向接口编程
    p->print();
    cout << "接口 = 只含纯虚函数的抽象类；命名惯例常用 I 前缀（如 IPrintable）" << endl;
}

// ---------- 10.4.8 回调替代继承 ----------
static void case_10_4_8() {
    std::cout << "\n===== 10.4.8 回调替代继承 =====\n";
    using Notifier = std::function<void(const std::string&)>;

    class OrderService {
        Notifier on_paid_;

    public:
        void SetNotifier(Notifier fn) { on_paid_ = std::move(fn); }
        void Pay() {
            std::cout << "支付完成..." << std::endl;
            if (on_paid_) on_paid_("支付成功");
        }
    };

    OrderService svc;

    // 回调 A：发短信（模拟）
    svc.SetNotifier([](const std::string& msg) {
        std::cout << "[短信] " << msg << std::endl;
    });
    svc.Pay();

    // 换一个回调 B：写日志
    svc.SetNotifier([](const std::string& msg) {
        std::cout << "[日志] " << msg << std::endl;
    });
    svc.Pay();

    std::cout << "用 std::function 省掉虚函数、纯虚类、派生类一整套；"
                 "回调数量少、行为简单时优先用回调" << std::endl;
}

// ---------- 10.4.9 看个案例（析构函数三种写法）----------
// 注：文档开头把三种析构声明写在一个类里是「故意写错」的示例（一个类不可能有三个析构函数），
// 随后分别分析三种写法。这里按三种写法分别给出可运行版本。
static void case_10_4_9() {
    std::cout << "\n===== 10.4.9 看个案例（析构函数三种写法）=====\n";
    using namespace std;
    cout << "文档开头的三连声明（virtual ~IPollStrategy(){}; / ; / = 0; 同置于一个类）"
            "是故意写错的示例：一个类只能有一个析构函数，直接编译报错" << endl;

    // 写法1：virtual ~IPollStrategy(){}; —— 有实现的虚析构，不是抽象类，可以实例化
    cout << "\n-- 写法1：virtual ~IPollStrategy(){}; --" << endl;
    {
        class IPollStrategy {
        public:
            virtual ~IPollStrategy() {};
        };
        class Derived : public IPollStrategy {
        public:
            ~Derived() override {
                // 可以选择是否重写析构函数
            }
        };
        IPollStrategy* obj = new Derived();
        delete obj;  // 正确调用析构函数
        cout << "有实现的虚析构：类可实例化，派生类可选重写析构" << endl;
    }

    // 写法2 / 写法3：virtual ~IPollStrategy(); 与 virtual ~IPollStrategy() = 0; 本质相同
    // 纯虚析构函数必须在类外提供实现（见命名空间 ch10_case_1049），否则链接错误
    cout << "\n-- 写法2/3：纯虚析构 virtual ~IPollStrategy() = 0; --" << endl;
    {
        using ch10_case_1049::Derived;
        using ch10_case_1049::IPollStrategy;
        // IPollStrategy* obj = new IPollStrategy();  // 错误：不能实例化抽象类（故注释掉）
        cout << "（new IPollStrategy() 会编译报错：抽象类不能实例化，故注释掉）" << endl;
        IPollStrategy* obj = new Derived();
        delete obj;  // 正确调用析构函数
        cout << "纯虚析构：类成为抽象类，且必须在类外提供析构实现" << endl;
    }

    cout << "\n实际开发中通常使用 virtual ~IPollStrategy() = 0;（更清晰、符合规范）" << endl;
}

// ---------- 10.4.10 综合案例与思考（文档接口）----------
static void case_10_4_10() {
    std::cout << "\n===== 10.4.10 综合案例与思考（文档接口）=====\n";
    using namespace std;
    // 接口（纯抽象类）：可序列化
    class ISerializable {
    public:
        virtual string serialize() const = 0;
        virtual ~ISerializable() = default;
    };
    // 接口：可打印
    class IPrintable {
    public:
        virtual void print() const = 0;
        virtual ~IPrintable() = default;
    };
    // 抽象基类：包含部分实现
    class Document : public ISerializable, public IPrintable {
    protected:
        string title;
        string author;
    public:
        Document(const string& t, const string& a) : title(t), author(a) {}

        // 实现 IPrintable（通用部分）
        void print() const override {
            cout << "[" << getType() << "] " << title << " by " << author << endl;
        }

        // 留给子类实现的纯虚函数
        virtual string getType() const = 0;

        virtual ~Document() = default;
    };
    class PDFDocument : public Document {
        int pages;
    public:
        PDFDocument(const string& t, const string& a, int p)
            : Document(t, a), pages(p) {}
        string getType() const override { return "PDF"; }
        string serialize() const override {
            return "PDF|" + title + "|" + author + "|pages=" + to_string(pages);
        }
    };
    class WordDocument : public Document {
        bool hasMacros;
    public:
        WordDocument(const string& t, const string& a, bool m)
            : Document(t, a), hasMacros(m) {}
        string getType() const override { return "Word"; }
        string serialize() const override {
            return "Word|" + title + "|" + author + "|macros=" + (hasMacros ? "yes" : "no");
        }
    };

    // Document doc("test", "yc");  // 错误！抽象类不能实例化（故注释掉）
    cout << "（Document doc(\"test\", \"yc\"); 会编译报错：抽象类不能实例化）" << endl;

    vector<unique_ptr<Document>> docs;
    docs.push_back(make_unique<PDFDocument>("C++入门", "张三", 300));
    docs.push_back(make_unique<WordDocument>("设计文档", "李四", true));

    cout << "=== 多态打印 ===" << endl;
    for (const auto& doc : docs) {
        doc->print();
    }

    cout << "\n=== 序列化 ===" << endl;
    for (const auto& doc : docs) {
        cout << doc->serialize() << endl;
    }

    // 通过接口类型使用
    cout << "\n=== 接口多态 ===" << endl;
    ISerializable* serializable = docs[0].get();
    cout << serializable->serialize() << endl;
}

// ---------- 10.4.11 升级安装器案例 ----------
static void case_10_4_11() {
    std::cout << "\n===== 10.4.11 升级安装器案例 =====\n";
    using namespace std;
    using namespace std::chrono;

    // ==================== 1. 抽象接口（纯虚函数）====================
    class BaseInstaller {
    public:
        virtual ~BaseInstaller() = default;
        // 执行安装，0 = 成功
        virtual int Install(const std::string& package_path) = 0;
        // 该类安装的预期超时秒数，供调度器做超时保护
        virtual int GetTimeoutSeconds() const = 0;
    };

    // ==================== 2. 三个具体实现 ====================
    // App 安装器：opkg 装应用，超时 60s
    class AppInstaller : public BaseInstaller {
    public:
        int Install(const std::string& path) override {
            std::cout << "  [App] opkg install " << path << "\n";
            std::this_thread::sleep_for(milliseconds(100));
            return 0;
        }
        int GetTimeoutSeconds() const override { return 60; }
    };
    // ROM 安装器：刷系统，超时 200s
    class RomInstaller : public BaseInstaller {
    public:
        int Install(const std::string& path) override {
            std::cout << "  [ROM] upgrade system " << path << "\n";
            std::this_thread::sleep_for(milliseconds(200));
            return 0;
        }
        int GetTimeoutSeconds() const override { return 200; }
    };
    // 固件安装器：SE SDK 刷固件，超时 120s
    class FirmwareInstaller : public BaseInstaller {
    public:
        int Install(const std::string& path) override {
            std::cout << "  [FW] se SDK UpdateKernel " << path << "\n";
            std::this_thread::sleep_for(milliseconds(150));
            return 0;
        }
        int GetTimeoutSeconds() const override { return 120; }
    };

    enum class UpgradeType { kApp = 0, kRom = 1, kFirmware = 2 };

    // ==================== 3. 简单工厂：按类型选安装器 ====================
    class UpgradeManager {
    public:
        void Run(UpgradeType type, const std::string& path) {
            auto installer = CreateInstaller(type);
            std::cout << "type=" << static_cast<int>(type)
                      << "  timeout=" << installer->GetTimeoutSeconds() << "s\n";
            int ret = installer->Install(path);
            std::cout << "result: " << ret << (ret == 0 ? " (OK)\n" : " (FAIL)\n");
        }

        std::unique_ptr<BaseInstaller> CreateInstaller(UpgradeType type) {
            switch (type) {
                case UpgradeType::kApp:      return std::make_unique<AppInstaller>();
                case UpgradeType::kRom:      return std::make_unique<RomInstaller>();
                case UpgradeType::kFirmware: return std::make_unique<FirmwareInstaller>();
                default:                     return nullptr;
            }
        }
    };

    UpgradeManager mgr;
    mgr.Run(UpgradeType::kApp, "/tmp/palmapp_v1.0.0.apk");
    mgr.Run(UpgradeType::kRom, "/tmp/ota.bin.gz");
    mgr.Run(UpgradeType::kFirmware, "/tmp/se_fw.zip");
    cout << "核心价值：调度器只依赖 BaseInstaller 抽象接口，新增安装器无需修改调度器（开闭原则）" << endl;
}

// ---------- 10.5.1 计算器类 ----------
// 注：文档的 AbstractCalculator 没有虚析构，delete 基类指针属未定义行为（10.Y 陷阱1）。
// 派生类无资源、实际不会崩溃，为保持文档原样，局部屏蔽 clang 告警。
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdelete-non-abstract-non-virtual-dtor"
static void case_10_5_1() {
    std::cout << "\n===== 10.5.1 计算器类 =====\n";
    using namespace std;
    // 示例：普通写法
    class Calculator {
    public:
        int getResult(string oper) {
            if (oper == "+") {
                return num1 + num2;
            } else if (oper == "-") {
                return num1 - num2;
            } else if (oper == "*") {
                return num1 * num2;
            }
            // 如果要提供新的运算，需要修改源码
            return 0;
        }
    public:
        int num1;
        int num2;
    };

    // 普通实现测试（对应文档 test01）
    cout << "-- 普通写法 --" << endl;
    Calculator c;
    c.num1 = 10;
    c.num2 = 10;
    cout << c.num1 << " + " << c.num2 << " = " << c.getResult("+") << endl;
    cout << c.num1 << " - " << c.num2 << " = " << c.getResult("-") << endl;
    cout << c.num1 << " * " << c.num2 << " = " << c.getResult("*") << endl;

    // 抽象计算器类
    // 多态优点：代码组织结构清晰，可读性强，利于前期和后期的扩展以及维护
    class AbstractCalculator {
    public:
        virtual int getResult() {
            return 0;
        }
        int num1;
        int num2;
    };
    // 加法计算器
    class AddCalculator : public AbstractCalculator {
    public:
        int getResult() { return num1 + num2; }
    };
    // 减法计算器
    class SubCalculator : public AbstractCalculator {
    public:
        int getResult() { return num1 - num2; }
    };
    // 乘法计算器
    class MulCalculator : public AbstractCalculator {
    public:
        int getResult() { return num1 * num2; }
    };

    cout << "-- 多态技术 --" << endl;
    // 创建加法计算器
    AbstractCalculator* abc = new AddCalculator;
    abc->num1 = 10;
    abc->num2 = 10;
    cout << abc->num1 << " + " << abc->num2 << " = " << abc->getResult() << endl;
    delete abc;  // 用完了记得销毁

    // 创建减法计算器
    abc = new SubCalculator;
    abc->num1 = 10;
    abc->num2 = 10;
    cout << abc->num1 << " - " << abc->num2 << " = " << abc->getResult() << endl;
    delete abc;

    // 创建乘法计算器
    abc = new MulCalculator;
    abc->num1 = 10;
    abc->num2 = 10;
    cout << abc->num1 << " * " << abc->num2 << " = " << abc->getResult() << endl;
    delete abc;
}
#pragma clang diagnostic pop

// ---------- 10.5.2 制作饮品 ----------
static void case_10_5_2() {
    std::cout << "\n===== 10.5.2 制作饮品 =====\n";
    using namespace std;
    // 抽象制作饮品
    class AbstractDrinking {
    public:
        // 烧水
        virtual void Boil() = 0;
        // 冲泡
        virtual void Brew() = 0;
        // 倒入杯中
        virtual void PourInCup() = 0;
        // 加入辅料
        virtual void PutSomething() = 0;
        // 规定流程
        void MakeDrink() {
            Boil();
            Brew();
            PourInCup();
            PutSomething();
        }
        // 注：文档基类没有虚析构，DoWork 中没有 delete（会内存泄漏但不会崩溃），
        // 本案例保持与文档一致；真实项目中应给多态基类加 virtual ~AbstractDrinking() = default;
    };
    // 制作咖啡
    class Coffee : public AbstractDrinking {
    public:
        virtual void Boil() { cout << "煮农夫山泉!" << endl; }
        virtual void Brew() { cout << "冲泡咖啡!" << endl; }
        virtual void PourInCup() { cout << "将咖啡倒入杯中!" << endl; }
        virtual void PutSomething() { cout << "加入牛奶!" << endl; }
    };
    // 制作茶水
    class Tea : public AbstractDrinking {
    public:
        virtual void Boil() { cout << "煮自来水!" << endl; }
        virtual void Brew() { cout << "冲泡茶叶!" << endl; }
        virtual void PourInCup() { cout << "将茶水倒入杯中!" << endl; }
        virtual void PutSomething() { cout << "加入枸杞!" << endl; }
    };

    // 业务函数（文档中是普通函数，案例内用 lambda 等价实现）
    // delete drink; // 报错/未定义：AbstractDrinking 没有虚析构函数
    auto DoWork = [](AbstractDrinking* drink) {
        drink->MakeDrink();
        // 文档原代码未 delete（内存泄漏，但不会崩溃）；这里同样保持不 delete 与文档一致
    };

    DoWork(new Coffee);
    cout << "--------------" << endl;
    DoWork(new Tea);
}

// ---------- 10.5.3 组装电脑 ----------
static void case_10_5_3() {
    std::cout << "\n===== 10.5.3 组装电脑 =====\n";
    using namespace std;
    // 抽象CPU类
    class CPU {
    public:
        // 抽象的计算函数
        virtual void calculate() = 0;
        virtual ~CPU() = default;  // 改编补充：Computer 会 delete 零件指针，必须有虚析构才安全
    };
    // 抽象显卡类
    class VideoCard {
    public:
        // 抽象的显示函数
        virtual void display() = 0;
        virtual ~VideoCard() = default;  // 改编补充
    };
    // 抽象内存条类
    class Memory {
    public:
        // 抽象的存储函数
        virtual void storage() = 0;
        virtual ~Memory() = default;  // 改编补充
    };
    // 电脑类
    class Computer {
    public:
        Computer(CPU* cpu, VideoCard* vc, Memory* mem) {
            m_cpu = cpu;
            m_vc = vc;
            m_mem = mem;
        }
        // 提供工作的函数
        void work() {
            // 让零件工作起来，调用接口
            m_cpu->calculate();
            m_vc->display();
            m_mem->storage();
        }
        // 提供析构函数 释放3个电脑零件
        ~Computer() {
            // 释放CPU零件
            if (m_cpu != NULL) {
                delete m_cpu;
                m_cpu = NULL;
            }
            // 释放显卡零件
            if (m_vc != NULL) {
                delete m_vc;
                m_vc = NULL;
            }
            // 释放内存条零件
            if (m_mem != NULL) {
                delete m_mem;
                m_mem = NULL;
            }
        }

    private:
        CPU* m_cpu;        // CPU的零件指针
        VideoCard* m_vc;   // 显卡零件指针
        Memory* m_mem;     // 内存条零件指针
    };
    // 具体厂商：Intel
    class IntelCPU : public CPU {
    public:
        virtual void calculate() { cout << "Intel的CPU开始计算了！" << endl; }
    };
    class IntelVideoCard : public VideoCard {
    public:
        virtual void display() { cout << "Intel的显卡开始显示了！" << endl; }
    };
    class IntelMemory : public Memory {
    public:
        virtual void storage() { cout << "Intel的内存条开始存储了！" << endl; }
    };
    // 具体厂商：Lenovo
    class LenovoCPU : public CPU {
    public:
        virtual void calculate() { cout << "Lenovo的CPU开始计算了！" << endl; }
    };
    class LenovoVideoCard : public VideoCard {
    public:
        virtual void display() { cout << "Lenovo的显卡开始显示了！" << endl; }
    };
    class LenovoMemory : public Memory {
    public:
        virtual void storage() { cout << "Lenovo的内存条开始存储了！" << endl; }
    };

    // 对应文档 test01（文档代码块没有 main，这里补上调用，改编点）
    // 第一台电脑零件
    CPU* intelCpu = new IntelCPU;
    VideoCard* intelCard = new IntelVideoCard;
    Memory* intelMem = new IntelMemory;

    cout << "第一台电脑开始工作：" << endl;
    // 创建第一台电脑
    Computer* computer1 = new Computer(intelCpu, intelCard, intelMem);
    computer1->work();
    delete computer1;

    cout << "-----------------------" << endl;
    cout << "第二台电脑开始工作：" << endl;
    // 第二台电脑组装
    Computer* computer2 = new Computer(new LenovoCPU, new LenovoVideoCard, new LenovoMemory);
    computer2->work();
    delete computer2;

    cout << "-----------------------" << endl;
    cout << "第三台电脑开始工作：" << endl;
    // 第三台电脑组装
    Computer* computer3 = new Computer(new LenovoCPU, new IntelVideoCard, new LenovoMemory);
    computer3->work();
    delete computer3;
}

// ---------- 10.6.1 继承的内存模型 ----------
static void case_10_6_1() {
    std::cout << "\n===== 10.6.1 继承的内存模型 =====\n";
    using namespace std;
    // 单继承：基类子对象在前，派生类新增成员在后
    class Base {
    public:
        int x;      // 4字节
        double y;   // 8字节
    };
    class Derived : public Base {
    public:
        int z;      // 4字节
    };
    // Derived 内存布局：x(4)+pad(4) | y(8) | z(4)+pad(4) = 24
    cout << "sizeof(Base) = " << sizeof(Base) << ", sizeof(Derived) = " << sizeof(Derived) << endl;
    cout << "关键点：基类子对象在前，Derived* 转 Base* 指针值不变（单继承）" << endl;

    // 多重继承：C* 转 B* 需要调整指针偏移
    class A {
    public:
        int a;  // sizeof = 4
    };
    class B {
    public:
        double b;  // sizeof = 8
    };
    class C : public A, public B {
    public:
        int c;
    };
    // C 的内存布局：[A子对象: a(4)] [padding(4)] [B子对象: b(8)] [c(4)] [padding(4)] = 24
    C obj;
    B* bp = &obj;  // bp = &obj + sizeof(A) + padding = &obj + 8
    cout << "sizeof(A) = " << sizeof(A) << ", sizeof(B) = " << sizeof(B)
         << ", sizeof(C) = " << sizeof(C) << endl;
    cout << "&obj = " << &obj << ", bp = " << bp << endl;
    cout << "指针偏移 = " << (char*)bp - (char*)&obj
         << " 字节（多重继承下 C* 转 B* 编译器要调整指针偏移）" << endl;
}

// ---------- 10.6.4 RTTI与dynamic_cast的代价 ----------
static void case_10_6_4() {
    std::cout << "\n===== 10.6.4 RTTI与dynamic_cast的代价 =====\n";
    using namespace std;
    class Animal {
    public:
        virtual void speak() { cout << "..." << endl; }
        virtual ~Animal() = default;  // 多态基类虚析构（改编补充）
    };
    class Cat : public Animal {
    public:
        void speak() override { cout << "meow" << endl; }
    };

    Animal* p = new Cat();
    cout << "typeid(*p).name() = " << typeid(*p).name()
         << "（clang 下为 mangled 名，即 Cat 的类型名）" << endl;

    Cat* cp = dynamic_cast<Cat*>(p);  // 安全向下转换
    cout << "dynamic_cast<Cat*>(p) " << (cp != nullptr ? "成功" : "失败") << endl;

    // 失败场景：对真正的基类对象向下转换得到 nullptr
    Animal* q = new Animal();
    Cat* bad = dynamic_cast<Cat*>(q);
    cout << "dynamic_cast<Cat*>(基类对象) = " << (bad != nullptr ? "非空" : "nullptr（转换失败）") << endl;
    cout << "dynamic_cast 底层：读vptr → 取type_info → 沿继承链检查，性能关键路径应避免" << endl;
    delete p;
    delete q;
}

// ---------- 10.7 训练题1：实现图形继承体系 ----------
static void case_10_7_1() {
    std::cout << "\n===== 10.7.1 训练题1：图形继承体系 =====\n";
    using namespace std;
    class Shape {
    public:
        virtual double area() const = 0;
        virtual double perimeter() const = 0;
        virtual string type() const = 0;
        virtual ~Shape() = default;

        void describe() const {
            cout << type() << ": 面积=" << area()
                 << " 周长=" << perimeter() << endl;
        }
    };
    class Circle : public Shape {
        double r_;
    public:
        explicit Circle(double r) : r_(r) {}
        double area() const override { return M_PI * r_ * r_; }
        double perimeter() const override { return 2 * M_PI * r_; }
        string type() const override { return "圆"; }
    };
    class Rectangle : public Shape {
        double w_, h_;
    public:
        Rectangle(double w, double h) : w_(w), h_(h) {}
        double area() const override { return w_ * h_; }
        double perimeter() const override { return 2 * (w_ + h_); }
        string type() const override { return "矩形"; }
    };
    class Triangle : public Shape {
        double a_, b_, c_;
    public:
        Triangle(double a, double b, double c) : a_(a), b_(b), c_(c) {}
        double area() const override {
            double s = (a_ + b_ + c_) / 2;
            return sqrt(s * (s - a_) * (s - b_) * (s - c_));
        }
        double perimeter() const override { return a_ + b_ + c_; }
        string type() const override { return "三角形"; }
    };

    vector<unique_ptr<Shape>> shapes;
    shapes.push_back(make_unique<Circle>(5));
    shapes.push_back(make_unique<Rectangle>(4, 6));
    shapes.push_back(make_unique<Triangle>(3, 4, 5));

    double totalArea = 0;
    for (const auto& s : shapes) {
        s->describe();
        totalArea += s->area();
    }
    cout << "总面积: " << totalArea << endl;
    cout << "练习重点：纯虚函数定义接口、override重写、unique_ptr管理多态对象、虚析构函数" << endl;
}

// ---------- 10.7 训练题2：观察虚函数表 ----------
// 注：本案例通过指针读取对象头部的 vptr / vtable，属于实现相关（Itanium ABI）行为，
// 在 macOS/arm64 + clang 上可稳定复现，仅供观察学习，不是可移植写法。
static void case_10_7_2() {
    std::cout << "\n===== 10.7.2 训练题2：观察虚函数表 =====\n";
    using namespace std;
    class Base {
    public:
        virtual void func1() { cout << "Base::func1" << endl; }
        virtual void func2() { cout << "Base::func2" << endl; }
        int data = 42;
        virtual ~Base() = default;  // 改编补充：多态基类虚析构
    };
    class Derived : public Base {
    public:
        void func1() override { cout << "Derived::func1" << endl; }
        virtual void func3() { cout << "Derived::func3" << endl; }
    };

    Base b;
    Derived d;

    // 1. vptr在对象开头
    cout << "=== vptr位置 ===" << endl;
    cout << "Base对象地址:   " << &b << endl;
    cout << "Base::data地址: " << &b.data << endl;
    cout << "vptr占据了前" << ((char*)&b.data - (char*)&b) << "字节" << endl;

    // 2. 不同类的vptr不同
    cout << "\n=== vptr值（vtable地址）===" << endl;
    void* vptr_base = *(void**)&b;
    void* vptr_derived = *(void**)&d;
    cout << "Base的vtable:    " << vptr_base << endl;
    cout << "Derived的vtable: " << vptr_derived << endl;
    cout << "vtable不同? " << (vptr_base != vptr_derived ? "是" : "否") << endl;

    // 3. 通过vtable手动调用虚函数
    cout << "\n=== 手动通过vtable调用 ===" << endl;
    using FuncPtr = void (*)(void*);
    void** vtable = *(void***)&d;
    FuncPtr f1 = (FuncPtr)vtable[0];  // func1
    FuncPtr f2 = (FuncPtr)vtable[1];  // func2
    f1(&d);  // Derived::func1
    f2(&d);  // Base::func2（未重写）

    // 4. sizeof验证vptr占用空间
    cout << "\n=== sizeof验证 ===" << endl;
    cout << "sizeof(Base) = " << sizeof(Base) << " (vptr8 + data4 + pad4 = 16)" << endl;
    cout << "sizeof(Derived) = " << sizeof(Derived) << endl;
    cout << "练习重点：vptr位置、不同类不同vtable、通过vtable手动调用验证动态绑定" << endl;
}

// ---------- 10.7 训练题3：模板方法模式实践 ----------
static void case_10_7_3() {
    std::cout << "\n===== 10.7.3 训练题3：模板方法模式 =====\n";
    using namespace std;
    // 模板方法基类：数据处理流水线
    class DataProcessor {
    public:
        // 模板方法：定义算法框架（不可重写）
        void process(const string& input) {
            cout << "=== 开始处理 ===" << endl;
            string data = readData(input);
            string parsed = parseData(data);
            string result = transformData(parsed);
            outputResult(result);
            cout << "=== 处理完成 ===" << endl;
        }

        virtual ~DataProcessor() = default;

    protected:
        // 这些步骤由派生类实现
        virtual string readData(const string& source) = 0;
        virtual string parseData(const string& raw) = 0;
        virtual string transformData(const string& parsed) = 0;

        // 钩子方法：有默认实现，派生类可选择重写
        virtual void outputResult(const string& result) {
            cout << "输出: " << result << endl;
        }
    };
    class CsvProcessor : public DataProcessor {
    protected:
        string readData(const string& source) override {
            cout << "读取CSV: " << source << endl;
            return "name,age\nAlice,30\nBob,25";
        }
        string parseData(const string& raw) override {
            cout << "解析CSV为结构化数据" << endl;
            (void)raw;
            return "[{name:Alice,age:30},{name:Bob,age:25}]";
        }
        string transformData(const string& parsed) override {
            cout << "过滤age>28的记录" << endl;
            (void)parsed;
            return "[{name:Alice,age:30}]";
        }
    };
    class JsonProcessor : public DataProcessor {
    protected:
        string readData(const string& source) override {
            cout << "读取JSON: " << source << endl;
            return R"({"users": [{"name": "Charlie"}]})";
        }
        string parseData(const string& raw) override {
            cout << "解析JSON" << endl;
            (void)raw;
            return "[Charlie]";
        }
        string transformData(const string& parsed) override {
            cout << "转换为大写" << endl;
            (void)parsed;
            return "[CHARLIE]";
        }
        void outputResult(const string& result) override {
            cout << "[JSON格式输出] " << result << endl;
        }
    };

    CsvProcessor csv;
    csv.process("data.csv");

    cout << endl;

    JsonProcessor json;
    json.process("data.json");

    // 多态调用
    cout << "\n=== 多态调用 ===" << endl;
    DataProcessor* processors[] = {&csv, &json};
    for (auto* p : processors) {
        p->process("source");
        cout << endl;
    }
    cout << "练习重点：模板方法模式、纯虚函数与钩子方法的区别、多态在设计模式中的应用" << endl;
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
    {"10.1.2", "继承语法", case_10_1_2},
    {"10.1.4", "继承中对象模型", case_10_1_4},
    {"10.1.5", "继承中构造和析构顺序", case_10_1_5},
    {"10.1.6", "继承同名成员处理方式", case_10_1_6},
    {"10.1.7", "继承同名静态成员处理", case_10_1_7},
    {"10.1.8", "综合案例与思考（Student/静态成员）", case_10_1_8},
    {"10.2.2", "多重继承语法", case_10_2_2},
    {"10.2.3", "多重继承示例（Animal/Mammal/Dog）", case_10_2_3},
    {"10.2.4", "多重继承二义性", case_10_2_4},
    {"10.2.5", "菱形继承", case_10_2_5},
    {"10.2.6", "虚继承", case_10_2_6},
    {"10.2.7", "注意事项（命名冲突）", case_10_2_7},
    {"10.2.9", "综合案例与思考（多功能设备）", case_10_2_9},
    {"10.3.2", "多态语法", case_10_3_2},
    {"10.3.3", "多态案例（动物说话）", case_10_3_3},
    {"10.3.4", "多态的分类（静态/动态绑定）", case_10_3_4},
    {"10.3.5", "多态和虚函数", case_10_3_5},
    {"10.3.6", "综合案例与思考（图形系统）", case_10_3_6},
    {"10.4.2", "抽象类定义", case_10_4_2},
    {"10.4.4", "纯虚函数", case_10_4_4},
    {"10.4.5", "派生类实现抽象类", case_10_4_5},
    {"10.4.6", "使用抽象类", case_10_4_6},
    {"10.4.7", "抽象类与接口", case_10_4_7},
    {"10.4.8", "回调替代继承", case_10_4_8},
    {"10.4.9", "看个案例（析构函数三种写法）", case_10_4_9},
    {"10.4.10", "综合案例与思考（文档接口）", case_10_4_10},
    {"10.4.11", "升级安装器案例", case_10_4_11},
    {"10.5.1", "综合案例：计算器类", case_10_5_1},
    {"10.5.2", "综合案例：制作饮品", case_10_5_2},
    {"10.5.3", "综合案例：组装电脑", case_10_5_3},
    {"10.6.1", "底层原理：继承的内存模型", case_10_6_1},
    {"10.6.4", "底层原理：RTTI与dynamic_cast", case_10_6_4},
    {"10.7.1", "训练题1：图形继承体系", case_10_7_1},
    {"10.7.2", "训练题2：观察虚函数表", case_10_7_2},
    {"10.7.3", "训练题3：模板方法模式", case_10_7_3},
};

// id 前缀匹配：输入 arg 等于 id，或是 id 的前缀（如输入 10.3 命中第一个 10.3.x）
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
        std::cout << "\n========== 第 10 章 继承多态 · 案例菜单 ==========" << std::endl;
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
