# yc-agent-skills 中文说明

本仓库的完整说明、技能清单、上手步骤与验收清单都在 [README.md](./README.md)，两者内容一致，此处不再重复。

要点三句：

1. 可发布的自研技能在 `yc-skills/`，逐个目录含 `SKILL.md`；
2. `skills/`、`packages/` 等目录是下载来的第三方参考资料，遵循 `LICENSE.upstream` 的 MIT 许可，不进发布包；
3. 校验与打包用 `python3 tools/verify_skills.py` 和 `python3 tools/pack.py`。

发布到国内平台的流程索引见 [README.md「3 分钟上手」](./README.md#3-分钟上手)。
