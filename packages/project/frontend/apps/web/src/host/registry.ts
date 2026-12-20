// host/registry —— 宿主模块定义与调用（DEV-10 F2/F3）
// 四个 impl:'host' 模块：network.dns / network.rdap / network.http.inspect / network.domain
// 调用层按 impl 分派：host 模块走 HostBridge（异步），core 模块走 wasm（同步）——见 ToolView.run()
// 约束：不做代理中转；仅限自有或已获授权的目标，不做批量/全网扫描（合规提示在 UI 常驻）
import {
  createWebHostBridge,
  DEFAULT_DOH_RESOLVERS,
  type BoxModule,
  type HostBridge,
  type HostCallOptions,
} from 'box-bridge'
import { pushHistory } from './history'
import { buildHttpPayload, type ApiRequestForm } from '../workspaces/api-client/request-build'
import { pushHistory as pushApiHistory } from '../workspaces/api-client/store'
import type { MediaTool } from '../media/core/registry'
import { IMAGE_STUDIO_ID, imageTools } from '../workspaces/image-studio/tools'
import { AUDIO_STUDIO_ID, audioTools } from '../workspaces/audio-studio/tools'
import { VIDEO_STUDIO_ID, videoTools } from '../workspaces/video-studio/tools'

// ---- 宿主能力桥（单例） ----

let bridge: HostBridge | null = null

export function getHostBridge(): HostBridge {
  if (!bridge) bridge = createWebHostBridge()
  return bridge
}

// 测试/桌面端注入自定义桥
export function setHostBridge(b: HostBridge | null): void {
  bridge = b
}

// ---- 宿主模块 manifest 定义 ----

const DNS_TYPES = ['A', 'AAAA', 'CNAME', 'MX', 'TXT', 'NS', 'SOA', 'SRV', 'CAA', 'PTR']

export const hostModules: BoxModule[] = [
  {
    id: 'network.dns',
    category: 'network',
    title: 'DNS 解析',
    subtitle: 'DoH 多解析器对比（Google / Cloudflare / AliDNS / 自定义）',
    icon: '🌐',
    params: [
      { name: 'name', type: 'string', required: true, label: '域名', placeholder: 'example.com' },
      { name: 'type', type: 'string', options: DNS_TYPES, default: 'A', label: '记录类型' },
      {
        name: 'resolvers',
        type: 'string',
        multiline: true,
        rows: 3,
        label: '自定义解析器（每行一个 DoH 端点，留空用默认三家）',
        placeholder: 'https://dns.my/resolve',
      },
    ],
    result: { type: 'json-tree' },
    capabilities: ['net.dns.resolve'],
    ui: { workspace: 'network-dns' },
  },
  {
    id: 'network.rdap',
    category: 'network',
    title: '域名注册信息',
    subtitle: 'RDAP（rdap.org 引导）：注册商 / 日期 / 状态 / NS / 到期倒计时',
    icon: '🧭',
    params: [{ name: 'domain', type: 'string', required: true, label: '域名', placeholder: 'example.com' }],
    result: { type: 'json-tree' },
    capabilities: ['net.rdap.lookup'],
  },
  {
    id: 'network.http.inspect',
    category: 'network',
    title: 'HTTP 检查',
    subtitle: 'Web 版：CORS 允许时读状态与头；否则 no-cors 可达性探测',
    icon: '🔎',
    params: [
      { name: 'url', type: 'string', required: true, label: 'URL', placeholder: 'https://api.github.com' },
      { name: 'method', type: 'string', options: ['GET', 'HEAD'], default: 'GET', label: '方法' },
      {
        name: 'mode',
        type: 'string',
        options: [{ value: 'cors', label: 'cors（读状态与头）' }, { value: 'probe', label: 'probe（仅可达性）' }],
        default: 'cors',
        label: '模式',
      },
      { name: 'headers', type: 'kv', label: '请求头（可选）' },
      { name: 'timeout_ms', type: 'int', min: 1000, max: 60000, default: 15000, label: '超时（毫秒）' },
    ],
    result: { type: 'json-tree' },
    capabilities: ['net.http.request'],
  },
  {
    id: 'network.domain',
    category: 'network',
    title: '域名体检',
    subtitle: 'Web 版：DNS 概览 + RDAP + 可达性三卡片并行（安全头 / TLS / 端口由桌面端提供）',
    icon: '🩺',
    params: [{ name: 'domain', type: 'string', required: true, label: '域名', placeholder: 'example.com' }],
    result: { type: 'json-tree' },
    capabilities: ['net.dns.resolve', 'net.rdap.lookup', 'net.http.request'],
    ui: { workspace: 'network-domain' },
  },
  {
    id: 'api.request',
    category: 'api',
    title: '接口调试',
    subtitle: 'Web 版：请求构建 / 集合 / 环境 / 历史 / curl 导入 / 代码片段（受 CORS 限制）',
    icon: '📡',
    params: [
      { name: 'method', type: 'string', options: ['GET', 'POST', 'PUT', 'PATCH', 'DELETE', 'HEAD', 'OPTIONS'], default: 'GET', label: '方法' },
      { name: 'url', type: 'string', required: true, label: 'URL', placeholder: 'https://httpbin.org/get' },
    ],
    result: { type: 'json-tree' },
    capabilities: ['net.http.request'],
    ui: { workspace: 'api-client' },
  },
]

