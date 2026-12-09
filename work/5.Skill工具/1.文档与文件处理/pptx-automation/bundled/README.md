# bundled/ · 官方技能参考副本（14 个）

> 这里是从 `skills-main/`（[anthropics/skills](https://github.com/anthropics/skills) 本地副本）迁移来的官方技能参考副本。
> 其中 docx、doc-coauthoring、pdf、pptx、xlsx 五个 Office 技能已于 2026-12-09 迁入同级 `office-skill/`，本地副本随之移除（见 `manifest.json` 的 `migrated_to_office_skill`）；
> 剩余 14 个仅作对照。**它们是第三方 Apache-2.0 参考副本，不属于根目录那个自研技能，也不会进发布包。**

## 为什么单独放一个 bundled/

| 约束 | 后果 |
|---|---|
| WorkBuddy 一个技能包只认**一个顶层 `SKILL.md`** | 多个技能塞进同一层会互相打架、无法上架 |
| 根目录 `pptx-automation` 已确权为「© 2026 杨充，保留所有权利」 | 混入 Apache-2.0 代码会破坏 clean-room 口径，必须保留原许可与归属 |
| 发布前自检要求包内无第三方资产、无字体/大文件 | canvas-design 自带 54 个字体（5.4 MB），会让 34 KB 的发布包膨胀到 13 MB |

所以：**物理位置按需求放在 `pptx-automation/bundled/` 内，逻辑与发布上完全隔离**。构建发布 zip 时用 `-x "pptx-automation/bundled/*"` 排除，`tests/preflight.py` 会检查这一排除是否生效。

## 目录

```
bundled/
├── README.md                 # 本文件
├── manifest.json             # 14 个技能的中文名、分类、用途、许可证、缺口 + 迁移记录
├── THIRD_PARTY_NOTICES.md    # 上游第三方声明（字体等）
├── UPSTREAM-README.md        # 上游仓库 README 原文
├── .claude-plugin/           # Claude Code 插件市场配置（marketplace.json）
├── spec/                     # Agent Skills 规范原文
├── template/                 # 官方技能模板
└── skills/                   # 14 个技能原目录，SKILL.md 与各 LICENSE.txt 原样保留
```

## 14 个技能速览

完整字段（中文名、用途、文件数、许可证、WorkBuddy 缺口）见 `manifest.json`。按类分组：

- **设计 / 视觉（6）**：`algorithmic-art`、`brand-guidelines`、`canvas-design`、`frontend-design`、`theme-factory`、`slack-gif-creator`
- **开发 / 集成 / 测试（4）**：`claude-api`、`mcp-builder`、`web-artifacts-builder`、`webapp-testing`
- **元技能 / 协作（4）**：`academy-guide`、`discernment-nudge`、`internal-comms`、`skill-creator`

> 原「文档 / Office」组的 `docx`、`doc-coauthoring`、`pdf`、`pptx`、`xlsx` 已迁入 `office-skill/`（其中 `pptx` 亦被根目录自研 `pptx-automation` v2.0 取代），本地不再保留副本。

## 想把其中某个发布到 WorkBuddy，怎么办

`manifest.json` 里所有条目 `workbuddy_ready: false`，因为上游 `SKILL.md` 只有 `name/description/license`：

1. 复制该技能目录到 `1.文档与文件处理/<新技能名>/`（**独立目录，顶层一个 SKILL.md**）；
2. 按《01.WorkBuddy发布Skill操作指南》补 8 个必填字段，正文可按「彻底自研」路线重写或按「Apache 改造」路线翻译；
3. 两条路线的合规动作不同：
   - **改造路线**：保留 `LICENSE.txt`、标注修改、不用 Anthropic 商标背书；
   - **自研路线**：代码与文本全部重写、不再携带上游许可证（参考根目录 pptx-automation 的做法）；
4. 跑 `python3 ../tests/preflight.py <新技能目录>` 自检，再压 zip 上传。

> `doc-coauthoring` **没有独立 LICENSE.txt**，单独发布前必须补齐许可或从仓库级声明中复制。

## 直接当插件市场用（Claude Code）

`bundled/.claude-plugin/marketplace.json` 是上游的插件市场配置，适合在 Claude Code 里以 plugin marketplace 方式整体加载；这与 WorkBuddy 的「单技能包」是两套分发机制，不要混用。
