# app_palyer Qt 端安装包产出（CPack + macdeployqt/windeployqt）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档与代码侦察整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-app-player-electron-packaging.md`（可并行）、`spec-0-app-player-shared-contract.md`、`spec-0-app-player-feature-parity.md`，其余见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表
> **Branch**: `feature/0-app-player-qt-packaging`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 7 项 + 决策点 4（用户已拍板：ad-hoc/不签名打通产出）。

## 背景

`app_palyer` 的 Qt 端（`packages/app_palyer/mini-player-qt/`）代码侦察证实：

- `CMakeLists.txt` 只有一条 `install()` 规则（第 218-222 行），仅把 `MiniPlayer` 目标安装到 `bin`/`.`，**没有任何 `CPACK_*` 配置**（全仓 grep `CPACK_` 零命中）。
- **没有任何部署脚本**：全仓 grep `macdeployqt`/`windeployqt` 零命中（仅 `CMakeLists.txt:218` 附近有一行注释、`README.md:47` 有一处文字提及，均未付诸实现）。
- Qt 版本为 **6.12.0**（Homebrew 安装），工程是纯 `QtWidgets`（无 `QtQuick`/QML），这简化了 `macdeployqt` 的使用方式（不需要 QML 导入扫描这一复杂环节）。
- **`common_abi` 在 Qt 端是静态链接**（链接目标 `YcCommon::yc_common_static`，经 `otool -L` 核实当前 `build/MiniPlayer.app` 的可执行文件中**没有**任何 `libyc_common.dylib` 的动态库引用）。这意味着**与 Electron 端不同，Qt 打包不需要单独拷贝/打包 `common_abi` 的原生动态库**——静态链接已经把其代码编进了可执行文件本身。
- 当前 `build/MiniPlayer.app` 没有部署任何 Qt Framework（未跑过 `macdeployqt`），该 `.app` 在非开发机（未装 Homebrew Qt 6.12）上无法运行。

本 spec 对齐 `design-0-ycbookblog-platform-upgrade.md` 决策点 4（用户已拍板方案 A）：补齐 CPack 配置 + `macdeployqt`/`windeployqt` 调用，打通 Qt 端 Win/macOS 安装包产出，同样采用 ad-hoc（不签名）方式。

## 目标

- 在 `CMakeLists.txt` 中新增 CPack 配置，macOS 侧产出可挂载的磁盘镜像安装包（`DragNDrop` 生成器），Windows 侧产出安装程序（NSIS 生成器，或等效可用生成器）。
- 新增 `macdeployqt` 调用步骤（构建后自定义命令或 CPack 预打包脚本），把 Qt 运行时框架/插件打入 `MiniPlayer.app`，使其能在未安装 Qt 的 macOS 机器上独立运行。
- 新增 `windeployqt` 调用步骤，同等打通 Windows 侧的 Qt DLL 依赖打包。
- 明确记录"由于 `common_abi` 静态链接，Qt 打包不需要额外的原生库拷贝步骤"，避免实施时误仿 Electron 端做法重复处理。
- 真实产出一次 macOS 安装包，验证部署后的 `.app` 在不依赖本机 Homebrew Qt 环境的情况下能独立启动并播放音视频。

## 非目标

- 不做正式代码签名/公证（同 Electron 端决策点 4 的取舍，ad-hoc 足以验证打包链路）。
- 不处理 Linux 侧打包（决策点 4 范围仅 Win/macOS）。
- 不升级 Qt 版本或改变现有 CMake 最低版本要求。
- 不修改播放器功能逻辑（队列/歌词/播放核心属于其他 spec 范围）。

## 用户故事

- 作为 Qt 播放器的维护者，我希望执行 `cpack` 就能产出一个真实可安装的 macOS 安装包，而不用手动摸索 `macdeployqt` 参数。
- 作为没有安装 Qt 开发环境的用户，我希望下载到的 Qt 版播放器能直接双击运行，不出现"找不到 libQt6Widgets.dylib"之类的动态库报错。
- 作为维护打包流程的开发者，我希望清楚知道 Qt 端打包和 Electron 端打包的关键差异（不需要额外打包原生 ABI 动态库），避免重复踩坑或做无用功。

## 功能需求

### FR-1：CPack 基础配置

- `CMakeLists.txt` 新增 `include(CPack)` 及必要的 `CPACK_PACKAGE_NAME`/`CPACK_PACKAGE_VERSION`/`CPACK_PACKAGE_VENDOR` 等基础字段。
- macOS 侧设置 `CPACK_GENERATOR` 包含 `DragNDrop`（产出 `.dmg` 风格的磁盘镜像）；具体是否同时支持 `Bundle` 生成器由实施者根据实际打包效果决定。
- Windows 侧设置 `CPACK_GENERATOR` 包含 `NSIS`（或若实施环境 NSIS 工具链不可用，记录风险项并评估 `ZIP`/`WIX` 等替代方案）。

