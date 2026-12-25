// ============================================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/16.STL模版.md
// 章节标题: 第 16 章 C++ STL 模板
// 编译命令: clang++ -std=c++20 -Wall ch16_stl_templates.cpp -o ch16
// 用法说明:
//   ./ch16        进交互菜单（输入案例编号/序号运行，a 全量运行，q 退出）
//   ./ch16 16.1   直接跑指定案例（支持 id 前缀匹配，如 16.1 命中 16.1.3）
//
// 说明：本文档为《16.STL模版.md》的配套可调试案例合集。由于函数内部不能定义
// 模板（模板声明只允许出现在命名空间/类作用域），文档中的模板统一提升到文件
// 作用域并以 ch16 前缀命名（如文档的 swap/max 改名 ch16Swap/ch16Max，避免与
// std::swap/std::max 冲突）；非模板的类/结构体尽量定义在案例函数内部。
// 迭代器失效等"未定义行为"教学示例一律注释掉，只打印解释，保证不崩溃。
// ============================================================================

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

// ----------------------------------------------------------------------------
// 文件级模板（模板不能定义在函数内部；命名加 ch16 前缀避免与 std 及其他案例冲突）
// ----------------------------------------------------------------------------

// 16.1.3 示例 1：交换两个值（文档名为 swap，改名避免与 std::swap 冲突）
template <typename T>
static void ch16Swap(T& a, T& b) {
    T temp = a;
    a = b;
    b = temp;
}

// 16.1.3 示例 2：返回最大值（文档名为 max，改名避免与 std::max 冲突）
template <typename T>
static T ch16Max(T a, T b) {
    return (a > b) ? a : b;
}

// 16.1.4 多类型参数函数模板
template <typename T1, typename T2>
static void printPair(T1 a, T2 b) {
    std::cout << "Pair: (" << a << ", " << b << ")" << std::endl;
}

// 16.1.5 利用模板提供通用的交换函数（文档名 mySwap，无冲突，保留原名）
template <class T>
static void mySwap(T& a, T& b) {
    T temp = a;
    a = b;
    b = temp;
}

// 16.1.5 无实参模板函数（文档名 func，此处加前缀避免过于宽泛的名字）
template <class T>
static void ch16Func() {
    std::cout << "func 调用" << std::endl;
}

// 16.1.5 typename 标明「依赖类型」（T::const_iterator 依赖模板参数 T）
template <class T>
static void ch16PrintContainer(const T& container) {
    typename T::const_iterator it = container.begin();  // 必须用 typename
    std::cout << "容器首元素: " << *it << std::endl;
}

// 16.1.6 函数模板的特化：通用模板（文档名为 print，加前缀避免与 16.1.7 冲突）
template <typename T>
static void ch16PrintVal(T value) {
    std::cout << "Generic: " << value << std::endl;
}

// 16.1.6 特化版本（针对 const char*）
// 注：显式特化不能带 static 存储类说明符（-Wexplicit-specialization-storage-class）
template <>
void ch16PrintVal<const char*>(const char* value) {
    std::cout << "Specialized: " << value << std::endl;
}

// 16.1.7 函数模板与重载：普通函数（文档名为 print(int)）
static void ch16PrintInt(int value) {
    std::cout << "Overloaded: " << value << std::endl;
}

// 16.1.7 函数模板（文档名为 print(T)）
template <typename T>
static void ch16PrintAny(T value) {
    std::cout << "Template: " << value << std::endl;
}

// 16.1.8 综合案例：1. 基础函数模板——比较两个值
template <typename T>
static bool ch16IsEqual(const T& a, const T& b) {
    return a == b;
}

// 16.1.8 函数模板特化：C风格字符串需要用 strcmp 比较
template <>
bool ch16IsEqual<const char*>(const char* const& a, const char* const& b) {
    return std::strcmp(a, b) == 0;
}

// 16.1.8 多类型参数模板：转换并格式化
template <typename T1, typename T2>
static std::string ch16FormatPair(const T1& key, const T2& value) {
    return std::to_string(key) + " => " + std::to_string(value);
}

// 16.1.8 函数模板特化：string 不需要 to_string
template <>
std::string ch16FormatPair<std::string, std::string>(
    const std::string& key, const std::string& value) {
    return key + " => " + value;
}

// 16.1.8 普通函数重载：编译器优先匹配普通函数
static std::string ch16FormatPair(const std::string& key, int value) {
    return key + " = " + std::to_string(value);
}

// 16.1.8 非类型模板参数：固定大小的数组求和
template <typename T, int N>
static T ch16ArraySum(const T (&arr)[N]) {
    T sum = T();
    for (int i = 0; i < N; ++i) {
        sum += arr[i];
    }
    return sum;
}

// 16.2.3 类模板示例：Box（类内声明 + 类外定义成员函数）
template <typename T>
class BoxBasic {
private:
    T value;

public:
    explicit BoxBasic(T v) : value(v) {}  // 类内定义构造函数
    void print();                         // 类内只声明
};

