// 语言包懒加载映射：仅按需 import，避免 CodeMirror 进入入口 chunk
import type { Extension } from '@codemirror/state'

type Loader = () => Promise<Extension[]>

const LOADERS: Record<string, Loader> = {
  json: () => import('@codemirror/lang-json').then((m) => [m.json()]),
  xml: () => import('@codemirror/lang-xml').then((m) => [m.xml()]),
  yaml: () => import('@codemirror/lang-yaml').then((m) => [m.yaml()]),
  js: () => import('@codemirror/lang-javascript').then((m) => [m.javascript()]),
  javascript: () => import('@codemirror/lang-javascript').then((m) => [m.javascript()]),
  typescript: () =>
    import('@codemirror/lang-javascript').then((m) => [m.javascript({ typescript: true })]),
  python: () => import('@codemirror/lang-python').then((m) => [m.python()]),
}

export function languageIds(): string[] {
  return Object.keys(LOADERS)
}

/** 未知/纯文本返回 null（不加语法扩展） */
export function loadLanguage(id: string): Promise<Extension[] | null> {
  const loader = LOADERS[id]
  return loader ? loader().catch(() => null) : Promise.resolve(null)
}
