/*
 * yc_common.h —— yc_common 总头文件
 *
 * 跨平台 C ABI 基础库。各模块也可以单独包含对应头文件。
 * ABI 总则见 yc_types.h。
 */
#ifndef YC_COMMON_H
#define YC_COMMON_H

#include "yc_types.h"
#include "yc_version.h"
#include "yc_base.h"
#include "yc_log.h"
#include "yc_codec.h"
#include "yc_hash.h"
#include "yc_executor.h"
#include "yc_scheduler.h"
#include "yc_bus.h"
#include "yc_cache.h"
#include "yc_kv.h"
#include "yc_net.h"
#include "yc_media.h"

#endif /* YC_COMMON_H */
