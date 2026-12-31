// media/core/download —— 三族共享的下载与输出命名（DEV-19）
// 下载实现收敛于此；qr-studio/export 与各工具组件不再各自拼 <a download>
// v2.6.0：桌面端经宿主保存对话框落盘（box_host_call file.save），Web 仍走锚点
import { saveBlob } from 'box-bridge'
import { desktopInvoke, platform } from '../../platform'

/** 触发下载：桌面端弹系统保存对话框（取消/失败仅 console，不打断 UI） */
export function downloadBlob(blob: Blob, filename: string): void {
  void saveBlob(platform, filename, blob.type, blob, desktopInvoke).catch((e) =>
    console.error('[file.save]', filename, e),
  )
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
