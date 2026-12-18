// media/core/preset-bridge —— 工具向文件上下文登记「参数读写器」（DEV-20）
// 内联工具由 Studio 登记（toolId 随当前工具变化），独立工具组件在挂载时登记
import { onBeforeUnmount, watch, type Ref } from 'vue'
import type { MediaContext } from './context'

/**
 * @param toolId 当前工具 id（内联工具会随导航变化，故接收 Ref）
 * @param collect 收集当前表单参数（保存为预设时调用；返回空对象表示该工具不支持预设）
 * @param apply 把预设参数写入表单（只认领本工具声明的字段）
 */
export function usePresetBridge(
  ctx: MediaContext,
  toolId: Ref<string>,
  collect: () => Record<string, unknown>,
  apply: (params: Record<string, unknown>) => void,
): void {
  // 每个登记方一个标识：同一上下文可能有 Studio（内联工具）与独立工具组件两个登记方
  const owner = Symbol('media-preset-bridge')
  watch(
    toolId,
    (id) => {
      ctx.paramBridge.value = { toolId: id, collect, apply, owner }
    },
    { immediate: true },
  )
  onBeforeUnmount(() => {
    // 仅清除自己登记的读写器：切到别的工具时，新工具可能已先登记
    if (ctx.paramBridge.value?.owner === owner) ctx.paramBridge.value = null
  })
}
