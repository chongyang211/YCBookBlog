/*
 * ============================================================================
 * 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/13.IO和文件.md
 * 章节标题: 第 13 章 C++ IO和文件
 * 编译命令: clang++ -std=c++20 -Wall ch13_io_and_files.cpp -o ch13
 * 用法说明:
 *   ./ch13          进交互菜单（输入案例编号或序号运行，a 全部运行，q 退出）
 *   ./ch13 13.3     直接跑指定案例（精确匹配 id；也支持前缀匹配，如 13.2
 *                   会依次运行所有以 13.2 开头的案例）
 *
 * 说明:
 *   - 所有文件读写案例的临时文件都放在系统临时目录下的独立子目录
 *     (temp_directory_path()/ch13_demo_xxx/)，案例结束前删除，不污染工程目录。
 *   - 文档中需要键盘输入(cin)的示例已改为硬编码/istringstream 模拟输入，
 *     保证案例不等待 stdin。
 *   - 文档"11.X 现代IO增补"小节（编号沿用文档原文）一并收录。
 * ============================================================================
 */
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <filesystem>
#if defined(__cpp_lib_format)
#include <format>
#endif
#if defined(__cpp_lib_print)
#include <print>
#endif

// ============================================================
// 文件级共享辅助函数（static + ch13_ 前缀，仅本文件使用）
// ============================================================

// 在系统临时目录下创建独立子目录，返回路径
static std::filesystem::path ch13_make_temp_dir(const char* tag) {
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / ("ch13_demo_" + std::string(tag));
    std::error_code ec;
    fs::remove_all(dir, ec);               // 先清理可能的残留
    fs::create_directories(dir, ec);
    if (ec) {
        std::cerr << "创建临时目录失败: " << ec.message() << std::endl;
    }
    return dir;
}