// 成员函数类外定义：必须重新写 template，并用 Box<T>:: 限定
template <typename T>
void BoxBasic<T>::print() {
    std::cout << "Value: " << value << std::endl;
}

// 16.2.4 多类型参数类模板（文档名为 Pair，与 std::pair 无冲突，保留原名）
template <typename T1, typename T2>
class Pair {
private:
    T1 first;
    T2 second;

public:
    Pair(T1 f, T2 s) : first(f), second(s) {}
    void print() {
        std::cout << "Pair: (" << first << ", " << second << ")" << std::endl;
    }
};

// 16.2.5 类模板的特化：通用模板
template <typename T>
class BoxSpec {
private:
    T value;

public:
    explicit BoxSpec(T v) : value(v) {}
    void print() { std::cout << "Generic: " << value << std::endl; }
};

// 16.2.5 特化版本（针对 const char*）
template <>
class BoxSpec<const char*> {
private:
    const char* value;

public:
    explicit BoxSpec(const char* v) : value(v) {}
    void print() { std::cout << "Specialized: " << value << std::endl; }
};

// 16.2.6 类模板默认模板参数
template <typename T = int>
class BoxDefault {
private:
    T value;

public:
    explicit BoxDefault(T v) : value(v) {}
    void print() { std::cout << "Value: " << value << std::endl; }
};

// 16.2.7 类模板嵌套
template <typename T>
class Outer {
public:
    template <typename U>
    class Inner {
    private:
        U value;

    public:
        explicit Inner(U v) : value(v) {}
        void print() {
            std::cout << "Inner value: " << value << std::endl;
        }
    };
};

// 16.8.1 模板的编译期展开：每次用不同类型实例化，生成一份独立代码
template <typename T>
static T ch16Add(T a, T b) {
    return a + b;
}

// 16.8.2 STL 容器的内存布局：vector 的简化模型（文档原名为 vector，改名）
template <typename T>
class VecModel {
public:
    T* begin_;     // 指向第一个元素
    T* end_;       // 指向最后一个元素的下一位
    T* capacity_;  // 指向分配空间的末尾
};

// 16.9.1 训练题1：泛型 filter 函数
template <typename Container, typename Predicate>
static auto ch16Filter(const Container& c, Predicate pred) {
    Container result;
    std::copy_if(c.begin(), c.end(), std::back_inserter(result), pred);
    return result;
}

// 16.9.1 训练题1：泛型 transform 函数
template <typename Container, typename Func>
static auto ch16TransformAll(const Container& c, Func f) {
    using ResultType = decltype(f(*c.begin()));
    std::vector<ResultType> result;
    result.reserve(c.size());
    std::transform(c.begin(), c.end(), std::back_inserter(result), f);
    return result;
}

// 16.9.2 训练题2：简易的模板容器（类模板 + 非类型模板参数）
template <typename T, int N>
class FixedArray {
    T data_[N];
    int size_ = 0;

public:
    void push_back(const T& val) {
        if (size_ >= N) throw std::overflow_error("数组已满");
        data_[size_++] = val;
    }

    T& operator[](int i) {
        if (i < 0 || i >= size_) throw std::out_of_range("越界");
        return data_[i];
    }

    int size() const { return size_; }

    // 迭代器支持（让 range-for 可用）
    T* begin() { return data_; }
    T* end() { return data_ + size_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + size_; }
};

// ----------------------------------------------------------------------------
// 案例函数（每个案例自包含，互不调用）
// ----------------------------------------------------------------------------

// 16.1.3 函数模板示例（示例 1 交换两个值 + 示例 2 返回最大值）
static void case_16_1_3() {
    std::cout << "\n===== 16.1.3 函数模板示例 =====\n";
    using namespace std;

    // 示例 1：交换两个值（文档的 swap 改名 ch16Swap，避免与 std::swap 冲突）
    int x = 10, y = 20;
    cout << "Before swap: x = " << x << ", y = " << y << endl;
    ch16Swap(x, y);  // 调用模板函数
    cout << "After swap: x = " << x << ", y = " << y << endl;
    double a = 1.5, b = 2.5;
    cout << "Before swap: a = " << a << ", b = " << b << endl;
    ch16Swap(a, b);  // 调用模板函数
    cout << "After swap: a = " << a << ", b = " << b << endl;

    // 示例 2：返回最大值（文档的 max 改名 ch16Max）
    int x2 = 10, y2 = 20;
    cout << "Max of " << x2 << " and " << y2 << " is " << ch16Max(x2, y2)
         << endl;
    double a2 = 1.5, b2 = 2.5;
    cout << "Max of " << a2 << " and " << b2 << " is " << ch16Max(a2, b2)
         << endl;

    cout << "总结: 函数模板利用 template 关键字；使用方式有自动推导和显式指定；\n";
    cout << "目的是提高复用性，将类型参数化。\n";
}

