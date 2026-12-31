# Tasks — app_palyer Qt 端安装包产出（CPack + macdeployqt/windeployqt）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-app-player-qt-packaging.md` + `plan-0-app-player-qt-packaging.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P0 | 手动 macdeployqt 部署验证 | 完成（发现转拷不重定位 + QML 栈误入两大问题） |
| P1 | CMake POST_BUILD 部署钩子 | 完成（含 deploy_fixup.cmake 收尾） |
| P2 | CPack 配置 | 完成（含 cpack_pre_sign.cmake 重签） |
| P3 | 图标接线 | 完成 |
| P4 | mac 真实出包 + 冒烟 | 完成（dmg 32.9MB；签名有效/otool 零残留/启动 OK 自动验证，播放点验待用户） |
| P5 | 文档与收尾 | 完成（README 打包章节重写 + ctest 回归过） |

## 任务清单

### Phase 0：手动部署验证
- [x] T0.1 对现有 build/MiniPlayer.app 手动 macdeployqt -verbose=2，核对各 Qt 框架与插件打入情况
- [x] T0.2 otool -L 递归检查无 /opt/homebrew 残留；遗漏则记录补部署参数

### Phase 1：POST_BUILD 钩子
- [x] T1.1 find_program 定位 macdeployqt/windeployqt；APPLE 分支 POST_BUILD 调 macdeployqt；未找到时 message(WARNING)
- [x] T1.2 WIN32/MSVC 分支对称 windeployqt（逻辑完整、验证登记风险）
- [x] T1.3 钩子只挂 MiniPlayer，miniplayer_tests 不部署

### Phase 2：CPack
- [x] T2.1 CPACK_PACKAGE_NAME/VENDOR/VERSION；mac Generator=DragNDrop；win=NSIS+TGZ 兜底
- [x] T2.2 include(CPack) 置文件末尾；确认 tests 不进包

### Phase 3：图标接线
- [x] T3.1 拷贝 Tauri 图标 → resources/app.icns、app.ico；MACOSX_BUNDLE_ICON_FILE + MACOSX_PACKAGE_LOCATION
- [x] T3.2 Windows：src/app.rc 一行 ICON 引用，仅 WIN32 分支加入源

### Phase 4：mac 出包 + 冒烟
- [x] T4.1 cmake --build + cpack -G DragNDrop 产出 .dmg
- [x] T4.2 隔离验证：otool 无 Homebrew 残留 + 挂载运行；播放点验待用户

### Phase 5：文档
- [x] T5.1 README 打包章节重写（cpack 全流程、windeployqt/NSIS 待验证标注、common_abi 静态链接说明 FR-4）

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-30 | accepted-as-is | 不新建 `feature/0-app-player-qt-packaging` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |
| 2026-12-30 | plan-updated | macdeployqt 实测两问题：①纯 Widgets 应用被拖入 virtualkeyboard 插件 + 整个 QML 栈（QtQuick/QtQml*/QtVirtualKeyboard* 共 7 框架，应用零消费）；②转拷框架（QtDBus/QtQmlMeta 等）不重定位、残留 /opt/homebrew 绝对路径，二次 macdeployqt 不自愈 | 新增 packaging/deploy_fixup.cmake：剪枝 + install_name_tool 重定位 + ad-hoc 重签，POST_BUILD 链内执行 |
| 2026-12-30 | plan-updated | CPack 出包签名踩坑：install 步 RPATH 修补使 POST_BUILD 的 ad-hoc 签名失效（Apple Silicon 拒载）；必须挂 CPACK_PRE_BUILD_SCRIPTS（POST_BUILD_SCRIPTS 在包产出后才跑改不到 dmg）；staging 变量名为 CPACK_TEMPORARY_INSTALL_DIRECTORY（TEMP_PACKAGE_INSTALL_DIRECTORY 不存在） | 新增 packaging/cpack_pre_sign.cmake |
| 2026-12-30 | pending-decision | spec 验收"播放本地音频+视频"：签名/隔离/启动已自动验证，实际播放需人工点验（dmg 挂载于 /Volumes/MiniPlayer-0.1.0-Darwin 1） | 等用户点验后勾选 |

## 阻塞记录

（无）

## 完成定义（DoD）

- macdeployqt 后 otool 无 Homebrew 残留；cpack 产出 dmg；部署后 app 独立启动（自动验证部分）；win 侧 CMake 逻辑完整 + 风险登记；README 打包章节可执行 + 静态链接结论；spec 验收勾选 + 修订记录回流。
