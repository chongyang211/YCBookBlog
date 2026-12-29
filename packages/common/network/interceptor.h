// 通用网络库 —— 内置拦截器：日志 / 公共 Header / 重试 / Bearer 鉴权 / 签名。
//
// 拦截器存在的意义：把"每个请求都要做、但与业务无关"的横切逻辑
// （日志、鉴权、签名、重试、埋点、mock）从调用点剥离，集中在一处，
// 业务代码只管 path + body + 结果。

#pragma once

#include <string>
#include <vector>

// 只依赖基础定义层：拦截器只认 Request/Response，不碰传输细节
#include "network/http_defs.h"

namespace http {
// 内置拦截器单独一层命名空间，与 Interceptor 接口 / Chain 区分
namespace interceptor {

/**
 * @brief 日志拦截器：打印请求与响应摘要（方法/URL/状态码/耗时）
 *
 * 应放在链的最前面，这样 Proceed 往下走的全部耗时都会被统计到。
 * 线程安全性：logger_ 构造后不再变化，实例可并发使用（回调自身需线程安全）。
 */
class LoggingInterceptor : public Interceptor {
 public:
  // logger 是可插拔日志回调，传空则静默（不打印任何内容）
  explicit LoggingInterceptor(Logger logger) : logger_(std::move(logger)) {}

  // 固定套路：先打请求日志，Proceed 放行到下游，再打响应日志
  Response Intercept(Chain& chain) override;

 private:
  // 注入的日志回调，为空表示静默
  Logger logger_;
};

/**
 * @brief 公共 Header 拦截器：为所有请求注入 header（UA/AppId/trace 等）
 */
class HeaderInterceptor : public Interceptor {
 public:
  // headers 是要注入的键值集合，构造后可随时动态增改
  explicit HeaderInterceptor(Headers headers) : headers_(std::move(headers)) {}
  // 动态更新（如登录后写入 token）
  void Set(const std::string& key, const std::string& value) { headers_[key] = value; }

  Response Intercept(Chain& chain) override;

 private:
  // 待注入的公共 header 集合
  Headers headers_;
};

/**
 * @brief Bearer 鉴权拦截器：等价于 HeaderInterceptor 的 Authorization 特化版
 */
class BearerAuthInterceptor : public Interceptor {
 public:
  // token 即 Bearer 凭证，拼接为 "Authorization: Bearer <token>"
  explicit BearerAuthInterceptor(std::string token) : token_(std::move(token)) {}
  // 换 token（如刷新登录态），随时可调
  void SetToken(std::string token) { token_ = std::move(token); }

  Response Intercept(Chain& chain) override;

 private:
  // 当前凭证
  std::string token_;
};

/**
 * @brief 重试拦截器：网络失败或 5xx 时按指数退避重试（4xx 不重试）
 *
 * 放在链的前面（越靠前，重试覆盖的下游拦截器越多）。
 * 每次重试都从本拦截器的 Proceed 重新走下游，所以对链上更外层的拦截器透明。
 */
class RetryInterceptor : public Interceptor {
 public:
  // policy 拷贝一份持有，避免与外部共享可变状态
  explicit RetryInterceptor(RetryPolicy policy) : policy_(policy) {}
  // 运行中调整策略（如压测时临时关掉重试）
  void set_policy(RetryPolicy policy) { policy_ = policy; }

  Response Intercept(Chain& chain) override;

 private:
  // 重试次数与退避参数
  RetryPolicy policy_;
};

/**
 * @brief 签名拦截器：把"签名"从业务代码里剥离出来
 *
 * 典型场景：接口要求按 (method, path, body) 计算摘要并写入 Authorization/签名头，
 *            且不同接口可能用不同签名算法（多套签名 = 多个 Signer，互不影响）。
 * signer 签名为 (method, path, body) -> 签名值，拦截器负责写入指定 header。
 */
class SigningInterceptor : public Interceptor {
 public:
  // 签名算法以回调注入，签名库换掉时拦截器代码不用动（依赖倒置）
  using Signer = std::function<std::string(const std::string& method, const std::string& path,
                                           const std::string& body)>;
  // signer 为签名算法，header 为签名写入的目标头名（默认 Authorization）
  explicit SigningInterceptor(Signer signer, std::string header = "Authorization")
      : signer_(std::move(signer)), header_(std::move(header)) {}

  Response Intercept(Chain& chain) override;

 private:
  // 注入的签名算法
  Signer signer_;
  // 签名写入的 header 名
  std::string header_;
};

}  // namespace interceptor
}  // namespace http
