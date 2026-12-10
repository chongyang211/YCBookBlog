# Office 文档工具箱（office-skill）

> 一句话：让 AI 直接搞定 **Word、Excel、PPT、PDF** 四类 Office 文件的创建、读取、编辑与表单填写，附 Markdown 互转与结构化文档协作写作流程。
> 五个模块（docx / xlsx / pptx / pdf / doc-coauthoring）迁移自 Anthropic 官方 [skills](https://github.com/anthropics/skills) 仓库（Apache-2.0），脚本与参考文档原文未改动；md 模块转换器迁移自 [Microsoft markitdown](https://github.com/microsoft/markitdown)（MIT）；中文组织与说明 © 2026 杨充。

## 目录结构

```text
office-skill/
├── SKILL.md                 # 技能定义：frontmatter + 模块路由 + 通用纪律
├── README.md                # 本文件
├── references/              # 各模块详细参考（渐进式披露，按需加载）
│   ├── docx.md              # Word 模块完整指令
│   ├── xlsx.md              # Excel 模块完整指令
│   ├── pptx.md              # PPT 模块完整指令
│   ├── pdf.md / pdf-reference.md / pdf-forms.md   # PDF 主文档 + 参考 + 表单专题
│   ├── doc-coauthoring.md   # 结构化文档协作写作方法论
│   ├── convert.md           # Markdown ↔ Office 转换（自研模块）
│   ├── md.md                # 通用格式 → Markdown（迁移自 Microsoft markitdown）
│   └── licenses/            # Apache-2.0 许可证副本 + markitdown MIT 许可证副本
└── scripts/
    ├── docx/                # Word 工具 + 共享 OOXML 校验库 office/ + 批注模板 templates/
    ├── xlsx/                # recalc.py + 校验库
    ├── pptx/                # 页面工具 + apply_theme.js + 校验库
    ├── pdf/                 # 表单提取/填写、结构检查、转图等 8 个脚本
    ├── convert/             # md↔docx、md→pptx、pptx→md、md↔xlsx 共 6 个自研脚本
    └── md/                  # md_convert.py 统一入口 + markitdown 六个转换器（html/csv/epub/rss/ipynb/纯文本）
```

## 安装使用

### WorkBuddy 客户端（本地自用）

1. 把 `office-skill/` 整个文件夹压成 zip（**压缩文件夹本身**：zip 解开后第一层是 `office-skill/`，`SKILL.md` 就在它下面）；
2. 「专家·技能·连接器」→「技能」→「添加技能」→「上传技能」；
3. 新对话直接说："把这份 Excel 数据做成图表"或"填这份 PDF 表单"。

### SkillHub / 开放平台

[skillhub.cn](https://skillhub.cn/) 实名认证后「发布 Skill」，或走 [open.workbuddy.cn](https://open.workbuddy.cn/) 上架（可付费）。流程见 `../01.WorkBuddy发布Skill操作指南.md`。

## 环境依赖

| 依赖 | 用途 |
|---|---|
| Python 3 + 各模块 pip 包（见 references 各文档开头） | 全部脚本 |
| pandoc | convert 模块 md↔docx、md→pptx |
| beautifulsoup4、markdownify、defusedxml | md 模块 html/epub/rss 转换器 |
| LibreOffice | xlsx 公式重算、文件转图、md→pdf 中转 |
| Node.js | pptx 主题脚本 |

缺依赖时对应脚本会报错，装好再继续；各参考文档开头有精确清单。

## 发布前自检

- [ ] 新对话说"做个 Word/Excel/PPT/PDF 任务"确认技能能自动调起；
- [ ] `python3 -c "import yaml;yaml.safe_load(open('SKILL.md').read().split('---')[1])"` 解析通过；
- [ ] zip 第一层是 `office-skill/` 目录，不含 `__pycache__`、`.pyc`、`.DS_Store`。

## 版权

docx、xlsx、pptx、pdf、doc-coauthoring 模块的原始内容版权归 Anthropic PBC（Apache-2.0，许可副本在 `references/licenses/`）；md 模块的转换器框架与六个转换器版权归 Microsoft Corporation（MIT，许可副本 `references/licenses/markitdown-LICENSE`，适配改写点见 `references/md.md`）；convert 模块、md 模块统一 CLI 入口与本技能的目录组织、中文说明、`SKILL.md` 正文 © 2026 杨充。
