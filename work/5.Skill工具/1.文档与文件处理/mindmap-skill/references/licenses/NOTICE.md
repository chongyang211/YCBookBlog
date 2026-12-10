# NOTICE / 第三方组件说明

本技能包含基于以下第三方项目的构建产物，全部为 MIT 许可，原许可文本见同目录 `markmap-LICENSE`。

## markmap

- 项目：https://github.com/markmap/markmap
- 许可：MIT License (Copyright (c) 2020 Gerald)
- 使用方式：`scripts/mindmap/assets/` 下的 `markmap-base.iife.js` 与 `markmap-math.iife.js` 由 npm 发布版 `@markmap/autoloader@1.1.2` 与 `@markmap/plugin-math@1.1.2` 经 esbuild 重打包（IIFE、minify）生成，未修改上游源码逻辑。base bundle 中的 mathjax 懒加载 chunk 被替换为一个转发 stub（`globalThis.__markmapMath.texToSvg`），用于在不内嵌 MathJax 的 HTML 中保持公式入口可用。
- 本地修改不视为对上游的修改发布；重建方法见 `doc/06.自测发布指南.md` 第五节。

## 与本技能自研部分的边界

- `scripts/mindmap/_parser.py`、`md2svg.py`（布局与渲染）、`md2json.py`、`md2html.py`（模板与导出按钮）为本技能自研，MIT，随本技能分发；
- 自研部分与官方 bundle 通过「Markdown 原文 + block 属性」这一官方集成协议对接，无代码级耦合。