// 16.1.4 多类型参数函数模板
static void case_16_1_4() {
    std::cout << "\n===== 16.1.4 多类型参数函数模板 =====\n";
    using namespace std;
    printPair(10, 20.5);     // 输出: Pair: (10, 20.5)
    printPair("Hello", 42);  // 输出: Pair: (Hello, 42)
    cout << "原理: 每个类型参数在编译期按实参类型各实例化一份函数。\n";
    cout << "两次调用分别生成 printPair<int,double> 和 printPair<const char*,int>。\n";
}

// 16.1.5 显式指定模板参数
static void case_16_1_5() {
    std::cout << "\n===== 16.1.5 显式指定模板参数 =====\n";
    using namespace std;
    int a = 10, b = 20;
    char c = 'c';
    (void)c;  // c 只出现在文档注释掉的错误写法 mySwap(a, c) 中，避免未使用警告
    mySwap(a, b);  // 正确，推导出一致的 T
    cout << "mySwap(a, b) 后 a=" << a << ", b=" << b << endl;
    // mySwap(a, c);   // 错误，推导不出 int 和 char 一致的 T（文档注释掉的错误写法）
    // ch16Func();     // 错误，无实参无法推导 T（文档注释掉的错误写法）
    ch16Func<int>();  // 显式指定类型，才能实例化

    // typename 标明「依赖类型」
    vector<int> v = {1, 2, 3};
    ch16PrintContainer(v);

    cout << "总结: 使用模板必须确定出 T；多实参推导冲突或无实参可推导时，\n";
    cout << "只能显式指定（显式指定的在前、可推导的在后，如 f<int>(x, 1.5)）。\n";
}

// 16.1.6 函数模板的特化
static void case_16_1_6() {
    std::cout << "\n===== 16.1.6 函数模板的特化 =====\n";
    using namespace std;
    ch16PrintVal(10);      // 调用通用模板
    ch16PrintVal("Hello"); // 调用特化版本
    cout << "原理: 实参类型匹配特化版本时优先选择特化版；const char* 的通用\n";
    cout << "模板只会输出指针地址，特化后能正确打印字符串。\n";
}

// 16.1.7 函数模板与重载
static void case_16_1_7() {
    std::cout << "\n===== 16.1.7 函数模板与重载 =====\n";
    using namespace std;
    ch16PrintInt(10);   // 调用普通函数（int 精确匹配）
    ch16PrintAny(10.5); // 调用函数模板（double 没有普通重载）
    cout << "规则: 精确匹配的普通函数 > 模板实例化 > 需要隐式转换的普通函数。\n";
}

// 16.1.8 综合案例与思考：通用工具库
static void case_16_1_8() {
    std::cout << "\n===== 16.1.8 综合案例与思考：通用工具库 =====\n";
    using namespace std;

    // 测试 isEqual：自动类型推导
    cout << "=== isEqual ===" << endl;
    cout << "10 == 10: " << ch16IsEqual(10, 10) << endl;
    cout << "3.14 == 3.14: " << ch16IsEqual(3.14, 3.14) << endl;
    // 特化版本处理 C 字符串。
    // 注：字符串字面量是 const char[3] 数组，按 const T& 推导会推出 T=char[3]
    // 而选不中特化版；与文档意图一致地走特化，这里显式指定 T=const char*。
    cout << "\"hi\" == \"hi\": " << ch16IsEqual<const char*>("hi", "hi") << endl;

    // 测试 formatPair
    cout << "\n=== formatPair ===" << endl;
    // 显式指定模板参数
    cout << ch16FormatPair<int, double>(42, 3.14) << endl;
    // 普通函数重载优先匹配
    cout << ch16FormatPair(string("age"), 25) << endl;
    // 特化版本
    cout << ch16FormatPair(string("name"), string("Alice")) << endl;

    // 测试 arraySum：非类型模板参数
    cout << "\n=== arraySum ===" << endl;
    int nums[] = {1, 2, 3, 4, 5};
    cout << "int数组求和: " << ch16ArraySum(nums) << endl;

    double vals[] = {1.1, 2.2, 3.3};
    cout << "double数组求和: " << ch16ArraySum(vals) << endl;
}

// 16.2.3 类模板示例
static void case_16_2_3() {
    std::cout << "\n===== 16.2.3 类模板示例 =====\n";
    using namespace std;
    BoxBasic<int> intBox(10);           // 实例化出 Box<int>
    intBox.print();                     // 输出: Value: 10

    BoxBasic<string> strBox(string("hi"));  // 实例化出 Box<std::string>
    strBox.print();                     // 输出: Value: hi

    // C++17 类模板实参推导（CTAD）：Box box(10); 可自动推导为 Box<int>
    BoxBasic box2(7);
    box2.print();

    cout << "原理: 类模板是「类的生成蓝图」，Box<int> 和 Box<string> 是两个\n";
    cout << "完全不同的类型；成员函数只有被真正调用时才实例化（惰性实例化）。\n";
}

