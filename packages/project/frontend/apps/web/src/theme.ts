// 主题偏好：localStorage['tb.theme']（auto/light/dark），auto 跟随系统
import { ref } from 'vue'
import type { ThemePreference } from 'box-ui'

const KEY = 'tb.theme'

export const preference = ref<ThemePreference>('auto')

export function readPreference(): ThemePreference {
  try {
    const v = localStorage.getItem(KEY)
    return v === 'light' || v === 'dark' ? v : 'auto'
  } catch {
    return 'auto'
  }
}

function darkQuery(): MediaQueryList | null {
  return typeof window.matchMedia === 'function' ? window.matchMedia('(prefers-color-scheme: dark)') : null
}

export function resolveTheme(pref: ThemePreference): 'light' | 'dark' {
  if (pref === 'auto') return darkQuery()?.matches ? 'dark' : 'light'
  return pref
}

export function applyTheme(pref: ThemePreference): void {
  const resolved = resolveTheme(pref)
  document.documentElement.dataset.theme = resolved
}

function writePreference(pref: ThemePreference): void {
  try {
    localStorage.setItem(KEY, pref)
  } catch {
    // 隐私模式等场景写不进去就仅内存生效
  }
}

export function setPreference(pref: ThemePreference): void {
  preference.value = pref
  writePreference(pref)
  applyTheme(pref)
}

let inited = false

export function initTheme(): void {
  if (inited) return
  inited = true
  preference.value = readPreference()
  applyTheme(preference.value)
  darkQuery()
    ?.addEventListener('change', () => {
      if (preference.value === 'auto') applyTheme('auto')
    })
}
