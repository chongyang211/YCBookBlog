// image-studio/export-zip —— 批量结果打包 zip（fflate，本机处理不上传，DEV-13 批次二 B2-T1）
// 入参为结构化 { outName, blob }（ImageResultItem / AudioResultItem 均满足），音频工坊复用（DEV-14）
import { zip, unzip } from 'fflate'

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

/** 触发浏览器下载 zip */
export function downloadZip(data: Uint8Array, filename = 'image-studio.zip'): void {
  const blob = new Blob([data.slice().buffer as ArrayBuffer], { type: 'application/zip' })
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = filename
  a.click()
  setTimeout(() => URL.revokeObjectURL(url), 1000)
}

/** 测试辅助：解开 zip 返回 文件名 → 字节 */
export function unzipToMap(data: Uint8Array): Promise<Record<string, Uint8Array>> {
  return new Promise((resolve, reject) => {
    unzip(data, (err, files) => (err ? reject(err) : resolve(files)))
  })
}