// 16.2.4 多类型参数类模板
static void case_16_2_4() {
    std::cout << "\n===== 16.2.4 多类型参数类模板 =====\n";
    using namespace std;
    Pair<int, double> p1(10, 3.14);
    p1.print();  // 输出: Pair: (10, 3.14)

    Pair<string, int> p2(string("Hello"), 42);
    p2.print();  // 输出: Pair: (Hello, 42)
}

// 16.2.5 类模板的特化
static void case_16_2_5() {
    std::cout << "\n===== 16.2.5 类模板的特化 =====\n";
    using namespace std;
    BoxSpec<int> intBox(10);
    intBox.print();  // 输出: Generic: 10

    BoxSpec<const char*> stringBox("Hello");
    stringBox.print();  // 输出: Specialized: Hello
}

// 16.2.6 类模板默认模板参数
static void case_16_2_6() {
    std::cout << "\n===== 16.2.6 类模板默认模板参数 =====\n";
    using namespace std;
    BoxDefault<> intBox(10);  // 使用默认模板参数 int
    intBox.print();           // 输出: Value: 10

    BoxDefault<double> doubleBox(3.14);  // 显式指定模板参数 double
    doubleBox.print();                   // 输出: Value: 3.14
}

// 16.2.7 类模板嵌套
static void case_16_2_7() {
    std::cout << "\n===== 16.2.7 类模板嵌套 =====\n";
    using namespace std;
    Outer<int>::Inner<double> inner(3.14);
    inner.print();  // 输出: Inner value: 3.14
}

// 16.3.6 综合案例与思考：学生成绩管理系统
static void case_16_3_6() {
    std::cout << "\n===== 16.3.6 综合案例与思考：学生成绩管理系统 =====\n";
    using namespace std;

    // Student 结构体在函数内部定义，保持案例自包含
    struct Student {
        string name;
        int score;
        bool operator<(const Student& other) const {
            return score > other.score;  // 降序
        }
    };

    // 1. 序列容器：vector 存储学生
    vector<Student> students = {
        {"Alice", 92}, {"Bob", 78}, {"Carol", 95},
        {"David", 88}, {"Eve", 85}, {"Frank", 78}};

    // 2. 算法 + Lambda（函数对象）：排序
    sort(students.begin(), students.end());  // 使用 operator< 排序（降序）
    cout << "=== 成绩排名 ===" << endl;
    // 3. 迭代器：遍历
    int rank = 1;
    for (auto it = students.begin(); it != students.end(); ++it, ++rank) {
        cout << rank << ". " << it->name << ": " << it->score << endl;
    }

    // 4. 算法：统计
    int total = accumulate(students.begin(), students.end(), 0,
        [](int sum, const Student& s) { return sum + s.score; });
    double avg = static_cast<double>(total) / students.size();
    cout << "\n平均分: " << avg << endl;

    // 5. 算法：统计及格的学生
    auto passCount = count_if(students.begin(), students.end(),
        [](const Student& s) { return s.score >= 60; });
    cout << "及格人数: " << passCount << "/" << students.size() << endl;

    // 6. 算法：查找特定学生
    auto it = find_if(students.begin(), students.end(),
        [](const Student& s) { return s.name == "Bob"; });
    if (it != students.end()) {
        cout << "Bob 的成绩: " << it->score << endl;
    }

    // 7. 关联容器：map 统计分数段分布
    map<string, int> distribution;
    for (const auto& s : students) {
        if (s.score >= 90) distribution["优秀"]++;
        else if (s.score >= 80) distribution["良好"]++;
        else if (s.score >= 60) distribution["及格"]++;
        else distribution["不及格"]++;
    }
    cout << "\n=== 分数段分布 ===" << endl;
    for (const auto& [grade, count] : distribution) {
        cout << grade << ": " << count << "人" << endl;
    }

    // 8. 有序容器：set 去重获取所有不同分数
    set<int, greater<int>> uniqueScores;
    for (const auto& s : students) {
        uniqueScores.insert(s.score);
    }
    cout << "\n不同分数值(降序): ";
    for (int score : uniqueScores) cout << score << " ";
    cout << endl;

    // 9. 算法 + 函数对象：transform 生成评语
    vector<string> comments(students.size());
    transform(students.begin(), students.end(), comments.begin(),
        [](const Student& s) -> string {
            return s.name +
                   (s.score >= 90 ? " 优秀!" : s.score >= 80 ? " 良好" : " 加油");
        });
    cout << "\n=== 评语 ===" << endl;
    for_each(comments.begin(), comments.end(),
             [](const string& c) { cout << c << endl; });
}

