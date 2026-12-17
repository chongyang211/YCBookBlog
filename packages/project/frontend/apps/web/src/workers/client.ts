// worker 客户端封装（DEV-8 F1）：与 json-lab 原通道同协议（{id,moduleId,request} → {id,result}|{id,error}）
// 单例 worker、懒创建、跨调用复用；codec-lab / json-lab 等共用。
let worker: Worker | null = null
let invokeSeq = 0

export function invokeInWorker(
  moduleId: string,
  request: Record<string, unknown>,
  timeoutMs = 10000,
): Promise<unknown> {
  const w = worker ?? new Worker(new URL('./box.worker.ts', import.meta.url), { type: 'module' })
  worker = w
  return new Promise((resolve, reject) => {
    const id = ++invokeSeq
    const timer = setTimeout(() => {
      cleanup()
      reject(new Error('worker 执行超时，可尝试拆小输入'))
    }, timeoutMs)
    const onMessage = (e: MessageEvent<{ id: number; result?: unknown; error?: string }>) => {
      if (e.data.id !== id) return
      cleanup()
      if (e.data.error) reject(new Error(e.data.error))
      else resolve(e.data.result)
    }
    function cleanup(): void {
      clearTimeout(timer)
      w.removeEventListener('message', onMessage)
    }
    w.addEventListener('message', onMessage)
    w.postMessage({ id, moduleId, request })
  })
}

/** 与 json-lab 同口径：单步输入超过 2MB 时转入后台 worker 执行 */
export function needsWorker(text: string): boolean {
  return text.length > 2 * 1024 * 1024
}
