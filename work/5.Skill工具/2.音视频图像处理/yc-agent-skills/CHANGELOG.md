# Changelog

English | [中文](./CHANGELOG.zh.md)

## 1.0.1 - 2026-12-03

### 变更

- 产物目录由下载名 `baoyu-skills-main` 重命名为 `yc-agent-skills`，去掉第三方品牌与 `-main` 后缀。
- `package.json`、`.claude-plugin/marketplace.json`、README、协作规范、版权声明中的品牌名同步统一。
- `skills-main/README.md` 中的技能包路径同步更新；校验、打包与功能自测全部重跑通过。

## 1.0.0 - 2026-12-03

首个自有版本。本文件只记录 `yc-skills/`、`tools/` 与顶层自有文档的变更；第三方参考资料的历史变更不在本仓库维护范围。

### 新增

- 建立 `yc-skills/` 自研技能集，22 个技能全部中文重写，统一 `yc-` 前缀。
- 每个 `SKILL.md` 按 WorkBuddy 发布标准补齐 8 个必填字段，触发词中英双语。
- `yc-pptx-automation`（演示文稿自动化）完成首批完整实现：中文设计系统、3 个场景模板、自研校验脚本。
- 新增 `tools/verify_skills.py`（字段、命名、密钥、引用完整性校验）与 `tools/pack.py`（逐技能打 zip）。
- 新增 `tools/trigger_cases.md` 中文触发词验收清单。

### 变更

- 顶层品牌、许可证、协作规范、插件清单改为自有口径。
- 原 MIT 许可全文与版权声明保留为 `LICENSE.upstream`；`skills/`、`packages/` 等第三方参考资料原样保留，明确不进发布包、不注册市场。

### 边界

- 本版 21 个技能为自研指令层，不携带上游实现脚本；需要外部能力时按各技能说明调用本机工具。
- 发布包的 clean-room 口径仅适用于 `yc-skills/` 产物。
