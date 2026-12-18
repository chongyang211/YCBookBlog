// 能力探测注册表（DEV-6 本地实现）：探针可注册/覆盖；未注册一律 unavailable。
// DEV-10 在启动入口注册真实探测（HostBridge / WebCrypto / BarcodeDetector），本文件不实现任何宿主调用。
import { computed, reactive, ref, type ComputedRef } from 'vue'
import type { BoxModule, BoxPlatform } from 'box-bridge'
import { isPlatformSupported } from 'box-bridge'
import { store } from './store'

export type CapabilityState = 'available' | 'limited' | 'unavailable'
export type CapabilityProbe = () => CapabilityState

const probes = reactive(new Map<string, CapabilityProbe>())
const version = ref(0)

export function registerCapabilityProbe(name: string, probe: CapabilityProbe): void {
  probes.set(name, probe)
  version.value++
}

export function getCapabilityState(name: string): CapabilityState {
  const probe = probes.get(name)
  return probe ? probe() : 'unavailable'
}

export function useCapabilityStates(
  names: () => string[],
): ComputedRef<Record<string, CapabilityState>> {
  return computed(() => {
    void version.value
    const out: Record<string, CapabilityState> = {}
    for (const n of names()) out[n] = getCapabilityState(n)
    return out
  })
}

// 平台受限矩阵（plan/01 §3.2；示意值，最终以 DEV-10 真实探针为准）
export const CAPABILITY_NOTES: Partial<Record<string, Partial<Record<BoxPlatform, CapabilityState>>>> = {
  'net.whois.lookup': { web: 'unavailable', mobile: 'unavailable' },
  'net.tls.inspect': { web: 'unavailable', mobile: 'unavailable' },
  'net.tcp.probe': { web: 'unavailable', mobile: 'unavailable' },
  'net.http.request': { web: 'limited' },
  'net.dns.resolve': { web: 'limited' },
  'net.rdap.lookup': { web: 'limited' },
}

// core 能力随 wasm 就绪变为 available
registerCapabilityProbe('core', () => (store.ready ? 'available' : 'unavailable'))

// WebCrypto 探针（DEV-8 F3）：crypto.subtle 存在即 available（浏览器/http 下普遍可用）
registerCapabilityProbe('webcrypto', () =>
  typeof crypto !== 'undefined' && typeof crypto.subtle !== 'undefined'
    ? 'available'
    : 'unavailable',
)

// qr.decode 探针（DEV-9 F1）：BarcodeDetector 存在即 available；
// 否则 jsQR 兜底恒可用（limited），识别功能不因缺 BarcodeDetector 被判死
registerCapabilityProbe('qr.decode', () =>
  typeof window !== 'undefined' && 'BarcodeDetector' in window ? 'available' : 'limited',
)

// net.* 探针（DEV-10 F2）：Web 宿主能力桥运行时探测——离线 unavailable，在线 available；
// CORS 差异不预判死（available），运行时错误分类给出「请使用桌面端」引导
function netProbe(): CapabilityState {
  return typeof fetch !== 'undefined' && (typeof navigator === 'undefined' || navigator.onLine !== false)
    ? 'available'
    : 'unavailable'
}
registerCapabilityProbe('net.dns.resolve', netProbe)
registerCapabilityProbe('net.rdap.lookup', netProbe)
registerCapabilityProbe('net.http.request', netProbe)

// media.canvas 探针（DEV-13）：createImageBitmap 与画布编码可用的基础盘，图片工坊本地处理入口
registerCapabilityProbe('media.canvas', () =>
  typeof createImageBitmap === 'function' &&
  (typeof OffscreenCanvas !== 'undefined' || typeof document !== 'undefined')
    ? 'available'
    : 'unavailable',
)

// media.audio 探针（DEV-14）：Web Audio decodeAudioData 存在即 available（P0 主线程单轨口径）
registerCapabilityProbe('media.audio', () =>
  typeof window !== 'undefined' &&
  ('AudioContext' in window || 'webkitAudioContext' in window)
    ? 'available'
    : 'unavailable',
)

// media.video 探针（DEV-16）：mediabunny 懒加载 + 能力分层——
// 无 WebCodecs 也保留转封装/去音轨/截帧/直通提取（available + UI 降级提示）；
// 仅无 Blob/File 环境才 unavailable（jsdom 测试环境走 unavailable）
registerCapabilityProbe('media.video', () =>
  typeof Blob !== 'undefined' &&
  typeof File !== 'undefined'
    ? 'available'
    : 'unavailable',
)

export function isModuleRunnable(m: BoxModule, platform: BoxPlatform): boolean {
  return (
    isPlatformSupported(m, platform) &&
    (m.capabilities ?? []).every((c) => getCapabilityState(c) !== 'unavailable')
  )
}

export interface ModuleBadge {
  text: string
  tone: 'neutral' | 'info' | 'warning' | 'danger'
}

export function computeModuleBadges(m: BoxModule, platform: BoxPlatform): ModuleBadge[] {
  const badges: ModuleBadge[] = []
  if (!isPlatformSupported(m, platform)) {
    badges.push({ text: '当前端不可用', tone: 'danger' })
  }
  const caps = m.capabilities ?? []
  if (!caps.length) {
    badges.push({ text: '离线可用', tone: 'neutral' })
    return badges
  }
  for (const c of caps) {
    if (c.startsWith('net.')) badges.push({ text: '需联网', tone: 'info' })
    else if (c === 'crypto.subtle') badges.push({ text: 'WebCrypto', tone: 'neutral' })
    else if (c === 'qr.decode') badges.push({ text: '扫码识别', tone: 'neutral' })
    else if (c === 'media.canvas') badges.push({ text: '本地处理 · 不上传', tone: 'neutral' })
    else if (c === 'media.audio') badges.push({ text: '本地处理 · 不上传', tone: 'neutral' })
    else if (c === 'media.video') badges.push({ text: '本地处理 · 不上传', tone: 'neutral' })
    else badges.push({ text: c, tone: 'neutral' })
    const note = CAPABILITY_NOTES[c]?.[platform]
    if (note === 'limited') badges.push({ text: '浏览器跨域限制', tone: 'warning' })
    if (getCapabilityState(c) === 'unavailable' && note === 'unavailable') {
      badges.push({ text: '仅桌面端', tone: 'warning' })
    }
  }
  return badges
}
