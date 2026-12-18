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

// ---- 媒体宿主模块（DEV-13）：全部路由到图片工坊，卡片仅作 manifest/命令面板入口 ----

function mediaModule(id: string, title: string, subtitle: string, icon: string): BoxModule {
  return {
    id,
    category: 'media',
    title,
    subtitle,
    icon,
    params: [],
    result: { type: 'json-tree' },
    capabilities: ['media.canvas'],
    ui: { workspace: 'image-studio' },
  }
}

export const mediaModules: BoxModule[] = [
  mediaModule('media.image.compress', '图片压缩', '本地压缩 PNG/JPEG/WebP，前后体积对比与批量（图片工坊）', '🖼️'),
  mediaModule('media.image.convert', '图片转换', 'PNG/JPEG/WebP 互转，透明通道处理（图片工坊）', '🔄'),
  mediaModule('media.image.resize', '图片调整', '缩放 / 比例裁切 / 旋转 / 翻转（图片工坊）', '📐'),
  mediaModule('media.image.exif', 'EXIF 查看与清除', '头部解析 + GPS 标红 + 重编码去元数据（图片工坊）', '🛡️'),
  mediaModule('media.image.info', '图片信息', '格式 / 尺寸 / 位深 / 透明 / 动画帧（图片工坊）', 'ℹ️'),
  mediaModule('media.image.base64', '图片 Base64', 'Data URL 互转（底层复用 devtools.codec 口径，图片工坊）', '🏷️'),
  mediaModule('media.image.filter', '图片滤镜调色', '亮度/对比度/饱和度/色相/色温/灰度/反相/褐色/模糊（图片工坊）', '🎨'),
  mediaModule('media.image.watermark', '图片水印', '文字/Logo 水印，九宫格/平铺/透明度/旋转（图片工坊）', '🔖'),
  mediaModule('media.image.favicon', '图标生成', '多尺寸 PNG + favicon.ico 打包（图片工坊）', '🧩'),
  mediaModule('media.image.collage', '拼图长图', '横向/纵向拼接，对齐/间距/圆角/背景色（图片工坊）', '🧱'),
  mediaModule('media.image.split', '九宫格切图', 'N×M 等分或自定义边距，批量导出或 zip（图片工坊）', '🔀'),
  mediaModule('media.image.palette', '主色提取', '直方图量化 top-K + 点图取色放大镜（图片工坊）', '🌈'),
  mediaModule('media.image.svg', 'SVG 转 PNG', '指定尺寸栅格化，安全渲染不执行脚本（图片工坊）', '🧾'),
]

// 音频宿主模块（DEV-14）：全部路由到音频工坊；capabilities 走 media.audio 探针
function audioModule(id: string, title: string, subtitle: string, icon: string): BoxModule {
  return {
    id,
    category: 'media',
    title,
    subtitle,
    icon,
    params: [],
    result: { type: 'json-tree' },
    capabilities: ['media.audio'],
    ui: { workspace: 'audio-studio' },
  }
}

export const audioModules: BoxModule[] = [
  audioModule('media.audio.convert', '音频格式转换', 'MP3/WAV/M4A/OGG 输出，采样率/声道可选（音频工坊）', '🎵'),
  audioModule('media.audio.trim', '音频裁剪', '波形选区 + 淡入淡出（音频工坊）', '✂️'),
  audioModule('media.audio.merge', '音频拼接', '多段顺序拼接，采样率/声道统一，段间静音（音频工坊）', '🔗'),
  audioModule('media.audio.volume', '音量调整', '增益 / 峰值标准化（两遍法）（音频工坊）', '🔊'),
  audioModule('media.audio.extract', '提取音频', '从视频提取音轨：M4A 无损直通 / MP3 / WAV / OGG（音频工坊）', '🎬'),
  audioModule('media.audio.speed', '音频变速', '0.25×–4× 变速变调（重采样），时长与试听（音频工坊）', '⏩'),
  audioModule('media.audio.mix', '音频混音', '多轨叠加，音量/平衡/偏移，软限幅（音频工坊）', '🎚️'),
  audioModule('media.audio.silence', '静音切分', '检测/删除静音，按静音自动分段（音频工坊）', '🤫'),
  audioModule('media.audio.tag', '音频标签', 'MP3 ID3v2 标题/艺术家/专辑/封面查看（音频工坊）', '🏷'),
  audioModule('media.audio.ringtone', '铃声制作', '片段 + 淡入淡出 + 30s/40s 上限一站式（音频工坊）', '🔔'),
]