// 16.4.1 非修改序列算法（find / count / for_each）
static void case_16_4_1() {
    std::cout << "\n===== 16.4.1 非修改序列算法 =====\n";
    using namespace std;

    // find：查找容器中指定值的第一个匹配项
    vector<int> vec1 = {1, 2, 3, 4, 5};
    auto it = find(vec1.begin(), vec1.end(), 3);
    if (it != vec1.end()) {
        cout << "Found: " << *it << endl;  // 输出: Found: 3
    }

    // count：统计容器中指定值的出现次数
    vector<int> vec2 = {1, 2, 2, 3, 2};
    int cnt = count(vec2.begin(), vec2.end(), 2);
    cout << "Count: " << cnt << endl;  // 输出: Count: 3

    // for_each：对容器中的每个元素执行指定操作
    // （文档原为文件级函数 print，此处用 lambda 保持案例自包含）
    auto print = [](int x) { cout << x << " "; };
    vector<int> vec3 = {1, 2, 3, 4, 5};
    for_each(vec3.begin(), vec3.end(), print);  // 输出: 1 2 3 4 5
    cout << endl;
}

// 16.4.2 修改序列算法（copy / fill / transform）
static void case_16_4_2() {
    std::cout << "\n===== 16.4.2 修改序列算法 =====\n";
    using namespace std;

    // 2.1 copy：将一个容器的元素复制到另一个容器
    vector<int> src = {1, 2, 3, 4, 5};
    vector<int> dst(5);
    copy(src.begin(), src.end(), dst.begin());
    cout << "copy: ";
    for (int i : dst) cout << i << " ";  // 输出: 1 2 3 4 5
    cout << endl;

    // 2.2 fill：将容器中的元素填充为指定值
    vector<int> vec(5);
    fill(vec.begin(), vec.end(), 10);
    cout << "fill: ";
    for (int i : vec) cout << i << " ";  // 输出: 10 10 10 10 10
    cout << endl;

    // 2.3 transform：对每个元素进行转换并存入另一个容器
    // （文档原为文件级函数 square，此处用 lambda 保持案例自包含）
    auto square = [](int x) { return x * x; };
    vector<int> src2 = {1, 2, 3, 4, 5};
    vector<int> dst2(src2.size());
    transform(src2.begin(), src2.end(), dst2.begin(), square);
    cout << "transform: ";
    for (int i : dst2) cout << i << " ";  // 输出: 1 4 9 16 25
    cout << endl;
}

// 16.4.3 排序算法（sort / stable_sort / partial_sort）
static void case_16_4_3() {
    std::cout << "\n===== 16.4.3 排序算法 =====\n";
    using namespace std;

    // 3.1 sort：对容器中的元素进行排序
    vector<int> v1 = {5, 3, 1, 4, 2};
    sort(v1.begin(), v1.end());
    cout << "sort: ";
    for (int i : v1) cout << i << " ";  // 输出: 1 2 3 4 5
    cout << endl;

    // 3.2 stable_sort：稳定排序，保持相等元素的相对顺序
    vector<int> v2 = {5, 3, 1, 4, 2};
    stable_sort(v2.begin(), v2.end());
    cout << "stable_sort: ";
    for (int i : v2) cout << i << " ";  // 输出: 1 2 3 4 5
    cout << endl;

    // 3.3 partial_sort：对容器中的部分元素进行排序
    vector<int> v3 = {5, 3, 1, 4, 2};
    partial_sort(v3.begin(), v3.begin() + 3, v3.end());
    cout << "partial_sort: ";
    for (int i : v3) cout << i << " ";  // 输出: 1 2 3 5 4
    cout << endl;
}

// 16.4.4 查找算法（binary_search / lower_bound / upper_bound）
static void case_16_4_4() {
    std::cout << "\n===== 16.4.4 查找算法 =====\n";
    using namespace std;

    // 4.1 binary_search：在有序容器中查找指定值
    vector<int> vec = {1, 2, 3, 4, 5};
    bool found = binary_search(vec.begin(), vec.end(), 3);
    cout << (found ? "Found" : "Not found") << endl;  // 输出: Found

    // 4.2 lower_bound：返回第一个不小于指定值的元素位置
    auto it1 = lower_bound(vec.begin(), vec.end(), 3);
    cout << "Lower bound: " << *it1 << endl;  // 输出: Lower bound: 3

    // 4.3 upper_bound：返回第一个大于指定值的元素位置
    auto it2 = upper_bound(vec.begin(), vec.end(), 3);
    cout << "Upper bound: " << *it2 << endl;  // 输出: Upper bound: 4
}

// 16.4.5 数值算法（accumulate / inner_product）
static void case_16_4_5() {
    std::cout << "\n===== 16.4.5 数值算法 =====\n";
    using namespace std;

    // 5.1 accumulate：计算容器中元素的和
    vector<int> vec = {1, 2, 3, 4, 5};
    int sum = accumulate(vec.begin(), vec.end(), 0);
    cout << "Sum: " << sum << endl;  // 输出: Sum: 15

    // 5.2 inner_product：计算两个容器的内积
    vector<int> vec1 = {1, 2, 3};
    vector<int> vec2 = {4, 5, 6};
    int result = inner_product(vec1.begin(), vec1.end(), vec2.begin(), 0);
    cout << "Inner product: " << result << endl;  // 输出: Inner product: 32
}

