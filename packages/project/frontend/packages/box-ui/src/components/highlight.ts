// 轻量只读高亮：只做 JSON/字符串/数字着色，不引 CodeMirror
export function escapeHtml(s: string): string {
  return s
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
}

/**
 * 极简高亮：JSON/JS 风格的字符串、数字、关键字、标点。
 * 输入先整体转义，再对已转义文本做 token 着色，保证无 XSS 注入面。
 */
export function highlight(code: string, language = ''): string {
  const esc = escapeHtml(code)
  if (language !== 'json' && language !== 'js' && language !== 'javascript') {
    return esc
  }
  return esc.replace(
    /(&quot;(?:\\.|[^&\\]|&(?!quot;))*?&quot;)|(-?\b\d+(?:\.\d+)?(?:[eE][+-]?\d+)?\b)|\b(true|false|null|undefined)\b/g,
    (m, str, num, kw) => {
      if (str) return `<span class="tk-str">${str}</span>`
      if (num) return `<span class="tk-num">${num}</span>`
      if (kw) return `<span class="tk-kw">${kw}</span>`
      return m
    },
  )
}
