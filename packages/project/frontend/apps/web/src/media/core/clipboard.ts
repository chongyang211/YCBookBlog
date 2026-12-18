// media/core/clipboard —— 剪贴板图片提取（DEV-20）
// FileSlot 的粘贴导入调用；纯函数，便于单测

export interface ClipboardItemLike {
  type: string
  getAsFile(): File | null
}

const EXT: Record<string, string> = {
  'image/png': 'png',
  'image/jpeg': 'jpg',
  'image/webp': 'webp',
  'image/gif': 'gif',
  'image/bmp': 'bmp',
  'image/svg+xml': 'svg',
  'image/avif': 'avif',
}

/** 粘贴文件命名：paste-时分秒.扩展名（剪贴板截图没有文件名） */
export function pasteFileName(mime: string, date: Date): string {
  const p = (n: number): string => String(n).padStart(2, '0')
  const stamp = `${p(date.getHours())}${p(date.getMinutes())}${p(date.getSeconds())}`
  return `paste-${stamp}.${EXT[mime] ?? 'png'}`
}

/** 取出剪贴板里全部图片项并转成带名字的 File；没有图片返回空数组 */
export function extractClipboardImages(items: ArrayLike<ClipboardItemLike>, date: Date = new Date()): File[] {
  const out: File[] = []
  for (let i = 0; i < items.length; i++) {
    const item = items[i]
    if (!item.type.startsWith('image/')) continue
    const file = item.getAsFile()
    if (!file) continue
    out.push(new File([file], file.name || pasteFileName(item.type, date), { type: item.type, lastModified: date.getTime() }))
  }
  return out
}