// 案例结束前删除临时目录
static void ch13_cleanup(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

// ============================================================
// 案例函数
// ============================================================

// 13.1.3 标准输出流cout
static void case_13_1_3() {
    std::cout << "\n===== 13.1.3 标准输出流cout =====\n";
    int number = 42;
    double pi = 3.14159;
    std::string message = "Hello, world!";

    std::cout << "This is a number: " << number << std::endl;
    std::cout << "This is pi: " << pi << std::endl;
    std::cout << "This is a message: " << message << std::endl;
}

// 13.1.4 标准输入流cin（改编：用 istringstream 模拟输入，避免等待 stdin）
static void case_13_1_4() {
    std::cout << "\n===== 13.1.4 标准输入流cin =====\n";
    std::cout << "文档原示例使用 std::cin 从键盘读取；案例要求不等待用户输入，\n"
                 "这里改用 std::istringstream 模拟一行键盘输入，其余逻辑与文档一致。\n";
    // 文档原示例（已注释，如需真实交互可还原）：
    // std::cout << "Enter a number: ";  std::cin >> number;
    // std::cout << "Enter the value of pi: ";  std::cin >> pi;
    // std::cin.ignore();  std::getline(std::cin, message);
    std::istringstream simulatedInput("42\n3.14159\nhello world from cin\n");
    int number = 0;
    double pi = 0.0;
    std::string message;

    std::cout << "Enter a number: ";
    simulatedInput >> number;
    std::cout << number << std::endl;

    std::cout << "Enter the value of pi: ";
    simulatedInput >> pi;
    std::cout << pi << std::endl;

    std::cout << "Enter a message: ";
    simulatedInput.ignore();  // 忽略之前的换行符
    std::getline(simulatedInput, message);
    std::cout << message << std::endl;

    std::cout << "You entered: " << number << ", " << pi << ", " << message << std::endl;
}

// 13.1.5 标准错误流cerr
static void case_13_1_5() {
    std::cout << "\n===== 13.1.5 标准错误流cerr =====\n";
    int dividend = 10;
    int divisor = 0;

    if (divisor == 0) {
        std::cerr << "Error: Division by zero!" << std::endl;
    } else {
        int result = dividend / divisor;
        std::cout << "Result: " << result << std::endl;
    }
}

// 13.1.6 标准日志流clog
static void case_13_1_6() {
    std::cout << "\n===== 13.1.6 标准日志流clog =====\n";
    int value = 42;
    std::clog << "This is a log message: " << value << std::endl;
}

// 13.1.7 综合案例与思考
static void case_13_1_7() {
    std::cout << "\n===== 13.1.7 综合案例与思考 =====\n";
    using namespace std;

    // 1. cout 格式化输出
    cout << "=== cout 格式化 ===" << endl;
    double pi = 3.14159265358979;
    cout << "默认: " << pi << endl;
    cout << "精度3: " << fixed << setprecision(3) << pi << endl;
    cout << "科学: " << scientific << pi << endl;
    cout << "十六进制: " << hex << 255 << " 八进制: " << oct << 255 << dec << endl;
    cout << "对齐: [" << setw(15) << left << "左对齐" << "]" << endl;
    cout << "对齐: [" << setw(15) << right << "右对齐" << "]" << endl;

    // 2. cin 输入处理（文档即注释掉的模拟，保持一致）
    cout << "\n=== cin 输入 ===" << endl;
    cout << "请输入姓名和年龄: " << endl;
    cout << "(文档中此处为模拟输入，未真正读取 cin)" << endl;

    // 3. cerr vs clog
    cout << "\n=== cerr vs clog ===" << endl;
    cerr << "错误: 无缓冲，立即输出" << endl;
    clog << "日志: 有缓冲，适合日志记录" << endl;

    // 4. stringstream（字符串流）
    cout << "\n=== stringstream ===" << endl;
    stringstream ss;
    ss << "商品:" << "苹果" << " 价格:" << fixed << setprecision(2) << 5.5;
    string result = ss.str();
    cout << result << endl;

    // 字符串解析
    string data = "张三 25 90.5";
    istringstream iss(data);
    string parseName;
    int parseAge = 0;
    double parseScore = 0.0;
    iss >> parseName >> parseAge >> parseScore;
    cout << "解析: " << parseName << " " << parseAge << "岁 " << parseScore << "分" << endl;
}

// 13.2.4 文本文件写
static void case_13_2_4() {
    std::cout << "\n===== 13.2.4 文本文件写 =====\n";
    using namespace std;
    // 文档写到当前目录 "2_4.txt"，这里改到临时目录（见文件头说明）
    std::filesystem::path dir = ch13_make_temp_dir("13_2_4");
    std::filesystem::path filePath = dir / "2_4.txt";

    ofstream ofs;
    ofs.open(filePath, ios::out);
    if (!ofs.is_open()) {
        cerr << "文件打开失败: " << filePath << endl;
        ch13_cleanup(dir);
        return;
    }
    ofs << "姓名：张三" << endl;
    ofs << "性别：男" << endl;
    ofs << "年龄：18" << endl;
    ofs.close();
    cout << "已写入: " << filePath << endl;

    ch13_cleanup(dir);
}

// 13.2.5 文本文件读（四种方式，先写入测试文件再读）
static void case_13_2_5() {
    std::cout << "\n===== 13.2.5 文本文件读 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_2_5");
    std::filesystem::path filePath = dir / "text.txt";

    // 文档读取 "text.txt"；为保证案例独立可运行，先写入测试内容
    {
        ofstream ofs(filePath, ios::out);
        ofs << "hello world" << endl;
        ofs << "second line" << endl;
        ofs.close();
    }

    ifstream ifs;
    ifs.open(filePath, ios::in);
    if (!ifs.is_open()) {
        cout << "文件打开失败" << endl;
        ch13_cleanup(dir);
        return;
    }

    // 第一种方式：>> 逐词读取
    cout << "--- 第一种方式: ifs >> buf ---" << endl;
    {
        ifstream ifs1(filePath, ios::in);
        char buf[1024] = {0};
        while (ifs1 >> buf) {
            cout << buf << endl;
        }
    }

    // 第二种方式：ifs.getline
    cout << "--- 第二种方式: ifs.getline(buf, sizeof(buf)) ---" << endl;
    {
        ifstream ifs2(filePath, ios::in);
        char buf[1024] = {0};
        while (ifs2.getline(buf, sizeof(buf))) {
            cout << buf << endl;
        }
    }

    // 第三种方式：getline(ifs, buf)
    cout << "--- 第三种方式: getline(ifs, buf) ---" << endl;
    {
        ifstream ifs3(filePath, ios::in);
        string buf;
        while (getline(ifs3, buf)) {
            cout << buf << endl;
        }
    }

    // 第四种方式：ifs.get()
    cout << "--- 第四种方式: ifs.get() 逐字符 ---" << endl;
    {
        ifstream ifs4(filePath, ios::in);
        char c;
        while ((c = static_cast<char>(ifs4.get())) != EOF) {
            cout << c;
        }
        cout << endl;
    }

    ifs.close();
    ch13_cleanup(dir);
}

// 13.2.6 文本文件读和写
static void case_13_2_6() {
    std::cout << "\n===== 13.2.6 文本文件读和写 =====\n";
    std::filesystem::path dir = ch13_make_temp_dir("13_2_6");
    std::filesystem::path filePath = dir / "example.txt";

    // 文档在当前目录读写 "example.txt"，这里改到临时目录
    // 为让读出内容非空，先预置一行（文档假设文件已有内容）
    {
        std::ofstream pre(filePath, std::ios::out);
        pre << "Initial line before appending." << std::endl;
    }

    std::fstream file(filePath, std::ios::in | std::ios::out | std::ios::app);
    if (!file.is_open()) {
        std::cerr << "Failed to open file!" << std::endl;
        ch13_cleanup(dir);
        return;
    }

    // 写入数据
    file << "Appending a new line to the file." << std::endl;

    // 将文件指针移动到文件开头
    file.seekg(0, std::ios::beg);

    // 读取文件内容
    std::string line;
    while (std::getline(file, line)) {
        std::cout << line << std::endl;
    }

    file.close();
    ch13_cleanup(dir);
}

