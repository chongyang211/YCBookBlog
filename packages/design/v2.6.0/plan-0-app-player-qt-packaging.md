# Plan — app_palyer Qt 端安装包产出（CPack + macdeployqt/windeployqt）

> **Story ID**: `0`（占位；关联 spec：`spec-0-app-player-qt-packaging.md`，Status: draft）
> **Plan Status**: draft（可与 electron-packaging 并行）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 Qt 端定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/app_palyer/mini-player-qt/`）
> **Branch**: `feature/0-app-player-qt-packaging`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

现状：`CMakeLists.txt`（222 行）仅有末尾一条 `install(TARGETS MiniPlayer ...)`（L219-222），零 CPack、零 deployqt。本 plan 分三层补齐：①构建后自动部署（macdeployqt/windeployqt 的 POST_BUILD 钩子）②CPack 配置（mac DragNDrop / win NSIS）③真实验证。`common_abi` 静态链接（`YcCommon::yc_common_static` PUBLIC 链入 miniplayer_lib，L132）已由 otool 核实——**无需任何原生库拷贝步骤**，此结论将文档化（spec FR-4）。

### 侦察核实的关键事实

- 构建环境：`cmake_minimum_required 3.21`、Ninja、Release、Homebrew **Qt 6.12.0**（`/opt/homebrew/opt/qt`，qmake 实测）、`CMAKE_INSTALL_PREFIX=/usr/local`。
- 目标形态：`qt_add_executable(MiniPlayer WIN32 MACOSX_BUNDLE ...)`（L137-139）；mac Bundle 属性已设 bundle name/version/identifier `com.yccoding.miniplayer`（L188-198），但 **`CFBundleIconFile` 为空**（无图标资源，全项目无 icns/ico）；**无 QML**（纯 QtWidgets + Multimedia/MultimediaWidgets/Sql，QML grep 零命中）→ macdeployqt 无需 QML 扫描。
- `common_abi` 接入：`find_package(YcCommon 1 QUIET)` 失败则回退 `add_subdirectory(../../common_abi ... EXCLUDE_FROM_ALL)` 并强制 `YC_BUILD_STATIC=ON`（L47-56）；无 `YC_COMMON_CORE_DIR` 机制（与 common_abi→common_core 的方式不同，勿混淆）。
- 测试：`enable_testing()` 在 `Qt6Test_FOUND` 分支内（L201-216），单一 `miniplayer_tests` 可执行 + 单一 `add_test`（offscreen 环境）；测试目标未列入 install（安全）。
- `resources/` 仅 `style.qss`（经 `qt_add_resources` 打进二进制）；`main.cpp` 无 `setWindowIcon`。
- macdeployqt 预期位置：`/opt/homebrew/opt/qt/bin/macdeployqt`（与 Qt6::qmake 同级 bin 目录）。
- 现 `build/MiniPlayer.app` 未部署 Qt 框架，跨机不可运行（spec 背景结论）。

## 改动范围

```
# 修改
mini-player-qt/CMakeLists.txt
  # Phase 1：POST_BUILD 钩子（mac→macdeployqt；WIN32/MSVC→windeployqt），find_program 定位工具
  # Phase 2：include(CPack) + CPACK_* 配置（DragNDrop / NSIS / TGZ 兜底）
  # Phase 3：图标接线（MACOSX_BUNDLE_ICON_FILE + .ico/.rc for Windows）
