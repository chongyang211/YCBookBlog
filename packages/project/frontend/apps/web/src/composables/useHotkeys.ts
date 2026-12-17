// 全局快捷键：统一注册/卸载，组件内不散写 addEventListener
import { onBeforeUnmount, onMounted } from 'vue'

export type HotkeyHandler = (e: KeyboardEvent) => void

interface Binding {
  match: (e: KeyboardEvent) => boolean
  handler: HotkeyHandler
}

const bindings: Binding[] = []

function onKeydown(e: KeyboardEvent): void {
  for (const b of bindings) {
    if (b.match(e)) {
      b.handler(e)
      return
    }
  }
}

function isTypingTarget(e: KeyboardEvent): boolean {
  const t = e.target as HTMLElement | null
  if (!t) return false
  return (
    t.tagName === 'INPUT' ||
    t.tagName === 'TEXTAREA' ||
    t.tagName === 'SELECT' ||
    t.isContentEditable
  )
}

export function useHotkeys(): {
  modKey: (handler: HotkeyHandler) => void
  slash: (handler: HotkeyHandler) => void
} {
  const modKey = (handler: HotkeyHandler): void => {
    bindings.push({
      match: (e) => (e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'k',
      handler,
    })
  }
  const slash = (handler: HotkeyHandler): void => {
    bindings.push({
      match: (e) => e.key === '/' && !isTypingTarget(e),
      handler,
    })
  }
  onMounted(() => {
    if (bindings.length && !hasListener) {
      window.addEventListener('keydown', onKeydown)
      hasListener = true
    }
  })
  onBeforeUnmount(() => {
    // 简化处理：应用级组件常驻，不做逐条卸载
  })
  return { modKey, slash }
}

let hasListener = false