// 13.2.7 二进制文件写
static void case_13_2_7() {
    std::cout << "\n===== 13.2.7 二进制文件写 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_2_7");
    std::filesystem::path filePath = dir / "person.txt";

    class Person {
    public:
        char name[64];
        int age;
    };

    // 1、包含头文件  2、创建输出流对象  3、打开文件
    ofstream ofs(filePath, ios::out | ios::binary);
    if (!ofs.is_open()) {
        cout << "文件打开失败" << endl;
        ch13_cleanup(dir);
        return;
    }
    Person p = {"张三", 18};
    // 4、写文件：二进制方式 write((const char*)&p, sizeof(p))
    ofs.write(reinterpret_cast<const char*>(&p), sizeof(p));
    // 5、关闭文件
    ofs.close();
    cout << "已二进制写入 Person 到: " << filePath << " (" << sizeof(p) << " 字节)" << endl;

    ch13_cleanup(dir);
}

// 13.2.8 二进制文件读（文档依赖 13.2.7 写出的文件；为独立可运行先自行写入）
static void case_13_2_8() {
    std::cout << "\n===== 13.2.8 二进制文件读 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_2_8");
    std::filesystem::path filePath = dir / "person.txt";

    class Person {
    public:
        char name[64];
        int age;
    };

    // 文档读取 13.2.7 写出的 "person.txt"；为保证案例独立，先写入同样的数据
    {
        ofstream ofs(filePath, ios::out | ios::binary);
        Person p = {"张三", 18};
        ofs.write(reinterpret_cast<const char*>(&p), sizeof(p));
    }

    // 2、创建输入流对象
    ifstream ifs(filePath, ios::in | ios::binary);
    if (!ifs.is_open()) {
        cout << "文件打开失败" << endl;
        ch13_cleanup(dir);
        return;
    }
    // 4、读文件：二进制方式 read((char*)&p, sizeof(p))
    Person p = {};
    ifs.read(reinterpret_cast<char*>(&p), sizeof(p));
    // 5、关闭文件
    ifs.close();
    cout << "姓名： " << p.name << " 年龄： " << p.age << endl;

    ch13_cleanup(dir);
}

// 13.2.9 综合案例与思考
static void case_13_2_9() {
    std::cout << "\n===== 13.2.9 综合案例与思考 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_2_9");
    // 文档在当前目录写 students.txt / students.bin，这里改到临时目录
    std::filesystem::path txtPath = dir / "students.txt";
    std::filesystem::path binPath = dir / "students.bin";

    struct StudentRecord {
        char name[32];
        int age;
        double score;
    };

    try {
        // 1. 文本文件写入
        cout << "=== 文本写入 ===" << endl;
        {
            ofstream ofs(txtPath, ios::out);
            if (!ofs) { cerr << "无法创建文件" << endl; throw runtime_error("无法创建文件"); }
            ofs << "姓名 年龄 成绩" << endl;
            ofs << "张三 20 92.5" << endl;
            ofs << "李四 21 88.0" << endl;
            ofs << "王五 19 95.5" << endl;
            ofs.close();
            cout << "文本文件写入完成" << endl;
        }

        // 2. 文本文件读取
        cout << "\n=== 文本读取 ===" << endl;
        {
            ifstream ifs(txtPath, ios::in);
            if (!ifs.is_open()) { cerr << "文件打开失败" << endl; throw runtime_error("文件打开失败"); }
            string line;
            while (getline(ifs, line)) {
                cout << "  " << line << endl;
            }
            ifs.close();
        }

        // 3. 二进制写入
        cout << "\n=== 二进制写入 ===" << endl;
        {
            StudentRecord records[] = {
                {"张三", 20, 92.5},
                {"李四", 21, 88.0}
            };
            ofstream ofs(binPath, ios::out | ios::binary);
            ofs.write(reinterpret_cast<const char*>(records), sizeof(records));
            ofs.close();
            cout << "二进制写入完成，大小: " << sizeof(records) << "字节" << endl;
        }

        // 4. 二进制读取
        cout << "\n=== 二进制读取 ===" << endl;
        {
            ifstream ifs(binPath, ios::in | ios::binary);
            StudentRecord r = {};
            while (ifs.read(reinterpret_cast<char*>(&r), sizeof(r))) {
                cout << "  " << r.name << " " << r.age << "岁 " << r.score << "分" << endl;
            }
            ifs.close();
        }

        // 5. 追加写入
        cout << "\n=== 追加写入 ===" << endl;
        {
            ofstream ofs(txtPath, ios::app);
            ofs << "赵六 22 91.0" << endl;
            ofs.close();
            cout << "追加成功" << endl;
        }

        // 追加后再次读取验证
        ifstream ifs(txtPath, ios::in);
        string line;
        cout << "追加后的文件内容:" << endl;
        while (getline(ifs, line)) {
            cout << "  " << line << endl;
        }
        ifs.close();
    } catch (const exception& e) {
        cerr << "案例异常: " << e.what() << endl;
    }

    ch13_cleanup(dir);
}

