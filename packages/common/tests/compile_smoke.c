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

  printf("%s c11 smoke ok\n", yc_version_string());
  return 0;
}
