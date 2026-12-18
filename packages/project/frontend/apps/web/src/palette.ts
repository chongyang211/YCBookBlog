// 命令面板全局开关总线（DEV-12 T1）：底部 Tab「搜索」等 AppShell 级入口触发 PaletteHost 内面板
import { ref } from 'vue'

export const paletteOpen = ref(false)

export function openPalette(): void {
  paletteOpen.value = true
}
