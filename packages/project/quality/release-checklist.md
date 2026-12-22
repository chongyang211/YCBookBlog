# 发布前检查清单（DEV-27 G6，plan/05 §6 维度 8）

> 用法：每次对外发布前逐项勾选并留档（复制本文件按日期归档或在本文件追加签核记录）。门禁命令均从 `packages/project` 相对路径给出。
> 签核记录：2026-12-21 DEV-27 首次全项通过（本机 macOS arm64，Chrome 142；e2e 4/4，vitest 403/403，ctest 229/229）。

## 1 构建与体积门禁（硬门禁，任一失败不得发布）

- [ ] `cd frontend/apps/web && npm run build` 全绿（vue-tsc + vite build + check:bundle）
- [ ] 入口 JS ≤ 300KB（check:bundle 报告行留档）
- [ ] 主 wasm ≤ 2MB：`ls -l frontend/apps/web/public/wasm/box_core.wasm`（当前基线 1,539,449 字节，DEV-30 起；此前 1,500,162）
- [ ] L1 单域 wasm ≤ 1MB：`ls -l frontend/apps/web/public/wasm/l1/`（当前基线 audio 2,044 / image 10,255 字节）
- [ ] 本轮 wasm 增量在 A 档预算内（≤250KB / 总 ≤1.75MB），超预算须先评审

## 2 测试门禁

- [ ] `npx vitest run`（frontend/apps/web）全绿，含 media-fixtures 夹具回归与 media-l1 对齐单测
- [ ] `ctest`（core/build）全绿，含 media_fixtures 夹具回归
- [ ] `npm run e2e`（frontend/apps/web，需先 build）冒烟+axe 扫描 8 条通过（DEV-27/28/29 口径）
- [ ] 基线既有失败清单核对（如有已知 flaky，逐条确认非新增）

## 3 质量基线与报告

- [ ] `quality/README.md` 基线报告模板已按本次代码基点填写（ctest/vitest 数、实测阈值对比）
- [ ] Node 基准 `npm run bench:media` 与 `baseline-node.json` 历史对比无明显回退（±20% 内说明）
- [ ] `quality/kernel-matrix.md` 矩阵在目标内核复核（发布前重跑 e2e；新内核实测后更新）

## 4 可访问性与体验

- [ ] `quality/a11y-audit.md` 无新增未修复问题；建议项不阻塞发布但须在跟踪清单
- [ ] 错误路径抽查：任选 2 个媒体工具制造失败（坏文件/超限），确认展示统一「文案+建议」

## 5 合规与许可

- [ ] `frontend/NOTICE.md` 与 `package.json`/`package-lock.json` 实锁一致；本轮新增依赖已登记（含许可类型与懒加载口径）
- [ ] 设置页「关于/开源许可」呈现与 NOTICE 一致（e2e 第 4 条覆盖）
- [ ] 无遥测/无外发校验：全局 grep 无新增 `fetch(` 指向非用户指定目标的调用
- [ ] GPL 许可依赖为零（NOTICE 逐行核对）

## 6 版本与变更记录

- [ ] CHANGELOG/版本号按发布节奏更新（如有版本节奏约定）
- [ ] spec/plan/tasks 三件套状态同步（implemented + 修订记录），旧口径反查通过
- [ ] 未提交工作树清单核对：发布内容与提交内容一致，提交由维护者执行
