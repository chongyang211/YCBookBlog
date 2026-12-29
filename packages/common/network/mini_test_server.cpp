// 通用网络库 —— 迷你测试服务器实现（仅供测试，不用于生产）

#include "network/mini_test_server.h"

// POSIX socket 四件套：字节序转换（htonl/ntohs）、sockaddr_in、socket API、close/shutdown
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

// chrono + thread 用于 /slow 慢响应模拟
#include <chrono>
#include <cstring>
#include <map>
#include <thread>

// 用 JSON 构造响应体，与业务层格式保持一致
#include "nlohmann/json.hpp"

namespace http {
namespace test {

namespace {

// 读取直到连接关闭或 \r\n\r\n（请求头结束），再按 Content-Length 读 body
// TCP 是字节流，没有"消息"边界（粘包问题），必须自己判断一次请求读完了没有：
// 先找头部结束标记，再根据 Content-Length 判断 body 是否到齐。
std::string ReadRequest(int fd) {
  // 累积收到的原始字节
  std::string buf;
  // 单次 recv 的临时缓冲
  char chunk[4096];
  while (true) {
    // 先检查已收到的数据里是否已含完整头部（以 \r\n\r\n 结尾）
    auto pos = buf.find("\r\n\r\n");
    if (pos != std::string::npos) {
      // 检查 body 是否读全
      std::string head = buf.substr(0, pos);
      size_t content_len = 0;
      // 头部键可能大小写不同，两种写法都找（测试服务器够用即可）
      size_t cl = head.find("Content-Length:");
      if (cl == std::string::npos) cl = head.find("content-length:");
      if (cl != std::string::npos) {
        // 从 "Content-Length:" 冒号之后取出数字
        content_len = static_cast<size_t>(std::stoul(head.substr(head.find(':', cl) + 1)));
      }
      // pos 指向 \r\n\r\n 首字节，头部共 4 字节，其后就是 body；
      // 收到的 body 字节数 >= Content-Length 即认为整条请求读完
      if (buf.size() - pos - 4 >= content_len) break;
    }
    // 头部或 body 未到齐：继续收一小段（recv 返回 0 为对端关闭，<0 出错）
    ssize_t n = ::recv(fd, chunk, sizeof(chunk), 0);
    if (n <= 0) break;
    buf.append(chunk, static_cast<size_t>(n));
  }
  return buf;
}

// 写 socket 直到全部写完（经典手法：处理 send 的"部分写"，一次可能只写出去一半）
void WriteAll(int fd, const std::string& data) {
  // 已发送字节数
  size_t sent = 0;
  while (sent < data.size()) {
    // 从 data.data() + sent 处继续写剩余部分
    ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, 0);
    // 对端关闭或出错：放弃剩余数据
    if (n <= 0) return;
    // 累加本轮实际写出的字节数
    sent += static_cast<size_t>(n);
  }
}

// 拼一个最小可用的 HTTP/1.1 响应报文并写出
void Respond(int fd, int status, const std::string& body) {
  // 状态行需要的短语：本服务器只出 200/500 两类（404 复用 500 短语不影响客户端）
  const char* reason = status == 200 ? "OK" : "Internal Server Error";
  // 报文结构：状态行 + 头部（类型/长度/短连接）+ 空行 + body；
  // Content-Length 必须准确，客户端靠它判断 body 结束
  std::string resp = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n" +
                     "Content-Type: application/json\r\n" +
                     "Content-Length: " + std::to_string(body.size()) + "\r\n" +
                     "Connection: close\r\n\r\n" + body;
  WriteAll(fd, resp);
}

// 解析 "k1=v1&k2=v2" 为 JSON 对象（值按原字符串返回，不做类型猜测）
nlohmann::json ParseQueryString(const std::string& qs) {
  // 结果对象
  nlohmann::json obj = nlohmann::json::object();
  // 当前解析起点
  size_t start = 0;
  while (start < qs.size()) {
    // 找下一个 & 分隔符；找不到则剩余整体就是最后一段
    size_t amp = qs.find('&', start);
    if (amp == std::string::npos) amp = qs.size();
    // 跳过空段（连续 &&）
    if (amp > start) {
      // 取出 "k=v" 一段
      std::string kv = qs.substr(start, amp - start);
      // 段内找 =，区分键值
      size_t eq = kv.find('=');
      if (eq == std::string::npos) {
        // 只有键没有 =：值为空串
        obj[kv] = "";
      } else {
        // 键值各自入对象
        obj[kv.substr(0, eq)] = kv.substr(eq + 1);
      }
    }
    // 移动到下一段起点
    start = amp + 1;
  }
  return obj;
}

}  // namespace

// 构造只记端口，资源在 Start 里创建（便于失败时用返回值表达）
MiniTestServer::MiniTestServer(int port) { port_ = port; }

// 析构兜底停服：即使调用方忘了 Stop 也不会泄漏线程与 socket
MiniTestServer::~MiniTestServer() { Stop(); }

// 启动：建 socket → 设 SO_REUSEADDR → bind → listen → 取实际端口 → 起服务线程
bool MiniTestServer::Start() {
  // 创建 TCP 监听 socket（AF_INET=IPv4，SOCK_STREAM=字节流）
  listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
  if (listen_fd_ < 0) return false;

  int opt = 1;
  // SO_REUSEADDR：测试频繁启停，避免上次的 TIME_WAIT 占住端口导致 bind 失败
  ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  // IPv4 地址结构，零初始化
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  // 只绑 127.0.0.1，外部连不进来
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  // 端口转网络字节序（大端）
  addr.sin_port = htons(static_cast<uint16_t>(port_));

  // bind：把地址绑到 socket；失败（端口被占等）直接报启动失败
  if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) return false;
  // listen：进入监听态，backlog=8 为等待队列长度（测试够用）
  if (::listen(listen_fd_, 8) < 0) return false;

