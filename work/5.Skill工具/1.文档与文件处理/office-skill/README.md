# Office 文档工具箱（office-skill）

一句话：让 AI 直接搞定 **Word、Excel、PPT、PDF** 四类 Office 文件的创建、读取、编辑与表单填写，附通用格式转 Markdown 与结构化文档协作写作流程。

## 目录结构

```text
office-skill/
├── SKILL.md                 # 技能定义：frontmatter + 能力地图 + 思维图 + 纪律
├── README.md                # 本文件
├── pack.sh                  # 打包脚本：生成 office-skill.zip（排除 tests/ 与开发产物）
├── doc/                     # 给人读的梳理文档（背景/设计/功能/使用，每模块一篇）
│   └── 06.自测发布指南.md    # 自测与三条发布路线
├── tests/                   # 自动化测试（22 用例，run_tests.py）
├── references/              # 各模块详细参考（渐进式披露，按需加载）
│   ├── docx.md              # Word 模块完整指令
│   ├── xlsx.md              # Excel 模块完整指令
│   ├── pptx.md              # PPT 模块完整指令
│   ├── pdf.md / pdf-reference.md / pdf-forms.md   # PDF 主文档 + 参考 + 表单专题
│   ├── doc-coauthoring.md   # 结构化文档协作写作方法论
│   ├── md.md                # 通用格式 → Markdown（迁移自 Microsoft markitdown）
│   └── licenses/            # Apache-2.0 全文 + markitdown MIT 许可证 + NOTICE.md
└── scripts/
    ├── docx/                # Word 工具 + 共享 OOXML 校验库 office/ + 批注模板 templates/
    ├── xlsx/                # recalc.py + 校验库
    ├── pptx/                # 页面工具 + apply_theme.js + 校验库
    ├── pdf/                 # 表单提取/填写、结构检查、转图等 8 个脚本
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
| beautifulsoup4、markdownify、defusedxml | md 模块 html/epub/rss 转换器 |
| LibreOffice | xlsx 公式重算、文件转图 |
| Node.js | pptx 主题脚本 |

缺依赖时对应脚本会报错，装好再继续；各参考文档开头有精确清单。

## 发布前自检

- [ ] 新对话说"做个 Word/Excel/PPT/PDF 任务"确认技能能自动调起；
- [ ] `python3 -c "import yaml;yaml.safe_load(open('SKILL.md').read().split('---')[1])"` 解析通过；
- [ ] zip 第一层是 `office-skill/` 目录，不含 `__pycache__`、`.pyc`、`.DS_Store`。