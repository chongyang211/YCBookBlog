/*
 * yc_types.h —— yc_common 公共类型、导出宏、错误码与 ABI 总则
 *
 * ============================== ABI 总则 ==============================
 * 本库对外只有纯 C 接口，任何 C11 编译单元都可以直接包含本目录下的头文件。
 * 以下约定适用于所有模块，各模块头文件只写例外。
 *
 * 1. 返回值：除查询类函数外一律返回 int32_t，0 = YC_OK，负数为错误码；
 *    输出通过 out 参数给出。函数失败时 out 参数保持为 NULL/0。
 *    错误码只追加、不改值、不复用。
 *
 * 2. 类型：签名与结构体只使用固定宽度整数、size_t、double、指针。
 *    不使用 long、bool 与 enum 类型；具名常量以 enum 常量或宏给出，
 *    对应字段一律声明为 int32_t。遇到不认识的取值必须降级处理而不是崩溃。
 *
 * 3. 结构体演进：入参结构体首字段为 uint32_t struct_size，并配一个
 *    yc_xxx_init() 填默认值。调用方应先 init 再改字段：
 *        yc_log_config cfg; yc_log_config_init(&cfg); cfg.level = YC_LOG_DEBUG;
 *    新版本只在末尾追加字段；旧调用方 struct_size 未覆盖的字段按默认值处理。
 *    库输出的结构体同样带 struct_size：由调用方传入的输出结构体，库最多写
 *    struct_size 字节；库在回调中交给宿主的结构体，struct_size 由库填写，
 *    宿主只读取自己认识的字段。
 *
 * 4. 内存所有权（一句话规则）：
 *    入参借给库，只在调用期间有效；回调参数借给宿主，只在回调期间有效；
 *    库通过 out 参数交出的内存一律由调用方用 yc_free 或对应的
 *    *_free / *_destroy 释放。不同模块的内存不要混用释放函数。
 *
 * 5. 字符串：全部 UTF-8、NUL 结尾。文件路径同样是 UTF-8，Windows 上库内部
 *    转宽字符调用系统 API，中文路径可直接使用。接受 (指针, 长度) 的函数，
 *    长度传 YC_NUL_TERMINATED 表示按 NUL 结尾自行计算。
 *
 * 6. 线程：所有函数线程安全。回调在哪个线程执行由各模块头文件注明。
 *    在某对象自己的回调里调用该对象的 *_destroy 是允许的：不会死锁，
 *    析构在回调返回后完成。
 *
 * 7. 异常：C++ 异常不会穿出本库边界；内部异常转为 YC_E_INTERNAL，
 *    宿主回调中抛出的异常会被捕获并记录日志。
 *
 * 8. 构建裁剪：所有导出符号在任何构建配置下都存在；当前构建未启用的能力
 *    返回 YC_E_UNSUPPORTED，可用 yc_has_feature() 预先判断。
 * =====================================================================
 */
#ifndef YC_TYPES_H
#define YC_TYPES_H

#include <stddef.h>
#include <stdint.h>

/* ---- 导出宏 ----
 * 构建动态库时由 CMake 定义 YC_BUILDING；链接静态库时由 CMake 向使用方
 * 传递 YC_STATIC。直接拷贝源码集成的宿主请自行定义 YC_STATIC。 */
#if defined(_WIN32)
#  if defined(YC_BUILDING)
#    define YC_API __declspec(dllexport)
#  elif defined(YC_STATIC)
#    define YC_API
#  else
#    define YC_API __declspec(dllimport)
#  endif
#  define YC_CALL __cdecl
#else
#  define YC_API __attribute__((visibility("default")))
#  define YC_CALL
#endif

#if defined(__GNUC__) || defined(__clang__)
#  if defined(__MINGW32__) || defined(__MINGW64__)
   /* mingw 宿主若启用 __USE_MINGW_ANSI_STDIO，格式串按 gnu_printf 检查（接受 %zu / %lld） */
#    define YC_PRINTF_FMT(fmt_idx, arg_idx) __attribute__((format(gnu_printf, fmt_idx, arg_idx)))
#  else
#    define YC_PRINTF_FMT(fmt_idx, arg_idx) __attribute__((format(printf, fmt_idx, arg_idx)))
#  endif
#else
#  define YC_PRINTF_FMT(fmt_idx, arg_idx)
#endif

#ifdef __cplusplus
#  define YC_EXTERN_C_BEGIN extern "C" {
#  define YC_EXTERN_C_END }
#else
#  define YC_EXTERN_C_BEGIN
#  define YC_EXTERN_C_END
#endif

/* 长度参数传此值表示“按 NUL 结尾计算长度” */
#define YC_NUL_TERMINATED ((size_t)-1)

/* ---- 错误码（只追加） ---- */
#define YC_OK 0
#define YC_E_INVALID_ARG (-1)      /* 参数非法：空指针、越界、struct_size 过小 */
#define YC_E_NOT_FOUND (-2)        /* 键、任务、订阅、文件不存在 */
#define YC_E_IO (-3)               /* 文件读写失败 */
#define YC_E_NO_MEMORY (-4)        /* 内存不足 */
#define YC_E_STATE (-5)            /* 当前状态不允许：已关闭、已占用、正在执行 */
#define YC_E_UNSUPPORTED (-6)      /* 当前构建未启用该能力 */
#define YC_E_TIMEOUT (-7)          /* 超时 */
#define YC_E_CANCELLED (-8)        /* 被取消 */
#define YC_E_BUSY (-9)             /* 资源忙或队列已满 */
#define YC_E_BUFFER_TOO_SMALL (-10) /* 调用方缓冲区不足，所需长度经 out 参数返回 */
#define YC_E_FORMAT (-11)          /* 数据格式错误：解析失败、文件损坏 */
#define YC_E_NETWORK (-12)         /* 网络层失败：连接、DNS、TLS */
#define YC_E_INTERNAL (-99)        /* 内部错误 */

YC_EXTERN_C_BEGIN

/* 通用任务回调：执行器任务、定时任务、资源清理共用 */
typedef void(YC_CALL* yc_task_fn)(void* user);

YC_EXTERN_C_END

#endif /* YC_TYPES_H */
