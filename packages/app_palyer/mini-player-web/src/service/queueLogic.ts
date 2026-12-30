// 队列决策逻辑已收编到共享契约包（@contract/queueLogic，与 Electron 端同一实现）。
// 本文件保留为 re-export 兼容层：既有 `@/service/queueLogic` 导入方无需改动。
export * from '@contract/queueLogic'