// ---- 媒体宿主模块（DEV-13 起；DEV-19 改为注册表驱动） ----
// 工具条目由三族 tools.ts 生成并 ui.hidden（分类页不铺卡片，命令面板可搜、/t/<id> 直达）
// 分类页只保留三张工坊入口卡；核心模块 media.image.inspect 仍作为独立卡片

function toolModules(tools: MediaTool[], workspace: string, label: string, capability: string): BoxModule[] {
  return tools.map((t) => ({
    id: t.id,
    category: 'media',
    title: t.title,
    subtitle: `${t.subtitle}（${label}）`,
    icon: t.icon,
    params: [],
    result: { type: 'json-tree' },
    capabilities: [capability],
    ui: { workspace, hidden: true },
  }))
}

function studioModule(id: string, title: string, subtitle: string, icon: string, workspace: string, group: string): BoxModule {
  return {
    id,
    category: 'media',
    title,
    subtitle,
    icon,
    params: [],
    result: { type: 'json-tree' },
    capabilities: [],
    ui: { workspace, group },
  }
}

/** 图片工坊入口 + 工具（14 条工具，均隐藏） */
export const mediaModules: BoxModule[] = [
  studioModule(IMAGE_STUDIO_ID, '图片工坊', '压缩 / 转换 / 缩放裁剪 / EXIF / 滤镜 / 水印 / 图标 / 拼图 / 切图 / 取色 / SVG，本地处理不上传', '🖼️', 'image-studio', '工坊'),
  ...toolModules(imageTools, 'image-studio', '图片工坊', 'media.canvas'),
]

/** 音频工坊入口 + 工具（10 条工具，均隐藏） */
export const audioModules: BoxModule[] = [
  studioModule(AUDIO_STUDIO_ID, '音频工坊', '转换 / 裁剪 / 合并 / 音量 / 提取 / 变速 / 混音 / 静音切分 / 标签 / 铃声', '🎵', 'audio-studio', '工坊'),
  ...toolModules(audioTools, 'audio-studio', '音频工坊', 'media.audio'),
]

/** 视频工坊入口 + 工具（13 条工具，均隐藏） */
export const videoModules: BoxModule[] = [
  studioModule(VIDEO_STUDIO_ID, '视频工坊', '转换 / 时长裁剪 / 合并 / 压缩 / 截帧 / 去音轨 / 画面裁剪 / GIF / 变速 / 水印 / 雪碧图 / 分段切割', '🎞️', 'video-studio', '工坊'),
  ...toolModules(videoTools, 'video-studio', '视频工坊', 'media.video'),
]

// ---- 调用入口（按模块 id 分派到能力） ----

const MEDIA_STUDIOS = [
  { ids: imageTools.map((t) => t.id), title: '图片工坊' },
  { ids: audioTools.map((t) => t.id), title: '音频工坊' },
  { ids: videoTools.map((t) => t.id), title: '视频工坊' },
]

function mediaStudioOf(moduleId: string): { title: string } | null {
  return MEDIA_STUDIOS.find((s) => s.ids.includes(moduleId)) ?? null
}