// 13.3.1 文件错误与状态
static void case_13_3_1() {
    std::cout << "\n===== 13.3.1 文件错误与状态 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_3_1");
    std::filesystem::path filePath = dir / "example.txt";
    // 文档读取 "example.txt"；为保证案例独立，先写入若干整数
    {
        ofstream ofs(filePath, ios::out);
        ofs << "1 2 3 4 5" << endl;
        ofs.close();
    }

    cout << "文件错误与状态" << endl;
    std::ifstream file(filePath);
    if (!file) {
        // 我们检测文件是否成功打开，如果打开失败，则输出错误信息并返回。
        std::cerr << "Failed to open the file." << std::endl;
        ch13_cleanup(dir);
        return;
    }
    int num = 0;
    // 使用 while 循环从文件中读取整数，并检测读取操作是否失败。
    while (file >> num) {
        if (file.fail()) {
            std::cerr << "Error reading the file." << std::endl;
            file.clear();  // 清除错误状态标志
            break;
        }
        std::cout << num << " ";
    }
    if (file.eof()) {
        // 最后，我们检测是否到达文件末尾，并关闭文件。
        std::cout << std::endl << "End of file reached." << std::endl;
    }
    file.close();
    std::cerr << "file closed" << endl;  // 文档原文为 "file to close"，此处修正拼写并保持输出位置
    ch13_cleanup(dir);
}

// 13.3.2 文件的追加
static void case_13_3_2() {
    std::cout << "\n===== 13.3.2 文件的追加 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_3_2");
    std::filesystem::path filePath = dir / "yc.txt";

    cout << "文件的追加" << endl;
    std::ofstream file(filePath, std::ios::app);
    if (!file) {
        std::cerr << "Failed to open the file." << std::endl;
        ch13_cleanup(dir);
        return;
    }
    file << "This is a new line." << std::endl;
    file << "This is another line." << std::endl;
    file.close();

    // 文档随后用二进制方式把文本文件读成 int[5]，数值无实际业务含义，
    // 仅演示 read() 的用法（保留文档原逻辑并加注释说明）
    std::ifstream inFile(filePath, std::ios::binary | std::ios::in);
    if (inFile.is_open()) {
        int data[5] = {0};
        inFile.read(reinterpret_cast<char*>(data), sizeof(data));
        for (int i = 0; i < 5; i++) {
            std::cout << data[i] << " " << endl;
        }
        inFile.close();
        std::cout << std::endl << "Binary file read successfully." << std::endl;
        cout << "(注: 上面是把文本文件按二进制读成 int 的演示，数值本身无意义)" << endl;
    } else {
        std::cout << "Failed to open the file for reading." << std::endl;
    }

    // 再以文本方式读回，验证追加内容（补充说明）
    std::ifstream check(filePath, std::ios::in);
    string line;
    cout << "--- 文本方式读回 ---" << endl;
    while (getline(check, line)) {
        cout << line << endl;
    }
    check.close();

    ch13_cleanup(dir);
}

// 13.3.3 文件结尾的判断
static void case_13_3_3() {
    std::cout << "\n===== 13.3.3 文件结尾的判断 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_3_3");
    std::filesystem::path filePath = dir / "yc.txt";
    // 文档读取 "yc.txt"；为保证案例独立，先写入测试内容
    {
        ofstream ofs(filePath, ios::out);
        ofs << "first line" << endl;
        ofs << "second line" << endl;
        ofs.close();
    }

    cout << "文件结尾的判断" << endl;
    std::ifstream file(filePath);
    if (!file) {
        // 首先检测文件是否成功打开，如果打开失败，则输出错误信息并返回。
        std::cerr << "Failed to open the file." << std::endl;
        ch13_cleanup(dir);
        return;
    }
    std::string line;
    // 使用 std::getline() 从文件中逐行读取数据，并将每行数据输出到控制台。
    while (std::getline(file, line)) {
        std::cout << line << std::endl;
    }
    if (file.eof()) {
        // 使用 eof() 检测是否已到达结尾。
        std::cout << "End of file reached." << std::endl;
    }
    file.close();
    ch13_cleanup(dir);
}

// 13.3.4 在指定位置读/写文件
static void case_13_3_4() {
    std::cout << "\n===== 13.3.4 在指定位置读/写文件 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_3_4");
    std::filesystem::path filePath = dir / "yc.txt";
    // 文档操作已有的 "yc.txt"；为保证案例独立，先写入足够长度的内容
    {
        ofstream ofs(filePath, ios::out);
        ofs << "HelloWorldFileForSeekTest";
        ofs.close();
    }

    cout << "在指定位置读/写文件" << endl;
    std::fstream file(filePath, std::ios::in | std::ios::out);
    if (!file) {
        std::cerr << "Failed to open the file." << std::endl;
        ch13_cleanup(dir);
        return;
    }
    cout << "修改前的文件内容" << endl;
    string buf;
    while (getline(file, buf)) {
        cout << buf << endl;
    }
    file.clear();  // getline 读到末尾会置 eof/fail 位，先清除才能继续读写

    // 在指定位置读取文件
    file.seekg(5, std::ios::beg);  // 从文件开头偏移5个字节
    char ch = '\0';
    file >> ch;
    std::cout << "Character at position 5: " << ch << std::endl;

    // 在指定位置写入文件
    file.seekp(10, std::ios::beg);  // 从文件开头偏移10个字节
    file << "XYZ";

    file.close();

    // 读回验证（补充，便于观察覆盖效果）
    ifstream verify(filePath, ios::in);
    string after;
    getline(verify, after);
    verify.close();
    cout << "修改后的文件内容: " << after << endl;
    ch13_cleanup(dir);
}

