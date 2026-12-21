// audio-studio/tools —— 音频工坊工具注册表（DEV-19 单一事实来源；DEV-21 四槽位）
// 无 load 的条目 = 工作台内联面板（批量类 P0 工具，交互在 AudioStudio.vue）
import type { MediaSlot, MediaTool } from '../../media/core/registry'

export const AUDIO_STUDIO_ID = 'media.audio.studio'
export const AUDIO_DEFAULT_TOOL = 'media.audio.convert'

/** 槽位展示名覆盖（基础处理 / 信息与数据 / 生成与拆分 用默认名） */
export const AUDIO_SLOT_LABELS: Partial<Record<MediaSlot, string>> = { beautify: '音质与效果' }

export const audioTools: MediaTool[] = [
  { id: 'media.audio.convert', title: '转换', subtitle: 'MP3/WAV 输出，采样率/声道可选', icon: '🎵', group: 'basic' },
  { id: 'media.audio.extract', title: '提取音频', subtitle: '从视频提取音轨：M4A 无损直通 / MP3 / WAV / OGG', icon: '🎬', group: 'basic' },
  { id: 'media.audio.trim', title: '裁剪', subtitle: '波形选区 + 淡入淡出', icon: '✂️', group: 'basic' },
  { id: 'media.audio.merge', title: '合并', subtitle: '多段顺序合并，采样率/声道统一，段间静音', icon: '🔗', group: 'basic' },
  { id: 'media.audio.volume', title: '音量', subtitle: '增益 / 峰值标准化（两遍法）', icon: '🔊', group: 'beautify' },
  { id: 'media.audio.speed', title: '变速', subtitle: '0.25×–4× 变速变调（重采样）', icon: '⏩', group: 'beautify', load: () => import('./tabs/SpeedTab.vue') },
  { id: 'media.audio.mix', title: '混音', subtitle: '多轨叠加，音量/平衡/偏移，软限幅', icon: '🎚️', group: 'beautify', load: () => import('./tabs/MixTab.vue') },
  { id: 'media.audio.silence', title: '静音切分', subtitle: '检测/删除静音，按静音自动分段', icon: '🤫', group: 'generate', load: () => import('./tabs/SilenceTab.vue') },
  { id: 'media.audio.tag', title: '标签', subtitle: 'MP3 ID3v2 标题/艺术家/专辑/封面查看与编辑写回', icon: '🏷', group: 'info', load: () => import('./tabs/TagTab.vue') },
  { id: 'media.audio.info', title: '信息', subtitle: '容器 / 编解码 / 时长 / 采样率 / 声道 / 码率 / ID3 概要', icon: 'ℹ️', group: 'info' },
  { id: 'media.audio.ringtone', title: '铃声', subtitle: '片段 + 淡入淡出 + 30s/40s 上限一站式', icon: '🔔', group: 'generate', load: () => import('./tabs/RingtoneTab.vue') },
]
