// save-file —— 统一保存桥（v2.6.0 plan-0-project-desktop-host-bridge）
//
// 平台分流：
//   web / mobile → 既有 <a download> 锚点下载（Web 行为零变化）
//   desktop      → box_host_call('file.save')：Rust 侧弹系统保存对话框 + 写盘
//
// 依赖注入设计：box-bridge 被六端共享，本模块不 import 任何平台 SDK，
// 由各端 app 传入 platform 与 DesktopInvoker（apps/web 注入 @tauri-apps/api 的 invoke）。

import type { BoxPlatform } from './manifest'

/** 桌面端命令调用器（apps/web 注入 @tauri-apps/api/core 的 invoke） */
export type DesktopInvoker = (cmd: string, args: Record<string, unknown>) => Promise<unknown>

export interface FileSaveResult {
  ok: boolean
  /** 桌面端用户在保存对话框点了取消 */
  cancelled?: boolean
  /** 保存路径（仅桌面端成功时有） */
  path?: string
  error?: string
}

/** 宿主 box_host_call 的统一响应形态（与 Rust BoxHostCallResponse 对齐） */
interface HostCallResponse {
  ok?: boolean
  data?: { cancelled?: boolean; path?: string }
  error?: string
}

/** Blob → base64（FileReader dataURL，兼容 jsdom 与旧环境） */
function blobToBase64(blob: Blob): Promise<string> {
  return new Promise((resolve, reject) => {
    const fr = new FileReader()
    fr.onerror = () => reject(new Error('文件读取失败'))
    fr.onload = () => {
      const url = String(fr.result)
      resolve(url.slice(url.indexOf(',') + 1))
    }
    fr.readAsDataURL(blob)
  })
}

/** 既有 Web 下载路径：blob 锚点，行为与迁移前完全一致 */
function triggerAnchorDownload(blob: Blob, filename: string): void {
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = filename
  a.click()
  setTimeout(() => URL.revokeObjectURL(url), 1000)
}

/**
 * 统一保存入口。fire-and-forget 场景直接 `void saveBlob(...)` 并在调用方 catch。
 * 桌面端用户取消返回 `{ ok:false, cancelled:true }`（不算错误）；写盘失败返回 `{ ok:false, error }`。
 */
export async function saveBlob(
  platform: BoxPlatform,
  suggestedName: string,
  mime: string,
  blob: Blob,
  invoke?: DesktopInvoker,
): Promise<FileSaveResult> {
  if (platform === 'desktop' && invoke) {
    const data = await blobToBase64(blob)
    const res = (await invoke('box_host_call', {
      request: {
        action: 'file.save',
        payload: { suggestedName, ...(mime ? { mime } : {}), data },
      },
    })) as HostCallResponse
    if (res?.ok) return { ok: true, path: res.data?.path }
    if (res?.data?.cancelled) return { ok: false, cancelled: true, error: res.error ?? 'cancelled' }
    return { ok: false, error: res?.error ?? '保存失败' }
  }
  triggerAnchorDownload(blob, suggestedName)
  return { ok: true }
}

/** Uint8Array 便捷版（zip 等字节流场景） */
export async function saveBytes(
  platform: BoxPlatform,
  suggestedName: string,
  mime: string,
  bytes: Uint8Array,
  invoke?: DesktopInvoker,
): Promise<FileSaveResult> {
  return saveBlob(platform, suggestedName, mime, new Blob([bytes as BlobPart], { type: mime }), invoke)
}