// 16.4.7 综合案例与思考：数据处理流水线
static void case_16_4_7() {
    std::cout << "\n===== 16.4.7 综合案例与思考：数据处理流水线 =====\n";
    using namespace std;

    // 原始数据：一组温度采样值
    vector<double> temps = {36.5, 37.8, 36.2, 39.1, 36.8,
                            38.5, 36.1, 37.2, 40.2, 36.9};

    // 1. for_each + 输出原始数据
    cout << "原始数据: ";
    for_each(temps.begin(), temps.end(), [](double t) { cout << t << " "; });
    cout << endl;

    // 2. count_if：统计发烧数据（>37.5）
    int feverCount = count_if(temps.begin(), temps.end(),
        [](double t) { return t > 37.5; });
    cout << "发烧次数: " << feverCount << "/" << temps.size() << endl;

    // 3. sort：升序排列
    vector<double> sorted_temps(temps);
    sort(sorted_temps.begin(), sorted_temps.end());
    cout << "排序后: ";
    for_each(sorted_temps.begin(), sorted_temps.end(),
        [](double t) { cout << t << " "; });
    cout << endl;

    // 4. binary_search / lower_bound / upper_bound
    bool has37 = binary_search(sorted_temps.begin(), sorted_temps.end(), 37.2);
    cout << "包含37.2: " << (has37 ? "是" : "否") << endl;

    auto lb = lower_bound(sorted_temps.begin(), sorted_temps.end(), 37.0);
    auto ub = upper_bound(sorted_temps.begin(), sorted_temps.end(), 38.0);
    cout << "37.0~38.0之间: ";
    for_each(lb, ub, [](double t) { cout << t << " "; });
    cout << endl;

    // 5. accumulate：求和与平均值
    double sum = accumulate(temps.begin(), temps.end(), 0.0);
    double avg = sum / temps.size();
    cout << "平均温度: " << avg << endl;

    // 6. transform：计算每个值与平均值的偏差
    vector<double> deviations(temps.size());
    transform(temps.begin(), temps.end(), deviations.begin(),
        [avg](double t) { return t - avg; });
    cout << "偏差值: ";
    for_each(deviations.begin(), deviations.end(),
        [](double d) { cout << (d >= 0 ? "+" : "") << d << " "; });
    cout << endl;

    // 7. inner_product：计算方差
    double variance = inner_product(deviations.begin(), deviations.end(),
        deviations.begin(), 0.0) / temps.size();
    cout << "方差: " << variance << ", 标准差: " << sqrt(variance) << endl;

    // 8. copy_if + back_inserter：筛选异常温度
    vector<double> abnormal;
    copy_if(temps.begin(), temps.end(), back_inserter(abnormal),
        [avg, variance](double t) {
            return abs(t - avg) > sqrt(variance);
        });
    cout << "异常温度(超过1个标准差): ";
    for_each(abnormal.begin(), abnormal.end(),
        [](double t) { cout << t << " "; });
    cout << endl;

    // 9. partial_sort：找出前3高温
    vector<double> top3(temps);
    partial_sort(top3.begin(), top3.begin() + 3, top3.end(),
                 greater<double>());
    cout << "最高3个温度: ";
    for_each(top3.begin(), top3.begin() + 3,
        [](double t) { cout << t << " "; });
    cout << endl;

    // 10. transform：生成校准数据（保留一位小数）
    vector<double> calibrated(temps.size());
    transform(temps.begin(), temps.end(), calibrated.begin(),
        [](double t) { return round(t * 10) / 10; });
    cout << "校准后: ";
    for_each(calibrated.begin(), calibrated.end(),
        [](double t) { cout << t << " "; });
    cout << endl;
}

// 16.8.1 模板的编译期展开
static void case_16_8_1() {
    std::cout << "\n===== 16.8.1 模板的编译期展开 =====\n";
    using namespace std;
    // 每次用不同类型实例化，编译器生成一份独立代码（模板膨胀 Code Bloat）
    cout << "ch16Add(1, 2) = " << ch16Add(1, 2) << endl;         // int 版本
    cout << "ch16Add(1.5, 2.5) = " << ch16Add(1.5, 2.5) << endl; // double 版本

    cout << "\n模板编译两阶段:\n";
    cout << "  1. 定义时: 检查模板本身的语法（与 T 无关的部分）\n";
    cout << "  2. 实例化时: 替换 T 为具体类型，检查依赖 T 的表达式\n";
    cout << "文档示例（注释掉——非依赖错误在定义期就报错，无法放进可编译文件）:\n";
    // template<typename T> void foo(T x) {
    //     x.bar();      // 定义时不报错（T 是什么还不知道，依赖 T）
    //     int a = "hi"; // 定义时立即报错（与 T 无关的语法错误）
    // }
    // 只有 foo(myObj) 时才检查 myObj 是否有 bar() 方法
    cout << "特化表: 实例化时先查找匹配的特化版本，有则用特化，无则用通用模板。\n";
}