export async function hostInvoke(
  moduleId: string,
  request: Record<string, unknown>,
  opts?: HostCallOptions,
): Promise<unknown> {
  const p = request ?? {}
  // 媒体工具需要文件输入，通用卡片表单无法承载：按注册表引导进入对应工坊
  const studio = mediaStudioOf(moduleId)
  if (studio) {
    throw new Error(`该工具需要选择文件，请在${studio.title}中使用（media 分类 → ${studio.title}）`)
  }
  switch (moduleId) {
    case 'network.dns':
      return getHostBridge().call(
        'net.dns.resolve',
        {
          name: p.name,
          type: p.type ?? 'A',
          ...(p.resolvers ? { resolvers: String(p.resolvers).split('\n').map((s) => s.trim()).filter(Boolean) } : {}),
        },
        opts,
      )
    case 'network.rdap':
      return getHostBridge().call('net.rdap.lookup', { domain: p.domain }, opts)
    case 'network.http.inspect': {
      const res = (await getHostBridge().call(
        'net.http.request',
        {
          url: p.url,
          method: p.method ?? 'GET',
          mode: p.mode ?? 'cors',
          ...(p.headers ? { headers: p.headers } : {}),
          ...(p.timeout_ms ? { timeout_ms: Number(p.timeout_ms) } : {}),
        },
        opts,
      )) as Record<string, unknown>
      // 历史脱敏：仅 method/host/status/耗时（spec §8-8，仅 http.inspect 写入）
      pushHistory(String(p.method ?? 'GET'), String(p.url), Number(res.status), Number(res.elapsed_ms))
      return res
    }
    case 'network.domain':
      return domainCheckup(p, opts)
    case 'api.request': {
      // 表单态 → bridge payload（工作台层环境插值 + query/headers/auth/body 组装，spec §4.4/§8-8）
      const vars = (p.vars && typeof p.vars === 'object' ? p.vars : {}) as Record<string, string>
      const { payload, warnings } = buildHttpPayload(p as unknown as ApiRequestForm, vars)
      const res = (await getHostBridge().call('net.http.request', payload, opts)) as Record<string, unknown>
      // 历史脱敏（spec §8-7）：仅 method/url/status/耗时，不含 headers/body/auth
      pushApiHistory(String(payload.method), String(payload.url), Number(res.status), Number(res.elapsed_ms))
      return { ...res, warnings }
    }
    default:
      throw new Error(`hostInvoke：未知宿主模块 ${moduleId}`)
  }
}

// ---- 域名体检（Web 版三卡片，allSettled 互不阻塞） ----

export interface CheckupCard {
  ok: boolean
  label: string
  data?: unknown
  error?: string
  elapsed_ms: number
}

async function timed<T>(p: Promise<T>): Promise<{ data: T; elapsed_ms: number }> {
  const started = performance.now()
  const data = await p
  return { data, elapsed_ms: Math.round(performance.now() - started) }
}

async function dnsOverview(domain: string, opts?: HostCallOptions): Promise<unknown> {
  // 默认解析器（第一家）查 A/AAAA/MX/NS 汇总（plan §4 口径）
  const first = DEFAULT_DOH_RESOLVERS[0]
  const types = ['A', 'AAAA', 'MX', 'NS'] as const
  const settled = await Promise.allSettled(
    types.map((t) =>
      timed(getHostBridge().call('net.dns.resolve', { name: domain, type: t, resolvers: [first] }, opts)),
    ),
  )
  const byType: Record<string, unknown> = {}
  let failures = 0
  settled.forEach((r, i) => {
    if (r.status === 'fulfilled') {
      const arr = r.value.data as Array<Record<string, unknown>>
      const firstRes = arr?.[0] ?? null
      const answers = (firstRes?.answers as unknown[]) ?? []
      byType[types[i]] = {
        ok: Boolean(firstRes?.ok),
        rcode: firstRes?.rcode ?? null,
        count: answers.length,
        records: answers.map((a) => (a as Record<string, unknown>)?.data ?? ''),
        elapsed_ms: r.value.elapsed_ms,
      }
    } else {
      failures++
      byType[types[i]] = { ok: false, error: String(r.reason), elapsed_ms: 0 }
    }
  })
  return { resolver: first.id, types: byType, failures }
}

async function domainCheckup(p: Record<string, unknown>, opts?: HostCallOptions): Promise<unknown> {
  const domain = typeof p.domain === 'string' ? p.domain.trim().replace(/\.$/, '') : ''
  if (!domain) throw new Error('network.domain：缺少非空参数 domain')

  const [dns, rdap, http] = await Promise.allSettled([
    timed(dnsOverview(domain, opts)),
    timed(getHostBridge().call('net.rdap.lookup', { domain }, opts)),
    timed(
      getHostBridge().call(
        'net.http.request',
        { url: `https://${domain}`, method: 'HEAD', mode: 'probe' },
        opts,
      ),
    ),
  ])

  const card = (label: string, r: PromiseSettledResult<{ data: unknown; elapsed_ms: number }>): CheckupCard =>
    r.status === 'fulfilled'
      ? { ok: true, label, data: r.value.data, elapsed_ms: r.value.elapsed_ms }
      : {
          ok: false,
          label,
          error: r.reason instanceof Error ? r.reason.message : String(r.reason),
          elapsed_ms: 0,
        }

  const cards = {
    dns: card('DNS 概览', dns),
    rdap: card('RDAP 注册信息', rdap),
    http: card('HTTP 可达性', http),
  }
  const cardsArr = Object.values(cards)
  const okCount = cardsArr.filter((c) => c.ok).length
  const notes: string[] = []
  if (!cards.http.ok || (cards.http.data as Record<string, unknown> | undefined)?.ok === false)
    notes.push('可达性探测失败：目标可能不在线，或本机网络不可用')
  notes.push('安全头 / TLS / 端口检查由桌面端提供（Web 受 CORS 限制）')
  return {
    ok: true,
    domain,
    cards,
    overview: { ok_count: okCount, total: cardsArr.length, notes },
  }
}
