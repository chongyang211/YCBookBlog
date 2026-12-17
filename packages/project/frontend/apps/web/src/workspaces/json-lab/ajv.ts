// 宿主侧 JSON Schema 校验（Ajv draft 2020-12 + ajv-formats，懒加载独立 chunk；spec G5）
// 约束：bundle 内离线可用；不支持的关键字由 Ajv 报 unknown keyword，前端按错误列表展示

export interface SchemaError {
  path: string
  message: string
}

export type SchemaResult = { ok: true; valid: boolean; errors: SchemaError[] } | { ok: false; error: string }

let ajvPromise: Promise<AjvLike> | null = null

interface AjvLike {
  compile(schema: object): (data: unknown) => boolean
}

/** 懒加载 Ajv（同一会话复用实例）；失败抛错由调用方展示 */
async function getAjv(): Promise<AjvLike> {
  if (!ajvPromise) {
    ajvPromise = (async () => {
      const { default: AjvCtor } = await import('ajv/dist/2020')
      const { default: addFormats } = await import('ajv-formats')
      const ajv = new AjvCtor({ allErrors: true })
      addFormats(ajv)
      return ajv as unknown as AjvLike
    })()
  }
  return ajvPromise
}

/* JSON Pointer（/a/0/b）→ 路径展示（$.a[0].b），与 json-lab 的 JSONPath 口径一致 */
function pointerToPath(p: string): string {
  if (!p) return '$'
  const segs = p.split('/').slice(1).map((s) => s.replace('~1', '/').replace('~0', '~'))
  let out = '$'
  for (const s of segs) {
    if (/^\d+$/.test(s)) out += `[${s}]`
    else out += `.${s}`
  }
  return out
}

export async function validateSchema(dataText: string, schemaText: string): Promise<SchemaResult> {
  let data: unknown
  try {
    data = JSON.parse(dataText)
  } catch (e) {
    return { ok: false, error: '数据不是合法 JSON：' + (e instanceof Error ? e.message : String(e)) }
  }
  let schema: object
  try {
    schema = JSON.parse(schemaText)
  } catch (e) {
    return { ok: false, error: 'Schema 不是合法 JSON：' + (e instanceof Error ? e.message : String(e)) }
  }
  let validate: (data: unknown) => boolean
  try {
    validate = (await getAjv()).compile(schema)
  } catch (e) {
    return { ok: false, error: 'Schema 自身不合法：' + (e instanceof Error ? e.message : String(e)) }
  }
  const valid = validate(data)
  // Ajv 校验函数的 errors 属性是事实来源
  const raw = (validate as { errors?: Array<{ instancePath: string; message?: string }> }).errors ?? []
  return {
    ok: true,
    valid,
    errors: raw.map((e) => ({ path: pointerToPath(e.instancePath), message: e.message ?? '' })),
  }
}
