// media/engine/l1/worker —— L1 Worker 托管入口（DEV-25）
// 每域一个 Worker；请求 {id, op, channels(ArrayBuffer), params} → 结果 {id, ok, channels}
// 会话在 Worker 内常驻（模块只编译一次）；取消由客户端 terminate 整个 Worker 实现。
import { L1Session, loadL1Module } from './session'
import { l1Fades, l1Gain, l1Resample } from './audio'

let sessionPromise: Promise<L1Session> | null = null

async function getSession(): Promise<L1Session> {
  if (!sessionPromise) sessionPromise = loadL1Module('audio').then((m) => L1Session.from(new WebAssembly.Instance(m, {})))
  return sessionPromise
}

interface Req {
  id: number
  op: 'resample' | 'gain' | 'fades'
  channels: ArrayBuffer[]
  srcRate?: number
  dstRate?: number
  gain?: number
  sampleRate?: number
  fadeInSec?: number
  fadeOutSec?: number
}

self.onmessage = async (e: MessageEvent<Req>) => {
  const { id, op, channels } = e.data
  try {
    const session = await getSession()
    let out: Float32Array[]
    if (op === 'resample') out = channels.map((b) => l1Resample(session, new Float32Array(b), e.data.srcRate!, e.data.dstRate!))
    else if (op === 'gain') out = channels.map((b) => l1Gain(session, new Float32Array(b), e.data.gain ?? 1))
    else out = channels.map((b) => l1Fades(session, new Float32Array(b), e.data.sampleRate ?? 48000, e.data.fadeInSec ?? 0, e.data.fadeOutSec ?? 0))
    const transfer = out.map((c) => c.buffer)
    ;(self as unknown as Worker).postMessage({ id, ok: true, channels: out }, transfer)
  } catch (err: unknown) {
    ;(self as unknown as Worker).postMessage({ id, ok: false, error: err instanceof Error ? err.message : String(err) })
  }
}
