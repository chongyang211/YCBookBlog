# 思维导图工具（mindmap-skill）

> 一句话：把 Markdown 大纲变成**三种形态**的思维导图，交互 HTML 负责探索、静态 SVG 负责插稿、树 JSON 负责再加工。渲染基于 [markmap](https://github.com/markmap/markmap)（MIT）官方 autoloader；本地解析器与 SVG 布局为原创，零 pip 依赖。

## 目录结构

```text
mindmap-skill/
├── SKILL.md              # 技能定义：frontmatter + 能力地图 + 解析范围 + 纪律
├── README.md             # 本文件
├── pack.sh               # 打包脚本：生成 mindmap-skill.zip（排除 tests/）
├── doc/                  # 给人读的梳理文档
├── tests/run_tests.py    # 自动化测试（9 用例）
├── references/
│   ├── mindmap.md        # 执行细节（AI 按需加载）
│   └── licenses/         # markmap MIT 许可 + NOTICE
└── scripts/mindmap/
    ├── _parser.py        # 共享解析器：标题/列表嵌套/围栏/frontmatter/内联剥离
    ├── md2html.py        # 交互 HTML（markmap autoloader，CDN）
    ├── md2svg.py         # 静态 SVG（自绘水平树布局，离线）
    └── md2json.py        # 树 JSON（detail / markmap 兼容两种格式）
```

## 安装使用

### WorkBuddy 客户端（本地自用）

1. 运行 `./pack.sh` 生成 `mindmap-skill.zip`（zip 第一层是 `mindmap-skill/` 目录）；
2. 「专家·技能·连接器」→「技能」→「添加技能」→「上传技能」；
3. 新对话直接说："把这份文档做成思维导图"。

### SkillHub / 开放平台

[skillhub.cn](https://skillhub.cn/) 实名认证后发布，或走 [open.workbuddy.cn](https://open.workbuddy.cn/) 上架。流程见 `../01.WorkBuddy发布Skill操作指南.md`。

## 自测

```bash
python3 tests/run_tests.py          # 9 用例：解析边界 + 三产物校验 + 错误路径
python3 tests/run_tests.py --keep   # 保留临时产物便于调试
```

## 版权

渲染端 @markmap/autoloader 版权归 markmap 作者（MIT，`references/licenses/markmap-LICENSE`）；`_parser.py`、`md2svg.py`、`md2json.py`、CLI 入口与中文说明 © 2026 杨充。
