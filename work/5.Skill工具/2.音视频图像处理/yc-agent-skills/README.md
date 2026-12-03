# yc-agent-skills · 中文 Agent 技能集

> 一套面向国内平台发布的中文 Agent Skills：全部自研文本，按 WorkBuddy 发布标准补齐字段，可逐技能打包上架。
> 版本 1.0.1，核实日期 2026-12-03。作者：杨充（https://yccoding.com/）。
> 命名：`yc` 是作者标识，与内部 `yc-*` 技能前缀同源；`agent-skills` 说明产物遵循 Agent Skills 标准；kebab-case 可直接用作仓库名与市场品牌名。

## 先分清两层，别把参考当产物

| 范围 | 内容 | 版权 | 是否进发布包 |
|---|---|---|---|
| `yc-skills/`、`tools/`、顶层自有文档 | 自研中文技能、校验与打包脚本 | © 2026 杨充，见 `LICENSE` | **是** |
| `skills/`、`packages/`、`docs/`、`scripts/`、`screenshots/`、`.claude/` 等 | 下载来的第三方参考资料，原样保留 | MIT，Copyright (c) 2026 Jim Liu，见 `LICENSE.upstream` | **否** |

发布包**只从 `yc-skills/` 生成**，不含上游任何代码与文本；参考资料留在本机便于对照，不随包分发、不在插件市场注册。这样做是因为原下载目录 489 个文件均未被 git 跟踪，删除不可恢复。

## 3 分钟上手

```bash
# 1. 看有哪些技能、字段是否合规
python3 tools/verify_skills.py

# 2. 逐技能打成可上传 zip（产物在 dist/）
python3 tools/pack.py

# 3. 本地安装：WorkBuddy「添加技能 → 上传技能」，选 dist/yc-*.zip
```

单技能也可以直接把 `yc-skills/<name>/` 整个目录放进 Agent 的技能目录（如 `.codebuddy/skills/`、`.agents/skills/`）。

发布到 SkillHub、WorkBuddy 开放平台、扣子商店等的分步流程，见同工作区指南：[01.WorkBuddy发布Skill操作指南](../../01.WorkBuddy发布Skill操作指南.md)、[03.Coze](../../03.Coze技能商店发布Skill操作指南.md)、[04.支付宝SkillPay](../../04.支付宝SkillPay上架Skill操作指南.md)、[05.腾讯SkillHub](../../05.腾讯SkillHub付费技能上架操作指南.md)、[06.华为云](../../06.华为云Skill市场发布Skill操作指南.md)、[07.其他平台速查](../../07.其他可发布Skill平台速查.md)。

## 自研技能清单（22 个）

| 技能 | 中文展示名 | 干什么 |
|---|---|---|
| `yc-pptx-automation` | 演示文稿自动化 | 大纲成稿、逐页设计、结构校验、模板改写（首批完整实现） |
| `yc-article-illustrator` | 文章配图 | 按段落配插图，统一画风与尺寸 |
| `yc-comic` | 分镜漫画 | 把故事拆成分镜并生成逐格画面 |
| `yc-compress-image` | 图片压缩 | 按发布渠道的体积与质量约束压图 |
| `yc-cover-image` | 封面图 | 生成文章/视频封面与首图 |
| `yc-gemini-web` | 网页助手 | 通过浏览器会话读取与整理网页内容 |
| `yc-x-to-markdown` | X 转 Markdown | 把 X 推文串整理成结构化 Markdown |
| `yc-diagram` | 示意图 | 流程、架构、关系图的结构化描述与出图 |
| `yc-electron-extract` | 电子书提取 | 从电子文档抽取章节与要点 |
| `yc-format-markdown` | Markdown 规整 | 把草稿整理成标题、摘要、列表齐备的文稿 |
| `yc-image-gen` | 图像生成 | 统一调度可用的图像生成后端 |
| `yc-infographic` | 信息图 | 把数据与要点做成单张信息长图 |
| `yc-markdown-to-html` | Markdown 转 HTML | 生成可直接粘贴富文本编辑器的 HTML |
| `yc-podcast-summary` | 播客摘要 | 从转写稿提炼要点、时间轴与金句 |
| `yc-post-to-weibo` | 微博发布 | 适配字数与图片数，生成并发布微博 |
| `yc-post-to-wechat` | 公众号发布 | 排版、素材、草稿箱一条链路 |
| `yc-post-to-x` | X 发布 | 长文拆条、配图与发布 |
| `yc-translate` | 翻译 | 中英互译并统一术语表 |
| `yc-url-to-markdown` | 网页转 Markdown | 抓正文、去广告、保留出处 |
| `yc-wechat-summary` | 公众号摘要 | 多篇文章汇总成一份简报 |
| `yc-xhs-images` | 小红书图卡 | 拆成 1–10 张风格统一的卡片 |
| `yc-youtube-transcript` | 视频字幕 | 取字幕并整理成可读文稿 |

> 除 `yc-pptx-automation` 外，其余 21 个本版为**自研指令层**：只定义工作流、输入输出与边界，不携带上游实现脚本。需要外部能力（浏览器、图像后端、平台 API）时按各技能说明调用本机已装工具，前置条件写在使用说明里。

## 目录结构

```text
yc-agent-skills/              # 自有产物根目录
├── README.md / README.zh.md  # 本说明
├── LICENSE                   # 自有部分版权
├── LICENSE.upstream          # 第三方参考资料的原始 MIT 许可全文
├── CLAUDE.md                 # 中文协作与打包规范
├── .claude-plugin/           # 只注册 yc-skills 下的自研技能
├── yc-skills/                # ★ 可发布技能集
│   └── yc-<name>/SKILL.md
├── tools/                    # 自研校验与打包脚本
├── dist/                     # 打包产物（逐技能 zip）
└── skills/ packages/ docs/ scripts/ ...  # 第三方参考，不分发
```

## 验收清单

- [ ] `python3 tools/verify_skills.py` 全绿
- [ ] `python3 tools/pack.py` 生成的每个 zip 第一层是技能目录、能直接看到 `SKILL.md`
- [ ] 按 `tools/trigger_cases.md` 在 WorkBuddy 新对话里实测 5 句中文说法能自动调起
- [ ] 包内无 Token、密钥、内网地址、个人绝对路径、`baoyu` 残留
- [ ] 发布前在市场搜索确认名称未被占用

## 版权

自有部分 © 2026 杨充，保留所有权利；个人与团队内部使用免费，二次分发或商业集成请联系作者。参考资料的 MIT 许可与版权归原作者，见 `LICENSE.upstream`。本仓库不代表任何第三方平台的官方产品。