mini-player-qt/resources/app.icns、app.ico          # 复用 project Tauri 图标（占位）
mini-player-qt/src/app.rc                           # Windows 图标资源文件（一行 ICON 引用）
mini-player-qt/README.md                            # 打包章节重写（现 L47 仅 windeployqt 一处提及且未实现）+ 静态链接说明（FR-4）
```

## 实施步骤

### Phase 0：手动部署验证（前置，1 小时）
1. 对现有 `build/MiniPlayer.app` 手动执行 `/opt/homebrew/opt/qt/bin/macdeployqt build/MiniPlayer.app -verbose=2`，观察输出：Qt Core/Gui/Widgets/Multimedia/MultimediaWidgets/Sql 各框架是否全部打入、有无插件遗漏警告（Multimedia 后端插件是常见遗漏点）。
2. `otool -L` 递归检查可执行与各插件依赖：不应再解析 `/opt/homebrew/...`。若发现遗漏依赖，记录需补充的部署参数（如 `-always-overwrite`、手动补插件）。

### Phase 1：CMake POST_BUILD 部署钩子（半天）
3. `find_program(MACDEPLOYQT_EXECUTABLE macdeployqt HINTS "${Qt6_DIR}/../../../bin")`；APPLE 分支加 `add_custom_command(TARGET MiniPlayer POST_BUILD COMMAND ${MACDEPLOYQT_EXECUTABLE} $<TARGET_BUNDLE_DIR:MiniPlayer> ...)`；工具未找到时 `message(WARNING)`（不静默失败，spec 非功能要求）。
4. WIN32/MSVC 分支对称加 `windeployqt $<TARGET_FILE:MiniPlayer>`（本机为 mac，此分支逻辑编写完整、实际验证登记风险）。
5. 钩子仅在**非测试目标**上挂（`miniplayer_tests` 不部署）。

### Phase 2：CPack 配置（半天）
6. `set(CPACK_PACKAGE_NAME "MiniPlayer")`、`CPACK_PACKAGE_VENDOR "YCCoding"`、`CPACK_PACKAGE_VERSION ${PROJECT_VERSION}`、`CPACK_RESOURCE_FILE_LICENSE`（如无 LICENSE 文件则先跳过并记录）。
7. macOS：`CPACK_GENERATOR "DragNDrop"`；现有 `install(TARGETS MiniPlayer BUNDLE DESTINATION .)` 已兼容（装到卷根 `.app`）。注意 `CMAKE_INSTALL_PREFIX=/usr/local` 仅影响 `cpack` 前的 staging，DragNDrop 产物用 `CPACK_PACKAGING_INSTALL_PREFIX` 不必额外干预，实测确认。
8. Windows：`CPACK_GENERATOR "NSIS"`（+ `TGZ` 兜底——NSIS 工具链 mac 主机不可用时 zip 包仍可产出）。
9. `include(CTest)`/`include(CPack)` 放文件末尾；确认 `cpack` 不把 `miniplayer_tests` 打进包（未 install 即不会）。

### Phase 3：图标接线（半天）
10. 从 `project/frontend/apps/web/src-tauri/icons/` 拷贝 `icon.icns → resources/app.icns`、`icon.ico → resources/app.ico`（同品牌占位，与 Electron 打包 plan 的 D2 一致）。
11. macOS：`set_target_properties(MiniPlayer PROPERTIES MACOSX_BUNDLE_ICON_FILE app.icns)` + `set_source_files_properties(resources/app.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)` 并加入目标源。
12. Windows：新增 `src/app.rc`（`IDI_ICON1 ICON "resources/app.ico"`）加入 `qt_add_executable` 源列表（仅 WIN32 分支）。

### Phase 4：mac 真实出包 + 冒烟（半天）
13. `cmake --build build && cpack -G DragNDrop --config`（或默认）产出 `.dmg`。
14. 隔离性验证：挂载后直接运行 `.app`，`otool -L` 确认无 Homebrew 残留；如需强隔离，临时 `mv /opt/homebrew/opt/qt` 前先做只读检查（不实际动系统，或用 `DYLD_PRINT_LIBRARIES` 观察）。
15. 冒烟：播放 1 个本地音频 + 1 个视频；`qt_add_resources` 打进二进制的 style.qss 应正常生效（验证资源路径无相对依赖）。

### Phase 5：文档与收尾（半天）
16. README 打包章节重写：`cpack -G DragNDrop` 全流程、Windows 侧 windeployqt/NSIS 步骤（待真机验证标注）、`common_abi` 静态链接无需额外部署的说明（spec FR-4）。
17. Windows 真机验证：有环境则 `cmake --build && cpack -G NSIS` + 安装冒烟；无则风险项登记（同 Electron plan 的处理模式）。

## 依赖关系

- 无前置 plan 依赖（Qt 端不消费 shared-contract 的 TS 包）；与 electron-packaging plan 并行。
- 与 `plan-0-app-player-feature-parity.md` 的 Qt 侧修复（FR-6 D3/FR-8）会改 `PlayerService.cpp`——先出包会立刻过期，建议 feature-parity 先行或紧随其后重出包。

## 风险与应对

| 风险 | 应对 |
|---|---|
| macdeployqt 遗漏 Multimedia 后端插件 | Phase 0 步骤 1 的 verbose 输出逐项核对；遗漏则补 `-always-overwrite` 或手动 install(FILES) 插件到 bundle |
| Qt 6.12.0（Homebrew 最新）与 macdeployqt 的兼容性问题 | Phase 0 实测即验证；异常则记录具体报错并评估用 `qt6-deploy` 类替代工具 |
| NSIS 在 mac 主机不可产 | TGZ 兜底生成器已并列配置；NSIS 真实验证登记风险待 Windows 环境 |
| CMAKE_INSTALL_PREFIX=/usr/local 权限干扰 | 用 `cpack` 的 staging 机制（CPack 自身不 install 到系统），Phase 2 步骤 7 实测确认 |
| 图标占位与正式素材不一致 | 同 Electron plan：README 注明替换方式 |
| otool 隔离检查的"假阴性" | 用 `DYLD_PRINT_LIBRARIES=1` 运行时实测兜底（Phase 4 步骤 14） |

## 关键技术决策

- **D1**：部署走 CMake `POST_BUILD` 钩子而非独立 shell 脚本——开发构建与打包共用一条命令链，`cmake --build` 后 bundle 即自包含；CPack 打包的是已部署好的 bundle。
- **D2**：`common_abi` 静态链接结论直接写入 README（FR-4），**不做**任何 `resources/native` 类拷贝步骤（勿仿照 Electron 端做法）。
- **D3**：Windows 生成器 NSIS + TGZ 并列（zip 兜底保证 mac 主机至少可产出可分发物）。
- **D4**：图标复用 project Tauri 同品牌资产（与 Electron 打包 plan 一致的品牌占位策略）。
- **D5**：不做 dmg 视觉美化（CPACK_DMG_DS_STORE 等），spec 已列为非目标。

## 待确认项

- [x] Phase 0 macdeployqt 实测结论：QtQml/QML 栈误入（virtualkeyboard 插件拖入）+ 转拷框架不重定位；由 packaging/deploy_fixup.cmake 收尾解决，最终 otool 零残留。
- [ ] Windows 真机验证环境（用户配合）：windeployqt/NSIS 逻辑已写全，待 Windows 主机验证。
- [x] LICENSE 文件缺失：CPack 自动回退 GenericLicense 模板，不阻塞出包（实测确认）。
- [x] spec 回流：README L47 表述勘误已在 spec 修订记录登记。

## 预估复杂度

中低。约 2-2.5 个工作日；CMake 配置为主、源码仅加一个 .rc 与图标资源；核心不确定性集中在 Phase 0 的 macdeployqt 实测。
