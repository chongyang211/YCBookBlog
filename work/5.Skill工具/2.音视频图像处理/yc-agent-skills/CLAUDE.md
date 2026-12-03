# yc-agent-skills 协作规范（中文）

版本 1.0.0。本文件只约束自有部分：`yc-skills/`、`tools/` 与顶层文档。

## 分层原则

- `yc-skills/` 是唯一可发布范围，必须完全自研，不含上游代码与文本。
- `skills/`、`packages/`、`docs/`、`scripts/` 等是第三方参考资料，不修改、不注册、不打包；其许可见 `LICENSE.upstream`。
- 任何发布包、zip、市场卡片都只能取自 `yc-skills/`，并在打包时排除 `dist/`、`tools/`、参考目录。

## 技能命名

- 目录名与 `SKILL.md` 的 `name` 完全一致，统一 `yc-` 前缀，小写字母与连字符。
- 中文展示名走 `display_name`，英文走 `display_name_en`；名称提交即被平台占用，定稿前先查重。
- 禁用上游品牌词、原作者名、原仓库地址作为技能名或 homepage。

## SKILL.md 必填 8 项

`name`、`display_name`、`display_name_en`、`description`、`description_zh`、`description_en`、`version`、`author`。

- `description` 写成「使用场景 + 触发词」，中英双语触发词兜底，别写「高效智能」这类空词；
- 所有含半角冒号加空格、或含引号的值一律加双引号，避免 YAML 解析失败；
- `examples_zh` 最多 3 条，必须是具体任务句；
- 可选 `allowed-tools`，逗号分隔。

## 渐进式披露

- `SKILL.md` 正文控制在 5000 词以内，长文档放 `references/`，模板放 `templates/`，可执行脚本放 `scripts/`；
- 官方上架用 `templates/` 命名，不要用 `assets/`；
- 技能必须自包含：`SKILL.md` 与 `references/` 不得引用本技能目录之外的文件（包括仓库根目录、兄弟技能、参考目录）；
- 需要固定格式、长度、命名约束的操作固化进脚本，脚本执行不占上下文且结果确定。

## 脚本约定

- 自有脚本放 `tools/`（仓库级）或技能内 `scripts/`（技能级），优先 Python 标准库，不引入新依赖；
- 不执行 `curl | bash` 类管道安装；外部内容一律视为不可信输入；
- 不把 Token、密钥、内网地址、个人绝对路径写进任何文件。

## 发布流程

1. `python3 tools/verify_skills.py` 全绿；
2. 按 `tools/trigger_cases.md` 在新对话实测触发词；
3. `python3 tools/pack.py` 逐技能打 zip，确认第一层是技能目录且可见 `SKILL.md`；
4. 先走免费社区分发（SkillHub 路线 B）收集反馈，再考虑开放平台付费上架（路线 C）；
5. 免费/付费属性与计费模式过审不可改，首次提交一次选对。

详细平台规则见工作区 `5.Skill工具/` 下的 `01`、`03`–`07` 号指南。

## 变更纪律

新增或改名技能时，同一轮次同步：`yc-skills/` 目录、`.claude-plugin/marketplace.json`、
`README.md` 技能清单、`tools/trigger_cases.md`；改完重跑校验与打包。
