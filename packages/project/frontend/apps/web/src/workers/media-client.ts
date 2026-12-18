// media.worker 客户端（DEV-16 批一）：视频重编码任务的分派与取消
// 懒创建单例；按 op 决定 Worker/主线程（shouldRunInWorker）；取消先 abort 再 terminate 兜底由队列层负责

import { shouldRunInWorker } from '../workspaces/video-studio/engine/operations'
import type { AnyVideoParams, VideoOp, VideoResultItem, VideoRunHooks } from '../workspaces/video-studio/engine/types'

type MediaWorkerResponse =
  | { id: number; type: 'progress'; frac: number; text: string }
  | { id: number; type: 'done'; result: VideoResultItem }
  | { id: number; type: 'error'; message: string; aborted?: boolean }

let worker: Worker | null = null
let seq = 0

function getWorker(): Worker {
  if (!worker) worker = new Worker(new URL('./media.worker.ts', import.meta.url), { type: 'module' })
  return worker
}

/** 供单测重置 */
export function resetMediaWorker(): void {
  worker?.terminate()
  worker = null
}

/** 供单测注入 mock worker */
export function setMediaWorkerForTest(w: Worker): void {
  worker = w
}

/**
 * 统一编排入口：按 op/参数决定 Worker 或主线程。
 * 返回 VideoResultItem；取消抛 AbortError。
 */
export async function runVideoOp(
  op: VideoOp,
  files: File[],
  params: AnyVideoParams,
  hooks?: VideoRunHooks,
): Promise<VideoResultItem> {
  if (typeof Worker === 'undefined' || !shouldRunInWorker(op, params)) {
    // 主线程直调（纯转封装/去音轨/截帧；或无 Worker 环境）
    const { runVideoOpLocally } = await import('../workspaces/video-studio/engine/operations')
    return runVideoOpLocally(op, files, params, hooks)
  }
  const w = getWorker()
  const id = ++seq
  const onAbort = (): void => {
    w.postMessage({ id, type: 'cancel', runId: id })
  }
  hooks?.signal?.addEventListener('abort', onAbort, { once: true })
  return new Promise<VideoResultItem>((resolve, reject) => {
    const onMessage = (e: MessageEvent<MediaWorkerResponse>): void => {
      if (e.data.id !== id) return
      if (e.data.type === 'progress') {
        hooks?.onProgress?.(e.data.frac, e.data.text)
        return
      }
      cleanup()
      if (e.data.type === 'done') {
        hooks?.onProgress?.(1, '完成')
        resolve(e.data.result)
      } else {
        reject(e.data.aborted ? new DOMException('已取消', 'AbortError') : new Error(e.data.message))
      }
    }
    function cleanup(): void {
      w.removeEventListener('message', onMessage)
      hooks?.signal?.removeEventListener('abort', onAbort)
    }
    w.addEventListener('message', onMessage)
    w.postMessage({ id, type: 'run', op, params, files })
  })
}
