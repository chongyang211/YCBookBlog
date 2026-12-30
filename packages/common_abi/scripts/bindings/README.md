# bindings 代码生成

以 `yc_common.yaml` 为单一事实来源，生成四语言（C# / Python / Swift / TypeScript）错误码与语义常量绑定，及两个机器可读 JSON。数值必须与 `include/yc/*.h` 头文件一致（只追加不改值）。

## 产物（`bindings/`，10 个文件）

| 文件 | 语言 |
|------|------|
| `csharp/YcCommonErrorCodes.cs` `csharp/YcCommonConstants.cs` | C#（错误码 PascalCase：`InvalidArg`；常量保留 `YC_` 原名；`long`） |
| `python/yc_common_error_codes.py` `python/yc_common_constants.py` | Python（`YcCommonErrorCodes` IntEnum：`INVALID_ARG`；常量模块级 `YC_` 原名） |
| `swift/YcCommonErrorCodes.swift` `swift/YcCommonConstants.swift` | Swift（与 C# 同命名规则） |
| `typescript/yc_common_error_codes.ts` `typescript/yc_common_constants.ts` | TypeScript（`const enum` + 平面对象 `YC_CONSTANTS` / 便捷对象 `YC_LOG_LEVELS`） |
| `yc_common_error_codes.json` `yc_common_constants.json` | 机器可读（错误码分 `categories[].codes`；常量分 `groups[].constants` + `macros`） |

## 标准流程

```bash
cd packages/common_abi

# 1. 修改常量/错误码：先改 C 头文件（include/yc/*.h），再同步 scripts/bindings/yc_common.yaml，然后：
python3 scripts/bindings/generate_language_files.py

# 2. CI / 提交前校验：产物与单源逐字节一致（漂移则退出码 1 并点名文件）
python3 scripts/bindings/generate_language_files.py --check

# 3. 单源与头文件一致性：YAML 中 54 项（14 错误码 + 36 常量 + 4 宏）逐项比对 include/yc/*.h 实际值
python3 scripts/bindings/generate_language_files.py --verify-header
```

## 约束

- `bindings/` 下产物全部 `AUTO-GENERATED - DO NOT EDIT`，手工修改会被 `--check` 拦下。
- 新增错误码/常量：头文件与 YAML 同一轮次添加，值只追加不改；`--verify-header` 会拦截 YAML 漏项、多项与值漂移。
- `include/yc/*.h` 为上游事实，本目录任何脚本不得改写头文件。
- 版本宏（`yc_version.h`）不进绑定；非数值声明宏（`YC_API` / `YC_CALL` / `YC_EXTERN_C_*`）自动排除。

## 工具链冒烟（生成后建议跑一次）

```bash
python3 -c "import sys; sys.path.insert(0,'bindings/python'); import yc_common_error_codes, yc_common_constants"
/usr/bin/swiftc -parse bindings/swift/*.swift
# TS：借助 app_palyer/mini-player-electron 的本地 tsc，--noEmit 严格检查
# C#：本机无 dotnet，以人工审查兜底
```