### FR-2：macOS 侧 macdeployqt 集成

- 新增构建后处理步骤（CMake 自定义命令，在 `MiniPlayer` 目标构建完成后触发，或作为 CPack 打包前的预处理脚本），调用 `macdeployqt` 对 `MiniPlayer.app` 进行部署，把 Qt Core/Widgets/Multimedia/Sql 等已使用到的模块及其依赖的 Frameworks/插件打入 `.app` bundle。
- 部署后验证：`otool -L MiniPlayer.app/Contents/MacOS/MiniPlayer` 不应再解析到 Homebrew 路径（`/opt/homebrew/...`）下的 Qt 动态库（应指向 bundle 内部 `@executable_path/../Frameworks/` 路径）。

### FR-3：Windows 侧 windeployqt 集成

- 新增等效的构建后处理步骤，调用 `windeployqt` 把 Qt DLL 依赖拷贝到可执行文件同目录，确保打包产物在未安装 Qt 的 Windows 机器上能独立运行。
- 若实施环境不具备 Windows 构建/验证条件（本机为 macOS），允许本 FR 的"实际验证"部分降级为风险项，但 CMake/脚本层面的 `windeployqt` 调用逻辑仍需编写完整（供后续在 Windows 环境执行）。

### FR-4：明确 common_abi 静态链接对打包的影响（文档化）

- 在打包相关的 README 章节或脚本注释中明确说明：`common_abi` 在 Qt 端静态链接进可执行文件，**不存在**类似 Electron 端需要额外拷贝 `libyc_common.*` 动态库到打包资源目录的步骤；如未来 Qt 端改为动态链接 `common_abi`，需要重新评估此结论并补充对应的打包步骤（记录为假设前提）。

### FR-5：macOS 侧真实打包与冒烟验证

- 执行 `cpack`（或等效命令）产出 macOS 安装包，挂载/安装后启动 `.app`，验证：
  - 不依赖本机预装的 Homebrew Qt 即可启动（可通过临时移除/重命名 Homebrew Qt 库路径做隔离测试，或在干净环境验证，具体验证手段由实施者选择）。
  - 播放一个本地音频文件与一个本地视频文件均正常工作。

## 非功能需求

- **性能**：无特殊要求。
- **安全**：ad-hoc 不签名安装包会有 Gatekeeper 提示，用户已知悉并接受。
- **兼容性**：CPack/部署脚本改动不得影响现有 `cmake --build` 的常规开发构建流程（打包是构建之上的新增步骤，不应侵入式修改主构建目标）。
- **可维护性**：`macdeployqt`/`windeployqt` 调用路径（可执行文件查找方式）需要有清晰的查找/报错逻辑，避免在未安装对应 Qt 工具时静默失败或产出不完整的包。

## 数据结构 / API / 接口影响

本 spec 不涉及代码运行时逻辑变更，仅涉及构建/打包配置：

```
# 修改
mini-player-qt/CMakeLists.txt（新增 CPack 配置 + macdeployqt/windeployqt 构建后命令）
mini-player-qt/README.md（更新打包章节，替换"第 47 行提及但未实现"的占位描述为实际可执行步骤；补充 common_abi 静态链接不需要额外原生库打包的说明）
```

## 状态流转 / 业务流程

```
cmake --build build --target MiniPlayer
  → macdeployqt build/MiniPlayer.app（部署 Qt Frameworks，仅 macOS）
      / windeployqt build/MiniPlayer.exe（部署 Qt DLL，仅 Windows）
  → cpack（读取 CPACK_* 配置，产出 .dmg / NSIS 安装包）
  → 人工冒烟验证（独立环境安装/运行 → 播放音频+视频）
```

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| 本机未安装 `macdeployqt`/`windeployqt`（随 Qt SDK 一起分发，理论上 Homebrew Qt 应自带） | 打包脚本需要能检测工具是否存在并给出清晰报错，而不是静默跳过部署步骤产出一个实际不完整的包 |
| `common_abi` 未来改为动态链接 Qt 端（假设性场景，当前不成立） | 记录为假设前提，若未来发生需重新评估是否需要补充原生库拷贝步骤，不在本 spec 范围内提前处理 |
| Windows 侧 NSIS 工具链在 macOS 主机上不可用，无法交叉打包 | 本 spec 的 Windows 侧产出可能需要实际 Windows 环境才能完成/验证，记录为风险项，不阻塞 macOS 侧已完成的验证 |
| 部署后的 `.app` 仍残留对 Homebrew 路径的动态库引用（macdeployqt 遗漏某个间接依赖） | 需要用 `otool -L` 递归检查所有依赖，发现遗漏需要手动补充部署规则或检查是否有未被 macdeployqt 正确识别的插件依赖 |

## 验收标准

