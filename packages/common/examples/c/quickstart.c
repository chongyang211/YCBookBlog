/*
 * quickstart.c —— yc_common 纯 C 快速上手
 *
 * 用法：yc_example_quickstart [数据目录]
 * 演示：日志初始化、KV 计数器、事件总线异步投递、MANUAL 执行器驱动。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <yc/yc_common.h>

#define TAG "quickstart"

static void YC_CALL on_play(const yc_event* ev, void* user) {
  int* received = (int*)user;
  (*received)++;
  YC_LOGI(TAG, "event #%llu %s: %.*s", (unsigned long long)ev->seq, ev->topic, (int)ev->size,
          (const char*)ev->data);
}

static void YC_CALL say_hello(void* user) { YC_LOGI(TAG, "manual task: %s", (const char*)user); }

static int check(int32_t rc, const char* what) {
  if (rc < 0) {
    fprintf(stderr, "%s failed: %s (%s)\n", what, yc_error_name(rc), yc_last_error_message());
    return 0;
  }
  return 1;
}

int main(int argc, char** argv) {
  const char* dir = argc > 1 ? argv[1] : "yc_quickstart_data";

  yc_log_config log_cfg;
  yc_log_config_init(&log_cfg);
  log_cfg.level = YC_LOG_DEBUG;
  log_cfg.async = 0;
  yc_log_init(&log_cfg);
  YC_LOGI(TAG, "%s, threads=%d", yc_version_string(), yc_has_feature("threads"));

  /* KV：启动次数计数器 */
  yc_kv* kv = NULL;
  if (!check(yc_kv_open(dir, &kv), "yc_kv_open")) return 1;
  char* text = NULL;
  long launches = 0;
  if (yc_kv_get_string(kv, "app.launches", &text) == YC_OK) {
    launches = strtol(text, NULL, 10);
    yc_free(text);
  }
  char buf[32];
  snprintf(buf, sizeof buf, "%ld", launches + 1);
  check(yc_kv_put(kv, "app.launches", buf, strlen(buf)), "yc_kv_put");
  YC_LOGI(TAG, "launch count = %s (stored in %s)", buf, dir);
  yc_kv_close(kv);

  /* 事件总线：同步 publish 立即投递 */
  yc_bus* bus = NULL;
  if (!check(yc_bus_create(NULL, &bus), "yc_bus_create")) return 1;
  int received = 0;
  uint64_t sub = 0;
  check(yc_bus_subscribe(bus, "player.*", on_play, &received, NULL, &sub), "yc_bus_subscribe");
  const char* payload = "{\"track\":\"demo.mp3\"}";
  yc_bus_publish(bus, "player.play", payload, strlen(payload));
  yc_bus_destroy(bus);

  /* MANUAL 执行器：宿主主循环驱动 */
  yc_executor_config ex_cfg;
  yc_executor_config_init(&ex_cfg);
  ex_cfg.kind = YC_EXECUTOR_MANUAL;
  yc_executor* ex = NULL;
  if (!check(yc_executor_create(&ex_cfg, &ex), "yc_executor_create")) return 1;
  yc_executor_post(ex, say_hello, (void*)"hello from host loop", NULL);
  int32_t ran = yc_executor_run_pending(ex, 0);
  yc_executor_destroy(ex, 0);

  YC_LOGI(TAG, "done: events=%d manual_tasks=%d", received, ran);
  yc_log_shutdown();
  return (received == 1 && ran == 1) ? 0 : 1;
}
