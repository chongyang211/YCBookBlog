// media/core/zip —— 批量结果打包 zip（fflate，本机处理不上传）
// 自 image-studio/export-zip.ts 迁入（DEV-13 批次二 B2-T1），三族共用（DEV-19）
// v2.6.0：桌面端经宿主保存对话框落盘，Web 仍走锚点
import { zip, unzip } from 'fflate'
import { saveBytes } from 'box-bridge'
import { desktopInvoke, platform } from '../../platform'

export interface ZipItem {
  outName: string
  blob: Blob
}

/** Blob → 字节（FileReader 兼容 jsdom 与旧环境） */
function blobToBytes(blob: Blob): Promise<Uint8Array> {
  return new Promise((resolve, reject) => {
    const fr = new FileReader()
    fr.onerror = () => reject(new Error('文件读取失败'))
    fr.onload = () => resolve(new Uint8Array(fr.result as ArrayBuffer))
    fr.readAsArrayBuffer(blob)
  })
}

/** 结果项 → zip 字节数组（同名去重：追加 -2/-3 序号） */
export function zipFiles(items: ZipItem[]): Promise<Uint8Array> {
  const seen = new Set<string>()
  return new Promise((resolve, reject) => {
    ;(async () => {
      try {
        const files: Record<string, Uint8Array> = {}
        for (const item of items) {
          let name = item.outName
          let n = 2
          while (seen.has(name)) name = `${item.outName.replace(/(\.[^.]+)$/, `-${n}$1`)}`
          seen.add(name)
          files[name] = await blobToBytes(item.blob)
        }
        zip(files, { level: 6 }, (err, data) => (err ? reject(err) : resolve(data)))
      } catch (e) {
        reject(e instanceof Error ? e : new Error(String(e)))
      }
    })()
  })
}

/** 触发 zip 下载：桌面端弹系统保存对话框（取消/失败仅 console） */
export function downloadZip(data: Uint8Array, filename = 'media-results.zip'): void {
  void saveBytes(platform, filename, 'application/zip', data, desktopInvoke).catch((e) =>
    console.error('[file.save]', filename, e),
  )
}

/** 测试辅助：解开 zip 返回 文件名 → 字节 */
export function unzipToMap(data: Uint8Array): Promise<Record<string, Uint8Array>> {
  return new Promise((resolve, reject) => {
    unzip(data, (err, files) => (err ? reject(err) : resolve(files)))
  })
}
