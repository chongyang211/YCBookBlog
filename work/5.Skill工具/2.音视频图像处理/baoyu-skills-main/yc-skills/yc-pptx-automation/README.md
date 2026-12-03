# 演示文稿自动化（yc-pptx-automation）

> 一句话：把大纲变成能拿去汇报的演示文稿，而不是一段「PPT 大纲」。
> 自研实现：工作流、设计系统、场景预设与脚本均为原创编写，未复制第三方代码或文本。

## 它能干什么

| 你说 | 它做 |
|---|---|
| 「把这份大纲做成 15 分钟的工作汇报 PPT」 | 定场合与页序 → 选场景预设 → 输出逐页内容 → 交付前检查 |
| 「读一下这份 PPT 讲了什么」 | 逐页列出标题与要点，标注数据与出处 |
| 「交付前检查一遍」 | 跑 `deck_audit.py` 检查包结构与页面登记，缺依赖时明确标注 |

## 3 分钟上手

```bash
# 用内置示例跑页序规划
python3 scripts/deck_plan.py --demo --scene weekly-report

# 用自己的大纲
python3 scripts/deck_plan.py --outline 大纲.md --scene defense --output plan.json

# 检查一份 pptx（无需任何第三方依赖）
python3 scripts/deck_audit.py 某文件.pptx

# 没有现成文件时自测
python3 scripts/deck_audit.py --self-test
```

安装到 WorkBuddy：把 `yc-pptx-automation/` 整个目录压成 zip（**压缩目录本身**，zip 第一层能看到 `SKILL.md`），在「技能 → 添加技能 → 上传技能」导入；新对话直接说「做个 PPT」验证触发。

## 目录结构

```text
yc-pptx-automation/
├── SKILL.md                     # 8 个必填字段 + 三段工作流
├── README.md                    # 本文件
├── references/design-system.md  # 中文字体栈、排版细则、版式六件套、双重禁忌
├── templates/scenes/            # 官方上架用 templates/ 命名
│   ├── weekly-report.json       # 工作汇报（浅底蓝灰）
│   ├── defense.json             # 项目答辩（米白宋体）
│   └── roadshow.json            # 产品路演（深底荧光强调）
└── scripts/                     # 仅用 Python 标准库
    ├── deck_plan.py
    └── deck_audit.py
```

## 依赖与降级

| 能力 | 依赖 | 缺了会怎样 |
|---|---|---|
| 页序规划、结构检查 | 仅 Python 3 标准库 | 不受影响，全平台可用 |
| 生成 `.pptx` | 本机自备 `pptxgenjs` 等生成工具 | 明确降级为「页序 + 逐页文案 + 版式约束」，不假装产出文件 |
| 视觉检查 | 本机自备转换与预览工具 | 标注「视觉检查未执行」，不写成通过 |

> 若上架为云端付费资产，先在云端跑 `deck_audit.py --self-test`；生成能力不可保证时，商品说明必须写明「生成需本地环境，提取与检查全平台可用」。

## 验收清单

- [ ] 新对话说「做个 PPT」「把大纲变演示文稿」「检查一下这份 PPT」能自动调起
- [ ] `deck_plan.py --demo` 输出 7 页规划
- [ ] `deck_audit.py --self-test` 打印「通过」
- [ ] 打包 zip 第一层是 `yc-pptx-automation/`，内含 `SKILL.md`
- [ ] 包内无客户数据、密钥、个人绝对路径

## 版权

© 2026 杨充。保留所有权利；个人与团队内部使用免费，二次分发或商业集成请联系作者。本技能不包含、也不代表任何第三方平台的官方产品。
