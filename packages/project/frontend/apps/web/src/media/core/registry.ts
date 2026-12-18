// media/core/registry —— 工具注册表（DEV-19）
// 每族一份 tools.ts 是导航分组、manifest 条目与深链解析的单一事实来源
import type { Component } from 'vue'

export interface MediaTool {
  /** manifest 模块 id，同时是深链 /t/<id> */
  id: string
  title: string
  subtitle: string
  icon: string
  /** 任务分组名（左侧导航按此聚合，保持注册顺序） */
  group: string
  /** 独立工具组件（懒加载）；缺省 = 工作台内联面板（批量类 P0 工具） */
  load?: () => Promise<Component>
}

export interface MediaToolGroup {
  group: string
  tools: MediaTool[]
}

/** 按注册顺序聚合分组；同一组不连续出现时以首次出现位置为准并合并 */
export function groupTools(tools: MediaTool[]): MediaToolGroup[] {
  const groups: MediaToolGroup[] = []
  const index = new Map<string, MediaToolGroup>()
  for (const t of tools) {
    let g = index.get(t.group)
    if (!g) {
      g = { group: t.group, tools: [] }
      index.set(t.group, g)
      groups.push(g)
    }
    g.tools.push(t)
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