// 16.8.2 STL容器的内存布局
static void case_16_8_2() {
    std::cout << "\n===== 16.8.2 STL容器的内存布局 =====\n";
    using namespace std;

    // vector 简化模型 = 3 个指针（文档的模板类改名 VecModel，避免与 std::vector 冲突）
    cout << "sizeof(VecModel<int>) = " << sizeof(VecModel<int>)
         << " 字节（3 个指针）" << endl;
    cout << "sizeof(std::vector<int>) = " << sizeof(vector<int>)
         << " 字节（同为 3 个指针的句柄结构）" << endl;

    // 演示 vector 的三段式结构：size / capacity 与堆上连续内存
    vector<int> v = {1, 2, 3, 4, 5};
    cout << "\n初始: size=" << v.size() << ", capacity=" << v.capacity()
         << "（堆上连续内存，容量 8 时尾后有 3 个空位）" << endl;
    size_t before = v.capacity();
    v.push_back(6);
    v.push_back(7);
    v.push_back(8);
    cout << "填满后: size=" << v.size() << ", capacity=" << v.capacity() << endl;
    v.push_back(9);
    cout << "再 push 一个触发扩容: size=" << v.size()
         << ", capacity=" << v.capacity()
         << "（容量翻倍，重新分配并搬移元素）" << endl;
    (void)before;

    cout << "\nlist<T> 是双向链表——每个元素独立分配，缓存不友好但 O(1) 插删；\n";
    cout << "unordered_map<K,V> 是哈希表——内部是 bucket 数组 + 链表。\n";
}

// 16.8.3 迭代器失效问题
static void case_16_8_3() {
    std::cout << "\n===== 16.8.3 迭代器失效问题 =====\n";
    using namespace std;

    cout << "--- 危险写法（文档原代码，注释掉以免未定义行为/崩溃）---\n";
    // vector<int> v = {1,2,3};
    // auto it = v.begin();  // it 指向旧内存
    // v.push_back(4);       // 触发扩容：分配新内存、拷贝元素、释放旧内存
    // cout << *it;          // 未定义行为！it 仍指向已释放的旧内存
    cout << "push_back 可能触发扩容（分配新内存→拷贝→释放旧内存），\n";
    cout << "扩容前拿到的迭代器/指针全部失效，解引用是未定义行为。\n\n";

    cout << "--- 安全演示：观察扩容导致的重新分配 ---\n";
    vector<int> v = {1, 2, 3};
    cout << "插入前: capacity=" << v.capacity() << endl;
    v.push_back(4);
    cout << "插入后: capacity=" << v.capacity()
         << "（容量变化即发生了重新分配，旧迭代器已失效）" << endl;
    cout << "安全做法: 扩容后重新获取 begin()；或提前 reserve 避免扩容。\n\n";

    cout << "各容器迭代器失效规则:\n";
    cout << "  vector        插入: 扩容全失效/插入点后失效; 删除: 删除点及之后失效\n";
    cout << "  deque         头尾插入不失效; 删除中间全失效\n";
    cout << "  list          插入不失效; 只有被删元素的迭代器失效\n";
    cout << "  map/set       插入不失效; 只有被删元素失效\n";
    cout << "  unordered_map rehash 时全失效; 删除只失效被删元素\n";
}

// 16.9.1 训练题1：实现通用的查找和过滤函数
static void case_16_9_1() {
    std::cout << "\n===== 16.9.1 训练题1：通用查找和过滤函数 =====\n";
    using namespace std;
    vector<int> nums = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

    // 过滤偶数
    auto evens = ch16Filter(nums, [](int n) { return n % 2 == 0; });
    cout << "偶数: ";
    for (int n : evens) cout << n << " ";
    cout << endl;

    // 平方变换
    auto squares = ch16TransformAll(nums, [](int n) { return n * n; });
    cout << "平方: ";
    for (int n : squares) cout << n << " ";
    cout << endl;

    // 字符串操作
    vector<string> words = {"hello", "world", "c++", "template"};
    auto long_words = ch16Filter(
        words, [](const string& s) { return s.size() > 4; });
    auto upper = ch16TransformAll(words, [](const string& s) {
        string u = s;
        transform(u.begin(), u.end(), u.begin(), ::toupper);
        return u;
    });

    cout << "长单词: ";
    for (const auto& w : long_words) cout << w << " ";
    cout << "\n大写: ";
    for (const auto& w : upper) cout << w << " ";
    cout << endl;

    cout << "练习重点: 函数模板+Lambda 泛型算法、decltype 推导返回类型。\n";
}

