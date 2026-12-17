// 工作台注册表：按 ui.workspace 查页面组件；未知 id 返回 null（ToolView 回退表单卡片）
import type { Component } from 'vue'

const workspaces = new Map<string, Component>()

export interface WorkspaceProps {
  module: import('box-bridge').BoxModule
}

export function registerWorkspace(id: string, component: Component): void {
  if (workspaces.has(id) && import.meta.env.DEV) {
    console.warn(`[workspaces] ${id} 重复注册，后者覆盖前者`)
  }
  workspaces.set(id, component)
}

export function resolveWorkspace(id: string | undefined): Component | null {
  return id ? (workspaces.get(id) ?? null) : null
}

export function listWorkspaces(): string[] {
  return [...workspaces.keys()]
}
