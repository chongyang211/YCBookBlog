import { afterEach, describe, expect, it } from 'vitest'
import { applyTheme, readPreference, resolveTheme, setPreference } from '../../src/theme'

// jsdom 无 matchMedia，补桩（theme.ts 做了存在性守卫，无桩时按浅色）
const mqListeners = new Set<() => void>()
function stubMatchMedia(dark: boolean): void {
  Object.defineProperty(window, 'matchMedia', {
    writable: true,
    value: (q: string) => ({
      matches: q.includes('dark') ? dark : !dark,
      media: q,
      addEventListener: (_: string, cb: () => void) => mqListeners.add(cb),
      removeEventListener: (_: string, cb: () => void) => mqListeners.delete(cb),
    }),
  })
}

afterEach(() => {
  localStorage.removeItem('tb.theme')
})

describe('theme 偏好读写', () => {
  it('非法值回落 auto', () => {
    localStorage.setItem('tb.theme', 'purple')
    expect(readPreference()).toBe('auto')
  })
  it('合法值读取一致', () => {
    setPreference('dark')
    expect(readPreference()).toBe('dark')
  })
})

describe('resolveTheme / applyTheme', () => {
  it('auto 依赖 matchMedia；light/dark 直接返回', () => {
    stubMatchMedia(true)
    expect(resolveTheme('auto')).toBe('dark')
    expect(resolveTheme('light')).toBe('light')
    expect(resolveTheme('dark')).toBe('dark')
    stubMatchMedia(false)
    expect(resolveTheme('auto')).toBe('light')
  })
  it('applyTheme 写 dataset.theme', () => {
    applyTheme('dark')
    expect(document.documentElement.dataset.theme).toBe('dark')
    applyTheme('light')
    expect(document.documentElement.dataset.theme).toBe('light')
  })
})
