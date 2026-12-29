/*
 * yc_version.h —— 版本宏
 *
 * 库版本（MAJOR.MINOR.PATCH）随发布递增；ABI 版本独立演进：
 *   - ABI MAJOR 变化：结构体布局或函数签名不兼容，旧程序必须重新编译；
 *   - ABI MINOR 变化：只追加函数、常量或结构体尾部字段，向后兼容。
 * 运行期可用 yc_abi_version() 与 YC_ABI_VERSION 比对，major 不同应拒绝使用。
 *
 * 出包脚本可通过编译定义 YC_VERSION_OVERRIDE_STRING 覆盖版本字符串（含构建号）。
 */
#ifndef YC_VERSION_H
#define YC_VERSION_H

#include <stdint.h>

#define YC_VERSION_MAJOR 1
#define YC_VERSION_MINOR 0
#define YC_VERSION_PATCH 0
#define YC_VERSION_STRING "1.0.0"

#define YC_ABI_VERSION_MAJOR 1
#define YC_ABI_VERSION_MINOR 0
#define YC_ABI_VERSION (((uint32_t)YC_ABI_VERSION_MAJOR << 16) | (uint32_t)YC_ABI_VERSION_MINOR)

#endif /* YC_VERSION_H */
