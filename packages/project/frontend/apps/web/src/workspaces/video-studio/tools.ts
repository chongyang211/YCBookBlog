// video-studio/tools —— 视频工坊工具注册表（DEV-19 单一事实来源）
// 无 load 的条目 = 工作台内联面板（批量类 P0 工具，交互在 VideoStudio.vue）
// 原「画面」tab（裁剪+分辨率合并）拆为 crop / resize；原「更多」（雪碧图·分段切割）拆平
import type { MediaTool } from '../../media/core/registry'

export const VIDEO_STUDIO_ID = 'media.video.studio'
export const VIDEO_DEFAULT_TOOL = 'media.video.convert'

export const videoTools: MediaTool[] = [
  { id: 'media.video.convert', title: '转换', subtitle: 'MP4/MOV/WebM/MKV 互转，转封装优先秒级', icon: '🎞️', group: '基础处理' },
  { id: 'media.video.mute', title: '去音轨', subtitle: '重封装去除音轨（不重编码，秒级）', icon: '🔇', group: '基础处理' },
  { id: 'media.video.compress', title: '压缩', subtitle: '分辨率/帧率/编码/质量或目标大小', icon: '🗜️', group: '基础处理' },
  { id: 'media.video.merge', title: '合并', subtitle: '一致性检查 → 无损拼接或统一重编码', icon: '🔗', group: '基础处理' },
  { id: 'media.video.crop', title: '裁剪旋转', subtitle: '裁剪框/旋转/翻转，逐帧重编码', icon: '🖼️', group: '画面', load: () => import('./tabs/CropTab.vue') },
  { id: 'media.video.resize', title: '分辨率与竖屏', subtitle: '缩放分辨率 + 模糊背景/纯色/裁切填满', icon: '📐', group: '画面', load: () => import('./tabs/ResizeTab.vue') },
  { id: 'media.video.watermark', title: '水印', subtitle: '文字/Logo 九宫格定位，逐帧一致', icon: '💧', group: '画面', load: () => import('./tabs/WatermarkTab.vue') },
  { id: 'media.video.frame', title: '截帧', subtitle: '定位抓帧导出 PNG/JPEG/WebP', icon: '📸', group: '画面' },
  { id: 'media.video.gif', title: '转 GIF', subtitle: '片段 + 帧率 5–25 + 宽 ≤800，gifenc 量化', icon: '🌀', group: '动图与图片', load: () => import('./tabs/GifTab.vue') },
  { id: 'media.video.thumbnails', title: '雪碧图', subtitle: '按数量抽帧网格拼图，可叠时间戳/导出 zip', icon: '🧩', group: '动图与图片', load: () => import('./tabs/ThumbnailsTab.vue') },
  { id: 'media.video.trim', title: '裁剪', subtitle: '极速（关键帧重封装）/ 精确（重编码）双模式', icon: '✂️', group: '时间与分段' },
  { id: 'media.video.speed', title: '变速', subtitle: '0.25×–4× 变速变调，音画同步', icon: '⏩', group: '时间与分段', load: () => import('./tabs/SpeedTab.vue') },
  { id: 'media.video.split', title: '分段切割', subtitle: '按段数/段长切分，关键帧重封装优先', icon: '🪓', group: '时间与分段', load: () => import('./tabs/SplitTab.vue') },
]
