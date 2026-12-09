# 演示文稿自动化（pptx-automation）

> 一句话：让 AI 直接产出**能拿去汇报的 PPT**，而不是一段"PPT 大纲"。
> v2.0 起为**完全自研实现**：工作流、设计系统、全部脚本均为原创；起草时参考了公开的 OOXML 规范与社区通行的 pptxgenjs 使用经验，未复制任何第三方代码或文档文本。

## 它能干什么

| 你说 | 它做 |
|---|---|
| "把这份大纲做成 15 分钟的工作汇报 PPT" | 按「定盘→生成→验收」三段推进：选场景模板、pptxgenjs 生成结构化文稿、自动套主题色 |
| "读一下这份 PPT 讲了什么" | `deck_extract` 提取每页标题、正文、表格、图表数据、演讲备注 → Markdown |
| "把新数据填进这份模板" | `slide_dup` 复制页（自动登记）、改 XML、`slide_clean` 清孤儿、`deck_check --original` 基线校验 |
| "交付前检查一遍" | 三道关：内容提取通读 → 结构校验（危险色值/堆叠图标签位/双轴声明/页面登记）→ 逐页视觉网格 |

## 自研工具链（scripts/，8 个）

| 工具 | 干什么 |
|---|---|
| `deck_extract.py` | 全稿读成结构化 Markdown |
| `deck_check.py` | 结构与损坏模式检查（zip/XML/页面登记/危险色值/图表陷阱/重复关系），支持 `--original` 模板基线过滤 |
| `deck_theme.py` | 场景主题 JSON（12 色 + 字体）写进文稿主题部件 |
| `slide_dup.py` | 复制页并自动完成内容类型、关系、sldIdLst 三方登记（目录/文件双模式） |
| `slide_clean.py` | 清理孤儿页面与无引用媒体/图表/嵌入件（rels 按约定保留） |
| `deck_convert.py` | pptx→pdf→逐页图片，缺依赖给中文安装提示并优雅退出 |
| `deck_thumbs.py` | 逐页缩略图 + 标号拼贴网格（挑版式/视觉 QA） |
| `doctor.py` | 环境探针：核心/生成/视觉三档能力位、中文安装提示、`--json` 输出（**云端上架前必跑**） |

## 中文场景资产

- `references/design-system.md`：中文字体栈（微软雅黑/苹方/思源黑体）、字号层级、中文排版细则（行首标点、数字单位不拆行、中英空格）、版式六件套、**双重禁忌清单**（AI 生成味 + Office 老干部味都不许出现）；
- `templates/scenes/`：五个场景预设，各含页序、每页要点、场景规则与配套 12 色主题——
  - `weekly-report.json` 工作汇报（蓝灰，白底）
  - `defense.json` 项目答辩/结题（学术素雅，米白 + 宋体）
  - `roadshow.json` 产品路演/融资（深空，深底荧光强调）
  - `teaching.json` 教学课件/培训讲义（课堂清朗，18pt 起投屏可读）
  - `gov-report.json` 政务汇报/单位工作报告（公文端方，黑体+宋体，白底）

## 3 分钟上手

### WorkBuddy 客户端（本地自用）

1. 把 `pptx-automation/` 整个文件夹压成 zip（**压缩文件夹本身**：zip 解开后第一层是 `pptx-automation/`，`SKILL.md` 就在它下面，不要只塞一个裸的 `SKILL.md`）；
2. 「专家·技能·连接器」→「技能」→「添加技能」→「上传技能」；
3. 新对话直接说："把这份大纲做成工作汇报 PPT"。

### SkillHub 社区发布

[skillhub.cn](https://skillhub.cn/) 实名认证 → 「发布 Skill」→ 传同一个 zip → 提交审核，通过后市场可搜「演示文稿自动化」。完整路线（含开放平台付费上架）见 `../03.pptx技能改造方案.md`。

### 其他平台

遵循 Agent Skills 标准（SKILL.md + 资源目录），把目录放进对应 Agent 的技能目录即可（如 Claude Code 的 `~/.claude/skills/`）。

## 环境依赖

| 依赖 | 用途 | 缺了会怎样 |
|---|---|---|
| `pptxgenjs`（npm） | 新建文稿 | 只影响"创建"；读取/编辑/检查不受影响 |
| `python-pptx` `defusedxml`（pip） | 提取、校验、主题、复制、清理 | 核心工具不可用（必装） |
| `Pillow`（pip） | 缩略图拼贴网格 | 退化为仅逐页图 |
| LibreOffice + Poppler | 文稿转 PDF/图片 | 视觉 QA 不可用，工具会给中文安装提示并降级 |

> 云端环境（如开放平台付费资产）先验证依赖再上架；无法保证时在说明里写清"生成需本地环境，提取/编辑/检查全平台可用"。

## 快速验证清单（装完先跑）

- [ ] 新对话说"做个 PPT"，技能自动调起（触发词：PPT、幻灯片、演示、汇报、答辩、路演、.pptx）
- [ ] `python3 scripts/deck_extract.py 某文件.pptx` 输出结构化 Markdown
- [ ] `python3 scripts/deck_check.py 某文件.pptx` 打印「通过」
- [ ] `python3 scripts/doctor.py` 三个能力位符合你的环境预期
- [ ] `python3 ../tests/preflight.py .` 发布前自检全 PASS（在技能目录内执行）
- [ ] 生成的文件 PowerPoint / WPS 都能正常打开

## 目录结构

```
pptx-automation/
├── SKILL.md                    # 技能定义（v2.0 自研工作流）
├── README.md                   # 本文件
├── references/
│   └── design-system.md        # 中文演示设计系统
├── templates/scenes/           # 场景预设（页序+规则+主题色）
│   ├── weekly-report.json
│   ├── defense.json
│   ├── roadshow.json
│   ├── teaching.json
│   └── gov-report.json
└── scripts/                    # 自研工具链（8 个）
```

> 另有 `bundled/`：从上游 [anthropics/skills](https://github.com/anthropics/skills) 整体迁入的 **19 个官方技能参考副本**（第三方 Apache-2.0），只作对照，**不进发布 zip**；清单见 `bundled/manifest.json`，说明见 `bundled/README.md`。

## 版权

© 2026 杨充。保留所有权利。个人与团队内部使用免费；二次分发或商业集成请联系作者。本技能不包含、也不代表任何第三方平台的官方产品。
