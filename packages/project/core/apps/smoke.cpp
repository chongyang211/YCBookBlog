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
        rt, "devtools.json.pretty",
        R"({"text":"{\"name\":\"百宝箱\",\"items\":[1,2,3],\"ok\":true}","indent":2})");
    if (pretty) {
        std::printf("json.pretty     : %s\n", pretty);
        box_free(pretty);
    } else {
        std::fprintf(stderr, "json.pretty failed: %s\n", box_last_error(rt));
    }

    box_runtime_destroy(rt);
    return 0;
}
