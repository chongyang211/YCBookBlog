// 代码片段生成（DEV-11 F2）：调核心 devtools.curl op=gen（同步 wasm）
import { getBox } from '../../box/loader'

export type SnippetLang = 'curl' | 'fetch' | 'python'

export const SNIPPET_LANGS: Array<{ id: SnippetLang; label: string }> = [
  { id: 'curl', label: 'cURL' },
  { id: 'fetch', label: 'JS fetch' },
  { id: 'python', label: 'Python' },
]

/** 请求对象 → 指定语言代码片段；核心报错（业务级）原样上抛给 UI */
export async function genSnippet(request: unknown, lang: SnippetLang): Promise<string> {
  const box = await getBox()
  const res = (await Promise.resolve(
    box.invoke('devtools.curl', { op: 'gen', lang, request }),
  )) as { ok?: boolean; code?: string; error?: string }
  if (res.ok && typeof res.code === 'string') return res.code
  throw new Error(res.error ?? '代码片段生成失败')
}