// 13.3.5 综合案例与思考
static void case_13_3_5() {
    std::cout << "\n===== 13.3.5 综合案例与思考 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_3_5");
    // 文档在当前目录创建 "seektest.txt"，这里改到临时目录
    std::filesystem::path filePath = dir / "seektest.txt";

    try {
        // 创建测试文件
        {
            ofstream ofs(filePath);
            ofs << "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
            ofs.close();
        }

        fstream file(filePath, ios::in | ios::out);
        if (!file) { cerr << "打开失败" << endl; throw runtime_error("打开失败"); }

        // 1. seekg：设置读位置
        cout << "=== seekg 读取位置 ===" << endl;
        file.seekg(10, ios::beg);  // 从头偏移10
        char ch = '\0';
        file.get(ch);
        cout << "位置10的字符: " << ch << endl;  // K

        file.seekg(-5, ios::end);  // 从尾往前5
        file.get(ch);
        cout << "倒数第5个: " << ch << endl;     // V

        // 2. tellg：获取当前读位置
        cout << "\n当前读位置: " << file.tellg() << endl;

        // 3. seekp：设置写位置
        cout << "\n=== seekp 写入位置 ===" << endl;
        file.seekp(0, ios::beg);  // 回到开头
        file << "abc";            // 覆盖前3个字符

        // 4. 验证修改
        file.seekg(0, ios::beg);
        string content;
        getline(file, content);
        cout << "修改后: " << content << endl;  // abcDEFGHI...

        // 5. 判断文件结尾
        file.clear();  // 清除 eof 标志
        file.seekg(0, ios::beg);
        int charCount = 0;
        while (file.get(ch)) charCount++;
        cout << "\n文件总字符数: " << charCount << endl;
        cout << "是否到达末尾: " << (file.eof() ? "是" : "否") << endl;

        file.close();
    } catch (const exception& e) {
        cerr << "案例异常: " << e.what() << endl;
    }

    ch13_cleanup(dir);
}

// 13.4.1 检查文件状态
static void case_13_4_1() {
    std::cout << "\n===== 13.4.1 检查文件状态 =====\n";
    std::filesystem::path dir = ch13_make_temp_dir("13_4_1");
    std::filesystem::path missing = dir / "nonexistent.txt";
    // 文档打开 "nonexistent.txt" 演示打开失败的处理；指向临时目录下的不存在文件
    std::ifstream inFile(missing);
    if (!inFile) {
        std::cerr << "Failed to open file!\n";
    } else {
        std::cout << "意外打开成功(不应发生)\n";
        inFile.close();
    }
    ch13_cleanup(dir);
}

// 13.4.2 异常处理
static void case_13_4_2() {
    std::cout << "\n===== 13.4.2 异常处理 =====\n";
    std::filesystem::path dir = ch13_make_temp_dir("13_4_2");
    std::filesystem::path missing = dir / "nonexistent.txt";
    std::ifstream inFile;
    inFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    try {
        inFile.open(missing);
        inFile.close();  // 正常时才走到这里
    } catch (const std::ifstream::failure& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }
    ch13_cleanup(dir);
}

// 13.4.3 综合案例与思考
static void case_13_4_3() {
    std::cout << "\n===== 13.4.3 综合案例与思考 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_4_3");
    // 文档使用 "不存在的文件.txt"，这里指向临时目录下的不存在文件
    std::filesystem::path missing = dir / "不存在的文件.txt";

    auto robustFileRead = [&](const string& filename) {
        ifstream file;
        // 方式1：手动检查状态
        file.open(filename);
        if (!file) {
            cerr << "[手动] 无法打开: " << filename << endl;
            return;
        }
        string line;
        while (getline(file, line)) {
            if (file.bad()) {
                cerr << "严重IO错误！" << endl;
                break;
            }
            cout << line << endl;
        }
        // 检查结束原因
        if (file.eof()) cout << "-- 正常读完 --" << endl;
        else if (file.fail()) cout << "-- 读取失败 --" << endl;
        file.close();
    };

    auto exceptionFileRead = [&](const string& filename) {
        ifstream file;
        // 方式2：启用异常
        file.exceptions(ifstream::failbit | ifstream::badbit);
        try {
            file.open(filename);
            string line;
            // 注意：eof 不会触发异常，所以先关闭 failbit
            file.exceptions(ifstream::badbit);
            while (getline(file, line)) {
                cout << line << endl;
            }
            cout << "-- 正常读完 --" << endl;
        } catch (const ifstream::failure& e) {
            cerr << "[异常] " << e.what() << endl;
        }
    };

    cout << "=== 手动状态检查 ===" << endl;
    robustFileRead(missing.string());

    cout << "\n=== 异常处理方式 ===" << endl;
    exceptionFileRead(missing.string());

    ch13_cleanup(dir);
}

