// media/components/context-key —— MediaContext 的 provide/inject 键（与 core/context 解耦，避免工具组件依赖壳实现）
import type { InjectionKey } from 'vue'
import type { MediaContext } from '../core/context'

export const MEDIA_CONTEXT_KEY: InjectionKey<MediaContext> = Symbol('media-context')

import { inject } from 'vue'

/** 工具组件内取统一文件上下文；必须在 StudioShell 之内调用 */
export function useMediaContext(): MediaContext {
  const ctx = inject(MEDIA_CONTEXT_KEY)
  if (!ctx) throw new Error('useMediaContext 必须在媒体工作台壳（StudioShell）内使用')
  return ctx
}
