// 结果渲染器注册表：按 result.type 分发组件；未知类型回退 TextRenderer
import type { Component } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import TextRenderer from './renderers/TextRenderer.vue'

export interface RendererProps {
  module: BoxModule
  result: unknown
  spec?: BoxResultSpec
}

const renderers = new Map<string, Component>()
let warnedDuplicate = false

export function registerRenderer(type: string, component: Component): void {
  if (renderers.has(type) && !warnedDuplicate && import.meta.env.DEV) {
    console.warn(`[renderers] ${type} 重复注册，后者覆盖前者`)
    warnedDuplicate = true
  }
  renderers.set(type, component)
}

export function resolveRenderer(type: string | undefined): Component {
  if (type && renderers.has(type)) return renderers.get(type)!
  return TextRenderer
}

export function listRenderers(): string[] {
  return [...renderers.keys()]
}

export function clearRenderers(): void {
  renderers.clear()
}
