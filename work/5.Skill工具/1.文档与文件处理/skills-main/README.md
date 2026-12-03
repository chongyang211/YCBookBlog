# Agent Skills 快速入手（中文）

> 本文件原为 Anthropic 官方 `skills` 仓库的英文整仓说明，现改写为**中文快速入手文档**。
> 仓库内 `skills/`、`spec/`、`template/` 的内容未改动，仍是官方示例（Apache 2.0），仅作规范参考；
> 本文件及同一工作区下的自有技能包遵循各自声明的许可，见对应 `LICENSE` 文件。

## 一、Skill 是什么

一个 Skill 就是一个文件夹：顶层放 `SKILL.md`（YAML frontmatter + Markdown 指令），可选再放 `references/`（长文档）、`scripts/`（可执行脚本）、`templates/`（模板）。Agent 启动时只读元数据判断是否要用，命中后才读正文，需要时再按需加载资源，这叫**渐进式披露**。

所以两件事比代码更重要：

- `description` 写清**具体触发场景**和触发词，别写「高效智能」这类空词；
- 长文档放 `references/`，格式与命名约束固化进 `scripts/`，别堆进正文。

## 二、3 分钟创建第一个技能

```text
my-skill/
├── SKILL.md
├── references/     # 可选
├── scripts/        # 可选
└── templates/      # 可选（上架国内平台时用这个名字，不用 assets/）
```

最小 `SKILL.md`：

```yaml
---
name: my-skill
display_name: 我的技能
display_name_en: My Skill
description: "当用户要整理周报时使用；触发词：周报、工作记录；输出结构化 Markdown"
description_zh: "把零散工作记录整理成周报"
description_en: "Turn work notes into a structured weekly report"
version: 1.0.0
author: "你的名字"
examples_zh:
  - "把这些提交记录整理成本周周报"
---

# 技能指令正文
1. 先确认输入材料是否齐全，缺什么明确追问。
2. 按项目分组整理，不编造未提供的结论。
```

四条硬规矩：

1. `name` 小写连字符，且与目录名完全一致；
2. 国内平台（WorkBuddy 开放平台）要求上面 8 个字段齐全，`examples_zh` 最多 3 条；
3. YAML 值里出现半角「冒号 + 空格」必须加引号，否则报 `mapping values are not allowed`；
4. 打包 zip 时**压缩目录本身**，让 zip 第一层能看到 `SKILL.md`。

## 三、安装

| 客户端 | 做法 |
|---|---|
| WorkBuddy / CodeBuddy | 「技能 → 添加技能 → 上传技能」导入 zip；或放到工作区 `.codebuddy/skills/` |
| Claude Code | 放到 `~/.claude/skills/`，或用 `/plugin marketplace add` 注册市场 |
| Codex | 放到项目 `.agents/skills/` |
| 其他 Agent | 遵循 Agent Skills 标准，把技能目录放进对应技能目录即可 |

只装真正会用的几个：每加载一个技能，Agent 每次运行都要多占一份上下文。

## 四、发布到国内平台

按路线分三层，别把入口搞混：

| 路线 | 入口 | 产出 |
|---|---|---|
| 本地自用 | 客户端「上传技能」 | 只装在自己机器 |
| 社区分发 | SkillHub、扣子技能商店、华为云 Skill 市场、小红书 RED Skill | 进目录，可被搜到 |
| 官方商店结算 | WorkBuddy 开放平台、支付宝 Skill Pay、腾讯 SkillHub SkillPay、阿里云 OneKey Skill | 可定价变现 |

分步操作见同工作区 `5.Skill工具/` 下的指南：

- [01.WorkBuddy发布Skill操作指南](../../01.WorkBuddy发布Skill操作指南.md)
- [03.Coze技能商店](../../03.Coze技能商店发布Skill操作指南.md) · [04.支付宝SkillPay](../../04.支付宝SkillPay上架Skill操作指南.md) · [05.腾讯SkillHub](../../05.腾讯SkillHub付费技能上架操作指南.md) · [06.华为云](../../06.华为云Skill市场发布Skill操作指南.md) · [07.其他平台速查](../../07.其他可发布Skill平台速查.md)

## 五、按本文档执行（自有技能包）

本工作区另有一套自研中文技能集 `yc-agent-skills`，位于 `../../2.音视频图像处理/yc-agent-skills/yc-skills/`，按本文档第二节的标准组织。在 `5.Skill工具/` 目录下按顺序执行：

```bash
cd "2.音视频图像处理/yc-agent-skills"

# 1. 校验 8 字段、命名、引用、敏感信息与注册清单
python3 tools/verify_skills.py

# 2. 逐技能打成可上传 zip（产物在 dist/）
python3 tools/pack.py

# 3. 演示文稿自动化技能的功能自测
python3 yc-skills/yc-pptx-automation/scripts/deck_plan.py --demo
python3 yc-skills/yc-pptx-automation/scripts/deck_audit.py --self-test
```

第 4 步是人工验收：把 `dist/yc-pptx-automation.zip` 装进 WorkBuddy，按 `tools/trigger_cases.md` 在**新对话**里跑 5 句中文说法，记录是否自动调起。前 3 步能自动判定，第 4 步不能，不要写成「已通过」。

## 六、发布前自检

- [ ] 顶层有 `SKILL.md`，`name` 与目录名一致
- [ ] 8 个必填字段齐全，中英文展示名与简介都有
- [ ] `description` 写了触发词，示例是具体任务句
- [ ] 引用文件都在包内，无 `node_modules`、日志、私人截图
- [ ] 无硬编码 Token、密钥、内网地址、客户数据、个人绝对路径
- [ ] 在新对话里实测 5 个问题，边界与红线写清楚
- [ ] 名称未被占用；免费/付费属性一次选对（过审不可改）
- [ ] 审核通过后手动点「发布」，确认状态为「已发布」

## 七、规范与出处

- Agent Skills 规范：https://agentskills.io
- 官方说明：https://support.claude.com/en/articles/12512176-what-are-skills
- 创建自定义技能：https://support.claude.com/en/articles/12512198-creating-custom-skills
- 工程实践：https://anthropic.com/engineering/equipping-agents-for-the-real-world-with-agent-skills
- 本仓库 `skills/` 内的官方示例为演示与教学用途，Apache 2.0，正式使用前请在自己的环境充分测试。
