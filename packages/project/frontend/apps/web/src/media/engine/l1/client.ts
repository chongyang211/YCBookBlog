// media/engine/l1/client —— L1 Worker 客户端（DEV-25）
// 每域一个懒加载 Worker；单飞行 op（媒体处理天然串行）；cancel = terminate + 重建，
// 未决请求以 CANCELLED 错误拒绝（错误码口径见 media/core/errors.ts）。
import { createMediaError } from '../../core/errors'

type AudioOp = 'resample' | 'gain' | 'fades'

interface Pending {
  resolve: (channels: Float32Array[]) => void
  reject: (e: unknown) => void
}

interface Req {
  id: number
  op: AudioOp
  channels: ArrayBuffer[]
  srcRate?: number
  dstRate?: number
  gain?: number
  sampleRate?: number
  fadeInSec?: number
  fadeOutSec?: number
}

export class L1Client {
  private worker: Worker | null = null
  private pending = new Map<number, Pending>()
  private nextId = 1

  private ensureWorker(): Worker {
    if (this.worker) return this.worker
    const w = new Worker(new URL('./worker.ts', import.meta.url), { type: 'module' })
    w.onmessage = (e: MessageEvent<{ id: number; ok: boolean; channels?: Float32Array[]; error?: string }>) => {
      const p = this.pending.get(e.data.id)
      if (!p) return
      this.pending.delete(e.data.id)
      if (e.data.ok && e.data.channels) p.resolve(e.data.channels)
      else p.reject(createMediaError('WORKER_FAILED', e.data.error ?? 'L1 Worker 返回失败'))
    }
    w.onerror = () => this.failAll('WORKER_FAILED', 'L1 Worker 异常退出')
    this.worker = w
    return w
  }

  private failAll(code: 'CANCELLED' | 'WORKER_FAILED', detail: string): void {
    for (const p of this.pending.values()) p.reject(createMediaError(code, detail))
    this.pending.clear()
  }

  run(op: AudioOp, channels: Float32Array[], params: Omit<Req, 'id' | 'op' | 'channels'>, signal?: AbortSignal): Promise<Float32Array[]> {
    const buffers = channels.map((c) => c.slice().buffer)
    if (signal?.aborted) return Promise.reject(createMediaError('CANCELLED', '已取消'))
    const w = this.ensureWorker()
    const id = this.nextId++
    return new Promise((resolve, reject) => {
      const onAbort = () => {
        this.cancel()
      }
      // 请求结束（成功 / 失败 / 取消）就摘掉 abort 监听：复用同一个 signal 的下一次 run
      // 否则会被上一次遗留的监听误杀（上一次已结束，监听却仍挂着）
      const settle = (fn: () => void) => {
        signal?.removeEventListener('abort', onAbort)
        fn()
      }
      this.pending.set(id, { resolve: (v) => settle(() => resolve(v)), reject: (e) => settle(() => reject(e)) })
      signal?.addEventListener('abort', onAbort, { once: true })
      w.postMessage({ id, op, channels: buffers, ...params } satisfies Req, buffers)
    })
  }

  /** 取消：terminate 整个 Worker（wasm 计算随实例销毁）并重建，未决请求拒绝为 CANCELLED */
  cancel(): void {
    if (!this.worker) return
    this.worker.terminate()
    this.worker = null
    this.failAll('CANCELLED', '已取消')
  }

  dispose(): void {
    this.worker?.terminate()
    this.worker = null
    this.failAll('CANCELLED', '已释放')
  }
}