// 13.5.1 键盘输入写文本文件（改编：用 istringstream 模拟键盘输入）
static void case_13_5_1() {
    std::cout << "\n===== 13.5.1 键盘输入写文本文件 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_5_1");
    std::filesystem::path filePath = dir / "yc.txt";

    // 文档原示例用 cin.getline / cin >> 读取键盘输入；案例要求不等待 stdin，
    // 这里用 istringstream 模拟键盘输入（内容硬编码），写入文件的逻辑与文档一致。
    istringstream keyboard("杨充\n18\nCpp入门到精通\n");

    ofstream ofs;
    ofs.open(filePath, ios::out);
    if (!ofs.is_open()) {
        cerr << "文件打开失败" << endl;
        ch13_cleanup(dir);
        return;
    }

    // 第一步，从键盘获取数据
    string data;
    cout << "Writing to the file" << endl;
    cout << "Enter your name: ";
    getline(keyboard, data);      // 文档: cin.getline(data, 100)
    ofs << data << endl;
    cout << data << endl;

    cout << "Enter your age: ";
    keyboard >> data;
    keyboard.ignore();            // 文档: cin.ignore()
    ofs << data << endl;          // 再次向文件写入用户输入的数据
    cout << data << endl;

    cout << "Enter your book: ";
    keyboard >> data;
    keyboard.ignore();
    ofs << data << endl;
    cout << data << endl;

    ofs.close();

    // 读回验证（补充）
    ifstream check(filePath, ios::in);
    string line;
    cout << "--- 已写入文件内容 ---" << endl;
    while (getline(check, line)) {
        cout << line << endl;
    }
    check.close();
    ch13_cleanup(dir);
}

// 13.5.2 实现文件复制
static void case_13_5_2() {
    std::cout << "\n===== 13.5.2 实现文件复制 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_5_2");
    std::filesystem::path srcPath = dir / "yc.txt";
    std::filesystem::path dstPath = dir / "ycdoubi.txt";
    // 文档复制 "yc.txt" → "ycdoubi.txt"；为保证案例独立，先创建源文件
    {
        ofstream ofs(srcPath, ios::out);
        ofs << "file copy demo content" << endl;
        ofs.close();
    }

    // 使用 std::ifstream 打开源文件，std::ofstream 创建目标文件。
    // 使用 std::ios::binary 以二进制模式打开，确保正确复制文件内容。
    std::ifstream source_file(srcPath, std::ios::binary);
    std::ofstream destination_file(dstPath, std::ios::binary);
    if (!source_file) {
        std::cout << "无法打开源文件" << std::endl;
        ch13_cleanup(dir);
        return;
    }
    if (!destination_file) {
        std::cout << "无法创建目标文件" << std::endl;
        ch13_cleanup(dir);
        return;
    }
    char ch = '\0';
    // 使用 get 从源文件逐个字节读取，put 写入目标文件，直到源文件末尾。
    while (source_file.get(ch)) {
        destination_file.put(ch);
    }
    // 注意：逐字节复制简单但效率低；大文件建议缓冲区复制或 std::copy。
    source_file.close();
    destination_file.close();
    std::cout << "文件复制完成" << std::endl;

    // 验证复制结果（补充）
    ifstream check(dstPath, ios::in);
    string line;
    while (getline(check, line)) cout << "复制内容: " << line << endl;
    check.close();
    ch13_cleanup(dir);
}

// 13.6.1 流缓冲区机制（endl 与 '\n' 的性能差异）
static void case_13_6_1() {
    std::cout << "\n===== 13.6.1 流缓冲区机制 =====\n";
    using namespace std;
    cout << "三种缓冲模式: 全缓冲(文件流) / 行缓冲(cout接终端) / 无缓冲(cerr)" << endl;
    cout << "endl = '\\n' + flush；循环里频繁 endl 会产生大量 write() 系统调用" << endl;

    // 文档循环 10000 次；为避免刷屏，这里把输出量减少到 1000 次（原理相同）
    const int N = 1000;
    auto sink = [](const std::string&) {};

    auto t1 = chrono::high_resolution_clock::now();
    ostringstream oss1;  // 先写入字符串流再统计，避免 2000 行刷屏
    for (int i = 0; i < N; ++i) oss1 << i << endl;  // 慢：每次都刷新缓冲区
    auto t2 = chrono::high_resolution_clock::now();
    cout << "endl   循环" << N << "次: "
         << chrono::duration_cast<chrono::microseconds>(t2 - t1).count() << "us"
         << " (输出" << oss1.str().size() << "字节)" << endl;
    sink(oss1.str());

    t1 = chrono::high_resolution_clock::now();
    ostringstream oss2;
    for (int i = 0; i < N; ++i) oss2 << i << '\n';  // 快：只在缓冲区满时刷新
    t2 = chrono::high_resolution_clock::now();
    cout << "'\\n'   循环" << N << "次: "
         << chrono::duration_cast<chrono::microseconds>(t2 - t1).count() << "us"
         << " (输出" << oss2.str().size() << "字节)" << endl;
    sink(oss2.str());

    cout << "\n高性能IO技巧: ios::sync_with_stdio(false); cin.tie(nullptr); "
            "用 '\\n' 代替 endl；文件IO用大缓冲区 pubsetbuf" << endl;
}

