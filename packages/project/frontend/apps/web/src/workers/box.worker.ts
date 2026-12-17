// 公共大文件 worker（DEV-8 F1 自 json-lab 抽取）：worker 内单例实例化 wasm，避免主线程卡顿
// 协议：{id, moduleId, request} → {id, result} | {id, error}
import { WasmBox, type BoxFactory } from 'box-bridge'

let boxPromise: Promise<WasmBox> | null = null

function getBox(): Promise<WasmBox> {
  if (!boxPromise) {
    boxPromise = (async () => {
      const { default: factory } = (await import('../wasm/box_core.js')) as {
        default: BoxFactory
      }
      return WasmBox.load(factory, import.meta.env.BASE_URL + 'wasm/')
    })()
  }
  return boxPromise
}

self.onmessage = async (e: MessageEvent<{ id: number; moduleId: string; request: unknown }>) => {
  const { id, moduleId, request } = e.data
  try {
    const box = await getBox()
    const result = box.invoke(moduleId, request)
    self.postMessage({ id, result })
  } catch (err) {
    self.postMessage({ id, error: err instanceof Error ? err.message : String(err) })
  }
}