  // 取实际端口（port=0 时由系统分配）
  socklen_t len = sizeof(addr);
  // getsockname 回读内核分配的地址，拿到真实端口号
  ::getsockname(listen_fd_, reinterpret_cast<sockaddr*>(&addr), &len);
  // 网络字节序转回主机字节序
  port_ = ntohs(addr.sin_port);

  // 置位运行标志（先置位再起线程，避免线程立刻看到 false）
  running_ = true;
  // 后台线程开始 accept
  thread_ = std::thread(&MiniTestServer::ServeLoop, this);
  return true;
}

// 停服：防重入 → 唤醒 accept → 关 socket → join 线程
void MiniTestServer::Stop() {
  // exchange 原子地把 running 置 false 并返回旧值：并发调 Stop 只有一个生效
  if (!running_.exchange(false)) return;
  // shutdown 触发阻塞中的 accept 立即失败返回，这是唤醒阻塞 IO 的经典手法
  ::shutdown(listen_fd_, SHUT_RDWR);  // 唤醒阻塞中的 accept
  // 释放监听 socket
  ::close(listen_fd_);
  // 等后台线程退出，避免悬空 this
  if (thread_.joinable()) thread_.join();
}

// 服务线程主循环：串行地 accept、处理、关闭，一次只服务一个连接（测试够用）
void MiniTestServer::ServeLoop() {
  while (running_) {
    // accept 阻塞等待新连接；Stop 后这里会立即失败返回负数
    int client_fd = ::accept(listen_fd_, nullptr, nullptr);
    if (client_fd < 0) break;  // Stop() 关闭 listen_fd_ 后退出
    // 串行处理完这个连接再接下一个
    HandleClient(client_fd);
    // 处理完立即关闭（Connection: close 语义）
    ::close(client_fd);
  }
}

