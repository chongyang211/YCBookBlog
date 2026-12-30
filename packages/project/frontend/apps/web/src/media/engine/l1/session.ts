// media/engine/l1 —— L1 独立媒体 wasm 会话（DEV-25）
// 会话 = 纯 wasm 实例 + TS 侧 bump allocator：每次 op 在线性内存高区临时布局输入/输出，
// 调用后游标归零，无持久分配、无 C 侧 malloc（L1 纯函数语义，见 core common/media_l1.h）。
// 内存基址取 1MB：高于 emscripten 静态数据 + 默认 64KB 栈区，且与函数实现无共享。
export const L1_MEMORY_BASE = 1024 * 1024

export interface L1Exports {
  memory: WebAssembly.Memory
  [fn: string]: WebAssembly.ExportValue
}

export class L1Session {
  readonly exports: L1Exports
  private cursor = L1_MEMORY_BASE

  private constructor(exports: L1Exports) {
    this.exports = exports
  }

  static from(instance: WebAssembly.Instance): L1Session {
    const memory = instance.exports.memory as WebAssembly.Memory | undefined
    if (!memory) throw new Error('L1 模块缺少 memory 导出')
    return new L1Session(instance.exports as L1Exports)
  }

  static async fromBytes(bytes: BufferSource): Promise<L1Session> {
    const { instance } = await WebAssembly.instantiate(bytes, {})
    return L1Session.from(instance)
  }

  /** 确保线性内存 ≥ base+bytes；按页向上增长 */
  private ensure(bytes: number): void {
    const need = L1_MEMORY_BASE + bytes
    const have = this.exports.memory.buffer.byteLength
    if (have < need) {
      const pages = Math.ceil((need - have) / 65536)
      this.exports.memory.grow(pages)
    }
  }

  /** 临时分配（16 字节对齐）；本 op 结束后 reset */
  alloc(bytes: number): number {
    this.ensure(this.cursor - L1_MEMORY_BASE + bytes)
    const ptr = this.cursor
    this.cursor += (bytes + 15) & ~15
    return ptr
  }

  /** op 结束：游标归零（无持久分配） */
  reset(): void {
    this.cursor = L1_MEMORY_BASE
  }

  /** 写入一段 Float32 并返回指针 */
  writeF32(data: Float32Array): number {
    const ptr = this.alloc(data.byteLength)
    new Float32Array(this.exports.memory.buffer, ptr, data.length).set(data)
    return ptr
  }

  /** 写入一段字节并返回指针 */
  writeU8(data: Uint8Array): number {
    const ptr = this.alloc(data.byteLength)
    new Uint8Array(this.exports.memory.buffer, ptr, data.length).set(data)
    return ptr
  }

  /** 读取一段 Float32 视图（拷贝出独立数组，防 memory.grow 后 buffer 失效） */
  readF32(ptr: number, len: number): Float32Array {
    return new Float32Array(this.exports.memory.buffer, ptr, len).slice()
  }

  /** 读取一段字节（拷贝出独立数组） */
  readU8(ptr: number, len: number): Uint8Array {
    return new Uint8Array(this.exports.memory.buffer, ptr, len).slice()
  }

  call(fn: string, ...args: number[]): number {
    const f = this.exports[fn]
    if (typeof f !== 'function') throw new Error(`L1 模块缺少导出 ${fn}`)
    return (f as (...a: number[]) => number)(...args)
  }
}

/** 懒加载模块（浏览器路径；测试用 fromBytes 直连）。默认经 BASE_URL 解析，子路径部署不会 404 */
export async function loadL1Module(
  domain: string,
  baseUrl: string = `${import.meta.env.BASE_URL}wasm/l1/`,
): Promise<WebAssembly.Module> {
  const url = `${baseUrl}box_media_${domain}.wasm`
  const res = await fetch(url)
  if (!res.ok) throw new Error(`L1 模块加载失败：${url}（${res.status}）`)
  const buf = await res.arrayBuffer()
  return WebAssembly.compile(buf)
}