// 16.9.2 训练题2：实现简易的模板容器
static void case_16_9_2() {
    std::cout << "\n===== 16.9.2 训练题2：简易模板容器 FixedArray =====\n";
    using namespace std;
    FixedArray<int, 5> arr;
    for (int i = 0; i < 5; ++i) arr.push_back(i * 10);

    // range-for遍历
    cout << "int数组: ";
    for (int val : arr) cout << val << " ";
    cout << endl;

    // 越界与满容的异常路径（文档定义了这些异常，这里安全地演示触发与捕获）
    try {
        arr.push_back(60);  // 数组已满
    } catch (const overflow_error& e) {
        cout << "捕获异常: " << e.what() << endl;
    }
    try {
        cout << "arr[99]: " << arr[99] << endl;  // 越界
    } catch (const out_of_range& e) {
        cout << "捕获异常: " << e.what() << endl;
    }

    // 不同类型实例化
    FixedArray<string, 3> names;
    names.push_back("Alice");
    names.push_back("Bob");
    cout << "string数组: ";
    for (const auto& name : names) cout << name << " ";
    cout << endl;

    cout << "练习重点: 类模板+非类型模板参数、begin/end 支持 range-for、\n";
    cout << "编译期确定大小避免动态分配。\n";
}

// ----------------------------------------------------------------------------
// main：交互菜单
// ----------------------------------------------------------------------------

struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"16.1.3", "函数模板示例（swap/max）", case_16_1_3},
    {"16.1.4", "多类型参数函数模板", case_16_1_4},
    {"16.1.5", "显式指定模板参数", case_16_1_5},
    {"16.1.6", "函数模板的特化", case_16_1_6},
    {"16.1.7", "函数模板与重载", case_16_1_7},
    {"16.1.8", "综合案例：通用工具库", case_16_1_8},
    {"16.2.3", "类模板示例 Box", case_16_2_3},
    {"16.2.4", "多类型参数类模板 Pair", case_16_2_4},
    {"16.2.5", "类模板的特化", case_16_2_5},
    {"16.2.6", "类模板默认模板参数", case_16_2_6},
    {"16.2.7", "类模板嵌套", case_16_2_7},
    {"16.3.6", "综合案例：学生成绩管理系统", case_16_3_6},
    {"16.4.1", "非修改序列算法 find/count/for_each", case_16_4_1},
    {"16.4.2", "修改序列算法 copy/fill/transform", case_16_4_2},
    {"16.4.3", "排序算法 sort/stable_sort/partial_sort", case_16_4_3},
    {"16.4.4", "查找算法 binary_search/lower_bound/upper_bound", case_16_4_4},
    {"16.4.5", "数值算法 accumulate/inner_product", case_16_4_5},
    {"16.4.7", "综合案例：数据处理流水线", case_16_4_7},
    {"16.8.1", "模板的编译期展开", case_16_8_1},
    {"16.8.2", "STL容器的内存布局", case_16_8_2},
    {"16.8.3", "迭代器失效问题（安全演示）", case_16_8_3},
    {"16.9.1", "训练题1：通用查找和过滤函数", case_16_9_1},
    {"16.9.2", "训练题2：简易模板容器", case_16_9_2},
};

static void printMenu() {
    std::cout << "\n========== 第 16 章 STL 模板 案例菜单 ==========\n";
    for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
        std::cout << "  [" << i + 1 << "] " << kCases[i].id << "  "
                  << kCases[i].title << "\n";
    }
    std::cout << "输入编号/序号运行案例，a=全部运行, q=退出: \n";
}

int main(int argc, char** argv) {
    // 1) 有命令行参数：把 argv[1] 与 kCases[].id 做前缀匹配，命中即运行该案例
    if (argc > 1) {
        std::string arg = argv[1];
        for (const auto& c : kCases) {
            if (arg == c.id ||
                (arg.size() >= 1 && std::string(c.id).rfind(arg, 0) == 0)) {
                std::cout << "---------- 案例 " << c.id << " " << c.title
                          << " ----------\n";
                c.fn();
                return 0;
            }
        }
        std::cout << "未找到匹配 \"" << arg << "\" 的案例。可用案例:\n";
        printMenu();
        return 1;
    }

    // 2) 无参数：交互菜单
    printMenu();
    std::string line;
    while (std::cout << "> ", std::getline(std::cin, line)) {
        if (line == "q") break;
        if (line == "a") {
            for (const auto& c : kCases) {
                std::cout << "---------- 案例 " << c.id << " " << c.title
                          << " ----------\n";
                c.fn();
            }
            std::cout << "全部案例运行完毕。\n";
            printMenu();
            continue;
        }
        bool matched = false;
        if (!line.empty()) {
            // 支持序号或 id（含前缀）匹配
            for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
                std::string idx = std::to_string(i + 1);
                if (line == idx || line == kCases[i].id ||
                    std::string(kCases[i].id).rfind(line, 0) == 0) {
                    std::cout << "---------- 案例 " << kCases[i].id << " "
                              << kCases[i].title << " ----------\n";
                    kCases[i].fn();
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            std::cout << "无效输入。\n";
            printMenu();
        }
    }
    std::cout << "再见。\n";
    return 0;
}
