// media.worker —— 视频重编码任务 Worker（DEV-16 批一，spec §8.1 Q4）
// 重编码/压缩/合并/精确裁剪进 Worker；纯转封装/去音轨/截帧主线程直调
// 协议：req {id, type:'run', op, params, files} / {type:'cancel', id}
//       res {id, type:'progress', frac, text} / {type:'done', result} / {type:'error', message}
// File/Blob 经结构化克隆传入；结果 Blob 一并回传（transferable 不适用于 Blob，直接 postMessage）

import { runVideoOpLocally } from '../workspaces/video-studio/engine/operations'
import type { AnyVideoParams, VideoOp, VideoResultItem } from '../workspaces/video-studio/engine/types'

interface RunRequest {
  id: number
  type: 'run'
  op: VideoOp
  params: AnyVideoParams
  files: File[]
}

type WorkerRequest = RunRequest | { id: number; type: 'cancel'; runId: number }

const controllers = new Map<number, AbortController>()

self.onmessage = async (e: MessageEvent<WorkerRequest>) => {
  const msg = e.data
  if (msg.type === 'cancel') {
    controllers.get(msg.runId)?.abort()
    return
  }
  if (msg.type !== 'run') return
  const { id, op, params, files } = msg
  const controller = new AbortController()
  controllers.set(id, controller)
  const post = (data: unknown): void => self.postMessage(data)
  try {
    const result: VideoResultItem = await runVideoOpLocally(op, files, params, {
      signal: controller.signal,
      onProgress: (frac, text) => post({ id, type: 'progress', frac, text }),
    })
    post({ id, type: 'done', result })
  } catch (err) {
    const aborted = controller.signal.aborted || (err instanceof DOMException && err.name === 'AbortError')
    post({ id, type: 'error', message: aborted ? '已取消' : err instanceof Error ? err.message : String(err), aborted })
  } finally {
    controllers.delete(id)
  }
}
