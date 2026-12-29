# yc_common SDK（版本 __VERSION__，ABI __ABI_VERSION__）

`yc_common` 是跨平台的 C ABI 基础库：编码 / 哈希 / 日志 / 执行器 / 定时任务 / 事件总线 / 缓存 / KV / HTTP 请求编排 / 媒体标签与歌词。
C / C++ / Kotlin(JNI) / Swift / C# / Dart / Node(koffi) / wasm 宿主都用同一套二进制接口，接口见 `include/yc/*.h`。

## 1. 包内容

```text
include/yc/                 公共头（所有平台一份，逐字节一致）
lib/<target>/               每个目标一个自洽的 CMake 前缀
    include/  lib/  bin/        与单平台包布局相同：libyc_common.(dylib|so) / yc_common.dll、yc_common_static、cmake/YcCommon
share/yc_common/            README、CHANGELOG、bindings/typescript/yc_common.ts（Node / Electron 的 koffi 绑定）
README.md  SHA256SUMS  manifest.json
```

本次包含的目标：__TARGETS__

## 2. 接入

### CMake（推荐）

```cmake
find_package(YcCommon 1 REQUIRED)          # 设置 CMAKE_PREFIX_PATH=<sdk>/lib/<target>
target_link_libraries(app PRIVATE YcCommon::yc_common)         # 动态库
# 或 YcCommon::yc_common_static                               # 静态库
```

运行期把 `libyc_common.dylib` / `yc_common.dll` 放到可执行文件同目录或系统搜索路径；Linux 的 `.so` 放到 `lib/` 并刷新 ldconfig。

### 直接链接

```bash
cc -I<sdk>/include app.c -L<sdk>/lib/<target>/lib -lyc_common
# 静态库（由 C++ 实现，C 宿主需链接 C++ 运行库）
c++ -I<sdk>/include app.c <sdk>/lib/<target>/lib/libyc_common_static.a
```

### Node / Electron

```ts
import koffi from 'koffi';
import { loadYcCommon } from '<sdk>/share/yc_common/bindings/typescript/yc_common';
const yc = loadYcCommon(koffi, koffi.load('<sdk>/lib/<target>/lib/libyc_common.dylib'));
```

加载时会校验 ABI 主版本，与头文件不一致直接抛错。

### Android / wasm（独立形态，不在此包内）

- `yc_common-<版本>-android.zip`：`lib/<abi>/libyc_common.so` + 头文件，`ANDROID_STL=c++_static`，只依赖 libc / libm / libdl / liblog。
- `yc_common-<版本>-wasm.zip`：静态库 `libyc_common_static.a`（无线程构建：执行器仅 MANUAL、调度器返回 `YC_E_UNSUPPORTED`）。
  纯 C 宿主用 `emcc` 链接时需加 `-sDEFAULT_TO_CXX`，或直接用 `em++`。

## 3. 版本承诺

- 库版本 MAJOR.MINOR.PATCH.构建号；ABI 版本独立演进，`yc_abi_version()` 的高 16 位为 ABI 主版本。
- ABI 主版本不变时只追加函数 / 常量 / 结构体尾部字段，已编译的程序无需重编。
- 导出面由白名单 `yc_common.symbols` 精确控制：多一个符号视为泄漏，少一个视为 ABI 缺失。

## 4. 依赖

动态库只依赖平台基础运行库（macOS libc++ / libSystem；Windows 系统 DLL；Linux libstdc++ / libc；Android libc），
无任何第三方动态依赖。HTTP 请求编排不做网络 I/O，传输层由宿主注入。

## 5. 完整性校验

`SHA256SUMS` 覆盖包内全部文件；`manifest.json` 记录版本、来源提交、每个文件的 sha256。
构建日期：__BUILD_DATE__
