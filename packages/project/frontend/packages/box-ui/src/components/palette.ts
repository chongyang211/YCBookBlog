// 命令面板条目类型（SFC script setup 不能 export，独立成文件）
export interface PaletteItem {
  id: string
  title: string
  group: string
  keywords?: string[]
  hint?: string
  /** 路由跳转目标（与 action 二选一） */
  to?: string
  /** 直接执行的动作 */
  action?: () => void
}
