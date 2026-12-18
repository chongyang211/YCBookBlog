// 全局快捷键：统一注册/注销（DEV-12 FR-10），组件卸载时自动清理本次注册
import { onBeforeUnmount } from 'vue'

export type HotkeyHandler = (e: KeyboardEvent) => void
export type HotkeyMatcher = (e: KeyboardEvent) => boolean

export interface HotkeyHandle {
  unregister: () => void
}

interface Binding {
  match: HotkeyMatcher
  handler: HotkeyHandler
}

let bindings: Binding[] = []
let hasListener = false

function onKeydown(e: KeyboardEvent): void {
  for (const b of bindings) {
    if (b.match(e)) {
      b.handler(e)
      return
    }
  }
}

function syncListener(): void {
  if (bindings.length && !hasListener) {
    window.addEventListener('keydown', onKeydown)
    hasListener = true
  } else if (!bindings.length && hasListener) {
    window.removeEventListener('keydown', onKeydown)
    hasListener = false
  }
}

export function isTypingTarget(e: KeyboardEvent): boolean {
  const t = e.target as HTMLElement | null
  if (!t) return false
  return (
    t.tagName === 'INPUT' ||
    t.tagName === 'TEXTAREA' ||
    t.tagName === 'SELECT' ||
    t.isContentEditable
  )
}

/** 组件内注册全局快捷键；onBeforeUnmount 时自动注销本次注册的全部绑定 */
export function useHotkeys(): {
  register: (match: HotkeyMatcher, handler: HotkeyHandler) => HotkeyHandle
  modKey: (handler: HotkeyHandler) => HotkeyHandle
  slash: (handler: HotkeyHandler) => HotkeyHandle
  question: (handler: HotkeyHandler) => HotkeyHandle
} {
  const mine: HotkeyHandle[] = []
  const register = (match: HotkeyMatcher, handler: HotkeyHandler): HotkeyHandle => {
    const binding: Binding = { match, handler }
    bindings.push(binding)
    syncListener()
    const handle: HotkeyHandle = {
      unregister: () => {
        bindings = bindings.filter((b) => b !== binding)
        syncListener()
      },
    }
    mine.push(handle)
    return handle
  }
  onBeforeUnmount(() => {
    for (const h of mine) h.unregister()
    mine.length = 0
  })
  return {
    register,
    modKey: (handler) =>
      register((e) => (e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'k', handler),
    slash: (handler) => register((e) => e.key === '/' && !isTypingTarget(e), handler),
    question: (handler) => register((e) => e.key === '?' && !isTypingTarget(e), handler),
  }
}
