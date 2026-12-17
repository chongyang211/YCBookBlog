// 全局 toast：box-ui 内部不依赖 app store，队列放在本模块
import { reactive } from 'vue'

export interface ToastItem {
  id: number
  text: string
  tone: 'neutral' | 'success' | 'danger'
}

const state = reactive<{ items: ToastItem[] }>({ items: [] })
let seq = 0

export function useToast() {
  function push(text: string, tone: ToastItem['tone'] = 'success', duration = 1500): void {
    const item: ToastItem = { id: ++seq, text, tone }
    state.items.push(item)
    setTimeout(() => {
      const i = state.items.findIndex((t) => t.id === item.id)
      if (i >= 0) state.items.splice(i, 1)
    }, duration)
  }
  return { push, items: state.items }
}
