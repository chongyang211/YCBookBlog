// 命令面板数据构造（纯函数；路由跳转由 PaletteHost 处理）
import type { BoxManifest, BoxModule } from 'box-bridge'
import { moduleStatus } from 'box-bridge'
import type { PaletteItem } from 'box-ui'

export interface ModuleTitleMap {
  [categoryId: string]: string
}

export function buildModuleCommands(
  manifest: BoxManifest | null,
  categoryTitles: ModuleTitleMap = {},
): PaletteItem[] {
  if (!manifest) return []
  return manifest.modules
    // ui.hidden 且无工作台 = 真隐藏；隐藏的工作台工具（DEV-19 媒体工具）是可直达目的地，保留可搜
    .filter((m) => moduleStatus(m) !== 'hidden' && (!m.ui?.hidden || Boolean(m.ui?.workspace)))
    .map((m: BoxModule) => ({
      id: `tool:${m.id}`,
      group: '工具',
      title: m.title,
      hint: categoryTitles[m.category] ?? m.id,
      keywords: [m.id, m.category, ...(m.tags ?? [])],
      to: `/t/${m.id}`,
    }))
}

export function buildStaticCommands(): PaletteItem[] {
  return [
    { id: 'nav:home', title: '回首页', group: '导航', to: '/' },
    { id: 'theme:auto', title: '主题：跟随系统', group: '外观', action: () => {} },
    { id: 'theme:light', title: '主题：浅色', group: '外观', action: () => {} },
    { id: 'theme:dark', title: '主题：深色', group: '外观', action: () => {} },
  ]
}

export function filterCommands(items: PaletteItem[], query: string): PaletteItem[] {
  const q = query.trim().toLowerCase()
  if (!q) return [...items]
  return items.filter(
    (it) =>
      it.title.toLowerCase().includes(q) ||
      (it.keywords ?? []).some((k) => k.toLowerCase().includes(q)),
  )
}
