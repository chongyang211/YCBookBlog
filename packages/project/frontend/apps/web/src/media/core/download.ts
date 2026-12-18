// media/core/download —— 三族共享的下载与输出命名（DEV-19）
// 下载实现收敛于此；qr-studio/export 与各工具组件不再各自拼 <a download>

/** 触发浏览器下载 */
export function downloadBlob(blob: Blob, filename: string): void {
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = filename
  a.click()
  setTimeout(() => URL.revokeObjectURL(url), 1000)
}

/** 去掉最后一个扩展名：a.b.png → a.b */
export function baseName(name: string): string {
  const dot = name.lastIndexOf('.')
  return dot > 0 ? name.slice(0, dot) : name
}

/** 输出名：原名 + 处理后缀 + 扩展名，如 photo.png → photo-watermark.png */
export function derivedName(src: string, suffix: string, ext: string): string {
  return `${baseName(src)}-${suffix}.${ext.replace(/^\./, '')}`
}
