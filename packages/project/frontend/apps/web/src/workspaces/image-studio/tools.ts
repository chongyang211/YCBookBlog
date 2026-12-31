// image-studio/tools —— 图片工坊工具注册表（DEV-19 单一事实来源；DEV-21 四槽位）
// 导航分组 / manifest 条目 / 深链解析均由此驱动；新增工具只改这里
// 无 load 的条目 = 工作台内联面板（批量类 P0 工具，交互在 ImageStudio.vue）
import type { MediaSlot, MediaTool } from '../../media/core/registry'

export const IMAGE_STUDIO_ID = 'media.image.studio'
export const IMAGE_DEFAULT_TOOL = 'media.image.compress'

/** 槽位展示名覆盖（基础处理 / 信息与数据 / 生成与拆分 用默认名） */
export const IMAGE_SLOT_LABELS: Partial<Record<MediaSlot, string>> = { beautify: '画质与美化' }

export const imageTools: MediaTool[] = [
  { id: 'media.image.compress', title: '压缩', subtitle: '本地压缩 PNG/JPEG/WebP，前后体积对比与批量', icon: '🖼️', group: 'basic' },
  { id: 'media.image.convert', title: '转换', subtitle: 'PNG/JPEG/WebP 互转，透明通道处理', icon: '🔄', group: 'basic' },
  { id: 'media.image.resize', title: '缩放裁剪', subtitle: '缩放 / 比例裁切 / 旋转 / 翻转', icon: '📐', group: 'basic' },
  { id: 'media.image.exif', title: 'EXIF 清除', subtitle: '头部解析 + GPS 标红 + 重编码去元数据', icon: '🛡️', group: 'info' },
  { id: 'media.image.filter', title: '滤镜', subtitle: '亮度/对比度/饱和度/色相/色温/模糊，实时预览', icon: '🎨', group: 'beautify', load: () => import('./tabs/FilterTab.vue') },
  { id: 'media.image.watermark', title: '水印', subtitle: '文字/Logo 水印，九宫格/平铺/透明度/旋转', icon: '🔖', group: 'beautify', load: () => import('./tabs/WatermarkTab.vue') },
  { id: 'media.image.info', title: '信息', subtitle: '格式 / 尺寸 / 位深 / 透明 / 动画帧', icon: 'ℹ️', group: 'info' },
  { id: 'media.image.palette', title: '主色提取', subtitle: '直方图量化 top-K + 点图取色放大镜', icon: '🌈', group: 'info', load: () => import('./tabs/PaletteTab.vue') },
  { id: 'media.image.base64', title: 'Base64', subtitle: 'Data URL 互转（底层复用 devtools.codec 口径）', icon: '🏷️', group: 'info' },
  { id: 'media.image.favicon', title: '图标生成', subtitle: '多尺寸 PNG + favicon.ico 打包', icon: '🧩', group: 'generate', load: () => import('./tabs/FaviconTab.vue') },
  { id: 'media.image.collage', title: '拼图长图', subtitle: '横向/纵向拼接，对齐/间距/圆角/背景色', icon: '🧱', group: 'generate', load: () => import('./tabs/CollageTab.vue') },
  { id: 'media.image.split', title: '九宫格切图', subtitle: 'N×M 等分或自定义边距，间隙/白边/圆角，批量导出或 zip', icon: '🔀', group: 'generate', load: () => import('./tabs/SplitTab.vue') },
  { id: 'media.image.grid-collage', title: '九宫格拼图', subtitle: '多图合成 N×M 网格大图，居中裁方/间距/留白底色', icon: '▦', group: 'generate', load: () => import('./tabs/GridCollageTab.vue') },
  { id: 'media.image.svg', title: 'SVG 转 PNG', subtitle: '指定尺寸栅格化，安全渲染不执行脚本', icon: '🧾', group: 'generate', load: () => import('./tabs/SvgTab.vue') },
  { id: 'media.image.frames', title: '动图拆帧', subtitle: 'GIF/APNG/WebP 动图拆成 PNG 帧序列，打包 zip', icon: '🎞️', group: 'generate', load: () => import('./tabs/FramesTab.vue') },
  { id: 'media.image.animate', title: '合成 GIF', subtitle: '多张图片按文件名顺序合成 GIF，可调帧率/宽度/循环', icon: '🎬', group: 'generate', load: () => import('./tabs/AnimateTab.vue') },
  { id: 'media.image.similar', title: '相似图检测', subtitle: '感知指纹两两比对，相似图片分组并可整组打包', icon: '👀', group: 'info', load: () => import('./tabs/SimilarTab.vue') },
  { id: 'media.image.diff', title: '图片对比', subtitle: '两张图滑块对比，逐像素差异统计与高亮图', icon: '≠', group: 'info', load: () => import('./tabs/DiffTab.vue') },
]
