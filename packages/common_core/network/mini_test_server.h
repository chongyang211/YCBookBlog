// 通用网络库 —— 迷你 HTTP 测试服务器（POSIX socket，单线程逐连接处理）。
//
// 用途：在无外网环境下验证 HttpClient / ApiClient 的全部能力
//      （链式构造、拦截器、泛型响应、上传下载、超时、异步）。
// 定位：测试替身（Test Double），只求行为可控，不追求性能与并发，不上生产。
//
// 路由：
//   GET  /get?k=v  → {"code":0,"method":"GET","query":{"k":"v"}}
//   POST /echo     → {"code":0,"method":"POST","body":<原样 JSON>}
//   GET  /status/500 → 返回 HTTP 500（验证错误处理/重试）

#pragma once

// 标准库：原子布尔（跨线程的运行标志）、字符串、后台服务线程
#include <atomic>
#include <string>
#include <thread>

namespace http {
namespace test {

// 极简测试服务器：后台线程 + 单线程 accept 循环，一次只处理一个连接。
// 线程安全性：Start/Stop 可在任意线程调用（内部用原子变量防重入）；
// Start 成功后 port()/base_url() 才有意义。
class MiniTestServer {
 public:
  // @param port 0 表示由系统分配空闲端口（用 port() 取实际值）
  explicit MiniTestServer(int port = 0);
  // 析构自动 Stop，保证监听 socket 与服务线程必然被回收
  ~MiniTestServer();

  // 启动监听并拉起后台服务线程；socket/bind/listen 任一步失败返回 false
  bool Start();
  // 停止服务：关闭监听 socket 唤醒阻塞中的 accept，再 join 后台线程
  void Stop();

  // 实际监听端口（构造传 0 时由系统分配，Start 后才有效）
  int port() const { return port_; }
  // 便捷取本机 baseURL，形如 http://127.0.0.1:12345
  std::string base_url() const { return "http://127.0.0.1:" + std::to_string(port_); }

 private:
  // 后台线程主循环：逐个 accept 并串行处理连接
  void ServeLoop();
  // 处理单个连接：读取请求行与 body，返回响应
  void HandleClient(int client_fd);

  // 监听 socket 的文件描述符
  int listen_fd_ = -1;
  // 实际监听端口
  int port_ = 0;
  // 运行标志，跨线程读写必须用原子类型
  std::atomic<bool> running_{false};
  // 服务线程（ServeLoop 在这里跑）
  std::thread thread_;
};

}  // namespace test
}  // namespace http
