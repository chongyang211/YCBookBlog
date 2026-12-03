# 更新记录

[English](./CHANGELOG.md) | 中文

## 1.0.0 - 2026-12-03

首个自有版本。完整条目见 [CHANGELOG.md](./CHANGELOG.md)，此处列要点：

- 新建 `yc-skills/` 自研技能集，22 个技能中文重写、统一 `yc-` 前缀、补齐发布标准 8 字段；
- `yc-pptx-automation` 完成首批完整实现（中文设计系统、场景模板、自研校验脚本）；
- 新增 `tools/` 下的校验、打包脚本与中文触发词清单；
- 顶层品牌与许可证自有化，原 MIT 许可全文保留在 `LICENSE.upstream`，第三方参考资料原样保留且不进发布包。

边界：本版 21 个技能为自研指令层，不带上游实现脚本；发布包 clean-room 口径仅适用于 `yc-skills/` 产物。
