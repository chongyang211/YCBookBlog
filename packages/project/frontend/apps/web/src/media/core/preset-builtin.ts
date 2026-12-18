// media/core/preset-builtin —— 内置预设表（DEV-20）
// 字段名 = 各工具表单态的键（见 Studio / 工具组件登记的 apply），不是引擎参数名
// 本文件随工作台 chunk 懒加载，不进入口
import type { MediaPreset } from './presets'

export const BUILTIN_PRESETS: MediaPreset[] = [
  {
    id: 'bi-webp-80',
    toolId: 'media.image.compress',
    name: '网页用 WebP 80',
    builtin: true,
    params: { quality: 80, format: 'image/webp' },
  },
  {
    id: 'bi-chat-jpeg-60',
    toolId: 'media.image.compress',
    name: '聊天分享 JPEG 60',
    builtin: true,
    params: { quality: 60, format: 'image/jpeg' },
  },
  {
    id: 'bi-podcast-128',
    toolId: 'media.audio.convert',
    name: '播客 MP3 128k',
    builtin: true,
    params: { format: 'mp3', bitrate: '128', sampleRate: '0', channels: '0' },
  },
  {
    id: 'bi-compress-1080p',
    toolId: 'media.video.compress',
    name: '1080p 压缩',
    builtin: true,
    params: { resolution: '1080', fps: '0', codec: 'avc', targetMode: 'quality', quality: 60 },
  },
  {
    id: 'bi-compress-720p',
    toolId: 'media.video.compress',
    name: '720p 压缩',
    builtin: true,
    params: { resolution: '720', fps: '0', codec: 'avc', targetMode: 'quality', quality: 60 },
  },
  {
    id: 'bi-vertical-1080x1920',
    toolId: 'media.video.resize',
    name: '短视频 1080×1920',
    builtin: true,
    params: { width: '1080', height: '1920', pad: 'blur' },
  },
]
