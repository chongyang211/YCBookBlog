// media/core/resources —— 媒体结果占用与 ObjectURL 治理（DEV-20）
// 媒体结果只存在于内存（Blob + ObjectURL），不使用 OPFS；本文件汇总占用、支持一键清空与卸载释放
import { computed, shallowRef } from 'vue'
import type { MediaContext } from './context'

const contexts = new Set<MediaContext>()
const urls = new Set<string>()
/** 结果区变化计数：设置页据此重算占用 */
const usageTick = shallowRef(0)

export interface MediaUsage {
  /** 已登记的工坊上下文数 */
  contexts: number
  /** 结果条数 */
  results: number
  /** 结果 Blob 体积合计（字节） */
  bytes: number
}

/** 结果区每次变化时调用；由 createMediaContext 调用，业务代码无需关心 */
export function touchMediaUsage(): void {
  usageTick.value += 1
}

/** 登记工坊上下文（占用汇总与一键清空覆盖它）；返回取消登记函数 */
export function registerMediaContext(ctx: MediaContext): () => void {
  contexts.add(ctx)
  installUnloadCleanup()
  return () => {
    contexts.delete(ctx)
  }
}

/** 同步读取当前占用（非响应式） */
export function mediaUsage(): MediaUsage {
  let results = 0
  let bytes = 0
  for (const ctx of contexts) {
    for (const r of ctx.results.value) {
      results += 1
      bytes += r.blob.size
    }
  }
  return { contexts: contexts.size, results, bytes }
}

/** 当前会话的媒体结果占用（响应式：结果区变化后自动重算） */
export function useMediaUsage() {
  return computed(() => {
    void usageTick.value
    return mediaUsage()
  })
}

/** 清空全部已登记工坊的结果区；返回清空的条数 */
export function clearMediaResults(): number {
  const n = mediaUsage().results
  for (const ctx of contexts) ctx.clearResults()
  return n
}

/** 登记 ObjectURL（返回原 url，便于内联使用）；卸载时统一释放 */
export function trackObjectUrl(url: string): string {
  urls.add(url)
  return url
}

export function releaseObjectUrl(url: string): void {
  if (!url || !urls.has(url)) return
  urls.delete(url)
  URL.revokeObjectURL(url)
}

export function releaseAllObjectUrls(): void {
  for (const u of urls) URL.revokeObjectURL(u)
  urls.clear()
}

let cleanupInstalled = false

/** 页面卸载（含进入 bfcache 的 pagehide）时释放全部登记的 ObjectURL；幂等 */
export function installUnloadCleanup(target: Pick<Window, 'addEventListener'> = window): void {
  if (cleanupInstalled) return
  cleanupInstalled = true
  target.addEventListener('pagehide', releaseAllObjectUrls)
  target.addEventListener('beforeunload', releaseAllObjectUrls)
}

/** 测试与热更新用：重置模块级状态 */
export function resetMediaResources(): void {
  contexts.clear()
  urls.clear()
  usageTick.value = 0
}
