// image-studio/engine/svg —— SVG 转 PNG（DEV-17 批次一）
// 安全口径：blob URL → <img> 位图通道绘制（不执行内嵌脚本），禁 innerHTML 注入
// 外链资源加载失败即报错提示；字体缺失无法主动探测，交给 draw 结果目测（UI 注明）

export interface SvgCheck {
  ok: boolean
  error?: string
  /** 从根元素 width/height 属性读出的固有尺寸（可缺省） */
  width?: number
  height?: number
}

/** 基础校验：必须是 <svg> 根、读取 width/height 属性（供 UI 预填输出尺寸） */
export function checkSvg(text: string): SvgCheck {
  const t = text.trim()
  if (!t) return { ok: false, error: 'SVG 内容为空' }
  if (!/<svg[\s>]/i.test(t)) return { ok: false, error: '未找到 <svg> 根元素' }
  if (!/xmlns/i.test(t)) return { ok: false, error: '缺少 xmlns 命名空间声明，部分环境无法渲染' }
  const wAttr = /\bwidth\s*=\s*["']([\d.]+)(?:px)?["']/i.exec(t)
  const hAttr = /\bheight\s*=\s*["']([\d.]+)(?:px)?["']/i.exec(t)
  const width = wAttr ? Math.round(Number(wAttr[1])) : undefined
  const height = hAttr ? Math.round(Number(hAttr[1])) : undefined
  return { ok: true, width: width && width > 0 ? width : undefined, height: height && height > 0 ? height : undefined }
}

/** 输出尺寸校验（与工作台导出上限一致） */
export function checkSvgOutputSize(width: number, height: number): string | null {
  if (!Number.isFinite(width) || !Number.isFinite(height) || width < 1 || height < 1) return '输出尺寸必须为正数'
  if (width > 8192 || height > 8192) return '输出尺寸超过上限（8192px）'
  return null
}

/** 加载 SVG 文本为 HTMLImageElement（blob URL，<img> 位图通道） */
export function loadSvgImage(text: string): Promise<HTMLImageElement> {
  const check = checkSvg(text)
  if (!check.ok) return Promise.reject(new Error(check.error ?? 'SVG 无效'))
  const blob = new Blob([text], { type: 'image/svg+xml' })
  const url = URL.createObjectURL(blob)
  const img = new Image()
  return new Promise<HTMLImageElement>((resolve, reject) => {
    img.onload = () => resolve(img)
    img.onerror = () => reject(new Error('SVG 渲染失败（可能引用了外链资源或字体）'))
    img.src = url
  }).finally(() => {
    setTimeout(() => URL.revokeObjectURL(url), 1000)
  })
}

/** 栅格化为 PNG Blob（无固有尺寸时用输出尺寸兜底） */
export async function svgToPng(
  text: string,
  outWidth: number,
  outHeight: number,
  mime: 'image/png' | 'image/jpeg' = 'image/png',
): Promise<Blob> {
  const err = checkSvgOutputSize(outWidth, outHeight)
  if (err) throw new Error(err)
  const img = await loadSvgImage(text)
  const canvas = document.createElement('canvas')
  canvas.width = outWidth
  canvas.height = outHeight
  const ctx = canvas.getContext('2d')
  if (!ctx) throw new Error('无法创建画布上下文')
  if (mime === 'image/jpeg') {
    ctx.fillStyle = '#ffffff'
    ctx.fillRect(0, 0, outWidth, outHeight)
  }
  ctx.drawImage(img, 0, 0, outWidth, outHeight)
  return await new Promise<Blob>((resolve, reject) => {
    canvas.toBlob((b) => (b ? resolve(b) : reject(new Error('编码失败'))), mime)
  })
}
