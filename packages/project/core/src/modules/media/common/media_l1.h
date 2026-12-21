// media/common/media_l1.h —— L1 独立 wasm 模块的指针式 C 接口约定（DEV-25）
//
// 口径（plan/05 §4.4 决策 2）：
// - L1 与主 wasm（box_core C ABI）完全无关：独立编译、独立加载、独立生命周期；
// - 每域一个自包含 wasm（*_l1.cpp 单文件、无第三方依赖、无异常、无 malloc），
//   输入输出全部经线性内存指针传递，由 TS 侧加载器管理内存布局与生命周期；
// - 纯函数语义：同一输入同一输出，不含全局状态（box_media_*_version 除外）；
// - 命名：box_media_<domain>_<op>；返回 int32_t = 写出样本数/元素数，负数 = 参数错误。
#ifndef BOX_MEDIA_L1_H
#define BOX_MEDIA_L1_H

#ifdef __cplusplus
extern "C" {
#endif

/* 各域实现须导出的公共底座（单文件内实现，不跨文件链接） */
/* box_media_alloc / box_media_free 由 TS 侧 bump allocator 取代：L1 不导出内存管理，见 loader */

#ifdef __cplusplus
}
#endif
#endif /* BOX_MEDIA_L1_H */
