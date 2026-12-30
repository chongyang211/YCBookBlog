# shared-contract

mini-player-web 与 mini-player-electron 共享的媒体契约：统一类型 + 队列决策逻辑 + LRC 歌词解析。
纯 TS 源码包，**不构建、不发包**：两端经 `@contract/*` 别名直读本包源码（tsconfig paths + vite/electron-vite alias）。

## 导出

| 模块 | 内容 |
|---|---|
| `src/types.ts` | `MediaItem`（契约核心字段，各端 extends 扩展）/ `LoopMode`（order·single·random）/ `PlaybackState`（7 值含 ready）/ `LyricLine`（timeMs + translation）/ `LyricsDocument` / `SubtitleCue` |
| `src/queueLogic.ts` | `pickNextIndex`（可选 rand 注入）/ `pickPrevIndex` / `pickAfterRemove`（3 参）/ `moved` / `indexOfId`；非法下标一律 -1 |
| `src/lyricsParser.ts` | `parseLrc`（同时间戳双语合并，对齐 native）/ `findLineIndex`；offset 独立存放 |

Qt / Android 的字段对照见 `docs/protocol-mapping.md`（两端不改代码，只做映射说明）。

## 测试

本包不独立安装 node_modules（两端各自独立 pnpm 安装，无 workspace）。包内自测经符号链接
复用 web 端依赖（`node_modules -> ../mini-player-web/node_modules`，本地约定，不入库）：

```bash
cd packages/app_palyer/shared-contract
../mini-player-web/node_modules/.bin/vitest run   # 或 pnpm test
```

两端本地测试文件保留为 re-export 冒烟（`@/service/queueLogic` / `@shared/queueLogic` 等），
完整断言在本包 `src/__tests__/`。

## 口径约定（2026-12-30 Phase 0 拍板）

时长一律毫秒（`durationMs`）；`addedAt` 一律 Unix 秒；歌词时间字段 `timeMs`；
队列非法下标返回 `-1`；`PlaybackState` 取 Web 全集 7 值。
