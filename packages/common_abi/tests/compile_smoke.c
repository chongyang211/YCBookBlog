/* 纯 C11 编译烟雾：保证全部公共头文件可被 C 编译器以严格模式包含并调用。 */
#include <stdio.h>
#include <string.h>

#include <yc/yc_common.h>

static void YC_CALL on_event(const yc_event* ev, void* user) {
  int* n = (int*)user;
  if (ev && ev->struct_size >= sizeof(yc_event)) (*n)++;
}

int main(void) {
  char* hex = NULL;
  size_t hex_len = 0;
  int32_t rc = yc_hex_encode("yc", 2, 0, &hex, &hex_len);
  if (rc != YC_OK || hex_len != 4 || strcmp(hex, "7963") != 0) {
    fprintf(stderr, "hex_encode failed: %s\n", yc_error_name(rc));
    return 1;
  }
  yc_free(hex);

  yc_bus* bus = NULL;
  if (yc_bus_create(NULL, &bus) != YC_OK) return 2;
  int hits = 0;
  uint64_t sub = 0;
  if (yc_bus_subscribe(bus, "smoke.#", on_event, &hits, NULL, &sub) != YC_OK) return 3;
  if (yc_bus_publish(bus, "smoke.c", NULL, 0) != 1 || hits != 1) return 4;
  yc_bus_destroy(bus);

  /* net：C 宿主也能声明传输层并创建客户端 */
  yc_http_transport transport;
  memset(&transport, 0, sizeof(transport));
  transport.struct_size = (uint32_t)sizeof(transport);
  yc_http_client_config hcfg;
  yc_http_client_config_init(&hcfg);
  yc_http_request hreq;
  yc_http_request_init(&hreq);
  hcfg.transport = &transport;
  yc_http_client* hc = NULL;
  if (yc_http_client_create(&hcfg, &hc) != YC_E_INVALID_ARG) return 5; /* 缺 send/cancel */

  /* media：嗅探与歌词 */
  if (yc_has_feature("media")) {
    int32_t fmt = -1;
    const unsigned char flac[] = {'f', 'L', 'a', 'C', 0, 0, 0, 0};
    if (yc_media_probe_bytes(flac, sizeof(flac), &fmt) != YC_OK || fmt != YC_MEDIA_FLAC) return 6;
    yc_lrc* lrc = NULL;
    if (yc_lrc_parse("[00:01.00]hi", YC_NUL_TERMINATED, &lrc) != YC_OK) return 7;
    if (yc_lrc_count(lrc) != 1 || yc_lrc_index_at(lrc, 1000) != 0) return 8;
    yc_lrc_free(lrc);
  } else {
    int32_t fmt = -1;
    if (yc_media_probe_bytes("fLaC", 4, &fmt) != YC_E_UNSUPPORTED || fmt != YC_MEDIA_UNKNOWN) return 9;
  }

  printf("%s c11 smoke ok\n", yc_version_string());
  return 0;
}
