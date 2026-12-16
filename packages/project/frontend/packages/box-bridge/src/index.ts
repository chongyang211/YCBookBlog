// box-bridge —— 六端唯一的 wasm 桥：加载核心、读 manifest、调工具
//
// 约定（见 docs/00.百宝箱技术设计方案.md §4.2）：
//   - 本包不含任何生成文件；emscripten 工厂（BoxCore）由各端 app 注入
//   - 启动时必须比对 box_abi_version()，错配直接拒启
//   - 核心 malloc 返回的 char* 读完后必须 box_free；box_last_error 返回静态串不可 free

export const BOX_ABI_VERSION = 1

// ---- manifest 类型（与核心 build_manifest() 输出一一对应） ----

export type BoxCategoryStatus = 'live' | 'coming' | 'hidden'

export interface BoxCategory {
  id: string
  title: string
  icon: string
  subtitle: string
  status: BoxCategoryStatus
  /** coming 分类在预告页展示的计划模块名列表 */
  plan?: string[]
}

export type BoxParamType = 'string' | 'int' | 'bool' | 'number'

export interface BoxParam {
  name: string
  type: BoxParamType
  label?: string
  /** string 型是否多行（textarea 渲染） */
  multiline?: boolean
  required?: boolean
  /** string 型可选项（select 渲染） */
  options?: string[]
  min?: number
  max?: number
  default?: string | number | boolean
}

export interface BoxResultSpec {
  type: string
  copyable?: boolean
}

export interface BoxModule {
  id: string
  category: string
  title: string
  params: BoxParam[]
  result: BoxResultSpec
}

export interface BoxManifest {
  abi: number
  categories: BoxCategory[]
  modules: BoxModule[]
}

// ---- emscripten 实例（MODULARIZE=1 + EXPORT_ES6=1，导出名 BoxCore） ----

export interface BoxModuleInstance {
  _box_abi_version(): number
  _box_runtime_create(): number
  _box_runtime_destroy(rt: number): void
  _box_last_error(rt: number): number
  _box_free(p: number): void
  _box_list_modules(rt: number): number
  _box_invoke(rt: number, moduleIdPtr: number, requestPtr: number): number
  UTF8ToString(ptr: number): string
  stringToNewUTF8(s: string): number
}

export type BoxFactory = (options?: Record<string, unknown>) => Promise<BoxModuleInstance>

// ---- 错误 ----

export class BoxError extends Error {
  constructor(
    public readonly code: number,
    message: string,
  ) {
    super(message)
    this.name = 'BoxError'
  }
}

// ---- 熵注入 ----

/**
 * 每次 invoke 注入 32 字节加密熵（hex），供核心模块做随机数/盐/IV。
 * `_box_` 前缀是桥接元数据约定：模块读取，不出现在结果里；
 * 调用方显式传入 `_box_entropy` 时（如测试固定熵）不覆盖。
 */
function randomEntropyHex(): string {
  const bytes = new Uint8Array(32)
  crypto.getRandomValues(bytes)
  let hex = ''
  for (const b of bytes) hex += b.toString(16).padStart(2, '0')
  return hex
}

// ---- 桥 ----

export class WasmBox {
  private rt = 0

  private constructor(private readonly mod: BoxModuleInstance) {
    const v = mod._box_abi_version()
    if (v !== BOX_ABI_VERSION) {
      throw new BoxError(v, `ABI 版本错配：核心 ${v}，桥 ${BOX_ABI_VERSION}，拒绝启动`)
    }
    this.rt = mod._box_runtime_create()
    if (!this.rt) throw new BoxError(4, 'box_runtime_create 失败')
  }

  /** @param wasmBaseUrl wasm 二进制所在目录（末尾带 /，如 '/wasm/'） */
  static async load(factory: BoxFactory, wasmBaseUrl: string): Promise<WasmBox> {
    const mod = await factory({
      locateFile: (path: string) =>
        path.endsWith('.wasm') ? wasmBaseUrl + path.slice(path.lastIndexOf('/') + 1) : path,
    })
    return new WasmBox(mod)
  }

  /** 全量 manifest（分类 + 模块 + 参数 schema），核心侧是唯一事实来源 */
  list(): BoxManifest {
    const p = this.mod._box_list_modules(this.rt)
    if (!p) this.fail('box_list_modules')
    const s = this.mod.UTF8ToString(p)
    this.mod._box_free(p)
    return JSON.parse(s) as BoxManifest
  }

  /**
   * 通用调用：request 任意可 JSON 序列化对象，返回核心的 JSON 响应。
   * 模块级失败（返回 NULL）抛 BoxError，错误详情来自 box_last_error()；
   * 业务级失败（如 JSON 语法错误）在响应体里，由调用方展示。
   */
  invoke(moduleId: string, request: unknown): any {
    const req: Record<string, unknown> =
      request && typeof request === 'object' ? { ...(request as Record<string, unknown>) } : {}
    if (!('_box_entropy' in req)) req._box_entropy = randomEntropyHex()
    const mPtr = this.mod.stringToNewUTF8(moduleId)
    const rPtr = this.mod.stringToNewUTF8(JSON.stringify(req))
    try {
      const outPtr = this.mod._box_invoke(this.rt, mPtr, rPtr)
      if (!outPtr) this.fail(`box_invoke(${moduleId})`)
      const s = this.mod.UTF8ToString(outPtr)
      this.mod._box_free(outPtr)
      return JSON.parse(s)
    } finally {
      this.mod._box_free(mPtr)
      this.mod._box_free(rPtr)
    }
  }

  /** 最近一次失败的错误详情；无错误返回 null */
  lastError(): string | null {
    const p = this.mod._box_last_error(this.rt)
    return p ? this.mod.UTF8ToString(p) : null // 静态串，不可 box_free
  }

  dispose(): void {
    if (this.rt) {
      this.mod._box_runtime_destroy(this.rt)
      this.rt = 0
    }
  }

  private fail(what: string): never {
    throw new BoxError(4, `${what} 失败：${this.lastError() ?? '未知错误'}`)
  }
}

/** 便捷别名 */
export const loadBox = WasmBox.load
