// box_smoke —— M0 冒烟：打印 ABI 版本、模块清单规模、调用两个模块
#include "box/box.h"

#include <cstdio>
#include <string>

int main() {
    std::printf("box abi version : %d\n", box_abi_version());

    box_runtime* rt = box_runtime_create();
    if (!rt) {
        std::fprintf(stderr, "box_runtime_create failed\n");
        return 1;
    }

    char* manifest = box_list_modules(rt);
    if (!manifest) {
        std::fprintf(stderr, "box_list_modules failed: %s\n", box_last_error(rt));
        return 1;
    }
    std::printf("manifest bytes  : %zu\n", std::string(manifest).size());
    std::printf("manifest head   : %.80s\n", manifest);
    box_free(manifest);

    char* hello = box_invoke(rt, "devtools.hello", R"({"name":"百宝箱"})");
    std::printf("devtools.hello  : %s\n", hello ? hello : "(null)");
    box_free(hello);

    char* pretty = box_invoke(
        rt, "devtools.json",
        R"({"text":"{\"name\":\"百宝箱\",\"items\":[1,2,3],\"ok\":true}","indent":2})");
    if (pretty) {
        std::printf("devtools.json   : %s\n", pretty);
        box_free(pretty);
    } else {
        std::fprintf(stderr, "devtools.json failed: %s\n", box_last_error(rt));
    }

    // 冒烟无桥接熵注入，显式给 8 字节盐（16 个 hex 字符）
    char* aes = box_invoke(
        rt, "security.aes",
        R"({"text":"冒烟测试","key":"smoke-pass","op":"encrypt","salt":"0102030405060708"})");
    if (aes) {
        std::printf("security.aes    : %.60s...\n", aes);
        box_free(aes);
    } else {
        std::fprintf(stderr, "security.aes failed: %s\n", box_last_error(rt));
    }

    box_runtime_destroy(rt);
    return 0;
}