// 处理单个连接：解析请求 → 按路由分发 → 写回响应（单线程串行，无需加锁）
void MiniTestServer::HandleClient(int client_fd) {
  // 按"头部结束 + Content-Length"读完整个请求（见 ReadRequest 的粘包处理）
  std::string req = ReadRequest(client_fd);
  if (req.empty()) return;

  // 请求行："METHOD /path?query HTTP/1.1"
  // 第一行到第一个 \r\n
  size_t line_end = req.find("\r\n");
  std::string request_line = req.substr(0, line_end);
  // 第一个空格后是 METHOD
  size_t sp1 = request_line.find(' ');
  // 第二个空格前是 target
  size_t sp2 = request_line.find(' ', sp1 + 1);
  // 请求方法
  std::string method = request_line.substr(0, sp1);
  // "/path?query"
  std::string target = request_line.substr(sp1 + 1, sp2 - sp1 - 1);

  // target 再拆成 path 与 query 两段
  std::string path = target;
  std::string query;
  size_t qmark = target.find('?');
  if (qmark != std::string::npos) {
    // ? 前是路径
    path = target.substr(0, qmark);
    // ? 后是查询串
    query = target.substr(qmark + 1);
  }

  // 请求体（去掉头部）
  // 头部结束标记 \r\n\r\n 之后的剩余字节就是 body
  std::string body;
  size_t header_end = req.find("\r\n\r\n");
  if (header_end != std::string::npos && req.size() > header_end + 4) {
    body = req.substr(header_end + 4);
  }

  // ---------- 路由分发：按 path 前缀/全匹配返回固定形状的 JSON ----------
  nlohmann::json resp;
  if (path == "/get") {
    // 回显方法与解析后的查询参数，用于验证链式构造与 URL 编码
    resp["code"] = 0;
    resp["method"] = "GET";
    resp["query"] = ParseQueryString(query);
    Respond(client_fd, 200, resp.dump());
  } else if (path == "/echo" && (method == "POST" || method == "PUT")) {
    // body 是合法 JSON 就原样返回（保留类型）；否则作为字符串返回（表单/protobuf 等）
    // parse 第三个参数 false = 不抛异常，失败时得到 discarded 对象
    nlohmann::json parsed = nlohmann::json::parse(body, nullptr, false);
    resp["code"] = 0;
    resp["method"] = method;
    resp["body"] = parsed.is_discarded() ? nlohmann::json(body) : parsed;
    Respond(client_fd, 200, resp.dump());
  } else if (path == "/upload" && method == "POST") {
    // multipart：提取 filename 与内容大小（demo 只关心字段命中的文件名与字节数）
    std::string filename;
    // 在 multipart 报文里找文件名字段
    size_t pos = body.find("filename=\"");
    if (pos != std::string::npos) {
      // 跳过 filename=" 共 10 字符
      size_t start = pos + 10;
      // 找到闭合引号
      size_t end = body.find('"', start);
      if (end != std::string::npos) filename = body.substr(start, end - start);
    }
    nlohmann::json resp;
    resp["code"] = 0;
    resp["method"] = "POST";
    // 命中的文件名
    resp["filename"] = filename;
    // 整个 multipart body 的字节数
    resp["size"] = body.size();
    Respond(client_fd, 200, resp.dump());
  } else if (path == "/slow") {
    // 模拟慢响应：?ms=xxx，用于验证客户端超时控制
    // 默认延迟 300ms
    int ms = 300;
    auto q = ParseQueryString(query);
    if (q.contains("ms") && q["ms"].is_string()) ms = std::stoi(q["ms"].get<std::string>());
    // 人为拖延
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    Respond(client_fd, 200, "{\"code\":0,\"msg\":\"slow done\"}");
  } else if (path.rfind("/status/", 0) == 0) {
    // /status/500 这类路径：返回路径里指定的状态码，验证错误处理与重试
    // "/status/" 共 8 字符，其后是数字
    int code = std::stoi(path.substr(8));
    Respond(client_fd, code, "{\"code\":-1,\"msg\":\"mock error\"}");
  } else {
    // 兜底 404
    Respond(client_fd, 404, "{\"code\":404,\"msg\":\"not found\"}");
  }
}

}  // namespace test
}  // namespace http
