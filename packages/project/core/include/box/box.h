/* box/box.h —— 百宝箱核心 C ABI，唯一稳定边界（修改必须过设计评审）
 *
 * 纪律（见 docs/00.百宝箱技术设计方案.md §4.2）：
 *   1. 只传 POD/不透明句柄；字符串一律 UTF-8；内存"谁分配谁提供 free"
 *   2. 异常在实现层 catch-all 转 BOX_ERR_INTERNAL，绝不穿透
 *   3. 热路径（box_game_step）不分配堆内存、不抛异常
 *   4. 长任务用 poll 切片（每片 ≤10ms），不用后台线程回调
 *   5. 绑定层启动时必须比对 box_abi_version()，错配直接拒启
 *
 * 返回 char* 的接口：成功返回 malloc 的字符串，调用方用 box_free 释放；
 * 失败返回 NULL，错误详情用 box_last_error() 读取。
 */
#ifndef BOX_BOX_H
#define BOX_BOX_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BOX_ABI_VERSION 1

typedef struct box_runtime box_runtime; /* 不透明句柄 */
typedef struct box_task    box_task;

typedef enum box_status {
    BOX_OK            = 0,
    BOX_ERR_ARGS      = 1, /* 参数非法 */
    BOX_ERR_NOT_FOUND = 2, /* 模块/游戏不存在 */
    BOX_ERR_IO        = 3, /* 平台 IO 失败 */
    BOX_ERR_INTERNAL  = 4, /* 内部错误（含内存分配失败） */
} box_status;

/* ---- 生命周期 ---- */

int          box_abi_version(void);
box_runtime* box_runtime_create(void);
void         box_runtime_destroy(box_runtime* rt);

/* 最近一次失败的错误详情（线程局部）；无错误时返回 NULL */
const char*  box_last_error(box_runtime* rt);

/* 释放核心返回的所有堆内存（char* 等） */
void box_free(void* p);

/* ---- ① 模块清单：返回 JSON manifest（分类、模块、参数 schema） ---- */
char* box_list_modules(box_runtime* rt);

/* ---- ② 通用调用：纯函数工具，JSON 进 JSON 出 ---- */
char* box_invoke(box_runtime* rt, const char* module_id,
                 const char* request_json);

/* ---- ③ 游戏热路径：类型化接口，每帧调用，不经序列化 ---- */

typedef struct box_input {
    uint32_t buttons; /* 位掩码，具体按键语义由各游戏定义 */
    int32_t  ax, ay;   /* 方向轴（键盘/摇杆统一抽象），取值 [-1, 1] */
} box_input;

#define BOX_MAX_ENTITIES 256

typedef struct box_entity {
    float    x, y, w, h; /* 网格坐标或像素坐标（由游戏定义） */
    uint32_t argb;       /* 颜色 0xAARRGGBB */
    uint32_t tag;        /* 语义标签（蛇头/食物/方块类型），由游戏自定义 */
} box_entity;

typedef struct box_frame {
    uint32_t grid_w, grid_h;   /* 网格尺寸（0 表示非网格游戏） */
    uint32_t score;
    uint32_t state;            /* 0=进行中 1=失败结束 2=胜利结束 */
    uint32_t entity_count;     /* 必须 ≤ BOX_MAX_ENTITIES */
    box_entity entities[BOX_MAX_ENTITIES];
} box_frame;

box_status box_game_create(box_runtime* rt, const char* game_id,
                           uint32_t seed, void** out_game);
/* 每帧调用一次；16ms 内必须返回 */
box_status box_game_step(void* game, const box_input* in, box_frame* out);
box_status box_game_snapshot(void* game, char** out_json);
box_status box_game_restore(void* game, const char* json);
void       box_game_destroy(void* game);

/* ---- ④ 长任务：轮询式异步（wasm 单线程友好） ---- */

box_task*  box_task_start(box_runtime* rt, const char* module_id,
                          const char* request_json);
/* poll 内部做一小片工作并返回进度；done 非 0 后可取 result */
box_status box_task_poll(box_task* task, int* percent, int* done);
char*      box_task_result(box_task* task);
void       box_task_destroy(box_task* task);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* BOX_BOX_H */
