# 第三方许可声明（NOTICE）

本技能包含两组第三方内容，许可声明如下；组织方式与中文说明部分 © 2026 杨充。

## 一、Anthropic 官方技能（Apache License 2.0）

docx、xlsx、pptx、pdf、doc-coauthoring 五个模块的脚本与参考文档迁移自
[anthropics/skills](https://github.com/anthropics/skills)（Anthropic 官方仓库，Apache License 2.0）。

- 许可证全文：本目录 [Apache-License-2.0.txt](./Apache-License-2.0.txt)，对上述五个模块整体适用；
- doc-coauthoring 上游未单独附带 LICENSE 文件，按仓库整体 Apache-2.0 授权；
- 各模块原始版权归 Anthropic PBC；references/ 中的文档为本技能的中文译本（命令、代码与脚本原文未改动）。

## 二、Microsoft markitdown（MIT License）

md 模块（`scripts/md/` 的转换器框架与各转换器）迁移自
[microsoft/markitdown](https://github.com/microsoft/markitdown)（MIT License）。

- 许可证全文：本目录 [markitdown-LICENSE](./markitdown-LICENSE)；
- 原始版权归 Microsoft Corporation；适配改写点见 `references/md.md` 文末「来源与适配」。

## 三、合规说明

- Apache-2.0 与 MIT 均允许商业再分发，前提是保留上述许可与版权声明，本目录即为其 NOTICES 载体；
- 顶层 `SKILL.md` 与 `README.md` 亦注明来源；
- 不使用 Anthropic 或 Microsoft 的商标做背书。
