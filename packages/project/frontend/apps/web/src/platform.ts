// 当前端判定：Tauri 桌面 / Capacitor 移动 / Web
import type { BoxPlatform } from 'box-bridge'

export function detectPlatform(): BoxPlatform {
  if (typeof window === 'undefined') return 'web'
  const w = window as unknown as Record<string, unknown>
  if ('__TAURI_INTERNALS__' in w || '__TAURI__' in w) return 'desktop'
  const cap = w.Capacitor as { isNativePlatform?: () => boolean } | undefined
  if (cap?.isNativePlatform?.()) return 'mobile'
  return 'web'
}

export const platform = detectPlatform()
