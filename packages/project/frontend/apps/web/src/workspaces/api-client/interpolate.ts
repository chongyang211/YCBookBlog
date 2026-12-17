// 环境变量 {{var}} 插值（DEV-11 F2，spec §4.2）
// 作用于 URL / query 表 / headers 值 / auth / body；未定义变量提示不阻塞

const VAR_RE = /\{\{\s*([\w.-]+)\s*\}\}/g

/** 用环境变量表插值；未定义的 {{var}} 按原样保留 */
export function interpolate(text: string, vars: Record<string, string>): string {
  return text.replace(VAR_RE, (whole, name: string) =>
    Object.prototype.hasOwnProperty.call(vars, name) ? vars[name] : whole,
  )
}

/** 收集文本中未在环境表定义的变量名 */
export function collectUndefined(text: string, vars: Record<string, string>): string[] {
  const out: string[] = []
  for (const m of text.matchAll(VAR_RE)) {
    if (!Object.prototype.hasOwnProperty.call(vars, m[1]) && !out.includes(m[1])) out.push(m[1])
  }
  return out
}