// 13.7 训练题1：实现CSV文件读写器
static void case_13_7_1() {
    std::cout << "\n===== 13.7 训练题1：CSV文件读写器 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_7_1");
    std::filesystem::path csvPath = dir / "test.csv";

    // 文档写到当前目录 "test.csv"，这里改到临时目录
    class CsvWriter {
        ofstream file_;
        char delimiter_;
    public:
        CsvWriter(const string& path, char delim = ',')
            : file_(path), delimiter_(delim) {
            if (!file_) throw runtime_error("无法创建文件: " + path);
        }

        void writeRow(const vector<string>& row) {
            for (size_t i = 0; i < row.size(); ++i) {
                if (i > 0) file_ << delimiter_;
                // 如果包含分隔符或引号，用引号包裹
                if (row[i].find(delimiter_) != string::npos || row[i].find('"') != string::npos) {
                    file_ << '"';
                    for (char c : row[i]) {
                        if (c == '"') file_ << '"';  // 转义引号
                        file_ << c;
                    }
                    file_ << '"';
                } else {
                    file_ << row[i];
                }
            }
            file_ << '\n';
        }
    };

    class CsvReader {
        ifstream file_;
        char delimiter_;
    public:
        CsvReader(const string& path, char delim = ',')
            : file_(path), delimiter_(delim) {
            if (!file_) throw runtime_error("无法打开文件: " + path);
        }

        vector<vector<string>> readAll() {
            vector<vector<string>> data;
            string line;
            while (getline(file_, line)) {
                vector<string> row;
                stringstream ss(line);
                string cell;
                while (getline(ss, cell, delimiter_)) {
                    row.push_back(cell);
                }
                data.push_back(row);
            }
            return data;
        }
    };

    try {
        // 写CSV
        CsvWriter writer(csvPath.string());
        writer.writeRow({"姓名", "年龄", "城市"});
        writer.writeRow({"张三", "25", "北京"});
        writer.writeRow({"李四", "30", "上海"});
        writer.writeRow({"王五", "28", "深圳"});
        cout << "CSV写入完成" << endl;

        // 读CSV
        CsvReader reader(csvPath.string());
        auto data = reader.readAll();
        for (const auto& row : data) {
            for (const auto& cell : row) cout << cell << "\t";
            cout << endl;
        }
    } catch (const runtime_error& e) {
        cout << "捕获异常: " << e.what() << endl;
    }
    cout << "练习重点：ofstream/ifstream的RAII管理、stringstream解析、文件异常处理" << endl;

    ch13_cleanup(dir);
}

// 13.7 训练题2：高性能文件复制
static void case_13_7_2() {
    std::cout << "\n===== 13.7 训练题2：高性能文件复制 =====\n";
    using namespace std;
    std::filesystem::path dir = ch13_make_temp_dir("13_7_2");
    std::filesystem::path srcPath = dir / "big_file.dat";
    std::filesystem::path dstPath = dir / "copy.dat";

    auto copyFile = [&](const string& src, const string& dst, size_t bufSize = 8192) {
        ifstream in(src, ios::binary);
        ofstream out(dst, ios::binary);
        if (!in) throw runtime_error("无法打开: " + src);
        if (!out) throw runtime_error("无法创建: " + dst);

        // 设置自定义缓冲区
        vector<char> buf(bufSize);
        while (in.read(buf.data(), static_cast<std::streamsize>(bufSize)) || in.gcount() > 0) {
            out.write(buf.data(), in.gcount());
        }
    };

    try {
        // 创建测试文件（文档为 10MB，这里保持一致）
        {
            ofstream f(srcPath, ios::binary);
            vector<char> data(1024 * 1024, 'A');  // 1MB
            for (int i = 0; i < 10; ++i) f.write(data.data(), static_cast<std::streamsize>(data.size()));
        }
        cout << "测试文件已创建(10MB)" << endl;

        // 不同缓冲区大小对比
        for (size_t bs : {1024, 8192, 65536, 1048576}) {
            auto start = chrono::high_resolution_clock::now();
            copyFile(srcPath.string(), dstPath.string(), bs);
            auto end = chrono::high_resolution_clock::now();
            auto ms = chrono::duration_cast<chrono::milliseconds>(end - start).count();
            cout << "缓冲区" << bs << "字节: " << ms << "ms" << endl;
        }
    } catch (const runtime_error& e) {
        cout << "捕获异常: " << e.what() << endl;
    }
    cout << "练习重点：二进制文件读写、缓冲区大小对性能的影响、gcount()处理最后不满的块" << endl;

    ch13_cleanup(dir);
}

// 11.X.1 std::filesystem（C++17）：跨平台路径操作（编号沿用文档原文）
static void case_11X_1() {
    std::cout << "\n===== 11.X.1 std::filesystem 跨平台路径操作 =====\n";
    namespace fs = std::filesystem;
    // 文档示例操作 "data/log.txt" 与 "/var/log"；这里全部改到临时目录
    std::filesystem::path dir = ch13_make_temp_dir("11X_1");
    try {
        fs::path p = dir / "data" / "log.txt";
        fs::create_directories(p.parent_path());
        {
            std::ofstream f(p, std::ios::out);
            f << "log content";
        }
        if (fs::exists(p) && fs::is_regular_file(p)) {
            auto sz = fs::file_size(p);
            std::cout << p.stem().string() << " size=" << sz << "\n";
        }

        // 遍历目录（递归）
        std::cout << "--- 递归遍历临时目录 ---\n";
        for (auto& entry : fs::recursive_directory_iterator(dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".txt") {
                std::cout << "found: " << entry.path().filename().string() << "\n";
            }
        }

        // 创建目录、复制、删除
        fs::create_directories(dir / "a" / "b" / "c");
        fs::copy(p, dir / "dst.txt", fs::copy_options::overwrite_existing);
        std::cout << "copied to dst.txt, exists=" << fs::exists(dir / "dst.txt") << "\n";
        fs::remove_all(dir / "a");
        std::cout << "remove_all(a) 完成, 存在=" << fs::exists(dir / "a") << "\n";
    } catch (const fs::filesystem_error& e) {
        std::cout << "filesystem_error: " << e.what() << "\n";
    }
    // 告别：Windows 用 _mkdir、Linux 用 mkdir(...) 的平台分裂代码
    ch13_cleanup(dir);
}

