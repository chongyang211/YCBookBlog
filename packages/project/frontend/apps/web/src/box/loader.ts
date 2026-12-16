// loader —— 注入 emscripten 工厂（本地产物 src/wasm/box_core.js 由
// scripts/build-wasm.sh 生成；桌面/移动壳换成各自的注入方式，桥不感知端）
import { WasmBox, type BoxFactory } from 'box-bridge'

let promise: Promise<WasmBox> | null = null

export function getBox(): Promise<WasmBox> {
  if (!promise) {
    promise = (async () => {
      const { default: factory } = (await import('../wasm/box_core.js')) as {
        default: BoxFactory
      }
      return WasmBox.load(factory, import.meta.env.BASE_URL + 'wasm/')
    })()
  }
  return promise
}
