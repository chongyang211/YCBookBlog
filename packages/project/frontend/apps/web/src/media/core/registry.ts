// media/core/registry —— 工具注册表（DEV-19；DEV-21 四槽位约束）
// 每族一份 tools.ts 是导航分组、manifest 条目与深链解析的单一事实来源
import type { Component } from 'vue'

/** 四槽位（DEV-21，plan/05 §4.3）：三族共用、每工具只归属一个槽位 */
export type MediaSlot = 'basic' | 'beautify' | 'info' | 'generate'

/** 槽位固定顺序：导航与分组一律按此序（与注册顺序无关；组内保持注册顺序） */
export const MEDIA_SLOT_ORDER: readonly MediaSlot[] = ['basic', 'beautify', 'info', 'generate']

/** 槽位默认展示名；族内可用 slotLabels 覆盖（如 beautify 在图片/音频/视频各叫「画质与美化 / 音质与效果 / 画面与美化」） */
export const MEDIA_SLOT_LABELS: Record<MediaSlot, string> = {
  basic: '基础处理',
  beautify: '美化',
  info: '信息与数据',
  generate: '生成与拆分',
}

export interface MediaTool {
  /** manifest 模块 id，同时是深链 /t/<id> */
  id: string
  title: string
  subtitle: string
  icon: string
  /** 四槽位之一：导航分组、组序与展示名的唯一依据 */
  group: MediaSlot
  /** 独立工具组件（懒加载）；缺省 = 工作台内联面板（批量类 P0 工具） */
  load?: () => Promise<Component>
}

export interface MediaToolGroup {
  slot: MediaSlot
  /** 展示名（slotLabels 覆盖或默认） */
  label: string
  tools: MediaTool[]
}

/** 按槽位固定顺序聚合分组（空槽位不出现）；同槽位内保持注册顺序 */
export function groupTools(tools: MediaTool[], slotLabels?: Partial<Record<MediaSlot, string>>): MediaToolGroup[] {
  const groups: MediaToolGroup[] = []
  for (const slot of MEDIA_SLOT_ORDER) {
    const list = tools.filter((t) => t.group === slot)
    if (list.length) groups.push({ slot, label: slotLabels?.[slot] ?? MEDIA_SLOT_LABELS[slot], tools: list })
  }
  return groups
}

/** 深链解析：未知 id（含工坊入口卡 id）回落默认工具 */
export function resolveTool(tools: MediaTool[], id: string | undefined, defaultId: string): MediaTool {
  return tools.find((t) => t.id === id) ?? tools.find((t) => t.id === defaultId) ?? tools[0]
}

/** 注册表 id 唯一性校验（测试与开发期自检用） */
export function duplicateToolIds(tools: MediaTool[]): string[] {
  const seen = new Set<string>()
  const dup: string[] = []
  for (const t of tools) {
    if (seen.has(t.id)) dup.push(t.id)
    seen.add(t.id)
  }
  return dup
}