// 11.X.2 std::format（C++20）：类型安全的格式化
static void case_11X_2() {
    std::cout << "\n===== 11.X.2 std::format 类型安全的格式化 =====\n";
#if defined(__cpp_lib_format)
    std::string s = std::format("user={} age={:>3} pi={:.2f}", "alice", 25, 3.14159);
    // 输出 "user=alice age= 25 pi=3.14"
    std::cout << s << std::endl;
    std::cout << "相比 printf: 类型安全 / 支持自定义类型 / 不会因 %d 误用而 UB" << std::endl;
#else
    std::cout << "当前标准库未启用 std::format（需较新 libc++），略过演示" << std::endl;
#endif
}

// 11.X.3 std::print（C++23）：直接打印
static void case_11X_3() {
    std::cout << "\n===== 11.X.3 std::print 直接打印 =====\n";
#if defined(__cpp_lib_print)
    std::string name = "world";
    std::print("hello {}\n", name);   // 比 cout 快、比 printf 安全
    int n = 7;
    std::println("count = {}", n);
#else
    std::cout << "当前编译标准为 C++20，<print> 需要 C++23；如需体验请用 "
                 "clang++ -std=c++23 编译本文件" << std::endl;
#endif
}

// 11.X.4 文件打开的 RAII 习惯
static void case_11X_4() {
    std::cout << "\n===== 11.X.4 文件打开的 RAII 习惯 =====\n";
    std::filesystem::path dir = ch13_make_temp_dir("11X_4");
    std::filesystem::path filePath = dir / "a.txt";
    {
        std::ofstream f(filePath);
        if (!f) {
            std::cout << "处理错误: 打开失败\n";
        } else {
            f << "raii demo line 1\n";
        }
        std::string dummy;  // 占位，与文档读取演示结构对应
        (void)dummy;
    }   // f 离开作用域自动 close —— 不需要手动 close()

    // 读回验证
    {
        std::ifstream f(filePath);
        if (!f) {
            std::cout << "处理错误: 读回失败\n";
        } else {
            std::string line;
            while (std::getline(f, line)) {
                std::cout << line << "\n";
            }
        }
    }   // 同样自动 close
    ch13_cleanup(dir);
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
    {"13.1.3", "标准输出流cout", case_13_1_3},
    {"13.1.4", "标准输入流cin(模拟输入)", case_13_1_4},
    {"13.1.5", "标准错误流cerr", case_13_1_5},
    {"13.1.6", "标准日志流clog", case_13_1_6},
    {"13.1.7", "综合案例：格式化/流/stringstream", case_13_1_7},
    {"13.2.4", "文本文件写", case_13_2_4},
    {"13.2.5", "文本文件读(四种方式)", case_13_2_5},
    {"13.2.6", "文本文件读和写(fstream)", case_13_2_6},
    {"13.2.7", "二进制文件写(write)", case_13_2_7},
    {"13.2.8", "二进制文件读(read)", case_13_2_8},
    {"13.2.9", "综合案例：文本/二进制/追加", case_13_2_9},
    {"13.3.1", "文件错误与状态", case_13_3_1},
    {"13.3.2", "文件的追加", case_13_3_2},
    {"13.3.3", "文件结尾的判断(eof)", case_13_3_3},
    {"13.3.4", "在指定位置读/写文件(seekg/seekp)", case_13_3_4},
    {"13.3.5", "综合案例：seekg/seekp/tellg", case_13_3_5},
    {"13.4.1", "检查文件状态", case_13_4_1},
    {"13.4.2", "文件流异常处理(exceptions)", case_13_4_2},
    {"13.4.3", "综合案例：手动检查 vs 异常", case_13_4_3},
    {"13.5.1", "键盘输入写文本文件(模拟输入)", case_13_5_1},
    {"13.5.2", "实现文件复制", case_13_5_2},
    {"13.6.1", "流缓冲区机制：endl vs \\n", case_13_6_1},
    {"13.7.1", "训练题1：CSV文件读写器", case_13_7_1},
    {"13.7.2", "训练题2：高性能文件复制", case_13_7_2},
    {"11.X.1", "增补：std::filesystem 路径操作", case_11X_1},
    {"11.X.2", "增补：std::format 类型安全格式化", case_11X_2},
    {"11.X.3", "增补：std::print(C++23)", case_11X_3},
    {"11.X.4", "增补：文件打开的 RAII 习惯", case_11X_4},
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