// 视频宿主模块（DEV-16）：全部路由到视频工坊；mute 内嵌为 convert 参数不单列（spec §8.1 Q1）
function videoModule(id: string, title: string, subtitle: string, icon: string): BoxModule {
  return {
    id,
    category: 'media',
    title,
    subtitle,
    icon,
    params: [],
    result: { type: 'json-tree' },
    capabilities: ['media.video'],
    ui: { workspace: 'video-studio' },
  }
}

export const videoModules: BoxModule[] = [
  videoModule('media.video.convert', '视频格式转换', 'MP4/MOV/WebM/MKV 互转，转封装优先秒级（视频工坊）', '🎞️'),
  videoModule('media.video.trim', '视频裁剪', '极速（关键帧重封装）/ 精确（重编码）双模式（视频工坊）', '✂️'),
  videoModule('media.video.merge', '视频合并', '一致性检查 → 无损拼接或统一重编码（视频工坊）', '🔗'),
  videoModule('media.video.compress', '视频压缩', '分辨率/帧率/编码/质量或目标大小（视频工坊）', '🗜️'),
  videoModule('media.video.frame', '视频截帧', '定位抓帧导出 PNG/JPEG/WebP（视频工坊）', '📸'),
  // DEV-18 P1 七条单列（spec §3.3）
  videoModule('media.video.crop', '画面裁剪旋转', '裁剪框/旋转/翻转 + 竖屏三模式，逐帧重编码（视频工坊）', '🖼️'),
  videoModule('media.video.resize', '分辨率与竖屏适配', '缩放分辨率 + 模糊背景/纯色/裁切填满（视频工坊）', '📐'),
  videoModule('media.video.gif', '视频转 GIF', '片段 + 帧率 5–25 + 宽 ≤800，gifenc 量化（视频工坊）', '🌀'),
  videoModule('media.video.speed', '视频变速', '0.25×–4× 变速变调，音画同步（视频工坊）', '⏩'),
  videoModule('media.video.watermark', '视频水印', '文字/Logo 九宫格定位，逐帧一致（视频工坊）', '💧'),
  videoModule('media.video.thumbnails', '缩略图雪碧图', '按数量抽帧网格拼图，可叠时间戳/导出 zip（视频工坊）', '🧩'),
  videoModule('media.video.split', '视频分段切割', '按段数/段长切分，关键帧重封装优先（视频工坊）', '🪓'),
]

// ---- 调用入口（按模块 id 分派到能力） ----

export async function hostInvoke(
  moduleId: string,
  request: Record<string, unknown>,
  opts?: HostCallOptions,
): Promise<unknown> {
  const p = request ?? {}
  switch (moduleId) {
    case 'media.image.compress':
    case 'media.image.convert':
    case 'media.image.resize':
    case 'media.image.exif':
    case 'media.image.info':
    case 'media.image.base64':
    case 'media.image.filter':
    case 'media.image.watermark':
    case 'media.image.favicon':
    case 'media.image.collage':
    case 'media.image.split':
    case 'media.image.palette':
    case 'media.image.svg':
      // 媒体模块需要文件输入，通用卡片表单无法承载文件：引导进入图片工坊
      throw new Error('该工具需要选择文件，请在图片工坊中使用（media 分类 → 图片压缩等任一入口）')
    case 'media.audio.convert':
    case 'media.audio.trim':
    case 'media.audio.merge':
    case 'media.audio.volume':
    case 'media.audio.extract':
    case 'media.audio.speed':
    case 'media.audio.mix':
    case 'media.audio.silence':
    case 'media.audio.tag':
    case 'media.audio.ringtone':
      // 音频模块同口径：引导进入音频工坊
      throw new Error('该工具需要选择文件，请在音频工坊中使用（media 分类 → 音频格式转换等任一入口）')
    case 'media.video.convert':
    case 'media.video.trim':
    case 'media.video.merge':
    case 'media.video.compress':
    case 'media.video.frame':
    case 'media.video.crop':
    case 'media.video.resize':
    case 'media.video.gif':
    case 'media.video.speed':
    case 'media.video.watermark':
    case 'media.video.thumbnails':
    case 'media.video.split':
      // 视频模块同口径：引导进入视频工坊
      throw new Error('该工具需要选择文件，请在视频工坊中使用（media 分类 → 视频格式转换等任一入口）')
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