- [x] `CMakeLists.txt` 新增 CPack 配置，macOS 侧 `cpack` 执行后在构建目录产出 `.dmg`（或等效磁盘镜像）文件。
- [x] 产出的 `MiniPlayer.app` 经 `macdeployqt` 部署 + deploy_fixup 收尾后，`otool -L` 递归检查零 Homebrew 残留 路径下的 Qt 动态库。
- [ ] 部署后的 `.app` 在验证环境中能独立启动（已自动验证：挂载态签名有效 + 启动成功；**播放本地音频+视频人工点验待用户确认后勾选**）。
- [x] Windows 侧 `windeployqt`/CPack NSIS 配置已编写完整（本机为 mac 未实测，风险项已登记）；若未能在真实 Windows 环境验证，风险项中明确登记原因与后续验证条件。
- [x] README 打包章节更新为可实际执行的步骤说明，不再是"仅提及未实现"的占位描述。
- [x] README 或打包脚本注释中明确说明 `common_abi` 静态链接、不需要额外原生库打包步骤的结论。

## 测试点

- **正常路径**：macOS 侧 `cpack` 全流程无报错，产出安装包，冒烟验证播放音频+视频通过。
- **正常路径**：`macdeployqt` 部署后 `otool -L` 依赖检查全部指向 bundle 内部路径，无 Homebrew 残留引用。
- **边界条件**：故意在隔离/干净环境（无 Homebrew Qt）中运行部署后的 `.app`，验证确实能独立运行而非依赖本机开发环境的"假阳性"通过。
- **回归**：打包改动不影响现有 `cmake --build` 常规开发构建产出的可执行文件行为。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| Windows 侧真实构建/验证依赖 Windows 环境 | 实施环境为 macOS，`windeployqt`/NSIS 打包逻辑可以编写但可能无法在本轮完整验证，需要用户配合提供 Windows 环境 | open |
| `macdeployqt` 对 `QtMultimedia`/`QtSql` 等模块的插件依赖扫描是否完整 | 需要实测验证，部分 Qt 模块的插件（如多媒体后端插件）有时需要额外的 `-verbose`/`-always-overwrite` 参数或手动补充插件路径，具体以实测结果为准 | open |
| CPack 的 `DragNDrop` 生成器产出的磁盘镜像是否需要自定义背景图/布局（常见 dmg 美化） | 本 spec 不要求做视觉美化，只要求功能可用；若需要更美观的 dmg 布局，记录为后续可选优化项 | open |

## 实施备注

- 建议实施前先手动执行一次 `macdeployqt build/MiniPlayer.app --verbose=2`，观察其输出判断是否有遗漏依赖，再将该命令固化进 CMake 自定义命令/CPack 预处理脚本。
- `common_abi` 静态链接的结论已通过 `otool -L` 实测核实（`build/MiniPlayer.app` 当前可执行文件无 `libyc_common.dylib` 引用），实施时如发现与此结论不符（例如后续代码改动引入了动态链接），需要重新核实并更新本 spec 的 FR-4 结论。
- Windows 侧如无法在本轮环境验证，建议把 CMake/脚本逻辑写得尽量自解释（清晰的注释说明预期行为），便于用户后续在 Windows 环境独立验证时按说明操作。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 决策点 4（用户已拍板 ad-hoc 打通产出）与代码侦察（Qt 端零 CPack/零部署脚本现状、common_abi 静态链接实测结论）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-app-player-qt-packaging.md`）：①细节勘误——README 实际无 macdeployqt 字样（仅 windeployqt 一处提及，L47），本文"README.md:47 提及 macdeployqt"表述不准；②部署方案定为 CMake POST_BUILD 钩子（非独立脚本）；③图标来源与 Electron 打包 spec 同方案：复用 project Tauri 同品牌 icns/ico 占位；④本机工具链已核实（Homebrew Qt 6.12.0、Ninja、rustc 无关项） | — | AI |
| 2026-12-30 | 实施完成回流：①真实产出 `build/MiniPlayer-0.1.0-Darwin.dmg`（32.9MB），挂载态签名有效、otool 递归零 Homebrew 残留、启动成功、图标 app.icns 生效；②FR-2 实测补充：macdeployqt 有两大缺陷需 fixup 兜底（virtualkeyboard/QML 栈误入 + 转拷框架不重定位），新增 `packaging/deploy_fixup.cmake` 进 POST_BUILD 链——这是对"部署步骤=macdeployqt 调用"原文的重要补充；③FR-1/FR-3 实测补充：CPack 签名链路需 `CPACK_PRE_BUILD_SCRIPTS`（PRE/POST 语义差异踩坑）+ staging 变量名 CPACK_TEMPORARY_INSTALL_DIRECTORY，新增 `packaging/cpack_pre_sign.cmake`；④win 侧逻辑完整未实测（风险项登记）；⑤ctest 回归通过（tests 目标不受部署钩子影响） | tasks 偏离记录 4 条 | AI |
